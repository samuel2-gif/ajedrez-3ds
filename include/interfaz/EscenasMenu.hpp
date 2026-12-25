#pragma once

#include "entrada/GestorDeEntrada.hpp"
#include "graficos/GestorDeSprites.hpp"

#include <citro2d.h>
#include <cstdint>
#include <string>
#include <vector>

namespace Ajedrez3DS {

/**
 * @brief Preferencias persistentes del usuario almacenadas en sdmc:/3ds/chess_3ds/ajustes.cfg.
 */
struct AjustesUsuario {
    int         volumenMusicaPorcentaje  = 70;
    int         volumenEfectosPorcentaje = 85;
    std::string nombreTema               = "predeterminado";

    bool cargarDesdeSD();
    bool guardarEnSD() const;
    static std::vector<std::string> escanearPacksEnSD();
};

/**
 * @brief Parametros seleccionados en la pantalla CONFIG_PARTIDA antes de jugar Pass & Play.
 */
struct OpcionesInicioPartida {
    int  indiceRitmoTiempo   = 3; // 0: Sin reloj, 1: 3+2, 2: 5+0, 3: 10+0
    bool modoTintaPermitido  = true;
    bool sonidoHabilitado    = true;

    int obtenerSegundosIniciales() const;
    int obtenerIncrementoSegundos() const;
    const char* obtenerEtiquetaRitmo() const;
};

enum class AccionMenuPrincipal : uint8_t {
    Ninguna = 0,
    ContinuarAutoguardado,
    AbrirConfigPassAndPlay,
    AbrirSelectorBot,
    AbrirEntrenador,
    AbrirPuzzles,
    AbrirArcade,
    AbrirConectividad,
    AbrirPersonalizar,
    AbrirAjustes,
    SalirAplicacion
};

enum class AccionConfigPartida : uint8_t {
    Ninguna = 0,
    IniciarPartida,
    VolverAlMenu
};

enum class AccionMenuPausa : uint8_t {
    Ninguna = 0,
    Reanudar,
    ReiniciarPartida,
    GuardarPGN,
    AbrirAjustes,
    SalirAlMenu
};

enum class AccionPantallaAjustes : uint8_t {
    Ninguna = 0,
    CambioVolumen,
    CambioTema,
    GuardarYVolver
};

/**
 * @brief Modulo de interfaz para todas las pantallas de navegacion fuera del tablero:
 *        MENU_PRINCIPAL, CONFIG_PARTIDA, PAUSA y AJUSTES.
 *
 * Mantiene la logica de menues desacoplada de Aplicacion y reutiliza el C2D_TextBuf
 * de InterfazPantallas para garantizar cero asignaciones en el bucle de 60 FPS.
 */
class EscenasMenu {
public:
    void reiniciarNavegacion();
    void prepararPantallaAjustes(const AjustesUsuario& ajustesActuales);
    void actualizarAnimacionFondo();

    // --- MENU_PRINCIPAL ---
    AccionMenuPrincipal actualizarMenuPrincipal(const EstadoEntrada& entrada,
                                                bool hayAutoguardado,
                                                bool& reprodujoClic);
    void dibujarMenuPrincipalSuperior(C2D_TextBuf buferTexto,
                                      const GestorDeSprites& gestorSprites,
                                      bool esNew3DS,
                                      const std::string& tituloInicioPersonalizado = "");
    void dibujarMenuPrincipalInferior(C2D_TextBuf buferTexto,
                                      const GestorDeSprites& gestorSprites,
                                      bool hayAutoguardado);

    // --- CONFIG_PARTIDA ---
    AccionConfigPartida actualizarConfigPartida(const EstadoEntrada& entrada,
                                                OpcionesInicioPartida& opciones,
                                                bool& reprodujoClic);
    void dibujarConfigPartidaSuperior(C2D_TextBuf buferTexto,
                                      const GestorDeSprites& gestorSprites,
                                      const OpcionesInicioPartida& opciones);
    void dibujarConfigPartidaInferior(C2D_TextBuf buferTexto,
                                      const GestorDeSprites& gestorSprites,
                                      const OpcionesInicioPartida& opciones);

    // --- PAUSA (overlay sobre la pantalla tactil de partida) ---
    AccionMenuPausa actualizarPausa(const EstadoEntrada& entrada, bool& reprodujoClic);
    void dibujarOverlayPausa(C2D_TextBuf buferTexto,
                             const GestorDeSprites& gestorSprites,
                             bool esPartidaEnLinea = false);

    // --- AJUSTES ---
    AccionPantallaAjustes actualizarAjustes(const EstadoEntrada& entrada,
                                            AjustesUsuario& ajustes,
                                            bool& reprodujoClic);
    void dibujarAjustesSuperior(C2D_TextBuf buferTexto,
                                const GestorDeSprites& gestorSprites,
                                const AjustesUsuario& ajustes,
                                bool dspDisponible);
    void dibujarAjustesInferior(C2D_TextBuf buferTexto,
                                const GestorDeSprites& gestorSprites,
                                const AjustesUsuario& ajustes);

private:
    void dibujarFondoMaderaDesplazable(const GestorDeSprites& gestorSprites, float ancho, float alto);
    void dibujarTextoSimple(C2D_TextBuf buferTexto,
                            float x,
                            float y,
                            float escala,
                            uint32_t color,
                            const char* texto,
                            float profundidadZ = 0.90f);

    float desplazamientoFondo_       = 0.0f;

    // Estado de MENU_PRINCIPAL
    int   indiceModoSeleccionado_    = 0; // 0..7
    bool  mostrarAvisoProximamente_  = false;
    int   indiceModoProximamente_    = 0;

    // Estado de CONFIG_PARTIDA
    int   indiceFilaConfig_          = 0; // 0: Ritmo, 1: Tinta, 2: Sonido, 3: Jugar, 4: Volver

    // Estado de PAUSA
    int   indiceOpcionPausa_         = 0; // 0..4

    // Estado de AJUSTES
    int                      indiceFilaAjustes_ = 0; // 0: Musica, 1: SFX, 2: Tema, 3: Guardar y Volver
    std::vector<std::string> packsDisponibles_;
    int                      indicePackActual_  = 0;
};

} // namespace Ajedrez3DS
