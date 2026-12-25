#!/usr/bin/env python3
"""
Generador automatizado del trailer oficial de Ajedrez 3DS (v1.0) en 1080p a 60 FPS.

Uso:
  python tools/generar_trailer.py                # Montaje final 1080p 60 FPS
  python tools/generar_trailer.py --preview      # Vista previa rapida (usa placeholders si faltan clips)
  python tools/generar_trailer.py --solo-placas  # Genera solo las tarjetas/rotulos PNG en 1920x1080

Estructura esperada:
  tools/trailer/clips/01_menu.mp4 .. 12_personalizar.mp4  (grabaciones desde Azahar/OBS)
  tools/trailer/musica.mp3 o musica.wav                   (opcional, musica libre de derechos)
Salida:
  tools/trailer/ajedrez_3ds_trailer.mp4
"""

from __future__ import annotations

import argparse
from dataclasses import dataclass
from pathlib import Path
import shutil
import subprocess
import sys
from typing import List, Optional, Tuple

from PIL import Image, ImageDraw, ImageFont

RAIZ = Path(__file__).resolve().parent.parent
DIR_TRAILER = RAIZ / "tools" / "trailer"
DIR_CLIPS = DIR_TRAILER / "clips"
DIR_ASSETS = DIR_TRAILER / "build_assets"
DIR_SEG = DIR_TRAILER / "build_segmentos"
RUTA_LOGO = RAIZ / "gfx" / "menu" / "cabecera_logo.png"
RUTA_QR = RAIZ / "docs" / "qr_cia.png"
DIR_AUDIO_JUEGO = RAIZ / "romfs" / "audio"
REPO_URL_CORTA = "github.com/samuel2-gif/ajedrez-3ds"

ANCHO = 1920
ALTO = 1080

# Paleta oficial 16-bit de Ajedrez 3DS (pizarra oscura, madera noble, oro envejecido)
COLOR_FONDO = (18, 20, 27)
COLOR_FONDO_ROMBO = (24, 27, 36)
COLOR_TARJETA = (22, 25, 34, 238)
COLOR_CINTA = (44, 30, 20, 245)
COLOR_ORO = (232, 192, 104, 255)
COLOR_ORO_OSCURO = (138, 98, 42, 255)
COLOR_CREMA = (248, 240, 220, 255)
COLOR_SUAVE = (188, 196, 212, 255)
COLOR_EXITO = (116, 226, 134, 255)


@dataclass(frozen=True)
class SegmentoTrailer:
    id_seg: str
    tipo: str  # "tarjeta" o "clip"
    duracion: float
    titulo: str
    subtitulo: str
    archivo_clip: Optional[str] = None
    sfx: Optional[str] = None


