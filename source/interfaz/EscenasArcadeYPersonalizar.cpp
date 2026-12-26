#include "interfaz/EscenasArcadeYPersonalizar.hpp"

#include "graficos/InterfazPantallas.hpp"
#include "nucleo/PersistenciaPartida.hpp"

#include <3ds.h>
#include <cmath>
#include <cstdio>

namespace Ajedrez3DS {

namespace {

const uint32_t COLOR_FONDO          = C2D_Color32( 22,  25,  33, 255);
const uint32_t COLOR_TARJETA        = C2D_Color32( 46,  34,  24, 240);
const uint32_t COLOR_TARJETA_ACTIVA = C2D_Color32(118,  78,  38, 255);
const uint32_t COLOR_BOTON_OSCURO   = C2D_Color32( 66,  44,  28, 245);
const uint32_t COLOR_BOTON_VERDE    = C2D_Color32( 54, 128,  66, 255);
const uint32_t COLOR_BOTON_BLOQ     = C2D_Color32( 48,  48,  54, 220);
const uint32_t COLOR_BORDE_DORADO   = C2D_Color32(250, 214, 104, 255);
const uint32_t COLOR_TEXTO_CLARO    = C2D_Color32(246, 242, 232, 255);
const uint32_t COLOR_TEXTO_SUAVE    = C2D_Color32(198, 192, 178, 255);
const uint32_t COLOR_TEXTO_DORADO   = C2D_Color32(250, 212, 102, 255);
const uint32_t COLOR_TEXTO_OSCURO   = C2D_Color32( 46,  28,  16, 255);
const uint32_t COLOR_TEXTO_CREMA    = C2D_Color32(255, 248, 235, 255);
const uint32_t COLOR_FONDO_INTERIOR = C2D_Color32( 24,  15,  10, 215);
const uint32_t COLOR_SOMBRA_TEXTO   = C2D_Color32(  0,   0,   0, 192); // 0xC0000000 sombra paralela 1 px
const uint32_t COLOR_TEXTO_EXITO    = C2D_Color32(116, 226, 134, 255);

struct InfoVariante {
    const char*         nombre;
    const char*         reglaCorta;
    IndiceSpriteMutador icono;
    const char*         manualObjetivo;
    const char*         manualReglaEspecial;
    const char*         manualVictoria;
    const char*         manualLeyendaDiagrama;
};

constexpr int NUM_VARIANTES_ARCADE = 3;

constexpr InfoVariante VARIANTES_ARCADE[NUM_VARIANTES_ARCADE] = {
    {
        "Rey de la Colina",
        "Lleva tu Rey a d4, e4, d5 o e5 para ganar al instante.",
        IndiceSpriteMutador::ReyDeLaColina,
        "Objetivo: Controla el centro y escolta a tu Rey hacia la cima.",
        "Regla especial: Las 4 casillas centrales (d4, e4, d5, e5) forman la Colina.",
        "Victoria: Jaque mate clasico o colocar tu Rey en la Colina sin quedar en jaque.",
        "Lleva tu Rey blanco hacia las 4 casillas doradas centrales."
    },
    {
        "Horda",
        "36 peones blancos contra el ejercito negro completo.",
        IndiceSpriteMutador::Horda,
        "Objetivo: Blancas atacan con 36 peones; Negras resisten con piezas.",
        "Regla especial: Blancas no tienen Rey y sus peones pueden coronar.",
        "Victoria: Blancas ganan por mate; Negras ganan capturando todos los peones.",
        "Ejercito masivo de peones blancos contra piezas negras."
    },
    {
        "Ajedrez Atomico",
        "Capturar detona 3x3 completo (lados y esquinas); peones sobreviven.",
        IndiceSpriteMutador::Bomba,
        "Objetivo: Usa capturas explosivas 3x3 para destruir piezas cerca del Rey rival.",
        "Regla especial: Radio 3x3 completo (lados y esquinas). Peones adyacentes sobreviven; el resto cae.",
        "Victoria: Si el Rey explota, es jaque mate / derrota inmediata.",
        "Radio 3x3 completo (8 vecinas); peones sobreviven, Rey cae."
    }
};

bool enRect(uint16_t px, uint16_t py, float x, float y, float w, float h) {
    return px >= x && px <= (x + w) && py >= y && py <= (y + h);
}

void dibujarMarco(float x, float y, float w, float h, float g, float z, uint32_t color) {
    C2D_DrawRectSolid(x, y, z, w, g, color);
    C2D_DrawRectSolid(x, y + h - g, z, w, g, color);
    C2D_DrawRectSolid(x, y, z, g, h, color);
    C2D_DrawRectSolid(x + w - g, y, z, g, h, color);
}

uint8_t ajustarCanalRGB(uint8_t actual, int delta) {
    int nuevo = static_cast<int>(actual) + delta;
    if (nuevo < 30) nuevo = 30;
    if (nuevo > 255) nuevo = 255;
    return static_cast<uint8_t>(nuevo);
}

} // namespace

void EscenasArcadeYPersonalizar::dibujarTextoSimple(C2D_TextBuf buferTexto,
                                                    float x,
                                                    float y,
                                                    float escala,
                                                    uint32_t color,
                                                    const char* texto,
                                                    float profundidadZ) {
    if (buferTexto == nullptr || texto == nullptr || texto[0] == '\0') {
        return;
    }
    const float ix = std::floor(x);
    const float iy = std::floor(y);
    const float escalaLegible = (escala < 0.44f && escala >= 0.37f) ? 0.45f : escala;
    C2D_Text textoC2D{};
    C2D_TextParse(&textoC2D, buferTexto, texto);
    C2D_TextOptimize(&textoC2D);
    if (color != COLOR_TEXTO_OSCURO) {
        C2D_DrawText(&textoC2D, C2D_WithColor, ix + 1.0f, iy + 1.0f, profundidadZ - 0.002f,
                     escalaLegible, escalaLegible, COLOR_SOMBRA_TEXTO);
    }
    C2D_DrawText(&textoC2D, C2D_WithColor, ix, iy, profundidadZ, escalaLegible, escalaLegible, color);
}

// ============================================================================
// 1. SELECTOR DE MODOS ARCADE Y MUTADORES COMBINABLES
// ============================================================================

void EscenasArcadeYPersonalizar::prepararSelectorArcade() {
    indiceVarianteArcade_        = 0;
    toggleCaballoTeletransporte_ = false;
    togglePeonEscudo_            = false;
    catalogoBotsArcade_.clear();
    for (const auto& r : OponenteMotorPropio::obtenerCatalogoRivales()) {
        if (r.desbloqueadoAhora) {
            catalogoBotsArcade_.push_back(r);
        }
    }
    if (indiceBotArcade_ >= static_cast<int>(catalogoBotsArcade_.size())) {
        indiceBotArcade_ = 0;
    }
}

AccionSelectorArcade EscenasArcadeYPersonalizar::actualizarSelectorArcade(const EstadoEntrada& entrada,
                                                                          ConfiguracionPartida& configuracionSalida,
                                                                          ConfigInicioArcade& inicioSalida,
                                                                          bool& reprodujoClic) {
    reprodujoClic = false;
    if (catalogoBotsArcade_.empty()) {
        prepararSelectorArcade();
    }

    if (entrada.botonCancelar) {
        reprodujoClic = true;
        return AccionSelectorArcade::VolverAlMenu;
    }
    // Atajo [X] para abrir el mini-manual interactivo del modo seleccionado
    if (entrada.botonAlternarInsignias) {
        reprodujoClic = true;
        return AccionSelectorArcade::AbrirManualArcade;
    }

    if (entrada.desplazamientoCursorY != 0) {
        indiceVarianteArcade_ = (indiceVarianteArcade_ + entrada.desplazamientoCursorY + NUM_VARIANTES_ARCADE) % NUM_VARIANTES_ARCADE;
        reprodujoClic = true;
    }
    if (entrada.desplazamientoCursorX != 0 && arcadeContraBot_ && !catalogoBotsArcade_.empty()) {
        const int totalBots = static_cast<int>(catalogoBotsArcade_.size());
        indiceBotArcade_ = (indiceBotArcade_ + entrada.desplazamientoCursorX + totalBots) % totalBots;
        reprodujoClic = true;
    }

    bool iniciar = entrada.botonConfirmar;
    if (entrada.toqueNuevo) {
        const uint16_t px = entrada.posicionToqueX;
        const uint16_t py = entrada.posicionToqueY;

        // 3 variantes arcade v1.0 (y=24..114, tarjetas comodas de 28 px)
        for (int i = 0; i < NUM_VARIANTES_ARCADE; ++i) {
            const float by = 24.0f + i * 32.0f;
            if (enRect(px, py, 14.0f, by, 292.0f, 28.0f)) {
                indiceVarianteArcade_ = i;
                reprodujoClic         = true;
            }
        }
        // Fila Modo (2 Jug vs Vs. Bot) y Selector de Bot (y=128..150)
        if (enRect(px, py, 14.0f, 128.0f, 142.0f, 22.0f)) {
            arcadeContraBot_ = !arcadeContraBot_;
            reprodujoClic    = true;
        }
        if (enRect(px, py, 164.0f, 128.0f, 142.0f, 22.0f) && arcadeContraBot_ && !catalogoBotsArcade_.empty()) {
            indiceBotArcade_ = (indiceBotArcade_ + 1) % static_cast<int>(catalogoBotsArcade_.size());
            reprodujoClic    = true;
        }
        // Fila Color + Mutadores combinables (y=156..182)
        if (enRect(px, py, 14.0f, 156.0f, 94.0f, 26.0f)) {
            preferenciaColorArcade_ = static_cast<PreferenciaColorJugador>(
                (static_cast<int>(preferenciaColorArcade_) + 1) % 3
            );
            reprodujoClic = true;
        }
        if (enRect(px, py, 112.0f, 156.0f, 96.0f, 26.0f)) {
            toggleCaballoTeletransporte_ = !toggleCaballoTeletransporte_;
            reprodujoClic                = true;
        }
        if (enRect(px, py, 212.0f, 156.0f, 94.0f, 26.0f)) {
            togglePeonEscudo_ = !togglePeonEscudo_;
            reprodujoClic     = true;
        }
        // Botones inferiores: Volver (x=12..88), ? Como jugar (x=92..196), Jugar (x=200..308)
        if (enRect(px, py, 12.0f, 196.0f, 76.0f, 28.0f)) {
            reprodujoClic = true;
            return AccionSelectorArcade::VolverAlMenu;
        }
        if (enRect(px, py, 92.0f, 196.0f, 104.0f, 28.0f)) {
            reprodujoClic = true;
            return AccionSelectorArcade::AbrirManualArcade;
        }
        if (enRect(px, py, 200.0f, 196.0f, 108.0f, 28.0f)) {
            iniciar = true;
        }
    }

    if (iniciar) {
        reprodujoClic = true;
        configuracionSalida.esPartidaEnLinea                = false;
        configuracionSalida.modoReyDeLaColina               = (indiceVarianteArcade_ == 0);
        configuracionSalida.modoHorda                       = (indiceVarianteArcade_ == 1);
        configuracionSalida.modoNieblaDeGuerra              = false;
        configuracionSalida.modoAjedrezAtomico              = (indiceVarianteArcade_ == 2);
        configuracionSalida.mutadorReyConArma               = false;
        configuracionSalida.mutadorCaballoTeletransportador = toggleCaballoTeletransporte_;
        configuracionSalida.mutadorPeonAriete               = togglePeonEscudo_;

        inicioSalida.contraBot        = arcadeContraBot_;
        inicioSalida.preferenciaColor = preferenciaColorArcade_;
        inicioSalida.indiceBot        = indiceBotArcade_;
        if (!catalogoBotsArcade_.empty() && indiceBotArcade_ < static_cast<int>(catalogoBotsArcade_.size())) {
            inicioSalida.perfilBot = catalogoBotsArcade_[static_cast<std::size_t>(indiceBotArcade_)];
        }
        return AccionSelectorArcade::IniciarPartidaArcade;
    }

    return AccionSelectorArcade::Ninguna;
}

void EscenasArcadeYPersonalizar::dibujarSelectorArcadeSuperior(C2D_TextBuf buferTexto,
                                                               const GestorDeSprites& gestorSprites) {
    InterfazPantallas::dibujarPanelSuperiorDecorado(0.0f, 0.0f, 400.0f, 240.0f, 0.20f, gestorSprites);

    const InfoVariante& v = VARIANTES_ARCADE[indiceVarianteArcade_];

    // Tarjeta superior biselada 16-bit: icono Arcade 48x48 + titulo grande
    InterfazPantallas::dibujarTarjetaInfo(20.0f, 16.0f, 360.0f, 68.0f, 0.40f, gestorSprites);
    if (gestorSprites.tieneHojaMutadores()) {
        C2D_Image icoAr = gestorSprites.obtenerImagenMutador(v.icono);
        const float escAr = (icoAr.subtex != nullptr && icoAr.subtex->width > 0)
                                ? (48.0f / static_cast<float>(icoAr.subtex->width))
                                : 1.0f;
        C2D_DrawImageAt(icoAr, 34.0f, 26.0f, 0.60f, nullptr, escAr, escAr);
    }
    dibujarTextoSimple(buferTexto, 94.0f, 22.0f, 0.64f, COLOR_TEXTO_DORADO, v.nombre, 0.70f);
    char subModo[72];
    if (arcadeContraBot_ && !catalogoBotsArcade_.empty() &&
        indiceBotArcade_ < static_cast<int>(catalogoBotsArcade_.size())) {
        const PerfilRivalBot& bot = catalogoBotsArcade_[static_cast<std::size_t>(indiceBotArcade_)];
        std::snprintf(subModo, sizeof(subModo), "Arcade Vs. Bot: %s (%d)", bot.nombre, bot.eloEstimado);
    } else {
        std::snprintf(subModo, sizeof(subModo), "Modo Arcade: Pass & Play (2 jugadores)");
    }
    dibujarTextoSimple(buferTexto, 94.0f, 52.0f, 0.45f, COLOR_TEXTO_EXITO, subModo, 0.70f);

    // Sub-tarjeta biselada inferior con reglas en letra grande y word-wrap estricto
    InterfazPantallas::dibujarTarjetaInfo(20.0f, 92.0f, 360.0f, 132.0f, 0.40f, gestorSprites);
    float yDesc = InterfazPantallas::dibujarTextoEnvuelto(
        buferTexto, 36.0f, 102.0f, 328.0f, 0.52f, COLOR_TEXTO_CREMA, v.reglaCorta, 2, 19.0f, 0.70f
    );
    InterfazPantallas::dibujarDivisorDorado(36.0f, yDesc + 2.0f, 328.0f, 10.0f, 0.55f, gestorSprites);
    yDesc += 14.0f;
    const char* txtBando = (preferenciaColorArcade_ == PreferenciaColorJugador::Blancas)
                               ? "Bando: Blancas"
                               : (preferenciaColorArcade_ == PreferenciaColorJugador::Negras
                                      ? "Bando: Negras (tablero invertido)"
                                      : "Bando: Aleatorio");
    dibujarTextoSimple(buferTexto, 36.0f, yDesc, 0.48f, COLOR_TEXTO_DORADO, txtBando, 0.70f);
    InterfazPantallas::dibujarTextoEnvuelto(
        buferTexto, 36.0f, yDesc + 20.0f, 328.0f, 0.46f, COLOR_TEXTO_SUAVE,
        "Elige 2 Jugadores o Vs. Bot (Izq/Der cambia rival) y combina mutadores.", 2, 17.0f, 0.70f
    );
}

void EscenasArcadeYPersonalizar::dibujarSelectorArcadeInferior(C2D_TextBuf buferTexto,
                                                               const GestorDeSprites& gestorSprites) {
    C2D_DrawRectSolid(0.0f, 0.0f, 0.05f, 320.0f, 240.0f, COLOR_FONDO);
    dibujarTextoSimple(buferTexto, 44.0f, 1.0f, 0.50f, COLOR_TEXTO_DORADO, "Modos Arcade y Mutadores", 0.60f);

    for (int i = 0; i < NUM_VARIANTES_ARCADE; ++i) {
        const float by = 24.0f + i * 32.0f;
        const bool activo = (i == indiceVarianteArcade_);
        InterfazPantallas::dibujarBotonTexturizado(
            14.0f, by, 292.0f, 28.0f, 0.35f,
            activo ? IndiceSpriteUiHud::UiBotonActivo : IndiceSpriteUiHud::UiBotonOscuro,
            gestorSprites
        );
        if (gestorSprites.tieneHojaMutadores()) {
            C2D_Image icoFila = gestorSprites.obtenerImagenMutador(VARIANTES_ARCADE[i].icono);
            const float escFila = (icoFila.subtex != nullptr && icoFila.subtex->width > 0)
                                      ? (20.0f / static_cast<float>(icoFila.subtex->width))
                                      : 0.65f;
            C2D_DrawImageAt(icoFila, 22.0f, by + 4.0f, 0.45f, nullptr, escFila, escFila);
        }
        dibujarTextoSimple(buferTexto, 48.0f, by + 5.0f, 0.50f, COLOR_TEXTO_CLARO, VARIANTES_ARCADE[i].nombre, 0.55f);
    }

    // Fila de modo (Pass & Play vs Vs. Bot) y selector de Bot
    InterfazPantallas::dibujarBotonTexturizado(
        14.0f, 128.0f, 142.0f, 22.0f, 0.35f,
        arcadeContraBot_ ? IndiceSpriteUiHud::UiBotonVerde : IndiceSpriteUiHud::UiBotonActivo,
        gestorSprites
    );
    dibujarTextoSimple(buferTexto, 24.0f, 131.0f, 0.46f, COLOR_TEXTO_CLARO,
                       arcadeContraBot_ ? "Modo: Vs. Bot" : "Modo: 2 Jug.", 0.55f);

    InterfazPantallas::dibujarBotonTexturizado(
        164.0f, 128.0f, 142.0f, 22.0f, 0.35f,
        arcadeContraBot_ ? IndiceSpriteUiHud::UiBotonActivo : IndiceSpriteUiHud::UiBotonBloqueado,
        gestorSprites
    );
    char lblBot[32] = "Rival: Local";
    if (arcadeContraBot_ && !catalogoBotsArcade_.empty() &&
        indiceBotArcade_ < static_cast<int>(catalogoBotsArcade_.size())) {
        std::snprintf(lblBot, sizeof(lblBot), "%.14s", catalogoBotsArcade_[static_cast<std::size_t>(indiceBotArcade_)].nombre);
    }
    dibujarTextoSimple(buferTexto, 172.0f, 131.0f, 0.44f,
                       arcadeContraBot_ ? COLOR_TEXTO_DORADO : COLOR_TEXTO_SUAVE, lblBot, 0.55f);

    // Fila de Color + Mutadores combinables (y=156..182)
    const char* lblColor = (preferenciaColorArcade_ == PreferenciaColorJugador::Blancas)
                               ? "Blancas"
                               : (preferenciaColorArcade_ == PreferenciaColorJugador::Negras
                                      ? "Negras"
                                      : "Azar");
    InterfazPantallas::dibujarBotonTexturizado(14.0f, 156.0f, 94.0f, 26.0f, 0.35f, IndiceSpriteUiHud::UiBotonActivo, gestorSprites);
    dibujarTextoSimple(buferTexto, 24.0f, 161.0f, 0.46f, COLOR_TEXTO_DORADO, lblColor, 0.55f);

    InterfazPantallas::dibujarBotonTexturizado(
        112.0f, 156.0f, 96.0f, 26.0f, 0.35f,
        toggleCaballoTeletransporte_ ? IndiceSpriteUiHud::UiBotonVerde : IndiceSpriteUiHud::UiBotonOscuro,
        gestorSprites
    );
    dibujarTextoSimple(buferTexto, 120.0f, 161.0f, 0.45f, COLOR_TEXTO_CLARO,
                       toggleCaballoTeletransporte_ ? "Tele: SI" : "Tele: NO", 0.55f);

    InterfazPantallas::dibujarBotonTexturizado(
        212.0f, 156.0f, 94.0f, 26.0f, 0.35f,
        togglePeonEscudo_ ? IndiceSpriteUiHud::UiBotonVerde : IndiceSpriteUiHud::UiBotonOscuro,
        gestorSprites
    );
    dibujarTextoSimple(buferTexto, 219.0f, 161.0f, 0.45f, COLOR_TEXTO_CLARO,
                       togglePeonEscudo_ ? "Esc: SI" : "Esc: NO", 0.55f);

    InterfazPantallas::dibujarBotonTexturizado(12.0f, 196.0f, 76.0f, 28.0f, 0.40f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
    dibujarTextoSimple(buferTexto, 24.0f, 201.0f, 0.50f, COLOR_TEXTO_CLARO, "Volver", 0.55f);

    InterfazPantallas::dibujarBotonTexturizado(92.0f, 196.0f, 104.0f, 28.0f, 0.40f, IndiceSpriteUiHud::UiBotonActivo, gestorSprites);
    dibujarTextoSimple(buferTexto, 99.0f, 202.0f, 0.45f, COLOR_TEXTO_DORADO, "? Como jugar", 0.55f);

    InterfazPantallas::dibujarBotonTexturizado(200.0f, 196.0f, 108.0f, 28.0f, 0.40f, IndiceSpriteUiHud::UiBotonVerde, gestorSprites);
    dibujarTextoSimple(buferTexto, 224.0f, 201.0f, 0.52f, COLOR_TEXTO_CLARO, "Jugar", 0.55f);
}

// ============================================================================
// 1B. MINI-MANUAL INTERACTIVO DE MODOS ARCADE
// ============================================================================

void EscenasArcadeYPersonalizar::prepararManualArcade(int indiceModoInicial) {
    if (indiceModoInicial < 0 || indiceModoInicial >= NUM_VARIANTES_ARCADE) {
        indiceManualArcade_ = 0;
    } else {
        indiceManualArcade_ = indiceModoInicial;
    }
}

bool EscenasArcadeYPersonalizar::actualizarManualArcade(const EstadoEntrada& entrada, bool& reprodujoClic) {
    reprodujoClic = false;

    if (entrada.botonConfirmar || entrada.botonCancelar) {
        reprodujoClic = true;
        return true; // Cerrar manual
    }

    if (entrada.desplazamientoCursorX != 0) {
        indiceManualArcade_ = (indiceManualArcade_ + entrada.desplazamientoCursorX + NUM_VARIANTES_ARCADE) % NUM_VARIANTES_ARCADE;
        reprodujoClic = true;
    }

    if (entrada.toqueNuevo) {
        const uint16_t px = entrada.posicionToqueX;
        const uint16_t py = entrada.posicionToqueY;
        // Flecha < (x=14..58, y=198..226)
        if (enRect(px, py, 14.0f, 198.0f, 44.0f, 28.0f)) {
            indiceManualArcade_ = (indiceManualArcade_ + NUM_VARIANTES_ARCADE - 1) % NUM_VARIANTES_ARCADE;
            reprodujoClic = true;
        }
        // Boton [A] Entendido (x=64..256, y=198..226)
        if (enRect(px, py, 64.0f, 198.0f, 192.0f, 28.0f)) {
            reprodujoClic = true;
            return true;
        }
        // Flecha > (x=262..306, y=198..226)
        if (enRect(px, py, 262.0f, 198.0f, 44.0f, 28.0f)) {
            indiceManualArcade_ = (indiceManualArcade_ + 1) % NUM_VARIANTES_ARCADE;
            reprodujoClic = true;
        }
    }

    return false;
}

void EscenasArcadeYPersonalizar::dibujarManualArcadeSuperior(C2D_TextBuf buferTexto,
                                                             const GestorDeSprites& gestorSprites) {
    InterfazPantallas::dibujarPanelSuperiorDecorado(0.0f, 0.0f, 400.0f, 240.0f, 0.10f, gestorSprites);

    const InfoVariante& v = VARIANTES_ARCADE[indiceManualArcade_];

    // Cabecera dorada con titulo y numero de pagina (1/3 .. 3/3)
    InterfazPantallas::dibujarCabeceraTitulo(20.0f, 10.0f, 360.0f, 34.0f, 0.25f, gestorSprites);
    char cabecera[64];
    std::snprintf(cabecera, sizeof(cabecera), "MANUAL ARCADE (%d / %d)", indiceManualArcade_ + 1, NUM_VARIANTES_ARCADE);
    dibujarTextoSimple(buferTexto, 96.0f, 17.0f, 0.58f, COLOR_TEXTO_DORADO, cabecera, 0.65f);

    // Mini-tablero ilustrativo 5x5 (casillas de 28x28 px = 140x140 px) a la izquierda
    constexpr float TAB_X = 24.0f;
    constexpr float TAB_Y = 58.0f;
    constexpr float TAM   = 28.0f;
    dibujarMarco(TAB_X - 3.0f, TAB_Y - 3.0f, 146.0f, 146.0f, 3.0f, 0.30f, COLOR_BORDE_DORADO);

    for (int f = 0; f < 5; ++f) {
        for (int c = 0; c < 5; ++c) {
            const float x = TAB_X + c * TAM;
            const float y = TAB_Y + f * TAM;
            const bool clara = ((f + c) % 2 == 0);
            if (gestorSprites.estaCargado()) {
                C2D_Image tile = gestorSprites.obtenerImagenCasilla(clara);
                const float esc = (tile.subtex != nullptr && tile.subtex->width > 0)
                                      ? (TAM / static_cast<float>(tile.subtex->width))
                                      : 1.0f;
                C2D_DrawImageAt(tile, x, y, 0.35f, nullptr, esc, esc);
            } else {
                C2D_DrawRectSolid(x, y, 0.35f, TAM, TAM,
                                  clara ? C2D_Color32(226, 200, 158, 255) : C2D_Color32(138, 92, 54, 255));
            }
        }
    }

    auto dibujarPiezaMini = [&](int f, int c, TipoPieza tipo, ColorPieza color) {
        if (!gestorSprites.estaCargado()) return;
        C2D_Image img = gestorSprites.obtenerImagenPieza(tipo, color);
        if (img.subtex == nullptr || img.subtex->width == 0) return;
        const float esc = TAM / static_cast<float>(img.subtex->width);
        C2D_DrawImageAt(img, TAB_X + c * TAM, TAB_Y + f * TAM, 0.55f, nullptr, esc, esc);
    };
    auto dibujarMutadorMini = [&](int f, int c, IndiceSpriteMutador mut, float z) {
        if (!gestorSprites.tieneHojaMutadores()) return;
        C2D_Image img = gestorSprites.obtenerImagenMutador(mut);
        if (img.subtex == nullptr || img.subtex->width == 0) return;
        const float esc = TAM / static_cast<float>(img.subtex->width);
        C2D_DrawImageAt(img, TAB_X + c * TAM, TAB_Y + f * TAM, z, nullptr, esc, esc);
    };

    // Diagrama ilustrativo especifico de los 3 modos Arcade v1.0
    if (indiceManualArcade_ == 0) {
        // Rey de la Colina: 4 tiles dorados dedicados con corona + Rey blanco subiendo al centro
        for (int f = 1; f <= 2; ++f) {
            for (int c = 1; c <= 2; ++c) {
                dibujarMutadorMini(f, c, IndiceSpriteMutador::ColinaCasilla, 0.44f);
            }
        }
        dibujarPiezaMini(3, 2, TipoPieza::Rey, ColorPieza::Blancas);
        dibujarPiezaMini(0, 4, TipoPieza::Rey, ColorPieza::Negras);
        C2D_DrawLine(TAB_X + 2.5f * TAM, TAB_Y + 3.2f * TAM, C2D_Color32(255, 224, 96, 255),
                     TAB_X + 2.5f * TAM, TAB_Y + 2.5f * TAM, C2D_Color32(255, 224, 96, 255), 3.0f, 0.65f);
    } else if (indiceManualArcade_ == 1) {
        // Horda: 2 filas llenas de peones blancos vs piezas negras
        dibujarPiezaMini(0, 0, TipoPieza::Torre, ColorPieza::Negras);
        dibujarPiezaMini(0, 2, TipoPieza::Rey, ColorPieza::Negras);
        dibujarPiezaMini(0, 3, TipoPieza::Dama, ColorPieza::Negras);
        dibujarPiezaMini(0, 4, TipoPieza::Torre, ColorPieza::Negras);
        for (int c = 0; c < 5; ++c) {
            dibujarPiezaMini(3, c, TipoPieza::Peon, ColorPieza::Blancas);
            dibujarPiezaMini(4, c, TipoPieza::Peon, ColorPieza::Blancas);
        }
    } else {
        // Ajedrez Atomico: detonacion 3x3 completa (lados y esquinas) + peon inmune resaltado
        for (int f = 1; f <= 3; ++f) {
            for (int c = 1; c <= 3; ++c) {
                C2D_DrawRectSolid(TAB_X + c * TAM, TAB_Y + f * TAM, 0.44f, TAM, TAM, C2D_Color32(236, 92, 42, 115));
            }
        }
        dibujarPiezaMini(1, 2, TipoPieza::Caballo, ColorPieza::Negras);
        dibujarPiezaMini(2, 3, TipoPieza::Peon, ColorPieza::Blancas);
        dibujarMarco(TAB_X + 3 * TAM, TAB_Y + 2 * TAM, TAM, TAM, 2.0f, 0.65f, COLOR_TEXTO_EXITO);
        dibujarMutadorMini(2, 2, IndiceSpriteMutador::Bomba, 0.64f);
    }

    // Panel derecho explicativo con icono grande y leyenda del diagrama
    InterfazPantallas::dibujarTarjetaInfo(180.0f, 56.0f, 200.0f, 152.0f, 0.30f, gestorSprites);
    if (gestorSprites.tieneHojaMutadores()) {
        C2D_Image ico = gestorSprites.obtenerImagenMutador(v.icono);
        const float esc = (ico.subtex != nullptr && ico.subtex->width > 0)
                              ? (36.0f / static_cast<float>(ico.subtex->width))
                              : 1.0f;
        C2D_DrawImageAt(ico, 192.0f, 66.0f, 0.55f, nullptr, esc, esc);
    }
    InterfazPantallas::dibujarTextoEnvuelto(buferTexto, 234.0f, 66.0f, 138.0f, 0.50f, COLOR_TEXTO_DORADO,
                                            v.nombre, 2, 17.0f, 0.65f);
    InterfazPantallas::dibujarDivisorDorado(192.0f, 108.0f, 176.0f, 8.0f, 0.45f, gestorSprites);
    dibujarTextoSimple(buferTexto, 192.0f, 118.0f, 0.44f, COLOR_TEXTO_EXITO, "Diagrama tactico:", 0.65f);
    InterfazPantallas::dibujarTextoEnvuelto(buferTexto, 192.0f, 138.0f, 176.0f, 0.45f, COLOR_TEXTO_CREMA,
                                            v.manualLeyendaDiagrama, 3, 18.0f, 0.65f);
}

void EscenasArcadeYPersonalizar::dibujarManualArcadeInferior(C2D_TextBuf buferTexto,
                                                             const GestorDeSprites& gestorSprites) {
    InterfazPantallas::dibujarPanelSuperiorDecorado(0.0f, 0.0f, 320.0f, 240.0f, 0.05f, gestorSprites);

    const InfoVariante& v = VARIANTES_ARCADE[indiceManualArcade_];

    // Tarjeta marco madera/dorado con las 3 vinetas claras
    InterfazPantallas::dibujarPanelNineSlice(12.0f, 10.0f, 296.0f, 180.0f, 0.25f, gestorSprites);
    InterfazPantallas::dibujarCajaInterior(20.0f, 18.0f, 280.0f, 164.0f, 0.30f);

    dibujarTextoSimple(buferTexto, 28.0f, 23.0f, 0.54f, COLOR_TEXTO_DORADO, v.nombre, 0.65f);
    InterfazPantallas::dibujarDivisorDorado(28.0f, 44.0f, 264.0f, 8.0f, 0.45f, gestorSprites);

    float yTxt = 54.0f;
    yTxt = InterfazPantallas::dibujarTextoEnvuelto(buferTexto, 28.0f, yTxt, 264.0f, 0.44f, COLOR_TEXTO_CREMA,
                                                   v.manualObjetivo, 2, 16.0f, 0.65f);
    yTxt += 6.0f;
    yTxt = InterfazPantallas::dibujarTextoEnvuelto(buferTexto, 28.0f, yTxt, 264.0f, 0.44f, COLOR_TEXTO_DORADO,
                                                   v.manualReglaEspecial, 2, 16.0f, 0.65f);
    yTxt += 6.0f;
    InterfazPantallas::dibujarTextoEnvuelto(buferTexto, 28.0f, yTxt, 264.0f, 0.44f, COLOR_TEXTO_EXITO,
                                            v.manualVictoria, 2, 16.0f, 0.65f);

    // Barra inferior tactil: <  |  [A] Entendido  |  >
    InterfazPantallas::dibujarBotonTexturizado(14.0f, 198.0f, 44.0f, 28.0f, 0.40f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
    dibujarTextoSimple(buferTexto, 30.0f, 203.0f, 0.56f, COLOR_TEXTO_DORADO, "<", 0.65f);

    InterfazPantallas::dibujarBotonTexturizado(64.0f, 198.0f, 192.0f, 28.0f, 0.40f, IndiceSpriteUiHud::UiBotonVerde, gestorSprites);
    dibujarTextoSimple(buferTexto, 102.0f, 203.0f, 0.52f, COLOR_TEXTO_CLARO, "[A] Entendido", 0.65f);

    InterfazPantallas::dibujarBotonTexturizado(262.0f, 198.0f, 44.0f, 28.0f, 0.40f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
    dibujarTextoSimple(buferTexto, 278.0f, 203.0f, 0.56f, COLOR_TEXTO_DORADO, ">", 0.65f);
}

// ============================================================================
// 2. PANTALLA DE PRIVACIDAD PARA NIEBLA DE GUERRA
// ============================================================================

bool EscenasArcadeYPersonalizar::actualizarPrivacidadNiebla(const EstadoEntrada& entrada) {
    if (entrada.botonConfirmar) {
        return true;
    }
    if (entrada.toqueNuevo && enRect(entrada.posicionToqueX, entrada.posicionToqueY, 80.0f, 152.0f, 160.0f, 34.0f)) {
        return true;
    }
    return false;
}

void EscenasArcadeYPersonalizar::dibujarPrivacidadNieblaInferior(C2D_TextBuf buferTexto,
                                                                 const GestorDeSprites& gestorSprites,
                                                                 const char* nombreSiguienteJugador) {
    C2D_DrawRectSolid(0.0f, 0.0f, 0.90f, 320.0f, 240.0f, C2D_Color32(12, 15, 22, 250));
    InterfazPantallas::dibujarPanelNineSlice(20.0f, 28.0f, 280.0f, 184.0f, 0.92f, gestorSprites);
    InterfazPantallas::dibujarCajaInterior(30.0f, 38.0f, 260.0f, 164.0f, 0.93f);

    dibujarTextoSimple(buferTexto, 72.0f, 48.0f, 0.54f, COLOR_TEXTO_DORADO, "Niebla de Guerra", 0.95f);

    char lineaTurno[64];
    std::snprintf(lineaTurno, sizeof(lineaTurno), "Pasale la consola a: %s", nombreSiguienteJugador);
    InterfazPantallas::dibujarTextoEnvuelto(buferTexto, 40.0f, 78.0f, 240.0f, 0.43f, COLOR_TEXTO_CREMA, lineaTurno, 2, 17.0f, 0.95f);
    InterfazPantallas::dibujarTextoEnvuelto(buferTexto, 40.0f, 104.0f, 240.0f, 0.38f, COLOR_TEXTO_SUAVE,
                                            "Cierra y abre la tapa (o Sleep 2DS), o pulsa Listo en emulador.", 2, 16.0f, 0.95f);

    C2D_DrawRectSolid(80.0f, 154.0f, 0.94f, 160.0f, 34.0f, COLOR_BOTON_VERDE);
    dibujarMarco(80.0f, 154.0f, 160.0f, 34.0f, 2.0f, 0.96f, COLOR_BORDE_DORADO);
    dibujarTextoSimple(buferTexto, 134.0f, 162.0f, 0.50f, COLOR_TEXTO_CLARO, "Listo", 0.98f);
}

// ============================================================================
// 3. PERSONALIZAR (Cosmeticos + Podometro + Editor Rapido de Temas RGB)
// ============================================================================

void EscenasArcadeYPersonalizar::prepararPersonalizar(const GestorDeProgreso& progreso) {
    pestanaPersonalizar_         = 0;
    objetivoColorRGB_            = 0;
    indiceCosmeticoSeleccionado_ = 0;
    subgrupoLista_               = 0;
    creandoBot_                  = false;
    mostrandoQrBot_              = false;
    mensajePersonalizar_         = "Instala packs, bots o temas escaneando un QR.";
    refrescarListasContenidoSD(progreso);
}

void EscenasArcadeYPersonalizar::refrescarListasContenidoSD(const GestorDeProgreso& progreso) {
    listaMusicaSD_     = GestorPacksSD::escanearMusicaEnSD();
    listaSfxSD_        = GestorPacksSD::escanearPacksSfxEnSD();
    listaPiezasSD_     = GestorPacksSD::escanearPiezasEnSD();
    listaCosmeticosSD_ = GestorPacksSD::escanearCosmeticosEnSD();
    listaMenusSD_      = GestorPacksSD::escanearMenusEnSD();
    listaBotsSD_       = GestorPacksSD::cargarBotsPersonalizados();

    auto buscarIndice = [](const std::vector<EntradaContenidoSD>& lista, const std::string& ruta) -> int {
        for (std::size_t i = 0; i < lista.size(); ++i) {
            if (lista[i].rutaSD == ruta) return static_cast<int>(i);
        }
        return 0;
    };

    indiceMusicaSel_   = buscarIndice(listaMusicaSD_, progreso.obtenerRutaMusicaPersonalizada());
    indiceSfxSel_      = buscarIndice(listaSfxSD_, progreso.obtenerPackSfxPersonalizado());
    indicePiezasSel_   = buscarIndice(listaPiezasSD_, progreso.obtenerRutaPiezasPersonalizadas());
    indiceCosmPackSel_ = buscarIndice(listaCosmeticosSD_, progreso.obtenerRutaCosmeticosPersonalizados());
    indiceMenuPackSel_ = buscarIndice(listaMenusSD_, progreso.obtenerRutaMenuPersonalizado());
    if (indiceBotSel_ >= static_cast<int>(listaBotsSD_.size())) {
        indiceBotSel_ = 0;
    }
}

AccionPersonalizar EscenasArcadeYPersonalizar::actualizarPersonalizar(const EstadoEntrada& entrada,
                                                                      GestorDeProgreso& progreso,
                                                                      GestorDeSprites& gestorSprites,
                                                                      BancoDeAudio& bancoDeAudio,
                                                                      GestorQR& gestorQr,
                                                                      GestorPacksSD& gestorPacks,
                                                                      BotPersonalizadoSD& botElegidoSalida,
                                                                      bool& reprodujoClic) {
    reprodujoClic = false;

    // 1. Procesar QR recien decodificado por la camara
    if (gestorQr.tieneContenidoEscaneado()) {
        ContenidoCodigoQR qr = gestorQr.consumirContenidoEscaneado();
        if (qr.tipo == TipoContenidoQR::BotPersonalizado) {
            std::string msg;
            GestorPacksSD::instalarBotDesdeJson(qr.cargaPrincipal, msg);
            mensajePersonalizar_ = msg;
            refrescarListasContenidoSD(progreso);
            pestanaPersonalizar_ = 4;
            reprodujoClic = true;
        } else if (qr.tipo == TipoContenidoQR::TemaPaleta) {
            TemaPersonalizadoSD tema;
            std::string msg;
            if (GestorPacksSD::instalarTemaDesdeJson(qr.cargaPrincipal, tema, msg)) {
                PaletaTemaRGB& pal = progreso.obtenerPaletaEditable();
                pal.casillaClaraR  = tema.claraR;  pal.casillaClaraG  = tema.claraG;  pal.casillaClaraB  = tema.claraB;
                pal.casillaOscuraR = tema.oscuraR; pal.casillaOscuraG = tema.oscuraG; pal.casillaOscuraB = tema.oscuraB;
                progreso.guardarEnSD();
            }
            mensajePersonalizar_ = msg;
            reprodujoClic = true;
        } else if (qr.tipo == TipoContenidoQR::PackRemoto) {
            gestorPacks.iniciarDescargaManifiesto(qr.cargaPrincipal);
            mensajePersonalizar_ = "Consultando manifiesto del pack por HTTPS...";
            reprodujoClic = true;
        } else if (qr.tipo == TipoContenidoQR::RetoFen) {
            mensajePersonalizar_ = "QR de reto FEN detectado (usa Online -> QR para jugarlo).";
            reprodujoClic = true;
        }
    } else if (!gestorQr.estaEscaneando()) {
        const std::string errQr = gestorQr.obtenerMensajeEstado();
        if (errQr.find("Error") != std::string::npos || errQr.find("fallo") != std::string::npos ||
            errQr.find("Sin RAM") != std::string::npos) {
            mensajePersonalizar_ = errQr;
        }
    }

    // 2. Gestion de overlay de descarga / confirmacion de Pack HTTPS
    const EstadoDescargaPack estadoPack = gestorPacks.obtenerEstadoDescarga();
    if (estadoPack == EstadoDescargaPack::EsperandoConfirmacion) {
        if (entrada.botonConfirmar || (entrada.toqueNuevo && enRect(entrada.posicionToqueX, entrada.posicionToqueY, 166.0f, 152.0f, 114.0f, 30.0f))) {
            gestorPacks.confirmarDescargaArchivos();
            reprodujoClic = true;
        } else if (entrada.botonCancelar || (entrada.toqueNuevo && enRect(entrada.posicionToqueX, entrada.posicionToqueY, 40.0f, 152.0f, 114.0f, 30.0f))) {
            gestorPacks.cancelarOperacion();
            mensajePersonalizar_ = "Descarga de pack cancelada.";
            reprodujoClic = true;
        }
        return AccionPersonalizar::Ninguna;
    }
    if (estadoPack == EstadoDescargaPack::DescargandoManifiesto || estadoPack == EstadoDescargaPack::DescargandoArchivos) {
        if (entrada.botonCancelar || (entrada.toqueNuevo && enRect(entrada.posicionToqueX, entrada.posicionToqueY, 96.0f, 154.0f, 128.0f, 28.0f))) {
            gestorPacks.cancelarOperacion();
            mensajePersonalizar_ = "Descarga cancelada.";
            reprodujoClic = true;
        }
        return AccionPersonalizar::Ninguna;
    }
    if (estadoPack == EstadoDescargaPack::Completado) {
        mensajePersonalizar_ = gestorPacks.obtenerMensajeEstado();
        refrescarListasContenidoSD(progreso);
        gestorPacks.reiniciarEstadoDescarga();
    } else if (estadoPack == EstadoDescargaPack::Error) {
        mensajePersonalizar_ = gestorPacks.obtenerMensajeEstado();
        gestorPacks.reiniciarEstadoDescarga();
    }

    if (entrada.botonCancelar) {
        if (mostrandoQrBot_) {
            mostrandoQrBot_ = false;
            reprodujoClic   = true;
            return AccionPersonalizar::Ninguna;
        }
        if (creandoBot_) {
            creandoBot_   = false;
            reprodujoClic = true;
            return AccionPersonalizar::Ninguna;
        }
        if (gestorQr.estaEscaneando()) {
            gestorQr.detenerEscaneoCamara();
            mensajePersonalizar_ = "Escaneo QR detenido.";
            reprodujoClic = true;
            return AccionPersonalizar::Ninguna;
        }
        reprodujoClic = true;
        return AccionPersonalizar::GuardarYVolver;
    }

    // Subpantalla modal: Ver QR de un Bot creado (CH3D:BOT|{...})
    if (mostrandoQrBot_) {
        if (entrada.botonConfirmar || entrada.toqueNuevo) {
            mostrandoQrBot_ = false;
            reprodujoClic   = true;
        }
        return AccionPersonalizar::Ninguna;
    }

    // Subpantalla modal: Creador / Editor de Bots nativo (Nombre, Frase, Avatar, Skill, Foto SD / Camara)
    if (creandoBot_) {
        if (entrada.toqueNuevo) {
            const uint16_t px = entrada.posicionToqueX;
            const uint16_t py = entrada.posicionToqueY;

            // Nombre (swkbd) y=36..60
            if (enRect(px, py, 16.0f, 36.0f, 288.0f, 24.0f)) {
                reprodujoClic = true;
                SwkbdState kbd;
                char buf[32] = {0};
                swkbdInit(&kbd, SWKBD_TYPE_NORMAL, 2, 20);
                swkbdSetHintText(&kbd, "Nombre del Bot");
                swkbdSetInitialText(&kbd, botNuevoNombre_.c_str());
                if (swkbdInputText(&kbd, buf, sizeof(buf)) == SWKBD_BUTTON_RIGHT && buf[0] != '\0') {
                    botNuevoNombre_ = buf;
                }
            }
            // Frase (swkbd) y=64..88
            if (enRect(px, py, 16.0f, 64.0f, 288.0f, 24.0f)) {
                reprodujoClic = true;
                SwkbdState kbd;
                char buf[64] = {0};
                swkbdInit(&kbd, SWKBD_TYPE_NORMAL, 2, 48);
                swkbdSetHintText(&kbd, "Frase del Bot");
                swkbdSetInitialText(&kbd, botNuevoFrase_.c_str());
                if (swkbdInputText(&kbd, buf, sizeof(buf)) == SWKBD_BUTTON_RIGHT && buf[0] != '\0') {
                    botNuevoFrase_ = buf;
                }
            }
            // Avatar (- / +) y=92..116
            if (enRect(px, py, 16.0f, 92.0f, 40.0f, 24.0f)) { botNuevoAvatar_ = (botNuevoAvatar_ + 4) % 5; reprodujoClic = true; }
            if (enRect(px, py, 264.0f, 92.0f, 40.0f, 24.0f)) { botNuevoAvatar_ = (botNuevoAvatar_ + 1) % 5; reprodujoClic = true; }

            // Fuerza / Skill Level (- / +) y=120..144
            if (enRect(px, py, 16.0f, 120.0f, 40.0f, 24.0f) && botNuevoSkill_ > 0) { --botNuevoSkill_; reprodujoClic = true; }
            if (enRect(px, py, 264.0f, 120.0f, 40.0f, 24.0f) && botNuevoSkill_ < 20) { ++botNuevoSkill_; reprodujoClic = true; }

            // Foto SD (- / +) y Camara (y=148..174)
            if (!fotosDisponiblesSD_.empty()) {
                if (enRect(px, py, 16.0f, 148.0f, 34.0f, 26.0f)) {
                    indiceFotoBotSel_ = (indiceFotoBotSel_ + static_cast<int>(fotosDisponiblesSD_.size()) - 1) %
                                        static_cast<int>(fotosDisponiblesSD_.size());
                    reprodujoClic = true;
                }
                if (enRect(px, py, 174.0f, 148.0f, 34.0f, 26.0f)) {
                    indiceFotoBotSel_ = (indiceFotoBotSel_ + 1) % static_cast<int>(fotosDisponiblesSD_.size());
                    reprodujoClic = true;
                }
            }
            // Boton Foto Camara (cam:u) x=212..304, y=148..174
            if (enRect(px, py, 212.0f, 148.0f, 92.0f, 26.0f)) {
                reprodujoClic = true;
                std::string idTemp = botEditId_;
                if (idTemp.empty()) {
                    for (char c : botNuevoNombre_) {
                        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) idTemp.push_back(c);
                        else if (c >= 'A' && c <= 'Z') idTemp.push_back(static_cast<char>(c - 'A' + 'a'));
                        else if (c == ' ') idTemp.push_back('_');
                    }
                    if (idTemp.empty()) idTemp = "bot_foto";
                }
                std::string archivoFoto, msgCam;
                if (FotoBotPersonalizada::capturarFotoDesdeCamara(idTemp, archivoFoto, msgCam)) {
                    fotosDisponiblesSD_ = FotoBotPersonalizada::listarFotosEnSD();
                    for (std::size_t i = 0; i < fotosDisponiblesSD_.size(); ++i) {
                        if (fotosDisponiblesSD_[i] == archivoFoto) {
                            indiceFotoBotSel_ = static_cast<int>(i);
                            break;
                        }
                    }
                }
                mensajePersonalizar_ = msgCam;
            }

            // Cancelar (x=16..148, y=186..216)
            if (enRect(px, py, 16.0f, 186.0f, 132.0f, 30.0f)) {
                creandoBot_   = false;
                reprodujoClic = true;
            }
            // Guardar Bot (x=160..304, y=186..216)
            if (enRect(px, py, 160.0f, 186.0f, 144.0f, 30.0f)) {
                reprodujoClic = true;
                std::string idBot = botEditId_;
                if (idBot.empty()) {
                    for (char c : botNuevoNombre_) {
                        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) idBot.push_back(c);
                        else if (c >= 'A' && c <= 'Z') idBot.push_back(static_cast<char>(c - 'A' + 'a'));
                        else if (c == ' ') idBot.push_back('_');
                    }
                    if (idBot.empty()) idBot = "bot_custom";
                }

                const std::string fotoElegida = (!fotosDisponiblesSD_.empty() &&
                                                 indiceFotoBotSel_ < static_cast<int>(fotosDisponiblesSD_.size()))
                                                    ? fotosDisponiblesSD_[static_cast<std::size_t>(indiceFotoBotSel_)]
                                                    : "";

                const int eloEstimado = 600 + botNuevoSkill_ * 100;
                char jsonBot[512];
                std::snprintf(jsonBot, sizeof(jsonBot),
                              "{\"id\":\"%s\",\"nombre\":\"%s\",\"elo\":%d,\"skill\":%d,\"avatar\":%d,\"frase\":\"%s\",\"foto\":\"%s\"}",
                              PersistenciaPartida::sanitizarTextoJson(idBot).c_str(),
                              PersistenciaPartida::sanitizarTextoJson(botNuevoNombre_).c_str(),
                              eloEstimado,
                              botNuevoSkill_,
                              botNuevoAvatar_,
                              PersistenciaPartida::sanitizarTextoJson(botNuevoFrase_).c_str(),
                              PersistenciaPartida::sanitizarTextoJson(fotoElegida).c_str());

                std::string msg;
                GestorPacksSD::instalarBotDesdeJson(jsonBot, msg);
                mensajePersonalizar_ = msg;
                refrescarListasContenidoSD(progreso);
                creandoBot_ = false;
            }
        }
        return AccionPersonalizar::Ninguna;
    }

    // Navegacion rapida de pestanas con D-Pad Izquierda / Derecha
    if (entrada.desplazamientoCursorX != 0) {
        pestanaPersonalizar_ = (pestanaPersonalizar_ + entrada.desplazamientoCursorX + 5) % 5;
        subgrupoLista_       = 0;
        reprodujoClic        = true;
    }

    // Tecla Y en pestana Audio: probar efecto SFX actual
    if (pestanaPersonalizar_ == 2 && entrada.botonGuardarPartidaSD) {
        bancoDeAudio.reproducirEfecto(EfectoSonido::MoverPieza);
        mensajePersonalizar_ = "Prueba de sonido SFX reproducida.";
        return AccionPersonalizar::Ninguna;
    }

    auto aplicarMusicaSeleccionada = [&]() {
        if (listaMusicaSD_.empty()) return;
        const auto& item = listaMusicaSD_[static_cast<std::size_t>(indiceMusicaSel_)];
        progreso.establecerRutaMusicaPersonalizada(item.rutaSD);
        const bool ok = bancoDeAudio.establecerMusicaPersonalizada(item.rutaSD);
        mensajePersonalizar_ = ok ? ("Musica activa: " + item.etiqueta)
                                  : "WAV invalido: restaurada musica por defecto.";
    };

    auto aplicarSfxSeleccionado = [&]() {
        if (listaSfxSD_.empty()) return;
        const auto& item = listaSfxSD_[static_cast<std::size_t>(indiceSfxSel_)];
        progreso.establecerPackSfxPersonalizado(item.rutaSD);
        bancoDeAudio.cambiarTema(item.rutaSD.empty() ? "predeterminado" : item.rutaSD);
        bancoDeAudio.reproducirEfecto(EfectoSonido::ClicMenu);
        mensajePersonalizar_ = "Pack SFX activo: " + item.etiqueta + " (Y: probar)";
    };

    auto aplicarPiezasSeleccionadas = [&]() {
        if (listaPiezasSD_.empty()) return;
        const auto& item = listaPiezasSD_[static_cast<std::size_t>(indicePiezasSel_)];
        if (gestorSprites.establecerHojaPiezasPersonalizada(item.rutaSD)) {
            progreso.establecerRutaPiezasPersonalizadas(item.rutaSD);
            mensajePersonalizar_ = "Piezas activas: " + item.etiqueta;
        } else {
            mensajePersonalizar_ = "Error cargando piezas.t3x: se mantienen las actuales.";
        }
    };

    auto aplicarCosmeticosSeleccionados = [&]() {
        if (listaCosmeticosSD_.empty()) return;
        const auto& item = listaCosmeticosSD_[static_cast<std::size_t>(indiceCosmPackSel_)];
        if (gestorSprites.establecerHojaCosmeticosPersonalizada(item.rutaSD)) {
            progreso.establecerRutaCosmeticosPersonalizados(item.rutaSD);
            mensajePersonalizar_ = "Accesorios activos: " + item.etiqueta;
        } else {
            mensajePersonalizar_ = "Error cargando cosmeticos.t3x: se mantienen los actuales.";
        }
    };

    auto aplicarMenuSeleccionado = [&]() {
        if (listaMenusSD_.empty()) return;
        const auto& item = listaMenusSD_[static_cast<std::size_t>(indiceMenuPackSel_)];
        if (gestorSprites.establecerHojaMenuPersonalizada(item.rutaSD)) {
            progreso.establecerRutaMenuPersonalizado(item.rutaSD);
            mensajePersonalizar_ = "Portada activa: " + item.etiqueta;
        } else {
            mensajePersonalizar_ = "Error cargando menu.t3x: se mantiene romfs.";
        }
    };

    // Navegacion vertical con D-Pad en listas (Audio / Sprites / Bots)
    if (entrada.desplazamientoCursorY != 0) {
        if (pestanaPersonalizar_ == 2) {
            if (subgrupoLista_ == 0 && !listaMusicaSD_.empty()) {
                indiceMusicaSel_ = (indiceMusicaSel_ + entrada.desplazamientoCursorY + static_cast<int>(listaMusicaSD_.size())) % static_cast<int>(listaMusicaSD_.size());
                aplicarMusicaSeleccionada();
                reprodujoClic = true;
            } else if (subgrupoLista_ == 1 && !listaSfxSD_.empty()) {
                indiceSfxSel_ = (indiceSfxSel_ + entrada.desplazamientoCursorY + static_cast<int>(listaSfxSD_.size())) % static_cast<int>(listaSfxSD_.size());
                aplicarSfxSeleccionado();
                reprodujoClic = true;
            }
        } else if (pestanaPersonalizar_ == 3) {
            if (subgrupoLista_ == 0 && !listaPiezasSD_.empty()) {
                indicePiezasSel_ = (indicePiezasSel_ + entrada.desplazamientoCursorY + static_cast<int>(listaPiezasSD_.size())) % static_cast<int>(listaPiezasSD_.size());
                aplicarPiezasSeleccionadas();
                reprodujoClic = true;
            } else if (subgrupoLista_ == 1 && !listaCosmeticosSD_.empty()) {
                indiceCosmPackSel_ = (indiceCosmPackSel_ + entrada.desplazamientoCursorY + static_cast<int>(listaCosmeticosSD_.size())) % static_cast<int>(listaCosmeticosSD_.size());
                aplicarCosmeticosSeleccionados();
                reprodujoClic = true;
            } else if (subgrupoLista_ == 2 && !listaMenusSD_.empty()) {
                indiceMenuPackSel_ = (indiceMenuPackSel_ + entrada.desplazamientoCursorY + static_cast<int>(listaMenusSD_.size())) % static_cast<int>(listaMenusSD_.size());
                aplicarMenuSeleccionado();
                reprodujoClic = true;
            }
        } else if (pestanaPersonalizar_ == 4 && !listaBotsSD_.empty()) {
            indiceBotSel_ = (indiceBotSel_ + entrada.desplazamientoCursorY + static_cast<int>(listaBotsSD_.size())) % static_cast<int>(listaBotsSD_.size());
            reprodujoClic = true;
        }
    }

    // Boton A en pestana Bots: jugar inmediatamente contra el bot personalizado seleccionado
    if (pestanaPersonalizar_ == 4 && entrada.botonConfirmar && !listaBotsSD_.empty()) {
        botElegidoSalida = listaBotsSD_[static_cast<std::size_t>(indiceBotSel_)];
        reprodujoClic    = true;
        return AccionPersonalizar::JugarContraBotPersonalizado;
    }

    if (entrada.toqueNuevo) {
        const uint16_t px = entrada.posicionToqueX;
        const uint16_t py = entrada.posicionToqueY;

        // 5 pestanas superiores (y=6..30, 5 botones de 58 px)
        for (int t = 0; t < 5; ++t) {
            const float tx = 8.0f + t * 61.0f;
            if (enRect(px, py, tx, 6.0f, 59.0f, 24.0f)) {
                pestanaPersonalizar_ = t;
                subgrupoLista_       = 0;
                reprodujoClic        = true;
                return AccionPersonalizar::Ninguna;
            }
        }

        // Barra inferior (y=206..232): [Restablecer] [Escanear QR] [Guardar]
        if (enRect(px, py, 8.0f, 206.0f, 88.0f, 26.0f)) {
            progreso.obtenerPaletaEditable().restablecerPorDefecto();
            progreso.establecerCosmeticoEquipado(0);
            progreso.establecerRutaMusicaPersonalizada("");
            progreso.establecerPackSfxPersonalizado("");
            progreso.establecerRutaPiezasPersonalizadas("");
            progreso.establecerRutaCosmeticosPersonalizados("");
            progreso.establecerRutaMenuPersonalizado("");
            progreso.establecerTituloInicioPersonalizado("");
            bancoDeAudio.establecerMusicaPersonalizada("");
            bancoDeAudio.cambiarTema("predeterminado");
            gestorSprites.establecerHojaPiezasPersonalizada("");
            gestorSprites.establecerHojaCosmeticosPersonalizada("");
            gestorSprites.establecerHojaMenuPersonalizada("");
            refrescarListasContenidoSD(progreso);
            mensajePersonalizar_ = "Valores por defecto (romfs) restaurados.";
            reprodujoClic = true;
            return AccionPersonalizar::Ninguna;
        }
        if (enRect(px, py, 102.0f, 206.0f, 114.0f, 26.0f)) {
            reprodujoClic = true;
            if (gestorQr.estaEscaneando()) {
                gestorQr.detenerEscaneoCamara();
                mensajePersonalizar_ = "Escaneo QR detenido.";
            } else {
                gestorQr.iniciarEscaneoCamara();
                mensajePersonalizar_ = "Camara activa: apunta a QR de Pack, Bot o Tema.";
            }
            return AccionPersonalizar::Ninguna;
        }
        if (enRect(px, py, 222.0f, 206.0f, 90.0f, 26.0f)) {
            gestorQr.detenerEscaneoCamara();
            reprodujoClic = true;
            return AccionPersonalizar::GuardarYVolver;
        }

        if (pestanaPersonalizar_ == 0) {
            // Cuadricula 3x3: [0] Ninguno + [1..8] Cosmeticos
            for (int i = 0; i < 9; ++i) {
                const float cx = 18.0f + (i % 3) * 98.0f;
                const float cy = 38.0f + (i / 3) * 52.0f;
                if (enRect(px, py, cx, cy, 90.0f, 46.0f)) {
                    indiceCosmeticoSeleccionado_ = i;
                    if (i == 0 || progreso.estaCosmeticoDesbloqueado(i - 1)) {
                        progreso.establecerCosmeticoEquipado(static_cast<uint8_t>(i));
                    }
                    reprodujoClic = true;
                }
            }
        } else if (pestanaPersonalizar_ == 1) {
            // Pestana 1: Editor RGB
            for (int t = 0; t < 3; ++t) {
                const float bx = 16.0f + t * 98.0f;
                if (enRect(px, py, bx, 40.0f, 92.0f, 24.0f)) {
                    objetivoColorRGB_ = t;
                    reprodujoClic     = true;
                }
            }

            PaletaTemaRGB& pal = progreso.obtenerPaletaEditable();
            uint8_t* canales[3] = {&pal.casillaClaraR, &pal.casillaClaraG, &pal.casillaClaraB};
            if (objetivoColorRGB_ == 1) {
                canales[0] = &pal.casillaOscuraR; canales[1] = &pal.casillaOscuraG; canales[2] = &pal.casillaOscuraB;
            } else if (objetivoColorRGB_ == 2) {
                canales[0] = &pal.tintaR; canales[1] = &pal.tintaG; canales[2] = &pal.tintaB;
            }

            for (int c = 0; c < 3; ++c) {
                const float y = 80.0f + c * 38.0f;
                if (enRect(px, py, 20.0f, y, 32.0f, 26.0f)) {
                    *canales[c] = ajustarCanalRGB(*canales[c], -15);
                    reprodujoClic = true;
                }
                if (enRect(px, py, 268.0f, y, 32.0f, 26.0f)) {
                    *canales[c] = ajustarCanalRGB(*canales[c], 15);
                    reprodujoClic = true;
                }
            }
        } else if (pestanaPersonalizar_ == 2) {
            // Pestana 2: Audio (Subgrupo Musica vs SFX + boton Probar SFX)
            if (enRect(px, py, 14.0f, 36.0f, 110.0f, 22.0f)) { subgrupoLista_ = 0; reprodujoClic = true; }
            if (enRect(px, py, 130.0f, 36.0f, 100.0f, 22.0f)) { subgrupoLista_ = 1; reprodujoClic = true; }
            if (enRect(px, py, 236.0f, 36.0f, 70.0f, 22.0f)) {
                bancoDeAudio.reproducirEfecto(EfectoSonido::MoverPieza);
                mensajePersonalizar_ = "Prueba SFX reproducida.";
                return AccionPersonalizar::Ninguna;
            }
            const auto& lista = (subgrupoLista_ == 0) ? listaMusicaSD_ : listaSfxSD_;
            for (int i = 0; i < static_cast<int>(lista.size()) && i < 5; ++i) {
                const float by = 64.0f + i * 27.0f;
                if (enRect(px, py, 14.0f, by, 292.0f, 24.0f)) {
                    if (subgrupoLista_ == 0) { indiceMusicaSel_ = i; aplicarMusicaSeleccionada(); }
                    else                     { indiceSfxSel_ = i;    aplicarSfxSeleccionado(); }
                    reprodujoClic = true;
                }
            }
        } else if (pestanaPersonalizar_ == 3) {
            // Pestana 3: Sprites ([Piezas] [Acc.] [Portada] [Titulo Inicio])
            if (enRect(px, py, 10.0f, 36.0f, 66.0f, 22.0f))  { subgrupoLista_ = 0; reprodujoClic = true; }
            if (enRect(px, py, 80.0f, 36.0f, 66.0f, 22.0f))  { subgrupoLista_ = 1; reprodujoClic = true; }
            if (enRect(px, py, 150.0f, 36.0f, 72.0f, 22.0f)) { subgrupoLista_ = 2; reprodujoClic = true; }
            if (enRect(px, py, 226.0f, 36.0f, 84.0f, 22.0f)) {
                // Teclado nativo 3DS (swkbd) para personalizar el Titulo de Inicio (vacio = "Ajedrez 3DS")
                SwkbdState kbd;
                char buf[32] = {0};
                swkbdInit(&kbd, SWKBD_TYPE_NORMAL, 2, 24);
                swkbdSetValidation(&kbd, SWKBD_ANYTHING, 0, 0);
                swkbdSetHintText(&kbd, "Titulo Inicio (vacio = Ajedrez 3DS)");
                swkbdSetInitialText(&kbd, progreso.obtenerTituloInicioPersonalizado().c_str());
                if (swkbdInputText(&kbd, buf, sizeof(buf)) == SWKBD_BUTTON_RIGHT) {
                    progreso.establecerTituloInicioPersonalizado(buf);
                    mensajePersonalizar_ = (buf[0] == '\0')
                                               ? "Titulo restaurado: Ajedrez 3DS"
                                               : (std::string("Titulo inicio: ") + buf);
                }
                reprodujoClic = true;
                return AccionPersonalizar::Ninguna;
            }
            const auto& lista = (subgrupoLista_ == 0)
                                    ? listaPiezasSD_
                                    : ((subgrupoLista_ == 1) ? listaCosmeticosSD_ : listaMenusSD_);
            for (int i = 0; i < static_cast<int>(lista.size()) && i < 5; ++i) {
                const float by = 64.0f + i * 27.0f;
                if (enRect(px, py, 14.0f, by, 292.0f, 24.0f)) {
                    if (subgrupoLista_ == 0)      { indicePiezasSel_ = i;   aplicarPiezasSeleccionadas(); }
                    else if (subgrupoLista_ == 1) { indiceCosmPackSel_ = i; aplicarCosmeticosSeleccionados(); }
                    else                          { indiceMenuPackSel_ = i; aplicarMenuSeleccionado(); }
                    reprodujoClic = true;
                }
            }
        } else if (pestanaPersonalizar_ == 4) {
            // Pestana 4: 4 botones arriba: [+Crear] [Editar] [Jugar] [QR]
            if (enRect(px, py, 10.0f, 36.0f, 68.0f, 22.0f)) {
                creandoBot_         = true;
                botEditId_.clear();
                botNuevoNombre_     = "Mi Bot";
                botNuevoFrase_      = "Buena partida!";
                botNuevoAvatar_     = 0;
                botNuevoSkill_      = 10;
                fotosDisponiblesSD_ = FotoBotPersonalizada::listarFotosEnSD();
                indiceFotoBotSel_   = 0;
                reprodujoClic       = true;
                return AccionPersonalizar::Ninguna;
            }
            if (enRect(px, py, 82.0f, 36.0f, 68.0f, 22.0f) && !listaBotsSD_.empty()) {
                const auto& b       = listaBotsSD_[static_cast<std::size_t>(indiceBotSel_)];
                creandoBot_         = true;
                botEditId_          = b.id;
                botNuevoNombre_     = b.nombre;
                botNuevoFrase_      = b.frase;
                botNuevoAvatar_     = b.avatar;
                botNuevoSkill_      = b.skill;
                fotosDisponiblesSD_ = FotoBotPersonalizada::listarFotosEnSD();
                indiceFotoBotSel_   = 0;
                for (std::size_t i = 0; i < fotosDisponiblesSD_.size(); ++i) {
                    if (fotosDisponiblesSD_[i] == b.foto) {
                        indiceFotoBotSel_ = static_cast<int>(i);
                        break;
                    }
                }
                reprodujoClic = true;
                return AccionPersonalizar::Ninguna;
            }
            if (enRect(px, py, 154.0f, 36.0f, 88.0f, 22.0f) && !listaBotsSD_.empty()) {
                botElegidoSalida = listaBotsSD_[static_cast<std::size_t>(indiceBotSel_)];
                reprodujoClic    = true;
                return AccionPersonalizar::JugarContraBotPersonalizado;
            }
            if (enRect(px, py, 246.0f, 36.0f, 64.0f, 22.0f) && !listaBotsSD_.empty()) {
                const auto& b = listaBotsSD_[static_cast<std::size_t>(indiceBotSel_)];
                char cargaQr[384];
                std::snprintf(cargaQr, sizeof(cargaQr),
                              "CH3D:BOT|{\"id\":\"%s\",\"nombre\":\"%s\",\"elo\":%d,\"skill\":%d,\"avatar\":%d,\"frase\":\"%s\"}",
                              PersistenciaPartida::sanitizarTextoJson(b.id).c_str(),
                              PersistenciaPartida::sanitizarTextoJson(b.nombre).c_str(),
                              b.elo, b.skill, b.avatar,
                              PersistenciaPartida::sanitizarTextoJson(b.frase).c_str());
                gestorQr.generarTextoQR(cargaQr);
                mostrandoQrBot_ = true;
                reprodujoClic   = true;
                return AccionPersonalizar::Ninguna;
            }
            // Lista de Bots QR instalados (y=64..)
            for (int i = 0; i < static_cast<int>(listaBotsSD_.size()) && i < 5; ++i) {
                const float by = 64.0f + i * 27.0f;
                if (enRect(px, py, 14.0f, by, 292.0f, 24.0f)) {
                    indiceBotSel_ = i;
                    mensajePersonalizar_ = "Pulsa 'Jugar' o 'Editar' sobre " + listaBotsSD_[static_cast<std::size_t>(i)].nombre;
                    reprodujoClic = true;
                }
            }
        }
    }

    return AccionPersonalizar::Ninguna;
}

void EscenasArcadeYPersonalizar::dibujarPersonalizarSuperior(C2D_TextBuf buferTexto,
                                                             const GestorDeSprites& gestorSprites,
                                                             const GestorDeProgreso& progreso,
                                                             const GestorQR& gestorQr,
                                                             const GestorPacksSD& gestorPacks) {
    InterfazPantallas::dibujarPanelSuperiorDecorado(0.0f, 0.0f, 400.0f, 240.0f, 0.20f, gestorSprites);

    // Cabecera ornamental para Personalizar y Packs QR
    InterfazPantallas::dibujarCabeceraTitulo(32.0f, 12.0f, 336.0f, 40.0f, 0.40f, gestorSprites);
    dibujarTextoSimple(buferTexto, 66.0f, 20.0f, 0.66f, COLOR_TEXTO_DORADO, "Personalizar y Packs", 0.70f);

    // Franja biselada de estadisticas y podometro
    InterfazPantallas::dibujarTarjetaInfo(22.0f, 56.0f, 356.0f, 44.0f, 0.40f, gestorSprites);
    char lineaStats[96];
    std::snprintf(lineaStats, sizeof(lineaStats), "Vic:%d | Retos:%d | Logros:%d/8",
                  progreso.obtenerPartidasGanadas(),
                  progreso.obtenerRetosResueltos(),
                  progreso.contarLogrosBloque());
    dibujarTextoSimple(buferTexto, 34.0f, 61.0f, 0.48f, COLOR_TEXTO_CREMA, lineaStats, 0.70f);

    char lineaPasos[96];
    std::snprintf(lineaPasos, sizeof(lineaPasos), "Pasos hoy: %d/1000 (%s)",
                  progreso.obtenerPasosCanjeadosHoy(),
                  progreso.estaPodometroDisponible() ? "PTMU" : "emulador");
    dibujarTextoSimple(buferTexto, 34.0f, 80.0f, 0.46f, COLOR_TEXTO_SUAVE, lineaPasos, 0.70f);

    // Vista previa en vivo del tablero 2x2 tintado + Rey con cosmetico + trazo de tinta
    InterfazPantallas::dibujarTarjetaInfo(22.0f, 106.0f, 102.0f, 114.0f, 0.40f, gestorSprites);
    const PaletaTemaRGB& pal = progreso.obtenerPaleta();
    const float prevX = 31.0f;
    const float prevY = 121.0f;
    for (int f = 0; f < 2; ++f) {
        for (int c = 0; c < 2; ++c) {
            const bool clara = ((f + c) % 2) == 0;
            C2D_Image tile = gestorSprites.obtenerImagenCasilla(clara);
            const bool tintar = clara ? pal.tieneTinteCasillaClara() : pal.tieneTinteCasillaOscura();
            if (tintar) {
                C2D_ImageTint tinte{};
                C2D_PlainImageTint(&tinte, clara ? pal.obtenerColorCasillaClara() : pal.obtenerColorCasillaOscura(), 0.55f);
                C2D_DrawImageAt(tile, prevX + c * 42.0f, prevY + f * 42.0f, 0.50f, &tinte, 1.5f, 1.5f);
            } else {
                C2D_DrawImageAt(tile, prevX + c * 42.0f, prevY + f * 42.0f, 0.50f, nullptr, 1.5f, 1.5f);
            }
        }
    }

    C2D_Image rey = gestorSprites.obtenerImagenPieza(TipoPieza::Rey, ColorPieza::Blancas);
    C2D_DrawImageAt(rey, prevX + 42.0f, prevY + 42.0f, 0.65f, nullptr, 1.5f, 1.5f);
    if (progreso.obtenerCosmeticoEquipado() > 0 && gestorSprites.tieneHojaCosmeticos()) {
        const auto idx = static_cast<IndiceSpriteCosmetico>(progreso.obtenerCosmeticoEquipado() - 1);
        C2D_DrawImageAt(gestorSprites.obtenerImagenCosmetico(idx),
                        prevX + 42.0f, prevY + 37.0f, 0.72f, nullptr, 1.3f, 1.3f);
    }

    C2D_DrawLine(prevX + 10.0f, prevY + 20.0f, pal.obtenerColorTinta(),
                 prevX + 74.0f, prevY + 20.0f, pal.obtenerColorTinta(), 3.0f, 0.75f);

    // Si se esta mostrando el QR de un bot para compartir, renderizarlo grande y limpio en pantalla superior
    if (mostrandoQrBot_ && gestorQr.tieneQRGenerado()) {
        C2D_DrawRectSolid(23.0f, 23.0f, 0.80f, 354.0f, 194.0f, COLOR_FONDO_INTERIOR);
        dibujarTextoSimple(buferTexto, 36.0f, 34.0f, 0.54f, COLOR_TEXTO_DORADO, "Compartir Bot por QR", 0.90f);
        if (!listaBotsSD_.empty()) {
            const auto& b = listaBotsSD_[static_cast<std::size_t>(indiceBotSel_)];
            dibujarTextoSimple(buferTexto, 36.0f, 68.0f, 0.46f, COLOR_TEXTO_CREMA, b.nombre.c_str(), 0.90f);
            char info[48];
            std::snprintf(info, sizeof(info), "ELO %d | Skill %d", b.elo, b.skill);
            dibujarTextoSimple(buferTexto, 36.0f, 94.0f, 0.44f, COLOR_TEXTO_EXITO, info, 0.90f);
        }
        dibujarTextoSimple(buferTexto, 36.0f, 130.0f, 0.40f, COLOR_TEXTO_SUAVE, "Escanea con otra 3DS desde", 0.90f);
        dibujarTextoSimple(buferTexto, 36.0f, 150.0f, 0.40f, COLOR_TEXTO_SUAVE, "Personalizar -> Escanear QR.", 0.90f);
        dibujarTextoSimple(buferTexto, 36.0f, 184.0f, 0.42f, COLOR_TEXTO_DORADO, "Pulsa B o toca para cerrar.", 0.90f);
        gestorQr.dibujarQRGenerado(226.0f, 42.0f, 138.0f, 0.88f);
        return;
    }

    // Panel derecho biselado 16-bit: estado de escaneo QR, descarga HTTPS o detalles de Bot QR
    InterfazPantallas::dibujarTarjetaInfo(130.0f, 106.0f, 248.0f, 114.0f, 0.45f, gestorSprites);
    const EstadoDescargaPack estadoPack = gestorPacks.obtenerEstadoDescarga();
    if (estadoPack != EstadoDescargaPack::Inactivo) {
        dibujarTextoSimple(buferTexto, 142.0f, 114.0f, 0.52f, COLOR_TEXTO_DORADO, "Pack HTTPS", 0.70f);
        InterfazPantallas::dibujarTextoEnvuelto(buferTexto, 142.0f, 136.0f, 224.0f, 0.48f, COLOR_TEXTO_CREMA,
                                                gestorPacks.obtenerMensajeEstado().c_str(), 2, 17.0f, 0.70f);
        if (estadoPack == EstadoDescargaPack::DescargandoArchivos) {
            int act = 0, tot = 1, pct = 0;
            gestorPacks.obtenerProgreso(act, tot, pct);
            char prog[48];
            std::snprintf(prog, sizeof(prog), "Archivo %d/%d (%d%%)", act, tot, pct);
            dibujarTextoSimple(buferTexto, 142.0f, 172.0f, 0.48f, COLOR_TEXTO_EXITO, prog, 0.70f);
            InterfazPantallas::dibujarBarraProgresoTexturizada(142.0f, 194.0f, 222.0f, 16.0f,
                                                               static_cast<float>(pct) / 100.0f, 0.55f, gestorSprites);
        }
    } else if (gestorQr.estaEscaneando()) {
        gestorQr.dibujarVistaPreviaCamara(138.0f, 112.0f, 128.0f, 96.0f, 0.55f, buferTexto);
        dibujarTextoSimple(buferTexto, 272.0f, 114.0f, 0.44f, COLOR_TEXTO_EXITO, "Camara QR", 0.70f);
        InterfazPantallas::dibujarTextoEnvuelto(buferTexto, 272.0f, 134.0f, 100.0f, 0.39f, COLOR_TEXTO_CREMA,
                                                "BOT / TEMA / PACK", 2, 15.0f, 0.70f);
        dibujarTextoSimple(buferTexto, 272.0f, 184.0f, 0.40f, COLOR_TEXTO_DORADO, "B: Cancelar", 0.70f);
    } else if (pestanaPersonalizar_ == 4 && !listaBotsSD_.empty()) {
        const auto& bot = listaBotsSD_[static_cast<std::size_t>(indiceBotSel_)];
        const std::string& fotoActiva = creandoBot_
                                            ? ((!fotosDisponiblesSD_.empty() && indiceFotoBotSel_ < static_cast<int>(fotosDisponiblesSD_.size()))
                                                   ? fotosDisponiblesSD_[static_cast<std::size_t>(indiceFotoBotSel_)]
                                                   : std::string())
                                            : bot.foto;
        if (!fotoActiva.empty() && fotoBotPreview_.cargarDesdeNombreSD(fotoActiva)) {
            C2D_DrawImageAt(fotoBotPreview_.obtenerImagen(), 312.0f, 114.0f, 0.70f, nullptr, 0.85f, 0.85f);
        }
        dibujarTextoSimple(buferTexto, 142.0f, 114.0f, 0.54f, COLOR_TEXTO_DORADO, bot.nombre.c_str(), 0.70f);
        char infoBot[64];
        std::snprintf(infoBot, sizeof(infoBot), "ELO %d | Skill %d", bot.elo, bot.skill);
        dibujarTextoSimple(buferTexto, 142.0f, 140.0f, 0.48f, COLOR_TEXTO_EXITO, infoBot, 0.70f);
        InterfazPantallas::dibujarTextoEnvuelto(buferTexto, 142.0f, 162.0f, 224.0f, 0.48f, COLOR_TEXTO_CREMA,
                                                bot.frase.c_str(), 2, 17.0f, 0.70f);
    } else {
        dibujarTextoSimple(buferTexto, 142.0f, 114.0f, 0.52f, COLOR_TEXTO_DORADO, "Estado / Vista previa", 0.70f);
        InterfazPantallas::dibujarTextoEnvuelto(
            buferTexto, 142.0f, 138.0f, 224.0f, 0.48f, COLOR_TEXTO_CREMA, mensajePersonalizar_.c_str(), 2, 18.0f, 0.70f
        );
        dibujarTextoSimple(buferTexto, 142.0f, 184.0f, 0.44f, COLOR_TEXTO_EXITO, "Guardado en progreso.json", 0.70f);
    }
}

void EscenasArcadeYPersonalizar::dibujarPersonalizarInferior(C2D_TextBuf buferTexto,
                                                             const GestorDeSprites& gestorSprites,
                                                             const GestorDeProgreso& progreso,
                                                             const GestorQR& gestorQr,
                                                             const GestorPacksSD& gestorPacks) {
    C2D_DrawRectSolid(0.0f, 0.0f, 0.05f, 320.0f, 240.0f, COLOR_FONDO);

    // 5 pestanas superiores dedicadas (texturizadas activa vs inactiva)
    const char* nombresPestana[5] = {"Acc.", "RGB", "Audio", "Sprites", "Bots"};
    for (int t = 0; t < 5; ++t) {
        const float tx = 8.0f + t * 61.0f;
        const bool act = (pestanaPersonalizar_ == t);
        InterfazPantallas::dibujarBotonTexturizado(
            tx, 6.0f, 59.0f, 24.0f, 0.35f,
            act ? IndiceSpriteUiHud::UiPestanaActiva : IndiceSpriteUiHud::UiPestanaInactiva,
            gestorSprites
        );
        dibujarTextoSimple(buferTexto, tx + 6.0f, 10.0f, 0.46f, COLOR_TEXTO_CREMA, nombresPestana[t], 0.55f);
    }

    if (pestanaPersonalizar_ == 0) {
        for (int i = 0; i < 9; ++i) {
            const float cx = 18.0f + (i % 3) * 98.0f;
            const float cy = 38.0f + (i / 3) * 52.0f;
            const bool desbloqueado = (i == 0) || progreso.estaCosmeticoDesbloqueado(i - 1);
            const bool equipado     = (progreso.obtenerCosmeticoEquipado() == i);

            const IndiceSpriteUiHud texCard = !desbloqueado
                                                  ? IndiceSpriteUiHud::UiBotonBloqueado
                                                  : (equipado ? IndiceSpriteUiHud::UiBotonVerde : IndiceSpriteUiHud::UiBotonOscuro);
            InterfazPantallas::dibujarBotonTexturizado(cx, cy, 90.0f, 46.0f, 0.30f, texCard, gestorSprites);
            if (i == indiceCosmeticoSeleccionado_) {
                dibujarMarco(cx, cy, 90.0f, 46.0f, 1.5f, 0.35f, COLOR_BORDE_DORADO);
            }

            if (i == 0) {
                dibujarTextoSimple(buferTexto, cx + 16.0f, cy + 14.0f, 0.42f, COLOR_TEXTO_CREMA, "Ninguno", 0.55f);
            } else {
                if (gestorSprites.tieneHojaCosmeticos()) {
                    C2D_DrawImageAt(gestorSprites.obtenerImagenCosmetico(static_cast<IndiceSpriteCosmetico>(i - 1)),
                                    cx + 4.0f, cy + 9.0f, 0.45f);
                }
                dibujarTextoSimple(buferTexto, cx + 34.0f, cy + 8.0f, 0.28f,
                                   desbloqueado ? COLOR_TEXTO_CREMA : COLOR_TEXTO_SUAVE,
                                   GestorDeProgreso::obtenerNombreCosmetico(i - 1), 0.55f);
                if (!desbloqueado) {
                    char req[20];
                    std::snprintf(req, sizeof(req), "%d pts", progreso.obtenerPuntosRequeridosParaCosmetico(i - 1));
                    dibujarTextoSimple(buferTexto, cx + 36.0f, cy + 25.0f, 0.29f, COLOR_TEXTO_DORADO, req, 0.55f);
                } else {
                    dibujarTextoSimple(buferTexto, cx + 36.0f, cy + 25.0f, 0.29f, COLOR_TEXTO_EXITO,
                                       equipado ? "Equipado" : "Listo", 0.55f);
                }
            }
        }
    } else if (pestanaPersonalizar_ == 1) {
        const char* objetivos[3] = {"Cas. Clara", "Cas. Oscura", "Tinta"};
        for (int t = 0; t < 3; ++t) {
            const float bx = 16.0f + t * 98.0f;
            C2D_DrawRectSolid(bx, 40.0f, 0.35f, 92.0f, 24.0f, (objetivoColorRGB_ == t) ? COLOR_TARJETA_ACTIVA : COLOR_BOTON_OSCURO);
            dibujarTextoSimple(buferTexto, bx + 10.0f, 45.0f, 0.40f, COLOR_TEXTO_CREMA, objetivos[t], 0.55f);
        }

        const PaletaTemaRGB& pal = progreso.obtenerPaleta();
        uint8_t vals[3] = {pal.casillaClaraR, pal.casillaClaraG, pal.casillaClaraB};
        if (objetivoColorRGB_ == 1) { vals[0] = pal.casillaOscuraR; vals[1] = pal.casillaOscuraG; vals[2] = pal.casillaOscuraB; }
        else if (objetivoColorRGB_ == 2) { vals[0] = pal.tintaR; vals[1] = pal.tintaG; vals[2] = pal.tintaB; }

        const char* nombresCanal[3] = {"Rojo (R)", "Verde (G)", "Azul (B)"};
        const uint32_t coloresBarra[3] = {
            C2D_Color32(235, 75, 75, 255),
            C2D_Color32(75, 220, 110, 255),
            C2D_Color32(85, 155, 245, 255)
        };

        for (int c = 0; c < 3; ++c) {
            const float y = 80.0f + c * 38.0f;
            char lbl[32];
            std::snprintf(lbl, sizeof(lbl), "%s: %u", nombresCanal[c], static_cast<unsigned>(vals[c]));
            dibujarTextoSimple(buferTexto, 58.0f, y - 14.0f, 0.38f, COLOR_TEXTO_SUAVE, lbl, 0.55f);

            InterfazPantallas::dibujarBotonTexturizado(20.0f, y, 32.0f, 26.0f, 0.40f, IndiceSpriteUiHud::UiCtrlMenos, gestorSprites);
            InterfazPantallas::dibujarBotonTexturizado(268.0f, y, 32.0f, 26.0f, 0.40f, IndiceSpriteUiHud::UiCtrlMas, gestorSprites);

            InterfazPantallas::dibujarBotonTexturizado(58.0f, y + 4.0f, 204.0f, 18.0f, 0.40f, IndiceSpriteUiHud::UiBarraRiel, gestorSprites);
            const float w = 198.0f * (static_cast<float>(vals[c]) / 255.0f);
            if (w > 1.0f) {
                C2D_DrawRectSolid(61.0f, y + 6.0f, 0.45f, w, 14.0f, coloresBarra[c]);
            }
        }
    } else if (pestanaPersonalizar_ == 2) {
        // Pestana 2: Musica y SFX desde SD
        InterfazPantallas::dibujarBotonTexturizado(14.0f, 36.0f, 110.0f, 22.0f, 0.35f,
                                                   (subgrupoLista_ == 0) ? IndiceSpriteUiHud::UiPestanaActiva : IndiceSpriteUiHud::UiPestanaInactiva,
                                                   gestorSprites);
        dibujarTextoSimple(buferTexto, 36.0f, 40.0f, 0.40f, COLOR_TEXTO_CREMA, "Musica", 0.55f);

        InterfazPantallas::dibujarBotonTexturizado(130.0f, 36.0f, 100.0f, 22.0f, 0.35f,
                                                   (subgrupoLista_ == 1) ? IndiceSpriteUiHud::UiPestanaActiva : IndiceSpriteUiHud::UiPestanaInactiva,
                                                   gestorSprites);
        dibujarTextoSimple(buferTexto, 158.0f, 40.0f, 0.40f, COLOR_TEXTO_CREMA, "SFX", 0.55f);

        InterfazPantallas::dibujarBotonTexturizado(236.0f, 36.0f, 70.0f, 22.0f, 0.35f, IndiceSpriteUiHud::UiBotonVerde, gestorSprites);
        dibujarTextoSimple(buferTexto, 242.0f, 40.0f, 0.38f, COLOR_TEXTO_CREMA, "Y:Test", 0.55f);

        const auto& lista = (subgrupoLista_ == 0) ? listaMusicaSD_ : listaSfxSD_;
        const int sel     = (subgrupoLista_ == 0) ? indiceMusicaSel_ : indiceSfxSel_;
        for (int i = 0; i < static_cast<int>(lista.size()) && i < 5; ++i) {
            const float by = 64.0f + i * 27.0f;
            const bool act = (i == sel);
            InterfazPantallas::dibujarBotonTexturizado(14.0f, by, 292.0f, 24.0f, 0.35f,
                                                       act ? IndiceSpriteUiHud::UiBotonVerde : IndiceSpriteUiHud::UiBotonOscuro,
                                                       gestorSprites);
            dibujarTextoSimple(buferTexto, 22.0f, by + 4.0f, 0.42f, COLOR_TEXTO_CREMA, lista[static_cast<std::size_t>(i)].etiqueta.c_str(), 0.55f);
        }
    } else if (pestanaPersonalizar_ == 3) {
        // Pestana 3: Piezas, Accesorios, Portada (menu.t3x) y Titulo Inicio (swkbd)
        InterfazPantallas::dibujarBotonTexturizado(10.0f, 36.0f, 66.0f, 22.0f, 0.35f,
                                                   (subgrupoLista_ == 0) ? IndiceSpriteUiHud::UiPestanaActiva : IndiceSpriteUiHud::UiPestanaInactiva,
                                                   gestorSprites);
        dibujarTextoSimple(buferTexto, 19.0f, 40.0f, 0.38f, COLOR_TEXTO_CREMA, "Piezas", 0.55f);

        InterfazPantallas::dibujarBotonTexturizado(80.0f, 36.0f, 66.0f, 22.0f, 0.35f,
                                                   (subgrupoLista_ == 1) ? IndiceSpriteUiHud::UiPestanaActiva : IndiceSpriteUiHud::UiPestanaInactiva,
                                                   gestorSprites);
        dibujarTextoSimple(buferTexto, 94.0f, 40.0f, 0.38f, COLOR_TEXTO_CREMA, "Acc.", 0.55f);

        InterfazPantallas::dibujarBotonTexturizado(150.0f, 36.0f, 72.0f, 22.0f, 0.35f,
                                                   (subgrupoLista_ == 2) ? IndiceSpriteUiHud::UiPestanaActiva : IndiceSpriteUiHud::UiPestanaInactiva,
                                                   gestorSprites);
        dibujarTextoSimple(buferTexto, 158.0f, 40.0f, 0.38f, COLOR_TEXTO_CREMA, "Portada", 0.55f);

        InterfazPantallas::dibujarBotonTexturizado(226.0f, 36.0f, 84.0f, 22.0f, 0.35f, IndiceSpriteUiHud::UiBotonVerde, gestorSprites);
        dibujarTextoSimple(buferTexto, 232.0f, 40.0f, 0.36f, COLOR_TEXTO_CREMA, "Titulo Inicio", 0.55f);

        const auto& lista = (subgrupoLista_ == 0)
                                ? listaPiezasSD_
                                : ((subgrupoLista_ == 1) ? listaCosmeticosSD_ : listaMenusSD_);
        const int sel = (subgrupoLista_ == 0)
                            ? indicePiezasSel_
                            : ((subgrupoLista_ == 1) ? indiceCosmPackSel_ : indiceMenuPackSel_);
        for (int i = 0; i < static_cast<int>(lista.size()) && i < 5; ++i) {
            const float by = 64.0f + i * 27.0f;
            const bool act = (i == sel);
            InterfazPantallas::dibujarBotonTexturizado(14.0f, by, 292.0f, 24.0f, 0.35f,
                                                       act ? IndiceSpriteUiHud::UiBotonVerde : IndiceSpriteUiHud::UiBotonOscuro,
                                                       gestorSprites);
            dibujarTextoSimple(buferTexto, 22.0f, by + 4.0f, 0.42f, COLOR_TEXTO_CREMA, lista[static_cast<std::size_t>(i)].etiqueta.c_str(), 0.55f);
        }
    } else if (pestanaPersonalizar_ == 4) {
        // Pestana 4: Botones [+Crear] [Editar] [Jugar] [QR] + Lista de Bots instalados
        InterfazPantallas::dibujarBotonTexturizado(10.0f, 36.0f, 68.0f, 22.0f, 0.35f, IndiceSpriteUiHud::UiBotonActivo, gestorSprites);
        dibujarTextoSimple(buferTexto, 16.0f, 40.0f, 0.38f, COLOR_TEXTO_CREMA, "+Crear", 0.55f);

        InterfazPantallas::dibujarBotonTexturizado(82.0f, 36.0f, 68.0f, 22.0f, 0.35f,
                                                   listaBotsSD_.empty() ? IndiceSpriteUiHud::UiBotonBloqueado : IndiceSpriteUiHud::UiBotonOscuro,
                                                   gestorSprites);
        dibujarTextoSimple(buferTexto, 92.0f, 40.0f, 0.38f, COLOR_TEXTO_CREMA, "Editar", 0.55f);

        InterfazPantallas::dibujarBotonTexturizado(154.0f, 36.0f, 88.0f, 22.0f, 0.35f,
                                                   listaBotsSD_.empty() ? IndiceSpriteUiHud::UiBotonBloqueado : IndiceSpriteUiHud::UiBotonVerde,
                                                   gestorSprites);
        dibujarTextoSimple(buferTexto, 164.0f, 40.0f, 0.38f, COLOR_TEXTO_CREMA, "Jugar (A)", 0.55f);

        InterfazPantallas::dibujarBotonTexturizado(246.0f, 36.0f, 64.0f, 22.0f, 0.35f,
                                                   listaBotsSD_.empty() ? IndiceSpriteUiHud::UiBotonBloqueado : IndiceSpriteUiHud::UiBotonOscuro,
                                                   gestorSprites);
        dibujarTextoSimple(buferTexto, 256.0f, 40.0f, 0.38f, COLOR_TEXTO_DORADO, "Ver QR", 0.55f);

        if (listaBotsSD_.empty()) {
            InterfazPantallas::dibujarCajaInterior(14.0f, 68.0f, 292.0f, 96.0f, 0.35f);
            dibujarTextoSimple(buferTexto, 26.0f, 82.0f, 0.45f, COLOR_TEXTO_DORADO, "No hay Bots personalizados.", 0.55f);
            dibujarTextoSimple(buferTexto, 26.0f, 108.0f, 0.40f, COLOR_TEXTO_CREMA, "Pulsa '+Crear' arriba o", 0.55f);
            dibujarTextoSimple(buferTexto, 26.0f, 128.0f, 0.40f, COLOR_TEXTO_CREMA, "'Escanear QR' abajo.", 0.55f);
        } else {
            for (int i = 0; i < static_cast<int>(listaBotsSD_.size()) && i < 5; ++i) {
                const float by = 64.0f + i * 27.0f;
                const bool act = (i == indiceBotSel_);
                InterfazPantallas::dibujarBotonTexturizado(14.0f, by, 292.0f, 24.0f, 0.35f,
                                                           act ? IndiceSpriteUiHud::UiBotonActivo : IndiceSpriteUiHud::UiBotonOscuro,
                                                           gestorSprites);
                char lineaBot[80];
                std::snprintf(lineaBot, sizeof(lineaBot), "%s (%d ELO | Nv.%d)",
                              listaBotsSD_[static_cast<std::size_t>(i)].nombre.c_str(),
                              listaBotsSD_[static_cast<std::size_t>(i)].elo,
                              listaBotsSD_[static_cast<std::size_t>(i)].skill);
                dibujarTextoSimple(buferTexto, 22.0f, by + 4.0f, 0.42f, COLOR_TEXTO_CREMA, lineaBot, 0.55f);
            }
        }

        // Overlay del Creador / Editor de Bots nativo (swkbd + Avatar + Skill + Foto SD/Camara)
        if (creandoBot_) {
            C2D_DrawRectSolid(0.0f, 0.0f, 0.85f, 320.0f, 240.0f, C2D_Color32(10, 12, 16, 210));
            InterfazPantallas::dibujarPanelNineSlice(8.0f, 8.0f, 304.0f, 224.0f, 0.87f, gestorSprites);
            InterfazPantallas::dibujarCajaInterior(14.0f, 14.0f, 292.0f, 212.0f, 0.89f);

            dibujarTextoSimple(buferTexto, 72.0f, 15.0f, 0.48f, COLOR_TEXTO_DORADO,
                               botEditId_.empty() ? "Crear Bot Propio" : "Editar Bot Propio", 0.95f);

            InterfazPantallas::dibujarBotonTexturizado(16.0f, 36.0f, 288.0f, 24.0f, 0.91f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
            char lblNom[64];
            std::snprintf(lblNom, sizeof(lblNom), "Nombre: %s", botNuevoNombre_.c_str());
            dibujarTextoSimple(buferTexto, 24.0f, 40.0f, 0.42f, COLOR_TEXTO_CREMA, lblNom, 0.95f);

            InterfazPantallas::dibujarBotonTexturizado(16.0f, 64.0f, 288.0f, 24.0f, 0.91f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
            char lblFra[80];
            std::snprintf(lblFra, sizeof(lblFra), "Frase: %s", botNuevoFrase_.c_str());
            dibujarTextoSimple(buferTexto, 24.0f, 68.0f, 0.40f, COLOR_TEXTO_CREMA, lblFra, 0.95f);

            // Avatar (- / +)
            InterfazPantallas::dibujarBotonTexturizado(16.0f, 92.0f, 40.0f, 24.0f, 0.91f, IndiceSpriteUiHud::UiCtrlMenos, gestorSprites);
            InterfazPantallas::dibujarBotonTexturizado(264.0f, 92.0f, 40.0f, 24.0f, 0.91f, IndiceSpriteUiHud::UiCtrlMas, gestorSprites);
            char lblAv[40];
            std::snprintf(lblAv, sizeof(lblAv), "Modelo generico #%d/5", botNuevoAvatar_ + 1);
            dibujarTextoSimple(buferTexto, 72.0f, 96.0f, 0.42f, COLOR_TEXTO_DORADO, lblAv, 0.95f);

            // Fuerza / Skill Level 0..20 (- / +)
            InterfazPantallas::dibujarBotonTexturizado(16.0f, 120.0f, 40.0f, 24.0f, 0.91f, IndiceSpriteUiHud::UiCtrlMenos, gestorSprites);
            InterfazPantallas::dibujarBotonTexturizado(264.0f, 120.0f, 40.0f, 24.0f, 0.91f, IndiceSpriteUiHud::UiCtrlMas, gestorSprites);
            char lblSk[48];
            std::snprintf(lblSk, sizeof(lblSk), "Skill %d (~%d ELO)", botNuevoSkill_, 600 + botNuevoSkill_ * 100);
            dibujarTextoSimple(buferTexto, 76.0f, 124.0f, 0.42f, COLOR_TEXTO_EXITO, lblSk, 0.95f);

            // Foto SD (< / >) y Boton Foto Camara (cam:u)
            InterfazPantallas::dibujarBotonTexturizado(16.0f, 148.0f, 34.0f, 26.0f, 0.91f, IndiceSpriteUiHud::UiCtrlIzq, gestorSprites);
            InterfazPantallas::dibujarBotonTexturizado(174.0f, 148.0f, 34.0f, 26.0f, 0.91f, IndiceSpriteUiHud::UiCtrlDer, gestorSprites);

            const std::string fotoTxt = (!fotosDisponiblesSD_.empty() &&
                                         indiceFotoBotSel_ < static_cast<int>(fotosDisponiblesSD_.size()) &&
                                         !fotosDisponiblesSD_[static_cast<std::size_t>(indiceFotoBotSel_)].empty())
                                            ? fotosDisponiblesSD_[static_cast<std::size_t>(indiceFotoBotSel_)]
                                            : "Sin foto SD";
            dibujarTextoSimple(buferTexto, 56.0f, 154.0f, 0.36f, COLOR_TEXTO_CREMA, fotoTxt.c_str(), 0.95f);

            InterfazPantallas::dibujarBotonTexturizado(212.0f, 148.0f, 92.0f, 26.0f, 0.91f, IndiceSpriteUiHud::UiBotonActivo, gestorSprites);
            dibujarTextoSimple(buferTexto, 218.0f, 153.0f, 0.36f, COLOR_TEXTO_DORADO, "Foto Camara", 0.95f);

            InterfazPantallas::dibujarBotonTexturizado(16.0f, 186.0f, 132.0f, 30.0f, 0.92f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
            dibujarTextoSimple(buferTexto, 44.0f, 192.0f, 0.45f, COLOR_TEXTO_CREMA, "Cancelar", 0.96f);

            InterfazPantallas::dibujarBotonTexturizado(160.0f, 186.0f, 144.0f, 30.0f, 0.92f, IndiceSpriteUiHud::UiBotonVerde, gestorSprites);
            dibujarTextoSimple(buferTexto, 182.0f, 192.0f, 0.45f, COLOR_TEXTO_CREMA, "Guardar Bot", 0.96f);
            return;
        }
    }

    // Barra inferior fija: [Restablecer] [Escanear QR] [Guardar]
    InterfazPantallas::dibujarBotonTexturizado(8.0f, 206.0f, 88.0f, 26.0f, 0.40f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
    dibujarTextoSimple(buferTexto, 14.0f, 211.0f, 0.40f, COLOR_TEXTO_CREMA, "Restablec.", 0.55f);

    InterfazPantallas::dibujarBotonTexturizado(102.0f, 206.0f, 114.0f, 26.0f, 0.40f,
                                               gestorQr.estaEscaneando() ? IndiceSpriteUiHud::UiBotonActivo : IndiceSpriteUiHud::UiBotonOscuro,
                                               gestorSprites);
    dibujarTextoSimple(buferTexto, 110.0f, 211.0f, 0.40f, COLOR_TEXTO_DORADO,
                       gestorQr.estaEscaneando() ? "Detener QR" : "Escanear QR", 0.55f);

    InterfazPantallas::dibujarBotonTexturizado(222.0f, 206.0f, 90.0f, 26.0f, 0.40f, IndiceSpriteUiHud::UiBotonVerde, gestorSprites);
    dibujarTextoSimple(buferTexto, 236.0f, 211.0f, 0.42f, COLOR_TEXTO_CREMA, "Guardar", 0.55f);

    // Overlay de confirmacion / progreso de descarga de Pack HTTPS
    const EstadoDescargaPack estadoPack = gestorPacks.obtenerEstadoDescarga();
    if (estadoPack == EstadoDescargaPack::EsperandoConfirmacion) {
        C2D_DrawRectSolid(0.0f, 0.0f, 0.88f, 320.0f, 240.0f, C2D_Color32(10, 12, 16, 190));
        InterfazPantallas::dibujarPanelNineSlice(20.0f, 44.0f, 280.0f, 152.0f, 0.90f, gestorSprites);
        InterfazPantallas::dibujarCajaInterior(29.0f, 53.0f, 262.0f, 134.0f, 0.92f);

        const ManifiestoPackQR man = gestorPacks.obtenerManifiestoPendiente();
        dibujarTextoSimple(buferTexto, 40.0f, 62.0f, 0.50f, COLOR_TEXTO_DORADO, "Confirmar descarga", 0.96f);
        char lineaNombre[80];
        std::snprintf(lineaNombre, sizeof(lineaNombre), "Pack: %s", man.nombre.c_str());
        dibujarTextoSimple(buferTexto, 40.0f, 90.0f, 0.45f, COLOR_TEXTO_CREMA, lineaNombre, 0.96f);
        char lineaInc[80];
        std::snprintf(lineaInc, sizeof(lineaInc), "Incluye: %s (%u)", man.resumenContenido.c_str(), static_cast<unsigned>(man.archivos.size()));
        dibujarTextoSimple(buferTexto, 40.0f, 114.0f, 0.42f, COLOR_TEXTO_EXITO, lineaInc, 0.96f);

        InterfazPantallas::dibujarBotonTexturizado(40.0f, 152.0f, 114.0f, 30.0f, 0.94f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
        dibujarTextoSimple(buferTexto, 58.0f, 158.0f, 0.44f, COLOR_TEXTO_CREMA, "B: Cancelar", 0.98f);

        InterfazPantallas::dibujarBotonTexturizado(166.0f, 152.0f, 114.0f, 30.0f, 0.94f, IndiceSpriteUiHud::UiBotonVerde, gestorSprites);
        dibujarTextoSimple(buferTexto, 178.0f, 158.0f, 0.44f, COLOR_TEXTO_CREMA, "A: Descargar", 0.98f);
    } else if (estadoPack == EstadoDescargaPack::DescargandoManifiesto || estadoPack == EstadoDescargaPack::DescargandoArchivos) {
        C2D_DrawRectSolid(0.0f, 0.0f, 0.88f, 320.0f, 240.0f, C2D_Color32(10, 12, 16, 190));
        InterfazPantallas::dibujarPanelNineSlice(24.0f, 60.0f, 272.0f, 132.0f, 0.90f, gestorSprites);
        InterfazPantallas::dibujarCajaInterior(33.0f, 69.0f, 254.0f, 114.0f, 0.92f);

        dibujarTextoSimple(buferTexto, 44.0f, 80.0f, 0.48f, COLOR_TEXTO_DORADO, "Descargando Pack...", 0.96f);
        dibujarTextoSimple(buferTexto, 44.0f, 108.0f, 0.40f, COLOR_TEXTO_CREMA, gestorPacks.obtenerMensajeEstado().c_str(), 0.96f);

        InterfazPantallas::dibujarBotonTexturizado(96.0f, 154.0f, 128.0f, 28.0f, 0.94f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
        dibujarTextoSimple(buferTexto, 118.0f, 159.0f, 0.44f, COLOR_TEXTO_CREMA, "B: Cancelar", 0.98f);
    }
}

} // namespace Ajedrez3DS
