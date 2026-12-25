# Como funciona Ajedrez 3DS (Arquitectura Final — Pasos 1 a 6)

Esta guia documenta con exactitud la arquitectura final de **Ajedrez 3DS** para Nintendo 3DS (Old 3DS y New 3DS), el arbol real de archivos, el ciclo a 60 FPS, la integracion de **Stockfish 11 clasico**, **Lichess Board API**, conectividad local 3DS y la gestion de memoria RAM/VRAM.

---

## 1. Mapa real de carpetas y archivos

```text
/
├── Makefile                              # Compila .t3s -> romfs/gfx/*.t3x y enlaza chess_3ds.3dsx (sin .cia)
├── icon.png                              # Icono 48x48 px para el Homebrew Launcher (SMDH)
├── .gitignore                            # Excluye build/, binarios y lichess_token.txt
├── README.md                             # Guia de usuario, SD, Lichess y compilacion
├── docs/
│   ├── COMO_FUNCIONA.md                  # Este documento de arquitectura
│   └── AUDITORIA_RENDIMIENTO_Y_BUGS.md   # Auditoria tecnica de bugs, memoria y presupuesto de 16.67 ms
├── tools/
│   ├── procesar_texturas.py              # Recorta y limpia hojas de sprites con Pillow (Image.NEAREST)
│   └── generar_audio_base.py             # Genera SFX y bucles musicales CC0 (WAV PCM 16-bit 22050 Hz)
├── third_party/
│   ├── stockfish11/                      # Stockfish 11 clasico (etiqueta sf_11, sin NNUE) + COPYING (GPLv3)
│   ├── qrcodegen/                        # Nayuki QR Code Generator (C ligero)
│   └── quirc/                            # Decodificador QR quirc (C ligero para camara 320x240)
├── gfx/                                  # Sprites PNG fuente y 9 descriptores .t3s
│   ├── tablero.t3s, piezas.t3s (set seguro), piezas_alternativas.t3s, insignias.t3s
│   └── ui_hud.t3s, menu.t3s, personajes.t3s, cosmeticos.t3s, mutadores.t3s
├── romfs/                                # Empaquetado en chess_3ds.3dsx como fallback seguro
│   ├── gfx/                              # 9 atlas compilados (*.t3x)
│   ├── audio/                            # 7 SFX + 2 bucles musicales CC0 (*.wav)
│   └── datos/                            # aperturas.txt, lecciones.json, puzzles.json, historicas.pgn
├── include/                              # Interfaces C++17 organizadas por subsistema
│   ├── nucleo/
│   │   ├── Constantes.hpp                # Resoluciones 3DS, 28x28 px, rutas romfs:/ y sdmc:/, limites
│   │   ├── TiposAjedrez.hpp              # Pieza, Casilla, Movimiento, UCI, LienzoDeTinta (1024 segs)
│   │   ├── PersistenciaPartida.hpp       # autosave.json, fantasma.json y errores.json
│   │   └── Aplicacion.hpp                # Maquina de estados, aptHook y coordinacion a 60 FPS
│   ├── ajedrez/
│   │   ├── Tablero.hpp                   # Matriz 8x8, turnos, enroque, al paso, FEN (exportar/cargar)
│   │   ├── ValidadorReglas.hpp           # Reglas FIDE puras (ListaMovimientos en pila)
│   │   └── HistorialPartida.hpp          # Registro UCI, generacion PGN y guardado en SD
│   ├── analisis/
│   │   └── AnalizadorPartida.hpp         # Analisis con Stockfish 11, barra, flecha, aperturas e historicas
│   ├── oponentes/
│   │   ├── IOponente.hpp                 # Interfaz abstracta no bloqueante (FEN -> UCI)
│   │   ├── OponenteHumano.hpp            # Pass & Play local
│   │   ├── OponenteMotorPropio.hpp       # Minimax Alfa-Beta + PST + MVV-LVA (hilo threadCreate)
│   │   ├── OponenteStockfish.hpp         # Puente no bloqueante a Stockfish 11 clasico
│   │   ├── OponenteLichess.hpp           # Board API HTTPS (3ds-curl + 3ds-mbedtls sobre socInit)
│   │   └── OponenteLocalUDS.hpp          # Multijugador local wireless 3DS (udsInit)
│   ├── conectividad/
│   │   ├── GestorStreetPass.hpp          # Tarjeta binaria StreetPass (cecd:u) y JSON local
│   │   └── GestorQR.hpp                  # Generacion QR (qrcodegen) y escaneo CAMU + quirc
│   ├── graficos/
│   │   ├── GestorDeSprites.hpp           # Carga bajo demanda por escena (sdmc:/ -> romfs:/)
│   │   ├── RenderizadorTablero.hpp       # 4 capas, cosmeticos, mutadores, tinta, radial y espejo 3D
│   │   └── InterfazPantallas.hpp         # Pantallas 400x240 (izq/der 3D) y 320x240, nine-slice y HUD
│   ├── interfaz/
│   │   ├── EscenasMenu.hpp               # MenuPrincipal, ConfigPartida, Pausa, Ajustes y ajustes.cfg
│   │   ├── EscenasEntrenador.hpp         # Escalera ELO, Analizador, Entrenador, Racha Tactica y Ciegas
│   │   ├── EscenasArcadeYPersonalizar.hpp# Selector Arcade, Privacidad Niebla, Cosmeticos y Editor RGB
│   │   └── EscenasConectividad.hpp       # Hub Online Lichess, Local UDS, StreetPass y Retos QR
│   ├── entrada/
│   │   ├── GestorDeEntrada.hpp           # Stylus continuo, drag & drop, trazos tinta, D-Pad y botones
│   │   └── DetectorSoplidoMicrofono.hpp  # Borrado de tinta soplando al microfono (micInit)
│   ├── audio/
│   │   └── BancoDeAudio.hpp              # Motor real ndsp (6 canales, linearAlloc, degradacion segura)
│   └── modos/
│       ├── ConfiguracionPartida.hpp      # Bandera maestra Fair Play y toggles de variantes/mutadores
│       ├── GestorDeProgreso.hpp          # Podometro (ptmuInit), cosmeticos, logros y paleta RGB
│       └── MotorVariantesArcade.hpp      # Rey Colina, Horda, Niebla, Atomico, Rey Armado y mutadores
└── source/                               # Implementaciones espejo exacto + PuenteStockfish.hpp/.cpp
    └── main.cpp                          # Punto de entrada minimo (<25 lineas)
```

