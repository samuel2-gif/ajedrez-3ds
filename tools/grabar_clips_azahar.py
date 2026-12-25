#!/usr/bin/env python3
"""
Grabador automatico de clips reales de Ajedrez 3DS (v1.0) desde Azahar (60 FPS).

Localiza C:\\Emulators\\3DS\\azahar.exe, lanza chess_3ds.3dsx, detecta la region
exacta de las dos pantallas de la 3DS (recortando barra de titulo, menu y barra de
estado), graba los 12 clips en tools/trailer/clips/ con ffmpeg gdigrab y envia
entradas reales de teclado y pantalla tactil.
"""

from __future__ import annotations

import ctypes
from ctypes import wintypes
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time
from typing import Optional, Tuple

from PIL import Image, ImageStat
import pyautogui

pyautogui.FAILSAFE = False
pyautogui.PAUSE = 0.02

# Conciencia DPI fisica para que Win32, pyautogui y ffmpeg gdigrab coincidan al pixel
try:
    ctypes.windll.shcore.SetProcessDpiAwareness(2)
except Exception:
    try:
        ctypes.windll.user32.SetProcessDPIAware()
    except Exception:
        pass

RAIZ = Path(__file__).resolve().parent.parent
RUTA_3DSX = RAIZ / "chess_3ds.3dsx"
DIR_CLIPS = RAIZ / "tools" / "trailer" / "clips"
DIR_VERIF = RAIZ / "tools" / "trailer" / "verif_frames"

# Mapeo real leido de C:\Emulators\3DS\user\config\qt-config.ini
TECLAS_AZAHAR = {
    "A": "l",
    "B": "k",
    "X": "i",
    "Y": "j",
    "UP": "up",
    "DOWN": "down",
    "LEFT": "left",
    "RIGHT": "right",
    "L": "q",
    "R": "e",
    "START": "enter",
    "SELECT": "backspace",
}


class RECT(ctypes.Structure):
    _fields_ = [("left", ctypes.c_long), ("top", ctypes.c_long),
                ("right", ctypes.c_long), ("bottom", ctypes.c_long)]


class POINT(ctypes.Structure):
    _fields_ = [("x", ctypes.c_long), ("y", ctypes.c_long)]


def buscar_azahar() -> Path:
    candidatos = [
        Path(r"C:\Emulators\3DS\azahar.exe"),
        Path(r"C:\Program Files\Azahar\azahar.exe"),
    ]
    for c in candidatos:
        if c.is_file():
            return c
    raise FileNotFoundError("No se encontro azahar.exe")


def buscar_ffmpeg() -> Tuple[str, str]:
    local_app = os.environ.get("LOCALAPPDATA", "")
    links = Path(local_app) / "Microsoft" / "WinGet" / "Links" if local_app else Path()
    ff = shutil.which("ffmpeg") or str(links / "ffmpeg.exe")
    fp = shutil.which("ffprobe") or str(links / "ffprobe.exe")
    if not Path(ff).is_file():
        raise FileNotFoundError(f"No se encontro ffmpeg.exe en {ff}")
    return ff, fp


def encontrar_ventana_azahar(timeout_s: float = 20.0) -> int:
    user32 = ctypes.windll.user32
    WNDENUMPROC = ctypes.WINFUNCTYPE(ctypes.c_bool, wintypes.HWND, wintypes.LPARAM)
    t0 = time.time()

    while time.time() - t0 < timeout_s:
        encontrado = [0]

        def cb(hwnd, _lparam):
            if not user32.IsWindowVisible(hwnd):
                return True
            n = user32.GetWindowTextLengthW(hwnd)
            if n <= 0:
                return True
            buf = ctypes.create_unicode_buffer(n + 1)
            user32.GetWindowTextW(hwnd, buf, n + 1)
            titulo = buf.value.lower()
            if "azahar" in titulo:
                encontrado[0] = hwnd
                return False
            return True

        user32.EnumWindows(WNDENUMPROC(cb), 0)
        if encontrado[0]:
            return encontrado[0]
        time.sleep(0.3)

    raise RuntimeError("Tiempo agotado esperando la ventana de Azahar.")


