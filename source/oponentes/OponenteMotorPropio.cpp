#include "oponentes/OponenteMotorPropio.hpp"

#include "ajedrez/ValidadorReglas.hpp"
#include "nucleo/PersistenciaPartida.hpp"

#include <algorithm>
#include <ctime>

namespace Ajedrez3DS {

namespace {

constexpr int INFINITO_EVAL = 100000;
constexpr int VALOR_MATE    = 50000;

int valorMaterialPieza(TipoPieza tipo) {
    switch (tipo) {
        case TipoPieza::Peon:    return 100;
        case TipoPieza::Caballo: return 320;
        case TipoPieza::Alfil:   return 330;
        case TipoPieza::Torre:   return 500;
        case TipoPieza::Dama:    return 900;
        case TipoPieza::Rey:     return 20000;
        default:                 return 0;
    }
}

// Tablas pieza-casilla (PST) desde la perspectiva de las Blancas (fila 0 = rango 8 arriba)
constexpr int PST_PEON[8][8] = {
    { 0,  0,  0,  0,  0,  0,  0,  0},
    {50, 50, 50, 50, 50, 50, 50, 50},
    {10, 10, 20, 30, 30, 20, 10, 10},
    { 5,  5, 10, 25, 25, 10,  5,  5},
    { 0,  0,  0, 22, 22,  0,  0,  0},
    { 5, -5,-10,  0,  0,-10, -5,  5},
    { 5, 10, 10,-20,-20, 10, 10,  5},
    { 0,  0,  0,  0,  0,  0,  0,  0}
};

constexpr int PST_CABALLO[8][8] = {
    {-50,-40,-30,-30,-30,-30,-40,-50},
    {-40,-20,  0,  0,  0,  0,-20,-40},
    {-30,  0, 10, 15, 15, 10,  0,-30},
    {-30,  5, 15, 20, 20, 15,  5,-30},
    {-30,  0, 15, 20, 20, 15,  0,-30},
    {-30,  5, 10, 15, 15, 10,  5,-30},
    {-40,-20,  0,  5,  5,  0,-20,-40},
    {-50,-40,-30,-30,-30,-30,-40,-50}
};

constexpr int PST_ALFIL[8][8] = {
    {-20,-10,-10,-10,-10,-10,-10,-20},
    {-10,  0,  0,  0,  0,  0,  0,-10},
    {-10,  0,  8, 12, 12,  8,  0,-10},
    {-10,  5,  8, 12, 12,  8,  5,-10},
    {-10,  0, 10, 12, 12, 10,  0,-10},
    {-10, 10, 10, 10, 10, 10, 10,-10},
    {-10,  5,  0,  0,  0,  0,  5,-10},
    {-20,-10,-10,-10,-10,-10,-10,-20}
};

constexpr int PST_TORRE[8][8] = {
    { 0,  0,  0,  0,  0,  0,  0,  0},
    { 5, 10, 10, 10, 10, 10, 10,  5},
    {-5,  0,  0,  0,  0,  0,  0, -5},
    {-5,  0,  0,  0,  0,  0,  0, -5},
    {-5,  0,  0,  0,  0,  0,  0, -5},
    {-5,  0,  0,  0,  0,  0,  0, -5},
    {-5,  0,  0,  0,  0,  0,  0, -5},
    { 0,  0,  0,  6,  6,  0,  0,  0}
};

constexpr int PST_DAMA[8][8] = {
    {-20,-10,-10, -5, -5,-10,-10,-20},
    {-10,  0,  0,  0,  0,  0,  0,-10},
    {-10,  0,  5,  5,  5,  5,  0,-10},
    { -5,  0,  5,  6,  6,  5,  0, -5},
    {  0,  0,  5,  6,  6,  5,  0, -5},
    {-10,  5,  5,  5,  5,  5,  0,-10},
    {-10,  0,  5,  0,  0,  0,  0,-10},
    {-20,-10,-10, -5, -5,-10,-10,-20}
};

constexpr int PST_REY[8][8] = {
    {-30,-40,-40,-50,-50,-40,-40,-30},
    {-30,-40,-40,-50,-50,-40,-40,-30},
    {-30,-40,-40,-50,-50,-40,-40,-30},
    {-30,-40,-40,-50,-50,-40,-40,-30},
    {-20,-30,-30,-40,-40,-30,-30,-20},
    {-10,-20,-20,-20,-20,-20,-20,-10},
    { 20, 20,  0,  0,  0,  0, 20, 20},
    { 20, 30, 10,  0,  0, 10, 30, 20}
};

int obtenerBonoPosicional(TipoPieza tipo, ColorPieza color, int fila, int columna) {
    const int f = (color == ColorPieza::Blancas) ? fila : (7 - fila);
    switch (tipo) {
        case TipoPieza::Peon:    return PST_PEON[f][columna];
        case TipoPieza::Caballo: return PST_CABALLO[f][columna];
        case TipoPieza::Alfil:   return PST_ALFIL[f][columna];
        case TipoPieza::Torre:   return PST_TORRE[f][columna];
        case TipoPieza::Dama:    return PST_DAMA[f][columna];
        case TipoPieza::Rey:     return PST_REY[f][columna];
        default:                 return 0;
    }
}

// Ordenacion MVV-LVA (Most Valuable Victim - Least Valuable Attacker) para mejorar podas alfa-beta
void ordenarMovimientosMVVLVA(const Tablero& tablero, ListaMovimientos& lista) {
    auto puntuar = [&](const Movimiento& mov) -> int {
        int puntos = 0;
        if (mov.esCaptura || mov.esCapturaAlPaso) {
            const Pieza& victima  = tablero.obtenerPieza(mov.posicionDestino);
            const Pieza& atacante = tablero.obtenerPieza(mov.posicionOrigen);
            const int valVictima  = mov.esCapturaAlPaso ? 100 : valorMaterialPieza(victima.tipo);
            puntos += 10000 + (valVictima * 10) - valorMaterialPieza(atacante.tipo);
        }
        if (mov.coronacion != TipoPieza::Ninguna) {
            puntos += 9000;
        }
        if (mov.esEnroque) {
            puntos += 200;
        }
        return puntos;
    };

    std::sort(lista.elementos.begin(),
              lista.elementos.begin() + static_cast<std::ptrdiff_t>(lista.cantidad),
              [&](const Movimiento& a, const Movimiento& b) {
                  return puntuar(a) > puntuar(b);
              });
}

} // namespace

OponenteMotorPropio::OponenteMotorPropio(const PerfilRivalBot& perfil, bool esNew3DS)
    : perfil_(perfil), esNew3DS_(esNew3DS) {
    LightLock_Init(&cerrojo_);
}

OponenteMotorPropio::~OponenteMotorPropio() {
    cancelarBusqueda();
}

void OponenteMotorPropio::establecerHistorialUCI(const std::vector<std::string>& historialUCI) {
    LightLock_Lock(&cerrojo_);
    historialRecienteUCI_ = historialUCI;
    LightLock_Unlock(&cerrojo_);
}

std::vector<PerfilRivalBot> OponenteMotorPropio::obtenerCatalogoRivales() {
    std::vector<PerfilRivalBot> lista;

    // 5 rivales principales de la Escalera ELO (Nivel 1: Motor Propio 2-ply; Niveles 2-5: Stockfish 11 calibrado)
    lista.push_back(PerfilRivalBot{
        "Aprendiz Verde", 650, EstiloPersonalidadIA::Tramposo, 2,
        IndiceSpritePersonaje::RivalElo1,
        "A ver si caes en mis trucos!",
        "Uau! Esa jugada brillante (!!) me sorprendio.",
        "Jeje, creo que dejaste una pieza colgada (?\?).",
        "Motor Ligero", true, false, 0
    });
    lista.push_back(PerfilRivalBot{
        "Capitan Veloz", 1050, EstiloPersonalidadIA::Agresivo, 2,
        IndiceSpritePersonaje::RivalElo2,
        "A toda velocidad hacia tu rey!",
        "Impacto directo! Jugada brillante (!!).",
        "Baja la guardia y te alcanzo (?\?).",
        "Stockfish Nv.4", true, true, 4
    });
    lista.push_back(PerfilRivalBot{
        "Mago Tactico", 1450, EstiloPersonalidadIA::Posicional, 3,
        IndiceSpritePersonaje::RivalElo3,
        "La magia del centro decide la partida.",
        "Hechizo roto... jugada brillante (!!)!",
        "Un desliz tactico (?\?), excelente oportunidad.",
        "Stockfish Nv.8", true, true, 8
    });
    lista.push_back(PerfilRivalBot{
        "Estratega Real", 1850, EstiloPersonalidadIA::Equilibrado, 4,
        IndiceSpritePersonaje::RivalElo4,
        "Que gane la mejor tactica.",
        "Precision magistral (!!).",
        "Esa imprecision (?\?) puede costarte la partida.",
        "Stockfish Nv.14", true, true, 14
    });
    lista.push_back(PerfilRivalBot{
        "Rey Veterano", 2500, EstiloPersonalidadIA::Agresivo, 5,
        IndiceSpritePersonaje::RivalElo5,
        "Demuestra que mereces la corona.",
        "Digno de un Gran Maestro (!!)!",
        "Un rey no perdona ese error (?\?).",
        "Stockfish MAX", true, true, 20
    });

    // Rival especial: Tu Fantasma (consulta fantasma.json y luego cede a Stockfish 11)
    lista.push_back(PerfilRivalBot{
        "Tu Fantasma", 1550, EstiloPersonalidadIA::Fantasma, 3,
        IndiceSpritePersonaje::RivalFantasma,
        "Conozco tus aperturas favoritas...",
        "Incluso yo no vi esa brillantez (!!)!",
        "Siempre cometes ese fallo (?\?)...",
        "Libro + SF11", true, true, 10
    });

    // Rivales especiales por horario y calendario del sistema 3DS (todos usando Stockfish 11)
    const std::time_t ahora = std::time(nullptr);
    const std::tm* fecha    = std::localtime(&ahora);
    const int horaActual    = (fecha != nullptr) ? fecha->tm_hour : 12;
    const int diaSemana     = (fecha != nullptr) ? fecha->tm_wday : 3; // 0=Dom, 6=Sab
    const int mesActual     = (fecha != nullptr) ? fecha->tm_mon  : 0; // 11=Diciembre

    const bool esNocturno     = (horaActual >= 22 || horaActual < 5);
    const bool esFinDeSemana  = (diaSemana == 0 || diaSemana == 6);
    const bool esDiciembre    = (mesActual == 11);

    lista.push_back(PerfilRivalBot{
        "Buho Nocturno", 1650, EstiloPersonalidadIA::Posicional, 3,
        IndiceSpritePersonaje::RivalNocturno,
        "El silencio de la noche agudiza la mente.",
        "Deslumbrante en la oscuridad (!!).",
        "El sueno te jugo una mala pasada (?\?).",
        "22:00-05:00", esNocturno, true, 11
    });
    lista.push_back(PerfilRivalBot{
        "Rival de Fin de Sem.", 1500, EstiloPersonalidadIA::Tramposo, 3,
        IndiceSpritePersonaje::RivalElo2,
        "Partida relajada de fin de semana!",
        "Gran jugada de torneo (!!)!",
        "Ups, error de domingo (?\?).",
        "Sab/Dom", esFinDeSemana, true, 9
    });
    lista.push_back(PerfilRivalBot{
        "Invitado Diciembre", 2050, EstiloPersonalidadIA::Equilibrado, 4,
        IndiceSpritePersonaje::RivalElo5,
        "Felices fiestas sobre el tablero!",
        "Un regalo brillante (!!)!",
        "Carbon tactico en esa casilla (?\?).",
        "Solo Diciembre", esDiciembre, true, 16
    });

    return lista;
}

int OponenteMotorPropio::evaluarPosicionCentipeones(const Tablero& tablero, EstiloPersonalidadIA estilo) {
    int puntuacion = 0;

    for (int fila = 0; fila < 8; ++fila) {
        for (int columna = 0; columna < 8; ++columna) {
            const Pieza& pieza = tablero.obtenerPieza(fila, columna);
            if (pieza.estaVacia()) {
                continue;
            }
            int valor = valorMaterialPieza(pieza.tipo);
            int bono  = obtenerBonoPosicional(pieza.tipo, pieza.color, fila, columna);

            // Ajustes sutiles por personalidad del rival
            if (estilo == EstiloPersonalidadIA::Agresivo) {
                const int avance = (pieza.color == ColorPieza::Blancas) ? (7 - fila) : fila;
                bono += avance * 4;
            } else if (estilo == EstiloPersonalidadIA::Posicional) {
                bono = (bono * 3) / 2;
            } else if (estilo == EstiloPersonalidadIA::Tramposo && pieza.tipo == TipoPieza::Caballo) {
                bono += 18;
            }

            const int total = valor + bono;
            puntuacion += (pieza.color == ColorPieza::Blancas) ? total : -total;
        }
    }

    return puntuacion;
}

Movimiento OponenteMotorPropio::buscarMejorJugadaSincrona(const Tablero& tablero,
                                                          int profundidad,
                                                          int& evaluacionBlancasSalida,
                                                          EstiloPersonalidadIA estilo) {
    ListaMovimientos legales;
    ValidadorReglas::generarTodosLosMovimientosLegales(tablero, legales);
    if (legales.cantidad == 0) {
        evaluacionBlancasSalida = evaluarPosicionCentipeones(tablero, estilo);
        return Movimiento{};
    }

    ordenarMovimientosMVVLVA(tablero, legales);

    const bool maximizando = (tablero.obtenerTurnoActual() == ColorPieza::Blancas);
    int mejorValor         = maximizando ? -INFINITO_EVAL : INFINITO_EVAL;
    Movimiento mejorMov    = legales.elementos[0];

    // Busqueda recursiva local para el Analizador Post-Partida
    struct BuscadorLocal {
        EstiloPersonalidadIA estilo;
        int evaluar(const Tablero& tab, int prof, int alfa, int beta, bool maxBlancas) const {
            if (prof <= 0) {
                return evaluarPosicionCentipeones(tab, estilo);
            }
            ListaMovimientos movs;
            ValidadorReglas::generarTodosLosMovimientosLegales(tab, movs);
            if (movs.cantidad == 0) {
                if (ValidadorReglas::reyEstaEnJaque(tab, tab.obtenerTurnoActual())) {
                    return maxBlancas ? (-VALOR_MATE - prof) : (VALOR_MATE + prof);
                }
                return 0; // Ahogado
            }
            ordenarMovimientosMVVLVA(tab, movs);
            if (maxBlancas) {
                int mejor = -INFINITO_EVAL;
                for (std::size_t i = 0; i < movs.cantidad; ++i) {
                    Tablero copia = tab;
                    copia.aplicarMovimiento(movs.elementos[i]);
                    int val = evaluar(copia, prof - 1, alfa, beta, false);
                    if (val > mejor) mejor = val;
                    if (val > alfa) alfa = val;
                    if (beta <= alfa) break;
                }
                return mejor;
            } else {
                int mejor = INFINITO_EVAL;
                for (std::size_t i = 0; i < movs.cantidad; ++i) {
                    Tablero copia = tab;
                    copia.aplicarMovimiento(movs.elementos[i]);
                    int val = evaluar(copia, prof - 1, alfa, beta, true);
                    if (val < mejor) mejor = val;
                    if (val < beta) beta = val;
                    if (beta <= alfa) break;
                }
                return mejor;
            }
        }
    };

    BuscadorLocal buscador{estilo};
    int alfa = -INFINITO_EVAL;
    int beta = INFINITO_EVAL;

    for (std::size_t i = 0; i < legales.cantidad; ++i) {
        Tablero copia = tablero;
        copia.aplicarMovimiento(legales.elementos[i]);
        const int val = buscador.evaluar(copia, profundidad - 1, alfa, beta, !maximizando);
        if (maximizando) {
            if (val > mejorValor) {
                mejorValor = val;
                mejorMov   = legales.elementos[i];
            }
            if (val > alfa) alfa = val;
        } else {
            if (val < mejorValor) {
                mejorValor = val;
                mejorMov   = legales.elementos[i];
            }
            if (val < beta) beta = val;
        }
    }

    evaluacionBlancasSalida = mejorValor;
    return mejorMov;
}

void OponenteMotorPropio::solicitarJugada(const std::string& /*notacionFen*/,
                                          const Tablero& tableroActual) {
    cancelarBusqueda();

    LightLock_Lock(&cerrojo_);
    tableroTrabajo_     = tableroActual;
    pensando_           = true;
    jugadaLista_        = false;
    cancelarSolicitado_ = false;
    jugadaResultadoUCI_.clear();
    LightLock_Unlock(&cerrojo_);

    // Obtener prioridad del hilo principal para asignar una prioridad estrictamente menor al hilo IA
    // (en Nintendo 3DS, un numero mayor implica MENOR prioridad de planificacion).
    s32 prioridadPrincipal = 0x30;
    svcGetThreadPriority(&prioridadPrincipal, CUR_THREAD_HANDLE);
    const s32 prioridadHilo = esNew3DS_ ? (prioridadPrincipal + 1) : (prioridadPrincipal + 4);

    // Pila de 48 KB suficiente para recursion Alfa-Beta de profundidad 2-3 sin desbordar RAM en Old 3DS
    constexpr std::size_t TAMANO_PILA_HILO = 48 * 1024;
    hiloBusqueda_ = threadCreate(&OponenteMotorPropio::funcionHiloBusqueda,
                                 this,
                                 TAMANO_PILA_HILO,
                                 prioridadHilo,
                                 -2, // Nucleo por defecto del planificador
                                 false);

    if (hiloBusqueda_ == nullptr) {
        // Fallback seguro si no se pudo crear hilo
        ejecutarBusquedaEnHilo();
    }
}

void OponenteMotorPropio::funcionHiloBusqueda(void* argumento) {
    auto* motor = static_cast<OponenteMotorPropio*>(argumento);
    if (motor != nullptr) {
        motor->ejecutarBusquedaEnHilo();
    }
}

int OponenteMotorPropio::alfabeta(const Tablero& tablero,
                                  int profundidad,
                                  int alfa,
                                  int beta,
                                  bool maximizandoBlancas,
                                  uint64_t tiempoLimiteMs) {
    if (cancelarSolicitado_ || osGetTime() >= tiempoLimiteMs) {
        return evaluarPosicionCentipeones(tablero, perfil_.estilo);
    }

    if (profundidad <= 0) {
        return evaluarPosicionCentipeones(tablero, perfil_.estilo);
    }

    ListaMovimientos legales;
    ValidadorReglas::generarTodosLosMovimientosLegales(tablero, legales);
    if (legales.cantidad == 0) {
        if (ValidadorReglas::reyEstaEnJaque(tablero, tablero.obtenerTurnoActual())) {
            return maximizandoBlancas ? (-VALOR_MATE - profundidad) : (VALOR_MATE + profundidad);
        }
        return 0;
    }

    ordenarMovimientosMVVLVA(tablero, legales);

    if (maximizandoBlancas) {
        int mejor = -INFINITO_EVAL;
        for (std::size_t i = 0; i < legales.cantidad; ++i) {
            Tablero copia = tablero;
            copia.aplicarMovimiento(legales.elementos[i]);
            int val = alfabeta(copia, profundidad - 1, alfa, beta, false, tiempoLimiteMs);
            if (val > mejor) mejor = val;
            if (val > alfa) alfa = val;
            if (beta <= alfa || cancelarSolicitado_) break;
        }
        return mejor;
    } else {
        int mejor = INFINITO_EVAL;
        for (std::size_t i = 0; i < legales.cantidad; ++i) {
            Tablero copia = tablero;
            copia.aplicarMovimiento(legales.elementos[i]);
            int val = alfabeta(copia, profundidad - 1, alfa, beta, true, tiempoLimiteMs);
            if (val < mejor) mejor = val;
            if (val < beta) beta = val;
            if (beta <= alfa || cancelarSolicitado_) break;
        }
        return mejor;
    }
}

void OponenteMotorPropio::ejecutarBusquedaEnHilo() {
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

    ListaMovimientos legales;
    ValidadorReglas::generarTodosLosMovimientosLegales(tableroTrabajo_, legales);
    if (legales.cantidad == 0) {
        LightLock_Lock(&cerrojo_);
        pensando_    = false;
        jugadaLista_ = false;
        LightLock_Unlock(&cerrojo_);
        return;
    }

    ordenarMovimientosMVVLVA(tableroTrabajo_, legales);

    // En Old 3DS acotamos profundidad a <= 2 y tiempo a 350 ms para garantizar 60 FPS en citro2d
    int profundidadObjetivo = perfil_.profundidadBase;
    if (!esNew3DS_ && profundidadObjetivo > 2) {
        profundidadObjetivo = 2;
    }
    const uint64_t presupuestoMs  = esNew3DS_ ? 650ULL : 350ULL;
    const uint64_t tiempoLimiteMs = osGetTime() + presupuestoMs;

    const bool maximizando = (tableroTrabajo_.obtenerTurnoActual() == ColorPieza::Blancas);
    int mejorValor         = maximizando ? -INFINITO_EVAL : INFINITO_EVAL;
    Movimiento mejorMov    = legales.elementos[0];
    int alfa               = -INFINITO_EVAL;
    int beta               = INFINITO_EVAL;

    for (std::size_t i = 0; i < legales.cantidad; ++i) {
        if (cancelarSolicitado_ || osGetTime() >= tiempoLimiteMs) {
            break;
        }
        Tablero copia = tableroTrabajo_;
        copia.aplicarMovimiento(legales.elementos[i]);
        const int val = alfabeta(copia, profundidadObjetivo - 1, alfa, beta, !maximizando, tiempoLimiteMs);

        if (maximizando) {
            if (val > mejorValor) {
                mejorValor = val;
                mejorMov   = legales.elementos[i];
            }
            if (val > alfa) alfa = val;
        } else {
            if (val < mejorValor) {
                mejorValor = val;
                mejorMov   = legales.elementos[i];
            }
            if (val < beta) beta = val;
        }
    }

    LightLock_Lock(&cerrojo_);
    if (!cancelarSolicitado_) {
        jugadaResultadoUCI_ = mejorMov.aFormatoUCI();
        jugadaLista_        = true;
    }
    pensando_ = false;
    LightLock_Unlock(&cerrojo_);
}

bool OponenteMotorPropio::estaPensando() const {
    LightLock_Lock(&cerrojo_);
    const bool resultado = pensando_;
    LightLock_Unlock(&cerrojo_);
    return resultado;
}

bool OponenteMotorPropio::tieneJugadaLista() const {
    LightLock_Lock(&cerrojo_);
    const bool resultado = jugadaLista_;
    LightLock_Unlock(&cerrojo_);
    return resultado;
}

std::string OponenteMotorPropio::obtenerJugadaUCI() {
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

void OponenteMotorPropio::cancelarBusqueda() {
    LightLock_Lock(&cerrojo_);
    cancelarSolicitado_ = true;
    jugadaLista_        = false;
    jugadaResultadoUCI_.clear();
    LightLock_Unlock(&cerrojo_);

    if (hiloBusqueda_ != nullptr) {
        threadJoin(hiloBusqueda_, U64_MAX);
        threadFree(hiloBusqueda_);
        hiloBusqueda_ = nullptr;
    }

    LightLock_Lock(&cerrojo_);
    pensando_ = false;
    LightLock_Unlock(&cerrojo_);
}

const char* OponenteMotorPropio::obtenerNombre() const {
    return perfil_.nombre;
}

} // namespace Ajedrez3DS
