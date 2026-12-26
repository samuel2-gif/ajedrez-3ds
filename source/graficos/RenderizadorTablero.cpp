#include "graficos/RenderizadorTablero.hpp"

#include "nucleo/Constantes.hpp"

#include <citro2d.h>
#include <cmath>

namespace Ajedrez3DS {

namespace {

// Profundidades Z en citro2d (valores mayores se dibujan encima de valores menores)
constexpr float PROFUNDIDAD_CASILLA      = 0.10f;
constexpr float PROFUNDIDAD_RESALTADO    = 0.25f;
constexpr float PROFUNDIDAD_SOMBRA       = 0.42f;
constexpr float PROFUNDIDAD_PIEZA        = 0.50f;
constexpr float PROFUNDIDAD_COSMETICO    = 0.60f;
constexpr float PROFUNDIDAD_MUTADOR      = 0.70f;
constexpr float PROFUNDIDAD_INSIGNIA     = 0.78f;
constexpr float PROFUNDIDAD_TINTA        = 0.82f;
constexpr float PROFUNDIDAD_PIEZA_ACTIVA = 0.86f;
constexpr float PROFUNDIDAD_RADIAL_VELO  = 0.90f;
constexpr float PROFUNDIDAD_RADIAL_BASE  = 0.93f;
constexpr float PROFUNDIDAD_RADIAL_ICONO = 0.96f;

constexpr float PI_RADIANES = 3.14159265f;

const uint32_t COLOR_ULTIMO_MOVIMIENTO = C2D_Color32(255, 224,  70,  82);
const uint32_t COLOR_VELO_RADIAL       = C2D_Color32( 12,  14,  20, 145);
const uint32_t COLOR_ANILLO_RADIAL     = C2D_Color32(240, 200,  96, 175);
const uint32_t COLOR_SECTOR_NORMAL     = C2D_Color32( 58,  38,  24, 235);
const uint32_t COLOR_SECTOR_ACTIVO     = C2D_Color32(196, 142,  48, 250);
const uint32_t COLOR_BORDE_DORADO      = C2D_Color32(252, 220, 118, 255);
const uint32_t COLOR_CENTRO_RADIAL     = C2D_Color32( 42,  28,  18, 240);

} // namespace

void RenderizadorTablero::calcularCoordenadasCasilla(Casilla casilla,
                                                     float& salidaX,
                                                     float& salidaY,
                                                     bool invertido) {
    const int colVisual  = invertido ? (7 - casilla.columna) : casilla.columna;
    const int filaVisual = invertido ? (7 - casilla.fila)    : casilla.fila;
    salidaX = static_cast<float>(Constantes::MARGEN_TABLERO_X + (colVisual  * Constantes::TAMANO_CASILLA_PX));
    salidaY = static_cast<float>(Constantes::MARGEN_TABLERO_Y + (filaVisual * Constantes::TAMANO_CASILLA_PX));
}

void RenderizadorTablero::calcularCentroSeguroRadial(Casilla casillaCoronacion,
                                                     float& centroX,
                                                     float& centroY,
                                                     bool invertido) {
    float xCasilla = 0.0f;
    float yCasilla = 0.0f;
    calcularCoordenadasCasilla(casillaCoronacion, xCasilla, yCasilla, invertido);

    centroX = xCasilla + (Constantes::TAMANO_CASILLA_PX * 0.5f);
    centroY = yCasilla + (Constantes::TAMANO_CASILLA_PX * 0.5f);

    // Mantener el abanico radial completamente dentro de la pantalla tactil (320x240)
    constexpr float MARGEN_SEGURO = 66.0f;
    if (centroX < MARGEN_SEGURO) centroX = MARGEN_SEGURO;
    if (centroX > (Constantes::ANCHO_PANTALLA_INFERIOR - MARGEN_SEGURO)) {
        centroX = Constantes::ANCHO_PANTALLA_INFERIOR - MARGEN_SEGURO;
    }
    if (centroY < MARGEN_SEGURO) centroY = MARGEN_SEGURO;
    if (centroY > (Constantes::ALTO_PANTALLA_INFERIOR - MARGEN_SEGURO)) {
        centroY = Constantes::ALTO_PANTALLA_INFERIOR - MARGEN_SEGURO;
    }
}

bool RenderizadorTablero::buscarMovimientoLegalEnDestino(Casilla casilla,
                                                         const ListaMovimientos& movimientosLegales,
                                                         bool& esCapturaSalida) {
    for (std::size_t i = 0; i < movimientosLegales.cantidad; ++i) {
        if (movimientosLegales.elementos[i].posicionDestino == casilla) {
            esCapturaSalida = movimientosLegales.elementos[i].esCaptura ||
                              movimientosLegales.elementos[i].esCapturaAlPaso;
            return true;
        }
    }
    esCapturaSalida = false;
    return false;
}

void RenderizadorTablero::dibujar(const Tablero& tablero,
                                  const GestorDeSprites& gestorSprites,
                                  const EstadoVisualTablero& estadoVisual,
                                  const ConfiguracionPartida& configuracion,
                                  const LienzoDeTinta& lienzoDeTinta) const {
    if (!gestorSprites.estaCargado()) {
        return;
    }

    // Optimizacion GPU (citro2d): agrupar el dibujo de las 64 casillas por atlas de textura
    // para reducir de ~200 cambios de textura (texture binds) a ~5 binds por fotograma.

    const bool inv = estadoVisual.tableroInvertido;

    // PASADA 1 (tablero.t3x): las 64 casillas base con tinte RGB opcional
    for (int fila = 0; fila < Constantes::NUMERO_FILAS; ++fila) {
        for (int columna = 0; columna < Constantes::NUMERO_COLUMNAS; ++columna) {
            const Casilla actual{static_cast<int8_t>(fila), static_cast<int8_t>(columna)};
            float posicionX = 0.0f;
            float posicionY = 0.0f;
            calcularCoordenadasCasilla(actual, posicionX, posicionY, inv);
            dibujarCasillaBase(fila, columna, posicionX, posicionY, estadoVisual.paletaActiva, gestorSprites);
        }
    }

    // PASADA 2 (ui_hud.t3x): resaltados de estado + sombras de base bajo piezas visibles
    const bool tieneUiHud = gestorSprites.tieneHojaUiHud();
    C2D_Image sombraBase{};
    if (tieneUiHud) {
        sombraBase = gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::OverlaySombraPieza);
    }

