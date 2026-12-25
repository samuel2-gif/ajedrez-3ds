#include "interfaz/EscenasConectividad.hpp"

#include "graficos/InterfazPantallas.hpp"

#include <3ds.h>
#include <cmath>
#include <cstdio>

namespace Ajedrez3DS {

namespace {

const uint32_t COLOR_FONDO          = C2D_Color32( 22,  25,  33, 255);
const uint32_t COLOR_TARJETA        = C2D_Color32( 46,  34,  24, 240);
const uint32_t COLOR_TARJETA_ACTIVA = C2D_Color32(118,  78,  38, 255);
const uint32_t COLOR_BOTON_OSCURO   = C2D_Color32( 66,  44,  28, 245);
const uint32_t COLOR_BOTON_VERDE    = C2D_Color32( 54, 128,  66, 255);
const uint32_t COLOR_BORDE_DORADO   = C2D_Color32(250, 214, 104, 255);
const uint32_t COLOR_TEXTO_CLARO    = C2D_Color32(246, 242, 232, 255);
const uint32_t COLOR_TEXTO_SUAVE    = C2D_Color32(198, 192, 178, 255);
const uint32_t COLOR_TEXTO_DORADO   = C2D_Color32(250, 212, 102, 255);
const uint32_t COLOR_TEXTO_OSCURO   = C2D_Color32( 46,  28,  16, 255);
const uint32_t COLOR_TEXTO_CREMA    = C2D_Color32(255, 248, 235, 255);
const uint32_t COLOR_FONDO_INTERIOR = C2D_Color32( 24,  15,  10, 215);
const uint32_t COLOR_SOMBRA_TEXTO   = C2D_Color32(  0,   0,   0, 192); // 0xC0000000 sombra paralela 1 px
const uint32_t COLOR_TEXTO_EXITO    = C2D_Color32(116, 226, 134, 255);

bool enRect(uint16_t px, uint16_t py, float x, float y, float w, float h) {
    return px >= x && px <= (x + w) && py >= y && py <= (y + h);
}

void dibujarMarco(float x, float y, float w, float h, float g, float z, uint32_t color) {
    C2D_DrawRectSolid(x, y, z, w, g, color);
    C2D_DrawRectSolid(x, y + h - g, z, w, g, color);
    C2D_DrawRectSolid(x, y, z, g, h, color);
    C2D_DrawRectSolid(x + w - g, y, z, g, h, color);
}

} // namespace

void EscenasConectividad::dibujarTextoSimple(C2D_TextBuf buferTexto,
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

void EscenasConectividad::preparar(OponenteLichess& /*lichess*/,
                                   GestorStreetPass& /*streetPass*/,
                                   GestorQR& gestorQr,
                                   const GestorDeProgreso& /*progreso*/) {
    subpantalla_        = SubpantallaConectividad::HubPrincipal;
    indiceHub_          = 0;
    indiceRitmoLichess_ = 0;
    tarjetasStreetPass_ = GestorStreetPass::cargarTarjetasRecibidas();
    indiceTarjetaSP_    = 0;

    // Generar QR por defecto con un reto clasico de mate
    gestorQr.generarRetoQR("6k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1", "mate1");
}

AccionConectividad EscenasConectividad::actualizar(const EstadoEntrada& entrada,
                                                   OponenteLichess& lichess,
                                                   OponenteLocalUDS& localUds,
                                                   GestorStreetPass& streetPass,
                                                   GestorQR& gestorQr,
                                                   const GestorDeProgreso& progreso,
                                                   std::string& fenRetoSalida,
                                                   std::string& tituloRetoSalida,
                                                   std::string& solucionRetoSalida,
                                                   bool& reprodujoClic) {
    reprodujoClic = false;

    // 1. HUB PRINCIPAL DE CONECTIVIDAD
    if (subpantalla_ == SubpantallaConectividad::HubPrincipal) {
        if (entrada.botonCancelar) {
            reprodujoClic = true;
            return AccionConectividad::VolverAlMenu;
        }
        if (entrada.desplazamientoCursorY != 0) {
            indiceHub_    = (indiceHub_ + entrada.desplazamientoCursorY + 5) % 5;
            reprodujoClic = true;
        }
        bool activar = entrada.botonConfirmar;
        if (entrada.toqueNuevo) {
            for (int i = 0; i < 5; ++i) {
                const float by = 32.0f + i * 38.0f;
                if (enRect(entrada.posicionToqueX, entrada.posicionToqueY, 24.0f, by, 272.0f, 32.0f)) {
                    indiceHub_ = i;
                    activar    = true;
                    break;
                }
            }
        }
        if (activar) {
            reprodujoClic = true;
            if (indiceHub_ == 0) {
                subpantalla_ = SubpantallaConectividad::LichessOnline;
                lichess.validarCuentaAsincrona();
            } else if (indiceHub_ == 1) {
                subpantalla_ = SubpantallaConectividad::LocalWirelessUDS;
            } else if (indiceHub_ == 2) {
                subpantalla_        = SubpantallaConectividad::StreetPassBuzon;
                tarjetasStreetPass_ = GestorStreetPass::cargarTarjetasRecibidas();
            } else if (indiceHub_ == 3) {
                subpantalla_ = SubpantallaConectividad::RetosCodigoQR;
            } else {
                return AccionConectividad::VolverAlMenu;
            }
        }
        return AccionConectividad::Ninguna;
    }

    // 2. SUBPANTALLA LICHESS BOARD API (Login integrado swkbd/QR + Lobby)
    if (subpantalla_ == SubpantallaConectividad::LichessOnline) {
        const EstadoConexionLichess estadoConn = lichess.obtenerEstadoConexion();
        if (estadoConn == EstadoConexionLichess::EnPartidaEnLinea) {
            gestorQr.detenerEscaneoCamara();
            return AccionConectividad::IniciarPartidaLichess;
        }
        if (estadoConn == EstadoConexionLichess::CuentaLista && modoLoginLichess_) {
            modoLoginLichess_ = false;
            gestorQr.detenerEscaneoCamara();
        }
        if (!lichess.tieneTokenCargado() && estadoConn != EstadoConexionLichess::ValidandoCuenta) {
            modoLoginLichess_ = true;
        }

        // Recibir token lip_... escaneado por camara QR
        if (gestorQr.tieneContenidoEscaneado()) {
            ContenidoCodigoQR qr = gestorQr.consumirContenidoEscaneado();
            if (qr.tipo == TipoContenidoQR::TokenLichess) {
                reprodujoClic = true;
                lichess.validarYGuardarTokenAsincrono(qr.cargaPrincipal);
            }
        }

        if (entrada.botonCancelar) {
            gestorQr.detenerEscaneoCamara();
            if (modoLoginLichess_ && lichess.tieneTokenCargado()) {
                modoLoginLichess_ = false;
            } else {
                lichess.cancelarBusqueda();
                subpantalla_ = SubpantallaConectividad::HubPrincipal;
            }
            reprodujoClic = true;
            return AccionConectividad::Ninguna;
        }

        if (entrada.toqueNuevo) {
            const uint16_t px = entrada.posicionToqueX;
            const uint16_t py = entrada.posicionToqueY;

            if (modoLoginLichess_) {
                // Opcion 1: Introducir Token con teclado nativo swkbd (y=46..84)
                if (enRect(px, py, 20.0f, 46.0f, 280.0f, 38.0f)) {
                    gestorQr.detenerEscaneoCamara();
                    reprodujoClic = true;
                    SwkbdState teclado;
                    char buferToken[128] = {0};
                    swkbdInit(&teclado, SWKBD_TYPE_NORMAL, 2, 120);
                    swkbdSetHintText(&teclado, "Token Lichess (lip_...)");
                    swkbdSetButton(&teclado, SWKBD_BUTTON_LEFT, "Cancelar", false);
                    swkbdSetButton(&teclado, SWKBD_BUTTON_RIGHT, "Conectar", true);
                    const SwkbdButton btn = swkbdInputText(&teclado, buferToken, sizeof(buferToken));
                    if (btn == SWKBD_BUTTON_RIGHT && buferToken[0] != '\0') {
                        lichess.validarYGuardarTokenAsincrono(buferToken);
                    }
                    return AccionConectividad::Ninguna;
                }
                // Opcion 2: Escanear Token lip_... por QR con camara trasera (y=98..136)
                if (enRect(px, py, 20.0f, 98.0f, 280.0f, 38.0f)) {
                    reprodujoClic = true;
                    if (gestorQr.estaEscaneando()) gestorQr.detenerEscaneoCamara();
                    else                           gestorQr.iniciarEscaneoCamara();
                    return AccionConectividad::Ninguna;
                }
                // Volver (y=194..222)
                if (enRect(px, py, 20.0f, 194.0f, 120.0f, 28.0f)) {
                    gestorQr.detenerEscaneoCamara();
                    lichess.cancelarBusqueda();
                    modoLoginLichess_ = false;
                    subpantalla_      = SubpantallaConectividad::HubPrincipal;
                    reprodujoClic     = true;
                }
                return AccionConectividad::Ninguna;
            }

            // Lobby Lichess conectado: 4 ritmos soportados por Board API (y=36..132)
            for (int i = 0; i < 4; ++i) {
                const float by = 36.0f + i * 26.0f;
                if (enRect(px, py, 20.0f, by, 280.0f, 22.0f)) {
                    indiceRitmoLichess_ = i;
                    reprodujoClic       = true;
                }
            }
            // Boton Cambiar Cuenta / Token (x=20..150, y=156..184)
            if (enRect(px, py, 20.0f, 156.0f, 130.0f, 28.0f)) {
                reprodujoClic     = true;
                modoLoginLichess_ = true;
            }
            // Boton Buscar Partida (x=162..300, y=156..184)
            if (enRect(px, py, 162.0f, 156.0f, 138.0f, 28.0f)) {
                reprodujoClic = true;
                lichess.buscarPartidaAsincrona(static_cast<RitmoLichessBoardAPI>(indiceRitmoLichess_));
            }
            // Volver (y=194..222)
            if (enRect(px, py, 20.0f, 194.0f, 110.0f, 28.0f)) {
                lichess.cancelarBusqueda();
                subpantalla_  = SubpantallaConectividad::HubPrincipal;
                reprodujoClic = true;
            }
        }
        return AccionConectividad::Ninguna;
    }

    // 3. SUBPANTALLA LOCAL WIRELESS UDS
    if (subpantalla_ == SubpantallaConectividad::LocalWirelessUDS) {
        if (entrada.botonCancelar) {
            localUds.cerrarConexion();
            subpantalla_  = SubpantallaConectividad::HubPrincipal;
            reprodujoClic = true;
            return AccionConectividad::Ninguna;
        }
        if (entrada.toqueNuevo) {
            const uint16_t px = entrada.posicionToqueX;
            const uint16_t py = entrada.posicionToqueY;
            if (enRect(px, py, 28.0f, 52.0f, 264.0f, 36.0f)) {
                reprodujoClic = true;
                if (localUds.iniciarComoAnfitrion()) {
                    return AccionConectividad::IniciarPartidaUDSAnfitrion;
                }
            }
            if (enRect(px, py, 28.0f, 102.0f, 264.0f, 36.0f)) {
                reprodujoClic = true;
                if (localUds.buscarYUnirseComoInvitado()) {
                    return AccionConectividad::IniciarPartidaUDSInvitado;
                }
            }
            if (enRect(px, py, 28.0f, 184.0f, 120.0f, 30.0f)) {
                localUds.cerrarConexion();
                subpantalla_  = SubpantallaConectividad::HubPrincipal;
                reprodujoClic = true;
            }
        }
        return AccionConectividad::Ninguna;
    }

    // 4. SUBPANTALLA STREETPASS (cecd)
    if (subpantalla_ == SubpantallaConectividad::StreetPassBuzon) {
        if (entrada.botonCancelar) {
            subpantalla_  = SubpantallaConectividad::HubPrincipal;
            reprodujoClic = true;
            return AccionConectividad::Ninguna;
        }
        if (entrada.toqueNuevo) {
            const uint16_t px = entrada.posicionToqueX;
            const uint16_t py = entrada.posicionToqueY;

            // Sincronizar buzon cecd
            if (enRect(px, py, 20.0f, 44.0f, 280.0f, 30.0f)) {
                reprodujoClic     = true;
                mensajeStreetPass_ = streetPass.sincronizarBuzon(progreso);
                tarjetasStreetPass_ = GestorStreetPass::cargarTarjetasRecibidas();
            }
            // Jugar reto diario de la tarjeta seleccionada
            if (enRect(px, py, 20.0f, 136.0f, 280.0f, 34.0f) && !tarjetasStreetPass_.empty()) {
                const auto& t = tarjetasStreetPass_[static_cast<std::size_t>(indiceTarjetaSP_)];
                tituloRetoSalida   = "StreetPass: " + t.nombre;
                fenRetoSalida      = t.puzzleFen;
                solucionRetoSalida = t.solucionUCI;
                reprodujoClic      = true;
                return AccionConectividad::AbrirRetoEnEntrenador;
            }
            if (enRect(px, py, 20.0f, 188.0f, 120.0f, 28.0f)) {
                subpantalla_  = SubpantallaConectividad::HubPrincipal;
                reprodujoClic = true;
            }
        }
        return AccionConectividad::Ninguna;
    }

    // 5. SUBPANTALLA RETOS POR CODIGO QR (qrcodegen + quirc + CAMU)
    if (subpantalla_ == SubpantallaConectividad::RetosCodigoQR) {
        if (gestorQr.tieneRetoEscaneado()) {
            RetoCodigoQR reto = gestorQr.consumirRetoEscaneado();
            if (reto.valido) {
                tituloRetoSalida   = "Reto QR: " + reto.etiqueta;
                fenRetoSalida      = reto.notacionFen;
                solucionRetoSalida = ""; // Reto libre en Entrenador
                return AccionConectividad::AbrirRetoEnEntrenador;
            }
        }

        if (entrada.botonCancelar) {
            gestorQr.detenerEscaneoCamara();
            subpantalla_  = SubpantallaConectividad::HubPrincipal;
            reprodujoClic = true;
            return AccionConectividad::Ninguna;
        }
        if (entrada.toqueNuevo) {
            const uint16_t px = entrada.posicionToqueX;
            const uint16_t py = entrada.posicionToqueY;

            // Generar QR de reto
            if (enRect(px, py, 20.0f, 40.0f, 280.0f, 34.0f)) {
                gestorQr.detenerEscaneoCamara();
                gestorQr.generarRetoQR("r3k3/ppp2ppp/8/3N4/8/8/PPP2PPP/4K3 w - - 0 1", "horquilla");
                reprodujoClic = true;
            }
            // Escanear QR con camara trasera (quirc + CAMU)
            if (enRect(px, py, 20.0f, 88.0f, 280.0f, 34.0f)) {
                reprodujoClic = true;
                if (gestorQr.estaEscaneando()) gestorQr.detenerEscaneoCamara();
                else                           gestorQr.iniciarEscaneoCamara();
            }
            if (enRect(px, py, 20.0f, 188.0f, 120.0f, 28.0f)) {
                gestorQr.detenerEscaneoCamara();
                subpantalla_  = SubpantallaConectividad::HubPrincipal;
                reprodujoClic = true;
            }
        }
    }

    return AccionConectividad::Ninguna;
}

void EscenasConectividad::dibujarSuperior(C2D_TextBuf buferTexto,
                                          const GestorDeSprites& gestorSprites,
                                          const OponenteLichess& lichess,
                                          const OponenteLocalUDS& localUds,
                                          const GestorQR& gestorQr) {
    C2D_DrawRectSolid(0.0f, 0.0f, 0.05f, 400.0f, 240.0f, COLOR_FONDO);
    InterfazPantallas::dibujarPanelNineSlice(18.0f, 18.0f, 364.0f, 204.0f, 0.25f, gestorSprites);
    // Recuadro oscuro semitransparente interior (margen 9 px) para maximo contraste de texto
    C2D_DrawRectSolid(27.0f, 27.0f, 0.35f, 346.0f, 186.0f, COLOR_FONDO_INTERIOR);

    if (subpantalla_ == SubpantallaConectividad::HubPrincipal) {
        dibujarTextoSimple(buferTexto, 38.0f, 36.0f, 0.60f, COLOR_TEXTO_DORADO, "Online y Conectividad 3DS", 0.70f);
        dibujarTextoSimple(buferTexto, 38.0f, 70.0f, 0.45f, COLOR_TEXTO_CREMA,
                           "- Lichess Board API (HTTPS + Fair Play)", 0.70f);
        dibujarTextoSimple(buferTexto, 38.0f, 96.0f, 0.45f, COLOR_TEXTO_CREMA,
                           "- Local Wireless entre dos 3DS (UDS)", 0.70f);
        dibujarTextoSimple(buferTexto, 38.0f, 122.0f, 0.45f, COLOR_TEXTO_CREMA,
                           "- StreetPass (cecd): Tarjeta + reto diario", 0.70f);
        dibujarTextoSimple(buferTexto, 38.0f, 148.0f, 0.45f, COLOR_TEXTO_CREMA,
                           "- Retos QR sin Internet (CAMU + quirc)", 0.70f);
        dibujarTextoSimple(buferTexto, 38.0f, 182.0f, 0.42f, COLOR_TEXTO_SUAVE,
                           "Elige una opcion en pantalla tactil  |  B: Volver", 0.70f);
        return;
    }

    if (subpantalla_ == SubpantallaConectividad::LichessOnline) {
        if (gestorSprites.tieneHojaUiHud()) {
            C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::IconoCandadoFairPlay), 38.0f, 36.0f, 0.70f);
        }
        dibujarTextoSimple(buferTexto, 60.0f, 36.0f, 0.56f, COLOR_TEXTO_DORADO, "Lichess Board API (Fair Play)", 0.70f);

        const std::string estadoMsg = lichess.obtenerMensajeEstado();
        C2D_DrawRectSolid(36.0f, 66.0f, 0.45f, 328.0f, 34.0f, COLOR_BOTON_OSCURO);
        dibujarTextoSimple(buferTexto, 44.0f, 74.0f, 0.45f, COLOR_TEXTO_DORADO, estadoMsg.c_str(), 0.70f);

        if (!lichess.tieneTokenCargado()) {
            dibujarTextoSimple(buferTexto, 38.0f, 110.0f, 0.45f, COLOR_TEXTO_CREMA,
                               "Crea token en lichess.org (board:play)", 0.70f);
            dibujarTextoSimple(buferTexto, 38.0f, 130.0f, 0.42f, COLOR_TEXTO_CREMA,
                               "sdmc:/3ds/chess_3ds/lichess_token.txt", 0.70f);
        } else {
            dibujarTextoSimple(buferTexto, 38.0f, 110.0f, 0.45f, COLOR_TEXTO_CREMA,
                               "Board API: Rapida, Clasica y Corresp.", 0.70f);
            dibujarTextoSimple(buferTexto, 38.0f, 130.0f, 0.42f, COLOR_TEXTO_SUAVE,
                               "(Blitz solo en retos directos o IA).", 0.70f);
        }
        dibujarTextoSimple(buferTexto, 38.0f, 160.0f, 0.44f, COLOR_TEXTO_CREMA,
                           "Fair Play: motor, barra e insignias", 0.70f);
        dibujarTextoSimple(buferTexto, 38.0f, 180.0f, 0.44f, COLOR_TEXTO_CREMA,
                           "bloqueados hasta terminar la partida.", 0.70f);
        return;
    }

