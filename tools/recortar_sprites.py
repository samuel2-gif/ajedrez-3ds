#!/usr/bin/env python3
"""Recorte programatico de sprites pixel-art para Ajedrez 3DS (Pillow NEAREST).

- Respalda primero las hojas fuente en gfx/backup_hojas/ (fuera de romfs/).
- Detecta sprites individuales mediante analisis de componentes conectados (sin recortes a ojo).
- Elimina fondos solidos exteriores (negro, oscuro uniforme o magenta #FF00FF) mediante
  flood-fill desde los bordes + limpieza de halo JPEG (alpha = 0 limpio).
- Escala estrictamente con Image.NEAREST para preservar nitidez pixel-art.
"""
from collections import deque
import os
import shutil
import sys
from pathlib import Path
from PIL import Image

BACKUP_DIR = Path("gfx/backup_hojas")

HOJAS_ORIGEN = {
    "hoja_01_portada_logo.jpg":      r"C:/Users/jsama/.gemini/antigravity/brain/fe6b4ec0-f8e5-40e9-a215-0afce858362b/.user_uploaded/media_1798174905902_a0a72cdd.jpg",
    "hoja_02_iconos_menu_arcade.jpg": r"C:/Users/jsama/.gemini/antigravity/brain/fe6b4ec0-f8e5-40e9-a215-0afce858362b/.user_uploaded/media_1798174923158_18be6043.jpg",
    "hoja_03_ui_paneles_nineslice.jpg": r"C:/Users/jsama/.gemini/antigravity/brain/fe6b4ec0-f8e5-40e9-a215-0afce858362b/.user_uploaded/media_1798175146115_c7c07bf8.jpg",
    "hoja_04_maestro_neutral.jpg":   r"C:/Users/jsama/.gemini/antigravity/brain/fe6b4ec0-f8e5-40e9-a215-0afce858362b/.user_uploaded/media_1798175482501_0c8cff27.jpg",
    "hoja_05_ui_selector_bots.jpg":  r"C:/Users/jsama/.gemini/antigravity/brain/fe6b4ec0-f8e5-40e9-a215-0afce858362b/.user_uploaded/media_1798175513922_5afe4da5.jpg",
    "hoja_06_retratos_bots_3x3.jpg": r"C:/Users/jsama/.gemini/antigravity/brain/fe6b4ec0-f8e5-40e9-a215-0afce858362b/.user_uploaded/media_1798175573053_55d9af1b.jpg",
}


def respaldar_hojas():
    BACKUP_DIR.mkdir(parents=True, exist_ok=True)
    rutas = {}
    for nombre, origen in HOJAS_ORIGEN.items():
        destino = BACKUP_DIR / nombre
        if Path(origen).is_file():
            shutil.copy2(origen, destino)
        if not destino.is_file():
            raise FileNotFoundError(f"No se encontro la hoja {nombre} ni en origen ni en {BACKUP_DIR}")
        rutas[nombre] = destino
    return rutas


def color_es_fondo(r, g, b, bg_r, bg_g, bg_b, tol=30):
    # Magenta puro (#FF00FF)
    if r > 220 and g < 40 and b > 220:
        return True
    return abs(r - bg_r) <= tol and abs(g - bg_g) <= tol and abs(b - bg_b) <= tol


