#include "graficos/FotoBotPersonalizada.hpp"

#include "nucleo/Constantes.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <sys/stat.h>

namespace Ajedrez3DS {

namespace {

constexpr const char* CARPETA_FOTOS_BOTS = "sdmc:/3ds/chess_3ds/bots/fotos";
constexpr int         TAMANO_FOTO_PX     = 64;

void asegurarCarpetaFotos() {
    mkdir("sdmc:/3ds", 0777);
    mkdir(Constantes::RUTA_SD_RAIZ, 0777);
    mkdir("sdmc:/3ds/chess_3ds/bots", 0777);
    mkdir(CARPETA_FOTOS_BOTS, 0777);
}

uint16_t leerU16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0] | (static_cast<uint16_t>(p[1]) << 8));
}

uint32_t leerU32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

int32_t leerS32(const uint8_t* p) {
    return static_cast<int32_t>(leerU32(p));
}

// Orden Morton (Z-order) dentro de bloques 8x8 exigido por la GPU PICA200 de Nintendo 3DS
uint32_t indiceMorton8x8(uint32_t x, uint32_t y) {
    return (x & 1U) | ((y & 1U) << 1U) |
           ((x & 2U) << 1U) | ((y & 2U) << 2U) |
           ((x & 4U) << 2U) | ((y & 4U) << 3U);
}

bool terminaConBmp(const std::string& nombre) {
    if (nombre.size() < 4) return false;
    const std::string ext = nombre.substr(nombre.size() - 4);
    return ext == ".bmp" || ext == ".BMP";
}

} // namespace

FotoBotPersonalizada::~FotoBotPersonalizada() {
    liberar();
}

void FotoBotPersonalizada::liberar() {
    if (cargada_) {
        C3D_TexDelete(&textura_);
        cargada_ = false;
    }
    imagen_ = C2D_Image{};
    archivoActual_.clear();
}

