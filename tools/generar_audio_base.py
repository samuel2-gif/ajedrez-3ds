#!/usr/bin/env python3
"""
Generador de audio base CC0 (dominio publico) para Ajedrez 3DS.

Produce archivos WAV PCM de 16 bits, mono, 22050 Hz (ligeros para la memoria
lineal de Old 3DS y compatibles directamente con ndsp de libctru) dentro de
romfs/audio/:
  - SFX: clic.wav, mover.wav, captura.wav, jaque.wav, coronacion.wav, error.wav, victoria.wav
  - Musica en bucle: musica_menu.wav, musica_partida.wav
"""

import math
import struct
import wave
from pathlib import Path


FRECUENCIA_SFX    = 22050
FRECUENCIA_MUSICA = 16000
FRECUENCIA        = FRECUENCIA_SFX
CARPETA_AUDIO     = Path(__file__).resolve().parent.parent / "romfs" / "audio"


def guardar_wav_mono_16bit(nombre: str, muestras, frecuencia: int = FRECUENCIA_SFX) -> None:
    CARPETA_AUDIO.mkdir(parents=True, exist_ok=True)
    ruta = CARPETA_AUDIO / nombre
    with wave.open(str(ruta), "wb") as archivo:
        archivo.setnchannels(1)
        archivo.setsampwidth(2)
        archivo.setframerate(frecuencia)
        datos = bytearray()
        for valor in muestras:
            recortado = max(-0.95, min(0.95, valor))
            datos.extend(struct.pack("<h", int(recortado * 32767)))
        archivo.writeframes(bytes(datos))


def sintetizar_nota(frecuencia_hz: float, duracion_s: float, volumen: float = 0.45,
                    forma: str = "triangulo", decaimiento: float = 6.0):
    total = int(FRECUENCIA * duracion_s)
    salida = []
    for i in range(total):
        t = i / FRECUENCIA
        ataque = min(1.0, i / max(1, int(FRECUENCIA * 0.008)))
        envolvente = ataque * math.exp(-decaimiento * t)
        fase = (frecuencia_hz * t) % 1.0

        if forma == "triangulo":
            onda = 4.0 * abs(fase - 0.5) - 1.0
        elif forma == "cuadrada_suave":
            onda = 0.6 * math.sin(2.0 * math.pi * fase) + 0.25 * math.sin(6.0 * math.pi * fase)
        else:
            onda = math.sin(2.0 * math.pi * fase)

        salida.append(onda * envolvente * volumen)
    return salida


def generar_golpe_madera(frecuencia_base: float, duracion_s: float, volumen: float = 0.70):
    """Simula un golpe seco y calido de pieza de ajedrez sobre tablero de madera."""
    total = int(FRECUENCIA * duracion_s)
    salida = []
    for i in range(total):
        t = i / FRECUENCIA
        # Descenso rapido de tono para simular percusion organica
        freq = frecuencia_base * math.exp(-14.0 * t) + 75.0
        env_cuerpo = math.exp(-32.0 * t)
        env_ataque = math.exp(-110.0 * t)
        cuerpo = math.sin(2.0 * math.pi * freq * t) * env_cuerpo
        clic = math.sin(2.0 * math.pi * (frecuencia_base * 2.7) * t) * env_ataque * 0.45
        salida.append((cuerpo + clic) * volumen)
    return salida


def generar_arpegio(notas_hz, duracion_nota_s: float, volumen: float = 0.45, forma: str = "triangulo"):
    muestras = []
    for nota in notas_hz:
        muestras.extend(sintetizar_nota(nota, duracion_nota_s, volumen=volumen, forma=forma, decaimiento=5.5))
    return muestras


def generar_bucle_tranquilo(acordes_hz, tiempo_paso_s: float, volumen: float = 0.22,
                            frecuencia: int = FRECUENCIA_MUSICA):
    """Genera un bucle musical suave a 16 kHz mono para ahorrar ~27% de Linear RAM en 3DS."""
    muestras = []
    for acorde in acordes_hz:
        total_paso = int(frecuencia * tiempo_paso_s)
        for i in range(total_paso):
            t = i / frecuencia
            ataque = min(1.0, i / max(1, int(frecuencia * 0.025)))
            salida_suave = min(1.0, (total_paso - 1 - i) / max(1, int(frecuencia * 0.03)))
            env = ataque * salida_suave * math.exp(-1.8 * t)

            suma = 0.0
            for idx, freq in enumerate(acorde):
                peso = 0.55 if idx == 0 else 0.30
                fase = (freq * t) % 1.0
                tri = 4.0 * abs(fase - 0.5) - 1.0
                sen = math.sin(2.0 * math.pi * freq * t)
                suma += (0.5 * tri + 0.5 * sen) * peso

            muestras.append(suma * env * volumen)
    return muestras


