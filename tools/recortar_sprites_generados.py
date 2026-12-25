#!/usr/bin/env python3
"""Recorte programatico de sprites generados con motor de imagenes (Pillow NEAREST).

- Respalda las hojas generadas en gfx/backup_hojas/ (fuera de romfs/).
- Elimina fondo magenta (#FF00FF) o blanco exterior mediante flood-fill + limpieza de
  halo cromatica (alpha binario limpio 0/255, cero halos rosas o blancos).
- Recorta por componentes conectados y escala estrictamente con Image.NEAREST.
"""
from collections import deque
import shutil
from pathlib import Path
from PIL import Image, ImageDraw

BACKUP_DIR = Path("gfx/backup_hojas")

HOJAS_GEN = {
    "gen_piezas_staunton.jpg":      r"C:/Users/jsama/.gemini/antigravity/brain/fe6b4ec0-f8e5-40e9-a215-0afce858362b/gen_piezas_staunton_1798176560231.jpg",
    "gen_icon_3ds.jpg":             r"C:/Users/jsama/.gemini/antigravity/brain/fe6b4ec0-f8e5-40e9-a215-0afce858362b/gen_icon_3ds_v2_1798176583323.jpg",
    "gen_portada_sin_texto.jpg":    r"C:/Users/jsama/.gemini/antigravity/brain/fe6b4ec0-f8e5-40e9-a215-0afce858362b/gen_portada_sin_texto_1798176555101.jpg",
    "gen_cosmeticos_mutadores.jpg": r"C:/Users/jsama/.gemini/antigravity/brain/fe6b4ec0-f8e5-40e9-a215-0afce858362b/gen_cosmeticos_mutadores_1798176585798.jpg",
}


def respaldar_hojas_gen():
    BACKUP_DIR.mkdir(parents=True, exist_ok=True)
    rutas = {}
    for nombre, origen in HOJAS_GEN.items():
        dest = BACKUP_DIR / nombre
        if Path(origen).is_file():
            shutil.copy2(origen, dest)
        if not dest.is_file():
            raise FileNotFoundError(f"Falta {nombre}")
        rutas[nombre] = dest
    return rutas


def es_magenta_fondo(r, g, b):
    # Detecta magenta #FF00FF y sus bordes comprimidos en JPEG
    return (r > 165 and b > 165 and g < min(r, b) - 70) or (r > 130 and b > 130 and g < 85 and abs(r - b) < 70)


def quitar_magenta_limpio(img):
    """Elimina fondo magenta por BFS desde los bordes + elimina halos rosas de 1-2 px."""
    rgba = img.convert("RGBA")
    w, h = rgba.size
    px = rgba.load()

    vis = bytearray(w * h)
    cola = deque()

    def encolar(x, y):
        idx = y * w + x
        if vis[idx]:
            return
        r, g, b, a = px[x, y]
        if a == 0 or es_magenta_fondo(r, g, b):
            vis[idx] = 1
            cola.append((x, y))

    for x in range(w):
        encolar(x, 0)
        encolar(x, h - 1)
    for y in range(h):
        encolar(0, y)
        encolar(w - 1, y)

    while cola:
        cx, cy = cola.popleft()
        px[cx, cy] = (0, 0, 0, 0)
        if cx > 0:     encolar(cx - 1, cy)
        if cx < w - 1: encolar(cx + 1, cy)
        if cy > 0:     encolar(cx, cy - 1)
        if cy < h - 1: encolar(cx, cy + 1)

    # 2 pasadas de limpieza de halo magenta en bordes adyacentes a alpha=0
    for _ in range(2):
        borrar = []
        for y in range(h):
            for x in range(w):
                r, g, b, a = px[x, y]
                if a == 0:
                    continue
                # Pixel con fuerte dominante rosa/magenta pegado a transparente
                if (r > 110 and b > 110 and g < min(r, b) - 35):
                    if ((x > 0 and px[x - 1, y][3] == 0) or
                        (x < w - 1 and px[x + 1, y][3] == 0) or
                        (y > 0 and px[x, y - 1][3] == 0) or
                        (y < h - 1 and px[x, y + 1][3] == 0)):
                        borrar.append((x, y))
        for x, y in borrar:
            px[x, y] = (0, 0, 0, 0)

    return rgba


def quitar_blanco_esquinas(img, tol=30):
    rgba = img.convert("RGBA")
    w, h = rgba.size
    px = rgba.load()
    vis = bytearray(w * h)
    cola = deque()

    def encolar(x, y):
        idx = y * w + x
        if vis[idx]:
            return
        r, g, b, a = px[x, y]
        if r >= 255 - tol and g >= 255 - tol and b >= 255 - tol:
            vis[idx] = 1
            cola.append((x, y))

    for x in range(w):
        encolar(x, 0)
        encolar(x, h - 1)
    for y in range(h):
        encolar(0, y)
        encolar(w - 1, y)

    while cola:
        cx, cy = cola.popleft()
        px[cx, cy] = (0, 0, 0, 0)
        if cx > 0:     encolar(cx - 1, cy)
        if cx < w - 1: encolar(cx + 1, cy)
        if cy > 0:     encolar(cx, cy - 1)
        if cy < h - 1: encolar(cx, cy + 1)

    return rgba