def traer_al_frente(hwnd: int) -> None:
    user32 = ctypes.windll.user32
    SW_RESTORE = 9
    if user32.IsIconic(hwnd):
        user32.ShowWindow(hwnd, SW_RESTORE)
    user32.SetForegroundWindow(hwnd)
    time.sleep(0.35)


def obtener_area_cliente(hwnd: int) -> Tuple[int, int, int, int]:
    user32 = ctypes.windll.user32
    rc = RECT()
    user32.GetClientRect(hwnd, ctypes.byref(rc))
    pt = POINT(0, 0)
    user32.ClientToScreen(hwnd, ctypes.byref(pt))
    return pt.x, pt.y, rc.right - rc.left, rc.bottom - rc.top


def detectar_rect_pantallas_3ds(hwnd: int, ffmpeg: str) -> Tuple[int, int, int, int]:
    """
    Captura el area cliente de Azahar y recorta la barra de menu superior (~26px)
    y la barra de estado inferior (~24px) detectando donde empieza/termina la zona
    oscura/renderizada de las pantallas 3DS.
    """
    cx, cy, cw, ch = obtener_area_cliente(hwnd)
    # Quitar barras de Qt (menu arriba ~28px, statusbar abajo ~24px)
    margen_sup = 28
    margen_inf = 26
    rx = cx
    ry = cy + margen_sup
    rw = cw
    rh = max(240, ch - margen_sup - margen_inf)

    # Capturar 1 frame para ajustar exactamente los bordes de las pantallas 3DS
    DIR_VERIF.mkdir(parents=True, exist_ok=True)
    probe_png = DIR_VERIF / "calibracion.png"
    subprocess.run(
        [
            ffmpeg, "-y", "-f", "gdigrab", "-framerate", "30",
            "-offset_x", str(rx), "-offset_y", str(ry),
            "-video_size", f"{rw}x{rh}", "-i", "desktop",
            "-frames:v", "1", str(probe_png),
        ],
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
    )

    if probe_png.exists():
        im = Image.open(probe_png).convert("RGB")
        px = im.load()
        w, h = im.size
        # En layout vertical (layout_option=0), la pantalla superior es 400x240 y la inferior 320x240,
        # asi que la relacion total de las 2 pantallas apiladas es 400:480 = 5:6.
        # Buscamos bounding box de contenido no negro puro (#000000) para eliminar letterbox lateral.
        x_min, x_max, y_min, y_max = w, 0, h, 0
        for y in range(0, h, 2):
            for x in range(0, w, 2):
                r, g, b = px[x, y]
                if r > 6 or g > 6 or b > 6:
                    if x < x_min: x_min = x
                    if x > x_max: x_max = x
                    if y < y_min: y_min = y
                    if y > y_max: y_max = y
        if x_max > x_min + 200 and y_max > y_min + 200:
            rx += x_min
            ry += y_min
            rw = x_max - x_min + 1
            rh = y_max - y_min + 1

    # Redondear ancho y alto a numeros pares (requisito de libx264 yuv420p)
    rw = rw - (rw % 2)
    rh = rh - (rh % 2)
    return rx, ry, rw, rh


