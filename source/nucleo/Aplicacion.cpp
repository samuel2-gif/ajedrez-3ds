#include "nucleo/Aplicacion.hpp"

#include "ajedrez/ValidadorReglas.hpp"
#include "nucleo/Constantes.hpp"

#include <3ds.h>
#include <citro2d.h>
#include <citro3d.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace Ajedrez3DS {

namespace {

constexpr int UMBRAL_DESPLAZAMIENTO_ARRASTRE_PX = 5;
constexpr int FOTOGRAMAS_UMBRAL_ARRASTRE        = 7;

int convertirPiezaASectorRadial(TipoPieza pieza) {
    switch (pieza) {
        case TipoPieza::Dama:    return 0;
        case TipoPieza::Caballo: return 1;
        case TipoPieza::Torre:   return 2;
        case TipoPieza::Alfil:   return 3;
        default:                 return -1;
    }
}

TipoPieza convertirSectorRadialAPieza(int sector) {
    switch (sector) {
        case 0:  return TipoPieza::Dama;
        case 1:  return TipoPieza::Caballo;
        case 2:  return TipoPieza::Torre;
        case 3:  return TipoPieza::Alfil;
        default: return TipoPieza::Dama;
    }
}

} // namespace

void Aplicacion::callbackAptHook(APT_HookType tipoEvento, void* parametro) {
    if (parametro == nullptr) {
        return;
    }
    auto* app = static_cast<Aplicacion*>(parametro);

    if (tipoEvento == APTHOOK_ONSUSPEND) {
        if (app->estadoActual_ == EstadoAplicacion::EnPartida ||
            app->estadoActual_ == EstadoAplicacion::Pausa ||
            app->estadoActual_ == EstadoAplicacion::CoronandoPeon ||
            app->estadoActual_ == EstadoAplicacion::PrivacidadNiebla) {
            // Serializacion en bufer estatico jsonAutosave_[4096] sin asignaciones en heap
            app->guardarAutoguardadoActual(true);
        }
        // En Niebla de Guerra, cerrar la tapa (o interruptor Sleep en 2DS) prepara el relevo de turno
        if (app->estadoActual_ == EstadoAplicacion::PrivacidadNiebla) {
            app->tapaCerradaEnNiebla_ = true;
        }
    } else if (tipoEvento == APTHOOK_ONRESTORE) {
        if (app->estadoActual_ == EstadoAplicacion::PrivacidadNiebla && app->tapaCerradaEnNiebla_) {
            app->tapaCerradaEnNiebla_  = false;
            app->revelarTurnoTrasTapa_ = true;
        }
    }
}

bool Aplicacion::inicializar() {
    gfxInitDefault();
    const Result resRomfs = romfsInit();

    APT_CheckNew3DS(&esNew3DS_);
    if (esNew3DS_) {
        osSetSpeedupEnable(true);
    }
    // Habilitar cuota oficial de CPU en nucleo 1 para hilos secundarios (Stockfish, Analizador, QR, Red)
    APT_SetAppCpuTimeLimit(30);

    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
    C2D_Prepare();

    if (!interfazPantallas_.inicializar()) {
        return false;
    }

    ajustes_.cargarDesdeSD();
    progreso_.cargarDesdeSD();
    progreso_.sincronizarPodometroSeguro();
    configuracion_.nombreTemaActivo = ajustes_.nombreTema;

    if (R_FAILED(resRomfs) || !gestorSprites_.cargarRecursos(configuracion_.nombreTemaActivo)) {
        mensajeEstado_ = "Error al cargar atlas .t3x desde romfs:/gfx/";
    }
    if (!progreso_.obtenerRutaPiezasPersonalizadas().empty()) {
        gestorSprites_.establecerHojaPiezasPersonalizada(progreso_.obtenerRutaPiezasPersonalizadas());
    }
    if (!progreso_.obtenerRutaCosmeticosPersonalizados().empty()) {
        gestorSprites_.establecerHojaCosmeticosPersonalizada(progreso_.obtenerRutaCosmeticosPersonalizados());
    }
    if (!progreso_.obtenerRutaMenuPersonalizado().empty()) {
        gestorSprites_.establecerHojaMenuPersonalizada(progreso_.obtenerRutaMenuPersonalizado());
    }

    const std::string temaAudioInicial = !progreso_.obtenerPackSfxPersonalizado().empty()
                                             ? progreso_.obtenerPackSfxPersonalizado()
                                             : configuracion_.nombreTemaActivo;
    bancoDeAudio_.inicializar(temaAudioInicial);
    if (!progreso_.obtenerRutaMusicaPersonalizada().empty()) {
        bancoDeAudio_.establecerMusicaPersonalizada(progreso_.obtenerRutaMusicaPersonalizada());
    }
    aplicarVolumenesActuales();

    // Inicializar microfono de forma segura (degrada si el emulador no tiene mic)
    detectorMicrofono_.inicializar();

    // Iniciar hilo ligero de E/S para autoguardado no bloqueante en SD
    iniciarHiloAutosave();

    // Registrar aptHook para autoguardado automatico al suspender/cerrar la tapa de la 3DS
    aptHook(&ganchoApt_, &Aplicacion::callbackAptHook, this);

    jugadorBlancas_ = std::make_unique<OponenteHumano>("Blancas");
    jugadorNegras_  = std::make_unique<OponenteHumano>("Negras");

    // Arrancar en Pantalla de Inicio dedicada con fundido suave desde negro
    cambiarEstado(EstadoAplicacion::PantallaTitulo);
    faseTransicion_ = FaseTransicion::FundidoEntrada;
    alfaTransicion_ = 1.0f;
    inicializada_ = true;
    return true;
}

void Aplicacion::aplicarVolumenesActuales() {
    const float factorSilencio = (estadoActual_ == EstadoAplicacion::EnPartida ||
                                  estadoActual_ == EstadoAplicacion::CoronandoPeon ||
                                  estadoActual_ == EstadoAplicacion::Pausa)
                                     ? (opcionesPartida_.sonidoHabilitado ? 1.0f : 0.0f)
                                     : 1.0f;

    bancoDeAudio_.establecerVolumenMusica((static_cast<float>(ajustes_.volumenMusicaPorcentaje) / 100.0f) * factorSilencio);
    bancoDeAudio_.establecerVolumenEfectos((static_cast<float>(ajustes_.volumenEfectosPorcentaje) / 100.0f) * factorSilencio);
}

void Aplicacion::solicitarTransicion(EstadoAplicacion nuevoEstado) {
    estadoPendienteTransicion_ = nuevoEstado;
    if (faseTransicion_ == FaseTransicion::Ninguna) {
        faseTransicion_ = FaseTransicion::FundidoSalida;
        alfaTransicion_ = 0.0f;
    } else if (faseTransicion_ == FaseTransicion::FundidoEntrada) {
        faseTransicion_ = FaseTransicion::FundidoSalida;
    }
}

void Aplicacion::actualizarTransicion() {
    // ~180 ms totales a 60 FPS (~6 frames salida + ~6 frames entrada)
    constexpr float PASO_ALFA = 1.0f / 6.0f;
    if (faseTransicion_ == FaseTransicion::FundidoSalida) {
        alfaTransicion_ += PASO_ALFA;
        if (alfaTransicion_ >= 1.0f) {
            alfaTransicion_ = 1.0f;
            cambiarEstado(estadoPendienteTransicion_);
            faseTransicion_ = FaseTransicion::FundidoEntrada;
        }
    } else if (faseTransicion_ == FaseTransicion::FundidoEntrada) {
        alfaTransicion_ -= PASO_ALFA;
        if (alfaTransicion_ <= 0.0f) {
            alfaTransicion_ = 0.0f;
            faseTransicion_ = FaseTransicion::Ninguna;
        }
    }
}

void Aplicacion::cambiarEstado(EstadoAplicacion nuevoEstado) {
    estadoActual_ = nuevoEstado;

    // Gestion estricta de VRAM por escena para Old 3DS:
    // - menu.t3x solo en pantallas de menu y pantalla de titulo
    // - personajes.t3x solo en SelectorBot, Entrenador o partida contra Bot
    // - cosmeticos.t3x solo en Personalizar o en partida con cosmetico equipado
    // - mutadores.t3x solo en SelectorArcade o en partida con variantes/mutadores activos
    const bool necesitaMenu = (nuevoEstado == EstadoAplicacion::PantallaTitulo ||
                               nuevoEstado == EstadoAplicacion::MenuPrincipal ||
                               nuevoEstado == EstadoAplicacion::ConfigPartida ||
                               nuevoEstado == EstadoAplicacion::Ajustes);
    if (necesitaMenu) gestorSprites_.cargarHojaMenu();
    else              gestorSprites_.liberarHojaMenu();

    const bool necesitaPersonajes = (nuevoEstado == EstadoAplicacion::SelectorBot ||
                                     nuevoEstado == EstadoAplicacion::Entrenador ||
                                     (jugandoContraBot_ && (nuevoEstado == EstadoAplicacion::EnPartida ||
                                                            nuevoEstado == EstadoAplicacion::Pausa ||
                                                            nuevoEstado == EstadoAplicacion::CoronandoPeon)));
    if (necesitaPersonajes) gestorSprites_.cargarHojaPersonajes();
    else                    gestorSprites_.liberarHojaPersonajes();

    const bool enJuego = (nuevoEstado == EstadoAplicacion::EnPartida ||
                          nuevoEstado == EstadoAplicacion::CoronandoPeon ||
                          nuevoEstado == EstadoAplicacion::Pausa ||
                          nuevoEstado == EstadoAplicacion::PrivacidadNiebla ||
                          nuevoEstado == EstadoAplicacion::FinPartida);

    const bool necesitaCosmeticos = (nuevoEstado == EstadoAplicacion::Personalizar) ||
                                    (enJuego && progreso_.obtenerCosmeticoEquipado() != 0);
    if (necesitaCosmeticos) gestorSprites_.cargarHojaCosmeticos();
    else                    gestorSprites_.liberarHojaCosmeticos();

    const bool necesitaMutadores = (nuevoEstado == EstadoAplicacion::SelectorArcade) ||
                                   (nuevoEstado == EstadoAplicacion::ManualArcade) ||
                                   (enJuego && configuracion_.tieneMutadoresActivos());
    if (necesitaMutadores) gestorSprites_.cargarHojaMutadores();
    else                   gestorSprites_.liberarHojaMutadores();

    gfxSet3D(nuevoEstado == EstadoAplicacion::Entrenador);

    if (nuevoEstado == EstadoAplicacion::PantallaTitulo) {
        aplicarVolumenesActuales();
        bancoDeAudio_.cambiarContexto(ContextoAudio::Menu);
    } else if (nuevoEstado == EstadoAplicacion::MenuPrincipal) {
        if (jugadorBlancas_) jugadorBlancas_->cancelarBusqueda();
        if (jugadorNegras_)  jugadorNegras_->cancelarBusqueda();
        hayAutoguardado_ = PersistenciaPartida::existeAutoguardado();
        escenasMenu_.reiniciarNavegacion();
        aplicarVolumenesActuales();
        bancoDeAudio_.cambiarContexto(ContextoAudio::Menu);
    } else if (nuevoEstado == EstadoAplicacion::Ajustes) {
        escenasMenu_.prepararPantallaAjustes(ajustes_);
    } else if (nuevoEstado == EstadoAplicacion::SelectorBot) {
        escenasEntrenador_.prepararSelectorBot();
    } else if (nuevoEstado == EstadoAplicacion::SelectorArcade) {
        escenasArcade_.prepararSelectorArcade();
    } else if (nuevoEstado == EstadoAplicacion::Conectividad) {
        escenasConectividad_.preparar(oponenteLichess_, gestorStreetPass_, gestorQr_, progreso_);
    } else if (nuevoEstado == EstadoAplicacion::Personalizar) {
        progreso_.sincronizarPodometroSeguro();
        escenasArcade_.prepararPersonalizar(progreso_);
    } else if (nuevoEstado == EstadoAplicacion::EnPartida) {
        estadoVisual_.paletaActiva = progreso_.obtenerPaleta();
        motorArcade_.actualizarEstadoVisual(tablero_, configuracion_, estadoVisual_.variantes,
                                        jugandoContraBot_ ? colorJugadorHumano_ : ColorPieza::Ninguno);
        aplicarVolumenesActuales();
        bancoDeAudio_.cambiarContexto(ContextoAudio::PartidaCalma);
    }
}

void Aplicacion::reiniciarTableroYEstado() {
    motorArcade_.prepararTableroInicial(tablero_, configuracion_, progreso_.obtenerCosmeticoEquipado());
    historial_.limpiar();
    posicionesFenRepeticion_.clear();
    registrarYVerificarTripleRepeticion();
    lienzoDeTinta_.limpiar();
    modoTintaFijo_        = false;
    tapaCerradaEnNiebla_  = false;
    revelarTurnoTrasTapa_ = false;

    estadoPartida_         = EstadoPartida::EnCurso;
    segundosBlancas_       = opcionesPartida_.obtenerSegundosIniciales();
    segundosNegras_        = opcionesPartida_.obtenerSegundosIniciales();
    incrementoSegundos_    = opcionesPartida_.obtenerIncrementoSegundos();
    contadorFotogramasSeg_ = 0;

    estadoVisual_               = EstadoVisualTablero{};
    estadoVisual_.casillaCursor = Casilla{6, 4};
    estadoVisual_.paletaActiva  = progreso_.obtenerPaleta();
    motorArcade_.actualizarEstadoVisual(tablero_, configuracion_, estadoVisual_.variantes,
                                        jugandoContraBot_ ? colorJugadorHumano_ : ColorPieza::Ninguno);

    estadoModales_                 = EstadoModalesUI{};
    movimientoPendienteCoronacion_ = Movimiento{};
    arrastreRadialActivo_          = false;
    toquePendienteArrastre_        = false;
    casillaOrigenPosibleArrastre_  = Casilla{-1, -1};
    fotogramasToqueMantenido_      = 0;

    if (jugadorBlancas_) jugadorBlancas_->cancelarBusqueda();
    if (jugadorNegras_)  jugadorNegras_->cancelarBusqueda();
    turnoSolicitado_             = false;
    tiempoInicioTurnoOponenteMs_ = 0;
    animacionOponenteEnCurso_    = false;
    jaquePendienteFinAnimacion_  = false;
}

