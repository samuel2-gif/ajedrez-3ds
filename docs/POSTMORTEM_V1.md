# Post-Mortem Técnico y Guía de Inicio Homebrew 3DS — Ajedrez 3DS (v1.0)

Este documento narra la historia real de desarrollo de **Ajedrez 3DS v1.0** desde el primer commit (`d580385`) hasta el lanzamiento oficial verificado en hardware real (`2de314c`). Está pensado tanto como registro técnico del proyecto como **guía práctica para cualquier desarrollador que quiera crear su primer homebrew nativo para Nintendo 3DS** y ahorrarse los dolores de cabeza clásicos de `.cia`, `soc:u`, `3ds-mbedtls` y multihilo en ARM11.

---

## 1. Cómo planteamos el proyecto desde cero (lo más difícil: empezar)

### Objetivo inicial
Construir un juego de ajedrez nativo para **Nintendo 3DS / 2DS** (Old y New) en **C++17** usando el ecosistema oficial de **devkitPro** (`devkitARM`, `libctru`, `citro2d`, `citro3d`, `tex3ds`, `ndsp`, `3ds-curl`, `3ds-mbedtls`), con:
- **60 FPS constantes** en ambas pantallas (`400×240` superior y `320×240` táctil inferior).
- **Motor Stockfish 11 clásico** (evaluación HCE sin NNUE, ideal para ARM11 sin NEON) y **Lichess Board API** por HTTPS.
- Licencia **GNU GPLv3** (`LICENSE`, compatible con Stockfish 11).
- Empaquetado dual desde el día uno: **`.3dsx`** (Homebrew Launcher / Azahar) y **`.cia`** (instalable en el Menú HOME vía FBI).

### Arquitectura por capas (por qué importó tanto)
Para no terminar con un `main.cpp` gigante imposible de depurar, separamos cada subsistema desde el inicio:
- `source/nucleo/` y `include/nucleo/`: `Aplicacion` (máquina de estados y bucle `aptMainLoop()`), `Constantes`, `TiposAjedrez`, `PersistenciaPartida`. `source/main.cpp` solo reserva `Aplicacion` en el **heap** (`std::make_unique<Aplicacion>()`) y fija `u32 __stacksize__ = 256 * 1024;` (la pila por defecto en 3DS es de solo **32 KB**, lo que causa *Stack Overflow* inmediato en arranque si instanciabas objetos grandes en la pila).
- `source/ajedrez/`: `Tablero`, `ValidadorReglas`, `HistorialPartida`.
- `source/graficos/`: `GestorDeSprites` (carga y descarga de atlas `.t3x` por escena para proteger VRAM en Old 3DS), `RenderizadorTablero`, `InterfazPantallas`.
- `source/interfaz/`: escenas desacopladas (`EscenasMenu`, `EscenasEntrenador`, `EscenasArcadeYPersonalizar`, `EscenasConectividad`).
- `source/oponentes/`: `OponenteMotorPropio`, `OponenteStockfish`, `PuenteStockfish`, `OponenteLichess`, `OponenteLocalUDS`.
- `source/analisis/`: `AnalizadorPartida` (arquitectura de 3 capas + caché en SD).
- `romfs/`: datos offline (`academia/`, `puzzles.json`, `aperturas.txt`, `historicas.pgn`, `cacert.pem`), audio `.wav` y atlas compilados `romfs/gfx/*.t3x`.

### Estrategia de CPU y optimización
- **Bucle gráfico en Core 0 a 60 FPS** con cero asignaciones dinámicas en el renderizado.
- **Core 2 dedicado en New 3DS** (`CanAccessCore2: true` en el `.rsf` + `APT_CheckNew3DS()`), con **fallback automático a Core 1 → Core 0** para mantener compatibilidad total con Old 3DS/2DS.
- En el `Makefile`, compilación con `-O3 -fomit-frame-pointer` específicamente para `HOT_CORE_OBJS` (Stockfish 11, generador de jugadas y analizador), lo que llevó a Stockfish 11 en New 3DS a ~74k NPS (~144 ms/jugada en el analizador).

---

## 2. El mayor dolor de cabeza del inicio: el `.cia` que decía "no hay tarjeta SD"

