#include "oponentes/OponenteLichess.hpp"

#include "nucleo/Constantes.hpp"

#include <curl/curl.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <malloc.h>
#include <sys/stat.h>
#include <vector>

namespace Ajedrez3DS {

namespace {

constexpr uint32_t TAMANO_BUFER_SOC = 0x80000; // 512 KB alineados a 0x1000 para socInit

std::string extraerValorJson(const std::string& texto, const std::string& clave) {
    const std::string patron = "\"" + clave + "\"";
    std::size_t pos = texto.find(patron);
    if (pos == std::string::npos) return "";
    pos = texto.find(':', pos + patron.size());
    if (pos == std::string::npos) return "";
    pos = texto.find('"', pos + 1);
    if (pos == std::string::npos) return "";
    const std::size_t fin = texto.find('"', pos + 1);
    if (fin == std::string::npos) return "";
    return texto.substr(pos + 1, fin - pos - 1);
}

std::vector<std::string> dividirEspacios(const std::string& texto) {
    std::vector<std::string> resultado;
    std::size_t i = 0;
    while (i < texto.size()) {
        while (i < texto.size() && texto[i] == ' ') ++i;
        std::size_t fin = texto.find(' ', i);
        if (fin == std::string::npos) fin = texto.size();
        if (fin > i) resultado.push_back(texto.substr(i, fin - i));
        i = fin + 1;
    }
    return resultado;
}

bool estadoJsonIndicaFin(const std::string& estado) {
    return estado == "mate" || estado == "resign" || estado == "stalemate" ||
           estado == "timeout" || estado == "draw" || estado == "outoftime" ||
           estado == "aborted";
}

} // namespace

OponenteLichess::OponenteLichess() {
    LightLock_Init(&cerrojo_);
    LightLock_Init(&cerrojoColaPost_);
    LightEvent_Init(&eventoColaPost_, RESET_ONESHOT);
}

OponenteLichess::~OponenteLichess() {
    finalizarRed();
}

bool OponenteLichess::inicializarRedYToken() {
    // 1. Leer token personal de Lichess desde la tarjeta SD (nunca hardcodear credenciales)
    tokenBearer_.clear();
    FILE* archivoToken = std::fopen(Constantes::RUTA_SD_TOKEN_LICHESS, "r");
    if (archivoToken != nullptr) {
        char linea[256] = {0};
        if (std::fgets(linea, sizeof(linea), archivoToken) != nullptr) {
            tokenBearer_ = linea;
            while (!tokenBearer_.empty() &&
                   (tokenBearer_.back() == '\n' || tokenBearer_.back() == '\r' ||
                    tokenBearer_.back() == ' '  || tokenBearer_.back() == '\t')) {
                tokenBearer_.pop_back();
            }
        }
        std::fclose(archivoToken);
    }

    if (tokenBearer_.empty()) {
        LightLock_Lock(&cerrojo_);
        estadoConexion_ = EstadoConexionLichess::SinToken;
        mensajeEstado_  = "Falta sdmc:/3ds/chess_3ds/lichess_token.txt";
        LightLock_Unlock(&cerrojo_);
        return false;
    }

    // 2. Inicializar sockets nativos de 3DS (socInit) y libcurl con mbedTLS
    if (!redInicializada_) {
        buferSoc_ = static_cast<u32*>(memalign(0x1000, TAMANO_BUFER_SOC));
        if (buferSoc_ == nullptr) {
            LightLock_Lock(&cerrojo_);
            estadoConexion_ = EstadoConexionLichess::SinRed;
            mensajeEstado_  = "Sin memoria lineal para inicializar sockets (socInit).";
            LightLock_Unlock(&cerrojo_);
            return false;
        }

        if (R_FAILED(socInit(buferSoc_, TAMANO_BUFER_SOC))) {
            free(buferSoc_);
            buferSoc_ = nullptr;
            LightLock_Lock(&cerrojo_);
            estadoConexion_ = EstadoConexionLichess::SinRed;
            mensajeEstado_  = "Wi-Fi / sockets no disponibles en esta consola o emulador.";
            LightLock_Unlock(&cerrojo_);
            return false;
        }

        curl_global_init(CURL_GLOBAL_DEFAULT);
        redInicializada_ = true;
        iniciarHiloColaPost();
    }

    return true;
}

void OponenteLichess::finalizarRed() {
    detenerHiloActivo();
    detenerHiloColaPost();

    if (redInicializada_) {
        curl_global_cleanup();
        socExit();
        redInicializada_ = false;
    }
    if (buferSoc_ != nullptr) {
        free(buferSoc_);
        buferSoc_ = nullptr;
    }
}

void OponenteLichess::iniciarHiloColaPost() {
    if (hiloColaPost_ != nullptr) {
        return;
    }
    LightLock_Lock(&cerrojoColaPost_);
    detenerColaPost_     = false;
    indiceLecturaPost_   = 0;
    indiceEscrituraPost_ = 0;
    elementosColaPost_   = 0;
    LightLock_Unlock(&cerrojoColaPost_);

    s32 prioMain = 0x30;
    svcGetThreadPriority(&prioMain, CUR_THREAD_HANDLE);
    hiloColaPost_ = threadCreate(&OponenteLichess::hiloProcesadorColaPost,
                                 this,
                                 48 * 1024,
                                 prioMain + 3,
                                 -2,
                                 false);
}

void OponenteLichess::detenerHiloColaPost() {
    if (hiloColaPost_ == nullptr) {
        return;
    }
    LightLock_Lock(&cerrojoColaPost_);
    detenerColaPost_ = true;
    LightLock_Unlock(&cerrojoColaPost_);
    LightEvent_Signal(&eventoColaPost_);

    threadJoin(hiloColaPost_, U64_MAX);
    threadFree(hiloColaPost_);
    hiloColaPost_ = nullptr;
}

bool OponenteLichess::encolarAccionSaliente(TipoAccionSaliente tipo, const std::string& jugadaUCI) {
    const std::string gameId = obtenerIdPartida();
    if (!redInicializada_ || gameId.empty()) {
        return false;
    }
    if (hiloColaPost_ == nullptr) {
        iniciarHiloColaPost();
    }

    LightLock_Lock(&cerrojoColaPost_);
    if (elementosColaPost_ >= CAPACIDAD_COLA_POST) {
        LightLock_Unlock(&cerrojoColaPost_);
        return false;
    }

    AccionSalienteLichess& slot = colaPost_[indiceEscrituraPost_];
    slot.tipo = tipo;
    std::snprintf(slot.idPartida, sizeof(slot.idPartida), "%s", gameId.c_str());
    std::snprintf(slot.jugadaUCI, sizeof(slot.jugadaUCI), "%s", jugadaUCI.c_str());

    indiceEscrituraPost_ = (indiceEscrituraPost_ + 1) % CAPACIDAD_COLA_POST;
    ++elementosColaPost_;
    LightLock_Unlock(&cerrojoColaPost_);

    LightEvent_Signal(&eventoColaPost_);
    return true;
}

void OponenteLichess::hiloProcesadorColaPost(void* arg) {
    auto* self = static_cast<OponenteLichess*>(arg);
    if (self == nullptr) return;

    while (true) {
        AccionSalienteLichess accion{};
        bool tieneAccion = false;
        bool debeSalir   = false;

        LightLock_Lock(&self->cerrojoColaPost_);
        if (self->elementosColaPost_ > 0) {
            accion = self->colaPost_[self->indiceLecturaPost_];
            self->indiceLecturaPost_ = (self->indiceLecturaPost_ + 1) % CAPACIDAD_COLA_POST;
            --self->elementosColaPost_;
            tieneAccion = true;
        } else if (self->detenerColaPost_) {
            debeSalir = true;
        }
        LightLock_Unlock(&self->cerrojoColaPost_);

        if (debeSalir) {
            break;
        }
        if (!tieneAccion) {
            LightEvent_Wait(&self->eventoColaPost_);
            continue;
        }

        std::string resp;
        if (accion.tipo == TipoAccionSaliente::EnviarJugada) {
            const std::string url = std::string("https://lichess.org/api/board/game/") +
                                    accion.idPartida + "/move/" + accion.jugadaUCI;
            const bool ok = self->ejecutarPeticionPostSimple(url, "", resp);
            if (!ok) {
                LightLock_Lock(&self->cerrojo_);
                self->mensajeEstado_ = "Error enviando jugada a Lichess.";
                LightLock_Unlock(&self->cerrojo_);
            }
        } else if (accion.tipo == TipoAccionSaliente::Rendirse) {
            const std::string url = std::string("https://lichess.org/api/board/game/") +
                                    accion.idPartida + "/resign";
            const bool ok = self->ejecutarPeticionPostSimple(url, "", resp);
            if (ok) {
                LightLock_Lock(&self->cerrojo_);
                self->partidaFinalizadaServidor_ = true;
                self->estadoConexion_            = EstadoConexionLichess::PartidaFinalizada;
                self->mensajeEstado_             = "Rendicion confirmada por Lichess.";
                LightLock_Unlock(&self->cerrojo_);
            }
        } else if (accion.tipo == TipoAccionSaliente::OfrecerTablas) {
            const std::string url = std::string("https://lichess.org/api/board/game/") +
                                    accion.idPartida + "/draw/yes";
            const bool ok = self->ejecutarPeticionPostSimple(url, "", resp);
            LightLock_Lock(&self->cerrojo_);
            self->mensajeEstado_ = ok ? "Oferta/aceptacion de tablas enviada."
                                      : "No se pudo enviar oferta de tablas.";
            LightLock_Unlock(&self->cerrojo_);
        }
    }
}

void OponenteLichess::detenerHiloActivo() {
    LightLock_Lock(&cerrojo_);
    cancelarHilo_ = true;
    LightLock_Unlock(&cerrojo_);

    if (hiloRed_ != nullptr) {
        threadJoin(hiloRed_, U64_MAX);
        threadFree(hiloRed_);
        hiloRed_ = nullptr;
    }

    LightLock_Lock(&cerrojo_);
    cancelarHilo_ = false;
    LightLock_Unlock(&cerrojo_);
}

size_t OponenteLichess::callbackEscrituraString(void* ptr, size_t size, size_t nmemb, void* userdata) {
    const size_t total = size * nmemb;
    auto* destino = static_cast<std::string*>(userdata);
    if (destino != nullptr && ptr != nullptr) {
        destino->append(static_cast<const char*>(ptr), total);
    }
    return total;
}

int OponenteLichess::callbackProgresoCancelacion(void* clientp, int64_t, int64_t, int64_t, int64_t) {
    auto* self = static_cast<OponenteLichess*>(clientp);
    if (self == nullptr) return 0;
    LightLock_Lock(&self->cerrojo_);
    const bool cancelar = self->cancelarHilo_;
    LightLock_Unlock(&self->cerrojo_);
    return cancelar ? 1 : 0; // Devolver != 0 aborta curl_easy_perform limpiamente
}

size_t OponenteLichess::callbackStreamNDJSON(void* ptr, size_t size, size_t nmemb, void* userdata) {
    const size_t total = size * nmemb;
    auto* self = static_cast<OponenteLichess*>(userdata);
    if (self == nullptr || ptr == nullptr) return 0;

    self->buferLineaParcial_.append(static_cast<const char*>(ptr), total);

    std::size_t posSalto = 0;
    while ((posSalto = self->buferLineaParcial_.find('\n')) != std::string::npos) {
        std::string linea = self->buferLineaParcial_.substr(0, posSalto);
        self->buferLineaParcial_.erase(0, posSalto + 1);
        if (!linea.empty() && linea.back() == '\r') linea.pop_back();
        if (!linea.empty()) {
            self->procesarLineaNDJSON(linea);
        }
    }
    return total;
}

void OponenteLichess::procesarLineaNDJSON(const std::string& lineaJson) {
    const std::string tipo   = extraerValorJson(lineaJson, "type");
    const std::string moves  = extraerValorJson(lineaJson, "moves");
    const std::string status = extraerValorJson(lineaJson, "status");

    LightLock_Lock(&cerrojo_);

    if (tipo == "gameFull") {
        // Determinar si somos Blancas o Negras comparando con nuestro usuario de Lichess
        const std::string idJuego = extraerValorJson(lineaJson, "id");
        if (!idJuego.empty()) {
            idPartidaActual_ = idJuego;
        }
        const std::size_t posWhite = lineaJson.find("\"white\"");
        const std::size_t posBlack = lineaJson.find("\"black\"");
        if (posWhite != std::string::npos && posBlack != std::string::npos && !nombreUsuario_.empty()) {
            const std::size_t posUsr = lineaJson.find(nombreUsuario_, posWhite);
            if (posUsr != std::string::npos && posUsr < posBlack) {
                colorJugadorLocal_ = ColorPieza::Blancas;
            } else {
                colorJugadorLocal_ = ColorPieza::Negras;
            }
        }
        estadoConexion_ = EstadoConexionLichess::EnPartidaEnLinea;
        mensajeEstado_  = "Partida conectada en Lichess (Fair Play activo).";
    }

    if (!moves.empty()) {
        std::vector<std::string> lista = dividirEspacios(moves);
        if (lista.size() > cantidadJugadasProcesadas_) {
            const std::string ultima = lista.back();
            // Jugada impar (indice 0,2,4...) pertenece a Blancas; par (1,3,5...) a Negras
            const bool fueBlancas = ((lista.size() - 1) % 2) == 0;
            const ColorPieza bandoMovio = fueBlancas ? ColorPieza::Blancas : ColorPieza::Negras;
            cantidadJugadasProcesadas_  = lista.size();

            if (bandoMovio != colorJugadorLocal_) {
                jugadaPendienteRivalUCI_ = ultima;
                esperandoRival_          = false;
            }
        }
    }

    if (estadoJsonIndicaFin(status)) {
        partidaFinalizadaServidor_ = true;
        estadoConexion_            = EstadoConexionLichess::PartidaFinalizada;
        mensajeEstado_             = "Partida finalizada en Lichess (" + status + "). Analisis habilitado.";
    }

    LightLock_Unlock(&cerrojo_);
}

void OponenteLichess::validarCuentaAsincrona() {
    guardarTokenSiValido_ = false;
    if (!inicializarRedYToken()) {
        return;
    }
    detenerHiloActivo();

    LightLock_Lock(&cerrojo_);
    estadoConexion_ = EstadoConexionLichess::ValidandoCuenta;
    mensajeEstado_  = "Conectando con https://lichess.org/api/account ...";
    LightLock_Unlock(&cerrojo_);

    s32 prioMain = 0x30;
    svcGetThreadPriority(&prioMain, CUR_THREAD_HANDLE);
    hiloRed_ = threadCreate(&OponenteLichess::hiloValidacionCuenta, this, 48 * 1024, prioMain + 2, -2, false);
}

void OponenteLichess::validarYGuardarTokenAsincrono(const std::string& tokenCandidato) {
    std::string limpio = tokenCandidato;
    while (!limpio.empty() && (limpio.back() == '\n' || limpio.back() == '\r' || limpio.back() == ' ' || limpio.back() == '\t')) {
        limpio.pop_back();
    }
    while (!limpio.empty() && (limpio.front() == ' ' || limpio.front() == '\t')) {
        limpio.erase(0, 1);
    }

    if (limpio.empty()) {
        LightLock_Lock(&cerrojo_);
        estadoConexion_ = EstadoConexionLichess::SinToken;
        mensajeEstado_  = "Token vacio. Introduce un token lip_... valido.";
        LightLock_Unlock(&cerrojo_);
        return;
    }

    detenerHiloActivo();

    // Asegurar sockets inicializados antes de validar el token candidato
    if (!redInicializada_) {
        buferSoc_ = static_cast<u32*>(memalign(0x1000, TAMANO_BUFER_SOC));
        if (buferSoc_ == nullptr || R_FAILED(socInit(buferSoc_, TAMANO_BUFER_SOC))) {
            if (buferSoc_ != nullptr) { free(buferSoc_); buferSoc_ = nullptr; }
            LightLock_Lock(&cerrojo_);
            estadoConexion_ = EstadoConexionLichess::SinRed;
            mensajeEstado_  = "Wi-Fi / sockets no disponibles en esta consola.";
            LightLock_Unlock(&cerrojo_);
            return;
        }
        curl_global_init(CURL_GLOBAL_DEFAULT);
        redInicializada_ = true;
        iniciarHiloColaPost();
    }

    tokenBearer_          = limpio;
    guardarTokenSiValido_ = true;

    LightLock_Lock(&cerrojo_);
    estadoConexion_ = EstadoConexionLichess::ValidandoCuenta;
    mensajeEstado_  = "Validando token en https://lichess.org/api/account...";
    LightLock_Unlock(&cerrojo_);

    s32 prioMain = 0x30;
    svcGetThreadPriority(&prioMain, CUR_THREAD_HANDLE);
    hiloRed_ = threadCreate(&OponenteLichess::hiloValidacionCuenta, this, 48 * 1024, prioMain + 2, -2, false);
}

void OponenteLichess::hiloValidacionCuenta(void* arg) {
    auto* self = static_cast<OponenteLichess*>(arg);
    if (self == nullptr) return;

    CURL* curl = curl_easy_init();
    if (curl == nullptr) return;

    std::string respuesta;
    struct curl_slist* cabeceras = nullptr;
    const std::string authHeader = "Authorization: Bearer " + self->tokenBearer_;
    cabeceras = curl_slist_append(cabeceras, authHeader.c_str());

    curl_easy_setopt(curl, CURLOPT_URL, "https://lichess.org/api/account");
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, cabeceras);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, &OponenteLichess::callbackEscrituraString);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &respuesta);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 12L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "Ajedrez3DS/1.0");
    // Verificacion TLS real usando el bundle CA empaquetado en romfs (ISRG Root X1)
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(curl, CURLOPT_CAINFO, Constantes::RUTA_ROMFS_CACERT);

    const CURLcode res = curl_easy_perform(curl);
    long codigoHttp = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &codigoHttp);

    curl_slist_free_all(cabeceras);
    curl_easy_cleanup(curl);

    LightLock_Lock(&self->cerrojo_);
    if (res == CURLE_OK && codigoHttp == 200) {
        self->nombreUsuario_  = extraerValorJson(respuesta, "username");
        self->estadoConexion_ = EstadoConexionLichess::CuentaLista;
        if (self->guardarTokenSiValido_) {
            mkdir("sdmc:/3ds", 0777);
            mkdir(Constantes::RUTA_SD_RAIZ, 0777);
            FILE* f = std::fopen(Constantes::RUTA_SD_TOKEN_LICHESS, "w");
            if (f != nullptr) {
                std::fprintf(f, "%s\n", self->tokenBearer_.c_str());
                std::fclose(f);
            }
            self->guardarTokenSiValido_ = false;
        }
        self->mensajeEstado_  = "Conectado como " + self->nombreUsuario_ + " (Fair Play listo).";
    } else {
        if (self->guardarTokenSiValido_) {
            self->tokenBearer_.clear();
            self->guardarTokenSiValido_ = false;
        }
        self->estadoConexion_ = EstadoConexionLichess::ErrorConexion;
        self->mensajeEstado_  = (codigoHttp == 401)
                                    ? "Token rechazado (401). Verifica permiso board:play."
                                    : "No se pudo conectar con Lichess (revisa Wi-Fi).";
    }
    LightLock_Unlock(&self->cerrojo_);
}

