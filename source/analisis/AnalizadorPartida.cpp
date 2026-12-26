#include "analisis/AnalizadorPartida.hpp"

#include "ajedrez/ValidadorReglas.hpp"
#include "graficos/RenderizadorTablero.hpp"
#include "nucleo/Constantes.hpp"
#include "nucleo/PersistenciaPartida.hpp"
#include "oponentes/OponenteMotorPropio.hpp"
#include "oponentes/OponenteStockfish.hpp"

#include <cmath>
#include <cstdio>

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

void AnalizadorPartida::analizarHistorial(const HistorialPartida& historial,
                                          const std::string& tituloPartida,
                                          bool guardarErroresEnDiario) {
    cancelarAnalisis();

    // Consultar modelo de consola e inicializar Stockfish 11 SIEMPRE en el hilo principal
    // (APT_CheckNew3DS usa IPC apt:U y NO es seguro llamarlo desde un hilo secundario)
    bool esNew3DSLocal = false;
    APT_CheckNew3DS(&esNew3DSLocal);
    OponenteStockfish::inicializarMotorGlobal(esNew3DSLocal);

    // Copiar el historial de jugadas a un vector local propio antes de lanzar el hilo
    LightLock_Lock(&cerrojo_);
    movimientosTrabajo_    = historial.obtenerMovimientos();
    esNew3DSTrabajo_       = esNew3DSLocal;
    tituloPartida_         = tituloPartida;
    guardarErroresTrabajo_ = guardarErroresEnDiario;
    pasos_.clear();
    indiceActual_          = 0;
    LightLock_Unlock(&cerrojo_);

    progresoActual_.store(0, std::memory_order_release);
    progresoTotal_.store(movimientosTrabajo_.size(), std::memory_order_release);
    cancelarSolicitado_.store(false, std::memory_order_release);
    analizando_.store(true, std::memory_order_release);

    s32 prioMain = 0x30;
    svcGetThreadPriority(&prioMain, CUR_THREAD_HANDLE);
    s32 prioHilo = esNew3DSLocal ? (prioMain + 2) : (prioMain + 4);
    if (prioHilo < 0x32) prioHilo = 0x32;
    if (prioHilo > 0x3E) prioHilo = 0x3E;

    // Pila dedicada amplia de 256 KB para evitar stack overflow con Stockfish 11 en hardware real
    constexpr std::size_t PILA_HILO_ANALISIS = 256 * 1024;
    hiloAnalisis_ = threadCreate(&AnalizadorPartida::funcionHiloAnalisis,
                                 this,
                                 PILA_HILO_ANALISIS,
                                 prioHilo,
                                 -2,
                                 false);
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
    const std::vector<LineaApertura> libro = cargarLibroAperturas();
    std::vector<PasoAnalisis> pasosLocales;

    // Paso 0: posicion inicial antes de la primera jugada
    Tablero tableroActual;
    tableroActual.reiniciarPosicionInicial();

    PasoAnalisis pasoInicial;
    pasoInicial.tableroResultante     = tableroActual;
    pasoInicial.evaluacionCentipeones = 0;
    pasoInicial.nombreApertura        = "Posicion inicial";
    pasosLocales.push_back(pasoInicial);

    std::string prefijoUCI;
    const std::size_t totalMovs = movimientosTrabajo_.size();
    const bool esNew3DSLocal    = esNew3DSTrabajo_;

    for (std::size_t i = 0; i < totalMovs; ++i) {
        if (cancelarSolicitado_.load(std::memory_order_acquire)) {
            break;
        }
        progresoActual_.store(i + 1, std::memory_order_release);

        const Movimiento& movJugado = movimientosTrabajo_[i];
        const ColorPieza bando      = tableroActual.obtenerTurnoActual();
        const std::string fenAntes  = tableroActual.obtenerNotacionFEN();

        // Evaluar la mejor opcion usando Stockfish 11 clasico (protegido por LightLock global)
        int evalMejorBlancas = 0;
        int mateBlancas      = 0;
        Movimiento mejorMov = OponenteStockfish::evaluarPosicionParaAnalisis(
            tableroActual, evalMejorBlancas, esNew3DSLocal, &mateBlancas
        );

        if (cancelarSolicitado_.load(std::memory_order_acquire)) {
            break;
        }

        // Aplicar jugada real y evaluar
        Tablero tableroDespues = tableroActual;
        tableroDespues.aplicarMovimiento(movJugado);
        const int evalRealBlancas = OponenteMotorPropio::evaluarPosicionCentipeones(tableroDespues);

        // Diferencia en centipeones desde la perspectiva del bando que movio
        const int perdida = (bando == ColorPieza::Blancas)
                                ? (evalMejorBlancas - evalRealBlancas)
                                : (evalRealBlancas - evalMejorBlancas);

        if (!prefijoUCI.empty()) prefijoUCI.push_back(' ');
        prefijoUCI += movJugado.aFormatoUCI();

        const std::string apertura = buscarApertura(libro, prefijoUCI);

        ClasificacionJugada clasif = ClasificacionJugada::Bueno;
        if (!apertura.empty()) {
            clasif = ClasificacionJugada::Libro;
        } else if (movJugado.aFormatoUCI() == mejorMov.aFormatoUCI()) {
            clasif = (movJugado.esCaptura && perdida <= -40)
                         ? ClasificacionJugada::Brillante
                         : ClasificacionJugada::Mejor;
        } else if (perdida <= 20) {
            clasif = ClasificacionJugada::Excelente;
        } else if (perdida <= 65) {
            clasif = ClasificacionJugada::Bueno;
        } else if (perdida <= 130) {
            clasif = ClasificacionJugada::Imprecision;
        } else if (perdida <= 220) {
            clasif = ClasificacionJugada::Error;
        } else {
            clasif = ClasificacionJugada::ErrorGarrafal;
            if (guardarErroresTrabajo_ && mejorMov.esValido()) {
                RegistroErrorGrave reg;
                reg.titulo           = "Error en jugada " + std::to_string((i / 2) + 1);
                reg.notacionFen      = fenAntes;
                reg.jugadaErroneaUCI = movJugado.aFormatoUCI();
                reg.mejorJugadaUCI   = mejorMov.aFormatoUCI();
                PersistenciaPartida::registrarErrorGrave(reg);
            }
        }

        PasoAnalisis paso;
        paso.tableroResultante              = tableroDespues;
        paso.movimientoJugado               = movJugado;
        paso.movimientoJugado.clasificacion = clasif;
        paso.mejorJugadaSugerida            = mejorMov;
        paso.evaluacionCentipeones          = (mateBlancas != 0) ? evalMejorBlancas : evalRealBlancas;
        paso.jugadasParaMate                = mateBlancas;
        paso.perdidaCentipeones             = perdida;
        paso.clasificacion                  = clasif;
        paso.nombreApertura                 = apertura;
        pasosLocales.push_back(paso);

        tableroActual = tableroDespues;
    }

    LightLock_Lock(&cerrojo_);
    if (!cancelarSolicitado_.load(std::memory_order_acquire)) {
        pasos_ = std::move(pasosLocales);
        indiceActual_ = (pasos_.size() > 1) ? 1 : 0;
    }
    LightLock_Unlock(&cerrojo_);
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
    if (analizando_.load(std::memory_order_acquire) || pasos_.empty() || indiceActual_ >= pasos_.size()) {
        return PASO_VACIO;
    }
    return pasos_[indiceActual_];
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