bool FotoBotPersonalizada::cargarDesdeNombreSD(const std::string& nombreArchivoBmp) {
    if (nombreArchivoBmp.empty()) {
        liberar();
        return false;
    }
    if (cargada_ && archivoActual_ == nombreArchivoBmp) {
        return true;
    }

    liberar();

    // Evitar path traversal
    if (nombreArchivoBmp.find('/') != std::string::npos ||
        nombreArchivoBmp.find('\\') != std::string::npos ||
        nombreArchivoBmp.find("..") != std::string::npos) {
        return false;
    }

    const std::string ruta = std::string(CARPETA_FOTOS_BOTS) + "/" + nombreArchivoBmp;
    FILE* f = std::fopen(ruta.c_str(), "rb");
    if (f == nullptr) {
        return false;
    }

    uint8_t cabecera[54];
    if (std::fread(cabecera, 1, 54, f) != 54 || cabecera[0] != 'B' || cabecera[1] != 'M') {
        std::fclose(f);
        return false;
    }

    const uint32_t offsetDatos = leerU32(cabecera + 10);
    const int32_t  ancho       = leerS32(cabecera + 18);
    const int32_t  altoBruto   = leerS32(cabecera + 22);
    const uint16_t bpp         = leerU16(cabecera + 28);
    const uint32_t compresion  = leerU32(cabecera + 30);

    const bool topDown = (altoBruto < 0);
    const int  alto    = topDown ? -altoBruto : altoBruto;

    // Aceptar unicamente BMP sin comprimir 24-bit o 32-bit de tamano razonable (<= 512x512)
    if (compresion != 0 || (bpp != 24 && bpp != 32) ||
        ancho <= 0 || alto <= 0 || ancho > 512 || alto > 512) {
        std::fclose(f);
        return false;
    }

    const int bytesPorPixel = bpp / 8;
    const int stride        = ((ancho * bytesPorPixel) + 3) & ~3;
    const std::size_t totalBytes = static_cast<std::size_t>(stride) * static_cast<std::size_t>(alto);
    std::vector<uint8_t> datosBmp(totalBytes);

    std::fseek(f, static_cast<long>(offsetDatos), SEEK_SET);
    const std::size_t leidos = std::fread(datosBmp.data(), 1, totalBytes, f);
    std::fclose(f);
    if (leidos < totalBytes) {
        return false;
    }

    if (!C3D_TexInit(&textura_, TAMANO_FOTO_PX, TAMANO_FOTO_PX, GPU_RGBA8)) {
        return false;
    }
    C3D_TexSetFilter(&textura_, GPU_NEAREST, GPU_NEAREST);
    C3D_TexSetWrap(&textura_, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);

    // Recorte cuadrado central + reescalado nearest-neighbor a 64x64 + swizzle PICA200
    const int ladoCuadrado = (ancho < alto) ? ancho : alto;
    const int origenX      = (ancho - ladoCuadrado) / 2;
    const int origenY      = (alto - ladoCuadrado) / 2;

    uint32_t* destinoTex = static_cast<uint32_t*>(textura_.data);
    for (int y = 0; y < TAMANO_FOTO_PX; ++y) {
        const int srcY = origenY + (y * ladoCuadrado) / TAMANO_FOTO_PX;
        const int filaBmp = topDown ? srcY : (alto - 1 - srcY);
        const uint8_t* ptrFila = datosBmp.data() + static_cast<std::size_t>(filaBmp) * static_cast<std::size_t>(stride);

        const uint32_t ty = static_cast<uint32_t>(TAMANO_FOTO_PX - 1 - y);
        for (int x = 0; x < TAMANO_FOTO_PX; ++x) {
            const int srcX = origenX + (x * ladoCuadrado) / TAMANO_FOTO_PX;
            const uint8_t* px = ptrFila + static_cast<std::size_t>(srcX) * static_cast<std::size_t>(bytesPorPixel);

            const uint8_t b = px[0];
            const uint8_t g = px[1];
            const uint8_t r = px[2];
            const uint8_t a = (bytesPorPixel == 4) ? px[3] : 255;

            const uint32_t tx = static_cast<uint32_t>(x);
            const uint32_t tileIdx = (((ty >> 3U) * (TAMANO_FOTO_PX >> 3U)) + (tx >> 3U)) << 6U;
            const uint32_t dstIdx  = tileIdx + indiceMorton8x8(tx & 7U, ty & 7U);

            // GPU_RGBA8 en little-endian 3DS: bytes en memoria [A, B, G, R]
            destinoTex[dstIdx] = (static_cast<uint32_t>(r) << 24U) |
                                 (static_cast<uint32_t>(g) << 16U) |
                                 (static_cast<uint32_t>(b) << 8U) |
                                 static_cast<uint32_t>(a);
        }
    }

    C3D_TexFlush(&textura_);

    subtextura_.width  = TAMANO_FOTO_PX;
    subtextura_.height = TAMANO_FOTO_PX;
    subtextura_.left   = 0.0f;
    subtextura_.top    = 1.0f;
    subtextura_.right  = 1.0f;
    subtextura_.bottom = 0.0f;

    imagen_.tex    = &textura_;
    imagen_.subtex = &subtextura_;
    cargada_       = true;
    archivoActual_ = nombreArchivoBmp;
    return true;
}

std::vector<std::string> FotoBotPersonalizada::listarFotosEnSD() {
    std::vector<std::string> lista;
    lista.push_back(""); // Indice 0: sin foto personalizada (usa personajes.t3x)

    asegurarCarpetaFotos();
    DIR* dir = opendir(CARPETA_FOTOS_BOTS);
    if (dir == nullptr) return lista;

    struct dirent* ent = nullptr;
    while ((ent = readdir(dir)) != nullptr) {
        const std::string fname(ent->d_name);
        if (terminaConBmp(fname)) {
            lista.push_back(fname);
        }
    }
    closedir(dir);
    return lista;
}

