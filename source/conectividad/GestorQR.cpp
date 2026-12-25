#include "conectividad/GestorQR.hpp"

#include "quirc.h"

#include <cstdlib>
#include <cstring>

namespace Ajedrez3DS {

namespace {

constexpr int ANCHO_CAMARA = 320;
constexpr int ALTO_CAMARA  = 240;

} // namespace

GestorQR::GestorQR() {
    LightLock_Init(&cerrojo_);
}

GestorQR::~GestorQR() {
    detenerEscaneoCamara();
}

bool GestorQR::generarRetoQR(const std::string& notacionFen, const std::string& etiqueta) {
    return generarTextoQR("CHESS3DS|" + notacionFen + "|" + etiqueta);
}

bool GestorQR::generarTextoQR(const std::string& textoCompleto) {
    qrGeneradoValido_ = qrcodegen_encodeText(
        textoCompleto.c_str(),
        buferTemporalQr_,
        buferQr_,
        qrcodegen_Ecc_LOW,
        qrcodegen_VERSION_MIN,
        qrcodegen_VERSION_MAX,
        qrcodegen_Mask_AUTO,
        true
    );
    return qrGeneradoValido_;
}

void GestorQR::dibujarQRGenerado(float posicionX, float posicionY, float tamanoTotalPx, float profundidadZ) const {
    if (!qrGeneradoValido_) {
        return;
    }

    const int tamanoModulos = qrcodegen_getSize(buferQr_);
    if (tamanoModulos <= 0) {
        return;
    }

    constexpr int MARGEN_QUIET = 2;
    const float moduloPx = tamanoTotalPx / static_cast<float>(tamanoModulos + MARGEN_QUIET * 2);

    // Fondo blanco (zona de silencio obligatoria para lectura fiable con camaras)
    C2D_DrawRectSolid(posicionX, posicionY, profundidadZ, tamanoTotalPx, tamanoTotalPx, C2D_Color32(255, 255, 255, 255));

    const uint32_t colorModulo = C2D_Color32(14, 16, 22, 255);
    for (int y = 0; y < tamanoModulos; ++y) {
        for (int x = 0; x < tamanoModulos; ++x) {
            if (qrcodegen_getModule(buferQr_, x, y)) {
                const float rx = posicionX + static_cast<float>(x + MARGEN_QUIET) * moduloPx;
                const float ry = posicionY + static_cast<float>(y + MARGEN_QUIET) * moduloPx;
                C2D_DrawRectSolid(rx, ry, profundidadZ + 0.01f, moduloPx + 0.4f, moduloPx + 0.4f, colorModulo);
            }
        }
    }
}

RetoCodigoQR GestorQR::interpretarCadenaReto(const std::string& textoCrudo) {
    RetoCodigoQR resultado;
    if (textoCrudo.rfind("CHESS3DS|", 0) != 0) {
        return resultado;
    }

    const std::size_t sep1 = textoCrudo.find('|');
    const std::size_t sep2 = textoCrudo.find('|', sep1 + 1);
    if (sep2 == std::string::npos || sep2 <= sep1 + 1) {
        return resultado;
    }

    resultado.notacionFen = textoCrudo.substr(sep1 + 1, sep2 - sep1 - 1);
    resultado.etiqueta    = textoCrudo.substr(sep2 + 1);
    resultado.valido      = !resultado.notacionFen.empty();
    return resultado;
}

ContenidoCodigoQR GestorQR::interpretarContenidoQR(const std::string& textoCrudo) {
    ContenidoCodigoQR res;
    if (textoCrudo.rfind("CH3D:BOT|", 0) == 0) {
        res.tipo           = TipoContenidoQR::BotPersonalizado;
        res.cargaPrincipal = textoCrudo.substr(9);
        return res;
    }
    if (textoCrudo.rfind("CH3D:TEMA|", 0) == 0) {
        res.tipo           = TipoContenidoQR::TemaPaleta;
        res.cargaPrincipal = textoCrudo.substr(10);
        return res;
    }
    if (textoCrudo.rfind("CH3D:PACK|", 0) == 0) {
        res.tipo           = TipoContenidoQR::PackRemoto;
        res.cargaPrincipal = textoCrudo.substr(10);
        return res;
    }
    if (textoCrudo.rfind("lip_", 0) == 0 && textoCrudo.size() >= 12) {
        res.tipo           = TipoContenidoQR::TokenLichess;
        res.cargaPrincipal = textoCrudo;
        return res;
    }
    RetoCodigoQR reto = interpretarCadenaReto(textoCrudo);
    if (reto.valido) {
        res.tipo           = TipoContenidoQR::RetoFen;
        res.cargaPrincipal = reto.notacionFen;
        res.etiqueta       = reto.etiqueta;
    }
    return res;
}

bool GestorQR::iniciarEscaneoCamara() {
    detenerEscaneoCamara();

    LightLock_Lock(&cerrojo_);
    detenerSolicitado_  = false;
    escaneando_         = true;
    retoEscaneado_      = RetoCodigoQR{};
    contenidoEscaneado_ = ContenidoCodigoQR{};
    mensajeEstado_      = "Iniciando camara trasera 320x240 (CAMU + quirc)...";
    LightLock_Unlock(&cerrojo_);

    s32 prioMain = 0x30;
    svcGetThreadPriority(&prioMain, CUR_THREAD_HANDLE);
    hiloEscaneo_ = threadCreate(&GestorQR::funcionHiloEscaneo, this, 64 * 1024, prioMain + 3, -2, false);
    if (hiloEscaneo_ == nullptr) {
        LightLock_Lock(&cerrojo_);
        escaneando_    = false;
        mensajeEstado_ = "No se pudo iniciar el hilo de escaneo QR.";
        LightLock_Unlock(&cerrojo_);
        return false;
    }
    return true;
}

void GestorQR::detenerEscaneoCamara() {
    LightLock_Lock(&cerrojo_);
    detenerSolicitado_ = true;
    LightLock_Unlock(&cerrojo_);

    if (hiloEscaneo_ != nullptr) {
        threadJoin(hiloEscaneo_, U64_MAX);
        threadFree(hiloEscaneo_);
        hiloEscaneo_ = nullptr;
    }

    LightLock_Lock(&cerrojo_);
    escaneando_        = false;
    detenerSolicitado_ = false;
    LightLock_Unlock(&cerrojo_);
}

void GestorQR::funcionHiloEscaneo(void* argumento) {
    auto* self = static_cast<GestorQR*>(argumento);
    if (self != nullptr) {
        self->ejecutarBucleCamaraYQuirc();
    }
}

void GestorQR::ejecutarBucleCamaraYQuirc() {
    // 1. Inicializacion segura de CAMU (degrada sin crashear en emuladores sin webcam)
    if (R_FAILED(camInit())) {
        LightLock_Lock(&cerrojo_);
        escaneando_    = false;
        mensajeEstado_ = "Camara no disponible en este emulador/consola.";
        LightLock_Unlock(&cerrojo_);
        return;
    }

    Result res = CAMU_SetSize(SELECT_OUT1, SIZE_QVGA, CONTEXT_A);
    if (R_SUCCEEDED(res)) res = CAMU_SetOutputFormat(SELECT_OUT1, OUTPUT_RGB_565, CONTEXT_A);
    if (R_SUCCEEDED(res)) res = CAMU_SetFrameRate(SELECT_OUT1, FRAME_RATE_15);
    if (R_SUCCEEDED(res)) res = CAMU_SetNoiseFilter(SELECT_OUT1, true);
    if (R_SUCCEEDED(res)) res = CAMU_SetAutoExposure(SELECT_OUT1, true);
    if (R_SUCCEEDED(res)) res = CAMU_SetAutoWhiteBalance(SELECT_OUT1, true);
    if (R_SUCCEEDED(res)) res = CAMU_SetTrimming(PORT_CAM1, false);
    if (R_SUCCEEDED(res)) res = CAMU_Activate(SELECT_OUT1);

    u32 tamanoTransferencia = 0;
    if (R_SUCCEEDED(res)) res = CAMU_GetMaxBytes(&tamanoTransferencia, ANCHO_CAMARA, ALTO_CAMARA);
    if (R_SUCCEEDED(res)) res = CAMU_SetTransferBytes(PORT_CAM1, tamanoTransferencia, ANCHO_CAMARA, ALTO_CAMARA);

    if (R_FAILED(res)) {
        CAMU_Activate(SELECT_NONE);
        camExit();
        LightLock_Lock(&cerrojo_);
        escaneando_    = false;
        mensajeEstado_ = "No se pudo configurar la camara trasera (CAMU).";
        LightLock_Unlock(&cerrojo_);
        return;
    }

    struct quirc* decodificador = quirc_new();
    if (decodificador == nullptr || quirc_resize(decodificador, ANCHO_CAMARA, ALTO_CAMARA) < 0) {
        if (decodificador != nullptr) quirc_destroy(decodificador);
        CAMU_Activate(SELECT_NONE);
        camExit();
        LightLock_Lock(&cerrojo_);
        escaneando_    = false;
        mensajeEstado_ = "Memoria insuficiente para decodificador quirc.";
        LightLock_Unlock(&cerrojo_);
        return;
    }

    const std::size_t bytesCuadro = static_cast<std::size_t>(ANCHO_CAMARA * ALTO_CAMARA * 2);
    uint16_t* buferRgb565 = static_cast<uint16_t*>(std::malloc(bytesCuadro));
    if (buferRgb565 == nullptr) {
        quirc_destroy(decodificador);
        CAMU_Activate(SELECT_NONE);
        camExit();
        return;
    }

    CAMU_ClearBuffer(PORT_CAM1);
    CAMU_StartCapture(PORT_CAM1);

    LightLock_Lock(&cerrojo_);
    mensajeEstado_ = "Apunta la camara trasera a un codigo QR de Ajedrez 3DS...";
    LightLock_Unlock(&cerrojo_);

    while (true) {
        LightLock_Lock(&cerrojo_);
        const bool salir = detenerSolicitado_;
        LightLock_Unlock(&cerrojo_);
        if (salir) break;

        Handle eventoRecepcion = 0;
        if (R_SUCCEEDED(CAMU_SetReceiving(&eventoRecepcion, buferRgb565, PORT_CAM1, bytesCuadro, static_cast<s16>(tamanoTransferencia)))) {
            svcWaitSynchronization(eventoRecepcion, 300000000LL); // 300 ms timeout para responder a cancelar
            svcCloseHandle(eventoRecepcion);

            int w = 0, h = 0;
            uint8_t* imagenGris = quirc_begin(decodificador, &w, &h);
            if (imagenGris != nullptr && w == ANCHO_CAMARA && h == ALTO_CAMARA) {
                for (int i = 0; i < ANCHO_CAMARA * ALTO_CAMARA; ++i) {
                    const uint16_t p = buferRgb565[i];
                    const uint8_t r = static_cast<uint8_t>(((p >> 11) & 0x1F) << 3);
                    const uint8_t g = static_cast<uint8_t>(((p >> 5)  & 0x3F) << 2);
                    const uint8_t b = static_cast<uint8_t>((p & 0x1F) << 3);
                    imagenGris[i]   = static_cast<uint8_t>((r * 30 + g * 59 + b * 11) / 100);
                }

                // Filtro rapido de contraste (64 muestras distribuidas en cuadricula 8x8):
                // si la imagen es uniforme/negra (emulador o camara tapada), omitimos quirc_end()
                uint8_t minLum = 255;
                uint8_t maxLum = 0;
                for (int gy = 0; gy < 8; ++gy) {
                    const int fila = 15 + gy * 30;
                    for (int gx = 0; gx < 8; ++gx) {
                        const uint8_t lum = imagenGris[fila * ANCHO_CAMARA + (20 + gx * 40)];
                        if (lum < minLum) minLum = lum;
                        if (lum > maxLum) maxLum = lum;
                    }
                }
                if (static_cast<int>(maxLum - minLum) < 24) {
                    continue;
                }

                quirc_end(decodificador);

                const int cantidadCodigos = quirc_count(decodificador);
                for (int c = 0; c < cantidadCodigos; ++c) {
                    struct quirc_code codigo{};
                    struct quirc_data datos{};
                    quirc_extract(decodificador, c, &codigo);
                    if (quirc_decode(&codigo, &datos) == QUIRC_SUCCESS) {
                        std::string texto(reinterpret_cast<const char*>(datos.payload),
                                          static_cast<std::size_t>(datos.payload_len));
                        ContenidoCodigoQR contenido = interpretarContenidoQR(texto);
                        if (contenido.tipo != TipoContenidoQR::Ninguno) {
                            LightLock_Lock(&cerrojo_);
                            contenidoEscaneado_ = contenido;
                            if (contenido.tipo == TipoContenidoQR::RetoFen) {
                                retoEscaneado_.valido      = true;
                                retoEscaneado_.notacionFen = contenido.cargaPrincipal;
                                retoEscaneado_.etiqueta    = contenido.etiqueta;
                                mensajeEstado_ = "QR Reto detectado: " + contenido.etiqueta;
                            } else if (contenido.tipo == TipoContenidoQR::BotPersonalizado) {
                                mensajeEstado_ = "QR de Bot personalizado detectado!";
                            } else if (contenido.tipo == TipoContenidoQR::TemaPaleta) {
                                mensajeEstado_ = "QR de Tema de tablero detectado!";
                            } else if (contenido.tipo == TipoContenidoQR::PackRemoto) {
                                mensajeEstado_ = "QR de Pack HTTPS detectado!";
                            } else if (contenido.tipo == TipoContenidoQR::TokenLichess) {
                                mensajeEstado_ = "Token Lichess (lip_...) escaneado!";
                            }
                            escaneando_ = false;
                            LightLock_Unlock(&cerrojo_);
                            goto finalizar_escaneo;
                        }
                    }
                }
            }
        }
    }

finalizar_escaneo:
    CAMU_StopCapture(PORT_CAM1);
    CAMU_Activate(SELECT_NONE);
    camExit();
    std::free(buferRgb565);
    quirc_destroy(decodificador);

    LightLock_Lock(&cerrojo_);
    escaneando_ = false;
    LightLock_Unlock(&cerrojo_);
}

bool GestorQR::estaEscaneando() const {
    LightLock_Lock(&cerrojo_);
    const bool e = escaneando_;
    LightLock_Unlock(&cerrojo_);
    return e;
}

bool GestorQR::tieneRetoEscaneado() const {
    LightLock_Lock(&cerrojo_);
    const bool ok = retoEscaneado_.valido;
    LightLock_Unlock(&cerrojo_);
    return ok;
}

RetoCodigoQR GestorQR::consumirRetoEscaneado() {
    LightLock_Lock(&cerrojo_);
    RetoCodigoQR copia = retoEscaneado_;
    retoEscaneado_ = RetoCodigoQR{};
    LightLock_Unlock(&cerrojo_);
    return copia;
}

bool GestorQR::tieneContenidoEscaneado() const {
    LightLock_Lock(&cerrojo_);
    const bool ok = (contenidoEscaneado_.tipo != TipoContenidoQR::Ninguno);
    LightLock_Unlock(&cerrojo_);
    return ok;
}

ContenidoCodigoQR GestorQR::consumirContenidoEscaneado() {
    LightLock_Lock(&cerrojo_);
    ContenidoCodigoQR copia = contenidoEscaneado_;
    contenidoEscaneado_ = ContenidoCodigoQR{};
    LightLock_Unlock(&cerrojo_);
    return copia;
}

std::string GestorQR::obtenerMensajeEstado() const {
    LightLock_Lock(&cerrojo_);
    const std::string m = mensajeEstado_;
    LightLock_Unlock(&cerrojo_);
    return m;
}

} // namespace Ajedrez3DS
