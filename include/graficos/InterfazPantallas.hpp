#pragma once

#include "ajedrez/HistorialPartida.hpp"
#include "ajedrez/Tablero.hpp"
#include "graficos/GestorDeSprites.hpp"
#include "graficos/RenderizadorTablero.hpp"
#include "modos/ConfiguracionPartida.hpp"
#include "nucleo/TiposAjedrez.hpp"

#include <citro2d.h>
#include <string>

namespace Ajedrez3DS {

/**
 * @brief Botones interactivos del modal de fin de partida.
 */
enum class AccionModalFinPartida : uint8_t {
    Ninguna = 0,
    Revancha,
    AnalizarPartida,
    GuardarPGN,
    Reiniciar
};

/**
 * @brief Estado de los modales superpuestos en la pantalla tactil inferior.
 */
struct EstadoModalesUI {
    bool mostrarModalFinPartida       = false;
    int  indiceFinPartidaSeleccionado = 0; // 0: Revancha, 1: Guardar PGN, 2: Reiniciar
};

enum class ModoCabeceraHUD : uint8_t {
    PassAndPlay = 0,
    VsBot,
    Arcade,
    Lichess,
    LocalUDS
};

/**
 * @brief Resumen de informacion que la pantalla superior (400x240) muestra al jugador.
 */
struct InformacionHUD {
    ModoCabeceraHUD modoCabecera               = ModoCabeceraHUD::PassAndPlay;
    const char*     nombreBlancas              = "Blancas";
    const char*   nombreNegras               = "Negras";
    int           segundosBlancas            = 600;
    int           segundosNegras             = 600;
    EstadoPartida estadoPartida              = EstadoPartida::EnCurso;
    bool          esNew3DS                   = false;
    bool          modoTintaActivo            = false;
    bool                  ocultarHistorialPrivacidad   = false;
    const char*           mensajeEstado                = "";
    bool                  mostrarRetratoBot            = false;
    IndiceSpritePersonaje avatarBot                    = IndiceSpritePersonaje::RivalElo1;
    const C2D_Image*      retratoOponentePersonalizado = nullptr;
    std::size_t           totalJugadas                 = 0;
    ColorPieza            colorJugadorHumano           = ColorPieza::Ninguno; // Ninguno = 2 humanos
    bool                  esPartidaLichess             = false;
    const char*           lineaTuLichess               = "";
    const char*           lineaRivalLichess            = "";
};

/**
 * @brief Coordina el renderizado de ambas pantallas de Nintendo 3DS con citro2d:
 *        - Pantalla superior (400x240): relojes por bando, turno, Fair Play, historial UCI y glifos fisicos 3DS.
 *        - Pantalla inferior (320x240): tablero 8x8 con coordenadas a-h / 1-8, barra tactil de tinta y modal nine-slice.
 */
class InterfazPantallas {
public:
    InterfazPantallas() = default;
    ~InterfazPantallas();

    InterfazPantallas(const InterfazPantallas&) = delete;
    InterfazPantallas& operator=(const InterfazPantallas&) = delete;

    bool inicializar();
    void finalizar();

    void renderizarFotograma(const Tablero& tablero,
                             const HistorialPartida& historial,
                             const GestorDeSprites& gestorSprites,
                             const EstadoVisualTablero& estadoVisual,
                             const ConfiguracionPartida& configuracion,
                             const InformacionHUD& informacionHud,
                             const EstadoModalesUI& estadoModales,
                             const LienzoDeTinta& lienzoDeTinta);

    // Primitivas para renderizar escenas de menu/config/ajustes/entrenador compartiendo bufer de texto
    void iniciarFotogramaEscena();
    void comenzarPantallaSuperior();
    void comenzarPantallaSuperiorDerecha();
    void comenzarPantallaInferior();
    void finalizarFotogramaEscena();
    C2D_TextBuf obtenerBuferTexto() const { return buferTextoDinamico_; }

    /**
     * @brief Actualiza las metricas de FPS, CPU ms, GPU ms y Linear RAM libre,
     *        y dibuja el overlay discreto del micro-perfilador en la pantalla superior.
     */
    void actualizarMetricasPerfilador();
    void dibujarMicroPerfilador();

    void dibujarEscenaPartidaSuperior(const Tablero& tablero,
                                      const HistorialPartida& historial,
                                      const GestorDeSprites& gestorSprites,
                                      const ConfiguracionPartida& configuracion,
                                      const InformacionHUD& informacionHud);

    void dibujarEscenaPartidaInferior(const Tablero& tablero,
                                      const GestorDeSprites& gestorSprites,
                                      const EstadoVisualTablero& estadoVisual,
                                      const ConfiguracionPartida& configuracion,
                                      const InformacionHUD& informacionHud,
                                      const EstadoModalesUI& estadoModales,
                                      const LienzoDeTinta& lienzoDeTinta);

    static AccionModalFinPartida detectarAccionFinPartidaEnToque(uint16_t posicionX, uint16_t posicionY);

    static void dibujarPanelNineSlice(float posicionX,
                                      float posicionY,
                                      float ancho,
                                      float alto,
                                      float profundidadZ,
                                      const GestorDeSprites& gestorSprites);

    /**
     * @brief Dibuja un recuadro interior oscuro limpio con borde sutil dorado/bronce
     *        para alojar bloques de texto legibles sin pegarlos sobre texturas.
     */
    static void dibujarCajaInterior(float posicionX,
                                    float posicionY,
                                    float ancho,
                                    float alto,
                                    float profundidadZ,
                                    uint32_t colorFondo = 0,
                                    uint32_t colorBorde = 0);

