#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace Ajedrez3DS {

/**
 * @brief Bando al que pertenece una pieza o turno actual.
 */
enum class ColorPieza : uint8_t {
    Ninguno = 0,
    Blancas = 1,
    Negras  = 2
};

/**
 * @brief Tipos de piezas de ajedrez estandar.
 */
enum class TipoPieza : uint8_t {
    Ninguna = 0,
    Peon    = 1,
    Torre   = 2,
    Caballo = 3,
    Alfil   = 4,
    Dama    = 5,
    Rey     = 6
};

/**
 * @brief Clasificacion de calidad de una jugada para analisis offline/post-partida.
 *
 * El orden coincide con la hoja de sprites gfx/insignias.t3s para mapear
 * directamente cada clasificacion con su insignia visual.
 */
enum class ClasificacionJugada : uint8_t {
    Ninguna       = 0,
    Brillante     = 1, // !!
    Genial        = 2, // !
    Mejor         = 3, // Estrella
    Excelente     = 4, // Check verde
    Bueno         = 5, // Check turquesa
    Libro         = 6, // Apertura teorica
    Imprecision   = 7, // ?!
    Error         = 8, // ?
    ErrorGarrafal = 9, // ??
    Forzada       = 10 // Unica jugada legal (Capa 1)
};

/**
 * @brief Estado global de la partida de ajedrez.
 */
enum class EstadoPartida : uint8_t {
    EnCurso = 0,
    Jaque,
    JaqueMateBlancasGanan,
    JaqueMateNegrasGanan,
    TablasAhogado,
    TablasAcuerdo
};

/**
 * @brief Representa una pieza colocada en el tablero, preparada para
 * capas futuras de tinte, cosmeticos y efectos de mutadores.
 */
struct Pieza {
    TipoPieza  tipo  = TipoPieza::Ninguna;
    ColorPieza color = ColorPieza::Ninguno;

    // Campos ligeros preparados para fases futuras (cosmeticos y mutadores)
    uint32_t colorTinte       = 0xFFFFFFFF; // Sin tinte (blanco opaco en citro2d)
    uint8_t  idCosmetico      = 0;          // 0 = sin accesorio/sombrero
    uint8_t  idEfectoMutador  = 0;          // 0 = pieza clasica sin mutador

    bool estaVacia() const {
        return tipo == TipoPieza::Ninguna || color == ColorPieza::Ninguno;
    }
};

/**
 * @brief Coordenada discreta en el tablero 8x8.
 *
 * Convencion visual y logica:
 * - fila 0 corresponde a la fila 8 del ajedrez (parte superior).
 * - fila 7 corresponde a la fila 1 del ajedrez (parte inferior).
 * - columna 0 corresponde a la columna 'a' (izquierda).
 * - columna 7 corresponde a la columna 'h' (derecha).
 */
struct Casilla {
    int8_t fila    = -1;
    int8_t columna = -1;

    bool esValida() const {
        return fila >= 0 && fila < 8 && columna >= 0 && columna < 8;
    }

    bool operator==(const Casilla& otra) const {
        return fila == otra.fila && columna == otra.columna;
    }

    bool operator!=(const Casilla& otra) const {
        return !(*this == otra);
    }

    /**
     * @brief Convierte la casilla a notacion algebraica (ej. "e2").
     */
    std::string aNotacionAlgebraica() const {
        if (!esValida()) {
            return "--";
        }
        std::string texto(2, ' ');
        texto[0] = static_cast<char>('a' + columna);
        texto[1] = static_cast<char>('8' - fila);
        return texto;
    }

    /**
     * @brief Construye una casilla desde notacion algebraica (ej. "e4").
     */
    static Casilla desdeNotacionAlgebraica(const std::string& texto) {
        if (texto.size() < 2) {
            return Casilla{-1, -1};
        }
        int8_t col = static_cast<int8_t>(texto[0] - 'a');
        int8_t fil = static_cast<int8_t>('8' - texto[1]);
        Casilla resultado{fil, col};
        return resultado.esValida() ? resultado : Casilla{-1, -1};
    }
};

