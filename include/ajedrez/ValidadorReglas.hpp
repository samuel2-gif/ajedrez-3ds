#pragma once

#include "ajedrez/Tablero.hpp"
#include "nucleo/Constantes.hpp"
#include "nucleo/TiposAjedrez.hpp"

#include <array>
#include <cstddef>

namespace Ajedrez3DS {

/**
 * @brief Lista de tamano fijo para almacenar movimientos legales sin usar el heap.
 *
 * Usar almacenamiento en pila evita fragmentacion de memoria en la Old 3DS
 * y mantiene la validacion rapida a 60 FPS.
 */
struct ListaMovimientos {
    std::array<Movimiento, Constantes::MAXIMO_MOVIMIENTOS_LEGALES> elementos{};
    std::size_t cantidad = 0;

    void limpiar() { cantidad = 0; }

    void agregar(const Movimiento& movimiento) {
        if (cantidad < elementos.size()) {
            elementos[cantidad++] = movimiento;
        }
    }
};

/**
 * @brief Motor de reglas oficiales del ajedrez (FIDE).
 *
 * Responsable de:
 * - Generar todos los movimientos legales de una casilla o del bando en turno.
 * - Verificar si una casilla esta atacada o si un rey esta en jaque.
 * - Validar enroque, captura al paso y coronacion.
 * - Detectar jaque mate y tablas por ahogado.
 */
class ValidadorReglas {
public:
    /**
     * @brief Comprueba si una casilla esta siendo atacada por piezas del bando atacante.
     */
    static bool casillaEstaAtacada(const Tablero& tablero, Casilla casilla, ColorPieza bandoAtacante);

    /**
     * @brief Indica si el rey del bando especificado se encuentra en jaque.
     */
    static bool reyEstaEnJaque(const Tablero& tablero, ColorPieza colorRey);

    /**
     * @brief Genera todos los movimientos legales para la pieza ubicada en posicionOrigen.
     */
    static void generarMovimientosLegalesDesde(const Tablero& tablero,
                                               Casilla posicionOrigen,
                                               ListaMovimientos& salida);

    /**
     * @brief Genera todos los movimientos legales del bando que tiene el turno.
     */
    static void generarTodosLosMovimientosLegales(const Tablero& tablero,
                                                  ListaMovimientos& salida);

    /**
     * @brief Verifica si un movimiento especifico es legal y rellena sus banderas
     *        (enroque, captura al paso, captura, coronacion por defecto).
     */
    static bool esMovimientoLegal(const Tablero& tablero,
                                  Casilla posicionOrigen,
                                  Casilla posicionDestino,
                                  Movimiento& movimientoValidado);

    /**
     * @brief Evalua si la partida sigue en curso, en jaque, mate o tablas por ahogado.
     */
    static EstadoPartida evaluarEstadoPartida(const Tablero& tablero);

private:
    static void agregarSiNoDejaEnJaque(const Tablero& tablero,
                                       const Movimiento& candidato,
                                       ColorPieza colorPropio,
                                       ListaMovimientos& salida);

    static void generarMovimientosPeon(const Tablero& tablero,
                                       Casilla origen,
                                       ColorPieza color,
                                       ListaMovimientos& salida);

    static void generarMovimientosCaballo(const Tablero& tablero,
                                          Casilla origen,
                                          ColorPieza color,
                                          ListaMovimientos& salida);

    static void generarMovimientosDeslizantes(const Tablero& tablero,
                                              Casilla origen,
                                              ColorPieza color,
                                              const int direcciones[][2],
                                              int cantidadDirecciones,
                                              ListaMovimientos& salida);

    static void generarMovimientosRey(const Tablero& tablero,
                                      Casilla origen,
                                      ColorPieza color,
                                      ListaMovimientos& salida);
};

} // namespace Ajedrez3DS