    for (int fila = 0; fila < Constantes::NUMERO_FILAS; ++fila) {
        for (int columna = 0; columna < Constantes::NUMERO_COLUMNAS; ++columna) {
            if (estadoVisual.variantes.nieblaActiva &&
                !estadoVisual.variantes.casillaVisibleNiebla[fila][columna]) {
                continue;
            }
            const Casilla actual{static_cast<int8_t>(fila), static_cast<int8_t>(columna)};
            float posicionX = 0.0f;
            float posicionY = 0.0f;
            calcularCoordenadasCasilla(actual, posicionX, posicionY, inv);

            dibujarResaltadosCasilla(fila, columna, posicionX, posicionY, estadoVisual, gestorSprites);

            if (!tieneUiHud) {
                continue;
            }

            if (estadoVisual.arrastre.activo && estadoVisual.arrastre.casillaOrigen == actual) {
                C2D_DrawImageAt(sombraBase, posicionX, posicionY, PROFUNDIDAD_SOMBRA);
                continue;
            }
            if (estadoVisual.animacion.activa && estadoVisual.animacion.casillaOcultaEnTablero == actual) {
                continue;
            }

            const Pieza& pieza = tablero.obtenerPieza(fila, columna);
            if (!pieza.estaVacia() && !estadoVisual.ocultarPiezasAjedrezACiegas) {
                C2D_DrawImageAt(sombraBase, posicionX, posicionY, PROFUNDIDAD_SOMBRA);
            }
        }
    }

    // PASADA 3 (piezas.t3x): todas las piezas estaticas visibles en una sola tanda de atlas
    if (!estadoVisual.ocultarPiezasAjedrezACiegas) {
        for (int fila = 0; fila < Constantes::NUMERO_FILAS; ++fila) {
            for (int columna = 0; columna < Constantes::NUMERO_COLUMNAS; ++columna) {
                if (estadoVisual.variantes.nieblaActiva &&
                    !estadoVisual.variantes.casillaVisibleNiebla[fila][columna]) {
                    continue;
                }
                const Casilla actual{static_cast<int8_t>(fila), static_cast<int8_t>(columna)};
                if (estadoVisual.arrastre.activo && estadoVisual.arrastre.casillaOrigen == actual) {
                    continue;
                }
                if (estadoVisual.animacion.activa && estadoVisual.animacion.casillaOcultaEnTablero == actual) {
                    continue;
                }

                const Pieza& pieza = tablero.obtenerPieza(fila, columna);
                if (pieza.estaVacia()) {
                    continue;
                }

                float posicionX = 0.0f;
                float posicionY = 0.0f;
                calcularCoordenadasCasilla(actual, posicionX, posicionY, inv);

                C2D_Image imagenPieza = gestorSprites.obtenerImagenPieza(pieza.tipo, pieza.color);
                const float escalaPiezaBase = (imagenPieza.subtex != nullptr && imagenPieza.subtex->width > 0)
                                                  ? (static_cast<float>(Constantes::TAMANO_CASILLA_PX) /
                                                     static_cast<float>(imagenPieza.subtex->width))
                                                  : 1.0f;
                if (pieza.colorTinte != 0xFFFFFFFF) {
                    C2D_ImageTint tinte{};
                    C2D_PlainImageTint(&tinte, pieza.colorTinte, 0.35f);
                    C2D_DrawImageAt(imagenPieza, posicionX, posicionY, PROFUNDIDAD_PIEZA, &tinte,
                                    escalaPiezaBase, escalaPiezaBase);
                } else {
                    C2D_DrawImageAt(imagenPieza, posicionX, posicionY, PROFUNDIDAD_PIEZA, nullptr,
                                    escalaPiezaBase, escalaPiezaBase);
                }
            }
        }
    }