/**
 * @brief Representa una jugada completa entre dos casillas.
 */
struct Movimiento {
    Casilla             posicionOrigen;
    Casilla             posicionDestino;
    TipoPieza           coronacion         = TipoPieza::Ninguna;
    bool                esEnroque          = false;
    bool                esCapturaAlPaso    = false;
    bool                esCaptura          = false;
    ClasificacionJugada clasificacion      = ClasificacionJugada::Ninguna;

    bool esValido() const {
        return posicionOrigen.esValida() && posicionDestino.esValida();
    }

    /**
     * @brief Escribe el movimiento en formato UCI en un bufer en pila (cero asignaciones en heap).
     */
    void escribirFormatoUCI(char bufer[6]) const {
        if (!esValido()) {
            bufer[0] = '\0';
            return;
        }
        bufer[0] = static_cast<char>('a' + posicionOrigen.columna);
        bufer[1] = static_cast<char>('8' - posicionOrigen.fila);
        bufer[2] = static_cast<char>('a' + posicionDestino.columna);
        bufer[3] = static_cast<char>('8' - posicionDestino.fila);
        char promo = '\0';
        switch (coronacion) {
            case TipoPieza::Dama:    promo = 'q'; break;
            case TipoPieza::Torre:   promo = 'r'; break;
            case TipoPieza::Alfil:   promo = 'b'; break;
            case TipoPieza::Caballo: promo = 'n'; break;
            default: break;
        }
        if (promo != '\0') {
            bufer[4] = promo;
            bufer[5] = '\0';
        } else {
            bufer[4] = '\0';
        }
    }

    /**
     * @brief Serializa el movimiento a formato UCI estandar (ej. "e2e4", "e7e8q").
     */
    std::string aFormatoUCI() const {
        char bufer[6];
        escribirFormatoUCI(bufer);
        return std::string(bufer);
    }

    /**
     * @brief Interpreta una cadena UCI (ej. "e2e4" o "a7a8q") en un Movimiento.
     */
    static Movimiento desdeFormatoUCI(const std::string& textoUCI) {
        Movimiento movimiento;
        if (textoUCI.size() < 4) {
            return movimiento;
        }
        movimiento.posicionOrigen  = Casilla::desdeNotacionAlgebraica(textoUCI.substr(0, 2));
        movimiento.posicionDestino = Casilla::desdeNotacionAlgebraica(textoUCI.substr(2, 2));
        if (textoUCI.size() >= 5) {
            switch (textoUCI[4]) {
                case 'q': case 'Q': movimiento.coronacion = TipoPieza::Dama;    break;
                case 'r': case 'R': movimiento.coronacion = TipoPieza::Torre;   break;
                case 'b': case 'B': movimiento.coronacion = TipoPieza::Alfil;   break;
                case 'n': case 'N': movimiento.coronacion = TipoPieza::Caballo; break;
                default: break;
            }
        }
        return movimiento;
    }
};

/**
 * @brief Segmento individual de tinta dibujado con el stylus sobre el tablero.
 */
struct TrazoTinta {
    float    x1    = 0.0f;
    float    y1    = 0.0f;
    float    x2    = 0.0f;
    float    y2    = 0.0f;
    uint32_t color = 0xFFFFFFFF;
};

/**
 * @brief Particula ligera para el efecto visual al borrar tinta soplando al microfono.
 */
struct ParticulaTinta {
    float    posicionX  = 0.0f;
    float    posicionY  = 0.0f;
    float    velocidadX = 0.0f;
    float    velocidadY = 0.0f;
    uint8_t  vida       = 0;
    uint32_t color      = 0xFFFFFFFF;
};

