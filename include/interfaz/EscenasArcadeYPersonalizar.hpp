#pragma once

#include "audio/BancoDeAudio.hpp"
#include "conectividad/GestorPacksSD.hpp"
#include "conectividad/GestorQR.hpp"
#include "entrada/GestorDeEntrada.hpp"
#include "graficos/FotoBotPersonalizada.hpp"
#include "graficos/GestorDeSprites.hpp"
#include "modos/ConfiguracionPartida.hpp"
#include "modos/GestorDeProgreso.hpp"
#include "oponentes/OponenteMotorPropio.hpp"

#include <citro2d.h>
#include <cstdint>
#include <string>
#include <vector>

namespace Ajedrez3DS {

/**
 * @brief Opciones de rival y bando elegidas al iniciar una partida de Modo Arcade.
 */
struct ConfigInicioArcade {
    bool                    contraBot        = false;
    PerfilRivalBot          perfilBot;
    int                     indiceBot        = 0;
    PreferenciaColorJugador preferenciaColor = PreferenciaColorJugador::Blancas;
};

enum class AccionSelectorArcade : uint8_t {
    Ninguna = 0,
    IniciarPartidaArcade,
    AbrirManualArcade,
    VolverAlMenu
};

enum class AccionPersonalizar : uint8_t {
    Ninguna = 0,
    GuardarYVolver,
    JugarContraBotPersonalizado
};

/**
 * @brief Escenas del Paso 4 (Fase 2.5):
 *        1. Selector de Modos Arcade y Mutadores combinables (offline Pass & Play).
 *        2. Pantalla de privacidad entre turnos para Niebla de Guerra (cierre de tapa o boton "Listo").
 *        3. Pantalla PERSONALIZAR: cosmeticos, podometro con tope diario y editor de paleta RGB en vivo.
 */
class EscenasArcadeYPersonalizar {
public:
    // --- SELECTOR ARCADE ---
    void prepararSelectorArcade();
    AccionSelectorArcade actualizarSelectorArcade(const EstadoEntrada& entrada,
                                                  ConfiguracionPartida& configuracionSalida,
                                                  ConfigInicioArcade& inicioSalida,
                                                  bool& reprodujoClic);
    void dibujarSelectorArcadeSuperior(C2D_TextBuf buferTexto, const GestorDeSprites& gestorSprites);
    void dibujarSelectorArcadeInferior(C2D_TextBuf buferTexto, const GestorDeSprites& gestorSprites);
    int  obtenerIndiceVarianteArcade() const { return indiceVarianteArcade_; }

    // --- MINI-MANUAL INTERACTIVO DE MODOS ARCADE ---
    void prepararManualArcade(int indiceModoInicial);
    bool actualizarManualArcade(const EstadoEntrada& entrada, bool& reprodujoClic);
    void dibujarManualArcadeSuperior(C2D_TextBuf buferTexto, const GestorDeSprites& gestorSprites);
    void dibujarManualArcadeInferior(C2D_TextBuf buferTexto, const GestorDeSprites& gestorSprites);

    // --- PANTALLA PRIVACIDAD NIEBLA DE GUERRA ---
    bool actualizarPrivacidadNiebla(const EstadoEntrada& entrada);
    void dibujarPrivacidadNieblaInferior(C2D_TextBuf buferTexto,
                                         const GestorDeSprites& gestorSprites,
                                         const char* nombreSiguienteJugador);

