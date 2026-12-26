#include "oponentes/OponenteStockfish.hpp"

#include "PuenteStockfish.hpp"
#include "ajedrez/ValidadorReglas.hpp"
#include "nucleo/PersistenciaPartida.hpp"

namespace {

LightLock gCerrojoStockfishGlobal{};
bool      gCerrojoStockfishListo = false;
bool      gConsolaEsNew3DS       = false;

void asegurarCerrojoStockfish() {
    if (!gCerrojoStockfishListo) {
        LightLock_Init(&gCerrojoStockfishGlobal);
        gCerrojoStockfishListo = true;
    }
}

} // namespace

extern "C" {

void chess3dsBloquearStockfish() {
    asegurarCerrojoStockfish();
    LightLock_Lock(&gCerrojoStockfishGlobal);
}

void chess3dsDesbloquearStockfish() {
    if (gCerrojoStockfishListo) {
        LightLock_Unlock(&gCerrojoStockfishGlobal);
    }
}

void chess3dsEstablecerConsolaStockfish(bool esNew3DS) {
    gConsolaEsNew3DS = esNew3DS;
}

void chess3dsAjustarPrioridadHiloStockfish() {
    // En Old 3DS (nucleo de aplicacion unico) bajamos la prioridad del hilo interno
    // de Stockfish por debajo del hilo principal de citro2d para sostener 60 FPS.
    s32 prioActual = 0x30;
    svcGetThreadPriority(&prioActual, CUR_THREAD_HANDLE);
    const s32 prioObjetivo = gConsolaEsNew3DS ? 0x32 : 0x38;
    if (prioActual < prioObjetivo) {
        svcSetThreadPriority(CUR_THREAD_HANDLE, prioObjetivo);
    }
}

int64_t chess3dsObtenerTiempoMs() {
    return static_cast<int64_t>(osGetTime());
}

} // extern "C"

