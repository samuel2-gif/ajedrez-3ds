#!/usr/bin/env python3
"""
Recorta e importa programaticamente los sprites de Niebla de Guerra,
Rey de la Colina y Rey Armado desde la hoja generada (2000x1125)
hacia gfx/mutadores/ con transparencia limpia y sin textos ni guias.
"""

from collections import deque
from pathlib import Path
from PIL import Image

ORIGEN = Path(
    r"C:/Users/jsama/.gemini/antigravity/brain/fe6b4ec0-f8e5-40e9-a215-0afce858362b/.user_uploaded/media_1798270857853_e7cc81a7.jpg"
)
DESTINO = Path("gfx/mutadores")


def es_fondo_oscuro(r: int, g: int, b: int, umbral: int = 24) -> bool:
    return r <= umbral and g <= umbral and b <= umbral


def quitar_fondo_floodfill(im_rgba: Image.Image, umbral: int = 26) -> Image.Image:
    """Elimina SOLO el fondo negro/oscuro conectado al borde exterior (preserva interiores oscuros)."""
    im = im_rgba.convert("RGBA")
    w, h = im.size
    px = im.load()
    visitado = [[False] * w for _ in range(h)]
    cola = deque()

    for x in range(w):
        for y in (0, h - 1):
            r, g, b, _ = px[x, y]
            if es_fondo_oscuro(r, g, b, umbral):
                visitado[y][x] = True
                cola.append((x, y))
    for y in range(h):
        for x in (0, w - 1):
            if not visitado[y][x]:
                r, g, b, _ = px[x, y]
                if es_fondo_oscuro(r, g, b, umbral):
                    visitado[y][x] = True
                    cola.append((x, y))

    while cola:
        cx, cy = cola.popleft()
        px[cx, cy] = (0, 0, 0, 0)
        for nx, ny in ((cx - 1, cy), (cx + 1, cy), (cx, cy - 1), (cx, cy + 1)):
            if 0 <= nx < w and 0 <= ny < h and not visitado[ny][nx]:
                r, g, b, _ = px[nx, ny]
                if es_fondo_oscuro(r, g, b, umbral):
                    visitado[ny][nx] = True
                    cola.append((nx, ny))

    return im


def recortar_bbox_activo(im: Image.Image, umbral_alfa: int = 16) -> Image.Image:
    alfa = im.split()[3]
    mascara = alfa.point(lambda a: 255 if a >= umbral_alfa else 0)
    bbox = mascara.getbbox()
    return im.crop(bbox) if bbox else im


def encontrar_cajas_en_zona(
    im_rgb: Image.Image,
    zona: tuple[int, int, int, int],
    umbral: int = 26,
    min_w: int = 35,
    min_h: int = 35,
) -> list[tuple[int, int, int, int]]:
    """Detecta componentes conectados no oscuros dentro de una subzona (x0, y0, x1, y1)."""
    x0, y0, x1, y1 = zona
    sub = im_rgb.crop(zona)
    w, h = sub.size
    # Submuestreo 2x para rapidez
    sw, sh = w // 2, h // 2
    sub_s = sub.resize((sw, sh), Image.Resampling.NEAREST)
    px = sub_s.load()
    vis = [[False] * sw for _ in range(sh)]
    cajas = []

    for y in range(sh):
        for x in range(sw):
            if vis[y][x]:
                continue
            r, g, b = px[x, y]
            if es_fondo_oscuro(r, g, b, umbral):
                continue
            q = deque([(x, y)])
            vis[y][x] = True
            minx = maxx = x
            miny = maxy = y
            while q:
                cx, cy = q.popleft()
                if cx < minx:
                    minx = cx
                if cx > maxx:
                    maxx = cx
                if cy < miny:
                    miny = cy
                if cy > maxy:
                    maxy = cy
                for nx, ny in (
                    (cx - 1, cy),
                    (cx + 1, cy),
                    (cx, cy - 1),
                    (cx, cy + 1),
                    (cx - 1, cy - 1),
                    (cx + 1, cy + 1),
                ):
                    if 0 <= nx < sw and 0 <= ny < sh and not vis[ny][nx]:
                        rr, gg, bb = px[nx, ny]
                        if not es_fondo_oscuro(rr, gg, bb, umbral):
                            vis[ny][nx] = True
                            q.append((nx, ny))
            bx0 = x0 + minx * 2
            by0 = y0 + miny * 2
            bx1 = x0 + (maxx + 1) * 2
            by1 = y0 + (maxy + 1) * 2
            if (bx1 - bx0) >= min_w and (by1 - by0) >= min_h:
                cajas.append((bx0, by0, bx1, by1))

    cajas.sort(key=lambda c: c[0])
    return cajas