    if (subpantalla_ == SubpantallaConectividad::LocalWirelessUDS) {
        dibujarTextoSimple(buferTexto, 38.0f, 36.0f, 0.56f, COLOR_TEXTO_DORADO, "Wireless Local 3DS (UDS)", 0.70f);
        C2D_DrawRectSolid(36.0f, 70.0f, 0.45f, 328.0f, 44.0f, COLOR_BOTON_OSCURO);
        dibujarTextoSimple(buferTexto, 44.0f, 82.0f, 0.45f, COLOR_TEXTO_DORADO, localUds.obtenerMensajeEstado().c_str(), 0.70f);
        dibujarTextoSimple(buferTexto, 38.0f, 134.0f, 0.45f, COLOR_TEXTO_CREMA,
                           "Anfitrion: Blancas | Invitado: Negras.", 0.70f);
        dibujarTextoSimple(buferTexto, 38.0f, 160.0f, 0.44f, COLOR_TEXTO_CREMA,
                           "Requiere dos 3DS cercanas con Wi-Fi.", 0.70f);
        return;
    }

    if (subpantalla_ == SubpantallaConectividad::StreetPassBuzon) {
        dibujarTextoSimple(buferTexto, 38.0f, 36.0f, 0.56f, COLOR_TEXTO_DORADO, "StreetPass (cecd)", 0.70f);
        C2D_DrawRectSolid(36.0f, 66.0f, 0.45f, 328.0f, 32.0f, COLOR_BOTON_OSCURO);
        dibujarTextoSimple(buferTexto, 44.0f, 74.0f, 0.44f, COLOR_TEXTO_DORADO, mensajeStreetPass_.c_str(), 0.70f);

        if (!tarjetasStreetPass_.empty()) {
            const auto& t = tarjetasStreetPass_[static_cast<std::size_t>(indiceTarjetaSP_)];
            char linea[96];
            std::snprintf(linea, sizeof(linea), "Tarjeta: %s | ELO: %d", t.nombre.c_str(), t.eloOffline);
            dibujarTextoSimple(buferTexto, 38.0f, 114.0f, 0.46f, COLOR_TEXTO_CREMA, linea, 0.70f);
            dibujarTextoSimple(buferTexto, 38.0f, 142.0f, 0.44f, COLOR_TEXTO_CREMA,
                               "Incluye reto diario para el Entrenador.", 0.70f);
        }
        return;
    }

