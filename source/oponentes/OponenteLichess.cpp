#include "oponentes/OponenteLichess.hpp"

#include "nucleo/Constantes.hpp"

#include <3ds.h>
#include <cerrno>
#include <curl/curl.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <malloc.h>
#include <sys/stat.h>
#include <vector>

namespace Ajedrez3DS {

namespace {

constexpr uint32_t TAMANO_BUFER_SOC = 0x100000; // 1 MB alineado a 0x1000 para socInit (stream + POST simultaneos)

/**
 * @brief Configura opciones HTTPS/TLS comunes para todas las peticiones a lichess.org en 3DS.
 *        Fuerza IPv4 (evita timeouts DNS IPv6 en soc:u), TCP_NODELAY (sin retardo de Nagle),
 *        HTTP/1.1 (streaming limpio en mbedTLS) y CURLOPT_NOSIGNAL=1 (multihilo seguro).
 */
void configurarOpcionesHttpsComunes(CURL* curl, bool verificarCertificado) {
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_IPRESOLVE, CURL_IPRESOLVE_V4);
    curl_easy_setopt(curl, CURLOPT_TCP_NODELAY, 1L);
    curl_easy_setopt(curl, CURLOPT_HTTP_VERSION, CURL_HTTP_VERSION_1_1);
    curl_easy_setopt(curl, CURLOPT_DNS_CACHE_TIMEOUT, 300L);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 8L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "Ajedrez3DS/1.0");
    if (verificarCertificado) {
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
        curl_easy_setopt(curl, CURLOPT_CAINFO, Constantes::RUTA_ROMFS_CACERT);
    } else {
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
        curl_easy_setopt(curl, CURLOPT_CAINFO, nullptr);
    }
}

constexpr std::size_t PILA_HILO_RED_LICHESS = 128 * 1024; // 128 KB seguros para mbedTLS + libcurl

/**
 * @brief Crea un hilo de red en Core 2 o Core 1 (New 3DS) / Core 1 (Old 3DS) con fallback a Core 0,
 *        evitando que el bucle grafico a 60 FPS en Core 0 estrangule a libcurl/mbedTLS y separando
 *        hiloRed_ (Core 2) de hiloColaPost_ (Core 1) para evitar contencion en handshakes TLS.
 */
Thread crearHiloRedOptimo(ThreadFunc funcion,
                          void* arg,
                          std::size_t pilaBytes,
                          s32 prioOffset,
                          bool preferirCore1EnNew3DS = false) {
    bool esNew3DS = false;
    APT_CheckNew3DS(&esNew3DS);
    s32 prioMain = 0x30;
    svcGetThreadPriority(&prioMain, CUR_THREAD_HANDLE);
    const s32 prio = prioMain + prioOffset;
    const int nucleoPreferido = esNew3DS ? (preferirCore1EnNew3DS ? 1 : 2) : 1;

    Thread h = threadCreate(funcion, arg, pilaBytes, prio, nucleoPreferido, false);
    if (h == nullptr && esNew3DS) {
        const int nucleoAlterno = preferirCore1EnNew3DS ? 2 : 1;
        h = threadCreate(funcion, arg, pilaBytes, prio, nucleoAlterno, false);
    }
    if (h == nullptr) {
        h = threadCreate(funcion, arg, pilaBytes, prio, -2, false);
    }
    return h;
}

/**
 * @brief Ejecuta curl_easy_perform con verificacion TLS estricta primero; si mbedTLS
 *        rechaza el certificado (ej. reloj RTC desfasado en consola/emulador), reintenta
 *        sobre el mismo canal cifrado TLS tolerando la verificacion de CA.
 */
CURLcode ejecutarCurlConRespaldoTls(CURL* curl, std::string* buferRespuesta, bool* usoRespaldoTls = nullptr) {
    if (usoRespaldoTls != nullptr) {
        *usoRespaldoTls = false;
    }
    configurarOpcionesHttpsComunes(curl, true);
    CURLcode res = curl_easy_perform(curl);
    if (res == CURLE_PEER_FAILED_VERIFICATION ||
        res == CURLE_SSL_CACERT_BADFILE ||
        res == CURLE_SSL_CONNECT_ERROR) {
        if (buferRespuesta != nullptr) {
            buferRespuesta->clear();
        }
        configurarOpcionesHttpsComunes(curl, false);
        res = curl_easy_perform(curl);
        if (usoRespaldoTls != nullptr) {
            *usoRespaldoTls = true;
        }
    }
    return res;
}

std::string formatearErrorCurl(const char* rutaEndpoint, CURLcode res, long codigoHttp) {
    char bufer[192];
    if (res != CURLE_OK) {
        std::snprintf(bufer, sizeof(bufer), "%s: CURL %d (%s) HTTP %ld",
                      rutaEndpoint, static_cast<int>(res), curl_easy_strerror(res), codigoHttp);
    } else if (codigoHttp == 401) {
        std::snprintf(bufer, sizeof(bufer), "%s: HTTP 401 Token rechazado (revisa board:play)", rutaEndpoint);
    } else if (codigoHttp == 403) {
        std::snprintf(bufer, sizeof(bufer), "%s: HTTP 403 Permiso denegado (revisa board:play)", rutaEndpoint);
    } else {
        std::snprintf(bufer, sizeof(bufer), "%s: HTTP %ld (respuesta no valida)", rutaEndpoint, codigoHttp);
    }
    return std::string(bufer);
}

std::string limpiarTokenCrudo(const std::string& entrada) {
    std::string limpio = entrada;
    while (!limpio.empty() &&
           (limpio.back() == '\n' || limpio.back() == '\r' ||
            limpio.back() == ' '  || limpio.back() == '\t')) {
        limpio.pop_back();
    }
    while (!limpio.empty() &&
           (limpio.front() == '\n' || limpio.front() == '\r' ||
            limpio.front() == ' '  || limpio.front() == '\t')) {
        limpio.erase(0, 1);
    }
    return limpio;
}

bool asegurarDirectoriosSD(std::string& errorSalida) {
    if (mkdir("sdmc:/3ds", 0777) != 0 && errno != EEXIST) {
        errorSalida = std::string("Error creando sdmc:/3ds: ") + std::strerror(errno);
        return false;
    }
    if (mkdir(Constantes::RUTA_SD_RAIZ, 0777) != 0 && errno != EEXIST) {
        errorSalida = std::string("Error creando sdmc:/3ds/chess_3ds: ") + std::strerror(errno);
        return false;
    }
    return true;
}

std::string extraerValorJson(const std::string& texto, const std::string& clave) {
    const std::string patron = "\"" + clave + "\"";
    std::size_t pos = texto.find(patron);
    if (pos == std::string::npos) return "";
    pos = texto.find(':', pos + patron.size());
    if (pos == std::string::npos) return "";
    ++pos;
    while (pos < texto.size() && (texto[pos] == ' ' || texto[pos] == '\t')) ++pos;
    if (pos >= texto.size() || texto[pos] != '"') return "";
    const std::size_t fin = texto.find('"', pos + 1);
    if (fin == std::string::npos) return "";
    return texto.substr(pos + 1, fin - pos - 1);
}

int extraerEnteroJson(const std::string& texto, const std::string& clave) {
    const std::string patron = "\"" + clave + "\"";
    std::size_t pos = texto.find(patron);
    if (pos == std::string::npos) return -1;
    pos = texto.find(':', pos + patron.size());
    if (pos == std::string::npos) return -1;
    ++pos;
    while (pos < texto.size() && (texto[pos] == ' ' || texto[pos] == '\t')) ++pos;
    if (pos >= texto.size() || (texto[pos] < '0' || texto[pos] > '9')) return -1;
    return std::atoi(texto.c_str() + pos);
}

std::string extraerObjetoJson(const std::string& texto, const std::string& clave) {
    const std::string patron = "\"" + clave + "\"";
    std::size_t pos = texto.find(patron);
    if (pos == std::string::npos) return "";
    pos = texto.find('{', pos + patron.size());
    if (pos == std::string::npos) return "";
    int profundidad = 0;
    bool enCadena = false;
    for (std::size_t i = pos; i < texto.size(); ++i) {
        const char c = texto[i];
        if (c == '"' && (i == 0 || texto[i - 1] != '\\')) {
            enCadena = !enCadena;
        } else if (!enCadena) {
            if (c == '{') ++profundidad;
            else if (c == '}') {
                --profundidad;
                if (profundidad == 0) {
                    return texto.substr(pos, i - pos + 1);
                }
            }
        }
    }
    return "";
}