def preparar_nube_semitransparente(crop_rgb: Image.Image, tamano: tuple[int, int], alfa_max: int = 232) -> Image.Image:
    """Convierte un recorte de niebla sobre fondo negro en sprite suave semitransparente."""
    im = crop_rgb.convert("RGBA")
    px = im.load()
    w, h = im.size
    for y in range(h):
        for x in range(w):
            r, g, b, _ = px[x, y]
            brillo = max(r, g, b)
            if brillo <= 14:
                px[x, y] = (0, 0, 0, 0)
            else:
                # Rampa suave para preservar bordes nubosos sin cortes cuadrados
                a = min(alfa_max, int(((brillo - 14) / 72.0) * alfa_max))
                px[x, y] = (r, g, b, max(35, a))
    return im.resize(tamano, Image.Resampling.BOX)


def ajustar_en_lienzo(im_rgba: Image.Image, ancho: int, alto: int, umbral_alfa: int = 96) -> Image.Image:
    """Escala manteniendo proporcion dentro de (ancho, alto) con bordes limpios."""
    im = recortar_bbox_activo(im_rgba)
    rw, rh = im.size
    escala = min(ancho / max(1, rw), alto / max(1, rh))
    nw = max(1, int(round(rw * escala)))
    nh = max(1, int(round(rh * escala)))
    escalada = im.resize((nw, nh), Image.Resampling.BOX)
    # Limpiar halo de bordes semitransparentes
    px = escalada.load()
    for y in range(nh):
        for x in range(nw):
            r, g, b, a = px[x, y]
            px[x, y] = (r, g, b, 255 if a >= umbral_alfa else 0)
    lienzo = Image.new("RGBA", (ancho, alto), (0, 0, 0, 0))
    lienzo.paste(escalada, ((ancho - nw) // 2, (alto - nh) // 2), escalada)
    return lienzo


def main() -> None:
    DESTINO.mkdir(parents=True, exist_ok=True)
    hoja = Image.open(ORIGEN).convert("RGB")
    print(f"Hoja cargada: {hoja.size}")

    # 1. NIEBLA NORMAL (4 frames: Idle 1, Drift 2, Drift 3, Fade 4) en y=236..398, x=240..940
    cajas_niebla = encontrar_cajas_en_zona(hoja, (240, 236, 945, 400), umbral=14, min_w=80, min_h=70)
    print(f"Niebla normal detectadas ({len(cajas_niebla)}): {cajas_niebla}")
    # Tomamos las 4 cajas principales de animacion (Idle 1, Drift 2, Drift 3, Fade 4)
    if len(cajas_niebla) >= 4:
        for i in range(4):
            spr = preparar_nube_semitransparente(hoja.crop(cajas_niebla[i]), (48, 48), alfa_max=235)
            spr.save(DESTINO / f"niebla_normal_{i}.png")
    else:
        # Fallback por coordenadas exactas proporcionales de la hoja 2000x1125
        xs = [(258, 422), (438, 602), (616, 780), (790, 936)]
        for i, (x0, x1) in enumerate(xs):
            spr = preparar_nube_semitransparente(hoja.crop((x0, 240, x1, 398)), (48, 48), alfa_max=235)
            spr.save(DESTINO / f"niebla_normal_{i}.png")

    # 2. NIEBLA ROJA (4 frames: Idle 1, Drift 2, Drift 3, Fade 4) en y=476..640, x=240..945
    cajas_roja = encontrar_cajas_en_zona(hoja, (240, 476, 945, 642), umbral=14, min_w=80, min_h=70)
    print(f"Niebla roja detectadas ({len(cajas_roja)}): {cajas_roja}")
    if len(cajas_roja) >= 4:
        for i in range(4):
            spr = preparar_nube_semitransparente(hoja.crop(cajas_roja[i]), (48, 48), alfa_max=240)
            spr.save(DESTINO / f"niebla_roja_{i}.png")
    else:
        xs = [(258, 422), (438, 602), (616, 780), (790, 936)]
        for i, (x0, x1) in enumerate(xs):
            spr = preparar_nube_semitransparente(hoja.crop((x0, 480, x1, 638)), (48, 48), alfa_max=240)
            spr.save(DESTINO / f"niebla_roja_{i}.png")

    # 3. REY DE LA COLINA:
    # 3A. Casilla individual d4/d5/e4/e5 (arriba-izquierda del bloque 2x2 de casillas individuales)
    cajas_koth_tile = encontrar_cajas_en_zona(hoja, (44, 808, 190, 946), umbral=26, min_w=80, min_h=80)
    print(f"KOTH casilla detectada: {cajas_koth_tile}")
    box_tile = cajas_koth_tile[0] if cajas_koth_tile else (56, 814, 178, 936)
    spr_tile = quitar_fondo_floodfill(hoja.crop(box_tile), umbral=26)
    recortar_bbox_activo(spr_tile).resize((32, 32), Image.Resampling.BOX).save(DESTINO / "colina_casilla.png")

    # 3B. Plataforma 2x2 Completa
    cajas_plat = encontrar_cajas_en_zona(hoja, (430, 806, 725, 1085), umbral=26, min_w=180, min_h=180)
    print(f"KOTH plataforma 2x2: {cajas_plat}")
    box_plat = cajas_plat[0] if cajas_plat else (448, 814, 710, 1074)
    spr_plat = quitar_fondo_floodfill(hoja.crop(box_plat), umbral=26)
    recortar_bbox_activo(spr_plat).resize((64, 64), Image.Resampling.BOX).save(DESTINO / "colina_plataforma_2x2.png")

    # 3C. Corona de Conquista (izquierda de la pareja corona+bandera)
    cajas_corona = encontrar_cajas_en_zona(hoja, (900, 815, 1015, 915), umbral=24, min_w=40, min_h=35)
    print(f"KOTH corona: {cajas_corona}")
    box_cor = cajas_corona[0] if cajas_corona else (910, 828, 998, 902)
    spr_cor = quitar_fondo_floodfill(hoja.crop(box_cor), umbral=24)
    ajustar_en_lienzo(spr_cor, 24, 24).save(DESTINO / "colina_corona.png")

    # 3D. Icono Indicador KOTH
    cajas_ind = encontrar_cajas_en_zona(hoja, (900, 975, 1020, 1085), umbral=24, min_w=50, min_h=50)
    print(f"KOTH indicador: {cajas_ind}")
    box_ind = cajas_ind[0] if cajas_ind else (912, 986, 998, 1074)
    spr_ind = quitar_fondo_floodfill(hoja.crop(box_ind), umbral=24)
    ajustar_en_lienzo(spr_ind, 24, 24).save(DESTINO / "colina_indicador.png")

    # 4. REY ARMADO (Trabuco de madera y bronce):
    # 4A. Trabuco Idle (superior izquierda del bloque de armas)
    cajas_idle = encontrar_cajas_en_zona(hoja, (1245, 280, 1510, 405), umbral=24, min_w=120, min_h=60)
    print(f"Trabuco idle: {cajas_idle}")
    box_idle = cajas_idle[0] if cajas_idle else (1260, 290, 1495, 396)
    spr_idle = quitar_fondo_floodfill(hoja.crop(box_idle), umbral=24)
    ajustar_en_lienzo(spr_idle, 48, 24).save(DESTINO / "trabuco_idle.png")

    # 4B. Trabuco Disparo / Fogonazo (fila 2 del bloque de armas)
    cajas_disp = encontrar_cajas_en_zona(hoja, (1245, 408, 1630, 535), umbral=22, min_w=160, min_h=60)
    print(f"Trabuco disparo: {cajas_disp}")
    box_disp = cajas_disp[0] if cajas_disp else (1260, 416, 1615, 526)
    spr_disp = quitar_fondo_floodfill(hoja.crop(box_disp), umbral=22)
    ajustar_en_lienzo(spr_disp, 56, 28, umbral_alfa=64).save(DESTINO / "trabuco_disparo.png")

    # 4C. Item de Casilla UI (48x48)
    cajas_ui = encontrar_cajas_en_zona(hoja, (1245, 592, 1425, 755), umbral=24, min_w=90, min_h=90)
    print(f"Trabuco UI: {cajas_ui}")
    box_ui = cajas_ui[0] if cajas_ui else (1260, 598, 1412, 748)
    spr_ui = quitar_fondo_floodfill(hoja.crop(box_ui), umbral=24)
    recortar_bbox_activo(spr_ui).resize((32, 32), Image.Resampling.BOX).save(DESTINO / "trabuco_ui.png")

    # 4D. Municion / Cartucho (segundo cartucho rojo vertical)
    cajas_mun = encontrar_cajas_en_zona(hoja, (1260, 810, 1525, 912), umbral=24, min_w=24, min_h=45)
    print(f"Trabuco municion: {cajas_mun}")
    box_mun = cajas_mun[1] if len(cajas_mun) >= 2 else (cajas_mun[0] if cajas_mun else (1350, 818, 1400, 902))
    spr_mun = quitar_fondo_floodfill(hoja.crop(box_mun), umbral=24)
    ajustar_en_lienzo(spr_mun, 20, 24).save(DESTINO / "trabuco_municion.png")

    # 4E. Reticula de combate (centro de Efectos de Combate)
    cajas_ret = encontrar_cajas_en_zona(hoja, (1375, 975, 1495, 1085), umbral=22, min_w=50, min_h=50)
    print(f"Trabuco reticula: {cajas_ret}")
    box_ret = cajas_ret[0] if cajas_ret else (1388, 982, 1484, 1076)
    spr_ret = quitar_fondo_floodfill(hoja.crop(box_ret), umbral=22)
    ajustar_en_lienzo(spr_ret, 28, 28, umbral_alfa=64).save(DESTINO / "trabuco_reticula.png")

    print("Todos los sprites Arcade fueron recortados y guardados en gfx/mutadores/.")


if __name__ == "__main__":
    main()