void OponenteLichess::buscarPartidaAsincrona(RitmoLichessBoardAPI ritmo) {
    if (!inicializarRedYToken()) {
        return;
    }
    detenerHiloActivo();

    LightLock_Lock(&cerrojo_);
    ritmoSolicitado_           = ritmo;
    estadoConexion_            = EstadoConexionLichess::BuscandoPartida;
    mensajeEstado_             = "Buscando rival en Lichess Board API...";
    idPartidaActual_.clear();
    jugadaPendienteRivalUCI_.clear();
    cantidadJugadasProcesadas_ = 0;
    partidaFinalizadaServidor_ = false;
    LightLock_Unlock(&cerrojo_);

    s32 prioMain = 0x30;
    svcGetThreadPriority(&prioMain, CUR_THREAD_HANDLE);
    hiloRed_ = threadCreate(&OponenteLichess::hiloBusquedaYStream, this, 64 * 1024, prioMain + 2, -2, false);
}

void OponenteLichess::hiloBusquedaYStream(void* arg) {
    auto* self = static_cast<OponenteLichess*>(arg);
    if (self == nullptr) return;

    // 1. Lanzar POST /api/board/seek (ritmos soportados por Board API: Rapida, Clasica o Correspondencia)
    std::string formulario = "rated=false&variant=standard&time=10&increment=0";
    if (self->ritmoSolicitado_ == RitmoLichessBoardAPI::Rapida15Mas10) {
        formulario = "rated=false&variant=standard&time=15&increment=10";
    } else if (self->ritmoSolicitado_ == RitmoLichessBoardAPI::Clasica30Mas0) {
        formulario = "rated=false&variant=standard&time=30&increment=0";
    } else if (self->ritmoSolicitado_ == RitmoLichessBoardAPI::Correspondencia3Dias) {
        formulario = "rated=false&variant=standard&days=3";
    }

    std::string respSeek;
    self->ejecutarPeticionPostSimple("https://lichess.org/api/board/seek", formulario, respSeek);

    // 2. Consultar partida activa en GET /api/account/playing para obtener el gameId asignado
    CURL* curl = curl_easy_init();
    if (curl == nullptr) return;

    std::string respPlaying;
    struct curl_slist* cabeceras = nullptr;
    const std::string authHeader = "Authorization: Bearer " + self->tokenBearer_;
    cabeceras = curl_slist_append(cabeceras, authHeader.c_str());

    curl_easy_setopt(curl, CURLOPT_URL, "https://lichess.org/api/account/playing");
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, cabeceras);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, &OponenteLichess::callbackEscrituraString);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &respPlaying);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 12L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(curl, CURLOPT_CAINFO, Constantes::RUTA_ROMFS_CACERT);

    const CURLcode resPlaying = curl_easy_perform(curl);
    const std::string gameId  = (resPlaying == CURLE_OK) ? extraerValorJson(respPlaying, "gameId") : "";

    if (gameId.empty()) {
        curl_slist_free_all(cabeceras);
        curl_easy_cleanup(curl);
        LightLock_Lock(&self->cerrojo_);
        self->estadoConexion_ = EstadoConexionLichess::ErrorConexion;
        self->mensajeEstado_  = "No se encontro partida activa en Lichess.";
        LightLock_Unlock(&self->cerrojo_);
        return;
    }

    LightLock_Lock(&self->cerrojo_);
    self->idPartidaActual_ = gameId;
    self->estadoConexion_  = EstadoConexionLichess::EnPartidaEnLinea;
    self->mensajeEstado_   = "Partida " + gameId + " en curso (Fair Play activo).";
    LightLock_Unlock(&self->cerrojo_);

    // 3. Abrir stream NDJSON persistente GET /api/board/game/stream/{gameId}
    const std::string urlStream = "https://lichess.org/api/board/game/stream/" + gameId;
    curl_easy_reset(curl);
    curl_easy_setopt(curl, CURLOPT_URL, urlStream.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, cabeceras);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, &OponenteLichess::callbackStreamNDJSON);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, self);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, &OponenteLichess::callbackProgresoCancelacion);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, self);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(curl, CURLOPT_CAINFO, Constantes::RUTA_ROMFS_CACERT);

    curl_easy_perform(curl);

    curl_slist_free_all(cabeceras);
    curl_easy_cleanup(curl);
}