void parsearJugadorLichess(const std::string& bloqueJugador,
                           const char* nombrePorDefecto,
                           std::string& nombreSalida,
                           std::string& eloSalida) {
    const int aiLevel = extraerEnteroJson(bloqueJugador, "aiLevel");
    if (aiLevel >= 1) {
        nombreSalida = "Stockfish Nv." + std::to_string(aiLevel);
        eloSalida    = "IA";
        return;
    }
    std::string nombre = extraerValorJson(bloqueJugador, "name");
    if (nombre.empty()) {
        nombre = extraerValorJson(bloqueJugador, "id");
    }
    nombreSalida = nombre.empty() ? std::string(nombrePorDefecto) : nombre;

    const int rating = extraerEnteroJson(bloqueJugador, "rating");
    eloSalida = (rating > 0) ? std::to_string(rating) : "----";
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

/**
 * @brief Valida y normaliza una jugada UCI estricta: [a-h][1-8][a-h][1-8][qrbn]? en minusculas.
 */
bool normalizarYValidarUCI(const std::string& entrada, std::string& salida) {
    salida.clear();
    if (entrada.size() != 4 && entrada.size() != 5) {
        return false;
    }
    auto aMin = [](char c) -> char {
        return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
    };
    const char c0 = aMin(entrada[0]);
    const char c1 = entrada[1];
    const char c2 = aMin(entrada[2]);
    const char c3 = entrada[3];
    if (c0 < 'a' || c0 > 'h' || c1 < '1' || c1 > '8' ||
        c2 < 'a' || c2 > 'h' || c3 < '1' || c3 > '8') {
        return false;
    }
    salida.push_back(c0);
    salida.push_back(c1);
    salida.push_back(c2);
    salida.push_back(c3);
    if (entrada.size() == 5) {
        const char p = aMin(entrada[4]);
        if (p != 'q' && p != 'r' && p != 'b' && p != 'n') {
            return false;
        }
        salida.push_back(p);
    }
    return true;
}

} // namespace

OponenteLichess::OponenteLichess() {
    LightLock_Init(&cerrojo_);
    LightLock_Init(&cerrojoColaPost_);
}

OponenteLichess::~OponenteLichess() {
    finalizarRed();
}

bool OponenteLichess::inicializarRedYToken() {
    // 1. Leer token personal de Lichess desde la tarjeta SD (sesion persistente automatica)
    tokenBearer_.clear();
    FILE* archivoToken = std::fopen(Constantes::RUTA_SD_TOKEN_LICHESS, "r");
    if (archivoToken != nullptr) {
        char linea[256] = {0};
        if (std::fgets(linea, sizeof(linea), archivoToken) != nullptr) {
            tokenBearer_ = limpiarTokenCrudo(linea);
        }
        std::fclose(archivoToken);
    }

    if (tokenBearer_.empty() || tokenBearer_.rfind("lip_", 0) != 0) {
        tokenBearer_.clear();
        LightLock_Lock(&cerrojo_);
        estadoConexion_ = EstadoConexionLichess::SinToken;
        mensajeEstado_  = "Sin sesion. Introduce o escanea tu token lip_...";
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

        const Result resSoc = socInit(buferSoc_, TAMANO_BUFER_SOC);
        if (R_FAILED(resSoc)) {
            free(buferSoc_);
            buferSoc_ = nullptr;
            char msgSoc[128];
            std::snprintf(msgSoc, sizeof(msgSoc), "socInit fallo (Result 0x%08lX) en /api/account",
                          static_cast<unsigned long>(resSoc));
            LightLock_Lock(&cerrojo_);
            estadoConexion_ = EstadoConexionLichess::SinRed;
            mensajeEstado_  = msgSoc;
            LightLock_Unlock(&cerrojo_);
            return false;
        }

        const CURLcode resGlobal = curl_global_init(CURL_GLOBAL_DEFAULT);
        if (resGlobal != CURLE_OK) {
            socExit();
            free(buferSoc_);
            buferSoc_ = nullptr;
            char msgCurl[128];
            std::snprintf(msgCurl, sizeof(msgCurl), "curl_global_init fallo: CURL %d (%s)",
                          static_cast<int>(resGlobal), curl_easy_strerror(resGlobal));
            LightLock_Lock(&cerrojo_);
            estadoConexion_ = EstadoConexionLichess::ErrorConexion;
            mensajeEstado_  = msgCurl;
            LightLock_Unlock(&cerrojo_);
            return false;
        }
        redInicializada_ = true;
    }

    return true;
}

void OponenteLichess::detenerPartidaActiva() {
    // Unico hilo de red (hiloRed_ con curl_multi): basta un solo threadJoin + threadFree
    detenerHiloActivo();
    limpiarColaPost();
}

