#include "nucleo/PersistenciaPartida.hpp"

#include "nucleo/Constantes.hpp"

#include <cstdio>
#include <cstdlib>
#include <map>
#include <sys/stat.h>

namespace Ajedrez3DS {

namespace {

void asegurarCarpetaSD() {
    mkdir("sdmc:/3ds", 0777);
    mkdir(Constantes::RUTA_SD_RAIZ, 0777);
}

std::string leerArchivoCompleto(const char* ruta) {
    FILE* archivo = std::fopen(ruta, "rb");
    if (archivo == nullptr) {
        return "";
    }
    std::fseek(archivo, 0, SEEK_END);
    const long tamano = std::ftell(archivo);
    std::fseek(archivo, 0, SEEK_SET);
    if (tamano <= 0 || tamano > 262144) {
        std::fclose(archivo);
        return "";
    }
    std::string contenido(static_cast<std::size_t>(tamano), '\0');
    std::fread(&contenido[0], 1, static_cast<std::size_t>(tamano), archivo);
    std::fclose(archivo);
    return contenido;
}

std::string extraerCadenaJson(const std::string& texto, const std::string& clave, std::size_t desde = 0) {
    const std::string patron = "\"" + clave + "\"";
    std::size_t pos = texto.find(patron, desde);
    if (pos == std::string::npos) return "";
    pos = texto.find(':', pos + patron.size());
    if (pos == std::string::npos) return "";
    pos = texto.find('"', pos + 1);
    if (pos == std::string::npos) return "";
    const std::size_t fin = texto.find('"', pos + 1);
    if (fin == std::string::npos) return "";
    return texto.substr(pos + 1, fin - pos - 1);
}

int extraerEnteroJson(const std::string& texto, const std::string& clave, int porDefecto) {
    const std::string patron = "\"" + clave + "\"";
    std::size_t pos = texto.find(patron);
    if (pos == std::string::npos) return porDefecto;
    pos = texto.find(':', pos + patron.size());
    if (pos == std::string::npos) return porDefecto;
    return std::atoi(texto.c_str() + pos + 1);
}

bool extraerBooleanoJson(const std::string& texto, const std::string& clave, bool porDefecto) {
    const std::string patron = "\"" + clave + "\"";
    std::size_t pos = texto.find(patron);
    if (pos == std::string::npos) return porDefecto;
    pos = texto.find(':', pos + patron.size());
    if (pos == std::string::npos) return porDefecto;
    const std::size_t posTrue  = texto.find("true", pos);
    const std::size_t posFalse = texto.find("false", pos);
    if (posTrue != std::string::npos && (posFalse == std::string::npos || posTrue < posFalse)) {
        return (posTrue - pos) < 10;
    }
    if (posFalse != std::string::npos && (posFalse - pos) < 10) {
        return false;
    }
    return porDefecto;
}

} // namespace

// ============================================================================
// Autoguardado (sdmc:/3ds/chess_3ds/autosave.json)
// ============================================================================

std::string PersistenciaPartida::sanitizarTextoJson(const std::string& texto) {
    std::string limpio;
    limpio.reserve(texto.size());
    for (char c : texto) {
        if (c == '"' || c == '\\') {
            limpio.push_back('\\');
            limpio.push_back(c);
        } else if (c == '\n' || c == '\r' || c == '\t') {
            limpio.push_back(' ');
        } else if (static_cast<unsigned char>(c) >= 0x20) {
            limpio.push_back(c);
        }
    }
    return limpio;
}

bool PersistenciaPartida::existeAutoguardado() {
    struct stat st{};
    return stat(Constantes::RUTA_SD_AUTOSAVE, &st) == 0 && st.st_size > 16;
}

bool PersistenciaPartida::escribirAutoguardadoBruto(const char* jsonTexto) {
    if (jsonTexto == nullptr || jsonTexto[0] == '\0') {
        return false;
    }
    asegurarCarpetaSD();
    FILE* archivo = std::fopen(Constantes::RUTA_SD_AUTOSAVE, "w");
    if (archivo == nullptr) {
        return false;
    }
    std::fputs(jsonTexto, archivo);
    std::fclose(archivo);
    return true;
}

bool PersistenciaPartida::guardarAutoguardado(const DatosAutoguardado& datos) {
    asegurarCarpetaSD();
    FILE* archivo = std::fopen(Constantes::RUTA_SD_AUTOSAVE, "w");
    if (archivo == nullptr) {
        return false;
    }

    std::string jugadasPlano;
    for (std::size_t i = 0; i < datos.jugadasUCI.size(); ++i) {
        if (i > 0) jugadasPlano.push_back(' ');
        jugadasPlano += datos.jugadasUCI[i];
    }

    std::fprintf(archivo,
                 "{\n"
                 "  \"fen\": \"%s\",\n"
                 "  \"jugadas\": \"%s\",\n"
                 "  \"segundos_blancas\": %d,\n"
                 "  \"segundos_negras\": %d,\n"
                 "  \"incremento\": %d,\n"
                 "  \"modo_tinta\": %s,\n"
                 "  \"sonido\": %s,\n"
                 "  \"indice_bot\": %d\n"
                 "}\n",
                 sanitizarTextoJson(datos.notacionFen).c_str(),
                 sanitizarTextoJson(jugadasPlano).c_str(),
                 datos.segundosBlancas,
                 datos.segundosNegras,
                 datos.incrementoSegundos,
                 datos.modoTintaPermitido ? "true" : "false",
                 datos.sonidoHabilitado ? "true" : "false",
                 datos.indiceBotNegras);
    std::fclose(archivo);
    return true;
}

bool PersistenciaPartida::cargarAutoguardado(DatosAutoguardado& salida) {
    const std::string contenido = leerArchivoCompleto(Constantes::RUTA_SD_AUTOSAVE);
    if (contenido.empty()) {
        return false;
    }

    salida.notacionFen = extraerCadenaJson(contenido, "fen");
    if (salida.notacionFen.empty()) {
        return false;
    }

    salida.jugadasUCI.clear();
    const std::string jugadasPlano = extraerCadenaJson(contenido, "jugadas");
    std::size_t inicio = 0;
    while (inicio < jugadasPlano.size()) {
        while (inicio < jugadasPlano.size() && jugadasPlano[inicio] == ' ') ++inicio;
        std::size_t fin = jugadasPlano.find(' ', inicio);
        if (fin == std::string::npos) fin = jugadasPlano.size();
        if (fin > inicio) {
            salida.jugadasUCI.push_back(jugadasPlano.substr(inicio, fin - inicio));
        }
        inicio = fin + 1;
    }

    salida.segundosBlancas    = extraerEnteroJson(contenido, "segundos_blancas", 600);
    salida.segundosNegras     = extraerEnteroJson(contenido, "segundos_negras", 600);
    salida.incrementoSegundos = extraerEnteroJson(contenido, "incremento", 0);
    salida.modoTintaPermitido = extraerBooleanoJson(contenido, "modo_tinta", true);
    salida.sonidoHabilitado   = extraerBooleanoJson(contenido, "sonido", true);
    salida.indiceBotNegras    = extraerEnteroJson(contenido, "indice_bot", -1);
    return true;
}

void PersistenciaPartida::eliminarAutoguardado() {
    std::remove(Constantes::RUTA_SD_AUTOSAVE);
}

// ============================================================================
// Libro personal "Tu Fantasma" (sdmc:/3ds/chess_3ds/fantasma.json)
// ============================================================================

bool PersistenciaPartida::registrarAperturaEnFantasma(const HistorialPartida& historial) {
    if (historial.estaVacio()) {
        return false;
    }

    // Cargar tabla existente clave(secuencia previa) -> (jugada -> frecuencia)
    std::map<std::string, std::map<std::string, int>> libro;
    const std::string contenido = leerArchivoCompleto(Constantes::RUTA_SD_FANTASMA);
    std::size_t cursor = 0;
    while ((cursor = contenido.find('{', cursor)) != std::string::npos) {
        const std::size_t cierre = contenido.find('}', cursor);
        if (cierre == std::string::npos) break;
        const std::string bloque = contenido.substr(cursor, cierre - cursor + 1);
        const std::string prefijo = extraerCadenaJson(bloque, "prefijo");
        const std::string jugada  = extraerCadenaJson(bloque, "jugada");
        const int veces           = extraerEnteroJson(bloque, "veces", 1);
        if (!jugada.empty()) {
            libro[prefijo][jugada] += veces;
        }
        cursor = cierre + 1;
    }

    // Registrar las primeras 10 medias jugadas de la partida actual
    const auto& movs = historial.obtenerMovimientos();
    const std::size_t limite = (movs.size() < 10) ? movs.size() : 10;
    std::string prefijoActual;
    for (std::size_t i = 0; i < limite; ++i) {
        const std::string uci = movs[i].aFormatoUCI();
        libro[prefijoActual][uci] += 1;
        if (!prefijoActual.empty()) prefijoActual.push_back(' ');
        prefijoActual += uci;
    }

    asegurarCarpetaSD();
    FILE* archivo = std::fopen(Constantes::RUTA_SD_FANTASMA, "w");
    if (archivo == nullptr) {
        return false;
    }

    std::fprintf(archivo, "[\n");
    bool primero = true;
    for (const auto& parPrefijo : libro) {
        for (const auto& parJugada : parPrefijo.second) {
            if (!primero) std::fprintf(archivo, ",\n");
            primero = false;
            std::fprintf(archivo, "  {\"prefijo\": \"%s\", \"jugada\": \"%s\", \"veces\": %d}",
                         parPrefijo.first.c_str(), parJugada.first.c_str(), parJugada.second);
        }
    }
    std::fprintf(archivo, "\n]\n");
    std::fclose(archivo);
    return true;
}

std::string PersistenciaPartida::consultarJugadaFantasma(const std::vector<std::string>& historialUCI) {
    if (historialUCI.size() >= 10) {
        return "";
    }

    const std::string contenido = leerArchivoCompleto(Constantes::RUTA_SD_FANTASMA);
    if (contenido.empty()) {
        return "";
    }

    std::string prefijoBuscado;
    for (std::size_t i = 0; i < historialUCI.size(); ++i) {
        if (i > 0) prefijoBuscado.push_back(' ');
        prefijoBuscado += historialUCI[i];
    }

    std::string mejorJugada;
    int mejorFrecuencia = 0;

    std::size_t cursor = 0;
    while ((cursor = contenido.find('{', cursor)) != std::string::npos) {
        const std::size_t cierre = contenido.find('}', cursor);
        if (cierre == std::string::npos) break;
        const std::string bloque = contenido.substr(cursor, cierre - cursor + 1);
        const std::string prefijo = extraerCadenaJson(bloque, "prefijo");
        if (prefijo == prefijoBuscado) {
            const std::string jugada = extraerCadenaJson(bloque, "jugada");
            const int veces          = extraerEnteroJson(bloque, "veces", 1);
            if (!jugada.empty() && veces > mejorFrecuencia) {
                mejorFrecuencia = veces;
                mejorJugada     = jugada;
            }
        }
        cursor = cierre + 1;
    }

    return mejorJugada;
}

// ============================================================================
// Diario de Errores ("Museo de metidas de pata" -> errores.json)
// ============================================================================

std::vector<RegistroErrorGrave> PersistenciaPartida::cargarDiarioErrores() {
    std::vector<RegistroErrorGrave> lista;
    const std::string contenido = leerArchivoCompleto(Constantes::RUTA_SD_ERRORES);
    std::size_t cursor = 0;
    while ((cursor = contenido.find('{', cursor)) != std::string::npos) {
        const std::size_t cierre = contenido.find('}', cursor);
        if (cierre == std::string::npos) break;
        const std::string bloque = contenido.substr(cursor, cierre - cursor + 1);
        RegistroErrorGrave reg;
        reg.titulo           = extraerCadenaJson(bloque, "titulo");
        reg.notacionFen      = extraerCadenaJson(bloque, "fen");
        reg.jugadaErroneaUCI = extraerCadenaJson(bloque, "error");
        reg.mejorJugadaUCI   = extraerCadenaJson(bloque, "solucion");
        if (!reg.notacionFen.empty() && !reg.mejorJugadaUCI.empty()) {
            lista.push_back(reg);
        }
        cursor = cierre + 1;
    }
    return lista;
}

bool PersistenciaPartida::registrarErrorGrave(const RegistroErrorGrave& error) {
    std::vector<RegistroErrorGrave> existentes = cargarDiarioErrores();
    // Evitar duplicar exactamente la misma posicion FEN
    for (const auto& item : existentes) {
        if (item.notacionFen == error.notacionFen) {
            return true;
        }
    }
    // Conservar los ultimos 24 errores mas recientes para mantener ligero el archivo
    if (existentes.size() >= 24) {
        existentes.erase(existentes.begin());
    }
    existentes.push_back(error);

    asegurarCarpetaSD();
    FILE* archivo = std::fopen(Constantes::RUTA_SD_ERRORES, "w");
    if (archivo == nullptr) {
        return false;
    }

    std::fprintf(archivo, "[\n");
    for (std::size_t i = 0; i < existentes.size(); ++i) {
        if (i > 0) std::fprintf(archivo, ",\n");
        std::fprintf(archivo,
                     "  {\"titulo\": \"%s\", \"fen\": \"%s\", \"error\": \"%s\", \"solucion\": \"%s\"}",
                     sanitizarTextoJson(existentes[i].titulo).c_str(),
                     sanitizarTextoJson(existentes[i].notacionFen).c_str(),
                     sanitizarTextoJson(existentes[i].jugadaErroneaUCI).c_str(),
                     sanitizarTextoJson(existentes[i].mejorJugadaUCI).c_str());
    }
    std::fprintf(archivo, "\n]\n");
    std::fclose(archivo);
    return true;
}

} // namespace Ajedrez3DS
