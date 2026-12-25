#pragma once

#include <3ds.h>
#include <cstdint>

namespace Ajedrez3DS {

/**
 * @brief Detecta soplidos sostenidos sobre el microfono de Nintendo 3DS para
 *        borrar los trazos del Modo Tinta estilo Phantom Hourglass.
 *
 * Optimizacion y seguridad:
 * - Solo activa el muestreo (MICU_StartSampling) cuando existen trazos en pantalla.
 * - Si el hardware o emulador no soporta microfono, degrada silenciosamente sin crashear.
 */
class DetectorSoplidoMicrofono {
public:
    DetectorSoplidoMicrofono() = default;
    ~DetectorSoplidoMicrofono();

    DetectorSoplidoMicrofono(const DetectorSoplidoMicrofono&) = delete;
    DetectorSoplidoMicrofono& operator=(const DetectorSoplidoMicrofono&) = delete;

    bool inicializar();
    void finalizar();

    /**
     * @brief Evalua el microfono en el fotograma actual.
     * @param hayTrazosActivos Si es false, detiene el muestreo para ahorrar bateria y CPU.
     * @return true exactamente en el fotograma en que se confirma un soplido sostenido (~160 ms).
     */
    bool detectarSoplido(bool hayTrazosActivos);

    bool estaDisponible() const { return disponible_; }

private:
    void activarMuestreo(bool activar);

    uint8_t* buferCompartido_          = nullptr;
    uint32_t tamanoBufer_              = 0;
    bool     disponible_               = false;
    bool     muestreando_              = false;
    int      fotogramasPicoSostenido_  = 0;
    int      fotogramasEnfriamiento_   = 0;
};

} // namespace Ajedrez3DS