bool OponenteLichess::ejecutarPeticionPostSimple(const std::string& url,
                                                 const std::string& cuerpoFormulario,
                                                 std::string& respuestaSalida) {
    if (!redInicializada_ || tokenBearer_.empty()) {
        return false;
    }

    CURL* curl = curl_easy_init();
    if (curl == nullptr) {
        return false;
    }

    struct curl_slist* cabeceras = nullptr;
    const std::string authHeader = "Authorization: Bearer " + tokenBearer_;
    cabeceras = curl_slist_append(cabeceras, authHeader.c_str());

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, cuerpoFormulario.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, cabeceras);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, &OponenteLichess::callbackEscrituraString);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &respuestaSalida);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(curl, CURLOPT_CAINFO, Constantes::RUTA_ROMFS_CACERT);

    const CURLcode res = curl_easy_perform(curl);
    long codigo = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &codigo);

    curl_slist_free_all(cabeceras);
    curl_easy_cleanup(curl);
    return (res == CURLE_OK && codigo >= 200 && codigo < 300);
}

bool OponenteLichess::enviarJugadaLocal(const std::string& jugadaUCI) {
    if (jugadaUCI.empty()) {
        return false;
    }
    return encolarAccionSaliente(TipoAccionSaliente::EnviarJugada, jugadaUCI);
}

