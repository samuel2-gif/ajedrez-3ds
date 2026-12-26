#include "graficos/InterfazPantallas.hpp"

#include "nucleo/Constantes.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace Ajedrez3DS {

namespace {

const uint32_t COLOR_FONDO_SUPERIOR   = C2D_Color32( 22,  25,  33, 255);
const uint32_t COLOR_FONDO_INFERIOR   = C2D_Color32( 18,  20,  27, 255);
const uint32_t COLOR_PANEL_TARJETA    = C2D_Color32( 34,  39,  51, 255);
const uint32_t COLOR_PANEL_RELOJ_ACT  = C2D_Color32( 62,  52,  34, 255);
const uint32_t COLOR_PANEL_RELOJ_INA  = C2D_Color32( 28,  32,  42, 255);
const uint32_t COLOR_MARCO_MADERA     = C2D_Color32( 92,  62,  42, 255);
const uint32_t COLOR_TEXTO_PRINCIPAL  = C2D_Color32(242, 240, 232, 255);
const uint32_t COLOR_TEXTO_SECUNDARIO = C2D_Color32(175, 185, 200, 255);
const uint32_t COLOR_TEXTO_ACENTO     = C2D_Color32(245, 200,  85, 255);
const uint32_t COLOR_TEXTO_ALERTA     = C2D_Color32(255, 130, 120, 255); // Rojo coral claro de alto contraste
const uint32_t COLOR_FONDO_ALERTA     = C2D_Color32( 18,  12,  10, 210);
const uint32_t COLOR_SOMBRA_TEXTO     = C2D_Color32(  0,   0,   0, 176); // 0xB0000000 sombra paralela 1 px
const uint32_t COLOR_TEXTO_OSCURO     = C2D_Color32( 46,  28,  16, 255);
const uint32_t COLOR_VELO_MODAL       = C2D_Color32( 10,  12,  16, 175);
const uint32_t COLOR_BOTON_MODAL      = C2D_Color32( 74,  48,  30, 245);
const uint32_t COLOR_BOTON_ACTIVO     = C2D_Color32(128,  84,  42, 255);
const uint32_t COLOR_BORDE_DORADO     = C2D_Color32(248, 212, 102, 255);
const uint32_t COLOR_TINTA_ACTIVA     = C2D_Color32(198, 138,  42, 255);
const uint32_t COLOR_BOTON_LATERAL    = C2D_Color32( 44,  50,  64, 240);

constexpr float MODAL_FIN_X         = 28.0f;
constexpr float MODAL_FIN_Y         = 18.0f;
constexpr float MODAL_FIN_ANCHO     = 264.0f;
constexpr float MODAL_FIN_ALTO      = 204.0f;
constexpr float BOTON_FIN_X         = 56.0f;
constexpr float BOTON_FIN_ANCHO     = 208.0f;
constexpr float BOTON_FIN_ALTO      = 24.0f;
constexpr float BOTON_FIN_Y_INICIAL = 98.0f;
constexpr float BOTON_FIN_PASO_Y    = 28.0f;

const char* describirEstadoPartida(EstadoPartida estado) {
    switch (estado) {
        case EstadoPartida::EnCurso:               return "En curso";
        case EstadoPartida::Jaque:                 return "JAQUE!";
        case EstadoPartida::JaqueMateBlancasGanan: return "JAQUE MATE - Blancas";
        case EstadoPartida::JaqueMateNegrasGanan:  return "JAQUE MATE - Negras";
        case EstadoPartida::TablasAhogado:         return "TABLAS (Ahogado)";
        case EstadoPartida::TablasAcuerdo:         return "TABLAS (Acuerdo)";
        default:                                   return "";
    }
}

void formatearTiempoMMSS(int segundosTotales, char* salida, std::size_t tamano) {
    if (segundosTotales < 0) {
        std::snprintf(salida, tamano, "Libre");
        return;
    }
    const int minutos  = segundosTotales / 60;
    const int segundos = segundosTotales % 60;
    std::snprintf(salida, tamano, "%02d:%02d", minutos, segundos);
}

void dibujarContornoRectangulo(float x, float y, float ancho, float alto, float grosor, float z, uint32_t color) {
    C2D_DrawRectSolid(x, y, z, ancho, grosor, color);
    C2D_DrawRectSolid(x, y + alto - grosor, z, ancho, grosor, color);
    C2D_DrawRectSolid(x, y, z, grosor, alto, color);
    C2D_DrawRectSolid(x + ancho - grosor, y, z, grosor, alto, color);
}

} // namespace

InterfazPantallas::~InterfazPantallas() {
    finalizar();
}

bool InterfazPantallas::inicializar() {
    pantallaSuperior_        = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    pantallaSuperiorDerecha_ = C2D_CreateScreenTarget(GFX_TOP, GFX_RIGHT);
    pantallaInferior_        = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    buferTextoDinamico_      = C2D_TextBufNew(Constantes::TAMANO_BUFER_TEXTO_C2D);
    buferTextoEstatico_      = C2D_TextBufNew(1024);

    if (pantallaSuperior_ == nullptr ||
        pantallaSuperiorDerecha_ == nullptr ||
        pantallaInferior_ == nullptr ||
        buferTextoDinamico_ == nullptr ||
        buferTextoEstatico_ == nullptr) {
        return false;
    }

    inicializarTextosEstaticos();
    return true;
}

void InterfazPantallas::inicializarTextosEstaticos() {
    auto preparar = [this](C2D_Text& destino, const char* cadena) {
        C2D_TextParse(&destino, buferTextoEstatico_, cadena);
        C2D_TextOptimize(&destino);
    };

    const char* titulosModo[5] = {
        "AJEDREZ 3DS - Pass & Play",
        "AJEDREZ 3DS - Vs. Bot",
        "AJEDREZ 3DS - Arcade",
        "AJEDREZ 3DS - Lichess",
        "AJEDREZ 3DS - Local UDS"
    };
    for (int i = 0; i < 5; ++i) {
        preparar(textoTitulosModo_[i], titulosModo[i]);
    }
    preparar(textoNew3DS_,          "New 3DS (804MHz)");
    preparar(textoOld3DS_,          "Old 3DS (268MHz)");
    preparar(textoHistorialTitulo_, "Historial (UCI)");
    preparar(textoSinJugadas_,      "Sin jugadas aun.");
    preparar(textoHistorialOculto_, "Oculto (Niebla)");

    const char* glifos[8] = {"Mover", "Cancelar", "Insignias", "Guardar PGN", "Tinta", "Borrar", "Reiniciar", "Pausa"};
    for (int i = 0; i < 8; ++i) {
        preparar(textoGlifos_[i], glifos[i]);
    }

    const char* laterales[3] = {"Tinta", "Borrar", "Pausa"};
    for (int i = 0; i < 3; ++i) {
        preparar(textoLaterales_[i], laterales[i]);
    }

    for (int i = 0; i < 8; ++i) {
        char filaTxt[2] = {static_cast<char>('8' - i), '\0'};
        char colTxt[2]  = {static_cast<char>('a' + i), '\0'};
        preparar(textoCoordenadasFila_[i], filaTxt);
        preparar(textoCoordenadasColumna_[i], colTxt);
    }

    preparar(textoFinTituloMate_,   "JAQUE MATE");
    preparar(textoFinTituloTablas_, "TABLAS");
    const char* botonesFin[4] = {"Revancha", "Analizar partida", "Guardar PGN", "Menu principal"};
    for (int i = 0; i < 4; ++i) {
        preparar(textoFinBotones_[i], botonesFin[i]);
    }
}

