#!/usr/bin/env python3
"""
Generador de retratos 100% originales y genericos en pixel art (48x48 RGBA)
para gfx/personajes/ de Ajedrez 3DS (cero referencias a franquicias).

Dibuja cada retrato sobre un lienzo retro de 24x24 pixeles y lo escala 2x
con Image.NEAREST para mantener bordes nitidos y transparencia alfa limpia.
"""

from pathlib import Path
from PIL import Image, ImageDraw

CARPETA = Path(__file__).resolve().parent.parent / "gfx" / "personajes"


def crear_lienzo_24():
    return Image.new("RGBA", (24, 24), (0, 0, 0, 0))


def guardar_48(img24: Image.Image, nombre: str) -> None:
    CARPETA.mkdir(parents=True, exist_ok=True)
    img48 = img24.resize((48, 48), Image.NEAREST)
    img48.save(CARPETA / nombre)


def dibujar_medallon_base(draw: ImageDraw.ImageDraw, bg_color, borde_color=(214, 168, 86, 255)):
    # Fondo circular/octogonal calido con borde dorado (esquinas 100% transparentes)
    draw.rounded_rectangle([1, 1, 22, 22], radius=5, fill=bg_color, outline=borde_color, width=1)
    draw.rounded_rectangle([2, 2, 21, 21], radius=4, outline=(52, 34, 22, 255), width=1)


def dibujar_entrenador(celebrando: bool) -> Image.Image:
    im = crear_lienzo_24()
    d = ImageDraw.Draw(im)
    dibujar_medallon_base(d, (54, 42, 36, 255), (242, 198, 92, 255) if celebrando else (196, 152, 78, 255))

    # Toga/chaleco del maestro
    d.rectangle([6, 17, 17, 21], fill=(78, 52, 118, 255))
    d.rectangle([10, 17, 13, 21], fill=(235, 225, 205, 255))
    # Cabeza y barba blanca de sabio ajedrecista
    d.rectangle([8, 6, 15, 14], fill=(242, 206, 172, 255))
    d.rectangle([7, 5, 16, 7], fill=(228, 228, 232, 255))  # cabello canoso
    d.rectangle([8, 13, 15, 17], fill=(236, 236, 240, 255)) # barba
    d.rectangle([9, 17, 14, 18], fill=(220, 220, 226, 255))
    # Gafas redondas clasicas
    d.rectangle([8, 9, 11, 11], outline=(42, 36, 48, 255), fill=(195, 232, 248, 255))
    d.rectangle([12, 9, 15, 11], outline=(42, 36, 48, 255), fill=(195, 232, 248, 255))
    d.point((9, 10), fill=(32, 32, 42, 255))
    d.point((13, 10), fill=(32, 32, 42, 255))
    # Sonrisa / celebracion
    if celebrando:
        d.line([10, 13, 13, 13], fill=(168, 72, 62, 255))
        for sx, sy in [(4, 5), (19, 5), (5, 11), (18, 12)]:
            d.point((sx, sy), fill=(255, 228, 102, 255))
    else:
        d.line([10, 13, 13, 13], fill=(120, 74, 58, 255))
    return im


def dibujar_peon_aprendiz() -> Image.Image:
    im = crear_lienzo_24()
    d = ImageDraw.Draw(im)
    dibujar_medallon_base(d, (34, 64, 52, 255))
    # Silueta de peon de madera clara con boina verde aprendiz
    d.ellipse([8, 6, 15, 13], fill=(236, 210, 164, 255), outline=(92, 62, 36, 255))
    d.rectangle([7, 4, 16, 6], fill=(64, 164, 96, 255))  # boina
    d.polygon([(9, 13), (14, 13), (17, 20), (6, 20)], fill=(218, 182, 128, 255), outline=(92, 62, 36, 255))
    # Ojos amigables
    d.point((10, 9), fill=(42, 28, 20, 255))
    d.point((13, 9), fill=(42, 28, 20, 255))
    return im