    // PASADA 4A (cosmeticos.t3x): accesorios equipados sobre piezas visibles
    if (gestorSprites.tieneHojaCosmeticos() && !estadoVisual.ocultarPiezasAjedrezACiegas) {
        for (int fila = 0; fila < Constantes::NUMERO_FILAS; ++fila) {
            for (int columna = 0; columna < Constantes::NUMERO_COLUMNAS; ++columna) {
                if (estadoVisual.variantes.nieblaActiva &&
                    !estadoVisual.variantes.casillaVisibleNiebla[fila][columna]) {
                    continue;
                }
                const Casilla actual{static_cast<int8_t>(fila), static_cast<int8_t>(columna)};
                if ((estadoVisual.arrastre.activo && estadoVisual.arrastre.casillaOrigen == actual) ||
                    (estadoVisual.animacion.activa && estadoVisual.animacion.casillaOcultaEnTablero == actual)) {
                    continue;
                }
                const Pieza& pieza = tablero.obtenerPieza(fila, columna);
                if (!pieza.estaVacia() && pieza.idCosmetico != 0) {
                    float posicionX = 0.0f;
                    float posicionY = 0.0f;
                    calcularCoordenadasCasilla(actual, posicionX, posicionY, inv);
                    dibujarCapaCosmetico(pieza, posicionX, posicionY, 1.0f, gestorSprites);
                }
            }
        }
    }

    // PASADA 4B (mutadores.t3x): colina central dedicada, efectos sobre piezas, niebla y efectos globales
    const bool hayMutadores = gestorSprites.tieneHojaMutadores();
    if (estadoVisual.variantes.mostrarColinaCentral) {
        const float tam = static_cast<float>(Constantes::TAMANO_CASILLA_PX);
        if (hayMutadores) {
            // Textura dedicada de casilla de Colina (d4/d5/e4/e5) dibujada en capa base sin tapar piezas
            C2D_Image imgCol = gestorSprites.obtenerImagenMutador(IndiceSpriteMutador::ColinaCasilla);
            const float escX = (imgCol.subtex != nullptr && imgCol.subtex->width > 0)
                                   ? (tam / static_cast<float>(imgCol.subtex->width))
                                   : 1.0f;
            const float escY = (imgCol.subtex != nullptr && imgCol.subtex->height > 0)
                                   ? (tam / static_cast<float>(imgCol.subtex->height))
                                   : 1.0f;
            for (int fila = 3; fila <= 4; ++fila) {
                for (int columna = 3; columna <= 4; ++columna) {
                    float posicionX = 0.0f, posicionY = 0.0f;
                    calcularCoordenadasCasilla(Casilla{static_cast<int8_t>(fila), static_cast<int8_t>(columna)}, posicionX, posicionY, inv);
                    C2D_DrawImageAt(imgCol, posicionX, posicionY, PROFUNDIDAD_CASILLA + 0.04f, nullptr, escX, escY);
                }
            }
        }
    }

    if (hayMutadores && !estadoVisual.ocultarPiezasAjedrezACiegas) {
        for (int fila = 0; fila < Constantes::NUMERO_FILAS; ++fila) {
            for (int columna = 0; columna < Constantes::NUMERO_COLUMNAS; ++columna) {
                if (estadoVisual.variantes.nieblaActiva &&
                    !estadoVisual.variantes.casillaVisibleNiebla[fila][columna]) {
                    continue;
                }
                const Casilla actual{static_cast<int8_t>(fila), static_cast<int8_t>(columna)};
                if ((estadoVisual.arrastre.activo && estadoVisual.arrastre.casillaOrigen == actual) ||
                    (estadoVisual.animacion.activa && estadoVisual.animacion.casillaOcultaEnTablero == actual)) {
                    continue;
                }
                const Pieza& pieza = tablero.obtenerPieza(fila, columna);
                if (!pieza.estaVacia() && pieza.idEfectoMutador != 0) {
                    float posicionX = 0.0f, posicionY = 0.0f;
                    calcularCoordenadasCasilla(actual, posicionX, posicionY, inv);
                    dibujarCapaEfectoMutador(pieza, posicionX, posicionY, 1.0f, gestorSprites);
                }
            }
        }
    }

    dibujarEfectosGlobalesVariantes(estadoVisual.variantes, gestorSprites, inv);

