#include "interfaz/EscenasMenu.hpp"

#include "graficos/InterfazPantallas.hpp"
#include "nucleo/Constantes.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <sys/stat.h>

namespace Ajedrez3DS {

namespace {

const uint32_t COLOR_FONDO_MENU      = C2D_Color32( 22,  25,  33, 255);
const uint32_t COLOR_VELO_FONDO      = C2D_Color32( 14,  12,  10, 145);
const uint32_t COLOR_TARJETA         = C2D_Color32( 46,  33,  24, 240);
const uint32_t COLOR_TARJETA_ACTIVA  = C2D_Color32(118,  78,  38, 255);
const uint32_t COLOR_BOTON_OSCURO    = C2D_Color32( 66,  44,  28, 245);
const uint32_t COLOR_BOTON_VERDE     = C2D_Color32( 54, 128,  66, 255);
const uint32_t COLOR_BORDE_DORADO    = C2D_Color32(250, 214, 104, 255);
const uint32_t COLOR_BORDE_SUTIL     = C2D_Color32(126,  90,  58, 220);
const uint32_t COLOR_TEXTO_CLARO     = C2D_Color32(246, 242, 232, 255);
const uint32_t COLOR_TEXTO_SUAVE     = C2D_Color32(204, 194, 174, 255);
const uint32_t COLOR_TEXTO_DORADO    = C2D_Color32(250, 212, 102, 255);
const uint32_t COLOR_TEXTO_OSCURO    = C2D_Color32( 46,  28,  16, 255);
const uint32_t COLOR_TEXTO_CREMA     = C2D_Color32(255, 248, 235, 255);
const uint32_t COLOR_FONDO_INTERIOR  = C2D_Color32( 24,  15,  10, 215);
const uint32_t COLOR_TEXTO_ALERTA    = C2D_Color32(255, 130, 120, 255); // Rojo coral claro de alto contraste
const uint32_t COLOR_FONDO_ALERTA    = C2D_Color32( 18,  12,  10, 210);
const uint32_t COLOR_SOMBRA_TEXTO    = C2D_Color32(  0,   0,   0, 192); // 0xC0000000 sombra paralela 1 px
const uint32_t COLOR_TEXTO_EXITO     = C2D_Color32(116, 226, 134, 255);

struct InfoModoMenu {
    const char*      nombreCorto;
    const char*      descripcion;
    const char*      faseFutura;
    IndiceSpriteMenu icono;
};

constexpr InfoModoMenu MODOS_MENU[8] = {
    {"Pass & Play",  "Partida local para 2 jugadores en una 3DS.",       nullptr, IndiceSpriteMenu::ModoPassAndPlay},
    {"Vs. Bot",      "Escalera ELO, Tu Fantasma y rivales especiales.",  nullptr, IndiceSpriteMenu::ModoBot},
    {"Entrenador",   "Lecciones, Diario (?\?), Historicas, Ciegas y 3D.", nullptr, IndiceSpriteMenu::ModoEntrenador},
    {"Puzzles",      "Racha Tactica contrarreloj con 18 problemas.",     nullptr, IndiceSpriteMenu::ModoPuzzles},
    {"Arcade",       "Rey de la Colina, Horda y Atomico.",               nullptr, IndiceSpriteMenu::ModoArcade},
    {"Online",       "Lichess Fair Play, Local UDS, StreetPass y QR.",   nullptr, IndiceSpriteMenu::ModoOnline},
    {"Personalizar", "Cosmeticos, podometro y editor de paletas RGB.",   nullptr, IndiceSpriteMenu::ModoLogros},
    {"Ajustes",      "Volumen de audio, estado DSP y packs en SD.",      nullptr, IndiceSpriteMenu::ModoAjustes}
};

void dibujarContorno(float x, float y, float w, float h, float g, float z, uint32_t color) {
    C2D_DrawRectSolid(x, y, z, w, g, color);
    C2D_DrawRectSolid(x, y + h - g, z, w, g, color);
    C2D_DrawRectSolid(x, y, z, g, h, color);
    C2D_DrawRectSolid(x + w - g, y, z, g, h, color);
}

bool puntoEnRect(uint16_t px, uint16_t py, float x, float y, float w, float h) {
    return px >= x && px <= (x + w) && py >= y && py <= (y + h);
}

void asegurarCarpeta(const char* ruta) {
    mkdir(ruta, 0777);
}

} // namespace

// ============================================================================
// AjustesUsuario (lectura y escritura en sdmc:/3ds/chess_3ds/ajustes.cfg)
// ============================================================================

bool AjustesUsuario::cargarDesdeSD() {
    std::string ruta = std::string(Constantes::RUTA_SD_RAIZ) + "/ajustes.cfg";
    FILE* archivo = std::fopen(ruta.c_str(), "r");
    if (archivo == nullptr) {
        return false;
    }

    char linea[128];
    while (std::fgets(linea, sizeof(linea), archivo) != nullptr) {
        int valorInt = 0;
        char valorTexto[64] = {0};
        if (std::sscanf(linea, "volumen_musica=%d", &valorInt) == 1) {
            if (valorInt < 0) valorInt = 0;
            if (valorInt > 100) valorInt = 100;
            volumenMusicaPorcentaje = valorInt;
        } else if (std::sscanf(linea, "volumen_efectos=%d", &valorInt) == 1) {
            if (valorInt < 0) valorInt = 0;
            if (valorInt > 100) valorInt = 100;
            volumenEfectosPorcentaje = valorInt;
        } else if (std::sscanf(linea, "tema=%63s", valorTexto) == 1) {
            nombreTema = valorTexto;
        }
    }

    std::fclose(archivo);
    return true;
}

bool AjustesUsuario::guardarEnSD() const {
    asegurarCarpeta("sdmc:/3ds");
    asegurarCarpeta(Constantes::RUTA_SD_RAIZ);

    std::string ruta = std::string(Constantes::RUTA_SD_RAIZ) + "/ajustes.cfg";
    FILE* archivo = std::fopen(ruta.c_str(), "w");
    if (archivo == nullptr) {
        return false;
    }

    std::fprintf(archivo, "volumen_musica=%d\n", volumenMusicaPorcentaje);
    std::fprintf(archivo, "volumen_efectos=%d\n", volumenEfectosPorcentaje);
    std::fprintf(archivo, "tema=%s\n", nombreTema.c_str());
    std::fclose(archivo);
    return true;
}

std::vector<std::string> AjustesUsuario::escanearPacksEnSD() {
    std::vector<std::string> resultado;
    resultado.push_back(Constantes::TEMA_POR_DEFECTO);

    DIR* directorio = opendir(Constantes::RUTA_SD_PACKS);
    if (directorio == nullptr) {
        return resultado;
    }

    struct dirent* entrada = nullptr;
    while ((entrada = readdir(directorio)) != nullptr) {
        if (entrada->d_name[0] == '.') {
            continue;
        }
        std::string nombre(entrada->d_name);
        if (nombre == Constantes::TEMA_POR_DEFECTO) {
            continue;
        }
        std::string rutaCompleta = std::string(Constantes::RUTA_SD_PACKS) + "/" + nombre;
        struct stat st{};
        if (stat(rutaCompleta.c_str(), &st) == 0 && S_ISDIR(st.st_mode)) {
            resultado.push_back(nombre);
        }
    }

    closedir(directorio);
    return resultado;
}

// ============================================================================
// OpcionesInicioPartida
// ============================================================================

int OpcionesInicioPartida::obtenerSegundosIniciales() const {
    switch (indiceRitmoTiempo) {
        case 0:  return -1;  // Sin reloj
        case 1:  return 180; // 3+2
        case 2:  return 300; // 5+0
        case 3:  return 600; // 10+0
        default: return 600;
    }
}

int OpcionesInicioPartida::obtenerIncrementoSegundos() const {
    return (indiceRitmoTiempo == 1) ? 2 : 0;
}

const char* OpcionesInicioPartida::obtenerEtiquetaRitmo() const {
    switch (indiceRitmoTiempo) {
        case 0:  return "Sin reloj";
        case 1:  return "3 + 2 min";
        case 2:  return "5 + 0 min";
        case 3:  return "10 + 0 min";
        default: return "10 + 0 min";
    }
}

// ============================================================================
// EscenasMenu
// ============================================================================

void EscenasMenu::reiniciarNavegacion() {
    mostrarAvisoProximamente_ = false;
    indiceFilaConfig_         = 0;
    indiceOpcionPausa_        = 0;
    indiceFilaAjustes_        = 0;
}

void EscenasMenu::prepararPantallaAjustes(const AjustesUsuario& ajustesActuales) {
    indiceFilaAjustes_ = 0;
    packsDisponibles_  = AjustesUsuario::escanearPacksEnSD();
    indicePackActual_  = 0;

    for (std::size_t i = 0; i < packsDisponibles_.size(); ++i) {
        if (packsDisponibles_[i] == ajustesActuales.nombreTema) {
            indicePackActual_ = static_cast<int>(i);
            break;
        }
    }
}

void EscenasMenu::dibujarTextoSimple(C2D_TextBuf buferTexto,
                                     float x,
                                     float y,
                                     float escala,
                                     uint32_t color,
                                     const char* texto,
                                     float profundidadZ) {
    if (buferTexto == nullptr || texto == nullptr || texto[0] == '\0') {
        return;
    }
    const float ix = std::floor(x);
    const float iy = std::floor(y);
    const float escalaLegible = (escala < 0.44f && escala >= 0.37f) ? 0.45f : escala;
    C2D_Text textoC2D{};
    C2D_TextParse(&textoC2D, buferTexto, texto);
    C2D_TextOptimize(&textoC2D);
    if (color != COLOR_TEXTO_OSCURO) {
        C2D_DrawText(&textoC2D, C2D_WithColor, ix + 1.0f, iy + 1.0f, profundidadZ - 0.002f,
                     escalaLegible, escalaLegible, COLOR_SOMBRA_TEXTO);
    }
    C2D_DrawText(&textoC2D, C2D_WithColor, ix, iy, profundidadZ, escalaLegible, escalaLegible, color);
}

void EscenasMenu::actualizarAnimacionFondo() {
    desplazamientoFondo_ += 0.15f;
    if (desplazamientoFondo_ >= 64.0f) {
        desplazamientoFondo_ -= 64.0f;
    }
    fasePulsoTitulo_ += 0.065f;
    if (fasePulsoTitulo_ >= 6.2831853f) {
        fasePulsoTitulo_ -= 6.2831853f;
    }
}

bool EscenasMenu::actualizarPantallaTitulo(const EstadoEntrada& entrada) {
    return entrada.botonConfirmar || entrada.botonSalir || entrada.toqueNuevo;
}

void EscenasMenu::dibujarPantallaTituloSuperior(C2D_TextBuf buferTexto,
                                                const GestorDeSprites& gestorSprites,
                                                bool esNew3DS) {
    dibujarFondoAjedrezAnimado(gestorSprites, 400.0f, 240.0f, true);

    // Logo oficial centrado con ligero flotado vertical
    const float flotadoY = std::sin(fasePulsoTitulo_) * 2.5f;
    if (gestorSprites.tieneHojaMenu()) {
        C2D_Image logo = gestorSprites.obtenerImagenMenu(IndiceSpriteMenu::CabeceraLogo);
        const float lw = (logo.subtex != nullptr && logo.subtex->width > 0) ? static_cast<float>(logo.subtex->width) : 256.0f;
        const float lh = (logo.subtex != nullptr && logo.subtex->height > 0) ? static_cast<float>(logo.subtex->height) : 96.0f;
        const float escalaLogo = std::min(320.0f / lw, 134.0f / lh);
        const float posX = std::floor((400.0f - lw * escalaLogo) * 0.5f);
        const float posY = std::floor(26.0f + flotadoY);
        C2D_DrawImageAt(logo, posX, posY, 0.45f, nullptr, escalaLogo, escalaLogo);
    } else {
        dibujarTextoSimple(buferTexto, 102.0f, 64.0f + flotadoY, 0.90f, COLOR_TEXTO_DORADO, "AJEDREZ 3DS", 0.60f);
    }

    // Cinta inferior elegante con edicion y hardware
    InterfazPantallas::dibujarTarjetaInfo(36.0f, 178.0f, 328.0f, 44.0f, 0.40f, gestorSprites);
    dibujarTextoSimple(buferTexto, 66.0f, 185.0f, 0.48f, COLOR_TEXTO_DORADO,
                       "Stockfish 11  |  Academia  |  Arcade  |  Online", 0.60f);
    dibujarTextoSimple(buferTexto, 108.0f, 203.0f, 0.42f, COLOR_TEXTO_SUAVE,
                       esNew3DS ? "v1.0  |  New Nintendo 3DS (60 FPS)" : "v1.0  |  Nintendo 3DS (60 FPS)", 0.60f);
}

void EscenasMenu::dibujarPantallaTituloInferior(C2D_TextBuf buferTexto,
                                                const GestorDeSprites& gestorSprites) {
    dibujarFondoAjedrezAnimado(gestorSprites, 320.0f, 240.0f, false);

    InterfazPantallas::dibujarTarjetaInfo(22.0f, 48.0f, 276.0f, 144.0f, 0.35f, gestorSprites);
    dibujarTextoSimple(buferTexto, 76.0f, 66.0f, 0.60f, COLOR_TEXTO_DORADO, "BIENVENIDO", 0.60f);
    InterfazPantallas::dibujarDivisorDorado(46.0f, 94.0f, 228.0f, 10.0f, 0.45f, gestorSprites);

    // Pulso suave de opacidad (alpha 115..255) en el aviso principal
    const float pulso = 0.5f + 0.5f * std::sin(fasePulsoTitulo_ * 1.4f);
    const uint8_t alphaPulso = static_cast<uint8_t>(115.0f + pulso * 140.0f);
    const uint32_t colorPulso = C2D_Color32(255, 244, 214, alphaPulso);

    dibujarTextoSimple(buferTexto, 36.0f, 118.0f, 0.54f, colorPulso,
                       "Pulsa A o START para continuar", 0.60f);
    dibujarTextoSimple(buferTexto, 64.0f, 152.0f, 0.44f, COLOR_TEXTO_SUAVE,
                       "o toca cualquier punto de la pantalla", 0.60f);
}

void EscenasMenu::dibujarFondoAjedrezAnimado(const GestorDeSprites& gestorSprites,
                                             float ancho,
                                             float alto,
                                             bool incluirSiluetasGigantes) {
    // CAPA 1: Mosaico del tablero a pantalla completa (100% sin franjas negras) con tinte oscuro y scroll diagonal
    constexpr float TAM_TILE = 32.0f;
    const float offsetDiag = std::fmod(desplazamientoFondo_, TAM_TILE * 2.0f);
    if (gestorSprites.estaCargado()) {
        C2D_Image tileClara  = gestorSprites.obtenerImagenCasilla(true);
        C2D_Image tileOscura = gestorSprites.obtenerImagenCasilla(false);
        const float escX = (tileClara.subtex != nullptr && tileClara.subtex->width > 0)
                               ? (TAM_TILE / static_cast<float>(tileClara.subtex->width))
                               : 1.0f;
        const float escY = (tileClara.subtex != nullptr && tileClara.subtex->height > 0)
                               ? (TAM_TILE / static_cast<float>(tileClara.subtex->height))
                               : 1.0f;
        C2D_ImageTint tinteOscuro{};
        C2D_PlainImageTint(&tinteOscuro, C2D_Color32(16, 20, 30, 255), 0.72f);

        int idxFila = 0;
        for (float y = -TAM_TILE * 2.0f + offsetDiag; y < alto + TAM_TILE; y += TAM_TILE, ++idxFila) {
            int idxCol = 0;
            for (float x = -TAM_TILE * 2.0f + offsetDiag; x < ancho + TAM_TILE; x += TAM_TILE, ++idxCol) {
                const bool esClara = ((idxFila + idxCol) & 1) == 0;
                C2D_DrawImageAt(esClara ? tileClara : tileOscura, x, y, 0.04f, &tinteOscuro, escX, escY);
            }
        }
    } else {
        C2D_DrawRectSolid(0.0f, 0.0f, 0.04f, ancho, alto, COLOR_FONDO_MENU);
    }

    // Velo uniforme oscuro para armonizar el contraste del mosaico
    C2D_DrawRectSolid(0.0f, 0.0f, 0.06f, ancho, alto, C2D_Color32(10, 12, 18, 120));

    // CAPA 2: Siluetas gigantes de piezas (Rey y Caballo) en lados de la pantalla superior (~15% opacidad)
    if (incluirSiluetasGigantes && gestorSprites.estaCargado()) {
        const float flotado = std::sin(fasePulsoTitulo_ * 0.7f) * 3.0f;
        C2D_Image rey     = gestorSprites.obtenerImagenPieza(TipoPieza::Rey, ColorPieza::Blancas);
        C2D_Image caballo = gestorSprites.obtenerImagenPieza(TipoPieza::Caballo, ColorPieza::Negras);

        C2D_ImageTint tinteSilueta{};
        C2D_Tint tintColor = {C2D_Color32(250, 214, 118, 42), 0.65f};
        for (int k = 0; k < 4; ++k) tinteSilueta.corners[k] = tintColor;

        if (rey.subtex != nullptr && rey.subtex->width > 0) {
            const float escRey = 128.0f / static_cast<float>(rey.subtex->width);
            C2D_DrawImageAt(rey, -14.0f, 36.0f + flotado, 0.12f, &tinteSilueta, escRey, escRey);
        }
        if (caballo.subtex != nullptr && caballo.subtex->width > 0) {
            const float escCab = 122.0f / static_cast<float>(caballo.subtex->width);
            C2D_DrawImageAt(caballo, ancho - 108.0f, 42.0f - flotado, 0.12f, &tinteSilueta, escCab, escCab);
        }
    }

    // CAPA 3: Particulas doradas animadas flotando y titilando alrededor del logo (cero heap)
    if (gestorSprites.tieneHojaParticulas()) {
        struct SemillaParticula {
            float xFrac;
            float yFrac;
            float velY;
            float fase;
            bool  esChispa;
            float escala;
        };
        static constexpr SemillaParticula SEMILLAS[16] = {
            {0.10f, 0.18f, 0.24f, 0.2f, true,  0.75f}, {0.22f, 0.72f, 0.18f, 1.4f, false, 0.85f},
            {0.31f, 0.30f, 0.28f, 2.5f, true,  0.65f}, {0.42f, 0.12f, 0.20f, 3.8f, true,  0.80f},
            {0.55f, 0.22f, 0.22f, 0.9f, false, 0.90f}, {0.68f, 0.15f, 0.26f, 2.1f, true,  0.75f},
            {0.79f, 0.34f, 0.19f, 4.4f, true,  0.85f}, {0.90f, 0.20f, 0.25f, 5.1f, false, 0.80f},
            {0.16f, 0.52f, 0.21f, 3.1f, false, 0.75f}, {0.27f, 0.86f, 0.23f, 0.6f, true,  0.70f},
            {0.48f, 0.62f, 0.17f, 1.9f, false, 0.85f}, {0.62f, 0.78f, 0.24f, 4.0f, true,  0.70f},
            {0.74f, 0.56f, 0.20f, 2.8f, false, 0.80f}, {0.86f, 0.74f, 0.27f, 5.5f, true,  0.75f},
            {0.06f, 0.82f, 0.19f, 1.1f, true,  0.65f}, {0.94f, 0.48f, 0.22f, 3.6f, false, 0.75f}
        };

        const int cantidad = incluirSiluetasGigantes ? 16 : 8;
        const float tiempo = static_cast<float>(osGetTime() % 60000ULL) * 0.001f;
        for (int i = 0; i < cantidad; ++i) {
            const auto& s = SEMILLAS[i];
            const float px = s.xFrac * ancho + std::sin(tiempo * 1.1f + s.fase) * 6.0f;
            float py = std::fmod(s.yFrac * alto - tiempo * s.velY * 26.0f, alto + 24.0f);
            if (py < -16.0f) py += (alto + 24.0f);

            const int frameCh = static_cast<int>((tiempo * 6.5f + s.fase * 2.0f)) % 6;
            const int framePo = static_cast<int>((tiempo * 4.0f + s.fase * 2.0f)) % 4;
            const IndiceSpriteParticula spr = s.esChispa
                ? static_cast<IndiceSpriteParticula>(static_cast<int>(IndiceSpriteParticula::Chispa0) + frameCh)
                : static_cast<IndiceSpriteParticula>(static_cast<int>(IndiceSpriteParticula::Polvo0) + framePo);

            const float titileo = 0.45f + 0.55f * (0.5f + 0.5f * std::sin(tiempo * 3.0f + s.fase));
            C2D_ImageTint tintePart{};
            C2D_AlphaImageTint(&tintePart, titileo);
            C2D_DrawImageAt(gestorSprites.obtenerImagenParticula(spr), px, py, 0.22f, &tintePart, s.escala, s.escala);
        }
    }

    // CAPA 4: Vineta suave en los 4 bordes para que logo y botones resalten con claridad
    const uint32_t vExt = C2D_Color32(6, 8, 12, 145);
    const uint32_t vInt = C2D_Color32(6, 8, 12,  72);
    C2D_DrawRectSolid(0.0f, 0.0f, 0.26f, ancho, 14.0f, vExt);
    C2D_DrawRectSolid(0.0f, 14.0f, 0.26f, ancho, 12.0f, vInt);
    C2D_DrawRectSolid(0.0f, alto - 14.0f, 0.26f, ancho, 14.0f, vExt);
    C2D_DrawRectSolid(0.0f, alto - 26.0f, 0.26f, ancho, 12.0f, vInt);
    C2D_DrawRectSolid(0.0f, 0.0f, 0.26f, 14.0f, alto, vExt);
    C2D_DrawRectSolid(14.0f, 0.0f, 0.26f, 14.0f, alto, vInt);
    C2D_DrawRectSolid(ancho - 14.0f, 0.0f, 0.26f, 14.0f, alto, vExt);
    C2D_DrawRectSolid(ancho - 28.0f, 0.0f, 0.26f, 14.0f, alto, vInt);
}

void EscenasMenu::dibujarFondoMaderaDesplazable(const GestorDeSprites& gestorSprites, float ancho, float alto) {
    if (!gestorSprites.tieneHojaMenu()) {
        C2D_DrawRectSolid(0.0f, 0.0f, 0.05f, ancho, alto, COLOR_FONDO_MENU);
        return;
    }

    C2D_Image tile = gestorSprites.obtenerImagenMenu(IndiceSpriteMenu::FondoMaderaTile);
    for (float y = -64.0f + desplazamientoFondo_; y < alto + 64.0f; y += 64.0f) {
        for (float x = -64.0f + desplazamientoFondo_; x < ancho + 64.0f; x += 64.0f) {
            C2D_DrawImageAt(tile, x, y, 0.05f);
        }
    }
    // Velo suave para mejorar el contraste de tarjetas y tipografia
    C2D_DrawRectSolid(0.0f, 0.0f, 0.10f, ancho, alto, COLOR_VELO_FONDO);
}

// ----------------------------------------------------------------------------
// 1. MENU_PRINCIPAL
// ----------------------------------------------------------------------------

AccionMenuPrincipal EscenasMenu::actualizarMenuPrincipal(const EstadoEntrada& entrada,
                                                         bool hayAutoguardado,
                                                         bool& reprodujoClic) {
    reprodujoClic = false;

    if (entrada.botonSalir) {
        return AccionMenuPrincipal::SalirAplicacion;
    }

    if (mostrarAvisoProximamente_) {
        const bool tocoVolver = entrada.toqueNuevo && puntoEnRect(entrada.posicionToqueX, entrada.posicionToqueY, 96.0f, 150.0f, 128.0f, 28.0f);
        if (tocoVolver || entrada.botonConfirmar || entrada.botonCancelar) {
            mostrarAvisoProximamente_ = false;
            reprodujoClic             = true;
        }
        return AccionMenuPrincipal::Ninguna;
    }

    // Boton tactil "Continuar partida" si existe autosave.json
    if (hayAutoguardado && entrada.toqueNuevo &&
        puntoEnRect(entrada.posicionToqueX, entrada.posicionToqueY, 12.0f, 6.0f, 296.0f, 24.0f)) {
        reprodujoClic = true;
        return AccionMenuPrincipal::ContinuarAutoguardado;
    }

    if (entrada.desplazamientoCursorX != 0) {
        int col = (indiceModoSeleccionado_ % 4) + entrada.desplazamientoCursorX;
        if (col < 0) col = 3;
        if (col > 3) col = 0;
        indiceModoSeleccionado_ = (indiceModoSeleccionado_ / 4) * 4 + col;
        reprodujoClic = true;
    }
    if (entrada.desplazamientoCursorY != 0) {
        int fila = (indiceModoSeleccionado_ / 4) + entrada.desplazamientoCursorY;
        if (fila < 0) fila = 1;
        if (fila > 1) fila = 0;
        indiceModoSeleccionado_ = fila * 4 + (indiceModoSeleccionado_ % 4);
        reprodujoClic = true;
    }

    bool activarSeleccion = entrada.botonConfirmar;
    if (entrada.toqueNuevo) {
        for (int i = 0; i < 8; ++i) {
            const float tx = 6.0f + (i % 4) * 78.0f;
            const float ty = 34.0f + (i / 4) * 98.0f;
            if (puntoEnRect(entrada.posicionToqueX, entrada.posicionToqueY, tx, ty, 74.0f, 92.0f)) {
                indiceModoSeleccionado_ = i;
                activarSeleccion        = true;
                break;
            }
        }
    }

    if (activarSeleccion) {
        reprodujoClic = true;
        if (indiceModoSeleccionado_ == 0) return AccionMenuPrincipal::AbrirConfigPassAndPlay;
        if (indiceModoSeleccionado_ == 1) return AccionMenuPrincipal::AbrirSelectorBot;
        if (indiceModoSeleccionado_ == 2) return AccionMenuPrincipal::AbrirEntrenador;
        if (indiceModoSeleccionado_ == 3) return AccionMenuPrincipal::AbrirPuzzles;
        if (indiceModoSeleccionado_ == 4) return AccionMenuPrincipal::AbrirArcade;
        if (indiceModoSeleccionado_ == 5) return AccionMenuPrincipal::AbrirConectividad;
        if (indiceModoSeleccionado_ == 6) return AccionMenuPrincipal::AbrirPersonalizar;
        if (indiceModoSeleccionado_ == 7) return AccionMenuPrincipal::AbrirAjustes;
        indiceModoProximamente_   = indiceModoSeleccionado_;
        mostrarAvisoProximamente_ = true;
    }

    return AccionMenuPrincipal::Ninguna;
}

void EscenasMenu::dibujarMenuPrincipalSuperior(C2D_TextBuf buferTexto,
                                               const GestorDeSprites& gestorSprites,
                                               bool esNew3DS,
                                               const std::string& /*tituloInicioPersonalizado*/) {
    dibujarFondoAjedrezAnimado(gestorSprites, 400.0f, 240.0f, true);

    // Logo principal grande y centrado ("Ajedrez for 3DS" integrado a 256x122 px, sin caja de texto debajo)
    if (gestorSprites.tieneHojaMenu()) {
        C2D_Image logo = gestorSprites.obtenerImagenMenu(IndiceSpriteMenu::CabeceraLogo);
        const float wLogo = (logo.subtex != nullptr) ? static_cast<float>(logo.subtex->width) : 256.0f;
        const float xLogo = std::floor((400.0f - wLogo) * 0.5f);
        C2D_DrawImageAt(logo, xLogo, 6.0f, 0.50f);
    }

    // Indicador discreto de hardware Old 3DS / New 3DS en la esquina superior derecha
    const char* hardware = esNew3DS ? "New 3DS" : "Old 3DS";
    C2D_DrawRectSolid(332.0f, 6.0f, 0.45f, 62.0f, 18.0f, COLOR_TARJETA);
    dibujarTextoSimple(buferTexto, 338.0f, 8.0f, 0.37f, COLOR_TEXTO_SUAVE, hardware, 0.60f);

    // Tarjeta de descripcion del modo actualmente resaltado (sub-tarjeta biselada 16-bit + word-wrap)
    const InfoModoMenu& modo = MODOS_MENU[indiceModoSeleccionado_];
    InterfazPantallas::dibujarTarjetaInfo(20.0f, 130.0f, 360.0f, 102.0f, 0.50f, gestorSprites);
    dibujarTextoSimple(buferTexto, 36.0f, 138.0f, 0.66f, COLOR_TEXTO_DORADO, modo.nombreCorto, 0.70f);
    InterfazPantallas::dibujarDivisorDorado(34.0f, 162.0f, 332.0f, 8.0f, 0.60f, gestorSprites);
    InterfazPantallas::dibujarTextoEnvuelto(buferTexto, 36.0f, 172.0f, 328.0f, 0.52f, COLOR_TEXTO_CREMA, modo.descripcion, 2, 18.0f, 0.70f);
    dibujarTextoSimple(buferTexto, 36.0f, 208.0f, 0.44f, COLOR_TEXTO_SUAVE,
                       "Toca un modo o D-Pad + A  |  START: Salir", 0.70f);
}

void EscenasMenu::dibujarMenuPrincipalInferior(C2D_TextBuf buferTexto,
                                               const GestorDeSprites& gestorSprites,
                                               bool hayAutoguardado) {
    dibujarFondoAjedrezAnimado(gestorSprites, 320.0f, 240.0f, false);

    if (hayAutoguardado) {
        InterfazPantallas::dibujarBotonTexturizado(8.0f, 4.0f, 304.0f, 26.0f, 0.40f, IndiceSpriteUiHud::UiBotonVerde, gestorSprites);
        dibujarTextoSimple(buferTexto, 44.0f, 8.0f, 0.50f, COLOR_TEXTO_CLARO, "Continuar partida guardada", 0.60f);
    } else {
        dibujarTextoSimple(buferTexto, 64.0f, 5.0f, 0.58f, COLOR_TEXTO_DORADO, "Selecciona un modo", 0.60f);
    }

    // Cuadricula tactil 4x2 optimizada: iconos nativos 48x48 px (escala 1:1) sobre tarjetas texturizadas
    for (int i = 0; i < 8; ++i) {
        const float tx = 6.0f + (i % 4) * 78.0f;
        const float ty = 34.0f + (i / 4) * 98.0f;
        const bool activo = (i == indiceModoSeleccionado_);

        InterfazPantallas::dibujarBotonTexturizado(
            tx, ty, 74.0f, 92.0f, 0.30f,
            activo ? IndiceSpriteUiHud::UiBotonActivo : IndiceSpriteUiHud::UiBotonOscuro,
            gestorSprites
        );

        if (gestorSprites.tieneHojaMenu()) {
            C2D_Image ico = gestorSprites.obtenerImagenMenu(MODOS_MENU[i].icono);
            const float wIco = (ico.subtex != nullptr) ? static_cast<float>(ico.subtex->width) : 48.0f;
            const float ix   = std::floor(tx + (74.0f - wIco) * 0.5f);
            C2D_DrawImageAt(ico, ix, ty + 8.0f, 0.45f);
        }
        dibujarTextoSimple(buferTexto, tx + 6.0f, ty + 64.0f, 0.42f,
                           activo ? COLOR_TEXTO_DORADO : COLOR_TEXTO_CLARO,
                           MODOS_MENU[i].nombreCorto, 0.55f);
    }

    // Modal nine-slice para modos de fases futuras
    if (mostrarAvisoProximamente_) {
        C2D_DrawRectSolid(0.0f, 0.0f, 0.80f, 320.0f, 240.0f, C2D_Color32(8, 10, 14, 175));
        InterfazPantallas::dibujarPanelNineSlice(24.0f, 44.0f, 272.0f, 152.0f, 0.85f, gestorSprites);
        InterfazPantallas::dibujarCajaInterior(34.0f, 54.0f, 252.0f, 132.0f, 0.87f);

        const InfoModoMenu& futuro = MODOS_MENU[indiceModoProximamente_];
        dibujarTextoSimple(buferTexto, 46.0f, 62.0f, 0.56f, COLOR_TEXTO_DORADO, futuro.nombreCorto, 0.90f);
        InterfazPantallas::dibujarTextoEnvuelto(buferTexto, 46.0f, 90.0f, 228.0f, 0.42f, COLOR_TEXTO_CREMA,
                                                futuro.faseFutura ? futuro.faseFutura : "Proximamente", 2, 16.0f, 0.90f);
        dibujarTextoSimple(buferTexto, 46.0f, 118.0f, 0.38f, COLOR_TEXTO_SUAVE,
                           "La arquitectura ya esta preparada.", 0.90f);

        C2D_DrawRectSolid(96.0f, 150.0f, 0.90f, 128.0f, 28.0f, COLOR_BOTON_OSCURO);
        dibujarContorno(96.0f, 150.0f, 128.0f, 28.0f, 2.0f, 0.92f, COLOR_BORDE_DORADO);
        dibujarTextoSimple(buferTexto, 138.0f, 156.0f, 0.46f, COLOR_TEXTO_CLARO, "Volver", 0.95f);
    }
}

// ----------------------------------------------------------------------------
// 2. CONFIG_PARTIDA (Pass & Play)
// ----------------------------------------------------------------------------

AccionConfigPartida EscenasMenu::actualizarConfigPartida(const EstadoEntrada& entrada,
                                                         OpcionesInicioPartida& opciones,
                                                         bool& reprodujoClic) {
    reprodujoClic = false;

    if (entrada.botonCancelar) {
        reprodujoClic = true;
        return AccionConfigPartida::VolverAlMenu;
    }

    if (entrada.desplazamientoCursorY != 0) {
        indiceFilaConfig_ = (indiceFilaConfig_ + entrada.desplazamientoCursorY + 5) % 5;
        reprodujoClic     = true;
    }

    if (entrada.desplazamientoCursorX != 0) {
        if (indiceFilaConfig_ == 0) {
            opciones.indiceRitmoTiempo = (opciones.indiceRitmoTiempo + entrada.desplazamientoCursorX + 4) % 4;
            reprodujoClic = true;
        } else if (indiceFilaConfig_ == 1) {
            opciones.modoTintaPermitido = !opciones.modoTintaPermitido;
            reprodujoClic = true;
        } else if (indiceFilaConfig_ == 2) {
            opciones.sonidoHabilitado = !opciones.sonidoHabilitado;
            reprodujoClic = true;
        }
    }

    if (entrada.toqueNuevo) {
        const uint16_t px = entrada.posicionToqueX;
        const uint16_t py = entrada.posicionToqueY;

        // 4 botones de ritmo de tiempo (y=58..84)
        for (int i = 0; i < 4; ++i) {
            const float bx = 28.0f + i * 67.0f;
            if (puntoEnRect(px, py, bx, 58.0f, 62.0f, 26.0f)) {
                opciones.indiceRitmoTiempo = i;
                indiceFilaConfig_          = 0;
                reprodujoClic              = true;
            }
        }
        // Toggle Modo Tinta (y=98..124)
        if (puntoEnRect(px, py, 28.0f, 98.0f, 264.0f, 26.0f)) {
            opciones.modoTintaPermitido = !opciones.modoTintaPermitido;
            indiceFilaConfig_           = 1;
            reprodujoClic               = true;
        }
        // Toggle Sonido (y=132..158)
        if (puntoEnRect(px, py, 28.0f, 132.0f, 264.0f, 26.0f)) {
            opciones.sonidoHabilitado = !opciones.sonidoHabilitado;
            indiceFilaConfig_         = 2;
            reprodujoClic             = true;
        }
        // Boton Volver (x=28..148, y=176..206) y Jugar (x=164..292, y=176..206)
        if (puntoEnRect(px, py, 28.0f, 176.0f, 120.0f, 30.0f)) {
            reprodujoClic = true;
            return AccionConfigPartida::VolverAlMenu;
        }
        if (puntoEnRect(px, py, 164.0f, 176.0f, 128.0f, 30.0f)) {
            reprodujoClic = true;
            return AccionConfigPartida::IniciarPartida;
        }
    }

    if (entrada.botonConfirmar) {
        reprodujoClic = true;
        if (indiceFilaConfig_ == 0) opciones.indiceRitmoTiempo = (opciones.indiceRitmoTiempo + 1) % 4;
        else if (indiceFilaConfig_ == 1) opciones.modoTintaPermitido = !opciones.modoTintaPermitido;
        else if (indiceFilaConfig_ == 2) opciones.sonidoHabilitado = !opciones.sonidoHabilitado;
        else if (indiceFilaConfig_ == 3) return AccionConfigPartida::IniciarPartida;
        else if (indiceFilaConfig_ == 4) return AccionConfigPartida::VolverAlMenu;
    }

    return AccionConfigPartida::Ninguna;
}

void EscenasMenu::dibujarConfigPartidaSuperior(C2D_TextBuf buferTexto,
                                               const GestorDeSprites& gestorSprites,
                                               const OpcionesInicioPartida& opciones) {
    InterfazPantallas::dibujarPanelSuperiorDecorado(0.0f, 0.0f, 400.0f, 240.0f, 0.20f, gestorSprites);

    // Cabecera ornamental con cinta dorada para el titulo
    InterfazPantallas::dibujarCabeceraTitulo(32.0f, 16.0f, 336.0f, 44.0f, 0.45f, gestorSprites);
    dibujarTextoSimple(buferTexto, 72.0f, 26.0f, 0.68f, COLOR_TEXTO_DORADO, "Pass & Play Local", 0.70f);

    // Sub-tarjeta biselada con descripcion y resumen en letra grande y clara
    InterfazPantallas::dibujarTarjetaInfo(26.0f, 70.0f, 348.0f, 148.0f, 0.45f, gestorSprites);
    InterfazPantallas::dibujarTextoEnvuelto(buferTexto, 42.0f, 80.0f, 316.0f, 0.52f, COLOR_TEXTO_CREMA,
                                            "Dos jugadores en la misma Nintendo 3DS.", 1, 20.0f, 0.70f);
    InterfazPantallas::dibujarDivisorDorado(42.0f, 104.0f, 316.0f, 10.0f, 0.55f, gestorSprites);

    char resumen[96];
    std::snprintf(resumen, sizeof(resumen), "Ritmo: %s", opciones.obtenerEtiquetaRitmo());
    dibujarTextoSimple(buferTexto, 42.0f, 120.0f, 0.56f, COLOR_TEXTO_DORADO, resumen, 0.70f);

    dibujarTextoSimple(buferTexto, 42.0f, 150.0f, 0.54f, COLOR_TEXTO_CREMA,
                       opciones.modoTintaPermitido ? "Notas de tinta: Habilitadas" : "Notas de tinta: Desactivadas", 0.70f);
    dibujarTextoSimple(buferTexto, 42.0f, 180.0f, 0.54f, COLOR_TEXTO_CREMA,
                       opciones.sonidoHabilitado ? "Audio de partida: Activado" : "Audio de partida: Silenciado", 0.70f);
}

void EscenasMenu::dibujarConfigPartidaInferior(C2D_TextBuf buferTexto,
                                               const GestorDeSprites& gestorSprites,
                                               const OpcionesInicioPartida& opciones) {
    dibujarFondoMaderaDesplazable(gestorSprites, 320.0f, 240.0f);
    InterfazPantallas::dibujarPanelNineSlice(14.0f, 14.0f, 292.0f, 212.0f, 0.35f, gestorSprites);

    dibujarTextoSimple(buferTexto, 28.0f, 26.0f, 0.56f, COLOR_TEXTO_DORADO, "Control de tiempo:", 0.55f);

    const char* ritmos[4] = {"Libre", "3+2", "5+0", "10+0"};
    for (int i = 0; i < 4; ++i) {
        const float bx = 28.0f + i * 67.0f;
        const bool activo = (opciones.indiceRitmoTiempo == i);
        InterfazPantallas::dibujarBotonTexturizado(
            bx, 58.0f, 62.0f, 26.0f, 0.50f,
            activo ? IndiceSpriteUiHud::UiBotonActivo : IndiceSpriteUiHud::UiBotonOscuro,
            gestorSprites
        );
        dibujarTextoSimple(buferTexto, bx + 10.0f, 63.0f, 0.48f, COLOR_TEXTO_CLARO, ritmos[i], 0.65f);
    }

    // Fila Modo Tinta (texturizada)
    InterfazPantallas::dibujarBotonTexturizado(
        28.0f, 98.0f, 264.0f, 26.0f, 0.50f,
        (indiceFilaConfig_ == 1) ? IndiceSpriteUiHud::UiBotonActivo : IndiceSpriteUiHud::UiBotonOscuro,
        gestorSprites
    );
    dibujarTextoSimple(buferTexto, 40.0f, 103.0f, 0.50f, COLOR_TEXTO_CLARO,
                       opciones.modoTintaPermitido ? "Modo Tinta (Stylus/L): SI" : "Modo Tinta (Stylus/L): NO", 0.65f);

    // Fila Sonido (texturizada)
    InterfazPantallas::dibujarBotonTexturizado(
        28.0f, 132.0f, 264.0f, 26.0f, 0.50f,
        (indiceFilaConfig_ == 2) ? IndiceSpriteUiHud::UiBotonActivo : IndiceSpriteUiHud::UiBotonOscuro,
        gestorSprites
    );
    dibujarTextoSimple(buferTexto, 40.0f, 137.0f, 0.50f, COLOR_TEXTO_CLARO,
                       opciones.sonidoHabilitado ? "Sonido (Musica/SFX): SI" : "Sonido (Musica/SFX): NO", 0.65f);

    // Botones Volver y Jugar (texturizados)
    InterfazPantallas::dibujarBotonTexturizado(
        28.0f, 176.0f, 120.0f, 30.0f, 0.50f,
        (indiceFilaConfig_ == 4) ? IndiceSpriteUiHud::UiBotonActivo : IndiceSpriteUiHud::UiBotonOscuro,
        gestorSprites
    );
    dibujarTextoSimple(buferTexto, 62.0f, 182.0f, 0.52f, COLOR_TEXTO_CLARO, "Volver", 0.65f);

    InterfazPantallas::dibujarBotonTexturizado(164.0f, 176.0f, 128.0f, 30.0f, 0.50f,
                                               IndiceSpriteUiHud::UiBotonVerde, gestorSprites);
    if (indiceFilaConfig_ == 3) {
        dibujarContorno(164.0f, 176.0f, 128.0f, 30.0f, 2.0f, 0.55f, COLOR_BORDE_DORADO);
    }
    dibujarTextoSimple(buferTexto, 202.0f, 182.0f, 0.54f, COLOR_TEXTO_CLARO, "Jugar", 0.65f);
}

// ----------------------------------------------------------------------------
// 3. PAUSA (overlay nine-slice sobre la partida)
// ----------------------------------------------------------------------------

AccionMenuPausa EscenasMenu::actualizarPausa(const EstadoEntrada& entrada,
                                             bool& reprodujoClic,
                                             bool mostrarManualArcade,
                                             const ContextoPausaLichess& ctxLichess) {
    reprodujoClic = false;

    if (entrada.botonCancelar || entrada.botonSalir) {
        reprodujoClic = true;
        return AccionMenuPausa::Reanudar;
    }

    if (ctxLichess.activo) {
        if (entrada.desplazamientoCursorY != 0) {
            indiceOpcionPausa_ = (indiceOpcionPausa_ + entrada.desplazamientoCursorY + 5) % 5;
            reprodujoClic      = true;
        }
        if (entrada.toqueNuevo) {
            const uint16_t px = entrada.posicionToqueX;
            const uint16_t py = entrada.posicionToqueY;
            // Fila 0: Reanudar (y=42..66)
            if (puntoEnRect(px, py, 44.0f, 42.0f, 232.0f, 24.0f)) {
                reprodujoClic = true;
                return AccionMenuPausa::Reanudar;
            }
            // Fila 1: Tablas (y=70..94)
            if (ctxLichess.rivalOfrecioTablas) {
                if (puntoEnRect(px, py, 44.0f, 70.0f, 128.0f, 24.0f)) {
                    reprodujoClic = true;
                    return AccionMenuPausa::ReiniciarPartida; // Aceptar tablas (/draw/yes)
                }
                if (puntoEnRect(px, py, 178.0f, 70.0f, 98.0f, 24.0f)) {
                    reprodujoClic = true;
                    return AccionMenuPausa::RechazarTablasLichess;
                }
            } else if (puntoEnRect(px, py, 44.0f, 70.0f, 232.0f, 24.0f)) {
                reprodujoClic = true;
                return AccionMenuPausa::ReiniciarPartida; // Ofrecer tablas (/draw/yes)
            }
            // Fila 2: Abortar (<=2 jugadas) o Rendirse (y=98..122)
            if (puntoEnRect(px, py, 44.0f, 98.0f, 232.0f, 24.0f)) {
                reprodujoClic = true;
                return ctxLichess.puedeAbortar ? AccionMenuPausa::AbortarPartidaLichess
                                               : AccionMenuPausa::SalirAlMenu;
            }
            // Fila 3: Reclamar victoria (si rival desconectado) o Ajustes (y=126..150)
            if (puntoEnRect(px, py, 44.0f, 126.0f, 232.0f, 24.0f)) {
                reprodujoClic = true;
                return ctxLichess.rivalDesconectado ? AccionMenuPausa::ReclamarVictoriaLichess
                                                    : AccionMenuPausa::AbrirAjustes;
            }
            // Fila 4: Chat rapido (y=162..186): 3 botones
            if (puntoEnRect(px, py, 34.0f, 162.0f, 82.0f, 24.0f)) {
                reprodujoClic = true;
                return AccionMenuPausa::ChatBuenaSuerte;
            }
            if (puntoEnRect(px, py, 119.0f, 162.0f, 82.0f, 24.0f)) {
                reprodujoClic = true;
                return AccionMenuPausa::ChatBuenaPartida;
            }
            if (puntoEnRect(px, py, 204.0f, 162.0f, 82.0f, 24.0f)) {
                reprodujoClic = true;
                return AccionMenuPausa::ChatGracias;
            }
            // Fila 5: Salir al Menu (y=192..214)
            if (puntoEnRect(px, py, 96.0f, 192.0f, 128.0f, 22.0f)) {
                reprodujoClic = true;
                return AccionMenuPausa::SalirAlMenu;
            }
        }
        if (entrada.botonConfirmar) {
            reprodujoClic = true;
            if (indiceOpcionPausa_ == 0) return AccionMenuPausa::Reanudar;
            if (indiceOpcionPausa_ == 1) return AccionMenuPausa::ReiniciarPartida;
            if (indiceOpcionPausa_ == 2) return ctxLichess.puedeAbortar ? AccionMenuPausa::AbortarPartidaLichess
                                                                        : AccionMenuPausa::SalirAlMenu;
            if (indiceOpcionPausa_ == 3) return ctxLichess.rivalDesconectado ? AccionMenuPausa::ReclamarVictoriaLichess
                                                                             : AccionMenuPausa::AbrirAjustes;
            return AccionMenuPausa::SalirAlMenu;
        }
        return AccionMenuPausa::Ninguna;
    }

    // Atajo [X] para abrir el mini-manual Arcade desde Pausa
    if (mostrarManualArcade && entrada.botonAlternarInsignias) {
        reprodujoClic = true;
        return AccionMenuPausa::AbrirManualArcade;
    }

    if (entrada.desplazamientoCursorY != 0) {
        indiceOpcionPausa_ = (indiceOpcionPausa_ + entrada.desplazamientoCursorY + 5) % 5;
        reprodujoClic      = true;
    }

    constexpr AccionMenuPausa ACCIONES[5] = {
        AccionMenuPausa::Reanudar,
        AccionMenuPausa::ReiniciarPartida,
        AccionMenuPausa::GuardarPGN,
        AccionMenuPausa::AbrirAjustes,
        AccionMenuPausa::SalirAlMenu
    };

    if (entrada.toqueNuevo) {
        if (mostrarManualArcade &&
            puntoEnRect(entrada.posicionToqueX, entrada.posicionToqueY, 180.0f, 30.0f, 96.0f, 24.0f)) {
            reprodujoClic = true;
            return AccionMenuPausa::AbrirManualArcade;
        }
        for (int i = 0; i < 5; ++i) {
            const float by = 64.0f + i * 28.0f;
            if (puntoEnRect(entrada.posicionToqueX, entrada.posicionToqueY, 64.0f, by, 192.0f, 24.0f)) {
                indiceOpcionPausa_ = i;
                reprodujoClic      = true;
                return ACCIONES[i];
            }
        }
    }

    if (entrada.botonConfirmar) {
        reprodujoClic = true;
        return ACCIONES[indiceOpcionPausa_];
    }

    return AccionMenuPausa::Ninguna;
}

void EscenasMenu::dibujarOverlayPausa(C2D_TextBuf buferTexto,
                                      const GestorDeSprites& gestorSprites,
                                      bool esPartidaEnLinea,
                                      bool mostrarManualArcade,
                                      const ContextoPausaLichess& ctxLichess) {
    C2D_DrawRectSolid(0.0f, 0.0f, 0.90f, 320.0f, 240.0f, C2D_Color32(10, 12, 16, 175));

    if (ctxLichess.activo) {
        InterfazPantallas::dibujarPanelNineSlice(24.0f, 12.0f, 272.0f, 214.0f, 0.92f, gestorSprites);
        dibujarTextoSimple(buferTexto, 82.0f, 19.0f, 0.52f, COLOR_TEXTO_DORADO, "LICHESS - PAUSA", 0.95f);

        // Fila 0: Reanudar
        InterfazPantallas::dibujarBotonTexturizado(44.0f, 42.0f, 232.0f, 24.0f, 0.94f,
            (indiceOpcionPausa_ == 0) ? IndiceSpriteUiHud::UiBotonActivo : IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
        dibujarTextoSimple(buferTexto, 122.0f, 46.0f, 0.44f, COLOR_TEXTO_CLARO, "Reanudar", 0.98f);

        // Fila 1: Ofrecer / Aceptar / Rechazar tablas
        if (ctxLichess.rivalOfrecioTablas) {
            InterfazPantallas::dibujarBotonTexturizado(44.0f, 70.0f, 128.0f, 24.0f, 0.94f, IndiceSpriteUiHud::UiBotonVerde, gestorSprites);
            dibujarTextoSimple(buferTexto, 54.0f, 74.0f, 0.41f, COLOR_TEXTO_CREMA, "Aceptar tablas", 0.98f);

            InterfazPantallas::dibujarBotonTexturizado(178.0f, 70.0f, 98.0f, 24.0f, 0.94f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
            dibujarTextoSimple(buferTexto, 192.0f, 74.0f, 0.41f, COLOR_TEXTO_CLARO, "Rechazar", 0.98f);
        } else {
            InterfazPantallas::dibujarBotonTexturizado(44.0f, 70.0f, 232.0f, 24.0f, 0.94f,
                (indiceOpcionPausa_ == 1) ? IndiceSpriteUiHud::UiBotonActivo : IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
            dibujarTextoSimple(buferTexto, 96.0f, 74.0f, 0.44f, COLOR_TEXTO_CLARO, "Ofrecer tablas", 0.98f);
        }

        // Fila 2: Abortar (<=2 jugadas) o Rendirse
        InterfazPantallas::dibujarBotonTexturizado(44.0f, 98.0f, 232.0f, 24.0f, 0.94f,
            (indiceOpcionPausa_ == 2) ? IndiceSpriteUiHud::UiBotonActivo : IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
        dibujarTextoSimple(buferTexto, ctxLichess.puedeAbortar ? 92.0f : 122.0f, 102.0f, 0.44f, COLOR_TEXTO_CLARO,
                           ctxLichess.puedeAbortar ? "Abortar partida" : "Rendirse", 0.98f);

        // Fila 3: Reclamar victoria (opponentGone) o Ajustes
        InterfazPantallas::dibujarBotonTexturizado(44.0f, 126.0f, 232.0f, 24.0f, 0.94f,
            ctxLichess.rivalDesconectado ? IndiceSpriteUiHud::UiBotonVerde
                                         : ((indiceOpcionPausa_ == 3) ? IndiceSpriteUiHud::UiBotonActivo : IndiceSpriteUiHud::UiBotonOscuro),
            gestorSprites);
        dibujarTextoSimple(buferTexto, 84.0f, 130.0f, 0.43f, COLOR_TEXTO_CREMA,
                           ctxLichess.rivalDesconectado ? "Reclamar victoria!" : "Ajustes de volumen", 0.98f);

        // Fila 4: Chat rapido (room=player)
        dibujarTextoSimple(buferTexto, 114.0f, 151.0f, 0.36f, COLOR_TEXTO_DORADO, "Chat rapido:", 0.98f);
        InterfazPantallas::dibujarBotonTexturizado(34.0f, 162.0f, 82.0f, 24.0f, 0.94f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
        dibujarTextoSimple(buferTexto, 39.0f, 167.0f, 0.36f, COLOR_TEXTO_CLARO, "Buena suerte!", 0.98f);

        InterfazPantallas::dibujarBotonTexturizado(119.0f, 162.0f, 82.0f, 24.0f, 0.94f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
        dibujarTextoSimple(buferTexto, 124.0f, 167.0f, 0.36f, COLOR_TEXTO_CLARO, "Buena partida!", 0.98f);

        InterfazPantallas::dibujarBotonTexturizado(204.0f, 162.0f, 82.0f, 24.0f, 0.94f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
        dibujarTextoSimple(buferTexto, 222.0f, 167.0f, 0.38f, COLOR_TEXTO_CLARO, "Gracias", 0.98f);

        // Fila 5: Salir al Menu
        InterfazPantallas::dibujarBotonTexturizado(96.0f, 192.0f, 128.0f, 22.0f, 0.94f,
            (indiceOpcionPausa_ == 4) ? IndiceSpriteUiHud::UiBotonActivo : IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
        dibujarTextoSimple(buferTexto, 116.0f, 196.0f, 0.40f, COLOR_TEXTO_CLARO, "Salir al Menu", 0.98f);
        return;
    }

    InterfazPantallas::dibujarPanelNineSlice(36.0f, 24.0f, 248.0f, 192.0f, 0.92f, gestorSprites);

    dibujarTextoSimple(buferTexto, mostrarManualArcade ? 66.0f : 128.0f, 34.0f, 0.58f,
                       COLOR_TEXTO_DORADO, "PAUSA", 0.95f);

    if (mostrarManualArcade) {
        InterfazPantallas::dibujarBotonTexturizado(180.0f, 30.0f, 96.0f, 24.0f, 0.94f,
                                                   IndiceSpriteUiHud::UiBotonActivo, gestorSprites);
        dibujarTextoSimple(buferTexto, 186.0f, 34.0f, 0.40f, COLOR_TEXTO_DORADO, "? Como jugar", 0.98f);
    }

    const char* etiquetas[5] = {
        "Reanudar",
        esPartidaEnLinea ? "Ofrecer/Aceptar tablas" : "Reiniciar partida",
        "Guardar PGN",
        "Ajustes de volumen",
        esPartidaEnLinea ? "Rendirse" : "Salir al Menu"
    };

    for (int i = 0; i < 5; ++i) {
        const float by    = 64.0f + i * 28.0f;
        const bool activo = (i == indiceOpcionPausa_);
        InterfazPantallas::dibujarBotonTexturizado(
            64.0f, by, 192.0f, 24.0f, 0.94f,
            activo ? IndiceSpriteUiHud::UiBotonActivo : IndiceSpriteUiHud::UiBotonOscuro,
            gestorSprites
        );
        dibujarTextoSimple(buferTexto, 82.0f, by + 4.0f, 0.44f, COLOR_TEXTO_CLARO, etiquetas[i], 0.98f);
    }
}

// ----------------------------------------------------------------------------
// 4. AJUSTES (Volumen Musica/SFX + Packs SD + Estado DSP)
// ----------------------------------------------------------------------------

AccionPantallaAjustes EscenasMenu::actualizarAjustes(const EstadoEntrada& entrada,
                                                     AjustesUsuario& ajustes,
                                                     bool& reprodujoClic) {
    reprodujoClic = false;

    if (entrada.botonCancelar) {
        reprodujoClic = true;
        return AccionPantallaAjustes::GuardarYVolver;
    }

    if (entrada.desplazamientoCursorY != 0) {
        indiceFilaAjustes_ = (indiceFilaAjustes_ + entrada.desplazamientoCursorY + 4) % 4;
        reprodujoClic      = true;
    }

    auto cambiarMusica = [&](int delta) -> AccionPantallaAjustes {
        ajustes.volumenMusicaPorcentaje += delta;
        if (ajustes.volumenMusicaPorcentaje < 0) ajustes.volumenMusicaPorcentaje = 0;
        if (ajustes.volumenMusicaPorcentaje > 100) ajustes.volumenMusicaPorcentaje = 100;
        reprodujoClic = true;
        return AccionPantallaAjustes::CambioVolumen;
    };

    auto cambiarEfectos = [&](int delta) -> AccionPantallaAjustes {
        ajustes.volumenEfectosPorcentaje += delta;
        if (ajustes.volumenEfectosPorcentaje < 0) ajustes.volumenEfectosPorcentaje = 0;
        if (ajustes.volumenEfectosPorcentaje > 100) ajustes.volumenEfectosPorcentaje = 100;
        reprodujoClic = true;
        return AccionPantallaAjustes::CambioVolumen;
    };

    auto cambiarPack = [&](int delta) -> AccionPantallaAjustes {
        if (packsDisponibles_.size() <= 1) {
            return AccionPantallaAjustes::Ninguna;
        }
        const int total   = static_cast<int>(packsDisponibles_.size());
        indicePackActual_ = (indicePackActual_ + delta + total) % total;
        ajustes.nombreTema = packsDisponibles_[static_cast<std::size_t>(indicePackActual_)];
        reprodujoClic      = true;
        return AccionPantallaAjustes::CambioTema;
    };

    if (entrada.desplazamientoCursorX != 0) {
        if (indiceFilaAjustes_ == 0) return cambiarMusica(entrada.desplazamientoCursorX * 10);
        if (indiceFilaAjustes_ == 1) return cambiarEfectos(entrada.desplazamientoCursorX * 10);
        if (indiceFilaAjustes_ == 2) return cambiarPack(entrada.desplazamientoCursorX);
    }

    if (entrada.toqueNuevo) {
        const uint16_t px = entrada.posicionToqueX;
        const uint16_t py = entrada.posicionToqueY;

        // Musica: botones [-] (x=28..56) y [+] (x=264..292) en y=54..80
        if (puntoEnRect(px, py, 28.0f, 54.0f, 28.0f, 26.0f))  { indiceFilaAjustes_ = 0; return cambiarMusica(-10); }
        if (puntoEnRect(px, py, 264.0f, 54.0f, 28.0f, 26.0f)) { indiceFilaAjustes_ = 0; return cambiarMusica(10); }

        // SFX: botones [-] y [+] en y=98..124
        if (puntoEnRect(px, py, 28.0f, 98.0f, 28.0f, 26.0f))  { indiceFilaAjustes_ = 1; return cambiarEfectos(-10); }
        if (puntoEnRect(px, py, 264.0f, 98.0f, 28.0f, 26.0f)) { indiceFilaAjustes_ = 1; return cambiarEfectos(10); }

        // Pack SD: botones [<] y [>] en y=142..168
        if (puntoEnRect(px, py, 28.0f, 142.0f, 28.0f, 26.0f))  { indiceFilaAjustes_ = 2; return cambiarPack(-1); }
        if (puntoEnRect(px, py, 264.0f, 142.0f, 28.0f, 26.0f)) { indiceFilaAjustes_ = 2; return cambiarPack(1); }

        // Guardar y Volver (y=184..212)
        if (puntoEnRect(px, py, 74.0f, 184.0f, 172.0f, 28.0f)) {
            reprodujoClic = true;
            return AccionPantallaAjustes::GuardarYVolver;
        }
    }

    if (entrada.botonConfirmar && indiceFilaAjustes_ == 3) {
        reprodujoClic = true;
        return AccionPantallaAjustes::GuardarYVolver;
    }

    return AccionPantallaAjustes::Ninguna;
}

void EscenasMenu::dibujarAjustesSuperior(C2D_TextBuf buferTexto,
                                         const GestorDeSprites& gestorSprites,
                                         const AjustesUsuario& ajustes,
                                         bool dspDisponible) {
    InterfazPantallas::dibujarPanelSuperiorDecorado(0.0f, 0.0f, 400.0f, 240.0f, 0.20f, gestorSprites);

    // Cabecera ornamental con titulo grande
    InterfazPantallas::dibujarCabeceraTitulo(32.0f, 14.0f, 336.0f, 42.0f, 0.45f, gestorSprites);
    dibujarTextoSimple(buferTexto, 66.0f, 23.0f, 0.68f, COLOR_TEXTO_DORADO, "Ajustes del Sistema", 0.70f);

    // Sub-tarjeta biselada de estado de audio y packs SD
    InterfazPantallas::dibujarTarjetaInfo(24.0f, 64.0f, 352.0f, 156.0f, 0.45f, gestorSprites);

    // Estado real del DSP en barra destacada
    InterfazPantallas::dibujarBotonTexturizado(
        38.0f, 76.0f, 324.0f, 30.0f, 0.55f,
        dspDisponible ? IndiceSpriteUiHud::UiBotonVerde : IndiceSpriteUiHud::UiBotonOscuro,
        gestorSprites
    );
    if (dspDisponible) {
        dibujarTextoSimple(buferTexto, 52.0f, 82.0f, 0.52f, COLOR_TEXTO_CLARO,
                           "Audio ndsp: ACTIVO (6 canales)", 0.70f);
    } else {
        dibujarTextoSimple(buferTexto, 52.0f, 82.0f, 0.50f, COLOR_TEXTO_ALERTA,
                           "Sin dspfirm.cdc (modo silencio)", 0.70f);
    }

    char lineaTema[128];
    std::snprintf(lineaTema, sizeof(lineaTema), "Pack activo: %s", ajustes.nombreTema.c_str());
    dibujarTextoSimple(buferTexto, 40.0f, 114.0f, 0.54f, COLOR_TEXTO_DORADO, lineaTema, 0.70f);

    InterfazPantallas::dibujarDivisorDorado(40.0f, 138.0f, 320.0f, 10.0f, 0.55f, gestorSprites);

    InterfazPantallas::dibujarTextoEnvuelto(buferTexto, 40.0f, 152.0f, 320.0f, 0.48f, COLOR_TEXTO_CREMA,
                                            "Packs SD: sdmc:/3ds/chess_3ds/packs/", 2, 18.0f, 0.70f);
    InterfazPantallas::dibujarTextoEnvuelto(buferTexto, 40.0f, 188.0f, 320.0f, 0.46f, COLOR_TEXTO_SUAVE,
                                            "Config: sdmc:/3ds/chess_3ds/ajustes.cfg", 1, 16.0f, 0.70f);
}

void EscenasMenu::dibujarAjustesInferior(C2D_TextBuf buferTexto,
                                         const GestorDeSprites& gestorSprites,
                                         const AjustesUsuario& ajustes) {
    dibujarFondoMaderaDesplazable(gestorSprites, 320.0f, 240.0f);
    InterfazPantallas::dibujarPanelNineSlice(14.0f, 14.0f, 292.0f, 212.0f, 0.35f, gestorSprites);

    auto dibujarBarraVolumen = [&](float y, const char* etiqueta, int porcentaje, bool seleccionado) {
        char texto[48];
        std::snprintf(texto, sizeof(texto), "%s: %d%%", etiqueta, porcentaje);
        dibujarTextoSimple(buferTexto, 28.0f, y - 20.0f, 0.50f, COLOR_TEXTO_CREMA, texto, 0.60f);

        InterfazPantallas::dibujarBotonTexturizado(28.0f, y, 28.0f, 26.0f, 0.50f, IndiceSpriteUiHud::UiCtrlMenos, gestorSprites);
        InterfazPantallas::dibujarBotonTexturizado(264.0f, y, 28.0f, 26.0f, 0.50f, IndiceSpriteUiHud::UiCtrlMas, gestorSprites);

        InterfazPantallas::dibujarBarraProgresoTexturizada(
            62.0f, y + 4.0f, 196.0f, 18.0f,
            static_cast<float>(porcentaje) / 100.0f,
            0.50f, gestorSprites
        );
        if (seleccionado) {
            dibujarContorno(60.0f, y + 2.0f, 200.0f, 22.0f, 2.0f, 0.60f, COLOR_BORDE_DORADO);
        }
    };

    dibujarBarraVolumen(54.0f, "Volumen Musica", ajustes.volumenMusicaPorcentaje, indiceFilaAjustes_ == 0);
    dibujarBarraVolumen(98.0f, "Volumen SFX",    ajustes.volumenEfectosPorcentaje, indiceFilaAjustes_ == 1);

    // Selector de pack en SD (flechas texturizadas < y >)
    dibujarTextoSimple(buferTexto, 28.0f, 124.0f, 0.48f, COLOR_TEXTO_CREMA, "Pack de recursos (SD):", 0.60f);
    InterfazPantallas::dibujarBotonTexturizado(28.0f, 142.0f, 28.0f, 26.0f, 0.50f, IndiceSpriteUiHud::UiCtrlIzq, gestorSprites);
    InterfazPantallas::dibujarBotonTexturizado(264.0f, 142.0f, 28.0f, 26.0f, 0.50f, IndiceSpriteUiHud::UiCtrlDer, gestorSprites);

    InterfazPantallas::dibujarBotonTexturizado(
        62.0f, 142.0f, 196.0f, 26.0f, 0.50f,
        (indiceFilaAjustes_ == 2) ? IndiceSpriteUiHud::UiBotonActivo : IndiceSpriteUiHud::UiBotonOscuro,
        gestorSprites
    );
    dibujarTextoSimple(buferTexto, 72.0f, 147.0f, 0.50f, COLOR_TEXTO_CLARO, ajustes.nombreTema.c_str(), 0.65f);

    // Boton Guardar y Volver (verde esmeralda texturizado)
    InterfazPantallas::dibujarBotonTexturizado(74.0f, 184.0f, 172.0f, 28.0f, 0.50f, IndiceSpriteUiHud::UiBotonVerde, gestorSprites);
    if (indiceFilaAjustes_ == 3) {
        dibujarContorno(74.0f, 184.0f, 172.0f, 28.0f, 2.0f, 0.55f, COLOR_BORDE_DORADO);
    }
    dibujarTextoSimple(buferTexto, 96.0f, 189.0f, 0.52f, COLOR_TEXTO_CLARO, "Guardar y Volver", 0.65f);
}

} // namespace Ajedrez3DS
