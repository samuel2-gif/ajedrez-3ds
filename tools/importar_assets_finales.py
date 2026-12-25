#!/usr/bin/env python3
"""Importador definitivo de las 6 hojas finales de assets de Ajedrez 3DS.

Reglas de calidad:
- Respalda todas las hojas en gfx/backup_hojas/finales/ (fuera de romfs/).
- Flood-fill estricto solo desde los bordes exteriores (tolerancia baja) para volver
  alpha=0 el fondo negro sin tocar contornos ni sombras interiores.
- Reescalado de alta calidad con Image.Resampling.LANCZOS + umbral binario de alfa
  (alpha < 128 -> 0, >= 128 -> 255) para eliminar halos oscuros y mantener nitidez.
"""
from collections import deque
import shutil
from pathlib import Path
from PIL import Image

BACKUP_DIR = Path("gfx/backup_hojas/finales")

HOJAS = {
    "ui_paneles.jpg":   r"C:/Users/jsama/.gemini/antigravity/brain/fe6b4ec0-f8e5-40e9-a215-0afce858362b/.user_uploaded/media_1798178564121_0c25d4c5.jpg",
    "retratos_3x3.jpg": r"C:/Users/jsama/.gemini/antigravity/brain/fe6b4ec0-f8e5-40e9-a215-0afce858362b/.user_uploaded/media_1798178784021_3151a3f3.jpg",
    "iconos_menu.jpg":  r"C:/Users/jsama/.gemini/antigravity/brain/fe6b4ec0-f8e5-40e9-a215-0afce858362b/.user_uploaded/media_1798178995115_f6e6513e.jpg",
    "portada_logo.jpg": r"C:/Users/jsama/.gemini/antigravity/brain/fe6b4ec0-f8e5-40e9-a215-0afce858362b/.user_uploaded/media_1798179066277_d39030c4.jpg",
    "piezas_2x6.jpg":   r"C:/Users/jsama/.gemini/antigravity/brain/fe6b4ec0-f8e5-40e9-a215-0afce858362b/.user_uploaded/media_1798179123799_394559ba.jpg",
    "cosmeticos_3x3.jpg": r"C:/Users/jsama/.gemini/antigravity/brain/fe6b4ec0-f8e5-40e9-a215-0afce858362b/.user_uploaded/media_1798179536275_895a46c9.jpg",
}


def respaldar_hojas():
    BACKUP_DIR.mkdir(parents=True, exist_ok=True)
    rutas = {}
    for nombre, origen in HOJAS.items():
        dest = BACKUP_DIR / nombre
        if Path(origen).is_file():
            shutil.copy2(origen, dest)
        assert dest.is_file(), f"Falta hoja {nombre}"
        rutas[nombre] = dest
    return rutas


def quitar_fondo_exterior(img, tol=16):
    """Flood-fill BFS estrictamente desde los 4 bordes exteriores sobre fondo negro/uniforme."""
    rgba = img.convert("RGBA")
    w, h = rgba.size
    px = rgba.load()
    esquinas = [px[0, 0], px[w - 1, 0], px[0, h - 1], px[w - 1, h - 1]]
    bg_r = sum(c[0] for c in esquinas) // 4
    bg_g = sum(c[1] for c in esquinas) // 4
    bg_b = sum(c[2] for c in esquinas) // 4

    vis = bytearray(w * h)
    cola = deque()

    def probar(x, y):
        idx = y * w + x
        if vis[idx]:
            return
        r, g, b, a = px[x, y]
        if a == 0 or (abs(r - bg_r) <= tol and abs(g - bg_g) <= tol and abs(b - bg_b) <= tol):
            vis[idx] = 1
            cola.append((x, y))

    for x in range(w):
        probar(x, 0)
        probar(x, h - 1)
    for y in range(h):
        probar(0, y)
        probar(w - 1, y)

    while cola:
        cx, cy = cola.popleft()
        px[cx, cy] = (0, 0, 0, 0)
        if cx > 0:     probar(cx - 1, cy)
        if cx < w - 1: probar(cx + 1, cy)
        if cy > 0:     probar(cx, cy - 1)
        if cy < h - 1: probar(cx, cy + 1)

    return rgba