void Aplicacion::iniciarPartidaLocal() {
    // Limpiar variantes arcade y banderas de red al iniciar Pass & Play clasico
    configuracion_.esPartidaEnLinea                = false;
    configuracion_.modoReyDeLaColina               = false;
    configuracion_.modoHorda                       = false;
    configuracion_.modoNieblaDeGuerra              = false;
    configuracion_.modoAjedrezAtomico              = false;
    configuracion_.mutadorReyConArma               = false;
    configuracion_.mutadorCaballoTeletransportador = false;
    configuracion_.mutadorPeonAriete               = false;

    jugandoContraBot_      = false;
    jugandoArcade_         = false;
    jugandoEnLineaLichess_ = false;
    jugandoLocalUds_       = false;
    colorJugadorHumano_    = ColorPieza::Ninguno;
    indiceBotActivo_       = -1;
    jugadorBlancas_        = std::make_unique<OponenteHumano>("Blancas");
    jugadorNegras_         = std::make_unique<OponenteHumano>("Negras");

    reiniciarTableroYEstado();
    estadoVisual_.tableroInvertido = false;
    mensajeEstado_ = opcionesPartida_.modoTintaPermitido
                         ? "Pass & Play: toca/arrastra. Manten L o Tinta para anotar."
                         : "Pass & Play iniciado. Turno de Blancas.";
    solicitarTransicion(EstadoAplicacion::EnPartida);
}

void Aplicacion::iniciarPartidaArcade(const ConfigInicioArcade& configArcade) {
    configuracion_.esPartidaEnLinea = false;
    jugandoArcade_                  = true;
    ultimaConfigArcade_             = configArcade;
    jugandoEnLineaLichess_          = false;
    jugandoLocalUds_                = false;

    ColorPieza bandoHumano = ColorPieza::Blancas;
    if (configArcade.preferenciaColor == PreferenciaColorJugador::Negras) {
        bandoHumano = ColorPieza::Negras;
    } else if (configArcade.preferenciaColor == PreferenciaColorJugador::Aleatorio) {
        bandoHumano = ((osGetTime() & 1ULL) == 0ULL) ? ColorPieza::Blancas : ColorPieza::Negras;
    }

    if (configArcade.contraBot) {
        jugandoContraBot_   = true;
        colorJugadorHumano_ = bandoHumano;
        indiceBotActivo_    = configArcade.indiceBot;
        perfilBotActivo_    = configArcade.perfilBot;
        if (perfilBotActivo_.rutaFotoPersonalizada != nullptr && perfilBotActivo_.rutaFotoPersonalizada[0] != '\0') {
            fotoBotEnPartida_.cargarDesdeNombreSD(perfilBotActivo_.rutaFotoPersonalizada);
        } else {
            fotoBotEnPartida_.liberar();
        }

        // Stockfish 11 soporta variantes con FEN estandar (Colina, Niebla, Atomico sin mutadores ilegales);
        // Horda, Rey Armado y mutadores de movimiento especial usan OponenteMotorPropio calibrado.
        const bool compatibleStockfish =
            perfilBotActivo_.usarStockfish &&
            !configuracion_.modoHorda &&
            !configuracion_.mutadorReyConArma &&
            !configuracion_.mutadorCaballoTeletransportador &&
            !configuracion_.mutadorPeonAriete;
        botActualUsaStockfish_ = compatibleStockfish;

        auto crearOponenteBot = [&]() -> std::unique_ptr<IOponente> {
            if (compatibleStockfish) {
                return std::make_unique<OponenteStockfish>(perfilBotActivo_, esNew3DS_);
            }
            return std::make_unique<OponenteMotorPropio>(perfilBotActivo_, esNew3DS_);
        };

        if (bandoHumano == ColorPieza::Negras) {
            jugadorBlancas_ = crearOponenteBot();
            jugadorNegras_  = std::make_unique<OponenteHumano>("Tu (Negras)");
        } else {
            jugadorBlancas_ = std::make_unique<OponenteHumano>("Tu (Blancas)");
            jugadorNegras_  = crearOponenteBot();
        }

        reiniciarTableroYEstado();
        estadoVisual_.tableroInvertido = (bandoHumano == ColorPieza::Negras);
        mensajeEstado_ = std::string("Arcade Vs. ") + perfilBotActivo_.nombre + "!";
    } else {
        jugandoContraBot_   = false;
        colorJugadorHumano_ = ColorPieza::Ninguno;
        indiceBotActivo_    = -1;
        jugadorBlancas_     = std::make_unique<OponenteHumano>("Blancas");
        jugadorNegras_      = std::make_unique<OponenteHumano>("Negras");

        reiniciarTableroYEstado();
        estadoVisual_.tableroInvertido = (bandoHumano == ColorPieza::Negras);
        mensajeEstado_ = "Modo Arcade Pass & Play iniciado!";
    }

    solicitarTransicion(EstadoAplicacion::EnPartida);
}

void Aplicacion::iniciarPartidaContraBot(const PerfilRivalBot& perfil,
                                         int indiceRival,
                                         PreferenciaColorJugador preferenciaColor) {
    configuracion_.esPartidaEnLinea                = false;
    configuracion_.modoReyDeLaColina               = false;
    configuracion_.modoHorda                       = false;
    configuracion_.modoNieblaDeGuerra              = false;
    configuracion_.modoAjedrezAtomico              = false;
    configuracion_.mutadorReyConArma               = false;
    configuracion_.mutadorCaballoTeletransportador = false;
    configuracion_.mutadorPeonAriete               = false;

    jugandoContraBot_       = true;
    jugandoArcade_          = false;
    jugandoEnLineaLichess_  = false;
    jugandoLocalUds_        = false;
    indiceBotActivo_        = indiceRival;
    perfilBotActivo_        = perfil;
    ultimaPreferenciaColor_ = preferenciaColor;

    ColorPieza bandoHumano = ColorPieza::Blancas;
    if (preferenciaColor == PreferenciaColorJugador::Negras) {
        bandoHumano = ColorPieza::Negras;
    } else if (preferenciaColor == PreferenciaColorJugador::Aleatorio) {
        bandoHumano = ((osGetTime() & 1ULL) == 0ULL) ? ColorPieza::Blancas : ColorPieza::Negras;
    }
    colorJugadorHumano_ = bandoHumano;

    if (perfil.rutaFotoPersonalizada != nullptr && perfil.rutaFotoPersonalizada[0] != '\0') {
        fotoBotEnPartida_.cargarDesdeNombreSD(perfil.rutaFotoPersonalizada);
    } else {
        fotoBotEnPartida_.liberar();
    }

    auto crearBot = [&]() -> std::unique_ptr<IOponente> {
        if (perfil.usarStockfish && !configuracion_.esPartidaEnLinea && !configuracion_.tieneMutadoresActivos()) {
            botActualUsaStockfish_ = true;
            return std::make_unique<OponenteStockfish>(perfil, esNew3DS_);
        }
        botActualUsaStockfish_ = false;
        return std::make_unique<OponenteMotorPropio>(perfil, esNew3DS_);
    };

    if (bandoHumano == ColorPieza::Negras) {
        jugadorBlancas_ = crearBot();
        jugadorNegras_  = std::make_unique<OponenteHumano>("Tu (Negras)");
    } else {
        jugadorBlancas_ = std::make_unique<OponenteHumano>("Tu (Blancas)");
        jugadorNegras_  = crearBot();
    }

    reiniciarTableroYEstado();
    estadoVisual_.tableroInvertido = (bandoHumano == ColorPieza::Negras);
    mensajeEstado_ = std::string(perfil.nombre) + ": \"" + perfil.dialogoInicio + "\"";
    solicitarTransicion(EstadoAplicacion::EnPartida);
}

void Aplicacion::iniciarPartidaEnLineaLichess() {
    // Regla estricta de Fair Play: desactiva motor, barra, flechas, insignias y mutadores
    configuracion_.aplicarModoFairPlayEnLinea();
    const VarianteLichessBoardAPI varLichess = oponenteLichess_.obtenerVarianteActiva();
    if (varLichess == VarianteLichessBoardAPI::ReyDeLaColina) {
        configuracion_.modoReyDeLaColina = true;
    } else if (varLichess == VarianteLichessBoardAPI::Horda) {
        configuracion_.modoHorda = true;
    } else if (varLichess == VarianteLichessBoardAPI::Atomico) {
        configuracion_.modoAjedrezAtomico = true;
    }

    jugandoContraBot_      = false;
    jugandoLocalUds_       = false;
    jugandoEnLineaLichess_ = true;
    indiceBotActivo_       = -1;

    jugadorBlancas_ = std::make_unique<OponenteHumano>("Tu (Lichess)");
    jugadorNegras_.reset();

    reiniciarTableroYEstado();
    estadoVisual_.tableroInvertido = (oponenteLichess_.obtenerColorJugadorLocal() == ColorPieza::Negras);
    mensajeEstado_ = "Lichess Online activo (Fair Play: analisis bloqueado).";
    cambiarEstado(EstadoAplicacion::EnPartida);
}

void Aplicacion::iniciarPartidaLocalUDS(bool comoAnfitrion) {
    configuracion_.esPartidaEnLinea                = false;
    configuracion_.modoReyDeLaColina               = false;
    configuracion_.modoHorda                       = false;
    configuracion_.modoNieblaDeGuerra              = false;
    configuracion_.modoAjedrezAtomico              = false;
    configuracion_.mutadorReyConArma               = false;
    configuracion_.mutadorCaballoTeletransportador = false;
    configuracion_.mutadorPeonAriete               = false;

    jugandoContraBot_      = false;
    jugandoEnLineaLichess_ = false;
    jugandoLocalUds_       = true;
    indiceBotActivo_       = -1;

    jugadorBlancas_ = std::make_unique<OponenteHumano>(comoAnfitrion ? "Anfitrion" : "Invitado");
    jugadorNegras_.reset();

    reiniciarTableroYEstado();
    mensajeEstado_ = comoAnfitrion
                         ? "Wireless Local UDS: eres Anfitrion (Blancas)."
                         : "Wireless Local UDS: eres Invitado (Negras).";
    cambiarEstado(EstadoAplicacion::EnPartida);
}

bool Aplicacion::validarMovimientoConVariantes(Casilla origen, Casilla destino, Movimiento& validadoSalida) const {
    // 1. Priorizar disparo tactico en Rey Armado cuando el modo disparo esta activo o a distancia 2..3
    if (!configuracion_.esPartidaEnLinea &&
        motorArcade_.esDisparoReyArmado(tablero_, origen, destino, configuracion_, estadoVisual_.variantes.modoDisparoReyActivo)) {
        validadoSalida                 = Movimiento{};
        validadoSalida.posicionOrigen  = origen;
        validadoSalida.posicionDestino = destino;
        validadoSalida.esCaptura       = true;
        return true;
    }

    if (ValidadorReglas::esMovimientoLegal(tablero_, origen, destino, validadoSalida)) {
        // 2. En Ajedrez Atomico prohibir capturas suicidas que destruyan al propio Rey
        if (motorArcade_.esCapturaSuicidaAtomica(tablero_, validadoSalida, configuracion_)) {
            return false;
        }
        return true;
    }

    if (!configuracion_.esPartidaEnLinea && configuracion_.tieneMutadoresActivos()) {
        ListaMovimientos combinados;
        ValidadorReglas::generarMovimientosLegalesDesde(tablero_, origen, combinados);
        EstadoVisualVariantes tempVisual;
        motorArcade_.agregarMovimientosExtra(tablero_, origen, configuracion_, combinados, tempVisual);
        for (std::size_t i = 0; i < combinados.cantidad; ++i) {
            if (combinados.elementos[i].posicionDestino == destino) {
                if (motorArcade_.esCapturaSuicidaAtomica(tablero_, combinados.elementos[i], configuracion_)) {
                    return false;
                }
                validadoSalida = combinados.elementos[i];
                return true;
            }
        }
    }
    return false;
}

void Aplicacion::iniciarHiloAutosave() {
    if (hiloAutosave_ != nullptr) {
        return;
    }
    LightLock_Init(&cerrojoAutosave_);
    LightEvent_Init(&eventoAutosave_, RESET_ONESHOT);
    detenerAutosave_   = false;
    autosavePendiente_ = false;

    s32 prioMain = 0x30;
    svcGetThreadPriority(&prioMain, CUR_THREAD_HANDLE);
    s32 prioHilo = prioMain + 5;
    if (prioHilo < 0x18) prioHilo = 0x34;
    if (prioHilo > 0x3F) prioHilo = 0x3F;
    hiloAutosave_ = threadCreate(&Aplicacion::hiloEscrituraAutosave,
                                 this,
                                 16 * 1024,
                                 prioHilo,
                                 -2,
                                 false);
}

void Aplicacion::detenerHiloAutosave() {
    if (hiloAutosave_ == nullptr) {
        return;
    }
    LightLock_Lock(&cerrojoAutosave_);
    detenerAutosave_ = true;
    LightLock_Unlock(&cerrojoAutosave_);
    LightEvent_Signal(&eventoAutosave_);

    threadJoin(hiloAutosave_, U64_MAX);
    threadFree(hiloAutosave_);
    hiloAutosave_ = nullptr;
}

