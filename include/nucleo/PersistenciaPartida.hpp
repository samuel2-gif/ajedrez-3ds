#pragma once

#include "ajedrez/HistorialPartida.hpp"

#include <string>
#include <vector>

namespace Ajedrez3DS {

/**
 * @brief Instantanea serializable de una partida en curso (sdmc:/3ds/chess_3ds/autosave.json).
 */
struct DatosAutoguardado {
    std::string              notacionFen;
    std::vector<std::string> jugadasUCI;
    int                      segundosBlancas    = 600;
    int                      segundosNegras     = 600;
    int                      incrementoSegundos = 0;
    bool                     modoTintaPermitido = true;
    bool                     sonidoHabilitado   = true;
    int                      indiceBotNegras    = -1; // -1 = Pass & Play, >= 0 = rival IA
};

/**
 * @brief Registro de un error grave (??) guardado en el Diario de Errores (errores.json).
 */
struct RegistroErrorGrave {
    std::string titulo;
    std::string notacionFen;
    std::string jugadaErroneaUCI;
    std::string mejorJugadaUCI;
};

/**
 * @brief Gestiona la persistencia JSON ligera en tarjeta SD (sin excepciones ni dependencias externas):
 *        - autosave.json: autoguardado tras cada jugada y al suspender la consola (aptHook).
 *        - fantasma.json: libro personal con las aperturas frecuentes del jugador.
 *        - errores.json: diario de metidas de pata (??) rejugables en el Entrenador.
 */
class PersistenciaPartida {
public:
    // --- Autoguardado (autosave.json) ---
    static bool existeAutoguardado();
    static bool guardarAutoguardado(const DatosAutoguardado& datos);
    static bool escribirAutoguardadoBruto(const char* jsonTexto);
    static bool cargarAutoguardado(DatosAutoguardado& salida);
    static void eliminarAutoguardado();

    /**
     * @brief Escapa comillas dobles, barras invertidas y saltos de linea para JSON valido.
     */
    static std::string sanitizarTextoJson(const std::string& texto);

    // --- Tu Fantasma (fantasma.json) ---
    static bool registrarAperturaEnFantasma(const HistorialPartida& historial);
    static std::string consultarJugadaFantasma(const std::vector<std::string>& historialUCI);

    // --- Diario de Errores (errores.json) ---
    static bool registrarErrorGrave(const RegistroErrorGrave& error);
    static std::vector<RegistroErrorGrave> cargarDiarioErrores();
};

} // namespace Ajedrez3DS
