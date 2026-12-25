#include "modos/ConfiguracionPartida.hpp"

namespace Ajedrez3DS {

bool ConfiguracionPartida::puedeMostrarAnalisisEnVivo() const {
    if (esPartidaEnLinea) {
        return false; // Regla estricta de Fair Play: bloqueado en partidas online
    }
    return analisisEnVivoSolicitado;
}

bool ConfiguracionPartida::puedeMostrarBarraVentaja() const {
    if (esPartidaEnLinea) {
        return false; // Regla estricta de Fair Play: bloqueado en partidas online
    }
    return barraDeVentajaSolicitada;
}

bool ConfiguracionPartida::puedeMostrarInsigniasCalidad() const {
    if (esPartidaEnLinea) {
        return false; // Regla estricta de Fair Play: bloqueado en partidas online
    }
    return insigniasCalidadSolicitadas;
}

bool ConfiguracionPartida::tieneMutadoresActivos() const {
    if (esPartidaEnLinea) {
        return false;
    }
    return mutadorCaballoTeletransportador ||
           mutadorReyConArma ||
           mutadorPeonAriete ||
           mutadorTorreFortaleza ||
           mutadorAlfilRebote ||
           mutadorDamaFatigada ||
           modoNieblaDeGuerra ||
           modoAjedrezAtomico ||
           modoReyDeLaColina ||
           modoHorda;
}

void ConfiguracionPartida::aplicarModoFairPlayEnLinea() {
    esPartidaEnLinea            = true;
    analisisEnVivoSolicitado    = false;
    barraDeVentajaSolicitada    = false;
    insigniasCalidadSolicitadas = false;

    mutadorCaballoTeletransportador = false;
    mutadorReyConArma               = false;
    mutadorPeonAriete               = false;
    mutadorTorreFortaleza           = false;
    mutadorAlfilRebote              = false;
    mutadorDamaFatigada             = false;

    modoNieblaDeGuerra = false;
    modoAjedrezAtomico = false;
    modoReyDeLaColina  = false;
    modoHorda          = false;
}

} // namespace Ajedrez3DS