# Linea de tiempo exacta de 90.0 segundos (sincronizada con docs/trailer_guion.md)
LINEA_DE_TIEMPO: List[SegmentoTrailer] = [
    SegmentoTrailer("00_intro", "tarjeta", 4.0, "AJEDREZ 3DS  •  v1.0",
                    "Ajedrez nativo a 60 FPS  •  Gratis y Open Source", sfx="mover.wav"),
    SegmentoTrailer("01_menu", "clip", 4.0, "Ajedrez nativo a 60 FPS",
                    "Gratis y Open Source (Licencia GPLv3)", "01_menu.mp4", sfx="clic.wav"),

    SegmentoTrailer("02_card_sf", "tarjeta", 2.0, "MOTOR STOCKFISH 11",
                    "IA nativa en hilo secundario  •  Old y New 3DS", sfx="captura.wav"),
    SegmentoTrailer("03_stockfish", "clip", 5.0, "Stockfish 11 nativo",
                    "20 niveles de fuerza  •  Respuestas agiles a 60 FPS", "02_stockfish.mp4", sfx="mover.wav"),
    SegmentoTrailer("04_escalera", "clip", 3.0, "Escalera ELO y Retratos 16-bit",
                    "Rivales con personalidad, dialogos y horarios", "03_escalera_elo.mp4", sfx="clic.wav"),
    SegmentoTrailer("05_mis_bots", "clip", 4.0, "Crea y comparte tus Bots",
                    "Nombre, foto desde camara/SD y codigo QR", "04_mis_bots.mp4", sfx="coronacion.wav"),

    SegmentoTrailer("06_card_acad", "tarjeta", 2.0, "ACADEMIA DE 8 BLOQUES",
                    "135 lecciones basadas en Capablanca + Puzzles", sfx="clic.wav"),
    SegmentoTrailer("07_bloques", "clip", 4.0, "8 Bloques  •  135 Lecciones",
                    "Progreso por tandas y 8 logros reales", "05_academia_bloques.mp4"),
    SegmentoTrailer("08_jaque_3d", "clip", 5.0, "Reglas estrictas + Espejo Tactico 3D",
                    "Bloqueo real de jaque, pistas y modo a ciegas", "06_academia_jaque_3d.mp4", sfx="jaque.wav"),
    SegmentoTrailer("09_puzzles", "clip", 5.0, "Racha Tactica Contrarreloj",
                    "30 puzzles validados matematicamente", "07_puzzles_racha.mp4", sfx="victoria.wav"),

    SegmentoTrailer("10_card_arc", "tarjeta", 2.0, "5 MODOS ARCADE",
                    "Rompe las reglas en local + Mutadores combinables", sfx="captura.wav"),
    SegmentoTrailer("11_arc_1", "clip", 5.5, "Rey de la Colina  •  Horda",
                    "Lleva tu Rey al centro o resiste 36 peones", "08_arcade_colina_horda.mp4"),
    SegmentoTrailer("12_arc_2", "clip", 5.5, "Niebla de Guerra  •  Ajedrez Atomico",
                    "Visibilidad oculta y capturas explosivas 3x3", "09_arcade_niebla_atomico.mp4"),
    SegmentoTrailer("13_arc_3", "clip", 3.0, "Rey Armado + Mutadores",
                    "Caballo Teletransportador y Peon Escudo", "10_arcade_rey_armado.mp4", sfx="jaque.wav"),

    SegmentoTrailer("14_card_onl", "tarjeta", 2.0, "ONLINE EN LICHESS Y PACKS QR",
                    "Fair Play estricto y personalizacion total", sfx="clic.wav"),
    SegmentoTrailer("15_lichess", "clip", 9.0, "Lichess Board API  •  Modo Tinta",
                    "HTTPS con Fair Play + Notas tacticas con stylus", "11_lichess_y_tinta.mp4"),
    SegmentoTrailer("16_person", "clip", 5.0, "Packs por QR, Cosmeticos y RGB",
                    "Instala musica, SFX, piezas y bots escaneando QR", "12_personalizar.mp4", sfx="clic.wav"),

    SegmentoTrailer("17_resumen", "tarjeta", 6.0, "COMPATIBLE CON OLD Y NEW 3DS",
                    "60 FPS  •  Stockfish 11  •  Licencia GPLv3  •  .3dsx y .cia", sfx="coronacion.wav"),
    SegmentoTrailer("18_cierre_qr", "tarjeta", 14.0, "INSTALALO YA CON FBI",
                    f"Escanea el QR o descarga en {REPO_URL_CORTA}", sfx="victoria.wav"),
]


