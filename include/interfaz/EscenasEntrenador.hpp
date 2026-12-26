#pragma once

#include "ajedrez/Tablero.hpp"
#include "analisis/AnalizadorPartida.hpp"
#include "conectividad/GestorPacksSD.hpp"
#include "entrada/GestorDeEntrada.hpp"
#include "graficos/FotoBotPersonalizada.hpp"
#include "graficos/GestorDeSprites.hpp"
#include "graficos/RenderizadorTablero.hpp"
#include "modos/GestorDeProgreso.hpp"
#include "nucleo/PersistenciaPartida.hpp"
#include "oponentes/OponenteMotorPropio.hpp"

#include <citro2d.h>
#include <string>
#include <vector>

namespace Ajedrez3DS {

/**
 * @brief Submodo activo dentro del Entrenador / Puzzles.
 */
enum class ModoEntrenamiento : uint8_t {
    MenuEntrenador = 0,
    SelectorModulos,   // Selector de los 8 Bloques de la Academia
    SelectorTandas,    // Selector de tandas dentro del bloque elegido
    LeccionesGuiadas,
    RachaTacticaPuzzles,
    DiarioDeErrores,
    SelectorHistoricas
};

/**
 * @brief Modo de visibilidad de piezas en Ajedrez a Ciegas.
 */
enum class ModoAjedrezACiegas : uint8_t {
    Normal = 0,
    DesvanecerTresSegundos,
    CiegasTotal
};

struct RetoTactico {
    int         idLeccion = 0; // 1..135 en Academia, 0 en puzzles/errores/QR
    int         modulo    = 0; // 0..7 (Bloques de la Academia)
    std::string titulo;
    std::string objetivoCorto;
    std::string notacionFen;
    std::string solucionUCI;     // 1 a 5 medias jugadas alternadas ("e2e4 e7e5 g1f3 ...")
    std::string pistaConceptual;
    std::string explicacionPaso; // Explicaciones por paso separadas por '|'
    std::string explicacionExito;
};

enum class AccionSelectorBot : uint8_t {
    Ninguna = 0,
    IniciarContraBot,
    VolverAlMenu
};

enum class AccionEscenaEntrenador : uint8_t {
    Ninguna = 0,
    VolverAlMenu,
    AbrirAnalisisHistorica,
    SonidoAcierto,
    SonidoError,
    SonidoClic
};

enum class AccionEscenaAnalisis : uint8_t {
    Ninguna = 0,
    Volver,
    SonidoClic
};

/**
 * @brief Gestiona las pantallas del Paso 3:
 *        - Selector de rivales Vs. Bot (Escalera ELO + Tu Fantasma + Horario/Calendario).
 *        - Visor de Analisis Post-Partida (barra de evaluacion, flecha, insignias, |< < > >|).
 *        - Entrenador (lecciones, Diario de Errores, Partidas Historicas, Ajedrez a Ciegas y Espejo 3D).
 *        - Racha Tactica (Puzzles contrarreloj desde romfs:/datos/puzzles.json).
 */
class EscenasEntrenador {
public:
    // --- SELECTOR VS. BOT (Escalera ELO) ---
    void prepararSelectorBot();
    AccionSelectorBot actualizarSelectorBot(const EstadoEntrada& entrada,
                                            PerfilRivalBot& perfilElegidoSalida,
                                            int& indiceRivalSalida,
                                            bool& reprodujoClic);
    PreferenciaColorJugador obtenerPreferenciaColorBot() const { return preferenciaColorBot_; }
    void dibujarSelectorBotSuperior(C2D_TextBuf buferTexto, const GestorDeSprites& gestorSprites);
    void dibujarSelectorBotInferior(C2D_TextBuf buferTexto, const GestorDeSprites& gestorSprites);

    // --- VISOR DE ANALISIS POST-PARTIDA ---
    AccionEscenaAnalisis actualizarAnalisis(const EstadoEntrada& entrada, AnalizadorPartida& analizador);
    void dibujarAnalisisSuperior(C2D_TextBuf buferTexto,
                                 const GestorDeSprites& gestorSprites,
                                 const AnalizadorPartida& analizador);
    void dibujarAnalisisInferior(C2D_TextBuf buferTexto,
                                 const GestorDeSprites& gestorSprites,
                                 const AnalizadorPartida& analizador,
                                 const ConfiguracionPartida& configuracion);