void OponenteLichess::finalizarRed() {
    detenerPartidaActiva();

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

void OponenteLichess::limpiarColaPost() {
    LightLock_Lock(&cerrojoColaPost_);
    indiceLecturaPost_   = 0;
    indiceEscrituraPost_ = 0;
    elementosColaPost_   = 0;
    LightLock_Unlock(&cerrojoColaPost_);
}

bool OponenteLichess::encolarAccionSaliente(TipoAccionSaliente tipo,
                                            const std::string& jugadaUCI,
                                            const std::string& textoChat) {
    const std::string gameId = obtenerIdPartida();
    if (!redInicializada_ || gameId.empty()) {
        return false;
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
    std::snprintf(slot.textoChat, sizeof(slot.textoChat), "%s", textoChat.c_str());

    indiceEscrituraPost_ = (indiceEscrituraPost_ + 1) % CAPACIDAD_COLA_POST;
    ++elementosColaPost_;
    LightLock_Unlock(&cerrojoColaPost_);
    return true;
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
        // Ignorar por completo lineas vacias o solo espacios (keep-alive NDJSON de Lichess)
        while (!linea.empty() && (linea.back() == '\r' || linea.back() == ' ' || linea.back() == '\t')) {
            linea.pop_back();
        }
        while (!linea.empty() && (linea.front() == ' ' || linea.front() == '\t')) {
            linea.erase(0, 1);
        }
        if (!linea.empty() && linea.front() == '{') {
            self->procesarLineaNDJSON(linea);
        }
    }
    return total;
}

void OponenteLichess::procesarLineaNDJSON(const std::string& lineaJson) {
    const std::string tipo = extraerValorJson(lineaJson, "type");
    // Detectar desconexion del rival para habilitar "Reclamar victoria"
    if (tipo == "opponentGone") {
        const bool desconectado = (lineaJson.find("\"gone\":true") != std::string::npos);
        LightLock_Lock(&cerrojo_);
        rivalDesconectado_ = desconectado;
        if (desconectado) {
            mensajeEstado_ = "Rival desconectado (puedes reclamar victoria en Pausa).";
        }
        LightLock_Unlock(&cerrojo_);
        return;
    }

    // Solo procesar eventos de partida reales; ignorar chatLine u otros mensajes
    if (tipo != "gameFull" && tipo != "gameState") {
        return;
    }

    // En gameFull el estado real vive dentro del subobjeto "state":{...}
    std::string bloqueEstado = lineaJson;
    if (tipo == "gameFull") {
        const std::size_t posState = lineaJson.find("\"state\"");
        if (posState != std::string::npos) {
            bloqueEstado = lineaJson.substr(posState);
        }
    }

    const std::string moves  = extraerValorJson(bloqueEstado, "moves");
    const std::string status = extraerValorJson(bloqueEstado, "status");
    const std::string winner = extraerValorJson(bloqueEstado, "winner");

    LightLock_Lock(&cerrojo_);
    ++eventosStreamRecibidos_;
    if (!status.empty()) {
        ultimoStatusStream_ = status;
    }

    if (tipo == "gameFull") {
        // Determinar nombres, Elo y bando local desde los objetos "white" y "black"
        const std::string idJuego = extraerValorJson(lineaJson, "id");
        if (!idJuego.empty()) {
            idPartidaActual_ = idJuego;
        }
        const std::string bloqueWhite = extraerObjetoJson(lineaJson, "white");
        const std::string bloqueBlack = extraerObjetoJson(lineaJson, "black");
        if (!bloqueWhite.empty()) {
            parsearJugadorLichess(bloqueWhite, "Blancas",
                                  infoJugadores_.nombreBlancas, infoJugadores_.eloBlancas);
        }
        if (!bloqueBlack.empty()) {
            parsearJugadorLichess(bloqueBlack, "Negras",
                                  infoJugadores_.nombreNegras, infoJugadores_.eloNegras);
        }
        if (!nombreUsuario_.empty()) {
            if (!bloqueWhite.empty() && bloqueWhite.find(nombreUsuario_) != std::string::npos) {
                colorJugadorLocal_ = ColorPieza::Blancas;
            } else if (!bloqueBlack.empty() && bloqueBlack.find(nombreUsuario_) != std::string::npos) {
                colorJugadorLocal_ = ColorPieza::Negras;
            }
        }
        infoJugadores_.colorLocal = colorJugadorLocal_;
        const std::string& nombreRival = (colorJugadorLocal_ == ColorPieza::Blancas)
                                             ? infoJugadores_.nombreNegras
                                             : infoJugadores_.nombreBlancas;
        std::snprintf(nombreRivalSeguro_, sizeof(nombreRivalSeguro_), "%s", nombreRival.c_str());

        estadoConexion_ = EstadoConexionLichess::EnPartidaEnLinea;
        mensajeEstado_  = "Partida conectada en Lichess (Fair Play activo).";
    }

    if (!moves.empty()) {
        std::vector<std::string> lista = dividirEspacios(moves);
        totalMovesEnStream_     = static_cast<int>(lista.size());
        historialMovesServidor_ = lista;
        if (tipo == "gameFull" && !lista.empty() && cantidadJugadasProcesadas_ == 0) {
            // Al reconectar o entrar a una partida con jugadas previas, resincronizar el tablero completo
            requiereResincronizacion_  = true;
            cantidadJugadasProcesadas_ = lista.size();
            jugadasPendientesRivalUCI_.clear();
            esperandoRival_ = false;
        } else if (lista.size() > cantidadJugadasProcesadas_) {
            // Encolar TODAS las jugadas nuevas del rival en orden (no solo la ultima)
            for (std::size_t idx = cantidadJugadasProcesadas_; idx < lista.size(); ++idx) {
                const bool fueBlancas       = (idx % 2) == 0;
                const ColorPieza bandoMovio = fueBlancas ? ColorPieza::Blancas : ColorPieza::Negras;
                if (bandoMovio != colorJugadorLocal_) {
                    jugadasPendientesRivalUCI_.push_back(lista[idx]);
                    ultimoMoveRivalEnCola_ = lista[idx];
                    esperandoRival_ = false;
                    if (marcaFinPostMs_ > 0) {
                        latenciaRivalMs_ = static_cast<uint32_t>(osGetTime() - marcaFinPostMs_);
                        marcaFinPostMs_  = 0;
                    }
                }
            }
            cantidadJugadasProcesadas_ = lista.size();
        }
    }

    // Detectar oferta de tablas del rival en wdraw / bdraw
    const bool wdraw = (bloqueEstado.find("\"wdraw\":true") != std::string::npos);
    const bool bdraw = (bloqueEstado.find("\"bdraw\":true") != std::string::npos);
    rivalOfrecioTablas_ = (colorJugadorLocal_ == ColorPieza::Blancas) ? bdraw : wdraw;
    if (rivalOfrecioTablas_) {
        mensajeEstado_ = "El rival ofrecio tablas (abre START para aceptar o rechazar).";
    }

    // Solo declarar fin de partida cuando el status sea explicitamente terminal (nunca "started" ni vacio)
    if (!status.empty() && status != "started" && status != "created" && estadoJsonIndicaFin(status)) {
        partidaFinalizadaServidor_ = true;
        estadoFinalServidor_       = status;
        ganadorServidor_           = winner;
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

    hiloRed_ = crearHiloRedOptimo(&OponenteLichess::hiloValidacionCuenta, this, PILA_HILO_RED_LICHESS, 1);
}

void OponenteLichess::cerrarSesionYBorrarToken() {
    detenerHiloActivo();
    std::remove(Constantes::RUTA_SD_TOKEN_LICHESS);

    LightLock_Lock(&cerrojo_);
    tokenBearer_.clear();
    nombreUsuario_.clear();
    idPartidaActual_.clear();
    guardarTokenSiValido_ = false;
    estadoConexion_       = EstadoConexionLichess::SinToken;
    mensajeEstado_        = "Sesion cerrada. Introduce o escanea un token lip_...";
    LightLock_Unlock(&cerrojo_);
}

void OponenteLichess::validarYGuardarTokenAsincrono(const std::string& tokenCandidato) {
    const std::string limpio = limpiarTokenCrudo(tokenCandidato);

    if (limpio.empty()) {
        LightLock_Lock(&cerrojo_);
        estadoConexion_ = EstadoConexionLichess::SinToken;
        mensajeEstado_  = "Token vacio. Introduce un token lip_... valido.";
        LightLock_Unlock(&cerrojo_);
        return;
    }
    if (limpio.rfind("lip_", 0) != 0) {
        LightLock_Lock(&cerrojo_);
        estadoConexion_ = EstadoConexionLichess::ErrorConexion;
        mensajeEstado_  = "Token invalido: debe empezar con lip_";
        LightLock_Unlock(&cerrojo_);
        return;
    }

    detenerHiloActivo();

    // Asegurar sockets inicializados antes de validar el token candidato (sin bloquear por ACU_GetWifiStatus)
    if (!redInicializada_) {
        buferSoc_ = static_cast<u32*>(memalign(0x1000, TAMANO_BUFER_SOC));
        if (buferSoc_ == nullptr) {
            LightLock_Lock(&cerrojo_);
            estadoConexion_ = EstadoConexionLichess::SinRed;
            mensajeEstado_  = "Sin memoria lineal para socInit (512 KB).";
            LightLock_Unlock(&cerrojo_);
            return;
        }
        const Result resSoc = socInit(buferSoc_, TAMANO_BUFER_SOC);
        if (R_FAILED(resSoc)) {
            free(buferSoc_);
            buferSoc_ = nullptr;
            char msgSoc[128];
            std::snprintf(msgSoc, sizeof(msgSoc), "socInit fallo (Result 0x%08lX) al conectar",
                          static_cast<unsigned long>(resSoc));
            LightLock_Lock(&cerrojo_);
            estadoConexion_ = EstadoConexionLichess::SinRed;
            mensajeEstado_  = msgSoc;
            LightLock_Unlock(&cerrojo_);
            return;
        }
        const CURLcode resGlobal = curl_global_init(CURL_GLOBAL_DEFAULT);
        if (resGlobal != CURLE_OK) {
            socExit();
            free(buferSoc_);
            buferSoc_ = nullptr;
            char msgCurl[128];
            std::snprintf(msgCurl, sizeof(msgCurl), "curl_global_init fallo: CURL %d (%s)",
                          static_cast<int>(resGlobal), curl_easy_strerror(resGlobal));
            LightLock_Lock(&cerrojo_);
            estadoConexion_ = EstadoConexionLichess::ErrorConexion;
            mensajeEstado_  = msgCurl;
            LightLock_Unlock(&cerrojo_);
            return;
        }
        redInicializada_ = true;
    }

    tokenBearer_          = limpio;
    guardarTokenSiValido_ = true;

    LightLock_Lock(&cerrojo_);
    estadoConexion_ = EstadoConexionLichess::ValidandoCuenta;
    mensajeEstado_  = "Validando token en https://lichess.org/api/account...";
    LightLock_Unlock(&cerrojo_);

    hiloRed_ = crearHiloRedOptimo(&OponenteLichess::hiloValidacionCuenta, this, PILA_HILO_RED_LICHESS, 1);
}

void OponenteLichess::hiloValidacionCuenta(void* arg) {
    auto* self = static_cast<OponenteLichess*>(arg);
    if (self == nullptr) return;

    CURL* curl = curl_easy_init();
    if (curl == nullptr) {
        LightLock_Lock(&self->cerrojo_);
        self->estadoConexion_ = EstadoConexionLichess::ErrorConexion;
        self->mensajeEstado_  = "/api/account: curl_easy_init() devolvio nullptr";
        LightLock_Unlock(&self->cerrojo_);
        return;
    }

    std::string respuesta;
    struct curl_slist* cabeceras = nullptr;
    const std::string authHeader = "Authorization: Bearer " + self->tokenBearer_;
    cabeceras = curl_slist_append(cabeceras, authHeader.c_str());

    curl_easy_setopt(curl, CURLOPT_URL, "https://lichess.org/api/account");
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, cabeceras);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, &OponenteLichess::callbackEscrituraString);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &respuesta);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, &OponenteLichess::callbackProgresoCancelacion);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, self);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);

    const CURLcode res = ejecutarCurlConRespaldoTls(curl, &respuesta);
    long codigoHttp = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &codigoHttp);

    curl_slist_free_all(cabeceras);
    curl_easy_cleanup(curl);

    const bool cuentaValida = (res == CURLE_OK && codigoHttp == 200);
    std::string idActivaDetectada;

    // Consultar /api/account/playing ANTES de pasar a CuentaLista para evitar condicion de carrera
    // (evita que el usuario pulse "Buscar / Vs IA" mientras hiloRed_ sigue ocupado en la primera entrada).
    if (cuentaValida) {
        CURL* curlPlay = curl_easy_init();
        if (curlPlay != nullptr) {
            std::string respPlay;
            struct curl_slist* hdrPlay = nullptr;
            const std::string authPlay = "Authorization: Bearer " + self->tokenBearer_;
            hdrPlay = curl_slist_append(hdrPlay, authPlay.c_str());
            curl_easy_setopt(curlPlay, CURLOPT_URL, "https://lichess.org/api/account/playing");
            curl_easy_setopt(curlPlay, CURLOPT_HTTPHEADER, hdrPlay);
            curl_easy_setopt(curlPlay, CURLOPT_WRITEFUNCTION, &OponenteLichess::callbackEscrituraString);
            curl_easy_setopt(curlPlay, CURLOPT_WRITEDATA, &respPlay);
            curl_easy_setopt(curlPlay, CURLOPT_NOPROGRESS, 0L);
            curl_easy_setopt(curlPlay, CURLOPT_XFERINFOFUNCTION, &OponenteLichess::callbackProgresoCancelacion);
            curl_easy_setopt(curlPlay, CURLOPT_XFERINFODATA, self);
            curl_easy_setopt(curlPlay, CURLOPT_TIMEOUT, 6L);
            const CURLcode resPlay = ejecutarCurlConRespaldoTls(curlPlay, &respPlay);
            if (resPlay == CURLE_OK) {
                idActivaDetectada = extraerValorJson(respPlay, "gameId");
            }
            curl_slist_free_all(hdrPlay);
            curl_easy_cleanup(curlPlay);
        }
    }

    LightLock_Lock(&self->cerrojo_);
    if (cuentaValida) {
        self->nombreUsuario_      = extraerValorJson(respuesta, "username");
        self->idPartidaDetectada_ = idActivaDetectada;
        self->estadoConexion_     = EstadoConexionLichess::CuentaLista;
        std::string avisoGuardado;
        if (self->guardarTokenSiValido_) {
            std::string errDir;
            if (!asegurarDirectoriosSD(errDir)) {
                avisoGuardado = " (" + errDir + ")";
            } else {
                FILE* f = std::fopen(Constantes::RUTA_SD_TOKEN_LICHESS, "w");
                if (f == nullptr) {
                    avisoGuardado = std::string(" (Error fopen: ") + std::strerror(errno) + ")";
                } else {
                    const std::string contenido = self->tokenBearer_ + "\n";
                    const std::size_t escritos = std::fwrite(contenido.data(), 1, contenido.size(), f);
                    const int errClose = std::fclose(f);
                    if (escritos != contenido.size() || errClose != 0) {
                        avisoGuardado = std::string(" (Error fwrite: ") + std::strerror(errno) + ")";
                    }
                }
            }
            self->guardarTokenSiValido_ = false;
        }
        self->mensajeEstado_ = "Conectado como " + self->nombreUsuario_ + avisoGuardado;
    } else {
        if (self->guardarTokenSiValido_) {
            self->tokenBearer_.clear();
            self->guardarTokenSiValido_ = false;
        }
        self->idPartidaDetectada_.clear();
        self->estadoConexion_ = EstadoConexionLichess::ErrorConexion;
        self->mensajeEstado_  = formatearErrorCurl("/api/account", res, codigoHttp);
    }
    LightLock_Unlock(&self->cerrojo_);
}