def cargar_fuente(tamano: int, negrita: bool = True) -> ImageFont.FreeTypeFont | ImageFont.ImageFont:
    candidatos = (
        [
            "C:/Windows/Fonts/georgiab.ttf",
            "C:/Windows/Fonts/segoeuib.ttf",
            "C:/Windows/Fonts/arialbd.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        ]
        if negrita
        else [
            "C:/Windows/Fonts/segoeui.ttf",
            "C:/Windows/Fonts/georgia.ttf",
            "C:/Windows/Fonts/arial.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        ]
    )
    for ruta in candidatos:
        if Path(ruta).exists():
            return ImageFont.truetype(ruta, tamano)
    return ImageFont.load_default()


def dibujar_texto_centrado(
    draw: ImageDraw.ImageDraw,
    y: int,
    texto: str,
    fuente: ImageFont.ImageFont,
    color: Tuple[int, int, int, int],
    x_centro: int = ANCHO // 2,
    sombra: int = 3,
) -> None:
    bbox = draw.textbbox((0, 0), texto, font=fuente)
    w = bbox[2] - bbox[0]
    x = int(x_centro - w / 2)
    if sombra > 0:
        draw.text((x + sombra, y + sombra), texto, font=fuente, fill=(0, 0, 0, 210))
    draw.text((x, y), texto, font=fuente, fill=color)


def crear_fondo_base() -> Image.Image:
    img = Image.new("RGBA", (ANCHO, ALTO), COLOR_FONDO + (255,))
    draw = ImageDraw.Draw(img)

    # Patron romboidal sutil estilo club de ajedrez (bajo contraste para no distraer)
    paso = 64
    for y in range(-paso, ALTO + paso, paso):
        for x in range(-paso, ANCHO + paso, paso):
            if ((x // paso) + (y // paso)) % 2 == 0:
                pts = [(x, y - paso // 2), (x + paso // 2, y), (x, y + paso // 2), (x - paso // 2, y)]
                draw.polygon(pts, fill=COLOR_FONDO_ROMBO + (255,))

    # Marco exterior doble en madera/oro envejecido
    draw.rectangle([28, 28, ANCHO - 29, ALTO - 29], outline=COLOR_ORO_OSCURO, width=4)
    draw.rectangle([40, 40, ANCHO - 41, ALTO - 41], outline=COLOR_ORO, width=2)

    # Detalles minimalistas en esquinas
    for cx, cy in ((40, 40), (ANCHO - 41, 40), (40, ALTO - 41), (ANCHO - 41, ALTO - 41)):
        draw.rectangle([cx - 8, cy - 8, cx + 8, cy + 8], fill=COLOR_ORO)

    return img


def dibujar_divisor_dorado(draw: ImageDraw.ImageDraw, y: int, ancho_linea: int = 760) -> None:
    cx = ANCHO // 2
    x0 = cx - ancho_linea // 2
    x1 = cx + ancho_linea // 2
    draw.line([(x0, y), (x1, y)], fill=COLOR_ORO, width=3)
    draw.polygon([(cx, y - 10), (cx + 12, y), (cx, y + 10), (cx - 12, y)], fill=COLOR_ORO)


def generar_tarjeta(seg: SegmentoTrailer, fondo: Image.Image) -> Path:
    img = fondo.copy()
    draw = ImageDraw.Draw(img)

    f_titulo = cargar_fuente(76, negrita=True)
    f_sub = cargar_fuente(38, negrita=False)
    f_peq = cargar_fuente(30, negrita=False)

    if seg.id_seg == "00_intro":
        # Logo oficial pixel-perfect centrado + lema
        if RUTA_LOGO.exists():
            logo = Image.open(RUTA_LOGO).convert("RGBA")
            escala = 3
            logo_big = logo.resize((logo.width * escala, logo.height * escala), Image.Resampling.NEAREST)
            lx = (ANCHO - logo_big.width) // 2
            img.alpha_composite(logo_big, (lx, 175))
        dibujar_divisor_dorado(draw, 610, 820)
        dibujar_texto_centrado(draw, 650, seg.titulo, f_titulo, COLOR_ORO)
        dibujar_texto_centrado(draw, 755, seg.subtitulo, f_sub, COLOR_CREMA)

    elif seg.id_seg == "18_cierre_qr":
        # Pantalla final con QR grande (Nearest Neighbor para escaneo perfecto con FBI)
        draw.rounded_rectangle([130, 120, ANCHO - 130, ALTO - 120], radius=22,
                               fill=COLOR_TARJETA, outline=COLOR_ORO, width=4)

        dibujar_texto_centrado(draw, 165, seg.titulo, cargar_fuente(66, True), COLOR_ORO, x_centro=640)
        dibujar_texto_centrado(draw, 255, "Escanea con FBI en tu 3DS", cargar_fuente(38, True), COLOR_EXITO, x_centro=640)
        dibujar_texto_centrado(draw, 330, "Descarga directa del .cia oficial", f_peq, COLOR_CREMA, x_centro=640)

        # Logo pequeno decorativo a la izquierda
        if RUTA_LOGO.exists():
            logo = Image.open(RUTA_LOGO).convert("RGBA")
            logo_m = logo.resize((logo.width * 2, logo.height * 2), Image.Resampling.NEAREST)
            img.alpha_composite(logo_m, (640 - logo_m.width // 2, 405))

        dibujar_texto_centrado(draw, 705, REPO_URL_CORTA, cargar_fuente(38, True), COLOR_ORO, x_centro=640)
        dibujar_texto_centrado(draw, 765, "Disponible ya en .3dsx y .cia", f_sub, COLOR_CREMA, x_centro=640)
        dibujar_texto_centrado(draw, 825, "Gratis y Open Source (Licencia GPLv3)", f_peq, COLOR_SUAVE, x_centro=640)

        # Zona del QR con margen blanco limpio (quiet zone)
        qr_caja_x, qr_caja_y, qr_caja_tam = 1190, 270, 500
        draw.rounded_rectangle(
            [qr_caja_x - 16, qr_caja_y - 16, qr_caja_x + qr_caja_tam + 16, qr_caja_y + qr_caja_tam + 16],
            radius=18, fill=(255, 255, 255, 255), outline=COLOR_ORO, width=6,
        )
        if RUTA_QR.exists():
            qr = Image.open(RUTA_QR).convert("RGBA")
            qr_big = qr.resize((qr_caja_tam, qr_caja_tam), Image.Resampling.NEAREST)
            img.alpha_composite(qr_big, (qr_caja_x, qr_caja_y))
        dibujar_texto_centrado(draw, qr_caja_y + qr_caja_tam + 32, "v1.0  •  chess_3ds.cia",
                               cargar_fuente(30, True), COLOR_ORO, x_centro=qr_caja_x + qr_caja_tam // 2)

    else:
        # Tarjeta de seccion / resumen con placa central biselada
        draw.rounded_rectangle([220, 310, ANCHO - 220, ALTO - 310], radius=24,
                               fill=COLOR_TARJETA, outline=COLOR_ORO, width=4)
        draw.rounded_rectangle([238, 328, ANCHO - 238, ALTO - 328], radius=18,
                               outline=COLOR_ORO_OSCURO, width=2)
        dibujar_texto_centrado(draw, 415, seg.titulo, f_titulo, COLOR_ORO)
        dibujar_divisor_dorado(draw, 535, 760)
        dibujar_texto_centrado(draw, 575, seg.subtitulo, f_sub, COLOR_CREMA)
        if seg.id_seg == "17_resumen":
            dibujar_texto_centrado(draw, 650, REPO_URL_CORTA, cargar_fuente(34, True), COLOR_EXITO)

    destino = DIR_ASSETS / f"tarjeta_{seg.id_seg}.png"
    img.convert("RGB").save(destino)
    return destino


def generar_rotulo_inferior(seg: SegmentoTrailer) -> Path:
    img = Image.new("RGBA", (ANCHO, ALTO), (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)

    # Barra inferior elegante (lower-third) sin tapar la pantalla tactil central
    caja = [110, ALTO - 150, ANCHO - 110, ALTO - 44]
    draw.rounded_rectangle(caja, radius=16, fill=COLOR_CINTA, outline=COLOR_ORO, width=3)

    f_tit = cargar_fuente(40, negrita=True)
    f_sub = cargar_fuente(28, negrita=False)
    dibujar_texto_centrado(draw, ALTO - 138, seg.titulo, f_tit, COLOR_ORO)
    dibujar_texto_centrado(draw, ALTO - 88, seg.subtitulo, f_sub, COLOR_CREMA)

    destino = DIR_ASSETS / f"rotulo_{seg.id_seg}.png"
    img.save(destino)
    return destino


def generar_placeholder_clip(seg: SegmentoTrailer, fondo: Image.Image) -> Path:
    img = fondo.copy()
    draw = ImageDraw.Draw(img)
    # Marco central simulando pantallas duales de Azahar
    draw.rounded_rectangle([490, 70, 1430, 890], radius=18, fill=(14, 16, 22, 255), outline=COLOR_ORO, width=4)
    dibujar_texto_centrado(draw, 350, f"CLIP: {seg.archivo_clip}", cargar_fuente(48, True), COLOR_ORO)
    dibujar_texto_centrado(draw, 430, f"Duracion: {seg.duracion:.1f} s", cargar_fuente(34, False), COLOR_EXITO)
    dibujar_texto_centrado(draw, 500, "Graba este clip en tools/trailer/clips/", cargar_fuente(30, False), COLOR_SUAVE)

    rotulo = Image.open(DIR_ASSETS / f"rotulo_{seg.id_seg}.png").convert("RGBA")
    img.alpha_composite(rotulo)
    destino = DIR_ASSETS / f"placeholder_{seg.id_seg}.png"
    img.convert("RGB").save(destino)
    return destino


def buscar_ffmpeg() -> Optional[str]:
    en_path = shutil.which("ffmpeg")
    if en_path:
        return en_path
    import os
    local_app = os.environ.get("LOCALAPPDATA", "")
    candidatos = [
        Path(local_app) / "Microsoft" / "WinGet" / "Links" / "ffmpeg.exe" if local_app else Path(),
        Path("C:/ffmpeg/bin/ffmpeg.exe"),
        Path("C:/Program Files/ffmpeg/bin/ffmpeg.exe"),
        Path("C:/devkitPro/msys2/usr/bin/ffmpeg.exe"),
    ]
    for ruta in candidatos:
        if ruta and ruta.is_file():
            return str(ruta)
    return None


def ejecutar_ffmpeg(cmd: List[str]) -> None:
    res = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    if res.returncode != 0:
        print("Error ejecutando ffmpeg:\n", " ".join(cmd), "\n", res.stderr[-1500:], file=sys.stderr)
        sys.exit(1)


def buscar_musica_fondo(usar_musica_juego: bool) -> Optional[Path]:
    for nombre in ("musica.mp3", "musica.wav", "musica.ogg", "musica.m4a"):
        cand = DIR_TRAILER / nombre
        if cand.exists():
            return cand
    if usar_musica_juego:
        cand = DIR_AUDIO_JUEGO / "musica_partida.wav"
        if cand.exists():
            return cand
    return None


def construir_video(preview: bool, usar_musica_juego: bool) -> None:
    ffmpeg = buscar_ffmpeg()
    if not ffmpeg:
        print("\n[AVISO] No se encontro 'ffmpeg' en el PATH.")
        print("Todas las placas 1920x1080 ya se generaron en:", DIR_ASSETS)
        print("Para renderizar el MP4 final, instala ffmpeg en Windows ejecutando:")
        print("  winget install Gyan.FFmpeg")
        print("Luego reinicia la terminal y vuelve a ejecutar este script.")
        return

    DIR_SEG.mkdir(parents=True, exist_ok=True)
    fps = 30 if preview else 60
    escala_salida = "1280:720" if preview else "1920:1080"
    preset = "ultrafast" if preview else "medium"
    crf = "23" if preview else "18"

    ruta_fondo = DIR_ASSETS / "fondo_base.png"
    segmentos_mp4: List[Path] = []
    tiempo_acumulado = 0.0
    eventos_sfx: List[Tuple[float, Path]] = []

    for seg in LINEA_DE_TIEMPO:
        out_seg = DIR_SEG / f"seg_{seg.id_seg}.mp4"
        if seg.sfx:
            ruta_sfx = DIR_AUDIO_JUEGO / seg.sfx
            if ruta_sfx.exists():
                eventos_sfx.append((tiempo_acumulado + 0.10, ruta_sfx))

        clip_real = (DIR_CLIPS / seg.archivo_clip) if seg.archivo_clip else None
        usar_clip_real = (seg.tipo == "clip" and clip_real is not None and clip_real.exists())

        if usar_clip_real:
            rotulo = DIR_ASSETS / f"rotulo_{seg.id_seg}.png"
            # Recorta automaticamente barras negras laterales si el clip viene de Azahar maximizado (5:6 dual-screen)
            filtro = (
                f"[1:v]crop='min(iw,ih*400/480)':ih:(iw-out_w)/2:0,"
                f"scale=1380:848:force_original_aspect_ratio=decrease:flags=neighbor,"
                f"fps={fps},setpts=PTS-STARTPTS[clip];"
                f"[0:v][clip]overlay=(W-w)/2:54[con_clip];"
                f"[con_clip][2:v]overlay=0:0,scale={escala_salida},format=yuv420p[vout]"
            )
            cmd = [
                ffmpeg, "-y",
                "-loop", "1", "-t", f"{seg.duracion:.2f}", "-i", str(ruta_fondo),
                "-t", f"{seg.duracion:.2f}", "-i", str(clip_real),
                "-loop", "1", "-t", f"{seg.duracion:.2f}", "-i", str(rotulo),
                "-filter_complex", filtro,
                "-map", "[vout]",
                "-map", "1:a?",
                "-r", str(fps), "-c:v", "libx264", "-preset", preset, "-crf", crf,
                "-c:a", "aac", "-ar", "48000", "-ac", "2", "-shortest",
                str(out_seg),
            ]
        else:
            img_src = (
                DIR_ASSETS / f"tarjeta_{seg.id_seg}.png"
                if seg.tipo == "tarjeta"
                else DIR_ASSETS / f"placeholder_{seg.id_seg}.png"
            )
            cmd = [
                ffmpeg, "-y",
                "-loop", "1", "-t", f"{seg.duracion:.2f}", "-i", str(img_src),
                "-f", "lavfi", "-t", f"{seg.duracion:.2f}", "-i", "anullsrc=r=48000:cl=stereo",
                "-vf", f"scale={escala_salida},fps={fps},format=yuv420p",
                "-c:v", "libx264", "-preset", preset, "-crf", crf,
                "-c:a", "aac", "-ar", "48000", "-ac", "2", "-shortest",
                str(out_seg),
            ]

        print(f"Renderizando segmento {seg.id_seg} ({seg.duracion:.1f}s)...")
        ejecutar_ffmpeg(cmd)
        segmentos_mp4.append(out_seg)
        tiempo_acumulado += seg.duracion

    # Concatenar todos los segmentos
    lista_concat = DIR_SEG / "lista.txt"
    with lista_concat.open("w", encoding="utf-8") as f:
        for p in segmentos_mp4:
            ruta_ok = str(p.resolve()).replace("\\", "/")
            f.write(f"file '{ruta_ok}'\n")

    video_sin_mezcla = DIR_SEG / "trailer_base.mp4"
    ejecutar_ffmpeg([
        ffmpeg, "-y", "-f", "concat", "-safe", "0", "-i", str(lista_concat),
        "-c:v", "libx264", "-preset", preset, "-crf", crf,
        "-c:a", "aac", "-ar", "48000", "-ac", "2",
        str(video_sin_mezcla),
    ])

    # Mezcla final con musica de fondo opcional + SFX del juego
    salida_final = DIR_TRAILER / ("ajedrez_3ds_trailer_preview.mp4" if preview else "ajedrez_3ds_trailer.mp4")
    musica = buscar_musica_fondo(usar_musica_juego)

    entradas = [ffmpeg, "-y", "-i", str(video_sin_mezcla)]
    filtros_audio = ["[0:a]volume=0.85[a0]"]
    etiquetas_mix = ["[a0]"]
    idx_in = 1

    if musica is not None:
        entradas += ["-stream_loop", "-1", "-t", f"{tiempo_acumulado:.2f}", "-i", str(musica)]
        fade_out_inicio = max(0.0, tiempo_acumulado - 3.0)
        filtros_audio.append(
            f"[{idx_in}:a]aresample=48000,volume=0.35,"
            f"afade=t=in:st=0:d=1.5,afade=t=out:st={fade_out_inicio:.2f}:d=3.0[amus]"
        )
        etiquetas_mix.append("[amus]")
        idx_in += 1

    for t_s, ruta_sfx in eventos_sfx:
        ms = int(t_s * 1000)
        entradas += ["-i", str(ruta_sfx)]
        filtros_audio.append(
            f"[{idx_in}:a]aresample=48000,volume=0.75,adelay={ms}|{ms}[asfx{idx_in}]"
        )
        etiquetas_mix.append(f"[asfx{idx_in}]")
        idx_in += 1

    filtros_audio.append(
        f"{''.join(etiquetas_mix)}amix=inputs={len(etiquetas_mix)}:duration=first:normalize=0[aout]"
    )

    ejecutar_ffmpeg(
        entradas
        + [
            "-filter_complex", ";".join(filtros_audio),
            "-map", "0:v", "-map", "[aout]",
            "-c:v", "copy", "-c:a", "aac", "-b:a", "192k", "-movflags", "+faststart",
            str(salida_final),
        ]
    )

    print(f"\n[OK] Trailer generado ({tiempo_acumulado:.1f}s): {salida_final}")


def main() -> None:
    parser = argparse.ArgumentParser(description="Generador del trailer oficial de Ajedrez 3DS (1080p 60 FPS)")
    parser.add_argument("--preview", action="store_true", help="Render rapido 720p 30 FPS con placeholders para clips faltantes")
    parser.add_argument("--solo-placas", action="store_true", help="Genera unicamente las placas y rotulos PNG en 1920x1080")
    parser.add_argument("--usar-musica-juego", action="store_true", help="Usa romfs/audio/musica_partida.wav si no hay musica.mp3")
    args = parser.parse_args()

    DIR_CLIPS.mkdir(parents=True, exist_ok=True)
    DIR_ASSETS.mkdir(parents=True, exist_ok=True)

    dur_total = sum(s.duracion for s in LINEA_DE_TIEMPO)
    print(f"Preparando placas 1920x1080 (duracion total del guion: {dur_total:.1f} s)...")

    fondo = crear_fondo_base()
    fondo.convert("RGB").save(DIR_ASSETS / "fondo_base.png")

    for seg in LINEA_DE_TIEMPO:
        if seg.tipo == "tarjeta":
            generar_tarjeta(seg, fondo)
        else:
            generar_rotulo_inferior(seg)
            generar_placeholder_clip(seg, fondo)

    print(f"[OK] Placas y rotulos generados en: {DIR_ASSETS}")
    if args.solo_placas:
        return

    construir_video(preview=args.preview, usar_musica_juego=args.usar_musica_juego)


if __name__ == "__main__":
    main()