    // PASADA 5 (insignias.t3x + tinta + pieza activa + selector radial)
    dibujarInsigniaAnalisis(estadoVisual, gestorSprites, configuracion);

    // CAPA 5: Trazos libres de tinta y particulas al borrar soplando al microfono
    if (!lienzoDeTinta.estaVacio() || lienzoDeTinta.hayParticulasActivas) {
        dibujarTrazosDeTinta(lienzoDeTinta);
    }

    // Pieza en animacion suave (curva ease-out cubica: 1 - (1 - t)^3, con elevacion y sombra en bots)
    if (estadoVisual.animacion.activa && !estadoVisual.animacion.pieza.estaVacia()) {
        const float u   = estadoVisual.animacion.progresoAnimacion;
        const float inv = 1.0f - u;
        const float factorSuave = 1.0f - (inv * inv * inv);
        const float posX = estadoVisual.animacion.origenX +
                           (estadoVisual.animacion.destinoX - estadoVisual.animacion.origenX) * factorSuave;
        const float posY = estadoVisual.animacion.origenY +
                           (estadoVisual.animacion.destinoY - estadoVisual.animacion.origenY) * factorSuave;

        if (estadoVisual.animacion.elevarConSombra) {
            // Arco parabolico suave que eleva ligeramente la pieza durante el recorrido del bot
            const float elevacion = 4.0f * u * (1.0f - u);
            const float escalaArco = 1.0f + (elevacion * 0.12f);
            const float saltoY     = elevacion * 5.0f;
            if (gestorSprites.tieneHojaUiHud()) {
                C2D_Image sombra = gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::OverlaySombraPieza);
                C2D_DrawImageAt(sombra, posX + 2.0f, posY + 4.0f, PROFUNDIDAD_PIEZA_ACTIVA - 0.01f, nullptr, 1.04f, 1.04f);
            }
            dibujarPiezaConCapas(estadoVisual.animacion.pieza, posX, posY - saltoY, escalaArco, PROFUNDIDAD_PIEZA_ACTIVA, false, gestorSprites);
        } else {
            dibujarPiezaConCapas(estadoVisual.animacion.pieza, posX, posY, 1.0f, PROFUNDIDAD_PIEZA_ACTIVA, true, gestorSprites);
        }
    }

    // Pieza levantada durante arrastrar y soltar (sigue la punta del stylus con sombra)
    if (estadoVisual.arrastre.activo && !estadoVisual.arrastre.pieza.estaVacia()) {
        const float escalaLevantada = 1.15f;
        const float tamanoEscalado  = Constantes::TAMANO_CASILLA_PX * escalaLevantada;
        const float posX = estadoVisual.arrastre.posicionX - (tamanoEscalado * 0.5f);
        const float posY = estadoVisual.arrastre.posicionY - (tamanoEscalado * 0.65f);

        // Sombra proyectada ligeramente desplazada debajo de la pieza levantada
        C2D_Image sombra = gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::OverlaySombraPieza);
        C2D_DrawImageAt(sombra, posX + 2.0f, posY + 6.0f, PROFUNDIDAD_PIEZA_ACTIVA - 0.01f, nullptr, 1.05f, 1.05f);

        dibujarPiezaConCapas(estadoVisual.arrastre.pieza, posX, posY, escalaLevantada, PROFUNDIDAD_PIEZA_ACTIVA, false, gestorSprites);
    }

    // Selector radial tactil de coronacion (cuando el estado sea CoronandoPeon)
    if (estadoVisual.selectorRadial.activo) {
        dibujarSelectorRadialCoronacion(estadoVisual.selectorRadial, gestorSprites);
    }
}

void RenderizadorTablero::dibujarCasillaBase(int fila,
                                             int columna,
                                             float posicionX,
                                             float posicionY,
                                             const PaletaTemaRGB& paleta,
                                             const GestorDeSprites& gestorSprites) const {
    const bool esCasillaClara = ((fila + columna) % 2) == 0;
    C2D_Image imagenCasilla = gestorSprites.obtenerImagenCasilla(esCasillaClara);

    const bool aplicarTinte = esCasillaClara ? paleta.tieneTinteCasillaClara() : paleta.tieneTinteCasillaOscura();
    if (aplicarTinte) {
        C2D_ImageTint tinte{};
        const uint32_t color = esCasillaClara ? paleta.obtenerColorCasillaClara() : paleta.obtenerColorCasillaOscura();
        C2D_PlainImageTint(&tinte, color, 0.55f);
        C2D_DrawImageAt(imagenCasilla, posicionX, posicionY, PROFUNDIDAD_CASILLA, &tinte);
    } else {
        C2D_DrawImageAt(imagenCasilla, posicionX, posicionY, PROFUNDIDAD_CASILLA);
    }
}