void InterfazPantallas::finalizar() {
    if (buferTextoDinamico_ != nullptr) {
        C2D_TextBufDelete(buferTextoDinamico_);
        buferTextoDinamico_ = nullptr;
    }
    if (buferTextoEstatico_ != nullptr) {
        C2D_TextBufDelete(buferTextoEstatico_);
        buferTextoEstatico_ = nullptr;
    }
    pantallaSuperior_        = nullptr;
    pantallaSuperiorDerecha_ = nullptr;
    pantallaInferior_        = nullptr;
}

void InterfazPantallas::dibujarTexto(float posicionX,
                                     float posicionY,
                                     float escala,
                                     uint32_t color,
                                     const char* texto,
                                     float profundidadZ) {
    if (buferTextoDinamico_ == nullptr || texto == nullptr || texto[0] == '\0') {
        return;
    }
    const float x = std::floor(posicionX);
    const float y = std::floor(posicionY);
    C2D_Text textoC2D{};
    C2D_TextParse(&textoC2D, buferTextoDinamico_, texto);
    C2D_TextOptimize(&textoC2D);
    if (color != COLOR_TEXTO_OSCURO) {
        C2D_DrawText(&textoC2D, C2D_WithColor, x + 1.0f, y + 1.0f, profundidadZ - 0.002f, escala, escala, COLOR_SOMBRA_TEXTO);
    }
    C2D_DrawText(&textoC2D, C2D_WithColor, x, y, profundidadZ, escala, escala, color);
}

void InterfazPantallas::dibujarPanelNineSlice(float posicionX,
                                              float posicionY,
                                              float ancho,
                                              float alto,
                                              float profundidadZ,
                                              const GestorDeSprites& gestorSprites) {
    if (!gestorSprites.tieneHojaUiHud()) {
        C2D_DrawRectSolid(posicionX, posicionY, profundidadZ, ancho, alto, COLOR_MARCO_MADERA);
        return;
    }

    constexpr float TAMANO_BLOQUE = 16.0f;
    const float anchoCentro = (ancho > TAMANO_BLOQUE * 2.0f) ? (ancho - TAMANO_BLOQUE * 2.0f) : 1.0f;
    const float altoCentro  = (alto  > TAMANO_BLOQUE * 2.0f) ? (alto  - TAMANO_BLOQUE * 2.0f) : 1.0f;
    const float escalaX     = anchoCentro / TAMANO_BLOQUE;
    const float escalaY     = altoCentro / TAMANO_BLOQUE;

    C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::PanelSuperiorIzquierdo),
                    posicionX, posicionY, profundidadZ);
    C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::PanelSuperiorDerecho),
                    posicionX + ancho - TAMANO_BLOQUE, posicionY, profundidadZ);
    C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::PanelInferiorIzquierdo),
                    posicionX, posicionY + alto - TAMANO_BLOQUE, profundidadZ);
    C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::PanelInferiorDerecho),
                    posicionX + ancho - TAMANO_BLOQUE, posicionY + alto - TAMANO_BLOQUE, profundidadZ);

    C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::PanelSuperiorCentro),
                    posicionX + TAMANO_BLOQUE, posicionY, profundidadZ, nullptr, escalaX, 1.0f);
    C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::PanelInferiorCentro),
                    posicionX + TAMANO_BLOQUE, posicionY + alto - TAMANO_BLOQUE, profundidadZ, nullptr, escalaX, 1.0f);
    C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::PanelMedioIzquierdo),
                    posicionX, posicionY + TAMANO_BLOQUE, profundidadZ, nullptr, 1.0f, escalaY);
    C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::PanelMedioDerecho),
                    posicionX + ancho - TAMANO_BLOQUE, posicionY + TAMANO_BLOQUE, profundidadZ, nullptr, 1.0f, escalaY);
    C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::PanelMedioCentro),
                    posicionX + TAMANO_BLOQUE, posicionY + TAMANO_BLOQUE, profundidadZ, nullptr, escalaX, escalaY);
}

AccionModalFinPartida InterfazPantallas::detectarAccionFinPartidaEnToque(uint16_t posicionX, uint16_t posicionY) {
    constexpr AccionModalFinPartida ACCIONES[4] = {
        AccionModalFinPartida::Revancha,
        AccionModalFinPartida::AnalizarPartida,
        AccionModalFinPartida::GuardarPGN,
        AccionModalFinPartida::Reiniciar
    };

    for (int i = 0; i < 4; ++i) {
        const float y0 = BOTON_FIN_Y_INICIAL + i * BOTON_FIN_PASO_Y;
        if (posicionX >= BOTON_FIN_X && posicionX <= (BOTON_FIN_X + BOTON_FIN_ANCHO) &&
            posicionY >= y0 && posicionY <= (y0 + BOTON_FIN_ALTO)) {
            return ACCIONES[i];
        }
    }
    return AccionModalFinPartida::Ninguna;
}

void InterfazPantallas::iniciarFotogramaEscena() {
    C2D_TextBufClear(buferTextoDinamico_);
    C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
}

void InterfazPantallas::comenzarPantallaSuperior() {
    C2D_TargetClear(pantallaSuperior_, COLOR_FONDO_SUPERIOR);
    C2D_SceneBegin(pantallaSuperior_);
}

void InterfazPantallas::comenzarPantallaSuperiorDerecha() {
    C2D_TargetClear(pantallaSuperiorDerecha_, COLOR_FONDO_SUPERIOR);
    C2D_SceneBegin(pantallaSuperiorDerecha_);
}

void InterfazPantallas::comenzarPantallaInferior() {
    C2D_TargetClear(pantallaInferior_, COLOR_FONDO_INFERIOR);
    C2D_SceneBegin(pantallaInferior_);
}

void InterfazPantallas::finalizarFotogramaEscena() {
    C3D_FrameEnd(0);
}

