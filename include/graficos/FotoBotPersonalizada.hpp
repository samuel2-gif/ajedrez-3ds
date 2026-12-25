#pragma once

#include <3ds.h>
#include <citro2d.h>
#include <citro3d.h>
#include <string>
#include <vector>

namespace Ajedrez3DS {

/**
 * @brief Carga, convierte a textura C3D_Tex (64x64 GPU_RGBA8) y libera de forma segura
 *        fotos personalizadas de bots almacenadas como BMP 24/32-bit en:
 *        sdmc:/3ds/chess_3ds/bots/fotos/<archivo>.bmp
 *
 * Tambien permite capturar un recorte cuadrado central desde la camara trasera de la 3DS
 * (cam:u) y guardarlo directamente como BMP 64x64 (con degradacion segura en emulador).
 */
class FotoBotPersonalizada {
public:
    FotoBotPersonalizada() = default;
    ~FotoBotPersonalizada();

    FotoBotPersonalizada(const FotoBotPersonalizada&) = delete;
    FotoBotPersonalizada& operator=(const FotoBotPersonalizada&) = delete;

    /**
     * @brief Carga un archivo BMP desde sdmc:/3ds/chess_3ds/bots/fotos/<nombreArchivo>
     *        en una textura C3D_Tex 64x64 lista para dibujarse con C2D_DrawImageAt().
     */
    bool cargarDesdeNombreSD(const std::string& nombreArchivoBmp);

    /**
     * @brief Libera la textura GPU C3D_Tex actual.
     */
    void liberar();

    bool      estaCargada() const { return cargada_; }
    C2D_Image obtenerImagen() const { return imagen_; }
    const std::string& obtenerArchivoCargado() const { return archivoActual_; }

    /**
     * @brief Lista los archivos .bmp disponibles en sdmc:/3ds/chess_3ds/bots/fotos/.
     *        El indice 0 siempre es "" (sin foto -> usa modelo generico de personajes.t3x).
     */
    static std::vector<std::string> listarFotosEnSD();

    /**
     * @brief Captura un cuadro de la camara trasera (cam:u), recorta el cuadrado central,
     *        lo escala a 64x64 y lo guarda en sdmc:/3ds/chess_3ds/bots/fotos/<idBot>.bmp.
     */
    static bool capturarFotoDesdeCamara(const std::string& idBot,
                                        std::string& nombreArchivoSalida,
                                        std::string& mensajeSalida);

private:
    C3D_Tex            textura_{};
    Tex3DS_SubTexture  subtextura_{};
    C2D_Image          imagen_{};
    bool               cargada_ = false;
    std::string        archivoActual_;
};

} // namespace Ajedrez3DS
