#include "PuenteStockfish.hpp"

#include "bitboard.h"
#include "endgame.h"
#include "position.h"
#include "search.h"
#include "thread.h"
#include "tt.h"
#include "uci.h"
#include "syzygy/tbprobe.h"

#include <cmath>
#include <deque>

// Funciones de sincronizacion y prioridad implementadas en OponenteStockfish.cpp
// (separadas para evitar colision entre Thread de libctru y class Thread de Stockfish 11)
extern "C" {
void chess3dsBloquearStockfish();
void chess3dsDesbloquearStockfish();
void chess3dsEstablecerConsolaStockfish(bool esNew3DS);
}

namespace {

struct BloqueoStockfishRAII {
    BloqueoStockfishRAII()  { chess3dsBloquearStockfish(); }
    ~BloqueoStockfishRAII() { chess3dsDesbloquearStockfish(); }
};

} // namespace

namespace PSQT {
void init();
}

// Nintendo 3DS no utiliza tablas Syzygy de varios GB ni sys/mman.h: stubs seguros (MaxCardinality = 0)
namespace Tablebases {
int MaxCardinality = 0;
void init(const std::string&) {}
WDLScore probe_wdl(Position&, ProbeState* result) { if (result) *result = FAIL; return WDLScoreNone; }
int probe_dtz(Position&, ProbeState* result) { if (result) *result = FAIL; return 0; }
bool root_probe(Position&, Search::RootMoves&) { return false; }
bool root_probe_wdl(Position&, Search::RootMoves&) { return false; }
}

namespace Ajedrez3DS {
namespace PuenteStockfish {

namespace {

bool gInicializado = false;
bool gEsNew3DS     = false;

} // namespace

void inicializarUnaVez(bool esNew3DS) {
    BloqueoStockfishRAII bloqueo;
    if (gInicializado) {
        return;
    }

    gEsNew3DS = esNew3DS;
    chess3dsEstablecerConsolaStockfish(esNew3DS);

    UCI::init(Options);
    PSQT::init();
    Bitboards::init();
    Position::init();
    Bitbases::init();
    Search::init();
    Endgames::init();

    // Configuracion estricta de RAM y CPU para Nintendo 3DS:
    // - Old 3DS: Hash = 4 MB, Threads = 1
    // - New 3DS: Hash = 8 MB, Threads = 1 (optimo para busquedas <=1s y deja >90 MB libres en modo 124MB)
    Options["Threads"] = std::string("1");
    Options["Hash"]    = esNew3DS ? std::string("8") : std::string("4");
    Options["Ponder"]  = std::string("false");

    Threads.set(1);
    Search::clear();
    gInicializado = true;
}

void finalizar() {
    BloqueoStockfishRAII bloqueo;
    if (!gInicializado) {
        return;
    }
    Threads.stop = true;
    if (Threads.main() != nullptr) {
        Threads.main()->wait_for_search_finished();
    }
    Threads.set(0);
    gInicializado = false;
}

void detenerBusquedaInmediata() {
    if (!gInicializado) {
        return;
    }
    Threads.stop = true;
}

bool estaInicializado() {
    return gInicializado;
}

std::string buscarMejorJugada(const std::string& notacionFen,
                              int nivelHabilidad,
                              int tiempoMaximoMs,
                              int profundidadMaxima,
                              int& evaluacionBlancasSalida,
                              int* jugadasParaMateSalida,
                              uint64_t limiteNodos,
                              uint64_t* nodosBuscadosSalida) {
    BloqueoStockfishRAII bloqueo;
    if (!gInicializado) {
        // Inicializar directamente sin re-entrar al mismo LightLock
        gEsNew3DS = false;
        chess3dsEstablecerConsolaStockfish(false);
        UCI::init(Options);
        PSQT::init();
        Bitboards::init();
        Position::init();
        Bitbases::init();
        Search::init();
        Endgames::init();
        Options["Threads"] = std::string("1");
        Options["Hash"]    = std::string("4");
        Options["Ponder"]  = std::string("false");
        Threads.set(1);
        Search::clear();
        gInicializado = true;
    }

    if (nivelHabilidad < 0) nivelHabilidad = 0;
    if (nivelHabilidad > 20) nivelHabilidad = 20;

    // En niveles maximos (18-20) desactivamos UCI_LimitStrength para fuerza total real de Stockfish 11;
    // en niveles inferiores aplicamos Skill Level (0-17) sin limpiar la tabla Hash entre jugadas.
    Options["UCI_LimitStrength"] = std::string("false");
    Options["Skill Level"]       = std::to_string(nivelHabilidad);

    // Construir la posicion en Stockfish 11 sin bloquear ni usar std::cin/std::cout
    StateListPtr estados(new std::deque<StateInfo>(1));
    Position posicion;
    posicion.set(notacionFen, false, &estados->back(), Threads.main());

    Search::LimitsType limites;
    limites.startTime = now();
    if (profundidadMaxima > 0) {
        limites.depth = profundidadMaxima;
    }
    if (tiempoMaximoMs > 0) {
        limites.movetime = tiempoMaximoMs;
    }
    if (limiteNodos > 0) {
        limites.nodes = limiteNodos;
    }

    // Ejecutar MainThread::search() directamente en el hilo trabajador llamador
    // (Core 2 en New 3DS / Core 1 en Old 3DS) sin rebotar al std::thread de Core 0.
    Threads.stop = false;
    Threads.start_thinking_sync(posicion, estados, limites, false);

    if (nodosBuscadosSalida != nullptr) {
        *nodosBuscadosSalida = Threads.nodes_searched();
    }

    std::string mejorUCI;
    evaluacionBlancasSalida = 0;
    if (jugadasParaMateSalida != nullptr) {
        *jugadasParaMateSalida = 0;
    }

    if (!Threads.main()->rootMoves.empty()) {
        const Search::RootMove& mejor = Threads.main()->rootMoves[0];
        if (!mejor.pv.empty() && mejor.pv[0] != MOVE_NONE) {
            mejorUCI = UCI::move(mejor.pv[0], false);
        }

        // Detectar puntuacion de mate forzado para mostrar "M<n>" / "-M<n>" en Analisis
        if (std::abs(mejor.score) >= VALUE_MATE_IN_MAX_PLY) {
            const int pliesHastaMate = static_cast<int>(VALUE_MATE) - std::abs(static_cast<int>(mejor.score));
            int jugadasMate = (pliesHastaMate + 1) / 2;
            if (jugadasMate < 1) jugadasMate = 1;
            const bool ganaTurnoActual = (mejor.score > 0);
            const bool gananBlancas    = (posicion.side_to_move() == WHITE) ? ganaTurnoActual : !ganaTurnoActual;

            if (jugadasParaMateSalida != nullptr) {
                *jugadasParaMateSalida = gananBlancas ? jugadasMate : -jugadasMate;
            }
            evaluacionBlancasSalida = gananBlancas ? 10000 : -10000;
        } else {
            // Convertir evaluacion interna de Stockfish (perspectiva del turno) a centipeones desde Blancas
            int centipeones = static_cast<int>(mejor.score) * 100 / static_cast<int>(PawnValueEg);
            if (posicion.side_to_move() == BLACK) {
                centipeones = -centipeones;
            }
            evaluacionBlancasSalida = centipeones;
        }
    }

    return mejorUCI;
}

} // namespace PuenteStockfish
} // namespace Ajedrez3DS
