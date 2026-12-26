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
                    swkbdSetValidation(&teclado, SWKBD_NOTEMPTY_NOTBLANK, 0, 0);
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

            const bool redOcupada = lichess.estaOcupadoRed();

            // Pestanas del lobby Lichess (y=16..42): 0: Buscar, 1: Vs IA, 2: Amigo/Activa
            for (int t = 0; t < 3; ++t) {
                const float tx = 20.0f + t * 94.0f;
                if (enRect(px, py, tx, 16.0f, 90.0f, 26.0f)) {
                    pestanaLichess_ = t;
                    reprodujoClic   = true;
                    return AccionConectividad::Ninguna;
                }
            }

            if (pestanaLichess_ == 0) {
                // Buscar publica (/api/board/seek)
                if (enRect(px, py, 20.0f, 48.0f, 280.0f, 26.0f)) {
                    indiceRitmoLichess_ = (indiceRitmoLichess_ + 1) % 9;
                    reprodujoClic       = true;
                } else if (enRect(px, py, 20.0f, 80.0f, 280.0f, 26.0f)) {
                    lichessPorPuntos_ = !lichessPorPuntos_;
                    reprodujoClic     = true;
                } else if (enRect(px, py, 20.0f, 112.0f, 280.0f, 26.0f)) {
                    varianteLichess_ = (varianteLichess_ + 1) % 4;
                    reprodujoClic    = true;
                } else if (!redOcupada && enRect(px, py, 20.0f, 150.0f, 280.0f, 32.0f)) {
                    reprodujoClic = true;
                    lichess.buscarPartidaAsincrona(
                        static_cast<RitmoLichessBoardAPI>(indiceRitmoLichess_),
                        lichessPorPuntos_,
                        static_cast<VarianteLichessBoardAPI>(varianteLichess_)
                    );
                }
            } else if (pestanaLichess_ == 1) {
                // Practica vs IA de Lichess (/api/challenge/ai)
                if (enRect(px, py, 20.0f, 48.0f, 280.0f, 26.0f)) {
                    nivelIALichess_ = (nivelIALichess_ % 8) + 1;
                    reprodujoClic   = true;
                } else if (enRect(px, py, 20.0f, 80.0f, 280.0f, 26.0f)) {
                    colorIALichess_ = (colorIALichess_ + 1) % 3;
                    reprodujoClic   = true;
                } else if (enRect(px, py, 20.0f, 112.0f, 280.0f, 26.0f)) {
                    ritmoIALichess_ = (ritmoIALichess_ + 1) % 3;
                    reprodujoClic   = true;
                } else if (!redOcupada && enRect(px, py, 20.0f, 150.0f, 280.0f, 32.0f)) {
                    reprodujoClic = true;
                    lichess.desafiarIALichessAsincrono(
                        nivelIALichess_,
                        static_cast<ColorDesafioLichess>(colorIALichess_),
                        static_cast<RitmoIALichess>(ritmoIALichess_)
                    );
                }
            } else {
                // Retar a un amigo + Reconectar partida en curso
                if (!redOcupada && enRect(px, py, 20.0f, 52.0f, 280.0f, 34.0f)) {
                    reprodujoClic = true;
                    SwkbdState teclado;
                    char buferAmigo[64] = {0};
                    swkbdInit(&teclado, SWKBD_TYPE_NORMAL, 2, 32);
                    swkbdSetValidation(&teclado, SWKBD_NOTEMPTY_NOTBLANK, 0, 0);
                    swkbdSetHintText(&teclado, "Usuario de Lichess a retar");
                    swkbdSetButton(&teclado, SWKBD_BUTTON_LEFT, "Cancelar", false);
                    swkbdSetButton(&teclado, SWKBD_BUTTON_RIGHT, "Retar 10+0", true);
                    const SwkbdButton btn = swkbdInputText(&teclado, buferAmigo, sizeof(buferAmigo));
                    if (btn == SWKBD_BUTTON_RIGHT && buferAmigo[0] != '\0') {
                        lichess.retarAmigoAsincrono(buferAmigo);
                    }
                    return AccionConectividad::Ninguna;
                } else if (!redOcupada && enRect(px, py, 20.0f, 98.0f, 280.0f, 34.0f)) {
                    reprodujoClic = true;
                    lichess.reconectarPartidaActivaAsincrona();
                } else if (!redOcupada && enRect(px, py, 20.0f, 146.0f, 280.0f, 32.0f)) {
                    reprodujoClic     = true;
                    lichess.cerrarSesionYBorrarToken();
                    modoLoginLichess_ = true;
                }
            }

            // Fila inferior comun (y=194..222): Volver | Reconectar (si hay activa) o Cerrar sesion
            if (enRect(px, py, 20.0f, 194.0f, 110.0f, 28.0f)) {
                lichess.cancelarBusqueda();
                subpantalla_  = SubpantallaConectividad::HubPrincipal;
                reprodujoClic = true;
            } else if (!redOcupada && enRect(px, py, 144.0f, 194.0f, 156.0f, 28.0f)) {
                reprodujoClic = true;
                if (!lichess.obtenerIdPartidaEnCursoDetectada().empty()) {
                    lichess.reconectarPartidaActivaAsincrona();
                } else {
                    lichess.cerrarSesionYBorrarToken();
                    modoLoginLichess_ = true;
                }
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
    InterfazPantallas::dibujarPanelSuperiorDecorado(0.0f, 0.0f, 400.0f, 240.0f, 0.20f, gestorSprites);

    if (subpantalla_ == SubpantallaConectividad::HubPrincipal) {
        InterfazPantallas::dibujarCabeceraTitulo(24.0f, 14.0f, 352.0f, 42.0f, 0.40f, gestorSprites);
        dibujarTextoSimple(buferTexto, 52.0f, 23.0f, 0.66f, COLOR_TEXTO_DORADO, "Online y Conectividad", 0.70f);

        InterfazPantallas::dibujarTarjetaInfo(22.0f, 64.0f, 356.0f, 156.0f, 0.40f, gestorSprites);
        dibujarTextoSimple(buferTexto, 36.0f, 76.0f, 0.52f, COLOR_TEXTO_CREMA,
                           "- Lichess Board API (HTTPS)", 0.70f);
        dibujarTextoSimple(buferTexto, 36.0f, 104.0f, 0.52f, COLOR_TEXTO_CREMA,
                           "- Local Wireless 3DS (UDS)", 0.70f);
        dibujarTextoSimple(buferTexto, 36.0f, 132.0f, 0.52f, COLOR_TEXTO_CREMA,
                           "- StreetPass (cecd) y Reto Diario", 0.70f);
        dibujarTextoSimple(buferTexto, 36.0f, 160.0f, 0.52f, COLOR_TEXTO_CREMA,
                           "- Retos QR sin Internet (CAMU)", 0.70f);
        dibujarTextoSimple(buferTexto, 36.0f, 192.0f, 0.46f, COLOR_TEXTO_SUAVE,
                           "Elige opcion abajo  |  B: Volver", 0.70f);
        return;
    }

    if (subpantalla_ == SubpantallaConectividad::LichessOnline) {
        InterfazPantallas::dibujarCabeceraTitulo(24.0f, 12.0f, 352.0f, 42.0f, 0.40f, gestorSprites);
        if (gestorSprites.tieneHojaUiHud()) {
            C2D_DrawImageAt(gestorSprites.obtenerImagenUiHud(IndiceSpriteUiHud::IconoCandadoFairPlay), 42.0f, 24.0f, 0.70f);
        }
        dibujarTextoSimple(buferTexto, 64.0f, 21.0f, 0.64f, COLOR_TEXTO_DORADO, "Lichess Board API", 0.70f);

        InterfazPantallas::dibujarTarjetaInfo(22.0f, 60.0f, 356.0f, 162.0f, 0.40f, gestorSprites);
        if (gestorQr.estaEscaneando()) {
            gestorQr.dibujarVistaPreviaCamara(34.0f, 70.0f, 168.0f, 126.0f, 0.55f, buferTexto);
            dibujarTextoSimple(buferTexto, 212.0f, 76.0f, 0.50f, COLOR_TEXTO_EXITO, "Escaner Token QR", 0.70f);
            InterfazPantallas::dibujarTextoEnvuelto(buferTexto, 212.0f, 104.0f, 154.0f, 0.44f, COLOR_TEXTO_CREMA,
                                                    gestorQr.obtenerMensajeEstado().c_str(), 4, 17.0f, 0.70f);
            dibujarTextoSimple(buferTexto, 212.0f, 184.0f, 0.42f, COLOR_TEXTO_DORADO, "Apunta al QR lip_...", 0.70f);
            return;
        }
        const std::string estadoMsg = lichess.obtenerMensajeEstado();
        const std::string usuarioLichess = lichess.obtenerNombreUsuario();
        InterfazPantallas::dibujarBotonTexturizado(36.0f, 66.0f, 328.0f, 40.0f, 0.50f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
        InterfazPantallas::dibujarTextoEnvuelto(buferTexto, 44.0f, 70.0f, 312.0f, 0.41f, COLOR_TEXTO_DORADO,
                                                estadoMsg.c_str(), 2, 16.0f, 0.70f);

        if (!lichess.tieneTokenCargado()) {
            InterfazPantallas::dibujarTextoEnvuelto(buferTexto, 38.0f, 112.0f, 324.0f, 0.46f, COLOR_TEXTO_CREMA,
                                                    "Token en lichess.org (permiso board:play) via teclado o QR.", 2, 17.0f, 0.70f);
        } else {
            char lineaSesion[96];
            if (!usuarioLichess.empty()) {
                if (usuarioLichess.size() > 14) {
                    std::snprintf(lineaSesion, sizeof(lineaSesion), "Sesion: %.11s... (SD)", usuarioLichess.c_str());
                } else {
                    std::snprintf(lineaSesion, sizeof(lineaSesion), "Sesion: %s (guardada en SD)", usuarioLichess.c_str());
                }
            } else {
                std::snprintf(lineaSesion, sizeof(lineaSesion), "Sesion activa (guardada en SD)");
            }
            dibujarTextoSimple(buferTexto, 38.0f, 112.0f, 0.44f, COLOR_TEXTO_EXITO, lineaSesion, 0.70f);
            dibujarTextoSimple(buferTexto, 38.0f, 134.0f, 0.41f, COLOR_TEXTO_CREMA,
                               "Nota: Bullet/Blitz restringidos por Board API.", 0.70f);
        }
        InterfazPantallas::dibujarDivisorDorado(38.0f, 156.0f, 324.0f, 10.0f, 0.55f, gestorSprites);
        InterfazPantallas::dibujarTextoEnvuelto(buferTexto, 38.0f, 170.0f, 324.0f, 0.46f, COLOR_TEXTO_SUAVE,
                                                "Fair Play: motor e insignias bloqueados en partida online.", 2, 17.0f, 0.70f);
        return;
    }

    if (subpantalla_ == SubpantallaConectividad::LocalWirelessUDS) {
        InterfazPantallas::dibujarCabeceraTitulo(24.0f, 14.0f, 352.0f, 42.0f, 0.40f, gestorSprites);
        dibujarTextoSimple(buferTexto, 52.0f, 23.0f, 0.64f, COLOR_TEXTO_DORADO, "Wireless Local (UDS)", 0.70f);
        InterfazPantallas::dibujarTarjetaInfo(22.0f, 64.0f, 356.0f, 156.0f, 0.40f, gestorSprites);
        InterfazPantallas::dibujarBotonTexturizado(36.0f, 76.0f, 328.0f, 38.0f, 0.50f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
        dibujarTextoSimple(buferTexto, 48.0f, 86.0f, 0.50f, COLOR_TEXTO_DORADO, localUds.obtenerMensajeEstado().c_str(), 0.70f);
        dibujarTextoSimple(buferTexto, 38.0f, 130.0f, 0.52f, COLOR_TEXTO_CREMA,
                           "Anfitrion: Blancas | Invitado: Negras", 0.70f);
        InterfazPantallas::dibujarTextoEnvuelto(buferTexto, 38.0f, 160.0f, 324.0f, 0.50f, COLOR_TEXTO_SUAVE,
                                                "Requiere dos consolas 3DS cercanas con Wi-Fi activo.", 2, 19.0f, 0.70f);
        return;
    }

    if (subpantalla_ == SubpantallaConectividad::StreetPassBuzon) {
        InterfazPantallas::dibujarCabeceraTitulo(24.0f, 14.0f, 352.0f, 42.0f, 0.40f, gestorSprites);
        dibujarTextoSimple(buferTexto, 72.0f, 23.0f, 0.66f, COLOR_TEXTO_DORADO, "StreetPass (cecd)", 0.70f);
        InterfazPantallas::dibujarTarjetaInfo(22.0f, 64.0f, 356.0f, 156.0f, 0.40f, gestorSprites);
        InterfazPantallas::dibujarBotonTexturizado(36.0f, 76.0f, 328.0f, 34.0f, 0.50f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
        dibujarTextoSimple(buferTexto, 48.0f, 84.0f, 0.48f, COLOR_TEXTO_DORADO, mensajeStreetPass_.c_str(), 0.70f);

        if (!tarjetasStreetPass_.empty()) {
            const auto& t = tarjetasStreetPass_[static_cast<std::size_t>(indiceTarjetaSP_)];
            char linea[96];
            std::snprintf(linea, sizeof(linea), "Tarjeta: %s | ELO: %d", t.nombre.c_str(), t.eloOffline);
            dibujarTextoSimple(buferTexto, 38.0f, 126.0f, 0.52f, COLOR_TEXTO_CREMA, linea, 0.70f);
            InterfazPantallas::dibujarTextoEnvuelto(buferTexto, 38.0f, 158.0f, 324.0f, 0.50f, COLOR_TEXTO_SUAVE,
                                                    "Incluye reto diario para el modo Entrenador.", 2, 19.0f, 0.70f);
        }
        return;
    }

    // Retos QR: mostrar vista previa de camara si esta escaneando, o QR generado (qrcodegen)
    InterfazPantallas::dibujarCabeceraTitulo(24.0f, 12.0f, 352.0f, 40.0f, 0.40f, gestorSprites);
    dibujarTextoSimple(buferTexto, 66.0f, 20.0f, 0.64f, COLOR_TEXTO_DORADO, "Retos por Codigo QR", 0.70f);
    InterfazPantallas::dibujarTarjetaInfo(20.0f, 58.0f, 360.0f, 166.0f, 0.40f, gestorSprites);
    if (gestorQr.estaEscaneando()) {
        gestorQr.dibujarVistaPreviaCamara(210.0f, 70.0f, 158.0f, 122.0f, 0.55f, buferTexto);
    } else if (gestorQr.tieneQRGenerado()) {
        gestorQr.dibujarQRGenerado(238.0f, 70.0f, 128.0f, 0.65f);
    }
    dibujarTextoSimple(buferTexto, 34.0f, 72.0f, 0.48f, COLOR_TEXTO_CREMA, "CHESS3DS|<FEN>", 0.70f);
    InterfazPantallas::dibujarTextoEnvuelto(buferTexto, 34.0f, 104.0f, 166.0f, 0.46f, COLOR_TEXTO_EXITO,
                                            gestorQr.obtenerMensajeEstado().c_str(), 4, 18.0f, 0.70f);
}

void EscenasConectividad::dibujarInferior(C2D_TextBuf buferTexto,
                                          const GestorDeSprites& gestorSprites,
                                          const OponenteLichess& lichess,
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
            InterfazPantallas::dibujarBotonTexturizado(
                24.0f, by, 272.0f, 32.0f, 0.45f,
                activo ? IndiceSpriteUiHud::UiBotonActivo : IndiceSpriteUiHud::UiBotonOscuro,
                gestorSprites
            );
            dibujarTextoSimple(buferTexto, 36.0f, by + 8.0f, 0.43f, COLOR_TEXTO_CLARO, botones[i], 0.60f);
        }
        return;
    }

    if (subpantalla_ == SubpantallaConectividad::LichessOnline) {
        if (modoLoginLichess_) {
            dibujarTextoSimple(buferTexto, 24.0f, 18.0f, 0.44f, COLOR_TEXTO_DORADO, "Iniciar Sesion en Lichess:", 0.60f);

            InterfazPantallas::dibujarBotonTexturizado(20.0f, 46.0f, 280.0f, 38.0f, 0.45f, IndiceSpriteUiHud::UiBotonVerde, gestorSprites);
            dibujarTextoSimple(buferTexto, 42.0f, 56.0f, 0.46f, COLOR_TEXTO_CREMA, "Introducir Token (Teclado)", 0.60f);

            InterfazPantallas::dibujarBotonTexturizado(
                20.0f, 98.0f, 280.0f, 38.0f, 0.45f,
                gestorQr.estaEscaneando() ? IndiceSpriteUiHud::UiBotonActivo : IndiceSpriteUiHud::UiBotonOscuro,
                gestorSprites
            );
            dibujarTextoSimple(buferTexto, 42.0f, 108.0f, 0.46f, COLOR_TEXTO_DORADO,
                               gestorQr.estaEscaneando() ? "Detener Camara QR" : "Escanear Token por QR", 0.60f);

            dibujarTextoSimple(buferTexto, 24.0f, 148.0f, 0.40f, COLOR_TEXTO_SUAVE,
                               "Permiso requerido: board:play (lip_...)", 0.60f);

            InterfazPantallas::dibujarBotonTexturizado(20.0f, 194.0f, 120.0f, 28.0f, 0.45f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
            dibujarTextoSimple(buferTexto, 54.0f, 200.0f, 0.44f, COLOR_TEXTO_CREMA, "Volver", 0.60f);
            return;
        }

        const bool redOcupada = lichess.estaOcupadoRed();

        // 3 Pestanas del lobby Lichess (y=16..42)
        const char* titulosPestana[3] = { "Buscar", "Vs IA", "Amigo" };
        for (int t = 0; t < 3; ++t) {
            const float tx = 20.0f + t * 94.0f;
            InterfazPantallas::dibujarBotonTexturizado(
                tx, 16.0f, 90.0f, 26.0f, 0.45f,
                (pestanaLichess_ == t) ? IndiceSpriteUiHud::UiBotonActivo : IndiceSpriteUiHud::UiBotonOscuro,
                gestorSprites
            );
            dibujarTextoSimple(buferTexto, tx + 20.0f, 22.0f, 0.44f,
                               (pestanaLichess_ == t) ? COLOR_TEXTO_DORADO : COLOR_TEXTO_CLARO,
                               titulosPestana[t], 0.60f);
        }

        if (pestanaLichess_ == 0) {
            static const char* RITMOS[9] = {
                "Ritmo: Rapida 10+0",
                "Ritmo: Rapida 10+5",
                "Ritmo: Rapida 15+10",
                "Ritmo: Rapida 20+0",
                "Ritmo: Clasica 30+0",
                "Ritmo: Clasica 30+20",
                "Ritmo: Corresp. 1 dia",
                "Ritmo: Corresp. 3 dias",
                "Ritmo: Corresp. 7 dias"
            };
            static const char* VARIANTES[4] = {
                "Variante: Estandar",
                "Variante: Rey de la Colina",
                "Variante: Horda",
                "Variante: Ajedrez Atomico"
            };

            InterfazPantallas::dibujarBotonTexturizado(20.0f, 48.0f, 280.0f, 26.0f, 0.45f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
            dibujarTextoSimple(buferTexto, 30.0f, 54.0f, 0.44f, COLOR_TEXTO_CLARO, RITMOS[indiceRitmoLichess_ % 9], 0.60f);

            InterfazPantallas::dibujarBotonTexturizado(
                20.0f, 80.0f, 280.0f, 26.0f, 0.45f,
                lichessPorPuntos_ ? IndiceSpriteUiHud::UiBotonActivo : IndiceSpriteUiHud::UiBotonOscuro,
                gestorSprites
            );
            dibujarTextoSimple(buferTexto, 30.0f, 86.0f, 0.44f, COLOR_TEXTO_CLARO,
                               lichessPorPuntos_ ? "Tipo: Por puntos (Rated)" : "Tipo: Amistosa (Unrated)", 0.60f);

            InterfazPantallas::dibujarBotonTexturizado(20.0f, 112.0f, 280.0f, 26.0f, 0.45f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
            dibujarTextoSimple(buferTexto, 30.0f, 118.0f, 0.44f, COLOR_TEXTO_CLARO, VARIANTES[varianteLichess_ % 4], 0.60f);

            InterfazPantallas::dibujarBotonTexturizado(
                20.0f, 150.0f, 280.0f, 32.0f, 0.45f,
                redOcupada ? IndiceSpriteUiHud::UiBotonOscuro : IndiceSpriteUiHud::UiBotonVerde,
                gestorSprites
            );
            dibujarTextoSimple(buferTexto, redOcupada ? 44.0f : 76.0f, 158.0f, 0.46f,
                               redOcupada ? COLOR_TEXTO_SUAVE : COLOR_TEXTO_CREMA,
                               redOcupada ? "Conectando con Lichess..." : "Buscar Partida", 0.60f);
        } else if (pestanaLichess_ == 1) {
            char txtNivel[40];
            std::snprintf(txtNivel, sizeof(txtNivel), "IA Stockfish: Nivel %d / 8", nivelIALichess_);
            static const char* COLORES_IA[3] = { "Color: Aleatorio", "Color: Blancas", "Color: Negras" };
            static const char* RITMOS_IA[3]  = { "Ritmo IA: 5+0", "Ritmo IA: 10+0", "Ritmo IA: 15+10" };

            InterfazPantallas::dibujarBotonTexturizado(20.0f, 48.0f, 280.0f, 26.0f, 0.45f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
            dibujarTextoSimple(buferTexto, 30.0f, 54.0f, 0.44f, COLOR_TEXTO_DORADO, txtNivel, 0.60f);

            InterfazPantallas::dibujarBotonTexturizado(20.0f, 80.0f, 280.0f, 26.0f, 0.45f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
            dibujarTextoSimple(buferTexto, 30.0f, 86.0f, 0.44f, COLOR_TEXTO_CLARO, COLORES_IA[colorIALichess_ % 3], 0.60f);

            InterfazPantallas::dibujarBotonTexturizado(20.0f, 112.0f, 280.0f, 26.0f, 0.45f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
            dibujarTextoSimple(buferTexto, 30.0f, 118.0f, 0.44f, COLOR_TEXTO_CLARO, RITMOS_IA[ritmoIALichess_ % 3], 0.60f);

            InterfazPantallas::dibujarBotonTexturizado(
                20.0f, 150.0f, 280.0f, 32.0f, 0.45f,
                redOcupada ? IndiceSpriteUiHud::UiBotonOscuro : IndiceSpriteUiHud::UiBotonVerde,
                gestorSprites
            );
            dibujarTextoSimple(buferTexto, redOcupada ? 44.0f : 52.0f, 158.0f, 0.46f,
                               redOcupada ? COLOR_TEXTO_SUAVE : COLOR_TEXTO_CREMA,
                               redOcupada ? "Conectando con Lichess..." : "Practica vs IA Lichess", 0.60f);
        } else {
            InterfazPantallas::dibujarBotonTexturizado(
                20.0f, 52.0f, 280.0f, 34.0f, 0.45f,
                redOcupada ? IndiceSpriteUiHud::UiBotonOscuro : IndiceSpriteUiHud::UiBotonVerde,
                gestorSprites
            );
            dibujarTextoSimple(buferTexto, 44.0f, 61.0f, 0.45f,
                               redOcupada ? COLOR_TEXTO_SUAVE : COLOR_TEXTO_CREMA,
                               redOcupada ? "Conectando con Lichess..." : "Retar a un Amigo (10+0)", 0.60f);

            const std::string idActiva = lichess.obtenerIdPartidaEnCursoDetectada();
            char txtActiva[64];
            if (!idActiva.empty()) {
                std::snprintf(txtActiva, sizeof(txtActiva), "Reconectar (%s)", idActiva.c_str());
            } else {
                std::snprintf(txtActiva, sizeof(txtActiva), "Buscar partida en curso");
            }
            InterfazPantallas::dibujarBotonTexturizado(
                20.0f, 98.0f, 280.0f, 34.0f, 0.45f,
                !idActiva.empty() ? IndiceSpriteUiHud::UiBotonActivo : IndiceSpriteUiHud::UiBotonOscuro,
                gestorSprites
            );
            dibujarTextoSimple(buferTexto, 44.0f, 107.0f, 0.45f, COLOR_TEXTO_DORADO, txtActiva, 0.60f);

            InterfazPantallas::dibujarBotonTexturizado(20.0f, 146.0f, 280.0f, 32.0f, 0.45f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
            dibujarTextoSimple(buferTexto, 84.0f, 154.0f, 0.45f, COLOR_TEXTO_CLARO, "Cerrar sesion", 0.60f);
        }

        // Fila inferior comun (y=194..222)
        InterfazPantallas::dibujarBotonTexturizado(20.0f, 194.0f, 110.0f, 28.0f, 0.45f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
        dibujarTextoSimple(buferTexto, 52.0f, 200.0f, 0.42f, COLOR_TEXTO_CLARO, "Volver", 0.60f);

        const std::string idActivaPie = lichess.obtenerIdPartidaEnCursoDetectada();
        InterfazPantallas::dibujarBotonTexturizado(
            144.0f, 194.0f, 156.0f, 28.0f, 0.45f,
            !idActivaPie.empty() ? IndiceSpriteUiHud::UiBotonActivo : IndiceSpriteUiHud::UiBotonOscuro,
            gestorSprites
        );
        dibujarTextoSimple(buferTexto, 160.0f, 200.0f, 0.42f,
                           !idActivaPie.empty() ? COLOR_TEXTO_DORADO : COLOR_TEXTO_CLARO,
                           !idActivaPie.empty() ? "Reconectar activa" : "Cerrar sesion", 0.60f);
        return;
    }

    if (subpantalla_ == SubpantallaConectividad::LocalWirelessUDS) {
        InterfazPantallas::dibujarBotonTexturizado(28.0f, 52.0f, 264.0f, 36.0f, 0.45f, IndiceSpriteUiHud::UiBotonVerde, gestorSprites);
        dibujarTextoSimple(buferTexto, 52.0f, 62.0f, 0.46f, COLOR_TEXTO_CLARO, "Crear Sala (Blancas)", 0.60f);

        InterfazPantallas::dibujarBotonTexturizado(28.0f, 102.0f, 264.0f, 36.0f, 0.45f, IndiceSpriteUiHud::UiBotonActivo, gestorSprites);
        dibujarTextoSimple(buferTexto, 50.0f, 112.0f, 0.46f, COLOR_TEXTO_CLARO, "Unirse a Sala (Negras)", 0.60f);

        InterfazPantallas::dibujarBotonTexturizado(28.0f, 184.0f, 120.0f, 30.0f, 0.45f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
        dibujarTextoSimple(buferTexto, 64.0f, 191.0f, 0.45f, COLOR_TEXTO_CLARO, "Volver", 0.60f);
        return;
    }

    if (subpantalla_ == SubpantallaConectividad::StreetPassBuzon) {
        InterfazPantallas::dibujarBotonTexturizado(20.0f, 44.0f, 280.0f, 30.0f, 0.45f, IndiceSpriteUiHud::UiBotonActivo, gestorSprites);
        dibujarTextoSimple(buferTexto, 56.0f, 51.0f, 0.44f, COLOR_TEXTO_CLARO, "Sincronizar buzon cecd", 0.60f);

        InterfazPantallas::dibujarBotonTexturizado(20.0f, 136.0f, 280.0f, 34.0f, 0.45f, IndiceSpriteUiHud::UiBotonVerde, gestorSprites);
        dibujarTextoSimple(buferTexto, 44.0f, 145.0f, 0.44f, COLOR_TEXTO_CLARO, "Jugar Reto StreetPass", 0.60f);

        InterfazPantallas::dibujarBotonTexturizado(20.0f, 188.0f, 120.0f, 28.0f, 0.45f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
        dibujarTextoSimple(buferTexto, 56.0f, 194.0f, 0.44f, COLOR_TEXTO_CLARO, "Volver", 0.60f);
        return;
    }

    // Retos QR
    InterfazPantallas::dibujarBotonTexturizado(20.0f, 40.0f, 280.0f, 34.0f, 0.45f, IndiceSpriteUiHud::UiBotonActivo, gestorSprites);
    dibujarTextoSimple(buferTexto, 56.0f, 49.0f, 0.44f, COLOR_TEXTO_CLARO, "Generar QR de Reto", 0.60f);

    InterfazPantallas::dibujarBotonTexturizado(
        20.0f, 88.0f, 280.0f, 34.0f, 0.45f,
        gestorQr.estaEscaneando() ? IndiceSpriteUiHud::UiBotonOscuro : IndiceSpriteUiHud::UiBotonVerde,
        gestorSprites
    );
    dibujarTextoSimple(buferTexto, 42.0f, 97.0f, 0.44f, COLOR_TEXTO_CLARO,
                       gestorQr.estaEscaneando() ? "Detener Camara (quirc)" : "Escanear QR (Camara 3DS)", 0.60f);

    InterfazPantallas::dibujarBotonTexturizado(20.0f, 188.0f, 120.0f, 28.0f, 0.45f, IndiceSpriteUiHud::UiBotonOscuro, gestorSprites);
    dibujarTextoSimple(buferTexto, 56.0f, 194.0f, 0.44f, COLOR_TEXTO_CLARO, "Volver", 0.60f);
}

} // namespace Ajedrez3DS