void RenderizadorTablero::dibujarResaltadosCasilla(int fila,
                                                   int columna,
                                                   float posicionX,
                                                   float posicionY,
                                                   const EstadoVisualTablero& estadoVisual,
                                                   const GestorDeSprites& gestorSprites) const {
    const Casilla actual{static_cast<int8_t>(fila), static_cast<int8_t>(columna)};
    const float tamano = static_cast<float>(Constantes::TAMANO_CASILLA_PX);

    if (estadoVisual.ultimoMovimiento.esValido() &&
        (actual == estadoVisual.ultimoMovimiento.posicionOrigen ||
         actual == estadoVisual.ultimoMovimiento.posicionDestino)) {
        C2D_DrawRectSolid(posicionX, posicionY, PROFUNDIDAD_RESALTADO, tamano, tamano, COLOR_ULTIMO_MOVIMIENTO);
    }

    if (estadoVisual.casillaReyEnJaque.esValida() && actual == estadoVisual.casillaReyEnJaque) {
        C2D_Image overlayJaque = gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::OverlayJaqueRojo);
        C2D_DrawImageAt(overlayJaque, posicionX, posicionY, PROFUNDIDAD_RESALTADO);
    }

    if (estadoVisual.casillaSeleccionada.esValida() && actual == estadoVisual.casillaSeleccionada) {
        C2D_Image overlaySeleccion = gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::OverlaySeleccionDorada);
        C2D_DrawImageAt(overlaySeleccion, posicionX, posicionY, PROFUNDIDAD_RESALTADO);
    }

    bool esCaptura = false;
    if (buscarMovimientoLegalEnDestino(actual, estadoVisual.movimientosLegalesSeleccionados, esCaptura)) {
        const IndiceSpriteUiHud indiceOverlay = esCaptura
                                                    ? IndiceSpriteUiHud::OverlayCapturaEsquinas
                                                    : IndiceSpriteUiHud::OverlayMovimientoLegal;
        C2D_Image overlayDestino = gestorSprites.obtenerImagenUiHud(indiceOverlay);
        C2D_DrawImageAt(overlayDestino, posicionX, posicionY, PROFUNDIDAD_RESALTADO);
    }

    if (estadoVisual.casillaCursor.esValida() && actual == estadoVisual.casillaCursor) {
        C2D_Image overlayCursor = gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::OverlayBordePunteado);
        C2D_DrawImageAt(overlayCursor, posicionX, posicionY, PROFUNDIDAD_RESALTADO);
    }
}

void RenderizadorTablero::dibujarPiezaConCapas(const Pieza& pieza,
                                               float posicionX,
                                               float posicionY,
                                               float escala,
                                               float profundidadBase,
                                               bool dibujarSombraEnBase,
                                               const GestorDeSprites& gestorSprites) const {
    if (dibujarSombraEnBase) {
        C2D_Image sombra = gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::OverlaySombraPieza);
        C2D_DrawImageAt(sombra, posicionX, posicionY, PROFUNDIDAD_SOMBRA, nullptr, escala, escala);
    }

    C2D_Image imagenPieza = gestorSprites.obtenerImagenPieza(pieza.tipo, pieza.color);
    const float factorBase = (imagenPieza.subtex != nullptr && imagenPieza.subtex->width > 0)
                                 ? (static_cast<float>(Constantes::TAMANO_CASILLA_PX) /
                                    static_cast<float>(imagenPieza.subtex->width))
                                 : 1.0f;
    const float escalaFinal = escala * factorBase;

    if (pieza.colorTinte != 0xFFFFFFFF) {
        C2D_ImageTint tinte{};
        C2D_PlainImageTint(&tinte, pieza.colorTinte, 0.35f);
        C2D_DrawImageAt(imagenPieza, posicionX, posicionY, profundidadBase, &tinte, escalaFinal, escalaFinal);
    } else {
        C2D_DrawImageAt(imagenPieza, posicionX, posicionY, profundidadBase, nullptr, escalaFinal, escalaFinal);
    }

    if (pieza.idCosmetico != 0) {
        dibujarCapaCosmetico(pieza, posicionX, posicionY, escala, gestorSprites);
    }
    if (pieza.idEfectoMutador != 0) {
        dibujarCapaEfectoMutador(pieza, posicionX, posicionY, escala, gestorSprites);
    }
}

void RenderizadorTablero::dibujarCapaCosmetico(const Pieza& pieza,
                                               float posicionX,
                                               float posicionY,
                                               float escala,
                                               const GestorDeSprites& gestorSprites) const {
    if (!gestorSprites.tieneHojaCosmeticos() || pieza.idCosmetico == 0 || pieza.idCosmetico > 8) {
        return;
    }
    const auto indice = static_cast<IndiceSpriteCosmetico>(pieza.idCosmetico - 1);
    C2D_Image accesorio = gestorSprites.obtenerImagenCosmetico(indice);
    // Alineado a la zona superior de la pieza (sombreros/coronas/gafas)
    C2D_DrawImageAt(accesorio, posicionX, posicionY - 3.0f * escala, PROFUNDIDAD_COSMETICO, nullptr, escala * 0.85f, escala * 0.85f);
}