void Aplicacion::hiloEscrituraAutosave(void* argumento) {
    auto* app = static_cast<Aplicacion*>(argumento);
    if (app == nullptr) return;

    char copiaLocal[4096];
    while (true) {
        bool tieneDatos = false;
        bool debeSalir  = false;

        LightLock_Lock(&app->cerrojoAutosave_);
        if (app->autosavePendiente_) {
            std::memcpy(copiaLocal, app->jsonAutosave_, sizeof(copiaLocal));
            copiaLocal[sizeof(copiaLocal) - 1] = '\0';
            app->autosavePendiente_ = false;
            tieneDatos = true;
        } else if (app->detenerAutosave_) {
            debeSalir = true;
        }
        LightLock_Unlock(&app->cerrojoAutosave_);

        if (debeSalir) {
            break;
        }
        if (tieneDatos) {
            PersistenciaPartida::escribirAutoguardadoBruto(copiaLocal);
            continue;
        }
        LightEvent_Wait(&app->eventoAutosave_);
    }
}

void Aplicacion::guardarAutoguardadoActual(bool escribirDirectoEnSuspension) {
    if (historial_.estaVacio()) {
        return;
    }

    // Construir JSON integramente en pila/bufer estatico (cero asignaciones en heap)
    char fenBufer[128] = {0};
    tablero_.escribirNotacionFEN(fenBufer, sizeof(fenBufer));

    char jugadasBufer[2560] = {0};
    std::size_t posJugadas = 0;
    const auto& movs = historial_.obtenerMovimientos();
    for (std::size_t i = 0; i < movs.size(); ++i) {
        char uci[6];
        movs[i].escribirFormatoUCI(uci);
        const std::size_t len = std::strlen(uci);
        if (posJugadas + len + 2 >= sizeof(jugadasBufer)) {
            break;
        }
        if (i > 0) {
            jugadasBufer[posJugadas++] = ' ';
        }
        std::memcpy(jugadasBufer + posJugadas, uci, len);
        posJugadas += len;
    }
    jugadasBufer[posJugadas] = '\0';

    if (escribirDirectoEnSuspension) {
        char buferSuspension[4096];
        std::snprintf(buferSuspension, sizeof(buferSuspension),
                      "{\n"
                      "  \"fen\": \"%s\",\n"
                      "  \"jugadas\": \"%s\",\n"
                      "  \"segundos_blancas\": %d,\n"
                      "  \"segundos_negras\": %d,\n"
                      "  \"incremento\": %d,\n"
                      "  \"modo_tinta\": %s,\n"
                      "  \"sonido\": %s,\n"
                      "  \"indice_bot\": %d\n"
                      "}\n",
                      fenBufer,
                      jugadasBufer,
                      segundosBlancas_,
                      segundosNegras_,
                      incrementoSegundos_,
                      opcionesPartida_.modoTintaPermitido ? "true" : "false",
                      opcionesPartida_.sonidoHabilitado ? "true" : "false",
                      jugandoContraBot_ ? indiceBotActivo_ : -1);
        PersistenciaPartida::escribirAutoguardadoBruto(buferSuspension);
        return;
    }

    LightLock_Lock(&cerrojoAutosave_);
    std::snprintf(jsonAutosave_, sizeof(jsonAutosave_),
                  "{\n"
                  "  \"fen\": \"%s\",\n"
                  "  \"jugadas\": \"%s\",\n"
                  "  \"segundos_blancas\": %d,\n"
                  "  \"segundos_negras\": %d,\n"
                  "  \"incremento\": %d,\n"
                  "  \"modo_tinta\": %s,\n"
                  "  \"sonido\": %s,\n"
                  "  \"indice_bot\": %d\n"
                  "}\n",
                  fenBufer,
                  jugadasBufer,
                  segundosBlancas_,
                  segundosNegras_,
                  incrementoSegundos_,
                  opcionesPartida_.modoTintaPermitido ? "true" : "false",
                  opcionesPartida_.sonidoHabilitado ? "true" : "false",
                  jugandoContraBot_ ? indiceBotActivo_ : -1);
    autosavePendiente_ = true;
    LightLock_Unlock(&cerrojoAutosave_);
    LightEvent_Signal(&eventoAutosave_);
}

bool Aplicacion::registrarYVerificarTripleRepeticion() {
    // Clave de repeticion: los primeros 4 campos del FEN (piezas, turno, enroque, al paso)
    const std::string fenCompleto = tablero_.obtenerNotacionFEN();
    int espacios = 0;
    std::size_t corte = fenCompleto.size();
    for (std::size_t i = 0; i < fenCompleto.size(); ++i) {
        if (fenCompleto[i] == ' ') {
            ++espacios;
            if (espacios == 4) {
                corte = i;
                break;
            }
        }
    }
    const std::string clave = fenCompleto.substr(0, corte);
    posicionesFenRepeticion_.push_back(clave);

    int conteo = 0;
    for (const auto& pos : posicionesFenRepeticion_) {
        if (pos == clave) {
            ++conteo;
        }
    }
    return conteo >= 3;
}

bool Aplicacion::reanudarDesdeAutoguardado() {
    DatosAutoguardado datos;
    if (!PersistenciaPartida::cargarAutoguardado(datos)) {
        return false;
    }

    opcionesPartida_.modoTintaPermitido = datos.modoTintaPermitido;
    opcionesPartida_.sonidoHabilitado   = datos.sonidoHabilitado;

    if (datos.indiceBotNegras >= 0) {
        auto catalogo = OponenteMotorPropio::obtenerCatalogoRivales();
        const std::size_t idx = (static_cast<std::size_t>(datos.indiceBotNegras) < catalogo.size())
                                    ? static_cast<std::size_t>(datos.indiceBotNegras)
                                    : 0;
        iniciarPartidaContraBot(catalogo[idx], static_cast<int>(idx));
    } else {
        iniciarPartidaLocal();
    }

    // Reconstruir tablero, historial y registro de triple repeticion desde las jugadas guardadas
    tablero_.reiniciarPosicionInicial();
    historial_.limpiar();
    posicionesFenRepeticion_.clear();
    registrarYVerificarTripleRepeticion();
    for (const auto& uci : datos.jugadasUCI) {
        Movimiento parsed = Movimiento::desdeFormatoUCI(uci);
        Movimiento validado;
        if (ValidadorReglas::esMovimientoLegal(tablero_, parsed.posicionOrigen, parsed.posicionDestino, validado)) {
            if (parsed.coronacion != TipoPieza::Ninguna) validado.coronacion = parsed.coronacion;
            tablero_.aplicarMovimiento(validado);
            historial_.registrarMovimiento(validado);
            registrarYVerificarTripleRepeticion();
        }
    }
    if (historial_.estaVacio()) {
        tablero_.cargarDesdeFEN(datos.notacionFen);
        posicionesFenRepeticion_.clear();
        registrarYVerificarTripleRepeticion();
    }

    segundosBlancas_    = datos.segundosBlancas;
    segundosNegras_     = datos.segundosNegras;
    incrementoSegundos_ = datos.incrementoSegundos;
    estadoVisual_.ultimoMovimiento = historial_.obtenerUltimoMovimiento();
    estadoPartida_ = ValidadorReglas::evaluarEstadoPartida(tablero_);
    actualizarEstadoVisualJaque();
    mensajeEstado_ = "Partida reanudada desde autosave.json.";
    return true;
}

IOponente* Aplicacion::obtenerOponenteEnTurno() {
    if (jugandoEnLineaLichess_) {
        const bool turnoLocal = (tablero_.obtenerTurnoActual() == oponenteLichess_.obtenerColorJugadorLocal());
        return turnoLocal ? static_cast<IOponente*>(jugadorBlancas_.get())
                          : static_cast<IOponente*>(&oponenteLichess_);
    }
    if (jugandoLocalUds_) {
        const ColorPieza colorLocal = oponenteLocalUds_.esAnfitrion() ? ColorPieza::Blancas : ColorPieza::Negras;
        return (tablero_.obtenerTurnoActual() == colorLocal)
                   ? static_cast<IOponente*>(jugadorBlancas_.get())
                   : static_cast<IOponente*>(&oponenteLocalUds_);
    }
    return (tablero_.obtenerTurnoActual() == ColorPieza::Blancas)
               ? static_cast<IOponente*>(jugadorBlancas_.get())
               : jugadorNegras_.get();
}

void Aplicacion::actualizarAnimacionesYRelojes() {
    escenasMenu_.actualizarAnimacionFondo();
    lienzoDeTinta_.actualizarParticulas();
    MotorVariantesArcade::actualizarAnimaciones(estadoVisual_.variantes);

    if (jugandoLocalUds_ && estadoActual_ == EstadoAplicacion::EnPartida) {
        oponenteLocalUds_.actualizarRecepcionNoBloqueante();
    }

    // Watchdog de tiempo real para Stockfish 11 (Blancas o Negras): max movetime + 250 ms
    if (jugandoContraBot_ &&
        perfilBotActivo_.usarStockfish &&
        tiempoInicioTurnoOponenteMs_ > 0) {
        const bool botPensando =
            (jugadorNegras_ && !jugadorNegras_->esHumanoLocal() && jugadorNegras_->estaPensando()) ||
            (jugadorBlancas_ && !jugadorBlancas_->esHumanoLocal() && jugadorBlancas_->estaPensando());
        if (botPensando) {
            int tiempoMs = 400;
            int profMax  = 10;
            OponenteStockfish::calcularPresupuestoNivel(perfilBotActivo_.nivelSkillStockfish, tiempoMs, profMax);
            if ((osGetTime() - tiempoInicioTurnoOponenteMs_) >= static_cast<uint64_t>(tiempoMs + 250)) {
                OponenteStockfish::forzarDetencionWatchdog();
            }
        }
    }

    // Mantener orientacion y estado del tablero sincronizados con Lichess
    if (jugandoEnLineaLichess_ && estadoActual_ == EstadoAplicacion::EnPartida) {
        if (historial_.estaVacio()) {
            estadoVisual_.tableroInvertido = (oponenteLichess_.obtenerColorJugadorLocal() == ColorPieza::Negras);
        }
        std::vector<std::string> movesServidor;
        if (oponenteLichess_.consumirResincronizacionTablero(movesServidor)) {
            tablero_.reiniciarPosicionInicial();
            if (configuracion_.modoHorda) {
                motorArcade_.prepararTableroInicial(tablero_, configuracion_, progreso_.obtenerCosmeticoEquipado());
            }
            historial_.limpiar();
            for (const auto& uci : movesServidor) {
                Movimiento parsed = Movimiento::desdeFormatoUCI(uci);
                Movimiento validado;
                if (validarMovimientoConVariantes(parsed.posicionOrigen, parsed.posicionDestino, validado)) {
                    if (parsed.coronacion != TipoPieza::Ninguna) validado.coronacion = parsed.coronacion;
                    motorArcade_.aplicarMovimientoConVariante(tablero_, validado, configuracion_, estadoVisual_.variantes);
                    historial_.registrarMovimiento(validado);
                }
            }
            estadoVisual_.casillaSeleccionada = Casilla{-1, -1};
            estadoVisual_.movimientosLegalesSeleccionados.limpiar();
            estadoVisual_.ultimoMovimiento = historial_.obtenerUltimoMovimiento();
            estadoVisual_.tableroInvertido = (oponenteLichess_.obtenerColorJugadorLocal() == ColorPieza::Negras);
            turnoSolicitado_ = false;
            actualizarEstadoVisualJaque();
        }
        const std::string msgRed = oponenteLichess_.obtenerMensajeEstado();
        if (msgRed.rfind("Error /move/", 0) == 0) {
            mensajeEstado_ = msgRed;
        }
    }

    // Si Lichess reporto fin de partida en el stream, mapear resultado real y desbloquear analisis
    if (jugandoEnLineaLichess_ &&
        estadoActual_ == EstadoAplicacion::EnPartida &&
        oponenteLichess_.estaPartidaFinalizadaEnServidor()) {
        const std::string ganador = oponenteLichess_.obtenerGanadorServidor();
        const std::string estadoSrv = oponenteLichess_.obtenerEstadoFinalServidor();
        if (ganador == "white") {
            estadoPartida_ = EstadoPartida::JaqueMateBlancasGanan;
        } else if (ganador == "black") {
            estadoPartida_ = EstadoPartida::JaqueMateNegrasGanan;
        } else if (estadoSrv == "stalemate") {
            estadoPartida_ = EstadoPartida::TablasAhogado;
        } else {
            estadoPartida_ = EstadoPartida::TablasAcuerdo;
        }
        estadoActual_                               = EstadoAplicacion::FinPartida;
        estadoModales_.mostrarModalFinPartida       = true;
        estadoModales_.indiceFinPartidaSeleccionado = 0;
        mensajeEstado_ = oponenteLichess_.obtenerMensajeEstado();
    }

    // Si el jugador cerro y abrio la tapa en Niebla de Guerra, revelar su turno ahora
    if (estadoActual_ == EstadoAplicacion::PrivacidadNiebla && revelarTurnoTrasTapa_) {
        revelarTurnoTrasTapa_ = false;
        cambiarEstado(EstadoAplicacion::EnPartida);
    }

    if (estadoVisual_.animacion.activa) {
        const int frames = (estadoVisual_.animacion.duracionFotogramas > 0)
                               ? estadoVisual_.animacion.duracionFotogramas
                               : Constantes::FOTOGRAMAS_ANIMACION_PIEZA;
        estadoVisual_.animacion.progresoAnimacion += 1.0f / static_cast<float>(frames);
        if (estadoVisual_.animacion.progresoAnimacion >= 1.0f) {
            estadoVisual_.animacion.progresoAnimacion      = 1.0f;
            estadoVisual_.animacion.activa                 = false;
            estadoVisual_.animacion.elevarConSombra        = false;
            estadoVisual_.animacion.casillaOcultaEnTablero = Casilla{-1, -1};

            if (animacionOponenteEnCurso_) {
                animacionOponenteEnCurso_ = false;
                bancoDeAudio_.reproducirEfecto(efectoPendienteFinAnimacion_);
                if (jaquePendienteFinAnimacion_) {
                    jaquePendienteFinAnimacion_ = false;
                    bancoDeAudio_.reproducirEfecto(EfectoSonido::Jaque);
                }
            }
        }
    }

    if (estadoVisual_.selectorRadial.activo && estadoVisual_.selectorRadial.escalaApertura < 1.0f) {
        estadoVisual_.selectorRadial.escalaApertura += 1.0f / static_cast<float>(Constantes::FOTOGRAMAS_ANIMACION_RADIAL);
        if (estadoVisual_.selectorRadial.escalaApertura > 1.0f) {
            estadoVisual_.selectorRadial.escalaApertura = 1.0f;
        }
    }

    // Borrado de tinta soplando al microfono (solo muestrea cuando hay trazos activos)
    if (estadoActual_ == EstadoAplicacion::EnPartida &&
        detectorMicrofono_.detectarSoplido(!lienzoDeTinta_.estaVacio())) {
        lienzoDeTinta_.disiparConParticulas();
        bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
        mensajeEstado_ = "Notas de tinta borradas con soplido!";
    }

    if (estadoActual_ == EstadoAplicacion::EnPartida &&
        !historial_.estaVacio() &&
        segundosBlancas_ >= 0 && segundosNegras_ >= 0) {
        ++contadorFotogramasSeg_;
        if (contadorFotogramasSeg_ >= 60) {
            contadorFotogramasSeg_ = 0;
            if (tablero_.obtenerTurnoActual() == ColorPieza::Blancas) {
                if (segundosBlancas_ > 0) --segundosBlancas_;
            } else {
                if (segundosNegras_ > 0) --segundosNegras_;
            }
        }
    }
}

