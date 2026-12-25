"""Genera portada, iconos de menu, banner.png (256x128) e icon.png (48x48)
100% originales en pixel art de ajedrez (madera + oro, cero referencias con copyright).
"""
from PIL import Image, ImageDraw
import os

# Paleta madera y oro calida consistente con el resto del juego
OUTLINE    = (36, 20, 12, 255)
WOOD_DARK  = (88, 52, 28, 255)
WOOD_MID   = (136, 86, 46, 255)
WOOD_LIGHT = (182, 126, 72, 255)
WOOD_HI    = (216, 164, 104, 255)
GOLD_DARK  = (176, 120, 32, 255)
GOLD_MID   = (232, 182, 62, 255)
GOLD_HI    = (255, 228, 128, 255)
IVORY      = (244, 232, 206, 255)
IVORY_SHAD = (196, 174, 140, 255)
EBONY      = (62, 42, 32, 255)
EBONY_HI   = (104, 74, 56, 255)
FELT_DARK  = (28, 36, 48, 255)
BLUE_GLOBE = (58, 134, 198, 255)
GREEN_LAND = (82, 178, 96, 255)
CRIMSON    = (186, 52, 52, 255)
STEEL      = (168, 178, 192, 255)
STEEL_DARK = (96, 106, 120, 255)

def draw_crown(draw, cx, cy, scale=1):
    s = scale
    # Base
    draw.rectangle([cx - 12*s, cy + 2*s, cx + 12*s, cy + 7*s], fill=GOLD_MID, outline=OUTLINE)
    draw.rectangle([cx - 10*s, cy + 4*s, cx + 10*s, cy + 5*s], fill=GOLD_DARK)
    # 3 spikes
    pts = [
        (cx - 12*s, cy + 2*s), (cx - 14*s, cy - 7*s), (cx - 6*s, cy - 1*s),
        (cx, cy - 11*s), (cx + 6*s, cy - 1*s), (cx + 14*s, cy - 7*s), (cx + 12*s, cy + 2*s)
    ]
    draw.polygon(pts, fill=GOLD_MID, outline=OUTLINE)
    # Jewels / pearls
    for px, py in [(cx - 14*s, cy - 8*s), (cx, cy - 12*s), (cx + 14*s, cy - 8*s)]:
        draw.ellipse([px - 2*s, py - 2*s, px + 2*s, py + 2*s], fill=GOLD_HI, outline=OUTLINE)
    draw.rectangle([cx - 2*s, cy - 1*s, cx + 2*s, cy + 2*s], fill=CRIMSON)

def draw_knight(draw, cx, cy, scale=1, flip=False, fill=GOLD_MID, hi=GOLD_HI):
    s = scale
    dir_x = -1 if flip else 1
    def pt(dx, dy):
        return (cx + dir_x * dx * s, cy + dy * s)
    # Pedestal
    draw.rectangle([cx - 10*s, cy + 12*s, cx + 10*s, cy + 16*s], fill=GOLD_DARK, outline=OUTLINE)
    draw.rectangle([cx - 8*s, cy + 9*s, cx + 8*s, cy + 12*s], fill=fill, outline=OUTLINE)
    # Silhouette of horse head facing right (or left if flip)
    poly = [
        pt(-6, 9), pt(-7, 2), pt(-5, -6), pt(-2, -12), pt(1, -15),
        pt(3, -12), pt(7, -8), pt(10, -3), pt(8, 0), pt(3, -1),
        pt(2, 3), pt(6, 9)
    ]
    draw.polygon(poly, fill=fill, outline=OUTLINE)
    # Mane highlight
    draw.line([pt(-4, -5), pt(-2, -10), pt(1, -12)], fill=hi, width=max(1, int(s)))
    # Eye
    ex, ey = pt(3, -7)
    draw.rectangle([ex - s, ey - s, ex + s, ey + s], fill=OUTLINE)

def draw_rook(draw, cx, cy, scale=1, fill=IVORY, shad=IVORY_SHAD):
    s = scale
    draw.rectangle([cx - 9*s, cy + 11*s, cx + 9*s, cy + 15*s], fill=shad, outline=OUTLINE)
    draw.rectangle([cx - 6*s, cy - 4*s, cx + 6*s, cy + 11*s], fill=fill, outline=OUTLINE)
    draw.rectangle([cx - 8*s, cy - 10*s, cx + 8*s, cy - 4*s], fill=fill, outline=OUTLINE)
    # Battlements
    for bx in (-8, -2, 4):
        draw.rectangle([cx + bx*s, cy - 14*s, cx + (bx+4)*s, cy - 10*s], fill=fill, outline=OUTLINE)

