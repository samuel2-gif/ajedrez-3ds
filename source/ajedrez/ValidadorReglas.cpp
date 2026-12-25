#include "ajedrez/ValidadorReglas.hpp"

namespace Ajedrez3DS {

namespace {

constexpr int DIRECCIONES_TORRE[4][2] = {
    {-1, 0}, {1, 0}, {0, -1}, {0, 1}
};

constexpr int DIRECCIONES_ALFIL[4][2] = {
    {-1, -1}, {-1, 1}, {1, -1}, {1, 1}
};

constexpr int DIRECCIONES_DAMA[8][2] = {
    {-1, 0}, {1, 0}, {0, -1}, {0, 1},
    {-1, -1}, {-1, 1}, {1, -1}, {1, 1}
};

constexpr int SALTOS_CABALLO[8][2] = {
    {-2, -1}, {-2, 1}, {-1, -2}, {-1, 2},
    {1, -2},  {1, 2},  {2, -1},  {2, 1}
};

bool estaDentroDelTablero(int fila, int columna) {
    return fila >= 0 && fila < 8 && columna >= 0 && columna < 8;
}

} // namespace

bool ValidadorReglas::casillaEstaAtacada(const Tablero& tablero,
                                         Casilla casilla,
                                         ColorPieza bandoAtacante) {
    if (!casilla.esValida()) {
        return false;
    }

    // 1. Ataques de peones enemigos
    // Los peones blancos avanzan hacia fila 0 (-1), asi que atacan desde fila + 1.
    // Los peones negros avanzan hacia fila 7 (+1), asi que atacan desde fila - 1.
    int filaOrigenPeon = (bandoAtacante == ColorPieza::Blancas)
                             ? (casilla.fila + 1)
                             : (casilla.fila - 1);
    for (int desplazamientoColumna : {-1, 1}) {
        int colOrigenPeon = casilla.columna + desplazamientoColumna;
        if (estaDentroDelTablero(filaOrigenPeon, colOrigenPeon)) {
            const Pieza& pieza = tablero.obtenerPieza(filaOrigenPeon, colOrigenPeon);
            if (pieza.color == bandoAtacante && pieza.tipo == TipoPieza::Peon) {
                return true;
            }
        }
    }

    // 2. Ataques de caballos enemigos
    for (const auto& salto : SALTOS_CABALLO) {
        int fila = casilla.fila + salto[0];
        int col  = casilla.columna + salto[1];
        if (estaDentroDelTablero(fila, col)) {
            const Pieza& pieza = tablero.obtenerPieza(fila, col);
            if (pieza.color == bandoAtacante && pieza.tipo == TipoPieza::Caballo) {
                return true;
            }
        }
    }

    // 3. Ataques en lineas rectas (Torre o Dama)
    for (const auto& dir : DIRECCIONES_TORRE) {
        int fila = casilla.fila + dir[0];
        int col  = casilla.columna + dir[1];
        while (estaDentroDelTablero(fila, col)) {
            const Pieza& pieza = tablero.obtenerPieza(fila, col);
            if (!pieza.estaVacia()) {
                if (pieza.color == bandoAtacante &&
                    (pieza.tipo == TipoPieza::Torre || pieza.tipo == TipoPieza::Dama)) {
                    return true;
                }
                break;
            }
            fila += dir[0];
            col  += dir[1];
        }
    }

    // 4. Ataques en diagonales (Alfil o Dama)
    for (const auto& dir : DIRECCIONES_ALFIL) {
        int fila = casilla.fila + dir[0];
        int col  = casilla.columna + dir[1];
        while (estaDentroDelTablero(fila, col)) {
            const Pieza& pieza = tablero.obtenerPieza(fila, col);
            if (!pieza.estaVacia()) {
                if (pieza.color == bandoAtacante &&
                    (pieza.tipo == TipoPieza::Alfil || pieza.tipo == TipoPieza::Dama)) {
                    return true;
                }
                break;
            }
            fila += dir[0];
            col  += dir[1];
        }
    }

    // 5. Ataques del rey enemigo (casillas adyacentes)
    for (const auto& dir : DIRECCIONES_DAMA) {
        int fila = casilla.fila + dir[0];
        int col  = casilla.columna + dir[1];
        if (estaDentroDelTablero(fila, col)) {
            const Pieza& pieza = tablero.obtenerPieza(fila, col);
            if (pieza.color == bandoAtacante && pieza.tipo == TipoPieza::Rey) {
                return true;
            }
        }
    }

    return false;
}

bool ValidadorReglas::reyEstaEnJaque(const Tablero& tablero, ColorPieza colorRey) {
    Casilla posicionRey = tablero.encontrarRey(colorRey);
    if (!posicionRey.esValida()) {
        return false;
    }
    return casillaEstaAtacada(tablero, posicionRey, obtenerColorContrario(colorRey));
}

void ValidadorReglas::agregarSiNoDejaEnJaque(const Tablero& tablero,
                                             const Movimiento& candidato,
                                             ColorPieza colorPropio,
                                             ListaMovimientos& salida) {
    // Copia ligera en pila (~600 bytes) para simular el movimiento sin usar heap
    Tablero tableroSimulado = tablero;
    tableroSimulado.aplicarMovimiento(candidato);
    if (!reyEstaEnJaque(tableroSimulado, colorPropio)) {
        salida.agregar(candidato);
    }
}

void ValidadorReglas::generarMovimientosPeon(const Tablero& tablero,
                                             Casilla origen,
                                             ColorPieza color,
                                             ListaMovimientos& salida) {
    const int direccionAvance = (color == ColorPieza::Blancas) ? -1 : 1;
    const int filaInicial     = (color == ColorPieza::Blancas) ? 6 : 1;
    const int filaCoronacion  = (color == ColorPieza::Blancas) ? 0 : 7;

    auto registrarMovimientoPeon = [&](Casilla destino, bool esCaptura, bool esAlPaso) {
        Movimiento movimiento;
        movimiento.posicionOrigen  = origen;
        movimiento.posicionDestino = destino;
        movimiento.esCaptura       = esCaptura;
        movimiento.esCapturaAlPaso = esAlPaso;

        if (destino.fila == filaCoronacion) {
            constexpr TipoPieza CORONACIONES[4] = {
                TipoPieza::Dama, TipoPieza::Torre, TipoPieza::Alfil, TipoPieza::Caballo
            };
            for (TipoPieza promo : CORONACIONES) {
                movimiento.coronacion = promo;
                agregarSiNoDejaEnJaque(tablero, movimiento, color, salida);
            }
            return;
        }
        agregarSiNoDejaEnJaque(tablero, movimiento, color, salida);
    };

    // Avance de una casilla hacia adelante
    int filaUnPaso = origen.fila + direccionAvance;
    if (estaDentroDelTablero(filaUnPaso, origen.columna) &&
        tablero.obtenerPieza(filaUnPaso, origen.columna).estaVacia()) {
        registrarMovimientoPeon(Casilla{static_cast<int8_t>(filaUnPaso), origen.columna}, false, false);

        // Avance doble desde la fila inicial si ambas casillas estan libres
        int filaDosPasos = origen.fila + (2 * direccionAvance);
        if (origen.fila == filaInicial &&
            estaDentroDelTablero(filaDosPasos, origen.columna) &&
            tablero.obtenerPieza(filaDosPasos, origen.columna).estaVacia()) {
            registrarMovimientoPeon(Casilla{static_cast<int8_t>(filaDosPasos), origen.columna}, false, false);
        }
    }

    // Capturas diagonales normales y captura al paso
    ColorPieza colorEnemigo = obtenerColorContrario(color);
    Casilla casillaAlPaso   = tablero.obtenerCasillaAlPaso();

    for (int desplazamientoCol : {-1, 1}) {
        int colDestino = origen.columna + desplazamientoCol;
        if (!estaDentroDelTablero(filaUnPaso, colDestino)) {
            continue;
        }
        Casilla destino{static_cast<int8_t>(filaUnPaso), static_cast<int8_t>(colDestino)};
        const Pieza& piezaDestino = tablero.obtenerPieza(destino);

        if (!piezaDestino.estaVacia() && piezaDestino.color == colorEnemigo) {
            registrarMovimientoPeon(destino, true, false);
        } else if (casillaAlPaso.esValida() && destino == casillaAlPaso) {
            registrarMovimientoPeon(destino, true, true);
        }
    }
}

void ValidadorReglas::generarMovimientosCaballo(const Tablero& tablero,
                                                Casilla origen,
                                                ColorPieza color,
                                                ListaMovimientos& salida) {
    for (const auto& salto : SALTOS_CABALLO) {
        int fila = origen.fila + salto[0];
        int col  = origen.columna + salto[1];
        if (!estaDentroDelTablero(fila, col)) {
            continue;
        }
        const Pieza& piezaDestino = tablero.obtenerPieza(fila, col);
        if (piezaDestino.estaVacia() || piezaDestino.color != color) {
            Movimiento movimiento;
            movimiento.posicionOrigen  = origen;
            movimiento.posicionDestino = Casilla{static_cast<int8_t>(fila), static_cast<int8_t>(col)};
            movimiento.esCaptura       = !piezaDestino.estaVacia();
            agregarSiNoDejaEnJaque(tablero, movimiento, color, salida);
        }
    }
}

void ValidadorReglas::generarMovimientosDeslizantes(const Tablero& tablero,
                                                    Casilla origen,
                                                    ColorPieza color,
                                                    const int direcciones[][2],
                                                    int cantidadDirecciones,
                                                    ListaMovimientos& salida) {
    for (int i = 0; i < cantidadDirecciones; ++i) {
        int fila = origen.fila + direcciones[i][0];
        int col  = origen.columna + direcciones[i][1];

        while (estaDentroDelTablero(fila, col)) {
            const Pieza& piezaDestino = tablero.obtenerPieza(fila, col);
            if (piezaDestino.estaVacia()) {
                Movimiento movimiento;
                movimiento.posicionOrigen  = origen;
                movimiento.posicionDestino = Casilla{static_cast<int8_t>(fila), static_cast<int8_t>(col)};
                agregarSiNoDejaEnJaque(tablero, movimiento, color, salida);
            } else {
                if (piezaDestino.color != color) {
                    Movimiento movimiento;
                    movimiento.posicionOrigen  = origen;
                    movimiento.posicionDestino = Casilla{static_cast<int8_t>(fila), static_cast<int8_t>(col)};
                    movimiento.esCaptura       = true;
                    agregarSiNoDejaEnJaque(tablero, movimiento, color, salida);
                }
                break; // No se pueden saltar piezas
            }
            fila += direcciones[i][0];
            col  += direcciones[i][1];
        }
    }
}

void ValidadorReglas::generarMovimientosRey(const Tablero& tablero,
                                            Casilla origen,
                                            ColorPieza color,
                                            ListaMovimientos& salida) {
    // 1. Movimientos normales de una casilla alrededor
    for (const auto& dir : DIRECCIONES_DAMA) {
        int fila = origen.fila + dir[0];
        int col  = origen.columna + dir[1];
        if (!estaDentroDelTablero(fila, col)) {
            continue;
        }
        const Pieza& piezaDestino = tablero.obtenerPieza(fila, col);
        if (piezaDestino.estaVacia() || piezaDestino.color != color) {
            Movimiento movimiento;
            movimiento.posicionOrigen  = origen;
            movimiento.posicionDestino = Casilla{static_cast<int8_t>(fila), static_cast<int8_t>(col)};
            movimiento.esCaptura       = !piezaDestino.estaVacia();
            agregarSiNoDejaEnJaque(tablero, movimiento, color, salida);
        }
    }

    // 2. Enroque corto y largo (solo si el rey no esta en jaque actualmente)
    ColorPieza enemigo = obtenerColorContrario(color);
    if (reyEstaEnJaque(tablero, color)) {
        return;
    }

    const int8_t filaRey = (color == ColorPieza::Blancas) ? 7 : 0;
    if (origen.fila != filaRey || origen.columna != 4) {
        return;
    }

    const bool permiteCorto = (color == ColorPieza::Blancas)
                                  ? tablero.puedeEnroqueCortoBlancas()
                                  : tablero.puedeEnroqueCortoNegras();
    const bool permiteLargo = (color == ColorPieza::Blancas)
                                  ? tablero.puedeEnroqueLargoBlancas()
                                  : tablero.puedeEnroqueLargoNegras();

    // Enroque corto (columnas f=5 y g=6 libres y sin ataque)
    if (permiteCorto &&
        tablero.obtenerPieza(filaRey, 5).estaVacia() &&
        tablero.obtenerPieza(filaRey, 6).estaVacia() &&
        !casillaEstaAtacada(tablero, Casilla{filaRey, 5}, enemigo) &&
        !casillaEstaAtacada(tablero, Casilla{filaRey, 6}, enemigo)) {
        Movimiento enroqueCorto;
        enroqueCorto.posicionOrigen  = origen;
        enroqueCorto.posicionDestino = Casilla{filaRey, 6};
        enroqueCorto.esEnroque       = true;
        salida.agregar(enroqueCorto);
    }

    // Enroque largo (columnas b=1, c=2, d=3 libres; c=2 y d=3 sin ataque)
    if (permiteLargo &&
        tablero.obtenerPieza(filaRey, 1).estaVacia() &&
        tablero.obtenerPieza(filaRey, 2).estaVacia() &&
        tablero.obtenerPieza(filaRey, 3).estaVacia() &&
        !casillaEstaAtacada(tablero, Casilla{filaRey, 3}, enemigo) &&
        !casillaEstaAtacada(tablero, Casilla{filaRey, 2}, enemigo)) {
        Movimiento enroqueLargo;
        enroqueLargo.posicionOrigen  = origen;
        enroqueLargo.posicionDestino = Casilla{filaRey, 2};
        enroqueLargo.esEnroque       = true;
        salida.agregar(enroqueLargo);
    }
}

void ValidadorReglas::generarMovimientosLegalesDesde(const Tablero& tablero,
                                                     Casilla posicionOrigen,
                                                     ListaMovimientos& salida) {
    salida.limpiar();
    if (!posicionOrigen.esValida()) {
        return;
    }

    const Pieza& pieza = tablero.obtenerPieza(posicionOrigen);
    if (pieza.estaVacia() || pieza.color != tablero.obtenerTurnoActual()) {
        return;
    }

    switch (pieza.tipo) {
        case TipoPieza::Peon:
            generarMovimientosPeon(tablero, posicionOrigen, pieza.color, salida);
            break;
        case TipoPieza::Caballo:
            generarMovimientosCaballo(tablero, posicionOrigen, pieza.color, salida);
            break;
        case TipoPieza::Alfil:
            generarMovimientosDeslizantes(tablero, posicionOrigen, pieza.color, DIRECCIONES_ALFIL, 4, salida);
            break;
        case TipoPieza::Torre:
            generarMovimientosDeslizantes(tablero, posicionOrigen, pieza.color, DIRECCIONES_TORRE, 4, salida);
            break;
        case TipoPieza::Dama:
            generarMovimientosDeslizantes(tablero, posicionOrigen, pieza.color, DIRECCIONES_DAMA, 8, salida);
            break;
        case TipoPieza::Rey:
            generarMovimientosRey(tablero, posicionOrigen, pieza.color, salida);
            break;
        default:
            break;
    }
}

void ValidadorReglas::generarTodosLosMovimientosLegales(const Tablero& tablero,
                                                        ListaMovimientos& salida) {
    salida.limpiar();
    ListaMovimientos movimientosDeCasilla;
    const ColorPieza turno = tablero.obtenerTurnoActual();

    for (int fila = 0; fila < 8; ++fila) {
        for (int columna = 0; columna < 8; ++columna) {
            const Pieza& pieza = tablero.obtenerPieza(fila, columna);
            if (!pieza.estaVacia() && pieza.color == turno) {
                generarMovimientosLegalesDesde(
                    tablero,
                    Casilla{static_cast<int8_t>(fila), static_cast<int8_t>(columna)},
                    movimientosDeCasilla
                );
                for (std::size_t i = 0; i < movimientosDeCasilla.cantidad; ++i) {
                    salida.agregar(movimientosDeCasilla.elementos[i]);
                }
            }
        }
    }
}

bool ValidadorReglas::esMovimientoLegal(const Tablero& tablero,
                                        Casilla posicionOrigen,
                                        Casilla posicionDestino,
                                        Movimiento& movimientoValidado) {
    ListaMovimientos legales;
    generarMovimientosLegalesDesde(tablero, posicionOrigen, legales);

    for (std::size_t i = 0; i < legales.cantidad; ++i) {
        if (legales.elementos[i].posicionDestino == posicionDestino) {
            movimientoValidado = legales.elementos[i];
            return true;
        }
    }
    return false;
}

EstadoPartida ValidadorReglas::evaluarEstadoPartida(const Tablero& tablero) {
    ListaMovimientos todosLosLegales;
    generarTodosLosMovimientosLegales(tablero, todosLosLegales);

    const ColorPieza turno = tablero.obtenerTurnoActual();
    const bool enJaque     = reyEstaEnJaque(tablero, turno);

    if (todosLosLegales.cantidad == 0) {
        if (enJaque) {
            return (turno == ColorPieza::Blancas)
                       ? EstadoPartida::JaqueMateNegrasGanan
                       : EstadoPartida::JaqueMateBlancasGanan;
        }
        return EstadoPartida::TablasAhogado;
    }

    // Reglas FIDE de tablas automaticas: 50 jugadas sin peon/captura o material insuficiente
    if (tablero.obtenerContadorMediasJugadas() >= 100 || tablero.tieneMaterialInsuficiente()) {
        return EstadoPartida::TablasAcuerdo;
    }

    return enJaque ? EstadoPartida::Jaque : EstadoPartida::EnCurso;
}

} // namespace Ajedrez3DS
