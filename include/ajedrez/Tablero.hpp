#pragma once

#include "nucleo/TiposAjedrez.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace Ajedrez3DS {

/**
 * @brief Estado completo del tablero de ajedrez 8x8.
 *
 * Esta clase almacena unicamente el estado puro de la posicion (piezas,
 * turno activo, derechos de enroque, casilla de captura al paso y contadores)
 * sin depender de graficos ni de entrada tactil. Esto permite copiarla en
 * pila de forma instantanea para validar jaques o alimentar motores de IA.
 */
class Tablero {
public:
    Tablero();

    /**
     * @brief Coloca todas las piezas en la posicion inicial clasica de ajedrez.
     */
    void reiniciarPosicionInicial();

    /**
     * @brief Consulta la pieza ubicada en una casilla.
     */
    const Pieza& obtenerPieza(int fila, int columna) const;
    const Pieza& obtenerPieza(Casilla casilla) const;

    /**
     * @brief Coloca o reemplaza la pieza en una casilla.
     */
    void establecerPieza(int fila, int columna, const Pieza& pieza);
    void establecerPieza(Casilla casilla, const Pieza& pieza);

    /**
     * @brief Aplica un movimiento ya validado y actualiza turno, enroque y al paso.
     */
    void aplicarMovimiento(const Movimiento& movimiento);

    /**
     * @brief Cede el turno al bando contrario sin mover piezas ni revocar derechos de enroque
     *        (usado por variantes como Peon Escudo y Rey Armado).
     */
    void pasarTurnoSinMover();

    /**
     * @brief Comprueba si ninguno de los bandos tiene material suficiente para dar jaque mate
     *        (K vs K, K+B vs K, K+N vs K).
     */
    bool tieneMaterialInsuficiente() const;

    /**
     * @brief Busca la casilla donde se encuentra el rey del bando indicado.
     */
    Casilla encontrarRey(ColorPieza color) const;

    /**
     * @brief Exporta la posicion actual en formato FEN estandar para motores o Lichess.
     */
    std::string obtenerNotacionFEN() const;

    /**
     * @brief Escribe la notacion FEN en un bufer fijo sin asignaciones en heap (seguro en aptHook).
     */
    void escribirNotacionFEN(char* buferSalida, std::size_t capacidad) const;

    /**
     * @brief Carga una posicion desde una cadena FEN estandar.
     * @return true si el FEN se interpreto correctamente.
     */
    bool cargarDesdeFEN(const std::string& notacionFen);

    // Consultas de estado del turno y reglas especiales
    ColorPieza obtenerTurnoActual() const { return turnoActual_; }
    Casilla    obtenerCasillaAlPaso() const { return casillaAlPaso_; }
    bool       puedeEnroqueCortoBlancas() const { return enroqueCortoBlancas_; }
    bool       puedeEnroqueLargoBlancas() const { return enroqueLargoBlancas_; }
    bool       puedeEnroqueCortoNegras()  const { return enroqueCortoNegras_; }
    bool       puedeEnroqueLargoNegras()  const { return enroqueLargoNegras_; }
    int        obtenerContadorMediasJugadas() const { return contadorMediasJugadas_; }
    int        obtenerNumeroTurnoCompleto() const { return numeroTurnoCompleto_; }

private:
    std::array<std::array<Pieza, 8>, 8> casillas_;
    ColorPieza turnoActual_           = ColorPieza::Blancas;
    bool       enroqueCortoBlancas_   = true;
    bool       enroqueLargoBlancas_   = true;
    bool       enroqueCortoNegras_    = true;
    bool       enroqueLargoNegras_    = true;
    Casilla    casillaAlPaso_         = {-1, -1};
    int        contadorMediasJugadas_ = 0;
    int        numeroTurnoCompleto_   = 1;
};

} // namespace Ajedrez3DS
