#include "conectividad/GestorPacksSD.hpp"

#include "nucleo/Constantes.hpp"
#include "nucleo/PersistenciaPartida.hpp"

#include <curl/curl.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <malloc.h>
#include <sys/stat.h>

namespace Ajedrez3DS {

namespace {

constexpr uint32_t TAMANO_SOC_PACKS          = 0x40000;          // 256 KB alineados a 0x1000
constexpr std::size_t MAXIMO_BYTES_MANIFIESTO = 16 * 1024;       // 16 KB max para pack.json
constexpr curl_off_t  MAXIMO_BYTES_ARCHIVO    = 4 * 1024 * 1024; // 4 MB max por .wav / .t3x

void asegurarDirectoriosBase() {
    mkdir("sdmc:/3ds", 0777);
    mkdir(Constantes::RUTA_SD_RAIZ, 0777);
    mkdir(Constantes::RUTA_SD_PACKS, 0777);
    mkdir("sdmc:/3ds/chess_3ds/bots", 0777);
    mkdir("sdmc:/3ds/chess_3ds/temas", 0777);
}

bool existeArchivo(const std::string& ruta) {
    struct stat st{};
    return stat(ruta.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

bool terminaCon(const std::string& texto, const char* sufijo) {
    const std::size_t lenSuf = std::strlen(sufijo);
    if (texto.size() < lenSuf) return false;
    return texto.compare(texto.size() - lenSuf, lenSuf, sufijo) == 0;
}

bool esUrlHttpsSegura(const std::string& url) {
    return url.rfind("https://", 0) == 0 && url.size() > 10 && url.size() < 512;
}

std::string extraerCadenaJson(const std::string& texto, const std::string& clave, std::size_t desde = 0) {
    const std::string patron = "\"" + clave + "\"";
    std::size_t pos = texto.find(patron, desde);
    if (pos == std::string::npos) return "";
    pos = texto.find(':', pos + patron.size());
    if (pos == std::string::npos) return "";
    pos = texto.find('"', pos + 1);
    if (pos == std::string::npos) return "";
    const std::size_t fin = texto.find('"', pos + 1);
    if (fin == std::string::npos) return "";
    return texto.substr(pos + 1, fin - pos - 1);
}

int extraerEnteroJson(const std::string& texto, const std::string& clave, int porDefecto) {
    const std::string patron = "\"" + clave + "\"";
    std::size_t pos = texto.find(patron);
    if (pos == std::string::npos) return porDefecto;
    pos = texto.find(':', pos + patron.size());
    if (pos == std::string::npos) return porDefecto;
    return std::atoi(texto.c_str() + pos + 1);
}

bool parsearColorHex(const std::string& hex, uint8_t& r, uint8_t& g, uint8_t& b) {
    std::string limpio = hex;
    if (!limpio.empty() && limpio[0] == '#') limpio.erase(0, 1);
    if (limpio.size() != 6) return false;
    char* fin = nullptr;
    const unsigned long val = std::strtoul(limpio.c_str(), &fin, 16);
    if (fin == nullptr || *fin != '\0') return false;
    r = static_cast<uint8_t>((val >> 16) & 0xFF);
    g = static_cast<uint8_t>((val >> 8) & 0xFF);
    b = static_cast<uint8_t>(val & 0xFF);
    return true;
}

bool rutaRelativaSegura(const std::string& ruta) {
    if (ruta.empty() || ruta.size() > 96) return false;
    if (ruta[0] == '/' || ruta[0] == '\\') return false;
    if (ruta.find("..") != std::string::npos) return false;
    if (ruta.find(':') != std::string::npos) return false;
    return terminaCon(ruta, ".wav") || terminaCon(ruta, ".t3x");
}

struct ContextoEscrituraArchivo {
    FILE*       archivo = nullptr;
    std::size_t bytesEscritos = 0;
    bool        excedioLimite = false;
};

struct ContextoEscrituraMemoria {
    std::string* destino = nullptr;
    bool         excedioLimite = false;
};

} // namespace

GestorPacksSD::GestorPacksSD() {
    LightLock_Init(&cerrojo_);
}

GestorPacksSD::~GestorPacksSD() {
    detenerHilo();
    liberarSocSiPropio();
}

bool GestorPacksSD::sanitizarIdentificador(const std::string& entrada, std::string& salida) {
    salida.clear();
    for (char c : entrada) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '_' || c == '-') {
            salida.push_back(c);
        }
        if (salida.size() >= 28) break;
    }
    return !salida.empty();
}

bool GestorPacksSD::instalarBotDesdeJson(const std::string& jsonCrudo, std::string& mensajeSalida) {
    std::string idLimpio;
    if (!sanitizarIdentificador(extraerCadenaJson(jsonCrudo, "id"), idLimpio)) {
        mensajeSalida = "QR de Bot invalido: falta campo 'id'.";
        return false;
    }

    std::string nombre = extraerCadenaJson(jsonCrudo, "nombre");
    if (nombre.empty()) nombre = idLimpio;
    int elo    = extraerEnteroJson(jsonCrudo, "elo", 1200);
    int skill  = extraerEnteroJson(jsonCrudo, "skill", 6);
    int avatar = extraerEnteroJson(jsonCrudo, "avatar", 0);
    std::string frase = extraerCadenaJson(jsonCrudo, "frase");
    if (frase.empty()) frase = "Listo para jugar!";
    std::string foto  = extraerCadenaJson(jsonCrudo, "foto");

    if (elo < 400) elo = 400;
    if (elo > 3000) elo = 3000;
    if (skill < 0) skill = 0;
    if (skill > 20) skill = 20;
    if (avatar < 0 || avatar > 4) avatar = 0;

    asegurarDirectoriosBase();
    const std::string ruta = "sdmc:/3ds/chess_3ds/bots/" + idLimpio + ".json";
    FILE* f = std::fopen(ruta.c_str(), "w");
    if (f == nullptr) {
        mensajeSalida = "No se pudo guardar bot en SD.";
        return false;
    }

    std::fprintf(f,
                 "{\n"
                 "  \"id\": \"%s\",\n"
                 "  \"nombre\": \"%s\",\n"
                 "  \"elo\": %d,\n"
                 "  \"skill\": %d,\n"
                 "  \"avatar\": %d,\n"
                 "  \"frase\": \"%s\",\n"
                 "  \"foto\": \"%s\"\n"
                 "}\n",
                 PersistenciaPartida::sanitizarTextoJson(idLimpio).c_str(),
                 PersistenciaPartida::sanitizarTextoJson(nombre).c_str(),
                 elo, skill, avatar,
                 PersistenciaPartida::sanitizarTextoJson(frase).c_str(),
                 PersistenciaPartida::sanitizarTextoJson(foto).c_str());
    std::fclose(f);

    mensajeSalida = "Bot '" + nombre + "' (" + std::to_string(elo) + " ELO) instalado!";
    return true;
}

bool GestorPacksSD::instalarTemaDesdeJson(const std::string& jsonCrudo,
                                          TemaPersonalizadoSD& temaSalida,
                                          std::string& mensajeSalida) {
    std::string idLimpio;
    if (!sanitizarIdentificador(extraerCadenaJson(jsonCrudo, "id"), idLimpio)) {
        mensajeSalida = "QR de Tema invalido: falta 'id'.";
        return false;
    }

    std::string nombre = extraerCadenaJson(jsonCrudo, "nombre");
    if (nombre.empty()) nombre = idLimpio;

    const std::string hexClara  = extraerCadenaJson(jsonCrudo, "clara");
    const std::string hexOscura = extraerCadenaJson(jsonCrudo, "oscura");
    uint8_t cr = 255, cg = 255, cb = 255;
    uint8_t or_ = 255, og = 255, ob = 255;
    if (!parsearColorHex(hexClara, cr, cg, cb) || !parsearColorHex(hexOscura, or_, og, ob)) {
        mensajeSalida = "QR de Tema invalido: colores hex 'clara'/'oscura' incorrectos.";
        return false;
    }

    asegurarDirectoriosBase();
    const std::string ruta = "sdmc:/3ds/chess_3ds/temas/" + idLimpio + ".json";
    FILE* f = std::fopen(ruta.c_str(), "w");
    if (f == nullptr) {
        mensajeSalida = "No se pudo guardar tema en SD.";
        return false;
    }

    std::fprintf(f,
                 "{\n"
                 "  \"id\": \"%s\",\n"
                 "  \"nombre\": \"%s\",\n"
                 "  \"clara\": \"%02X%02X%02X\",\n"
                 "  \"oscura\": \"%02X%02X%02X\"\n"
                 "}\n",
                 PersistenciaPartida::sanitizarTextoJson(idLimpio).c_str(),
                 PersistenciaPartida::sanitizarTextoJson(nombre).c_str(),
                 cr, cg, cb, or_, og, ob);
    std::fclose(f);

    temaSalida.id      = idLimpio;
    temaSalida.nombre  = nombre;
    temaSalida.claraR  = cr; temaSalida.claraG  = cg; temaSalida.claraB  = cb;
    temaSalida.oscuraR = or_; temaSalida.oscuraG = og; temaSalida.oscuraB = ob;
    mensajeSalida = "Tema '" + nombre + "' instalado y aplicado!";
    return true;
}

bool GestorPacksSD::parsearManifiestoJson(const std::string& json, ManifiestoPackQR& salida) {
    salida = ManifiestoPackQR{};
    if (!sanitizarIdentificador(extraerCadenaJson(json, "id"), salida.id)) {
        return false;
    }
    salida.nombre = extraerCadenaJson(json, "nombre");
    if (salida.nombre.empty()) salida.nombre = salida.id;

    // 1. Formato de arreglo "archivos": [{"ruta":"audio/musica_menu.wav","url":"https://..."}, ...]
    const std::size_t posArr = json.find("\"archivos\"");
    if (posArr != std::string::npos) {
        std::size_t cursor = json.find('[', posArr);
        const std::size_t finArr = (cursor != std::string::npos) ? json.find(']', cursor) : std::string::npos;
        while (cursor != std::string::npos && finArr != std::string::npos && cursor < finArr) {
            const std::size_t iniObj = json.find('{', cursor);
            if (iniObj == std::string::npos || iniObj > finArr) break;
            const std::size_t finObj = json.find('}', iniObj);
            if (finObj == std::string::npos || finObj > finArr) break;

            const std::string bloque = json.substr(iniObj, finObj - iniObj + 1);
            const std::string ruta   = extraerCadenaJson(bloque, "ruta");
            const std::string url    = extraerCadenaJson(bloque, "url");
            if (rutaRelativaSegura(ruta) && esUrlHttpsSegura(url)) {
                salida.archivos.push_back(ArchivoPackRemoto{ruta, url});
            }
            cursor = finObj + 1;
        }
    }

    // 2. Formato simplificado opcional por claves directas ("musica_menu", "piezas", "cosmeticos", etc.)
    struct MapeoClave { const char* clave; const char* destino; };
    constexpr MapeoClave MAPEOS[] = {
        {"musica_menu",    "audio/musica_menu.wav"},
        {"musica_partida", "audio/musica_partida.wav"},
        {"clic",           "audio/clic.wav"},
        {"mover",          "audio/mover.wav"},
        {"captura",        "audio/captura.wav"},
        {"jaque",          "audio/jaque.wav"},
        {"coronacion",     "audio/coronacion.wav"},
        {"error",          "audio/error.wav"},
        {"victoria",       "audio/victoria.wav"},
        {"piezas",         "sprites/piezas.t3x"},
        {"cosmeticos",     "sprites/cosmeticos.t3x"},
        {"tablero",        "sprites/tablero.t3x"}
    };
    for (const auto& m : MAPEOS) {
        const std::string url = extraerCadenaJson(json, m.clave);
        if (esUrlHttpsSegura(url)) {
            salida.archivos.push_back(ArchivoPackRemoto{m.destino, url});
        }
    }

    if (salida.archivos.empty()) {
        return false;
    }

    bool tieneMusica = false, tieneSfx = false, tienePiezas = false, tieneCosm = false;
    for (const auto& a : salida.archivos) {
        if (a.rutaRelativa.find("musica_") != std::string::npos) tieneMusica = true;
        else if (terminaCon(a.rutaRelativa, ".wav")) tieneSfx = true;
        else if (a.rutaRelativa.find("piezas.t3x") != std::string::npos) tienePiezas = true;
        else if (a.rutaRelativa.find("cosmeticos.t3x") != std::string::npos) tieneCosm = true;
    }

    std::string resumen;
    auto anexar = [&](const char* etiqueta) {
        if (!resumen.empty()) resumen += " + ";
        resumen += etiqueta;
    };
    if (tieneMusica) anexar("Musica");
    if (tieneSfx)    anexar("SFX");
    if (tienePiezas) anexar("Piezas");
    if (tieneCosm)   anexar("Accesorios");
    if (resumen.empty()) resumen = "Recursos";

    salida.resumenContenido = resumen;
    salida.valido           = true;
    return true;
}

bool GestorPacksSD::inicializarSocSiFalta() {
    if (socInicializadoAqui_) return true;
    buferSocPropio_ = static_cast<u32*>(memalign(0x1000, TAMANO_SOC_PACKS));
    if (buferSocPropio_ == nullptr) return false;

    const Result res = socInit(buferSocPropio_, TAMANO_SOC_PACKS);
    if (R_SUCCEEDED(res)) {
        socInicializadoAqui_ = true;
        curl_global_init(CURL_GLOBAL_DEFAULT);
        return true;
    }

    // Si soc ya estaba inicializado por OponenteLichess, liberamos nuestro buffer y continuamos
    free(buferSocPropio_);
    buferSocPropio_ = nullptr;
    return true;
}

void GestorPacksSD::liberarSocSiPropio() {
    if (socInicializadoAqui_) {
        curl_global_cleanup();
        socExit();
        socInicializadoAqui_ = false;
    }
    if (buferSocPropio_ != nullptr) {
        free(buferSocPropio_);
        buferSocPropio_ = nullptr;
    }
}

void GestorPacksSD::detenerHilo() {
    LightLock_Lock(&cerrojo_);
    cancelarSolicitado_ = true;
    LightLock_Unlock(&cerrojo_);

    if (hiloDescarga_ != nullptr) {
        threadJoin(hiloDescarga_, U64_MAX);
        threadFree(hiloDescarga_);
        hiloDescarga_ = nullptr;
    }

    LightLock_Lock(&cerrojo_);
    cancelarSolicitado_ = false;
    LightLock_Unlock(&cerrojo_);
}

void GestorPacksSD::cancelarOperacion() {
    detenerHilo();
    LightLock_Lock(&cerrojo_);
    estadoDescarga_ = EstadoDescargaPack::Inactivo;
    mensajeEstado_  = "Descarga cancelada.";
    LightLock_Unlock(&cerrojo_);
}

void GestorPacksSD::reiniciarEstadoDescarga() {
    if (hiloDescarga_ != nullptr) {
        detenerHilo();
    }
    LightLock_Lock(&cerrojo_);
    estadoDescarga_ = EstadoDescargaPack::Inactivo;
    manifiesto_     = ManifiestoPackQR{};
    mensajeEstado_.clear();
    archivoActual_     = 0;
    totalArchivos_     = 0;
    porcentajeArchivo_ = 0;
    LightLock_Unlock(&cerrojo_);
}

size_t GestorPacksSD::callbackMemoria(void* ptr, size_t size, size_t nmemb, void* userdata) {
    const size_t total = size * nmemb;
    auto* ctx = static_cast<ContextoEscrituraMemoria*>(userdata);
    if (ctx == nullptr || ctx->destino == nullptr || ptr == nullptr) return 0;
    if (ctx->destino->size() + total > MAXIMO_BYTES_MANIFIESTO) {
        ctx->excedioLimite = true;
        return 0;
    }
    ctx->destino->append(static_cast<const char*>(ptr), total);
    return total;
}

size_t GestorPacksSD::callbackArchivo(void* ptr, size_t size, size_t nmemb, void* userdata) {
    const size_t total = size * nmemb;
    auto* ctx = static_cast<ContextoEscrituraArchivo*>(userdata);
    if (ctx == nullptr || ctx->archivo == nullptr || ptr == nullptr) return 0;
    if (static_cast<curl_off_t>(ctx->bytesEscritos + total) > MAXIMO_BYTES_ARCHIVO) {
        ctx->excedioLimite = true;
        return 0;
    }
    const size_t escritos = std::fwrite(ptr, 1, total, ctx->archivo);
    ctx->bytesEscritos += escritos;
    return escritos;
}

int GestorPacksSD::callbackProgreso(void* clientp, int64_t dltotal, int64_t dlnow, int64_t, int64_t) {
    auto* self = static_cast<GestorPacksSD*>(clientp);
    if (self == nullptr) return 0;
    LightLock_Lock(&self->cerrojo_);
    const bool cancelar = self->cancelarSolicitado_;
    if (dltotal > 0) {
        int pct = static_cast<int>((dlnow * 100) / dltotal);
        if (pct < 0) pct = 0;
        if (pct > 100) pct = 100;
        self->porcentajeArchivo_ = pct;
    }
    LightLock_Unlock(&self->cerrojo_);
    return cancelar ? 1 : 0;
}

void GestorPacksSD::iniciarDescargaManifiesto(const std::string& urlHttps) {
    detenerHilo();

    if (!esUrlHttpsSegura(urlHttps)) {
        LightLock_Lock(&cerrojo_);
        estadoDescarga_ = EstadoDescargaPack::Error;
        mensajeEstado_  = "Solo se permiten enlaces HTTPS seguros.";
        LightLock_Unlock(&cerrojo_);
        return;
    }

    LightLock_Lock(&cerrojo_);
    urlManifiestoTrabajo_ = urlHttps;
    manifiesto_           = ManifiestoPackQR{};
    estadoDescarga_       = EstadoDescargaPack::DescargandoManifiesto;
    mensajeEstado_        = "Consultando pack.json por HTTPS...";
    cancelarSolicitado_   = false;
    LightLock_Unlock(&cerrojo_);

    s32 prioMain = 0x30;
    svcGetThreadPriority(&prioMain, CUR_THREAD_HANDLE);
    hiloDescarga_ = threadCreate(&GestorPacksSD::hiloDescargarManifiesto, this, 48 * 1024, prioMain + 3, -2, false);
}

void GestorPacksSD::hiloDescargarManifiesto(void* arg) {
    auto* self = static_cast<GestorPacksSD*>(arg);
    if (self == nullptr) return;

    self->inicializarSocSiFalta();

    CURL* curl = curl_easy_init();
    if (curl == nullptr) {
        LightLock_Lock(&self->cerrojo_);
        self->estadoDescarga_ = EstadoDescargaPack::Error;
        self->mensajeEstado_  = "No se pudo inicializar libcurl.";
        LightLock_Unlock(&self->cerrojo_);
        return;
    }

    std::string cuerpoJson;
    ContextoEscrituraMemoria ctxMem{&cuerpoJson, false};

    curl_easy_setopt(curl, CURLOPT_URL, self->urlManifiestoTrabajo_.c_str());
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 3L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "Ajedrez3DS-Packs/1.0");
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(curl, CURLOPT_CAINFO, Constantes::RUTA_ROMFS_CACERT);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, &GestorPacksSD::callbackMemoria);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &ctxMem);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, &GestorPacksSD::callbackProgreso);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, self);

    const CURLcode res = curl_easy_perform(curl);
    long codigoHttp = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &codigoHttp);
    curl_easy_cleanup(curl);

    ManifiestoPackQR parsed;
    const bool ok = (res == CURLE_OK && codigoHttp >= 200 && codigoHttp < 300 && !ctxMem.excedioLimite &&
                     parsearManifiestoJson(cuerpoJson, parsed));

    LightLock_Lock(&self->cerrojo_);
    if (self->cancelarSolicitado_) {
        self->estadoDescarga_ = EstadoDescargaPack::Inactivo;
        self->mensajeEstado_  = "Descarga cancelada.";
    } else if (ok) {
        self->manifiesto_     = parsed;
        self->totalArchivos_  = static_cast<int>(parsed.archivos.size());
        self->archivoActual_  = 0;
        self->estadoDescarga_ = EstadoDescargaPack::EsperandoConfirmacion;
        self->mensajeEstado_  = "Descargar '" + parsed.nombre + "' (" + parsed.resumenContenido + ")?";
    } else {
        self->estadoDescarga_ = EstadoDescargaPack::Error;
        self->mensajeEstado_  = ctxMem.excedioLimite
                                    ? "pack.json supera el limite de 16 KB."
                                    : "Error al leer pack.json (revisa Wi-Fi/HTTPS).";
    }
    LightLock_Unlock(&self->cerrojo_);
}

