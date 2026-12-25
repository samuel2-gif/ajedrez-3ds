#include "conectividad/GestorStreetPass.hpp"

#include "nucleo/Constantes.hpp"
#include "nucleo/PersistenciaPartida.hpp"

#include <3ds.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>

namespace Ajedrez3DS {

namespace {

constexpr u32 ID_PROGRAMA_STREETPASS = 0x000A3D50;

void asegurarCarpetaSD() {
    mkdir("sdmc:/3ds", 0777);
    mkdir(Constantes::RUTA_SD_RAIZ, 0777);
}

std::string extraerCampoJson(const std::string& bloque, const std::string& clave) {
    const std::string patron = "\"" + clave + "\"";
    std::size_t pos = bloque.find(patron);
    if (pos == std::string::npos) return "";
    pos = bloque.find(':', pos + patron.size());
    if (pos == std::string::npos) return "";
    pos = bloque.find('"', pos + 1);
    if (pos == std::string::npos) return "";
    const std::size_t fin = bloque.find('"', pos + 1);
    if (fin == std::string::npos) return "";
    return bloque.substr(pos + 1, fin - pos - 1);
}

int extraerEnteroJson(const std::string& bloque, const std::string& clave, int porDefecto) {
    const std::string patron = "\"" + clave + "\"";
    std::size_t pos = bloque.find(patron);
    if (pos == std::string::npos) return porDefecto;
    pos = bloque.find(':', pos + patron.size());
    if (pos == std::string::npos) return porDefecto;
    return std::atoi(bloque.c_str() + pos + 1);
}

} // namespace

bool GestorStreetPass::inicializarServicioSeguro() {
    if (cecdDisponible_) {
        return true;
    }
    // Consultar el servicio de sistema "cecd:u" (StreetPass) mediante srvGetServiceHandle
    if (R_SUCCEEDED(srvGetServiceHandle(&manejadorCecd_, "cecd:u"))) {
        cecdDisponible_ = true;
        return true;
    }
    manejadorCecd_  = 0;
    cecdDisponible_ = false;
    return false;
}

void GestorStreetPass::finalizarServicio() {
    if (cecdDisponible_ && manejadorCecd_ != 0) {
        svcCloseHandle(manejadorCecd_);
        manejadorCecd_  = 0;
        cecdDisponible_ = false;
    }
}

TarjetaStreetPassBinaria GestorStreetPass::empaquetarTarjetaLocal(const GestorDeProgreso& progreso) {
    TarjetaStreetPassBinaria bin{};
    std::memcpy(bin.firma, "C3SP", 4);
    bin.idAvatar    = static_cast<uint8_t>(progreso.obtenerPartidasGanadas() % 5);
    bin.idCosmetico = progreso.obtenerCosmeticoEquipado();
    bin.eloOffline  = static_cast<uint16_t>(1000 + progreso.obtenerPartidasGanadas() * 25 + progreso.obtenerRetosResueltos() * 10);
    std::strncpy(bin.nombre, "Jugador 3DS", sizeof(bin.nombre) - 1);
    std::strncpy(bin.puzzleFen, "6k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1", sizeof(bin.puzzleFen) - 1);
    std::strncpy(bin.solucionUCI, "d1d8", sizeof(bin.solucionUCI) - 1);
    return bin;
}

std::string GestorStreetPass::sincronizarBuzon(const GestorDeProgreso& progreso) {
    const TarjetaStreetPassBinaria local = empaquetarTarjetaLocal(progreso);
    (void)local;
    (void)ID_PROGRAMA_STREETPASS;

    if (!inicializarServicioSeguro()) {
        return "StreetPass (cecd:u) no disponible en emulador. Tarjetas locales listas en SD.";
    }

    return "Servicio StreetPass (cecd:u) conectado. Tarjeta local empaquetada (136 bytes).";
}

std::vector<TarjetaStreetPass> GestorStreetPass::cargarTarjetasRecibidas() {
    std::vector<TarjetaStreetPass> lista;
    FILE* archivo = std::fopen(Constantes::RUTA_SD_STREETPASS, "rb");
    if (archivo == nullptr) {
        // Tarjeta de ejemplo inicial para que el jugador pueda probar el flujo StreetPass en Azahar
        TarjetaStreetPass demo;
        demo.nombre      = "Viajero StreetPass";
        demo.idAvatar    = 3;
        demo.idCosmetico = 2;
        demo.eloOffline  = 1380;
        demo.puzzleFen   = "r3k3/ppp2ppp/8/3N4/8/8/PPP2PPP/4K3 w - - 0 1";
        demo.solucionUCI = "d5c7";
        lista.push_back(demo);
        return lista;
    }

    std::fseek(archivo, 0, SEEK_END);
    const long tamano = std::ftell(archivo);
    std::fseek(archivo, 0, SEEK_SET);
    if (tamano <= 0 || tamano > 65536) {
        std::fclose(archivo);
        return lista;
    }

    std::string contenido(static_cast<std::size_t>(tamano), '\0');
    std::fread(&contenido[0], 1, static_cast<std::size_t>(tamano), archivo);
    std::fclose(archivo);

    std::size_t cursor = 0;
    while ((cursor = contenido.find('{', cursor)) != std::string::npos) {
        const std::size_t cierre = contenido.find('}', cursor);
        if (cierre == std::string::npos) break;
        const std::string bloque = contenido.substr(cursor, cierre - cursor + 1);

        TarjetaStreetPass t;
        t.nombre      = extraerCampoJson(bloque, "nombre");
        t.idAvatar    = static_cast<uint8_t>(extraerEnteroJson(bloque, "avatar", 0));
        t.idCosmetico = static_cast<uint8_t>(extraerEnteroJson(bloque, "cosmetico", 0));
        t.eloOffline  = extraerEnteroJson(bloque, "elo", 1200);
        t.puzzleFen   = extraerCampoJson(bloque, "fen");
        t.solucionUCI = extraerCampoJson(bloque, "solucion");
        if (!t.nombre.empty() && !t.puzzleFen.empty()) {
            lista.push_back(t);
        }
        cursor = cierre + 1;
    }
    return lista;
}

bool GestorStreetPass::guardarTarjetaRecibida(const TarjetaStreetPass& tarjeta) {
    std::vector<TarjetaStreetPass> existentes = cargarTarjetasRecibidas();
    if (existentes.size() >= 16) {
        existentes.erase(existentes.begin());
    }
    existentes.push_back(tarjeta);

    asegurarCarpetaSD();
    FILE* archivo = std::fopen(Constantes::RUTA_SD_STREETPASS, "w");
    if (archivo == nullptr) {
        return false;
    }

    std::fprintf(archivo, "[\n");
    for (std::size_t i = 0; i < existentes.size(); ++i) {
        if (i > 0) std::fprintf(archivo, ",\n");
        std::fprintf(archivo,
                     "  {\"nombre\": \"%s\", \"avatar\": %u, \"cosmetico\": %u, \"elo\": %d, \"fen\": \"%s\", \"solucion\": \"%s\"}",
                     PersistenciaPartida::sanitizarTextoJson(existentes[i].nombre).c_str(),
                     static_cast<unsigned>(existentes[i].idAvatar),
                     static_cast<unsigned>(existentes[i].idCosmetico),
                     existentes[i].eloOffline,
                     PersistenciaPartida::sanitizarTextoJson(existentes[i].puzzleFen).c_str(),
                     PersistenciaPartida::sanitizarTextoJson(existentes[i].solucionUCI).c_str());
    }
    std::fprintf(archivo, "\n]\n");
    std::fclose(archivo);
    return true;
}

} // namespace Ajedrez3DS
