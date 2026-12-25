#!/usr/bin/env python3
"""
Recorta los 4 elementos 16-bit de pantalla superior (panel de fondo, cabecera de titulo,
sub-tarjeta biselada y divisor dorado) desde la hoja generada, eliminando unicamente el
fondo negro exterior mediante flood-fill para preservar los tonos oscuros interiores.
"""

from collections import deque
from pathlib import Path
import shutil
from PIL import Image

ORIGEN = Path(r"C:\Users\jsama\.gemini\antigravity\brain\fe6b4ec0-f8e5-40e9-a215-0afce858362b\ajedrez_3ds_ui_spritesheet_1798181717883.jpg")
BACKUP = Path("gfx/backup_hojas/finales/ui_paneles_superiores_16bit.jpg")
SALIDA = Path("gfx/ui_hud")


def quitar_fondo_negro_exterior(img: Image.Image, umbral: int = 16) -> Image.Image:
    rgba = img.convert("RGBA")
    px = rgba.load()
    w, h = rgba.size
    visitado = [[False] * w for _ in range(h)]
    cola = deque()

    def es_negro(x: int, y: int) -> bool:
        r, g, b, _ = px[x, y]
        return r <= umbral and g <= umbral and b <= umbral

    for x in range(w):
        for y in (0, h - 1):
            if es_negro(x, y) and not visitado[y][x]:
                visitado[y][x] = True
                cola.append((x, y))
    for y in range(h):
        for x in (0, w - 1):
            if es_negro(x, y) and not visitado[y][x]:
                visitado[y][x] = True
                cola.append((x, y))

    while cola:
        cx, cy = cola.popleft()
        px[cx, cy] = (0, 0, 0, 0)
        for nx, ny in ((cx - 1, cy), (cx + 1, cy), (cx, cy - 1), (cx, cy + 1)):
            if 0 <= nx < w and 0 <= ny < h and not visitado[ny][nx] and es_negro(nx, ny):
                visitado[ny][nx] = True
                cola.append((nx, ny))

    return rgba


def limpiar_alfa_binario(img: Image.Image) -> Image.Image:
    rgba = img.convert("RGBA")
    px = rgba.load()
    w, h = rgba.size
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            px[x, y] = (r, g, b, 255) if a >= 128 else (0, 0, 0, 0)
    return rgba


def main() -> None:
    BACKUP.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(ORIGEN, BACKUP)

    hoja = Image.open(ORIGEN).convert("RGB")
    w, h = hoja.size
    mx, my = w // 2, h // 2

    cuadrantes = [
        ("ui_panel_superior.png",  (0, 0, mx, my),      (200, 120)),
        ("ui_cabecera_titulo.png", (mx, 0, w, my),      (220, 38)),
        ("ui_tarjeta_info.png",    (0, my, mx, h),      (180, 68)),
        ("ui_divisor_dorado.png",  (mx, my, w, h),      (200, 14)),
    ]

    for nombre, caja, tamano in cuadrantes:
        recorte = hoja.crop(caja)
        limpio = quitar_fondo_negro_exterior(recorte, umbral=18)
        bbox = limpio.getbbox()
        if bbox is None:
            raise RuntimeError(f"Cuadrante vacio: {nombre}")
        ajustado = limpio.crop(bbox)
        final = ajustado.resize(tamano, Image.Resampling.LANCZOS)
        final = limpiar_alfa_binario(final)
        destino = SALIDA / nombre
        final.save(destino)
        print(f"OK {destino} -> {final.size} (bbox={bbox})")


if __name__ == "__main__":
    main()
