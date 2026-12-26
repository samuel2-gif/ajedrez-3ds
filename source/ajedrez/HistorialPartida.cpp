#include "ajedrez/HistorialPartida.hpp"

#include "nucleo/Constantes.hpp"

#include <cstdio>
#include <sys/stat.h>

namespace Ajedrez3DS {

namespace {

void asegurarCarpetaSD(const char* ruta) {
    // mkdir devuelve 0 si la creo o -1 si ya existia; en 3DS es seguro llamarlo en cascada
    mkdir(ruta, 0777);
}

} // namespace

void HistorialPartida::limpiar() {
    movimientos_.clear();
}

void HistorialPartida::registrarMovimiento(const Movimiento& movimiento) {
    movimientos_.push_back(movimiento);
}

Movimiento HistorialPartida::obtenerUltimoMovimiento() const {
    if (movimientos_.empty()) {
        return Movimiento{};
    }
    return movimientos_.back();
}

std::string HistorialPartida::generarTextoPGN(const std::string& nombreBlancas,
                                              const std::string& nombreNegras,
                                              const std::string& resultado) const {
    std::string pgn;
    pgn += "[Event \"Partida en Ajedrez 3DS\"]\n";
    pgn += "[Site \"Nintendo 3DS\"]\n";
    pgn += "[White \"" + nombreBlancas + "\"]\n";
    pgn += "[Black \"" + nombreNegras + "\"]\n";
    pgn += "[Result \"" + resultado + "\"]\n\n";

    for (std::size_t i = 0; i < movimientos_.size(); ++i) {
        if (i % 2 == 0) {
            pgn += std::to_string((i / 2) + 1) + ". ";
        }
        pgn += movimientos_[i].aFormatoUCI() + " ";
    }
    pgn += resultado + "\n";
    return pgn;
}

bool HistorialPartida::guardarEnTarjetaSD(const std::string& nombreArchivo,
                                          const std::string& nombreBlancas,
                                          const std::string& nombreNegras,
                                          const std::string& resultado) const {
    // Crear la jerarquia sdmc:/3ds/chess_3ds/partidas si no existe
    asegurarCarpetaSD("sdmc:/3ds");
    asegurarCarpetaSD(Constantes::RUTA_SD_RAIZ);
    asegurarCarpetaSD(Constantes::RUTA_SD_PARTIDAS);

    std::string rutaCompleta = std::string(Constantes::RUTA_SD_PARTIDAS) + "/" + nombreArchivo;
    FILE* archivo = std::fopen(rutaCompleta.c_str(), "w");
    if (!archivo) {
        return false;
    }

    std::string contenidoPGN = generarTextoPGN(nombreBlancas, nombreNegras, resultado);
    const std::size_t escritos = std::fwrite(contenidoPGN.data(), 1, contenidoPGN.size(), archivo);
    const int errClose = std::fclose(archivo);
    return (escritos == contenidoPGN.size() && errClose == 0);
}

} // namespace Ajedrez3DS