void RenderizadorTablero::dibujarCapaEfectoMutador(const Pieza& pieza,
                                                   float posicionX,
                                                   float posicionY,
                                                   float escala,
                                                   const GestorDeSprites& gestorSprites) const {
    if (!gestorSprites.tieneHojaMutadores() || pieza.idEfectoMutador == 0) {
        return;
    }

    IndiceSpriteMutador sprite = IndiceSpriteMutador::Escudo;
    float offsetX = 0.0f;
    float offsetY = 0.0f;
    float factorEscala = 0.60f * escala;

    if (pieza.idEfectoMutador == 1) {
        sprite  = IndiceSpriteMutador::Escudo;
        offsetX = 11.0f;
        offsetY = 11.0f;
    } else if (pieza.idEfectoMutador == 2) {
        sprite  = IndiceSpriteMutador::Teletransporte;
        offsetX = 12.0f;
        offsetY = 0.0f;
        factorEscala = 0.55f * escala;
    } else {
        return;
    }

    C2D_DrawImageAt(gestorSprites.obtenerImagenMutador(sprite),
                    posicionX + offsetX, posicionY + offsetY, PROFUNDIDAD_MUTADOR,
                    nullptr, factorEscala, factorEscala);
}

void RenderizadorTablero::dibujarEfectosGlobalesVariantes(const EstadoVisualVariantes& variantes,
                                                          const GestorDeSprites& gestorSprites,
                                                          bool invertido) const {
    if (!gestorSprites.tieneHojaMutadores()) {
        return;
    }

    // Destello 3x3 naranja/amarillo + secuencia de 3 frames de explosion en Ajedrez Atomico
    if (variantes.explosionAtomica.activa && variantes.explosionAtomica.casillaCentro.esValida()) {
        const float progreso = static_cast<float>(variantes.explosionAtomica.fotogramaActual) / 18.0f;
        const uint8_t alphaDestello = static_cast<uint8_t>((1.0f - progreso) * 215.0f);
        const uint32_t colDestello  = C2D_Color32(255, 168, 36, alphaDestello);
        const uint32_t colNucleo    = C2D_Color32(255, 240, 130, alphaDestello);
        const float tam = static_cast<float>(Constantes::TAMANO_CASILLA_PX);

        for (int df = -1; df <= 1; ++df) {
            for (int dc = -1; dc <= 1; ++dc) {
                const int nf = variantes.explosionAtomica.casillaCentro.fila + df;
                const int nc = variantes.explosionAtomica.casillaCentro.columna + dc;
                if (nf < 0 || nf >= 8 || nc < 0 || nc >= 8) continue;
                float bx = 0.0f, by = 0.0f;
                calcularCoordenadasCasilla(Casilla{static_cast<int8_t>(nf), static_cast<int8_t>(nc)}, bx, by, invertido);
                C2D_DrawRectSolid(bx, by, PROFUNDIDAD_PIEZA_ACTIVA, tam, tam,
                                  (df == 0 && dc == 0) ? colNucleo : colDestello);
            }
        }

        float x = 0.0f, y = 0.0f;
        calcularCoordenadasCasilla(variantes.explosionAtomica.casillaCentro, x, y, invertido);
        const int fase = variantes.explosionAtomica.fotogramaActual / 6;
        IndiceSpriteMutador frame = IndiceSpriteMutador::Explosion1;
        if (fase == 1) frame = IndiceSpriteMutador::Explosion2;
        else if (fase >= 2) frame = IndiceSpriteMutador::Explosion3;

        // Explosion expandida sobre el area 3x3 (~56x56 px centrada)
        C2D_DrawImageAt(gestorSprites.obtenerImagenMutador(frame),
                        x - 14.0f, y - 14.0f, PROFUNDIDAD_PIEZA_ACTIVA + 0.02f,
                        nullptr, 2.0f, 2.0f);
    }
}

void RenderizadorTablero::dibujarInsigniaAnalisis(const EstadoVisualTablero& estadoVisual,
                                                  const GestorDeSprites& gestorSprites,
                                                  const ConfiguracionPartida& configuracion) const {
    if (!configuracion.puedeMostrarInsigniasCalidad()) {
        return;
    }

    const Movimiento& ultimo = estadoVisual.ultimoMovimiento;
    if (!ultimo.esValido() || ultimo.clasificacion == ClasificacionJugada::Ninguna) {
        return;
    }

    float casillaX = 0.0f;
    float casillaY = 0.0f;
    calcularCoordenadasCasilla(ultimo.posicionDestino, casillaX, casillaY, estadoVisual.tableroInvertido);

    const float insigniaX = casillaX + static_cast<float>(Constantes::TAMANO_CASILLA_PX - Constantes::TAMANO_INSIGNIA_PX) + 2.0f;
    const float insigniaY = casillaY - 2.0f;

    C2D_Image imagenInsignia = gestorSprites.obtenerImagenInsignia(ultimo.clasificacion);
    C2D_DrawImageAt(imagenInsignia, insigniaX, insigniaY, PROFUNDIDAD_INSIGNIA);
}

