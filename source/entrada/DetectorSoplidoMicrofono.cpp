#include "entrada/DetectorSoplidoMicrofono.hpp"

#include <cstdlib>
#include <malloc.h>

namespace Ajedrez3DS {

namespace {

constexpr uint32_t TAMANO_BUFER_MIC          = 0x4000; // 16 KB alineados a pagina (0x1000)
constexpr int      UMBRAL_AMPLITUD_SOPLIDO   = 42;     // Desviacion media sobre muestra de 8-bit sin signo
constexpr int      FOTOGRAMAS_SOPLIDO_MINIMO = 10;     // ~166 ms a 60 FPS
constexpr int      FOTOGRAMAS_ENFRIAMIENTO   = 30;     // 0.5 s tras borrar

} // namespace

DetectorSoplidoMicrofono::~DetectorSoplidoMicrofono() {
    finalizar();
}

bool DetectorSoplidoMicrofono::inicializar() {
    finalizar();

    // libctru exige un bufer compartido alineado a 0x1000 bytes
    buferCompartido_ = static_cast<uint8_t*>(memalign(0x1000, TAMANO_BUFER_MIC));
    if (buferCompartido_ == nullptr) {
        return false;
    }

    const Result resultado = micInit(buferCompartido_, TAMANO_BUFER_MIC);
    if (R_FAILED(resultado)) {
        free(buferCompartido_);
        buferCompartido_ = nullptr;
        disponible_      = false;
        return false;
    }

    tamanoBufer_ = micGetSampleDataSize();
    disponible_  = (tamanoBufer_ > 0);
    return disponible_;
}

void DetectorSoplidoMicrofono::finalizar() {
    if (disponible_) {
        activarMuestreo(false);
        micExit();
        disponible_ = false;
    }
    if (buferCompartido_ != nullptr) {
        free(buferCompartido_);
        buferCompartido_ = nullptr;
    }
    tamanoBufer_             = 0;
    fotogramasPicoSostenido_ = 0;
    fotogramasEnfriamiento_  = 0;
}

void DetectorSoplidoMicrofono::activarMuestreo(bool activar) {
    if (!disponible_ || muestreando_ == activar) {
        return;
    }
    if (activar) {
        if (R_SUCCEEDED(MICU_StartSampling(MICU_ENCODING_PCM8, MICU_SAMPLE_RATE_8180, 0, tamanoBufer_, true))) {
            muestreando_ = true;
        }
    } else {
        MICU_StopSampling();
        muestreando_ = false;
    }
}

bool DetectorSoplidoMicrofono::detectarSoplido(bool hayTrazosActivos) {
    if (!disponible_) {
        return false;
    }

    if (fotogramasEnfriamiento_ > 0) {
        --fotogramasEnfriamiento_;
    }

    // Ahorro de bateria: solo muestrear el microfono cuando hay trazos visibles
    if (!hayTrazosActivos) {
        activarMuestreo(false);
        fotogramasPicoSostenido_ = 0;
        return false;
    }

    activarMuestreo(true);
    if (!muestreando_ || fotogramasEnfriamiento_ > 0) {
        return false;
    }

    const uint32_t desplazamiento = micGetLastSampleOffset();
    if (tamanoBufer_ < 128) {
        return false;
    }

    // Calcular amplitud promedio en las ultimas 96 muestras (PCM8 centrado en 128)
    int sumaDesviacion = 0;
    constexpr uint32_t VENTANA = 96;
    const uint32_t inicio = (desplazamiento + tamanoBufer_ - VENTANA) % tamanoBufer_;
    for (uint32_t i = 0; i < VENTANA; ++i) {
        const uint8_t muestra = buferCompartido_[(inicio + i) % tamanoBufer_];
        sumaDesviacion += std::abs(static_cast<int>(muestra) - 128);
    }

    const int amplitudMedia = sumaDesviacion / static_cast<int>(VENTANA);
    if (amplitudMedia >= UMBRAL_AMPLITUD_SOPLIDO) {
        ++fotogramasPicoSostenido_;
        if (fotogramasPicoSostenido_ >= FOTOGRAMAS_SOPLIDO_MINIMO) {
            fotogramasPicoSostenido_ = 0;
            fotogramasEnfriamiento_  = FOTOGRAMAS_ENFRIAMIENTO;
            return true;
        }
    } else if (fotogramasPicoSostenido_ > 0) {
        --fotogramasPicoSostenido_;
    }

    return false;
}

} // namespace Ajedrez3DS
