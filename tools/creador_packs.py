#!/usr/bin/env python3
"""Herramienta convertidora de Packs personalizados + Generador de QR para Ajedrez 3DS.

Convierte audio a WAV PCM 16-bit 16 kHz mono (< 4 MB para ndsp), compila sprites PNG/.t3s
a .t3x con tex3ds, genera pack.json compatible con GestorPacksSD.cpp y crea el codigo QR
CH3D:PACK|<url_raw> con correccion de errores M para la camara de Nintendo 3DS.

Uso rapido:
  python tools/creador_packs.py --id retro_8bit --nombre "Pack Retro" \\
      --entrada ./mi_carpeta_pack --usuario samuel2-gif --repo ajedrez-3ds

  # Regenerar el codigo QR de instalacion directa del .cia para FBI:
  python tools/creador_packs.py --generar-qr-cia
"""
import argparse
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import wave
from pathlib import Path

try:
    import qrcode
except ImportError:
    print("ERROR: Falta la libreria 'qrcode'. Instalala con: pip install qrcode[pil]")
    sys.exit(1)

LIMITE_ARCHIVO_BYTES = 4 * 1024 * 1024  # 4 MB maximo por archivo en GestorPacksSD
TASA_OBJETIVO_HZ = 16000

ORDEN_PIEZAS = [
    "peon_blanco.png", "torre_blanca.png", "caballo_blanco.png",
    "alfil_blanco.png", "dama_blanca.png", "rey_blanco.png",
    "peon_negro.png", "torre_negra.png", "caballo_negro.png",
    "alfil_negro.png", "dama_negra.png", "rey_negro.png",
]
ORDEN_COSMETICOS = [
    "cosmetico_gorra_roja.png", "cosmetico_corona.png", "cosmetico_gafas.png",
    "cosmetico_gorro_verde.png", "cosmetico_lazo.png", "cosmetico_casco.png",
    "cosmetico_estrella.png", "cosmetico_insignia_alada.png",
]
ORDEN_MENU = [
    "cabecera_logo.png", "fondo_madera_tile.png",
    "modo_pass_and_play.png", "modo_bot.png", "modo_entrenador.png", "modo_puzzles.png",
    "modo_arcade.png", "modo_online.png", "modo_logros.png", "modo_ajustes.png",
]


def detectar_repo_git():
    """Extrae (usuario, repo) desde `git remote get-url origin`."""
    try:
        url = subprocess.check_output(
            ["git", "remote", "get-url", "origin"],
            stderr=subprocess.DEVNULL,
            text=True,
        ).strip()
    except Exception:
        return None, None
    m = re.search(r"github\.com[:/]([^/]+)/([^/.]+)(?:\.git)?$", url)
    if not m:
        return None, None
    return m.group(1), m.group(2)


def buscar_tex3ds():
    """Localiza el ejecutable tex3ds en PATH o en las rutas estandar de devkitPro."""
    en_path = shutil.which("tex3ds")
    if en_path:
        return en_path
    candidatos = [
        r"C:\devkitPro\tools\bin\tex3ds.exe",
        "/opt/devkitpro/tools/bin/tex3ds",
    ]
    for c in candidatos:
        if os.path.isfile(c):
            return c
    return None


def generar_qr_png(contenido, ruta_salida):
    """Genera un QR nitido con correccion de errores M ideal para la camara 3DS."""
    qr = qrcode.QRCode(
        version=None,
        error_correction=qrcode.constants.ERROR_CORRECT_M,
        box_size=8,
        border=4,
    )
    qr.add_data(contenido)
    qr.make(fit=True)
    img = qr.make_image(fill_color="black", back_color="white")
    os.makedirs(os.path.dirname(os.path.abspath(ruta_salida)), exist_ok=True)
    img.save(ruta_salida)


