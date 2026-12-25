#include "modos/MotorVariantesArcade.hpp"

#include <cmath>
#include <cstdlib>

namespace Ajedrez3DS {

namespace {

// IDs visuales almacenados en Pieza::idEfectoMutador para RenderizadorTablero
constexpr uint8_t EFECTO_NINGUNO        = 0;
constexpr uint8_t EFECTO_ESCUDO         = 1;
constexpr uint8_t EFECTO_TELETRANSPORTE = 2;
constexpr uint8_t EFECTO_REY_ARMADO     = 3;

constexpr const char* FEN_HORDA_36_PEONES =
    "rnbqkbnr/pppppppp/8/1PP2PP1/PPPPPPPP/PPPPPPPP/PPPPPPPP/PPPPPPPP w kq - 0 1";

bool lineaDespejadaHasta(const Tablero& tablero, Casilla origen, Casilla destino) {
    const int df = destino.fila - origen.fila;
    const int dc = destino.columna - origen.columna;
    const int pasoF = (df > 0) ? 1 : ((df < 0) ? -1 : 0);
    const int pasoC = (dc > 0) ? 1 : ((dc < 0) ? -1 : 0);

    int f = origen.fila + pasoF;
    int c = origen.columna + pasoC;
    while (f != destino.fila || c != destino.columna) {
        if (!tablero.obtenerPieza(f, c).estaVacia()) {
            return false;
        }
        f += pasoF;
        c += pasoC;
    }
    return true;
}

} // namespace

void MotorVariantesArcade::reiniciar(const ConfiguracionPartida& /*configuracion*/) {
    cartuchosBlancas_   = 2;
    cartuchosNegras_    = 2;
    jugadasBlancasTele_ = 2;
    jugadasNegrasTele_  = 2;
}

bool MotorVariantesArcade::esCasillaColina(Casilla casilla) {
    return (casilla.fila == 3 || casilla.fila == 4) &&
           (casilla.columna == 3 || casilla.columna == 4);
}

bool MotorVariantesArcade::teletransporteDisponiblePara(ColorPieza bando) const {
    return (bando == ColorPieza::Blancas) ? (jugadasBlancasTele_ >= 2) : (jugadasNegrasTele_ >= 2);
}

void MotorVariantesArcade::prepararTableroInicial(Tablero& tablero,
                                                  const ConfiguracionPartida& configuracion,
                                                  uint8_t idCosmeticoEquipado) {
    reiniciar(configuracion);

    if (!configuracion.esPartidaEnLinea && configuracion.modoHorda) {
        tablero.cargarDesdeFEN(FEN_HORDA_36_PEONES);
    } else {
        tablero.reiniciarPosicionInicial();
    }

    // Etiquetar cosmeticos (en Reyes y Damas) y efectos de mutadores en el tablero inicial
    for (int fila = 0; fila < 8; ++fila) {
        for (int col = 0; col < 8; ++col) {
            Pieza pieza = tablero.obtenerPieza(fila, col);
            if (pieza.estaVacia()) {
                continue;
            }

            if (idCosmeticoEquipado != 0 && (pieza.tipo == TipoPieza::Rey || pieza.tipo == TipoPieza::Dama)) {
                pieza.idCosmetico = idCosmeticoEquipado;
            }

            if (!configuracion.esPartidaEnLinea) {
                if (configuracion.mutadorPeonAriete && pieza.tipo == TipoPieza::Peon) {
                    pieza.idEfectoMutador = EFECTO_ESCUDO;
                } else if (configuracion.mutadorCaballoTeletransportador && pieza.tipo == TipoPieza::Caballo) {
                    pieza.idEfectoMutador = EFECTO_TELETRANSPORTE;
                } else if (configuracion.mutadorReyConArma && pieza.tipo == TipoPieza::Rey) {
                    pieza.idEfectoMutador = EFECTO_REY_ARMADO;
                }
            }

            tablero.establecerPieza(fila, col, pieza);
        }
    }
}

void MotorVariantesArcade::agregarMovimientosExtra(const Tablero& tablero,
                                                   Casilla origen,
                                                   const ConfiguracionPartida& configuracion,
                                                   ListaMovimientos& listaSalida,
                                                   EstadoVisualVariantes& estadoVisual) const {
    estadoVisual.objetivosDisparoRey.limpiar();

    if (configuracion.esPartidaEnLinea || !origen.esValida()) {
        return;
    }

    const Pieza& pieza = tablero.obtenerPieza(origen);
    if (pieza.estaVacia() || pieza.color != tablero.obtenerTurnoActual()) {
        return;
    }

    // 1. Mutador Caballo Teletransportador: cada 3 jugadas propias puede saltar a cualquier casilla libre
    if (configuracion.mutadorCaballoTeletransportador &&
        pieza.tipo == TipoPieza::Caballo &&
        teletransporteDisponiblePara(pieza.color)) {
        for (int f = 0; f < 8; ++f) {
            for (int c = 0; c < 8; ++c) {
                if (!tablero.obtenerPieza(f, c).estaVacia()) {
                    continue;
                }
                const Casilla dest{static_cast<int8_t>(f), static_cast<int8_t>(c)};
                bool yaExiste = false;
                for (std::size_t i = 0; i < listaSalida.cantidad; ++i) {
                    if (listaSalida.elementos[i].posicionDestino == dest) {
                        yaExiste = true;
                        break;
                    }
                }
                if (!yaExiste) {
                    Movimiento tele;
                    tele.posicionOrigen  = origen;
                    tele.posicionDestino = dest;
                    listaSalida.agregar(tele);
                }
            }
        }
    }

    // 2. Modo Rey Armado: disparo tactico en linea recta/diagonal a distancia 1..2 con cartuchos
    if (configuracion.mutadorReyConArma && pieza.tipo == TipoPieza::Rey) {
        const int cartuchos = (pieza.color == ColorPieza::Blancas) ? cartuchosBlancas_ : cartuchosNegras_;
        if (cartuchos > 0) {
            for (int f = 0; f < 8; ++f) {
                for (int c = 0; c < 8; ++c) {
                    const Pieza& blanco = tablero.obtenerPieza(f, c);
                    if (blanco.estaVacia() || blanco.color == pieza.color) {
                        continue;
                    }
                    const int df = std::abs(f - origen.fila);
                    const int dc = std::abs(c - origen.columna);
                    const bool enLinea = (df == 0 || dc == 0 || df == dc);
                    const int distMax  = (df > dc) ? df : dc;
                    if (enLinea && distMax == 2 && lineaDespejadaHasta(tablero, origen, Casilla{static_cast<int8_t>(f), static_cast<int8_t>(c)})) {
                        Movimiento disparo;
                        disparo.posicionOrigen  = origen;
                        disparo.posicionDestino = Casilla{static_cast<int8_t>(f), static_cast<int8_t>(c)};
                        disparo.esCaptura       = true;
                        listaSalida.agregar(disparo);
                        estadoVisual.objetivosDisparoRey.agregar(disparo);
                    }
                }
            }
        }
    }
}

bool MotorVariantesArcade::esDisparoReyArmado(const Tablero& tablero,
                                              Casilla origen,
                                              Casilla destino,
                                              const ConfiguracionPartida& configuracion) const {
    if (configuracion.esPartidaEnLinea || !configuracion.mutadorReyConArma) {
        return false;
    }
    const Pieza& pieza = tablero.obtenerPieza(origen);
    if (pieza.tipo != TipoPieza::Rey) {
        return false;
    }
    const int cartuchos = (pieza.color == ColorPieza::Blancas) ? cartuchosBlancas_ : cartuchosNegras_;
    if (cartuchos <= 0) {
        return false;
    }
    const Pieza& objetivo = tablero.obtenerPieza(destino);
    if (objetivo.estaVacia() || objetivo.color == pieza.color) {
        return false;
    }
    const int df = std::abs(destino.fila - origen.fila);
    const int dc = std::abs(destino.columna - origen.columna);
    const int distMax = (df > dc) ? df : dc;
    return (df == 0 || dc == 0 || df == dc) && distMax == 2 && lineaDespejadaHasta(tablero, origen, destino);
}

std::string MotorVariantesArcade::aplicarMovimientoConVariante(Tablero& tablero,
                                                               const Movimiento& movimiento,
                                                               const ConfiguracionPartida& configuracion,
                                                               EstadoVisualVariantes& estadoVisual) {
    const ColorPieza bandoActual = tablero.obtenerTurnoActual();
    const Pieza piezaOrigen      = tablero.obtenerPieza(movimiento.posicionOrigen);
    const Pieza piezaDestino     = tablero.obtenerPieza(movimiento.posicionDestino);

    if (configuracion.esPartidaEnLinea) {
        tablero.aplicarMovimiento(movimiento);
        return "";
    }

    // 1. Disparo de Rey Armado (destruye a distancia 2 sin mover al Rey)
    if (esDisparoReyArmado(tablero, movimiento.posicionOrigen, movimiento.posicionDestino, configuracion)) {
        tablero.establecerPieza(movimiento.posicionDestino, Pieza{});
        if (bandoActual == ColorPieza::Blancas) --cartuchosBlancas_;
        else --cartuchosNegras_;
        // Pasar el turno manteniendo el Rey en su casilla sin revocar enroque
        tablero.pasarTurnoSinMover();
        return "Disparo del Rey Armado en " + movimiento.posicionDestino.aNotacionAlgebraica() + "!";
    }

    // 2. Mutador Peon Escudo: absorbe la primera captura rompiendo el escudo
    if (configuracion.mutadorPeonAriete &&
        !piezaDestino.estaVacia() &&
        piezaDestino.tipo == TipoPieza::Peon &&
        piezaDestino.idEfectoMutador == EFECTO_ESCUDO) {
        Pieza peonSinEscudo = piezaDestino;
        peonSinEscudo.idEfectoMutador = EFECTO_NINGUNO;
        tablero.establecerPieza(movimiento.posicionDestino, peonSinEscudo);

        // El atacante rebota (se queda en origen) y cede el turno sin revocar enroque
        tablero.pasarTurnoSinMover();
        return "El Peon Escudo resistio el ataque!";
    }

    // 3. Seguimiento de enfriamiento de Caballo Teletransportador
    if (configuracion.mutadorCaballoTeletransportador) {
        const int df = std::abs(movimiento.posicionDestino.fila - movimiento.posicionOrigen.fila);
        const int dc = std::abs(movimiento.posicionDestino.columna - movimiento.posicionOrigen.columna);
        const bool fueSaltoNormal = (df == 2 && dc == 1) || (df == 1 && dc == 2);
        if (piezaOrigen.tipo == TipoPieza::Caballo && !fueSaltoNormal) {
            if (bandoActual == ColorPieza::Blancas) jugadasBlancasTele_ = 0;
            else jugadasNegrasTele_ = 0;
        } else {
            if (bandoActual == ColorPieza::Blancas) ++jugadasBlancasTele_;
            else ++jugadasNegrasTele_;
        }
    }

    // Aplicar movimiento estandar
    tablero.aplicarMovimiento(movimiento);

    // 4. Modo Ajedrez Atomico: detonacion 3x3 en capturas (elimina todo salvo peones)
    if (configuracion.modoAjedrezAtomico && (movimiento.esCaptura || !piezaDestino.estaVacia())) {
        tablero.establecerPieza(movimiento.posicionDestino, Pieza{});
        for (int df = -1; df <= 1; ++df) {
            for (int dc = -1; dc <= 1; ++dc) {
                const int nf = movimiento.posicionDestino.fila + df;
                const int nc = movimiento.posicionDestino.columna + dc;
                if (nf < 0 || nf >= 8 || nc < 0 || nc >= 8) continue;
                const Pieza& vecina = tablero.obtenerPieza(nf, nc);
                if (!vecina.estaVacia() && vecina.tipo != TipoPieza::Peon) {
                    tablero.establecerPieza(nf, nc, Pieza{});
                }
            }
        }
        estadoVisual.explosionAtomica.activa          = true;
        estadoVisual.explosionAtomica.casillaCentro   = movimiento.posicionDestino;
        estadoVisual.explosionAtomica.fotogramaActual = 0;
        return "BOOM! Detonacion atomica en " + movimiento.posicionDestino.aNotacionAlgebraica() + "!";
    }

    return "";
}

EstadoPartida MotorVariantesArcade::evaluarEstadoPartida(const Tablero& tablero,
                                                         const ConfiguracionPartida& configuracion) const {
    if (configuracion.esPartidaEnLinea) {
        return ValidadorReglas::evaluarEstadoPartida(tablero);
    }

    // 1. Verificar si algun Rey fue destruido (Atomico o Rey Armado)
    if (!configuracion.modoHorda) {
        const bool reyBlancoExiste = tablero.encontrarRey(ColorPieza::Blancas).esValida();
        const bool reyNegroExiste  = tablero.encontrarRey(ColorPieza::Negras).esValida();
        if (!reyNegroExiste)  return EstadoPartida::JaqueMateBlancasGanan;
        if (!reyBlancoExiste) return EstadoPartida::JaqueMateNegrasGanan;
    }

    // 2. Rey de la Colina: victoria inmediata al ocupar d4, e4, d5 o e5
    if (configuracion.modoReyDeLaColina) {
        if (esCasillaColina(tablero.encontrarRey(ColorPieza::Blancas))) {
            return EstadoPartida::JaqueMateBlancasGanan;
        }
        if (esCasillaColina(tablero.encontrarRey(ColorPieza::Negras))) {
            return EstadoPartida::JaqueMateNegrasGanan;
        }
    }

    // 3. Horda: Negras ganan si capturan todas las piezas blancas (36 peones)
    if (configuracion.modoHorda) {
        int piezasBlancas = 0;
        for (int f = 0; f < 8; ++f) {
            for (int c = 0; c < 8; ++c) {
                if (tablero.obtenerPieza(f, c).color == ColorPieza::Blancas) {
                    ++piezasBlancas;
                }
            }
        }
        if (piezasBlancas == 0) {
            return EstadoPartida::JaqueMateNegrasGanan;
        }
    }

    return ValidadorReglas::evaluarEstadoPartida(tablero);
}

void MotorVariantesArcade::calcularVisibilidadNiebla(const Tablero& tablero,
                                                     ColorPieza bando,
                                                     std::array<std::array<bool, 8>, 8>& salida) {
    for (int f = 0; f < 8; ++f) {
        for (int c = 0; c < 8; ++c) {
            salida[f][c] = false;
        }
    }

    Tablero copiaConTurno = tablero;
    ListaMovimientos destinos;

    for (int f = 0; f < 8; ++f) {
        for (int c = 0; c < 8; ++c) {
            const Pieza& pieza = tablero.obtenerPieza(f, c);
            if (!pieza.estaVacia() && pieza.color == bando) {
                salida[f][c] = true;
                // Si el turno coincide, revelar tambien todas las casillas alcanzables legalmente
                if (tablero.obtenerTurnoActual() == bando) {
                    ValidadorReglas::generarMovimientosLegalesDesde(
                        copiaConTurno, Casilla{static_cast<int8_t>(f), static_cast<int8_t>(c)}, destinos
                    );
                    for (std::size_t i = 0; i < destinos.cantidad; ++i) {
                        const Casilla d = destinos.elementos[i].posicionDestino;
                        if (d.esValida()) {
                            salida[d.fila][d.columna] = true;
                        }
                    }
                }
            }
        }
    }
}

void MotorVariantesArcade::actualizarEstadoVisual(const Tablero& tablero,
                                                  const ConfiguracionPartida& configuracion,
                                                  EstadoVisualVariantes& estadoVisual) const {
    estadoVisual.mostrarColinaCentral = (!configuracion.esPartidaEnLinea && configuracion.modoReyDeLaColina);
    estadoVisual.nieblaActiva         = (!configuracion.esPartidaEnLinea && configuracion.modoNieblaDeGuerra);
    estadoVisual.reyArmadoActivo      = (!configuracion.esPartidaEnLinea && configuracion.mutadorReyConArma);
    estadoVisual.cartuchosBlancas     = cartuchosBlancas_;
    estadoVisual.cartuchosNegras      = cartuchosNegras_;

    if (estadoVisual.nieblaActiva) {
        calcularVisibilidadNiebla(tablero, tablero.obtenerTurnoActual(), estadoVisual.casillaVisibleNiebla);
    }
}

void MotorVariantesArcade::actualizarAnimaciones(EstadoVisualVariantes& estadoVisual) {
    if (!estadoVisual.explosionAtomica.activa) {
        return;
    }
    ++estadoVisual.explosionAtomica.fotogramaActual;
    if (estadoVisual.explosionAtomica.fotogramaActual >= 18) {
        estadoVisual.explosionAtomica.activa = false;
    }
}

} // namespace Ajedrez3DS