    // Retos QR: mostrar QR generado (qrcodegen) en la pantalla superior (cero VRAM)
    dibujarTextoSimple(buferTexto, 36.0f, 34.0f, 0.54f, COLOR_TEXTO_DORADO, "Retos por Codigo QR", 0.70f);
    if (gestorQr.tieneQRGenerado()) {
        gestorQr.dibujarQRGenerado(236.0f, 44.0f, 128.0f, 0.65f);
    }
    dibujarTextoSimple(buferTexto, 36.0f, 64.0f, 0.42f, COLOR_TEXTO_CREMA, "CHESS3DS|<FEN>|<tag>", 0.70f);
    C2D_DrawRectSolid(36.0f, 92.0f, 0.45f, 188.0f, 74.0f, COLOR_BOTON_OSCURO);
    dibujarTextoSimple(buferTexto, 42.0f, 102.0f, 0.40f, COLOR_TEXTO_EXITO, gestorQr.obtenerMensajeEstado().c_str(), 0.70f);
}

void EscenasConectividad::dibujarInferior(C2D_TextBuf buferTexto,
                                          const GestorDeSprites& gestorSprites,
                                          const OponenteLichess& /*lichess*/,
                                          const OponenteLocalUDS& /*localUds*/,
                                          const GestorQR& gestorQr) {
    C2D_DrawRectSolid(0.0f, 0.0f, 0.05f, 320.0f, 240.0f, COLOR_FONDO);
    InterfazPantallas::dibujarPanelNineSlice(10.0f, 10.0f, 300.0f, 220.0f, 0.25f, gestorSprites);

    if (subpantalla_ == SubpantallaConectividad::HubPrincipal) {
        const char* botones[5] = {
            "Online: Lichess Board API",
            "Local Wireless 3DS (UDS)",
            "StreetPass (Tarjetas y Retos)",
            "Retos por Codigo QR (Camara)",
            "Volver al Menu"
        };
        for (int i = 0; i < 5; ++i) {
            const float by = 32.0f + i * 38.0f;
            const bool activo = (i == indiceHub_);
            C2D_DrawRectSolid(24.0f, by, 0.45f, 272.0f, 32.0f, activo ? COLOR_TARJETA_ACTIVA : COLOR_BOTON_OSCURO);
            if (activo) dibujarMarco(24.0f, by, 272.0f, 32.0f, 2.0f, 0.50f, COLOR_BORDE_DORADO);
            dibujarTextoSimple(buferTexto, 36.0f, by + 8.0f, 0.43f, COLOR_TEXTO_CLARO, botones[i], 0.60f);
        }
        return;
    }

    if (subpantalla_ == SubpantallaConectividad::LichessOnline) {
        if (modoLoginLichess_) {
            dibujarTextoSimple(buferTexto, 24.0f, 18.0f, 0.44f, COLOR_TEXTO_OSCURO, "Iniciar Sesion en Lichess:", 0.60f);

            C2D_DrawRectSolid(20.0f, 46.0f, 0.45f, 280.0f, 38.0f, COLOR_BOTON_VERDE);
            dibujarMarco(20.0f, 46.0f, 280.0f, 38.0f, 1.5f, 0.50f, COLOR_BORDE_DORADO);
            dibujarTextoSimple(buferTexto, 42.0f, 56.0f, 0.46f, COLOR_TEXTO_CREMA, "Introducir Token (Teclado)", 0.60f);

            C2D_DrawRectSolid(20.0f, 98.0f, 0.45f, 280.0f, 38.0f,
                              gestorQr.estaEscaneando() ? COLOR_TARJETA_ACTIVA : COLOR_BOTON_OSCURO);
            dibujarMarco(20.0f, 98.0f, 280.0f, 38.0f, 1.5f, 0.50f, COLOR_BORDE_DORADO);
            dibujarTextoSimple(buferTexto, 42.0f, 108.0f, 0.46f, COLOR_TEXTO_DORADO,
                               gestorQr.estaEscaneando() ? "Detener Camara QR" : "Escanear Token por QR", 0.60f);

            dibujarTextoSimple(buferTexto, 24.0f, 148.0f, 0.40f, COLOR_TEXTO_OSCURO,
                               "Permiso requerido: board:play (lip_...)", 0.60f);

            C2D_DrawRectSolid(20.0f, 194.0f, 0.45f, 120.0f, 28.0f, COLOR_BOTON_OSCURO);
            dibujarTextoSimple(buferTexto, 54.0f, 200.0f, 0.44f, COLOR_TEXTO_CREMA, "Volver", 0.60f);
            return;
        }

        dibujarTextoSimple(buferTexto, 24.0f, 16.0f, 0.42f, COLOR_TEXTO_OSCURO, "Ritmo Board API:", 0.60f);
        const char* ritmos[4] = {
            "Rapida 10 + 0",
            "Rapida 15 + 10",
            "Clasica 30 + 0",
            "Correspondencia (3 dias)"
        };
        for (int i = 0; i < 4; ++i) {
            const float by = 36.0f + i * 26.0f;
            const bool sel = (i == indiceRitmoLichess_);
            C2D_DrawRectSolid(20.0f, by, 0.45f, 280.0f, 22.0f, sel ? COLOR_TARJETA_ACTIVA : COLOR_TARJETA);
            if (sel) dibujarMarco(20.0f, by, 280.0f, 22.0f, 1.5f, 0.50f, COLOR_BORDE_DORADO);
            dibujarTextoSimple(buferTexto, 30.0f, by + 4.0f, 0.40f, COLOR_TEXTO_CLARO, ritmos[i], 0.60f);
        }

        C2D_DrawRectSolid(20.0f, 156.0f, 0.45f, 130.0f, 28.0f, COLOR_BOTON_OSCURO);
        dibujarTextoSimple(buferTexto, 30.0f, 162.0f, 0.40f, COLOR_TEXTO_CLARO, "Cambiar Cuenta", 0.60f);

        C2D_DrawRectSolid(162.0f, 156.0f, 0.45f, 138.0f, 28.0f, COLOR_BOTON_VERDE);
        dibujarTextoSimple(buferTexto, 178.0f, 162.0f, 0.42f, COLOR_TEXTO_CLARO, "Buscar Partida", 0.60f);

        C2D_DrawRectSolid(20.0f, 194.0f, 0.45f, 110.0f, 28.0f, COLOR_BOTON_OSCURO);
        dibujarTextoSimple(buferTexto, 52.0f, 200.0f, 0.42f, COLOR_TEXTO_CLARO, "Volver", 0.60f);
        return;
    }

    if (subpantalla_ == SubpantallaConectividad::LocalWirelessUDS) {
        C2D_DrawRectSolid(28.0f, 52.0f, 0.45f, 264.0f, 36.0f, COLOR_BOTON_VERDE);
        dibujarTextoSimple(buferTexto, 52.0f, 62.0f, 0.46f, COLOR_TEXTO_CLARO, "Crear Sala (Blancas)", 0.60f);

        C2D_DrawRectSolid(28.0f, 102.0f, 0.45f, 264.0f, 36.0f, COLOR_TARJETA_ACTIVA);
        dibujarTextoSimple(buferTexto, 50.0f, 112.0f, 0.46f, COLOR_TEXTO_CLARO, "Unirse a Sala (Negras)", 0.60f);

        C2D_DrawRectSolid(28.0f, 184.0f, 0.45f, 120.0f, 30.0f, COLOR_BOTON_OSCURO);
        dibujarTextoSimple(buferTexto, 64.0f, 191.0f, 0.45f, COLOR_TEXTO_CLARO, "Volver", 0.60f);
        return;
    }

    if (subpantalla_ == SubpantallaConectividad::StreetPassBuzon) {
        C2D_DrawRectSolid(20.0f, 44.0f, 0.45f, 280.0f, 30.0f, COLOR_TARJETA_ACTIVA);
        dibujarTextoSimple(buferTexto, 56.0f, 51.0f, 0.44f, COLOR_TEXTO_CLARO, "Sincronizar buzon cecd", 0.60f);

        C2D_DrawRectSolid(20.0f, 136.0f, 0.45f, 280.0f, 34.0f, COLOR_BOTON_VERDE);
        dibujarTextoSimple(buferTexto, 44.0f, 145.0f, 0.44f, COLOR_TEXTO_CLARO, "Jugar Reto StreetPass", 0.60f);

        C2D_DrawRectSolid(20.0f, 188.0f, 0.45f, 120.0f, 28.0f, COLOR_BOTON_OSCURO);
        dibujarTextoSimple(buferTexto, 56.0f, 194.0f, 0.44f, COLOR_TEXTO_CLARO, "Volver", 0.60f);
        return;
    }

    // Retos QR
    C2D_DrawRectSolid(20.0f, 40.0f, 0.45f, 280.0f, 34.0f, COLOR_TARJETA_ACTIVA);
    dibujarTextoSimple(buferTexto, 56.0f, 49.0f, 0.44f, COLOR_TEXTO_CLARO, "Generar QR de Reto", 0.60f);

    C2D_DrawRectSolid(20.0f, 88.0f, 0.45f, 280.0f, 34.0f, gestorQr.estaEscaneando() ? COLOR_BOTON_OSCURO : COLOR_BOTON_VERDE);
    dibujarTextoSimple(buferTexto, 42.0f, 97.0f, 0.44f, COLOR_TEXTO_CLARO,
                       gestorQr.estaEscaneando() ? "Detener Camara (quirc)" : "Escanear QR (Camara 3DS)", 0.60f);

    C2D_DrawRectSolid(20.0f, 188.0f, 0.45f, 120.0f, 28.0f, COLOR_BOTON_OSCURO);
    dibujarTextoSimple(buferTexto, 56.0f, 194.0f, 0.44f, COLOR_TEXTO_CLARO, "Volver", 0.60f);
}

} // namespace Ajedrez3DS
