#pragma once

#include <string>

namespace Ajedrez3DS {
namespace PuenteStockfish {

/**
 * @brief Inicializa las tablas globales de Stockfish 11 clasico (sin NNUE) una sola vez.
 * @param esNew3DS Define el limite de Hash: 4 MB en Old 3DS, 16 MB en New 3DS. Siempre Threads=1.
 */
void inicializarUnaVez(bool esNew3DS);

/**
 * @brief Libera los hilos internos de Stockfish 11 al cerrar la aplicacion.
 */
void finalizar();

/**
 * @brief Ejecuta una busqueda de Stockfish 11 desde una posicion FEN dada, sin std::cin/std::cout.
 * @param notacionFen Posicion inicial en formato FEN.
 * @param nivelHabilidad Skill Level de Stockfish (0 a 20).
 * @param tiempoMaximoMs Presupuesto de tiempo en milisegundos.
 * @param profundidadMaxima Profundidad maxima (0 = controlado por tiempo).
 * @param evaluacionBlancasSalida Evaluacion aproximada en centipeones desde Blancas.
 * @return Mejor jugada encontrada en formato UCI (ej. "e2e4", "e7e8q"), o cadena vacia si no hay.
 */
std::string buscarMejorJugada(const std::string& notacionFen,
                              int nivelHabilidad,
                              int tiempoMaximoMs,
                              int profundidadMaxima,
                              int& evaluacionBlancasSalida,
                              int* jugadasParaMateSalida = nullptr);

/**
 * @brief Senala detencion inmediata a Stockfish 11 (Threads.stop = true).
 */
void detenerBusquedaInmediata();

bool estaInicializado();

} // namespace PuenteStockfish
} // namespace Ajedrez3DS