def detectar_componentes(img_rgba, x0=0, y0=0, x1=None, y1=None, min_w=40, min_h=40, paso=2):
    w, h = img_rgba.size
    if x1 is None: x1 = w
    if y1 is None: y1 = h
    px = img_rgba.load()

    gw = (x1 - x0 + paso - 1) // paso
    gh = (y1 - y0 + paso - 1) // paso
    grid = bytearray(gw * gh)
    for gy in range(gh):
        sy = y0 + gy * paso
        for gx in range(gw):
            if px[x0 + gx * paso, sy][3] > 20:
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
            bb = img_rgba.crop((rx0, ry0, rx1, ry1)).getbbox()
            if bb is None:
                continue
            bx0, by0, bx1, by1 = rx0 + bb[0], ry0 + bb[1], rx0 + bb[2], ry0 + bb[3]
            if (bx1 - bx0) >= min_w and (by1 - by0) >= min_h:
                cajas.append((bx0, by0, bx1, by1))
    return cajas


def ordenar_filas(cajas, tol_y=60):
    cajas_ord = sorted(cajas, key=lambda b: b[1])
    filas = []
    for c in cajas_ord:
        if not filas or abs(c[1] - filas[-1][0][1]) > tol_y:
            filas.append([c])
        else:
            filas[-1].append(c)
    out = []
    for f in filas:
        out.extend(sorted(f, key=lambda b: b[0]))
    return out