void InterfazPantallas::actualizarMetricasPerfilador() {
    const uint64_t ahoraMs = osGetTime();
    if (tiempoAnteriorMs_ != 0 && ahoraMs > tiempoAnteriorMs_) {
        const float dtMs = static_cast<float>(ahoraMs - tiempoAnteriorMs_);
        const float fpsInstantaneo = (dtMs > 0.1f) ? (1000.0f / dtMs) : 60.0f;
        // Promedio movil exponencial ligero (cero asignaciones)
        fpsPromedio_ = (fpsPromedio_ * 0.90f) + (fpsInstantaneo * 0.10f);
    }
    tiempoAnteriorMs_    = ahoraMs;
    tiempoCpuMs_         = C3D_GetProcessingTime();
    tiempoGpuMs_         = C3D_GetDrawingTime();
    linearRamLibreBytes_ = linearSpaceFree();
}

void InterfazPantallas::dibujarMicroPerfilador() {
    // Barra compacta semitransparente en el borde superior de la pantalla superior (400x240)
    const float maxMs = (tiempoCpuMs_ > tiempoGpuMs_) ? tiempoCpuMs_ : tiempoGpuMs_;
    const bool dentroPresupuesto = (maxMs <= 16.67f);
    const uint32_t colorIndicador = dentroPresupuesto
                                        ? C2D_Color32( 76, 224, 108, 255)
                                        : C2D_Color32(246,  72,  72, 255);

    C2D_DrawRectSolid(4.0f, 2.0f, 0.985f, 392.0f, 15.0f, C2D_Color32(8, 10, 14, 210));
    C2D_DrawRectSolid(8.0f, 5.0f, 0.990f, 9.0f, 9.0f, colorIndicador);

    char textoPerfilador[96];
    const float linearMB = static_cast<float>(linearRamLibreBytes_) / (1024.0f * 1024.0f);
    if (linearMB >= 1.0f) {
        std::snprintf(textoPerfilador, sizeof(textoPerfilador),
                      "%.1f FPS | CPU %.2fms | GPU %.2fms | Lin %.1f MB | %s",
                      fpsPromedio_, tiempoCpuMs_, tiempoGpuMs_, linearMB,
                      dentroPresupuesto ? "OK" : ">16.67");
    } else {
        const unsigned linearKB = static_cast<unsigned>(linearRamLibreBytes_ / 1024U);
        std::snprintf(textoPerfilador, sizeof(textoPerfilador),
                      "%.1f FPS | CPU %.2fms | GPU %.2fms | Lin %u KB | %s",
                      fpsPromedio_, tiempoCpuMs_, tiempoGpuMs_, linearKB,
                      dentroPresupuesto ? "OK" : ">16.67");
    }
    dibujarTexto(22.0f, 3.0f, 0.36f, COLOR_TEXTO_PRINCIPAL, textoPerfilador, 0.995f);
}

void InterfazPantallas::dibujarEscenaPartidaSuperior(const Tablero& tablero,
                                                     const HistorialPartida& historial,
                                                     const GestorDeSprites& gestorSprites,
                                                     const ConfiguracionPartida& configuracion,
                                                     const InformacionHUD& informacionHud) {
    dibujarPantallaSuperior(tablero, historial, gestorSprites, configuracion, informacionHud);
}

void InterfazPantallas::dibujarEscenaPartidaInferior(const Tablero& tablero,
                                                     const GestorDeSprites& gestorSprites,
                                                     const EstadoVisualTablero& estadoVisual,
                                                     const ConfiguracionPartida& configuracion,
                                                     const InformacionHUD& informacionHud,
                                                     const EstadoModalesUI& estadoModales,
                                                     const LienzoDeTinta& lienzoDeTinta) {
    dibujarPantallaInferior(tablero, gestorSprites, estadoVisual, configuracion, informacionHud, estadoModales, lienzoDeTinta);
}

void InterfazPantallas::renderizarFotograma(const Tablero& tablero,
                                            const HistorialPartida& historial,
                                            const GestorDeSprites& gestorSprites,
                                            const EstadoVisualTablero& estadoVisual,
                                            const ConfiguracionPartida& configuracion,
                                            const InformacionHUD& informacionHud,
                                            const EstadoModalesUI& estadoModales,
                                            const LienzoDeTinta& lienzoDeTinta) {
    C2D_TextBufClear(buferTextoDinamico_);

    C3D_FrameBegin(C3D_FRAME_SYNCDRAW);

    dibujarPantallaSuperior(tablero, historial, gestorSprites, configuracion, informacionHud);
    dibujarPantallaInferior(tablero, gestorSprites, estadoVisual, configuracion, informacionHud, estadoModales, lienzoDeTinta);

    C3D_FrameEnd(0);
}

void InterfazPantallas::dibujarBarraControlesConGlifos(const GestorDeSprites& gestorSprites, bool modoLichess) {
    if (!gestorSprites.tieneHojaUiHud()) {
        return;
    }

    const float filaY1    = 190.0f;
    const float textoY1   = 191.0f;
    const float filaY2    = 210.0f;
    const float textoY2   = 211.0f;
    const float zIcono    = 0.85f;
    const float escalaTxt = 0.42f;

    auto dibujarGlifoTexto = [&](const C2D_Text& txt, float tx, float ty) {
        const float ix = std::floor(tx);
        const float iy = std::floor(ty);
        C2D_DrawText(&txt, C2D_WithColor, ix + 1.0f, iy + 1.0f, 0.898f, escalaTxt, escalaTxt, COLOR_SOMBRA_TEXTO);
        C2D_DrawText(&txt, C2D_WithColor, ix, iy, 0.90f, escalaTxt, escalaTxt, COLOR_TEXTO_PRINCIPAL);
    };

    if (modoLichess) {
        // En Lichess se ocultan X (Insignias) y SELECT (Reiniciar) que no aplican online
        float x = 18.0f;
        C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::BotonA), x, filaY1, zIcono);
        dibujarGlifoTexto(textoGlifos_[0], x + 18.0f, textoY1);

        x = 136.0f;
        C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::BotonB), x, filaY1, zIcono);
        dibujarGlifoTexto(textoGlifos_[1], x + 18.0f, textoY1);

        x = 258.0f;
        C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::BotonY), x, filaY1, zIcono);
        dibujarGlifoTexto(textoGlifos_[3], x + 18.0f, textoY1);

        x = 18.0f;
        C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::BotonL), x, filaY2, zIcono);
        dibujarGlifoTexto(textoGlifos_[4], x + 26.0f, textoY2);

        x = 136.0f;
        C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::BotonR), x, filaY2, zIcono);
        dibujarGlifoTexto(textoGlifos_[5], x + 26.0f, textoY2);

        x = 258.0f;
        C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::BotonStart), x, filaY2, zIcono);
        dibujarGlifoTexto(textoGlifos_[7], x + 26.0f, textoY2);
        return;
    }

    // Fila 1 de glifos fisicos: A, B, X, Y (textos pre-parseados en buferTextoEstatico_)
    float x = 18.0f;
    C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::BotonA), x, filaY1, zIcono);
    dibujarGlifoTexto(textoGlifos_[0], x + 18.0f, textoY1);

    x += 82.0f;
    C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::BotonB), x, filaY1, zIcono);
    dibujarGlifoTexto(textoGlifos_[1], x + 18.0f, textoY1);

    x += 92.0f;
    C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::BotonX), x, filaY1, zIcono);
    dibujarGlifoTexto(textoGlifos_[2], x + 18.0f, textoY1);

    x += 96.0f;
    C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::BotonY), x, filaY1, zIcono);
    dibujarGlifoTexto(textoGlifos_[3], x + 18.0f, textoY1);

    // Fila 2 de glifos fisicos: L, R, SELECT, START
    x = 18.0f;
    C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::BotonL), x, filaY2, zIcono);
    dibujarGlifoTexto(textoGlifos_[4], x + 26.0f, textoY2);

    x += 82.0f;
    C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::BotonR), x, filaY2, zIcono);
    dibujarGlifoTexto(textoGlifos_[5], x + 26.0f, textoY2);

    x += 92.0f;
    C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::BotonSelect), x, filaY2, zIcono);
    dibujarGlifoTexto(textoGlifos_[6], x + 26.0f, textoY2);

    x += 96.0f;
    C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::BotonStart), x, filaY2, zIcono);
    dibujarGlifoTexto(textoGlifos_[7], x + 26.0f, textoY2);
}

