#pragma once

#include "conectividad/GestorQR.hpp"
#include "conectividad/GestorStreetPass.hpp"
#include "entrada/GestorDeEntrada.hpp"
#include "graficos/GestorDeSprites.hpp"
#include "modos/GestorDeProgreso.hpp"
#include "oponentes/OponenteLichess.hpp"
#include "oponentes/OponenteLocalUDS.hpp"

#include <citro2d.h>
#include <cstdint>
#include <string>
#include <vector>

namespace Ajedrez3DS {

enum class SubpantallaConectividad : uint8_t {
    HubPrincipal = 0,
    LichessOnline,
    LocalWirelessUDS,
    StreetPassBuzon,
    RetosCodigoQR
};

enum class AccionConectividad : uint8_t {
    Ninguna = 0,
    VolverAlMenu,
    IniciarPartidaLichess,
    IniciarPartidaUDSAnfitrion,
    IniciarPartidaUDSInvitado,
    AbrirRetoEnEntrenador
};

/**
 * @brief Interfaz modular del Paso 5 (Online Lichess Board API, Wireless Local UDS,
 *        StreetPass cecd y Generador/Escaner de Retos por Codigo QR).
 */
class EscenasConectividad {
public:
    void preparar(OponenteLichess& lichess,
                  GestorStreetPass& streetPass,
                  GestorQR& gestorQr,
                  const GestorDeProgreso& progreso);

    AccionConectividad actualizar(const EstadoEntrada& entrada,
                                  OponenteLichess& lichess,
                                  OponenteLocalUDS& localUds,
                                  GestorStreetPass& streetPass,
                                  GestorQR& gestorQr,
                                  const GestorDeProgreso& progreso,
                                  std::string& fenRetoSalida,
                                  std::string& tituloRetoSalida,
                                  std::string& solucionRetoSalida,
                                  bool& reprodujoClic);

    void dibujarSuperior(C2D_TextBuf buferTexto,
                         const GestorDeSprites& gestorSprites,
                         const OponenteLichess& lichess,
                         const OponenteLocalUDS& localUds,
                         const GestorQR& gestorQr);

    void dibujarInferior(C2D_TextBuf buferTexto,
                         const GestorDeSprites& gestorSprites,
                         const OponenteLichess& lichess,
                         const OponenteLocalUDS& localUds,
                         const GestorQR& gestorQr);

private:
    void dibujarTextoSimple(C2D_TextBuf buferTexto,
                            float x,
                            float y,
                            float escala,
                            uint32_t color,
                            const char* texto,
                            float profundidadZ = 0.90f);

    SubpantallaConectividad        subpantalla_        = SubpantallaConectividad::HubPrincipal;
    int                            indiceHub_          = 0; // 0: Lichess, 1: UDS, 2: StreetPass, 3: QR, 4: Volver
    int                            pestanaLichess_     = 0; // 0: Buscar, 1: Vs IA, 2: Amigo/Activa
    int                            indiceRitmoLichess_ = 0; // 0..8 (10+0..30+20, 1d, 3d, 7d)
    bool                           lichessPorPuntos_   = false;
    int                            varianteLichess_    = 0; // 0: Estandar, 1: Colina, 2: Horda, 3: Atomico
    int                            nivelIALichess_     = 1; // 1..8
    int                            colorIALichess_     = 0; // 0: Aleatorio, 1: Blancas, 2: Negras
    int                            ritmoIALichess_     = 1; // 0: 5+0, 1: 10+0, 2: 15+10
    bool                           modoLoginLichess_   = false;
    std::vector<TarjetaStreetPass> tarjetasStreetPass_;
    int                            indiceTarjetaSP_   = 0;
    std::string                    mensajeStreetPass_ = "Pulsa Sincronizar para revisar cecd.";
};

} // namespace Ajedrez3DS
