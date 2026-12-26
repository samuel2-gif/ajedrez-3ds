# Ajedrez 3DS (v1.0)

Ajedrez homebrew nativo para **Nintendo 3DS** (Old 3DS, Old 2DS, New 3DS y New 2DS XL) desarrollado en **C++17** con `devkitARM`, `libctru`, `citro2d`, `citro3d`, `ndsp`, `3ds-curl`, `3ds-mbedtls` y **Stockfish 11 clasico** (sin NNUE).

## Caracteristicas principales (v1.0)

- **Motor nativo en C++17 a 60 FPS (`libctru` / `citro2d` / `citro3d`):** arrastrar y soltar piezas con sombra proyectada, modo clasico clic-origen/clic-destino, animaciones suaves, **Modo Tinta** (1024 segmentos borrables con boton, `R` o soplando al microfono) y **Selector Radial de Coronacion**.
- **Stockfish 11 integrado en Core 2 (con fallback para Old 3DS):** motor clasico HCE compilado nativamente (sin NNUE) corriendo en **Core 2** en New 3DS (Core 1 en Old 3DS) junto con `OponenteMotorPropio`, **Tu Fantasma**, rivales por horario/calendario y **Creador/Editor de Bots** con nombre, frase (`swkbd`) y foto personalizada desde SD o Camara 3DS.
- **Analizador de partidas post-juego:** evaluacion asincrona en streaming sobre Core 2 con barra de evaluacion en vivo, precision Blancas/Negras, insignias de calidad (`!!`, `Mejor`, `?!`, `?`, `??`), flecha de mejor jugada, libro de aperturas y cache en SD.
- **Academia y Puzzles (8 Bloques — 135 lecciones basadas en Capablanca):** Primeros Pasos, Jaque y Reglas Especiales, Mates Elementales, Principios y Aperturas, Tactica I y II, Estrategia y Finales de Libro, con validacion estricta de jaque, **Espejo Tactico 3D**, **Racha Tactica** (30 puzzles validados con `python-chess`), **Diario de Errores (`??`)** y 5 partidas historicas PGN.
- **3 Modos Arcade activos (v1.0) y Personalizacion:** **Rey de la Colina**, **Horda** y **Ajedrez Atomico** (explosion 3x3 completa con esquinas y victoria inmediata por rey), con mini-manual interactivo (`Como jugar`), mutadores (*Caballo Teletransportador*, *Peon Escudo*), **Podometro diario**, **Editor de Paletas RGB**, guardado de **PGN** en la SD y **Packs / Bots por QR**.
- **Lichess Board API (`3ds-curl` + `3ds-mbedtls` con `curl_multi` en Core 2):**
  - Sesion persistente guardada en `sdmc:/3ds/chess_3ds/lichess_token.txt` (login por teclado `swkbd` o QR + boton `Cerrar sesion`).
  - HUD limpio con **nombre y Elo** de ambos jugadores y proteccion estricta de **Fair Play**.
  - **Lobby completo:** busqueda publica (`10+0`, `10+5`, `15+10`, `20+0`, `30+0`, `30+20` y Correspondencia `1d/3d/7d`, por puntos o amistosa, en *Estandar*, *Rey de la Colina*, *Horda* y *Atomico*), **Practica vs IA de Lichess** (niveles 1–8, color y ritmo `5+0`/`10+0`/`15+10`), **Retar a un amigo** y **Reconexion** a partidas en curso.
  - **Menu de Pausa oficial en partida:** ofrecer/aceptar/rechazar tablas, abortar (primeros 2 movimientos) o rendirse, reclamar victoria por desconexion (`opponentGone`) y chat rapido (`Buena suerte!`, `Buena partida!`, `Gracias`).
- **Conectividad local 3DS y Audio real (`ndsp`):** multijugador local inalambrico (**UDS**), tarjetas **StreetPass**, retos por **QR** y 6 canales PCM de audio (`sdmc:/3ds/dspfirm.cdc`, degradacion silenciosa si falta).

---

## Compatibilidad