bool OponenteLichess::rendirseEnLinea() {
    return encolarAccionSaliente(TipoAccionSaliente::Rendirse, "");
}

bool OponenteLichess::ofrecerOAceptarTablas() {
    return encolarAccionSaliente(TipoAccionSaliente::OfrecerTablas, "");
}

void OponenteLichess::solicitarJugada(const std::string& /*notacionFen*/,
                                      const Tablero& /*tableroActual*/) {
    LightLock_Lock(&cerrojo_);
    esperandoRival_ = true;
    LightLock_Unlock(&cerrojo_);
}

bool OponenteLichess::estaPensando() const {
    LightLock_Lock(&cerrojo_);
    const bool pensando = esperandoRival_ && jugadaPendienteRivalUCI_.empty();
    LightLock_Unlock(&cerrojo_);
    return pensando;
}

bool OponenteLichess::tieneJugadaLista() const {
    LightLock_Lock(&cerrojo_);
    const bool lista = !jugadaPendienteRivalUCI_.empty();
    LightLock_Unlock(&cerrojo_);
    return lista;
}

std::string OponenteLichess::obtenerJugadaUCI() {
    LightLock_Lock(&cerrojo_);
    std::string jugada = jugadaPendienteRivalUCI_;
    jugadaPendienteRivalUCI_.clear();
    esperandoRival_ = false;
    LightLock_Unlock(&cerrojo_);
    return jugada;
}