def convertir_audio_wav_puro(origen, destino):
    """Convierte un .wav PCM 8/16-bit (mono o estereo) a 16-bit 16 kHz mono sin ffmpeg."""
    with wave.open(str(origen), "rb") as w_in:
        canales = w_in.getnchannels()
        ancho = w_in.getsampwidth()
        tasa_in = w_in.getframerate()
        nframes = w_in.getnframes()
        crudo = w_in.readframes(nframes)

    if ancho == 1:
        muestras = [((b - 128) << 8) for b in crudo]
    elif ancho == 2:
        muestras = list(struct.unpack(f"<{len(crudo) // 2}h", crudo))
    else:
        raise ValueError(f"Ancho de muestra no soportado ({ancho} bytes); instala ffmpeg para convertir {origen.name}.")

    if canales > 1:
        mono = []
        for i in range(0, len(muestras), canales):
            mono.append(sum(muestras[i:i + canales]) // canales)
    else:
        mono = muestras

    if tasa_in != TASA_OBJETIVO_HZ and len(mono) > 1:
        ratio = tasa_in / float(TASA_OBJETIVO_HZ)
        n_out = max(1, int(len(mono) / ratio))
        remuestreado = []
        max_idx = len(mono) - 1
        for i in range(n_out):
            pos = i * ratio
            idx = int(pos)
            frac = pos - idx
            s0 = mono[idx]
            s1 = mono[min(idx + 1, max_idx)]
            remuestreado.append(int(s0 + (s1 - s0) * frac))
        mono = remuestreado

    os.makedirs(destino.parent, exist_ok=True)
    with wave.open(str(destino), "wb") as w_out:
        w_out.setnchannels(1)
        w_out.setsampwidth(2)
        w_out.setframerate(TASA_OBJETIVO_HZ)
        w_out.writeframes(struct.pack(f"<{len(mono)}h", *mono))


def convertir_audio(origen, destino):
    """Convierte .wav/.mp3/.ogg a WAV PCM 16-bit 16 kHz mono (< 4 MB)."""
    ffmpeg = shutil.which("ffmpeg")
    os.makedirs(destino.parent, exist_ok=True)
    if ffmpeg:
        cmd = [
            ffmpeg, "-y", "-v", "error", "-i", str(origen),
            "-ac", "1", "-ar", str(TASA_OBJETIVO_HZ), "-sample_fmt", "s16",
            str(destino),
        ]
        subprocess.run(cmd, check=True)
    elif origen.suffix.lower() == ".wav":
        convertir_audio_wav_puro(origen, destino)
    else:
        raise RuntimeError(f"Se requiere 'ffmpeg' en PATH para convertir {origen.name} ({origen.suffix}).")

    tam = destino.stat().st_size
    if tam > LIMITE_ARCHIVO_BYTES:
        raise RuntimeError(
            f"{destino.name} pesa {tam / (1024*1024):.2f} MB y supera el limite de 4 MB de GestorPacksSD."
        )


def compilar_atlas_t3x(tex3ds_bin, nombre_atlas, ruta_origen, destino_t3x):
    """Compila un .t3s o una carpeta de PNGs en un .t3x con transparencia alfa limpia."""
    os.makedirs(destino_t3x.parent, exist_ok=True)
    if ruta_origen.is_file() and ruta_origen.suffix.lower() == ".t3s":
        subprocess.run([tex3ds_bin, "-i", str(ruta_origen), "-o", str(destino_t3x)], check=True)
        return

    if not ruta_origen.is_dir():
        return

    orden_esperado = {
        "piezas": ORDEN_PIEZAS,
        "cosmeticos": ORDEN_COSMETICOS,
        "menu": ORDEN_MENU,
    }.get(nombre_atlas, [])

    pngs = []
    if orden_esperado and all((ruta_origen / n).is_file() for n in orden_esperado):
        pngs = [ruta_origen / n for n in orden_esperado]
    else:
        pngs = sorted(ruta_origen.glob("*.png"))

    if not pngs:
        return

    formato = "rgba5551" if nombre_atlas == "menu" else "rgba8888"
    with tempfile.TemporaryDirectory() as tmpdir:
        t3s_path = Path(tmpdir) / f"{nombre_atlas}.t3s"
        lineas = [f"--atlas -f {formato} -z auto"]
        for p in pngs:
            lineas.append(str(p.resolve()).replace("\\", "/"))
        t3s_path.write_text("\n".join(lineas) + "\n", encoding="utf-8")
        subprocess.run([tex3ds_bin, "-i", str(t3s_path), "-o", str(destino_t3x)], check=True)


def construir_pack(args):
    id_pack = re.sub(r"[^a-zA-Z0-9_-]", "_", args.id.strip().lower())
    if not id_pack:
        raise ValueError("El --id del pack no puede estar vacio.")

    usuario, repo = args.usuario, args.repo
    if not usuario or not repo:
        det_u, det_r = detectar_repo_git()
        usuario = usuario or det_u
        repo = repo or det_r
    if not usuario or not repo:
        raise RuntimeError("Especifica --usuario y --repo (o ejecuta dentro de un repo con remoto GitHub).")

    entrada = Path(args.entrada)
    salida = Path(args.salida) if args.salida else (Path("packs") / id_pack)
    salida.mkdir(parents=True, exist_ok=True)

    archivos_manifiesto = []
    base_raw = f"https://raw.githubusercontent.com/{usuario}/{repo}/{args.rama}/packs/{id_pack}"

    # 1. Audio (carpeta audio/ o archivos sueltos .wav/.mp3/.ogg)
    carpeta_audio = entrada / "audio" if (entrada / "audio").is_dir() else entrada
    for ext in ("*.wav", "*.mp3", "*.ogg"):
        for f_audio in sorted(carpeta_audio.glob(ext)):
            nombre_wav = f_audio.stem + ".wav"
            dest_wav = salida / "audio" / nombre_wav
            print(f"[Audio] {f_audio.name} -> {dest_wav} (PCM 16-bit 16kHz mono)")
            convertir_audio(f_audio, dest_wav)
            rel = f"audio/{nombre_wav}"
            archivos_manifiesto.append({"ruta": rel, "url": f"{base_raw}/{rel}"})

    # 2. Sprites (.t3x ya listos, .t3s o carpetas piezas/ cosmeticos/ menu/)
    carpeta_sprites = entrada / "sprites" if (entrada / "sprites").is_dir() else entrada
    tex3ds_bin = buscar_tex3ds()

    for nombre_atlas in ("piezas", "cosmeticos", "menu"):
        dest_t3x = salida / "sprites" / f"{nombre_atlas}.t3x"
        ya_t3x = carpeta_sprites / f"{nombre_atlas}.t3x"
        src_t3s = carpeta_sprites / f"{nombre_atlas}.t3s"
        src_dir = carpeta_sprites / nombre_atlas

        if ya_t3x.is_file():
            dest_t3x.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(ya_t3x, dest_t3x)
            print(f"[Sprites] Copiado {ya_t3x.name} -> {dest_t3x}")
        elif src_t3s.is_file() or src_dir.is_dir():
            if not tex3ds_bin:
                raise RuntimeError("No se encontro 'tex3ds'. Instala devkitPro o pasalo en PATH.")
            src = src_t3s if src_t3s.is_file() else src_dir
            print(f"[Sprites] Compilando {src} -> {dest_t3x}")
            compilar_atlas_t3x(tex3ds_bin, nombre_atlas, src, dest_t3x)
        else:
            continue

        if dest_t3x.stat().st_size > LIMITE_ARCHIVO_BYTES:
            raise RuntimeError(f"{dest_t3x.name} supera el limite de 4 MB.")
        rel = f"sprites/{nombre_atlas}.t3x"
        archivos_manifiesto.append({"ruta": rel, "url": f"{base_raw}/{rel}"})

    if not archivos_manifiesto:
        print("AVISO: No se encontraron archivos de audio ni sprites en la carpeta de entrada.")

    # 3. Generar pack.json exactamente compatible con GestorPacksSD.cpp
    manifiesto = {
        "id": id_pack,
        "nombre": args.nombre or id_pack,
        "archivos": archivos_manifiesto,
    }
    ruta_json = salida / "pack.json"
    ruta_json.write_text(json.dumps(manifiesto, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"[Manifiesto] Generado: {ruta_json}")

    # 4. Generar QR CH3D:PACK|<url_raw_pack_json>
    url_pack_json = f"{base_raw}/pack.json"
    carga_qr = f"CH3D:PACK|{url_pack_json}"
    ruta_qr = salida / f"qr_pack_{id_pack}.png"
    generar_qr_png(carga_qr, str(ruta_qr))
    print(f"[QR] Generado: {ruta_qr}")
    print(f"     Contenido: {carga_qr}")


def main():
    parser = argparse.ArgumentParser(description="Convertidor de Packs y Generador de QR para Ajedrez 3DS")
    parser.add_argument("--generar-qr-cia", action="store_true",
                        help="Genera docs/qr_cia.png apuntando al ultimo Release .cia del repositorio.")
    parser.add_argument("--id", help="Identificador corto del pack (ej. retro_8bit)")
    parser.add_argument("--nombre", help="Nombre visible del pack (ej. 'Pack Retro')")
    parser.add_argument("--entrada", help="Carpeta con audio/ (.wav/.mp3/.ogg) y/o sprites/ (piezas, cosmeticos, menu)")
    parser.add_argument("--salida", help="Carpeta destino (por defecto: packs/<id>)")
    parser.add_argument("--usuario", help="Usuario u organizacion de GitHub (auto-detectado si se omite)")
    parser.add_argument("--repo", help="Nombre del repositorio en GitHub (auto-detectado si se omite)")
    parser.add_argument("--rama", default="main", help="Rama de GitHub Raw (por defecto: main)")

    args = parser.parse_args()

    if args.generar_qr_cia:
        usuario, repo = args.usuario, args.repo
        if not usuario or not repo:
            det_u, det_r = detectar_repo_git()
            usuario = usuario or det_u
            repo = repo or det_r
        if not usuario or not repo:
            print("ERROR: No se pudo detectar el remoto de GitHub. Usa --usuario y --repo.")
            sys.exit(1)
        url_cia = f"https://github.com/{usuario}/{repo}/releases/latest/download/chess_3ds.cia"
        generar_qr_png(url_cia, "docs/qr_cia.png")
        print(f"[QR FBI] Generado docs/qr_cia.png -> {url_cia}")
        return

    if not args.id or not args.entrada:
        parser.print_help()
        sys.exit(1)

    construir_pack(args)


if __name__ == "__main__":
    main()
