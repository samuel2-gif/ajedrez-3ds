#pragma once

#include "oponentes/IOponente.hpp"

#include <3ds.h>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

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
    Rapida10Mas5,
    Rapida15Mas10,
    Rapida20Mas0,
    Clasica30Mas0,
    Clasica30Mas20,
    Correspondencia1Dia,
    Correspondencia3Dias,
    Correspondencia7Dias
};

/**
 * @brief Variantes de Lichess compatibles con el motor local de Ajedrez 3DS.
 */
enum class VarianteLichessBoardAPI : uint8_t {
    Estandar = 0,
    ReyDeLaColina,
    Horda,
    Atomico
};

/**
 * @brief Ritmos rapidos para Practica vs IA de Lichess (/api/challenge/ai).
 */
enum class RitmoIALichess : uint8_t {
    Blitz5Mas0 = 0,
    Rapida10Mas0,
    Rapida15Mas10
};

/**
 * @brief Preferencia de color para retos contra la IA de Lichess.
 */
enum class ColorDesafioLichess : uint8_t {
    Aleatorio = 0,
    Blancas,
    Negras
};

/**
 * @brief Datos de ambos jugadores extraidos del evento gameFull de Lichess.
 */
struct InfoJugadoresLichess {
    std::string nombreBlancas = "Blancas";
    std::string eloBlancas    = "----";
    std::string nombreNegras  = "Negras";
    std::string eloNegras     = "----";
    ColorPieza  colorLocal    = ColorPieza::Blancas;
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
     * @brief Detiene limpiamente todos los hilos de partida (stream y cola POST) y cierra
     *        sus handles CURL* sin desmontar socInit/curl_global_init a mitad de sesion.
     */
    void detenerPartidaActiva();

    /**
     * @brief Detiene cualquier hilo activo y libera socExit() / curl_global_cleanup() al cerrar la app.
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
     * @brief Cierra la sesion activa, limpia el token en memoria y borra lichess_token.txt de la SD.
     */
    void cerrarSesionYBorrarToken();

    /**
     * @brief Inicia busqueda con POST /api/board/seek y luego escucha el stream NDJSON.
     */
    void buscarPartidaAsincrona(RitmoLichessBoardAPI ritmo,
                                bool porPuntos = false,
                                VarianteLichessBoardAPI variante = VarianteLichessBoardAPI::Estandar);

    /**
     * @brief Inicia una partida online de practica contra la IA de Lichess (POST /api/challenge/ai)
     *        y se conecta directo al stream /api/board/game/stream/{gameId}.
     */
    void desafiarIALichessAsincrono(int nivelIA = 1,
                                    ColorDesafioLichess color = ColorDesafioLichess::Aleatorio,
                                    RitmoIALichess ritmo = RitmoIALichess::Rapida10Mas0);

    /**
     * @brief Envia un reto amistoso 10+0 a un usuario de Lichess (POST /api/challenge/{username}).
     */
    void retarAmigoAsincrono(const std::string& nombreUsuarioRival);

    /**
     * @brief Reconecta a una partida activa detectada en GET /api/account/playing.
     */
    void reconectarPartidaActivaAsincrona();

    /**
     * @brief Envia la jugada local del usuario: POST /api/board/game/{gameId}/move/{moveUCI}.
     */
    bool enviarJugadaLocal(const std::string& jugadaUCI);

    /**
     * @brief Envia rendicion: POST /api/board/game/{gameId}/resign.
     */
    bool rendirseEnLinea();

    /**
     * @brief Aborta la partida (solo valido en los primeros 2 movimientos): POST /abort.
     */
    bool abortarPartida();

    /**
     * @brief Envia oferta o aceptacion de tablas: POST /api/board/game/{gameId}/draw/yes.
     */
    bool ofrecerOAceptarTablas();

    /**
     * @brief Rechaza una oferta de tablas del rival: POST /api/board/game/{gameId}/draw/no.
     */
    bool rechazarTablas();

    /**
     * @brief Reclama victoria cuando Lichess reporta opponentGone: POST /claim-victory.
     */
    bool reclamarVictoria();

    /**
     * @brief Envia un mensaje de chat rapido a la sala del jugador: POST /chat (room=player).
     */
    bool enviarMensajeChat(const std::string& texto);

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
    std::string             obtenerEstadoFinalServidor() const;
    std::string             obtenerGanadorServidor() const;
    InfoJugadoresLichess    obtenerInfoJugadores() const;
    bool                    rivalOfrecioTablas() const;
    bool                    rivalDesconectadoReclamable() const;
    std::string             obtenerIdPartidaEnCursoDetectada() const;
    VarianteLichessBoardAPI obtenerVarianteActiva() const;
    std::string             obtenerLineaDiagnostico() const;
    bool                    consumirResincronizacionTablero(std::vector<std::string>& movesSalida);
    bool                    estaOcupadoRed() const;
    bool                    tieneTokenCargado() const { return !tokenBearer_.empty(); }

private:
    enum class TipoAccionSaliente : uint8_t {
        Ninguna = 0,
        EnviarJugada,
        Rendirse,
        AbortarPartida,
        OfrecerTablas,
        RechazarTablas,
        ReclamarVictoria,
        EnviarChat
    };