### El problema
Durante días vivimos uno de los errores más engañosos del desarrollo en 3DS:
- `chess_3ds.3dsx` corría perfecto a 60 FPS tanto en Azahar como en una New Nintendo 3DS real desde Homebrew Launcher.
- Al empaquetar `chess_3ds.cia` e instalarlo con FBI en la misma New 3DS real, al pulsar A en el Menú HOME la consola mostraba **`ErrDisp: The SD card was removed`** (o anteriormente un *data abort* en el proceso `menu`), aunque el resto de juegos de la microSD funcionaban perfectamente.

### Qué probamos y descartamos (commits `858c926` → `c0f5ab3` → `54d3bed` → `294d53c`)
1. Validar la microSD, formato FAT32 y comparar binariamente nuestro `.cia` contra un `.cia` homebrew funcional (`3DSident.cia`).
2. Cambiar `MediaFootPadding: false`, probar `EnableCompress: false`, completar `SystemCallAccess`, cambiar `UniqueId`, probar `makerom v0.18.3` vs `v0.19.0`, e incluso compilar un `test_minimo.cia` de 15 líneas que **también** arrojó `The SD card was removed`. Eso probó al 100% que el fallo no era nuestro código C++, sino el empaquetado `.cia`.

### Por qué pasaba y cómo se resolvió (commit `d6884f6`)
El problema era generar el `.cia` en **1 solo paso** (`makerom -f cia -elf ...`) con un `.rsf` incompleto, lo que producía cabeceras/NCCH que el módulo `FS` de una consola retail rechazaba al montar `RomFS`/`sdmc:`.

La solución definitiva fue adoptar el flujo estándar de **2 pasos (`.cxi` → `.cia`)** con la plantilla [`meta/cia_workaround.rsf`](../meta/cia_workaround.rsf) (estilo *Universal-Team / Steveice10 buildtools*), `bannertool` y **`-exefslogo`** en el [`Makefile`](../Makefile):

```makefile
cia: all
	@bannertool makebanner -i gfx/sistema/banner.png -a gfx/sistema/banner.wav -o $(BUILD)/banner.bin
	@bannertool makesmdh -s "$(APP_TITLE)" -l "$(APP_DESCRIPTION)" -p "$(APP_AUTHOR)" -i icon.png -o $(BUILD)/icon.bin
	# Paso 1/2: Generar .cxi con cia_workaround.rsf, -target t y -exefslogo
	$(MAKEROM) -f cxi -target t -exefslogo -o $(BUILD)/$(TARGET).cxi -elf $(TARGET).elf \
	  -rsf meta/cia_workaround.rsf -icon $(BUILD)/icon.bin -banner $(BUILD)/banner.bin \
	  -DAPP_TITLE="$(APP_TITLE)" -DAPP_PRODUCT_CODE="CTR-P-AJ3D" -DAPP_UNIQUE_ID=0xF7A12 \
	  -DAPP_ROMFS=$(ROMFS) -DAPP_CATEGORY=Application -DAPP_USE_ON_SD=true -DAPP_ENCRYPTED=false \
	  -DAPP_MEMORY_TYPE=Application -DAPP_SYSTEM_MODE=64MB -DAPP_SYSTEM_MODE_EXT=124MB \
	  -DAPP_CPU_SPEED=804MHz -DAPP_ENABLE_L2_CACHE=true -DAPP_VERSION_MAJOR=1
	# Paso 2/2: Envolver el .cxi en el paquete .cia final
	$(MAKEROM) -f cia -o $(TARGET).cia -content $(BUILD)/$(TARGET).cxi:0:0
```

Puntos clave de [`meta/cia_workaround.rsf`](../meta/cia_workaround.rsf) que hicieron que el `.cia` abriera y leyera `romfs:` y `sdmc:` a la primera:
- `Logo: Homebrew` + flag `-exefslogo` en `makerom -f cxi -target t`.
- `MediaFootPadding: false`, `FreeProductCode: true`, `UseOnSD: true`, `EnableCrypt: false`.
- `FileSystemAccess` con `DirectSdmc` y `DirectSdmcWrite`, `RomFs: RootPath: $(APP_ROMFS)`.
- `CanAccessCore2: true`, `SystemMode: 64MB`, `SystemModeExt: 124MB`, `CpuSpeed: 804MHz`, `EnableL2Cache: true` y `ServiceAccessControl` con `cam:u`, `soc:u`, `dsp::DSP`, `ptm:u`, `nwm::UDS`, `cecd:u`, etc.
- Detalle completo de esa investigación en [`docs/CIA_ERRDISP_POSTMORTEM.md`](CIA_ERRDISP_POSTMORTEM.md).