def draw_shield(draw, cx, cy, scale=1):
    s = scale
    pts = [
        (cx - 8*s, cy - 9*s), (cx + 8*s, cy - 9*s),
        (cx + 8*s, cy + 1*s), (cx, cy + 10*s), (cx - 8*s, cy + 1*s)
    ]
    draw.polygon(pts, fill=WOOD_DARK, outline=OUTLINE)
    inner = [
        (cx - 6*s, cy - 7*s), (cx + 6*s, cy - 7*s),
        (cx + 6*s, cy), (cx, cy + 7*s), (cx - 6*s, cy)
    ]
    draw.polygon(inner, fill=GOLD_MID, outline=GOLD_DARK)
    # Mini 2x2 chess check inside shield
    draw.rectangle([cx - 4*s, cy - 5*s, cx, cy - 1*s], fill=WOOD_DARK)
    draw.rectangle([cx, cy - 1*s, cx + 4*s, cy + 3*s], fill=WOOD_DARK)

def make_cabecera_logo():
    # 200x96 RGBA, exterior 100% transparente (alpha = 0)
    img = Image.new("RGBA", (200, 96), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)

    # Placa de madera heráldica central (deja espacio arriba para la corona)
    d.rounded_rectangle([8, 22, 191, 88], radius=8, fill=WOOD_MID, outline=OUTLINE, width=2)
    d.rounded_rectangle([12, 26, 187, 84], radius=6, fill=WOOD_DARK, outline=GOLD_DARK, width=2)
    # Vetas sutiles
    for y in range(32, 82, 8):
        d.line([(16, y), (183, y)], fill=(74, 42, 22, 255), width=1)
    # Remaches dorados en esquinas (puros rombos geometricos)
    for rx, ry in [(18, 32), (181, 32), (18, 78), (181, 78)]:
        d.polygon([(rx, ry-4), (rx+4, ry), (rx, ry+4), (rx-4, ry)], fill=GOLD_MID, outline=OUTLINE)

    # Emblema central de escudo + 2 caballos heráldicos + corona superior
    draw_shield(d, 100, 56, scale=1.6)
    draw_knight(d, 58, 56, scale=1.35, flip=False, fill=GOLD_MID, hi=GOLD_HI)
    draw_knight(d, 142, 56, scale=1.35, flip=True, fill=GOLD_MID, hi=GOLD_HI)
    draw_crown(d, 100, 16, scale=1.15)

    # Adornos laterales de torre pequena a ambos extremos (motivo 100% ajedrez)
    draw_rook(d, 28, 57, scale=0.75, fill=IVORY, shad=IVORY_SHAD)
    draw_rook(d, 172, 57, scale=0.75, fill=EBONY_HI, shad=EBONY)

    img.save("gfx/menu/cabecera_logo.png")