void InterfazPantallas::dibujarPantallaSuperior(const Tablero& tablero,
                                                const HistorialPartida& historial,
                                                const GestorDeSprites& gestorSprites,
                                                const ConfiguracionPartida& configuracion,
                                                const InformacionHUD& informacionHud) {
    C2D_TargetClear(pantallaSuperior_, COLOR_FONDO_SUPERIOR);
    C2D_SceneBegin(pantallaSuperior_);

    // Encabezado superior y paneles (estilo decorativo dorado/madera en Modo Arcade)
    const bool esArcade = configuracion.tieneMutadoresActivos() ||
                          (informacionHud.modoCabecera == ModoCabeceraHUD::Arcade);

    if (esArcade) {
        dibujarPanelSuperiorDecorado(0.0f, 0.0f, 400.0f, 240.0f, 0.02f, gestorSprites);
        dibujarCabeceraTitulo(6.0f, 3.0f, 388.0f, 32.0f, 0.12f, gestorSprites);

        // Determinar nombre e icono especifico de la variante Arcade activa (v1.0: Colina, Horda, Atomico)
        const char* nombreArcade = "ARCADE - MUTADORES";
        IndiceSpriteMutador iconoArcade = IndiceSpriteMutador::ReyDeLaColina;
        if (configuracion.modoReyDeLaColina)       { nombreArcade = "ARCADE - REY DE LA COLINA"; iconoArcade = IndiceSpriteMutador::ReyDeLaColina; }
        else if (configuracion.modoHorda)          { nombreArcade = "ARCADE - HORDA";            iconoArcade = IndiceSpriteMutador::Horda; }
        else if (configuracion.modoAjedrezAtomico) { nombreArcade = "ARCADE - AJEDREZ ATOMICO";  iconoArcade = IndiceSpriteMutador::Bomba; }

        if (gestorSprites.tieneHojaMutadores()) {
            C2D_Image ico = gestorSprites.obtenerImagenMutador(iconoArcade);
            const float esc = (ico.subtex != nullptr && ico.subtex->width > 0)
                                  ? (22.0f / static_cast<float>(ico.subtex->width))
                                  : 0.75f;
            C2D_DrawImageAt(ico, 16.0f, 8.0f, 0.85f, nullptr, esc, esc);
        }
        dibujarTexto(44.0f, 9.0f, 0.56f, COLOR_TEXTO_ACENTO, nombreArcade, 0.90f);
    } else {
        C2D_DrawRectSolid(0.0f, 0.0f, 0.1f, 400.0f, 34.0f, COLOR_PANEL_TARJETA);
        const std::size_t idxTitulo = static_cast<std::size_t>(informacionHud.modoCabecera) < 5
                                          ? static_cast<std::size_t>(informacionHud.modoCabecera)
                                          : 0;
        C2D_DrawText(&textoTitulosModo_[idxTitulo], C2D_WithColor, 15.0f, 8.0f, 0.898f, 0.62f, 0.62f, COLOR_SOMBRA_TEXTO);
        C2D_DrawText(&textoTitulosModo_[idxTitulo], C2D_WithColor, 14.0f, 7.0f, 0.90f, 0.62f, 0.62f, COLOR_TEXTO_ACENTO);
        const C2D_Text& txtConsola = informacionHud.esNew3DS ? textoNew3DS_ : textoOld3DS_;
        C2D_DrawText(&txtConsola, C2D_WithColor, 265.0f, 10.0f, 0.898f, 0.45f, 0.45f, COLOR_SOMBRA_TEXTO);
        C2D_DrawText(&txtConsola, C2D_WithColor, 264.0f, 9.0f, 0.90f, 0.45f, 0.45f, COLOR_TEXTO_SECUNDARIO);
    }

    // Panel izquierdo: relojes de bando, estado y Fair Play
    if (esArcade) {
        dibujarTarjetaInfo(12.0f, 40.0f, 200.0f, 122.0f, 0.10f, gestorSprites);
    } else {
        C2D_DrawRectSolid(12.0f, 42.0f, 0.1f, 200.0f, 120.0f, COLOR_PANEL_TARJETA);
    }

    const bool turnoBlancas = (tablero.obtenerTurnoActual() == ColorPieza::Blancas);

    // Relojes de Blancas y Negras lado a lado
    C2D_DrawRectSolid(18.0f, 48.0f, 0.2f, 90.0f, 34.0f, turnoBlancas ? COLOR_PANEL_RELOJ_ACT : COLOR_PANEL_RELOJ_INA);
    C2D_DrawRectSolid(114.0f, 48.0f, 0.2f, 92.0f, 34.0f, !turnoBlancas ? COLOR_PANEL_RELOJ_ACT : COLOR_PANEL_RELOJ_INA);
    if (turnoBlancas) {
        dibujarContornoRectangulo(18.0f, 48.0f, 90.0f, 34.0f, 1.5f, 0.3f, COLOR_BORDE_DORADO);
    } else {
        dibujarContornoRectangulo(114.0f, 48.0f, 92.0f, 34.0f, 1.5f, 0.3f, COLOR_BORDE_DORADO);
    }

    char tiempoBlancas[16];
    char tiempoNegras[16];
    formatearTiempoMMSS(informacionHud.segundosBlancas, tiempoBlancas, sizeof(tiempoBlancas));
    formatearTiempoMMSS(informacionHud.segundosNegras, tiempoNegras, sizeof(tiempoNegras));

    const float escalaNombreReloj = informacionHud.esPartidaLichess ? 0.38f : 0.42f;
    dibujarTexto(22.0f, 49.0f, escalaNombreReloj, COLOR_TEXTO_SECUNDARIO, informacionHud.nombreBlancas);
    dibujarTexto(118.0f, 49.0f, escalaNombreReloj, COLOR_TEXTO_SECUNDARIO, informacionHud.nombreNegras);
    if (gestorSprites.tieneHojaUiHud()) {
        C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::IconoReloj), 22.0f, 64.0f, 0.8f, nullptr, 0.85f, 0.85f);
        C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::IconoReloj), 118.0f, 64.0f, 0.8f, nullptr, 0.85f, 0.85f);
    }
    dibujarTexto(38.0f, 62.0f, 0.56f, turnoBlancas ? COLOR_TEXTO_ACENTO : COLOR_TEXTO_PRINCIPAL, tiempoBlancas);
    dibujarTexto(134.0f, 62.0f, 0.56f, !turnoBlancas ? COLOR_TEXTO_ACENTO : COLOR_TEXTO_PRINCIPAL, tiempoNegras);

    // Estado de la partida (con pildora oscura de alto contraste en JAQUE / MATE)
    const bool esAlerta = (informacionHud.estadoPartida == EstadoPartida::Jaque ||
                           informacionHud.estadoPartida == EstadoPartida::JaqueMateBlancasGanan ||
                           informacionHud.estadoPartida == EstadoPartida::JaqueMateNegrasGanan);
    if (esAlerta) {
        C2D_DrawRectSolid(18.0f, 86.0f, 0.30f, 188.0f, 20.0f, COLOR_FONDO_ALERTA);
    }
    dibujarTexto(22.0f, 87.0f, 0.48f, esAlerta ? COLOR_TEXTO_ALERTA : COLOR_TEXTO_PRINCIPAL,
                 describirEstadoPartida(informacionHud.estadoPartida));

    if (informacionHud.esPartidaLichess) {
        // Zonas verticales separadas sin solapamiento dentro del panel izquierdo (x=12..212, y=106..160)
        if (informacionHud.lineaTuLichess != nullptr && informacionHud.lineaTuLichess[0] != '\0') {
            dibujarTexto(20.0f, 106.0f, 0.40f, COLOR_TEXTO_ACENTO, informacionHud.lineaTuLichess);
        }
        if (informacionHud.lineaRivalLichess != nullptr && informacionHud.lineaRivalLichess[0] != '\0') {
            dibujarTexto(20.0f, 124.0f, 0.40f, COLOR_TEXTO_PRINCIPAL, informacionHud.lineaRivalLichess);
        }
        char lineaJugadas[64];
        std::snprintf(lineaJugadas, sizeof(lineaJugadas), "Turno #%d | Jug: %u",
                      tablero.obtenerNumeroTurnoCompleto(),
                      static_cast<unsigned>(historial.obtenerCantidadJugadas()));
        dibujarTexto(20.0f, 143.0f, 0.39f, COLOR_TEXTO_SECUNDARIO, lineaJugadas);
    } else {
        char lineaJugadas[64];
        std::snprintf(lineaJugadas, sizeof(lineaJugadas), "Turno #%d | Jug: %u",
                      tablero.obtenerNumeroTurnoCompleto(),
                      static_cast<unsigned>(historial.obtenerCantidadJugadas()));
        dibujarTexto(20.0f, 110.0f, 0.45f, COLOR_TEXTO_SECUNDARIO, lineaJugadas);

        // Fair Play / Modo Tinta
        if (gestorSprites.tieneHojaUiHud()) {
            C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::IconoCandadoFairPlay), 18.0f, 134.0f, 0.8f);
        }
        const char* estadoAnalisis = configuracion.esPartidaEnLinea
                                         ? "Online: Fair Play"
                                         : (informacionHud.modoTintaActivo
                                                ? "Modo Tinta: ACTIVO"
                                                : (configuracion.puedeMostrarInsigniasCalidad()
                                                       ? "Insignias: ACTIVAS"
                                                       : "Insignias: Apagadas"));
        dibujarTexto(38.0f, 135.0f, 0.45f, COLOR_TEXTO_ACENTO, estadoAnalisis);
    }

    // Retrato del Bot (foto personalizada de SD o modelo generico de personajes.t3x)
    if (informacionHud.mostrarRetratoBot) {
        if (informacionHud.retratoOponentePersonalizado != nullptr &&
            informacionHud.retratoOponentePersonalizado->tex != nullptr) {
            C2D_DrawImageAt(*informacionHud.retratoOponentePersonalizado, 174.0f, 124.0f, 0.85f, nullptr, 0.50f, 0.50f);
        } else if (gestorSprites.tieneHojaPersonajes()) {
            C2D_DrawImageAt(gestorSprites.obtenerImagenPersonaje(informacionHud.avatarBot),
                            174.0f, 124.0f, 0.85f, nullptr, 0.66f, 0.66f);
        }
    }

    // Panel derecho: historial UCI (oculto durante pantalla de privacidad de Niebla de Guerra)
    if (esArcade) {
        dibujarTarjetaInfo(222.0f, 40.0f, 166.0f, 122.0f, 0.10f, gestorSprites);
    } else {
        C2D_DrawRectSolid(224.0f, 42.0f, 0.1f, 164.0f, 120.0f, COLOR_PANEL_TARJETA);
    }
    C2D_DrawText(&textoHistorialTitulo_, C2D_WithColor, 235.0f, 48.0f, 0.898f, 0.52f, 0.52f, COLOR_SOMBRA_TEXTO);
    C2D_DrawText(&textoHistorialTitulo_, C2D_WithColor, 234.0f, 47.0f, 0.90f, 0.52f, 0.52f, COLOR_TEXTO_ACENTO);

    const auto& listaMovimientos = historial.obtenerMovimientos();
    if (informacionHud.ocultarHistorialPrivacidad) {
        C2D_DrawText(&textoHistorialOculto_, C2D_WithColor, 234.0f, 76.0f, 0.90f, 0.46f, 0.46f, COLOR_TEXTO_SECUNDARIO);
    } else if (listaMovimientos.empty()) {
        C2D_DrawText(&textoSinJugadas_, C2D_WithColor, 234.0f, 76.0f, 0.90f, 0.46f, 0.46f, COLOR_TEXTO_SECUNDARIO);
    } else {
        const std::size_t totalPares = (listaMovimientos.size() + 1) / 2;
        const std::size_t parInicial = (totalPares > 5) ? (totalPares - 5) : 0;
        float posY = 69.0f;

        for (std::size_t par = parInicial; par < totalPares; ++par) {
            const std::size_t indiceBlanca = par * 2;
            const std::size_t indiceNegra  = indiceBlanca + 1;
            char textoBlanca[6];
            char textoNegra[6];
            listaMovimientos[indiceBlanca].escribirFormatoUCI(textoBlanca);
            if (indiceNegra < listaMovimientos.size()) {
                listaMovimientos[indiceNegra].escribirFormatoUCI(textoNegra);
            } else {
                textoNegra[0] = '.'; textoNegra[1] = '.'; textoNegra[2] = '.'; textoNegra[3] = '\0';
            }

            char lineaPar[64];
            std::snprintf(lineaPar, sizeof(lineaPar), "%u. %s %s",
                          static_cast<unsigned>(par + 1),
                          textoBlanca,
                          textoNegra);
            dibujarTexto(234.0f, posY, 0.46f, COLOR_TEXTO_PRINCIPAL, lineaPar);
            posY += 18.0f;
        }
    }

    // Panel inferior: mensaje de estado + 2 filas limpias de glifos fisicos de 3DS
    const bool esMensajeError = (informacionHud.mensajeEstado != nullptr &&
                                 std::strncmp(informacionHud.mensajeEstado, "Error", 5) == 0);
    if (esMensajeError) {
        // Recuadro oscuro semitransparente de alto contraste con word-wrap (hasta 3 lineas)
        // para que ningun error HTTP 400 / Lichess se recorte fuera de los 400 px
        C2D_DrawRectSolid(12.0f, 166.0f, 0.80f, 376.0f, 66.0f, C2D_Color32(54, 16, 18, 238));
        dibujarContornoRectangulo(12.0f, 166.0f, 376.0f, 66.0f, 1.5f, 0.84f, COLOR_TEXTO_ALERTA);
        dibujarTextoEnvuelto(buferTextoDinamico_, 20.0f, 172.0f, 360.0f, 0.42f,
                             COLOR_TEXTO_PRINCIPAL, informacionHud.mensajeEstado, 3, 17.0f, 0.92f);
    } else {
        if (esArcade) {
            dibujarTarjetaInfo(12.0f, 166.0f, 376.0f, 66.0f, 0.10f, gestorSprites);
        } else {
            C2D_DrawRectSolid(12.0f, 168.0f, 0.1f, 376.0f, 64.0f, COLOR_PANEL_TARJETA);
        }
        if (informacionHud.mensajeEstado != nullptr && informacionHud.mensajeEstado[0] != '\0') {
            dibujarTextoEnvuelto(buferTextoDinamico_, 20.0f, 169.0f, 360.0f, 0.40f,
                                 COLOR_TEXTO_PRINCIPAL, informacionHud.mensajeEstado, 1, 15.0f, 0.90f);
        }
        dibujarBarraControlesConGlifos(gestorSprites, informacionHud.esPartidaLichess);
    }
}

