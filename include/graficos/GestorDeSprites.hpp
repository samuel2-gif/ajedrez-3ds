#pragma once

#include "nucleo/TiposAjedrez.hpp"

#include <citro2d.h>
#include <cstddef>
#include <string>

namespace Ajedrez3DS {

/**
 * @brief Indices exactos del atlas gfx/ui_hud.t3s (en el mismo orden).
 */
enum class IndiceSpriteUiHud : std::size_t {
    OverlaySombraPieza = 0,
    OverlayMovimientoLegal,
    OverlaySeleccionDorada,
    OverlayCapturaEsquinas,
    OverlayMarcoDorado,
    OverlayJaqueRojo,
    OverlayBordePunteado,

    PanelSuperiorIzquierdo,
    PanelSuperiorCentro,
    PanelSuperiorDerecho,
    PanelMedioIzquierdo,
    PanelMedioCentro,
    PanelMedioDerecho,
    PanelInferiorIzquierdo,
    PanelInferiorCentro,
    PanelInferiorDerecho,

    MarcoCoronacion,
    BotonCoronacionDama,
    BotonCoronacionTorre,
    BotonCoronacionAlfil,
    BotonCoronacionCaballo,

    OrnamentoEsquinaSuperiorIzquierda,
    OrnamentoEsquinaSuperiorDerecha,
    OrnamentoEsquinaInferiorIzquierda,
    OrnamentoEsquinaInferiorDerecha,
    DivisorHorizontal,
    DivisorVertical,

    IconoReloj,
    IconoVolumen,
    IconoCandadoFairPlay,
    IconoDeshacer,
    IconoTablas,
    IconoRendirse,
    IconoPausa,
    IconoInicioPartida,
    IconoJugadaAnterior,
    IconoJugadaSiguiente,
    IconoFinPartida,

    BotonA,
    BotonB,
    BotonX,
    BotonY,
    BotonL,
    BotonR,
    BotonStart,
    BotonSelect,
    BotonDpad,
    BotonStylus,
    BotonCirclePad,

    UiBotonVerde,
    UiBotonOscuro,
    UiBotonActivo,
    UiBotonBloqueado,
    UiPestanaActiva,
    UiPestanaInactiva,
    UiBarraRiel,
    UiBarraRelleno,
    UiCtrlMenos,
    UiCtrlMas,
    UiCtrlIzq,
    UiCtrlDer,
    UiPanelSuperior,
    UiCabeceraTitulo,
    UiTarjetaInfo,
    UiDivisorDorado
};

/**
 * @brief Indices exactos del atlas bajo demanda gfx/menu.t3s.
 */
enum class IndiceSpriteMenu : std::size_t {
    CabeceraLogo = 0,
    FondoMaderaTile,
    ModoPassAndPlay,
    ModoBot,
    ModoEntrenador,
    ModoPuzzles,
    ModoArcade,
    ModoOnline,
    ModoLogros,
    ModoAjustes
};

/**
 * @brief Indices exactos del atlas bajo demanda gfx/personajes.t3s.
 */
enum class IndiceSpritePersonaje : std::size_t {
    EntrenadorNeutral = 0,
    EntrenadorCelebrando,
    RivalElo1,
    RivalElo2,
    RivalElo3,
    RivalElo4,
    RivalElo5,
    RivalFantasma,
    RivalNocturno,
    RivalBloqueado
};

/**
 * @brief Indices exactos del atlas bajo demanda gfx/cosmeticos.t3s.
 */
enum class IndiceSpriteCosmetico : std::size_t {
    GorraRoja = 0,
    Corona,
    Gafas,
    GorroVerde,
    Lazo,
    Casco,
    Estrella,
    InsigniaAlada
};

/**
 * @brief Indices exactos del atlas bajo demanda gfx/mutadores.t3s.
 */
enum class IndiceSpriteMutador : std::size_t {
    Teletransporte = 0,
    Escudo,
    ReyDeLaColina,
    Bomba,
    Explosion1,
    Explosion2,
    Explosion3,
    Horda,
    ColinaCasilla,
    ColinaPlataforma2x2,
    ColinaCorona,
    ColinaIndicador
};

/**
 * @brief Indices exactos del atlas ligero gfx/particulas.t3s (chispas, polvo dorado y anillos).
 */
enum class IndiceSpriteParticula : std::size_t {
    Chispa0 = 0,
    Chispa1,
    Chispa2,
    Chispa3,
    Chispa4,
    Chispa5,
    Polvo0,
    Polvo1,
    Polvo2,
    Polvo3,
    Anillo0,
    Anillo1,
    Anillo2,
    Anillo3
};

/**
 * @brief Administra las hojas de sprites (.t3x) compiladas por tex3ds para citro2d.
 *
 * Politica de carga con fallback automatico:
 * 1. Intenta cargar primero el pack externo del usuario en la tarjeta SD:
 *    sdmc:/3ds/chess_3ds/packs/<tema>/sprites/<archivo>.t3x
 * 2. Si no existe o falla la carga, recurre automaticamente al recurso base
 *    empaquetado en romfs:/gfx/<archivo>.t3x.
 *
 * Gestion de VRAM para Old 3DS:
 * - En partida se mantienen cargadas solo las hojas esenciales: tablero, piezas,
 *   insignias y ui_hud.
 * - Las hojas de menu, personajes, cosmeticos y mutadores se cargan y liberan
 *   bajo demanda segun la escena activa para no saturar la VRAM en Old 3DS.
 */
class GestorDeSprites {
public:
    GestorDeSprites() = default;
    ~GestorDeSprites();