---

## 2. Maquina de Estados y Gestion de VRAM por Escena

```mermaid
stateDiagram-v2
    [*] --> MenuPrincipal
    MenuPrincipal --> ConfigPartida : Pass & Play
    MenuPrincipal --> SelectorBot : Vs. Bot (carga personajes.t3x)
    MenuPrincipal --> Entrenador : Entrenador / Puzzles (activa 3D)
    MenuPrincipal --> SelectorArcade : Arcade (carga mutadores.t3x)
    MenuPrincipal --> Conectividad : Online / UDS / StreetPass / QR
    MenuPrincipal --> Personalizar : Cosmeticos / RGB (carga cosmeticos.t3x)
    MenuPrincipal --> Ajustes : Ajustes
    ConfigPartida --> EnPartida : Jugar (descarga menu.t3x)
    SelectorBot --> EnPartida : Jugar contra Motor Propio o Stockfish 11
    SelectorArcade --> EnPartida : Jugar variante offline
    Conectividad --> EnPartida : Lichess (Fair Play ON) o Local UDS
    Conectividad --> Entrenador : Reto StreetPass o QR escaneado
    EnPartida --> CoronandoPeon : Peon en fila 0 o 7 (selector radial)
    CoronandoPeon --> EnPartida : Elegir pieza / cancelar
    EnPartida --> PrivacidadNiebla : Tras jugada en Niebla de Guerra
    PrivacidadNiebla --> EnPartida : Cerrar/abrir tapa (APTHOOK_ONRESTORE) o Listo
    EnPartida --> Pausa : START o boton tactil Pausa
    Pausa --> EnPartida : Reanudar
    Pausa --> Ajustes : Ajustes de volumen
    Pausa --> MenuPrincipal : Salir (guarda autosave o rinde en Lichess)
    EnPartida --> FinPartida : Mate / Ahogado / Tablas / Fin Lichess
    FinPartida --> Analisis : Analizar partida (bloqueado online hasta cierre)
    Analisis --> MenuPrincipal : Volver
```

### Proteccion de VRAM en Old 3DS (`GestorDeSprites`)
- **Hojas base permanentes en partida:** `tablero.t3x`, `piezas.t3x` (set seguro), `insignias.t3x`, `ui_hud.t3x`.
- **Hojas bajo demanda por escena:**
  - `menu.t3x`: cargada solo en `MenuPrincipal`, `ConfigPartida` y `Ajustes`; liberada al entrar en partida.
  - `personajes.t3x`: cargada solo en `SelectorBot`, `Entrenador` o partida contra Bot.
  - `cosmeticos.t3x`: cargada solo en `Personalizar` o en partida con cosmetico equipado.
  - `mutadores.t3x`: cargada solo en `SelectorArcade` o en partida con variantes/mutadores activos.
- Todas las hojas intentan cargar primero `sdmc:/3ds/chess_3ds/packs/<tema>/sprites/<archivo>.t3x` con fallback automatico a `romfs:/gfx/`.

---

## 3. Puente de Stockfish 11 Clasico (`OponenteStockfish` + `PuenteStockfish`)

