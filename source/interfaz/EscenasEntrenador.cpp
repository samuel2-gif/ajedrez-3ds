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

struct InfoModuloEntrenador {
    const char* nombreCorto;
    const char* subtitulo;
    int         idInicio;
    int         idFin;
};

constexpr InfoModuloEntrenador MODULOS_ENTRENADOR[4] = {
    {"1. Mates Basicos",    "Metodo Capablanca: escalerilla, pasillo y coz", 1,  6},
    {"2. Tactica Esencial", "Horquilla, clavada, descubierta y atraccion",   7, 12},
    {"3. Apertura Solida",  "Centro, desarrollo, enroque y defensa",        13, 17},
    {"4. Finales Practicos","Cuadrado, oposicion, peon pasado y ahogado",   18, 22}
};

const uint32_t COLOR_CAJA_DIALOGO = C2D_Color32(24, 15, 10, 224);

const char* nombreClasificacion(ClasificacionJugada clasif) {
    switch (clasif) {
        case ClasificacionJugada::Brillante:     return "Brillante (!!)";
        case ClasificacionJugada::Genial:        return "Genial (!)";
        case ClasificacionJugada::Mejor:         return "Mejor jugada";
        case ClasificacionJugada::Excelente:     return "Excelente";
        case ClasificacionJugada::Bueno:         return "Buena";
        case ClasificacionJugada::Libro:         return "Libro de apertura";
        case ClasificacionJugada::Imprecision:   return "Imprecision (?!)";
        case ClasificacionJugada::Error:         return "Error (?)";
        case ClasificacionJugada::ErrorGarrafal: return "Error garrafal (?\?)";
        default:                                 return "Inicio";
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
        // Botones Volver (x=16..136, y=200..228) y Jugar (x=152..304, y=200..228)
        if (enRect(px, py, 16.0f, 200.0f, 120.0f, 28.0f)) {
            reprodujoClic = true;
            return AccionSelectorBot::VolverAlMenu;
        }
        if (enRect(px, py, 152.0f, 200.0f, 152.0f, 28.0f)) {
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
    C2D_DrawRectSolid(0.0f, 0.0f, 0.05f, 400.0f, 240.0f, COLOR_FONDO);
    const auto& listaActiva = (pestanaSelectorBot_ == 0) ? catalogoRivalesBase_ : catalogoMisBots_;
    InterfazPantallas::dibujarPanelNineSlice(20.0f, 22.0f, 360.0f, 196.0f, 0.35f, gestorSprites);

    if (listaActiva.empty() || indiceRivalSeleccionado_ >= static_cast<int>(listaActiva.size())) {
        C2D_DrawRectSolid(32.0f, 34.0f, 0.45f, 336.0f, 172.0f, COLOR_BOTON_OSCURO);
        dibujarTextoSimple(buferTexto, 52.0f, 70.0f, 0.54f, COLOR_TEXTO_DORADO, "No tienes Bots propios aun", 0.70f);
        dibujarTextoSimple(buferTexto, 52.0f, 108.0f, 0.44f, COLOR_TEXTO_CLARO,
                           "Ve a Personalizar -> Bots para crear", 0.70f);
        dibujarTextoSimple(buferTexto, 52.0f, 130.0f, 0.44f, COLOR_TEXTO_CLARO,
                           "uno o escanear un codigo QR.", 0.70f);
        return;
    }

    const PerfilRivalBot& rival = listaActiva[static_cast<std::size_t>(indiceRivalSeleccionado_)];

    bool dibujoFotoPropia = false;
    if (rival.rutaFotoPersonalizada != nullptr && rival.rutaFotoPersonalizada[0] != '\0') {
        if (fotoBotPreview_.cargarDesdeNombreSD(rival.rutaFotoPersonalizada)) {
            C2D_DrawImageAt(fotoBotPreview_.obtenerImagen(), 40.0f, 48.0f, 0.60f, nullptr, 1.125f, 1.125f);
            dibujoFotoPropia = true;
        }
    }
    if (!dibujoFotoPropia && gestorSprites.tieneHojaPersonajes()) {
        C2D_DrawImageAt(gestorSprites.obtenerImagenPersonaje(rival.avatar), 40.0f, 48.0f, 0.60f, nullptr, 1.5f, 1.5f);
    }

    dibujarTextoSimple(buferTexto, 126.0f, 46.0f, 0.62f, COLOR_TEXTO_OSCURO, rival.nombre, 0.70f);

    char lineaElo[64];
    std::snprintf(lineaElo, sizeof(lineaElo), "ELO: %d | Stockfish Nv.%d", rival.eloEstimado, rival.nivelSkillStockfish);
    dibujarTextoSimple(buferTexto, 126.0f, 74.0f, 0.44f, COLOR_TEXTO_OSCURO, lineaElo, 0.70f);

    if (rival.etiquetaHorario != nullptr) {
        char lineaHora[80];
        std::snprintf(lineaHora, sizeof(lineaHora), "%s: %s",
                      rival.etiquetaHorario,
                      rival.desbloqueadoAhora ? "DISPONIBLE" : "Cerrado por horario");
        if (!rival.desbloqueadoAhora) {
            C2D_DrawRectSolid(122.0f, 96.0f, 0.55f, 240.0f, 20.0f, COLOR_FONDO_ALERTA);
        }
        dibujarTextoSimple(buferTexto, 126.0f, 98.0f, 0.44f,
                           rival.desbloqueadoAhora ? COLOR_TEXTO_OSCURO : COLOR_TEXTO_ALERTA,
                           lineaHora, 0.70f);
    }

    C2D_DrawRectSolid(40.0f, 134.0f, 0.50f, 320.0f, 58.0f, COLOR_BOTON_OSCURO);
    dibujarTextoSimple(buferTexto, 52.0f, 144.0f, 0.43f, COLOR_TEXTO_DORADO, rival.dialogoInicio, 0.70f);
    dibujarTextoSimple(buferTexto, 52.0f, 168.0f, 0.37f, COLOR_TEXTO_SUAVE,
                       "Toca un rival y pulsa Jugar (o A). B: Volver al menu.", 0.70f);
}

void EscenasEntrenador::dibujarSelectorBotInferior(C2D_TextBuf buferTexto,
                                                   const GestorDeSprites& gestorSprites) {
    C2D_DrawRectSolid(0.0f, 0.0f, 0.05f, 320.0f, 240.0f, COLOR_FONDO);

    // Pestanas superiores: Escalera ELO vs Mis Bots (N)
    C2D_DrawRectSolid(14.0f, 4.0f, 0.35f, 142.0f, 20.0f,
                      (pestanaSelectorBot_ == 0) ? COLOR_TARJETA_ACTIVA : COLOR_BOTON_OSCURO);
    if (pestanaSelectorBot_ == 0) dibujarMarco(14.0f, 4.0f, 142.0f, 20.0f, 1.5f, 0.40f, COLOR_BORDE_DORADO);
    dibujarTextoSimple(buferTexto, 30.0f, 6.0f, 0.38f, COLOR_TEXTO_CLARO, "Escalera ELO", 0.60f);

    C2D_DrawRectSolid(164.0f, 4.0f, 0.35f, 142.0f, 20.0f,
                      (pestanaSelectorBot_ == 1) ? COLOR_TARJETA_ACTIVA : COLOR_BOTON_OSCURO);
    if (pestanaSelectorBot_ == 1) dibujarMarco(164.0f, 4.0f, 142.0f, 20.0f, 1.5f, 0.40f, COLOR_BORDE_DORADO);
    char lblMisBots[32];
    std::snprintf(lblMisBots, sizeof(lblMisBots), "Mis Bots (%u)", static_cast<unsigned>(catalogoMisBots_.size()));
    dibujarTextoSimple(buferTexto, 184.0f, 6.0f, 0.38f, COLOR_TEXTO_DORADO, lblMisBots, 0.60f);

    const auto& listaActiva = (pestanaSelectorBot_ == 0) ? catalogoRivalesBase_ : catalogoMisBots_;
    const int total = static_cast<int>(listaActiva.size());

    if (total == 0) {
        C2D_DrawRectSolid(18.0f, 44.0f, 0.30f, 284.0f, 120.0f, COLOR_TARJETA);
        dibujarTextoSimple(buferTexto, 36.0f, 76.0f, 0.45f, COLOR_TEXTO_DORADO, "Sin bots creados aun.", 0.55f);
        dibujarTextoSimple(buferTexto, 36.0f, 106.0f, 0.40f, COLOR_TEXTO_CLARO, "Crea uno en Personalizar -> Bots.", 0.55f);
    } else {
        for (int i = 0; i < total && i < 9; ++i) {
            const PerfilRivalBot& r = listaActiva[static_cast<std::size_t>(i)];
            const float tx = 14.0f + (i % 3) * 100.0f;
            const float ty = 28.0f + (i / 3) * 55.0f;
            const bool activo = (i == indiceRivalSeleccionado_);

            const uint32_t fondo = !r.desbloqueadoAhora ? COLOR_BOTON_BLOQ
                                                        : (activo ? COLOR_TARJETA_ACTIVA : COLOR_TARJETA);
            C2D_DrawRectSolid(tx, ty, 0.30f, 92.0f, 49.0f, fondo);
            if (activo) {
                dibujarMarco(tx, ty, 92.0f, 49.0f, 2.0f, 0.35f, COLOR_BORDE_DORADO);
            }

            if (gestorSprites.tieneHojaPersonajes()) {
                C2D_DrawImageAt(gestorSprites.obtenerImagenPersonaje(r.avatar),
                                tx + 4.0f, ty + 7.0f, 0.45f, nullptr, 0.72f, 0.72f);
            }
            dibujarTextoSimple(buferTexto, tx + 42.0f, ty + 8.0f, 0.31f,
                               r.desbloqueadoAhora ? COLOR_TEXTO_CLARO : COLOR_TEXTO_SUAVE, r.nombre, 0.55f);

            char eloTxt[24];
            std::snprintf(eloTxt, sizeof(eloTxt), "%d ELO", r.eloEstimado);
            dibujarTextoSimple(buferTexto, tx + 42.0f, ty + 26.0f, 0.30f,
                               r.desbloqueadoAhora ? COLOR_TEXTO_DORADO : COLOR_TEXTO_ALERTA,
                               r.desbloqueadoAhora ? eloTxt : "Cerrado", 0.55f);
        }
    }

    // Botones Volver y Jugar
    C2D_DrawRectSolid(16.0f, 200.0f, 0.40f, 120.0f, 28.0f, COLOR_BOTON_OSCURO);
    dibujarTextoSimple(buferTexto, 54.0f, 206.0f, 0.45f, COLOR_TEXTO_CLARO, "Volver", 0.55f);

    const bool puedeJugar = !listaActiva.empty() &&
                            indiceRivalSeleccionado_ < total &&
                            listaActiva[static_cast<std::size_t>(indiceRivalSeleccionado_)].desbloqueadoAhora;
    C2D_DrawRectSolid(152.0f, 200.0f, 0.40f, 152.0f, 28.0f, puedeJugar ? COLOR_BOTON_VERDE : COLOR_BOTON_BLOQ);
    dibujarTextoSimple(buferTexto, 198.0f, 206.0f, 0.46f, COLOR_TEXTO_CLARO, "Jugar", 0.55f);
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

    if (analizador.estaAnalizando()) {
        if (entrada.toqueNuevo && enRect(entrada.posicionToqueX, entrada.posicionToqueY, 96.0f, 152.0f, 128.0f, 34.0f)) {
            analizador.cancelarAnalisis();
            return AccionEscenaAnalisis::Volver;
        }
        return AccionEscenaAnalisis::Ninguna;
    }

    // Navegacion con D-Pad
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

    // Botones tactiles de reproduccion en la barra lateral derecha (x=280..314)
    if (entrada.toqueNuevo) {
        const uint16_t px = entrada.posicionToqueX;
        const uint16_t py = entrada.posicionToqueY;
        if (enRect(px, py, 280.0f, 16.0f, 34.0f, 34.0f))  { analizador.irAlInicio();      return AccionEscenaAnalisis::SonidoClic; }
        if (enRect(px, py, 280.0f, 58.0f, 34.0f, 34.0f))  { analizador.jugadaAnterior();  return AccionEscenaAnalisis::SonidoClic; }
        if (enRect(px, py, 280.0f, 100.0f, 34.0f, 34.0f)) { analizador.jugadaSiguiente(); return AccionEscenaAnalisis::SonidoClic; }
        if (enRect(px, py, 280.0f, 142.0f, 34.0f, 34.0f)) { analizador.irAlFinal();       return AccionEscenaAnalisis::SonidoClic; }
        if (enRect(px, py, 280.0f, 190.0f, 34.0f, 34.0f)) { return AccionEscenaAnalisis::Volver; }
    }

    return AccionEscenaAnalisis::Ninguna;
}

void EscenasEntrenador::dibujarAnalisisSuperior(C2D_TextBuf buferTexto,
                                                const GestorDeSprites& gestorSprites,
                                                const AnalizadorPartida& analizador) {
    C2D_DrawRectSolid(0.0f, 0.0f, 0.05f, 400.0f, 240.0f, COLOR_FONDO);

    if (analizador.estaAnalizando()) {
        std::size_t actual = 0;
        std::size_t total  = 1;
        analizador.obtenerProgreso(actual, total);
        const float fraccion = (total > 0) ? (static_cast<float>(actual) / static_cast<float>(total)) : 0.0f;

        InterfazPantallas::dibujarPanelNineSlice(42.0f, 46.0f, 316.0f, 148.0f, 0.35f, gestorSprites);
        dibujarTextoSimple(buferTexto, 66.0f, 66.0f, 0.56f, COLOR_TEXTO_OSCURO, "Analizando partida...", 0.70f);
        dibujarTextoSimple(buferTexto, 66.0f, 94.0f, 0.42f, COLOR_TEXTO_OSCURO,
                           "Stockfish 11 evalua en segundo plano (60 FPS).", 0.70f);

        char progresoTxt[64];
        std::snprintf(progresoTxt, sizeof(progresoTxt), "Jugada %u de %u",
                      static_cast<unsigned>(actual), static_cast<unsigned>(total));
        dibujarTextoSimple(buferTexto, 66.0f, 120.0f, 0.44f, COLOR_TEXTO_OSCURO, progresoTxt, 0.70f);

        C2D_DrawRectSolid(66.0f, 146.0f, 0.55f, 268.0f, 18.0f, COLOR_BOTON_OSCURO);
        C2D_DrawRectSolid(68.0f, 148.0f, 0.60f, 264.0f * fraccion, 14.0f, COLOR_BOTON_VERDE);
        return;
    }

    const PasoAnalisis& paso = analizador.obtenerPasoActual();

    // Barra vertical de evaluacion en el borde izquierdo (geometria directa, cero VRAM)
    AnalizadorPartida::dibujarBarraEvaluacion(12.0f, 16.0f, 20.0f, 208.0f, 0.50f, paso.evaluacionCentipeones);
    dibujarMarco(12.0f, 16.0f, 20.0f, 208.0f, 1.5f, 0.55f, COLOR_BORDE_DORADO);

    InterfazPantallas::dibujarPanelNineSlice(42.0f, 16.0f, 344.0f, 208.0f, 0.35f, gestorSprites);
    dibujarTextoSimple(buferTexto, 60.0f, 30.0f, 0.54f, COLOR_TEXTO_OSCURO, analizador.obtenerTituloPartida().c_str(), 0.70f);

    char textoEval[24];
    if (paso.jugadasParaMate > 0) {
        std::snprintf(textoEval, sizeof(textoEval), "M%d", paso.jugadasParaMate);
    } else if (paso.jugadasParaMate < 0) {
        std::snprintf(textoEval, sizeof(textoEval), "-M%d", -paso.jugadasParaMate);
    } else {
        std::snprintf(textoEval, sizeof(textoEval), "%+.2f", static_cast<float>(paso.evaluacionCentipeones) / 100.0f);
    }

    char lineaPaso[80];
    std::snprintf(lineaPaso, sizeof(lineaPaso), "Jugada %u / %u  |  Eval: %s",
                  static_cast<unsigned>(analizador.obtenerIndiceActual()),
                  static_cast<unsigned>(analizador.obtenerTotalPasos() > 0 ? analizador.obtenerTotalPasos() - 1 : 0),
                  textoEval);
    dibujarTextoSimple(buferTexto, 60.0f, 60.0f, 0.46f, COLOR_TEXTO_OSCURO, lineaPaso, 0.70f);

    char lineaJugada[80];
    std::snprintf(lineaJugada, sizeof(lineaJugada), "Jugada: %s  ->  %s",
                  paso.movimientoJugado.esValido() ? paso.movimientoJugado.aFormatoUCI().c_str() : "--",
                  nombreClasificacion(paso.clasificacion));
    dibujarTextoSimple(buferTexto, 60.0f, 88.0f, 0.45f, COLOR_TEXTO_OSCURO, lineaJugada, 0.70f);

    char lineaMejor[80];
    std::snprintf(lineaMejor, sizeof(lineaMejor), "Mejor sugerida (flecha verde): %s",
                  paso.mejorJugadaSugerida.esValido() ? paso.mejorJugadaSugerida.aFormatoUCI().c_str() : "--");
    dibujarTextoSimple(buferTexto, 60.0f, 114.0f, 0.43f, COLOR_TEXTO_OSCURO, lineaMejor, 0.70f);

    if (!paso.nombreApertura.empty()) {
        std::string textoAp = "Apertura: " + paso.nombreApertura;
        dibujarTextoSimple(buferTexto, 60.0f, 140.0f, 0.42f, COLOR_TEXTO_OSCURO, textoAp.c_str(), 0.70f);
    }

    dibujarTextoSimple(buferTexto, 60.0f, 174.0f, 0.39f, COLOR_TEXTO_OSCURO,
                       "Errores (?\?) guardados en el Diario de Errores.", 0.70f);
    dibujarTextoSimple(buferTexto, 60.0f, 196.0f, 0.37f, COLOR_TEXTO_OSCURO,
                       "D-Pad / C-Stick / Botones tactiles: navegar  |  B: Volver", 0.70f);
}

void EscenasEntrenador::dibujarAnalisisInferior(C2D_TextBuf buferTexto,
                                                const GestorDeSprites& gestorSprites,
                                                const AnalizadorPartida& analizador,
                                                const ConfiguracionPartida& configuracion) {
    C2D_DrawRectSolid(0.0f, 0.0f, 0.05f, 320.0f, 240.0f, COLOR_FONDO);

    if (analizador.estaAnalizando()) {
        InterfazPantallas::dibujarPanelNineSlice(28.0f, 64.0f, 264.0f, 134.0f, 0.35f, gestorSprites);
        dibujarTextoSimple(buferTexto, 52.0f, 88.0f, 0.48f, COLOR_TEXTO_OSCURO, "Procesando jugadas...", 0.70f);
        dibujarTextoSimple(buferTexto, 44.0f, 114.0f, 0.38f, COLOR_TEXTO_OSCURO,
                           "Puedes cancelar en cualquier momento.", 0.70f);
        C2D_DrawRectSolid(96.0f, 152.0f, 0.55f, 128.0f, 34.0f, COLOR_BOTON_OSCURO);
        dibujarMarco(96.0f, 152.0f, 128.0f, 34.0f, 2.0f, 0.60f, COLOR_BORDE_DORADO);
        dibujarTextoSimple(buferTexto, 126.0f, 160.0f, 0.48f, COLOR_TEXTO_CLARO, "Cancelar", 0.70f);
        return;
    }

    const PasoAnalisis& paso = analizador.obtenerPasoActual();
    EstadoVisualTablero visualAnalisis;
    visualAnalisis.ultimoMovimiento = paso.movimientoJugado;
    visualAnalisis.casillaCursor    = Casilla{-1, -1};

    // En analisis post-partida offline mostramos las insignias de calidad (respetando Fair Play si online)
    ConfiguracionPartida configAnalisis = configuracion;
    if (!configAnalisis.esPartidaEnLinea) {
        configAnalisis.insigniasCalidadSolicitadas = true;
    }

    // Barra vertical compacta a la izquierda del tablero
    AnalizadorPartida::dibujarBarraEvaluacion(12.0f, 8.0f, 14.0f, 224.0f, 0.40f, paso.evaluacionCentipeones);

    // Tablero con insignias en Capa 4
    renderizadorTablero_.dibujar(paso.tableroResultante, gestorSprites, visualAnalisis, configAnalisis, lienzoVacio_);

    // Flecha vectorial de mejor jugada sobre el tablero (solo si no es partida online activa)
    if (!configAnalisis.esPartidaEnLinea && paso.mejorJugadaSugerida.esValido()) {
        AnalizadorPartida::dibujarFlechaMejorJugada(paso.mejorJugadaSugerida, 0.84f);
    }

    // Controles tactiles de reproduccion (|<, <, >, >| de ui_hud.t3x) + Volver
    constexpr IndiceSpriteUiHud ICONOS[4] = {
        IndiceSpriteUiHud::IconoInicioPartida,
        IndiceSpriteUiHud::IconoJugadaAnterior,
        IndiceSpriteUiHud::IconoJugadaSiguiente,
        IndiceSpriteUiHud::IconoFinPartida
    };
    for (int i = 0; i < 4; ++i) {
        const float by = 16.0f + i * 42.0f;
        C2D_DrawRectSolid(280.0f, by, 0.35f, 34.0f, 34.0f, COLOR_BOTON_OSCURO);
        dibujarMarco(280.0f, by, 34.0f, 34.0f, 1.5f, 0.40f, COLOR_BORDE_DORADO);
        if (gestorSprites.tieneHojaUiHud()) {
            C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(ICONOS[i]), 289.0f, by + 9.0f, 0.50f);
        }
    }

    C2D_DrawRectSolid(280.0f, 190.0f, 0.35f, 34.0f, 34.0f, COLOR_TARJETA_ACTIVA);
    dibujarTextoSimple(buferTexto, 285.0f, 200.0f, 0.32f, COLOR_TEXTO_CLARO, "Salir", 0.55f);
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
        reto.objetivoCorto    = extraerCampoJsonSimple(bloque, "objetivoCorto");
        if (reto.objetivoCorto.empty()) {
            reto.objetivoCorto = extraerCampoJsonSimple(bloque, "descripcion");
        }
        reto.notacionFen      = extraerCampoJsonSimple(bloque, "fen");
        reto.solucionUCI      = extraerCampoJsonSimple(bloque, "solucion");
        reto.pistaConceptual  = extraerCampoJsonSimple(bloque, "pistaConceptual");
        if (reto.pistaConceptual.empty()) {
            reto.pistaConceptual = extraerCampoJsonSimple(bloque, "pista");
        }
        reto.explicacionExito = extraerCampoJsonSimple(bloque, "explicacionExito");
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

void EscenasEntrenador::prepararMenuEntrenador() {
    modoEntrenamiento_        = ModoEntrenamiento::MenuEntrenador;
    indiceMenuEntrenador_     = 0;
    indiceModuloSeleccionado_ = 0;
    entrenadorCelebrando_     = false;
    casillaPistaOrigen_       = Casilla{-1, -1};
    todasLasLecciones_        = cargarRetosDesdeJson(Constantes::RUTA_ROMFS_LECCIONES);
    partidasHistoricas_       = AnalizadorPartida::cargarPartidasHistoricas();
    tableroEntrenamiento_.reiniciarPosicionInicial();
    recalcularMapaAmenazas();
    mensajeEntrenador_        = "Elige un modulo de estudio, puzzles o partidas clasicas.";
}

void EscenasEntrenador::cargarModuloLecciones(int indiceModulo, const GestorDeProgreso& progreso) {
    if (todasLasLecciones_.empty()) {
        todasLasLecciones_ = cargarRetosDesdeJson(Constantes::RUTA_ROMFS_LECCIONES);
    }
    retosActivos_.clear();
    for (const auto& lec : todasLasLecciones_) {
        if (lec.modulo == indiceModulo) {
            retosActivos_.push_back(lec);
        }
    }
    indiceModuloSeleccionado_ = indiceModulo;
    modoEntrenamiento_        = ModoEntrenamiento::LeccionesGuiadas;

    // Abrir en la primera leccion aun no completada de este modulo
    indiceRetoActual_ = 0;
    for (std::size_t i = 0; i < retosActivos_.size(); ++i) {
        if (!progreso.estaLeccionCompletada(retosActivos_[i].idLeccion)) {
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
                mensajeEntrenador_ = MODULOS_ENTRENADOR[indiceModuloSeleccionado_].subtitulo;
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

    // 1b. Selector de 4 Modulos del Plan de Estudios
    if (modoEntrenamiento_ == ModoEntrenamiento::SelectorModulos) {
        if (entrada.botonCancelar) {
            modoEntrenamiento_ = ModoEntrenamiento::MenuEntrenador;
            mensajeEntrenador_ = "Elige un modulo de estudio, puzzles o partidas clasicas.";
            return AccionEscenaEntrenador::SonidoClic;
        }
        if (entrada.desplazamientoCursorY != 0) {
            indiceModuloSeleccionado_ = (indiceModuloSeleccionado_ + entrada.desplazamientoCursorY + 4) % 4;
            mensajeEntrenador_ = MODULOS_ENTRENADOR[indiceModuloSeleccionado_].subtitulo;
            return AccionEscenaEntrenador::SonidoClic;
        }
        bool abrirModulo = entrada.botonConfirmar;
        if (entrada.toqueNuevo) {
            const uint16_t px = entrada.posicionToqueX;
            const uint16_t py = entrada.posicionToqueY;
            for (int i = 0; i < 4; ++i) {
                const float by = 32.0f + i * 42.0f;
                if (enRect(px, py, 20.0f, by, 280.0f, 36.0f)) {
                    indiceModuloSeleccionado_ = i;
                    abrirModulo = true;
                    break;
                }
            }
            if (enRect(px, py, 20.0f, 204.0f, 112.0f, 24.0f)) {
                modoEntrenamiento_ = ModoEntrenamiento::MenuEntrenador;
                mensajeEntrenador_ = "Elige un modulo de estudio, puzzles o partidas clasicas.";
                return AccionEscenaEntrenador::SonidoClic;
            }
        }
        if (abrirModulo) {
            cargarModuloLecciones(indiceModuloSeleccionado_, progreso);
            return AccionEscenaEntrenador::SonidoClic;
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
            }

            const RetoTactico& reto = retosActivos_[indiceRetoActual_];
            const int totalPasos = contarPasosSecuencia(reto.solucionUCI);

            if (animacionEsVerSolucion_) {
                ++pasoSecuenciaActual_;
                if (pasoSecuenciaActual_ < totalPasos) {
                    // Continuar la secuencia demostrativa tras una breve pausa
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
                animacionEsRespuestaRival_ = false;
                ++pasoSecuenciaActual_;
                mensajeEntrenador_ = "Tu turno! Remata la combinacion.";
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
                                 ? ModoEntrenamiento::SelectorModulos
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

    // Boton Y ("Ver Solucion"): anima suavemente la jugada correcta y muestra explicacionExito
    auto lanzarVerSolucion = [&]() -> AccionEscenaEntrenador {
        if (retosActivos_.empty() || retoResueltoActual_) return AccionEscenaEntrenador::Ninguna;
        const RetoTactico& reto = retosActivos_[indiceRetoActual_];
        const std::string uci = obtenerJugadaSecuencia(reto.solucionUCI, pasoSecuenciaActual_);
        const Movimiento mov = Movimiento::desdeFormatoUCI(uci);
        if (!mov.esValido()) return AccionEscenaEntrenador::Ninguna;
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
                                     ? ModoEntrenamiento::SelectorModulos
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
        const ColorPieza turno = tableroEntrenamiento_.obtenerTurnoActual();
        if (estadoVisualEntrenamiento_.casillaSeleccionada.esValida()) {
            Movimiento validado;
            if (ValidadorReglas::esMovimientoLegal(tableroEntrenamiento_,
                                                   estadoVisualEntrenamiento_.casillaSeleccionada,
                                                   objetivo,
                                                   validado)) {
                const RetoTactico& reto = retosActivos_[indiceRetoActual_];
                const std::string esperada = obtenerJugadaSecuencia(reto.solucionUCI, pasoSecuenciaActual_);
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

                    const int totalPasos = contarPasosSecuencia(reto.solucionUCI);
                    if (pasoSecuenciaActual_ + 1 < totalPasos) {
                        // Secuencia de 2 jugadas: preparar respuesta automatica del rival
                        ++pasoSecuenciaActual_;
                        pausaAntesRespuestaRival_ = 18;
                        mensajeEntrenador_        = "Bien! El rival responde...";
                        return AccionEscenaEntrenador::SonidoClic;
                    }

                    // Leccion o reto completado con exito
                    ++rachaAciertos_;
                    retoResueltoActual_   = true;
                    entrenadorCelebrando_ = true;
                    mensajeEntrenador_    = reto.explicacionExito;

                    if (modoEntrenamiento_ == ModoEntrenamiento::LeccionesGuiadas && reto.idLeccion > 0) {
                        const bool sinPistas = (fallosEnRetoActual_ == 0 && !usoVerSolucion_);
                        progreso.registrarLeccionCompletada(reto.idLeccion, sinPistas);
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
                    // Retroalimentacion progresiva:
                    // 1.er fallo: pistaConceptual; 2.o+ fallo: resalta casilla origen + Espejo 3D prioritario
                    if (fallosEnRetoActual_ >= 2) {
                        const Movimiento movEsp = Movimiento::desdeFormatoUCI(esperada);
                        casillaPistaOrigen_ = movEsp.posicionOrigen;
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
            estadoVisualEntrenamiento_.casillaSeleccionada = objetivo;
            ValidadorReglas::generarMovimientosLegalesDesde(
                tableroEntrenamiento_,
                objetivo,
                estadoVisualEntrenamiento_.movimientosLegalesSeleccionados
            );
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
    } else if (modoEntrenamiento_ == ModoEntrenamiento::SelectorModulos) {
        const InfoModuloEntrenador& mod = MODULOS_ENTRENADOR[indiceModuloSeleccionado_];
        const int comp = progreso.contarLeccionesCompletadasEnRango(mod.idInicio, mod.idFin);
        const int tot  = mod.idFin - mod.idInicio + 1;
        char lineaMod[48];
        std::snprintf(lineaMod, sizeof(lineaMod), "%s (%d/%d)", mod.nombreCorto, comp, tot);
        dibujarTextoSimple(buferTexto, 22.0f, 80.0f, 0.40f, COLOR_TEXTO_DORADO, lineaMod, 0.70f);
    } else if (estaEnTableroEntrenamiento() && !retosActivos_.empty()) {
        char tit[40];
        std::snprintf(tit, sizeof(tit), "%u/%u %.22s",
                      static_cast<unsigned>(indiceRetoActual_ + 1),
                      static_cast<unsigned>(retosActivos_.size()),
                      retosActivos_[indiceRetoActual_].titulo.c_str());
        dibujarTextoSimple(buferTexto, 22.0f, 80.0f, 0.40f, COLOR_TEXTO_DORADO, tit, 0.70f);
    } else {
        const int totalComp = progreso.contarLeccionesCompletadasEnRango(1, 22);
        char progTxt[40];
        std::snprintf(progTxt, sizeof(progTxt), "Plan Capablanca: %d/22", totalComp);
        dibujarTextoSimple(buferTexto, 22.0f, 80.0f, 0.40f, COLOR_TEXTO_DORADO, progTxt, 0.70f);
    }

    // Caja oscura de dialogo con texto blanco crema y salto de linea automatico (nunca rebasa 186 px)
    C2D_DrawRectSolid(18.0f, 102.0f, 0.45f, 192.0f, 86.0f, COLOR_CAJA_DIALOGO);
    {
        const std::string& msg = mensajeEntrenador_;
        std::size_t inicio = 0;
        float yLinea = 107.0f;
        constexpr std::size_t MAX_CHARS_LINEA = 23;
        for (int renglon = 0; renglon < 4 && inicio < msg.size(); ++renglon) {
            while (inicio < msg.size() && msg[inicio] == ' ') ++inicio;
            if (inicio >= msg.size()) break;
            std::size_t fin = inicio + MAX_CHARS_LINEA;
            if (fin >= msg.size()) {
                fin = msg.size();
            } else {
                const std::size_t ultimoEspacio = msg.rfind(' ', fin);
                if (ultimoEspacio != std::string::npos && ultimoEspacio > inicio) {
                    fin = ultimoEspacio;
                }
            }
            char buferLinea[32];
            std::size_t len = fin - inicio;
            if (len >= sizeof(buferLinea)) len = sizeof(buferLinea) - 1;
            std::snprintf(buferLinea, sizeof(buferLinea), "%.*s", static_cast<int>(len), msg.c_str() + inicio);
            dibujarTextoSimple(buferTexto, 24.0f, yLinea, 0.41f, COLOR_TEXTO_CLARO, buferLinea, 0.70f);
            yLinea += 19.0f;
            inicio = fin;
        }
    }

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
        const int compTotal = progreso.contarLeccionesCompletadasEnRango(1, 22);
        char lblPlan[48];
        std::snprintf(lblPlan, sizeof(lblPlan), "Plan de Estudios (%d/22)", compTotal);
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
            C2D_DrawRectSolid(28.0f, by, 0.45f, 264.0f, 32.0f, activo ? COLOR_TARJETA_ACTIVA : COLOR_BOTON_OSCURO);
            if (activo) dibujarMarco(28.0f, by, 264.0f, 32.0f, 2.0f, 0.50f, COLOR_BORDE_DORADO);
            dibujarTextoSimple(buferTexto, 42.0f, by + 7.0f, 0.46f, COLOR_TEXTO_CLARO, opciones[i], 0.60f);
        }
        return;
    }

    if (modoEntrenamiento_ == ModoEntrenamiento::SelectorModulos) {
        InterfazPantallas::dibujarPanelNineSlice(10.0f, 8.0f, 300.0f, 224.0f, 0.25f, gestorSprites);
        C2D_DrawRectSolid(20.0f, 12.0f, 0.40f, 280.0f, 16.0f, COLOR_CAJA_DIALOGO);
        dibujarTextoSimple(buferTexto, 28.0f, 12.0f, 0.42f, COLOR_TEXTO_DORADO, "Elige un Modulo (Capablanca)", 0.60f);

        for (int i = 0; i < 4; ++i) {
            const InfoModuloEntrenador& mod = MODULOS_ENTRENADOR[i];
            const int comp = progreso.contarLeccionesCompletadasEnRango(mod.idInicio, mod.idFin);
            const int tot  = mod.idFin - mod.idInicio + 1;
            const float by = 32.0f + i * 42.0f;
            const bool activo = (i == indiceModuloSeleccionado_);

            C2D_DrawRectSolid(20.0f, by, 0.45f, 280.0f, 36.0f, activo ? COLOR_TARJETA_ACTIVA : COLOR_BOTON_OSCURO);
            if (activo) dibujarMarco(20.0f, by, 280.0f, 36.0f, 2.0f, 0.50f, COLOR_BORDE_DORADO);

            dibujarTextoSimple(buferTexto, 30.0f, by + 9.0f, 0.46f, COLOR_TEXTO_CLARO, mod.nombreCorto, 0.60f);

            char badge[16];
            std::snprintf(badge, sizeof(badge), "%d/%d", comp, tot);
            const uint32_t colorBadge = (comp == tot) ? COLOR_TEXTO_EXITO : COLOR_TEXTO_DORADO;
            dibujarTextoSimple(buferTexto, 256.0f, by + 9.0f, 0.46f, colorBadge, badge, 0.60f);
        }

        C2D_DrawRectSolid(20.0f, 204.0f, 0.45f, 112.0f, 22.0f, COLOR_BOTON_OSCURO);
        dibujarTextoSimple(buferTexto, 48.0f, 206.0f, 0.42f, COLOR_TEXTO_CLARO, "Volver", 0.60f);
        return;
    }

    if (modoEntrenamiento_ == ModoEntrenamiento::SelectorHistoricas) {
        InterfazPantallas::dibujarPanelNineSlice(10.0f, 10.0f, 300.0f, 224.0f, 0.25f, gestorSprites);
        dibujarTextoSimple(buferTexto, 24.0f, 16.0f, 0.44f, COLOR_TEXTO_OSCURO, "Partidas Historicas (PGN):", 0.60f);
        for (std::size_t i = 0; i < partidasHistoricas_.size() && i < 5; ++i) {
            const float by = 34.0f + static_cast<float>(i) * 36.0f;
            const bool activo = (static_cast<int>(i) == indiceHistorica_);
            C2D_DrawRectSolid(22.0f, by, 0.45f, 276.0f, 30.0f, activo ? COLOR_TARJETA_ACTIVA : COLOR_BOTON_OSCURO);
            if (activo) dibujarMarco(22.0f, by, 276.0f, 30.0f, 2.0f, 0.50f, COLOR_BORDE_DORADO);
            dibujarTextoSimple(buferTexto, 30.0f, by + 7.0f, 0.40f, COLOR_TEXTO_CLARO,
                               partidasHistoricas_[i].titulo.c_str(), 0.60f);
        }
        C2D_DrawRectSolid(22.0f, 212.0f, 0.45f, 100.0f, 20.0f, COLOR_BOTON_OSCURO);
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

    // Barra lateral derecha tactil: Sol.Y, Rein., Cieg., Sig., Menu
    C2D_DrawRectSolid(278.0f, 8.0f, 0.35f, 38.0f, 38.0f, COLOR_BOTON_OSCURO);
    dibujarMarco(278.0f, 8.0f, 38.0f, 38.0f, 1.5f, 0.40f, COLOR_BORDE_DORADO);
    dibujarTextoSimple(buferTexto, 282.0f, 19.0f, 0.35f, COLOR_TEXTO_DORADO, "Sol.Y", 0.55f);

    C2D_DrawRectSolid(278.0f, 52.0f, 0.35f, 38.0f, 38.0f, COLOR_BOTON_OSCURO);
    dibujarTextoSimple(buferTexto, 282.0f, 63.0f, 0.35f, COLOR_TEXTO_CLARO, "Rein.", 0.55f);

    C2D_DrawRectSolid(278.0f, 96.0f, 0.35f, 38.0f, 38.0f,
                      (modoCiegas_ != ModoAjedrezACiegas::Normal) ? COLOR_TARJETA_ACTIVA : COLOR_BOTON_OSCURO);
    dibujarTextoSimple(buferTexto, 281.0f, 107.0f, 0.33f, COLOR_TEXTO_CLARO, etiquetaModoCiegas(modoCiegas_), 0.55f);

    C2D_DrawRectSolid(278.0f, 140.0f, 0.35f, 38.0f, 38.0f,
                      retoResueltoActual_ ? COLOR_BOTON_VERDE : COLOR_BOTON_OSCURO);
    if (retoResueltoActual_) dibujarMarco(278.0f, 140.0f, 38.0f, 38.0f, 1.5f, 0.40f, COLOR_BORDE_DORADO);
    dibujarTextoSimple(buferTexto, 284.0f, 151.0f, 0.36f, COLOR_TEXTO_CLARO, "Sig.", 0.55f);

    C2D_DrawRectSolid(278.0f, 184.0f, 0.35f, 38.0f, 38.0f, COLOR_BOTON_OSCURO);
    dibujarTextoSimple(buferTexto, 282.0f, 195.0f, 0.35f, COLOR_TEXTO_CLARO, "Menu", 0.55f);
}

} // namespace Ajedrez3DS
