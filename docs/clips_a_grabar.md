# Checklist de Clips a Grabar en Azahar (`tools/trailer/clips/`)

Guarda cada grabación en la carpeta **`tools/trailer/clips/`** con el **nombre exacto** indicado abajo. Luego ejecuta `python tools/generar_trailer.py` para montar automáticamente el tráiler final en **1080p a 60 FPS**.

---

## Configuración recomendada en Azahar y OBS Studio
- **Azahar:**
  - *Emulación → Configurar → Gráficos:* Factor de resolución interna **3× o 4×** (se verá súper nítido al escalar a 1080p).
  - *Disposición de pantallas:* **Default (Vertical — Superior arriba, Inferior abajo)** o **Side-by-Side (Lado a lado)**. El script `generar_trailer.py` encuadra automáticamente cualquier relación de aspecto dentro del marco central 16:9 sin deformar la imagen.
  - Desactiva el micro-perfilador (`SELECT + L + R`) salvo que quieras mostrar los 60 FPS en una toma puntual.
- **OBS Studio:**
  - *Resolución base y salida:* `1920×1080` a **60 FPS**.
  - *Captura de ventana:* Selecciona la ventana de Azahar (recorta la barra de título de Windows con `Alt + arrastrar` en OBS para que solo salgan las dos pantallas del juego).
  - *Formato:* `.mp4` (H.264, `CRF 18` o `10000 kbps`, audio AAC 48 kHz).

---

## Lista Exacta de los 12 Clips (4 a 8 segundos cada uno)

| # | Archivo en `tools/trailer/clips/` | Duración ideal | Bloque del tráiler | Acción exacta a realizar en Azahar |
|---|---|---|---|---|
| **1** | `01_menu.mp4` | 6 s | Gancho (`0:00–0:08`) | Abre el juego en el **Menú Principal**. Deja 1.5 s el logo *Ajedrez for 3DS* quieto y luego mueve el cursor tocando 3–4 iconos (*Pass & Play*, *Vs. Bot*, *Entrenador*, *Arcade*) para que se vea el brillo dorado y la tarjeta de descripción. |
| **2** | `02_stockfish.mp4` | 7 s | Motor e IA (`0:10–0:15`) | En una partida **Vs. Bot** contra un rival avanzado (ej. Estratega o Rey Veterano), haz 2 jugadas rápidas (`e4`, `Nf3` o una captura) y deja grabar la respuesta fluida y animada de **Stockfish 11**. |
| **3** | `03_escalera_elo.mp4` | 5 s | Motor e IA (`0:15–0:18`) | En la pantalla de **Vs. Bot (Escalera ELO)**, selecciona 3–4 rivales distintos en la cuadrícula 3×3 (incluyendo *Tu Fantasma* o *Búho Nocturno*) para lucir los retratos 16-bit y sus diálogos en la pantalla superior. |
| **4** | `04_mis_bots.mp4` | 6 s | Motor e IA (`0:18–0:22`) | Entra a **Personalizar → Bots** (o **Vs. Bot → Mis Bots**), selecciona un bot propio y pulsa **`Ver QR`** para mostrar el código `CH3D:BOT|` en grande en la pantalla superior. |
| **5** | `05_academia_bloques.mp4` | 6 s | Academia (`0:24–0:28`) | Entra a **Entrenador → Academia**, recorre la cuadrícula de los **8 Bloques** (con las barras doradas de progreso) y abre una tanda de lecciones. |
| **6** | `06_academia_jaque_3d.mp4` | 7 s | Academia (`0:28–0:33`) | Dentro de una lección con jaque (Bloque 1, Tanda 1), intenta mover primero una pieza ilegal para que salga el **aviso rojo de jaque**, y luego realiza la jugada correcta celebrando con el Maestro y el **Espejo Táctico 3D** arriba. |
| **7** | `07_puzzles_racha.mp4` | 7 s | Puzzles (`0:33–0:38`) | Abre **Puzzles (Racha Táctica)** y resuelve 1 o 2 mates en 1 seguidos rápidamente para mostrar el contador de racha, vidas y celebración. |
| **8** | `08_arcade_colina_horda.mp4` | 7 s | Arcade (`0:40–0:45.5`) | **Toma combinada o 2 acciones:** Primero 3.5 s en **Rey de la Colina** (llevando el Rey hacia el centro) y luego 3.5 s en **Horda** (moviendo un peón de la muralla de 36 peones blancos). *(Si prefieres, graba el selector de Arcade + Horda).* |
| **9** | `09_arcade_niebla_atomico.mp4` | 7 s | Arcade (`0:45.5–0:51`) | **Toma combinada:** Primero 3.5 s en **Niebla de Guerra** (moviendo una pieza que despeja niebla) y luego 3.5 s en **Ajedrez Atómico** (haciendo una captura que detone la explosión 3×3). |
| **10** | `10_arcade_rey_armado.mp4` | 5 s | Arcade (`0:51–0:54`) | Entra a **Arcade** con **Rey Armado** (y/o activa los botones verdes de *Cab. Tele: SI* y *Escudo: SI*) y haz un disparo o movimiento especial en el tablero. |
| **11** | `11_lichess_y_tinta.mp4` | 8 s | Conectividad (`0:56–1:05`) | Primero 4 s en **Online → Lichess Board API** (mostrando el candado de Fair Play y los ritmos) y luego 4 s en **Pass & Play** activando **Modo Tinta** y dibujando una flecha táctica con el ratón/stylus sobre el tablero. |
| **12** | `12_personalizar.mp4` | 7 s | Personalizar (`1:05–1:10`) | En **Personalizar**, cambia un accesorio sobre el Rey (pestaña `Acc.`), mueve un slider **RGB** viendo cambiar el tablero 2×2 en vivo arriba, y pasa por `Audio` o `Sprites` mostrando el botón **Escanear QR**. |

---

## Paso siguiente
1. Coloca tus grabaciones en `tools/trailer/clips/` (y opcionalmente una canción libre de copyright en `tools/trailer/musica.mp3` o `.wav`).
2. Ejecuta:
   - **Previsualización rápida (incluso sin haber grabado los clips aún):**
     ```powershell
     python tools/generar_trailer.py --preview
     ```
   - **Montaje final en 1080p a 60 FPS:**
     ```powershell
     python tools/generar_trailer.py
     ```
3. El video final se guardará en **`tools/trailer/ajedrez_3ds_trailer.mp4`**, listo para subir a YouTube.