void RenderizadorTablero::dibujarTrazosDeTinta(const LienzoDeTinta& lienzoDeTinta) const {
    for (std::size_t i = 0; i < lienzoDeTinta.cantidad; ++i) {
        const TrazoTinta& trazo = lienzoDeTinta.trazos[i];
        C2D_DrawLine(trazo.x1, trazo.y1, trazo.color,
                     trazo.x2, trazo.y2, trazo.color,
                     Constantes::GROSOR_TRAZO_TINTA_PX,
                     PROFUNDIDAD_TINTA);
    }

    if (lienzoDeTinta.hayParticulasActivas) {
        for (const auto& p : lienzoDeTinta.particulas) {
            if (p.vida > 0) {
                const float radio = (p.vida > 10) ? 2.5f : 1.5f;
                C2D_DrawCircleSolid(p.posicionX, p.posicionY, PROFUNDIDAD_TINTA + 0.01f, radio, p.color);
            }
        }
    }
}

void RenderizadorTablero::dibujarEspejoTactico3D(const Tablero& tablero,
                                                 const GestorDeSprites& gestorSprites,
                                                 float origenX,
                                                 float origenY,
                                                 float tamanoCasilla,
                                                 float desplazamientoEstereoPx,
                                                 const bool (*mapaAmenazasCache)[8],
                                                 Casilla casillaPistaPrioritaria) {
    if (!gestorSprites.estaCargado()) {
        return;
    }

    const float escalaSprite = tamanoCasilla / static_cast<float>(Constantes::TAMANO_CASILLA_PX);
    const uint32_t colorAuraAmenaza = C2D_Color32(255, 85, 70, 115);
    const uint32_t colorAuraPista   = C2D_Color32(255, 215, 70, 170);

    // Pasada 1: todas las casillas del espejo 3D (tablero.t3x)
    for (int fila = 0; fila < 8; ++fila) {
        for (int col = 0; col < 8; ++col) {
            const float x = origenX + col * tamanoCasilla;
            const float y = origenY + fila * tamanoCasilla;
            const bool clara = ((fila + col) % 2) == 0;
            C2D_Image casillaImg = gestorSprites.obtenerImagenCasilla(clara);
            C2D_DrawImageAt(casillaImg, x, y, 0.30f, nullptr, escalaSprite, escalaSprite);
        }
    }

    // Pasada 2: piezas del espejo 3D usando el mapa de amenazas cacheado (cero recalculo por ojo)
    for (int fila = 0; fila < 8; ++fila) {
        for (int col = 0; col < 8; ++col) {
            const Pieza& pieza = tablero.obtenerPieza(fila, col);
            if (pieza.estaVacia()) {
                continue;
            }

            const float x = origenX + col * tamanoCasilla;
            const float y = origenY + fila * tamanoCasilla;

            bool amenazada = false;
            if (mapaAmenazasCache != nullptr) {
                amenazada = mapaAmenazasCache[fila][col];
            } else {
                const Casilla cas{static_cast<int8_t>(fila), static_cast<int8_t>(col)};
                amenazada = ValidadorReglas::casillaEstaAtacada(
                    tablero, cas, obtenerColorContrario(pieza.color)
                );
            }

            const bool esPistaPrioritaria = casillaPistaPrioritaria.esValida() &&
                                            casillaPistaPrioritaria.fila == fila &&
                                            casillaPistaPrioritaria.columna == col;

            float offsetX3D = 0.0f;
            float offsetY3D = 0.0f;
            float escalaPieza = escalaSprite;
            float zPieza = 0.50f;
            if (esPistaPrioritaria) {
                C2D_DrawRectSolid(x, y, 0.42f, tamanoCasilla, tamanoCasilla, colorAuraPista);
                offsetX3D   = desplazamientoEstereoPx * 1.45f;
                offsetY3D   = -3.0f;
                escalaPieza = escalaSprite * 1.18f;
                zPieza      = 0.74f;
            } else if (amenazada) {
                C2D_DrawRectSolid(x, y, 0.40f, tamanoCasilla, tamanoCasilla, colorAuraAmenaza);
                offsetX3D   = desplazamientoEstereoPx;
                offsetY3D   = -2.0f;
                escalaPieza = escalaSprite * 1.12f;
                zPieza      = 0.65f;
            }

            C2D_Image piezaImg = gestorSprites.obtenerImagenPieza(pieza.tipo, pieza.color);
            const float factorImg = (piezaImg.subtex != nullptr && piezaImg.subtex->width > 0)
                                        ? (static_cast<float>(Constantes::TAMANO_CASILLA_PX) /
                                           static_cast<float>(piezaImg.subtex->width))
                                        : 1.0f;
            C2D_DrawImageAt(piezaImg, x + offsetX3D, y + offsetY3D, zPieza,
                            nullptr, escalaPieza * factorImg, escalaPieza * factorImg);
        }
    }
}

