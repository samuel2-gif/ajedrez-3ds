#pragma once

#include "nucleo/TiposAjedrez.hpp"

#include <string>
#include <vector>

namespace Ajedrez3DS {

/**
 * @brief Registra el historial de jugadas en formato UCI/PGN y permite guardarlo en la SD.
 *
 * El historial desacoplado sirve tanto para mostrar el registro en la pantalla superior
 * como para realizar analisis post-partida (incluyendo partidas online tras finalizar)
 * sin infringir las reglas de Fair Play.
 */
class HistorialPartida {
public:
    void limpiar();

    /**
     * @brief Agrega una jugada ejecutada al historial de la partida.
     */
    void registrarMovimiento(const Movimiento& movimiento);

    /**
     * @brief Devuelve la ultima jugada registrada (o un movimiento invalido si no hay).
     */
    Movimiento obtenerUltimoMovimiento() const;

    bool estaVacio() const { return movimientos_.empty(); }
    std::size_t obtenerCantidadJugadas() const { return movimientos_.size(); }
    const std::vector<Movimiento>& obtenerMovimientos() const { return movimientos_; }

    /**
     * @brief Genera una cadena PGN sencilla con las jugadas registradas en UCI.
     */
    std::string generarTextoPGN(const std::string& nombreBlancas,
                                const std::string& nombreNegras,
                                const std::string& resultado) const;

    /**
     * @brief Guarda la partida actual en la tarjeta SD (sdmc:/3ds/chess_3ds/partidas/).
     * @return true si el archivo se escribio correctamente.
     */
    bool guardarEnTarjetaSD(const std::string& nombreArchivo,
                            const std::string& nombreBlancas,
                            const std::string& nombreNegras,
                            const std::string& resultado) const;

private:
    std::vector<Movimiento> movimientos_;
};

} // namespace Ajedrez3DS