void InterfazPantallas::dibujarBarraLateralTinta(const GestorDeSprites& gestorSprites,
                                                 bool modoTintaActivo,
                                                 const LienzoDeTinta& lienzoDeTinta) {
    // Boton 1 (x=280..314, y=48..82): Alternar Modo Tinta con icono Stylus
    const uint32_t fondoTinta = modoTintaActivo ? COLOR_TINTA_ACTIVA : COLOR_BOTON_LATERAL;
    C2D_DrawRectSolid(280.0f, 48.0f, 0.30f, 34.0f, 34.0f, fondoTinta);
    dibujarContornoRectangulo(280.0f, 48.0f, 34.0f, 34.0f, 1.5f, 0.35f,
                              modoTintaActivo ? COLOR_BORDE_DORADO : COLOR_MARCO_MADERA);
    if (gestorSprites.tieneHojaUiHud()) {
        C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::BotonStylus), 289.0f, 54.0f, 0.40f);
    }
    C2D_DrawText(&textoLaterales_[0], C2D_WithColor, 283.0f, 70.0f, 0.45f, 0.30f, 0.30f, COLOR_TEXTO_PRINCIPAL);

    // Boton 2 (x=280..314, y=96..130): Papelera / Limpiar trazos de tinta
    const bool hayTinta = !lienzoDeTinta.estaVacio();
    C2D_DrawRectSolid(280.0f, 96.0f, 0.30f, 34.0f, 34.0f, hayTinta ? COLOR_BOTON_MODAL : COLOR_BOTON_LATERAL);
    dibujarContornoRectangulo(280.0f, 96.0f, 34.0f, 34.0f, 1.5f, 0.35f,
                              hayTinta ? COLOR_TEXTO_ALERTA : COLOR_MARCO_MADERA);

    // Icono vectorial minimalista de papelera (cero textura extra en VRAM)
    const uint32_t colorPapelera = hayTinta ? COLOR_TEXTO_PRINCIPAL : COLOR_TEXTO_SECUNDARIO;
    C2D_DrawRectSolid(291.0f, 102.0f, 0.40f, 12.0f, 2.0f, colorPapelera);
    C2D_DrawRectSolid(294.0f, 100.0f, 0.40f, 6.0f, 2.0f, colorPapelera);
    dibujarContornoRectangulo(292.0f, 105.0f, 10.0f, 10.0f, 1.5f, 0.40f, colorPapelera);
    C2D_DrawText(&textoLaterales_[1], C2D_WithColor, 282.0f, 118.0f, 0.45f, 0.29f, 0.29f, colorPapelera);

    // Boton 3 (x=280..314, y=144..178): Pausa tactil con IconoPausa de ui_hud.t3x
    C2D_DrawRectSolid(280.0f, 144.0f, 0.30f, 34.0f, 34.0f, COLOR_BOTON_LATERAL);
    dibujarContornoRectangulo(280.0f, 144.0f, 34.0f, 34.0f, 1.5f, 0.35f, COLOR_MARCO_MADERA);
    if (gestorSprites.tieneHojaUiHud()) {
        C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::IconoPausa), 289.0f, 149.0f, 0.40f);
    }
    C2D_DrawText(&textoLaterales_[2], C2D_WithColor, 283.0f, 166.0f, 0.45f, 0.29f, 0.29f, COLOR_TEXTO_PRINCIPAL);
}

