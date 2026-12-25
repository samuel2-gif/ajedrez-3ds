#pragma once

#include "oponentes/IOponente.hpp"

#include <3ds.h>
#include <cstdint>
#include <string>

namespace Ajedrez3DS {

/**
 * @brief Estado de conexion de la sesion con la Board API de Lichess.
 */
enum class EstadoConexionLichess : uint8_t {
    Desconectado = 0,
    SinToken,
    SinRed,
    ValidandoCuenta,
    CuentaLista,
    BuscandoPartida,
    EnPartidaEnLinea,
    PartidaFinalizada,
    ErrorConexion
};

/**
 * @brief Ritmos soportados oficialmente por la Board API de Lichess.
 *        (Nota: Blitz solo se permite en retos directos o contra la IA de Lichess.)
 */
enum class RitmoLichessBoardAPI : uint8_t {
    Rapida10Mas0 = 0,
    Rapida15Mas10,
    Clasica30Mas0,
    Correspondencia3Dias
};

/**
 * @brief Oponente multijugador en linea conectado a Lichess Board API mediante
 *        3ds-curl + 3ds-mbedtls sobre socInit() (sin usar httpc).
 *
 * Arquitectura no bloqueante:
 * - Todas las llamadas HTTPS y el stream NDJSON corren en un hilo secundario
 *   creado con threadCreate() y sincronizado con LightLock para mantener 60 FPS.
 * - Fair Play: expone estaPartidaFinalizadaEnServidor() para que Aplicacion
 *   mantenga bloqueado cualquier analisis hasta el cierre definitivo del servidor.
 */
class OponenteLichess final : public IOponente {
public:
    OponenteLichess();
    ~OponenteLichess() override;

    OponenteLichess(const OponenteLichess&) = delete;
    OponenteLichess& operator=(const OponenteLichess&) = delete;

    /**
     * @brief Inicializa socInit() y curl_global_init() de forma segura y lee lichess_token.txt.
     */
    bool inicializarRedYToken();

    /**
     * @brief Detiene cualquier hilo activo y libera socExit() / curl_global_cleanup().
     */
    void finalizarRed();

    /**
     * @brief Valida el token con GET /api/account en un hilo secundario sin congelar la UI.
     */
    void validarCuentaAsincrona();

    /**
     * @brief Valida un token nuevo (desde swkbd o QR) con GET /api/account en hilo secundario;
     *        solo si Lichess devuelve 200 OK lo guarda en sdmc:/3ds/chess_3ds/lichess_token.txt.
     */
    void validarYGuardarTokenAsincrono(const std::string& tokenCandidato);

    /**
     * @brief Inicia busqueda con POST /api/board/seek y luego escucha el stream NDJSON.
     */
    void buscarPartidaAsincrona(RitmoLichessBoardAPI ritmo);

    /**
     * @brief Envia la jugada local del usuario: POST /api/board/game/{gameId}/move/{moveUCI}.
     */
    bool enviarJugadaLocal(const std::string& jugadaUCI);

    /**
     * @brief Envia rendicion: POST /api/board/game/{gameId}/resign.
     */
    bool rendirseEnLinea();

    /**
     * @brief Envia oferta o aceptacion de tablas: POST /api/board/game/{gameId}/draw/yes.
     */
    bool ofrecerOAceptarTablas();

    // Interfaz IOponente
    void solicitarJugada(const std::string& notacionFen,
                         const Tablero& tableroActual) override;
    bool estaPensando() const override;
    bool tieneJugadaLista() const override;
    std::string obtenerJugadaUCI() override;
    void cancelarBusqueda() override;
    const char* obtenerNombre() const override;
    bool esHumanoLocal() const override { return false; }

    // Consultas de estado seguras entre hilos
    EstadoConexionLichess obtenerEstadoConexion() const;
    std::string           obtenerNombreUsuario() const;
    std::string           obtenerMensajeEstado() const;
    std::string           obtenerIdPartida() const;
    ColorPieza            obtenerColorJugadorLocal() const;
    bool                  estaPartidaFinalizadaEnServidor() const;
    bool                  tieneTokenCargado() const { return !tokenBearer_.empty(); }

private:
    enum class TipoAccionSaliente : uint8_t {
        Ninguna = 0,
        EnviarJugada,
        Rendirse,
        OfrecerTablas
    };

    struct AccionSalienteLichess {
        TipoAccionSaliente tipo = TipoAccionSaliente::Ninguna;
        char               idPartida[32] = {0};
        char               jugadaUCI[8]  = {0};
    };

    static constexpr int CAPACIDAD_COLA_POST = 16;

    static void hiloValidacionCuenta(void* arg);
    static void hiloBusquedaYStream(void* arg);
    static void hiloProcesadorColaPost(void* arg);
    static size_t callbackEscrituraString(void* ptr, size_t size, size_t nmemb, void* userdata);
    static size_t callbackStreamNDJSON(void* ptr, size_t size, size_t nmemb, void* userdata);
    static int    callbackProgresoCancelacion(void* clientp, int64_t dltotal, int64_t dlnow, int64_t ultotal, int64_t ulnow);

    void procesarLineaNDJSON(const std::string& lineaJson);
    bool ejecutarPeticionPostSimple(const std::string& url, const std::string& cuerpoFormulario, std::string& respuestaSalida);
    bool encolarAccionSaliente(TipoAccionSaliente tipo, const std::string& jugadaUCI);
    void iniciarHiloColaPost();
    void detenerHiloColaPost();
    void detenerHiloActivo();

    u32*                  buferSoc_            = nullptr;
    bool                  redInicializada_     = false;
    std::string           tokenBearer_;
    bool                  guardarTokenSiValido_ = false;

    mutable LightLock     cerrojo_{};
    Thread                hiloRed_             = nullptr;
    bool                  cancelarHilo_        = false;
    RitmoLichessBoardAPI  ritmoSolicitado_     = RitmoLichessBoardAPI::Rapida10Mas0;

    // Cola circular estatica para peticiones POST asincronas (move/resign/draw)
    // Protege aptMainLoop() de bloqueos de red (cero curl_easy_perform en hilo principal)
    mutable LightLock     cerrojoColaPost_{};
    LightEvent            eventoColaPost_{};
    Thread                hiloColaPost_        = nullptr;
    bool                  detenerColaPost_     = false;
    AccionSalienteLichess colaPost_[CAPACIDAD_COLA_POST]{};
    int                   indiceLecturaPost_   = 0;
    int                   indiceEscrituraPost_ = 0;
    int                   elementosColaPost_   = 0;

    EstadoConexionLichess estadoConexion_      = EstadoConexionLichess::Desconectado;
    std::string           nombreUsuario_;
    char                  nombreRivalSeguro_[48] = "Rival Lichess";
    std::string           idPartidaActual_;
    std::string           mensajeEstado_       = "Sin conectar.";
    ColorPieza            colorJugadorLocal_   = ColorPieza::Blancas;

    // Sincronizacion de jugadas recibidas desde el stream NDJSON
    std::string           buferLineaParcial_;
    std::size_t           cantidadJugadasProcesadas_ = 0;
    std::string           jugadaPendienteRivalUCI_;
    bool                  esperandoRival_            = false;
    bool                  partidaFinalizadaServidor_ = false;
};

} // namespace Ajedrez3DS