/**
 * @brief Bufer estatico en RAM para el modo Tinta/Notas estilo Phantom Hourglass.
 *
 * Almacenar hasta 1024 segmentos (~20 KB) en un arreglo fijo evita asignaciones
 * dinamicas dentro del bucle de 60 FPS y protege la memoria de la Old 3DS.
 */
struct LienzoDeTinta {
    std::array<TrazoTinta, 1024>   trazos{};
    std::size_t                    cantidad = 0;
    std::array<ParticulaTinta, 32> particulas{};
    bool                           hayParticulasActivas = false;

    void limpiar() { cantidad = 0; }

    bool estaVacio() const { return cantidad == 0; }

    void agregarTrazo(float x1, float y1, float x2, float y2, uint32_t color) {
        // Fusion de segmentos colineales: reduce quads emitidos a PICA200 en trazos rectos/suaves
        if (cantidad > 0) {
            TrazoTinta& previo = trazos[cantidad - 1];
            const bool continuo = (previo.color == color) &&
                                  (previo.x2 == x1) && (previo.y2 == y1);
            if (continuo) {
                const float dx1 = previo.x2 - previo.x1;
                const float dy1 = previo.y2 - previo.y1;
                const float dx2 = x2 - x1;
                const float dy2 = y2 - y1;
                const float len1Sq = dx1 * dx1 + dy1 * dy1;
                const float len2Sq = dx2 * dx2 + dy2 * dy2;
                const float dot    = dx1 * dx2 + dy1 * dy2;
                const float cross  = dx1 * dy2 - dy1 * dx2;
                const float totalDx = x2 - previo.x1;
                const float totalDy = y2 - previo.y1;
                const float totalLenSq = totalDx * totalDx + totalDy * totalDy;

                // Desviacion angular <= ~7 grados (sin^2(7 deg) ~= 0.015) y longitud <= 40 px
                if (dot > 0.0f &&
                    totalLenSq <= 1600.0f &&
                    (cross * cross) <= (0.015f * len1Sq * len2Sq)) {
                    previo.x2 = x2;
                    previo.y2 = y2;
                    return;
                }
            }
        }

        if (cantidad < trazos.size()) {
            trazos[cantidad++] = TrazoTinta{x1, y1, x2, y2, color};
        }
    }

    /**
     * @brief Convierte algunos trazos en particulas que salen volando al soplar el microfono.
     */
    void disiparConParticulas() {
        if (cantidad == 0) {
            return;
        }
        const std::size_t paso = (cantidad > particulas.size()) ? (cantidad / particulas.size()) : 1;
        std::size_t indiceParticula = 0;
        for (std::size_t i = 0; i < cantidad && indiceParticula < particulas.size(); i += paso) {
            ParticulaTinta& p = particulas[indiceParticula];
            p.posicionX  = trazos[i].x1;
            p.posicionY  = trazos[i].y1;
            p.velocidadX = static_cast<float>((static_cast<int>(indiceParticula % 7) - 3)) * 0.9f;
            p.velocidadY = -1.2f - static_cast<float>(indiceParticula % 4) * 0.5f;
            p.vida       = 22;
            p.color      = trazos[i].color;
            ++indiceParticula;
        }
        hayParticulasActivas = (indiceParticula > 0);
        cantidad = 0;
    }

    void actualizarParticulas() {
        if (!hayParticulasActivas) {
            return;
        }
        bool algunaViva = false;
        for (auto& p : particulas) {
            if (p.vida > 0) {
                p.posicionX += p.velocidadX;
                p.posicionY += p.velocidadY;
                --p.vida;
                if (p.vida > 0) {
                    algunaViva = true;
                }
            }
        }
        hayParticulasActivas = algunaViva;
    }
};

/**
 * @brief Devuelve el bando contrario al recibido.
 */
inline ColorPieza obtenerColorContrario(ColorPieza color) {
    if (color == ColorPieza::Blancas) return ColorPieza::Negras;
    if (color == ColorPieza::Negras)  return ColorPieza::Blancas;
    return ColorPieza::Ninguno;
}

} // namespace Ajedrez3DS