void InterfazPantallas::dibujarModalFinPartida(const GestorDeSprites& gestorSprites,
                                              const InformacionHUD& informacionHud,
                                              int indiceSeleccionado) {
    C2D_DrawRectSolid(0.0f, 0.0f, 0.91f, 320.0f, 240.0f, COLOR_VELO_MODAL);
    dibujarPanelNineSlice(MODAL_FIN_X, MODAL_FIN_Y, MODAL_FIN_ANCHO, MODAL_FIN_ALTO, 0.92f, gestorSprites);
    dibujarCajaInterior(MODAL_FIN_X + 10.0f, MODAL_FIN_Y + 10.0f, MODAL_FIN_ANCHO - 20.0f, MODAL_FIN_ALTO - 20.0f, 0.93f);

    const EstadoPartida estadoPartida = informacionHud.estadoPartida;
    const bool gananBlancas = (estadoPartida == EstadoPartida::JaqueMateBlancasGanan);
    const bool gananNegras  = (estadoPartida == EstadoPartida::JaqueMateNegrasGanan);
    const bool esVictoriaONoTablas = (gananBlancas || gananNegras);

    const char* tituloPrincipal = "TABLAS";
    uint32_t    colorTitulo     = COLOR_TEXTO_ACENTO;
    ClasificacionJugada iconoResultado = ClasificacionJugada::Libro;

    if (esVictoriaONoTablas) {
        if (informacionHud.colorJugadorHumano != ColorPieza::Ninguno) {
            const bool ganoHumano = (gananBlancas && informacionHud.colorJugadorHumano == ColorPieza::Blancas) ||
                                    (gananNegras  && informacionHud.colorJugadorHumano == ColorPieza::Negras);
            tituloPrincipal = ganoHumano ? "VICTORIA!" : "DERROTA";
            colorTitulo     = ganoHumano ? COLOR_TEXTO_ACENTO : COLOR_TEXTO_ALERTA;
            iconoResultado  = ganoHumano ? ClasificacionJugada::Mejor : ClasificacionJugada::ErrorGarrafal;
        } else {
            tituloPrincipal = "JAQUE MATE";
            colorTitulo     = COLOR_TEXTO_ACENTO;
            iconoResultado  = ClasificacionJugada::Mejor;
        }
    }

    // Icono del resultado + Titulo grande centrado con sombra
    if (gestorSprites.estaCargado()) {
        C2D_Image imgRes = gestorSprites.obtenerImagenInsignia(iconoResultado);
        if (imgRes.subtex != nullptr && imgRes.subtex->width > 0) {
            const float esc = 22.0f / static_cast<float>(imgRes.subtex->width);
            C2D_DrawImageAt(imgRes, 68.0f, 34.0f, 0.96f, nullptr, esc, esc);
        }
    }
    dibujarTexto(98.0f, 34.0f, 0.68f, colorTitulo, tituloPrincipal, 0.96f);

    // Subtitulo + resumen rapido de jugadas
    char resumenTxt[64];
    std::snprintf(resumenTxt, sizeof(resumenTxt), "%s  (%u jug.)",
                  describirEstadoPartida(estadoPartida),
                  static_cast<unsigned>(informacionHud.totalJugadas));
    dibujarTexto(48.0f, 64.0f, 0.43f, COLOR_TEXTO_PRINCIPAL, resumenTxt, 0.96f);
    dibujarDivisorDorado(48.0f, 82.0f, 224.0f, 8.0f, 0.95f, gestorSprites);

    constexpr const char* ETIQUETAS_FIN[4] = {
        "Revancha",
        "Analizar partida",
        "Guardar PGN",
        "Menu principal"
    };

    for (int i = 0; i < 4; ++i) {
        const float by    = BOTON_FIN_Y_INICIAL + i * BOTON_FIN_PASO_Y;
        const bool activo = (i == indiceSeleccionado);
        const IndiceSpriteUiHud texBtn = (i == 0 && activo)
                                             ? IndiceSpriteUiHud::UiBotonVerde
                                             : (activo ? IndiceSpriteUiHud::UiBotonActivo : IndiceSpriteUiHud::UiBotonOscuro);
        dibujarBotonTexturizado(BOTON_FIN_X, by, BOTON_FIN_ANCHO, BOTON_FIN_ALTO, 0.95f, texBtn, gestorSprites);
        dibujarTexto(BOTON_FIN_X + 34.0f, by + 4.0f, 0.48f,
                     activo ? COLOR_TEXTO_ACENTO : COLOR_TEXTO_PRINCIPAL,
                     ETIQUETAS_FIN[i], 0.98f);
    }
}

