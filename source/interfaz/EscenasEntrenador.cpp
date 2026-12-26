#include "interfaz/EscenasEntrenador.hpp"

#include "ajedrez/ValidadorReglas.hpp"
#include "graficos/InterfazPantallas.hpp"
#include "nucleo/Constantes.hpp"

#include <3ds.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace Ajedrez3DS {

namespace {

const uint32_t COLOR_FONDO          = C2D_Color32( 22,  25,  33, 255);
const uint32_t COLOR_TARJETA        = C2D_Color32( 46,  34,  24, 240);
const uint32_t COLOR_TARJETA_ACTIVA = C2D_Color32(118,  78,  38, 255);
const uint32_t COLOR_BOTON_OSCURO   = C2D_Color32( 66,  44,  28, 245);
const uint32_t COLOR_BOTON_VERDE    = C2D_Color32( 54, 128,  66, 255);
const uint32_t COLOR_BOTON_BLOQ     = C2D_Color32( 48,  48,  54, 210);
const uint32_t COLOR_BORDE_DORADO   = C2D_Color32(250, 214, 104, 255);
const uint32_t COLOR_TEXTO_CLARO    = C2D_Color32(246, 242, 232, 255);
const uint32_t COLOR_TEXTO_SUAVE    = C2D_Color32(198, 192, 178, 255);
const uint32_t COLOR_TEXTO_DORADO   = C2D_Color32(250, 212, 102, 255);
const uint32_t COLOR_TEXTO_OSCURO   = C2D_Color32( 46,  28,  16, 255);
const uint32_t COLOR_TEXTO_ALERTA   = C2D_Color32(255, 130, 120, 255); // Rojo coral claro de alto contraste
const uint32_t COLOR_FONDO_ALERTA   = C2D_Color32( 18,  12,  10, 210);
const uint32_t COLOR_SOMBRA_TEXTO   = C2D_Color32(  0,   0,   0, 176); // 0xB0000000 sombra paralela 1 px
const uint32_t COLOR_TEXTO_EXITO    = C2D_Color32(116, 226, 134, 255);

bool enRect(uint16_t px, uint16_t py, float x, float y, float w, float h) {
    return px >= x && px <= (x + w) && py >= y && py <= (y + h);
}

void dibujarMarco(float x, float y, float w, float h, float g, float z, uint32_t color) {
    C2D_DrawRectSolid(x, y, z, w, g, color);
    C2D_DrawRectSolid(x, y + h - g, z, w, g, color);
    C2D_DrawRectSolid(x, y, z, g, h, color);
    C2D_DrawRectSolid(x + w - g, y, z, g, h, color);
}

std::string extraerCampoJsonSimple(const std::string& bloque, const std::string& clave) {
    const std::string patron = "\"" + clave + "\"";
    std::size_t pos = bloque.find(patron);
    if (pos == std::string::npos) return "";
    pos = bloque.find(':', pos + patron.size());
    if (pos == std::string::npos) return "";
    pos = bloque.find('"', pos + 1);
    if (pos == std::string::npos) return "";
    const std::size_t fin = bloque.find('"', pos + 1);
    if (fin == std::string::npos) return "";
    return bloque.substr(pos + 1, fin - pos - 1);
}

int extraerEnteroJsonSimple(const std::string& bloque, const std::string& clave, int porDefecto) {
    const std::string patron = "\"" + clave + "\"";
    std::size_t pos = bloque.find(patron);
    if (pos == std::string::npos) return porDefecto;
    pos = bloque.find(':', pos + patron.size());
    if (pos == std::string::npos) return porDefecto;
    return std::atoi(bloque.c_str() + pos + 1);
}

struct InfoBloqueAcademia {
    const char* nombreCorto;
    const char* subtitulo;
    int         tandaInicioGlobal; // 0..22
    int         cantidadTandas;    // 2, 3 o 4
    int         tamanoTanda;       // 5 o 10
};

constexpr InfoBloqueAcademia BLOQUES_ACADEMIA[8] = {
    {"0. Primeros Pasos", "Movimiento, capturas, valor y defensa basica.",          0, 3,  5},
    {"1. Jaque y Reglas", "3 salidas de jaque, mate/ahogado, enroque y al paso.",   3, 3,  5},
    {"2. Mates Clasicos", "Capablanca: escalerilla, pasillo, arabe, coz y Boden.",  6, 3,  5},
    {"3. Aperturas",      "Centro y lineas reales: Italiana, Espanola, Siciliana.", 9, 4,  5},
    {"4. Tactica I",      "Horquillas, clavadas, descubiertas, doble jaque y X.",  13, 2, 10},
    {"5. Tactica II",     "Desviacion, atraccion, sobrecarga y mates en 2-3.",     15, 2, 10},
    {"6. Estrategia",     "Columnas abiertas, puestos avanzados y ataque al rey.", 17, 3,  5},
    {"7. Finales Libro",  "Cuadrado, oposicion, Philidor, Lucena y ahogado.",      20, 3,  5}
};

constexpr int TOTAL_LECCIONES_ACADEMIA = 135;

int contarTotalLeccionesAcademiaCompletadas(const GestorDeProgreso& progreso) {
    int suma = 0;
    for (int b = 0; b < 8; ++b) {
        suma += progreso.contarLeccionesBloqueCompletadas(
            BLOQUES_ACADEMIA[b].tandaInicioGlobal,
            BLOQUES_ACADEMIA[b].cantidadTandas,
            BLOQUES_ACADEMIA[b].tamanoTanda
        );
    }
    return suma;
}

const uint32_t COLOR_CAJA_DIALOGO = C2D_Color32(24, 15, 10, 224);

const char* nombreClasificacion(ClasificacionJugada clasif) {
    switch (clasif) {
        case ClasificacionJugada::Brillante:     return "Brillante (!!)";
        case ClasificacionJugada::Genial:        return "Genial (!)";
        case ClasificacionJugada::Mejor:         return "Mejor";
        case ClasificacionJugada::Excelente:     return "Excelente";
        case ClasificacionJugada::Bueno:         return "Buena";
        case ClasificacionJugada::Libro:         return "Libro";
        case ClasificacionJugada::Forzada:       return "Forzada";
        case ClasificacionJugada::Imprecision:   return "Imprecision (?!)";
        case ClasificacionJugada::Error:         return "Error (?)";
        case ClasificacionJugada::ErrorGarrafal: return "Blunder (?\?)";
        default:                                 return "Inicio";
    }
}

uint32_t colorFondoClasificacion(ClasificacionJugada clasif) {
    switch (clasif) {
        case ClasificacionJugada::Brillante:     return C2D_Color32( 22, 142, 168, 240);
        case ClasificacionJugada::Genial:        return C2D_Color32( 46, 118, 206, 240);
        case ClasificacionJugada::Mejor:         return C2D_Color32( 42, 146,  72, 240);
        case ClasificacionJugada::Excelente:     return C2D_Color32( 66, 152,  82, 240);
        case ClasificacionJugada::Bueno:         return C2D_Color32( 78, 128,  98, 240);
        case ClasificacionJugada::Libro:         return C2D_Color32(142, 102,  52, 240);
        case ClasificacionJugada::Forzada:       return C2D_Color32(104, 118, 134, 240);
        case ClasificacionJugada::Imprecision:   return C2D_Color32(178, 144,  38, 240);
        case ClasificacionJugada::Error:         return C2D_Color32(198, 104,  36, 240);
        case ClasificacionJugada::ErrorGarrafal: return C2D_Color32(182,  44,  44, 240);
        default:                                 return C2D_Color32( 62,  52,  42, 240);
    }
}

const char* etiquetaModoCiegas(ModoAjedrezACiegas modo) {
    switch (modo) {
        case ModoAjedrezACiegas::Normal:                 return "Normal";
        case ModoAjedrezACiegas::DesvanecerTresSegundos: return "3 seg";
        case ModoAjedrezACiegas::CiegasTotal:            return "Ciegas";
        default:                                         return "Normal";
    }
}

} // namespace

