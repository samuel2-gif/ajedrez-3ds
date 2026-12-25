#include "nucleo/Aplicacion.hpp"

#include <3ds.h>
#include <memory>

// Ampliar la pila del hilo principal de 32 KB (defecto de libctru) a 256 KB
// para evitar Stack Overflow en Old/New 3DS y emulador Azahar.
u32 __stacksize__ = 256 * 1024;

/**
 * @brief Punto de entrada principal de Ajedrez 3DS.
 *
 * Aplicacion se asigna en el heap (std::make_unique) porque su tamano
 * (con LienzoDeTinta, EscenasEntrenador, buferes QR y autosave) excede la pila
 * por defecto de 32 KB de Nintendo 3DS.
 */
int main(int /*argc*/, char* /*argv*/[]) {
    auto aplicacion = std::make_unique<Ajedrez3DS::Aplicacion>();

    if (aplicacion->inicializar()) {
        aplicacion->ejecutarBuclePrincipal();
    }

    aplicacion->finalizar();
    return 0;
}