namespace Ajedrez3DS {

OponenteStockfish::OponenteStockfish(const PerfilRivalBot& perfil, bool esNew3DS)
    : perfil_(perfil), esNew3DS_(esNew3DS) {
    LightLock_Init(&cerrojo_);
    PuenteStockfish::inicializarUnaVez(esNew3DS_);
}

OponenteStockfish::~OponenteStockfish() {
    cancelarBusqueda();
}

void OponenteStockfish::inicializarMotorGlobal(bool esNew3DS) {
    PuenteStockfish::inicializarUnaVez(esNew3DS);
}

void OponenteStockfish::finalizarMotorGlobal() {
    PuenteStockfish::finalizar();
}

void OponenteStockfish::establecerHistorialUCI(const std::vector<std::string>& historialUCI) {
    LightLock_Lock(&cerrojo_);
    historialRecienteUCI_ = historialUCI;
    LightLock_Unlock(&cerrojo_);
}

Movimiento OponenteStockfish::evaluarPosicionParaAnalisis(const Tablero& tablero,
                                                          int& evaluacionBlancasSalida,
                                                          bool esNew3DS,
                                                          int* jugadasParaMateSalida,
                                                          uint64_t* nodosBuscadosSalida) {
    PuenteStockfish::inicializarUnaVez(esNew3DS);
    // Capa 2 del Analizador: presupuesto fijo de nodos (HCE clasico, Hash caliente)
    // con tope de seguridad movetime=150 ms.
    // - New 3DS: 15,000 nodos | Old 3DS: 8,000 nodos
    const uint64_t limiteNodos = esNew3DS ? 15000ULL : 8000ULL;
    const int      tiempoMs    = 150;
    const int      profMax     = 0;

    const std::string mejorUCI = PuenteStockfish::buscarMejorJugada(
        tablero.obtenerNotacionFEN(), 20, tiempoMs, profMax, evaluacionBlancasSalida,
        jugadasParaMateSalida, limiteNodos, nodosBuscadosSalida
    );

    if (!mejorUCI.empty()) {
        Movimiento parsed = Movimiento::desdeFormatoUCI(mejorUCI);
        Movimiento validado;
        if (ValidadorReglas::esMovimientoLegal(tablero, parsed.posicionOrigen, parsed.posicionDestino, validado)) {
            if (parsed.coronacion != TipoPieza::Ninguna) {
                validado.coronacion = parsed.coronacion;
            }
            return validado;
        }
    }

    return OponenteMotorPropio::buscarMejorJugadaSincrona(tablero, 1, evaluacionBlancasSalida);
}

void OponenteStockfish::solicitarJugada(const std::string& notacionFen,
                                        const Tablero& tableroActual) {
    cancelarBusqueda();

    LightLock_Lock(&cerrojo_);
    fenTrabajo_         = notacionFen;
    tableroTrabajo_     = tableroActual;
    pensando_           = true;
    jugadaLista_        = false;
    cancelarSolicitado_ = false;
    jugadaResultadoUCI_.clear();
    LightLock_Unlock(&cerrojo_);

    // En Old 3DS asignamos prioridad estrictamente menor (+4) para proteger los 60 FPS
    s32 prioMain = 0x30;
    svcGetThreadPriority(&prioMain, CUR_THREAD_HANDLE);
    const s32 prioHilo = esNew3DS_ ? (prioMain + 2) : (prioMain + 4);

    constexpr std::size_t PILA_HILO_SF = 256 * 1024;
    const int nucleoObjetivo = esNew3DS_ ? 2 : 1;
    hiloBusqueda_ = threadCreate(&OponenteStockfish::funcionHiloStockfish,
                                 this,
                                 PILA_HILO_SF,
                                 prioHilo,
                                 nucleoObjetivo,
                                 false);
    if (hiloBusqueda_ == nullptr && esNew3DS_) {
        hiloBusqueda_ = threadCreate(&OponenteStockfish::funcionHiloStockfish,
                                     this,
                                     PILA_HILO_SF,
                                     prioHilo,
                                     1,
                                     false);
    }
    if (hiloBusqueda_ == nullptr) {
        hiloBusqueda_ = threadCreate(&OponenteStockfish::funcionHiloStockfish,
                                     this,
                                     PILA_HILO_SF,
                                     prioHilo,
                                     -2,
                                     false);
    }

    if (hiloBusqueda_ == nullptr) {
        ejecutarBusquedaEnHilo();
    }
}

void OponenteStockfish::funcionHiloStockfish(void* argumento) {
    auto* self = static_cast<OponenteStockfish*>(argumento);
    if (self != nullptr) {
        self->ejecutarBusquedaEnHilo();
    }
}

void OponenteStockfish::calcularPresupuestoNivel(int skill, int& tiempoMsSalida, int& profundidadMaxSalida) {
    if (skill < 0) skill = 0;
    if (skill > 20) skill = 20;

    // Presupuesto calibrado para MultiPV=4 (skill < 20) y MultiPV=1 (skill == 20):
    // profMax siempre >= skill + 1 para que Skill::time_to_pick(1 + skill) pueda ejecutarse limpiamente.
    if (skill <= 4) {
        tiempoMsSalida       = 220 + skill * 25;          // Principiante: 220..320 ms
        profundidadMaxSalida = 5 + (skill / 2);           // profMax 5..7
    } else if (skill <= 11) {
        tiempoMsSalida       = 360 + (skill - 5) * 32;    // Intermedio:   360..552 ms
        profundidadMaxSalida = skill + 2;                 // profMax 7..13
    } else if (skill <= 17) {
        tiempoMsSalida       = 600 + (skill - 12) * 50;   // Avanzado:     600..850 ms
        profundidadMaxSalida = skill + 1;                 // profMax 13..18
    } else {
        tiempoMsSalida       = 850 + (skill - 18) * 75;   // Gran Maestro: 850..1000 ms reales (osGetTime)
        profundidadMaxSalida = 0;                         // Sin tope artificial de profundidad (watchdog +250 ms)
    }
}

void OponenteStockfish::forzarDetencionWatchdog() {
    PuenteStockfish::detenerBusquedaInmediata();
}

void OponenteStockfish::ejecutarBusquedaEnHilo() {
    // 1. Si es "Tu Fantasma", consultar primero el libro personal fantasma.json
    if (perfil_.estilo == EstiloPersonalidadIA::Fantasma) {
        LightLock_Lock(&cerrojo_);
        std::vector<std::string> copiaHist = historialRecienteUCI_;
        LightLock_Unlock(&cerrojo_);

        const std::string jugadaLibro = PersistenciaPartida::consultarJugadaFantasma(copiaHist);
        if (!jugadaLibro.empty()) {
            Movimiento cand = Movimiento::desdeFormatoUCI(jugadaLibro);
            Movimiento validado;
            if (ValidadorReglas::esMovimientoLegal(tableroTrabajo_, cand.posicionOrigen, cand.posicionDestino, validado)) {
                LightLock_Lock(&cerrojo_);
                jugadaResultadoUCI_ = jugadaLibro;
                jugadaLista_        = true;
                pensando_           = false;
                LightLock_Unlock(&cerrojo_);
                return;
            }
        }
    }

    // Curva agil y fuerte: movetime real (osGetTime) + profMax controlado
    int tiempoMs = 400;
    int profMax  = 10;
    calcularPresupuestoNivel(perfil_.nivelSkillStockfish, tiempoMs, profMax);

    int evalSalida = 0;
    const std::string mejorUCI = PuenteStockfish::buscarMejorJugada(
        fenTrabajo_,
        perfil_.nivelSkillStockfish,
        tiempoMs,
        profMax,
        evalSalida
    );

    LightLock_Lock(&cerrojo_);
    if (!cancelarSolicitado_ && !mejorUCI.empty()) {
        jugadaResultadoUCI_ = mejorUCI;
        jugadaLista_        = true;
    }
    pensando_ = false;
    LightLock_Unlock(&cerrojo_);
}

bool OponenteStockfish::estaPensando() const {
    LightLock_Lock(&cerrojo_);
    const bool p = pensando_;
    LightLock_Unlock(&cerrojo_);
    return p;
}

bool OponenteStockfish::tieneJugadaLista() const {
    LightLock_Lock(&cerrojo_);
    const bool l = jugadaLista_;
    LightLock_Unlock(&cerrojo_);
    return l;
}

std::string OponenteStockfish::obtenerJugadaUCI() {
    LightLock_Lock(&cerrojo_);
    std::string resultado = jugadaResultadoUCI_;
    jugadaResultadoUCI_.clear();
    jugadaLista_ = false;
    LightLock_Unlock(&cerrojo_);

    if (hiloBusqueda_ != nullptr) {
        threadJoin(hiloBusqueda_, U64_MAX);
        threadFree(hiloBusqueda_);
        hiloBusqueda_ = nullptr;
    }
    return resultado;
}

void OponenteStockfish::cancelarBusqueda() {
    LightLock_Lock(&cerrojo_);
    cancelarSolicitado_ = true;
    jugadaLista_        = false;
    jugadaResultadoUCI_.clear();
    LightLock_Unlock(&cerrojo_);

    // Detener inmediatamente a Stockfish 11 antes de esperar al hilo (con reintento corto para no congelar UI)
    PuenteStockfish::detenerBusquedaInmediata();

    if (hiloBusqueda_ != nullptr) {
        PuenteStockfish::detenerBusquedaInmediata();
        threadJoin(hiloBusqueda_, U64_MAX);
        threadFree(hiloBusqueda_);
        hiloBusqueda_ = nullptr;
    }

    LightLock_Lock(&cerrojo_);
    pensando_ = false;
    LightLock_Unlock(&cerrojo_);
}

const char* OponenteStockfish::obtenerNombre() const {
    return perfil_.nombre;
}

} // namespace Ajedrez3DS
