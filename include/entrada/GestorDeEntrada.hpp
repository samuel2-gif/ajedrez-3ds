#pragma once

#include "nucleo/TiposAjedrez.hpp"

#include <3ds.h>
#include <cstdint>

namespace Ajedrez3DS {

/**
 * @brief Estado actual del stylus sobre la pantalla tactil inferior.
 */
enum class EstadoStylus : uint8_t {
    ArrastreInactivo = 0,
    ArrastreSosteniendo,
    ModoTinta
};

/**
 * @brief Estado consolidado de las acciones del usuario en el fotograma actual.
 */
struct EstadoEntrada {
    // Eventos de pantalla tactil (320x240)
    bool         toqueNuevo             = false;
    bool         toqueMantenido         = false;
    bool         toqueSoltado           = false;
    uint16_t     posicionToqueX         = 0;
    uint16_t     posicionToqueY         = 0;

    bool         toqueNuevoEnTablero    = false;
    Casilla      casillaTocada          = {-1, -1};

    // Botones de la barra lateral tactil (modo tinta y pausa)
    bool         toqueAlternarModoTinta = false;
    bool         toqueLimpiarTinta      = false;
    bool         toquePausa             = false;
    EstadoStylus estadoStylus           = EstadoStylus::ArrastreInactivo;

    // Navegacion con cruceta / Circle Pad
    int8_t       desplazamientoCursorX  = 0;
    int8_t       desplazamientoCursorY  = 0;

    // Botones fisicos de Nintendo 3DS
    bool         botonConfirmar         = false; // Boton A
    bool         botonCancelar          = false; // Boton B
    bool         botonAlternarInsignias = false; // Boton X
    bool         botonGuardarPartidaSD  = false; // Boton Y
    bool         botonLMantenido        = false; // Boton L (tinta rapida al mantener)
    bool         botonRLimpiarTinta     = false; // Boton R (limpia trazos de tinta)
    bool         botonReiniciarPartida   = false; // Boton SELECT
    bool         botonSalir              = false; // Boton START
    bool         botonAlternarPerfilador = false; // Combo SELECT + L + R
};

/**
 * @brief Gestiona toda la entrada nativa de Nintendo 3DS:
 *        pantalla tactil continua (stylus), captura de trazos de tinta en bufer estatico,
 *        deteccion de sectores radiales, D-Pad, Circle Pad y botones fisicos.
 */
class GestorDeEntrada {
public:
    /**
     * @brief Lee el estado del hardware (hidScanInput) y actualiza el estado del stylus.
     */
    EstadoEntrada actualizar(bool modoTintaFijo);

    /**
     * @brief Captura trazos libres del stylus dentro del bufer estatico LienzoDeTinta
     *        sin realizar asignaciones dinamicas.
     */
    void capturarTrazoTinta(const EstadoEntrada& entrada,
                            LienzoDeTinta& lienzo,
                            uint32_t colorTinta);

    /**
     * @brief Convierte coordenadas en pixeles de la pantalla tactil (320x240)
     *        a una casilla 8x8 del tablero (o invalida si el toque fue fuera).
     */
    static Casilla convertirToqueACasilla(uint16_t posicionX, uint16_t posicionY);

    /**
     * @brief Detecta que pieza del menu radial de coronacion fue elegida al tocar
     *        o arrastrar hacia uno de los 4 sectores (Arriba=Dama, Derecha=Caballo,
     *        Abajo=Torre, Izquierda=Alfil).
     */
    static TipoPieza detectarSectorRadialCoronacion(float centroX,
                                                    float centroY,
                                                    uint16_t posicionToqueX,
                                                    uint16_t posicionToqueY);

private:
    int      contadorRepeticionAnalogo_ = 0;
    uint16_t ultimoToqueValidoX_        = 0;
    uint16_t ultimoToqueValidoY_        = 0;
    bool     dibujandoTrazoActivo_      = false;
    bool     comboPerfiladorAnterior_   = false;
    float    ultimoPuntoTintaX_         = 0.0f;
    float    ultimoPuntoTintaY_         = 0.0f;
};

} // namespace Ajedrez3DS