def reescalar_alta_calidad(sprite_rgba, ancho_dest, alto_dest, estirar=False, alinear_abajo=False):
    """Reescala con LANCZOS + umbral binario de alfa (alpha < 128 -> 0, >= 128 -> 255) sin halos."""
    bb = sprite_rgba.getbbox()
    if bb:
        sprite_rgba = sprite_rgba.crop(bb)

    if estirar:
        redim = sprite_rgba.resize((ancho_dest, alto_dest), Image.Resampling.LANCZOS)
    else:
        sw, sh = sprite_rgba.size
        escala = min(ancho_dest / float(sw), alto_dest / float(sh))
        nw = max(1, int(round(sw * escala)))
        nh = max(1, int(round(sh * escala)))
        redim_sub = sprite_rgba.resize((nw, nh), Image.Resampling.LANCZOS)
        redim = Image.new("RGBA", (ancho_dest, alto_dest), (0, 0, 0, 0))
        ox = (ancho_dest - nw) // 2
        oy = (alto_dest - nh) if alinear_abajo else ((alto_dest - nh) // 2)
        redim.paste(redim_sub, (ox, oy), redim_sub)

    # Umbral limpio en canal alfa para cero halos oscuros
    px = redim.load()
    rw, rh = redim.size
    for y in range(rh):
        for x in range(rw):
            r, g, b, a = px[x, y]
            if a < 128:
                px[x, y] = (0, 0, 0, 0)
            else:
                px[x, y] = (r, g, b, 255)
    return redim


def importar_portada(ruta):
    img = Image.open(ruta)
    limpia = quitar_fondo_exterior(img, tol=16)
    bb = limpia.getbbox()
    placa = limpia.crop(bb)

    # Logo grande y nitido para pantalla superior (256x122 px, sin caja de texto debajo)
    reescalar_alta_calidad(placa, 256, 122).save("gfx/menu/cabecera_logo.png")
    # Banner oficial HOME Menu (256x128)
    reescalar_alta_calidad(placa, 256, 128).save("gfx/sistema/banner.png")
    print(f"[1. Portada] cabecera_logo.png (256x122) y banner.png (256x128) | bbox={bb}")


def importar_iconos_menu_y_arcade(ruta):
    img = Image.open(ruta)
    w, h = img.size
    limpia = quitar_fondo_exterior(img, tol=16)

    # 8 iconos principales (entre y=8% y y=66%)
    cajas_menu = detectar_componentes(
        limpia, 0, int(h * 0.08), w, int(h * 0.66),
        min_w=int(w * 0.08), min_h=int(h * 0.14), paso=2
    )
    cajas_menu = ordenar_filas(cajas_menu, tol_y=int(h * 0.10))
    assert len(cajas_menu) == 8, f"Esperados 8 iconos menu, hallados {len(cajas_menu)}: {cajas_menu}"

    dest_menu = [
        "gfx/menu/modo_pass_and_play.png",
        "gfx/menu/modo_bot.png",
        "gfx/menu/modo_entrenador.png",
        "gfx/menu/modo_puzzles.png",
        "gfx/menu/modo_arcade.png",
        "gfx/menu/modo_online.png",
        "gfx/menu/modo_logros.png",
        "gfx/menu/modo_ajustes.png",
    ]
    for caja, dest in zip(cajas_menu, dest_menu):
        rec = quitar_fondo_exterior(img.crop(caja), tol=16)
        reescalar_alta_calidad(rec, 48, 48).save(dest)

    # 5 iconos Arcade en fila inferior (entre y=74% y y=94%)
    cajas_ar = detectar_componentes(
        limpia, 0, int(h * 0.74), w, int(h * 0.94),
        min_w=int(w * 0.06), min_h=int(h * 0.10), paso=2
    )
    cajas_ar = sorted(cajas_ar, key=lambda b: b[0])
    assert len(cajas_ar) == 5, f"Esperados 5 iconos arcade, hallados {len(cajas_ar)}: {cajas_ar}"

    dest_ar = [
        "gfx/mutadores/mutador_rey_colina.png",
        "gfx/mutadores/extra_horda.png",
        "gfx/mutadores/mutador_niebla_guerra.png",
        "gfx/mutadores/mutador_bomba.png",
        "gfx/mutadores/mutador_escopeta.png",
    ]
    for caja, dest in zip(cajas_ar, dest_ar):
        rec = quitar_fondo_exterior(img.crop(caja), tol=16)
        reescalar_alta_calidad(rec, 48, 48).save(dest)

    print(f"[2. Iconos] 8 iconos menu (48x48) + 5 iconos arcade (48x48) importados.")


def importar_retratos_3x3(ruta):
    img = Image.open(ruta)
    w, h = img.size
    limpia = quitar_fondo_exterior(img, tol=14)
    cajas = detectar_componentes(limpia, 0, 0, w, h, min_w=int(w * 0.08), min_h=int(h * 0.14), paso=2)
    cajas = ordenar_filas(cajas, tol_y=int(h * 0.12))
    assert len(cajas) == 9, f"Esperados 9 retratos 3x3, hallados {len(cajas)}: {cajas}"

    # Orden exacto 3x3:
    # Fila 1: Aprendiz Verde, Capitan Veloz, Mago Tactico
    # Fila 2: Estratega Real, Rey Veterano, Tu Fantasma
    # Fila 3: Buho Nocturno, Cofre Bloqueado, Maestro/Entrenador
    destinos = [
        "gfx/personajes/rival_elo_1.png",
        "gfx/personajes/rival_elo_2.png",
        "gfx/personajes/rival_elo_3.png",
        "gfx/personajes/rival_elo_4.png",
        "gfx/personajes/rival_elo_5.png",
        "gfx/personajes/rival_fantasma.png",
        "gfx/personajes/rival_nocturno.png",
        "gfx/personajes/rival_bloqueado.png",
        "gfx/personajes/entrenador_celebrando.png",
    ]
    for caja, dest in zip(cajas, destinos):
        rec = quitar_fondo_exterior(img.crop(caja), tol=14)
        reescalar_alta_calidad(rec, 48, 48).save(dest)

    print(f"[3. Retratos 3x3] 9 retratos (48x48) importados y mapeados 1 a 1.")


def importar_piezas_2x6(ruta):
    img = Image.open(ruta)
    w, h = img.size
    limpia = quitar_fondo_exterior(img, tol=14)

    # 2 filas x 6 columnas: Rey, Dama, Torre, Alfil, Caballo, Peon (Blancas arriba, Negras abajo)
    cajas = detectar_componentes(limpia, 0, 0, w, h, min_w=int(w * 0.03), min_h=int(h * 0.08), paso=2)
    cajas = ordenar_filas(cajas, tol_y=int(h * 0.15))
    assert len(cajas) == 12, f"Esperadas 12 piezas 2x6, halladas {len(cajas)}: {cajas}"

    # Mapeo exacto desde orden hoja (Rey, Dama, Torre, Alfil, Caballo, Peon) -> archivos de gfx/piezas.t3s
    destinos = [
        "gfx/piezas_alternativas/rey_blanco_alt.png",
        "gfx/piezas_alternativas/dama_blanca_alt.png",
        "gfx/piezas/torre_blanca.png",
        "gfx/piezas_alternativas/alfil_blanco_alt.png",
        "gfx/piezas/caballo_blanco.png",
        "gfx/piezas/peon_blanco.png",
        "gfx/piezas_alternativas/rey_negro_alt.png",
        "gfx/piezas_alternativas/dama_negra_alt.png",
        "gfx/piezas/torre_negra.png",
        "gfx/piezas_alternativas/alfil_negro_alt.png",
        "gfx/piezas/caballo_negro.png",
        "gfx/piezas/peon_negro.png",
    ]
    for caja, dest in zip(cajas, destinos):
        rec = quitar_fondo_exterior(img.crop(caja), tol=14)
        # 32x32 alineado a la base para que todas las piezas asienten perfecto en la casilla
        reescalar_alta_calidad(rec, 32, 32, estirar=False, alinear_abajo=True).save(dest)

    print(f"[4. Piezas 2x6] 12 piezas (32x32) mapeadas al orden exacto de gfx/piezas.t3s.")


def importar_ui_nineslice(ruta):
    img = Image.open(ruta)
    w, h = img.size
    limpia = quitar_fondo_exterior(img, tol=16)

    # Cuadricula 9-slice OSCURA abajo a la derecha (x > 76%, y > 60%) -> panel elegante oscuro con borde dorado
    cajas_9 = detectar_componentes(
        limpia, int(w * 0.76), int(h * 0.60), w, h,
        min_w=int(w * 0.025), min_h=int(h * 0.045), paso=1
    )
    cajas_9 = ordenar_filas(cajas_9, tol_y=int(h * 0.05))
    assert len(cajas_9) == 9, f"Esperados 9 bloques 9-slice oscuros, hallados {len(cajas_9)}: {cajas_9}"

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
        rec = img.crop(caja).convert("RGBA")
        reescalar_alta_calidad(rec, 16, 16, estirar=True).save(dest)

    print(f"[5. UI 9-Slice] 9 bloques oscuros con borde dorado (16x16) importados en gfx/ui_hud/.")


def importar_cosmeticos_3x3(ruta):
    img = Image.open(ruta)
    w, h = img.size
    limpia = quitar_fondo_exterior(img, tol=16)

    cajas = detectar_componentes(limpia, 0, 0, w, h, min_w=int(w * 0.08), min_h=int(h * 0.14), paso=2)
    cajas = ordenar_filas(cajas, tol_y=int(h * 0.12))
    assert len(cajas) == 9, f"Esperados 9 cuadros cosmeticos, hallados {len(cajas)}: {cajas}"

    # Guardar los 8 accesorios (saltando [0] Ninguno) en gfx/cosmeticos/extra_*.png para referencia
    out_dir = Path("gfx/cosmeticos/tarjetas")
    out_dir.mkdir(parents=True, exist_ok=True)
    nombres = ["ninguno", "sombrero", "corona", "gafas", "banda", "lazo", "collar", "aura", "insignia"]
    for caja, nom in zip(cajas, nombres):
        rec = quitar_fondo_exterior(img.crop(caja), tol=16)
        reescalar_alta_calidad(rec, 32, 32).save(out_dir / f"{nom}.png")
    print(f"[6. Cosmeticos 3x3] 9 tarjetas (32x32) respaldadas en gfx/cosmeticos/tarjetas/.")


def main():
    rutas = respaldar_hojas()
    importar_portada(rutas["portada_logo.jpg"])
    importar_iconos_menu_y_arcade(rutas["iconos_menu.jpg"])
    importar_retratos_3x3(rutas["retratos_3x3.jpg"])
    importar_piezas_2x6(rutas["piezas_2x6.jpg"])
    importar_ui_nineslice(rutas["ui_paneles.jpg"])
    importar_cosmeticos_3x3(rutas["cosmeticos_3x3.jpg"])
    print("IMPORTACION COMPLETA: todas las hojas procesadas sin perdida de calidad.")


if __name__ == "__main__":
    main()