class ControladorAzahar:
    def __init__(self, hwnd: int, rect_pantallas: Tuple[int, int, int, int], ffmpeg: str, ffprobe: str):
        self.hwnd = hwnd
        self.rx, self.ry, self.rw, self.rh = rect_pantallas
        self.ffmpeg = ffmpeg
        self.ffprobe = ffprobe

    def pulsar(self, boton: str, espera: float = 0.25) -> None:
        tecla = TECLAS_AZAHAR[boton]
        pyautogui.keyDown(tecla)
        time.sleep(0.09)
        pyautogui.keyUp(tecla)
        time.sleep(espera)

    def coords_pantalla_inferior(self, tx: float, ty: float) -> Tuple[int, int]:
        """Convierte coordenadas tactiles 3DS (0..320, 0..240) a pixeles fisicos en pantalla."""
        alto_inf = self.rh / 2.0
        ancho_inf = alto_inf * (320.0 / 240.0)
        x0 = self.rx + (self.rw - ancho_inf) / 2.0
        y0 = self.ry + alto_inf
        px = int(x0 + (tx / 320.0) * ancho_inf)
        py = int(y0 + (ty / 240.0) * alto_inf)
        return px, py

    def tocar(self, tx: float, ty: float, espera: float = 0.30) -> None:
        px, py = self.coords_pantalla_inferior(tx, ty)
        pyautogui.moveTo(px, py)
        pyautogui.mouseDown(button="left")
        time.sleep(0.08)
        pyautogui.mouseUp(button="left")
        time.sleep(espera)

    def arrastrar(self, x1: float, y1: float, x2: float, y2: float, duracion: float = 0.45, espera: float = 0.25) -> None:
        p1 = self.coords_pantalla_inferior(x1, y1)
        p2 = self.coords_pantalla_inferior(x2, y2)
        pyautogui.moveTo(*p1)
        pyautogui.mouseDown(button="left")
        pyautogui.moveTo(*p2, duration=duracion)
        pyautogui.mouseUp(button="left")
        time.sleep(espera)

    def tocar_casilla(self, col: int, fila: int, espera: float = 0.28) -> None:
        # col: 0..7 (a..h), fila: 0..7 (8..1)
        tx = 48.0 + col * 28.0 + 14.0
        ty = 8.0 + fila * 28.0 + 14.0
        self.tocar(tx, ty, espera=espera)

    def iniciar_grabacion(self, nombre_archivo: str, duracion_s: float) -> subprocess.Popen:
        destino = DIR_CLIPS / nombre_archivo
        cmd = [
            self.ffmpeg, "-y",
            "-f", "gdigrab",
            "-framerate", "60",
            "-offset_x", str(self.rx),
            "-offset_y", str(self.ry),
            "-video_size", f"{self.rw}x{self.rh}",
            "-t", f"{duracion_s:.2f}",
            "-i", "desktop",
            "-c:v", "libx264", "-preset", "veryfast", "-crf", "17",
            "-pix_fmt", "yuv420p",
            str(destino),
        ]
        return subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    def verificar_clip(self, nombre_archivo: str) -> Tuple[bool, str]:
        ruta = DIR_CLIPS / nombre_archivo
        if not ruta.exists() or ruta.stat().st_size < 15000:
            return False, "Archivo faltante o demasiado pequeno"

        # Extraer fotograma intermedio para verificar que no este negro
        frame = DIR_VERIF / f"check_{Path(nombre_archivo).stem}.png"
        subprocess.run(
            [self.ffmpeg, "-y", "-ss", "1.5", "-i", str(ruta), "-frames:v", "1", str(frame)],
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
        )
        if not frame.exists():
            return False, "No se pudo decodificar fotograma"

        stat = ImageStat.Stat(Image.open(frame).convert("RGB"))
        brillo = sum(stat.mean) / 3.0
        if brillo < 5.0:
            return False, f"Pantalla negra detectada (brillo={brillo:.1f})"
        return True, f"OK ({ruta.stat().st_size // 1024} KB, brillo={brillo:.1f})"


def volver_al_menu_principal(ctrl: ControladorAzahar) -> None:
    """Pulsa B varias veces con seguridad para regresar siempre al Menu Principal."""
    for _ in range(4):
        ctrl.pulsar("B", espera=0.25)
    time.sleep(0.3)


