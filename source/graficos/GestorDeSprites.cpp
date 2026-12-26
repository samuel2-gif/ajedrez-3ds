#include "graficos/GestorDeSprites.hpp"

#include "nucleo/Constantes.hpp"

#include <sys/stat.h>

namespace Ajedrez3DS {

namespace {

constexpr std::size_t INDICE_CASILLA_CLARA  = 0;
constexpr std::size_t INDICE_CASILLA_OSCURA = 1;

bool archivoExisteEnSistema(const std::string& ruta) {
    struct stat informacion{};
    return stat(ruta.c_str(), &informacion) == 0;
}

std::size_t calcularIndicePieza(TipoPieza tipo, ColorPieza color) {
    std::size_t desplazamientoTipo = 0;
    switch (tipo) {
        case TipoPieza::Peon:    desplazamientoTipo = 0; break;
        case TipoPieza::Torre:   desplazamientoTipo = 1; break;
        case TipoPieza::Caballo: desplazamientoTipo = 2; break;
        case TipoPieza::Alfil:   desplazamientoTipo = 3; break;
        case TipoPieza::Dama:    desplazamientoTipo = 4; break;
        case TipoPieza::Rey:     desplazamientoTipo = 5; break;
        default:                 desplazamientoTipo = 0; break;
    }
    const std::size_t desplazamientoColor = (color == ColorPieza::Negras) ? 6 : 0;
    return desplazamientoColor + desplazamientoTipo;
}

std::size_t calcularIndiceInsignia(ClasificacionJugada clasificacion) {
    if (clasificacion == ClasificacionJugada::Ninguna) {
        return 0;
    }
    if (clasificacion == ClasificacionJugada::Forzada) {
        // Reutiliza el check verde (indice 3 en insignias.t3x) para jugada forzada valida
        return 3;
    }
    const std::size_t indice = static_cast<std::size_t>(clasificacion) - 1;
    return (indice < 9) ? indice : 3;
}

void liberarHojaSiExiste(C2D_SpriteSheet& hoja) {
    if (hoja != nullptr) {
        C2D_SpriteSheetFree(hoja);
        hoja = nullptr;
    }
}

} // namespace

GestorDeSprites::~GestorDeSprites() {
    liberarRecursos();
}

C2D_SpriteSheet GestorDeSprites::cargarHojaConFallback(const std::string& nombreTema,
                                                       const char* nombreArchivoT3X,
                                                       const char* rutaRomfsFallback) const {
    if (!nombreTema.empty()) {
        std::string rutaSD = std::string(Constantes::RUTA_SD_PACKS) + "/" +
                             nombreTema + "/sprites/" + nombreArchivoT3X;
        if (archivoExisteEnSistema(rutaSD)) {
            C2D_SpriteSheet hojaPersonalizada = C2D_SpriteSheetLoad(rutaSD.c_str());
            if (hojaPersonalizada != nullptr) {
                return hojaPersonalizada;
            }
        }
    }

    return C2D_SpriteSheetLoad(rutaRomfsFallback);
}

bool GestorDeSprites::cargarRecursos(const std::string& nombreTema) {
    liberarRecursos();
    nombreTemaActivo_ = nombreTema.empty() ? Constantes::TEMA_POR_DEFECTO : nombreTema;

    hojaTablero_   = cargarHojaConFallback(nombreTemaActivo_, "tablero.t3x",   Constantes::RUTA_ROMFS_TABLERO);
    hojaPiezas_    = cargarHojaConFallback(nombreTemaActivo_, "piezas.t3x",    Constantes::RUTA_ROMFS_PIEZAS);
    hojaInsignias_ = cargarHojaConFallback(nombreTemaActivo_, "insignias.t3x", Constantes::RUTA_ROMFS_INSIGNIAS);
    hojaUiHud_     = cargarHojaConFallback(nombreTemaActivo_, "ui_hud.t3x",    Constantes::RUTA_ROMFS_UI_HUD);

    return estaCargado();
}

void GestorDeSprites::liberarRecursos() {
    liberarHojaSiExiste(hojaTablero_);
    liberarHojaSiExiste(hojaPiezas_);
    liberarHojaSiExiste(hojaInsignias_);
    liberarHojaSiExiste(hojaUiHud_);
    liberarHojaMenu();
    liberarHojaPersonajes();
    liberarHojaCosmeticos();
    liberarHojaMutadores();
}

bool GestorDeSprites::cargarHojaMenu() {
    if (hojaParticulas_ == nullptr) {
        hojaParticulas_ = cargarHojaConFallback(nombreTemaActivo_, "particulas.t3x", Constantes::RUTA_ROMFS_PARTICULAS);
    }
    if (hojaMenu_ != nullptr) return true;
    if (!rutaMenuPersonalizado_.empty() && archivoExisteEnSistema(rutaMenuPersonalizado_)) {
        hojaMenu_ = C2D_SpriteSheetLoad(rutaMenuPersonalizado_.c_str());
        if (hojaMenu_ != nullptr) return true;
    }
    hojaMenu_ = cargarHojaConFallback(nombreTemaActivo_, "menu.t3x", Constantes::RUTA_ROMFS_MENU);
    return hojaMenu_ != nullptr;
}

void GestorDeSprites::liberarHojaMenu() {
    liberarHojaSiExiste(hojaMenu_);
    liberarHojaSiExiste(hojaParticulas_);
}

bool GestorDeSprites::cargarHojaPersonajes() {
    if (hojaPersonajes_ != nullptr) return true;
    hojaPersonajes_ = cargarHojaConFallback(nombreTemaActivo_, "personajes.t3x", Constantes::RUTA_ROMFS_PERSONAJES);
    return hojaPersonajes_ != nullptr;
}

void GestorDeSprites::liberarHojaPersonajes() {
    liberarHojaSiExiste(hojaPersonajes_);
}

bool GestorDeSprites::cargarHojaCosmeticos() {
    if (hojaCosmeticos_ != nullptr) return true;
    if (!rutaCosmeticosPersonalizados_.empty() && archivoExisteEnSistema(rutaCosmeticosPersonalizados_)) {
        hojaCosmeticos_ = C2D_SpriteSheetLoad(rutaCosmeticosPersonalizados_.c_str());
        if (hojaCosmeticos_ != nullptr) return true;
    }
    hojaCosmeticos_ = cargarHojaConFallback(nombreTemaActivo_, "cosmeticos.t3x", Constantes::RUTA_ROMFS_COSMETICOS);
    return hojaCosmeticos_ != nullptr;
}

bool GestorDeSprites::establecerHojaPiezasPersonalizada(const std::string& rutaT3xOpcional) {
    if (rutaT3xOpcional.empty()) {
        rutaPiezasPersonalizadas_.clear();
        C2D_SpriteSheet nueva = cargarHojaConFallback(nombreTemaActivo_, "piezas.t3x", Constantes::RUTA_ROMFS_PIEZAS);
        if (nueva != nullptr) {
            liberarHojaSiExiste(hojaPiezas_);
            hojaPiezas_ = nueva;
            return true;
        }
        return false;
    }

    if (!archivoExisteEnSistema(rutaT3xOpcional)) {
        return false;
    }
    C2D_SpriteSheet nueva = C2D_SpriteSheetLoad(rutaT3xOpcional.c_str());
    if (nueva == nullptr) {
        return false; // Mantiene intacta la hoja anterior sin crashear
    }
    liberarHojaSiExiste(hojaPiezas_);
    hojaPiezas_               = nueva;
    rutaPiezasPersonalizadas_ = rutaT3xOpcional;
    return true;
}

bool GestorDeSprites::establecerHojaCosmeticosPersonalizada(const std::string& rutaT3xOpcional) {
    if (rutaT3xOpcional.empty()) {
        rutaCosmeticosPersonalizados_.clear();
        if (hojaCosmeticos_ != nullptr) {
            C2D_SpriteSheet nueva = cargarHojaConFallback(nombreTemaActivo_, "cosmeticos.t3x", Constantes::RUTA_ROMFS_COSMETICOS);
            if (nueva != nullptr) {
                liberarHojaSiExiste(hojaCosmeticos_);
                hojaCosmeticos_ = nueva;
            }
        }
        return true;
    }

    if (!archivoExisteEnSistema(rutaT3xOpcional)) {
        return false;
    }
    C2D_SpriteSheet nueva = C2D_SpriteSheetLoad(rutaT3xOpcional.c_str());
    if (nueva == nullptr) {
        return false;
    }
    rutaCosmeticosPersonalizados_ = rutaT3xOpcional;
    if (hojaCosmeticos_ != nullptr) {
        liberarHojaSiExiste(hojaCosmeticos_);
        hojaCosmeticos_ = nueva;
    } else {
        C2D_SpriteSheetFree(nueva);
    }
    return true;
}

bool GestorDeSprites::establecerHojaMenuPersonalizada(const std::string& rutaT3xOpcional) {
    if (rutaT3xOpcional.empty()) {
        rutaMenuPersonalizado_.clear();
        if (hojaMenu_ != nullptr) {
            C2D_SpriteSheet nueva = cargarHojaConFallback(nombreTemaActivo_, "menu.t3x", Constantes::RUTA_ROMFS_MENU);
            if (nueva != nullptr) {
                liberarHojaSiExiste(hojaMenu_);
                hojaMenu_ = nueva;
            }
        }
        return true;
    }

    if (!archivoExisteEnSistema(rutaT3xOpcional)) {
        return false;
    }
    C2D_SpriteSheet nueva = C2D_SpriteSheetLoad(rutaT3xOpcional.c_str());
    if (nueva == nullptr) {
        return false;
    }
    rutaMenuPersonalizado_ = rutaT3xOpcional;
    if (hojaMenu_ != nullptr) {
        liberarHojaSiExiste(hojaMenu_);
        hojaMenu_ = nueva;
    } else {
        C2D_SpriteSheetFree(nueva);
    }
    return true;
}

void GestorDeSprites::liberarHojaCosmeticos() {
    liberarHojaSiExiste(hojaCosmeticos_);
}

bool GestorDeSprites::cargarHojaMutadores() {
    if (hojaMutadores_ != nullptr) return true;
    hojaMutadores_ = cargarHojaConFallback(nombreTemaActivo_, "mutadores.t3x", Constantes::RUTA_ROMFS_MUTADORES);
    return hojaMutadores_ != nullptr;
}

void GestorDeSprites::liberarHojaMutadores() {
    liberarHojaSiExiste(hojaMutadores_);
}

C2D_Image GestorDeSprites::obtenerImagenCasilla(bool esCasillaClara) const {
    if (hojaTablero_ == nullptr) return C2D_Image{};
    const std::size_t indice = esCasillaClara ? INDICE_CASILLA_CLARA : INDICE_CASILLA_OSCURA;
    return C2D_SpriteSheetGetImage(hojaTablero_, indice);
}

C2D_Image GestorDeSprites::obtenerImagenPieza(TipoPieza tipo, ColorPieza color) const {
    if (hojaPiezas_ == nullptr) return C2D_Image{};
    const std::size_t indice = calcularIndicePieza(tipo, color);
    return C2D_SpriteSheetGetImage(hojaPiezas_, indice);
}

C2D_Image GestorDeSprites::obtenerImagenInsignia(ClasificacionJugada clasificacion) const {
    if (hojaInsignias_ == nullptr) return C2D_Image{};
    const std::size_t indice = calcularIndiceInsignia(clasificacion);
    return C2D_SpriteSheetGetImage(hojaInsignias_, indice);
}

C2D_Image GestorDeSprites::obtenerImagenUiHud(IndiceSpriteUiHud indice) const {
    if (hojaUiHud_ == nullptr) return C2D_Image{};
    return C2D_SpriteSheetGetImage(hojaUiHud_, static_cast<std::size_t>(indice));
}

C2D_Image GestorDeSprites::obtenerImagenMenu(IndiceSpriteMenu indice) const {
    if (hojaMenu_ == nullptr) return C2D_Image{};
    return C2D_SpriteSheetGetImage(hojaMenu_, static_cast<std::size_t>(indice));
}

C2D_Image GestorDeSprites::obtenerImagenPersonaje(IndiceSpritePersonaje indice) const {
    if (hojaPersonajes_ == nullptr) return C2D_Image{};
    return C2D_SpriteSheetGetImage(hojaPersonajes_, static_cast<std::size_t>(indice));
}

C2D_Image GestorDeSprites::obtenerImagenCosmetico(IndiceSpriteCosmetico indice) const {
    if (hojaCosmeticos_ == nullptr) return C2D_Image{};
    return C2D_SpriteSheetGetImage(hojaCosmeticos_, static_cast<std::size_t>(indice));
}

C2D_Image GestorDeSprites::obtenerImagenMutador(IndiceSpriteMutador indice) const {
    if (hojaMutadores_ == nullptr) return C2D_Image{};
    return C2D_SpriteSheetGetImage(hojaMutadores_, static_cast<std::size_t>(indice));
}

C2D_Image GestorDeSprites::obtenerImagenParticula(IndiceSpriteParticula indice) const {
    if (hojaParticulas_ == nullptr) return C2D_Image{};
    return C2D_SpriteSheetGetImage(hojaParticulas_, static_cast<std::size_t>(indice));
}

bool GestorDeSprites::estaCargado() const {
    return hojaTablero_ != nullptr &&
           hojaPiezas_ != nullptr &&
           hojaInsignias_ != nullptr &&
           hojaUiHud_ != nullptr;
}

} // namespace Ajedrez3DS
