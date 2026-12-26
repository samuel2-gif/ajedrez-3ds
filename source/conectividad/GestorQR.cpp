#include "conectividad/GestorQR.hpp"

#include "quirc.h"

#include <cstdio>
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
    if (texturaPreviewInicializada_) {
        C3D_TexDelete(&texturaPreview_);
        texturaPreviewInicializada_ = false;
    }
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
    senalCamaraValida_  = false;
    hayCuadroPreview_   = false;
    retoEscaneado_      = RetoCodigoQR{};
    contenidoEscaneado_ = ContenidoCodigoQR{};
    mensajeEstado_      = "Iniciando camara trasera 320x240 (CAMU + quirc)...";
    LightLock_Unlock(&cerrojo_);

    s32 prioMain = 0x30;
    svcGetThreadPriority(&prioMain, CUR_THREAD_HANDLE);
    // Pila de 128 KB: quirc_decode utiliza buffers internos en pila al decodificar QR reales
    hiloEscaneo_ = threadCreate(&GestorQR::funcionHiloEscaneo, this, 128 * 1024, prioMain + 3, -2, false);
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
    // 1. Inicializacion segura de CAMU (reporta codigo Result exacto si falla en .cia o emulador)
    Result res = camInit();
    if (R_FAILED(res)) {
        char msgErr[96];
        std::snprintf(msgErr, sizeof(msgErr), "camInit fallo (0x%08lX). Verifica cam:u.", static_cast<unsigned long>(res));
        LightLock_Lock(&cerrojo_);
        escaneando_    = false;
        mensajeEstado_ = msgErr;
        LightLock_Unlock(&cerrojo_);
        return;
    }

    res = CAMU_SetSize(SELECT_OUT1, SIZE_QVGA, CONTEXT_A);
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
    if (R_SUCCEEDED(res)) res = CAMU_ClearBuffer(PORT_CAM1);
    if (R_SUCCEEDED(res)) res = CAMU_StartCapture(PORT_CAM1);

    if (R_FAILED(res)) {
        char msgErr[96];
        std::snprintf(msgErr, sizeof(msgErr), "Error CAMU (0x%08lX) al abrir camara.", static_cast<unsigned long>(res));
        CAMU_StopCapture(PORT_CAM1);
        CAMU_Activate(SELECT_NONE);
        camExit();
        LightLock_Lock(&cerrojo_);
        escaneando_    = false;
        mensajeEstado_ = msgErr;
        LightLock_Unlock(&cerrojo_);
        return;
    }

    struct quirc* decodificador = quirc_new();
    if (decodificador == nullptr || quirc_resize(decodificador, ANCHO_CAMARA, ALTO_CAMARA) < 0) {
        if (decodificador != nullptr) quirc_destroy(decodificador);
        CAMU_StopCapture(PORT_CAM1);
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
        CAMU_StopCapture(PORT_CAM1);
        CAMU_Activate(SELECT_NONE);
        camExit();
        LightLock_Lock(&cerrojo_);
        escaneando_    = false;
        mensajeEstado_ = "Sin RAM para bufer de camara QR.";
        LightLock_Unlock(&cerrojo_);
        return;
    }

    LightLock_Lock(&cerrojo_);
    mensajeEstado_ = "Camara activa: apunta a un QR (BOT / TEMA / PACK)...";
    LightLock_Unlock(&cerrojo_);

    while (true) {
        LightLock_Lock(&cerrojo_);
        const bool salir = detenerSolicitado_;
        LightLock_Unlock(&cerrojo_);
        if (salir) break;

        Handle eventoRecepcion = 0;
        if (R_SUCCEEDED(CAMU_SetReceiving(&eventoRecepcion, buferRgb565, PORT_CAM1, bytesCuadro, static_cast<s16>(tamanoTransferencia)))) {
            const Result resEspera = svcWaitSynchronization(eventoRecepcion, 300000000LL);
            svcCloseHandle(eventoRecepcion);
            if (R_FAILED(resEspera)) {
                LightLock_Lock(&cerrojo_);
                senalCamaraValida_ = false;
                LightLock_Unlock(&cerrojo_);
                continue;
            }

            // Copiar version 160x120 (submuestreo 2x2) para vista previa fluida a 60 FPS en pantalla superior
            LightLock_Lock(&cerrojo_);
            for (int py = 0; py < 120; ++py) {
                const int srcRow = (py * 2) * ANCHO_CAMARA;
                const int dstRow = py * 160;
                for (int px = 0; px < 160; ++px) {
                    buferPreview160x120_[dstRow + px] = buferRgb565[srcRow + (px * 2)];
                }
            }
            senalCamaraValida_ = true;
            hayCuadroPreview_  = true;
            LightLock_Unlock(&cerrojo_);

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

void GestorQR::dibujarVistaPreviaCamara(float posicionX,
                                        float posicionY,
                                        float ancho,
                                        float alto,
                                        float profundidadZ,
                                        C2D_TextBuf buferTexto) const {
    // Fondo oscuro del visor + marco exterior dorado
    C2D_DrawRectSolid(posicionX, posicionY, profundidadZ, ancho, alto, C2D_Color32(14, 17, 24, 245));
    const uint32_t bordeDorado = C2D_Color32(250, 212, 102, 255);
    C2D_DrawRectSolid(posicionX, posicionY, profundidadZ + 0.04f, ancho, 2.0f, bordeDorado);
    C2D_DrawRectSolid(posicionX, posicionY + alto - 2.0f, profundidadZ + 0.04f, ancho, 2.0f, bordeDorado);
    C2D_DrawRectSolid(posicionX, posicionY, profundidadZ + 0.04f, 2.0f, alto, bordeDorado);
    C2D_DrawRectSolid(posicionX + ancho - 2.0f, posicionY, profundidadZ + 0.04f, 2.0f, alto, bordeDorado);

    bool haySenal = false;
    bool subirCuadro = false;

    LightLock_Lock(&cerrojo_);
    haySenal = senalCamaraValida_;
    if (haySenal && hayCuadroPreview_) {
        if (!texturaPreviewInicializada_) {
            if (C3D_TexInit(&texturaPreview_, 256, 128, GPU_RGB565)) {
                C3D_TexSetFilter(&texturaPreview_, GPU_LINEAR, GPU_LINEAR);
                subtexPreview_.width  = 160;
                subtexPreview_.height = 120;
                subtexPreview_.left   = 0.0f;
                subtexPreview_.top    = 1.0f;
                subtexPreview_.right  = 160.0f / 256.0f;
                subtexPreview_.bottom = (128.0f - 120.0f) / 128.0f;
                texturaPreviewInicializada_ = true;
            }
        }
        if (texturaPreviewInicializada_ && texturaPreview_.data != nullptr) {
            uint16_t* dst = static_cast<uint16_t*>(texturaPreview_.data);
            for (uint32_t y = 0; y < 120; ++y) {
                const uint32_t yDst   = 127U - y;
                const uint32_t tileY  = yDst >> 3;
                const uint32_t inY    = yDst & 7U;
                const uint32_t srcRow = y * 160U;
                for (uint32_t x = 0; x < 160; ++x) {
                    const uint32_t tileX  = x >> 3;
                    const uint32_t inX    = x & 7U;
                    const uint32_t morton = (inX & 1U) | ((inY & 1U) << 1) |
                                            ((inX & 2U) << 1) | ((inY & 2U) << 2) |
                                            ((inX & 4U) << 2) | ((inY & 4U) << 3);
                    const uint32_t dstIdx = ((tileY * 32U + tileX) << 6) + morton;
                    dst[dstIdx] = buferPreview160x120_[srcRow + x];
                }
            }
            subirCuadro = true;
        }
        const_cast<GestorQR*>(this)->hayCuadroPreview_ = false;
    }
    LightLock_Unlock(&cerrojo_);

    if (subirCuadro && texturaPreviewInicializada_) {
        GSPGPU_FlushDataCache(texturaPreview_.data, static_cast<u32>(256 * 128 * 2));
    }

    if (haySenal && texturaPreviewInicializada_) {
        C2D_Image imgCam{};
        imgCam.tex    = &texturaPreview_;
        imgCam.subtex = &subtexPreview_;
        const float escX = (ancho - 4.0f) / 160.0f;
        const float escY = (alto - 4.0f)  / 120.0f;
        C2D_DrawImageAt(imgCam, posicionX + 2.0f, posicionY + 2.0f, profundidadZ + 0.01f, nullptr, escX, escY);
    } else if (buferTexto != nullptr) {
        // Aviso limpio en emulador / sin senal
        C2D_Text t1{}, t2{};
        C2D_TextParse(&t1, buferTexto, "Camara no disponible");
        C2D_TextOptimize(&t1);
        C2D_TextParse(&t2, buferTexto, "en emulador / Sin senal");
        C2D_TextOptimize(&t2);
        C2D_DrawText(&t1, C2D_WithColor, posicionX + 14.0f, posicionY + alto * 0.36f,
                     profundidadZ + 0.05f, 0.42f, 0.42f, C2D_Color32(255, 224, 128, 255));
        C2D_DrawText(&t2, C2D_WithColor, posicionX + 12.0f, posicionY + alto * 0.54f,
                     profundidadZ + 0.05f, 0.39f, 0.39f, C2D_Color32(210, 214, 224, 255));
    }

    // Recuadro guia centrado (4 esquinas doradas) para apuntar al QR
    const float guiaTam = (alto * 0.68f < ancho * 0.68f) ? (alto * 0.68f) : (ancho * 0.68f);
    const float gx = posicionX + (ancho - guiaTam) * 0.5f;
    const float gy = posicionY + (alto  - guiaTam) * 0.5f;
    const float len = 14.0f;
    const uint32_t colGuia = C2D_Color32(116, 240, 146, 235);
    const float zg = profundidadZ + 0.03f;

    // Esquina superior izquierda
    C2D_DrawRectSolid(gx, gy, zg, len, 2.0f, colGuia);
    C2D_DrawRectSolid(gx, gy, zg, 2.0f, len, colGuia);
    // Esquina superior derecha
    C2D_DrawRectSolid(gx + guiaTam - len, gy, zg, len, 2.0f, colGuia);
    C2D_DrawRectSolid(gx + guiaTam - 2.0f, gy, zg, 2.0f, len, colGuia);
    // Esquina inferior izquierda
    C2D_DrawRectSolid(gx, gy + guiaTam - 2.0f, zg, len, 2.0f, colGuia);
    C2D_DrawRectSolid(gx, gy + guiaTam - len, zg, 2.0f, len, colGuia);
    // Esquina inferior derecha
    C2D_DrawRectSolid(gx + guiaTam - len, gy + guiaTam - 2.0f, zg, len, 2.0f, colGuia);
    C2D_DrawRectSolid(gx + guiaTam - 2.0f, gy + guiaTam - len, zg, 2.0f, len, colGuia);
}

} // namespace Ajedrez3DS
