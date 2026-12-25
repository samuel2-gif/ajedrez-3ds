#pragma once

#include "modos/GestorDeProgreso.hpp"

#include <3ds.h>
#include <cstdint>
#include <string>
#include <vector>

namespace Ajedrez3DS {

/**
 * @brief Bot personalizado instalado via QR offline (sdmc:/3ds/chess_3ds/bots/<id>.json).
 */
struct BotPersonalizadoSD {
    std::string id;
    std::string nombre;
    int         elo    = 1200;
    int         skill  = 6; // Skill Level Stockfish 11 (0..20)
    int         avatar = 0; // Indice de avatar 0..4 en personajes.t3x
    std::string frase;
    std::string foto;       // Nombre de archivo .bmp en sdmc:/3ds/chess_3ds/bots/fotos/ (vacio = generico)
};

/**
 * @brief Tema/paleta de tablero instalado via QR offline (sdmc:/3ds/chess_3ds/temas/<id>.json).
 */
struct TemaPersonalizadoSD {
    std::string id;
    std::string nombre;
    uint8_t     claraR  = 255;
    uint8_t     claraG  = 255;
    uint8_t     claraB  = 255;
    uint8_t     oscuraR = 255;
    uint8_t     oscuraG = 255;
    uint8_t     oscuraB = 255;
};

/**
 * @brief Archivo individual declarado dentro de un manifiesto remoto pack.json.
 */
struct ArchivoPackRemoto {
    std::string rutaRelativa; // Ej. "audio/musica_menu.wav" o "sprites/piezas.t3x"
    std::string urlHttps;
};

/**
 * @brief Manifiesto descargado desde CH3D:PACK|https://.../pack.json.
 */
struct ManifiestoPackQR {
    bool                           valido = false;
    std::string                    id;
    std::string                    nombre;
    std::string                    resumenContenido; // Ej. "Musica + SFX + Piezas"
    std::vector<ArchivoPackRemoto> archivos;
};

/**
 * @brief Elemento seleccionable en el menu Personalizar (etiqueta visible + ruta en SD o vacio = romfs).
 */
struct EntradaContenidoSD {
    std::string etiqueta;
    std::string rutaSD; // Vacio significa "Por defecto (romfs)"
};

enum class EstadoDescargaPack : uint8_t {
    Inactivo = 0,
    DescargandoManifiesto,
    EsperandoConfirmacion,
    DescargandoArchivos,
    Completado,
    Error
};

/**
 * @brief Gestiona la instalacion por QR y lectura desde tarjeta SD de:
 *        - Bots personalizados (sdmc:/3ds/chess_3ds/bots/<id>.json)
 *        - Temas/paletas (sdmc:/3ds/chess_3ds/temas/<id>.json)
 *        - Packs HTTPS (sdmc:/3ds/chess_3ds/packs/<id>/) descargados archivo por archivo
 *          mediante 3ds-curl + mbedTLS (CURLOPT_CAINFO = romfs:/datos/cacert.pem) en hilo secundario.
 */
class GestorPacksSD {
public:
    GestorPacksSD();
    ~GestorPacksSD();

    GestorPacksSD(const GestorPacksSD&) = delete;
    GestorPacksSD& operator=(const GestorPacksSD&) = delete;

    // --- Instaladores offline desde QR ---
    static bool instalarBotDesdeJson(const std::string& jsonCrudo, std::string& mensajeSalida);
    static bool instalarTemaDesdeJson(const std::string& jsonCrudo,
                                      TemaPersonalizadoSD& temaSalida,
                                      std::string& mensajeSalida);

    // --- Descarga segura HTTPS de packs (CH3D:PACK|https://.../pack.json) ---
    void iniciarDescargaManifiesto(const std::string& urlHttps);
    void confirmarDescargaArchivos();
    void cancelarOperacion();
    void reiniciarEstadoDescarga();

    EstadoDescargaPack obtenerEstadoDescarga() const;
    ManifiestoPackQR   obtenerManifiestoPendiente() const;
    std::string        obtenerMensajeEstado() const;
    void               obtenerProgreso(int& archivoActual, int& totalArchivos, int& porcentajeArchivo) const;

    // --- Escaneo de contenido instalado en tarjeta SD ---
    static std::vector<EntradaContenidoSD>  escanearMusicaEnSD();
    static std::vector<EntradaContenidoSD>  escanearPacksSfxEnSD();
    static std::vector<EntradaContenidoSD>  escanearPiezasEnSD();
    static std::vector<EntradaContenidoSD>  escanearCosmeticosEnSD();
    static std::vector<EntradaContenidoSD>  escanearMenusEnSD();
    static std::vector<BotPersonalizadoSD>  cargarBotsPersonalizados();
    static std::vector<TemaPersonalizadoSD> cargarTemasPersonalizados();

private:
    static void hiloDescargarManifiesto(void* arg);
    static void hiloDescargarArchivos(void* arg);
    static size_t callbackMemoria(void* ptr, size_t size, size_t nmemb, void* userdata);
    static size_t callbackArchivo(void* ptr, size_t size, size_t nmemb, void* userdata);
    static int    callbackProgreso(void* clientp, int64_t dltotal, int64_t dlnow, int64_t ultotal, int64_t ulnow);

    void detenerHilo();
    bool inicializarSocSiFalta();
    void liberarSocSiPropio();

    static bool sanitizarIdentificador(const std::string& entrada, std::string& salida);
    static bool parsearManifiestoJson(const std::string& json, ManifiestoPackQR& salida);

    mutable LightLock  cerrojo_{};
    Thread             hiloDescarga_        = nullptr;
    bool               cancelarSolicitado_  = false;
    EstadoDescargaPack estadoDescarga_      = EstadoDescargaPack::Inactivo;
    std::string        urlManifiestoTrabajo_;
    ManifiestoPackQR   manifiesto_;
    std::string        mensajeEstado_;
    int                archivoActual_       = 0;
    int                totalArchivos_       = 0;
    int                porcentajeArchivo_   = 0;

    u32*               buferSocPropio_      = nullptr;
    bool               socInicializadoAqui_ = false;
};

} // namespace Ajedrez3DS