    // --- PERSONALIZAR (Cosmeticos + RGB + Audio/Sprites/Bots SD + Escaner QR) ---
    void prepararPersonalizar(const GestorDeProgreso& progreso);
    void refrescarListasContenidoSD(const GestorDeProgreso& progreso);
    AccionPersonalizar actualizarPersonalizar(const EstadoEntrada& entrada,
                                              GestorDeProgreso& progreso,
                                              GestorDeSprites& gestorSprites,
                                              BancoDeAudio& bancoDeAudio,
                                              GestorQR& gestorQr,
                                              GestorPacksSD& gestorPacks,
                                              BotPersonalizadoSD& botElegidoSalida,
                                              bool& reprodujoClic);
    void dibujarPersonalizarSuperior(C2D_TextBuf buferTexto,
                                     const GestorDeSprites& gestorSprites,
                                     const GestorDeProgreso& progreso,
                                     const GestorQR& gestorQr,
                                     const GestorPacksSD& gestorPacks);
    void dibujarPersonalizarInferior(C2D_TextBuf buferTexto,
                                     const GestorDeSprites& gestorSprites,
                                     const GestorDeProgreso& progreso,
                                     const GestorQR& gestorQr,
                                     const GestorPacksSD& gestorPacks);

private:
    void dibujarTextoSimple(C2D_TextBuf buferTexto,
                            float x,
                            float y,
                            float escala,
                            uint32_t color,
                            const char* texto,
                            float profundidadZ = 0.90f);

    // Estado de Selector Arcade y Mini-Manual
    int                         indiceVarianteArcade_        = 0; // 0: KOTH, 1: Horda, 2: Niebla, 3: Atomico, 4: Rey Armado
    int                         indiceManualArcade_          = 0; // 0..4 (hojeo dentro del manual)
    bool                        toggleCaballoTeletransporte_ = false;
    bool                        togglePeonEscudo_            = false;
    bool                        arcadeContraBot_             = false;
    int                         indiceBotArcade_             = 1; // Por defecto Capitan Veloz (Stockfish)
    PreferenciaColorJugador     preferenciaColorArcade_      = PreferenciaColorJugador::Blancas;
    std::vector<PerfilRivalBot> catalogoBotsArcade_;

    // Estado de Personalizar (0=Accesorios, 1=RGB, 2=Audio, 3=Sprites, 4=Bots QR)
    int  pestanaPersonalizar_          = 0;
    int  objetivoColorRGB_             = 0; // 0: Casilla clara, 1: Casilla oscura, 2: Tinta
    int  indiceCosmeticoSeleccionado_  = 0; // 0 = Ninguno, 1..8 = cosmeticos

    // Listas dinamicas de contenido personalizado en SD (viven en heap via std::vector)
    std::vector<EntradaContenidoSD> listaMusicaSD_;
    std::vector<EntradaContenidoSD> listaSfxSD_;
    std::vector<EntradaContenidoSD> listaPiezasSD_;
    std::vector<EntradaContenidoSD> listaCosmeticosSD_;
    std::vector<EntradaContenidoSD> listaMenusSD_;
    std::vector<BotPersonalizadoSD> listaBotsSD_;

    int         indiceMusicaSel_     = 0;
    int         indiceSfxSel_        = 0;
    int         indicePiezasSel_     = 0;
    int         indiceCosmPackSel_   = 0;
    int         indiceMenuPackSel_   = 0;
    int         indiceBotSel_        = 0;
    int         subgrupoLista_       = 0; // 0=primera lista (Musica/Piezas), 1=segunda (SFX/Cosmeticos)
    std::string mensajePersonalizar_;

    // Creador / Editor de Bots nativo (swkbd + avatar + Skill 0..20 + Foto SD/Camara + Ver QR)
    bool                     creandoBot_       = false;
    bool                     mostrandoQrBot_   = false;
    std::string              botEditId_;
    std::string              botNuevoNombre_   = "Mi Bot";
    std::string              botNuevoFrase_    = "Buena partida!";
    int                      botNuevoAvatar_   = 0;  // 0..4
    int                      botNuevoSkill_    = 10; // 0..20 (~1600 ELO)
    std::vector<std::string> fotosDisponiblesSD_;
    int                      indiceFotoBotSel_ = 0;  // 0 = generico, >=1 = archivo .bmp en SD
    FotoBotPersonalizada     fotoBotPreview_;
};

} // namespace Ajedrez3DS
