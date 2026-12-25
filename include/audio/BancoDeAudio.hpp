#pragma once

#include <3ds.h>
#include <array>
#include <cstdint>
#include <string>

namespace Ajedrez3DS {

/**
 * @brief Contextos musicales desacoplados del juego.
 */
enum class ContextoAudio : uint8_t {
    Menu = 0,
    PartidaCalma,
    PartidaTensa,
    Analisis,
    Victoria,
    Derrota
};

/**
 * @brief Efectos de sonido cortos soportados por el motor ndsp.
 */
enum class EfectoSonido : uint8_t {
    ClicMenu = 0,
    SeleccionarCasilla,
    MoverPieza,
    CapturarPieza,
    Jaque,
    Enroque,
    Coronacion,
    MovimientoInvalido,
    Victoria,
    CantidadTotal
};

/**
 * @brief Representa un archivo WAV PCM de 16 bits cargado en memoria lineal (linearAlloc)
 *        para lectura directa por el procesador DSP de Nintendo 3DS.
 */
struct MuestraWavLineal {
    uint8_t* datosPcm           = nullptr;
    uint32_t tamanoBytes        = 0;
    uint32_t cantidadMuestras   = 0;
    uint32_t frecuenciaMuestreo = 22050;
    uint16_t numeroCanales      = 1;

    bool estaCargada() const { return datosPcm != nullptr && cantidadMuestras > 0; }
};

/**
 * @brief Motor de audio real para Nintendo 3DS basado en ndsp (libctru).
 *
 * Arquitectura de canales y memoria (apta para Old 3DS y New 3DS):
 * - Canal 0: musica de fondo en bucle (por contexto MENU / PARTIDA).
 * - Canales 1..5: piscina de 5 canales para SFX simultaneos sin cortarse entre si.
 * - Degradacion segura: si ndspInit() falla por falta de dspfirm.cdc, el motor
 *   permanece en modo silencioso sin crashear y lo informa en Ajustes.
 * - Prioridad de carga: sdmc:/3ds/chess_3ds/packs/<tema>/audio/<archivo>.wav
 *   con fallback automatico a romfs:/audio/<archivo>.wav.
 */
class BancoDeAudio {
public:
    BancoDeAudio() = default;
    ~BancoDeAudio();

    BancoDeAudio(const BancoDeAudio&) = delete;
    BancoDeAudio& operator=(const BancoDeAudio&) = delete;

    bool inicializar(const std::string& nombreTema);
    void finalizar();

    /**
     * @brief Cambia de tema de audio recargando los WAV desde SD o romfs:/.
     */
    void cambiarTema(const std::string& nuevoTema);

    /**
     * @brief Cambia el contexto musical activo (Canal 0 en bucle).
     */
    void cambiarContexto(ContextoAudio nuevoContexto);

    /**
     * @brief Activa una pista musical personalizada en SD (vacio = restaurar romfs por defecto).
     *        Valida cabecera WAV PCM y Linear RAM libre; si falla, vuelve automaticamente a romfs.
     */
    bool establecerMusicaPersonalizada(const std::string& rutaWavAbsoluta);

    /**
     * @brief Dispara un efecto de sonido en el primer canal libre (Canales 1..5).
     */
    void reproducirEfecto(EfectoSonido efecto);

    /**
     * @brief Ajusta volumen de musica (0.0f a 1.0f) en tiempo real.
     */
    void establecerVolumenMusica(float volumen);

    /**
     * @brief Ajusta volumen de efectos SFX (0.0f a 1.0f) en tiempo real.
     */
    void establecerVolumenEfectos(float volumen);

    float obtenerVolumenMusica() const { return volumenMusica_; }
    float obtenerVolumenEfectos() const { return volumenEfectos_; }

    /**
     * @brief Resuelve la ruta efectiva (prioridad SD -> fallback romfs:/audio/).
     */
    std::string resolverRutaAudio(const std::string& nombreArchivo) const;

    ContextoAudio obtenerContextoActual() const { return contextoActual_; }
    bool          estaInicializado() const { return inicializado_; }
    bool          estaDspDisponible() const { return dspDisponible_; }

private:
    static constexpr int CANAL_MUSICA       = 0;
    static constexpr int PRIMER_CANAL_SFX   = 1;
    static constexpr int CANTIDAD_CANALES_SFX = 5; // Canales 1..5

    bool cargarArchivoWav(const std::string& rutaArchivo, MuestraWavLineal& salida);
    void liberarMuestra(MuestraWavLineal& muestra);
    void cargarEfectosBase();
    void liberarEfectosBase();
    void reproducirMusicaDesdeArchivo(const char* nombreArchivoWav);
    void detenerMusicaActual();
    void aplicarVolumenCanal(int canal, float volumen);

    std::string   nombreTema_       = "predeterminado";
    std::string   rutaMusicaPersonalizada_;
    ContextoAudio contextoActual_   = ContextoAudio::Menu;
    std::string   musicaActualCargada_;

    bool          inicializado_     = false;
    bool          dspDisponible_    = false;
    float         volumenMusica_    = 0.70f;
    float         volumenEfectos_   = 0.85f;
    int           siguienteCanalSfx_ = 0;

    // Buferes de onda de ndsp (deben persistir en memoria mientras el DSP los reproduce)
    MuestraWavLineal muestraMusica_;
    ndspWaveBuf      buferOndaMusica_{};

    std::array<MuestraWavLineal, static_cast<std::size_t>(EfectoSonido::CantidadTotal)> muestrasEfectos_{};
    std::array<ndspWaveBuf, CANTIDAD_CANALES_SFX> buferesOndaSfx_{};
};

} // namespace Ajedrez3DS
