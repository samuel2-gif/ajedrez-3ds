#pragma once

#include <array>
#include <citro2d.h>
#include <cstdint>
#include <string>

namespace Ajedrez3DS {

/**
 * @brief Paleta de tintes RGB editable en tiempo real desde la pantalla PERSONALIZAR.
 *
 * Usa modulacion de color nativa de citro2d (cero VRAM adicional).
 * El valor blanco (255, 255, 255) deja la textura original de madera sin alterar.
 */
struct PaletaTemaRGB {
    uint8_t casillaClaraR  = 255;
    uint8_t casillaClaraG  = 255;
    uint8_t casillaClaraB  = 255;

    uint8_t casillaOscuraR = 255;
    uint8_t casillaOscuraG = 255;
    uint8_t casillaOscuraB = 255;

    uint8_t tintaR         = 255;
    uint8_t tintaG         = 224;
    uint8_t tintaB         = 96;

    void restablecerPorDefecto() {
        casillaClaraR = 255; casillaClaraG = 255; casillaClaraB = 255;
        casillaOscuraR = 255; casillaOscuraG = 255; casillaOscuraB = 255;
        tintaR = 255; tintaG = 224; tintaB = 96;
    }

    bool tieneTinteCasillaClara() const {
        return casillaClaraR != 255 || casillaClaraG != 255 || casillaClaraB != 255;
    }

    bool tieneTinteCasillaOscura() const {
        return casillaOscuraR != 255 || casillaOscuraG != 255 || casillaOscuraB != 255;
    }

    uint32_t obtenerColorCasillaClara() const {
        return C2D_Color32(casillaClaraR, casillaClaraG, casillaClaraB, 255);
    }

    uint32_t obtenerColorCasillaOscura() const {
        return C2D_Color32(casillaOscuraR, casillaOscuraG, casillaOscuraB, 255);
    }

    uint32_t obtenerColorTinta() const {
        return C2D_Color32(tintaR, tintaG, tintaB, 235);
    }
};

/**
 * @brief Administra el perfil del jugador, logros, cosmeticos desbloqueados,
 *        editor de paleta RGB y lectura segura del podometro (ptmuInit) con tope diario.
 *
 * Persiste toda la informacion en sdmc:/3ds/chess_3ds/progreso.json.
 * Politica inclusiva: cada cosmetico puede desbloquearse tanto acumulando pasos
 * diarios (hasta 1000 pasos/dia) como ganando partidas o resolviendo retos tacticos,
 * garantizando 100% de acceso en emuladores como Azahar sin podometro.
 */
class GestorDeProgreso {
public:
    static constexpr int TOTAL_COSMETICOS       = 8;
    static constexpr int TOTAL_BLOQUES_ACADEMIA = 8;
    static constexpr int TOTAL_TANDAS_ACADEMIA  = 23;

    bool cargarDesdeSD();
    bool guardarEnSD() const;

    /**
     * @brief Consulta PTMU_GetTotalStepCount() de forma segura y canjea hasta
     *        TOPE_PASOS_DIARIOS_PODOMETRO pasos del dia actual hacia puntos de desbloqueo.
     */
    void sincronizarPodometroSeguro();

    void registrarPartidaGanada();
    void registrarRetoResuelto();
    void registrarLeccionCompletada(int idLeccion, bool sinPistas);
    void evaluarDesbloqueosAutomaticos();

    bool estaLeccionCompletada(int idLeccion) const;
    bool fueLeccionSinPistas(int idLeccion) const;
    int  contarLeccionesCompletadasEnRango(int idInicio, int idFin) const;

    // Progreso modular de la Academia de 8 Bloques (23 tandas, 135 lecciones + 8 Logros Reales)
    void registrarLeccionAcademia(int bloque,
                                  int tandaGlobal,
                                  int indiceEnTanda,
                                  int totalEnTanda,
                                  int tandaInicioBloque,
                                  int cantidadTandasBloque,
                                  bool& outTandaRecienCompletada,
                                  bool& outLogroBloqueRecienDesbloqueado);
    bool estaLeccionTandaCompletada(int tandaGlobal, int indiceEnTanda) const;
    int  contarLeccionesTandaCompletadas(int tandaGlobal, int totalEnTanda) const;
    int  contarLeccionesBloqueCompletadas(int tandaInicioBloque, int cantidadTandasBloque, int tamanoTanda) const;
    bool estaTandaCompletada(int tandaGlobal) const;
    bool estaTandaDesbloqueada(int tandaGlobal, int tandaInicioBloque) const;
    bool tieneLogroBloque(int bloque) const;
    int  contarLogrosBloque() const;
    static const char* obtenerNombreLogroBloque(int bloque);