def grabar_todos_los_clips(ctrl: ControladorAzahar, desde_clip: int = 1) -> None:
    resultados = []

    def grabar(nombre: str, duracion: float, acciones) -> None:
        print(f"\n>>> Grabando {nombre} ({duracion:.1f}s)...")
        proc = ctrl.iniciar_grabacion(nombre, duracion)
        time.sleep(0.25)
        t_ini = time.time()
        acciones()
        restante = duracion - (time.time() - t_ini) + 0.4
        if restante > 0:
            time.sleep(restante)
        proc.wait(timeout=15)
        ok, detalle = ctrl.verificar_clip(nombre)
        print(f"    Resultado {nombre}: {detalle}")
        resultados.append((nombre, ok, detalle))

    if desde_clip <= 6:
        # 1. 01_menu.mp4 — Menu Principal navegando tarjetas 16-bit
        def act_01():
            time.sleep(1.2)
            ctrl.pulsar("RIGHT", 0.7)
            ctrl.pulsar("RIGHT", 0.7)
            ctrl.pulsar("DOWN", 0.7)
            ctrl.pulsar("LEFT", 0.7)
            ctrl.pulsar("UP", 0.7)
            ctrl.pulsar("LEFT", 0.5)
        grabar("01_menu.mp4", 6.0, act_01)

        # 2. 03_escalera_elo.mp4 — Vs. Bot Escalera ELO (retratos 16-bit)
        ctrl.tocar(121, 80, espera=0.7)
        def act_03():
            time.sleep(0.6)
            ctrl.tocar(160, 52, 0.9)
            ctrl.tocar(260, 52, 0.9)
            ctrl.tocar(60, 107, 0.9)
            ctrl.tocar(160, 107, 0.9)
            ctrl.tocar(260, 107, 0.9)
        grabar("03_escalera_elo.mp4", 5.5, act_03)

        # 3. 02_stockfish.mp4 — Partida real contra Stockfish 11
        ctrl.tocar(160, 52, 0.3)
        ctrl.tocar(228, 214, 1.0)
        def act_02():
            time.sleep(0.5)
            ctrl.tocar_casilla(4, 6, 0.35)
            ctrl.tocar_casilla(4, 4, 1.60)
            ctrl.tocar_casilla(6, 7, 0.35)
            ctrl.tocar_casilla(5, 5, 1.80)
            ctrl.tocar_casilla(3, 6, 0.35)
            ctrl.tocar_casilla(3, 4, 1.50)
        grabar("02_stockfish.mp4", 7.0, act_02)
        ctrl.pulsar("START", 0.5)
        ctrl.tocar(160, 188, 0.8)

        # 4. 04_mis_bots.mp4 — Personalizar -> Bots
        ctrl.tocar(199, 178, 0.7)
        ctrl.tocar(281, 18, 0.5)
        def act_04():
            time.sleep(0.8)
            ctrl.tocar(44, 47, 1.2)
            ctrl.tocar(284, 132, 0.5)
            ctrl.tocar(284, 132, 0.5)
            ctrl.tocar(284, 104, 0.6)
            ctrl.tocar(80, 200, 0.7)
            time.sleep(0.5)
        grabar("04_mis_bots.mp4", 6.0, act_04)
        ctrl.tocar(267, 219, 0.7)

        # 5. 05_academia_bloques.mp4 — Entrenador -> Academia 8 Bloques
        ctrl.tocar(199, 80, 0.7)
        ctrl.tocar(160, 52, 0.6)
        def act_05():
            time.sleep(0.6)
            ctrl.pulsar("RIGHT", 0.7)
            ctrl.pulsar("DOWN", 0.7)
            ctrl.pulsar("LEFT", 0.7)
            ctrl.pulsar("DOWN", 0.7)
            ctrl.pulsar("RIGHT", 0.7)
            ctrl.pulsar("UP", 0.6)
            ctrl.pulsar("UP", 0.6)
        grabar("05_academia_bloques.mp4", 6.0, act_05)

        # 6. 06_academia_jaque_3d.mp4 — Bloque 1 (Jaque) + Espejo 3D + Ver Solucion (Y)
        ctrl.tocar(234, 48, 0.6)
        ctrl.tocar(160, 55, 0.8)
        def act_06():
            time.sleep(0.8)
            ctrl.tocar_casilla(0, 6, 0.4)
            ctrl.tocar_casilla(0, 5, 1.2)
            ctrl.pulsar("Y", 2.2)
            ctrl.pulsar("A", 1.2)
        grabar("06_academia_jaque_3d.mp4", 7.0, act_06)
        # Salir correctamente del tablero de Academia tocando el boton 'Menu' (297, 212) + B
        ctrl.tocar(297, 212, 0.5)
        volver_al_menu_principal(ctrl)

    # 7. 07_puzzles_racha.mp4 — Racha Tactica (Puzzles validados)
    traer_al_frente(ctrl.hwnd)
    time.sleep(0.8)
    ctrl.tocar(277, 80, 0.9)   # Abrir Puzzles desde Menu Principal
    def act_07():
        time.sleep(0.8)
        ctrl.pulsar("Y", 2.4)      # Animar solucion del puzzle #1
        ctrl.tocar(297, 178, 1.0)  # Boton Sig.
        ctrl.pulsar("Y", 2.4)      # Animar solucion del puzzle #2
    grabar("07_puzzles_racha.mp4", 7.0, act_07)
    if desde_clip == 707:
        print("\n=== RESUMEN DE GRABACION (SOLO CLIP 07) ===")
        for nom, ok, det in resultados:
            print(f"  [{'OK' if ok else 'ERROR'}] {nom}: {det}")
        return
    ctrl.tocar(297, 212, 0.6)  # Boton Menu en sidebar -> regresa al Menu Principal
    volver_al_menu_principal(ctrl)

    # 8. 08_arcade_colina_horda.mp4 — Selector Arcade + Rey de la Colina / Horda
    ctrl.tocar(43, 178, 0.8)   # Abrir Arcade
    def act_08():
        time.sleep(0.7)
        ctrl.tocar(160, 34, 1.0)   # Rey de la Colina
        ctrl.tocar(160, 58, 1.0)   # Horda
        ctrl.tocar(227, 210, 1.0)  # Jugar Horda!
        ctrl.tocar_casilla(4, 4, 0.4)
        ctrl.tocar_casilla(4, 3, 1.2)
        ctrl.tocar_casilla(3, 4, 0.4)
        ctrl.tocar_casilla(3, 3, 1.0)
    grabar("08_arcade_colina_horda.mp4", 7.0, act_08)
    ctrl.pulsar("START", 0.5)
    ctrl.tocar(160, 188, 0.9)  # Salir al Menu

    # 9. 09_arcade_niebla_atomico.mp4 — Niebla de Guerra + Ajedrez Atomico
    ctrl.tocar(43, 178, 0.8)   # Abrir Arcade
    def act_09():
        ctrl.tocar(160, 82, 1.0)   # Niebla de Guerra
        ctrl.tocar(160, 106, 1.0)  # Ajedrez Atomico
        ctrl.tocar(227, 210, 1.0)  # Jugar Ajedrez Atomico!
        ctrl.tocar_casilla(4, 6, 0.4)  # e2
        ctrl.tocar_casilla(4, 4, 0.8)  # e4
        ctrl.tocar_casilla(3, 1, 0.4)  # d7
        ctrl.tocar_casilla(3, 3, 0.8)  # d5
        ctrl.tocar_casilla(4, 4, 0.4)  # e4xd5 -> EXPLOSION ATOMICA 3x3!
        ctrl.tocar_casilla(3, 3, 1.2)
    grabar("09_arcade_niebla_atomico.mp4", 7.0, act_09)
    ctrl.pulsar("START", 0.5)
    ctrl.tocar(160, 188, 0.9)  # Salir al Menu

    # 10. 10_arcade_rey_armado.mp4 — Rey Armado + Mutadores
    ctrl.tocar(43, 178, 0.8)   # Abrir Arcade
    def act_10():
        ctrl.tocar(160, 130, 0.9)  # Rey Armado
        ctrl.tocar(85, 168, 0.7)   # Cab. Tele: SI
        ctrl.tocar(235, 168, 0.7)  # Escudo: SI
        ctrl.tocar(227, 210, 1.0)  # Jugar Rey Armado
        ctrl.tocar_casilla(4, 6, 0.4)
        ctrl.tocar_casilla(4, 4, 0.8)
    grabar("10_arcade_rey_armado.mp4", 5.0, act_10)
    ctrl.pulsar("START", 0.5)
    ctrl.tocar(160, 188, 0.9)  # Salir al Menu

    # 11. 11_lichess_y_tinta.mp4 — Online Lichess + Pass & Play Modo Tinta
    ctrl.tocar(121, 178, 0.8)  # Abrir Online
    def act_11():
        time.sleep(0.8)
        ctrl.tocar(160, 48, 1.5)   # Lichess Board API
        ctrl.pulsar("B", 0.4)
        ctrl.pulsar("B", 0.6)      # Volver al Menu Principal
        ctrl.tocar(43, 80, 0.7)    # Pass & Play
        ctrl.tocar(228, 191, 0.8)  # Jugar Pass & Play
        ctrl.pulsar("L", 0.4)      # Activar Modo Tinta
        ctrl.arrastrar(110, 190, 200, 100, duracion=0.6, espera=0.4)
        ctrl.arrastrar(174, 190, 174, 134, duracion=0.5, espera=0.6)
    grabar("11_lichess_y_tinta.mp4", 9.0, act_11)
    ctrl.pulsar("START", 0.5)
    ctrl.tocar(160, 188, 0.9)  # Salir al Menu

    # 12. 12_personalizar.mp4 — Personalizar (Accesorios + RGB + Audio/Sprites)
    ctrl.tocar(199, 178, 0.8)  # Abrir Personalizar
    def act_12():
        time.sleep(0.6)
        ctrl.tocar(160, 62, 0.8)   # Equipar accesorio 1
        ctrl.tocar(98, 18, 0.7)    # Pestana RGB
        ctrl.tocar(284, 93, 0.5)   # Subir R
        ctrl.tocar(284, 93, 0.5)   # Subir R
        ctrl.tocar(284, 131, 0.5)  # Subir G
        ctrl.tocar(159, 18, 0.7)   # Pestana Audio
        ctrl.tocar(220, 18, 0.7)   # Pestana Sprites
    grabar("12_personalizar.mp4", 6.5, act_12)

    print("\n=== RESUMEN DE GRABACION ===")
    for nom, ok, det in resultados:
        print(f"  [{'OK' if ok else 'ERROR'}] {nom}: {det}")


