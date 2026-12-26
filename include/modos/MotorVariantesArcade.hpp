#pragma once

#include "ajedrez/Tablero.hpp"
#include "ajedrez/ValidadorReglas.hpp"
#include "modos/ConfiguracionPartida.hpp"
#include "nucleo/TiposAjedrez.hpp"

#include <array>
#include <string>

namespace Ajedrez3DS {

/**
 * @brief Animacion de 3 fotogramas (mutadores.t3x) para la detonacion en Ajedrez Atomico.
 */
struct AnimacionExplosionAtomica {
    bool    activa          = false;
    Casilla casillaCentro   = {-1, -1};
    int     fotogramaActual = 0; // 0..17 -> 6 frames por sprite (Explosion1, 2, 3)
};

/**
 * @brief Estado visual auxiliar de las variantes arcade y mutadores (cero heap).
 */
struct EstadoVisualVariantes {
    bool                                  nieblaActiva           = false;
    std::array<std::array<bool, 8>, 8>    casillaVisibleNiebla{};
    std::array<std::array<bool, 8>, 8>    casillaAmenazaNiebla{}; // Nube roja: captura legal bajo niebla
    bool                                  mostrarColinaCentral   = false;
    bool                                  reyArmadoActivo        = false;
    bool                                  modoDisparoReyActivo   = false;
    int                                   cartuchosBlancas       = 0;
    int                                   cartuchosNegras        = 0;
    int                                   fotogramaNiebla        = 0; // Animacion suave de nubes (0..3)
    int                                   framesFogonazoRey      = 0; // Fogonazo breve al disparar en Rey Armado
    Casilla                               casillaDisparoRey      = {-1, -1};
    ListaMovimientos                      objetivosDisparoRey;
    AnimacionExplosionAtomica             explosionAtomica;
};

/**
 * @brief Motor desacoplado de variantes Arcade y Mutadores (offline / Pass & Play).
 *
 * Mantiene ValidadorReglas 100% fiel al ajedrez clasico FIDE y encapsula aqui:
 * - Rey de la Colina (d4, e4, d5, e5)
 * - Horda (36 peones blancos vs ejercito negro)
 * - Niebla de Guerra (visibilidad por bando)
 * - Ajedrez Atomico (explosion 3x3 en capturas)
 * - Rey Armado (disparo tactico con reticula y cartuchos limitados)
 * - Mutadores combinables: Caballo Teletransportador y Peon Escudo
 *
 * Regla de Fair Play: todas las funciones verifican !configuracion.esPartidaEnLinea.
 */
class MotorVariantesArcade {
public:
    void reiniciar(const ConfiguracionPartida& configuracion);

    /**
     * @brief Prepara el tablero inicial (clasico u Horda) y etiqueta efectos de mutadores/cosmeticos.
     */
    void prepararTableroInicial(Tablero& tablero,
                                const ConfiguracionPartida& configuracion,
                                uint8_t idCosmeticoEquipado);

    /**
     * @brief Agrega movimientos legales extra de mutadores (Teletransporte de Caballo, Disparo de Rey Armado).
     */
    void agregarMovimientosExtra(const Tablero& tablero,
                                 Casilla origen,
                                 const ConfiguracionPartida& configuracion,
                                 ListaMovimientos& listaSalida,
                                 EstadoVisualVariantes& estadoVisual) const;

    /**
     * @brief Indica si el movimiento entre origen y destino corresponde a un disparo de Rey Armado.
     */
    bool esDisparoReyArmado(const Tablero& tablero,
                            Casilla origen,
                            Casilla destino,
                            const ConfiguracionPartida& configuracion,
                            bool permitirDistanciaUno = false) const;

    /**
     * @brief Indica si una captura en Ajedrez Atomico haria explotar al propio Rey (jugada ilegal).
     */
    bool esCapturaSuicidaAtomica(const Tablero& tablero,
                                 const Movimiento& movimiento,
                                 const ConfiguracionPartida& configuracion) const;

    /**
     * @brief Aplica una jugada considerando reglas arcade (Peon Escudo, Rey Armado, Ajedrez Atomico).
     * @return Mensaje descriptivo si ocurrio un evento especial (o cadena vacia si fue jugada normal).
     */
    std::string aplicarMovimientoConVariante(Tablero& tablero,
                                             const Movimiento& movimiento,
                                             const ConfiguracionPartida& configuracion,
                                             EstadoVisualVariantes& estadoVisual);

    /**
     * @brief Evalua condiciones de victoria especificas de Rey de la Colina, Horda, Atomico y Rey Armado.
     */
    EstadoPartida evaluarEstadoPartida(const Tablero& tablero,
                                       const ConfiguracionPartida& configuracion) const;

    /**
     * @brief Recalcula el mapa de visibilidad de Niebla de Guerra y actualiza el HUD de variantes.
     */
    void actualizarEstadoVisual(const Tablero& tablero,
                                const ConfiguracionPartida& configuracion,
                                EstadoVisualVariantes& estadoVisual,
                                ColorPieza perspectivaNieblaOpcional = ColorPieza::Ninguno) const;

    /**
     * @brief Avanza la animacion de explosion atomica en cada fotograma a 60 FPS.
     */
    static void actualizarAnimaciones(EstadoVisualVariantes& estadoVisual);

    bool teletransporteDisponiblePara(ColorPieza bando) const;

private:
    static bool esCasillaColina(Casilla casilla);
    static void calcularVisibilidadNiebla(const Tablero& tablero,
                                          ColorPieza bando,
                                          std::array<std::array<bool, 8>, 8>& salidaVisible,
                                          std::array<std::array<bool, 8>, 8>& salidaAmenaza);

    int cartuchosBlancas_     = 2;
    int cartuchosNegras_      = 2;
    int jugadasBlancasTele_   = 2; // Listo en la 3ra jugada (contador >= 2)
    int jugadasNegrasTele_    = 2;
};

} // namespace Ajedrez3DS