    struct AccionSalienteLichess {
        TipoAccionSaliente tipo = TipoAccionSaliente::Ninguna;
        char               idPartida[32] = {0};
        char               jugadaUCI[8]  = {0};
        char               textoChat[64] = {0};
    };

    enum class ModoInicioLichess : uint8_t {
        BuscarPublica = 0,
        DesafioIA,
        RetarAmigo,
        ReconectarActiva
    };

    static constexpr int CAPACIDAD_COLA_POST = 16;

    static void hiloValidacionCuenta(void* arg);
    static void hiloBusquedaYStream(void* arg);
    static size_t callbackEscrituraString(void* ptr, size_t size, size_t nmemb, void* userdata);
    static size_t callbackStreamNDJSON(void* ptr, size_t size, size_t nmemb, void* userdata);
    static int    callbackProgresoCancelacion(void* clientp, int64_t dltotal, int64_t dlnow, int64_t ultotal, int64_t ulnow);

    void procesarLineaNDJSON(const std::string& lineaJson);
    bool ejecutarPeticionPostSimple(const std::string& url,
                                    const std::string& cuerpoFormulario,
                                    std::string& respuestaSalida,
                                    int* codigoCurlSalida = nullptr,
                                    long* codigoHttpSalida = nullptr);
    bool encolarAccionSaliente(TipoAccionSaliente tipo,
                               const std::string& jugadaUCI,
                               const std::string& textoChat = "");
    void limpiarColaPost();
    void detenerHiloActivo();

    u32*                  buferSoc_            = nullptr;
    bool                  redInicializada_     = false;
    std::string           tokenBearer_;
    bool                  guardarTokenSiValido_ = false;

    mutable LightLock     cerrojo_{};
    Thread                hiloRed_             = nullptr;
    bool                  cancelarHilo_        = false;
    ModoInicioLichess       modoInicio_          = ModoInicioLichess::BuscarPublica;
    RitmoLichessBoardAPI    ritmoSolicitado_     = RitmoLichessBoardAPI::Rapida10Mas0;
    bool                    partidaPorPuntos_    = false;
    VarianteLichessBoardAPI varianteSolicitada_  = VarianteLichessBoardAPI::Estandar;
    int                     nivelIALichess_      = 1;
    ColorDesafioLichess     colorDesafioIA_      = ColorDesafioLichess::Aleatorio;
    RitmoIALichess          ritmoDesafioIA_      = RitmoIALichess::Rapida10Mas0;
    std::string             usuarioAmigoRetar_;
    std::string             idPartidaDetectada_;

    // Cola circular estatica para peticiones POST salientes (move/resign/draw/abort/chat)
    // Consumida en el mismo hilo unico hiloRed_ mediante curl_multi (cero contencion sobre soc:u).
    mutable LightLock     cerrojoColaPost_{};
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
    std::string              buferLineaParcial_;
    std::size_t              cantidadJugadasProcesadas_ = 0;
    std::deque<std::string>  jugadasPendientesRivalUCI_;
    std::vector<std::string> historialMovesServidor_;
    bool                     requiereResincronizacion_  = false;
    bool                     esperandoRival_            = false;
    bool                    partidaFinalizadaServidor_ = false;
    bool                    rivalOfrecioTablas_        = false;
    bool                    rivalDesconectado_         = false;
    std::string             estadoFinalServidor_;
    std::string             ganadorServidor_;
    InfoJugadoresLichess    infoJugadores_{};

    // Diagnostico compacto en vivo (POST /move, stream NDJSON y latencia en ms)
    std::string             ultimoPostUci_           = "-";
    int                     ultimoPostCurl_          = 0;
    long                    ultimoPostHttp_          = 0;
    std::string             ultimoPostError_;
    int                     eventosStreamRecibidos_  = 0;
    int                     totalMovesEnStream_      = 0;
    std::string             ultimoMoveRivalEnCola_   = "-";
    std::string             ultimoStatusStream_      = "-";
    uint64_t                marcaFinPostMs_          = 0;
    uint32_t                latenciaPostMs_          = 0;
    uint32_t                latenciaRivalMs_         = 0;
};

} // namespace Ajedrez3DS