def encajar_nearest(sprite_rgba, ancho, alto, alineacion="centro", margen=1):
    bb = sprite_rgba.getbbox()
    if bb:
        sprite_rgba = sprite_rgba.crop(bb)
    sw, sh = sprite_rgba.size
    disp_w = max(1, ancho - margen * 2)
    disp_h = max(1, alto - margen * 2)
    escala = min(disp_w / float(sw), disp_h / float(sh))
    nw = max(1, int(round(sw * escala)))
    nh = max(1, int(round(sh * escala)))
    redim = sprite_rgba.resize((nw, nh), Image.NEAREST)
    lienzo = Image.new("RGBA", (ancho, alto), (0, 0, 0, 0))
    px = (ancho - nw) // 2
    if alineacion == "abajo":
        py = alto - margen - nh
    elif alineacion == "arriba":
        py = margen
    else:
        py = (alto - nh) // 2
    lienzo.paste(redim, (px, py), redim)
    return lienzo


def procesar_piezas_staunton(ruta):
    img = Image.open(ruta)
    limpia = quitar_magenta_limpio(img)
    w, h = limpia.size
    celda_w = w / 6.0
    celda_h = h / 2.0

    nombres = [
        [
            "gfx/piezas/peon_blanco.png",
            "gfx/piezas/torre_blanca.png",
            "gfx/piezas/caballo_blanco.png",
            "gfx/piezas/alfil_blanco.png",
            "gfx/piezas/dama_blanca.png",
            "gfx/piezas/rey_blanco.png",
        ],
        [
            "gfx/piezas/peon_negro.png",
            "gfx/piezas/torre_negra.png",
            "gfx/piezas/caballo_negro.png",
            "gfx/piezas/alfil_negro.png",
            "gfx/piezas/dama_negra.png",
            "gfx/piezas/rey_negro.png",
        ],
    ]

    for fila in range(2):
        for col in range(6):
            rec = limpia.crop((int(col * celda_w), int(fila * celda_h), int((col + 1) * celda_w), int((fila + 1) * celda_h)))
            # Piezas alineadas a la base inferior (28x28) para pisar firme sobre las casillas
            final = encajar_nearest(rec, 28, 28, alineacion="abajo", margen=1)
            final.save(nombres[fila][col])

    # Sincronizar piezas_alternativas con las nuevas Staunton limpias
    Path("gfx/piezas_alternativas").mkdir(parents=True, exist_ok=True)
    for src, dst in [
        ("gfx/piezas/rey_blanco.png",   "gfx/piezas_alternativas/rey_blanco_alt.png"),
        ("gfx/piezas/dama_blanca.png",  "gfx/piezas_alternativas/dama_blanca_alt.png"),
        ("gfx/piezas/alfil_blanco.png", "gfx/piezas_alternativas/alfil_blanco_alt.png"),
        ("gfx/piezas/rey_negro.png",    "gfx/piezas_alternativas/rey_negro_alt.png"),
        ("gfx/piezas/dama_negra.png",   "gfx/piezas_alternativas/dama_negra_alt.png"),
        ("gfx/piezas/alfil_negro.png",  "gfx/piezas_alternativas/alfil_negro_alt.png"),
    ]:
        if Path(src).is_file():
            shutil.copy2(src, dst)

    print("[Piezas Staunton] 12 piezas (28x28, alpha binario 0/255) recortadas con NEAREST.")
    return 12


def procesar_icon_3ds(ruta):
    img = Image.open(ruta)
    limpia = quitar_blanco_esquinas(img, tol=35)
    bb = limpia.getbbox()
    if bb:
        limpia = limpia.crop(bb)
    icono = limpia.resize((48, 48), Image.NEAREST)
    # Rellenar esquinas exteriores con madera oscura solida para el SMDH de 3DS
    fondo = Image.new("RGBA", (48, 48), (38, 22, 12, 255))
    fondo.paste(icono, (0, 0), icono)
    fondo.save("icon.png")
    print("[Icon 3DS] icon.png (48x48) generado con NEAREST.")
    return 1


