#include "entrada/GestorDeEntrada.hpp"

#include "nucleo/Constantes.hpp"

#include <cmath>

namespace Ajedrez3DS {

namespace {

constexpr int16_t UMBRAL_CIRCLE_PAD   = 64;
constexpr int     FRAMES_ENTRE_SALTOS = 10;

// Zona de botones tactiles en la barra lateral derecha (320x240, tablero acaba en x=272)
constexpr uint16_t BARRA_TACTIL_X0       = 280;
constexpr uint16_t BARRA_TACTIL_X1       = 314;
constexpr uint16_t BOTON_TINTA_Y0        = 48;
constexpr uint16_t BOTON_TINTA_Y1        = 82;
constexpr uint16_t BOTON_BORRAR_TINTA_Y0 = 96;
constexpr uint16_t BOTON_BORRAR_TINTA_Y1 = 130;
constexpr uint16_t BOTON_PAUSA_Y0        = 144;
constexpr uint16_t BOTON_PAUSA_Y1        = 178;

bool estaDentroDelTableroPixeles(uint16_t x, uint16_t y) {
    return x >= Constantes::MARGEN_TABLERO_X &&
           x < (Constantes::MARGEN_TABLERO_X + Constantes::TAMANO_TABLERO_PX) &&
           y >= Constantes::MARGEN_TABLERO_Y &&
           y < (Constantes::MARGEN_TABLERO_Y + Constantes::TAMANO_TABLERO_PX);
}

} // namespace

EstadoEntrada GestorDeEntrada::actualizar(bool modoTintaFijo) {
    hidScanInput();

    const uint32_t botonesPresionados = hidKeysDown();
    const uint32_t botonesMantenidos  = hidKeysHeld();
    const uint32_t botonesSoltados    = hidKeysUp();
    EstadoEntrada estado;

    // 1. Botones fisicos de Nintendo 3DS
    const bool comboPerfilador = (botonesMantenidos & (KEY_SELECT | KEY_L | KEY_R)) == (KEY_SELECT | KEY_L | KEY_R);
    estado.botonAlternarPerfilador = comboPerfilador && !comboPerfiladorAnterior_;
    comboPerfiladorAnterior_       = comboPerfilador;

    estado.botonConfirmar         = (botonesPresionados & KEY_A) != 0;
    estado.botonCancelar          = (botonesPresionados & KEY_B) != 0;
    estado.botonAlternarInsignias = (botonesPresionados & KEY_X) != 0;
    estado.botonGuardarPartidaSD  = (botonesPresionados & KEY_Y) != 0;
    estado.botonLMantenido        = (botonesMantenidos & KEY_L) != 0 && !comboPerfilador;
    estado.botonRLimpiarTinta     = (botonesPresionados & KEY_R) != 0 && !comboPerfilador;
    estado.botonReiniciarPartida  = (botonesPresionados & KEY_SELECT) != 0 && !comboPerfilador;
    estado.botonSalir             = (botonesPresionados & KEY_START) != 0;

    // 2. Cruceta (D-Pad)
    if (botonesPresionados & KEY_DRIGHT) estado.desplazamientoCursorX =  1;
    if (botonesPresionados & KEY_DLEFT)  estado.desplazamientoCursorX = -1;
    if (botonesPresionados & KEY_DDOWN)  estado.desplazamientoCursorY =  1;
    if (botonesPresionados & KEY_DUP)    estado.desplazamientoCursorY = -1;

    // 3. Circle Pad con repeticion controlada
    circlePosition posicionAnalogo{};
    hidCircleRead(&posicionAnalogo);

    const bool analogoActivo = (posicionAnalogo.dx > UMBRAL_CIRCLE_PAD ||
                                posicionAnalogo.dx < -UMBRAL_CIRCLE_PAD ||
                                posicionAnalogo.dy > UMBRAL_CIRCLE_PAD ||
                                posicionAnalogo.dy < -UMBRAL_CIRCLE_PAD);

    if (analogoActivo) {
        if (contadorRepeticionAnalogo_ == 0) {
            if (posicionAnalogo.dx >  UMBRAL_CIRCLE_PAD) estado.desplazamientoCursorX =  1;
            if (posicionAnalogo.dx < -UMBRAL_CIRCLE_PAD) estado.desplazamientoCursorX = -1;
            if (posicionAnalogo.dy >  UMBRAL_CIRCLE_PAD) estado.desplazamientoCursorY = -1;
            if (posicionAnalogo.dy < -UMBRAL_CIRCLE_PAD) estado.desplazamientoCursorY =  1;
            contadorRepeticionAnalogo_ = FRAMES_ENTRE_SALTOS;
        } else {
            --contadorRepeticionAnalogo_;
        }
    } else {
        contadorRepeticionAnalogo_ = 0;
    }

    // 4. Pantalla tactil continua (stylus)
    estado.toqueNuevo     = (botonesPresionados & KEY_TOUCH) != 0;
    estado.toqueMantenido = (botonesMantenidos & KEY_TOUCH) != 0;
    estado.toqueSoltado   = (botonesSoltados & KEY_TOUCH) != 0;

    if (estado.toqueNuevo || estado.toqueMantenido) {
        touchPosition toque{};
        hidTouchRead(&toque);
        ultimoToqueValidoX_   = toque.px;
        ultimoToqueValidoY_   = toque.py;
        estado.posicionToqueX = toque.px;
        estado.posicionToqueY = toque.py;

        if (estado.toqueNuevo && toque.px >= BARRA_TACTIL_X0 && toque.px <= BARRA_TACTIL_X1) {
            if (toque.py >= BOTON_TINTA_Y0 && toque.py <= BOTON_TINTA_Y1) {
                estado.toqueAlternarModoTinta = true;
            } else if (toque.py >= BOTON_BORRAR_TINTA_Y0 && toque.py <= BOTON_BORRAR_TINTA_Y1) {
                estado.toqueLimpiarTinta = true;
            } else if (toque.py >= BOTON_PAUSA_Y0 && toque.py <= BOTON_PAUSA_Y1) {
                estado.toquePausa = true;
            }
        }

        Casilla casilla = convertirToqueACasilla(toque.px, toque.py);
        if (casilla.esValida()) {
            estado.casillaTocada = casilla;
            if (estado.toqueNuevo) {
                estado.toqueNuevoEnTablero = true;
            }
        }
    } else if (estado.toqueSoltado) {
        estado.posicionToqueX = ultimoToqueValidoX_;
        estado.posicionToqueY = ultimoToqueValidoY_;
        estado.casillaTocada  = convertirToqueACasilla(ultimoToqueValidoX_, ultimoToqueValidoY_);
    }

    // 5. Determinar estado semantico del stylus (Modo Tinta vs Arrastre)
    const bool enModoTinta = modoTintaFijo || estado.botonLMantenido;
    if (enModoTinta) {
        estado.estadoStylus = EstadoStylus::ModoTinta;
    } else if (estado.toqueMantenido) {
        estado.estadoStylus = EstadoStylus::ArrastreSosteniendo;
    } else {
        estado.estadoStylus = EstadoStylus::ArrastreInactivo;
    }

    return estado;
}

void GestorDeEntrada::capturarTrazoTinta(const EstadoEntrada& entrada,
                                         LienzoDeTinta& lienzo,
                                         uint32_t colorTinta) {
    if (entrada.estadoStylus != EstadoStylus::ModoTinta ||
        entrada.toqueAlternarModoTinta ||
        entrada.toqueLimpiarTinta) {
        dibujandoTrazoActivo_ = false;
        return;
    }

    if (entrada.toqueSoltado || !entrada.toqueMantenido) {
        dibujandoTrazoActivo_ = false;
        return;
    }

    if (!estaDentroDelTableroPixeles(entrada.posicionToqueX, entrada.posicionToqueY)) {
        dibujandoTrazoActivo_ = false;
        return;
    }

    const float xActual = static_cast<float>(entrada.posicionToqueX);
    const float yActual = static_cast<float>(entrada.posicionToqueY);

    if (entrada.toqueNuevo || !dibujandoTrazoActivo_) {
        dibujandoTrazoActivo_ = true;
        ultimoPuntoTintaX_    = xActual;
        ultimoPuntoTintaY_    = yActual;
        return;
    }

    const float dx = xActual - ultimoPuntoTintaX_;
    const float dy = yActual - ultimoPuntoTintaY_;
    const float dist2 = (dx * dx) + (dy * dy);
    const float minDist2 = Constantes::DISTANCIA_MINIMA_TRAZO_PX * Constantes::DISTANCIA_MINIMA_TRAZO_PX;

    if (dist2 >= minDist2) {
        lienzo.agregarTrazo(ultimoPuntoTintaX_, ultimoPuntoTintaY_, xActual, yActual, colorTinta);
        ultimoPuntoTintaX_ = xActual;
        ultimoPuntoTintaY_ = yActual;
    }
}

Casilla GestorDeEntrada::convertirToqueACasilla(uint16_t posicionX, uint16_t posicionY) {
    const int xRelativa = static_cast<int>(posicionX) - Constantes::MARGEN_TABLERO_X;
    const int yRelativa = static_cast<int>(posicionY) - Constantes::MARGEN_TABLERO_Y;

    if (xRelativa < 0 || yRelativa < 0 ||
        xRelativa >= Constantes::TAMANO_TABLERO_PX ||
        yRelativa >= Constantes::TAMANO_TABLERO_PX) {
        return Casilla{-1, -1};
    }

    const int8_t columna = static_cast<int8_t>(xRelativa / Constantes::TAMANO_CASILLA_PX);
    const int8_t fila    = static_cast<int8_t>(yRelativa / Constantes::TAMANO_CASILLA_PX);
    return Casilla{fila, columna};
}

TipoPieza GestorDeEntrada::detectarSectorRadialCoronacion(float centroX,
                                                          float centroY,
                                                          uint16_t posicionToqueX,
                                                          uint16_t posicionToqueY) {
    const float dx = static_cast<float>(posicionToqueX) - centroX;
    const float dy = static_cast<float>(posicionToqueY) - centroY;
    const float distancia = std::sqrt((dx * dx) + (dy * dy));

    // Ignorar toques justo en el pivote central (< 16 px) o muy lejos (> 82 px)
    if (distancia < 16.0f || distancia > 82.0f) {
        return TipoPieza::Ninguna;
    }

    // 4 sectores en abanico: Arriba=Dama, Derecha=Caballo, Abajo=Torre, Izquierda=Alfil
    if (std::fabs(dx) > std::fabs(dy)) {
        return (dx > 0.0f) ? TipoPieza::Caballo : TipoPieza::Alfil;
    }
    return (dy < 0.0f) ? TipoPieza::Dama : TipoPieza::Torre;
}

} // namespace Ajedrez3DS