void OponenteLichess::buscarPartidaAsincrona(RitmoLichessBoardAPI ritmo,
                                             bool porPuntos,
                                             VarianteLichessBoardAPI variante) {
    if (estaOcupadoRed()) {
        return;
    }
    if (!inicializarRedYToken()) {
        return;
    }
    detenerHiloActivo();

    LightLock_Lock(&cerrojo_);
    modoInicio_                = ModoInicioLichess::BuscarPublica;
    ritmoSolicitado_           = ritmo;
    partidaPorPuntos_          = porPuntos;
    varianteSolicitada_        = variante;
    estadoConexion_            = EstadoConexionLichess::BuscandoPartida;
    mensajeEstado_             = "Buscando rival en Lichess Board API...";
    idPartidaActual_.clear();
    jugadasPendientesRivalUCI_.clear();
    buferLineaParcial_.clear();
    cantidadJugadasProcesadas_ = 0;
    partidaFinalizadaServidor_ = false;
    rivalOfrecioTablas_        = false;
    rivalDesconectado_         = false;
    estadoFinalServidor_.clear();
    ganadorServidor_.clear();
    infoJugadores_ = InfoJugadoresLichess{};
    historialMovesServidor_.clear();
    requiereResincronizacion_ = false;
    ultimoPostUci_          = "-";
    ultimoPostCurl_         = 0;
    ultimoPostHttp_         = 0;
    ultimoPostError_.clear();
    eventosStreamRecibidos_ = 0;
    totalMovesEnStream_     = 0;
    ultimoMoveRivalEnCola_  = "-";
    ultimoStatusStream_     = "-";
    LightLock_Unlock(&cerrojo_);

    hiloRed_ = crearHiloRedOptimo(&OponenteLichess::hiloBusquedaYStream, this, PILA_HILO_RED_LICHESS, 1);
}

void OponenteLichess::desafiarIALichessAsincrono(int nivelIA,
                                                 ColorDesafioLichess color,
                                                 RitmoIALichess ritmo) {
    if (estaOcupadoRed()) {
        return;
    }
    if (!inicializarRedYToken()) {
        return;
    }
    detenerHiloActivo();

    if (nivelIA < 1) nivelIA = 1;
    if (nivelIA > 8) nivelIA = 8;

    LightLock_Lock(&cerrojo_);
    modoInicio_                = ModoInicioLichess::DesafioIA;
    nivelIALichess_            = nivelIA;
    colorDesafioIA_            = color;
    ritmoDesafioIA_            = ritmo;
    varianteSolicitada_        = VarianteLichessBoardAPI::Estandar;
    estadoConexion_            = EstadoConexionLichess::BuscandoPartida;
    mensajeEstado_             = "Creando partida vs IA de Lichess (Nv." + std::to_string(nivelIA) + ")...";
    idPartidaActual_.clear();
    jugadasPendientesRivalUCI_.clear();
    buferLineaParcial_.clear();
    cantidadJugadasProcesadas_ = 0;
    partidaFinalizadaServidor_ = false;
    rivalOfrecioTablas_        = false;
    rivalDesconectado_         = false;
    estadoFinalServidor_.clear();
    ganadorServidor_.clear();
    infoJugadores_ = InfoJugadoresLichess{};
    historialMovesServidor_.clear();
    requiereResincronizacion_ = false;
    ultimoPostUci_          = "-";
    ultimoPostCurl_         = 0;
    ultimoPostHttp_         = 0;
    ultimoPostError_.clear();
    eventosStreamRecibidos_ = 0;
    totalMovesEnStream_     = 0;
    ultimoMoveRivalEnCola_  = "-";
    ultimoStatusStream_     = "-";
    LightLock_Unlock(&cerrojo_);

    hiloRed_ = crearHiloRedOptimo(&OponenteLichess::hiloBusquedaYStream, this, PILA_HILO_RED_LICHESS, 1);
}