def procesar_portada_sin_texto(ruta):
    img = Image.open(ruta)
    limpia = quitar_magenta_limpio(img)
    bb = limpia.getbbox()
    placa = limpia.crop(bb)

    encajar_nearest(placa, 200, 96, alineacion="centro", margen=1).save("gfx/menu/cabecera_logo.png")
    encajar_nearest(placa, 256, 128, alineacion="centro", margen=2).save("gfx/sistema/banner.png")
    print(f"[Portada sin texto] cabecera_logo.png (200x96) y banner.png (256x128) generados | bbox={bb}")
    return 2


def procesar_cosmeticos_y_mutadores(ruta):
    img = Image.open(ruta)
    limpia = quitar_magenta_limpio(img)
    w, h = limpia.size
    celda_w = w / 5.0
    celda_h = h / 2.0

    mapa = [
        # Fila 0: 5 accesorios de cabeza (alineados arriba en 28x28 para posarse sobre las piezas)
        (0, 0, "gfx/cosmeticos/cosmetico_gorra_roja.png",     "arriba"),
        (0, 1, "gfx/cosmeticos/cosmetico_corona.png",         "arriba"),
        (0, 2, "gfx/cosmeticos/cosmetico_gafas.png",          "arriba"),
        (0, 3, "gfx/cosmeticos/cosmetico_gorro_verde.png",    "arriba"),
        (0, 4, "gfx/cosmeticos/cosmetico_lazo.png",           "arriba"),
        # Fila 1: 3 accesorios + 2 mutadores (portal y escudo)
        (1, 0, "gfx/cosmeticos/cosmetico_casco.png",          "arriba"),
        (1, 1, "gfx/cosmeticos/cosmetico_estrella.png",       "arriba"),
        (1, 2, "gfx/cosmeticos/cosmetico_insignia_alada.png", "arriba"),
        (1, 3, "gfx/mutadores/mutador_teletransporte.png",    "centro"),
        (1, 4, "gfx/mutadores/mutador_escudo.png",            "centro"),
    ]

    for fila, col, dest, alin in mapa:
        rec = limpia.crop((int(col * celda_w), int(fila * celda_h), int((col + 1) * celda_w), int((fila + 1) * celda_h)))
        if alin == "arriba":
            # Accesorios de cabeza: 20x14 centrados en la parte superior del lienzo 28x28
            mini = encajar_nearest(rec, 20, 14, alineacion="centro", margen=0)
            lienzo = Image.new("RGBA", (28, 28), (0, 0, 0, 0))
            lienzo.paste(mini, (4, 1), mini)
            lienzo.save(dest)
        else:
            encajar_nearest(rec, 28, 28, alineacion="centro", margen=1).save(dest)

    print("[Cosmeticos + Mutadores] 8 accesorios + 2 mutadores (28x28, cero IP) recortados con NEAREST.")
    return 10


def generar_hoja_verificacion():
    grupos = [
        ("ICON", ["icon.png"]),
        ("BANNER", ["gfx/sistema/banner.png"]),
        ("LOGO", ["gfx/menu/cabecera_logo.png"]),
        ("PIEZAS", sorted(str(p) for p in Path("gfx/piezas").glob("*.png"))),
        ("COSMETICOS", sorted(str(p) for p in Path("gfx/cosmeticos").glob("*.png"))),
        ("MUTADORES", ["gfx/mutadores/mutador_teletransporte.png", "gfx/mutadores/mutador_escudo.png"]),
    ]
    sheet = Image.new("RGBA", (820, 480), (35, 42, 54, 255))
    d = ImageDraw.Draw(sheet)
    y = 10
    for titulo, paths in grupos:
        d.text((10, y), titulo, fill=(255, 224, 102, 255))
        x = 110
        row_h = 0
        for p in paths:
            im = Image.open(p).convert("RGBA")
            sc = 1 if im.width >= 128 else 2
            prev = im.resize((im.width * sc, im.height * sc), Image.NEAREST)
            sheet.paste(prev, (x, y), prev)
            x += prev.width + 6
            row_h = max(row_h, prev.height)
        y += max(row_h, 24) + 12
    out = Path(r"C:/Users/jsama/.gemini/antigravity/brain/fe6b4ec0-f8e5-40e9-a215-0afce858362b/scratch/verificacion_post_recorte.png")
    sheet.save(out)
    print("Hoja de verificacion guardada en:", out)


def main():
    rutas = respaldar_hojas_gen()
    total = 0
    total += procesar_piezas_staunton(rutas["gen_piezas_staunton.jpg"])
    total += procesar_icon_3ds(rutas["gen_icon_3ds.jpg"])
    total += procesar_portada_sin_texto(rutas["gen_portada_sin_texto.jpg"])
    total += procesar_cosmeticos_y_mutadores(rutas["gen_cosmeticos_mutadores.jpg"])
    generar_hoja_verificacion()
    print(f"TOTAL SPRITES REGENERADOS CON MOTOR DE IMAGENES: {total}")


if __name__ == "__main__":
    main()