def quitar_fondo_exterior_rgba(img, tol=30, limpiar_halo=True):
    """Elimina el fondo uniforme exterior mediante BFS desde los 4 bordes y limpia halo JPEG."""
    rgba = img.convert("RGBA")
    w, h = rgba.size
    px = rgba.load()

    # Estimar color de fondo promediando las 4 esquinas
    esquinas = [px[0, 0], px[w - 1, 0], px[0, h - 1], px[w - 1, h - 1]]
    bg_r = sum(c[0] for c in esquinas) // 4
    bg_g = sum(c[1] for c in esquinas) // 4
    bg_b = sum(c[2] for c in esquinas) // 4

    visitado = bytearray(w * h)
    cola = deque()

    def intentar_encolar(x, y):
        idx = y * w + x
        if visitado[idx]:
            return
        r, g, b, a = px[x, y]
        if a == 0 or color_es_fondo(r, g, b, bg_r, bg_g, bg_b, tol):
            visitado[idx] = 1
            cola.append((x, y))

    for x in range(w):
        intentar_encolar(x, 0)
        intentar_encolar(x, h - 1)
    for y in range(h):
        intentar_encolar(0, y)
        intentar_encolar(w - 1, y)

    while cola:
        cx, cy = cola.popleft()
        px[cx, cy] = (0, 0, 0, 0)
        if cx > 0:     intentar_encolar(cx - 1, cy)
        if cx < w - 1: intentar_encolar(cx + 1, cy)
        if cy > 0:     intentar_encolar(cx, cy - 1)
        if cy < h - 1: intentar_encolar(cx, cy + 1)

    if limpiar_halo:
        # Limpiar 1 px de halo oscuro/compresion JPEG pegado a pixeles transparentes
        a_borrar = []
        tol_halo = tol + 18
        for y in range(h):
            for x in range(w):
                r, g, b, a = px[x, y]
                if a == 0:
                    continue
                if color_es_fondo(r, g, b, bg_r, bg_g, bg_b, tol_halo):
                    vecino_transp = (
                        (x > 0 and px[x - 1, y][3] == 0) or
                        (x < w - 1 and px[x + 1, y][3] == 0) or
                        (y > 0 and px[x, y - 1][3] == 0) or
                        (y < h - 1 and px[x, y + 1][3] == 0)
                    )
                    if vecino_transp:
                        a_borrar.append((x, y))
        for x, y in a_borrar:
            px[x, y] = (0, 0, 0, 0)

    return rgba


def detectar_componentes(img_rgba, x0=0, y0=0, x1=None, y1=None, min_w=20, min_h=20, paso=2):
    """Detecta cajas delimitadoras (x_min, y_min, x_max, y_max) de regiones opacas conectadas."""
    w, h = img_rgba.size
    if x1 is None: x1 = w
    if y1 is None: y1 = h
    px = img_rgba.load()

    # Submuestreo por paso para velocidad instantanea en imagenes 2K, luego refinado exacto
    gw = (x1 - x0 + paso - 1) // paso
    gh = (y1 - y0 + paso - 1) // paso
    grid = bytearray(gw * gh)
    for gy in range(gh):
        sy = y0 + gy * paso
        for gx in range(gw):
            sx = x0 + gx * paso
            if px[sx, sy][3] > 20:
                grid[gy * gw + gx] = 1

    vis = bytearray(gw * gh)
    cajas = []
    for gy in range(gh):
        for gx in range(gw):
            idx = gy * gw + gx
            if not grid[idx] or vis[idx]:
                continue
            cola = deque([(gx, gy)])
            vis[idx] = 1
            minx = maxx = gx
            miny = maxy = gy
            while cola:
                cx, cy = cola.popleft()
                if cx < minx: minx = cx
                if cx > maxx: maxx = cx
                if cy < miny: miny = cy
                if cy > maxy: maxy = cy
                for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                    nx, ny = cx + dx, cy + dy
                    if 0 <= nx < gw and 0 <= ny < gh:
                        nidx = ny * gw + nx
                        if grid[nidx] and not vis[nidx]:
                            vis[nidx] = 1
                            cola.append((nx, ny))
            rx0 = max(x0, x0 + minx * paso - paso)
            ry0 = max(y0, y0 + miny * paso - paso)
            rx1 = min(x1, x0 + (maxx + 1) * paso + paso)
            ry1 = min(y1, y0 + (maxy + 1) * paso + paso)
            # Refinar caja exacta usando getbbox del recorte
            sub = img_rgba.crop((rx0, ry0, rx1, ry1))
            bb = sub.getbbox()
            if bb is None:
                continue
            bx0, by0, bx1, by1 = rx0 + bb[0], ry0 + bb[1], rx0 + bb[2], ry0 + bb[3]
            if (bx1 - bx0) >= min_w and (by1 - by0) >= min_h:
                cajas.append((bx0, by0, bx1, by1))

    return cajas


