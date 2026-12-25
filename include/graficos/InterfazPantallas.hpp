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

    void dibujarBarraControlesConGlifos(const GestorDeSprites& gestorSprites);
    void dibujarBarraLateralTinta(const GestorDeSprites& gestorSprites,
                                  bool modoTintaActivo,
                                  const LienzoDeTinta& lienzoDeTinta);

    void dibujarModalFinPartida(const GestorDeSprites& gestorSprites,
                                EstadoPartida estadoPartida,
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
