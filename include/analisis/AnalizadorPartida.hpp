#pragma once

#include "ajedrez/HistorialPartida.hpp"
#include "ajedrez/Tablero.hpp"
#include "nucleo/TiposAjedrez.hpp"

#include <3ds.h>
#include <atomic>
#include <citro2d.h>
#include <string>
#include <vector>

namespace Ajedrez3DS {

/**
 * @brief Resultado del analisis tactico de una jugada individual.
 */
struct PasoAnalisis {
    Tablero             tableroResultante;
    Movimiento          movimientoJugado;
    Movimiento          mejorJugadaSugerida;
    int                 evaluacionCentipeones = 0; // Positivo = ventaja Blancas
    int                 jugadasParaMate       = 0; // >0 mate Blancas en N, <0 mate Negras en |N|, 0 sin mate
    int                 perdidaCentipeones    = 0;
    ClasificacionJugada clasificacion         = ClasificacionJugada::Ninguna;
    std::string         nombreApertura;
};

/**
 * @brief Partida historica de dominio publico cargada desde romfs:/datos/historicas.pgn.
 */
struct PartidaHistorica {
    std::string              titulo;
    std::string              blancas;
    std::string              negras;
    std::string              resultado;
    std::vector<std::string> jugadasUCI;
};

/**
 * @brief Analizador Post-Partida y visor de partidas historicas.
 *
 * - Usa OponenteMotorPropio + romfs:/datos/aperturas.txt para clasificar cada jugada.
 * - Registra automaticamente errores graves (??) en sdmc:/3ds/chess_3ds/errores.json.
 * - Dibuja la barra vertical de evaluacion y la flecha de mejor jugada con primitivas
 *   vectoriales de citro2d (cero consumo extra de VRAM).
 */
class AnalizadorPartida {
public:
    AnalizadorPartida();
    ~AnalizadorPartida();

    AnalizadorPartida(const AnalizadorPartida&) = delete;
    AnalizadorPartida& operator=(const AnalizadorPartida&) = delete;

    /**
     * @brief Inicia el analisis asincrono de un historial completo en un hilo secundario
     *        sin congelar los 60 FPS ni el boton HOME.
     */
    void analizarHistorial(const HistorialPartida& historial,
                           const std::string& tituloPartida,
                           bool guardarErroresEnDiario = true);

    /**
     * @brief Carga una partida historica (lista de jugadas UCI) y la analiza en hilo secundario.
     */
    void analizarPartidaHistorica(const PartidaHistorica& partida);

    /**
     * @brief Detiene de forma segura el hilo de analisis si esta en curso.
     */
    void cancelarAnalisis();

    bool estaAnalizando() const;
    void obtenerProgreso(std::size_t& actualSalida, std::size_t& totalSalida) const;

    /**
     * @brief Carga las 5 partidas historicas de romfs:/datos/historicas.pgn.
     */
    static std::vector<PartidaHistorica> cargarPartidasHistoricas();

    // Controles de reproduccion (|<, <, >, >|)
    void irAlInicio();
    void jugadaAnterior();
    void jugadaSiguiente();
    void irAlFinal();

    bool estaListo() const { return !pasos_.empty(); }
    std::size_t obtenerIndiceActual() const { return indiceActual_; }
    std::size_t obtenerTotalPasos() const { return pasos_.size(); }
    const PasoAnalisis& obtenerPasoActual() const;
    const std::string& obtenerTituloPartida() const { return tituloPartida_; }

    /**
     * @brief Dibuja la barra vertical de evaluacion con geometria citro2d (cero VRAM).
     */
    static void dibujarBarraEvaluacion(float posicionX,
                                       float posicionY,
                                       float ancho,
                                       float alto,
                                       float profundidadZ,
                                       int evaluacionCentipeones);

    /**
     * @brief Dibuja una flecha vectorial de mejor jugada sobre el tablero (cero VRAM).
     */
    static void dibujarFlechaMejorJugada(const Movimiento& mejorJugada, float profundidadZ);

private:
    struct LineaApertura {
        std::string secuenciaUCI;
        std::string nombre;
    };

    static std::vector<LineaApertura> cargarLibroAperturas();
    static std::string buscarApertura(const std::vector<LineaApertura>& libro,
                                      const std::string& prefijoUCI);
    static void funcionHiloAnalisis(void* arg);
    void ejecutarAnalisisEnHilo();

    mutable LightLock         cerrojo_{};
    Thread                    hiloAnalisis_            = nullptr;
    std::atomic<bool>         analizando_{false};
    std::atomic<bool>         cancelarSolicitado_{false};
    std::atomic<std::size_t>  progresoActual_{0};
    std::atomic<std::size_t>  progresoTotal_{0};

    std::vector<Movimiento>   movimientosTrabajo_;
    bool                      esNew3DSTrabajo_         = false;
    bool                      guardarErroresTrabajo_   = true;

    std::string               tituloPartida_;
    std::vector<PasoAnalisis> pasos_;
    std::size_t               indiceActual_ = 0;
};

} // namespace Ajedrez3DS
