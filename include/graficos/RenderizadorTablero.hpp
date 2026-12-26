#pragma once

#include "ajedrez/Tablero.hpp"
#include "ajedrez/ValidadorReglas.hpp"
#include "graficos/GestorDeSprites.hpp"
#include "modos/ConfiguracionPartida.hpp"
#include "modos/GestorDeProgreso.hpp"
#include "modos/MotorVariantesArcade.hpp"
#include "nucleo/Constantes.hpp"
#include "nucleo/TiposAjedrez.hpp"

namespace Ajedrez3DS {

/**
 * @brief Estado de una animacion lineal suave (~150 ms) para una pieza en movimiento.
 */
struct AnimacionPieza {
    bool    activa                 = false;
    bool    elevarConSombra        = false;
    int     duracionFotogramas     = Constantes::FOTOGRAMAS_ANIMACION_PIEZA;
    Pieza   pieza;
    Casilla casillaOcultaEnTablero = {-1, -1};
    float   origenX                = 0.0f;
    float   origenY                = 0.0f;
    float   destinoX               = 0.0f;
    float   destinoY               = 0.0f;
    float   progresoAnimacion      = 0.0f; // 0.0f -> 1.0f
};

/**
 * @brief Estado de una pieza siendo arrastrada activamente con el stylus.
 */
struct EstadoArrastre {
    bool    activo        = false;
    Casilla casillaOrigen = {-1, -1};
    Pieza   pieza;
    float   posicionX     = 0.0f;
    float   posicionY     = 0.0f;
};

/**
 * @brief Estado visual del selector radial tactil de coronacion estilo Phantom Hourglass.
 *
 * Sectores en abanico:
 * - 0 (Arriba):    Dama
 * - 1 (Derecha):   Caballo
 * - 2 (Abajo):     Torre
 * - 3 (Izquierda): Alfil
 */
struct EstadoSelectorRadial {
    bool  activo             = false;
    float centroX            = 160.0f;
    float centroY            = 120.0f;
    float escalaApertura     = 0.0f; // Anima 0.0f -> 1.0f en ~120 ms
    int   sectorSeleccionado = 0;
};

/**
 * @brief Datos visuales auxiliares necesarios para dibujar el estado del tablero
 *        sin acoplar el renderizador a la logica de entrada ni al historial.
 */
struct EstadoVisualTablero {
    Casilla              casillaSeleccionada     = {-1, -1};
    Casilla              casillaCursor           = {6, 4}; // Posicion inicial del cursor (e2)
    Movimiento           ultimoMovimiento;
    ListaMovimientos     movimientosLegalesSeleccionados;
    Casilla              casillaReyEnJaque       = {-1, -1};

    EstadoArrastre       arrastre;
    AnimacionPieza       animacion;
    EstadoSelectorRadial selectorRadial;

    // Modo Ajedrez a Ciegas (ocultar piezas o desvanecerlas tras 3 segundos)
    bool                  ocultarPiezasAjedrezACiegas = false;

    // Perspectiva del tablero: false = Blancas abajo, true = Negras abajo (cuando el jugador elige Negras)
    bool                  tableroInvertido            = false;

    // Estado visual de variantes Arcade, mutadores y paleta RGB personalizada
    EstadoVisualVariantes variantes;
    PaletaTemaRGB         paletaActiva;
};

/**
 * @brief Dibuja el tablero 8x8 (224x224 px, casillas de 28x28 px) en citro2d
 *        con sus 4 capas base, trazos de tinta (C2D_DrawLine) y selector radial tactil.
 */
class RenderizadorTablero {
public:
    void dibujar(const Tablero& tablero,
                 const GestorDeSprites& gestorSprites,
                 const EstadoVisualTablero& estadoVisual,
                 const ConfiguracionPartida& configuracion,
                 const LienzoDeTinta& lienzoDeTinta) const;

    /**
     * @brief Convierte una casilla 8x8 en su esquina superior izquierda en pixeles (320x240).
     */
    static void calcularCoordenadasCasilla(Casilla casilla,
                                           float& salidaX,
                                           float& salidaY,
                                           bool invertido = false);

    /**
     * @brief Calcula un centro seguro dentro de la pantalla tactil (320x240)
     *        para desplegar el menu radial sin que los 4 sectores se salgan del borde.
     */
    static void calcularCentroSeguroRadial(Casilla casillaCoronacion,
                                           float& centroX,
                                           float& centroY,
                                           bool invertido = false);

    /**
     * @brief Dibuja un espejo tactico compacto del tablero en la pantalla superior (Entrenador).
     *        Las piezas amenazadas o en peligro se desplazan en paralaje estereoscopico 3D
     *        (segun el slider 3D) y muestran un aura sutil para usuarios de Nintendo 2DS.
     */
    static void dibujarEspejoTactico3D(const Tablero& tablero,
                                       const GestorDeSprites& gestorSprites,
                                       float origenX,
                                       float origenY,
                                       float tamanoCasilla,
                                       float desplazamientoEstereoPx,
                                       const bool (*mapaAmenazasCache)[8] = nullptr,
                                       Casilla casillaPistaPrioritaria = Casilla{-1, -1});

private:
    void dibujarCasillaBase(int fila,
                            int columna,
                            float posicionX,
                            float posicionY,
                            const PaletaTemaRGB& paleta,
                            const GestorDeSprites& gestorSprites) const;

    void dibujarResaltadosCasilla(int fila,
                                  int columna,
                                  float posicionX,
                                  float posicionY,
                                  const EstadoVisualTablero& estadoVisual,
                                  const GestorDeSprites& gestorSprites) const;

    void dibujarPiezaConCapas(const Pieza& pieza,
                              float posicionX,
                              float posicionY,
                              float escala,
                              float profundidadBase,
                              bool dibujarSombraEnBase,
                              const GestorDeSprites& gestorSprites) const;

    void dibujarCapaCosmetico(const Pieza& pieza,
                              float posicionX,
                              float posicionY,
                              float escala,
                              const GestorDeSprites& gestorSprites) const;

    void dibujarCapaEfectoMutador(const Pieza& pieza,
                                  float posicionX,
                                  float posicionY,
                                  float escala,
                                  const GestorDeSprites& gestorSprites) const;

    void dibujarEfectosGlobalesVariantes(const EstadoVisualVariantes& variantes,
                                         const GestorDeSprites& gestorSprites,
                                         bool invertido) const;

    void dibujarInsigniaAnalisis(const EstadoVisualTablero& estadoVisual,
                                 const GestorDeSprites& gestorSprites,
                                 const ConfiguracionPartida& configuracion) const;

    void dibujarTrazosDeTinta(const LienzoDeTinta& lienzoDeTinta) const;

    void dibujarSelectorRadialCoronacion(const EstadoSelectorRadial& radial,
                                         const GestorDeSprites& gestorSprites) const;

    static bool buscarMovimientoLegalEnDestino(Casilla casilla,
                                               const ListaMovimientos& movimientosLegales,
                                               bool& esCapturaSalida);
};

} // namespace Ajedrez3DS
