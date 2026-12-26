#pragma once

#include "ajedrez/HistorialPartida.hpp"
#include "ajedrez/Tablero.hpp"
#include "analisis/AnalizadorPartida.hpp"
#include "audio/BancoDeAudio.hpp"
#include "conectividad/GestorPacksSD.hpp"
#include "conectividad/GestorQR.hpp"
#include "conectividad/GestorStreetPass.hpp"
#include "entrada/DetectorSoplidoMicrofono.hpp"
#include "entrada/GestorDeEntrada.hpp"
#include "graficos/FotoBotPersonalizada.hpp"
#include "graficos/GestorDeSprites.hpp"
#include "graficos/InterfazPantallas.hpp"
#include "graficos/RenderizadorTablero.hpp"
#include "interfaz/EscenasArcadeYPersonalizar.hpp"
#include "interfaz/EscenasConectividad.hpp"
#include "interfaz/EscenasEntrenador.hpp"
#include "interfaz/EscenasMenu.hpp"
#include "modos/ConfiguracionPartida.hpp"
#include "modos/GestorDeProgreso.hpp"
#include "modos/MotorVariantesArcade.hpp"
#include "nucleo/PersistenciaPartida.hpp"
#include "oponentes/IOponente.hpp"
#include "oponentes/OponenteHumano.hpp"
#include "oponentes/OponenteLichess.hpp"
#include "oponentes/OponenteLocalUDS.hpp"
#include "oponentes/OponenteMotorPropio.hpp"
#include "oponentes/OponenteStockfish.hpp"

#include <3ds.h>
#include <memory>
#include <string>

namespace Ajedrez3DS {

/**
 * @brief Maquina de estados completa de Ajedrez 3DS (Pasos 1, 2 y 3).
 */
enum class EstadoAplicacion : uint8_t {
    PantallaTitulo = 0,
    MenuPrincipal,
    ConfigPartida,
    SelectorBot,
    SelectorArcade,
    ManualArcade,
    Conectividad,
    Personalizar,
    EnPartida,
    PrivacidadNiebla,
    CoronandoPeon,
    Pausa,
    FinPartida,
    Ajustes,
    Analisis,
    Entrenador
};

enum class FaseTransicion : uint8_t {
    Ninguna = 0,
    FundidoSalida,
    FundidoEntrada
};

/**
 * @brief Coordinador central de Ajedrez 3DS.
 */
class Aplicacion {
public:
    bool inicializar();
    void ejecutarBuclePrincipal();
    void finalizar();

private:
    static void callbackAptHook(APT_HookType tipoEvento, void* parametro);
    static void hiloEscrituraAutosave(void* argumento);

    void iniciarHiloAutosave();
    void detenerHiloAutosave();
    void cambiarEstado(EstadoAplicacion nuevoEstado);
    void solicitarTransicion(EstadoAplicacion nuevoEstado);
    void actualizarTransicion();
    void aplicarVolumenesActuales();
    void iniciarPartidaLocal();
    void iniciarPartidaArcade(const ConfigInicioArcade& configArcade);
    void iniciarPartidaContraBot(const PerfilRivalBot& perfil,
                                 int indiceRival,
                                 PreferenciaColorJugador preferenciaColor = PreferenciaColorJugador::Blancas);
    void iniciarPartidaEnLineaLichess();
    void iniciarPartidaLocalUDS(bool comoAnfitrion);
    bool validarMovimientoConVariantes(Casilla origen, Casilla destino, Movimiento& validadoSalida) const;
    bool reanudarDesdeAutoguardado();
    void guardarAutoguardadoActual(bool escribirDirectoEnSuspension = false);
    bool registrarYVerificarTripleRepeticion();

    void reiniciarTableroYEstado();
    void actualizarAnimacionesYRelojes();
    void iniciarAnimacionPieza(const Pieza& pieza,
                               Casilla casillaOculta,
                               float origenX,
                               float origenY,
                               float destinoX,
                               float destinoY,
                               int duracionFotogramas = Constantes::FOTOGRAMAS_ANIMACION_PIEZA,
                               bool elevarConSombra = false);

    void procesarEntrada(const EstadoEntrada& entrada);
    void procesarEntradaPartida(const EstadoEntrada& entrada);
    void procesarEntradaCoronacionRadial(const EstadoEntrada& entrada);
    void procesarEntradaModalFinPartida(const EstadoEntrada& entrada);
    void procesarArrastreStylus(const EstadoEntrada& entrada);

    void renderizarEscenaActual(const EstadoEntrada& entrada);

    void manejarInteraccionCasilla(Casilla casillaObjetivo, bool activarAnimacion);
    void intentarEnviarMovimientoHumano(const Movimiento& movimientoValidado, bool usarAnimacion);
    void confirmarCoronacion(TipoPieza piezaElegida);
    void guardarPartidaEnSD();

    void procesarTurnoOponente();
    void ejecutarMovimientoValidado(const Movimiento& movimiento);
    void actualizarEstadoVisualJaque();
    IOponente* obtenerOponenteEnTurno();

