#!/usr/bin/env python3
"""
Recorta las particulas doradas (chispas, polvo flotante y anillo de impacto)
desde la hoja sobre fondo negro puro (#000000), convirtiendo el negro a alfa suave
y generando el atlas ligero dedicado gfx/particulas.t3s.
"""

from collections import deque
from pathlib import Path
from PIL import Image

ORIGEN = Path(
    r"C:/Users/jsama/.gemini/antigravity/brain/fe6b4ec0-f8e5-40e9-a215-0afce858362b/.user_uploaded/media_1798272885935_be4646a7.jpg"
)
DIR_SALIDA = Path("gfx/particulas")
T3S_SALIDA = Path("gfx/particulas.t3s")


def detectar_cajas_en_banda(
    im_rgb: Image.Image,
    y0: int,
    y1: int,
    umbral: int = 24,
    min_dim: int = 12,
    fusionar_dist: int = 22,
) -> list[tuple[int, int, int, int]]:
    """Detecta grupos de pixeles brillantes en una banda horizontal y fusiona chispas cercanas."""
    w, _ = im_rgb.size
    sub = im_rgb.crop((0, y0, w, y1))
    sw, sh = w // 2, (y1 - y0) // 2
    sub_s = sub.resize((sw, sh), Image.Resampling.NEAREST)
    px = sub_s.load()
    vis = [[False] * sw for _ in range(sh)]
    raw = []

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
            raw.append((minx * 2, y0 + miny * 2, (maxx + 1) * 2, y0 + (maxy + 1) * 2))

    raw.sort(key=lambda c: c[0])
    fusionadas: list[list[int]] = []
    for bx0, by0, bx1, by1 in raw:
        if fusionadas and bx0 <= fusionadas[-1][2] + fusionar_dist:
            fusionadas[-1][0] = min(fusionadas[-1][0], bx0)
            fusionadas[-1][1] = min(fusionadas[-1][1], by0)
            fusionadas[-1][2] = max(fusionadas[-1][2], bx1)
            fusionadas[-1][3] = max(fusionadas[-1][3], by1)
        else:
            fusionadas.append([bx0, by0, bx1, by1])

    return [
        (c[0], c[1], c[2], c[3])
        for c in fusionadas
        if (c[2] - c[0]) >= min_dim and (c[3] - c[1]) >= min_dim
    ]


def convertir_negro_a_alfa_suave(crop_rgb: Image.Image, tamano: int) -> Image.Image:
    """Convierte fondo negro puro a transparencia limpia con brillo aditivo suave y centra en cuadrado."""
    w, h = crop_rgb.size
    lado = max(w, h)
    cuadro = Image.new("RGB", (lado, lado), (0, 0, 0))
    cuadro.paste(crop_rgb, ((lado - w) // 2, (lado - h) // 2))
    im = cuadro.resize((tamano, tamano), Image.Resampling.BOX).convert("RGBA")
    px = im.load()
    for y in range(tamano):
        for x in range(tamano):
            r, g, b, _ = px[x, y]
            brillo = max(r, g, b)
            if brillo <= 12:
                px[x, y] = (0, 0, 0, 0)
            else:
                a = min(255, int(((brillo - 12) / 140.0) * 255))
                px[x, y] = (r, g, b, a)
    return im


def main() -> None:
    DIR_SALIDA.mkdir(parents=True, exist_ok=True)
    hoja = Image.open(ORIGEN).convert("RGB")
    w, h = hoja.size
    print(f"Hoja particulas cargada: {w}x{h}")

    # Fila 1: Chispas y destellos (Sparks & Flashes) -> y ~ 20%..33%
    cajas_chispas = detectar_cajas_en_banda(hoja, int(h * 0.205), int(h * 0.335), umbral=24, min_dim=14, fusionar_dist=18)
    print(f"Fila 1 (Chispas) detectadas={len(cajas_chispas)}")
    # Elegimos 6 cuadros progresivos (pequeno -> mediano -> grande -> destello)
    indices_ch = [2, 4, 5, 6, 7, 8] if len(cajas_chispas) >= 9 else list(range(min(6, len(cajas_chispas))))
    for out_i, src_i in enumerate(indices_ch):
        spr = convertir_negro_a_alfa_suave(hoja.crop(cajas_chispas[src_i]), 24)
        spr.save(DIR_SALIDA / f"chispa_{out_i}.png")

    # Fila 2: Anillo de impacto (Burst & Expansion) -> y ~ 39%..59%
    cajas_anillo = detectar_cajas_en_banda(hoja, int(h * 0.39), int(h * 0.59), umbral=22, min_dim=40, fusionar_dist=36)
    print(f"Fila 2 (Anillos) detectadas={len(cajas_anillo)}")
    for out_i in range(min(4, len(cajas_anillo))):
        spr = convertir_negro_a_alfa_suave(hoja.crop(cajas_anillo[out_i]), 32)
        spr.save(DIR_SALIDA / f"anillo_{out_i}.png")

    # Fila 3 & 4: Polvo dorado / ascenso (Floating Glow / Golden Dust) -> y ~ 65%..79% y 85%..98%
    cajas_ascenso = detectar_cajas_en_banda(hoja, int(h * 0.65), int(h * 0.79), umbral=22, min_dim=16, fusionar_dist=22)
    cajas_polvo   = detectar_cajas_en_banda(hoja, int(h * 0.85), int(h * 0.98), umbral=22, min_dim=28, fusionar_dist=20)
    print(f"Fila 3 (Ascenso)={len(cajas_ascenso)}, Fila 4 (Polvo)={len(cajas_polvo)}")

    # Seleccionar 2 cuadros de ascenso suave + 2 cuadros de polvo dorado (evitando las coronas de la izquierda de fila 4)
    selecciones_polvo = []
    if len(cajas_ascenso) >= 6:
        selecciones_polvo.append(cajas_ascenso[2])
        selecciones_polvo.append(cajas_ascenso[4])
    if len(cajas_polvo) >= 8:
        selecciones_polvo.append(cajas_polvo[4])
        selecciones_polvo.append(cajas_polvo[7])
    elif len(cajas_polvo) >= 2:
        selecciones_polvo.append(cajas_polvo[-2])
        selecciones_polvo.append(cajas_polvo[-1])

    for out_i, caja in enumerate(selecciones_polvo[:4]):
        spr = convertir_negro_a_alfa_suave(hoja.crop(caja), 24)
        spr.save(DIR_SALIDA / f"polvo_{out_i}.png")

    # Generar atlas ligero dedicado gfx/particulas.t3s (rgba4444)
    lineas = ["--atlas -f rgba4444 -z auto"]
    for i in range(6):
        lineas.append(f"particulas/chispa_{i}.png")
    for i in range(4):
        lineas.append(f"particulas/polvo_{i}.png")
    for i in range(4):
        lineas.append(f"particulas/anillo_{i}.png")
    T3S_SALIDA.write_text("\n".join(lineas) + "\n", encoding="utf-8")
    print(f"Generado {T3S_SALIDA} con 14 sprites dorados.")


if __name__ == "__main__":
    main()
