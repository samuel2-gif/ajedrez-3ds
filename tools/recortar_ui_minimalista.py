#!/usr/bin/env python3
"""Recorta las texturas generadas por el motor de imagenes (fondo minimalista,
9-slice oscuro elegante y los 5 iconos Arcade) usando Pillow NEAREST y limpieza de alfa.
"""
import shutil
from pathlib import Path
from PIL import Image

from recortar_sprites import (
    BACKUP_DIR,
    detectar_componentes,
    encajar_nearest,
    ordenar_en_filas,
    quitar_fondo_exterior_rgba,
)

SRC_UI = Path(r"C:/Users/jsama/.gemini/antigravity/brain/fe6b4ec0-f8e5-40e9-a215-0afce858362b/gen_ui_minimalista_1798177889910.jpg")
SRC_ARCADE = Path(r"C:/Users/jsama/.gemini/antigravity/brain/fe6b4ec0-f8e5-40e9-a215-0afce858362b/gen_iconos_arcade_1798177893521.jpg")


def main():
    BACKUP_DIR.mkdir(parents=True, exist_ok=True)
    dst_ui = BACKUP_DIR / "gen_ui_minimalista.jpg"
    dst_ar = BACKUP_DIR / "gen_iconos_arcade.jpg"
    if SRC_UI.is_file():
        shutil.copy2(SRC_UI, dst_ui)
    if SRC_ARCADE.is_file():
        shutil.copy2(SRC_ARCADE, dst_ar)

    # 1. Fondo tileable minimalista (mitad izquierda) + 9-Slice oscuro elegante (mitad derecha)
    img_ui = Image.open(dst_ui)
    w, h = img_ui.size
    limpia_ui = quitar_fondo_exterior_rgba(img_ui, tol=14, limpiar_halo=False)

    # Mitad izquierda -> fondo_madera_tile.png (64x64 NEAREST, recortando 2px de borde para empalme limpio)
    cajas_izq = detectar_componentes(limpia_ui, 0, 0, int(w * 0.45), h, min_w=int(w * 0.15), min_h=int(h * 0.25), paso=2)
    assert len(cajas_izq) == 1, f"Se esperaba 1 fondo tileable, detectados: {cajas_izq}"
    bx0, by0, bx1, by1 = cajas_izq[0]
    tile = img_ui.crop((bx0 + 2, by0 + 2, bx1 - 2, by1 - 2)).convert("RGBA")
    tile.resize((64, 64), Image.NEAREST).save("gfx/menu/fondo_madera_tile.png")
    print(f"[Fondo minimalista] gfx/menu/fondo_madera_tile.png (64x64) | bbox={cajas_izq[0]}")

    # Mitad derecha -> 9 bloques nine-slice (16x16 NEAREST)
    cajas_9 = detectar_componentes(limpia_ui, int(w * 0.45), 0, w, h, min_w=int(w * 0.06), min_h=int(h * 0.10), paso=2)
    cajas_9 = ordenar_en_filas(cajas_9, tolerancia_y=int(h * 0.10))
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
        bloque = img_ui.crop(caja).convert("RGBA")
        encajar_nearest(bloque, 16, 16, estirar=True).save(dest)
    print(f"[Panel 9-Slice elegante] 9 bloques (16x16) recortados en gfx/ui_hud/panel_*.png")

    # 2. Los 5 iconos Arcade nitidos (28x28 NEAREST, fondo alpha=0 limpio)
    img_ar = Image.open(dst_ar)
    aw, ah = img_ar.size
    limpia_ar = quitar_fondo_exterior_rgba(img_ar, tol=16, limpiar_halo=True)
    cajas_ar = detectar_componentes(limpia_ar, 0, 0, aw, ah, min_w=int(aw * 0.08), min_h=int(ah * 0.12), paso=2)
    cajas_ar = sorted(cajas_ar, key=lambda b: b[0])
    assert len(cajas_ar) == 5, f"Se esperaban 5 iconos Arcade, detectados: {len(cajas_ar)} -> {cajas_ar}"

    destinos_ar = [
        "gfx/mutadores/mutador_rey_colina.png",
        "gfx/mutadores/extra_horda.png",
        "gfx/mutadores/mutador_niebla_guerra.png",
        "gfx/mutadores/mutador_bomba.png",
        "gfx/mutadores/mutador_escopeta.png",
    ]
    for caja, dest in zip(cajas_ar, destinos_ar):
        rec = quitar_fondo_exterior_rgba(img_ar.crop(caja), tol=16, limpiar_halo=True)
        encajar_nearest(rec, 28, 28, estirar=False).save(dest)
    print(f"[Iconos Arcade] 5 iconos (28x28) recortados en gfx/mutadores/")


if __name__ == "__main__":
    main()
