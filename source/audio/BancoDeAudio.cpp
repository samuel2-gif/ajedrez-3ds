#include "audio/BancoDeAudio.hpp"

#include "nucleo/Constantes.hpp"

#include <cstdio>
#include <cstring>
#include <sys/stat.h>

namespace Ajedrez3DS {

namespace {

bool archivoExiste(const std::string& ruta) {
    struct stat informacion{};
    return stat(ruta.c_str(), &informacion) == 0;
}

float limitarVolumen(float valor) {
    if (valor < 0.0f) return 0.0f;
    if (valor > 1.0f) return 1.0f;
    return valor;
}

uint16_t leerUint16LE(const uint8_t* datos) {
    return static_cast<uint16_t>(datos[0] | (static_cast<uint16_t>(datos[1]) << 8));
}

uint32_t leerUint32LE(const uint8_t* datos) {
    return static_cast<uint32_t>(datos[0]) |
           (static_cast<uint32_t>(datos[1]) << 8) |
           (static_cast<uint32_t>(datos[2]) << 16) |
           (static_cast<uint32_t>(datos[3]) << 24);
}

EfectoSonido canonizarEfectoSonido(EfectoSonido efecto) {
    // Deduplicacion de WAVs compartidos: evita duplicar linearAlloc para clic.wav y mover.wav
    if (efecto == EfectoSonido::SeleccionarCasilla) return EfectoSonido::ClicMenu;
    if (efecto == EfectoSonido::Enroque)            return EfectoSonido::MoverPieza;
    return efecto;
}

const char* nombreArchivoParaEfecto(EfectoSonido efecto) {
    switch (efecto) {
        case EfectoSonido::ClicMenu:           return "clic.wav";
        case EfectoSonido::SeleccionarCasilla: return "clic.wav";
        case EfectoSonido::MoverPieza:         return "mover.wav";
        case EfectoSonido::CapturarPieza:      return "captura.wav";
        case EfectoSonido::Jaque:              return "jaque.wav";
        case EfectoSonido::Enroque:            return "mover.wav";
        case EfectoSonido::Coronacion:         return "coronacion.wav";
        case EfectoSonido::MovimientoInvalido: return "error.wav";
        case EfectoSonido::Victoria:           return "victoria.wav";
        default:                               return "clic.wav";
    }
}

const char* nombreArchivoParaContexto(ContextoAudio contexto) {
    switch (contexto) {
        case ContextoAudio::Menu:
            return "musica_menu.wav";
        case ContextoAudio::PartidaCalma:
        case ContextoAudio::PartidaTensa:
        case ContextoAudio::Analisis:
        case ContextoAudio::Victoria:
        case ContextoAudio::Derrota:
        default:
            return "musica_partida.wav";
    }
}

} // namespace

BancoDeAudio::~BancoDeAudio() {
    finalizar();
}

bool BancoDeAudio::inicializar(const std::string& nombreTema) {
    finalizar();

    nombreTema_   = nombreTema.empty() ? Constantes::TEMA_POR_DEFECTO : nombreTema;
    inicializado_ = true;

    // Inicializar DSP de 3DS de forma segura: si falta dspfirm.cdc, degradamos sin error
    const Result resultadoDsp = ndspInit();
    if (R_FAILED(resultadoDsp)) {
        dspDisponible_ = false;
        return true;
    }

    dspDisponible_ = true;
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);

    // Configurar interpolacion lineal en los canales que usaremos (0 = musica, 1..5 = SFX)
    for (int canal = 0; canal <= CANTIDAD_CANALES_SFX; ++canal) {
        ndspChnReset(canal);
        ndspChnSetInterp(canal, NDSP_INTERP_LINEAR);
    }

    cargarEfectosBase();
    return true;
}

void BancoDeAudio::finalizar() {
    if (!inicializado_) {
        return;
    }

    if (dspDisponible_) {
        detenerMusicaActual();
        for (int i = 0; i < CANTIDAD_CANALES_SFX; ++i) {
            ndspChnReset(PRIMER_CANAL_SFX + i);
        }
        liberarEfectosBase();
        ndspExit();
        dspDisponible_ = false;
    }

    musicaActualCargada_.clear();
    inicializado_ = false;
}