void OponenteLichess::retarAmigoAsincrono(const std::string& nombreUsuarioRival) {
    if (estaOcupadoRed()) {
        return;
    }
    const std::string usuarioLimpio = limpiarTokenCrudo(nombreUsuarioRival);
    if (usuarioLimpio.empty()) {
        LightLock_Lock(&cerrojo_);
        mensajeEstado_ = "Nombre de usuario vacio.";
        LightLock_Unlock(&cerrojo_);
        return;
    }
    if (!inicializarRedYToken()) {
        return;
    }
    detenerHiloActivo();

    LightLock_Lock(&cerrojo_);
    modoInicio_                = ModoInicioLichess::RetarAmigo;
    usuarioAmigoRetar_         = usuarioLimpio;
    varianteSolicitada_        = VarianteLichessBoardAPI::Estandar;
    estadoConexion_            = EstadoConexionLichess::BuscandoPartida;
    mensajeEstado_             = "Enviando reto 10+0 a " + usuarioLimpio + "...";
    idPartidaActual_.clear();
    jugadasPendientesRivalUCI_.clear();
    buferLineaParcial_.clear();
    cantidadJugadasProcesadas_ = 0;
    partidaFinalizadaServidor_ = false;
    rivalOfrecioTablas_        = false;
    rivalDesconectado_         = false;
    estadoFinalServidor_.clear();
    ganadorServidor_.clear();
    infoJugadores_ = InfoJugadoresLichess{};
    historialMovesServidor_.clear();
    requiereResincronizacion_ = false;
    ultimoPostUci_          = "-";
    ultimoPostCurl_         = 0;
    ultimoPostHttp_         = 0;
    ultimoPostError_.clear();
    eventosStreamRecibidos_ = 0;
    totalMovesEnStream_     = 0;
    ultimoMoveRivalEnCola_  = "-";
    ultimoStatusStream_     = "-";
    LightLock_Unlock(&cerrojo_);

    hiloRed_ = crearHiloRedOptimo(&OponenteLichess::hiloBusquedaYStream, this, PILA_HILO_RED_LICHESS, 1);
}

void OponenteLichess::reconectarPartidaActivaAsincrona() {
    if (estaOcupadoRed()) {
        return;
    }
    if (!inicializarRedYToken()) {
        return;
    }
    detenerHiloActivo();

    LightLock_Lock(&cerrojo_);
    modoInicio_                = ModoInicioLichess::ReconectarActiva;
    estadoConexion_            = EstadoConexionLichess::BuscandoPartida;
    mensajeEstado_             = "Reconectando a partida activa en Lichess...";
    idPartidaActual_.clear();
    jugadasPendientesRivalUCI_.clear();
    buferLineaParcial_.clear();
    cantidadJugadasProcesadas_ = 0;
    partidaFinalizadaServidor_ = false;
    rivalOfrecioTablas_        = false;
    rivalDesconectado_         = false;
    estadoFinalServidor_.clear();
    ganadorServidor_.clear();
    infoJugadores_ = InfoJugadoresLichess{};
    historialMovesServidor_.clear();
    requiereResincronizacion_ = false;
    ultimoPostUci_          = "-";
    ultimoPostCurl_         = 0;
    ultimoPostHttp_         = 0;
    ultimoPostError_.clear();
    eventosStreamRecibidos_ = 0;
    totalMovesEnStream_     = 0;
    ultimoMoveRivalEnCola_  = "-";
    ultimoStatusStream_     = "-";
    LightLock_Unlock(&cerrojo_);

    hiloRed_ = crearHiloRedOptimo(&OponenteLichess::hiloBusquedaYStream, this, PILA_HILO_RED_LICHESS, 1);
}

