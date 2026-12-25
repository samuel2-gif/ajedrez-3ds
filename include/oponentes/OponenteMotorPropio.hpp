#pragma once

#include "graficos/GestorDeSprites.hpp"
#include "oponentes/IOponente.hpp"

#include <3ds.h>
#include <cstdint>
#include <string>
#include <vector>

namespace Ajedrez3DS {

/**
 * @brief Personalidad tactica del motor local de IA.
 */
enum class EstiloPersonalidadIA : uint8_t {
    Equilibrado = 0,
    Agresivo,
    Posicional,
    Tramposo,
    Fantasma
};

/**
 * @brief Ficha de un rival de la Escalera ELO (incluyendo rivales por horario y Tu Fantasma).
 */
struct PerfilRivalBot {
    const char*           nombre             = "Bot Local";
    int                   eloEstimado        = 1000;
    EstiloPersonalidadIA  estilo             = EstiloPersonalidadIA::Equilibrado;
    int                   profundidadBase    = 2;
    IndiceSpritePersonaje avatar             = IndiceSpritePersonaje::RivalElo1;
    const char*           dialogoInicio      = "Buena suerte en el tablero.";
    const char*           dialogoBrillante   = "Vaya jugada brillante (!!)!";
    const char*           dialogoError       = "Uy... esa jugada deja huecos (?\?).";
    const char*           etiquetaHorario      = nullptr; // nullptr = siempre disponible
    bool                  desbloqueadoAhora    = true;
    bool                  usarStockfish         = false;   // true = Stockfish 11 clasico
    int                   nivelSkillStockfish   = 5;       // Skill Level 0..20
    const char*           rutaFotoPersonalizada = nullptr; // Archivo .bmp en bots/fotos/ (nullptr = generico)
};

/**
 * @brief Motor de ajedrez local nativo para Nintendo 3DS (Minimax + Poda Alfa-Beta + PST + MVV-LVA).
 *
 * Diseno no bloqueante para mantener 60 FPS estables:
 * - Cada busqueda se lanza en un hilo secundario mediante threadCreate() de libctru.
 * - El resultado y las banderas de estado se protegen con LightLock.
 * - En Old 3DS (!esNew3DS), se asigna una prioridad estrictamente menor que la del hilo
 *   principal y se acota la profundidad/tiempo para no quitar fotogramas a citro2d.
 */
class OponenteMotorPropio final : public IOponente {
public:
    OponenteMotorPropio(const PerfilRivalBot& perfil, bool esNew3DS);
    ~OponenteMotorPropio() override;

    void solicitarJugada(const std::string& notacionFen,
                         const Tablero& tableroActual) override;

    bool estaPensando() const override;
    bool tieneJugadaLista() const override;
    std::string obtenerJugadaUCI() override;
    void cancelarBusqueda() override;
    const char* obtenerNombre() const override;
    bool esHumanoLocal() const override { return false; }

    /**
     * @brief Actualiza el historial UCI reciente (usado por "Tu Fantasma" en fantasma.json).
     */
    void establecerHistorialUCI(const std::vector<std::string>& historialUCI);

    const PerfilRivalBot& obtenerPerfil() const { return perfil_; }

    /**
     * @brief Devuelve la lista completa de rivales de la Escalera ELO,
     *        Tu Fantasma y los rivales especiales desbloqueados segun fecha/hora local.
     */
    static std::vector<PerfilRivalBot> obtenerCatalogoRivales();

    /**
     * @brief Evaluacion estatica en centipeones (positivo = ventaja Blancas, negativo = Negras).
     */
    static int evaluarPosicionCentipeones(const Tablero& tablero,
                                          EstiloPersonalidadIA estilo = EstiloPersonalidadIA::Equilibrado);

    /**
     * @brief Busqueda sincronica corta reutilizada por el Analizador Post-Partida.
     */
    static Movimiento buscarMejorJugadaSincrona(const Tablero& tablero,
                                                int profundidad,
                                                int& evaluacionBlancasSalida,
                                                EstiloPersonalidadIA estilo = EstiloPersonalidadIA::Equilibrado);

private:
    static void funcionHiloBusqueda(void* argumento);
    void ejecutarBusquedaEnHilo();
    int alfabeta(const Tablero& tablero,
                 int profundidad,
                 int alfa,
                 int beta,
                 bool maximizandoBlancas,
                 uint64_t tiempoLimiteMs);

    PerfilRivalBot           perfil_;
    bool                     esNew3DS_ = false;
    std::vector<std::string> historialRecienteUCI_;

    // Estado compartido entre hilo principal y hilo trabajador (protegido con LightLock)
    mutable LightLock        cerrojo_{};
    Thread                   hiloBusqueda_       = nullptr;
    Tablero                  tableroTrabajo_;
    bool                     pensando_           = false;
    bool                     jugadaLista_        = false;
    bool                     cancelarSolicitado_ = false;
    std::string              jugadaResultadoUCI_;
};

} // namespace Ajedrez3DS