void GestorPacksSD::confirmarDescargaArchivos() {
    if (hiloDescarga_ != nullptr) {
        threadJoin(hiloDescarga_, U64_MAX);
        threadFree(hiloDescarga_);
        hiloDescarga_ = nullptr;
    }

    LightLock_Lock(&cerrojo_);
    if (!manifiesto_.valido) {
        LightLock_Unlock(&cerrojo_);
        return;
    }
    estadoDescarga_     = EstadoDescargaPack::DescargandoArchivos;
    archivoActual_      = 0;
    totalArchivos_      = static_cast<int>(manifiesto_.archivos.size());
    porcentajeArchivo_  = 0;
    cancelarSolicitado_ = false;
    mensajeEstado_      = "Descargando " + manifiesto_.nombre + "...";
    LightLock_Unlock(&cerrojo_);

    s32 prioMain = 0x30;
    svcGetThreadPriority(&prioMain, CUR_THREAD_HANDLE);
    hiloDescarga_ = threadCreate(&GestorPacksSD::hiloDescargarArchivos, this, 48 * 1024, prioMain + 3, -2, false);
}

void GestorPacksSD::hiloDescargarArchivos(void* arg) {
    auto* self = static_cast<GestorPacksSD*>(arg);
    if (self == nullptr) return;

    asegurarDirectoriosBase();
    const std::string carpetaPack = std::string(Constantes::RUTA_SD_PACKS) + "/" + self->manifiesto_.id;
    mkdir(carpetaPack.c_str(), 0777);
    mkdir((carpetaPack + "/audio").c_str(), 0777);
    mkdir((carpetaPack + "/sprites").c_str(), 0777);

    int descargadosOk = 0;
    for (std::size_t i = 0; i < self->manifiesto_.archivos.size(); ++i) {
        LightLock_Lock(&self->cerrojo_);
        const bool cancelar = self->cancelarSolicitado_;
        self->archivoActual_     = static_cast<int>(i + 1);
        self->porcentajeArchivo_ = 0;
        self->mensajeEstado_     = "Bajando " + self->manifiesto_.archivos[i].rutaRelativa;
        LightLock_Unlock(&self->cerrojo_);
        if (cancelar) break;

        const auto& item = self->manifiesto_.archivos[i];
        const std::string rutaFinal = carpetaPack + "/" + item.rutaRelativa;
        const std::string rutaTemp  = rutaFinal + ".tmp";

        FILE* f = std::fopen(rutaTemp.c_str(), "wb");
        if (f == nullptr) continue;

        CURL* curl = curl_easy_init();
        if (curl == nullptr) {
            std::fclose(f);
            std::remove(rutaTemp.c_str());
            continue;
        }

        ContextoEscrituraArchivo ctx{f, 0, false};
        curl_easy_setopt(curl, CURLOPT_URL, item.urlHttps.c_str());
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 3L);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);
        curl_easy_setopt(curl, CURLOPT_MAXFILESIZE_LARGE, MAXIMO_BYTES_ARCHIVO);
        curl_easy_setopt(curl, CURLOPT_USERAGENT, "Ajedrez3DS-Packs/1.0");
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
        curl_easy_setopt(curl, CURLOPT_CAINFO, Constantes::RUTA_ROMFS_CACERT);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, &GestorPacksSD::callbackArchivo);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &ctx);
        curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, &GestorPacksSD::callbackProgreso);
        curl_easy_setopt(curl, CURLOPT_XFERINFODATA, self);

        const CURLcode res = curl_easy_perform(curl);
        long codigoHttp = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &codigoHttp);
        curl_easy_cleanup(curl);
        std::fclose(f);

        if (res == CURLE_OK && codigoHttp >= 200 && codigoHttp < 300 && !ctx.excedioLimite && ctx.bytesEscritos > 0) {
            std::remove(rutaFinal.c_str());
            std::rename(rutaTemp.c_str(), rutaFinal.c_str());
            ++descargadosOk;
        } else {
            std::remove(rutaTemp.c_str());
        }
    }

    LightLock_Lock(&self->cerrojo_);
    if (self->cancelarSolicitado_) {
        self->estadoDescarga_ = EstadoDescargaPack::Inactivo;
        self->mensajeEstado_  = "Descarga cancelada por el usuario.";
    } else if (descargadosOk > 0) {
        self->estadoDescarga_ = EstadoDescargaPack::Completado;
        self->mensajeEstado_  = "Pack '" + self->manifiesto_.nombre + "' instalado (" +
                                std::to_string(descargadosOk) + " archivos)!";
    } else {
        self->estadoDescarga_ = EstadoDescargaPack::Error;
        self->mensajeEstado_  = "No se pudo descargar ningun archivo del pack.";
    }
    LightLock_Unlock(&self->cerrojo_);
}

