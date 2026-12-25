#include "oponentes/OponenteLocalUDS.hpp"

#include <cstdlib>
#include <cstring>

namespace Ajedrez3DS {

namespace {

constexpr u32         ID_COMUNICACION_AJEDREZ3DS = 0x000A3D50;
constexpr u8          CANAL_DATOS_UDS            = 1;
constexpr const char* CLAVE_SALA_UDS             = "ajedrez3ds";

struct PaqueteJugadaUDS {
    char firma[4];      // "C3DS"
    char jugadaUCI[8];  // ej. "e2e4\0" o "e7e8q\0"
};

} // namespace

OponenteLocalUDS::~OponenteLocalUDS() {
    cerrarConexion();
}

bool OponenteLocalUDS::inicializarServicioUDS() {
    if (udsInicializado_) {
        return true;
    }

    const Result res = udsInit(0x3000, nullptr);
    if (R_FAILED(res)) {
        estado_        = EstadoLocalUDS::NoDisponible;
        mensajeEstado_ = "Wireless local UDS no disponible en esta consola/emulador.";
        return false;
    }

    udsInicializado_ = true;
    return true;
}

bool OponenteLocalUDS::iniciarComoAnfitrion() {
    cerrarConexion();
    if (!inicializarServicioUDS()) {
        return false;
    }

    esAnfitrion_ = true;
    std::memset(&redUds_, 0, sizeof(redUds_));
    std::memset(&contextoBind_, 0, sizeof(contextoBind_));

    udsGenerateDefaultNetworkStruct(&redUds_, ID_COMUNICACION_AJEDREZ3DS, 0, 2);

    const Result res = udsCreateNetwork(&redUds_,
                                        CLAVE_SALA_UDS,
                                        std::strlen(CLAVE_SALA_UDS) + 1,
                                        &contextoBind_,
                                        CANAL_DATOS_UDS,
                                        UDS_DEFAULT_RECVBUFSIZE);
    if (R_FAILED(res)) {
        estado_        = EstadoLocalUDS::Error;
        mensajeEstado_ = "No se pudo crear sala local UDS (activa el Wi-Fi de la 3DS).";
        return false;
    }

    redActiva_     = true;
    estado_        = EstadoLocalUDS::Conectado;
    mensajeEstado_ = "Sala UDS creada (Anfitrion: Blancas). Esperando invitado...";
    return true;
}

bool OponenteLocalUDS::buscarYUnirseComoInvitado() {
    cerrarConexion();
    if (!inicializarServicioUDS()) {
        return false;
    }

    esAnfitrion_   = false;
    estado_        = EstadoLocalUDS::BuscandoSala;
    mensajeEstado_ = "Buscando sala Ajedrez 3DS cercana...";

    constexpr std::size_t TAMANO_SCAN = 0x4000;
    u32* buferScan = static_cast<u32*>(std::malloc(TAMANO_SCAN));
    if (buferScan == nullptr) {
        estado_        = EstadoLocalUDS::Error;
        mensajeEstado_ = "Memoria insuficiente para escaneo UDS.";
        return false;
    }

    udsNetworkScanInfo* redes = nullptr;
    std::size_t totalRedes    = 0;

    const Result resScan = udsScanBeacons(buferScan,
                                          TAMANO_SCAN,
                                          &redes,
                                          &totalRedes,
                                          ID_COMUNICACION_AJEDREZ3DS,
                                          0,
                                          nullptr,
                                          false);

    if (R_FAILED(resScan) || totalRedes == 0 || redes == nullptr) {
        std::free(buferScan);
        estado_        = EstadoLocalUDS::Error;
        mensajeEstado_ = "No se encontro ninguna sala local Ajedrez 3DS cercana.";
        return false;
    }

    std::memset(&contextoBind_, 0, sizeof(contextoBind_));
    const Result resConn = udsConnectNetwork(&redes[0].network,
                                             CLAVE_SALA_UDS,
                                             std::strlen(CLAVE_SALA_UDS) + 1,
                                             &contextoBind_,
                                             UDS_BROADCAST_NETWORKNODEID,
                                             UDSCONTYPE_Client,
                                             CANAL_DATOS_UDS,
                                             UDS_DEFAULT_RECVBUFSIZE);
    std::free(buferScan);

    if (R_FAILED(resConn)) {
        estado_        = EstadoLocalUDS::Error;
        mensajeEstado_ = "Error al unirse a la sala local UDS.";
        return false;
    }

    redActiva_     = true;
    estado_        = EstadoLocalUDS::Conectado;
    mensajeEstado_ = "Conectado a sala UDS (Invitado: Negras).";
    return true;
}

void OponenteLocalUDS::cerrarConexion() {
    if (redActiva_) {
        if (esAnfitrion_) {
            udsDestroyNetwork();
        } else {
            udsDisconnectNetwork();
        }
        udsUnbind(&contextoBind_);
        redActiva_ = false;
    }

    if (udsInicializado_) {
        udsExit();
        udsInicializado_ = false;
    }

    estado_          = EstadoLocalUDS::Inactivo;
    esperandoJugada_ = false;
    jugadaRecibidaUCI_.clear();
}

bool OponenteLocalUDS::enviarJugadaLocal(const std::string& jugadaUCI) {
    if (!redActiva_ || jugadaUCI.empty()) {
        return false;
    }

    PaqueteJugadaUDS paquete{};
    std::memcpy(paquete.firma, "C3DS", 4);
    std::strncpy(paquete.jugadaUCI, jugadaUCI.c_str(), sizeof(paquete.jugadaUCI) - 1);

    const Result res = udsSendTo(UDS_BROADCAST_NETWORKNODEID,
                                 CANAL_DATOS_UDS,
                                 UDS_SENDFLAG_Default,
                                 &paquete,
                                 sizeof(paquete));
    return R_SUCCEEDED(res);
}

void OponenteLocalUDS::actualizarRecepcionNoBloqueante() {
    if (!redActiva_) {
        return;
    }

    PaqueteJugadaUDS paquete{};
    std::size_t bytesRecibidos = 0;
    const Result res = udsPullPacket(&contextoBind_, &paquete, sizeof(paquete), &bytesRecibidos, nullptr);

    if (R_SUCCEEDED(res) && bytesRecibidos >= sizeof(PaqueteJugadaUDS) &&
        std::memcmp(paquete.firma, "C3DS", 4) == 0) {
        paquete.jugadaUCI[sizeof(paquete.jugadaUCI) - 1] = '\0';
        jugadaRecibidaUCI_ = paquete.jugadaUCI;
        esperandoJugada_   = false;
    }
}

void OponenteLocalUDS::solicitarJugada(const std::string& /*notacionFen*/,
                                       const Tablero& /*tableroActual*/) {
    esperandoJugada_ = true;
}

bool OponenteLocalUDS::estaPensando() const {
    return esperandoJugada_ && jugadaRecibidaUCI_.empty();
}

bool OponenteLocalUDS::tieneJugadaLista() const {
    return !jugadaRecibidaUCI_.empty();
}

std::string OponenteLocalUDS::obtenerJugadaUCI() {
    std::string jugada = jugadaRecibidaUCI_;
    jugadaRecibidaUCI_.clear();
    esperandoJugada_ = false;
    return jugada;
}

void OponenteLocalUDS::cancelarBusqueda() {
    esperandoJugada_ = false;
    jugadaRecibidaUCI_.clear();
}

const char* OponenteLocalUDS::obtenerNombre() const {
    return esAnfitrion_ ? "Invitado Local (UDS)" : "Anfitrion Local (UDS)";
}

} // namespace Ajedrez3DS