    // Servicios de sistema y ciclo de vida
    bool             inicializada_         = false;
    bool             esNew3DS_             = false;
    bool             solicitudSalida_      = false;
    bool             mostrarMicroPerfilador_ = false;
    aptHookCookie    ganchoApt_{};
    EstadoAplicacion estadoActual_              = EstadoAplicacion::PantallaTitulo;
    EstadoAplicacion estadoRetornoAjustes_      = EstadoAplicacion::MenuPrincipal;
    EstadoAplicacion estadoRetornoAnalisis_     = EstadoAplicacion::MenuPrincipal;
    EstadoAplicacion estadoRetornoManualArcade_ = EstadoAplicacion::SelectorArcade;
    FaseTransicion   faseTransicion_            = FaseTransicion::FundidoEntrada;
    float            alfaTransicion_            = 1.0f;
    EstadoAplicacion estadoPendienteTransicion_ = EstadoAplicacion::PantallaTitulo;

    // Preferencias, escenas, analizador, progreso y variantes arcade
    AjustesUsuario             ajustes_;
    OpcionesInicioPartida      opcionesPartida_;
    EscenasMenu                escenasMenu_;
    EscenasEntrenador          escenasEntrenador_;
    EscenasArcadeYPersonalizar escenasArcade_;
    EscenasConectividad        escenasConectividad_;
    AnalizadorPartida          analizador_;
    GestorDeProgreso           progreso_;
    MotorVariantesArcade       motorArcade_;
    OponenteLichess            oponenteLichess_;
    OponenteLocalUDS           oponenteLocalUds_;
    GestorStreetPass           gestorStreetPass_;
    GestorQR                   gestorQr_;
    GestorPacksSD              gestorPacks_;
    bool                       jugandoEnLineaLichess_ = false;
    bool                       jugandoLocalUds_       = false;
    bool                       hayAutoguardado_       = false;
    bool                       tapaCerradaEnNiebla_  = false;
    bool                       revelarTurnoTrasTapa_ = false;

    ConfiguracionPartida configuracion_;
    Tablero              tablero_;
    HistorialPartida     historial_;
    EstadoPartida        estadoPartida_ = EstadoPartida::EnCurso;

    // Relojes por bando
    int segundosBlancas_       = Constantes::SEGUNDOS_INICIALES_RELOJ;
    int segundosNegras_        = Constantes::SEGUNDOS_INICIALES_RELOJ;
    int incrementoSegundos_    = 0;
    int contadorFotogramasSeg_ = 0;

    // Oponentes polimorficos (pueden ser Humano o Bot en cualquiera de los 2 bandos)
    std::unique_ptr<IOponente>      jugadorBlancas_;
    std::unique_ptr<IOponente>      jugadorNegras_;
    bool                            jugandoContraBot_       = false;
    bool                            jugandoArcade_          = false;
    bool                            botActualUsaStockfish_  = false;
    ColorPieza                      colorJugadorHumano_     = ColorPieza::Ninguno;
    PreferenciaColorJugador         ultimaPreferenciaColor_ = PreferenciaColorJugador::Blancas;
    ConfigInicioArcade              ultimaConfigArcade_{};
    int                             indiceBotActivo_        = -1;
    PerfilRivalBot                  perfilBotActivo_;
    BotPersonalizadoSD              botPersonalizadoActivo_;
    FotoBotPersonalizada            fotoBotEnPartida_;
    bool                            turnoSolicitado_                = false;
    uint64_t                        tiempoInicioTurnoOponenteMs_    = 0;
    bool                            animacionOponenteEnCurso_       = false;
    EfectoSonido                    efectoPendienteFinAnimacion_    = EfectoSonido::MoverPieza;
    bool                            jaquePendienteFinAnimacion_     = false;

    // Arrastrar y soltar (drag & drop) con stylus
    bool     toquePendienteArrastre_        = false;
    Casilla  casillaOrigenPosibleArrastre_  = {-1, -1};
    uint16_t toqueInicialX_                 = 0;
    uint16_t toqueInicialY_                 = 0;
    int      fotogramasToqueMantenido_      = 0;
    bool     proximoMovimientoConAnimacion_ = true;

    // Modo Tinta (1024 segmentos) + borrado por soplido en microfono
    bool                     modoTintaFijo_ = false;
    LienzoDeTinta            lienzoDeTinta_;
    DetectorSoplidoMicrofono detectorMicrofono_;

    // Modales y coronacion radial
    EstadoModalesUI estadoModales_;
    Movimiento      movimientoPendienteCoronacion_;
    bool            arrastreRadialActivo_ = false;

    // Autoguardado no bloqueante con bufer estatico (cero heap en APTHOOK_ONSUSPEND)
    mutable LightLock cerrojoAutosave_{};
    LightEvent        eventoAutosave_{};
    Thread            hiloAutosave_         = nullptr;
    bool              detenerAutosave_      = false;
    bool              autosavePendiente_    = false;
    char              jsonAutosave_[4096]   = {0};

    // Registro de prefijos FEN para detectar tablas por triple repeticion
    std::vector<std::string> posicionesFenRepeticion_;

    // Subsistemas de hardware y presentacion
    GestorDeEntrada     gestorEntrada_;
    GestorDeSprites     gestorSprites_;
    InterfazPantallas   interfazPantallas_;
    BancoDeAudio        bancoDeAudio_;
    EstadoVisualTablero estadoVisual_;
    std::string         mensajeEstado_;
};

} // namespace Ajedrez3DS
