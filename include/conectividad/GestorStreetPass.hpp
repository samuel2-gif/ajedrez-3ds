#pragma once

#include "modos/GestorDeProgreso.hpp"

#include <3ds.h>
#include <cstdint>
#include <string>
#include <vector>

namespace Ajedrez3DS {

/**
 * @brief Estructura binaria compacta de Tarjeta de Jugador para intercambio StreetPass (cecd).
 */
struct TarjetaStreetPassBinaria {
    char     firma[4];          // "C3SP"
    uint8_t  idAvatar;          // 0..6 (personajes.t3x)
    uint8_t  idCosmetico;       // 0..8 (cosmeticos.t3x)
    uint16_t eloOffline;        // ELO estimado del jugador
    char     nombre[24];
    char     puzzleFen[96];
    char     solucionUCI[8];
};

/**
 * @brief Representacion en memoria de una tarjeta recibida por StreetPass (streetpass_recibidos.json).
 */
struct TarjetaStreetPass {
    std::string nombre;
    uint8_t     idAvatar    = 0;
    uint8_t     idCosmetico = 0;
    int         eloOffline  = 1200;
    std::string puzzleFen;
    std::string solucionUCI;
};

/**
 * @brief Gestiona el buzon StreetPass (cecdInit) y la persistencia local de tarjetas recibidas
 *        en sdmc:/3ds/chess_3ds/streetpass_recibidos.json.
 *
 * Degrada de forma segura si cecd no esta disponible en emulador.
 */
class GestorStreetPass {
public:
    bool inicializarServicioSeguro();
    void finalizarServicio();

    /**
     * @brief Empaqueta la Tarjeta de Jugador local y consulta el buzon StreetPass (cecd).
     */
    std::string sincronizarBuzon(const GestorDeProgreso& progreso);

    /**
     * @brief Empaqueta los datos locales en la estructura binaria compacta para StreetPass.
     */
    static TarjetaStreetPassBinaria empaquetarTarjetaLocal(const GestorDeProgreso& progreso);

    static std::vector<TarjetaStreetPass> cargarTarjetasRecibidas();
    static bool guardarTarjetaRecibida(const TarjetaStreetPass& tarjeta);

    bool estaCecdDisponible() const { return cecdDisponible_; }

private:
    Handle manejadorCecd_  = 0;
    bool   cecdDisponible_ = false;
};

} // namespace Ajedrez3DS