void Aplicacion::iniciarAnimacionPieza(const Pieza& pieza,
                                       Casilla casillaOculta,
                                       float origenX,
                                       float origenY,
                                       float destinoX,
                                       float destinoY,
                                       int duracionFotogramas,
                                       bool elevarConSombra) {
    estadoVisual_.animacion.activa                 = true;
    estadoVisual_.animacion.elevarConSombra        = elevarConSombra;
    estadoVisual_.animacion.duracionFotogramas     = duracionFotogramas;
    estadoVisual_.animacion.pieza                  = pieza;
    estadoVisual_.animacion.casillaOcultaEnTablero = casillaOculta;
    estadoVisual_.animacion.origenX                = origenX;
    estadoVisual_.animacion.origenY                = origenY;
    estadoVisual_.animacion.destinoX               = destinoX;
    estadoVisual_.animacion.destinoY               = destinoY;
    estadoVisual_.animacion.progresoAnimacion      = 0.0f;
}

void Aplicacion::ejecutarBuclePrincipal() {
    if (!inicializada_) {
        return;
    }

    while (aptMainLoop() && !solicitudSalida_) {
        actualizarAnimacionesYRelojes();
        actualizarTransicion();

        const bool permitirTinta = (estadoActual_ == EstadoAplicacion::EnPartida) && opcionesPartida_.modoTintaPermitido;
        EstadoEntrada entrada = gestorEntrada_.actualizar(permitirTinta && modoTintaFijo_);

        if (entrada.botonAlternarPerfilador) {
            mostrarMicroPerfilador_ = !mostrarMicroPerfilador_;
        }
        if (mostrarMicroPerfilador_) {
            interfazPantallas_.actualizarMetricasPerfilador();
        }

        // Bloquear inputs durante el fundido para evitar dobles clics entre escenas
        if (faseTransicion_ == FaseTransicion::Ninguna) {
            procesarEntrada(entrada);
            procesarTurnoOponente();
        }
        renderizarEscenaActual(entrada);
    }
}

void Aplicacion::renderizarEscenaActual(const EstadoEntrada& entrada) {
    InformacionHUD infoHud;
    if (jugandoEnLineaLichess_)                      infoHud.modoCabecera = ModoCabeceraHUD::Lichess;
    else if (jugandoLocalUds_)                       infoHud.modoCabecera = ModoCabeceraHUD::LocalUDS;
    else if (configuracion_.tieneMutadoresActivos()) infoHud.modoCabecera = ModoCabeceraHUD::Arcade;
    else if (jugandoContraBot_)                      infoHud.modoCabecera = ModoCabeceraHUD::VsBot;
    else                                             infoHud.modoCabecera = ModoCabeceraHUD::PassAndPlay;
    infoHud.nombreBlancas   = jugadorBlancas_ ? jugadorBlancas_->obtenerNombre() : "Blancas";
    infoHud.nombreNegras    = jugadorNegras_  ? jugadorNegras_->obtenerNombre()  : "Negras";
    char bufRelojBlancas[16]{};
    char bufRelojNegras[16]{};
    char bufTuLichess[64]{};
    char bufRivalLichess[64]{};
    if (jugandoEnLineaLichess_) {
        auto truncarConPuntos = [](const std::string& texto, std::size_t maxChars, char* destino, std::size_t cap) {
            if (texto.size() <= maxChars) {
                std::snprintf(destino, cap, "%s", texto.c_str());
            } else {
                const std::size_t corte = (maxChars > 3) ? (maxChars - 3) : maxChars;
                std::snprintf(destino, cap, "%.*s...", static_cast<int>(corte), texto.c_str());
            }
        };

        const InfoJugadoresLichess infoLichess = oponenteLichess_.obtenerInfoJugadores();
        truncarConPuntos(infoLichess.nombreBlancas, 10, bufRelojBlancas, sizeof(bufRelojBlancas));
        truncarConPuntos(infoLichess.nombreNegras,  10, bufRelojNegras,  sizeof(bufRelojNegras));

        const bool localEsBlancas = (infoLichess.colorLocal == ColorPieza::Blancas);
        const std::string& tuNom  = localEsBlancas ? infoLichess.nombreBlancas : infoLichess.nombreNegras;
        const std::string& tuElo  = localEsBlancas ? infoLichess.eloBlancas    : infoLichess.eloNegras;
        const std::string& rivNom = localEsBlancas ? infoLichess.nombreNegras  : infoLichess.nombreBlancas;
        const std::string& rivElo = localEsBlancas ? infoLichess.eloNegras     : infoLichess.eloBlancas;

        char tuCorto[20]{};
        char rivCorto[20]{};
        truncarConPuntos(tuNom,  12, tuCorto,  sizeof(tuCorto));
        truncarConPuntos(rivNom, 11, rivCorto, sizeof(rivCorto));
        std::snprintf(bufTuLichess, sizeof(bufTuLichess), "Tu: %s (%s)", tuCorto, tuElo.c_str());
        std::snprintf(bufRivalLichess, sizeof(bufRivalLichess), "Rival: %s (%s)", rivCorto, rivElo.c_str());

        infoHud.esPartidaLichess  = true;
        infoHud.nombreBlancas     = bufRelojBlancas;
        infoHud.nombreNegras      = bufRelojNegras;
        infoHud.lineaTuLichess    = bufTuLichess;
        infoHud.lineaRivalLichess = bufRivalLichess;
    }
    infoHud.segundosBlancas = segundosBlancas_;
    infoHud.segundosNegras  = segundosNegras_;
    infoHud.estadoPartida   = estadoPartida_;
    infoHud.esNew3DS                   = esNew3DS_;
    infoHud.modoTintaActivo            = opcionesPartida_.modoTintaPermitido && (entrada.estadoStylus == EstadoStylus::ModoTinta);
    infoHud.ocultarHistorialPrivacidad = (estadoActual_ == EstadoAplicacion::PrivacidadNiebla);
    infoHud.mensajeEstado              = mensajeEstado_.c_str();
    infoHud.mostrarRetratoBot          = jugandoContraBot_;
    infoHud.avatarBot                  = perfilBotActivo_.avatar;
    infoHud.totalJugadas               = historial_.obtenerCantidadJugadas();
    infoHud.colorJugadorHumano         = colorJugadorHumano_;
    C2D_Image imgFotoBot{};
    if (jugandoContraBot_ && fotoBotEnPartida_.estaCargada()) {
        imgFotoBot = fotoBotEnPartida_.obtenerImagen();
        infoHud.retratoOponentePersonalizado = &imgFotoBot;
    }

    interfazPantallas_.iniciarFotogramaEscena();
    C2D_TextBuf buferTexto = interfazPantallas_.obtenerBuferTexto();

    const uint8_t alphaFundido = static_cast<uint8_t>(std::min(1.0f, std::max(0.0f, alfaTransicion_)) * 255.0f);
    auto dibujarPerfiladorSiActivo = [this, alphaFundido]() {
        if (mostrarMicroPerfilador_) {
            interfazPantallas_.dibujarMicroPerfilador();
        }
        if (alphaFundido > 2) {
            C2D_DrawRectSolid(0.0f, 0.0f, 0.999f, 400.0f, 240.0f, C2D_Color32(0, 0, 0, alphaFundido));
        }
    };
    auto dibujarFundidoInferiorSiActivo = [alphaFundido]() {
        if (alphaFundido > 2) {
            C2D_DrawRectSolid(0.0f, 0.0f, 0.999f, 320.0f, 240.0f, C2D_Color32(0, 0, 0, alphaFundido));
        }
    };

    switch (estadoActual_) {
        case EstadoAplicacion::PantallaTitulo:
            interfazPantallas_.comenzarPantallaSuperior();
            escenasMenu_.dibujarPantallaTituloSuperior(buferTexto, gestorSprites_, esNew3DS_);
            dibujarPerfiladorSiActivo();
            interfazPantallas_.comenzarPantallaInferior();
            escenasMenu_.dibujarPantallaTituloInferior(buferTexto, gestorSprites_);
            break;

        case EstadoAplicacion::MenuPrincipal:
            interfazPantallas_.comenzarPantallaSuperior();
            escenasMenu_.dibujarMenuPrincipalSuperior(buferTexto, gestorSprites_, esNew3DS_,
                                                      progreso_.obtenerTituloInicioPersonalizado());
            dibujarPerfiladorSiActivo();
            interfazPantallas_.comenzarPantallaInferior();
            escenasMenu_.dibujarMenuPrincipalInferior(buferTexto, gestorSprites_, hayAutoguardado_);
            break;

        case EstadoAplicacion::ConfigPartida:
            interfazPantallas_.comenzarPantallaSuperior();
            escenasMenu_.dibujarConfigPartidaSuperior(buferTexto, gestorSprites_, opcionesPartida_);
            dibujarPerfiladorSiActivo();
            interfazPantallas_.comenzarPantallaInferior();
            escenasMenu_.dibujarConfigPartidaInferior(buferTexto, gestorSprites_, opcionesPartida_);
            break;

        case EstadoAplicacion::SelectorBot:
            interfazPantallas_.comenzarPantallaSuperior();
            escenasEntrenador_.dibujarSelectorBotSuperior(buferTexto, gestorSprites_);
            dibujarPerfiladorSiActivo();
            interfazPantallas_.comenzarPantallaInferior();
            escenasEntrenador_.dibujarSelectorBotInferior(buferTexto, gestorSprites_);
            break;

        case EstadoAplicacion::SelectorArcade:
            interfazPantallas_.comenzarPantallaSuperior();
            escenasArcade_.dibujarSelectorArcadeSuperior(buferTexto, gestorSprites_);
            dibujarPerfiladorSiActivo();
            interfazPantallas_.comenzarPantallaInferior();
            escenasArcade_.dibujarSelectorArcadeInferior(buferTexto, gestorSprites_);
            break;

        case EstadoAplicacion::ManualArcade:
            interfazPantallas_.comenzarPantallaSuperior();
            escenasArcade_.dibujarManualArcadeSuperior(buferTexto, gestorSprites_);
            dibujarPerfiladorSiActivo();
            interfazPantallas_.comenzarPantallaInferior();
            escenasArcade_.dibujarManualArcadeInferior(buferTexto, gestorSprites_);
            break;

        case EstadoAplicacion::Conectividad:
            interfazPantallas_.comenzarPantallaSuperior();
            escenasConectividad_.dibujarSuperior(buferTexto, gestorSprites_, oponenteLichess_, oponenteLocalUds_, gestorQr_);
            dibujarPerfiladorSiActivo();
            interfazPantallas_.comenzarPantallaInferior();
            escenasConectividad_.dibujarInferior(buferTexto, gestorSprites_, oponenteLichess_, oponenteLocalUds_, gestorQr_);
            break;

        case EstadoAplicacion::Personalizar:
            interfazPantallas_.comenzarPantallaSuperior();
            escenasArcade_.dibujarPersonalizarSuperior(buferTexto, gestorSprites_, progreso_, gestorQr_, gestorPacks_);
            dibujarPerfiladorSiActivo();
            interfazPantallas_.comenzarPantallaInferior();
            escenasArcade_.dibujarPersonalizarInferior(buferTexto, gestorSprites_, progreso_, gestorQr_, gestorPacks_);
            break;

        case EstadoAplicacion::PrivacidadNiebla:
            interfazPantallas_.dibujarEscenaPartidaSuperior(tablero_, historial_, gestorSprites_, configuracion_, infoHud);
            dibujarPerfiladorSiActivo();
            interfazPantallas_.comenzarPantallaInferior();
            escenasArcade_.dibujarPrivacidadNieblaInferior(
                buferTexto, gestorSprites_,
                (tablero_.obtenerTurnoActual() == ColorPieza::Blancas) ? infoHud.nombreBlancas : infoHud.nombreNegras
            );
            break;

        case EstadoAplicacion::Ajustes:
            interfazPantallas_.comenzarPantallaSuperior();
            escenasMenu_.dibujarAjustesSuperior(buferTexto, gestorSprites_, ajustes_, bancoDeAudio_.estaDspDisponible());
            dibujarPerfiladorSiActivo();
            interfazPantallas_.comenzarPantallaInferior();
            escenasMenu_.dibujarAjustesInferior(buferTexto, gestorSprites_, ajustes_);
            break;

        case EstadoAplicacion::Analisis:
            interfazPantallas_.comenzarPantallaSuperior();
            escenasEntrenador_.dibujarAnalisisSuperior(buferTexto, gestorSprites_, analizador_);
            dibujarPerfiladorSiActivo();
            interfazPantallas_.comenzarPantallaInferior();
            escenasEntrenador_.dibujarAnalisisInferior(buferTexto, gestorSprites_, analizador_, configuracion_);
            break;

        case EstadoAplicacion::Entrenador: {
            // 3D estereoscopico didactico en pantalla superior segun osGet3DSliderState()
            const float slider3D = osGet3DSliderState();
            const float paralaje = slider3D * 4.5f;

            interfazPantallas_.comenzarPantallaSuperior();
            escenasEntrenador_.dibujarEntrenadorSuperior(buferTexto, gestorSprites_, -paralaje, progreso_);
            dibujarPerfiladorSiActivo();
            if (slider3D > 0.0f) {
                interfazPantallas_.comenzarPantallaSuperiorDerecha();
                escenasEntrenador_.dibujarEntrenadorSuperior(buferTexto, gestorSprites_, paralaje, progreso_);
                dibujarPerfiladorSiActivo();
            }
            interfazPantallas_.comenzarPantallaInferior();
            escenasEntrenador_.dibujarEntrenadorInferior(buferTexto, gestorSprites_, progreso_);
            break;
        }

        case EstadoAplicacion::Pausa: {
            interfazPantallas_.dibujarEscenaPartidaSuperior(tablero_, historial_, gestorSprites_, configuracion_, infoHud);
            dibujarPerfiladorSiActivo();
            interfazPantallas_.dibujarEscenaPartidaInferior(tablero_, gestorSprites_, estadoVisual_, configuracion_,
                                                            infoHud, estadoModales_, lienzoDeTinta_);
            ContextoPausaLichess ctxPausaLichess{};
            if (jugandoEnLineaLichess_) {
                ctxPausaLichess.activo             = true;
                ctxPausaLichess.puedeAbortar       = (historial_.obtenerCantidadJugadas() <= 2);
                ctxPausaLichess.rivalOfrecioTablas = oponenteLichess_.rivalOfrecioTablas();
                ctxPausaLichess.rivalDesconectado  = oponenteLichess_.rivalDesconectadoReclamable();
            }
            escenasMenu_.dibujarOverlayPausa(buferTexto, gestorSprites_, jugandoEnLineaLichess_,
                                             configuracion_.tieneMutadoresActivos(), ctxPausaLichess);
            break;
        }

        case EstadoAplicacion::EnPartida:
        case EstadoAplicacion::CoronandoPeon:
        case EstadoAplicacion::FinPartida:
        default:
            interfazPantallas_.dibujarEscenaPartidaSuperior(tablero_, historial_, gestorSprites_, configuracion_, infoHud);
            dibujarPerfiladorSiActivo();
            interfazPantallas_.dibujarEscenaPartidaInferior(tablero_, gestorSprites_, estadoVisual_, configuracion_,
                                                            infoHud, estadoModales_, lienzoDeTinta_);
            break;
    }

    dibujarFundidoInferiorSiActivo();
    interfazPantallas_.finalizarFotogramaEscena();
}