def dibujar_caballero_basico() -> Image.Image:
    im = crear_lienzo_24()
    d = ImageDraw.Draw(im)
    dibujar_medallon_base(d, (56, 44, 68, 255))
    # Yelmo de caballero generico con penacho carmesi
    d.rectangle([10, 3, 13, 6], fill=(218, 72, 68, 255))
    d.rounded_rectangle([7, 6, 16, 15], radius=2, fill=(182, 192, 206, 255), outline=(58, 64, 78, 255))
    d.rectangle([8, 9, 15, 11], fill=(38, 42, 54, 255))  # visera
    d.point((10, 10), fill=(250, 212, 92, 255))
    d.point((13, 10), fill=(250, 212, 92, 255))
    d.polygon([(6, 20), (8, 15), (15, 15), (17, 20)], fill=(132, 144, 164, 255), outline=(58, 64, 78, 255))
    return im


def dibujar_torre_guardian() -> Image.Image:
    im = crear_lienzo_24()
    d = ImageDraw.Draw(im)
    dibujar_medallon_base(d, (36, 48, 72, 255))
    # Torre de piedra con almenas y ojos luminosos de guardian
    d.rectangle([6, 5, 8, 8], fill=(168, 176, 188, 255))
    d.rectangle([10, 5, 13, 8], fill=(168, 176, 188, 255))
    d.rectangle([15, 5, 17, 8], fill=(168, 176, 188, 255))
    d.rectangle([6, 8, 17, 20], fill=(142, 150, 164, 255), outline=(52, 58, 70, 255))
    d.rectangle([8, 11, 15, 14], fill=(32, 38, 52, 255))
    d.point((10, 12), fill=(96, 224, 255, 255))
    d.point((13, 12), fill=(96, 224, 255, 255))
    d.rectangle([10, 16, 13, 20], fill=(82, 62, 46, 255))
    return im


def dibujar_reina_estratega() -> Image.Image:
    im = crear_lienzo_24()
    d = ImageDraw.Draw(im)
    dibujar_medallon_base(d, (64, 34, 58, 255))
    # Silueta de Dama con tiara plateada y capa real
    d.polygon([(7, 8), (9, 4), (11, 7), (12, 4), (14, 7), (16, 4), (16, 8)], fill=(236, 204, 108, 255))
    d.ellipse([8, 8, 15, 14], fill=(240, 212, 184, 255), outline=(88, 52, 64, 255))
    d.point((10, 11), fill=(44, 32, 48, 255))
    d.point((13, 11), fill=(44, 32, 48, 255))
    d.polygon([(6, 20), (8, 14), (15, 14), (17, 20)], fill=(154, 62, 118, 255), outline=(72, 28, 56, 255))
    d.line([11, 15, 12, 19], fill=(244, 214, 118, 255))
    return im


def dibujar_rey_veterano() -> Image.Image:
    im = crear_lienzo_24()
    d = ImageDraw.Draw(im)
    dibujar_medallon_base(d, (68, 44, 28, 255), (252, 214, 96, 255))
    # Cruz y corona dorada de Rey Gran Maestro
    d.line([11, 2, 12, 2], fill=(252, 216, 98, 255))
    d.rectangle([11, 3, 12, 5], fill=(252, 216, 98, 255))
    d.rectangle([7, 5, 16, 8], fill=(242, 192, 68, 255), outline=(112, 74, 22, 255))
    d.rectangle([8, 8, 15, 14], fill=(236, 198, 164, 255))
    d.rectangle([8, 13, 15, 17], fill=(224, 224, 230, 255))  # barba regia
    d.point((10, 10), fill=(36, 24, 18, 255))
    d.point((13, 10), fill=(36, 24, 18, 255))
    d.polygon([(5, 20), (7, 15), (16, 15), (18, 20)], fill=(164, 42, 42, 255), outline=(88, 20, 20, 255))
    d.rectangle([10, 16, 13, 20], fill=(244, 238, 222, 255))
    return im


def main():
    guardar_48(dibujar_entrenador(False), "entrenador_neutral.png")
    guardar_48(dibujar_entrenador(True), "entrenador_celebrando.png")
    guardar_48(dibujar_peon_aprendiz(), "rival_elo_1.png")
    guardar_48(dibujar_caballero_basico(), "rival_elo_2.png")
    guardar_48(dibujar_torre_guardian(), "rival_elo_3.png")
    guardar_48(dibujar_reina_estratega(), "rival_elo_4.png")
    guardar_48(dibujar_rey_veterano(), "rival_elo_5.png")
    print("7 retratos genericos originales generados en gfx/personajes/ (48x48 RGBA).")


if __name__ == "__main__":
    main()
