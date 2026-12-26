#!/usr/bin/env python3
"""
Recorta los 48 cuadros (24 Niebla Normal + 24 Niebla Roja, 48x48 px)
desde la hoja de ciclo continuo sin costuras, eliminando bordes de guia
y convirtiendo el fondo negro puro en transparencia suave.
Genera tambien gfx/niebla.t3s (atlas dedicado para citro2d/tex3ds).
"""

from collections import deque
from pathlib import Path
from PIL import Image

ORIGEN = Path(
    r"C:/Users/jsama/.gemini/antigravity/brain/fe6b4ec0-f8e5-40e9-a215-0afce858362b/.user_uploaded/media_1798272125108_193bcf52.jpg"
)
DIR_SALIDA = Path("gfx/niebla")
T3S_SALIDA = Path("gfx/niebla.t3s")


def detectar_cajas_fila(im_rgb: Image.Image, y0: int, y1: int, umbral: int = 20) -> list[tuple[int, int, int, int]]:
    """Detecta las 12 celdas cuadradas de una fila (ignorando etiquetas y bordes finos)."""
    w, _ = im_rgb.size
    sub = im_rgb.crop((0, y0, w, y1))
    sw, sh = w // 2, (y1 - y0) // 2
    sub_s = sub.resize((sw, sh), Image.Resampling.NEAREST)
    px = sub_s.load()
    vis = [[False] * sw for _ in range(sh)]
    cajas = []

    for y in range(sh):
        for x in range(sw):
            if vis[y][x]:
                continue
            r, g, b = px[x, y]
            if max(r, g, b) <= umbral:
                continue
            q = deque([(x, y)])
            vis[y][x] = True
            minx = maxx = x
            miny = maxy = y
            while q:
                cx, cy = q.popleft()
                if cx < minx: minx = cx
                if cx > maxx: maxx = cx
                if cy < miny: miny = cy
                if cy > maxy: maxy = cy
                for nx, ny in ((cx - 1, cy), (cx + 1, cy), (cx, cy - 1), (cx, cy + 1)):
                    if 0 <= nx < sw and 0 <= ny < sh and not vis[ny][nx]:
                        rr, gg, bb = px[nx, ny]
                        if max(rr, gg, bb) > umbral:
                            vis[ny][nx] = True
                            q.append((nx, ny))
            bx0 = minx * 2
            by0 = y0 + miny * 2
            bx1 = (maxx + 1) * 2
            by1 = y0 + (maxy + 1) * 2
            if (bx1 - bx0) >= 90 and (by1 - by0) >= 90:
                cajas.append((bx0, by0, bx1, by1))

    cajas.sort(key=lambda c: c[0])
    return cajas


def convertir_nube_suave(crop_rgb: Image.Image) -> Image.Image:
    """Recorta 4 px internos para quitar el marco gris fino y aplica alfa suave sobre negro."""
    w, h = crop_rgb.size
    margen = 4
    interior = crop_rgb.crop((margen, margen, w - margen, h - margen)).convert("RGBA")
    px = interior.load()
    iw, ih = interior.size
    for y in range(ih):
        for x in range(iw):
            r, g, b, _ = px[x, y]
            brillo = max(r, g, b)
            if brillo <= 14:
                px[x, y] = (0, 0, 0, 0)
            else:
                # Alfa suave para que la nube se funda limpiamente sobre el tablero
                a = min(238, int(((brillo - 14) / 60.0) * 238))
                px[x, y] = (r, g, b, max(40, a))
    return interior.resize((48, 48), Image.Resampling.BOX)


def main() -> None:
    DIR_SALIDA.mkdir(parents=True, exist_ok=True)
    hoja = Image.open(ORIGEN).convert("RGB")
    w, h = hoja.size
    print(f"Hoja 24-frames cargada: {w}x{h}")

    # 4 filas de 12 cuadros (ignorando titulos, F1..F24 y mosaico inferior)
    # Coordenadas Y proporcionales a 2000x1125:
    # Normal fila 1: y ~ 170..308 | Normal fila 2: y ~ 332..472
    # Roja   fila 1: y ~ 550..688 | Roja   fila 2: y ~ 712..852
    filas_info = [
        ("niebla_normal", 0,  int(h * 0.148), int(h * 0.278)),
        ("niebla_normal", 12, int(h * 0.292), int(h * 0.422)),
        ("niebla_roja",   0,  int(h * 0.486), int(h * 0.616)),
        ("niebla_roja",   12, int(h * 0.630), int(h * 0.760)),
    ]

    for prefijo, offset, y0, y1 in filas_info:
        cajas = detectar_cajas_fila(hoja, y0, y1, umbral=18)
        print(f"Fila {prefijo} [{offset:02d}..{offset+11:02d}] detectadas={len(cajas)}")
        if len(cajas) != 12:
            raise RuntimeError(f"Se esperaban 12 cajas en {prefijo} ({y0}..{y1}), se hallaron {len(cajas)}")
        for i, caja in enumerate(cajas):
            idx = offset + i
            spr = convertir_nube_suave(hoja.crop(caja))
            spr.save(DIR_SALIDA / f"{prefijo}_{idx:02d}.png")

    # Generar atlas dedicado gfx/niebla.t3s (rgba4444 = 50% menos VRAM, 48 sprites de 48x48)
    lineas_t3s = ["--atlas -f rgba4444 -z auto"]
    for i in range(24):
        lineas_t3s.append(f"niebla/niebla_normal_{i:02d}.png")
    for i in range(24):
        lineas_t3s.append(f"niebla/niebla_roja_{i:02d}.png")
    T3S_SALIDA.write_text("\n".join(lineas_t3s) + "\n", encoding="utf-8")
    print(f"Generado {T3S_SALIDA} con 48 cuadros (24 normal + 24 roja).")


if __name__ == "__main__":
    main()