void BancoDeAudio::cambiarTema(const std::string& nuevoTema) {
    const std::string temaNormalizado = nuevoTema.empty() ? Constantes::TEMA_POR_DEFECTO : nuevoTema;
    if (temaNormalizado == nombreTema_) {
        return;
    }
    nombreTema_ = temaNormalizado;

    if (!dspDisponible_) {
        return;
    }

    for (int i = 0; i < CANTIDAD_CANALES_SFX; ++i) {
        ndspChnReset(PRIMER_CANAL_SFX + i);
    }
    liberarEfectosBase();
    cargarEfectosBase();

    // Recargar pista musical del contexto actual con el nuevo tema
    musicaActualCargada_.clear();
    reproducirMusicaDesdeArchivo(nombreArchivoParaContexto(contextoActual_));
}

bool BancoDeAudio::cargarArchivoWav(const std::string& rutaArchivo, MuestraWavLineal& salida) {
    liberarMuestra(salida);

    FILE* archivo = std::fopen(rutaArchivo.c_str(), "rb");
    if (archivo == nullptr) {
        return false;
    }

    uint8_t cabeceraRiff[12];
    if (std::fread(cabeceraRiff, 1, 12, archivo) != 12 ||
        std::memcmp(cabeceraRiff, "RIFF", 4) != 0 ||
        std::memcmp(cabeceraRiff + 8, "WAVE", 4) != 0) {
        std::fclose(archivo);
        return false;
    }

    bool encontroFmt  = false;
    bool encontroData = false;
    uint16_t formatoAudio   = 0;
    uint16_t numeroCanales  = 1;
    uint32_t frecuencia     = 22050;
    uint16_t bitsPorMuestra = 16;
    uint32_t tamanoDatos    = 0;
    long     posicionDatos  = 0;

    // Recorrer bloques RIFF hasta localizar "fmt " y "data"
    while (!encontroData) {
        uint8_t encabezadoBloque[8];
        if (std::fread(encabezadoBloque, 1, 8, archivo) != 8) {
            break;
        }
        const uint32_t tamanoBloque = leerUint32LE(encabezadoBloque + 4);

        if (std::memcmp(encabezadoBloque, "fmt ", 4) == 0 && tamanoBloque >= 16) {
            uint8_t datosFmt[16];
            if (std::fread(datosFmt, 1, 16, archivo) != 16) {
                break;
            }
            formatoAudio   = leerUint16LE(datosFmt + 0);
            numeroCanales  = leerUint16LE(datosFmt + 2);
            frecuencia     = leerUint32LE(datosFmt + 4);
            bitsPorMuestra = leerUint16LE(datosFmt + 14);
            encontroFmt    = true;
            if (tamanoBloque > 16) {
                std::fseek(archivo, static_cast<long>(tamanoBloque - 16), SEEK_CUR);
            }
        } else if (std::memcmp(encabezadoBloque, "data", 4) == 0) {
            tamanoDatos   = tamanoBloque;
            posicionDatos = std::ftell(archivo);
            encontroData  = true;
            break;
        } else {
            // Saltar bloques de metadatos (LIST, INFO, JUNK, etc.)
            const long salto = static_cast<long>(tamanoBloque + (tamanoBloque & 1));
            std::fseek(archivo, salto, SEEK_CUR);
        }
    }

    // Solo aceptamos PCM sin comprimir de 16 bits, mono o estereo, y tamano seguro para Linear RAM
    constexpr uint32_t MAXIMO_WAV_LINEAR_BYTES = 4 * 1024 * 1024;
    if (!encontroFmt || !encontroData || formatoAudio != 1 ||
        bitsPorMuestra != 16 || (numeroCanales != 1 && numeroCanales != 2) ||
        tamanoDatos == 0 || tamanoDatos > MAXIMO_WAV_LINEAR_BYTES ||
        linearSpaceFree() <= (tamanoDatos + 512U * 1024U)) {
        std::fclose(archivo);
        return false;
    }

    // El DSP de 3DS exige memoria lineal contigua asignada mediante linearAlloc
    uint8_t* memoriaLineal = static_cast<uint8_t*>(linearAlloc(tamanoDatos));
    if (memoriaLineal == nullptr) {
        std::fclose(archivo);
        return false;
    }

    std::fseek(archivo, posicionDatos, SEEK_SET);
    const std::size_t leidos = std::fread(memoriaLineal, 1, tamanoDatos, archivo);
    std::fclose(archivo);

    if (leidos == 0) {
        linearFree(memoriaLineal);
        return false;
    }

    // Vaciar cache de CPU para que el DSP lea los datos recien escritos en RAM
    DSP_FlushDataCache(memoriaLineal, static_cast<uint32_t>(leidos));

    salida.datosPcm           = memoriaLineal;
    salida.tamanoBytes        = static_cast<uint32_t>(leidos);
    salida.numeroCanales      = numeroCanales;
    salida.frecuenciaMuestreo = frecuencia;
    salida.cantidadMuestras   = static_cast<uint32_t>(leidos) / (numeroCanales * 2);
    return true;
}