void Aplicacion::guardarPartidaEnSD() {
    const char* resultado = "*";
    if (estadoPartida_ == EstadoPartida::JaqueMateBlancasGanan) resultado = "1-0";
    else if (estadoPartida_ == EstadoPartida::JaqueMateNegrasGanan) resultado = "0-1";
    else if (estadoPartida_ == EstadoPartida::TablasAhogado || estadoPartida_ == EstadoPartida::TablasAcuerdo) resultado = "1/2-1/2";

    std::string nombreBlancas = "Blancas";
    std::string nombreNegras  = "Negras";
    if (jugandoEnLineaLichess_) {
        const InfoJugadoresLichess info = oponenteLichess_.obtenerInfoJugadores();
        if (!info.nombreBlancas.empty()) nombreBlancas = info.nombreBlancas;
        if (!info.nombreNegras.empty())  nombreNegras  = info.nombreNegras;
    } else {
        if (jugadorBlancas_ != nullptr && jugadorBlancas_->obtenerNombre() != nullptr) {
            nombreBlancas = jugadorBlancas_->obtenerNombre();
        }
        if (jugadorNegras_ != nullptr && jugadorNegras_->obtenerNombre() != nullptr) {
            nombreNegras = jugadorNegras_->obtenerNombre();
        } else if (jugandoLocalUds_) {
            nombreNegras = oponenteLocalUds_.esAnfitrion() ? "Invitado" : "Anfitrion";
        }
    }

    if (!jugandoEnLineaLichess_) {
        PersistenciaPartida::registrarAperturaEnFantasma(historial_);
    }

    const bool guardado = historial_.guardarEnTarjetaSD(
        "ultima_partida.pgn",
        nombreBlancas,
        nombreNegras,
        resultado
    );
    mensajeEstado_ = guardado
                         ? "PGN guardado en sdmc:/3ds/chess_3ds/partidas/."
                         : "No se pudo escribir PGN en la tarjeta SD.";
}

void Aplicacion::procesarEntrada(const EstadoEntrada& entrada) {
    bool clicMenu = false;

    switch (estadoActual_) {
        case EstadoAplicacion::PantallaTitulo: {
            if (escenasMenu_.actualizarPantallaTitulo(entrada)) {
                bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
                solicitarTransicion(EstadoAplicacion::MenuPrincipal);
            }
            return;
        }

        case EstadoAplicacion::MenuPrincipal: {
            AccionMenuPrincipal accion = escenasMenu_.actualizarMenuPrincipal(entrada, hayAutoguardado_, clicMenu);
            if (clicMenu) bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
            if (accion == AccionMenuPrincipal::ContinuarAutoguardado) {
                reanudarDesdeAutoguardado();
            } else if (accion == AccionMenuPrincipal::AbrirConfigPassAndPlay) {
                solicitarTransicion(EstadoAplicacion::ConfigPartida);
            } else if (accion == AccionMenuPrincipal::AbrirSelectorBot) {
                solicitarTransicion(EstadoAplicacion::SelectorBot);
            } else if (accion == AccionMenuPrincipal::AbrirEntrenador) {
                escenasEntrenador_.prepararMenuEntrenador();
                solicitarTransicion(EstadoAplicacion::Entrenador);
            } else if (accion == AccionMenuPrincipal::AbrirPuzzles) {
                escenasEntrenador_.prepararRachaTactica();
                solicitarTransicion(EstadoAplicacion::Entrenador);
            } else if (accion == AccionMenuPrincipal::AbrirArcade) {
                solicitarTransicion(EstadoAplicacion::SelectorArcade);
            } else if (accion == AccionMenuPrincipal::AbrirConectividad) {
                solicitarTransicion(EstadoAplicacion::Conectividad);
            } else if (accion == AccionMenuPrincipal::AbrirPersonalizar) {
                solicitarTransicion(EstadoAplicacion::Personalizar);
            } else if (accion == AccionMenuPrincipal::AbrirAjustes) {
                estadoRetornoAjustes_ = EstadoAplicacion::MenuPrincipal;
                solicitarTransicion(EstadoAplicacion::Ajustes);
            } else if (accion == AccionMenuPrincipal::SalirAplicacion) {
                solicitudSalida_ = true;
            }
            return;
        }

        case EstadoAplicacion::ConfigPartida: {
            AccionConfigPartida accion = escenasMenu_.actualizarConfigPartida(entrada, opcionesPartida_, clicMenu);
            if (clicMenu) bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
            if (accion == AccionConfigPartida::IniciarPartida) {
                iniciarPartidaLocal();
            } else if (accion == AccionConfigPartida::VolverAlMenu) {
                solicitarTransicion(EstadoAplicacion::MenuPrincipal);
            }
            return;
        }

        case EstadoAplicacion::SelectorBot: {
            PerfilRivalBot perfilElegido;
            int indiceElegido = 0;
            AccionSelectorBot accion = escenasEntrenador_.actualizarSelectorBot(entrada, perfilElegido, indiceElegido, clicMenu);
            if (clicMenu) bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
            if (accion == AccionSelectorBot::IniciarContraBot) {
                iniciarPartidaContraBot(perfilElegido, indiceElegido, escenasEntrenador_.obtenerPreferenciaColorBot());
            } else if (accion == AccionSelectorBot::VolverAlMenu) {
                solicitarTransicion(EstadoAplicacion::MenuPrincipal);
            }
            return;
        }

        case EstadoAplicacion::SelectorArcade: {
            ConfigInicioArcade configArcade;
            AccionSelectorArcade accion = escenasArcade_.actualizarSelectorArcade(entrada, configuracion_, configArcade, clicMenu);
            if (clicMenu) bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
            if (accion == AccionSelectorArcade::IniciarPartidaArcade) {
                iniciarPartidaArcade(configArcade);
            } else if (accion == AccionSelectorArcade::AbrirManualArcade) {
                escenasArcade_.prepararManualArcade(escenasArcade_.obtenerIndiceVarianteArcade());
                estadoRetornoManualArcade_ = EstadoAplicacion::SelectorArcade;
                solicitarTransicion(EstadoAplicacion::ManualArcade);
            } else if (accion == AccionSelectorArcade::VolverAlMenu) {
                solicitarTransicion(EstadoAplicacion::MenuPrincipal);
            }
            return;
        }

        case EstadoAplicacion::ManualArcade: {
            const bool cerrar = escenasArcade_.actualizarManualArcade(entrada, clicMenu);
            if (clicMenu) bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
            if (cerrar) {
                solicitarTransicion(estadoRetornoManualArcade_);
            }
            return;
        }

        case EstadoAplicacion::Conectividad: {
            std::string fenReto, tituloReto, solReto;
            AccionConectividad accion = escenasConectividad_.actualizar(
                entrada, oponenteLichess_, oponenteLocalUds_, gestorStreetPass_, gestorQr_,
                progreso_, fenReto, tituloReto, solReto, clicMenu
            );
            if (clicMenu) bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
            if (accion == AccionConectividad::VolverAlMenu) {
                solicitarTransicion(EstadoAplicacion::MenuPrincipal);
            } else if (accion == AccionConectividad::IniciarPartidaLichess) {
                iniciarPartidaEnLineaLichess();
            } else if (accion == AccionConectividad::IniciarPartidaUDSAnfitrion) {
                iniciarPartidaLocalUDS(true);
            } else if (accion == AccionConectividad::IniciarPartidaUDSInvitado) {
                iniciarPartidaLocalUDS(false);
            } else if (accion == AccionConectividad::AbrirRetoEnEntrenador) {
                escenasEntrenador_.cargarRetoExterno(tituloReto, fenReto, solReto);
                cambiarEstado(EstadoAplicacion::Entrenador);
            }
            return;
        }

        case EstadoAplicacion::Personalizar: {
            BotPersonalizadoSD botElegido;
            AccionPersonalizar accion = escenasArcade_.actualizarPersonalizar(
                entrada, progreso_, gestorSprites_, bancoDeAudio_, gestorQr_, gestorPacks_, botElegido, clicMenu
            );
            if (clicMenu) bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
            if (accion == AccionPersonalizar::GuardarYVolver) {
                progreso_.guardarEnSD();
                cambiarEstado(EstadoAplicacion::MenuPrincipal);
            } else if (accion == AccionPersonalizar::JugarContraBotPersonalizado) {
                progreso_.guardarEnSD();
                botPersonalizadoActivo_ = botElegido;
                PerfilRivalBot perfil;
                perfil.nombre              = botPersonalizadoActivo_.nombre.c_str();
                perfil.eloEstimado         = botPersonalizadoActivo_.elo;
                perfil.estilo              = EstiloPersonalidadIA::Equilibrado;
                perfil.profundidadBase     = 6;
                perfil.avatar              = static_cast<IndiceSpritePersonaje>(
                    static_cast<std::size_t>(IndiceSpritePersonaje::RivalElo1) +
                    static_cast<std::size_t>(botPersonalizadoActivo_.avatar % 5)
                );
                perfil.dialogoInicio       = botPersonalizadoActivo_.frase.c_str();
                perfil.dialogoBrillante    = "Gran tactica (!!)!";
                perfil.dialogoError        = "Esa jugada tiene riesgo (?\?).";
                perfil.etiquetaHorario     = "Mi Bot (SF11)";
                perfil.desbloqueadoAhora   = true;
                perfil.usarStockfish         = true;
                perfil.nivelSkillStockfish   = botPersonalizadoActivo_.skill;
                perfil.rutaFotoPersonalizada = botPersonalizadoActivo_.foto.empty()
                                                   ? nullptr
                                                   : botPersonalizadoActivo_.foto.c_str();
                iniciarPartidaContraBot(perfil, 100);
            }
            return;
        }

        case EstadoAplicacion::PrivacidadNiebla: {
            if (escenasArcade_.actualizarPrivacidadNiebla(entrada)) {
                bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
                cambiarEstado(EstadoAplicacion::EnPartida);
            }
            return;
        }

        case EstadoAplicacion::Ajustes: {
            AccionPantallaAjustes accion = escenasMenu_.actualizarAjustes(entrada, ajustes_, clicMenu);
            if (accion == AccionPantallaAjustes::CambioVolumen) {
                aplicarVolumenesActuales();
                if (clicMenu) bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
            } else if (accion == AccionPantallaAjustes::CambioTema) {
                configuracion_.nombreTemaActivo = ajustes_.nombreTema;
                gestorSprites_.cargarRecursos(configuracion_.nombreTemaActivo);
                gestorSprites_.cargarHojaMenu();
                bancoDeAudio_.cambiarTema(configuracion_.nombreTemaActivo);
                bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
            } else if (accion == AccionPantallaAjustes::GuardarYVolver) {
                ajustes_.guardarEnSD();
                if (clicMenu) bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
                cambiarEstado(estadoRetornoAjustes_);
            } else if (clicMenu) {
                bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
            }
            return;
        }

        case EstadoAplicacion::Analisis: {
            AccionEscenaAnalisis accion = escenasEntrenador_.actualizarAnalisis(entrada, analizador_);
            if (accion == AccionEscenaAnalisis::SonidoClic) {
                bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
            } else if (accion == AccionEscenaAnalisis::Volver) {
                bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
                cambiarEstado(estadoRetornoAnalisis_);
            }
            return;
        }

        case EstadoAplicacion::Entrenador: {
            PartidaHistorica historica;
            AccionEscenaEntrenador accion = escenasEntrenador_.actualizarEntrenador(entrada, historica, progreso_);
            if (accion == AccionEscenaEntrenador::SonidoClic) {
                bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
            } else if (accion == AccionEscenaEntrenador::SonidoAcierto) {
                bancoDeAudio_.reproducirEfecto(EfectoSonido::Coronacion);
            } else if (accion == AccionEscenaEntrenador::SonidoError) {
                bancoDeAudio_.reproducirEfecto(EfectoSonido::MovimientoInvalido);
            } else if (accion == AccionEscenaEntrenador::AbrirAnalisisHistorica) {
                bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
                if (jugadorNegras_) jugadorNegras_->cancelarBusqueda();
                analizador_.analizarPartidaHistorica(historica);
                estadoRetornoAnalisis_ = EstadoAplicacion::Entrenador;
                cambiarEstado(EstadoAplicacion::Analisis);
            } else if (accion == AccionEscenaEntrenador::VolverAlMenu) {
                bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
                cambiarEstado(EstadoAplicacion::MenuPrincipal);
            }
            return;
        }

        case EstadoAplicacion::Pausa: {
            const bool esPartidaArcade = configuracion_.tieneMutadoresActivos();
            ContextoPausaLichess ctxPausaLichess{};
            if (jugandoEnLineaLichess_) {
                ctxPausaLichess.activo             = true;
                ctxPausaLichess.puedeAbortar       = (historial_.obtenerCantidadJugadas() <= 2);
                ctxPausaLichess.rivalOfrecioTablas = oponenteLichess_.rivalOfrecioTablas();
                ctxPausaLichess.rivalDesconectado  = oponenteLichess_.rivalDesconectadoReclamable();
            }
            AccionMenuPausa accion = escenasMenu_.actualizarPausa(entrada, clicMenu, esPartidaArcade, ctxPausaLichess);
            if (clicMenu) bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
            if (accion == AccionMenuPausa::Reanudar) {
                cambiarEstado(EstadoAplicacion::EnPartida);
            } else if (accion == AccionMenuPausa::AbrirManualArcade) {
                int idxModo = 0;
                if (configuracion_.modoHorda)               idxModo = 1;
                else if (configuracion_.modoAjedrezAtomico) idxModo = 2;
                escenasArcade_.prepararManualArcade(idxModo);
                estadoRetornoManualArcade_ = EstadoAplicacion::Pausa;
                solicitarTransicion(EstadoAplicacion::ManualArcade);
            } else if (accion == AccionMenuPausa::ReiniciarPartida) {
                if (jugandoEnLineaLichess_) {
                    oponenteLichess_.ofrecerOAceptarTablas();
                    mensajeEstado_ = "Oferta/aceptacion de tablas enviada a Lichess.";
                    cambiarEstado(EstadoAplicacion::EnPartida);
                } else if (jugandoArcade_) {
                    iniciarPartidaArcade(ultimaConfigArcade_);
                } else if (jugandoContraBot_) {
                    iniciarPartidaContraBot(perfilBotActivo_, indiceBotActivo_, ultimaPreferenciaColor_);
                } else {
                    iniciarPartidaLocal();
                }
            } else if (accion == AccionMenuPausa::RechazarTablasLichess) {
                if (jugandoEnLineaLichess_) {
                    oponenteLichess_.rechazarTablas();
                    mensajeEstado_ = "Oferta de tablas rechazada.";
                }
                cambiarEstado(EstadoAplicacion::EnPartida);
            } else if (accion == AccionMenuPausa::AbortarPartidaLichess) {
                if (jugandoEnLineaLichess_) {
                    oponenteLichess_.abortarPartida();
                    mensajeEstado_ = "Solicitud de abortar enviada a Lichess.";
                }
                cambiarEstado(EstadoAplicacion::EnPartida);
            } else if (accion == AccionMenuPausa::ReclamarVictoriaLichess) {
                if (jugandoEnLineaLichess_) {
                    oponenteLichess_.reclamarVictoria();
                    mensajeEstado_ = "Reclamando victoria por desconexion...";
                }
                cambiarEstado(EstadoAplicacion::EnPartida);
            } else if (accion == AccionMenuPausa::ChatBuenaSuerte) {
                if (jugandoEnLineaLichess_) {
                    oponenteLichess_.enviarMensajeChat("Buena suerte!");
                    mensajeEstado_ = "Chat: Buena suerte!";
                }
                cambiarEstado(EstadoAplicacion::EnPartida);
            } else if (accion == AccionMenuPausa::ChatBuenaPartida) {
                if (jugandoEnLineaLichess_) {
                    oponenteLichess_.enviarMensajeChat("Buena partida!");
                    mensajeEstado_ = "Chat: Buena partida!";
                }
                cambiarEstado(EstadoAplicacion::EnPartida);
            } else if (accion == AccionMenuPausa::ChatGracias) {
                if (jugandoEnLineaLichess_) {
                    oponenteLichess_.enviarMensajeChat("Gracias");
                    mensajeEstado_ = "Chat: Gracias";
                }
                cambiarEstado(EstadoAplicacion::EnPartida);
            } else if (accion == AccionMenuPausa::GuardarPGN) {
                if (jugandoEnLineaLichess_ && !oponenteLichess_.estaPartidaFinalizadaEnServidor()) {
                    mensajeEstado_ = "Fair Play: exportacion PGN disponible al finalizar en Lichess.";
                } else {
                    guardarPartidaEnSD();
                }
                cambiarEstado(EstadoAplicacion::EnPartida);
            } else if (accion == AccionMenuPausa::AbrirAjustes) {
                estadoRetornoAjustes_ = EstadoAplicacion::Pausa;
                cambiarEstado(EstadoAplicacion::Ajustes);
            } else if (accion == AccionMenuPausa::SalirAlMenu) {
                if (jugandoEnLineaLichess_) {
                    oponenteLichess_.rendirseEnLinea();
                    oponenteLichess_.cancelarBusqueda();
                    jugandoEnLineaLichess_          = false;
                    configuracion_.esPartidaEnLinea = false;
                } else if (jugandoLocalUds_) {
                    oponenteLocalUds_.cerrarConexion();
                    jugandoLocalUds_ = false;
                } else {
                    guardarAutoguardadoActual();
                }
                cambiarEstado(EstadoAplicacion::MenuPrincipal);
            }
            return;
        }

        case EstadoAplicacion::CoronandoPeon:
            procesarEntradaCoronacionRadial(entrada);
            return;

        case EstadoAplicacion::FinPartida:
            procesarEntradaModalFinPartida(entrada);
            return;

        case EstadoAplicacion::EnPartida:
        default:
            procesarEntradaPartida(entrada);
            return;
    }
}