    bool estaCosmeticoDesbloqueado(int indiceCeroA7) const;
    int  obtenerPuntosTotalesDesbloqueo() const;
    int  obtenerPuntosRequeridosParaCosmetico(int indiceCeroA7) const;
    static const char* obtenerNombreCosmetico(int indiceCeroA7);

    // Consultas y ajustes del perfil
    uint8_t obtenerCosmeticoEquipado() const { return cosmeticoEquipado_; } // 0 = Ninguno, 1..8 = cosmeticos.t3x
    void    establecerCosmeticoEquipado(uint8_t idCosmetico);

    int  obtenerPartidasGanadas() const { return partidasGanadas_; }
    int  obtenerRetosResueltos() const { return retosResueltos_; }
    int  obtenerPasosAcumuladosTotales() const { return pasosCanjeadosTotales_; }
    int  obtenerPasosCanjeadosHoy() const { return pasosCanjeadosHoy_; }
    bool estaPodometroDisponible() const { return podometroDisponible_; }

    PaletaTemaRGB&       obtenerPaletaEditable() { return paleta_; }
    const PaletaTemaRGB& obtenerPaleta() const { return paleta_; }

    // Selecciones activas de contenido personalizado instalado en SD (vacio = romfs por defecto)
    const std::string& obtenerRutaMusicaPersonalizada() const { return rutaMusicaPersonalizada_; }
    const std::string& obtenerPackSfxPersonalizado() const { return packSfxPersonalizado_; }
    const std::string& obtenerRutaPiezasPersonalizadas() const { return rutaPiezasPersonalizadas_; }
    const std::string& obtenerRutaCosmeticosPersonalizados() const { return rutaCosmeticosPersonalizados_; }
    const std::string& obtenerRutaMenuPersonalizado() const { return rutaMenuPersonalizado_; }
    const std::string& obtenerTituloInicioPersonalizado() const { return tituloInicioPersonalizado_; }

    void establecerRutaMusicaPersonalizada(const std::string& ruta) { rutaMusicaPersonalizada_ = ruta; }
    void establecerPackSfxPersonalizado(const std::string& pack) { packSfxPersonalizado_ = pack; }
    void establecerRutaPiezasPersonalizadas(const std::string& ruta) { rutaPiezasPersonalizadas_ = ruta; }
    void establecerRutaCosmeticosPersonalizados(const std::string& ruta) { rutaCosmeticosPersonalizados_ = ruta; }
    void establecerRutaMenuPersonalizado(const std::string& ruta) { rutaMenuPersonalizado_ = ruta; }
    void establecerTituloInicioPersonalizado(const std::string& titulo) { tituloInicioPersonalizado_ = titulo; }

private:
    static int obtenerFechaHoyYYYYMMDD();

    int           partidasGanadas_             = 0;
    int           retosResueltos_              = 0;
    int           pasosCanjeadosTotales_       = 0;
    int           pasosCanjeadosHoy_           = 0;
    int           fechaUltimoCanje_            = 0;
    uint32_t      ultimoTotalPasosHardware_    = 0;
    bool          podometroDisponible_         = false;

    uint8_t       cosmeticoEquipado_           = 0;    // 0 = Ninguno, 1..8 = IndiceSpriteCosmetico + 1
    uint32_t      mascaraDesbloqueados_        = 0x03; // Primeros 2 cosmeticos disponibles desde el inicio
    uint32_t      mascaraLeccionesCompletadas_ = 0;    // Bit (id-1): leccion completada
    uint32_t      mascaraLeccionesSinPistas_   = 0;    // Bit (id-1): completada sin errores ni solucion
    uint32_t      mascaraTandasCompletadas_    = 0;    // Bits 0..22: tanda completada en Academia
    uint8_t       mascaraLogrosBloque_         = 0;    // Bits 0..7: logro real por bloque completado
    std::array<uint16_t, TOTAL_TANDAS_ACADEMIA> mascaraLeccionesTanda_{};
    PaletaTemaRGB paleta_;

    std::string   rutaMusicaPersonalizada_;
    std::string   packSfxPersonalizado_;
    std::string   rutaPiezasPersonalizadas_;
    std::string   rutaCosmeticosPersonalizados_;
    std::string   rutaMenuPersonalizado_;
    std::string   tituloInicioPersonalizado_;
};

} // namespace Ajedrez3DS