void OponenteLichess::hiloBusquedaYStream(void* arg) {
    auto* self = static_cast<OponenteLichess*>(arg);
    if (self == nullptr) return;

    CURL* curl = curl_easy_init();
    if (curl == nullptr) {
        LightLock_Lock(&self->cerrojo_);
        self->estadoConexion_ = EstadoConexionLichess::ErrorConexion;
        self->mensajeEstado_  = "Error: curl_easy_init() devolvio nullptr";
        LightLock_Unlock(&self->cerrojo_);
        return;
    }

    struct curl_slist* cabeceras = nullptr;
    const std::string authHeader = "Authorization: Bearer " + self->tokenBearer_;
    cabeceras = curl_slist_append(cabeceras, authHeader.c_str());

    std::string gameId;
    bool usoRespaldoTls = false;

    if (self->modoInicio_ == ModoInicioLichess::DesafioIA) {
        // Modo Practica vs IA de Lichess: POST /api/challenge/ai devuelve el "id" directo
        int limitSeg = 600;
        int incSeg   = 0;
        if (self->ritmoDesafioIA_ == RitmoIALichess::Blitz5Mas0)       { limitSeg = 300; incSeg = 0; }
        else if (self->ritmoDesafioIA_ == RitmoIALichess::Rapida15Mas10) { limitSeg = 900; incSeg = 10; }
        const char* colorStr = "random";
        if (self->colorDesafioIA_ == ColorDesafioLichess::Blancas)      colorStr = "white";
        else if (self->colorDesafioIA_ == ColorDesafioLichess::Negras)  colorStr = "black";

        char formAi[160];
        std::snprintf(formAi, sizeof(formAi),
                      "level=%d&clock.limit=%d&clock.increment=%d&color=%s&variant=standard",
                      self->nivelIALichess_, limitSeg, incSeg, colorStr);
        std::string respAi;
        int codigoCurlAi = 0;
        long codigoHttpAi = 0;
        const bool okAi = self->ejecutarPeticionPostSimple(
            "https://lichess.org/api/challenge/ai", formAi, respAi, &codigoCurlAi, &codigoHttpAi
        );
        gameId = okAi ? extraerValorJson(respAi, "id") : "";
        if (gameId.empty()) {
            curl_slist_free_all(cabeceras);
            curl_easy_cleanup(curl);
            LightLock_Lock(&self->cerrojo_);
            self->estadoConexion_ = EstadoConexionLichess::ErrorConexion;
            self->mensajeEstado_  = formatearErrorCurl(
                "/api/challenge/ai", static_cast<CURLcode>(codigoCurlAi), codigoHttpAi
            );
            LightLock_Unlock(&self->cerrojo_);
            return;
        }

        // Leer el color real asignado por Lichess en la respuesta de /api/challenge/ai
        // (crucial cuando el usuario elige "Color: Aleatorio" para no quedar desincronizado)
        const std::string colorRespAi = extraerValorJson(respAi, "color");
        ColorPieza colorAsignado = ColorPieza::Blancas;
        if (colorRespAi == "black") {
            colorAsignado = ColorPieza::Negras;
        } else if (colorRespAi == "white") {
            colorAsignado = ColorPieza::Blancas;
        } else if (self->colorDesafioIA_ == ColorDesafioLichess::Negras) {
            colorAsignado = ColorPieza::Negras;
        }
        LightLock_Lock(&self->cerrojo_);
        self->idPartidaActual_          = gameId;
        self->idPartidaDetectada_       = gameId;
        self->colorJugadorLocal_        = colorAsignado;
        self->infoJugadores_.colorLocal = colorAsignado;
        self->estadoConexion_           = EstadoConexionLichess::EnPartidaEnLinea;
        self->mensajeEstado_            = "Practica vs IA (" + gameId + ") conectada.";
        LightLock_Unlock(&self->cerrojo_);
    } else if (self->modoInicio_ == ModoInicioLichess::RetarAmigo) {
        const std::string urlReto = "https://lichess.org/api/challenge/" + self->usuarioAmigoRetar_;
        std::string respReto;
        int codigoCurlReto = 0;
        long codigoHttpReto = 0;
        const bool okReto = self->ejecutarPeticionPostSimple(
            urlReto, "rated=false&clock.limit=600&clock.increment=0&variant=standard",
            respReto, &codigoCurlReto, &codigoHttpReto
        );
        curl_slist_free_all(cabeceras);
        curl_easy_cleanup(curl);
        LightLock_Lock(&self->cerrojo_);
        if (okReto) {
            self->estadoConexion_ = EstadoConexionLichess::CuentaLista;
            self->mensajeEstado_  = "Reto 10+0 enviado a " + self->usuarioAmigoRetar_ + ". Usa Reconectar al aceptar.";
        } else if (codigoHttpReto == 403 || codigoHttpReto == 401) {
            self->estadoConexion_ = EstadoConexionLichess::ErrorConexion;
            self->mensajeEstado_  = "Reto rechazado (HTTP " + std::to_string(codigoHttpReto) + "): requiere permiso challenge:write.";
        } else {
            self->estadoConexion_ = EstadoConexionLichess::ErrorConexion;
            self->mensajeEstado_  = formatearErrorCurl("/api/challenge", static_cast<CURLcode>(codigoCurlReto), codigoHttpReto);
        }
        LightLock_Unlock(&self->cerrojo_);
        return;
    } else {
        // BuscarPublica o ReconectarActiva
        if (self->modoInicio_ == ModoInicioLichess::BuscarPublica) {
            const char* varStr = "standard";
            if (self->varianteSolicitada_ == VarianteLichessBoardAPI::ReyDeLaColina)      varStr = "kingOfTheHill";
            else if (self->varianteSolicitada_ == VarianteLichessBoardAPI::Horda)         varStr = "horde";
            else if (self->varianteSolicitada_ == VarianteLichessBoardAPI::Atomico)       varStr = "atomic";

            const char* ratedStr = self->partidaPorPuntos_ ? "true" : "false";
            char formSeek[160];
            if (self->ritmoSolicitado_ == RitmoLichessBoardAPI::Correspondencia1Dia) {
                std::snprintf(formSeek, sizeof(formSeek), "rated=%s&variant=%s&days=1", ratedStr, varStr);
            } else if (self->ritmoSolicitado_ == RitmoLichessBoardAPI::Correspondencia3Dias) {
                std::snprintf(formSeek, sizeof(formSeek), "rated=%s&variant=%s&days=3", ratedStr, varStr);
            } else if (self->ritmoSolicitado_ == RitmoLichessBoardAPI::Correspondencia7Dias) {
                std::snprintf(formSeek, sizeof(formSeek), "rated=%s&variant=%s&days=7", ratedStr, varStr);
            } else {
                int timeMin = 10;
                int incSeg  = 0;
                if (self->ritmoSolicitado_ == RitmoLichessBoardAPI::Rapida10Mas5)       { timeMin = 10; incSeg = 5; }
                else if (self->ritmoSolicitado_ == RitmoLichessBoardAPI::Rapida15Mas10) { timeMin = 15; incSeg = 10; }
                else if (self->ritmoSolicitado_ == RitmoLichessBoardAPI::Rapida20Mas0)  { timeMin = 20; incSeg = 0; }
                else if (self->ritmoSolicitado_ == RitmoLichessBoardAPI::Clasica30Mas0) { timeMin = 30; incSeg = 0; }
                else if (self->ritmoSolicitado_ == RitmoLichessBoardAPI::Clasica30Mas20){ timeMin = 30; incSeg = 20; }
                std::snprintf(formSeek, sizeof(formSeek), "rated=%s&variant=%s&time=%d&increment=%d",
                              ratedStr, varStr, timeMin, incSeg);
            }
            std::string respSeek;
            self->ejecutarPeticionPostSimple("https://lichess.org/api/board/seek", formSeek, respSeek);
        }

        // Consultar partida activa en GET /api/account/playing para obtener el gameId asignado
        std::string respPlaying;
        curl_easy_setopt(curl, CURLOPT_URL, "https://lichess.org/api/account/playing");
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, cabeceras);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, &OponenteLichess::callbackEscrituraString);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &respPlaying);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);

        const CURLcode resPlaying = ejecutarCurlConRespaldoTls(curl, &respPlaying, &usoRespaldoTls);
        long codigoPlaying = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &codigoPlaying);
        gameId = (resPlaying == CURLE_OK) ? extraerValorJson(respPlaying, "gameId") : "";

        if (gameId.empty()) {
            curl_slist_free_all(cabeceras);
            curl_easy_cleanup(curl);
            LightLock_Lock(&self->cerrojo_);
            self->idPartidaDetectada_.clear();
            self->estadoConexion_ = EstadoConexionLichess::ErrorConexion;
            self->mensajeEstado_  = (resPlaying != CURLE_OK || codigoPlaying != 200)
                                        ? formatearErrorCurl("/api/account/playing", resPlaying, codigoPlaying)
                                        : "No se encontro partida activa en /api/account/playing.";
            LightLock_Unlock(&self->cerrojo_);
            return;
        }

        const std::string colorPlaying = (resPlaying == CURLE_OK) ? extraerValorJson(respPlaying, "color") : "";

        LightLock_Lock(&self->cerrojo_);
        self->idPartidaActual_    = gameId;
        self->idPartidaDetectada_ = gameId;
        if (colorPlaying == "black") {
            self->colorJugadorLocal_        = ColorPieza::Negras;
            self->infoJugadores_.colorLocal = ColorPieza::Negras;
        } else if (colorPlaying == "white") {
            self->colorJugadorLocal_        = ColorPieza::Blancas;
            self->infoJugadores_.colorLocal = ColorPieza::Blancas;
        }
        self->estadoConexion_  = EstadoConexionLichess::EnPartidaEnLinea;
        self->mensajeEstado_   = "Partida " + gameId + " en curso (Fair Play activo).";
        LightLock_Unlock(&self->cerrojo_);
    }

    // 3. Bucle unico curl_multi en Core 2: multiplexa el stream NDJSON + los POST salientes
    //    (move/resign/draw/abort/claim-victory/chat) en UN solo hilo sin contencion sobre soc:u.
    curl_easy_cleanup(curl);
    curl = nullptr;

    CURLM* multi = curl_multi_init();
    if (multi == nullptr) {
        curl_slist_free_all(cabeceras);
        return;
    }

    const std::string urlStream = "https://lichess.org/api/board/game/stream/" + gameId;
    CURL* curlStream = nullptr;
    bool verificarTlsStream = !usoRespaldoTls;
    u64 proximoReintentoStreamMs = 0;

    CURL* curlPost = nullptr;
    struct curl_slist* hdrPost = nullptr;
    bool verificarTlsPost = !usoRespaldoTls;
    AccionSalienteLichess accionActual{};
    std::string urlPostActual;
    std::string cuerpoPostActual;
    std::string respPostActual;
    int intentosPostActual = 0;
    bool tienePostPendienteReintento = false;
    u64 tInicioPostMs = 0;
    u64 proximoReintentoPostMs = 0;

    auto agregarHandleStream = [&]() {
        self->buferLineaParcial_.clear();
        curlStream = curl_easy_init();
        if (curlStream == nullptr) {
            proximoReintentoStreamMs = osGetTime() + 300ULL;
            return;
        }
        curl_easy_setopt(curlStream, CURLOPT_URL, urlStream.c_str());
        curl_easy_setopt(curlStream, CURLOPT_HTTPHEADER, cabeceras);
        curl_easy_setopt(curlStream, CURLOPT_WRITEFUNCTION, &OponenteLichess::callbackStreamNDJSON);
        curl_easy_setopt(curlStream, CURLOPT_WRITEDATA, self);
        curl_easy_setopt(curlStream, CURLOPT_TIMEOUT, 0L);
        curl_easy_setopt(curlStream, CURLOPT_BUFFERSIZE, 16384L);
        curl_easy_setopt(curlStream, CURLOPT_LOW_SPEED_LIMIT, 1L);
        curl_easy_setopt(curlStream, CURLOPT_LOW_SPEED_TIME, 45L);
        curl_easy_setopt(curlStream, CURLOPT_TCP_KEEPALIVE, 1L);
        configurarOpcionesHttpsComunes(curlStream, verificarTlsStream);
        curl_multi_add_handle(multi, curlStream);
    };

    auto lanzarHandlePost = [&]() {
        respPostActual.clear();
        curlPost = curl_easy_init();
        if (curlPost == nullptr) {
            return;
        }
        hdrPost = nullptr;
        hdrPost = curl_slist_append(hdrPost, authHeader.c_str());
        hdrPost = curl_slist_append(hdrPost, "Expect:");
        hdrPost = curl_slist_append(hdrPost, "Connection: close");

        curl_easy_setopt(curlPost, CURLOPT_URL, urlPostActual.c_str());
        curl_easy_setopt(curlPost, CURLOPT_POST, 1L);
        curl_easy_setopt(curlPost, CURLOPT_POSTFIELDS, cuerpoPostActual.c_str());
        curl_easy_setopt(curlPost, CURLOPT_POSTFIELDSIZE, static_cast<long>(cuerpoPostActual.size()));
        curl_easy_setopt(curlPost, CURLOPT_HTTPHEADER, hdrPost);
        curl_easy_setopt(curlPost, CURLOPT_WRITEFUNCTION, &OponenteLichess::callbackEscrituraString);
        curl_easy_setopt(curlPost, CURLOPT_WRITEDATA, &respPostActual);
        curl_easy_setopt(curlPost, CURLOPT_CONNECTTIMEOUT, 10L);
        curl_easy_setopt(curlPost, CURLOPT_TIMEOUT, 15L);
        curl_easy_setopt(curlPost, CURLOPT_FRESH_CONNECT, 1L);
        curl_easy_setopt(curlPost, CURLOPT_FORBID_REUSE, 1L);
        configurarOpcionesHttpsComunes(curlPost, verificarTlsPost);

        tInicioPostMs = osGetTime();
        tienePostPendienteReintento = false;
        curl_multi_add_handle(multi, curlPost);
    };

    auto construirPeticionAccion = [&](const AccionSalienteLichess& acc) {
        cuerpoPostActual.clear();
        if (acc.tipo == TipoAccionSaliente::EnviarJugada) {
            urlPostActual = std::string("https://lichess.org/api/board/game/") + acc.idPartida + "/move/" + acc.jugadaUCI;
        } else if (acc.tipo == TipoAccionSaliente::Rendirse) {
            urlPostActual = std::string("https://lichess.org/api/board/game/") + acc.idPartida + "/resign";
        } else if (acc.tipo == TipoAccionSaliente::AbortarPartida) {
            urlPostActual = std::string("https://lichess.org/api/board/game/") + acc.idPartida + "/abort";
        } else if (acc.tipo == TipoAccionSaliente::OfrecerTablas) {
            urlPostActual = std::string("https://lichess.org/api/board/game/") + acc.idPartida + "/draw/yes";
        } else if (acc.tipo == TipoAccionSaliente::RechazarTablas) {
            urlPostActual = std::string("https://lichess.org/api/board/game/") + acc.idPartida + "/draw/no";
        } else if (acc.tipo == TipoAccionSaliente::ReclamarVictoria) {
            urlPostActual = std::string("https://lichess.org/api/board/game/") + acc.idPartida + "/claim-victory";
        } else if (acc.tipo == TipoAccionSaliente::EnviarChat) {
            urlPostActual = std::string("https://lichess.org/api/board/game/") + acc.idPartida + "/chat";
            std::string codificado;
            for (const char* p = acc.textoChat; *p != '\0'; ++p) {
                if (*p == ' ')      codificado += "%20";
                else if (*p == '!') codificado += "%21";
                else                codificado.push_back(*p);
            }
            cuerpoPostActual = "room=player&text=" + codificado;
        }
    };

    auto aplicarResultadoPost = [&](CURLcode resPost, long codigoHttp) {
        const bool ok = (resPost == CURLE_OK && codigoHttp >= 200 && codigoHttp < 300);
        const u64 tFinPost = osGetTime();
        const uint32_t dtPostMs = static_cast<uint32_t>(tFinPost - tInicioPostMs);

        LightLock_Lock(&self->cerrojo_);
        if (accionActual.tipo == TipoAccionSaliente::EnviarJugada) {
            self->ultimoPostUci_   = accionActual.jugadaUCI;
            self->ultimoPostCurl_  = static_cast<int>(resPost);
            self->ultimoPostHttp_  = codigoHttp;
            self->latenciaPostMs_  = dtPostMs;
            self->ultimoPostError_ = ok ? "" : respPostActual.substr(0, 64);
            if (ok) {
                self->marcaFinPostMs_  = tFinPost;
                self->latenciaRivalMs_ = 0;
                self->mensajeEstado_   = std::string("Jugada ") + accionActual.jugadaUCI + " enviada (" + std::to_string(dtPostMs) + " ms).";
            } else {
                if (codigoHttp == 400) {
                    self->requiereResincronizacion_ = true;
                }
                char errBuf[192];
                std::snprintf(errBuf, sizeof(errBuf), "Error /move/%s: CURL %d HTTP %ld %.48s",
                              accionActual.jugadaUCI, static_cast<int>(resPost), codigoHttp, self->ultimoPostError_.c_str());
                self->mensajeEstado_ = errBuf;
            }
        } else if (accionActual.tipo == TipoAccionSaliente::Rendirse && ok) {
            self->partidaFinalizadaServidor_ = true;
            self->estadoFinalServidor_       = "resign";
            self->estadoConexion_            = EstadoConexionLichess::PartidaFinalizada;
            self->mensajeEstado_             = "Rendicion confirmada por Lichess.";
        } else if (accionActual.tipo == TipoAccionSaliente::AbortarPartida) {
            if (ok) {
                self->partidaFinalizadaServidor_ = true;
                self->estadoFinalServidor_       = "aborted";
                self->estadoConexion_            = EstadoConexionLichess::PartidaFinalizada;
                self->mensajeEstado_             = "Partida abortada en Lichess.";
            } else {
                self->mensajeEstado_ = "No se pudo abortar la partida.";
            }
        } else if (accionActual.tipo == TipoAccionSaliente::OfrecerTablas) {
            self->rivalOfrecioTablas_ = false;
            self->mensajeEstado_ = ok ? "Oferta/aceptacion de tablas enviada." : "No se pudo enviar oferta de tablas.";
        } else if (accionActual.tipo == TipoAccionSaliente::RechazarTablas) {
            self->rivalOfrecioTablas_ = false;
            self->mensajeEstado_ = ok ? "Oferta de tablas rechazada." : "No se pudo rechazar tablas.";
        } else if (accionActual.tipo == TipoAccionSaliente::ReclamarVictoria) {
            self->mensajeEstado_ = ok ? "Victoria reclamada en Lichess." : "Aun no se puede reclamar victoria.";
        } else if (accionActual.tipo == TipoAccionSaliente::EnviarChat) {
            self->mensajeEstado_ = ok ? (std::string("Chat enviado: ") + accionActual.textoChat) : "No se pudo enviar chat.";
        }
        LightLock_Unlock(&self->cerrojo_);
    };

    agregarHandleStream();

    while (true) {
        LightLock_Lock(&self->cerrojo_);
        const bool cancelar  = self->cancelarHilo_;
        const bool finalizada = self->partidaFinalizadaServidor_;
        LightLock_Unlock(&self->cerrojo_);

        if (cancelar) {
            break;
        }

        const u64 ahoraMs = osGetTime();

        // Reconectar stream NDJSON si se cayo mientras la partida sigue activa
        if (curlStream == nullptr && !finalizada && ahoraMs >= proximoReintentoStreamMs) {
            agregarHandleStream();
        }

        // Despachar siguiente POST desde colaPost_ o reintento pendiente (1 a la vez)
        if (curlPost == nullptr) {
            if (tienePostPendienteReintento) {
                if (ahoraMs >= proximoReintentoPostMs) {
                    lanzarHandlePost();
                }
            } else {
                bool tieneNuevaAccion = false;
                LightLock_Lock(&self->cerrojoColaPost_);
                if (self->elementosColaPost_ > 0) {
                    accionActual = self->colaPost_[self->indiceLecturaPost_];
                    self->indiceLecturaPost_ = (self->indiceLecturaPost_ + 1) % CAPACIDAD_COLA_POST;
                    --self->elementosColaPost_;
                    tieneNuevaAccion = true;
                }
                LightLock_Unlock(&self->cerrojoColaPost_);

                if (tieneNuevaAccion) {
                    intentosPostActual = 0;
                    construirPeticionAccion(accionActual);
                    lanzarHandlePost();
                } else if (finalizada) {
                    break;
                }
            }
        }

        int handlesActivos = 0;
        curl_multi_perform(multi, &handlesActivos);

        int msgsRestantes = 0;
        while (CURLMsg* msg = curl_multi_info_read(multi, &msgsRestantes)) {
            if (msg->msg != CURLMSG_DONE) {
                continue;
            }
            CURL* terminado = msg->easy_handle;
            const CURLcode resTerminado = msg->data.result;

            if (terminado == curlPost) {
                long codigoHttp = 0;
                curl_easy_getinfo(curlPost, CURLINFO_RESPONSE_CODE, &codigoHttp);
                curl_multi_remove_handle(multi, curlPost);
                curl_easy_cleanup(curlPost);
                curlPost = nullptr;
                if (hdrPost != nullptr) {
                    curl_slist_free_all(hdrPost);
                    hdrPost = nullptr;
                }

                if (verificarTlsPost &&
                    (resTerminado == CURLE_PEER_FAILED_VERIFICATION ||
                     resTerminado == CURLE_SSL_CACERT_BADFILE ||
                     resTerminado == CURLE_SSL_CONNECT_ERROR)) {
                    verificarTlsPost            = false;
                    tienePostPendienteReintento = true;
                    proximoReintentoPostMs      = 0;
                } else {
                    const bool errorTransitorio =
                        (resTerminado == CURLE_OPERATION_TIMEDOUT || // CURL 28
                         resTerminado == CURLE_GOT_NOTHING ||        // CURL 52
                         resTerminado == CURLE_SEND_ERROR ||         // CURL 55
                         resTerminado == CURLE_RECV_ERROR ||         // CURL 56
                         resTerminado == CURLE_COULDNT_CONNECT);     // CURL 7
                    if (errorTransitorio && intentosPostActual < 2) {
                        ++intentosPostActual;
                        tienePostPendienteReintento = true;
                        proximoReintentoPostMs      = osGetTime() + 250ULL;
                    } else {
                        aplicarResultadoPost(resTerminado, codigoHttp);
                    }
                }
            } else if (terminado == curlStream) {
                curl_multi_remove_handle(multi, curlStream);
                curl_easy_cleanup(curlStream);
                curlStream = nullptr;

                if (verificarTlsStream &&
                    (resTerminado == CURLE_PEER_FAILED_VERIFICATION ||
                     resTerminado == CURLE_SSL_CACERT_BADFILE ||
                     resTerminado == CURLE_SSL_CONNECT_ERROR)) {
                    verificarTlsStream       = false;
                    proximoReintentoStreamMs = 0;
                } else {
                    proximoReintentoStreamMs = osGetTime() + 300ULL;
                }
            }
        }

        int numfds = 0;
        curl_multi_wait(multi, nullptr, 0, 20, &numfds);
        if (numfds == 0) {
            svcSleepThread(10000000LL); // 10 ms para no saturar CPU cuando no hay fds listos
        }
    }

    // Limpieza garantizada de todos los handles antes de salir del hilo
    if (curlStream != nullptr) {
        curl_multi_remove_handle(multi, curlStream);
        curl_easy_cleanup(curlStream);
    }
    if (curlPost != nullptr) {
        curl_multi_remove_handle(multi, curlPost);
        curl_easy_cleanup(curlPost);
    }
    if (hdrPost != nullptr) {
        curl_slist_free_all(hdrPost);
    }
    curl_multi_cleanup(multi);
    curl_slist_free_all(cabeceras);
}