void OponenteLichess::cancelarBusqueda() {
    detenerHiloActivo();
}

const char* OponenteLichess::obtenerNombre() const {
    // Bufer fijo en miembro (nunca se realoca) protegido al escribirse bajo cerrojo_
    return nombreRivalSeguro_;
}

EstadoConexionLichess OponenteLichess::obtenerEstadoConexion() const {
    LightLock_Lock(&cerrojo_);
    const auto estado = estadoConexion_;
    LightLock_Unlock(&cerrojo_);
    return estado;
}

std::string OponenteLichess::obtenerNombreUsuario() const {
    LightLock_Lock(&cerrojo_);
    const std::string u = nombreUsuario_;
    LightLock_Unlock(&cerrojo_);
    return u;
}

std::string OponenteLichess::obtenerMensajeEstado() const {
    LightLock_Lock(&cerrojo_);
    const std::string m = mensajeEstado_;
    LightLock_Unlock(&cerrojo_);
    return m;
}

std::string OponenteLichess::obtenerIdPartida() const {
    LightLock_Lock(&cerrojo_);
    const std::string id = idPartidaActual_;
    LightLock_Unlock(&cerrojo_);
    return id;
}

ColorPieza OponenteLichess::obtenerColorJugadorLocal() const {
    LightLock_Lock(&cerrojo_);
    const ColorPieza c = colorJugadorLocal_;
    LightLock_Unlock(&cerrojo_);
    return c;
}

bool OponenteLichess::estaPartidaFinalizadaEnServidor() const {
    LightLock_Lock(&cerrojo_);
    const bool fin = partidaFinalizadaServidor_;
    LightLock_Unlock(&cerrojo_);
    return fin;
}

} // namespace Ajedrez3DS