---

## 3. TLS y Certificados con Lichess (`CURL 60`)

### El problema
Al intentar autenticar el token en `https://lichess.org/api/account` con `3ds-curl` + `3ds-mbedtls`, la conexión fallaba sistemáticamente y la UI mostraba el mensaje genérico de *"revisa Wi-Fi"*.

### Causa raíz y solución
1. Nuestro archivo inicial `romfs/datos/cacert.pem` (1.9 KB) solo contenía **ISRG Root X1** (Let's Encrypt). Sin embargo, el certificado real de `lichess.org` está emitido por **Google Trust Services (`CN=WE6` → `GTS Root R4`/`R1`)**, por lo que `mbedTLS` rechazaba el handshake con **`CURL 60` (`CURLE_PEER_FAILED_VERIFICATION`)**.
2. Además, enmascarar cualquier fallo de `libcurl` con un texto genérico nos ocultaba el error real.

**Corrección:**
- Actualizamos [`romfs/datos/cacert.pem`](../romfs/datos/cacert.pem) con un bundle compacto de **11 raíces oficiales de Mozilla** (`GTS Root R1/R3/R4`, `ISRG Root X1/X2`, `GlobalSign Root CA`, `DigiCert Global Root G2`, `USERTrust RSA` y `Sectigo`): pequeño para parsear rápido en ARM11, suficiente para `lichess.org` y GitHub.
- Mostramos siempre el diagnóstico real (`CURLcode` + `curl_easy_strerror()` + código HTTP + endpoint) y añadimos respaldo automático si el reloj RTC de una consola está desfasado.

---

## 4. Inanición de CPU, latencia de 10–30 s y errores `CURL 28` / `CURL 52`

### El problema
Una vez autenticado en Lichess, las jugadas tardaban **10–30 segundos** en enviarse o reflejarse, y después aparecían timeouts **`CURL 28`** (`CURLE_OPERATION_TIMEDOUT`) y **`CURL 52`** (`CURLE_GOT_NOTHING`) incluso contra la IA de Lichess.

### Qué probamos (y por qué no bastó)
1. **Mover los hilos fuera de Core 0:** Inicialmente `hiloRed_` y `hiloColaPost_` corrían en Core 0 con menor prioridad que el bucle de 60 FPS (`prioMain + 2` / `+ 3`), sufriendo inanición de CPU durante el cifrado TLS de `mbedTLS`. Al moverlos a Core 2/Core 1, forzar IPv4 (`CURL_IPRESOLVE_V4`) y activar `CURLOPT_TCP_NODELAY = 1L`, la latencia bajó de 10–30 s a ~3–6 s.
2. **Keep-Alive y luego `CURLOPT_FRESH_CONNECT = 1L` + `"Connection: close"` + `"Expect:"` + `LightEvent` + reintentos:** Redujo `CURL 52`, pero `CURL 28` seguía apareciendo intermitentemente porque **dos hilos concurrentes (`hiloRed_` y `hiloColaPost_`) competían simultáneamente sobre `soc:u` y `3ds-mbedtls`**.
3. **Pilas de 48 KB / 64 KB:** Con el bundle de 11 certificados X.509 en `3ds-mbedtls`, 48–64 KB quedaban al límite y producían *Data Aborts* intermitentes al iniciar el handshake TLS.

### Solución definitiva (arquitectura actual en `OponenteLichess.cpp`)
- **Un único hilo de red (`hiloRed_`) en Core 2 con pila de 128 KB (`128 * 1024`) y `curl_multi` (`CURLM*`):**
  - Eliminamos `hiloColaPost_` como hilo independiente; `hiloRed_` multiplexa con `curl_multi_perform()` + `curl_multi_wait(..., 20 ms)` tanto el stream NDJSON (`/api/board/game/stream/{gameId}`) como el `POST` saliente en turno desde `colaPost_` (`/move/{uci}`, `/resign`, `/abort`, `/draw/yes`, `/draw/no`, `/claim-victory`, `/chat`).
  - Opciones obligatorias en 3DS: `CURLOPT_NOSIGNAL = 1L`, `CURLOPT_IPRESOLVE = CURL_IPRESOLVE_V4`, `CURLOPT_TCP_NODELAY = 1L`, `CURLOPT_HTTP_VERSION = CURL_HTTP_VERSION_1_1`, `CURLOPT_DNS_CACHE_TIMEOUT = 300L`, `CURLOPT_CONNECTTIMEOUT = 10L`, `CURLOPT_TIMEOUT = 15L` (en `POST`), `CURLOPT_TIMEOUT = 0L` + `CURLOPT_BUFFERSIZE = 16384L` + reconexión automática a los 300 ms (en el stream).
  - Búfer `socInit` ampliado a **1 MB (`0x100000`)** alineado a `0x1000`.
  - Cero contención entre hilos sobre `soc:u`/`mbedTLS`, menor consumo de RAM y partidas estables en consola real.

---

## 5. Crash intermitente al pasar de Lichess a `AnalizadorPartida`

### Causa raíz
Al terminar una partida de Lichess y pulsar **"Analizar partida"**, `Aplicacion.cpp` llamaba a `oponenteLichess_.finalizarRed()`, que ejecutaba `curl_global_cleanup()`, **`socExit()`** y `free(buferSoc_)` **a mitad de sesión** (además, anteriormente `hiloColaPost_` no tenía `CURLOPT_XFERINFOFUNCTION` para abortar un `POST` en vuelo). En hardware 3DS real, desmontar `soc:u` y `curl_global_cleanup()` a mitad del ciclo de vida del proceso puede disparar un crash inmediato al Menú HOME.

### Solución
- Creamos `OponenteLichess::detenerPartidaActiva()`: señaliza `cancelarHilo_ = true`, realiza un único `threadJoin` + `threadFree` de `hiloRed_` (que limpia todos sus handles con `curl_multi_remove_handle` + `curl_easy_cleanup` + `curl_multi_cleanup`) y vacía `colaPost_`, **sin llamar a `socExit()` ni `curl_global_cleanup()`**.
- `finalizarRed()` queda reservado exclusivamente para el destructor / cierre de la aplicación.
- En `Aplicacion.cpp`, antes de lanzar `analizador_.analizarHistorial(...)`, cerramos el modal (`mostrarModalFinPartida = false`), ejecutamos `oponenteLichess_.detenerPartidaActiva()`, limpiamos `jugandoEnLineaLichess_ = false` y `configuracion_.esPartidaEnLinea = false`, y validamos que cada jugada del historial sea legal desde la posición inicial.

---

## 6. Condición de carrera en la "primera partida muda" y color desincronizado

Al entrar rápido a Online tras abrir el juego, la primera partida a veces no respondía mientras la segunda sí:
1. **Validación incompleta al habilitar botones:** `hiloValidacionCuenta()` marcaba `estadoConexion_ = CuentaLista` *antes* de terminar su segunda petición `GET /api/account/playing` (y sin `CURLOPT_XFERINFOFUNCTION`). Al mover `/api/account/playing` **antes** de pasar a `CuentaLista` y bloquear los botones del lobby mientras `estaOcupadoRed()` es `true` (mostrando `"Conectando con Lichess..."`), desapareció la carrera.
2. **Color aleatorio en `Vs IA`:** Al elegir `Color: Aleatorio` en `POST /api/challenge/ai`, asumíamos `Blancas` sin leer `"color"` del JSON de respuesta. Ahora leemos `"color"` (`"white"` / `"black"`) directamente de la respuesta de Lichess y resincronizamos `tablero_` con `historialMovesServidor_` al reconectar o ante cualquier rechazo `HTTP 400`.
3. **Limpieza de eventos y buffers:** Limpiar `buferLineaParcial_`, `historialMovesServidor_`, `colaPost_` y eventos (`LightEvent_Clear`) en cada arranque/reinicio evitó arrastrar basura entre partidas.

---

## 7. Estabilidad de PGN, UI (400×240 / 320×240) y limpieza pre-release

- **Crash en `Y Guardar PGN`:** En Lichess y Local UDS, `jugadorNegras_` es `nullptr`; `Aplicacion::guardarPartidaEnSD()` llamaba a `jugadorNegras_->obtenerNombre()` sin comprobar nulidad. Se protegió con comprobación de punteros, nombres desde `oponenteLichess_.obtenerInfoJugadores()`, `mkdir(..., 0777)` recursivo y validación de `fopen` / `fwrite` / `fclose`.
- **Watchdog de Stockfish para ambos bandos:** En `Aplicacion::actualizarAnimacionesYRelojes()`, el watchdog solo vigilaba `jugadorNegras_`, omitiendo al bot cuando el humano jugaba con Negras (`jugadorBlancas_`). Corregido para ambos bandos.
- **UI legible en 240p:** Sustitución de textos en una línea por `dibujarTextoEnvuelto()` (con recuadro oscuro de alto contraste para errores HTTP), truncamiento con `"..."` en nombres largos de Lichess para no invadir los relojes ni la columna derecha, y eliminación de toda línea temporal de depuración.
- **Limpieza de salidas y modos v1.1:** Todas las salidas de Lichess (`Pausa -> Salir`, `FinPartida -> Revancha/Reiniciar/Cancelar`) detienen `oponenteLichess_` y limpian las banderas online. Se retiraron los modos pospuestos para v1.1 (*Rey Armado* y *Niebla de Guerra*) y sus textos huérfanos, conservando sus sprites en `assets_backup/rey_armado/`.

---

## 8. Reglas de oro para quien empiece su primer homebrew en Nintendo 3DS

1. **Nunca instancies tu clase principal en la pila:** La pila por defecto en 3DS es de 32 KB. Usa `std::make_unique<Aplicacion>()` en el heap y declara `u32 __stacksize__ = 256 * 1024;` en `main.cpp`.
2. **Empaqueta `.cia` siempre en 2 pasos (`.cxi` → `.cia`) con `-exefslogo`:** Usa `cia_workaround.rsf`, `-f cxi -target t -exefslogo` y luego `-f cia -content app.cxi:0:0`. Te ahorrará días persiguiendo falsos positivos de `ErrDisp: The SD card was removed`.
3. **Si usas `libcurl` + `mbedTLS`, usa un solo hilo con `curl_multi` y pila ≥ 128 KB:** Dos hilos concurrentes sobre `soc:u` provocan timeouts (`CURL 28/52`), y pilas de 48–64 KB desbordan durante el handshake TLS. Pon siempre `CURLOPT_NOSIGNAL = 1L`, `CURL_IPRESOLVE_V4`, `CURLOPT_TCP_NODELAY = 1L` y `HTTP/1.1`.
4. **Inicializa `socInit()` y `curl_global_init()` una sola vez y libera solo al salir:** Evita llamar a `socExit()` / `curl_global_cleanup()` a mitad de sesión; cierra únicamente tus handles (`curl_easy_cleanup` / `curl_multi_cleanup`) y tus hilos al cambiar de escena.
5. **Incluye un bundle CA compacto y actualizado en `romfs:/`:** No confíes en un único certificado raíz; los servidores modernos rotan entre GTS, ISRG, DigiCert y Sectigo. Muestra siempre `CURLcode` + código HTTP reales en pantalla al depurar.
6. **Protege Core 0 para tus 60 FPS:** Mueve IA y red a **Core 2** en New 3DS (`CanAccessCore2: true`) con fallback a Core 1/Core 0 en Old 3DS, y nunca hagas asignaciones dinámicas ni llamadas a `APT_*` desde hilos secundarios.
7. **Carga y libera atlas `.t3x` por escena y usa formatos comprimidos (`rgb565` / `rgba5551`):** La VRAM y Linear RAM en Old 3DS son preciosas; liberar `menu.t3x` o `personajes.t3x` cuando no están en pantalla mantiene el juego fluido en toda la familia 3DS/2DS.
8. **Prueba siempre en consola real, no solo en emulador:** Azahar/Citra son excelentes para iterar rápido, pero fallos de `ExHeader`/`.cia`, `soc:u`, `cam:u`, `ndsp` (`dspfirm.cdc`) y pilas de `mbedTLS` solo aparecen en hardware real.