void Aplicacion::procesarEntradaCoronacionRadial(const EstadoEntrada& entrada) {
    if (entrada.desplazamientoCursorY < 0) estadoVisual_.selectorRadial.sectorSeleccionado = 0;
    else if (entrada.desplazamientoCursorX > 0) estadoVisual_.selectorRadial.sectorSeleccionado = 1;
    else if (entrada.desplazamientoCursorY > 0) estadoVisual_.selectorRadial.sectorSeleccionado = 2;
    else if (entrada.desplazamientoCursorX < 0) estadoVisual_.selectorRadial.sectorSeleccionado = 3;

    if (entrada.toqueNuevo || entrada.toqueMantenido) {
        TipoPieza sectorBajoStylus = GestorDeEntrada::detectarSectorRadialCoronacion(
            estadoVisual_.selectorRadial.centroX,
            estadoVisual_.selectorRadial.centroY,
            entrada.posicionToqueX,
            entrada.posicionToqueY
        );
        if (sectorBajoStylus != TipoPieza::Ninguna) {
            estadoVisual_.selectorRadial.sectorSeleccionado = convertirPiezaASectorRadial(sectorBajoStylus);
            arrastreRadialActivo_ = true;
        }
    }

    if (entrada.toqueSoltado && arrastreRadialActivo_) {
        arrastreRadialActivo_ = false;
        TipoPieza elegida = GestorDeEntrada::detectarSectorRadialCoronacion(
            estadoVisual_.selectorRadial.centroX,
            estadoVisual_.selectorRadial.centroY,
            entrada.posicionToqueX,
            entrada.posicionToqueY
        );
        if (elegida != TipoPieza::Ninguna) {
            confirmarCoronacion(elegida);
            return;
        }
    }

    if (entrada.botonConfirmar) {
        confirmarCoronacion(convertirSectorRadialAPieza(estadoVisual_.selectorRadial.sectorSeleccionado));
        return;
    }

    if (entrada.botonCancelar) {
        estadoVisual_.selectorRadial.activo = false;
        estadoActual_                       = EstadoAplicacion::EnPartida;
        movimientoPendienteCoronacion_      = Movimiento{};
        arrastreRadialActivo_               = false;
        mensajeEstado_ = "Coronacion cancelada.";
    }
}

void Aplicacion::confirmarCoronacion(TipoPieza piezaElegida) {
    movimientoPendienteCoronacion_.coronacion = piezaElegida;
    estadoVisual_.selectorRadial.activo       = false;
    estadoActual_                             = EstadoAplicacion::EnPartida;
    arrastreRadialActivo_                     = false;

    bancoDeAudio_.reproducirEfecto(EfectoSonido::Coronacion);

    IOponente* oponenteActual = obtenerOponenteEnTurno();
    if (oponenteActual != nullptr && oponenteActual->esHumanoLocal()) {
        const std::string uci = movimientoPendienteCoronacion_.aFormatoUCI();
        if (jugandoEnLineaLichess_) oponenteLichess_.enviarJugadaLocal(uci);
        else if (jugandoLocalUds_)  oponenteLocalUds_.enviarJugadaLocal(uci);
        static_cast<OponenteHumano*>(oponenteActual)->registrarJugadaLocal(uci);
    }
    movimientoPendienteCoronacion_ = Movimiento{};
}

void Aplicacion::procesarEntradaModalFinPartida(const EstadoEntrada& entrada) {
    if (entrada.desplazamientoCursorY != 0) {
        estadoModales_.indiceFinPartidaSeleccionado =
            (estadoModales_.indiceFinPartidaSeleccionado + entrada.desplazamientoCursorY + 4) % 4;
        bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
    }

    AccionModalFinPartida accion = AccionModalFinPartida::Ninguna;

    if (entrada.toqueNuevo) {
        accion = InterfazPantallas::detectarAccionFinPartidaEnToque(
            entrada.posicionToqueX, entrada.posicionToqueY
        );
    } else if (entrada.botonConfirmar) {
        constexpr AccionModalFinPartida ACCIONES[4] = {
            AccionModalFinPartida::Revancha,
            AccionModalFinPartida::AnalizarPartida,
            AccionModalFinPartida::GuardarPGN,
            AccionModalFinPartida::Reiniciar
        };
        accion = ACCIONES[estadoModales_.indiceFinPartidaSeleccionado];
    } else if (entrada.botonCancelar || entrada.botonSalir) {
        if (jugandoEnLineaLichess_) {
            oponenteLichess_.cancelarBusqueda();
            jugandoEnLineaLichess_          = false;
            configuracion_.esPartidaEnLinea = false;
        }
        solicitarTransicion(EstadoAplicacion::MenuPrincipal);
        return;
    }

    switch (accion) {
        case AccionModalFinPartida::Revancha:
            bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
            if (jugandoEnLineaLichess_) {
                oponenteLichess_.cancelarBusqueda();
                jugandoEnLineaLichess_          = false;
                configuracion_.esPartidaEnLinea = false;
                solicitarTransicion(EstadoAplicacion::Conectividad);
            } else if (jugandoArcade_)  iniciarPartidaArcade(ultimaConfigArcade_);
            else if (jugandoContraBot_) iniciarPartidaContraBot(perfilBotActivo_, indiceBotActivo_, ultimaPreferenciaColor_);
            else                        iniciarPartidaLocal();
            break;
        case AccionModalFinPartida::AnalizarPartida:
            // Regla estricta de Fair Play: en Lichess solo analizar si el servidor ya cerro la partida
            if (jugandoEnLineaLichess_ && !oponenteLichess_.estaPartidaFinalizadaEnServidor()) {
                mensajeEstado_ = "Fair Play: espera a que Lichess cierre la partida para analizar.";
                bancoDeAudio_.reproducirEfecto(EfectoSonido::MovimientoInvalido);
                break;
            }
            if (historial_.estaVacio()) {
                mensajeEstado_ = "No hay jugadas registradas para analizar.";
                bancoDeAudio_.reproducirEfecto(EfectoSonido::MovimientoInvalido);
                break;
            }
            bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
            estadoModales_.mostrarModalFinPartida = false;
            if (jugadorBlancas_) jugadorBlancas_->cancelarBusqueda();
            if (jugadorNegras_)  jugadorNegras_->cancelarBusqueda();
            // Detener limpiamente ambos hilos de Lichess y sus handles CURL* sin desmontar
            // socInit/curl_global_init a mitad de sesion (evita crash de socExit en 3DS real).
            if (jugandoEnLineaLichess_) {
                oponenteLichess_.detenerPartidaActiva();
                jugandoEnLineaLichess_ = false;
            }
            configuracion_.esPartidaEnLinea = false; // Ya finalizo: habilita analisis post-partida
            analizador_.analizarHistorial(historial_, "Analisis de tu partida", true);
            estadoRetornoAnalisis_ = EstadoAplicacion::MenuPrincipal;
            solicitarTransicion(EstadoAplicacion::Analisis);
            break;
        case AccionModalFinPartida::GuardarPGN:
            bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
            guardarPartidaEnSD();
            break;
        case AccionModalFinPartida::Reiniciar:
            bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
            if (jugandoEnLineaLichess_) {
                oponenteLichess_.cancelarBusqueda();
                jugandoEnLineaLichess_          = false;
                configuracion_.esPartidaEnLinea = false;
            }
            solicitarTransicion(EstadoAplicacion::MenuPrincipal);
            break;
        default:
            break;
    }
}