def main() -> None:
    print("Generando efectos de sonido (SFX) CC0 en romfs/audio/...")
    guardar_wav_mono_16bit("clic.wav", sintetizar_nota(740.0, 0.06, volumen=0.35, forma="triangulo", decaimiento=28.0))
    guardar_wav_mono_16bit("mover.wav", generar_golpe_madera(290.0, 0.10, volumen=0.72))
    guardar_wav_mono_16bit("captura.wav", generar_golpe_madera(210.0, 0.14, volumen=0.82))
    guardar_wav_mono_16bit("jaque.wav", generar_arpegio([587.33, 880.0], 0.11, volumen=0.45, forma="cuadrada_suave"))
    guardar_wav_mono_16bit("coronacion.wav", generar_arpegio([523.25, 659.25, 783.99, 1046.50], 0.09, volumen=0.45))
    guardar_wav_mono_16bit("error.wav", generar_arpegio([220.0, 185.0], 0.09, volumen=0.40, forma="cuadrada_suave"))
    guardar_wav_mono_16bit("victoria.wav", generar_arpegio([523.25, 659.25, 783.99, 1046.50, 783.99, 1046.50], 0.13, volumen=0.48))

    print("Generando bucles de musica tranquilos en romfs/audio/...")
    # Progresion calida en Do mayor / La menor para el menu principal (~4.8 s)
    acordes_menu = [
        (261.63, 329.63, 392.00), # C
        (329.63, 392.00, 523.25), # C inversion
        (220.00, 261.63, 329.63), # Am
        (261.63, 329.63, 440.00), # Am inversion
        (174.61, 220.00, 261.63), # F
        (220.00, 261.63, 349.23), # F inversion
        (196.00, 246.94, 293.66), # G
        (246.94, 293.66, 392.00), # G inversion
    ]
    guardar_wav_mono_16bit("musica_menu.wav",
                           generar_bucle_tranquilo(acordes_menu, 0.55, volumen=0.22, frecuencia=FRECUENCIA_MUSICA),
                           frecuencia=FRECUENCIA_MUSICA)

    # Progresion minimalista y serena para concentrarse en la partida (~5.6 s)
    acordes_partida = [
        (220.00, 329.63),         # A5
        (246.94, 329.63),         # B - E
        (261.63, 392.00),         # C - G
        (293.66, 392.00),         # D - G
        (220.00, 329.63),         # A - E
        (196.00, 293.66),         # G - D
        (174.61, 261.63),         # F - C
        (196.00, 246.94),         # G - B
    ]
    guardar_wav_mono_16bit("musica_partida.wav",
                           generar_bucle_tranquilo(acordes_partida, 0.65, volumen=0.18, frecuencia=FRECUENCIA_MUSICA),
                           frecuencia=FRECUENCIA_MUSICA)

    # Audio corto de banner HOME Menu (gfx/sistema/banner.wav, ~2.4 s calido y limpio)
    carpeta_sistema = Path(__file__).resolve().parent.parent / "gfx" / "sistema"
    carpeta_sistema.mkdir(parents=True, exist_ok=True)
    muestras_banner = generar_arpegio([261.63, 329.63, 392.00, 523.25, 659.25], 0.34, volumen=0.42, forma="triangulo")
    muestras_banner.extend(sintetizar_nota(523.25, 0.70, volumen=0.38, forma="seno", decaimiento=3.2))
    ruta_banner = carpeta_sistema / "banner.wav"
    with wave.open(str(ruta_banner), "wb") as archivo:
        archivo.setnchannels(1)
        archivo.setsampwidth(2)
        archivo.setframerate(FRECUENCIA_SFX)
        datos = bytearray()
        for valor in muestras_banner:
            recortado = max(-0.95, min(0.95, valor))
            datos.extend(struct.pack("<h", int(recortado * 32767)))
        archivo.writeframes(bytes(datos))
    print("Audio base y banner.wav generados correctamente.")


if __name__ == "__main__":
    main()