- **Probado en hardware real:** **New Nintendo 3DS** (60 FPS constantes, Stockfish 11 en Core 2 y Lichess Board API).
- **Old Nintendo 3DS / Old 2DS:** Compatible a nivel de código (fallback automático de hilos Core 2 → Core 1 → Core 0 y gestión de VRAM por escena), pero **pendiente de pruebas exhaustivas en consola real** (puede presentar menor velocidad de análisis en Stockfish y mayor tiempo de respuesta en TLS/Lichess debido a las diferencias de CPU y RAM).

---

## Instalacion en consola / emulador

### Instalacion directa por Codigo QR (FBI)
Escanea este codigo QR desde **FBI -> Remote Install -> Scan QR Code** en tu Nintendo 3DS/2DS para descargar e instalar automaticamente la ultima version de `chess_3ds.cia`:

![Codigo QR de instalacion directa para FBI](docs/qr_cia.png)

> URL directa del QR: `https://github.com/samuel2-gif/ajedrez-3ds/releases/latest/download/chess_3ds.cia`

### Instalacion manual
- **`.cia` (Recomendado para consola con CFW):** descarga `chess_3ds.cia` desde [Releases](https://github.com/samuel2-gif/ajedrez-3ds/releases/latest), copialo a tu tarjeta SD e instalalo con **FBI** para abrirlo directamente desde el HOME Menu con su banner y audio propios.
- **`.3dsx` (Homebrew Launcher / Azahar):** descarga `chess_3ds.3dsx`, copialo a `sdmc:/3ds/chess_3ds.3dsx` y ejecutalo desde el Homebrew Launcher o el emulador **Azahar**.
- **Audio (`dspfirm.cdc`):** asegurate de contar con `sdmc:/3ds/dspfirm.cdc` para habilitar musica y efectos de sonido por hardware DSP.

---

## Compilacion (`.3dsx`)

### Requisitos
1. Instalar **devkitPro** con `3ds-dev` (`devkitARM`, `libctru`, `citro2d`, `citro3d`, `tex3ds`).
2. Instalar los portlibs HTTPS desde MSYS2 de devkitPro:
   ```bash
   pacman -S --noconfirm --needed 3ds-curl 3ds-mbedtls
   ```

### Compilar
Desde la terminal **devkitPro MSYS2** en la raiz del proyecto:
```bash
make
```
Esto compila automaticamente los 9 atlas `.t3s` hacia `romfs/gfx/*.t3x`, enlaza Stockfish 11, `3ds-curl`/`mbedtls`, `qrcodegen` y `quirc`, y genera **`chess_3ds.3dsx`** con su icono (`icon.png`) y metadatos integrados.

Para limpiar y recompilar desde cero:
```bash
make clean && make
```

### Empaquetado oficial `.cia` (instalable en HOME Menu)
El proyecto utiliza el flujo estándar de **2 pasos (`.cxi` → `.cia`)** con [meta/cia_workaround.rsf](meta/cia_workaround.rsf), el banner gráfico (`gfx/sistema/banner.png`), el audio de banner (`gfx/sistema/banner.wav`) y el target `make cia`.

1. Descarga e instala en tu `PATH` (por ejemplo en `C:\devkitPro\tools\bin`) las dos utilidades estándar de empaquetado 3DS:
   - **`bannertool`**: https://github.com/Steveice10/bannertool/releases
   - **`makerom`**: https://github.com/jakcron/Project_CTR/releases *(verificado en consola real con `v0.18.3` y `v0.19.0`; puedes indicar otra ruta con `make cia MAKEROM=/ruta/a/makerom`)*
2. Ejecuta desde la raíz del proyecto:
   ```bash
   make cia
   ```
Esto ejecuta `bannertool makebanner`, `bannertool makesmdh`, `makerom -f cxi -target t -exefslogo` (`build/chess_3ds.cxi`) y `makerom -f cia -content build/chess_3ds.cxi:0:0` para generar **`chess_3ds.cia`** listo para instalar con FBI en Old 3DS / 2DS y New 3DS / New 2DS XL.

---

## Controles

| Control | Accion |
| --- | --- |
| **Stylus (pantalla tactil)** | Arrastrar y soltar piezas, tocar origen/destino, navegar menues, dibujar en Modo Tinta o girar el selector radial |
| **Cruceta (D-Pad) / Circle Pad** | Mover cursor, navegar menues y elegir sector radial de coronacion |
| **C-Stick (New 3DS)** | Avanzar y retroceder jugadas en el Analizador Post-Partida |
| **Boton A / B** | Confirmar / Cancelar o volver |
| **Boton X** | Alternar insignias de analisis offline (bloqueado en online) / Modo Ciegas en Entrenador |
| **Boton Y** | Guardar partida en PGN (`sdmc:/3ds/chess_3ds/partidas/ultima_partida.pgn`) / Ver Solucion animada en Entrenador |
| **Boton L (mantener) / Boton tactil Tinta** | Activar Modo Tinta para dibujar notas sobre el tablero |
| **Boton R / Boton tactil Borrar / Soplar microfono** | Limpiar trazos de tinta del tablero |
| **SELECT** | Reiniciar partida actual |
| **START / Boton tactil Pausa** | Abrir menu de Pausa en partida (o salir desde el Menu Principal) |
| **SELECT + L + R** | Activar / desactivar el **micro-perfilador en vivo** (FPS, CPU ms, GPU ms y Linear RAM libre) |
| **Cerrar y abrir tapa (o Sleep 2DS)** | Revelar el turno del siguiente jugador en **Niebla de Guerra** |
| **Slider 3D** | Activar profundidad estereoscopica de piezas amenazadas en el **Entrenador** |

---

## Estructura de la tarjeta SD (`sdmc:/3ds/chess_3ds/`)

```text
sdmc:/3ds/chess_3ds/
├── ajustes.cfg                  # Volumen de musica/SFX y pack activo
├── autosave.json                # Autoguardado automatico tras cada jugada y al suspender
├── progreso.json                # Victorias, retos, pasos del podometro, cosmeticos y paleta RGB
├── fantasma.json                # Libro personal de aperturas para "Tu Fantasma"
├── errores.json                 # Diario de Errores (posiciones ?? guardadas por el Analizador)
├── streetpass_recibidos.json    # Tarjetas y retos recibidos por StreetPass
├── lichess_token.txt            # Token personal de Lichess (ver seccion siguiente)
├── partidas/                    # Partidas exportadas en formato PGN
└── packs/
    └── <nombre_tema>/
        ├── sprites/             # Atlas .t3x personalizados (fallback automatico a romfs:/gfx/)
        └── audio/               # Archivos .wav PCM 16-bit personalizados (fallback a romfs:/audio/)
```

### Configuracion de Lichess Online (`lichess_token.txt`)
1. Inicia sesion en [lichess.org](https://lichess.org), ve a **Preferencias -> Tokens de acceso a la API** y crea un token personal con el permiso **`board:play`**.
2. Guarda el token (en una sola linea, sin espacios extra) en `sdmc:/3ds/chess_3ds/lichess_token.txt` en la tarjeta SD de tu 3DS.
3. En el juego, entra en **Online -> Lichess Board API** y pulsa **Validar Token**.
4. *Nota de la Board API:* las busquedas publicas admiten **Rapida (10+0, 15+10), Clasica (30+0) y Correspondencia**; *blitz* solo esta disponible en retos directos o contra la IA de Lichess.

### Instalacion de Contenido Personalizado por Codigo QR (Bots, Temas y Packs)
Desde **Menu Principal -> Personalizar -> Escanear QR**, puedes instalar contenido adicional apuntando la camara trasera de la 3DS:

1. **Bot personalizado (100% Offline, se guarda en `sdmc:/3ds/chess_3ds/bots/<id>.json` y aparece en *Vs. Bot*):**
   ```text
   CH3D:BOT|{"id":"gambito","nombre":"Gambito","elo":1400,"skill":8,"avatar":2,"frase":"Buena jugada"}
   ```
2. **Tema / Paleta de tablero (100% Offline, se guarda en `sdmc:/3ds/chess_3ds/temas/<id>.json`):**
   ```text
   CH3D:TEMA|{"id":"bosque","nombre":"Bosque","clara":"D8E8C8","oscura":"4B7344"}
   ```
3. **Pack remoto HTTPS de Musica, SFX, Piezas y Accesorios (ej. alojado en GitHub Raw):**
   ```text
   CH3D:PACK|https://raw.githubusercontent.com/<usuario>/<repo>/main/pack.json
   ```
   Ejemplo de `pack.json` (max. 16 KB; cada archivo `.wav` o `.t3x` tiene limite de 4 MB y solo se permiten URLs `https://`):
   ```json
   {
     "id": "retro_8bit",
     "nombre": "Pack Retro",
     "archivos": [
       {"ruta": "audio/musica_menu.wav", "url": "https://.../musica_menu.wav"},
       {"ruta": "audio/clic.wav",        "url": "https://.../clic.wav"},
       {"ruta": "sprites/piezas.t3x",    "url": "https://.../piezas.t3x"},
       {"ruta": "sprites/cosmeticos.t3x","url": "https://.../cosmeticos.t3x"},
       {"ruta": "sprites/menu.t3x",      "url": "https://.../menu.t3x"}
     ]
   }
   ```
   Los archivos descargados se guardan en `sdmc:/3ds/chess_3ds/packs/<id>/` y se seleccionan desde las pestanas **Audio**, **Sprites** (incluyendo **Portada** y **Titulo Inicio**) y **Bots** de **Personalizar**.

### Como crear tus propios Packs con `tools/creador_packs.py`
El repositorio incluye [tools/creador_packs.py](tools/creador_packs.py) y una plantilla de referencia en [packs/ejemplo_pack/pack.json](packs/ejemplo_pack/pack.json) para generar packs listos para 3DS en segundos:

1. Prepara una carpeta de entrada (ej. `./mi_pack`) con subcarpetas `audio/` (`.wav`, `.mp3` o `.ogg`) y/o `sprites/` (carpetas `piezas/`, `cosmeticos/`, `menu/` con PNGs o `.t3s`).
2. Instala la dependencia de QR una sola vez (`pip install qrcode[pil]`) y ejecuta:
   ```bash
   python tools/creador_packs.py --id retro_8bit --nombre "Pack Retro" --entrada ./mi_pack --usuario samuel2-gif --repo ajedrez-3ds
   ```
3. El script convierte automaticamente el audio a **WAV PCM 16-bit, 16 kHz mono** (< 4 MB para `ndsp`), compila los sprites a **`.t3x`** con `tex3ds`, genera `packs/retro_8bit/pack.json` y crea **`packs/retro_8bit/qr_pack_retro_8bit.png`** (`CH3D:PACK|...`, correccion de errores **M**) listo para escanear desde **Personalizar -> Escanear QR**.

---

## Desarrollo y solución de problemas para desarrolladores

Si desarrollas homebrew en Nintendo 3DS y tu `.3dsx` funciona pero tu `.cia` muestra `ErrDisp: The SD card was removed` en consola real, consulta la guía técnica completa con el diagnóstico A/B y la solución de 2 pasos (`.cxi` → `.cia`):

- **Guía de inicio y post-mortem técnico completo v1.0:** [docs/POSTMORTEM_V1.md](docs/POSTMORTEM_V1.md)
- **Postmortem técnico `.cia` / `ErrDisp`:** [docs/CIA_ERRDISP_POSTMORTEM.md](docs/CIA_ERRDISP_POSTMORTEM.md)
- Arquitectura completa: [docs/COMO_FUNCIONA.md](docs/COMO_FUNCIONA.md)
- Primera auditoría de bugs y rendimiento: [docs/AUDITORIA_RENDIMIENTO_Y_BUGS.md](docs/AUDITORIA_RENDIMIENTO_Y_BUGS.md)
- Segunda auditoría integral (estética, rendimiento y bugs): [docs/SEGUNDA_AUDITORIA_FINAL.md](docs/SEGUNDA_AUDITORIA_FINAL.md)

---

## Roadmap v1.1

- **Nuevos modos Arcade:** *Rey Armado* y *Niebla de Guerra*.
- **Mas integracion con Lichess:** Puzzle diario de Lichess, descargador de historial de PGNs de tu cuenta y espectador de **Lichess TV**.

---

## Licencia

**Ajedrez 3DS** se distribuye bajo la licencia **GNU General Public License v3.0 (GPLv3)**, en total compatibilidad con **Stockfish 11** ([third_party/stockfish11/COPYING](third_party/stockfish11/COPYING)).

Este software es de **libre uso, estudio, modificación y distribución**, siempre y cuando cualquier versión modificada o derivada que se distribuya se publique igualmente de manera libre y de código abierto bajo la misma licencia **GPLv3**. Consulta el texto íntegro y literal de la licencia en [LICENSE](LICENSE).