void Aplicacion::procesarEntradaPartida(const EstadoEntrada& entrada) {
    if (entrada.botonSalir || entrada.toquePausa) {
        bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
        estadoVisual_.arrastre.activo = false;
        toquePendienteArrastre_       = false;
        cambiarEstado(EstadoAplicacion::Pausa);
        return;
    }

    if (entrada.botonReiniciarPartida && !jugandoEnLineaLichess_) {
        bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
        if (jugandoContraBot_) iniciarPartidaContraBot(perfilBotActivo_, indiceBotActivo_);
        else                   iniciarPartidaLocal();
        return;
    }

    if (entrada.toqueAlternarModoTinta) {
        if (!opcionesPartida_.modoTintaPermitido) {
            mensajeEstado_ = "Modo Tinta desactivado en la configuracion de esta partida.";
            bancoDeAudio_.reproducirEfecto(EfectoSonido::MovimientoInvalido);
        } else {
            modoTintaFijo_ = !modoTintaFijo_;
            estadoVisual_.arrastre.activo = false;
            toquePendienteArrastre_       = false;
            bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
            mensajeEstado_ = modoTintaFijo_
                                 ? "Modo Tinta activado: dibuja notas (sopla o pulsa R para borrar)."
                                 : "Modo Tinta desactivado.";
        }
        return;
    }

    if (entrada.toqueLimpiarTinta || entrada.botonRLimpiarTinta) {
        lienzoDeTinta_.limpiar();
        bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
        mensajeEstado_ = "Notas de tinta borradas.";
        if (entrada.toqueLimpiarTinta) {
            return;
        }
    }

    if (entrada.botonAlternarInsignias) {
        if (configuracion_.esPartidaEnLinea) {
            mensajeEstado_ = "Fair Play: las insignias estan bloqueadas en partidas online.";
            bancoDeAudio_.reproducirEfecto(EfectoSonido::MovimientoInvalido);
        } else {
            configuracion_.insigniasCalidadSolicitadas = !configuracion_.insigniasCalidadSolicitadas;
            bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
            mensajeEstado_ = configuracion_.insigniasCalidadSolicitadas
                                 ? "Insignias de analisis activadas (modo offline)."
                                 : "Insignias de analisis desactivadas.";
        }
    }

    if (entrada.botonGuardarPartidaSD) {
        bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
        guardarPartidaEnSD();
    }

    if (opcionesPartida_.modoTintaPermitido && entrada.estadoStylus == EstadoStylus::ModoTinta) {
        estadoVisual_.arrastre.activo = false;
        toquePendienteArrastre_       = false;
        gestorEntrada_.capturarTrazoTinta(entrada, lienzoDeTinta_, progreso_.obtenerPaleta().obtenerColorTinta());
        return;
    }

    if (entrada.desplazamientoCursorX != 0 || entrada.desplazamientoCursorY != 0) {
        const int dx = estadoVisual_.tableroInvertido ? -entrada.desplazamientoCursorX : entrada.desplazamientoCursorX;
        const int dy = estadoVisual_.tableroInvertido ? -entrada.desplazamientoCursorY : entrada.desplazamientoCursorY;
        int nuevaCol  = estadoVisual_.casillaCursor.columna + dx;
        int nuevaFila = estadoVisual_.casillaCursor.fila + dy;
        if (nuevaCol < 0)  nuevaCol = 0;
        if (nuevaCol > 7)  nuevaCol = 7;
        if (nuevaFila < 0) nuevaFila = 0;
        if (nuevaFila > 7) nuevaFila = 7;
        estadoVisual_.casillaCursor = Casilla{static_cast<int8_t>(nuevaFila), static_cast<int8_t>(nuevaCol)};
    }

    if (entrada.botonCancelar) {
        estadoVisual_.casillaSeleccionada = Casilla{-1, -1};
        estadoVisual_.movimientosLegalesSeleccionados.limpiar();
        estadoVisual_.variantes.objetivosDisparoRey.limpiar();
        estadoVisual_.variantes.modoDisparoReyActivo = false;
        estadoVisual_.arrastre.activo = false;
        toquePendienteArrastre_       = false;
        return;
    }

    // Boton tactil izquierdo (x=4..38, y=96..130) o [X] para alternar modo Disparo en Rey Armado
    if (estadoVisual_.variantes.reyArmadoActivo &&
        estadoVisual_.variantes.objetivosDisparoRey.cantidad > 0 &&
        (entrada.botonAlternarInsignias ||
         (entrada.toqueNuevo &&
          entrada.posicionToqueX >= 4 && entrada.posicionToqueX <= 38 &&
          entrada.posicionToqueY >= 96 && entrada.posicionToqueY <= 130))) {
        estadoVisual_.variantes.modoDisparoReyActivo = !estadoVisual_.variantes.modoDisparoReyActivo;
        bancoDeAudio_.reproducirEfecto(EfectoSonido::ClicMenu);
        mensajeEstado_ = estadoVisual_.variantes.modoDisparoReyActivo
                             ? "Modo Disparo ACTIVO: toca objetivo con reticula!"
                             : "Modo Disparo apagado: movimiento normal del Rey.";
        return;
    }

    IOponente* oponenteActual = obtenerOponenteEnTurno();
    if (oponenteActual == nullptr || !oponenteActual->esHumanoLocal() || animacionOponenteEnCurso_) {
        return;
    }

    if (entrada.botonConfirmar) {
        manejarInteraccionCasilla(estadoVisual_.casillaCursor, true);
        return;
    }

    procesarArrastreStylus(entrada);
}

void Aplicacion::procesarArrastreStylus(const EstadoEntrada& entrada) {
    const ColorPieza turnoActual = tablero_.obtenerTurnoActual();

    // Si el tablero esta invertido (jugador con Negras), mapear la casilla tactil a su coordenada logica real
    Casilla casillaLogica = entrada.casillaTocada;
    if (estadoVisual_.tableroInvertido && casillaLogica.esValida()) {
        casillaLogica = Casilla{static_cast<int8_t>(7 - casillaLogica.fila),
                                static_cast<int8_t>(7 - casillaLogica.columna)};
    }

    if (entrada.toqueNuevoEnTablero) {
        estadoVisual_.casillaCursor = casillaLogica;
        const Pieza& piezaTocada    = tablero_.obtenerPieza(casillaLogica);

        if (!piezaTocada.estaVacia() && piezaTocada.color == turnoActual) {
            toquePendienteArrastre_       = true;
            casillaOrigenPosibleArrastre_ = casillaLogica;
            toqueInicialX_                = entrada.posicionToqueX;
            toqueInicialY_                = entrada.posicionToqueY;
            fotogramasToqueMantenido_     = 0;

            estadoVisual_.casillaSeleccionada = casillaLogica;
            ValidadorReglas::generarMovimientosLegalesDesde(
                tablero_,
                casillaLogica,
                estadoVisual_.movimientosLegalesSeleccionados
            );
            motorArcade_.agregarMovimientosExtra(
                tablero_, casillaLogica, configuracion_,
                estadoVisual_.movimientosLegalesSeleccionados, estadoVisual_.variantes
            );
            bancoDeAudio_.reproducirEfecto(EfectoSonido::SeleccionarCasilla);
            if (estadoVisual_.variantes.objetivosDisparoRey.cantidad > 0) {
                mensajeEstado_ = "Rey Armado: toca objetivo con reticula para disparar!";
            } else {
                mensajeEstado_ = "Pieza seleccionada en " + casillaLogica.aNotacionAlgebraica() + ".";
            }
        } else {
            toquePendienteArrastre_ = false;
            manejarInteraccionCasilla(casillaLogica, true);
        }
        return;
    }

    if (entrada.toqueMantenido && (toquePendienteArrastre_ || estadoVisual_.arrastre.activo)) {
        ++fotogramasToqueMantenido_;

        if (!estadoVisual_.arrastre.activo) {
            const int dx = std::abs(static_cast<int>(entrada.posicionToqueX) - static_cast<int>(toqueInicialX_));
            const int dy = std::abs(static_cast<int>(entrada.posicionToqueY) - static_cast<int>(toqueInicialY_));
            if (dx >= UMBRAL_DESPLAZAMIENTO_ARRASTRE_PX ||
                dy >= UMBRAL_DESPLAZAMIENTO_ARRASTRE_PX ||
                fotogramasToqueMantenido_ >= FOTOGRAMAS_UMBRAL_ARRASTRE) {
                estadoVisual_.arrastre.activo        = true;
                estadoVisual_.arrastre.casillaOrigen = casillaOrigenPosibleArrastre_;
                estadoVisual_.arrastre.pieza         = tablero_.obtenerPieza(casillaOrigenPosibleArrastre_);
            }
        }

        if (estadoVisual_.arrastre.activo) {
            estadoVisual_.arrastre.posicionX = static_cast<float>(entrada.posicionToqueX);
            estadoVisual_.arrastre.posicionY = static_cast<float>(entrada.posicionToqueY);
            if (casillaLogica.esValida()) {
                estadoVisual_.casillaCursor = casillaLogica;
            }
        }
        return;
    }

    if (entrada.toqueSoltado) {
        if (estadoVisual_.arrastre.activo) {
            const Casilla origen  = estadoVisual_.arrastre.casillaOrigen;
            const Casilla destino = casillaLogica;
            const Pieza   pieza   = estadoVisual_.arrastre.pieza;

            const float soltadoX = estadoVisual_.arrastre.posicionX - (Constantes::TAMANO_CASILLA_PX * 0.5f);
            const float soltadoY = estadoVisual_.arrastre.posicionY - (Constantes::TAMANO_CASILLA_PX * 0.65f);

            estadoVisual_.arrastre.activo = false;
            toquePendienteArrastre_       = false;

            Movimiento movimientoValidado;
            if (destino.esValida() &&
                destino != origen &&
                validarMovimientoConVariantes(origen, destino, movimientoValidado)) {
                estadoVisual_.casillaSeleccionada = Casilla{-1, -1};
                estadoVisual_.movimientosLegalesSeleccionados.limpiar();
                intentarEnviarMovimientoHumano(movimientoValidado, false);
            } else {
                float origenX = 0.0f;
                float origenY = 0.0f;
                RenderizadorTablero::calcularCoordenadasCasilla(origen, origenX, origenY, estadoVisual_.tableroInvertido);
                iniciarAnimacionPieza(pieza, origen, soltadoX, soltadoY, origenX, origenY);
                if (destino != origen) {
                    bancoDeAudio_.reproducirEfecto(EfectoSonido::MovimientoInvalido);
                    mensajeEstado_ = "Casilla invalida: pieza devuelta a " + origen.aNotacionAlgebraica() + ".";
                }
            }
        } else {
            toquePendienteArrastre_ = false;
        }
    }
}

void Aplicacion::manejarInteraccionCasilla(Casilla casillaObjetivo, bool activarAnimacion) {
    if (!casillaObjetivo.esValida()) {
        return;
    }

    const ColorPieza turnoActual = tablero_.obtenerTurnoActual();
    const Pieza& piezaTocada     = tablero_.obtenerPieza(casillaObjetivo);

    if (estadoVisual_.casillaSeleccionada.esValida()) {
        if (casillaObjetivo == estadoVisual_.casillaSeleccionada) {
            estadoVisual_.casillaSeleccionada = Casilla{-1, -1};
            estadoVisual_.movimientosLegalesSeleccionados.limpiar();
            return;
        }

        Movimiento movimientoValidado;
        if (validarMovimientoConVariantes(estadoVisual_.casillaSeleccionada, casillaObjetivo, movimientoValidado)) {
            estadoVisual_.casillaSeleccionada = Casilla{-1, -1};
            estadoVisual_.movimientosLegalesSeleccionados.limpiar();
            intentarEnviarMovimientoHumano(movimientoValidado, activarAnimacion);
            return;
        }
    }

    if (!piezaTocada.estaVacia() && piezaTocada.color == turnoActual) {
        estadoVisual_.casillaSeleccionada = casillaObjetivo;
        ValidadorReglas::generarMovimientosLegalesDesde(
            tablero_,
            casillaObjetivo,
            estadoVisual_.movimientosLegalesSeleccionados
        );
        motorArcade_.agregarMovimientosExtra(
            tablero_, casillaObjetivo, configuracion_,
            estadoVisual_.movimientosLegalesSeleccionados, estadoVisual_.variantes
        );
        bancoDeAudio_.reproducirEfecto(EfectoSonido::SeleccionarCasilla);
        mensajeEstado_ = "Pieza seleccionada en " + casillaObjetivo.aNotacionAlgebraica() + ".";
    } else {
        estadoVisual_.casillaSeleccionada = Casilla{-1, -1};
        estadoVisual_.movimientosLegalesSeleccionados.limpiar();
        bancoDeAudio_.reproducirEfecto(EfectoSonido::MovimientoInvalido);
    }
}

