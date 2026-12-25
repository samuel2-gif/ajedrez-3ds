#include "oponentes/OponenteHumano.hpp"

namespace Ajedrez3DS {

OponenteHumano::OponenteHumano(const char* nombreJugador)
    : nombreJugador_(nombreJugador) {}

void OponenteHumano::solicitarJugada(const std::string& /*notacionFen*/,
                                     const Tablero& /*tableroActual*/) {
    jugadaPendienteUCI_.clear();
    esperandoEntrada_ = true;
}

bool OponenteHumano::estaPensando() const {
    return esperandoEntrada_ && jugadaPendienteUCI_.empty();
}

bool OponenteHumano::tieneJugadaLista() const {
    return !jugadaPendienteUCI_.empty();
}

std::string OponenteHumano::obtenerJugadaUCI() {
    std::string jugada = jugadaPendienteUCI_;
    jugadaPendienteUCI_.clear();
    esperandoEntrada_ = false;
    return jugada;
}

void OponenteHumano::cancelarBusqueda() {
    jugadaPendienteUCI_.clear();
    esperandoEntrada_ = false;
}

const char* OponenteHumano::obtenerNombre() const {
    return nombreJugador_;
}

void OponenteHumano::registrarJugadaLocal(const std::string& jugadaUCI) {
    if (esperandoEntrada_) {
        jugadaPendienteUCI_ = jugadaUCI;
    }
}

} // namespace Ajedrez3DS