    GestorDeSprites(const GestorDeSprites&) = delete;
    GestorDeSprites& operator=(const GestorDeSprites&) = delete;

    /**
     * @brief Carga las hojas base de partida (tablero, piezas, insignias y ui_hud).
     */
    bool cargarRecursos(const std::string& nombreTema);

    /**
     * @brief Libera de VRAM/memoria todas las hojas (base y bajo demanda).
     */
    void liberarRecursos();

    // Carga y descarga bajo demanda por escena (proteccion de VRAM en Old 3DS)
    bool cargarHojaMenu();
    void liberarHojaMenu();

    bool cargarHojaPersonajes();
    void liberarHojaPersonajes();

    bool cargarHojaCosmeticos();
    void liberarHojaCosmeticos();

    /**
     * @brief Reemplaza de forma segura la hoja de piezas o accesorios por un .t3x en SD
     *        (vacio = restaurar romfs por defecto). Si el archivo falla, conserva la hoja previa.
     */
    bool establecerHojaPiezasPersonalizada(const std::string& rutaT3xOpcional);
    bool establecerHojaCosmeticosPersonalizada(const std::string& rutaT3xOpcional);
    bool establecerHojaMenuPersonalizada(const std::string& rutaT3xOpcional);

    bool cargarHojaMutadores();
    void liberarHojaMutadores();

    // Consultas de imagenes de hojas base
    C2D_Image obtenerImagenCasilla(bool esCasillaClara) const;
    C2D_Image obtenerImagenPieza(TipoPieza tipo, ColorPieza color) const;
    C2D_Image obtenerImagenInsignia(ClasificacionJugada clasificacion) const;
    C2D_Image obtenerImagenUiHud(IndiceSpriteUiHud indice) const;

    // Consultas de imagenes bajo demanda (verificar estaCargada*() antes de dibujar)
    C2D_Image obtenerImagenMenu(IndiceSpriteMenu indice) const;
    C2D_Image obtenerImagenPersonaje(IndiceSpritePersonaje indice) const;
    C2D_Image obtenerImagenCosmetico(IndiceSpriteCosmetico indice) const;
    C2D_Image obtenerImagenMutador(IndiceSpriteMutador indice) const;
    C2D_Image obtenerImagenParticula(IndiceSpriteParticula indice) const;

    bool estaCargado() const;
    bool tieneHojaUiHud() const { return hojaUiHud_ != nullptr; }
    bool tieneHojaMenu() const { return hojaMenu_ != nullptr; }
    bool tieneHojaPersonajes() const { return hojaPersonajes_ != nullptr; }
    bool tieneHojaCosmeticos() const { return hojaCosmeticos_ != nullptr; }
    bool tieneHojaMutadores() const { return hojaMutadores_ != nullptr; }
    bool tieneHojaParticulas() const { return hojaParticulas_ != nullptr; }

private:
    C2D_SpriteSheet cargarHojaConFallback(const std::string& nombreTema,
                                          const char* nombreArchivoT3X,
                                          const char* rutaRomfsFallback) const;

    std::string     nombreTemaActivo_ = "predeterminado";
    std::string     rutaPiezasPersonalizadas_;
    std::string     rutaCosmeticosPersonalizados_;
    std::string     rutaMenuPersonalizado_;

    // Hojas esenciales de la escena de partida
    C2D_SpriteSheet hojaTablero_    = nullptr;
    C2D_SpriteSheet hojaPiezas_     = nullptr;
    C2D_SpriteSheet hojaInsignias_  = nullptr;
    C2D_SpriteSheet hojaUiHud_      = nullptr;

    // Hojas bajo demanda por escena
    C2D_SpriteSheet hojaMenu_       = nullptr;
    C2D_SpriteSheet hojaPersonajes_ = nullptr;
    C2D_SpriteSheet hojaCosmeticos_ = nullptr;
    C2D_SpriteSheet hojaMutadores_  = nullptr;
    C2D_SpriteSheet hojaParticulas_ = nullptr;
};

} // namespace Ajedrez3DS