void RenderizadorTablero::dibujarSelectorRadialCoronacion(const EstadoSelectorRadial& radial,
                                                          const GestorDeSprites& gestorSprites) const {
    // Velo semitransparente para enfocar la atencion en el menu radial
    C2D_DrawRectSolid(0.0f, 0.0f, PROFUNDIDAD_RADIAL_VELO,
                      static_cast<float>(Constantes::ANCHO_PANTALLA_INFERIOR),
                      static_cast<float>(Constantes::ALTO_PANTALLA_INFERIOR),
                      COLOR_VELO_RADIAL);

    const float escala = (radial.escalaApertura < 0.05f) ? 0.05f : radial.escalaApertura;
    const float radio  = Constantes::RADIO_SELECTOR_RADIAL_PX * escala;

    // Ligero giro de apertura estilo Phantom Hourglass (de -35 grados hasta 0)
    const float giroApertura = (1.0f - escala) * (-0.60f);

    // Anillo conector y pivote central
    C2D_DrawCircleSolid(radial.centroX, radial.centroY, PROFUNDIDAD_RADIAL_BASE - 0.01f, radio, C2D_Color32(30, 22, 16, 120));
    C2D_DrawCircleSolid(radial.centroX, radial.centroY, PROFUNDIDAD_RADIAL_BASE, 14.0f * escala, COLOR_CENTRO_RADIAL);

    // 4 sectores en abanico: Arriba=Dama, Derecha=Caballo, Abajo=Torre, Izquierda=Alfil
    constexpr float ANGULOS_BASE[4] = {
        -PI_RADIANES * 0.5f, // Arriba (Dama)
        0.0f,                // Derecha (Caballo)
        PI_RADIANES * 0.5f,  // Abajo (Torre)
        PI_RADIANES          // Izquierda (Alfil)
    };
    constexpr IndiceSpriteUiHud ICONOS_RADIAL[4] = {
        IndiceSpriteUiHud::BotonCoronacionDama,
        IndiceSpriteUiHud::BotonCoronacionCaballo,
        IndiceSpriteUiHud::BotonCoronacionTorre,
        IndiceSpriteUiHud::BotonCoronacionAlfil
    };

    for (int i = 0; i < 4; ++i) {
        const float angulo = ANGULOS_BASE[i] + giroApertura;
        const float sx = radial.centroX + std::cos(angulo) * radio;
        const float sy = radial.centroY + std::sin(angulo) * radio;
        const bool seleccionado = (i == radial.sectorSeleccionado);

        // Linea radial desde el centro hacia el sector
        C2D_DrawLine(radial.centroX, radial.centroY, COLOR_ANILLO_RADIAL,
                     sx, sy, COLOR_ANILLO_RADIAL,
                     seleccionado ? 3.0f : 1.5f,
                     PROFUNDIDAD_RADIAL_BASE);

        // Medallon circular del sector
        const float radioMedallon = (seleccionado ? 22.0f : 19.0f) * escala;
        C2D_DrawCircleSolid(sx, sy, PROFUNDIDAD_RADIAL_BASE + 0.01f, radioMedallon + 2.0f,
                            seleccionado ? COLOR_BORDE_DORADO : COLOR_ANILLO_RADIAL);
        C2D_DrawCircleSolid(sx, sy, PROFUNDIDAD_RADIAL_BASE + 0.02f, radioMedallon,
                            seleccionado ? COLOR_SECTOR_ACTIVO : COLOR_SECTOR_NORMAL);

        // Icono de pieza de coronacion escalado con el abanico
        const float escalaIcono = (seleccionado ? 0.90f : 0.78f) * escala;
        const float tamanoIcono = 36.0f * escalaIcono;
        C2D_Image imagenIcono   = gestorSprites.obtenerImagenUiHud(ICONOS_RADIAL[i]);
        C2D_DrawImageAt(imagenIcono,
                        sx - (tamanoIcono * 0.5f),
                        sy - (tamanoIcono * 0.5f),
                        PROFUNDIDAD_RADIAL_ICONO,
                        nullptr,
                        escalaIcono,
                        escalaIcono);
    }
}

} // namespace Ajedrez3DS