void Aplicacion::intentarEnviarMovimientoHumano(const Movimiento& movimientoValidado, bool usarAnimacion) {
    proximoMovimientoConAnimacion_ = usarAnimacion;

    const Pieza& piezaOrigen = tablero_.obtenerPieza(movimientoValidado.posicionOrigen);
    const bool esCoronacion  = (piezaOrigen.tipo == TipoPieza::Peon) &&
                               (movimientoValidado.posicionDestino.fila == 0 ||
                                movimientoValidado.posicionDestino.fila == 7);

    if (esCoronacion) {
        movimientoPendienteCoronacion_ = movimientoValidado;
        estadoActual_                  = EstadoAplicacion::CoronandoPeon;
        arrastreRadialActivo_          = false;

        estadoVisual_.selectorRadial.activo             = true;
        estadoVisual_.selectorRadial.escalaApertura     = 0.0f;
        estadoVisual_.selectorRadial.sectorSeleccionado = 0;
        RenderizadorTablero::calcularCentroSeguroRadial(
            movimientoValidado.posicionDestino,
            estadoVisual_.selectorRadial.centroX,
            estadoVisual_.selectorRadial.centroY,
            estadoVisual_.tableroInvertido
        );
        mensajeEstado_ = "Coronacion radial: elige Dama, Caballo, Torre o Alfil.";
        return;
    }

    IOponente* oponenteActual = obtenerOponenteEnTurno();
    if (oponenteActual != nullptr && oponenteActual->esHumanoLocal()) {
        const std::string jugadaUCI = movimientoValidado.aFormatoUCI();
        if (jugandoEnLineaLichess_) {
            oponenteLichess_.enviarJugadaLocal(jugadaUCI);
        } else if (jugandoLocalUds_) {
            oponenteLocalUds_.enviarJugadaLocal(jugadaUCI);
        }
        static_cast<OponenteHumano*>(oponenteActual)->registrarJugadaLocal(jugadaUCI);
    }
}

void Aplicacion::procesarTurnoOponente() {
    if (estadoActual_ != EstadoAplicacion::EnPartida ||
        (estadoPartida_ != EstadoPartida::EnCurso && estadoPartida_ != EstadoPartida::Jaque)) {
        return;
    }

    IOponente* oponente = obtenerOponenteEnTurno();
    if (oponente == nullptr) {
        return;
    }

    if (!turnoSolicitado_) {
        // Si es un Bot (en especial "Tu Fantasma"), actualizarle el historial UCI reciente
        if (jugandoContraBot_ && !oponente->esHumanoLocal()) {
            std::vector<std::string> listaUCI;
            for (const auto& m : historial_.obtenerMovimientos()) {
                listaUCI.push_back(m.aFormatoUCI());
            }
            if (botActualUsaStockfish_) {
                static_cast<OponenteStockfish*>(oponente)->establecerHistorialUCI(listaUCI);
            } else {
                static_cast<OponenteMotorPropio*>(oponente)->establecerHistorialUCI(listaUCI);
            }
            mensajeEstado_ = std::string(oponente->obtenerNombre()) + " esta pensando...";
        }
        tiempoInicioTurnoOponenteMs_ = osGetTime();
        oponente->solicitarJugada(tablero_.obtenerNotacionFEN(), tablero_);
        turnoSolicitado_ = true;
    }

    if (oponente->tieneJugadaLista()) {
        // Pausa natural minima de 300 ms solo para bots locales (en Lichess aplicar al instante)
        constexpr uint64_t PAUSA_MINIMA_BOT_MS = 300ULL;
        if (!oponente->esHumanoLocal() &&
            !jugandoEnLineaLichess_ &&
            (osGetTime() - tiempoInicioTurnoOponenteMs_) < PAUSA_MINIMA_BOT_MS) {
            return;
        }

        std::string jugadaUCI = oponente->obtenerJugadaUCI();
        turnoSolicitado_ = false;

        Movimiento interpretado = Movimiento::desdeFormatoUCI(jugadaUCI);
        Movimiento validado;
        if (validarMovimientoConVariantes(interpretado.posicionOrigen, interpretado.posicionDestino, validado)) {
            if (interpretado.coronacion != TipoPieza::Ninguna) {
                validado.coronacion = interpretado.coronacion;
            }
            ejecutarMovimientoValidado(validado);
        } else if (!oponente->esHumanoLocal()) {
            // Respaldo seguro para variantes (ej. si Stockfish propuso una captura suicida en Atomico)
            ListaMovimientos legalesBot;
            ValidadorReglas::generarTodosLosMovimientosLegales(tablero_, legalesBot);
            for (std::size_t k = 0; k < legalesBot.cantidad; ++k) {
                if (!motorArcade_.esCapturaSuicidaAtomica(tablero_, legalesBot.elementos[k], configuracion_)) {
                    ejecutarMovimientoValidado(legalesBot.elementos[k]);
                    break;
                }
            }
        }
    }
}

void Aplicacion::ejecutarMovimientoValidado(const Movimiento& movimiento) {
    const bool esJugadaOponenteRemotoOBot = (obtenerOponenteEnTurno() != nullptr && !obtenerOponenteEnTurno()->esHumanoLocal());
    const ColorPieza bandoQueMovio     = tablero_.obtenerTurnoActual();
    const Pieza      piezaAntesDeMover = tablero_.obtenerPieza(movimiento.posicionOrigen);
    const int evalAntes = (!configuracion_.esPartidaEnLinea && jugandoContraBot_)
                              ? OponenteMotorPropio::evaluarPosicionCentipeones(tablero_)
                              : 0;

    const std::string mensajeVariante = motorArcade_.aplicarMovimientoConVariante(
        tablero_, movimiento, configuracion_, estadoVisual_.variantes
    );
    estadoVisual_.variantes.objetivosDisparoRey.limpiar();

    if (incrementoSegundos_ > 0 && segundosBlancas_ >= 0 && segundosNegras_ >= 0) {
        if (bandoQueMovio == ColorPieza::Blancas) segundosBlancas_ += incrementoSegundos_;
        else segundosNegras_ += incrementoSegundos_;
    }

    lienzoDeTinta_.limpiar();

    const bool usarAnimacionOponente = esJugadaOponenteRemotoOBot && mensajeVariante.empty();
    if ((proximoMovimientoConAnimacion_ || usarAnimacionOponente) && mensajeVariante.empty()) {
        float origenX = 0.0f, origenY = 0.0f;
        float destinoX = 0.0f, destinoY = 0.0f;
        RenderizadorTablero::calcularCoordenadasCasilla(movimiento.posicionOrigen, origenX, origenY, estadoVisual_.tableroInvertido);
        RenderizadorTablero::calcularCoordenadasCasilla(movimiento.posicionDestino, destinoX, destinoY, estadoVisual_.tableroInvertido);

        Pieza piezaAnimada = tablero_.obtenerPieza(movimiento.posicionDestino);
        if (piezaAnimada.estaVacia()) {
            piezaAnimada = piezaAntesDeMover;
        }
        // Bot/remoto: 16 frames (~267 ms) con curva ease-out cubica y elevacion+sombra
        const int duracion = usarAnimacionOponente ? 16 : Constantes::FOTOGRAMAS_ANIMACION_PIEZA;
        iniciarAnimacionPieza(piezaAnimada, movimiento.posicionDestino, origenX, origenY, destinoX, destinoY,
                              duracion, usarAnimacionOponente);
        animacionOponenteEnCurso_ = usarAnimacionOponente;
    }
    proximoMovimientoConAnimacion_ = true;

    Movimiento movimientoRegistrado = movimiento;
    std::string dialogoBot;
    if (!configuracion_.esPartidaEnLinea) {
        if (historial_.obtenerCantidadJugadas() < 6) {
            movimientoRegistrado.clasificacion = ClasificacionJugada::Libro;
        } else if (jugandoContraBot_ && bandoQueMovio == ColorPieza::Blancas) {
            const int evalDespues = OponenteMotorPropio::evaluarPosicionCentipeones(tablero_);
            const int delta = evalDespues - evalAntes;
            if (delta >= 220) {
                movimientoRegistrado.clasificacion = ClasificacionJugada::Brillante;
                dialogoBot = std::string(perfilBotActivo_.nombre) + ": \"" + perfilBotActivo_.dialogoBrillante + "\"";
            } else if (delta <= -220) {
                movimientoRegistrado.clasificacion = ClasificacionJugada::ErrorGarrafal;
                dialogoBot = std::string(perfilBotActivo_.nombre) + ": \"" + perfilBotActivo_.dialogoError + "\"";
            }
        }
    }

    historial_.registrarMovimiento(movimientoRegistrado);
    estadoVisual_.ultimoMovimiento = movimientoRegistrado;

    estadoPartida_ = motorArcade_.evaluarEstadoPartida(tablero_, configuracion_);
    if (jugandoEnLineaLichess_) {
        // En partidas de Lichess el servidor es la autoridad de tablas (repeticion, 50 jugadas,
        // ahogado o acuerdo): evita falsos positivos locales tras el primer movimiento.
        if (estadoPartida_ == EstadoPartida::TablasAcuerdo ||
            estadoPartida_ == EstadoPartida::TablasAhogado) {
            estadoPartida_ = ValidadorReglas::reyEstaEnJaque(tablero_, tablero_.obtenerTurnoActual())
                                 ? EstadoPartida::Jaque
                                 : EstadoPartida::EnCurso;
        }
    } else if ((estadoPartida_ == EstadoPartida::EnCurso || estadoPartida_ == EstadoPartida::Jaque) &&
               !configuracion_.tieneMutadoresActivos() &&
               registrarYVerificarTripleRepeticion()) {
        estadoPartida_ = EstadoPartida::TablasAcuerdo;
    }
    motorArcade_.actualizarEstadoVisual(tablero_, configuracion_, estadoVisual_.variantes,
                                        jugandoContraBot_ ? colorJugadorHumano_ : ColorPieza::Ninguno);
    actualizarEstadoVisualJaque();

    const EfectoSonido efectoBase = movimiento.esEnroque
                                        ? EfectoSonido::Enroque
                                        : (movimiento.esCaptura ? EfectoSonido::CapturarPieza : EfectoSonido::MoverPieza);
    if (animacionOponenteEnCurso_) {
        efectoPendienteFinAnimacion_ = efectoBase;
        jaquePendienteFinAnimacion_  = (estadoPartida_ == EstadoPartida::Jaque);
    } else {
        bancoDeAudio_.reproducirEfecto(efectoBase);
    }

    if (estadoPartida_ == EstadoPartida::Jaque) {
        if (!animacionOponenteEnCurso_) {
            bancoDeAudio_.reproducirEfecto(EfectoSonido::Jaque);
        }
        guardarAutoguardadoActual();
        mensajeEstado_ = !mensajeVariante.empty() ? mensajeVariante : ("Jugada " + movimiento.aFormatoUCI() + " - JAQUE!");
        if (!configuracion_.esPartidaEnLinea && configuracion_.modoNieblaDeGuerra && !jugandoContraBot_) {
            cambiarEstado(EstadoAplicacion::PrivacidadNiebla);
        }
    } else if (estadoPartida_ == EstadoPartida::JaqueMateBlancasGanan ||
               estadoPartida_ == EstadoPartida::JaqueMateNegrasGanan ||
               estadoPartida_ == EstadoPartida::TablasAhogado ||
               estadoPartida_ == EstadoPartida::TablasAcuerdo) {
        estadoActual_                               = EstadoAplicacion::FinPartida;
        estadoModales_.mostrarModalFinPartida       = true;
        estadoModales_.indiceFinPartidaSeleccionado = 0;
        PersistenciaPartida::eliminarAutoguardado();
        PersistenciaPartida::registrarAperturaEnFantasma(historial_);
        progreso_.registrarPartidaGanada();
        bancoDeAudio_.reproducirEfecto(EfectoSonido::Victoria);
        mensajeEstado_ = !mensajeVariante.empty() ? mensajeVariante : ("Partida finalizada tras " + movimiento.aFormatoUCI() + ".");
    } else {
        guardarAutoguardadoActual();
        mensajeEstado_ = !mensajeVariante.empty()
                             ? mensajeVariante
                             : (!dialogoBot.empty() ? dialogoBot : ("Ultima jugada: " + movimiento.aFormatoUCI()));
        // En Niebla de Guerra local, pasar por la pantalla de privacidad (cierre de tapa o Listo)
        if (!configuracion_.esPartidaEnLinea && configuracion_.modoNieblaDeGuerra && !jugandoContraBot_) {
            cambiarEstado(EstadoAplicacion::PrivacidadNiebla);
        }
    }
}

void Aplicacion::actualizarEstadoVisualJaque() {
    if (estadoPartida_ == EstadoPartida::Jaque ||
        estadoPartida_ == EstadoPartida::JaqueMateBlancasGanan ||
        estadoPartida_ == EstadoPartida::JaqueMateNegrasGanan) {
        estadoVisual_.casillaReyEnJaque = tablero_.encontrarRey(tablero_.obtenerTurnoActual());
    } else {
        estadoVisual_.casillaReyEnJaque = Casilla{-1, -1};
    }
}

void Aplicacion::finalizar() {
    if (!inicializada_) {
        return;
    }

    aptUnhook(&ganchoApt_);
    detenerHiloAutosave();
    analizador_.cancelarAnalisis();
    if (jugadorNegras_) jugadorNegras_->cancelarBusqueda();
    OponenteStockfish::finalizarMotorGlobal();
    oponenteLichess_.finalizarRed();
    oponenteLocalUds_.cerrarConexion();
    gestorStreetPass_.finalizarServicio();
    gestorQr_.detenerEscaneoCamara();
    gestorPacks_.cancelarOperacion();

    detectorMicrofono_.finalizar();
    bancoDeAudio_.finalizar();
    fotoBotEnPartida_.liberar();
    gestorSprites_.liberarRecursos();
    interfazPantallas_.finalizar();

    C2D_Fini();
    C3D_Fini();

    if (esNew3DS_) {
        osSetSpeedupEnable(false);
    }

    romfsExit();
    gfxExit();
    inicializada_ = false;
}

} // namespace Ajedrez3DS