EstadoDescargaPack GestorPacksSD::obtenerEstadoDescarga() const {
    LightLock_Lock(&cerrojo_);
    const auto e = estadoDescarga_;
    LightLock_Unlock(&cerrojo_);
    return e;
}

ManifiestoPackQR GestorPacksSD::obtenerManifiestoPendiente() const {
    LightLock_Lock(&cerrojo_);
    const auto m = manifiesto_;
    LightLock_Unlock(&cerrojo_);
    return m;
}

std::string GestorPacksSD::obtenerMensajeEstado() const {
    LightLock_Lock(&cerrojo_);
    const auto s = mensajeEstado_;
    LightLock_Unlock(&cerrojo_);
    return s;
}

void GestorPacksSD::obtenerProgreso(int& archivoActual, int& totalArchivos, int& porcentajeArchivo) const {
    LightLock_Lock(&cerrojo_);
    archivoActual     = archivoActual_;
    totalArchivos     = totalArchivos_;
    porcentajeArchivo = porcentajeArchivo_;
    LightLock_Unlock(&cerrojo_);
}

// ============================================================================
// Escaneo de contenido instalado en SD (Musica, SFX, Piezas, Cosmeticos, Bots)
// ============================================================================

std::vector<EntradaContenidoSD> GestorPacksSD::escanearMusicaEnSD() {
    std::vector<EntradaContenidoSD> lista;
    lista.push_back(EntradaContenidoSD{"Por defecto (romfs)", ""});

    DIR* dirPacks = opendir(Constantes::RUTA_SD_PACKS);
    if (dirPacks == nullptr) return lista;

    struct dirent* entPack = nullptr;
    while ((entPack = readdir(dirPacks)) != nullptr) {
        if (entPack->d_name[0] == '.') continue;
        const std::string nombrePack(entPack->d_name);
        const std::string subdirs[2] = {
            std::string(Constantes::RUTA_SD_PACKS) + "/" + nombrePack,
            std::string(Constantes::RUTA_SD_PACKS) + "/" + nombrePack + "/audio"
        };
        for (const auto& carpeta : subdirs) {
            DIR* d = opendir(carpeta.c_str());
            if (d == nullptr) continue;
            struct dirent* e = nullptr;
            while ((e = readdir(d)) != nullptr) {
                const std::string fname(e->d_name);
                if (fname.rfind("musica_", 0) == 0 && terminaCon(fname, ".wav")) {
                    lista.push_back(EntradaContenidoSD{nombrePack + ": " + fname, carpeta + "/" + fname});
                }
            }
            closedir(d);
        }
    }
    closedir(dirPacks);
    return lista;
}

