#include "analisis/AnalizadorPartida.hpp"

#include "ajedrez/ValidadorReglas.hpp"
#include "graficos/RenderizadorTablero.hpp"
#include "nucleo/Constantes.hpp"
#include "nucleo/PersistenciaPartida.hpp"
#include "oponentes/OponenteMotorPropio.hpp"
#include "oponentes/OponenteStockfish.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>

namespace Ajedrez3DS {

namespace {

const PasoAnalisis PASO_VACIO{};

std::string extraerValorCabeceraPGN(const std::string& linea) {
    const std::size_t q1 = linea.find('"');
    if (q1 == std::string::npos) return "";
    const std::size_t q2 = linea.find('"', q1 + 1);
    if (q2 == std::string::npos) return "";
    return linea.substr(q1 + 1, q2 - q1 - 1);
}

/**
 * @brief Capa 3: Convierte centipeones (o mate) a probabilidad de victoria de Blancas [0..100].
 * Formula WDL estandar: 50 + 50 * (2 / (1 + exp(-0.00368208 * cp)) - 1).
 */
double calcularWinPorcentajeBlancas(int centipeones, int jugadasParaMate) {
    if (jugadasParaMate > 0) return 100.0;
    if (jugadasParaMate < 0) return 0.0;
    const double exponente = -0.00368208 * static_cast<double>(centipeones);
    return 50.0 + 50.0 * (2.0 / (1.0 + std::exp(exponente)) - 1.0);
}

/**
 * @brief Capa 3: Convierte perdida de Win% (deltaWin >= 0) a precision de jugada [0..100].
 */
float calcularPrecisionDesdeDeltaWin(double deltaWin) {
    if (deltaWin <= 0.0) return 100.0f;
    double acc = 103.1668 * std::exp(-0.04354 * deltaWin) - 3.1669;
    if (acc < 0.0) acc = 0.0;
    if (acc > 100.0) acc = 100.0;
    return static_cast<float>(acc);
}

int valorMaterialPieza(TipoPieza tipo) {
    switch (tipo) {
        case TipoPieza::Peon:    return 1;
        case TipoPieza::Caballo: return 3;
        case TipoPieza::Alfil:   return 3;
        case TipoPieza::Torre:   return 5;
        case TipoPieza::Dama:    return 9;
        default:                 return 0;
    }
}

int calcularMaterialBando(const Tablero& tablero, ColorPieza color) {
    int total = 0;
    for (int f = 0; f < 8; ++f) {
        for (int c = 0; c < 8; ++c) {
            const Pieza& p = tablero.obtenerPieza(Casilla{static_cast<int8_t>(f), static_cast<int8_t>(c)});
            if (!p.estaVacia() && p.color == color) {
                total += valorMaterialPieza(p.tipo);
            }
        }
    }
    return total;
}

/**
 * @brief Detecta si la jugada constituye un sacrificio tactico inmediato:
 *        - perdida neta de material propio, o
 *        - colocacion de una pieza de valor >= 3 en una casilla donde el rival
 *          puede capturarla legalmente con ganancia material.
 */
bool esSacrificioInmediato(const Tablero& tableroAntes,
                           const Tablero& tableroDespues,
                           const Movimiento& movJugado,
                           ColorPieza bando) {
    const int matAntes   = calcularMaterialBando(tableroAntes, bando);
    const int matDespues = calcularMaterialBando(tableroDespues, bando);
    if (matDespues < matAntes) {
        return true;
    }

    const Pieza piezaMovida = tableroDespues.obtenerPieza(movJugado.posicionDestino);
    const int valorMovida   = valorMaterialPieza(piezaMovida.tipo);
    if (valorMovida < 3) {
        return false;
    }

    ListaMovimientos respuestasRival;
    ValidadorReglas::generarTodosLosMovimientosLegales(tableroDespues, respuestasRival);
    for (std::size_t idx = 0; idx < respuestasRival.cantidad; ++idx) {
        const Movimiento& resp = respuestasRival.elementos[idx];
        if (resp.esCaptura && resp.posicionDestino == movJugado.posicionDestino) {
            const Pieza atacante = tableroDespues.obtenerPieza(resp.posicionOrigen);
            const int valorAtacante = valorMaterialPieza(atacante.tipo);
            if (valorAtacante > 0 && valorAtacante < valorMovida) {
                return true;
            }
        }
    }
    return false;
}

void acumularEtiquetaEnResumen(ResumenAnalisis& resumen, ClasificacionJugada clasif) {
    switch (clasif) {
        case ClasificacionJugada::Brillante:     ++resumen.brillantes; break;
        case ClasificacionJugada::Genial:
        case ClasificacionJugada::Mejor:         ++resumen.mejores; break;
        case ClasificacionJugada::Excelente:     ++resumen.excelentes; break;
        case ClasificacionJugada::Bueno:         ++resumen.buenas; break;
        case ClasificacionJugada::Libro:         ++resumen.libro; break;
        case ClasificacionJugada::Forzada:       ++resumen.forzadas; break;
        case ClasificacionJugada::Imprecision:   ++resumen.imprecisiones; break;
        case ClasificacionJugada::Error:         ++resumen.errores; break;
        case ClasificacionJugada::ErrorGarrafal: ++resumen.erroresGarrafales; break;
        default: break;
    }
}

} // namespace

std::vector<AnalizadorPartida::LineaApertura> AnalizadorPartida::cargarLibroAperturas() {
    std::vector<LineaApertura> libro;
    FILE* archivo = std::fopen(Constantes::RUTA_ROMFS_APERTURAS, "r");
    if (archivo == nullptr) {
        return libro;
    }

    char linea[256];
    while (std::fgets(linea, sizeof(linea), archivo) != nullptr) {
        std::string texto(linea);
        while (!texto.empty() && (texto.back() == '\n' || texto.back() == '\r')) {
            texto.pop_back();
        }
        const std::size_t sep = texto.find('|');
        if (sep != std::string::npos) {
            libro.push_back(LineaApertura{texto.substr(0, sep), texto.substr(sep + 1)});
        }
    }
    std::fclose(archivo);
    return libro;
}

std::string AnalizadorPartida::buscarApertura(const std::vector<LineaApertura>& libro,
                                              const std::string& prefijoUCI) {
    for (const auto& entrada : libro) {
        if (entrada.secuenciaUCI.rfind(prefijoUCI, 0) == 0) {
            return entrada.nombre;
        }
    }
    return "";
}

AnalizadorPartida::AnalizadorPartida() {
    LightLock_Init(&cerrojo_);
}

AnalizadorPartida::~AnalizadorPartida() {
    cancelarAnalisis();
}

void AnalizadorPartida::cancelarAnalisis() {
    cancelarSolicitado_.store(true, std::memory_order_release);
    // Detener inmediatamente cualquier busqueda activa de Stockfish 11 para que el hilo termine rapido
    OponenteStockfish::forzarDetencionWatchdog();

    if (hiloAnalisis_ != nullptr) {
        threadJoin(hiloAnalisis_, U64_MAX);
        threadFree(hiloAnalisis_);
        hiloAnalisis_ = nullptr;
    }

    analizando_.store(false, std::memory_order_release);
    cancelarSolicitado_.store(false, std::memory_order_release);
}

bool AnalizadorPartida::estaAnalizando() const {
    return analizando_.load(std::memory_order_acquire);
}

void AnalizadorPartida::obtenerProgreso(std::size_t& actualSalida, std::size_t& totalSalida) const {
    actualSalida = progresoActual_.load(std::memory_order_acquire);
    totalSalida  = progresoTotal_.load(std::memory_order_acquire);
}

uint32_t AnalizadorPartida::obtenerTiempoTotalMs() const {
    return tiempoTotalMs_.load(std::memory_order_acquire);
}

bool AnalizadorPartida::cargadoDesdeCache() const {
    return cargadoDesdeCache_.load(std::memory_order_acquire);
}

void AnalizadorPartida::obtenerMetricasMotor(uint32_t& msPorJugadaSalida, uint32_t& npsSalida) const {
    msPorJugadaSalida = ultimosMsJugada_.load(std::memory_order_acquire);
    npsSalida         = ultimosNps_.load(std::memory_order_acquire);
}

std::string AnalizadorPartida::calcularRutaCacheSD(const std::vector<Movimiento>& movimientos) {
    // Hash FNV-1a de 64 bits de la secuencia UCI exacta de la partida
    uint64_t hash = 14695981039346656037ULL;
    for (const auto& mov : movimientos) {
        char uci[6]{};
        mov.escribirFormatoUCI(uci);
        for (int k = 0; uci[k] != '\0'; ++k) {
            hash ^= static_cast<uint8_t>(uci[k]);
            hash *= 1099511628211ULL;
        }
        hash ^= static_cast<uint8_t>(' ');
        hash *= 1099511628211ULL;
    }

    char ruta[128];
    std::snprintf(ruta, sizeof(ruta), "sdmc:/3ds/chess_3ds/cache_analisis/%016llx.anl",
                  static_cast<unsigned long long>(hash));
    return std::string(ruta);
}

bool AnalizadorPartida::cargarCacheDesdeSD(const std::string& rutaArchivo,
                                           std::vector<PasoAnalisis>& pasos,
                                           ResumenAnalisis& resumenSalida) {
    if (rutaArchivo.empty() || pasos.empty()) {
        return false;
    }

    FILE* f = std::fopen(rutaArchivo.c_str(), "r");
    if (f == nullptr) {
        return false;
    }

    char linea[256];
    if (std::fgets(linea, sizeof(linea), f) == nullptr) {
        std::fclose(f);
        return false;
    }

    unsigned totalEsperado = 0;
    if (std::sscanf(linea, "ANL1 %u", &totalEsperado) != 1 || totalEsperado != static_cast<unsigned>(pasos.size() - 1)) {
        std::fclose(f);
        return false;
    }

    if (std::fgets(linea, sizeof(linea), f) == nullptr) {
        std::fclose(f);
        return false;
    }

    ResumenAnalisis res{};
    if (std::sscanf(linea, "SUM %f %f %d %d %d %d %d %d %d %d %d",
                    &res.precisionBlancas,
                    &res.precisionNegras,
                    &res.brillantes,
                    &res.mejores,
                    &res.excelentes,
                    &res.buenas,
                    &res.libro,
                    &res.forzadas,
                    &res.imprecisiones,
                    &res.errores,
                    &res.erroresGarrafales) != 11) {
        std::fclose(f);
        return false;
    }

    for (std::size_t idx = 1; idx < pasos.size(); ++idx) {
        if (std::fgets(linea, sizeof(linea), f) == nullptr) {
            std::fclose(f);
            return false;
        }
        // Quitar salto de linea
        std::size_t len = std::strlen(linea);
        while (len > 0 && (linea[len - 1] == '\n' || linea[len - 1] == '\r')) {
            linea[--len] = '\0';
        }

        int    evalCp    = 0;
        int    mate      = 0;
        int    perdCp    = 0;
        double dWin      = 0.0;
        float  acc       = 100.0f;
        int    clasifInt = 0;
        char   bestUci[12]{};
        int    offsetAp  = 0;

        if (std::sscanf(linea, "%d|%d|%d|%lf|%f|%d|%11[^|]|%n",
                        &evalCp, &mate, &perdCp, &dWin, &acc, &clasifInt, bestUci, &offsetAp) < 7) {
            std::fclose(f);
            return false;
        }

        PasoAnalisis& paso = pasos[idx];
        paso.evaluacionCentipeones = evalCp;
        paso.jugadasParaMate       = mate;
        paso.perdidaCentipeones    = perdCp;
        paso.deltaWin              = dWin;
        paso.precisionJugada       = acc;
        paso.clasificacion         = static_cast<ClasificacionJugada>(clasifInt);
        paso.movimientoJugado.clasificacion = paso.clasificacion;
        if (std::strcmp(bestUci, "-") != 0) {
            paso.mejorJugadaSugerida = Movimiento::desdeFormatoUCI(bestUci);
        }
        if (offsetAp > 0 && static_cast<std::size_t>(offsetAp) < len) {
            paso.nombreApertura = std::string(linea + offsetAp);
        } else {
            paso.nombreApertura.clear();
        }
        paso.evaluado = true;
    }

    std::fclose(f);
    resumenSalida = res;
    return true;
}

void AnalizadorPartida::guardarCacheEnSD(const std::string& rutaArchivo,
                                         const std::vector<PasoAnalisis>& pasos,
                                         const ResumenAnalisis& resumen) {
    if (rutaArchivo.empty() || pasos.size() <= 1) {
        return;
    }

    mkdir("sdmc:/3ds", 0777);
    mkdir("sdmc:/3ds/chess_3ds", 0777);
    mkdir("sdmc:/3ds/chess_3ds/cache_analisis", 0777);

    FILE* f = std::fopen(rutaArchivo.c_str(), "w");
    if (f == nullptr) {
        return;
    }

    std::fprintf(f, "ANL1 %u\n", static_cast<unsigned>(pasos.size() - 1));
    std::fprintf(f, "SUM %.2f %.2f %d %d %d %d %d %d %d %d %d\n",
                 static_cast<double>(resumen.precisionBlancas),
                 static_cast<double>(resumen.precisionNegras),
                 resumen.brillantes,
                 resumen.mejores,
                 resumen.excelentes,
                 resumen.buenas,
                 resumen.libro,
                 resumen.forzadas,
                 resumen.imprecisiones,
                 resumen.errores,
                 resumen.erroresGarrafales);

    for (std::size_t idx = 1; idx < pasos.size(); ++idx) {
        const PasoAnalisis& p = pasos[idx];
        char bestUci[8] = "-";
        if (p.mejorJugadaSugerida.esValido()) {
            p.mejorJugadaSugerida.escribirFormatoUCI(bestUci);
        }
        std::fprintf(f, "%d|%d|%d|%.3f|%.2f|%d|%s|%s\n",
                     p.evaluacionCentipeones,
                     p.jugadasParaMate,
                     p.perdidaCentipeones,
                     p.deltaWin,
                     static_cast<double>(p.precisionJugada),
                     static_cast<int>(p.clasificacion),
                     bestUci,
                     p.nombreApertura.c_str());
    }

    std::fclose(f);
}

void AnalizadorPartida::analizarHistorial(const HistorialPartida& historial,
                                          const std::string& tituloPartida,
                                          bool guardarErroresEnDiario) {
    cancelarAnalisis();

    // Consultar modelo de consola e inicializar Stockfish 11 SIEMPRE en el hilo principal
    // (APT_CheckNew3DS usa IPC apt:U y NO es seguro llamarlo desde un hilo secundario)
    bool esNew3DSLocal = false;
    APT_CheckNew3DS(&esNew3DSLocal);
    OponenteStockfish::inicializarMotorGlobal(esNew3DSLocal);

    const std::vector<Movimiento> movsBrutos = historial.obtenerMovimientos();

    // Validar legalidad de cada jugada contra tableroSim antes de analizar (protege frente a
    // historiales cortos de 1-2 jugadas o desincronizaciones en partidas online abortadas)
    std::vector<Movimiento> movsLocales;
    movsLocales.reserve(movsBrutos.size());
    std::vector<PasoAnalisis> pasosIniciales;
    pasosIniciales.reserve(movsBrutos.size() + 1);

    Tablero tableroSim;
    tableroSim.reiniciarPosicionInicial();

    PasoAnalisis paso0;
    paso0.tableroResultante     = tableroSim;
    paso0.evaluacionCentipeones = 0;
    paso0.evaluado              = true;
    paso0.nombreApertura        = "Posicion inicial";
    pasosIniciales.push_back(paso0);

    for (std::size_t i = 0; i < movsBrutos.size(); ++i) {
        Movimiento movValido;
        if (!ValidadorReglas::esMovimientoLegal(tableroSim,
                                                movsBrutos[i].posicionOrigen,
                                                movsBrutos[i].posicionDestino,
                                                movValido)) {
            break;
        }
        if (movsBrutos[i].coronacion != TipoPieza::Ninguna) {
            movValido.coronacion = movsBrutos[i].coronacion;
        }
        tableroSim.aplicarMovimiento(movValido);
        movsLocales.push_back(movValido);

        PasoAnalisis pasoPendiente;
        pasoPendiente.tableroResultante = tableroSim;
        pasoPendiente.movimientoJugado  = movValido;
        pasoPendiente.evaluado          = false;
        pasosIniciales.push_back(pasoPendiente);
    }

    const std::size_t totalMovs = movsLocales.size();
    const std::string rutaCache = calcularRutaCacheSD(movsLocales);

    // Comprobar si ya existe cache valido en SD antes de lanzar Stockfish
    ResumenAnalisis resumenCache{};
    if (totalMovs > 0 && cargarCacheDesdeSD(rutaCache, pasosIniciales, resumenCache)) {
        LightLock_Lock(&cerrojo_);
        movimientosTrabajo_    = movsLocales;
        rutaCacheTrabajo_      = rutaCache;
        esNew3DSTrabajo_       = esNew3DSLocal;
        tituloPartida_         = tituloPartida;
        guardarErroresTrabajo_ = guardarErroresEnDiario;
        pasos_                 = std::move(pasosIniciales);
        resumen_               = resumenCache;
        indiceActual_          = (pasos_.size() > 1) ? 1 : 0;
        LightLock_Unlock(&cerrojo_);

        progresoActual_.store(totalMovs, std::memory_order_release);
        progresoTotal_.store(totalMovs, std::memory_order_release);
        tiempoTotalMs_.store(0, std::memory_order_release);
        cargadoDesdeCache_.store(true, std::memory_order_release);
        cancelarSolicitado_.store(false, std::memory_order_release);
        analizando_.store(false, std::memory_order_release);
        return;
    }

    LightLock_Lock(&cerrojo_);
    movimientosTrabajo_    = movsLocales;
    rutaCacheTrabajo_      = rutaCache;
    esNew3DSTrabajo_       = esNew3DSLocal;
    tituloPartida_         = tituloPartida;
    guardarErroresTrabajo_ = guardarErroresEnDiario;
    pasos_                 = std::move(pasosIniciales);
    resumen_               = ResumenAnalisis{};
    indiceActual_          = (pasos_.size() > 1) ? 1 : 0;
    LightLock_Unlock(&cerrojo_);

    progresoActual_.store(0, std::memory_order_release);
    progresoTotal_.store(totalMovs, std::memory_order_release);
    tiempoTotalMs_.store(0, std::memory_order_release);
    cargadoDesdeCache_.store(false, std::memory_order_release);
    ultimosMsJugada_.store(0, std::memory_order_release);
    ultimosNps_.store(0, std::memory_order_release);
    cancelarSolicitado_.store(false, std::memory_order_release);

    if (totalMovs == 0) {
        analizando_.store(false, std::memory_order_release);
        return;
    }

    analizando_.store(true, std::memory_order_release);

    s32 prioMain = 0x30;
    svcGetThreadPriority(&prioMain, CUR_THREAD_HANDLE);
    s32 prioHilo = esNew3DSLocal ? (prioMain + 2) : (prioMain + 4);
    if (prioHilo < 0x32) prioHilo = 0x32;
    if (prioHilo > 0x3E) prioHilo = 0x3E;

    // Pila dedicada amplia de 256 KB para evitar stack overflow con Stockfish 11 en hardware real.
    // - New 3DS: Core 2 (100% dedicado gracias a CanAccessCore2: true en meta/cia_workaround.rsf)
    // - Old 3DS: Core 1 (con fallback seguro a -2 si el entorno no permite fijar afinidad)
    constexpr std::size_t PILA_HILO_ANALISIS = 256 * 1024;
    const int nucleoObjetivo = esNew3DSLocal ? 2 : 1;
    hiloAnalisis_ = threadCreate(&AnalizadorPartida::funcionHiloAnalisis,
                                 this,
                                 PILA_HILO_ANALISIS,
                                 prioHilo,
                                 nucleoObjetivo,
                                 false);
    if (hiloAnalisis_ == nullptr && esNew3DSLocal) {
        hiloAnalisis_ = threadCreate(&AnalizadorPartida::funcionHiloAnalisis,
                                     this,
                                     PILA_HILO_ANALISIS,
                                     prioHilo,
                                     1,
                                     false);
    }
    if (hiloAnalisis_ == nullptr) {
        hiloAnalisis_ = threadCreate(&AnalizadorPartida::funcionHiloAnalisis,
                                     this,
                                     PILA_HILO_ANALISIS,
                                     prioHilo,
                                     -2,
                                     false);
    }
    if (hiloAnalisis_ == nullptr) {
        ejecutarAnalisisEnHilo();
    }
}

void AnalizadorPartida::funcionHiloAnalisis(void* arg) {
    auto* self = static_cast<AnalizadorPartida*>(arg);
    if (self != nullptr) {
        self->ejecutarAnalisisEnHilo();
    }
}

void AnalizadorPartida::ejecutarAnalisisEnHilo() {
    const u64 inicioMs = osGetTime();
    const std::vector<LineaApertura> libro = cargarLibroAperturas();
    const std::size_t totalMovs = movimientosTrabajo_.size();

    Tablero tableroActual;
    tableroActual.reiniciarPosicionInicial();

    std::string prefijoUCI;
    const bool esNew3DSLocal = esNew3DSTrabajo_;

    // Cache de 1 sola pasada (Capa 2): la evaluacion post-jugada de i se reutiliza
    // como evaluacion pre-jugada de i+1, reduciendo a la mitad las llamadas a Stockfish.
    bool       tieneEvalPreCache = false;
    int        evalPreBlancas    = 0;
    int        matePreBlancas    = 0;
    Movimiento mejorMovPreCache;

    ResumenAnalisis resumenLocal{};
    double sumaAccBlancas   = 0.0;
    double sumaAccNegras    = 0.0;
    int    conteoBlancas    = 0;
    int    conteoNegras     = 0;

    for (std::size_t i = 0; i < totalMovs; ++i) {
        if (cancelarSolicitado_.load(std::memory_order_acquire)) {
            break;
        }
        progresoActual_.store(i + 1, std::memory_order_release);

        const Movimiento& movJugado = movimientosTrabajo_[i];
        const ColorPieza  bando     = tableroActual.obtenerTurnoActual();
        const std::string fenAntes  = tableroActual.obtenerNotacionFEN();

        Tablero tableroDespues = tableroActual;
        tableroDespues.aplicarMovimiento(movJugado);

        if (!prefijoUCI.empty()) prefijoUCI.push_back(' ');
        prefijoUCI += movJugado.aFormatoUCI();

        const std::string apertura = buscarApertura(libro, prefijoUCI);
        ListaMovimientos legalesAntes;
        ValidadorReglas::generarTodosLosMovimientosLegales(tableroActual, legalesAntes);
        const EstadoPartida estadoDespues = ValidadorReglas::evaluarEstadoPartida(tableroDespues);

        const bool esMateBlancas = (estadoDespues == EstadoPartida::JaqueMateBlancasGanan);
        const bool esMateNegras  = (estadoDespues == EstadoPartida::JaqueMateNegrasGanan);
        const bool esAhogado     = (estadoDespues == EstadoPartida::TablasAhogado);

        int                 evalDespuesBlancas = 0;
        int                 mateDespuesBlancas = 0;
        Movimiento          mejorMovSugerido;
        double              deltaWin           = 0.0;
        float               precisionJugada    = 100.0f;
        int                 perdidaCp          = 0;
        ClasificacionJugada clasif             = ClasificacionJugada::Bueno;

        // ====================================================================
        // CAPA 1: Filtros rapidos en C++ (cero llamadas a Stockfish)
        // ====================================================================
        if (!apertura.empty()) {
            // 1A. Jugada teorica dentro del libro de aperturas
            clasif             = ClasificacionJugada::Libro;
            mejorMovSugerido   = movJugado;
            evalDespuesBlancas = OponenteMotorPropio::evaluarPosicionCentipeones(tableroDespues);
            mateDespuesBlancas = 0;
            deltaWin           = 0.0;
            precisionJugada    = 100.0f;
            tieneEvalPreCache  = false;
        } else if (legalesAntes.cantidad == 1) {
            // 1B. Unica jugada legal disponible -> Forzada
            clasif           = ClasificacionJugada::Forzada;
            mejorMovSugerido = movJugado;
            if (esMateBlancas) {
                evalDespuesBlancas = 10000;
                mateDespuesBlancas = 1;
            } else if (esMateNegras) {
                evalDespuesBlancas = -10000;
                mateDespuesBlancas = -1;
            } else if (esAhogado) {
                evalDespuesBlancas = 0;
                mateDespuesBlancas = 0;
            } else {
                evalDespuesBlancas = tieneEvalPreCache
                                         ? evalPreBlancas
                                         : OponenteMotorPropio::evaluarPosicionCentipeones(tableroDespues);
                mateDespuesBlancas = tieneEvalPreCache ? matePreBlancas : 0;
            }
            deltaWin          = 0.0;
            precisionJugada   = 100.0f;
            tieneEvalPreCache = false;
        } else if (esMateBlancas || esMateNegras || esAhogado) {
            // 1C. Mate o ahogado inmediato sin necesidad de buscar en Stockfish
            if (esMateBlancas || esMateNegras) {
                evalDespuesBlancas = esMateBlancas ? 10000 : -10000;
                mateDespuesBlancas = esMateBlancas ? 1 : -1;
                mejorMovSugerido   = movJugado;
                clasif             = ClasificacionJugada::Mejor;
                deltaWin           = 0.0;
                precisionJugada    = 100.0f;
            } else {
                // Ahogado: evaluar si el bando desperdicio ventaja ganadora
                const int evalAntesCp = tieneEvalPreCache
                                            ? evalPreBlancas
                                            : OponenteMotorPropio::evaluarPosicionCentipeones(tableroActual);
                const int mateAntes   = tieneEvalPreCache ? matePreBlancas : 0;
                const double winAntesBlancas = calcularWinPorcentajeBlancas(evalAntesCp, mateAntes);
                const double winAntesBando   = (bando == ColorPieza::Blancas)
                                                   ? winAntesBlancas
                                                   : (100.0 - winAntesBlancas);
                evalDespuesBlancas = 0;
                mateDespuesBlancas = 0;
                mejorMovSugerido   = tieneEvalPreCache ? mejorMovPreCache : movJugado;
                deltaWin           = std::max(0.0, winAntesBando - 50.0);
                precisionJugada    = calcularPrecisionDesdeDeltaWin(deltaWin);
                if (deltaWin <= 0.5)       clasif = ClasificacionJugada::Mejor;
                else if (deltaWin <= 2.0)  clasif = ClasificacionJugada::Excelente;
                else if (deltaWin <= 5.0)  clasif = ClasificacionJugada::Bueno;
                else if (deltaWin <= 10.0) clasif = ClasificacionJugada::Imprecision;
                else if (deltaWin <= 20.0) clasif = ClasificacionJugada::Error;
                else                       clasif = ClasificacionJugada::ErrorGarrafal;
            }
            tieneEvalPreCache = false;
        } else {
            // ================================================================
            // CAPA 2: Stockfish 11 acotado en 1 sola pasada (reutiliza cache)
            // ================================================================
            if (!tieneEvalPreCache) {
                const u64 t0 = osGetTime();
                uint64_t nodosPre = 0;
                mejorMovPreCache = OponenteStockfish::evaluarPosicionParaAnalisis(
                    tableroActual, evalPreBlancas, esNew3DSLocal, &matePreBlancas, &nodosPre
                );
                const uint32_t dtPre = static_cast<uint32_t>(std::max<u64>(1ULL, osGetTime() - t0));
                ultimosMsJugada_.store(dtPre, std::memory_order_release);
                ultimosNps_.store(static_cast<uint32_t>((nodosPre * 1000ULL) / dtPre), std::memory_order_release);
                if (cancelarSolicitado_.load(std::memory_order_acquire)) {
                    break;
                }
                tieneEvalPreCache = true;
            }

            const int        evalAntesCp      = evalPreBlancas;
            const int        mateAntes        = matePreBlancas;
            const Movimiento mejorMovAntes    = mejorMovPreCache;
            mejorMovSugerido                  = mejorMovAntes;

            const bool coincideConMejor = (mejorMovAntes.esValido() &&
                                           movJugado.aFormatoUCI() == mejorMovAntes.aFormatoUCI());

            // Evaluamos la posicion resultante UNA sola vez: sirve como post-jugada de i
            // y queda lista en cache como pre-jugada de i+1 (corta llamadas a la mitad).
            Movimiento mejorMovDespues;
            if (coincideConMejor && (i + 1 == totalMovs)) {
                // Ultima jugada de la partida y ya coincide con bestmove: reutilizamos directo
                evalDespuesBlancas = evalAntesCp;
                mateDespuesBlancas = mateAntes;
                tieneEvalPreCache  = false;
            } else {
                const u64 t1 = osGetTime();
                uint64_t nodosPost = 0;
                mejorMovDespues = OponenteStockfish::evaluarPosicionParaAnalisis(
                    tableroDespues, evalDespuesBlancas, esNew3DSLocal, &mateDespuesBlancas, &nodosPost
                );
                const uint32_t dtPost = static_cast<uint32_t>(std::max<u64>(1ULL, osGetTime() - t1));
                ultimosMsJugada_.store(dtPost, std::memory_order_release);
                ultimosNps_.store(static_cast<uint32_t>((nodosPost * 1000ULL) / dtPost), std::memory_order_release);
                if (cancelarSolicitado_.load(std::memory_order_acquire)) {
                    break;
                }
                evalPreBlancas    = evalDespuesBlancas;
                matePreBlancas    = mateDespuesBlancas;
                mejorMovPreCache  = mejorMovDespues;
                tieneEvalPreCache = true;
            }

            // ================================================================
            // CAPA 3: Puntuacion WDL (Win%), etiquetas y precision en C++
            // ================================================================
            const double winAntesBlancas   = calcularWinPorcentajeBlancas(evalAntesCp, mateAntes);
            const double winDespuesBlancas = calcularWinPorcentajeBlancas(evalDespuesBlancas, mateDespuesBlancas);
            const double winAntesBando     = (bando == ColorPieza::Blancas)
                                                 ? winAntesBlancas
                                                 : (100.0 - winAntesBlancas);
            const double winDespuesBando   = (bando == ColorPieza::Blancas)
                                                 ? winDespuesBlancas
                                                 : (100.0 - winDespuesBlancas);

            deltaWin        = std::max(0.0, winAntesBando - winDespuesBando);
            precisionJugada = calcularPrecisionDesdeDeltaWin(deltaWin);
            perdidaCp       = (bando == ColorPieza::Blancas)
                                  ? (evalAntesCp - evalDespuesBlancas)
                                  : (evalDespuesBlancas - evalAntesCp);

            const bool sacrificio = esSacrificioInmediato(tableroActual, tableroDespues, movJugado, bando);
            const bool rivalTieneMate = (bando == ColorPieza::Blancas)
                                            ? (mateDespuesBlancas < 0 || mateAntes < 0)
                                            : (mateDespuesBlancas > 0 || mateAntes > 0);
            const bool esBrillanteValida =
                sacrificio &&
                !rivalTieneMate &&
                (winDespuesBando >= 30.0) &&
                (winAntesBando < 85.0) &&
                (deltaWin <= 1.0) &&
                (coincideConMejor || perdidaCp <= 30);

            if (esBrillanteValida) {
                clasif = ClasificacionJugada::Brillante;
            } else if (coincideConMejor || deltaWin <= 0.5) {
                clasif = ClasificacionJugada::Mejor;
            } else if (deltaWin <= 2.0) {
                clasif = ClasificacionJugada::Excelente;
            } else if (deltaWin <= 5.0) {
                clasif = ClasificacionJugada::Bueno;
            } else if (deltaWin <= 10.0) {
                clasif = ClasificacionJugada::Imprecision;
            } else if (deltaWin <= 20.0) {
                clasif = ClasificacionJugada::Error;
            } else {
                clasif = ClasificacionJugada::ErrorGarrafal;
                if (guardarErroresTrabajo_ && mejorMovAntes.esValido()) {
                    RegistroErrorGrave reg;
                    reg.titulo           = "Error en jugada " + std::to_string((i / 2) + 1);
                    reg.notacionFen      = fenAntes;
                    reg.jugadaErroneaUCI = movJugado.aFormatoUCI();
                    reg.mejorJugadaUCI   = mejorMovAntes.aFormatoUCI();
                    PersistenciaPartida::registrarErrorGrave(reg);
                }
            }
        }

        acumularEtiquetaEnResumen(resumenLocal, clasif);
        if (bando == ColorPieza::Blancas) {
            sumaAccBlancas += static_cast<double>(precisionJugada);
            ++conteoBlancas;
        } else {
            sumaAccNegras += static_cast<double>(precisionJugada);
            ++conteoNegras;
        }

        resumenLocal.precisionBlancas = (conteoBlancas > 0)
                                            ? static_cast<float>(sumaAccBlancas / conteoBlancas)
                                            : 100.0f;
        resumenLocal.precisionNegras  = (conteoNegras > 0)
                                            ? static_cast<float>(sumaAccNegras / conteoNegras)
                                            : 100.0f;

        // Publicar este paso en vivo (Streaming) bajo cerrojo para que la UI lo muestre al instante
        LightLock_Lock(&cerrojo_);
        if (i + 1 < pasos_.size()) {
            PasoAnalisis& pasoDestino = pasos_[i + 1];
            pasoDestino.movimientoJugado.clasificacion = clasif;
            pasoDestino.mejorJugadaSugerida            = mejorMovSugerido;
            pasoDestino.evaluacionCentipeones          = evalDespuesBlancas;
            pasoDestino.jugadasParaMate                = mateDespuesBlancas;
            pasoDestino.perdidaCentipeones             = perdidaCp;
            pasoDestino.deltaWin                       = deltaWin;
            pasoDestino.precisionJugada                = precisionJugada;
            pasoDestino.clasificacion                  = clasif;
            pasoDestino.nombreApertura                 = apertura;
            pasoDestino.evaluado                       = true;
        }
        resumen_ = resumenLocal;
        LightLock_Unlock(&cerrojo_);

        progresoActual_.store(i + 1, std::memory_order_release);
        tiempoTotalMs_.store(static_cast<uint32_t>(osGetTime() - inicioMs), std::memory_order_release);

        tableroActual = tableroDespues;
    }

    const bool completadoSinCancelar = !cancelarSolicitado_.load(std::memory_order_acquire);
    const uint32_t duracionTotalMs   = static_cast<uint32_t>(osGetTime() - inicioMs);
    tiempoTotalMs_.store(duracionTotalMs, std::memory_order_release);

    // Al completarse al 100%, guardar cache ligero en SD para carga instantanea futura
    if (completadoSinCancelar && totalMovs > 0 && !rutaCacheTrabajo_.empty()) {
        std::vector<PasoAnalisis> copiaParaCache;
        LightLock_Lock(&cerrojo_);
        copiaParaCache = pasos_;
        LightLock_Unlock(&cerrojo_);
        guardarCacheEnSD(rutaCacheTrabajo_, copiaParaCache, resumenLocal);
    }

    analizando_.store(false, std::memory_order_release);
}

void AnalizadorPartida::analizarPartidaHistorica(const PartidaHistorica& partida) {
    HistorialPartida historialTemp;
    Tablero tableroSim;
    tableroSim.reiniciarPosicionInicial();

    for (const auto& uci : partida.jugadasUCI) {
        Movimiento parsed = Movimiento::desdeFormatoUCI(uci);
        Movimiento validado;
        if (ValidadorReglas::esMovimientoLegal(tableroSim, parsed.posicionOrigen, parsed.posicionDestino, validado)) {
            if (parsed.coronacion != TipoPieza::Ninguna) {
                validado.coronacion = parsed.coronacion;
            }
            tableroSim.aplicarMovimiento(validado);
            historialTemp.registrarMovimiento(validado);
        }
    }

    analizarHistorial(historialTemp, partida.titulo, false);
}

std::vector<PartidaHistorica> AnalizadorPartida::cargarPartidasHistoricas() {
    std::vector<PartidaHistorica> lista;
    FILE* archivo = std::fopen(Constantes::RUTA_ROMFS_HISTORICAS, "r");
    if (archivo == nullptr) {
        return lista;
    }

    PartidaHistorica actual;
    bool tieneDatos = false;
    char lineaBuf[512];

    while (std::fgets(lineaBuf, sizeof(lineaBuf), archivo) != nullptr) {
        std::string linea(lineaBuf);
        while (!linea.empty() && (linea.back() == '\n' || linea.back() == '\r')) {
            linea.pop_back();
        }
        if (linea.empty()) {
            continue;
        }

        if (linea[0] == '[') {
            if (linea.rfind("[Event ", 0) == 0) {
                if (tieneDatos && !actual.jugadasUCI.empty()) {
                    lista.push_back(actual);
                    actual = PartidaHistorica{};
                }
                actual.titulo = extraerValorCabeceraPGN(linea);
                tieneDatos    = true;
            } else if (linea.rfind("[White ", 0) == 0) {
                actual.blancas = extraerValorCabeceraPGN(linea);
            } else if (linea.rfind("[Black ", 0) == 0) {
                actual.negras = extraerValorCabeceraPGN(linea);
            } else if (linea.rfind("[Result ", 0) == 0) {
                actual.resultado = extraerValorCabeceraPGN(linea);
            }
        } else {
            // Extraer tokens UCI (4 o 5 caracteres que empiezan por a..h)
            std::size_t pos = 0;
            while (pos < linea.size()) {
                while (pos < linea.size() && linea[pos] == ' ') ++pos;
                std::size_t fin = linea.find(' ', pos);
                if (fin == std::string::npos) fin = linea.size();
                std::string token = linea.substr(pos, fin - pos);
                if (token.size() >= 4 && token.size() <= 5 &&
                    token[0] >= 'a' && token[0] <= 'h' &&
                    token[1] >= '1' && token[1] <= '8' &&
                    token[2] >= 'a' && token[2] <= 'h' &&
                    token[3] >= '1' && token[3] <= '8') {
                    actual.jugadasUCI.push_back(token);
                }
                pos = fin + 1;
            }
        }
    }

    if (tieneDatos && !actual.jugadasUCI.empty()) {
        lista.push_back(actual);
    }

    std::fclose(archivo);
    return lista;
}

void AnalizadorPartida::irAlInicio() {
    indiceActual_ = 0;
}

void AnalizadorPartida::jugadaAnterior() {
    if (indiceActual_ > 0) {
        --indiceActual_;
    }
}

void AnalizadorPartida::jugadaSiguiente() {
    if (indiceActual_ + 1 < pasos_.size()) {
        ++indiceActual_;
    }
}

void AnalizadorPartida::irAlFinal() {
    if (!pasos_.empty()) {
        indiceActual_ = pasos_.size() - 1;
    }
}

const PasoAnalisis& AnalizadorPartida::obtenerPasoActual() const {
    if (pasos_.empty() || indiceActual_ >= pasos_.size()) {
        return PASO_VACIO;
    }
    return pasos_[indiceActual_];
}

PasoAnalisis AnalizadorPartida::obtenerPasoActualCopia() const {
    LightLock_Lock(&cerrojo_);
    PasoAnalisis copia = (!pasos_.empty() && indiceActual_ < pasos_.size())
                             ? pasos_[indiceActual_]
                             : PASO_VACIO;
    LightLock_Unlock(&cerrojo_);
    return copia;
}

ResumenAnalisis AnalizadorPartida::obtenerResumenAnalisisCopia() const {
    LightLock_Lock(&cerrojo_);
    ResumenAnalisis copia = resumen_;
    LightLock_Unlock(&cerrojo_);
    return copia;
}

void AnalizadorPartida::dibujarBarraEvaluacion(float posicionX,
                                               float posicionY,
                                               float ancho,
                                               float alto,
                                               float profundidadZ,
                                               int evaluacionCentipeones) {
    // Acotar visualmente a [-800, +800] centipeones (+8 peones)
    int evalAcotada = evaluacionCentipeones;
    if (evalAcotada > 800) evalAcotada = 800;
    if (evalAcotada < -800) evalAcotada = -800;

    const float proporcionBlancas = 0.5f + (static_cast<float>(evalAcotada) / 1600.0f);
    const float altoBlancas       = alto * proporcionBlancas;
    const float altoNegras        = alto - altoBlancas;

    // Parte superior: Negras (oscuro); parte inferior: Blancas (claro)
    C2D_DrawRectSolid(posicionX, posicionY, profundidadZ, ancho, altoNegras, C2D_Color32(36, 38, 46, 255));
    C2D_DrawRectSolid(posicionX, posicionY + altoNegras, profundidadZ, ancho, altoBlancas, C2D_Color32(238, 234, 222, 255));
    // Marca central de igualdad (0.0)
    C2D_DrawRectSolid(posicionX, posicionY + (alto * 0.5f) - 1.0f, profundidadZ + 0.01f, ancho, 2.0f, C2D_Color32(245, 198, 72, 220));
}

void AnalizadorPartida::dibujarFlechaMejorJugada(const Movimiento& mejorJugada, float profundidadZ) {
    if (!mejorJugada.esValido()) {
        return;
    }

    float ox = 0.0f, oy = 0.0f, dx = 0.0f, dy = 0.0f;
    RenderizadorTablero::calcularCoordenadasCasilla(mejorJugada.posicionOrigen, ox, oy);
    RenderizadorTablero::calcularCoordenadasCasilla(mejorJugada.posicionDestino, dx, dy);

    const float x1 = ox + (Constantes::TAMANO_CASILLA_PX * 0.5f);
    const float y1 = oy + (Constantes::TAMANO_CASILLA_PX * 0.5f);
    const float x2 = dx + (Constantes::TAMANO_CASILLA_PX * 0.5f);
    const float y2 = dy + (Constantes::TAMANO_CASILLA_PX * 0.5f);

    const float vx = x2 - x1;
    const float vy = y2 - y1;
    const float len = std::sqrt(vx * vx + vy * vy);
    if (len < 4.0f) {
        return;
    }

    const float ux = vx / len;
    const float uy = vy / len;
    const float px = -uy;
    const float py = ux;

    const uint32_t colorFlecha = C2D_Color32(72, 214, 128, 215);

    // Cuerpo de la flecha
    const float finLineaX = x2 - ux * 8.0f;
    const float finLineaY = y2 - uy * 8.0f;
    C2D_DrawLine(x1, y1, colorFlecha, finLineaX, finLineaY, colorFlecha, 4.5f, profundidadZ);

    // Punta triangular de la flecha (primitiva nativa citro2d, cero VRAM)
    const float baseX = x2 - ux * 10.0f;
    const float baseY = y2 - uy * 10.0f;
    C2D_DrawTriangle(x2, y2, colorFlecha,
                     baseX + px * 6.0f, baseY + py * 6.0f, colorFlecha,
                     baseX - px * 6.0f, baseY - py * 6.0f, colorFlecha,
                     profundidadZ);
}

} // namespace Ajedrez3DS