void BancoDeAudio::liberarMuestra(MuestraWavLineal& muestra) {
    if (muestra.datosPcm != nullptr) {
        linearFree(muestra.datosPcm);
        muestra.datosPcm = nullptr;
    }
    muestra.tamanoBytes      = 0;
    muestra.cantidadMuestras = 0;
}

void BancoDeAudio::cargarEfectosBase() {
    for (std::size_t i = 0; i < muestrasEfectos_.size(); ++i) {
        const EfectoSonido efecto = static_cast<EfectoSonido>(i);
        if (canonizarEfectoSonido(efecto) != efecto) {
            continue; // Comparte el bufer lineal de su efecto canonico
        }
        const std::string ruta = resolverRutaAudio(nombreArchivoParaEfecto(efecto));
        cargarArchivoWav(ruta, muestrasEfectos_[i]);
    }
}

void BancoDeAudio::liberarEfectosBase() {
    for (auto& muestra : muestrasEfectos_) {
        liberarMuestra(muestra);
    }
}

void BancoDeAudio::aplicarVolumenCanal(int canal, float volumen) {
    if (!dspDisponible_) {
        return;
    }
    float mezcla[12] = {0.0f};
    mezcla[0] = volumen; // Altavoz izquierdo
    mezcla[1] = volumen; // Altavoz derecho
    ndspChnSetMix(canal, mezcla);
}

void BancoDeAudio::detenerMusicaActual() {
    if (dspDisponible_) {
        ndspChnReset(CANAL_MUSICA);
    }
    std::memset(&buferOndaMusica_, 0, sizeof(buferOndaMusica_));
    liberarMuestra(muestraMusica_);
    musicaActualCargada_.clear();
}

void BancoDeAudio::reproducirMusicaDesdeArchivo(const char* nombreArchivoWav) {
    if (!dspDisponible_ || nombreArchivoWav == nullptr) {
        return;
    }

    const std::string rutaObjetivo = !rutaMusicaPersonalizada_.empty()
                                         ? rutaMusicaPersonalizada_
                                         : resolverRutaAudio(nombreArchivoWav);

    if (musicaActualCargada_ == rutaObjetivo && muestraMusica_.estaCargada()) {
        return; // Ya esta sonando esta pista
    }

    detenerMusicaActual();

    std::string rutaCargada = rutaObjetivo;
    if (!cargarArchivoWav(rutaObjetivo, muestraMusica_)) {
        // Fallback automatico seguro a romfs:/audio/ si el WAV de SD falta o esta danado
        rutaCargada = std::string(Constantes::RUTA_ROMFS_AUDIO) + nombreArchivoWav;
        if (!cargarArchivoWav(rutaCargada, muestraMusica_)) {
            return;
        }
    }

    musicaActualCargada_ = rutaCargada;

    ndspChnReset(CANAL_MUSICA);
    ndspChnSetInterp(CANAL_MUSICA, NDSP_INTERP_LINEAR);
    ndspChnSetRate(CANAL_MUSICA, static_cast<float>(muestraMusica_.frecuenciaMuestreo));
    ndspChnSetFormat(CANAL_MUSICA,
                     (muestraMusica_.numeroCanales == 2) ? NDSP_FORMAT_STEREO_PCM16
                                                         : NDSP_FORMAT_MONO_PCM16);
    aplicarVolumenCanal(CANAL_MUSICA, volumenMusica_);

    std::memset(&buferOndaMusica_, 0, sizeof(buferOndaMusica_));
    buferOndaMusica_.data_vaddr = muestraMusica_.datosPcm;
    buferOndaMusica_.nsamples   = muestraMusica_.cantidadMuestras;
    buferOndaMusica_.looping    = true;

    ndspChnWaveBufAdd(CANAL_MUSICA, &buferOndaMusica_);
}

