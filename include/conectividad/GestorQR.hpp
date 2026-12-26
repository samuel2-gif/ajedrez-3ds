#pragma once

#include "qrcodegen.h"

#include <3ds.h>
#include <citro2d.h>
#include <cstdint>
#include <string>

namespace Ajedrez3DS {

/**
 * @brief Tipo de carga soportada por el escaner QR de Ajedrez 3DS.
 */
enum class TipoContenidoQR : uint8_t {
    Ninguno = 0,
    RetoFen,           // CHESS3DS|<FEN>|<etiqueta>
    BotPersonalizado,  // CH3D:BOT|{...json...}
    TemaPaleta,        // CH3D:TEMA|{...json...}
    PackRemoto,        // CH3D:PACK|https://.../pack.json
    TokenLichess       // lip_... (Personal Access Token de Lichess)
};

/**
 * @brief Carga unificada decodificada desde un codigo QR.
 */
struct ContenidoCodigoQR {
    TipoContenidoQR tipo = TipoContenidoQR::Ninguno;
    std::string     cargaPrincipal;
    std::string     etiqueta;
};

/**
 * @brief Reto tactico decodificado desde un codigo QR con formato:
 *        CHESS3DS|<FEN>|<etiqueta>
 */
struct RetoCodigoQR {
    bool        valido = false;
    std::string notacionFen;
    std::string etiqueta;
};

/**
 * @brief Generador y escaner de retos tacticos por codigo QR sin Internet:
 *        - Generacion: third_party/qrcodegen/ dibujado con C2D_DrawRectSolid (cero VRAM).
 *        - Escaneo: third_party/quirc/ sobre la camara trasera 320x240 (camInit/CAMU)
 *          en un hilo secundario con LightLock y degradacion segura si no hay camara.
 */
class GestorQR {
public:
    GestorQR();
    ~GestorQR();

    GestorQR(const GestorQR&) = delete;
    GestorQR& operator=(const GestorQR&) = delete;

    /**
     * @brief Codifica "CHESS3DS|<FEN>|<etiqueta>" en el bufer interno de qrcodegen.
     */
    bool generarRetoQR(const std::string& notacionFen, const std::string& etiqueta);

    /**
     * @brief Codifica cualquier cadena de texto (ej. CH3D:BOT|{...}) en el bufer QR.
     */
    bool generarTextoQR(const std::string& textoCompleto);

    /**
     * @brief Dibuja el codigo QR generado mediante rectangulos solidos (cero VRAM extra).
     */
    void dibujarQRGenerado(float posicionX, float posicionY, float tamanoTotalPx, float profundidadZ) const;

    /**
     * @brief Inicia el escaneo en segundo plano usando la camara trasera (CAMU 320x240) + quirc.
     */
    bool iniciarEscaneoCamara();

    /**
     * @brief Detiene la camara y el hilo de decodificacion quirc limpiamente.
     */
    void detenerEscaneoCamara();

    /**
     * @brief Dibuja la vista previa en vivo de la camara (C3D_Tex dinamica) con recuadro guia
     *        centrado, o un aviso limpio si la camara no devuelve senal (ej. emulador).
     */
    void dibujarVistaPreviaCamara(float posicionX,
                                  float posicionY,
                                  float ancho,
                                  float alto,
                                  float profundidadZ,
                                  C2D_TextBuf buferTexto) const;

    bool              tieneQRGenerado() const { return qrGeneradoValido_; }
    bool              estaEscaneando() const;
    bool              tieneRetoEscaneado() const;
    RetoCodigoQR      consumirRetoEscaneado();
    bool              tieneContenidoEscaneado() const;
    ContenidoCodigoQR consumirContenidoEscaneado();
    std::string       obtenerMensajeEstado() const;

    /**
     * @brief Parsea una cadena "CHESS3DS|<FEN>|<etiqueta>" en un RetoCodigoQR.
     */
    static RetoCodigoQR interpretarCadenaReto(const std::string& textoCrudo);

    /**
     * @brief Parsea cualquier prefijo soportado (CHESS3DS|, CH3D:BOT|, CH3D:TEMA|, CH3D:PACK|).
     */
    static ContenidoCodigoQR interpretarContenidoQR(const std::string& textoCrudo);

private:
    static void funcionHiloEscaneo(void* argumento);
    void ejecutarBucleCamaraYQuirc();

    // Buferes estaticos para qrcodegen (cero heap)
    uint8_t buferQr_[qrcodegen_BUFFER_LEN_MAX]{};
    uint8_t buferTemporalQr_[qrcodegen_BUFFER_LEN_MAX]{};
    bool    qrGeneradoValido_ = false;

    // Estado del escaner de camara + quirc (protegido con LightLock)
    mutable LightLock cerrojo_{};
    Thread            hiloEscaneo_       = nullptr;
    bool              detenerSolicitado_ = false;
    bool              escaneando_        = false;
    bool              senalCamaraValida_ = false;
    bool              hayCuadroPreview_  = false;
    uint16_t          buferPreview160x120_[160 * 120]{};
    mutable C3D_Tex   texturaPreview_{};
    mutable Tex3DS_SubTexture subtexPreview_{};
    mutable bool      texturaPreviewInicializada_ = false;
    RetoCodigoQR      retoEscaneado_;
    ContenidoCodigoQR contenidoEscaneado_;
    std::string       mensajeEstado_     = "Listo para generar o escanear QR.";
};

} // namespace Ajedrez3DS