std::vector<EntradaContenidoSD> GestorPacksSD::escanearPacksSfxEnSD() {
    std::vector<EntradaContenidoSD> lista;
    lista.push_back(EntradaContenidoSD{"Por defecto (romfs)", ""});

    DIR* dirPacks = opendir(Constantes::RUTA_SD_PACKS);
    if (dirPacks == nullptr) return lista;

    struct dirent* entPack = nullptr;
    while ((entPack = readdir(dirPacks)) != nullptr) {
        if (entPack->d_name[0] == '.') continue;
        const std::string nombrePack(entPack->d_name);
        const std::string rutaAudio = std::string(Constantes::RUTA_SD_PACKS) + "/" + nombrePack + "/audio";
        if (existeArchivo(rutaAudio + "/clic.wav") ||
            existeArchivo(rutaAudio + "/mover.wav") ||
            existeArchivo(rutaAudio + "/captura.wav")) {
            lista.push_back(EntradaContenidoSD{"Pack: " + nombrePack, nombrePack});
        }
    }
    closedir(dirPacks);
    return lista;
}

std::vector<EntradaContenidoSD> GestorPacksSD::escanearPiezasEnSD() {
    std::vector<EntradaContenidoSD> lista;
    lista.push_back(EntradaContenidoSD{"Por defecto (romfs)", ""});

    DIR* dirPacks = opendir(Constantes::RUTA_SD_PACKS);
    if (dirPacks == nullptr) return lista;

    struct dirent* entPack = nullptr;
    while ((entPack = readdir(dirPacks)) != nullptr) {
        if (entPack->d_name[0] == '.') continue;
        const std::string nombrePack(entPack->d_name);
        const std::string ruta1 = std::string(Constantes::RUTA_SD_PACKS) + "/" + nombrePack + "/sprites/piezas.t3x";
        const std::string ruta2 = std::string(Constantes::RUTA_SD_PACKS) + "/" + nombrePack + "/piezas.t3x";
        if (existeArchivo(ruta1))      lista.push_back(EntradaContenidoSD{"Piezas: " + nombrePack, ruta1});
        else if (existeArchivo(ruta2)) lista.push_back(EntradaContenidoSD{"Piezas: " + nombrePack, ruta2});
    }
    closedir(dirPacks);
    return lista;
}

