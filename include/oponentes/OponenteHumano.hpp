#pragma once

#include "oponentes/IOponente.hpp"

#include <string>

namespace Ajedrez3DS {

/**
 * @brief Implementacion de IOponente para jugadores humanos locales (Pass & Play).
 *
 * Cuando el jugador completa un movimiento valido mediante el stylus o botones,
 * Aplicacion lo entrega a esta clase con registrarJugadaLocal() para que el flujo
 * de turnos sea identico al de un motor de IA o una partida en linea.
 */
class OponenteHumano final : public IOponente {
public:
    explicit OponenteHumano(const char* nombreJugador);

    void solicitarJugada(const std::string& notacionFen,
                         const Tablero& tableroActual) override;

    bool estaPensando() const override;
    bool tieneJugadaLista() const override;
    std::string obtenerJugadaUCI() override;
    void cancelarBusqueda() override;
    const char* obtenerNombre() const override;
    bool esHumanoLocal() const override { return true; }

    /**
     * @brief Registra la jugada introducida por el usuario en pantalla tactil o cruceta.
     */
    void registrarJugadaLocal(const std::string& jugadaUCI);

private:
    const char* nombreJugador_;
    bool        esperandoEntrada_ = false;
    std::string jugadaPendienteUCI_;
};

} // namespace Ajedrez3DS