void InterfazPantallas::dibujarPantallaInferior(const Tablero& tablero,
                                                const GestorDeSprites& gestorSprites,
                                                const EstadoVisualTablero& estadoVisual,
                                                const ConfiguracionPartida& configuracion,
                                                const InformacionHUD& informacionHud,
                                                const EstadoModalesUI& estadoModales,
                                                const LienzoDeTinta& lienzoDeTinta) {
    C2D_TargetClear(pantallaInferior_, COLOR_FONDO_INFERIOR);
    C2D_SceneBegin(pantallaInferior_);

    // Marco exterior de madera alrededor del tablero de 224x224 px (centrado en 48, 8)
    const float marcoX      = static_cast<float>(Constantes::MARGEN_TABLERO_X - 3);
    const float marcoY      = static_cast<float>(Constantes::MARGEN_TABLERO_Y - 3);
    const float marcoTamano = static_cast<float>(Constantes::TAMANO_TABLERO_PX + 6);
    C2D_DrawRectSolid(marcoX, marcoY, 0.05f, marcoTamano, marcoTamano, COLOR_MARCO_MADERA);

    // Tablero 8x8 + trazos de tinta + animacion/arrastre + selector radial tactil
    renderizadorTablero_.dibujar(tablero, gestorSprites, estadoVisual, configuracion, lienzoDeTinta);

    // Coordenadas de filas (8..1 o 1..8 si invertido) y columnas (a..h o h..a si invertido)
    for (int fila = 0; fila < 8; ++fila) {
        const int idxCoord = estadoVisual.tableroInvertido ? (7 - fila) : fila;
        const float y = static_cast<float>(Constantes::MARGEN_TABLERO_Y + fila * Constantes::TAMANO_CASILLA_PX + 8);
        C2D_DrawText(&textoCoordenadasFila_[idxCoord], C2D_WithColor, 34.0f, y, 0.90f, 0.36f, 0.36f, COLOR_TEXTO_SECUNDARIO);
    }

    for (int columna = 0; columna < 8; ++columna) {
        const int idxCoord = estadoVisual.tableroInvertido ? (7 - columna) : columna;
        const float x = static_cast<float>(Constantes::MARGEN_TABLERO_X + columna * Constantes::TAMANO_CASILLA_PX + 11);
        C2D_DrawText(&textoCoordenadasColumna_[idxCoord], C2D_WithColor, x, 0.0f, 0.90f, 0.28f, 0.28f, COLOR_TEXTO_SECUNDARIO);
        C2D_DrawText(&textoCoordenadasColumna_[idxCoord], C2D_WithColor, x, 230.0f, 0.90f, 0.28f, 0.28f, COLOR_TEXTO_SECUNDARIO);
    }

    // Barra lateral derecha de notas/tinta con stylus
    dibujarBarraLateralTinta(gestorSprites, informacionHud.modoTintaActivo, lienzoDeTinta);

    // Modal Nine-Slice de fin de partida
    if (estadoModales.mostrarModalFinPartida) {
        dibujarModalFinPartida(gestorSprites, informacionHud, estadoModales.indiceFinPartidaSeleccionado);
    }
}

void InterfazPantallas::dibujarCajaInterior(float posicionX,
                                            float posicionY,
                                            float ancho,
                                            float alto,
                                            float profundidadZ,
                                            uint32_t colorFondo,
                                            uint32_t colorBorde) {
    const uint32_t fondo = (colorFondo != 0) ? colorFondo : C2D_Color32(18, 20, 26, 232);
    const uint32_t borde = (colorBorde != 0) ? colorBorde : C2D_Color32(168, 134, 72, 165);
    C2D_DrawRectSolid(posicionX, posicionY, profundidadZ, ancho, alto, fondo);
    dibujarContornoRectangulo(posicionX, posicionY, ancho, alto, 1.0f, profundidadZ + 0.005f, borde);
}

