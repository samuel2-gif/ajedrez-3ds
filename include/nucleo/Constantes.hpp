#pragma once

#include <cstdint>

namespace Ajedrez3DS {

/**
 * @brief Constantes globales de dimensiones, colores y rutas de archivos.
 *
 * Centralizar estas constantes garantiza que la pantalla superior (400x240)
 * y la pantalla inferior tactil (320x240) mantengan una alineacion exacta
 * al pixel y facilita adaptar rutas entre romfs:/ y sdmc:/.
 */
namespace Constantes {

// Resoluciones nativas de las pantallas de Nintendo 3DS
constexpr int ANCHO_PANTALLA_SUPERIOR = 400;
constexpr int ALTO_PANTALLA_SUPERIOR  = 240;
constexpr int ANCHO_PANTALLA_INFERIOR = 320;
constexpr int ALTO_PANTALLA_INFERIOR  = 240;

// Geometria del tablero 8x8 con casillas estandar de 28x28 pixeles (224x224 px totales)
constexpr int NUMERO_FILAS            = 8;
constexpr int NUMERO_COLUMNAS         = 8;
constexpr int TAMANO_CASILLA_PX       = 28;
constexpr int TAMANO_TABLERO_PX       = NUMERO_COLUMNAS * TAMANO_CASILLA_PX; // 224 px

// Centrado exacto del tablero en la pantalla tactil inferior (320x240):
// (320 - 224) / 2 = 48 px horizontales; (240 - 224) / 2 = 8 px verticales.
constexpr int MARGEN_TABLERO_X        = (ANCHO_PANTALLA_INFERIOR - TAMANO_TABLERO_PX) / 2; // 48
constexpr int MARGEN_TABLERO_Y        = (ALTO_PANTALLA_INFERIOR  - TAMANO_TABLERO_PX) / 2; // 8

// Dimensiones de insignias de analisis (esquina superior derecha de cada casilla)
constexpr int TAMANO_INSIGNIA_PX      = 16;

// Duracion de animaciones a 60 FPS
constexpr int   FOTOGRAMAS_ANIMACION_PIEZA  = 9;     // ~150 ms
constexpr int   FOTOGRAMAS_ANIMACION_RADIAL = 7;     // ~120 ms
constexpr float RADIO_SELECTOR_RADIAL_PX    = 44.0f;

// Capacidad estatica del lienzo de tinta estilo Phantom Hourglass (1024 segmentos ~20 KB, cero heap)
constexpr int   MAXIMO_TRAZOS_TINTA         = 1024;
constexpr int   MAXIMO_PARTICULAS_TINTA     = 32;
constexpr float GROSOR_TRAZO_TINTA_PX       = 2.4f;
constexpr float DISTANCIA_MINIMA_TRAZO_PX   = 3.5f;

// Reloj de partida por bando (10 minutos por defecto en modo Pass & Play)
constexpr int   SEGUNDOS_INICIALES_RELOJ    = 600;

// Rutas de datos offline en romfs:/datos/ y persistencia en sdmc:/
constexpr const char* RUTA_ROMFS_APERTURAS  = "romfs:/datos/aperturas.txt";
constexpr const char* RUTA_ROMFS_LECCIONES  = "romfs:/datos/lecciones.json";
constexpr const char* RUTA_ROMFS_PUZZLES    = "romfs:/datos/puzzles.json";
constexpr const char* RUTA_ROMFS_HISTORICAS = "romfs:/datos/historicas.pgn";
constexpr const char* RUTA_ROMFS_CACERT     = "romfs:/datos/cacert.pem";

constexpr const char* RUTA_SD_AUTOSAVE      = "sdmc:/3ds/chess_3ds/autosave.json";
constexpr const char* RUTA_SD_FANTASMA      = "sdmc:/3ds/chess_3ds/fantasma.json";
constexpr const char* RUTA_SD_ERRORES       = "sdmc:/3ds/chess_3ds/errores.json";
constexpr const char* RUTA_SD_PROGRESO      = "sdmc:/3ds/chess_3ds/progreso.json";
constexpr const char* RUTA_SD_TOKEN_LICHESS = "sdmc:/3ds/chess_3ds/lichess_token.txt";
constexpr const char* RUTA_SD_STREETPASS    = "sdmc:/3ds/chess_3ds/streetpass_recibidos.json";

constexpr int TOPE_PASOS_DIARIOS_PODOMETRO  = 1000;

// Rutas base dentro del romfs (empaquetado en el .3dsx/.cia como fallback seguro)
constexpr const char* RUTA_ROMFS_TABLERO             = "romfs:/gfx/tablero.t3x";
constexpr const char* RUTA_ROMFS_PIEZAS              = "romfs:/gfx/piezas.t3x";
constexpr const char* RUTA_ROMFS_PIEZAS_ALTERNATIVAS = "romfs:/gfx/piezas_alternativas.t3x";
constexpr const char* RUTA_ROMFS_INSIGNIAS           = "romfs:/gfx/insignias.t3x";
constexpr const char* RUTA_ROMFS_UI_HUD              = "romfs:/gfx/ui_hud.t3x";
constexpr const char* RUTA_ROMFS_MENU                = "romfs:/gfx/menu.t3x";
constexpr const char* RUTA_ROMFS_PERSONAJES          = "romfs:/gfx/personajes.t3x";
constexpr const char* RUTA_ROMFS_COSMETICOS          = "romfs:/gfx/cosmeticos.t3x";
constexpr const char* RUTA_ROMFS_MUTADORES           = "romfs:/gfx/mutadores.t3x";
constexpr const char* RUTA_ROMFS_PARTICULAS          = "romfs:/gfx/particulas.t3x";
constexpr const char* RUTA_ROMFS_AUDIO               = "romfs:/audio/";
constexpr const char* RUTA_ROMFS_DATOS               = "romfs:/datos/";

// Rutas base en la tarjeta SD para packs personalizados y partidas PGN guardadas
constexpr const char* RUTA_SD_RAIZ         = "sdmc:/3ds/chess_3ds";
constexpr const char* RUTA_SD_PACKS        = "sdmc:/3ds/chess_3ds/packs";
constexpr const char* RUTA_SD_PARTIDAS     = "sdmc:/3ds/chess_3ds/partidas";
constexpr const char* TEMA_POR_DEFECTO     = "predeterminado";

// Capacidad fija de buferes para evitar asignaciones dinamicas en Old 3DS
constexpr int MAXIMO_MOVIMIENTOS_LEGALES   = 256;
constexpr int TAMANO_BUFER_TEXTO_C2D       = 2048;

} // namespace Constantes
} // namespace Ajedrez3DS