void BancoDeAudio::cambiarContexto(ContextoAudio nuevoContexto) {
    contextoActual_ = nuevoContexto;
    if (!inicializado_ || !dspDisponible_) {
        return;
    }
    reproducirMusicaDesdeArchivo(nombreArchivoParaContexto(nuevoContexto));
}

bool BancoDeAudio::establecerMusicaPersonalizada(const std::string& rutaWavAbsoluta) {
    rutaMusicaPersonalizada_ = rutaWavAbsoluta;
    musicaActualCargada_.clear();
    if (!inicializado_ || !dspDisponible_) {
        return true;
    }
    reproducirMusicaDesdeArchivo(nombreArchivoParaContexto(contextoActual_));
    return rutaWavAbsoluta.empty() || (musicaActualCargada_ == rutaWavAbsoluta);
}

void BancoDeAudio::reproducirEfecto(EfectoSonido efecto) {
    if (!inicializado_ || !dspDisponible_ || volumenEfectos_ <= 0.001f) {
        return;
    }

    const std::size_t indice = static_cast<std::size_t>(canonizarEfectoSonido(efecto));
    if (indice >= muestrasEfectos_.size() || !muestrasEfectos_[indice].estaCargada()) {
        return;
    }

    // Buscar un canal libre entre 1..5 para reproducir SFX simultaneos sin cortarse
    int indicePiscina = -1;
    for (int i = 0; i < CANTIDAD_CANALES_SFX; ++i) {
        if (!ndspChnIsPlaying(PRIMER_CANAL_SFX + i)) {
            indicePiscina = i;
            break;
        }
    }
    if (indicePiscina < 0) {
        indicePiscina      = siguienteCanalSfx_;
        siguienteCanalSfx_ = (siguienteCanalSfx_ + 1) % CANTIDAD_CANALES_SFX;
    }

    const int canal = PRIMER_CANAL_SFX + indicePiscina;
    const MuestraWavLineal& muestra = muestrasEfectos_[indice];

    ndspChnReset(canal);
    ndspChnSetInterp(canal, NDSP_INTERP_LINEAR);
    ndspChnSetRate(canal, static_cast<float>(muestra.frecuenciaMuestreo));
    ndspChnSetFormat(canal,
                     (muestra.numeroCanales == 2) ? NDSP_FORMAT_STEREO_PCM16
                                                  : NDSP_FORMAT_MONO_PCM16);
    aplicarVolumenCanal(canal, volumenEfectos_);

    ndspWaveBuf& buferOnda = buferesOndaSfx_[indicePiscina];
    std::memset(&buferOnda, 0, sizeof(buferOnda));
    buferOnda.data_vaddr = muestra.datosPcm;
    buferOnda.nsamples   = muestra.cantidadMuestras;
    buferOnda.looping    = false;

    ndspChnWaveBufAdd(canal, &buferOnda);
}

void BancoDeAudio::establecerVolumenMusica(float volumen) {
    volumenMusica_ = limitarVolumen(volumen);
    aplicarVolumenCanal(CANAL_MUSICA, volumenMusica_);
}

void BancoDeAudio::establecerVolumenEfectos(float volumen) {
    volumenEfectos_ = limitarVolumen(volumen);
    for (int i = 0; i < CANTIDAD_CANALES_SFX; ++i) {
        aplicarVolumenCanal(PRIMER_CANAL_SFX + i, volumenEfectos_);
    }
}

std::string BancoDeAudio::resolverRutaAudio(const std::string& nombreArchivo) const {
    std::string rutaSD = std::string(Constantes::RUTA_SD_PACKS) + "/" +
                         nombreTema_ + "/audio/" + nombreArchivo;
    if (archivoExiste(rutaSD)) {
        return rutaSD;
    }
    return std::string(Constantes::RUTA_ROMFS_AUDIO) + nombreArchivo;
}

} // namespace Ajedrez3DS
