#pragma once

#include <string>

namespace Ajedrez3DS {

/**
 * @brief Bando elegido por el jugador antes de iniciar partida contra Bot o en Arcade.
 */
enum class PreferenciaColorJugador : uint8_t {
    Blancas = 0,
    Negras,
    Aleatorio
};

/**
 * @brief Configuracion de reglas, Fair Play, tema visual y mutadores de una partida.
 *
 * REGLA DE FAIR PLAY (OBLIGATORIA):
 * Cuando `esPartidaEnLinea` es true (ej. partida activa en Lichess), cualquier
 * ayuda en tiempo real (analisis en vivo, barra de ventaja, flechas sugeridas o
 * insignias de calidad de jugada) queda bloqueada por diseno.
 */
struct ConfiguracionPartida {
    // Bandera maestra de Fair Play para partidas en linea
    bool esPartidaEnLinea = false;

    // Opciones de asistencia offline (ignoradas automaticamente si esPartidaEnLinea == true)
    bool analisisEnVivoSolicitado    = false;
    bool barraDeVentajaSolicitada    = false;
    bool insigniasCalidadSolicitadas = false;

    // Toggles de mutadores de piezas (solo disponibles en modos offline / local)
    bool mutadorCaballoTeletransportador = false;
    bool mutadorReyConArma               = false;
    bool mutadorPeonAriete               = false;
    bool mutadorTorreFortaleza           = false;
    bool mutadorAlfilRebote              = false;
    bool mutadorDamaFatigada             = false;

    // Toggles de modos arcade (solo offline / local)
    bool modoNieblaDeGuerra = false;
    bool modoAjedrezAtomico = false;
    bool modoReyDeLaColina  = false;
    bool modoHorda          = false;

    // Nombre de la carpeta del tema en sdmc:/3ds/chess_3ds/packs/<tema>/
    std::string nombreTemaActivo = "predeterminado";

    /**
     * @brief Devuelve true solo si el analisis en vivo esta permitido y solicitado.
     */
    bool puedeMostrarAnalisisEnVivo() const;

    /**
     * @brief Devuelve true solo si la barra de ventaja esta permitida y solicitada.
     */
    bool puedeMostrarBarraVentaja() const;

    /**
     * @brief Devuelve true solo si las insignias (!!, !, ?, ??) pueden mostrarse en el tablero.
     */
    bool puedeMostrarInsigniasCalidad() const;

    /**
     * @brief Indica si hay algun mutador o modo arcade permitido y activo.
     */
    bool tieneMutadoresActivos() const;

    /**
     * @brief Configura el estado seguro para partidas en linea (apaga asistencias y mutadores).
     */
    void aplicarModoFairPlayEnLinea();
};

} // namespace Ajedrez3DS