def ordenar_en_filas(cajas, tolerancia_y=60):
    """Agrupa cajas en filas visuales (de arriba a abajo, y de izquierda a derecha)."""
    cajas_ord = sorted(cajas, key=lambda b: b[1])
    filas = []
    for c in cajas_ord:
        if not filas or abs(c[1] - filas[-1][0][1]) > tolerancia_y:
            filas.append([c])
        else:
            filas[-1].append(c)
    resultado = []
    for fila in filas:
        resultado.extend(sorted(fila, key=lambda b: b[0]))
    return resultado


def encajar_nearest(sprite_rgba, ancho_dest, alto_dest, estirar=False):
    """Redimensiona con Image.NEAREST preservando proporcion (o estirando si se pide)."""
    bb = sprite_rgba.getbbox()
    if bb:
        sprite_rgba = sprite_rgba.crop(bb)
    if estirar:
        return sprite_rgba.resize((ancho_dest, alto_dest), Image.NEAREST)

    sw, sh = sprite_rgba.size
    escala = min(ancho_dest / float(sw), alto_dest / float(sh))
    nw = max(1, int(round(sw * escala)))
    nh = max(1, int(round(sh * escala)))
    redim = sprite_rgba.resize((nw, nh), Image.NEAREST)
    lienzo = Image.new("RGBA", (ancho_dest, alto_dest), (0, 0, 0, 0))
    lienzo.paste(redim, ((ancho_dest - nw) // 2, (alto_dest - nh) // 2), redim)
    return lienzo


def procesar_hoja_1_portada(ruta):
    img = Image.open(ruta)
    limpia = quitar_fondo_exterior_rgba(img, tol=32)
    bb = limpia.getbbox()
    placa = limpia.crop(bb)

    # 1. cabecera_logo.png (200x96) para menu.t3x
    logo_menu = encajar_nearest(placa, 200, 96, estirar=False)
    logo_menu.save("gfx/menu/cabecera_logo.png")

    # 2. gfx/sistema/banner.png (256x128) para HOME Menu .cia
    banner = encajar_nearest(placa, 256, 128, estirar=False)
    banner.save("gfx/sistema/banner.png")

    # 3. icon.png (48x48) — recorte cuadrado central del escudo + corona sobre madera
    pw, ph = placa.size
    cuadro = placa.crop((int(pw * 0.30), int(ph * 0.02), int(pw * 0.70), int(ph * 0.74)))
    icono = encajar_nearest(cuadro, 48, 48, estirar=False)
    # Fondo madera oscuro elegante detras del icono 48x48 para que destaque en HOME Menu
    fondo_ico = Image.new("RGBA", (48, 48), (48, 28, 16, 255))
    fondo_ico.paste(icono, (0, 0), icono)
    fondo_ico.save("icon.png")

    print(f"[Hoja 1 - Portada] 3 sprites generados: cabecera_logo.png (200x96), banner.png (256x128), icon.png (48x48) | bbox={bb}")
    return 3


def procesar_hoja_2_iconos_menu_y_arcade(ruta):
    img = Image.open(ruta)
    w, h = img.size
    limpia = quitar_fondo_exterior_rgba(img, tol=30)

    # Zona superior (8 iconos de modos de menu): entre 14% y 68% de altura, cajas grandes (>10% del ancho)
    cajas_menu = detectar_componentes(
        limpia, 0, int(h * 0.14), w, int(h * 0.68),
        min_w=int(w * 0.08), min_h=int(h * 0.14), paso=2
    )
    cajas_menu = ordenar_en_filas(cajas_menu, tolerancia_y=int(h * 0.10))
    assert len(cajas_menu) == 8, f"Se esperaban 8 iconos de menu, detectados: {len(cajas_menu)} -> {cajas_menu}"

    destinos_menu = [
        "gfx/menu/modo_pass_and_play.png",
        "gfx/menu/modo_bot.png",
        "gfx/menu/modo_entrenador.png",
        "gfx/menu/modo_puzzles.png",
        "gfx/menu/modo_arcade.png",
        "gfx/menu/modo_online.png",
        "gfx/menu/modo_logros.png",
        "gfx/menu/modo_ajustes.png",
    ]
    for caja, dest in zip(cajas_menu, destinos_menu):
        recorte = quitar_fondo_exterior_rgba(img.crop(caja), tol=28)
        encajar_nearest(recorte, 32, 32, estirar=False).save(dest)

    # Zona inferior (5 iconos Arcade): entre 76% y 92% de altura (encima de las etiquetas de texto)
    # Agrupar por columnas (5 bandas iguales de ancho) para no fragmentar piezas sueltas (chispas/estrellas)
    destinos_arcade = [
        "gfx/mutadores/mutador_rey_colina.png",
        "gfx/mutadores/extra_horda.png",
        "gfx/mutadores/mutador_niebla_guerra.png",
        "gfx/mutadores/mutador_bomba.png",
        "gfx/mutadores/mutador_escopeta.png",
    ]
    y_top = int(h * 0.765)
    y_bot = int(h * 0.925)
    ancho_banda = w / 5.0
    for i, dest in enumerate(destinos_arcade):
        bx0 = int(i * ancho_banda)
        bx1 = int((i + 1) * ancho_banda)
        banda = quitar_fondo_exterior_rgba(img.crop((bx0, y_top, bx1, y_bot)), tol=28)
        encajar_nearest(banda, 28, 28, estirar=False).save(dest)

    print(f"[Hoja 2 - Menu + Arcade] 8 iconos de menu (32x32) + 5 iconos arcade (28x28) recortados.")
    return 13


def procesar_hoja_3_ui_nineslice(ruta):
    img = Image.open(ruta)
    w, h = img.size
    limpia = quitar_fondo_exterior_rgba(img, tol=30)

    # 9-Slice de madera abajo a la izquierda (x: 0..22%, y: 60..90%)
    cajas_9 = detectar_componentes(
        limpia, 0, int(h * 0.60), int(w * 0.22), int(h * 0.91),
        min_w=int(w * 0.025), min_h=int(h * 0.045), paso=1
    )
    cajas_9 = ordenar_en_filas(cajas_9, tolerancia_y=int(h * 0.04))
    assert len(cajas_9) == 9, f"Se esperaban 9 bloques nine-slice, detectados: {len(cajas_9)} -> {cajas_9}"

    destinos_9 = [
        "gfx/ui_hud/panel_sup_izq.png",
        "gfx/ui_hud/panel_sup_centro.png",
        "gfx/ui_hud/panel_sup_der.png",
        "gfx/ui_hud/panel_med_izq.png",
        "gfx/ui_hud/panel_med_centro.png",
        "gfx/ui_hud/panel_med_der.png",
        "gfx/ui_hud/panel_inf_izq.png",
        "gfx/ui_hud/panel_inf_centro.png",
        "gfx/ui_hud/panel_inf_der.png",
    ]
    for caja, dest in zip(cajas_9, destinos_9):
        recorte = img.crop(caja).convert("RGBA")
        # Para los bloques interiores 9-slice estiramos exacto a 16x16 para que empalmen sin costuras
        encajar_nearest(recorte, 16, 16, estirar=True).save(dest)

    print(f"[Hoja 3 - UI 9-Slice] 9 bloques de madera nine-slice (16x16) recortados.")
    return 9


def procesar_hoja_4_maestro_neutral(ruta):
    img = Image.open(ruta)
    limpia = quitar_fondo_exterior_rgba(img, tol=30)
    bb = limpia.getbbox()
    retrato = limpia.crop(bb)
    encajar_nearest(retrato, 48, 48, estirar=False).save("gfx/personajes/entrenador_neutral.png")
    print(f"[Hoja 4 - Maestro Neutral] 1 retrato (48x48) recortado | bbox={bb}")
    return 1


def procesar_hoja_5_ui_bots(ruta):
    img = Image.open(ruta)
    limpia = quitar_fondo_exterior_rgba(img, tol=30)
    cajas = detectar_componentes(limpia, min_w=40, min_h=40, paso=2)
    cajas = ordenar_en_filas(cajas, tolerancia_y=60)
    out_dir = Path("gfx/ui_extra")
    out_dir.mkdir(parents=True, exist_ok=True)
    for idx, caja in enumerate(cajas):
        rec = quitar_fondo_exterior_rgba(img.crop(caja), tol=28)
        bb = rec.getbbox()
        if bb:
            rec.crop(bb).save(out_dir / f"ui_bots_{idx:02d}.png")
    print(f"[Hoja 5 - UI Selector Bots] {len(cajas)} elementos extraidos a gfx/ui_extra/ para referencia.")
    return len(cajas)


def procesar_hoja_6_retratos_3x3(ruta):
    img = Image.open(ruta)
    w, h = img.size
    limpia = quitar_fondo_exterior_rgba(img, tol=16, limpiar_halo=False)

    cajas = detectar_componentes(
        limpia, 0, 0, w, h,
        min_w=int(w * 0.08), min_h=int(h * 0.14), paso=2
    )
    cajas = ordenar_en_filas(cajas, tolerancia_y=int(h * 0.12))
    assert len(cajas) == 9, f"Se esperaban 9 retratos 3x3, detectados: {len(cajas)} -> {cajas}"

    destinos = [
        "gfx/personajes/rival_elo_1.png",
        "gfx/personajes/rival_elo_2.png",
        "gfx/personajes/rival_elo_3.png",
        "gfx/personajes/rival_elo_4.png",
        "gfx/personajes/rival_elo_5.png",
        "gfx/personajes/extra_fantasma.png",
        "gfx/personajes/extra_nocturno.png",
        "gfx/personajes/extra_bloqueado.png",
        "gfx/personajes/entrenador_celebrando.png",
    ]
    for caja, dest in zip(cajas, destinos):
        rec = quitar_fondo_exterior_rgba(img.crop(caja), tol=16, limpiar_halo=True)
        encajar_nearest(rec, 48, 48, estirar=False).save(dest)

    print(f"[Hoja 6 - Retratos 3x3] 9 retratos (48x48) recortados (5 rivales ELO + entrenador celebrando + 3 extras).")
    return 9


def main():
    rutas = respaldar_hojas()
    total = 0
    total += procesar_hoja_1_portada(rutas["hoja_01_portada_logo.jpg"])
    total += procesar_hoja_2_iconos_menu_y_arcade(rutas["hoja_02_iconos_menu_arcade.jpg"])
    total += procesar_hoja_3_ui_nineslice(rutas["hoja_03_ui_paneles_nineslice.jpg"])
    total += procesar_hoja_4_maestro_neutral(rutas["hoja_04_maestro_neutral.jpg"])
    total += procesar_hoja_5_ui_bots(rutas["hoja_05_ui_selector_bots.jpg"])
    total += procesar_hoja_6_retratos_3x3(rutas["hoja_06_retratos_bots_3x3.jpg"])
    print(f"TOTAL SPRITES RECORTADOS: {total} (respaldo guardado en {BACKUP_DIR})")


if __name__ == "__main__":
    main()