def main() -> None:
    desde = 1
    if len(sys.argv) >= 3 and sys.argv[1] == "--desde":
        desde = int(sys.argv[2])

    DIR_CLIPS.mkdir(parents=True, exist_ok=True)
    DIR_VERIF.mkdir(parents=True, exist_ok=True)

    azahar = buscar_azahar()
    ffmpeg, ffprobe = buscar_ffmpeg()
    print(f"Azahar: {azahar}")
    print(f"FFmpeg: {ffmpeg}")
    print(f"ROM:    {RUTA_3DSX}")

    proc_azahar = subprocess.Popen([str(azahar), str(RUTA_3DSX)], cwd=str(azahar.parent))
    try:
        hwnd = encontrar_ventana_azahar(timeout_s=20.0)
        print(f"Ventana Azahar detectada (HWND={hwnd}). Esperando carga del juego...")
        time.sleep(4.5)
        traer_al_frente(hwnd)
        time.sleep(0.5)

        rect = detectar_rect_pantallas_3ds(hwnd, ffmpeg)
        print(f"Area de captura limpia de pantallas 3DS: x={rect[0]}, y={rect[1]}, w={rect[2]}, h={rect[3]}")

        ctrl = ControladorAzahar(hwnd, rect, ffmpeg, ffprobe)
        grabar_todos_los_clips(ctrl, desde_clip=desde)
    finally:
        proc_azahar.terminate()
        try:
            proc_azahar.wait(timeout=5)
        except Exception:
            proc_azahar.kill()


if __name__ == "__main__":
    main()