std::vector<EntradaContenidoSD> GestorPacksSD::escanearCosmeticosEnSD() {
    std::vector<EntradaContenidoSD> lista;
    lista.push_back(EntradaContenidoSD{"Por defecto (romfs)", ""});

    DIR* dirPacks = opendir(Constantes::RUTA_SD_PACKS);
    if (dirPacks == nullptr) return lista;

    struct dirent* entPack = nullptr;
    while ((entPack = readdir(dirPacks)) != nullptr) {
        if (entPack->d_name[0] == '.') continue;
        const std::string nombrePack(entPack->d_name);
        const std::string ruta1 = std::string(Constantes::RUTA_SD_PACKS) + "/" + nombrePack + "/sprites/cosmeticos.t3x";
        const std::string ruta2 = std::string(Constantes::RUTA_SD_PACKS) + "/" + nombrePack + "/cosmeticos.t3x";
        if (existeArchivo(ruta1))      lista.push_back(EntradaContenidoSD{"Accesorios: " + nombrePack, ruta1});
        else if (existeArchivo(ruta2)) lista.push_back(EntradaContenidoSD{"Accesorios: " + nombrePack, ruta2});
    }
    closedir(dirPacks);
    return lista;
}

std::vector<EntradaContenidoSD> GestorPacksSD::escanearMenusEnSD() {
    std::vector<EntradaContenidoSD> lista;
    lista.push_back(EntradaContenidoSD{"Por defecto (romfs)", ""});

    DIR* dirPacks = opendir(Constantes::RUTA_SD_PACKS);
    if (dirPacks == nullptr) return lista;

    struct dirent* entPack = nullptr;
    while ((entPack = readdir(dirPacks)) != nullptr) {
        if (entPack->d_name[0] == '.') continue;
        const std::string nombrePack(entPack->d_name);
        const std::string ruta1 = std::string(Constantes::RUTA_SD_PACKS) + "/" + nombrePack + "/sprites/menu.t3x";
        const std::string ruta2 = std::string(Constantes::RUTA_SD_PACKS) + "/" + nombrePack + "/menu.t3x";
        if (existeArchivo(ruta1))      lista.push_back(EntradaContenidoSD{"Portada: " + nombrePack, ruta1});
        else if (existeArchivo(ruta2)) lista.push_back(EntradaContenidoSD{"Portada: " + nombrePack, ruta2});
    }
    closedir(dirPacks);
    return lista;
}

