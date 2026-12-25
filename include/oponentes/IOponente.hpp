#pragma once

#include "ajedrez/Tablero.hpp"

#include <string>

namespace Ajedrez3DS {

/**
 * @brief Interfaz abstracta para cualquier oponente de ajedrez.
 *
 * Disenada explicitamente para ser NO BLOQUEANTE:
 * - El bucle principal a 60 FPS llama a solicitarJugada() cuando empieza el turno.
 * - En cada fotograma consulta tieneJugadaLista() sin congelar la Nintendo 3DS.
 * - Cuando esta lista, recoge la jugada en formato UCI (ej. "e2e4").
 *
 * Esto permite intercambiar sin tocar el nucleo:
 * 1. OponenteHumano (Pass & Play local).
 * 2. Motor propio de IA (corriendo en un hilo con threadCreate).
 * 3. OponenteLichess (Board API por red en segundo plano).
 * 4. Stockfish 11 (puerto nativo en hilo dedicado con limite de memoria).
 */
class IOponente {
public:
    virtual ~IOponente() = default;

    /**
     * @brief Inicia la solicitud de una jugada para la posicion actual.
     * @param notacionFen Posicion del tablero en formato FEN estandar.
     * @param tableroActual Referencia de lectura al tablero por si el oponente es local.
     */
    virtual void solicitarJugada(const std::string& notacionFen,
                                 const Tablero& tableroActual) = 0;

    /**
     * @brief Indica si el oponente esta actualmente esperando o calculando su jugada.
     */
    virtual bool estaPensando() const = 0;

    /**
     * @brief Indica si ya existe una jugada lista para ser consumida.
     */
    virtual bool tieneJugadaLista() const = 0;

    /**
     * @brief Extrae y consume la jugada en formato UCI (ej. "e2e4" o "e7e8q").
     */
    virtual std::string obtenerJugadaUCI() = 0;

    /**
     * @brief Cancela cualquier calculo o peticion de red en curso.
     */
    virtual void cancelarBusqueda() = 0;

    /**
     * @brief Nombre descriptivo para mostrar en la pantalla superior.
     */
    virtual const char* obtenerNombre() const = 0;

    /**
     * @brief Indica si este oponente requiere entrada tactil/botones locales.
     */
    virtual bool esHumanoLocal() const = 0;
};

} // namespace Ajedrez3DS
