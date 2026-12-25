#!/usr/bin/env python3
"""Recorta los 12 controles dedicados de UI 16-bit generados por el motor de imagenes
(botones verde/oscuro/dorado/bloqueado, pestanas activa/inactiva, barra de progreso
y botones cuadrados -, +, <, >) hacia gfx/ui_hud/ usando flood-fill exterior y LANCZOS.
"""
import shutil
from pathlib import Path
from PIL import Image

from importar_assets_finales import (
    BACKUP_DIR,
    detectar_componentes,
    ordenar_filas,
    quitar_fondo_exterior,
    reescalar_alta_calidad,
)

SRC = Path(r"C:/Users/jsama/.gemini/antigravity/brain/fe6b4ec0-f8e5-40e9-a215-0afce858362b/chess_ui_controls_spritesheet_v2_1798180555721.jpg")


def main():
    BACKUP_DIR.mkdir(parents=True, exist_ok=True)
    dst = BACKUP_DIR / "ui_controles_16bit.jpg"
    if SRC.is_file():
        shutil.copy2(SRC, dst)

    img = Image.open(dst)
    w, h = img.size
    limpia = quitar_fondo_exterior(img, tol=16)

    cajas = detectar_componentes(limpia, 0, 0, w, h, min_w=int(w * 0.04), min_h=int(h * 0.04), paso=2)
    cajas = ordenar_filas(cajas, tol_y=int(h * 0.12))
    assert len(cajas) == 12, f"Esperados 12 controles UI (3x4), hallados {len(cajas)}: {cajas}"

    especs = [
        ("gfx/ui_hud/ui_boton_verde.png",       128, 28, True),
        ("gfx/ui_hud/ui_boton_oscuro.png",      128, 28, True),
        ("gfx/ui_hud/ui_boton_activo.png",      128, 28, True),
        ("gfx/ui_hud/ui_boton_bloqueado.png",   128, 28, True),
        ("gfx/ui_hud/ui_pestana_activa.png",     64, 24, True),
        ("gfx/ui_hud/ui_pestana_inactiva.png",   64, 24, True),
        ("gfx/ui_hud/ui_barra_riel.png",        128, 18, True),
        ("gfx/ui_hud/ui_barra_relleno.png",     128, 14, True),
        ("gfx/ui_hud/ui_ctrl_menos.png",         26, 26, False),
        ("gfx/ui_hud/ui_ctrl_mas.png",           26, 26, False),
        ("gfx/ui_hud/ui_ctrl_izq.png",           26, 26, False),
        ("gfx/ui_hud/ui_ctrl_der.png",           26, 26, False),
    ]

    for caja, (dest, tw, th, estirar) in zip(cajas, especs):
        rec = quitar_fondo_exterior(img.crop(caja), tol=16)
        reescalar_alta_calidad(rec, tw, th, estirar=estirar).save(dest)
        print(f"  OK {dest} ({tw}x{th})")

    print("12 texturas dedicadas de controles UI 16-bit importadas en gfx/ui_hud/.")


if __name__ == "__main__":
    main()