bool FotoBotPersonalizada::capturarFotoDesdeCamara(const std::string& idBot,
                                                   std::string& nombreArchivoSalida,
                                                   std::string& mensajeSalida) {
    if (R_FAILED(camInit())) {
        mensajeSalida = "Camara no disponible en emulador/consola.";
        return false;
    }

    constexpr int W = 320;
    constexpr int H = 240;

    Result res = CAMU_SetSize(SELECT_OUT1, SIZE_QVGA, CONTEXT_A);
    if (R_SUCCEEDED(res)) res = CAMU_SetOutputFormat(SELECT_OUT1, OUTPUT_RGB_565, CONTEXT_A);
    if (R_SUCCEEDED(res)) res = CAMU_SetFrameRate(SELECT_OUT1, FRAME_RATE_15);
    if (R_SUCCEEDED(res)) res = CAMU_SetAutoExposure(SELECT_OUT1, true);
    if (R_SUCCEEDED(res)) res = CAMU_SetAutoWhiteBalance(SELECT_OUT1, true);
    if (R_SUCCEEDED(res)) res = CAMU_Activate(SELECT_OUT1);

    u32 tamanoTransf = 0;
    if (R_SUCCEEDED(res)) res = CAMU_GetMaxBytes(&tamanoTransf, W, H);
    if (R_SUCCEEDED(res)) res = CAMU_SetTransferBytes(PORT_CAM1, tamanoTransf, W, H);

    if (R_FAILED(res)) {
        CAMU_Activate(SELECT_NONE);
        camExit();
        mensajeSalida = "No se pudo configurar la camara trasera.";
        return false;
    }

    std::vector<uint16_t> buferRgb565(static_cast<std::size_t>(W * H), 0);
    CAMU_ClearBuffer(PORT_CAM1);
    CAMU_StartCapture(PORT_CAM1);

    Handle evento = 0;
    bool capturado = false;
    if (R_SUCCEEDED(CAMU_SetReceiving(&evento, buferRgb565.data(), PORT_CAM1, W * H * 2, static_cast<s16>(tamanoTransf)))) {
        if (R_SUCCEEDED(svcWaitSynchronization(evento, 1500000000LL))) {
            capturado = true;
        }
        svcCloseHandle(evento);
    }

    CAMU_StopCapture(PORT_CAM1);
    CAMU_Activate(SELECT_NONE);
    camExit();

    if (!capturado) {
        mensajeSalida = "Tiempo agotado al capturar foto de camara.";
        return false;
    }

    // Guardar recorte cuadrado central (192x192 -> 64x64) como BMP 24-bit estandar
    asegurarCarpetaFotos();
    const std::string idLimpio = idBot.empty() ? "bot_foto" : idBot;
    nombreArchivoSalida = idLimpio + ".bmp";
    const std::string ruta = std::string(CARPETA_FOTOS_BOTS) + "/" + nombreArchivoSalida;

    FILE* f = std::fopen(ruta.c_str(), "wb");
    if (f == nullptr) {
        mensajeSalida = "No se pudo guardar foto BMP en SD.";
        return false;
    }

    constexpr uint32_t tamanoDatos = TAMANO_FOTO_PX * TAMANO_FOTO_PX * 3;
    constexpr uint32_t tamanoTotal = 54 + tamanoDatos;

    uint8_t hdr[54] = {0};
    hdr[0] = 'B'; hdr[1] = 'M';
    hdr[2] = tamanoTotal & 0xFF; hdr[3] = (tamanoTotal >> 8) & 0xFF; hdr[4] = (tamanoTotal >> 16) & 0xFF; hdr[5] = (tamanoTotal >> 24) & 0xFF;
    hdr[10] = 54;
    hdr[14] = 40;
    hdr[18] = TAMANO_FOTO_PX;
    hdr[22] = TAMANO_FOTO_PX;
    hdr[26] = 1;
    hdr[28] = 24;
    hdr[34] = tamanoDatos & 0xFF; hdr[35] = (tamanoDatos >> 8) & 0xFF; hdr[36] = (tamanoDatos >> 16) & 0xFF; hdr[37] = (tamanoDatos >> 24) & 0xFF;
    std::fwrite(hdr, 1, 54, f);

    constexpr int LADO = 192;
    constexpr int OX   = (W - LADO) / 2;
    constexpr int OY   = (H - LADO) / 2;

    uint8_t fila[TAMANO_FOTO_PX * 3];
    for (int y = TAMANO_FOTO_PX - 1; y >= 0; --y) {
        const int sy = OY + (y * LADO) / TAMANO_FOTO_PX;
        for (int x = 0; x < TAMANO_FOTO_PX; ++x) {
            const int sx = OX + (x * LADO) / TAMANO_FOTO_PX;
            const uint16_t p = buferRgb565[static_cast<std::size_t>(sy * W + sx)];
            const uint8_t r = static_cast<uint8_t>(((p >> 11) & 0x1F) << 3);
            const uint8_t g = static_cast<uint8_t>(((p >> 5)  & 0x3F) << 2);
            const uint8_t b = static_cast<uint8_t>((p & 0x1F) << 3);
            fila[x * 3 + 0] = b;
            fila[x * 3 + 1] = g;
            fila[x * 3 + 2] = r;
        }
        std::fwrite(fila, 1, sizeof(fila), f);
    }

    std::fclose(f);
    mensajeSalida = "Foto capturada y guardada: " + nombreArchivoSalida;
    return true;
}

} // namespace Ajedrez3DS