void InterfazPantallas::dibujarBotonTexturizado(float posicionX,
                                                float posicionY,
                                                float ancho,
                                                float alto,
                                                float profundidadZ,
                                                IndiceSpriteUiHud textura,
                                                const GestorDeSprites& gestorSprites) {
    if (gestorSprites.tieneHojaUiHud()) {
        C2D_Image img = gestorSprites.obtenerImagenUiHud(textura);
        if (img.subtex != nullptr && img.subtex->width > 0 && img.subtex->height > 0) {
            const float escX = ancho / static_cast<float>(img.subtex->width);
            const float escY = alto / static_cast<float>(img.subtex->height);
            C2D_DrawImageAt(img, std::floor(posicionX), std::floor(posicionY), profundidadZ, nullptr, escX, escY);
            return;
        }
    }
    C2D_DrawRectSolid(posicionX, posicionY, profundidadZ, ancho, alto, C2D_Color32(52, 42, 34, 240));
}

void InterfazPantallas::dibujarBarraProgresoTexturizada(float posicionX,
                                                        float posicionY,
                                                        float ancho,
                                                        float alto,
                                                        float fraccionCeroAUno,
                                                        float profundidadZ,
                                                        const GestorDeSprites& gestorSprites) {
    float frac = fraccionCeroAUno;
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;

    dibujarBotonTexturizado(posicionX, posicionY, ancho, alto, profundidadZ, IndiceSpriteUiHud::UiBarraRiel, gestorSprites);
    const float anchoInterior = (ancho - 6.0f) * frac;
    if (anchoInterior >= 2.0f) {
        dibujarBotonTexturizado(posicionX + 3.0f, posicionY + 2.0f, anchoInterior, alto - 4.0f,
                                profundidadZ + 0.02f, IndiceSpriteUiHud::UiBarraRelleno, gestorSprites);
    }
}

void InterfazPantallas::dibujarPanelSuperiorDecorado(float posicionX, float posicionY, float ancho, float alto,
                                                     float profundidadZ, const GestorDeSprites& gestorSprites) {
    dibujarBotonTexturizado(posicionX, posicionY, ancho, alto, profundidadZ,
                            IndiceSpriteUiHud::UiPanelSuperior, gestorSprites);
}

void InterfazPantallas::dibujarCabeceraTitulo(float posicionX, float posicionY, float ancho, float alto,
                                              float profundidadZ, const GestorDeSprites& gestorSprites) {
    dibujarBotonTexturizado(posicionX, posicionY, ancho, alto, profundidadZ,
                            IndiceSpriteUiHud::UiCabeceraTitulo, gestorSprites);
}

void InterfazPantallas::dibujarTarjetaInfo(float posicionX, float posicionY, float ancho, float alto,
                                           float profundidadZ, const GestorDeSprites& gestorSprites) {
    dibujarBotonTexturizado(posicionX, posicionY, ancho, alto, profundidadZ,
                            IndiceSpriteUiHud::UiTarjetaInfo, gestorSprites);
}

void InterfazPantallas::dibujarDivisorDorado(float posicionX, float posicionY, float ancho, float alto,
                                             float profundidadZ, const GestorDeSprites& gestorSprites) {
    dibujarBotonTexturizado(posicionX, posicionY, ancho, alto, profundidadZ,
                            IndiceSpriteUiHud::UiDivisorDorado, gestorSprites);
}

float InterfazPantallas::dibujarTextoEnvuelto(C2D_TextBuf buferTexto,
                                              float posicionX,
                                              float posicionY,
                                              float anchoMaximo,
                                              float escala,
                                              uint32_t color,
                                              const char* texto,
                                              int maxLineas,
                                              float interlineado,
                                              float profundidadZ) {
    if (buferTexto == nullptr || texto == nullptr || texto[0] == '\0' || anchoMaximo <= 8.0f) {
        return posicionY;
    }

    const float ix = std::floor(posicionX);
    float yActual  = std::floor(posicionY);
    const float pasoY = (interlineado > 0.0f) ? interlineado : std::ceil(escala * 34.0f + 2.0f);
    const uint32_t colorSombra = C2D_Color32(0, 0, 0, 185);

    const char* cursor = texto;
    int lineasDibujadas = 0;

    while (*cursor != '\0' && lineasDibujadas < maxLineas) {
        while (*cursor == ' ') ++cursor;
        if (*cursor == '\0') break;

        char linea[128];
        std::size_t lenLinea = 0;
        linea[0] = '\0';

        while (*cursor != '\0') {
            if (*cursor == '\n') {
                ++cursor;
                break;
            }
            const char* iniPalabra = cursor;
            while (*cursor != '\0' && *cursor != ' ' && *cursor != '\n') ++cursor;
            const std::size_t lenPalabra = static_cast<std::size_t>(cursor - iniPalabra);

            char candidato[128];
            std::size_t posCand = lenLinea;
            if (lenLinea > 0) {
                if (lenLinea + 1 + lenPalabra >= sizeof(candidato)) {
                    cursor = iniPalabra;
                    break;
                }
                std::memcpy(candidato, linea, lenLinea);
                candidato[posCand++] = ' ';
                std::memcpy(candidato + posCand, iniPalabra, lenPalabra);
                posCand += lenPalabra;
            } else {
                const std::size_t copiar = (lenPalabra < sizeof(candidato) - 1) ? lenPalabra : (sizeof(candidato) - 1);
                std::memcpy(candidato, iniPalabra, copiar);
                posCand = copiar;
            }
            candidato[posCand] = '\0';

            C2D_Text tmpTxt{};
            C2D_TextParse(&tmpTxt, buferTexto, candidato);
            float wCand = 0.0f, hCand = 0.0f;
            C2D_TextGetDimensions(&tmpTxt, escala, escala, &wCand, &hCand);

            if (wCand <= anchoMaximo || lenLinea == 0) {
                std::memcpy(linea, candidato, posCand + 1);
                lenLinea = posCand;
                while (*cursor == ' ') ++cursor;
            } else {
                cursor = iniPalabra;
                break;
            }
        }

        if (lenLinea > 0) {
            C2D_Text textoC2D{};
            C2D_TextParse(&textoC2D, buferTexto, linea);
            C2D_TextOptimize(&textoC2D);
            C2D_DrawText(&textoC2D, C2D_WithColor, ix + 1.0f, yActual + 1.0f, profundidadZ - 0.002f,
                         escala, escala, colorSombra);
            C2D_DrawText(&textoC2D, C2D_WithColor, ix, yActual, profundidadZ, escala, escala, color);
            yActual += pasoY;
            ++lineasDibujadas;
        }
    }

    return yActual;
}

} // namespace Ajedrez3DS