void EscenasEntrenador::dibujarTextoSimple(C2D_TextBuf buferTexto,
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
// 1. SELECTOR DE RIVALES VS. BOT (Escalera ELO + Tu Fantasma + Horario)
// ============================================================================

void EscenasEntrenador::prepararSelectorBot() {
    catalogoRivalesBase_  = OponenteMotorPropio::obtenerCatalogoRivales();
    botsPersonalizadosSD_ = GestorPacksSD::cargarBotsPersonalizados();
    catalogoMisBots_.clear();

    // Integrar bots personalizados creados o instalados por QR (sdmc:/3ds/chess_3ds/bots/*.json)
    for (const auto& bot : botsPersonalizadosSD_) {
        PerfilRivalBot perfil;
        perfil.nombre              = bot.nombre.c_str();
        perfil.eloEstimado         = bot.elo;
        perfil.estilo              = EstiloPersonalidadIA::Equilibrado;
        perfil.profundidadBase     = 6;
        perfil.avatar              = static_cast<IndiceSpritePersonaje>(
            static_cast<std::size_t>(IndiceSpritePersonaje::RivalElo1) + static_cast<std::size_t>(bot.avatar % 5)
        );
        perfil.dialogoInicio       = bot.frase.c_str();
        perfil.dialogoBrillante    = "Gran tactica (!!)!";
        perfil.dialogoError        = "Esa jugada tiene riesgo (?\?).";
        perfil.etiquetaHorario       = "Mi Bot (SF11)";
        perfil.desbloqueadoAhora     = true;
        perfil.usarStockfish         = true;
        perfil.nivelSkillStockfish   = bot.skill;
        perfil.rutaFotoPersonalizada = bot.foto.empty() ? nullptr : bot.foto.c_str();
        catalogoMisBots_.push_back(perfil);
    }

    pestanaSelectorBot_      = 0;
    indiceRivalSeleccionado_ = 0;
}

AccionSelectorBot EscenasEntrenador::actualizarSelectorBot(const EstadoEntrada& entrada,
                                                           PerfilRivalBot& perfilElegidoSalida,
                                                           int& indiceRivalSalida,
                                                           bool& reprodujoClic) {
    reprodujoClic = false;
    if (catalogoRivalesBase_.empty()) {
        prepararSelectorBot();
    }

    if (entrada.botonCancelar) {
        reprodujoClic = true;
        return AccionSelectorBot::VolverAlMenu;
    }

    const auto& listaActiva = (pestanaSelectorBot_ == 0) ? catalogoRivalesBase_ : catalogoMisBots_;
    const int total = static_cast<int>(listaActiva.size());

    if (total > 0) {
        if (entrada.desplazamientoCursorX != 0) {
            indiceRivalSeleccionado_ = (indiceRivalSeleccionado_ + entrada.desplazamientoCursorX + total) % total;
            reprodujoClic = true;
        }
        if (entrada.desplazamientoCursorY != 0) {
            indiceRivalSeleccionado_ = (indiceRivalSeleccionado_ + entrada.desplazamientoCursorY * 3 + total) % total;
            reprodujoClic = true;
        }
    }

    bool intentarJugar = entrada.botonConfirmar;
    if (entrada.toqueNuevo) {
        const uint16_t px = entrada.posicionToqueX;
        const uint16_t py = entrada.posicionToqueY;

        // Pestanas superiores: Escalera ELO (x=14..156, y=4..24) vs Mis Bots (x=164..306, y=4..24)
        if (enRect(px, py, 14.0f, 4.0f, 142.0f, 20.0f)) {
            pestanaSelectorBot_      = 0;
            indiceRivalSeleccionado_ = 0;
            reprodujoClic            = true;
            return AccionSelectorBot::Ninguna;
        }
        if (enRect(px, py, 164.0f, 4.0f, 142.0f, 20.0f)) {
            pestanaSelectorBot_      = 1;
            indiceRivalSeleccionado_ = 0;
            reprodujoClic            = true;
            return AccionSelectorBot::Ninguna;
        }

        // Cuadricula 3x3 de rivales en pantalla tactil
        for (int i = 0; i < total && i < 9; ++i) {
            const float tx = 14.0f + (i % 3) * 100.0f;
            const float ty = 28.0f + (i / 3) * 55.0f;
            if (enRect(px, py, tx, ty, 92.0f, 49.0f)) {
                indiceRivalSeleccionado_ = i;
                reprodujoClic            = true;
            }
        }
        // Botones inferiores: Volver (x=12..90), Color (x=96..212), Jugar (x=218..308)
        if (enRect(px, py, 12.0f, 200.0f, 78.0f, 28.0f)) {
            reprodujoClic = true;
            return AccionSelectorBot::VolverAlMenu;
        }
        if (enRect(px, py, 96.0f, 200.0f, 116.0f, 28.0f)) {
            preferenciaColorBot_ = static_cast<PreferenciaColorJugador>(
                (static_cast<int>(preferenciaColorBot_) + 1) % 3
            );
            reprodujoClic = true;
            return AccionSelectorBot::Ninguna;
        }
        if (enRect(px, py, 218.0f, 200.0f, 90.0f, 28.0f)) {
            intentarJugar = true;
        }
    }

    if (intentarJugar && total > 0 && indiceRivalSeleccionado_ < total) {
        const PerfilRivalBot& elegido = listaActiva[static_cast<std::size_t>(indiceRivalSeleccionado_)];
        if (elegido.desbloqueadoAhora) {
            reprodujoClic       = true;
            perfilElegidoSalida = elegido;
            indiceRivalSalida   = (pestanaSelectorBot_ == 0) ? indiceRivalSeleccionado_ : (100 + indiceRivalSeleccionado_);
            return AccionSelectorBot::IniciarContraBot;
        }
    }

    return AccionSelectorBot::Ninguna;
}

void EscenasEntrenador::dibujarSelectorBotSuperior(C2D_TextBuf buferTexto,
                                                   const GestorDeSprites& gestorSprites) {
    InterfazPantallas::dibujarPanelSuperiorDecorado(0.0f, 0.0f, 400.0f, 240.0f, 0.20f, gestorSprites);
    const auto& listaActiva = (pestanaSelectorBot_ == 0) ? catalogoRivalesBase_ : catalogoMisBots_;

    if (listaActiva.empty() || indiceRivalSeleccionado_ >= static_cast<int>(listaActiva.size())) {
        InterfazPantallas::dibujarCabeceraTitulo(36.0f, 18.0f, 328.0f, 42.0f, 0.45f, gestorSprites);
        dibujarTextoSimple(buferTexto, 84.0f, 27.0f, 0.66f, COLOR_TEXTO_DORADO, "Mis Bots Propios", 0.70f);
        InterfazPantallas::dibujarTarjetaInfo(26.0f, 74.0f, 348.0f, 136.0f, 0.45f, gestorSprites);
        dibujarTextoSimple(buferTexto, 44.0f, 92.0f, 0.56f, COLOR_TEXTO_DORADO, "No tienes Bots propios aun", 0.70f);
        InterfazPantallas::dibujarTextoEnvuelto(buferTexto, 44.0f, 124.0f, 312.0f, 0.52f, COLOR_TEXTO_CLARO,
                                                "Ve a Personalizar -> Bots para crear uno o escanear un QR.", 2, 20.0f, 0.70f);
        return;
    }

    const PerfilRivalBot& rival = listaActiva[static_cast<std::size_t>(indiceRivalSeleccionado_)];

    InterfazPantallas::dibujarTarjetaInfo(20.0f, 16.0f, 360.0f, 108.0f, 0.45f, gestorSprites);
    bool dibujoFotoPropia = false;
    if (rival.rutaFotoPersonalizada != nullptr && rival.rutaFotoPersonalizada[0] != '\0') {
        if (fotoBotPreview_.cargarDesdeNombreSD(rival.rutaFotoPersonalizada)) {
            C2D_DrawImageAt(fotoBotPreview_.obtenerImagen(), 34.0f, 32.0f, 0.60f, nullptr, 1.15f, 1.15f);
            dibujoFotoPropia = true;
        }
    }
    if (!dibujoFotoPropia && gestorSprites.tieneHojaPersonajes()) {
        const IndiceSpritePersonaje avatarVis = rival.desbloqueadoAhora
                                                    ? rival.avatar
                                                    : IndiceSpritePersonaje::RivalBloqueado;
        C2D_DrawImageAt(gestorSprites.obtenerImagenPersonaje(avatarVis), 34.0f, 32.0f, 0.60f, nullptr, 1.55f, 1.55f);
    }

    dibujarTextoSimple(buferTexto, 120.0f, 26.0f, 0.66f, COLOR_TEXTO_DORADO, rival.nombre, 0.70f);

    char lineaElo[64];
    std::snprintf(lineaElo, sizeof(lineaElo), "ELO %d | Stockfish Nv.%d", rival.eloEstimado, rival.nivelSkillStockfish);
    dibujarTextoSimple(buferTexto, 120.0f, 58.0f, 0.50f, COLOR_TEXTO_CLARO, lineaElo, 0.70f);

    if (rival.etiquetaHorario != nullptr) {
        char lineaHora[80];
        std::snprintf(lineaHora, sizeof(lineaHora), "%s: %s",
                      rival.etiquetaHorario,
                      rival.desbloqueadoAhora ? "DISPONIBLE" : "Cerrado");
        if (!rival.desbloqueadoAhora) {
            C2D_DrawRectSolid(118.0f, 84.0f, 0.55f, 246.0f, 24.0f, COLOR_FONDO_ALERTA);
        }
        dibujarTextoSimple(buferTexto, 120.0f, 86.0f, 0.48f,
                           rival.desbloqueadoAhora ? COLOR_TEXTO_EXITO : COLOR_TEXTO_ALERTA,
                           lineaHora, 0.70f);
    }

    InterfazPantallas::dibujarTarjetaInfo(20.0f, 132.0f, 360.0f, 92.0f, 0.50f, gestorSprites);
    InterfazPantallas::dibujarTextoEnvuelto(buferTexto, 36.0f, 140.0f, 328.0f, 0.50f, COLOR_TEXTO_DORADO, rival.dialogoInicio, 2, 19.0f, 0.70f);
    const char* txtColor = (preferenciaColorBot_ == PreferenciaColorJugador::Blancas)
                               ? "Tu bando: BLANCAS (mueves primero)"
                               : (preferenciaColorBot_ == PreferenciaColorJugador::Negras
                                      ? "Tu bando: NEGRAS (el Bot abre primero)"
                                      : "Tu bando: ALEATORIO (Blancas o Negras)");
    dibujarTextoSimple(buferTexto, 36.0f, 182.0f, 0.45f, COLOR_TEXTO_EXITO, txtColor, 0.70f);
    dibujarTextoSimple(buferTexto, 36.0f, 200.0f, 0.42f, COLOR_TEXTO_SUAVE,
                       "Toca Color para cambiar bando | A: Jugar | B: Volver", 0.70f);
}

void EscenasEntrenador::dibujarSelectorBotInferior(C2D_TextBuf buferTexto,
                                                   const GestorDeSprites& gestorSprites) {
    C2D_DrawRectSolid(0.0f, 0.0f, 0.05f, 320.0f, 240.0f, COLOR_FONDO);

    // Pestanas superiores texturizadas: Escalera ELO vs Mis Bots (N)
    InterfazPantallas::dibujarBotonTexturizado(
        14.0f, 4.0f, 142.0f, 20.0f, 0.35f,
        (pestanaSelectorBot_ == 0) ? IndiceSpriteUiHud::UiPestanaActiva : IndiceSpriteUiHud::UiPestanaInactiva,
        gestorSprites
    );
    dibujarTextoSimple(buferTexto, 24.0f, 5.0f, 0.46f, COLOR_TEXTO_CLARO, "Escalera ELO", 0.60f);

    InterfazPantallas::dibujarBotonTexturizado(
        164.0f, 4.0f, 142.0f, 20.0f, 0.35f,
        (pestanaSelectorBot_ == 1) ? IndiceSpriteUiHud::UiPestanaActiva : IndiceSpriteUiHud::UiPestanaInactiva,
        gestorSprites
    );
    char lblMisBots[32];
    std::snprintf(lblMisBots, sizeof(lblMisBots), "Mis Bots (%u)", static_cast<unsigned>(catalogoMisBots_.size()));
    dibujarTextoSimple(buferTexto, 178.0f, 5.0f, 0.46f, COLOR_TEXTO_DORADO, lblMisBots, 0.60f);

    const auto& listaActiva = (pestanaSelectorBot_ == 0) ? catalogoRivalesBase_ : catalogoMisBots_;
    const int total = static_cast<int>(listaActiva.size());

    if (total == 0) {
        InterfazPantallas::dibujarCajaInterior(18.0f, 44.0f, 284.0f, 120.0f, 0.30f);
        dibujarTextoSimple(buferTexto, 36.0f, 76.0f, 0.45f, COLOR_TEXTO_DORADO, "Sin bots creados aun.", 0.55f);
        dibujarTextoSimple(buferTexto, 36.0f, 106.0f, 0.40f, COLOR_TEXTO_CLARO, "Crea uno en Personalizar -> Bots.", 0.55f);
    } else {
        for (int i = 0; i < total && i < 9; ++i) {
            const PerfilRivalBot& r = listaActiva[static_cast<std::size_t>(i)];
            const float tx = 14.0f + (i % 3) * 100.0f;
            const float ty = 28.0f + (i / 3) * 55.0f;
            const bool activo = (i == indiceRivalSeleccionado_);

            const IndiceSpriteUiHud texBot = !r.desbloqueadoAhora
                                                 ? IndiceSpriteUiHud::UiBotonBloqueado
                                                 : (activo ? IndiceSpriteUiHud::UiBotonActivo : IndiceSpriteUiHud::UiBotonOscuro);
            InterfazPantallas::dibujarBotonTexturizado(tx, ty, 92.0f, 49.0f, 0.30f, texBot, gestorSprites);

            if (gestorSprites.tieneHojaPersonajes()) {
                const IndiceSpritePersonaje avatarTarjeta = r.desbloqueadoAhora
                                                                ? r.avatar
                                                                : IndiceSpritePersonaje::RivalBloqueado;
                C2D_DrawImageAt(gestorSprites.obtenerImagenPersonaje(avatarTarjeta),
                                tx + 3.0f, ty + 4.0f, 0.45f, nullptr, 0.85f, 0.85f);
            }
            dibujarTextoSimple(buferTexto, tx + 46.0f, ty + 8.0f, 0.31f,
                               r.desbloqueadoAhora ? COLOR_TEXTO_CLARO : COLOR_TEXTO_SUAVE, r.nombre, 0.55f);

            char eloTxt[24];
            std::snprintf(eloTxt, sizeof(eloTxt), "%d ELO", r.eloEstimado);
            dibujarTextoSimple(buferTexto, tx + 42.0f, ty + 26.0f, 0.30f,
                               r.desbloqueadoAhora ? COLOR_TEXTO_DORADO : COLOR_TEXTO_ALERTA,
                               r.desbloqueadoAhora ? eloTxt : "Cerrado", 0.55f);
        }
    }

    // Botones Volver, Color y Jugar (texturizados)
    InterfazPantallas::dibujarBotonTexturizado(12.0f, 200.0f, 78.0f, 28.0f, 0.40f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
    dibujarTextoSimple(buferTexto, 24.0f, 206.0f, 0.50f, COLOR_TEXTO_CLARO, "Volver", 0.55f);

    const char* etiquetaColor = (preferenciaColorBot_ == PreferenciaColorJugador::Blancas)
                                    ? "Col: Blancas"
                                    : (preferenciaColorBot_ == PreferenciaColorJugador::Negras
                                           ? "Col: Negras"
                                           : "Col: Azar");
    InterfazPantallas::dibujarBotonTexturizado(96.0f, 200.0f, 116.0f, 28.0f, 0.40f, IndiceSpriteUiHud::UiBotonActivo, gestorSprites);
    dibujarTextoSimple(buferTexto, 106.0f, 206.0f, 0.48f, COLOR_TEXTO_DORADO, etiquetaColor, 0.55f);

    const bool puedeJugar = !listaActiva.empty() &&
                            indiceRivalSeleccionado_ < total &&
                            listaActiva[static_cast<std::size_t>(indiceRivalSeleccionado_)].desbloqueadoAhora;
    InterfazPantallas::dibujarBotonTexturizado(
        218.0f, 200.0f, 90.0f, 28.0f, 0.40f,
        puedeJugar ? IndiceSpriteUiHud::UiBotonVerde : IndiceSpriteUiHud::UiBotonBloqueado,
        gestorSprites
    );
    dibujarTextoSimple(buferTexto, 238.0f, 206.0f, 0.52f, COLOR_TEXTO_CLARO, "Jugar", 0.55f);
}

// ============================================================================
// 2. VISOR DE ANALISIS POST-PARTIDA (Barra + Flecha + |< < > >|)
// ============================================================================

AccionEscenaAnalisis EscenasEntrenador::actualizarAnalisis(const EstadoEntrada& entrada,
                                                           AnalizadorPartida& analizador) {
    if (entrada.botonCancelar || entrada.botonSalir) {
        if (analizador.estaAnalizando()) {
            analizador.cancelarAnalisis();
        }
        return AccionEscenaAnalisis::Volver;
    }

    // Navegacion inmediata en modo Streaming (incluso mientras el hilo sigue evaluando)
    if (entrada.desplazamientoCursorX < 0) { analizador.jugadaAnterior();  return AccionEscenaAnalisis::SonidoClic; }
    if (entrada.desplazamientoCursorX > 0) { analizador.jugadaSiguiente(); return AccionEscenaAnalisis::SonidoClic; }

    // Navegacion adicional con C-Stick (New 3DS)
    circlePosition cstick{};
    hidCstickRead(&cstick);
    if (cooldownCstick_ > 0) --cooldownCstick_;
    if (cooldownCstick_ == 0) {
        if (cstick.dx < -45) { analizador.jugadaAnterior();  cooldownCstick_ = 10; return AccionEscenaAnalisis::SonidoClic; }
        if (cstick.dx >  45) { analizador.jugadaSiguiente(); cooldownCstick_ = 10; return AccionEscenaAnalisis::SonidoClic; }
    }

    // Botones tactiles texturizados de reproduccion en la barra lateral derecha (x=276..316)
    if (entrada.toqueNuevo) {
        const uint16_t px = entrada.posicionToqueX;
        const uint16_t py = entrada.posicionToqueY;
        if (enRect(px, py, 276.0f,  14.0f, 40.0f, 36.0f)) { analizador.irAlInicio();      return AccionEscenaAnalisis::SonidoClic; }
        if (enRect(px, py, 276.0f,  56.0f, 40.0f, 36.0f)) { analizador.jugadaAnterior();  return AccionEscenaAnalisis::SonidoClic; }
        if (enRect(px, py, 276.0f,  98.0f, 40.0f, 36.0f)) { analizador.jugadaSiguiente(); return AccionEscenaAnalisis::SonidoClic; }
        if (enRect(px, py, 276.0f, 140.0f, 40.0f, 36.0f)) { analizador.irAlFinal();       return AccionEscenaAnalisis::SonidoClic; }
        if (enRect(px, py, 276.0f, 186.0f, 40.0f, 40.0f)) {
            if (analizador.estaAnalizando()) {
                analizador.cancelarAnalisis();
            }
            return AccionEscenaAnalisis::Volver;
        }
    }

    return AccionEscenaAnalisis::Ninguna;
}

void EscenasEntrenador::dibujarAnalisisSuperior(C2D_TextBuf buferTexto,
                                                const GestorDeSprites& gestorSprites,
                                                const AnalizadorPartida& analizador) {
    InterfazPantallas::dibujarPanelSuperiorDecorado(0.0f, 0.0f, 400.0f, 240.0f, 0.10f, gestorSprites);

    const bool            enCurso = analizador.estaAnalizando();
    const PasoAnalisis    paso    = analizador.obtenerPasoActualCopia();
    const ResumenAnalisis resumen = analizador.obtenerResumenAnalisisCopia();

    // Barra vertical de evaluacion en el borde izquierdo (se actualiza en vivo conforme llegan resultados)
    AnalizadorPartida::dibujarBarraEvaluacion(10.0f, 12.0f, 18.0f, 216.0f, 0.45f,
                                              paso.evaluado ? paso.evaluacionCentipeones : 0);
    dibujarMarco(10.0f, 12.0f, 18.0f, 216.0f, 1.5f, 0.50f, COLOR_BORDE_DORADO);

    // Fila superior: tarjetas de precision de Blancas y Negras (actualizadas en vivo)
    InterfazPantallas::dibujarTarjetaInfo(36.0f, 12.0f, 172.0f, 48.0f, 0.30f, gestorSprites);
    dibujarTextoSimple(buferTexto, 48.0f, 18.0f, 0.44f, COLOR_TEXTO_SUAVE, "BLANCAS", 0.65f);
    char accB[24];
    std::snprintf(accB, sizeof(accB), "%.1f%%", static_cast<double>(resumen.precisionBlancas));
    dibujarTextoSimple(buferTexto, 122.0f, 24.0f, 0.62f, COLOR_TEXTO_EXITO, accB, 0.65f);

    InterfazPantallas::dibujarTarjetaInfo(214.0f, 12.0f, 174.0f, 48.0f, 0.30f, gestorSprites);
    dibujarTextoSimple(buferTexto, 226.0f, 18.0f, 0.44f, COLOR_TEXTO_SUAVE, "NEGRAS", 0.65f);
    char accN[24];
    std::snprintf(accN, sizeof(accN), "%.1f%%", static_cast<double>(resumen.precisionNegras));
    dibujarTextoSimple(buferTexto, 298.0f, 24.0f, 0.62f, COLOR_TEXTO_DORADO, accN, 0.65f);

    // Tarjeta central: evaluacion, etiqueta con color e insignia, y mejor jugada
    InterfazPantallas::dibujarTarjetaInfo(36.0f, 66.0f, 352.0f, 114.0f, 0.30f, gestorSprites);

    char textoEval[24];
    if (!paso.evaluado) {
        std::snprintf(textoEval, sizeof(textoEval), "...");
    } else if (paso.jugadasParaMate > 0) {
        std::snprintf(textoEval, sizeof(textoEval), "M%d", paso.jugadasParaMate);
    } else if (paso.jugadasParaMate < 0) {
        std::snprintf(textoEval, sizeof(textoEval), "-M%d", -paso.jugadasParaMate);
    } else {
        std::snprintf(textoEval, sizeof(textoEval), "%+.2f", static_cast<float>(paso.evaluacionCentipeones) / 100.0f);
    }

    const std::size_t totalJugadas = (analizador.obtenerTotalPasos() > 0) ? (analizador.obtenerTotalPasos() - 1) : 0;
    char lineaPaso[80];
    std::snprintf(lineaPaso, sizeof(lineaPaso), "Jugada %u / %u   |   Eval: %s",
                  static_cast<unsigned>(analizador.obtenerIndiceActual()),
                  static_cast<unsigned>(totalJugadas),
                  textoEval);
    dibujarTextoSimple(buferTexto, 48.0f, 74.0f, 0.48f, COLOR_TEXTO_DORADO, lineaPaso, 0.65f);

    // Indicador discreto de progreso mientras analiza
    if (enCurso) {
        std::size_t actualProg = 0;
        std::size_t totalProg  = 1;
        analizador.obtenerProgreso(actualProg, totalProg);
        char badgeProg[36];
        std::snprintf(badgeProg, sizeof(badgeProg), "Analiz. %u/%u",
                      static_cast<unsigned>(actualProg), static_cast<unsigned>(totalProg));
        C2D_DrawRectSolid(280.0f, 71.0f, 0.48f, 100.0f, 19.0f, C2D_Color32(28, 86, 116, 235));
        dibujarMarco(280.0f, 71.0f, 100.0f, 19.0f, 1.0f, 0.52f, COLOR_BORDE_DORADO);
        dibujarTextoSimple(buferTexto, 286.0f, 74.0f, 0.38f, COLOR_TEXTO_CLARO, badgeProg, 0.65f);
    }

    // Pildora de color para la etiqueta de clasificacion + icono de insignias.t3x
    const uint32_t colorPill = paso.evaluado
                                   ? colorFondoClasificacion(paso.clasificacion)
                                   : C2D_Color32(58, 62, 74, 240);
    C2D_DrawRectSolid(48.0f, 98.0f, 0.45f, 184.0f, 24.0f, colorPill);
    dibujarMarco(48.0f, 98.0f, 184.0f, 24.0f, 1.0f, 0.50f, COLOR_BORDE_DORADO);

    float textoClasifX = 56.0f;
    if (paso.evaluado && paso.clasificacion != ClasificacionJugada::Ninguna && gestorSprites.estaCargado()) {
        C2D_Image imgInsignia = gestorSprites.obtenerImagenInsignia(paso.clasificacion);
        if (imgInsignia.subtex != nullptr) {
            const float esc = 16.0f / static_cast<float>(imgInsignia.subtex->width > 0 ? imgInsignia.subtex->width : 16);
            C2D_DrawImageAt(imgInsignia, 54.0f, 102.0f, 0.55f, nullptr, esc, esc);
            textoClasifX = 76.0f;
        }
    }
    dibujarTextoSimple(buferTexto, textoClasifX, 102.0f, 0.46f, COLOR_TEXTO_CLARO,
                       paso.evaluado ? nombreClasificacion(paso.clasificacion) : "Evaluando...", 0.65f);

    char txtJug[32];
    std::snprintf(txtJug, sizeof(txtJug), "Jug: %s",
                  paso.movimientoJugado.esValido() ? paso.movimientoJugado.aFormatoUCI().c_str() : "--");
    dibujarTextoSimple(buferTexto, 242.0f, 102.0f, 0.48f, COLOR_TEXTO_CLARO, txtJug, 0.65f);

    char lineaMejor[80];
    if (paso.evaluado) {
        std::snprintf(lineaMejor, sizeof(lineaMejor), "Mejor (flecha): %s  |  Acc: %.0f%%",
                      paso.mejorJugadaSugerida.esValido() ? paso.mejorJugadaSugerida.aFormatoUCI().c_str() : "--",
                      static_cast<double>(paso.precisionJugada));
    } else {
        std::snprintf(lineaMejor, sizeof(lineaMejor), "Esperando evaluacion en segundo plano...");
    }
    dibujarTextoSimple(buferTexto, 48.0f, 128.0f, 0.46f, COLOR_TEXTO_EXITO, lineaMejor, 0.65f);

    char lineaInfo[96];
    if (paso.evaluado && !paso.nombreApertura.empty()) {
        std::snprintf(lineaInfo, sizeof(lineaInfo), "Apertura: %.42s", paso.nombreApertura.c_str());
        dibujarTextoSimple(buferTexto, 48.0f, 152.0f, 0.44f, COLOR_TEXTO_DORADO, lineaInfo, 0.65f);
    } else if (paso.evaluado) {
        const double perdidaMostrada = (paso.deltaWin > 0.0) ? paso.deltaWin : 0.0;
        std::snprintf(lineaInfo, sizeof(lineaInfo), "Perdida Win%%: %.1f%%  |  %.24s",
                      perdidaMostrada, analizador.obtenerTituloPartida().c_str());
        dibujarTextoSimple(buferTexto, 48.0f, 152.0f, 0.44f, COLOR_TEXTO_SUAVE, lineaInfo, 0.65f);
    } else {
        std::snprintf(lineaInfo, sizeof(lineaInfo), "Puedes navegar libremente | B: Salir");
        dibujarTextoSimple(buferTexto, 48.0f, 152.0f, 0.44f, COLOR_TEXTO_SUAVE, lineaInfo, 0.65f);
    }

    // Tarjeta inferior: conteo global de etiquetas + temporizador / estado
    InterfazPantallas::dibujarTarjetaInfo(36.0f, 186.0f, 352.0f, 42.0f, 0.30f, gestorSprites);
    char lineaResumen[96];
    std::snprintf(lineaResumen, sizeof(lineaResumen), "!! %d   Mej %d   ?! %d   ? %d   ?\? %d",
                  resumen.brillantes,
                  resumen.mejores + resumen.excelentes,
                  resumen.imprecisiones,
                  resumen.errores,
                  resumen.erroresGarrafales);
    dibujarTextoSimple(buferTexto, 48.0f, 191.0f, 0.44f, COLOR_TEXTO_CLARO, lineaResumen, 0.65f);

    char lineaPie[96];
    if (enCurso) {
        std::size_t actualProg = 0;
        std::size_t totalProg  = 1;
        analizador.obtenerProgreso(actualProg, totalProg);
        std::snprintf(lineaPie, sizeof(lineaPie), "Analizando %u/%u...  |  D-Pad  |  B: Cancelar",
                      static_cast<unsigned>(actualProg), static_cast<unsigned>(totalProg));
    } else {
        std::snprintf(lineaPie, sizeof(lineaPie), "Listo  |  D-Pad / C-Stick  |  B: Salir");
    }
    dibujarTextoSimple(buferTexto, 48.0f, 209.0f, 0.40f, COLOR_TEXTO_SUAVE, lineaPie, 0.65f);
}

void EscenasEntrenador::dibujarAnalisisInferior(C2D_TextBuf buferTexto,
                                                const GestorDeSprites& gestorSprites,
                                                const AnalizadorPartida& analizador,
                                                const ConfiguracionPartida& configuracion) {
    InterfazPantallas::dibujarPanelSuperiorDecorado(0.0f, 0.0f, 320.0f, 240.0f, 0.05f, gestorSprites);

    const PasoAnalisis paso = analizador.obtenerPasoActualCopia();
    EstadoVisualTablero visualAnalisis;
    visualAnalisis.ultimoMovimiento = paso.movimientoJugado;
    visualAnalisis.casillaCursor    = Casilla{-1, -1};

    // En analisis post-partida offline mostramos las insignias de calidad (respetando Fair Play si online)
    ConfiguracionPartida configAnalisis = configuracion;
    if (!configAnalisis.esPartidaEnLinea && paso.evaluado) {
        configAnalisis.insigniasCalidadSolicitadas = true;
    }

    // Barra vertical compacta a la izquierda del tablero
    AnalizadorPartida::dibujarBarraEvaluacion(8.0f, 8.0f, 14.0f, 224.0f, 0.40f,
                                              paso.evaluado ? paso.evaluacionCentipeones : 0);
    dibujarMarco(8.0f, 8.0f, 14.0f, 224.0f, 1.0f, 0.45f, COLOR_BORDE_DORADO);

    // Tablero con insignias en Capa 4
    renderizadorTablero_.dibujar(paso.tableroResultante, gestorSprites, visualAnalisis, configAnalisis, lienzoVacio_);

    // Flecha vectorial de mejor jugada sobre el tablero (solo si ya fue evaluada y no es online)
    if (!configAnalisis.esPartidaEnLinea && paso.evaluado && paso.mejorJugadaSugerida.esValido()) {
        AnalizadorPartida::dibujarFlechaMejorJugada(paso.mejorJugadaSugerida, 0.84f);
    }

    // Controles tactiles texturizados 16-bit de reproduccion (|<, <, >, >| de ui_hud.t3x) + Salir
    constexpr IndiceSpriteUiHud ICONOS[4] = {
        IndiceSpriteUiHud::IconoInicioPartida,
        IndiceSpriteUiHud::IconoJugadaAnterior,
        IndiceSpriteUiHud::IconoJugadaSiguiente,
        IndiceSpriteUiHud::IconoFinPartida
    };
    for (int i = 0; i < 4; ++i) {
        const float by = 14.0f + i * 42.0f;
        InterfazPantallas::dibujarBotonTexturizado(
            276.0f, by, 40.0f, 36.0f, 0.35f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites
        );
        if (gestorSprites.tieneHojaUiHud()) {
            C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(ICONOS[i]), 288.0f, by + 10.0f, 0.50f);
        }
    }

    InterfazPantallas::dibujarBotonTexturizado(
        276.0f, 186.0f, 40.0f, 40.0f, 0.35f, IndiceSpriteUiHud::UiBotonActivo, gestorSprites
    );
    dibujarTextoSimple(buferTexto, 281.0f, 198.0f, 0.42f, COLOR_TEXTO_CLARO, "Salir", 0.55f);
}

// ============================================================================
// 3. ENTRENADOR, RACHA TACTICA (PUZZLES), DIARIO DE ERRORES E HISTORICAS
// ============================================================================

std::vector<RetoTactico> EscenasEntrenador::cargarRetosDesdeJson(const char* rutaArchivo) {
    std::vector<RetoTactico> lista;
    FILE* archivo = std::fopen(rutaArchivo, "rb");
    if (archivo == nullptr) return lista;

    std::fseek(archivo, 0, SEEK_END);
    const long tamano = std::ftell(archivo);
    std::fseek(archivo, 0, SEEK_SET);
    if (tamano <= 0 || tamano > 131072) {
        std::fclose(archivo);
        return lista;
    }

    std::string contenido(static_cast<std::size_t>(tamano), '\0');
    std::fread(&contenido[0], 1, static_cast<std::size_t>(tamano), archivo);
    std::fclose(archivo);

    std::size_t cursor = 0;
    while ((cursor = contenido.find('{', cursor)) != std::string::npos) {
        const std::size_t cierre = contenido.find('}', cursor);
        if (cierre == std::string::npos) break;
        const std::string bloque = contenido.substr(cursor, cierre - cursor + 1);
        RetoTactico reto;
        reto.idLeccion        = extraerEnteroJsonSimple(bloque, "id", 0);
        reto.modulo           = extraerEnteroJsonSimple(bloque, "modulo", 0);
        reto.titulo           = extraerCampoJsonSimple(bloque, "titulo");
        reto.objetivoCorto    = extraerCampoJsonSimple(bloque, "objetivo");
        if (reto.objetivoCorto.empty()) reto.objetivoCorto = extraerCampoJsonSimple(bloque, "objetivoCorto");
        if (reto.objetivoCorto.empty()) reto.objetivoCorto = extraerCampoJsonSimple(bloque, "descripcion");
        reto.notacionFen      = extraerCampoJsonSimple(bloque, "fen");
        reto.solucionUCI      = extraerCampoJsonSimple(bloque, "secuenciaUci");
        if (reto.solucionUCI.empty()) reto.solucionUCI = extraerCampoJsonSimple(bloque, "solucion");
        reto.pistaConceptual  = extraerCampoJsonSimple(bloque, "pista1");
        if (reto.pistaConceptual.empty()) reto.pistaConceptual = extraerCampoJsonSimple(bloque, "pistaConceptual");
        if (reto.pistaConceptual.empty()) reto.pistaConceptual = extraerCampoJsonSimple(bloque, "pista");
        reto.explicacionPaso  = extraerCampoJsonSimple(bloque, "explicacionPaso");
        reto.explicacionExito = extraerCampoJsonSimple(bloque, "explicacionFinal");
        if (reto.explicacionExito.empty()) reto.explicacionExito = extraerCampoJsonSimple(bloque, "explicacionExito");
        if (reto.explicacionExito.empty()) {
            reto.explicacionExito = "Correcto! Excelente vision tactica.";
        }
        if (!reto.notacionFen.empty() && !reto.solucionUCI.empty()) {
            lista.push_back(reto);
        }
        cursor = cierre + 1;
    }
    return lista;
}

std::string EscenasEntrenador::obtenerJugadaSecuencia(const std::string& secuencia, int paso) const {
    int actual = 0;
    std::size_t inicio = 0;
    while (inicio < secuencia.size()) {
        while (inicio < secuencia.size() && secuencia[inicio] == ' ') ++inicio;
        if (inicio >= secuencia.size()) break;
        std::size_t fin = secuencia.find(' ', inicio);
        if (fin == std::string::npos) fin = secuencia.size();
        if (actual == paso) {
            return secuencia.substr(inicio, fin - inicio);
        }
        ++actual;
        inicio = fin;
    }
    return "";
}

int EscenasEntrenador::contarPasosSecuencia(const std::string& secuencia) const {
    int total = 0;
    std::size_t inicio = 0;
    while (inicio < secuencia.size()) {
        while (inicio < secuencia.size() && secuencia[inicio] == ' ') ++inicio;
        if (inicio >= secuencia.size()) break;
        std::size_t fin = secuencia.find(' ', inicio);
        ++total;
        if (fin == std::string::npos) break;
        inicio = fin;
    }
    return total;
}

void EscenasEntrenador::iniciarAnimacionEntrenamiento(const Movimiento& mov,
                                                      bool esRespuestaRival,
                                                      bool esVerSolucion) {
    float ox = 0.0f, oy = 0.0f, dx = 0.0f, dy = 0.0f;
    RenderizadorTablero::calcularCoordenadasCasilla(mov.posicionOrigen, ox, oy);
    RenderizadorTablero::calcularCoordenadasCasilla(mov.posicionDestino, dx, dy);

    movimientoAnimadoPendiente_ = mov;
    animacionEsRespuestaRival_  = esRespuestaRival;
    animacionEsVerSolucion_     = esVerSolucion;

    AnimacionPieza& anim = estadoVisualEntrenamiento_.animacion;
    anim.activa                 = true;
    anim.elevarConSombra        = true;
    anim.duracionFotogramas     = 15; // ~250 ms suave a 60 FPS
    anim.pieza                  = tableroEntrenamiento_.obtenerPieza(mov.posicionOrigen);
    anim.casillaOcultaEnTablero = mov.posicionOrigen;
    anim.origenX                = ox;
    anim.origenY                = oy;
    anim.destinoX               = dx;
    anim.destinoY               = dy;
    anim.progresoAnimacion      = 0.0f;
}

void EscenasEntrenador::recalcularMapaAmenazas() {
    for (int fila = 0; fila < 8; ++fila) {
        for (int col = 0; col < 8; ++col) {
            const Pieza& pieza = tableroEntrenamiento_.obtenerPieza(fila, col);
            if (pieza.estaVacia()) {
                casillasAmenazadasCache_[fila][col] = false;
            } else {
                const Casilla cas{static_cast<int8_t>(fila), static_cast<int8_t>(col)};
                casillasAmenazadasCache_[fila][col] = ValidadorReglas::casillaEstaAtacada(
                    tableroEntrenamiento_, cas, obtenerColorContrario(pieza.color)
                );
            }
        }
    }
}

std::string EscenasEntrenador::obtenerExplicacionPaso(const std::string& pasosPipe, int paso) const {
    if (pasosPipe.empty() || paso < 0) return "";
    int actual = 0;
    std::size_t inicio = 0;
    while (inicio <= pasosPipe.size()) {
        std::size_t sep = pasosPipe.find('|', inicio);
        if (sep == std::string::npos) sep = pasosPipe.size();
        if (actual == paso) {
            return pasosPipe.substr(inicio, sep - inicio);
        }
        if (sep >= pasosPipe.size()) break;
        ++actual;
        inicio = sep + 1;
    }
    return "";
}

void EscenasEntrenador::actualizarIndicadorJaque() {
    const ColorPieza turno = tableroEntrenamiento_.obtenerTurnoActual();
    if (ValidadorReglas::reyEstaEnJaque(tableroEntrenamiento_, turno)) {
        estadoVisualEntrenamiento_.casillaReyEnJaque = tableroEntrenamiento_.encontrarRey(turno);
    } else {
        estadoVisualEntrenamiento_.casillaReyEnJaque = Casilla{-1, -1};
    }
}

void EscenasEntrenador::prepararMenuEntrenador() {
    modoEntrenamiento_        = ModoEntrenamiento::MenuEntrenador;
    indiceMenuEntrenador_     = 0;
    indiceModuloSeleccionado_ = 0;
    indiceTandaEnBloque_      = 0;
    entrenadorCelebrando_     = false;
    casillaPistaOrigen_       = Casilla{-1, -1};
    framesBannerLogro_        = 0;
    partidasHistoricas_       = AnalizadorPartida::cargarPartidasHistoricas();
    tableroEntrenamiento_.reiniciarPosicionInicial();
    recalcularMapaAmenazas();
    actualizarIndicadorJaque();
    mensajeEntrenador_        = "Academia Capablanca (8 bloques, 135 lecciones), puzzles e historicas.";
}

void EscenasEntrenador::cargarTandaAcademia(int indiceBloque,
                                            int indiceTandaEnBloque,
                                            const GestorDeProgreso& progreso) {
    if (indiceBloque < 0 || indiceBloque >= 8) return;
    const InfoBloqueAcademia& info = BLOQUES_ACADEMIA[indiceBloque];
    if (indiceTandaEnBloque < 0 || indiceTandaEnBloque >= info.cantidadTandas) return;

    char ruta[96];
    std::snprintf(ruta, sizeof(ruta), "romfs:/datos/academia/bloque_%02d_tanda_%02d.json",
                  indiceBloque, indiceTandaEnBloque + 1);

    retosActivos_             = cargarRetosDesdeJson(ruta);
    indiceModuloSeleccionado_ = indiceBloque;
    indiceTandaEnBloque_      = indiceTandaEnBloque;
    tandaGlobalActiva_        = info.tandaInicioGlobal + indiceTandaEnBloque;
    modoEntrenamiento_        = ModoEntrenamiento::LeccionesGuiadas;

    // Abrir en la primera leccion pendiente de esta tanda
    indiceRetoActual_ = 0;
    for (std::size_t i = 0; i < retosActivos_.size(); ++i) {
        if (!progreso.estaLeccionTandaCompletada(tandaGlobalActiva_, static_cast<int>(i))) {
            indiceRetoActual_ = i;
            break;
        }
    }
    cargarRetoActual();
}

void EscenasEntrenador::prepararRachaTactica() {
    modoEntrenamiento_    = ModoEntrenamiento::RachaTacticaPuzzles;
    retosActivos_         = cargarRetosDesdeJson(Constantes::RUTA_ROMFS_PUZZLES);
    indiceRetoActual_     = 0;
    rachaAciertos_        = 0;
    vidasRestantes_       = 3;
    segundosRacha_        = 180;
    contadorFramesRacha_  = 0;
    entrenadorCelebrando_ = false;
    cargarRetoActual();
}

void EscenasEntrenador::cargarRetoExterno(const std::string& titulo,
                                          const std::string& notacionFen,
                                          const std::string& solucionUCI) {
    modoEntrenamiento_    = ModoEntrenamiento::LeccionesGuiadas;
    retosActivos_.clear();
    retosActivos_.push_back(RetoTactico{
        0, 0,
        titulo,
        "Reto recibido por StreetPass o Codigo QR!",
        notacionFen,
        solucionUCI.empty() ? "e2e4" : solucionUCI,
        "Observa las piezas amenazadas y busca el golpe decisivo.",
        "",
        "Reto completado! Excelente calculo."
    });
    indiceRetoActual_     = 0;
    entrenadorCelebrando_ = false;
    cargarRetoActual();
}

void EscenasEntrenador::cargarRetoActual() {
    estadoVisualEntrenamiento_ = EstadoVisualTablero{};
    estadoVisualEntrenamiento_.casillaCursor = Casilla{4, 4};
    framesDesdeInicioReto_     = 0;
    pasoSecuenciaActual_       = 0;
    fallosEnRetoActual_        = 0;
    usoVerSolucion_            = false;
    retoResueltoActual_        = false;
    entrenadorCelebrando_      = false;
    casillaPistaOrigen_        = Casilla{-1, -1};
    animacionEsRespuestaRival_ = false;
    animacionEsVerSolucion_    = false;
    pausaAntesRespuestaRival_  = 0;
    pausaAutoAvanceRacha_      = 0;

    if (retosActivos_.empty() || indiceRetoActual_ >= retosActivos_.size()) {
        tableroEntrenamiento_.reiniciarPosicionInicial();
        recalcularMapaAmenazas();
        mensajeEntrenador_ = "Sin retos cargados.";
        return;
    }

    const RetoTactico& reto = retosActivos_[indiceRetoActual_];
    tableroEntrenamiento_.cargarDesdeFEN(reto.notacionFen);
    recalcularMapaAmenazas();
    actualizarIndicadorJaque();
    mensajeEntrenador_ = !reto.objetivoCorto.empty() ? reto.objetivoCorto : ("Encuentra la mejor jugada: " + reto.titulo);
}

void EscenasEntrenador::avanzarSiguienteReto() {
    if (retosActivos_.empty()) return;
    indiceRetoActual_ = (indiceRetoActual_ + 1) % retosActivos_.size();
    cargarRetoActual();
}

AccionEscenaEntrenador EscenasEntrenador::actualizarEntrenador(const EstadoEntrada& entrada,
                                                               PartidaHistorica& historicaElegidaSalida,
                                                               GestorDeProgreso& progreso) {
    // 1. Submenu principal del Entrenador
    if (modoEntrenamiento_ == ModoEntrenamiento::MenuEntrenador) {
        if (entrada.botonCancelar) return AccionEscenaEntrenador::VolverAlMenu;
        if (entrada.desplazamientoCursorY != 0) {
            indiceMenuEntrenador_ = (indiceMenuEntrenador_ + entrada.desplazamientoCursorY + 5) % 5;
            return AccionEscenaEntrenador::SonidoClic;
        }
        bool activar = entrada.botonConfirmar;
        if (entrada.toqueNuevo) {
            for (int i = 0; i < 5; ++i) {
                const float by = 36.0f + i * 38.0f;
                if (enRect(entrada.posicionToqueX, entrada.posicionToqueY, 28.0f, by, 264.0f, 32.0f)) {
                    indiceMenuEntrenador_ = i;
                    activar = true;
                    break;
                }
            }
        }
        if (activar) {
            if (indiceMenuEntrenador_ == 0) {
                modoEntrenamiento_ = ModoEntrenamiento::SelectorModulos;
                mensajeEntrenador_ = BLOQUES_ACADEMIA[indiceModuloSeleccionado_].subtitulo;
                return AccionEscenaEntrenador::SonidoClic;
            }
            if (indiceMenuEntrenador_ == 1) {
                prepararRachaTactica();
                return AccionEscenaEntrenador::SonidoClic;
            }
            if (indiceMenuEntrenador_ == 2) {
                modoEntrenamiento_ = ModoEntrenamiento::DiarioDeErrores;
                retosActivos_.clear();
                auto errores = PersistenciaPartida::cargarDiarioErrores();
                for (const auto& e : errores) {
                    retosActivos_.push_back(RetoTactico{
                        0, 0,
                        e.titulo,
                        "Evitaste " + e.jugadaErroneaUCI + "? Encuentra la mejor!",
                        e.notacionFen, e.mejorJugadaUCI,
                        "Analiza tus piezas amenazadas en el Espejo 3D.",
                        "",
                        "Bien corregido! Asi se evita repetir el error."
                    });
                }
                indiceRetoActual_ = 0;
                cargarRetoActual();
                if (retosActivos_.empty()) {
                    mensajeEntrenador_ = "Aun no hay errores (?\?) en errores.json. Analiza una partida!";
                }
                return AccionEscenaEntrenador::SonidoClic;
            }
            if (indiceMenuEntrenador_ == 3) {
                modoEntrenamiento_ = ModoEntrenamiento::SelectorHistoricas;
                indiceHistorica_   = 0;
                return AccionEscenaEntrenador::SonidoClic;
            }
            return AccionEscenaEntrenador::VolverAlMenu;
        }
        return AccionEscenaEntrenador::Ninguna;
    }

    // 1b. Selector de 8 Bloques de la Academia (cuadricula 2x4)
    if (modoEntrenamiento_ == ModoEntrenamiento::SelectorModulos) {
        if (entrada.botonCancelar) {
            modoEntrenamiento_ = ModoEntrenamiento::MenuEntrenador;
            mensajeEntrenador_ = "Academia Capablanca (8 bloques, 135 lecciones), puzzles e historicas.";
            return AccionEscenaEntrenador::SonidoClic;
        }
        if (entrada.desplazamientoCursorX != 0) {
            indiceModuloSeleccionado_ = (indiceModuloSeleccionado_ + entrada.desplazamientoCursorX + 8) % 8;
            mensajeEntrenador_ = BLOQUES_ACADEMIA[indiceModuloSeleccionado_].subtitulo;
            return AccionEscenaEntrenador::SonidoClic;
        }
        if (entrada.desplazamientoCursorY != 0) {
            indiceModuloSeleccionado_ = (indiceModuloSeleccionado_ + entrada.desplazamientoCursorY * 2 + 8) % 8;
            mensajeEntrenador_ = BLOQUES_ACADEMIA[indiceModuloSeleccionado_].subtitulo;
            return AccionEscenaEntrenador::SonidoClic;
        }
        bool abrirBloque = entrada.botonConfirmar;
        if (entrada.toqueNuevo) {
            const uint16_t px = entrada.posicionToqueX;
            const uint16_t py = entrada.posicionToqueY;
            for (int i = 0; i < 8; ++i) {
                const float bx = 14.0f + (i % 2) * 148.0f;
                const float by = 30.0f + (i / 2) * 42.0f;
                if (enRect(px, py, bx, by, 144.0f, 37.0f)) {
                    indiceModuloSeleccionado_ = i;
                    mensajeEntrenador_ = BLOQUES_ACADEMIA[i].subtitulo;
                    abrirBloque = true;
                    break;
                }
            }
            if (enRect(px, py, 14.0f, 204.0f, 112.0f, 24.0f)) {
                modoEntrenamiento_ = ModoEntrenamiento::MenuEntrenador;
                return AccionEscenaEntrenador::SonidoClic;
            }
        }
        if (abrirBloque) {
            indiceTandaEnBloque_ = 0;
            modoEntrenamiento_   = ModoEntrenamiento::SelectorTandas;
            return AccionEscenaEntrenador::SonidoClic;
        }
        return AccionEscenaEntrenador::Ninguna;
    }

    // 1c. Selector de Tandas dentro del Bloque seleccionado
    if (modoEntrenamiento_ == ModoEntrenamiento::SelectorTandas) {
        const InfoBloqueAcademia& info = BLOQUES_ACADEMIA[indiceModuloSeleccionado_];
        if (entrada.botonCancelar) {
            modoEntrenamiento_ = ModoEntrenamiento::SelectorModulos;
            return AccionEscenaEntrenador::SonidoClic;
        }
        if (entrada.desplazamientoCursorY != 0) {
            indiceTandaEnBloque_ = (indiceTandaEnBloque_ + entrada.desplazamientoCursorY + info.cantidadTandas) % info.cantidadTandas;
            return AccionEscenaEntrenador::SonidoClic;
        }
        bool abrirTanda = entrada.botonConfirmar;
        if (entrada.toqueNuevo) {
            const uint16_t px = entrada.posicionToqueX;
            const uint16_t py = entrada.posicionToqueY;
            for (int t = 0; t < info.cantidadTandas; ++t) {
                const float by = 38.0f + t * 40.0f;
                if (enRect(px, py, 20.0f, by, 280.0f, 34.0f)) {
                    indiceTandaEnBloque_ = t;
                    abrirTanda = true;
                    break;
                }
            }
            if (enRect(px, py, 20.0f, 204.0f, 112.0f, 24.0f)) {
                modoEntrenamiento_ = ModoEntrenamiento::SelectorModulos;
                return AccionEscenaEntrenador::SonidoClic;
            }
        }
        if (abrirTanda) {
            const int tGlobal = info.tandaInicioGlobal + indiceTandaEnBloque_;
            if (progreso.estaTandaDesbloqueada(tGlobal, info.tandaInicioGlobal)) {
                cargarTandaAcademia(indiceModuloSeleccionado_, indiceTandaEnBloque_, progreso);
                return AccionEscenaEntrenador::SonidoClic;
            } else {
                mensajeEntrenador_ = "Completa la tanda anterior para desbloquear esta tanda.";
                return AccionEscenaEntrenador::SonidoError;
            }
        }
        return AccionEscenaEntrenador::Ninguna;
    }

    // 2. Selector de Partidas Historicas
    if (modoEntrenamiento_ == ModoEntrenamiento::SelectorHistoricas) {
        if (entrada.botonCancelar) {
            modoEntrenamiento_ = ModoEntrenamiento::MenuEntrenador;
            return AccionEscenaEntrenador::SonidoClic;
        }
        const int total = static_cast<int>(partidasHistoricas_.size());
        if (total > 0 && entrada.desplazamientoCursorY != 0) {
            indiceHistorica_ = (indiceHistorica_ + entrada.desplazamientoCursorY + total) % total;
            return AccionEscenaEntrenador::SonidoClic;
        }
        bool abrir = entrada.botonConfirmar;
        if (entrada.toqueNuevo) {
            for (int i = 0; i < total && i < 5; ++i) {
                const float by = 34.0f + i * 36.0f;
                if (enRect(entrada.posicionToqueX, entrada.posicionToqueY, 22.0f, by, 276.0f, 30.0f)) {
                    indiceHistorica_ = i;
                    abrir = true;
                    break;
                }
            }
            if (enRect(entrada.posicionToqueX, entrada.posicionToqueY, 22.0f, 212.0f, 100.0f, 22.0f)) {
                modoEntrenamiento_ = ModoEntrenamiento::MenuEntrenador;
                return AccionEscenaEntrenador::SonidoClic;
            }
        }
        if (abrir && total > 0) {
            historicaElegidaSalida = partidasHistoricas_[static_cast<std::size_t>(indiceHistorica_)];
            return AccionEscenaEntrenador::AbrirAnalisisHistorica;
        }
        return AccionEscenaEntrenador::Ninguna;
    }

    // 3. Modos con tablero activo (Lecciones, Racha Tactica, Diario de Errores)
    ++framesDesdeInicioReto_;
    if (framesBannerLogro_ > 0) --framesBannerLogro_;

    // Temporizador contrarreloj en Racha Tactica
    if (modoEntrenamiento_ == ModoEntrenamiento::RachaTacticaPuzzles && vidasRestantes_ > 0 && segundosRacha_ > 0) {
        ++contadorFramesRacha_;
        if (contadorFramesRacha_ >= 60) {
            contadorFramesRacha_ = 0;
            --segundosRacha_;
        }
    }

    // Auto-avance breve en Racha Tactica tras celebrar un acierto
    if (pausaAutoAvanceRacha_ > 0) {
        --pausaAutoAvanceRacha_;
        if (pausaAutoAvanceRacha_ == 0) {
            avanzarSiguienteReto();
        }
        return AccionEscenaEntrenador::Ninguna;
    }

    // Avanzar animacion suave de Ver Solucion o respuesta automatica del rival
    if (estadoVisualEntrenamiento_.animacion.activa) {
        AnimacionPieza& anim = estadoVisualEntrenamiento_.animacion;
        const float paso = 1.0f / static_cast<float>(anim.duracionFotogramas > 0 ? anim.duracionFotogramas : 15);
        anim.progresoAnimacion += paso;
        if (anim.progresoAnimacion >= 1.0f) {
            anim.activa = false;
            anim.progresoAnimacion = 1.0f;

            Movimiento validado;
            if (ValidadorReglas::esMovimientoLegal(tableroEntrenamiento_,
                                                   movimientoAnimadoPendiente_.posicionOrigen,
                                                   movimientoAnimadoPendiente_.posicionDestino,
                                                   validado)) {
                if (movimientoAnimadoPendiente_.coronacion != TipoPieza::Ninguna) {
                    validado.coronacion = movimientoAnimadoPendiente_.coronacion;
                }
                tableroEntrenamiento_.aplicarMovimiento(validado);
                estadoVisualEntrenamiento_.ultimoMovimiento = validado;
                recalcularMapaAmenazas();
                actualizarIndicadorJaque();
            }

            const RetoTactico& reto = retosActivos_[indiceRetoActual_];
            const int totalPasos = contarPasosSecuencia(reto.solucionUCI);

            if (animacionEsVerSolucion_) {
                const std::string expPaso = obtenerExplicacionPaso(reto.explicacionPaso, pasoSecuenciaActual_);
                if (!expPaso.empty()) mensajeEntrenador_ = expPaso;
                ++pasoSecuenciaActual_;
                if (pasoSecuenciaActual_ < totalPasos) {
                    pausaAntesRespuestaRival_ = 16;
                } else {
                    retoResueltoActual_   = true;
                    entrenadorCelebrando_ = false;
                    casillaPistaOrigen_   = Casilla{-1, -1};
                    mensajeEntrenador_    = reto.explicacionExito;
                    animacionEsVerSolucion_ = false;
                }
                return AccionEscenaEntrenador::SonidoClic;
            }

            if (animacionEsRespuestaRival_) {
                const std::string expRival = obtenerExplicacionPaso(reto.explicacionPaso, pasoSecuenciaActual_);
                animacionEsRespuestaRival_ = false;
                ++pasoSecuenciaActual_;
                mensajeEntrenador_ = !expRival.empty()
                                         ? (expRival + " Tu turno!")
                                         : "Tu turno! Continua la secuencia.";
                return AccionEscenaEntrenador::SonidoClic;
            }
        }
        return AccionEscenaEntrenador::Ninguna;
    }

    // Pausa natural antes de disparar respuesta del rival (o siguiente paso de Ver Solucion)
    if (pausaAntesRespuestaRival_ > 0) {
        --pausaAntesRespuestaRival_;
        if (pausaAntesRespuestaRival_ == 0 && !retosActivos_.empty()) {
            const RetoTactico& reto = retosActivos_[indiceRetoActual_];
            const std::string uciSig = obtenerJugadaSecuencia(reto.solucionUCI, pasoSecuenciaActual_);
            const Movimiento movSig = Movimiento::desdeFormatoUCI(uciSig);
            if (movSig.esValido()) {
                iniciarAnimacionEntrenamiento(movSig, !animacionEsVerSolucion_, animacionEsVerSolucion_);
            }
        }
        return AccionEscenaEntrenador::Ninguna;
    }

    // Actualizar visibilidad del Modo Ajedrez a Ciegas
    if (modoCiegas_ == ModoAjedrezACiegas::CiegasTotal) {
        estadoVisualEntrenamiento_.ocultarPiezasAjedrezACiegas = true;
    } else if (modoCiegas_ == ModoAjedrezACiegas::DesvanecerTresSegundos) {
        estadoVisualEntrenamiento_.ocultarPiezasAjedrezACiegas = (framesDesdeInicioReto_ > 180);
    } else {
        estadoVisualEntrenamiento_.ocultarPiezasAjedrezACiegas = false;
    }

    if (entrada.botonSalir) {
        modoEntrenamiento_ = (modoEntrenamiento_ == ModoEntrenamiento::LeccionesGuiadas)
                                 ? ModoEntrenamiento::SelectorTandas
                                 : ModoEntrenamiento::MenuEntrenador;
        return AccionEscenaEntrenador::SonidoClic;
    }

    // Boton X alterna el Modo Ajedrez a Ciegas (Normal -> 3 seg -> Ciegas)
    if (entrada.botonAlternarInsignias) {
        modoCiegas_ = static_cast<ModoAjedrezACiegas>((static_cast<int>(modoCiegas_) + 1) % 3);
        framesDesdeInicioReto_ = 0;
        mensajeEntrenador_ = std::string("Modo Ciegas: ") + etiquetaModoCiegas(modoCiegas_);
        return AccionEscenaEntrenador::SonidoClic;
    }

    // Boton Y ("Ver Solucion"): anima suavemente la jugada correcta (siempre verificada legal)
    auto lanzarVerSolucion = [&]() -> AccionEscenaEntrenador {
        if (retosActivos_.empty() || retoResueltoActual_) return AccionEscenaEntrenador::Ninguna;
        const RetoTactico& reto = retosActivos_[indiceRetoActual_];
        const std::string uci = obtenerJugadaSecuencia(reto.solucionUCI, pasoSecuenciaActual_);
        const Movimiento mov = Movimiento::desdeFormatoUCI(uci);
        Movimiento legalVerif;
        if (!mov.esValido() || !ValidadorReglas::esMovimientoLegal(tableroEntrenamiento_, mov.posicionOrigen, mov.posicionDestino, legalVerif)) {
            return AccionEscenaEntrenador::Ninguna;
        }
        usoVerSolucion_ = true;
        estadoVisualEntrenamiento_.casillaSeleccionada = Casilla{-1, -1};
        estadoVisualEntrenamiento_.movimientosLegalesSeleccionados.limpiar();
        casillaPistaOrigen_ = mov.posicionOrigen;
        mensajeEntrenador_  = "Observa la solucion: " + uci;
        iniciarAnimacionEntrenamiento(mov, false, true);
        return AccionEscenaEntrenador::SonidoClic;
    };

    if (entrada.botonGuardarPartidaSD) {
        return lanzarVerSolucion();
    }

    // Barra lateral derecha tactil (x=278..316): Sol.Y, Rein., Cieg., Sig., Menu
    if (entrada.toqueNuevo) {
        const uint16_t px = entrada.posicionToqueX;
        const uint16_t py = entrada.posicionToqueY;
        if (enRect(px, py, 278.0f, 8.0f, 38.0f, 38.0f)) {
            return lanzarVerSolucion();
        }
        if (enRect(px, py, 278.0f, 52.0f, 38.0f, 38.0f)) {
            cargarRetoActual();
            return AccionEscenaEntrenador::SonidoClic;
        }
        if (enRect(px, py, 278.0f, 96.0f, 38.0f, 38.0f)) {
            modoCiegas_ = static_cast<ModoAjedrezACiegas>((static_cast<int>(modoCiegas_) + 1) % 3);
            framesDesdeInicioReto_ = 0;
            return AccionEscenaEntrenador::SonidoClic;
        }
        if (enRect(px, py, 278.0f, 140.0f, 38.0f, 38.0f)) {
            avanzarSiguienteReto();
            return AccionEscenaEntrenador::SonidoClic;
        }
        if (enRect(px, py, 278.0f, 184.0f, 38.0f, 38.0f)) {
            modoEntrenamiento_ = (modoEntrenamiento_ == ModoEntrenamiento::LeccionesGuiadas)
                                     ? ModoEntrenamiento::SelectorTandas
                                     : ModoEntrenamiento::MenuEntrenador;
            return AccionEscenaEntrenador::SonidoClic;
        }
    }

    if (retosActivos_.empty() || (modoEntrenamiento_ == ModoEntrenamiento::RachaTacticaPuzzles && (vidasRestantes_ <= 0 || segundosRacha_ <= 0))) {
        return AccionEscenaEntrenador::Ninguna;
    }

    // Si la leccion ya se resolvio, pulsar A avanza comodamente a la siguiente
    if (retoResueltoActual_) {
        if (entrada.botonConfirmar) {
            avanzarSiguienteReto();
            return AccionEscenaEntrenador::SonidoClic;
        }
        return AccionEscenaEntrenador::Ninguna;
    }

    // Seleccion y jugada en el tablero de entrenamiento
    Casilla objetivo{-1, -1};
    if (entrada.toqueNuevoEnTablero) {
        objetivo = entrada.casillaTocada;
        estadoVisualEntrenamiento_.casillaCursor = objetivo;
    } else if (entrada.desplazamientoCursorX != 0 || entrada.desplazamientoCursorY != 0) {
        int col = estadoVisualEntrenamiento_.casillaCursor.columna + entrada.desplazamientoCursorX;
        int fil = estadoVisualEntrenamiento_.casillaCursor.fila + entrada.desplazamientoCursorY;
        if (col < 0) col = 0;
        if (col > 7) col = 7;
        if (fil < 0) fil = 0;
        if (fil > 7) fil = 7;
        estadoVisualEntrenamiento_.casillaCursor = Casilla{static_cast<int8_t>(fil), static_cast<int8_t>(col)};
    } else if (entrada.botonConfirmar) {
        objetivo = estadoVisualEntrenamiento_.casillaCursor;
    } else if (entrada.botonCancelar) {
        estadoVisualEntrenamiento_.casillaSeleccionada = Casilla{-1, -1};
        estadoVisualEntrenamiento_.movimientosLegalesSeleccionados.limpiar();
    }

    if (objetivo.esValida()) {
        const ColorPieza turno   = tableroEntrenamiento_.obtenerTurnoActual();
        const bool reyEnJaqueNow = ValidadorReglas::reyEstaEnJaque(tableroEntrenamiento_, turno);
        actualizarIndicadorJaque();

        if (estadoVisualEntrenamiento_.casillaSeleccionada.esValida()) {
            const Pieza& piezaDestino = tableroEntrenamiento_.obtenerPieza(objetivo);
            const bool tocoOtraPropia = !piezaDestino.estaVacia() && piezaDestino.color == turno;

            if (!tocoOtraPropia) {
                // VALIDACION ESTRICTA: toda jugada pasa por generarTodosLosMovimientosLegales()
                ListaMovimientos todosLegales;
                ValidadorReglas::generarTodosLosMovimientosLegales(tableroEntrenamiento_, todosLegales);

                const RetoTactico& reto = retosActivos_[indiceRetoActual_];
                const std::string esperada = obtenerJugadaSecuencia(reto.solucionUCI, pasoSecuenciaActual_);
                const Movimiento movEsperado = Movimiento::desdeFormatoUCI(esperada);

                bool esLegal = false;
                Movimiento validado;
                for (std::size_t i = 0; i < todosLegales.cantidad; ++i) {
                    const Movimiento& cand = todosLegales.elementos[i];
                    if (cand.posicionOrigen == estadoVisualEntrenamiento_.casillaSeleccionada &&
                        cand.posicionDestino == objetivo) {
                        // Si hay coronacion y la solucion pide una pieza concreta, elegir esa opcion legal
                        if (!esLegal || (movEsperado.coronacion != TipoPieza::Ninguna &&
                                         cand.coronacion == movEsperado.coronacion)) {
                            validado = cand;
                            esLegal  = true;
                        }
                    }
                }

                if (!esLegal) {
                    estadoVisualEntrenamiento_.casillaSeleccionada = Casilla{-1, -1};
                    estadoVisualEntrenamiento_.movimientosLegalesSeleccionados.limpiar();
                    if (reyEnJaqueNow) {
                        estadoVisualEntrenamiento_.casillaReyEnJaque = tableroEntrenamiento_.encontrarRey(turno);
                        mensajeEntrenador_ = "Estas en jaque! Debes mover el rey, bloquear el ataque o capturar la pieza atacante.";
                    } else {
                        mensajeEntrenador_ = "Movimiento ilegal (revisa clavadas, trayectorias o reglas del ajedrez).";
                    }
                    return AccionEscenaEntrenador::SonidoError;
                }

                const std::string jugadaUsuario = validado.aFormatoUCI();
                const bool acierto = (esperada.size() >= 5)
                                         ? (jugadaUsuario == esperada)
                                         : (jugadaUsuario.size() >= 4 && esperada.size() >= 4 &&
                                            jugadaUsuario.substr(0, 4) == esperada.substr(0, 4));
                if (acierto) {
                    tableroEntrenamiento_.aplicarMovimiento(validado);
                    estadoVisualEntrenamiento_.ultimoMovimiento    = validado;
                    estadoVisualEntrenamiento_.casillaSeleccionada = Casilla{-1, -1};
                    estadoVisualEntrenamiento_.movimientosLegalesSeleccionados.limpiar();
                    casillaPistaOrigen_ = Casilla{-1, -1};
                    recalcularMapaAmenazas();
                    actualizarIndicadorJaque();

                    const int totalPasos = contarPasosSecuencia(reto.solucionUCI);
                    if (pasoSecuenciaActual_ + 1 < totalPasos) {
                        // Secuencia multi-jugada: mostrar explicacion del paso y preparar respuesta del libro
                        const std::string expPaso = obtenerExplicacionPaso(reto.explicacionPaso, pasoSecuenciaActual_);
                        ++pasoSecuenciaActual_;
                        pausaAntesRespuestaRival_ = 18;
                        mensajeEntrenador_ = !expPaso.empty() ? expPaso : "Bien! El rival responde...";
                        return AccionEscenaEntrenador::SonidoClic;
                    }

                    // Leccion o reto completado con exito
                    ++rachaAciertos_;
                    retoResueltoActual_   = true;
                    entrenadorCelebrando_ = true;
                    mensajeEntrenador_    = reto.explicacionExito;

                    if (modoEntrenamiento_ == ModoEntrenamiento::LeccionesGuiadas && reto.idLeccion > 0) {
                        const InfoBloqueAcademia& infoB = BLOQUES_ACADEMIA[indiceModuloSeleccionado_];
                        bool tandaCompletada = false;
                        bool logroDesbloqueado = false;
                        progreso.registrarLeccionAcademia(
                            indiceModuloSeleccionado_,
                            tandaGlobalActiva_,
                            static_cast<int>(indiceRetoActual_),
                            static_cast<int>(retosActivos_.size()),
                            infoB.tandaInicioGlobal,
                            infoB.cantidadTandas,
                            tandaCompletada,
                            logroDesbloqueado
                        );
                        if (logroDesbloqueado) {
                            bannerLogroTexto_ = std::string("LOGRO DESBLOQUEADO: ") +
                                                GestorDeProgreso::obtenerNombreLogroBloque(indiceModuloSeleccionado_) + "!";
                            framesBannerLogro_ = 240;
                        } else if (tandaCompletada) {
                            bannerLogroTexto_  = "Tanda completada! Siguiente tanda desbloqueada.";
                            framesBannerLogro_ = 180;
                        }
                    } else {
                        progreso.registrarRetoResuelto();
                        if (modoEntrenamiento_ == ModoEntrenamiento::RachaTacticaPuzzles) {
                            pausaAutoAvanceRacha_ = 36;
                        }
                    }
                    return AccionEscenaEntrenador::SonidoAcierto;
                } else {
                    ++fallosEnRetoActual_;
                    entrenadorCelebrando_ = false;
                    if (modoEntrenamiento_ == ModoEntrenamiento::RachaTacticaPuzzles && vidasRestantes_ > 0) {
                        --vidasRestantes_;
                    }
                    if (fallosEnRetoActual_ >= 2) {
                        Movimiento verifPista;
                        if (ValidadorReglas::esMovimientoLegal(tableroEntrenamiento_,
                                                               movEsperado.posicionOrigen,
                                                               movEsperado.posicionDestino,
                                                               verifPista)) {
                            casillaPistaOrigen_ = verifPista.posicionOrigen;
                        }
                    }
                    mensajeEntrenador_ = !reto.pistaConceptual.empty()
                                             ? reto.pistaConceptual
                                             : "No es la mejor jugada. Revisa el Espejo 3D.";
                    estadoVisualEntrenamiento_.casillaSeleccionada = Casilla{-1, -1};
                    estadoVisualEntrenamiento_.movimientosLegalesSeleccionados.limpiar();
                    return AccionEscenaEntrenador::SonidoError;
                }
            }
        }

        const Pieza& pieza = tableroEntrenamiento_.obtenerPieza(objetivo);
        if (!pieza.estaVacia() && pieza.color == turno) {
            ListaMovimientos legalesPieza;
            ValidadorReglas::generarMovimientosLegalesDesde(tableroEntrenamiento_, objetivo, legalesPieza);
            if (legalesPieza.cantidad == 0 && reyEnJaqueNow) {
                estadoVisualEntrenamiento_.casillaReyEnJaque = tableroEntrenamiento_.encontrarRey(turno);
                estadoVisualEntrenamiento_.casillaSeleccionada = Casilla{-1, -1};
                estadoVisualEntrenamiento_.movimientosLegalesSeleccionados.limpiar();
                mensajeEntrenador_ = "Estas en jaque! Debes mover el rey, bloquear el ataque o capturar la pieza atacante.";
                return AccionEscenaEntrenador::SonidoError;
            }
            estadoVisualEntrenamiento_.casillaSeleccionada = objetivo;
            estadoVisualEntrenamiento_.movimientosLegalesSeleccionados = legalesPieza;
            return AccionEscenaEntrenador::SonidoClic;
        }
    }

    return AccionEscenaEntrenador::Ninguna;
}

void EscenasEntrenador::dibujarEntrenadorSuperior(C2D_TextBuf buferTexto,
                                                  const GestorDeSprites& gestorSprites,
                                                  float desplazamientoEstereoPx,
                                                  const GestorDeProgreso& progreso) {
    C2D_DrawRectSolid(0.0f, 0.0f, 0.05f, 400.0f, 240.0f, COLOR_FONDO);

    // Panel del Maestro a la izquierda
    InterfazPantallas::dibujarPanelNineSlice(8.0f, 10.0f, 214.0f, 220.0f, 0.25f, gestorSprites);
    if (gestorSprites.tieneHojaPersonajes()) {
        const IndiceSpritePersonaje retrato = entrenadorCelebrando_
                                                  ? IndiceSpritePersonaje::EntrenadorCelebrando
                                                  : IndiceSpritePersonaje::EntrenadorNeutral;
        C2D_DrawImageAt(gestorSprites.obtenerImagenPersonaje(retrato), 22.0f, 24.0f, 0.55f);
    }

    // Cabecera legible con fondo oscuro interior junto al retrato
    C2D_DrawRectSolid(76.0f, 22.0f, 0.40f, 134.0f, 52.0f, COLOR_CAJA_DIALOGO);
    dibujarTextoSimple(buferTexto, 82.0f, 26.0f, 0.50f, COLOR_TEXTO_DORADO, "Maestro", 0.70f);
    if (retoResueltoActual_) {
        const bool sinPistas = (fallosEnRetoActual_ == 0 && !usoVerSolucion_);
        dibujarTextoSimple(buferTexto, 82.0f, 48.0f, 0.40f, COLOR_TEXTO_EXITO,
                           sinPistas ? "Perfecto! Sin pistas" : "Leccion vista!", 0.70f);
    } else if (fallosEnRetoActual_ >= 2) {
        dibujarTextoSimple(buferTexto, 82.0f, 48.0f, 0.40f, COLOR_TEXTO_DORADO, "Pista en tablero+3D", 0.70f);
    } else {
        dibujarTextoSimple(buferTexto, 82.0f, 48.0f, 0.40f, COLOR_TEXTO_CLARO, "Analiza la posicion", 0.70f);
    }

    // Titulo de la leccion / progreso del modulo en franja oscura
    C2D_DrawRectSolid(18.0f, 78.0f, 0.42f, 192.0f, 20.0f, COLOR_CAJA_DIALOGO);
    if (modoEntrenamiento_ == ModoEntrenamiento::RachaTacticaPuzzles) {
        char stats[64];
        std::snprintf(stats, sizeof(stats), "Racha:%d Vidas:%d %02d:%02d",
                      rachaAciertos_, vidasRestantes_, segundosRacha_ / 60, segundosRacha_ % 60);
        dibujarTextoSimple(buferTexto, 24.0f, 80.0f, 0.40f, COLOR_TEXTO_DORADO, stats, 0.70f);
    } else if (modoEntrenamiento_ == ModoEntrenamiento::SelectorModulos ||
               modoEntrenamiento_ == ModoEntrenamiento::SelectorTandas) {
        const InfoBloqueAcademia& blk = BLOQUES_ACADEMIA[indiceModuloSeleccionado_];
        const int comp = progreso.contarLeccionesBloqueCompletadas(blk.tandaInicioGlobal, blk.cantidadTandas, blk.tamanoTanda);
        const int tot  = blk.cantidadTandas * blk.tamanoTanda;
        char lineaMod[48];
        std::snprintf(lineaMod, sizeof(lineaMod), "%.18s %d/%d", blk.nombreCorto, comp, tot);
        dibujarTextoSimple(buferTexto, 22.0f, 80.0f, 0.39f, COLOR_TEXTO_DORADO, lineaMod, 0.70f);
    } else if (estaEnTableroEntrenamiento() && !retosActivos_.empty()) {
        char tit[44];
        std::snprintf(tit, sizeof(tit), "%u/%u %.22s",
                      static_cast<unsigned>(indiceRetoActual_ + 1),
                      static_cast<unsigned>(retosActivos_.size()),
                      retosActivos_[indiceRetoActual_].titulo.c_str());
        dibujarTextoSimple(buferTexto, 22.0f, 80.0f, 0.39f, COLOR_TEXTO_DORADO, tit, 0.70f);
    } else {
        const int totalComp = contarTotalLeccionesAcademiaCompletadas(progreso);
        char progTxt[44];
        std::snprintf(progTxt, sizeof(progTxt), "Academia: %d/%d | %d/8*",
                      totalComp, TOTAL_LECCIONES_ACADEMIA, progreso.contarLogrosBloque());
        dibujarTextoSimple(buferTexto, 22.0f, 80.0f, 0.39f, COLOR_TEXTO_DORADO, progTxt, 0.70f);
    }

    // Banner dorado flotante de Tanda completada o Logro Real desbloqueado
    if (framesBannerLogro_ > 0 && !bannerLogroTexto_.empty()) {
        C2D_DrawRectSolid(10.0f, 206.0f, 0.90f, 380.0f, 26.0f, C2D_Color32(42, 32, 12, 245));
        dibujarMarco(10.0f, 206.0f, 380.0f, 26.0f, 2.0f, 0.92f, COLOR_BORDE_DORADO);
        dibujarTextoSimple(buferTexto, 20.0f, 211.0f, 0.42f, COLOR_TEXTO_DORADO, bannerLogroTexto_.c_str(), 0.95f);
    }

    // Caja biselada 16-bit de dialogo con word-wrap real por pixeles y letra comoda
    InterfazPantallas::dibujarTarjetaInfo(14.0f, 100.0f, 200.0f, 90.0f, 0.45f, gestorSprites);
    InterfazPantallas::dibujarTextoEnvuelto(
        buferTexto, 24.0f, 108.0f, 180.0f, 0.48f, COLOR_TEXTO_CLARO, mensajeEntrenador_.c_str(), 4, 18.0f, 0.70f
    );

    // Pie de controles legible en franja oscura
    C2D_DrawRectSolid(18.0f, 192.0f, 0.42f, 192.0f, 24.0f, COLOR_CAJA_DIALOGO);
    if (retoResueltoActual_) {
        dibujarTextoSimple(buferTexto, 24.0f, 196.0f, 0.40f, COLOR_TEXTO_EXITO, "A / Sig.: Siguiente leccion", 0.70f);
    } else {
        char lineaPie[48];
        std::snprintf(lineaPie, sizeof(lineaPie), "Y: Solucion | X: %s", etiquetaModoCiegas(modoCiegas_));
        dibujarTextoSimple(buferTexto, 24.0f, 196.0f, 0.39f, COLOR_TEXTO_SUAVE, lineaPie, 0.70f);
    }

    // Espejo tactico 3D a la derecha de la pantalla superior (amenazas + pista prioritaria)
    dibujarTextoSimple(buferTexto, 232.0f, 12.0f, 0.44f, COLOR_TEXTO_DORADO, "Espejo Tactico 3D", 0.70f);
    RenderizadorTablero::dibujarEspejoTactico3D(
        tableroEntrenamiento_,
        gestorSprites,
        230.0f,
        36.0f,
        20.0f,
        desplazamientoEstereoPx,
        casillasAmenazadasCache_,
        casillaPistaOrigen_
    );
    dibujarTextoSimple(buferTexto, 230.0f, 202.0f, 0.37f, COLOR_TEXTO_SUAVE,
                       "3D: amenazas y pieza pista", 0.70f);
    dibujarTextoSimple(buferTexto, 230.0f, 218.0f, 0.37f, COLOR_TEXTO_SUAVE,
                       "flotan con aura dorada.", 0.70f);
}

void EscenasEntrenador::dibujarEntrenadorInferior(C2D_TextBuf buferTexto,
                                                  const GestorDeSprites& gestorSprites,
                                                  const GestorDeProgreso& progreso) {
    C2D_DrawRectSolid(0.0f, 0.0f, 0.05f, 320.0f, 240.0f, COLOR_FONDO);

    if (modoEntrenamiento_ == ModoEntrenamiento::MenuEntrenador) {
        InterfazPantallas::dibujarPanelNineSlice(12.0f, 12.0f, 296.0f, 216.0f, 0.25f, gestorSprites);
        const int compTotal = contarTotalLeccionesAcademiaCompletadas(progreso);
        char lblPlan[52];
        std::snprintf(lblPlan, sizeof(lblPlan), "Academia (%d/%d | %d/8)",
                      compTotal, TOTAL_LECCIONES_ACADEMIA, progreso.contarLogrosBloque());
        const char* opciones[5] = {
            lblPlan,
            "Racha Tactica (Puzzles)",
            "Diario de Errores (?\?)",
            "Partidas Historicas (5)",
            "Volver al Menu"
        };
        for (int i = 0; i < 5; ++i) {
            const float by = 36.0f + i * 38.0f;
            const bool activo = (i == indiceMenuEntrenador_);
            InterfazPantallas::dibujarBotonTexturizado(
                28.0f, by, 264.0f, 32.0f, 0.45f,
                activo ? IndiceSpriteUiHud::UiBotonActivo : IndiceSpriteUiHud::UiBotonOscuro,
                gestorSprites
            );
            dibujarTextoSimple(buferTexto, 42.0f, by + 7.0f, 0.45f, COLOR_TEXTO_CLARO, opciones[i], 0.60f);
        }
        return;
    }

    if (modoEntrenamiento_ == ModoEntrenamiento::SelectorModulos) {
        InterfazPantallas::dibujarPanelNineSlice(6.0f, 6.0f, 308.0f, 228.0f, 0.25f, gestorSprites);
        InterfazPantallas::dibujarCajaInterior(14.0f, 10.0f, 292.0f, 16.0f, 0.40f);
        dibujarTextoSimple(buferTexto, 22.0f, 10.0f, 0.40f, COLOR_TEXTO_DORADO, "Academia 8 Bloques (Capablanca)", 0.60f);

        for (int i = 0; i < 8; ++i) {
            const InfoBloqueAcademia& blk = BLOQUES_ACADEMIA[i];
            const int comp = progreso.contarLeccionesBloqueCompletadas(blk.tandaInicioGlobal, blk.cantidadTandas, blk.tamanoTanda);
            const int tot  = blk.cantidadTandas * blk.tamanoTanda;
            const bool logro = progreso.tieneLogroBloque(i);
            const float bx = 14.0f + (i % 2) * 148.0f;
            const float by = 30.0f + (i / 2) * 42.0f;
            const bool activo = (i == indiceModuloSeleccionado_);

            InterfazPantallas::dibujarBotonTexturizado(
                bx, by, 144.0f, 37.0f, 0.45f,
                activo ? IndiceSpriteUiHud::UiBotonActivo : IndiceSpriteUiHud::UiBotonOscuro,
                gestorSprites
            );

            dibujarTextoSimple(buferTexto, bx + 6.0f, by + 3.0f, 0.36f, COLOR_TEXTO_CLARO, blk.nombreCorto, 0.60f);

            char badge[24];
            std::snprintf(badge, sizeof(badge), logro ? "%d/%d [LOGRO]" : "%d/%d", comp, tot);
            dibujarTextoSimple(buferTexto, bx + 6.0f, by + 18.0f, 0.34f, logro ? COLOR_TEXTO_EXITO : COLOR_TEXTO_DORADO, badge, 0.60f);

            // Barra de progreso texturizada por bloque
            const float frac = (tot > 0) ? (static_cast<float>(comp) / static_cast<float>(tot)) : 0.0f;
            InterfazPantallas::dibujarBarraProgresoTexturizada(bx + 6.0f, by + 30.0f, 132.0f, 5.0f, frac, 0.50f, gestorSprites);
        }

        InterfazPantallas::dibujarBotonTexturizado(14.0f, 204.0f, 112.0f, 22.0f, 0.45f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
        dibujarTextoSimple(buferTexto, 42.0f, 206.0f, 0.42f, COLOR_TEXTO_CLARO, "Volver", 0.60f);
        return;
    }

    if (modoEntrenamiento_ == ModoEntrenamiento::SelectorTandas) {
        const InfoBloqueAcademia& blk = BLOQUES_ACADEMIA[indiceModuloSeleccionado_];
        InterfazPantallas::dibujarPanelNineSlice(10.0f, 8.0f, 300.0f, 224.0f, 0.25f, gestorSprites);
        InterfazPantallas::dibujarCajaInterior(20.0f, 12.0f, 280.0f, 20.0f, 0.40f);
        char cabTanda[64];
        std::snprintf(cabTanda, sizeof(cabTanda), "%s - Tandas (%d)", blk.nombreCorto, blk.cantidadTandas);
        dibujarTextoSimple(buferTexto, 28.0f, 14.0f, 0.41f, COLOR_TEXTO_DORADO, cabTanda, 0.60f);

        for (int t = 0; t < blk.cantidadTandas; ++t) {
            const int tGlobal = blk.tandaInicioGlobal + t;
            const bool abierta = progreso.estaTandaDesbloqueada(tGlobal, blk.tandaInicioGlobal);
            const bool hecha   = progreso.estaTandaCompletada(tGlobal);
            const int comp     = progreso.contarLeccionesTandaCompletadas(tGlobal, blk.tamanoTanda);
            const float by     = 38.0f + t * 40.0f;
            const bool activo  = (t == indiceTandaEnBloque_);

            const IndiceSpriteUiHud texTanda = !abierta ? IndiceSpriteUiHud::UiBotonBloqueado
                                                        : (hecha ? IndiceSpriteUiHud::UiBotonVerde
                                                                 : (activo ? IndiceSpriteUiHud::UiBotonActivo : IndiceSpriteUiHud::UiBotonOscuro));
            InterfazPantallas::dibujarBotonTexturizado(20.0f, by, 280.0f, 34.0f, 0.45f, texTanda, gestorSprites);

            char lblT[48];
            std::snprintf(lblT, sizeof(lblT), "Tanda %d (%d lecciones)", t + 1, blk.tamanoTanda);
            dibujarTextoSimple(buferTexto, 30.0f, by + 8.0f, 0.44f, abierta ? COLOR_TEXTO_CLARO : COLOR_TEXTO_SUAVE, lblT, 0.60f);

            char estadoT[24];
            if (!abierta) std::snprintf(estadoT, sizeof(estadoT), "Bloq.");
            else if (hecha) std::snprintf(estadoT, sizeof(estadoT), "OK %d/%d", comp, blk.tamanoTanda);
            else std::snprintf(estadoT, sizeof(estadoT), "%d/%d", comp, blk.tamanoTanda);
            dibujarTextoSimple(buferTexto, 232.0f, by + 8.0f, 0.42f,
                               !abierta ? COLOR_TEXTO_ALERTA : (hecha ? COLOR_TEXTO_EXITO : COLOR_TEXTO_DORADO),
                               estadoT, 0.60f);
        }

        // Insignia de Logro Real del Bloque
        InterfazPantallas::dibujarCajaInterior(140.0f, 202.0f, 160.0f, 24.0f, 0.45f);
        const bool logro = progreso.tieneLogroBloque(indiceModuloSeleccionado_);
        dibujarTextoSimple(buferTexto, 146.0f, 206.0f, 0.35f, logro ? COLOR_TEXTO_EXITO : COLOR_TEXTO_SUAVE,
                           logro ? GestorDeProgreso::obtenerNombreLogroBloque(indiceModuloSeleccionado_) : "Logro: Pendiente",
                           0.60f);

        InterfazPantallas::dibujarBotonTexturizado(20.0f, 202.0f, 112.0f, 24.0f, 0.45f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
        dibujarTextoSimple(buferTexto, 48.0f, 206.0f, 0.42f, COLOR_TEXTO_CLARO, "Volver", 0.60f);
        return;
    }

    if (modoEntrenamiento_ == ModoEntrenamiento::SelectorHistoricas) {
        InterfazPantallas::dibujarPanelNineSlice(10.0f, 10.0f, 300.0f, 224.0f, 0.25f, gestorSprites);
        dibujarTextoSimple(buferTexto, 24.0f, 14.0f, 0.44f, COLOR_TEXTO_DORADO, "Partidas Historicas (PGN):", 0.60f);
        for (std::size_t i = 0; i < partidasHistoricas_.size() && i < 5; ++i) {
            const float by = 34.0f + static_cast<float>(i) * 36.0f;
            const bool activo = (static_cast<int>(i) == indiceHistorica_);
            InterfazPantallas::dibujarBotonTexturizado(
                22.0f, by, 276.0f, 30.0f, 0.45f,
                activo ? IndiceSpriteUiHud::UiBotonActivo : IndiceSpriteUiHud::UiBotonOscuro,
                gestorSprites
            );
            dibujarTextoSimple(buferTexto, 30.0f, by + 7.0f, 0.40f, COLOR_TEXTO_CLARO,
                               partidasHistoricas_[i].titulo.c_str(), 0.60f);
        }
        InterfazPantallas::dibujarBotonTexturizado(22.0f, 212.0f, 100.0f, 20.0f, 0.45f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
        dibujarTextoSimple(buferTexto, 48.0f, 214.0f, 0.36f, COLOR_TEXTO_CLARO, "Volver", 0.60f);
        return;
    }

    // Tablero interactivo de Entrenador / Racha Tactica / Diario de Errores
    ConfiguracionPartida configLocal;
    renderizadorTablero_.dibujar(tableroEntrenamiento_, gestorSprites, estadoVisualEntrenamiento_, configLocal, lienzoVacio_);

    // Resaltado dorado en el tablero tactil al 2.o fallo (casilla origen de la pieza correcta)
    if (casillaPistaOrigen_.esValida()) {
        float px = 0.0f, py = 0.0f;
        RenderizadorTablero::calcularCoordenadasCasilla(casillaPistaOrigen_, px, py);
        C2D_DrawRectSolid(px, py, 0.52f, 28.0f, 28.0f, C2D_Color32(255, 215, 64, 90));
        dibujarMarco(px, py, 28.0f, 28.0f, 2.5f, 0.85f, COLOR_BORDE_DORADO);
    }

    // Barra lateral derecha tactil texturizada: Sol.Y, Rein., Cieg., Sig., Menu
    InterfazPantallas::dibujarBotonTexturizado(278.0f, 8.0f, 38.0f, 38.0f, 0.35f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
    dibujarTextoSimple(buferTexto, 282.0f, 19.0f, 0.35f, COLOR_TEXTO_DORADO, "Sol.Y", 0.55f);

    InterfazPantallas::dibujarBotonTexturizado(278.0f, 52.0f, 38.0f, 38.0f, 0.35f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
    dibujarTextoSimple(buferTexto, 282.0f, 63.0f, 0.35f, COLOR_TEXTO_CLARO, "Rein.", 0.55f);

    InterfazPantallas::dibujarBotonTexturizado(
        278.0f, 96.0f, 38.0f, 38.0f, 0.35f,
        (modoCiegas_ != ModoAjedrezACiegas::Normal) ? IndiceSpriteUiHud::UiBotonActivo : IndiceSpriteUiHud::UiBotonOscuro,
        gestorSprites
    );
    dibujarTextoSimple(buferTexto, 281.0f, 107.0f, 0.33f, COLOR_TEXTO_CLARO, etiquetaModoCiegas(modoCiegas_), 0.55f);

    InterfazPantallas::dibujarBotonTexturizado(
        278.0f, 140.0f, 38.0f, 38.0f, 0.35f,
        retoResueltoActual_ ? IndiceSpriteUiHud::UiBotonVerde : IndiceSpriteUiHud::UiBotonOscuro,
        gestorSprites
    );
    dibujarTextoSimple(buferTexto, 284.0f, 151.0f, 0.36f, COLOR_TEXTO_CLARO, "Sig.", 0.55f);

    InterfazPantallas::dibujarBotonTexturizado(278.0f, 184.0f, 38.0f, 38.0f, 0.35f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
    dibujarTextoSimple(buferTexto, 282.0f, 195.0f, 0.35f, COLOR_TEXTO_CLARO, "Menu", 0.55f);
}

} // namespace Ajedrez3DS