bool OponenteLichess::ejecutarPeticionPostSimple(const std::string& url,
                                                 const std::string& cuerpoFormulario,
                                                 std::string& respuestaSalida,
                                                 int* codigoCurlSalida,
                                                 long* codigoHttpSalida) {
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
    cabeceras = curl_slist_append(cabeceras, "Expect:"); // Evita cuelgues 100-continue en POST vacio

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, cuerpoFormulario.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(cuerpoFormulario.size()));
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, cabeceras);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, &OponenteLichess::callbackEscrituraString);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &respuestaSalida);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 12L);

    const CURLcode res = ejecutarCurlConRespaldoTls(curl, &respuestaSalida);
    long codigo = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &codigo);

    if (codigoCurlSalida != nullptr) *codigoCurlSalida = static_cast<int>(res);
    if (codigoHttpSalida != nullptr) *codigoHttpSalida = codigo;

    curl_slist_free_all(cabeceras);
    curl_easy_cleanup(curl);
    return (res == CURLE_OK && codigo >= 200 && codigo < 300);
}

bool OponenteLichess::enviarJugadaLocal(const std::string& jugadaUCI) {
    std::string uciValida;
    if (!normalizarYValidarUCI(jugadaUCI, uciValida)) {
        LightLock_Lock(&cerrojo_);
        mensajeEstado_ = "Error /move/: jugada UCI invalida (" + jugadaUCI + ")";
        LightLock_Unlock(&cerrojo_);
        return false;
    }
    return encolarAccionSaliente(TipoAccionSaliente::EnviarJugada, uciValida);
}

