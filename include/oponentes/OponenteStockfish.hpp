#pragma once

#include "oponentes/IOponente.hpp"
#include "oponentes/OponenteMotorPropio.hpp"

#include <3ds.h>
#include <string>
#include <vector>

namespace Ajedrez3DS {

/**
 * @brief Oponente nativo basado en Stockfish 11 clasico (sin NNUE) para Nintendo 3DS.
 *
 * - Corre en hilo secundario (threadCreate) con LightLock y prioridad estrictamente
 *   menor que el hilo principal en Old 3DS para sostener 60 FPS en citro2d.
 * - Limites automaticos de RAM segun hardware (APT_CheckNew3DS):
 *   Old 3DS -> Hash 4 MB, Threads 1 | New 3DS -> Hash 16 MB, Threads 1.
 * - Exclusivo para ajedrez estandar offline (nunca en variantes arcade ni partidas online).
 */
class OponenteStockfish final : public IOponente {
public:
    OponenteStockfish(const PerfilRivalBot& perfil, bool esNew3DS);
    ~OponenteStockfish() override;

    void solicitarJugada(const std::string& notacionFen,
                         const Tablero& tableroActual) override;

    bool estaPensando() const override;
    bool tieneJugadaLista() const override;
    std::string obtenerJugadaUCI() override;
    void cancelarBusqueda() override;
    const char* obtenerNombre() const override;
    bool esHumanoLocal() const override { return false; }

    /**
     * @brief Alimenta el historial UCI para que "Tu Fantasma" consulte primero fantasma.json.
     */
    void establecerHistorialUCI(const std::vector<std::string>& historialUCI);

    /**
     * @brief Inicializa o cierra el motor global Stockfish 11 (llamar al salir de Aplicacion).
     */
    static void inicializarMotorGlobal(bool esNew3DS);
    static void finalizarMotorGlobal();

    /**
     * @brief Evaluacion y mejor jugada sincronica rapida para AnalizadorPartida (solo offline).
     */
    static Movimiento evaluarPosicionParaAnalisis(const Tablero& tablero,
                                                  int& evaluacionBlancasSalida,
                                                  bool esNew3DS,
                                                  int* jugadasParaMateSalida = nullptr,
                                                  uint64_t* nodosBuscadosSalida = nullptr);

    /**
     * @brief Calcula el tiempo maximo de busqueda (ms) y profundidad para un Skill Level (0..20).
     */
    static void calcularPresupuestoNivel(int skill, int& tiempoMsSalida, int& profundidadMaxSalida);

    /**
     * @brief Watchdog no bloqueante: detiene Stockfish (Threads.stop = true) si excedio su tiempo.
     */
    static void forzarDetencionWatchdog();

private:
    static void funcionHiloStockfish(void* argumento);
    void ejecutarBusquedaEnHilo();

    PerfilRivalBot           perfil_;
    bool                     esNew3DS_ = false;
    std::vector<std::string> historialRecienteUCI_;

    mutable LightLock        cerrojo_{};
    Thread                   hiloBusqueda_       = nullptr;
    std::string              fenTrabajo_;
    Tablero                  tableroTrabajo_;
    bool                     pensando_           = false;
    bool                     jugadaLista_        = false;
    bool                     cancelarSolicitado_ = false;
    std::string              jugadaResultadoUCI_;
};

} // namespace Ajedrez3DS