    /**
     * @brief Dibuja un boton, tarjeta o pestana usando las texturas dedicadas 16-bit de ui_hud.t3x
     *        (UiBotonVerde, UiBotonOscuro, UiBotonActivo, UiBotonBloqueado, UiPestanaActiva/Inactiva).
     */
    static void dibujarBotonTexturizado(float posicionX,
                                        float posicionY,
                                        float ancho,
                                        float alto,
                                        float profundidadZ,
                                        IndiceSpriteUiHud textura,
                                        const GestorDeSprites& gestorSprites);

    /**
     * @brief Dibuja una barra de progreso/volumen con riel oscuro y relleno dorado texturizado.
     */
    static void dibujarBarraProgresoTexturizada(float posicionX,
                                                float posicionY,
                                                float ancho,
                                                float alto,
                                                float fraccionCeroAUno,
                                                float profundidadZ,
                                                const GestorDeSprites& gestorSprites);

    /**
     * @brief Primitivas texturizadas 16-bit dedicadas para pantallas superiores de menus:
     *        fondo de club con patron sutil, cinta de titulo dorada, sub-tarjeta biselada y divisor.
     */
    static void dibujarPanelSuperiorDecorado(float posicionX, float posicionY, float ancho, float alto,
                                             float profundidadZ, const GestorDeSprites& gestorSprites);
    static void dibujarCabeceraTitulo(float posicionX, float posicionY, float ancho, float alto,
                                      float profundidadZ, const GestorDeSprites& gestorSprites);
    static void dibujarTarjetaInfo(float posicionX, float posicionY, float ancho, float alto,
                                   float profundidadZ, const GestorDeSprites& gestorSprites);
    static void dibujarDivisorDorado(float posicionX, float posicionY, float ancho, float alto,
                                     float profundidadZ, const GestorDeSprites& gestorSprites);

    /**
     * @brief Dibuja texto con salto de linea automatico (word-wrap real midiendo pixeles
     *        con C2D_TextGetDimensions) garantizando que nunca exceda anchoMaximo.
     *        Cero asignaciones en heap (usa bufer en pila). Devuelve la Y final tras la ultima linea.
     */
    static float dibujarTextoEnvuelto(C2D_TextBuf buferTexto,
                                      float posicionX,
                                      float posicionY,
                                      float anchoMaximo,
                                      float escala,
                                      uint32_t color,
                                      const char* texto,
                                      int maxLineas = 4,
                                      float interlineado = 0.0f,
                                      float profundidadZ = 0.90f);

private:
    void dibujarPantallaSuperior(const Tablero& tablero,
                                 const HistorialPartida& historial,
                                 const GestorDeSprites& gestorSprites,
                                 const ConfiguracionPartida& configuracion,
                                 const InformacionHUD& informacionHud);

    void dibujarPantallaInferior(const Tablero& tablero,
                                 const GestorDeSprites& gestorSprites,
                                 const EstadoVisualTablero& estadoVisual,
                                 const ConfiguracionPartida& configuracion,
                                 const InformacionHUD& informacionHud,
                                 const EstadoModalesUI& estadoModales,
                                 const LienzoDeTinta& lienzoDeTinta);

    void dibujarBarraControlesConGlifos(const GestorDeSprites& gestorSprites, bool modoLichess = false);
    void dibujarBarraLateralTinta(const GestorDeSprites& gestorSprites,
                                  bool modoTintaActivo,
                                  const LienzoDeTinta& lienzoDeTinta);

    void dibujarModalFinPartida(const GestorDeSprites& gestorSprites,
                                const InformacionHUD& informacionHud,
                                int indiceSeleccionado);

    void dibujarTexto(float posicionX,
                      float posicionY,
                      float escala,
                      uint32_t color,
                      const char* texto,
                      float profundidadZ = 0.90f);

    void inicializarTextosEstaticos();

    C3D_RenderTarget*   pantallaSuperior_        = nullptr;
    C3D_RenderTarget*   pantallaSuperiorDerecha_ = nullptr;
    C3D_RenderTarget*   pantallaInferior_        = nullptr;
    C2D_TextBuf         buferTextoDinamico_      = nullptr;
    C2D_TextBuf         buferTextoEstatico_      = nullptr;
    RenderizadorTablero renderizadorTablero_;

    // Textos estaticos pre-parseados una sola vez en inicializar() (cero C2D_TextParse por frame)
    C2D_Text            textoTitulosModo_[5]{};
    C2D_Text            textoNew3DS_{};
    C2D_Text            textoOld3DS_{};
    C2D_Text            textoHistorialTitulo_{};
    C2D_Text            textoSinJugadas_{};
    C2D_Text            textoHistorialOculto_{};
    C2D_Text            textoGlifos_[8]{};
    C2D_Text            textoLaterales_[3]{};
    C2D_Text            textoCoordenadasFila_[8]{};
    C2D_Text            textoCoordenadasColumna_[8]{};
    C2D_Text            textoFinTituloMate_{};
    C2D_Text            textoFinTituloTablas_{};
    C2D_Text            textoFinBotones_[4]{};

    // Estado del micro-perfilador en tiempo real (activable con SELECT + L + R)
    uint64_t            tiempoAnteriorMs_       = 0;
    float               fpsPromedio_            = 60.0f;
    float               tiempoCpuMs_            = 0.0f;
    float               tiempoGpuMs_            = 0.0f;
    uint32_t            linearRamLibreBytes_    = 0;
};

} // namespace Ajedrez3DS