bool OponenteLichess::rendirseEnLinea() {
    return encolarAccionSaliente(TipoAccionSaliente::Rendirse, "");
}

bool OponenteLichess::abortarPartida() {
    return encolarAccionSaliente(TipoAccionSaliente::AbortarPartida, "");
}

bool OponenteLichess::ofrecerOAceptarTablas() {
    return encolarAccionSaliente(TipoAccionSaliente::OfrecerTablas, "");
}

bool OponenteLichess::rechazarTablas() {
    return encolarAccionSaliente(TipoAccionSaliente::RechazarTablas, "");
}

bool OponenteLichess::reclamarVictoria() {
    return encolarAccionSaliente(TipoAccionSaliente::ReclamarVictoria, "");
}

bool OponenteLichess::enviarMensajeChat(const std::string& texto) {
    if (texto.empty()) return false;
    return encolarAccionSaliente(TipoAccionSaliente::EnviarChat, "", texto);
}

void OponenteLichess::solicitarJugada(const std::string& /*notacionFen*/,
                                      const Tablero& /*tableroActual*/) {
    LightLock_Lock(&cerrojo_);
    esperandoRival_ = true;
    LightLock_Unlock(&cerrojo_);
}

bool OponenteLichess::estaPensando() const {
    LightLock_Lock(&cerrojo_);
    const bool pensando = esperandoRival_ && jugadasPendientesRivalUCI_.empty();
    LightLock_Unlock(&cerrojo_);
    return pensando;
}

bool OponenteLichess::tieneJugadaLista() const {
    LightLock_Lock(&cerrojo_);
    const bool lista = !jugadasPendientesRivalUCI_.empty();
    LightLock_Unlock(&cerrojo_);
    return lista;
}

std::string OponenteLichess::obtenerJugadaUCI() {
    LightLock_Lock(&cerrojo_);
    std::string jugada;
    if (!jugadasPendientesRivalUCI_.empty()) {
        jugada = jugadasPendientesRivalUCI_.front();
        jugadasPendientesRivalUCI_.pop_front();
    }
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

std::string OponenteLichess::obtenerEstadoFinalServidor() const {
    LightLock_Lock(&cerrojo_);
    const std::string s = estadoFinalServidor_;
    LightLock_Unlock(&cerrojo_);
    return s;
}

std::string OponenteLichess::obtenerGanadorServidor() const {
    LightLock_Lock(&cerrojo_);
    const std::string g = ganadorServidor_;
    LightLock_Unlock(&cerrojo_);
    return g;
}

InfoJugadoresLichess OponenteLichess::obtenerInfoJugadores() const {
    LightLock_Lock(&cerrojo_);
    const InfoJugadoresLichess copia = infoJugadores_;
    LightLock_Unlock(&cerrojo_);
    return copia;
}

bool OponenteLichess::rivalOfrecioTablas() const {
    LightLock_Lock(&cerrojo_);
    const bool ofrecio = rivalOfrecioTablas_;
    LightLock_Unlock(&cerrojo_);
    return ofrecio;
}

bool OponenteLichess::rivalDesconectadoReclamable() const {
    LightLock_Lock(&cerrojo_);
    const bool desc = rivalDesconectado_;
    LightLock_Unlock(&cerrojo_);
    return desc;
}

std::string OponenteLichess::obtenerIdPartidaEnCursoDetectada() const {
    LightLock_Lock(&cerrojo_);
    const std::string id = idPartidaDetectada_;
    LightLock_Unlock(&cerrojo_);
    return id;
}

VarianteLichessBoardAPI OponenteLichess::obtenerVarianteActiva() const {
    LightLock_Lock(&cerrojo_);
    const VarianteLichessBoardAPI v = varianteSolicitada_;
    LightLock_Unlock(&cerrojo_);
    return v;
}

std::string OponenteLichess::obtenerLineaDiagnostico() const {
    LightLock_Lock(&cerrojo_);
    char buf[96];
    if (ultimoPostCurl_ != 0) {
        std::snprintf(buf, sizeof(buf), "P:%s C:%d H:%ld | S:%d M:%d",
                      ultimoPostUci_.c_str(), ultimoPostCurl_, ultimoPostHttp_,
                      eventosStreamRecibidos_, totalMovesEnStream_);
    } else {
        std::snprintf(buf, sizeof(buf), "P:%s %ums H:%ld | R:%ums M:%d",
                      ultimoPostUci_.c_str(), static_cast<unsigned>(latenciaPostMs_), ultimoPostHttp_,
                      static_cast<unsigned>(latenciaRivalMs_), totalMovesEnStream_);
    }
    LightLock_Unlock(&cerrojo_);
    return std::string(buf);
}

bool OponenteLichess::consumirResincronizacionTablero(std::vector<std::string>& movesSalida) {
    LightLock_Lock(&cerrojo_);
    if (!requiereResincronizacion_) {
        LightLock_Unlock(&cerrojo_);
        return false;
    }
    movesSalida               = historialMovesServidor_;
    requiereResincronizacion_ = false;
    LightLock_Unlock(&cerrojo_);
    return true;
}

bool OponenteLichess::estaOcupadoRed() const {
    LightLock_Lock(&cerrojo_);
    const bool ocupado = (estadoConexion_ == EstadoConexionLichess::ValidandoCuenta ||
                          estadoConexion_ == EstadoConexionLichess::BuscandoPartida);
    LightLock_Unlock(&cerrojo_);
    return ocupado;
}

} // namespace Ajedrez3DS
