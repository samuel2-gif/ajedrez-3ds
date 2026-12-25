#pragma once

#include "oponentes/IOponente.hpp"

#include <3ds.h>
#include <cstdint>
#include <string>

namespace Ajedrez3DS {

/**
 * @brief Estado de la conexion inalambrica local (UDS) entre dos Nintendo 3DS.
 */
enum class EstadoLocalUDS : uint8_t {
    Inactivo = 0,
    NoDisponible,
    EsperandoInvitado,
    BuscandoSala,
    Conectado,
    Error
};

/**
 * @brief Multijugador local inalambrico sin Internet usando el servicio UDS de libctru.
 *
 * - Anfitrion (Blancas): crea una sala UDS y espera la conexion del invitado.
 * - Invitado (Negras): escanea balizas UDS cercanas y se une a la sala.
 * - Transmite cadenas UCI compactas ("e2e4", "e7e8q") con lectura no bloqueante
 *   (udsPullPacket) para mantener 60 FPS estables.
 * - Degradacion segura: si udsInit() falla en emulador, informa limpiamente sin crashear.
 */
class OponenteLocalUDS final : public IOponente {
public:
    OponenteLocalUDS() = default;
    ~OponenteLocalUDS() override;

    OponenteLocalUDS(const OponenteLocalUDS&) = delete;
    OponenteLocalUDS& operator=(const OponenteLocalUDS&) = delete;

    bool iniciarComoAnfitrion();
    bool buscarYUnirseComoInvitado();
    void cerrarConexion();

    /**
     * @brief Envia la jugada local UCI por UDS a la consola rival.
     */
    bool enviarJugadaLocal(const std::string& jugadaUCI);

    /**
     * @brief Consulta paquetes entrantes sin bloquear (llamar en cada fotograma).
     */
    void actualizarRecepcionNoBloqueante();

    // Interfaz IOponente
    void solicitarJugada(const std::string& notacionFen,
                         const Tablero& tableroActual) override;
    bool estaPensando() const override;
    bool tieneJugadaLista() const override;
    std::string obtenerJugadaUCI() override;
    void cancelarBusqueda() override;
    const char* obtenerNombre() const override;
    bool esHumanoLocal() const override { return false; }

    EstadoLocalUDS     obtenerEstado() const { return estado_; }
    const std::string& obtenerMensajeEstado() const { return mensajeEstado_; }
    bool               esAnfitrion() const { return esAnfitrion_; }

private:
    bool inicializarServicioUDS();

    bool              udsInicializado_    = false;
    bool              redActiva_          = false;
    bool              esAnfitrion_        = false;
    udsNetworkStruct  redUds_{};
    udsBindContext    contextoBind_{};

    EstadoLocalUDS    estado_             = EstadoLocalUDS::Inactivo;
    std::string       mensajeEstado_      = "Listo para conexion local UDS.";
    bool              esperandoJugada_    = false;
    std::string       jugadaRecibidaUCI_;
};

} // namespace Ajedrez3DS