std::vector<BotPersonalizadoSD> GestorPacksSD::cargarBotsPersonalizados() {
    std::vector<BotPersonalizadoSD> lista;
    DIR* dir = opendir("sdmc:/3ds/chess_3ds/bots");
    if (dir == nullptr) return lista;

    struct dirent* ent = nullptr;
    while ((ent = readdir(dir)) != nullptr) {
        const std::string fname(ent->d_name);
        if (!terminaCon(fname, ".json")) continue;

        const std::string ruta = "sdmc:/3ds/chess_3ds/bots/" + fname;
        FILE* f = std::fopen(ruta.c_str(), "rb");
        if (f == nullptr) continue;

        std::fseek(f, 0, SEEK_END);
        const long tam = std::ftell(f);
        std::fseek(f, 0, SEEK_SET);
        if (tam > 0 && tam < 4096) {
            std::string contenido(static_cast<std::size_t>(tam), '\0');
            std::fread(&contenido[0], 1, static_cast<std::size_t>(tam), f);
            BotPersonalizadoSD bot;
            bot.id     = extraerCadenaJson(contenido, "id");
            bot.nombre = extraerCadenaJson(contenido, "nombre");
            bot.elo    = extraerEnteroJson(contenido, "elo", 1200);
            bot.skill  = extraerEnteroJson(contenido, "skill", 6);
            bot.avatar = extraerEnteroJson(contenido, "avatar", 0);
            bot.frase  = extraerCadenaJson(contenido, "frase");
            bot.foto   = extraerCadenaJson(contenido, "foto");
            if (!bot.nombre.empty()) {
                if (bot.skill < 0) bot.skill = 0;
                if (bot.skill > 20) bot.skill = 20;
                if (bot.avatar < 0 || bot.avatar > 4) bot.avatar = 0;
                if (bot.frase.empty()) bot.frase = "Buena jugada!";
                lista.push_back(bot);
            }
        }
        std::fclose(f);
    }
    closedir(dir);
    return lista;
}