def make_fondo_madera_tile():
    # 64x64 tileable parquet de madera calida (sin Trifuerzas ni ladrillos)
    img = Image.new("RGBA", (64, 64), WOOD_MID)
    d = ImageDraw.Draw(img)
    # 4 paneles de madera 32x32 alternando veta horizontal y vertical
    for py in (0, 32):
        for px in (0, 32):
            claro = ((px + py) // 32) % 2 == 0
            base = (144, 92, 50, 255) if claro else (122, 76, 40, 255)
            veta = (128, 80, 42, 255) if claro else (106, 64, 32, 255)
            d.rectangle([px, py, px + 31, py + 31], fill=base, outline=(84, 50, 26, 255))
            if claro:
                for i in range(4, 30, 5):
                    d.line([(px + 2, py + i), (px + 29, py + i)], fill=veta, width=1)
            else:
                for i in range(4, 30, 5):
                    d.line([(px + i, py + 2), (px + i, py + 29)], fill=veta, width=1)
            # Rombo sutil central
            cx, cy = px + 16, py + 16
            d.polygon([(cx, cy-4), (cx+4, cy), (cx, cy+4), (cx-4, cy)], fill=(158, 104, 58, 255))
    img.save("gfx/menu/fondo_madera_tile.png")

def base_mode_icon():
    img = Image.new("RGBA", (32, 32), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    d.rounded_rectangle([1, 1, 30, 30], radius=4, fill=WOOD_DARK, outline=OUTLINE, width=1)
    d.rounded_rectangle([3, 3, 28, 28], radius=3, fill=FELT_DARK, outline=GOLD_DARK, width=1)
    return img, d

def make_mode_icons():
    # 1. Pass & Play: dos peones/reyes enfrentados (blanco y negro)
    img, d = base_mode_icon()
    d.ellipse([7, 8, 13, 14], fill=IVORY, outline=OUTLINE)
    d.polygon([(6, 24), (10, 14), (14, 24)], fill=IVORY, outline=OUTLINE)
    d.ellipse([18, 8, 24, 14], fill=EBONY_HI, outline=OUTLINE)
    d.polygon([(17, 24), (21, 14), (25, 24)], fill=EBONY_HI, outline=OUTLINE)
    img.save("gfx/menu/modo_pass_and_play.png")

    # 2. Vs. Bot: robot clasico generico + peon
    img, d = base_mode_icon()
    d.line([(16, 6), (16, 10)], fill=GOLD_MID, width=2)
    d.ellipse([14, 5, 18, 8], fill=GOLD_HI, outline=OUTLINE)
    d.rounded_rectangle([8, 10, 24, 22], radius=3, fill=STEEL, outline=OUTLINE)
    d.rectangle([11, 13, 14, 16], fill=GOLD_HI)
    d.rectangle([18, 13, 21, 16], fill=GOLD_HI)
    d.rectangle([11, 19, 21, 20], fill=STEEL_DARK)
    d.rectangle([10, 23, 22, 26], fill=STEEL_DARK, outline=OUTLINE)
    img.save("gfx/menu/modo_bot.png")

    # 3. Entrenador: libro abierto de ajedrez (sin bloque ?)
    img, d = base_mode_icon()
    d.rectangle([6, 9, 16, 23], fill=IVORY, outline=OUTLINE)
    d.rectangle([16, 9, 26, 23], fill=IVORY_SHAD, outline=OUTLINE)
    d.line([(16, 9), (16, 24)], fill=WOOD_DARK, width=2)
    for y in (13, 16, 19):
        d.line([(8, y), (14, y)], fill=WOOD_MID, width=1)
        d.line([(18, y), (24, y)], fill=WOOD_MID, width=1)
    d.rectangle([15, 22, 17, 26], fill=CRIMSON)
    img.save("gfx/menu/modo_entrenador.png")

    # 4. Puzzles (Racha Tactica): mini tablero 4x4 + caballo dorado
    img, d = base_mode_icon()
    for r in range(4):
        for c in range(4):
            col = WOOD_LIGHT if (r + c) % 2 == 0 else WOOD_DARK
            d.rectangle([6 + c*5, 6 + r*5, 10 + c*5, 10 + r*5], fill=col)
    draw_knight(d, 16, 16, scale=0.65, fill=GOLD_MID, hi=GOLD_HI)
    img.save("gfx/menu/modo_puzzles.png")

    # 5. Arcade: corona + rayo tactico dorado
    img, d = base_mode_icon()
    draw_crown(d, 16, 12, scale=0.65)
    d.polygon([(17, 17), (12, 22), (16, 22), (14, 27), (21, 20), (17, 20)], fill=GOLD_HI, outline=OUTLINE)
    img.save("gfx/menu/modo_arcade.png")

    # 6. Online / Conectividad: globo terraqueo limpio + ondas wireless (sin tuberias)
    img, d = base_mode_icon()
    d.ellipse([7, 9, 23, 25], fill=BLUE_GLOBE, outline=OUTLINE)
    d.ellipse([10, 12, 16, 18], fill=GREEN_LAND)
    d.ellipse([16, 16, 21, 22], fill=GREEN_LAND)
    d.arc([16, 4, 28, 16], 270, 360, fill=GOLD_HI, width=2)
    d.arc([19, 7, 25, 13], 270, 360, fill=GOLD_MID, width=2)
    img.save("gfx/menu/modo_online.png")

    # 7. Personalizar / Logros: copa dorada limpia + escudo
    img, d = base_mode_icon()
    d.polygon([(10, 8), (22, 8), (20, 18), (12, 18)], fill=GOLD_MID, outline=OUTLINE)
    d.rectangle([14, 18, 18, 22], fill=GOLD_DARK, outline=OUTLINE)
    d.rectangle([10, 22, 22, 25], fill=GOLD_MID, outline=OUTLINE)
    d.arc([7, 9, 12, 16], 90, 270, fill=GOLD_HI, width=1)
    d.arc([20, 9, 25, 16], 270, 90, fill=GOLD_HI, width=1)
    img.save("gfx/menu/modo_logros.png")

    # 8. Ajustes: engranaje metalico limpio (sin bloque ?)
    img, d = base_mode_icon()
    for dx, dy in [(0,-8),(0,8),(-8,0),(8,0),(-6,-6),(6,-6),(-6,6),(6,6)]:
        d.rectangle([16+dx-2, 16+dy-2, 16+dx+2, 16+dy+2], fill=GOLD_MID, outline=OUTLINE)
    d.ellipse([10, 10, 22, 22], fill=STEEL, outline=OUTLINE)
    d.ellipse([13, 13, 19, 19], fill=FELT_DARK, outline=OUTLINE)
    img.save("gfx/menu/modo_ajustes.png")

def make_banner():
    # 256x128 RGBA para bannertool (.cia)
    img = Image.new("RGBA", (256, 128), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)

    # Fondo de placa de madera elegante
    d.rounded_rectangle([6, 6, 249, 121], radius=12, fill=WOOD_MID, outline=OUTLINE, width=3)
    d.rounded_rectangle([12, 12, 243, 115], radius=8, fill=WOOD_DARK, outline=GOLD_MID, width=2)

    # Franja inferior de tablero de ajedrez en perspectiva limpia
    for c in range(12):
        col = WOOD_HI if c % 2 == 0 else EBONY
        d.rectangle([24 + c*17, 90, 40 + c*17, 106], fill=col, outline=OUTLINE)

    # Motivos 100% originales: Corona central + Caballo izquierdo + Torre derecha + Escudo
    draw_shield(d, 128, 60, scale=2.2)
    draw_crown(d, 128, 26, scale=1.5)
    draw_knight(d, 68, 64, scale=2.0, flip=False, fill=IVORY, hi=GOLD_HI)
    draw_knight(d, 188, 64, scale=2.0, flip=True, fill=GOLD_MID, hi=GOLD_HI)
    draw_rook(d, 34, 68, scale=1.1, fill=IVORY, shad=IVORY_SHAD)
    draw_rook(d, 222, 68, scale=1.1, fill=EBONY_HI, shad=EBONY)

    img.save("gfx/sistema/banner.png")

def make_icon():
    # 48x48 RGBA para Homebrew Launcher (.3dsx) y HOME Menu (.cia)
    img = Image.new("RGBA", (48, 48), WOOD_DARK)
    d = ImageDraw.Draw(img)

    # Fondo mini tablero 4x4 en madera
    for r in range(4):
        for c in range(4):
            col = WOOD_LIGHT if (r + c) % 2 == 0 else WOOD_DARK
            d.rectangle([4 + c*10, 4 + r*10, 13 + c*10, 13 + r*10], fill=col)

    # Marco dorado limpio
    d.rectangle([0, 0, 47, 47], outline=OUTLINE, width=2)
    d.rectangle([2, 2, 45, 45], outline=GOLD_MID, width=2)

    # Caballo dorado central con pequena corona arriba (100% original)
    draw_knight(d, 24, 26, scale=1.15, flip=False, fill=GOLD_MID, hi=GOLD_HI)
    draw_crown(d, 24, 9, scale=0.55)

    img.save("icon.png")

if __name__ == "__main__":
    os.makedirs("gfx/menu", exist_ok=True)
    os.makedirs("gfx/sistema", exist_ok=True)
    make_cabecera_logo()
    make_fondo_madera_tile()
    make_mode_icons()
    make_banner()
    make_icon()
    print("Portada, 8 iconos de menu, banner.png (256x128) e icon.png (48x48) generados 100% originales.")