    // --- ENTRENADOR Y RACHA TACTICA (PUZZLES) ---
    void prepararMenuEntrenador();
    void prepararRachaTactica();
    void cargarRetoExterno(const std::string& titulo,
                           const std::string& notacionFen,
                           const std::string& solucionUCI);
    AccionEscenaEntrenador actualizarEntrenador(const EstadoEntrada& entrada,
                                                PartidaHistorica& historicaElegidaSalida,
                                                GestorDeProgreso& progreso);
    void dibujarEntrenadorSuperior(C2D_TextBuf buferTexto,
                                   const GestorDeSprites& gestorSprites,
                                   float desplazamientoEstereoPx,
                                   const GestorDeProgreso& progreso);
    void dibujarEntrenadorInferior(C2D_TextBuf buferTexto,
                                   const GestorDeSprites& gestorSprites,
                                   const GestorDeProgreso& progreso);

    bool estaEnTableroEntrenamiento() const {
        return modoEntrenamiento_ == ModoEntrenamiento::LeccionesGuiadas ||
               modoEntrenamiento_ == ModoEntrenamiento::RachaTacticaPuzzles ||
               modoEntrenamiento_ == ModoEntrenamiento::DiarioDeErrores;
    }

private:
    static std::vector<RetoTactico> cargarRetosDesdeJson(const char* rutaArchivo);
    void cargarTandaAcademia(int indiceBloque, int indiceTandaEnBloque, const GestorDeProgreso& progreso);
    void cargarRetoActual();
    void avanzarSiguienteReto();
    void recalcularMapaAmenazas();
    void actualizarIndicadorJaque();
    std::string obtenerJugadaSecuencia(const std::string& secuencia, int paso) const;
    std::string obtenerExplicacionPaso(const std::string& pasosPipe, int paso) const;
    int contarPasosSecuencia(const std::string& secuencia) const;
    void iniciarAnimacionEntrenamiento(const Movimiento& mov, bool esRespuestaRival, bool esVerSolucion);
    void dibujarTextoSimple(C2D_TextBuf buferTexto,
                            float x,
                            float y,
                            float escala,
                            uint32_t color,
                            const char* texto,
                            float profundidadZ = 0.90f);

    // Selector de Bots (pestana 0: Escalera ELO, pestana 1: Mis Bots QR en SD)
    std::vector<BotPersonalizadoSD> botsPersonalizadosSD_;
    std::vector<PerfilRivalBot>     catalogoRivalesBase_;
    std::vector<PerfilRivalBot>     catalogoMisBots_;
    FotoBotPersonalizada            fotoBotPreview_;
    int                             pestanaSelectorBot_      = 0;
    int                             indiceRivalSeleccionado_ = 0;
    PreferenciaColorJugador         preferenciaColorBot_     = PreferenciaColorJugador::Blancas;

    // Entrenador / Puzzles / Historicas
    ModoEntrenamiento             modoEntrenamiento_       = ModoEntrenamiento::MenuEntrenador;
    ModoAjedrezACiegas            modoCiegas_              = ModoAjedrezACiegas::Normal;
    int                           indiceMenuEntrenador_     = 0;
    int                           indiceModuloSeleccionado_ = 0; // Bloque 0..7
    int                           indiceTandaEnBloque_      = 0; // Tanda 0..3 dentro del bloque
    int                           tandaGlobalActiva_        = 0; // 0..22
    int                           indiceHistorica_          = 0;
    std::string                   bannerLogroTexto_;
    int                           framesBannerLogro_        = 0;
    std::vector<RetoTactico>      retosActivos_;
    std::vector<PartidaHistorica> partidasHistoricas_;
    std::size_t                   indiceRetoActual_        = 0;

    Tablero             tableroEntrenamiento_;
    bool                casillasAmenazadasCache_[8][8]{};
    EstadoVisualTablero estadoVisualEntrenamiento_;
    LienzoDeTinta       lienzoVacio_;
    RenderizadorTablero renderizadorTablero_;

    // Estado pedagogico progresivo y animaciones de solucion / respuesta
    int         pasoSecuenciaActual_       = 0;
    int         fallosEnRetoActual_        = 0;
    bool        usoVerSolucion_            = false;
    bool        retoResueltoActual_        = false;
    Casilla     casillaPistaOrigen_        = {-1, -1};
    Movimiento  movimientoAnimadoPendiente_;
    bool        animacionEsRespuestaRival_ = false;
    bool        animacionEsVerSolucion_    = false;
    int         pausaAntesRespuestaRival_  = 0;
    int         pausaAutoAvanceRacha_      = 0;

    bool        entrenadorCelebrando_      = false;
    int         rachaAciertos_             = 0;
    int         vidasRestantes_            = 3;
    int         segundosRacha_             = 180;
    int         contadorFramesRacha_       = 0;
    int         framesDesdeInicioReto_     = 0;
    int         cooldownCstick_            = 0;
    std::string mensajeEntrenador_;
};

} // namespace Ajedrez3DS