- **Aislamiento de simbolos (`Thread`):** `libctru` define `typedef struct Thread_tag* Thread;` y Stockfish 11 define `class Thread`. Para evitar colisiones, `source/oponentes/PuenteStockfish.cpp` incluye exclusivamente cabeceras de Stockfish (sin `<3ds.h>`), mientras `OponenteStockfish.cpp` gestiona el hilo `threadCreate` y el cerrojo `LightLock`.
- **Sin `std::cin` / `std::cout` bloqueantes:** `PuenteStockfish::inicializarUnaVez()` llama una sola vez a `UCI::init`, `PSQT::init`, `Bitboards::init`, `Position::init`, `Bitbases::init`, `Search::init`, `Endgames::init` y `Threads.set(1)`. Las tablas Syzygy (`sys/mman.h`) se reemplazan con stubs limpios (`MaxCardinality = 0`).
- **Limites de RAM y prioridad por consola (`APT_CheckNew3DS`):**
  - **Old 3DS:** `Hash = 4 MB`, `Threads = 1`, prioridad del hilo `prioMain + 4`, presupuesto `350 ms` / profundidad `6`.
  - **New 3DS:** `Hash = 16 MB`, `Threads = 1`, prioridad `prioMain + 2`, presupuesto `650 ms` / profundidad `10`.
- **Cancelacion inmediata:** `cancelarBusqueda()` activa `Threads.stop = true` via `PuenteStockfish::detenerBusquedaInmediata()` y espera al hilo con `threadJoin`.
- **Ecosistema y Fair Play:** niveles 3–5 de la Escalera ELO (*Mago Tactico* Nv.5, *Estratega Real* Nv.12, *Rey Veterano* Nv.18), **Tu Fantasma** (tras consultar `fantasma.json`) y `AnalizadorPartida` usan Stockfish 11; niveles 1–2 usan `OponenteMotorPropio` ligero. Stockfish **nunca** se activa en variantes arcade ni en partidas online (`esPartidaEnLinea == true`).

---

## 4. Motor de Audio (`ndsp`), Conectividad 3DS, Variantes y Persistencia

- **Audio real (`BancoDeAudio`):** `ndspInit()` seguro (degrada a modo silencioso sin crashear si falta `dspfirm.cdc`). Canal 0 para musica en bucle (`musica_menu.wav`, `musica_partida.wav`) y canales 1..5 para SFX simultaneos. Carga WAV PCM 16-bit en `linearAlloc` + `DSP_FlushDataCache` y libera tras `ndspChnReset`.
- **Lichess Board API (`OponenteLichess`):** usa `3ds-curl` + `3ds-mbedtls` sobre `socInit` (512 KB alineados, sin `httpc`), token en `sdmc:/3ds/chess_3ds/lichess_token.txt`. Soporta `GET /api/account`, `POST /api/board/seek` (Rapida 10+0/15+10, Clasica 30+0 y Correspondencia), stream NDJSON `GET /api/board/game/stream/{gameId}`, `move`, `resign` y `draw/yes`. Activa `aplicarModoFairPlayEnLinea()` bloqueando analisis/PGN hasta el cierre del servidor.
- **Conectividad Local 3DS:**
  - `OponenteLocalUDS`: salas wireless locales sin Internet (`udsInit`, `udsSendTo`, `udsPullPacket`).
  - `GestorStreetPass`: verifica `cecd:u`, empaqueta la tarjeta binaria y lee/guarda `streetpass_recibidos.json`.
  - `GestorQR`: genera retos `CHESS3DS|<FEN>|<etiqueta>` con `qrcodegen` (dibujado con `C2D_DrawRectSolid`, cero VRAM) y escanea con camara trasera 320x240 (`CAMU`) + `quirc` en hilo secundario.
- **Mecanicas tactiles y hardware 3DS:**
  - Drag & drop continuo con sombra base + animacion ~150 ms + selector radial de coronacion (~120 ms).
  - Modo Tinta de 1024 segmentos (`~20 KB` estaticos) borrable con boton tactil, `R` o soplando al microfono (`micInit`).
  - Espejo Tactico 3D estereoscopico en Entrenador (`gfxSet3D(true)` + `osGet3DSliderState()`, con aura para 2DS).
  - Niebla de Guerra con relevo de turno al cerrar/abrir la consola (`APTHOOK_ONSUSPEND`/`APTHOOK_ONRESTORE`) o boton manual "Listo".
  - Podometro (`ptmuInit` / `PTMU_GetTotalStepCount`, tope diario 1000 pasos) y Editor RGB en tiempo real guardados en `progreso.json`.
- **Persistencia en `sdmc:/3ds/chess_3ds/`:** `ajustes.cfg`, `autosave.json`, `progreso.json`, `fantasma.json`, `errores.json`, `streetpass_recibidos.json`, `lichess_token.txt` y `partidas/*.pgn`.
