#include "modos/GestorDeProgreso.hpp"

#include "nucleo/Constantes.hpp"
#include "nucleo/PersistenciaPartida.hpp"

#include <3ds.h>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <sys/stat.h>

namespace Ajedrez3DS {

namespace {

void asegurarCarpetaSD() {
    mkdir("sdmc:/3ds", 0777);
    mkdir(Constantes::RUTA_SD_RAIZ, 0777);
}

int extraerEnteroJson(const std::string& texto, const std::string& clave, int porDefecto) {
    const std::string patron = "\"" + clave + "\"";
    std::size_t pos = texto.find(patron);
    if (pos == std::string::npos) return porDefecto;
    pos = texto.find(':', pos + patron.size());
    if (pos == std::string::npos) return porDefecto;
    return std::atoi(texto.c_str() + pos + 1);
}

std::string extraerCadenaJsonProgreso(const std::string& texto, const std::string& clave) {
    const std::string patron = "\"" + clave + "\"";
    std::size_t pos = texto.find(patron);
    if (pos == std::string::npos) return "";
    pos = texto.find(':', pos + patron.size());
    if (pos == std::string::npos) return "";
    pos = texto.find('"', pos + 1);
    if (pos == std::string::npos) return "";
    const std::size_t fin = texto.find('"', pos + 1);
    if (fin == std::string::npos) return "";
    return texto.substr(pos + 1, fin - pos - 1);
}

uint8_t limitarByte(int valor) {
    if (valor < 0) return 0;
    if (valor > 255) return 255;
    return static_cast<uint8_t>(valor);
}

} // namespace

int GestorDeProgreso::obtenerFechaHoyYYYYMMDD() {
    const std::time_t ahora = std::time(nullptr);
    const std::tm* fecha    = std::localtime(&ahora);
    if (fecha == nullptr) {
        return 20260101;
    }
    return (fecha->tm_year + 1900) * 10000 + (fecha->tm_mon + 1) * 100 + fecha->tm_mday;
}

bool GestorDeProgreso::cargarDesdeSD() {
    FILE* archivo = std::fopen(Constantes::RUTA_SD_PROGRESO, "rb");
    if (archivo == nullptr) {
        evaluarDesbloqueosAutomaticos();
        return false;
    }

    std::fseek(archivo, 0, SEEK_END);
    const long tamano = std::ftell(archivo);
    std::fseek(archivo, 0, SEEK_SET);
    if (tamano <= 0 || tamano > 32768) {
        std::fclose(archivo);
        return false;
    }

    std::string contenido(static_cast<std::size_t>(tamano), '\0');
    std::fread(&contenido[0], 1, static_cast<std::size_t>(tamano), archivo);
    std::fclose(archivo);

    partidasGanadas_          = extraerEnteroJson(contenido, "partidas_ganadas", 0);
    retosResueltos_           = extraerEnteroJson(contenido, "retos_resueltos", 0);
    pasosCanjeadosTotales_    = extraerEnteroJson(contenido, "pasos_totales", 0);
    pasosCanjeadosHoy_        = extraerEnteroJson(contenido, "pasos_hoy", 0);
    fechaUltimoCanje_         = extraerEnteroJson(contenido, "fecha_canje", 0);
    ultimoTotalPasosHardware_ = static_cast<uint32_t>(extraerEnteroJson(contenido, "ultimo_hw_pasos", 0));
    cosmeticoEquipado_           = static_cast<uint8_t>(extraerEnteroJson(contenido, "cosmetico_equipado", 0));
    mascaraDesbloqueados_        = static_cast<uint32_t>(extraerEnteroJson(contenido, "mascara_cosmeticos", 3));
    mascaraLeccionesCompletadas_ = static_cast<uint32_t>(extraerEnteroJson(contenido, "lecciones_ok", 0));
    mascaraLeccionesSinPistas_   = static_cast<uint32_t>(extraerEnteroJson(contenido, "lecciones_sin_pistas", 0));
    mascaraTandasCompletadas_    = static_cast<uint32_t>(extraerEnteroJson(contenido, "tandas_ok", 0));
    mascaraLogrosBloque_         = static_cast<uint8_t>(extraerEnteroJson(contenido, "logros_bloques", 0));

    // Cargar mascaras por tanda (23 valores hexadecimales separados por coma)
    mascaraLeccionesTanda_.fill(0);
    const std::string csvTandas = extraerCadenaJsonProgreso(contenido, "tandas_lecciones");
    if (!csvTandas.empty()) {
        std::size_t pos = 0;
        for (int t = 0; t < TOTAL_TANDAS_ACADEMIA && pos < csvTandas.size(); ++t) {
            const std::size_t coma = csvTandas.find(',', pos);
            const std::string tok  = (coma == std::string::npos) ? csvTandas.substr(pos) : csvTandas.substr(pos, coma - pos);
            mascaraLeccionesTanda_[static_cast<std::size_t>(t)] = static_cast<uint16_t>(std::strtoul(tok.c_str(), nullptr, 16));
            if (coma == std::string::npos) break;
            pos = coma + 1;
        }
    }

    paleta_.casillaClaraR  = limitarByte(extraerEnteroJson(contenido, "clara_r", 255));
    paleta_.casillaClaraG  = limitarByte(extraerEnteroJson(contenido, "clara_g", 255));
    paleta_.casillaClaraB  = limitarByte(extraerEnteroJson(contenido, "clara_b", 255));
    paleta_.casillaOscuraR = limitarByte(extraerEnteroJson(contenido, "oscura_r", 255));
    paleta_.casillaOscuraG = limitarByte(extraerEnteroJson(contenido, "oscura_g", 255));
    paleta_.casillaOscuraB = limitarByte(extraerEnteroJson(contenido, "oscura_b", 255));
    paleta_.tintaR         = limitarByte(extraerEnteroJson(contenido, "tinta_r", 255));
    paleta_.tintaG         = limitarByte(extraerEnteroJson(contenido, "tinta_g", 224));
    paleta_.tintaB         = limitarByte(extraerEnteroJson(contenido, "tinta_b", 96));

    rutaMusicaPersonalizada_      = extraerCadenaJsonProgreso(contenido, "musica_sd");
    packSfxPersonalizado_         = extraerCadenaJsonProgreso(contenido, "sfx_pack_sd");
    rutaPiezasPersonalizadas_     = extraerCadenaJsonProgreso(contenido, "piezas_sd");
    rutaCosmeticosPersonalizados_ = extraerCadenaJsonProgreso(contenido, "cosmeticos_sd");
    rutaMenuPersonalizado_        = extraerCadenaJsonProgreso(contenido, "menu_sd");
    tituloInicioPersonalizado_    = extraerCadenaJsonProgreso(contenido, "titulo_inicio");

    evaluarDesbloqueosAutomaticos();
    return true;
}

bool GestorDeProgreso::guardarEnSD() const {
    asegurarCarpetaSD();
    FILE* archivo = std::fopen(Constantes::RUTA_SD_PROGRESO, "w");
    if (archivo == nullptr) {
        return false;
    }

    char csvTandas[128];
    std::size_t posCsv = 0;
    csvTandas[0] = '\0';
    for (int t = 0; t < TOTAL_TANDAS_ACADEMIA; ++t) {
        const int escritos = std::snprintf(
            csvTandas + posCsv,
            sizeof(csvTandas) - posCsv,
            (t == 0) ? "%x" : ",%x",
            static_cast<unsigned>(mascaraLeccionesTanda_[static_cast<std::size_t>(t)])
        );
        if (escritos > 0) posCsv += static_cast<std::size_t>(escritos);
    }

    std::fprintf(archivo,
                 "{\n"
                 "  \"partidas_ganadas\": %d,\n"
                 "  \"retos_resueltos\": %d,\n"
                 "  \"pasos_totales\": %d,\n"
                 "  \"pasos_hoy\": %d,\n"
                 "  \"fecha_canje\": %d,\n"
                 "  \"ultimo_hw_pasos\": %u,\n"
                 "  \"cosmetico_equipado\": %u,\n"
                 "  \"mascara_cosmeticos\": %u,\n"
                 "  \"lecciones_ok\": %u,\n"
                 "  \"lecciones_sin_pistas\": %u,\n"
                 "  \"tandas_ok\": %u,\n"
                 "  \"logros_bloques\": %u,\n"
                 "  \"tandas_lecciones\": \"%s\",\n"
                 "  \"clara_r\": %u, \"clara_g\": %u, \"clara_b\": %u,\n"
                 "  \"oscura_r\": %u, \"oscura_g\": %u, \"oscura_b\": %u,\n"
                 "  \"tinta_r\": %u, \"tinta_g\": %u, \"tinta_b\": %u,\n"
                 "  \"musica_sd\": \"%s\",\n"
                 "  \"sfx_pack_sd\": \"%s\",\n"
                 "  \"piezas_sd\": \"%s\",\n"
                 "  \"cosmeticos_sd\": \"%s\",\n"
                 "  \"menu_sd\": \"%s\",\n"
                 "  \"titulo_inicio\": \"%s\"\n"
                 "}\n",
                 partidasGanadas_,
                 retosResueltos_,
                 pasosCanjeadosTotales_,
                 pasosCanjeadosHoy_,
                 fechaUltimoCanje_,
                 static_cast<unsigned>(ultimoTotalPasosHardware_),
                 static_cast<unsigned>(cosmeticoEquipado_),
                 static_cast<unsigned>(mascaraDesbloqueados_),
                 static_cast<unsigned>(mascaraLeccionesCompletadas_),
                 static_cast<unsigned>(mascaraLeccionesSinPistas_),
                 static_cast<unsigned>(mascaraTandasCompletadas_),
                 static_cast<unsigned>(mascaraLogrosBloque_),
                 csvTandas,
                 static_cast<unsigned>(paleta_.casillaClaraR),
                 static_cast<unsigned>(paleta_.casillaClaraG),
                 static_cast<unsigned>(paleta_.casillaClaraB),
                 static_cast<unsigned>(paleta_.casillaOscuraR),
                 static_cast<unsigned>(paleta_.casillaOscuraG),
                 static_cast<unsigned>(paleta_.casillaOscuraB),
                 static_cast<unsigned>(paleta_.tintaR),
                 static_cast<unsigned>(paleta_.tintaG),
                 static_cast<unsigned>(paleta_.tintaB),
                 PersistenciaPartida::sanitizarTextoJson(rutaMusicaPersonalizada_).c_str(),
                 PersistenciaPartida::sanitizarTextoJson(packSfxPersonalizado_).c_str(),
                 PersistenciaPartida::sanitizarTextoJson(rutaPiezasPersonalizadas_).c_str(),
                 PersistenciaPartida::sanitizarTextoJson(rutaCosmeticosPersonalizados_).c_str(),
                 PersistenciaPartida::sanitizarTextoJson(rutaMenuPersonalizado_).c_str(),
                 PersistenciaPartida::sanitizarTextoJson(tituloInicioPersonalizado_).c_str());

    std::fclose(archivo);
    return true;
}

void GestorDeProgreso::sincronizarPodometroSeguro() {
    const int hoy = obtenerFechaHoyYYYYMMDD();
    if (fechaUltimoCanje_ != hoy) {
        fechaUltimoCanje_  = hoy;
        pasosCanjeadosHoy_ = 0;
    }

    // Lectura segura del servicio PTMU: si falla en emulador, no crashea
    if (R_FAILED(ptmuInit())) {
        podometroDisponible_ = false;
        return;
    }

    u32 pasosHardware = 0;
    const Result res = PTMU_GetTotalStepCount(&pasosHardware);
    ptmuExit();

    if (R_FAILED(res)) {
        podometroDisponible_ = false;
        return;
    }

    podometroDisponible_ = true;

    // Primera lectura o reinicio del contador de consola: establecer referencia base
    if (ultimoTotalPasosHardware_ == 0 || pasosHardware < ultimoTotalPasosHardware_) {
        ultimoTotalPasosHardware_ = pasosHardware;
        return;
    }

    const uint32_t pasosNuevos = pasosHardware - ultimoTotalPasosHardware_;
    ultimoTotalPasosHardware_  = pasosHardware;

    if (pasosNuevos > 0 && pasosCanjeadosHoy_ < Constantes::TOPE_PASOS_DIARIOS_PODOMETRO) {
        const int cupoRestante = Constantes::TOPE_PASOS_DIARIOS_PODOMETRO - pasosCanjeadosHoy_;
        const int aceptados    = (static_cast<int>(pasosNuevos) < cupoRestante)
                                     ? static_cast<int>(pasosNuevos)
                                     : cupoRestante;
        pasosCanjeadosHoy_     += aceptados;
        pasosCanjeadosTotales_ += aceptados;
        evaluarDesbloqueosAutomaticos();
        guardarEnSD();
    }
}

void GestorDeProgreso::registrarPartidaGanada() {
    ++partidasGanadas_;
    evaluarDesbloqueosAutomaticos();
    guardarEnSD();
}

void GestorDeProgreso::registrarRetoResuelto() {
    ++retosResueltos_;
    evaluarDesbloqueosAutomaticos();
    guardarEnSD();
}

void GestorDeProgreso::registrarLeccionCompletada(int idLeccion, bool sinPistas) {
    if (idLeccion < 1 || idLeccion > 32) {
        return;
    }
    const uint32_t bit = (1u << static_cast<unsigned>(idLeccion - 1));
    const bool primeraVez = (mascaraLeccionesCompletadas_ & bit) == 0;
    mascaraLeccionesCompletadas_ |= bit;
    if (sinPistas) {
        mascaraLeccionesSinPistas_ |= bit;
    }
    if (primeraVez) {
        ++retosResueltos_;
        evaluarDesbloqueosAutomaticos();
    }
    guardarEnSD();
}

bool GestorDeProgreso::estaLeccionCompletada(int idLeccion) const {
    if (idLeccion < 1 || idLeccion > 32) return false;
    return (mascaraLeccionesCompletadas_ & (1u << static_cast<unsigned>(idLeccion - 1))) != 0;
}

bool GestorDeProgreso::fueLeccionSinPistas(int idLeccion) const {
    if (idLeccion < 1 || idLeccion > 32) return false;
    return (mascaraLeccionesSinPistas_ & (1u << static_cast<unsigned>(idLeccion - 1))) != 0;
}

int GestorDeProgreso::contarLeccionesCompletadasEnRango(int idInicio, int idFin) const {
    int total = 0;
    for (int id = idInicio; id <= idFin; ++id) {
        if (estaLeccionCompletada(id)) {
            ++total;
        }
    }
    return total;
}

void GestorDeProgreso::registrarLeccionAcademia(int bloque,
                                                int tandaGlobal,
                                                int indiceEnTanda,
                                                int totalEnTanda,
                                                int tandaInicioBloque,
                                                int cantidadTandasBloque,
                                                bool& outTandaRecienCompletada,
                                                bool& outLogroBloqueRecienDesbloqueado) {
    outTandaRecienCompletada         = false;
    outLogroBloqueRecienDesbloqueado = false;
    if (bloque < 0 || bloque >= TOTAL_BLOQUES_ACADEMIA ||
        tandaGlobal < 0 || tandaGlobal >= TOTAL_TANDAS_ACADEMIA ||
        indiceEnTanda < 0 || indiceEnTanda >= 16) {
        return;
    }

    const uint16_t bitLec = static_cast<uint16_t>(1u << static_cast<unsigned>(indiceEnTanda));
    const bool primeraVez = (mascaraLeccionesTanda_[static_cast<std::size_t>(tandaGlobal)] & bitLec) == 0;
    mascaraLeccionesTanda_[static_cast<std::size_t>(tandaGlobal)] |= bitLec;
    if (primeraVez) {
        ++retosResueltos_;
        evaluarDesbloqueosAutomaticos();
    }

    // Verificar si se completaron todas las lecciones de esta tanda
    if (contarLeccionesTandaCompletadas(tandaGlobal, totalEnTanda) >= totalEnTanda) {
        const uint32_t bitTanda = (1u << static_cast<unsigned>(tandaGlobal));
        if ((mascaraTandasCompletadas_ & bitTanda) == 0) {
            mascaraTandasCompletadas_ |= bitTanda;
            outTandaRecienCompletada = true;
        }
    }

    // Verificar si se completaron todas las tandas del bloque -> otorgar Logro Real
    bool bloqueCompleto = true;
    for (int i = 0; i < cantidadTandasBloque; ++i) {
        if (!estaTandaCompletada(tandaInicioBloque + i)) {
            bloqueCompleto = false;
            break;
        }
    }
    if (bloqueCompleto) {
        const uint8_t bitLogro = static_cast<uint8_t>(1u << static_cast<unsigned>(bloque));
        if ((mascaraLogrosBloque_ & bitLogro) == 0) {
            mascaraLogrosBloque_ |= bitLogro;
            outLogroBloqueRecienDesbloqueado = true;
            retosResueltos_ += 3; // Bonificacion de puntos de desbloqueo por lograr un bloque completo
            evaluarDesbloqueosAutomaticos();
        }
    }

    guardarEnSD();
}

bool GestorDeProgreso::estaLeccionTandaCompletada(int tandaGlobal, int indiceEnTanda) const {
    if (tandaGlobal < 0 || tandaGlobal >= TOTAL_TANDAS_ACADEMIA || indiceEnTanda < 0 || indiceEnTanda >= 16) {
        return false;
    }
    return (mascaraLeccionesTanda_[static_cast<std::size_t>(tandaGlobal)] &
            static_cast<uint16_t>(1u << static_cast<unsigned>(indiceEnTanda))) != 0;
}

int GestorDeProgreso::contarLeccionesTandaCompletadas(int tandaGlobal, int totalEnTanda) const {
    int total = 0;
    for (int i = 0; i < totalEnTanda; ++i) {
        if (estaLeccionTandaCompletada(tandaGlobal, i)) {
            ++total;
        }
    }
    return total;
}

int GestorDeProgreso::contarLeccionesBloqueCompletadas(int tandaInicioBloque,
                                                       int cantidadTandasBloque,
                                                       int tamanoTanda) const {
    int total = 0;
    for (int i = 0; i < cantidadTandasBloque; ++i) {
        total += contarLeccionesTandaCompletadas(tandaInicioBloque + i, tamanoTanda);
    }
    return total;
}

bool GestorDeProgreso::estaTandaCompletada(int tandaGlobal) const {
    if (tandaGlobal < 0 || tandaGlobal >= TOTAL_TANDAS_ACADEMIA) return false;
    return (mascaraTandasCompletadas_ & (1u << static_cast<unsigned>(tandaGlobal))) != 0;
}

bool GestorDeProgreso::estaTandaDesbloqueada(int tandaGlobal, int tandaInicioBloque) const {
    if (tandaGlobal <= tandaInicioBloque) return true; // Primera tanda de cada bloque siempre abierta
    return estaTandaCompletada(tandaGlobal - 1);
}

bool GestorDeProgreso::tieneLogroBloque(int bloque) const {
    if (bloque < 0 || bloque >= TOTAL_BLOQUES_ACADEMIA) return false;
    return (mascaraLogrosBloque_ & (1u << static_cast<unsigned>(bloque))) != 0;
}

int GestorDeProgreso::contarLogrosBloque() const {
    int total = 0;
    for (int i = 0; i < TOTAL_BLOQUES_ACADEMIA; ++i) {
        if (tieneLogroBloque(i)) ++total;
    }
    return total;
}

const char* GestorDeProgreso::obtenerNombreLogroBloque(int bloque) {
    constexpr const char* LOGROS[TOTAL_BLOQUES_ACADEMIA] = {
        "Aprendiz del Tablero",
        "Guardian de las Reglas",
        "Verdugo de Capablanca",
        "Estratega de Apertura",
        "Ojo Tactico",
        "Maestro Tactico",
        "Arquitecto Posicional",
        "Tecnica de Capablanca"
    };
    if (bloque < 0 || bloque >= TOTAL_BLOQUES_ACADEMIA) return "Logro";
    return LOGROS[bloque];
}

int GestorDeProgreso::obtenerPuntosTotalesDesbloqueo() const {
    // Equivalencia justa: 100 pasos = 1 punto; 1 partida ganada = 5 puntos; 1 reto = 2 puntos
    return (pasosCanjeadosTotales_ / 100) + (partidasGanadas_ * 5) + (retosResueltos_ * 2);
}

int GestorDeProgreso::obtenerPuntosRequeridosParaCosmetico(int indiceCeroA7) const {
    constexpr int COSTOS[TOTAL_COSMETICOS] = {0, 0, 5, 10, 16, 24, 34, 46};
    if (indiceCeroA7 < 0 || indiceCeroA7 >= TOTAL_COSMETICOS) return 999;
    return COSTOS[indiceCeroA7];
}

void GestorDeProgreso::evaluarDesbloqueosAutomaticos() {
    const int puntos = obtenerPuntosTotalesDesbloqueo();
    for (int i = 0; i < TOTAL_COSMETICOS; ++i) {
        if (puntos >= obtenerPuntosRequeridosParaCosmetico(i)) {
            mascaraDesbloqueados_ |= (1u << static_cast<unsigned>(i));
        }
    }
}

bool GestorDeProgreso::estaCosmeticoDesbloqueado(int indiceCeroA7) const {
    if (indiceCeroA7 < 0 || indiceCeroA7 >= TOTAL_COSMETICOS) return false;
    return (mascaraDesbloqueados_ & (1u << static_cast<unsigned>(indiceCeroA7))) != 0;
}

void GestorDeProgreso::establecerCosmeticoEquipado(uint8_t idCosmetico) {
    if (idCosmetico == 0) {
        cosmeticoEquipado_ = 0;
        return;
    }
    if (idCosmetico <= TOTAL_COSMETICOS && estaCosmeticoDesbloqueado(idCosmetico - 1)) {
        cosmeticoEquipado_ = idCosmetico;
    }
}

const char* GestorDeProgreso::obtenerNombreCosmetico(int indiceCeroA7) {
    constexpr const char* NOMBRES[TOTAL_COSMETICOS] = {
        "Sombrero",
        "Corona",
        "Gafas",
        "Banda",
        "Lazo",
        "Collar",
        "Aura",
        "Insignia"
    };
    if (indiceCeroA7 < 0 || indiceCeroA7 >= TOTAL_COSMETICOS) return "Ninguno";
    return NOMBRES[indiceCeroA7];
}

} // namespace Ajedrez3DS