std::vector<TemaPersonalizadoSD> GestorPacksSD::cargarTemasPersonalizados() {
    std::vector<TemaPersonalizadoSD> lista;
    DIR* dir = opendir("sdmc:/3ds/chess_3ds/temas");
    if (dir == nullptr) return lista;

    struct dirent* ent = nullptr;
    while ((ent = readdir(dir)) != nullptr) {
        const std::string fname(ent->d_name);
        if (!terminaCon(fname, ".json")) continue;

        const std::string ruta = "sdmc:/3ds/chess_3ds/temas/" + fname;
        FILE* f = std::fopen(ruta.c_str(), "rb");
        if (f == nullptr) continue;

        std::fseek(f, 0, SEEK_END);
        const long tam = std::ftell(f);
        std::fseek(f, 0, SEEK_SET);
        if (tam > 0 && tam < 4096) {
            std::string contenido(static_cast<std::size_t>(tam), '\0');
            std::fread(&contenido[0], 1, static_cast<std::size_t>(tam), f);
            TemaPersonalizadoSD tema;
            tema.id     = extraerCadenaJson(contenido, "id");
            tema.nombre = extraerCadenaJson(contenido, "nombre");
            if (!tema.nombre.empty() &&
                parsearColorHex(extraerCadenaJson(contenido, "clara"), tema.claraR, tema.claraG, tema.claraB) &&
                parsearColorHex(extraerCadenaJson(contenido, "oscura"), tema.oscuraR, tema.oscuraG, tema.oscuraB)) {
                lista.push_back(tema);
            }
        }
        std::fclose(f);
    }
    closedir(dir);
    return lista;
}

} // namespace Ajedrez3DS
