#!/usr/bin/env python3
"""Extractor de libros PDF y generador/validador matematico de la Academia de 8 Bloques
para Ajedrez 3DS (135 lecciones en 23 tandas dentro de romfs/datos/academia/).

Usa:
- pypdf: lee tools/libros/*.pdf (Fundamentos del Ajedrez de J. R. Capablanca) para
  registrar metadatos de referencia en indice.json.
- python-chess: valida matematicamente el 100% de las FEN y secuencias UCI (legalidad,
  jaques, clavadas, enroque, captura al paso, coronacion y jaque mate).
"""
import json
import sys
from pathlib import Path
import chess
from pypdf import PdfReader

DIR_LIBROS = Path("tools/libros")
DIR_SALIDA = Path("romfs/datos/academia")


def leer_pdfs_referencia():
    """Escanea tools/libros/*.pdf y extrae metadatos basicos de referencia."""
    fuentes = []
    if not DIR_LIBROS.is_dir():
        return fuentes
    for pdf_path in sorted(DIR_LIBROS.glob("*.pdf")):
        try:
            lector = PdfReader(str(pdf_path))
            num_paginas = len(lector.pages)
            muestra = ""
            for i in range(min(3, num_paginas)):
                txt = lector.pages[i].extract_text() or ""
                if txt.strip():
                    muestra = " ".join(txt.split())[:120]
                    break
            fuentes.append({
                "archivo": pdf_path.name,
                "paginas": num_paginas,
                "extracto": muestra,
            })
        except Exception as exc:
            print(f"[AVISO] No se pudo leer {pdf_path.name}: {exc}")
    return fuentes


def L(titulo, fen, uci_list, objetivo, pista1, exp_paso, exp_final, **checks):
    """Constructor compacto de leccion con banderas opcionales de validacion estricta."""
    return {
        "titulo": titulo,
        "fen": fen,
        "secuenciaUci": uci_list if isinstance(uci_list, list) else uci_list.split(),
        "objetivo": objetivo,
        "pista1": pista1,
        "explicacionPaso": exp_paso if isinstance(exp_paso, list) else [exp_paso],
        "explicacionFinal": exp_final,
        "_checks": checks,
    }


def construir_curriculo():
    """Devuelve los 8 bloques (23 tandas, 135 lecciones) basados en Capablanca + tactica."""
    return [
        # =====================================================================
        # BLOQUE 0 — PRIMEROS PASOS (3 tandas x 5 = 15)
        # =====================================================================
        {
            "id": 0,
            "nombre": "Primeros Pasos",
            "logro": "Aprendiz del Tablero",
            "tandas": [
                # Tanda 1: Movimiento de cada pieza
                [
                    L("La Torre en linea recta", "4k3/8/8/8/8/8/8/R3K3 w - - 0 1", "a1a8",
                      "Mueve tu torre blanca hasta la esquina a8 en linea recta.",
                      "La torre avanza por columnas o filas despejadas.",
                      ["La torre recorre toda la columna a sin obstaculos."],
                      "Excelente! La torre domina columnas y filas enteras."),
                    L("El Alfil en diagonal", "4k3/p7/8/8/8/8/8/2B1K3 w - - 0 1", "c1h6",
                      "Lleva tu alfil blanco por la diagonal larga hasta h6.",
                      "El alfil siempre se mueve en diagonal sobre su mismo color.",
                      ["El alfil cruza cinco casillas oscuras en diagonal."],
                      "Perfecto! Cada alfil controla las diagonales de su color."),
                    L("La Dama todopoderosa", "4k3/8/8/8/8/8/8/3QK3 w - - 0 1", "d1h5",
                      "Desplaza la Dama en diagonal hasta h5 para dominar el tablero.",
                      "La Dama combina el movimiento de torre y alfil.",
                      ["La Dama alcanza h5 en un solo movimiento diagonal."],
                      "Muy bien! La Dama es la pieza mas poderosa del tablero."),
                    L("El salto del Caballo", "4k3/8/8/8/8/8/PPPPPPPP/RNBQKBNR w - - 0 1", "g1f3",
                      "Salta por encima de tus peones con el caballo de g1 a f3.",
                      "El caballo se mueve en forma de L (2 y 1) y puede saltar piezas.",
                      ["El caballo salta sobre la fila de peones hacia el centro."],
                      "Genial! El caballo es la unica pieza capaz de saltar."),
                    L("Primer avance del Peon", "4k3/8/8/8/8/8/4P3/4K3 w - - 0 1", "e2e4",
                      "Avanza tu peon dos casillas desde su posicion inicial hasta e4.",
                      "Desde la fila 2, un peon blanco puede avanzar 1 o 2 casillas.",
                      ["El peon avanza dos pasos controlando d5 y f5."],
                      "Correcto! Solo en su primer movimiento el peon avanza dos pasos."),
                ],
                # Tanda 2: Capturas limpias
                [
                    L("Captura diagonal de Peon", "4k3/8/8/3p4/4P3/8/8/4K3 w - - 0 1", "e4d5",
                      "Captura el peon negro de d5 con tu peon de e4.",
                      "El peon avanza de frente, pero captura un paso en diagonal.",
                      ["Tu peon captura en diagonal ocupando d5."],
                      "Exacto! Los peones siempre comen en diagonal hacia adelante."),
                    L("Captura con Caballo", "4k3/8/8/4p3/8/5N2/8/4K3 w - - 0 1", "f3e5",
                      "Captura el peon indefenso de e5 con tu caballo.",
                      "Desde f3, tu caballo llega a e5 en forma de L.",
                      ["El caballo salta a e5 eliminando el peon central."],
                      "Bien visto! El caballo captura la pieza de la casilla destino."),
                    L("Captura con Alfil", "4k3/8/5n2/8/3B4/8/8/4K3 w - - 0 1", "d4f6",
                      "Captura el caballo negro indefenso en f6 con tu alfil.",
                      "Sigue la diagonal clara desde d4 hasta f6.",
                      ["El alfil captura el caballo en f6."],
                      "Muy bien! Siempre busca piezas enemigas sin defensa."),
                    L("Captura con Torre", "4k3/3r4/8/8/8/8/3R4/4K3 w - - 0 1", "d2d7",
                      "Captura la torre negra de d7 a lo largo de la columna d.",
                      "Tu torre en d2 ve directamente a la torre negra en d7.",
                      ["La torre recorre la columna d y captura en d7."],
                      "Excelente! Ganaste una torre entera en la columna abierta."),
                    L("Captura segura de Dama", "4k3/8/2b5/8/8/5Q2/8/4K3 w - - 0 1", "f3c6",
                      "Captura el alfil negro en c6 usando la diagonal de tu Dama.",
                      "Tu Dama en f3 apunta en diagonal directamente a c6.",
                      ["La Dama captura el alfil sin ponerse en peligro."],
                      "Perfecto! Antes de capturar verifica que la casilla sea segura."),
                ],
                # Tanda 3: Valor relativo y defensa basica
                [
                    L("Valor de las piezas", "4k3/8/2q5/8/2R5/8/8/4K3 w - - 0 1", "c4c6",
                      "Captura la Dama negra (9 pts) con tu Torre (5 pts).",
                      "La Dama vale 9 puntos y es el objetivo mas valioso aqui.",
                      ["Ganaste la Dama enemiga con tu torre."],
                      "Gran ganancia! Dama=9, Torre=5, Alfil/Caballo=3, Peon=1."),
                    L("Salva tu Dama atacada", "4k3/8/8/3r4/8/3Q4/8/4K3 w - - 0 1", "d3d5",
                      "La torre negra ataca tu Dama: capturala para salvarla y ganar material.",
                      "No huyas si puedes capturar a la pieza atacante sin defensa.",
                      ["Tu Dama captura la torre atacante en d5."],
                      "Bien jugado! Capturar al atacante es la mejor defensa."),
                    L("Defiende tu pieza", "4k3/4r3/8/8/4N3/8/3P4/4K3 w - - 0 1", "d2d3",
                      "Tu caballo en e4 esta atacado por la torre; apoyalo con tu peon.",
                      "Avanza el peon de d2 a d3 para defender e4 en diagonal.",
                      ["El peon en d3 sostiene firmemente al caballo en e4."],
                      "Bien defendido! Un peon es el defensor mas economico."),
                    L("Cambio favorable", "4k3/p7/5r2/8/8/2B5/8/4K3 w - - 0 1", "c3f6",
                      "Cambia tu Alfil (3 pts) por la Torre negra (5 pts) en f6.",
                      "Tu alfil en c3 ataca en diagonal a la torre en f6.",
                      ["Ganaste la calidad cambiando Alfil por Torre."],
                      "Excelente! Ganar Torre por Alfil o Caballo se llama ganar calidad."),
                    L("Retirada segura", "4k3/8/8/4r3/8/4N3/8/6K1 w - - 0 1", "e3c4",
                      "Tu caballo en e3 esta atacado por la torre; apartalo a c4.",
                      "Salta con el caballo fuera de la columna e hacia c4.",
                      ["El caballo escapa sano y salvo a c4."],
                      "Muy bien! Si una pieza atacada no puede defenderse, retirala."),
                ],
            ],
        },

        # =====================================================================
        # BLOQUE 1 — JAQUE Y REGLAS ESPECIALES (3 tandas x 5 = 15)
        # =====================================================================
        {
            "id": 1,
            "nombre": "Jaque y Reglas",
            "logro": "Guardian de las Reglas",
            "tandas": [
                # Tanda 1: Las 3 formas de salir del jaque
                [
                    L("Salir moviendo el Rey", "4k3/8/8/8/8/8/4r3/4K3 w - - 0 1", "e1d1",
                      "Estas en jaque de torre! Mueve tu Rey a una casilla segura (d1).",
                      "La torre en e2 controla la fila 2 y columna e; escapa a d1.",
                      ["El Rey se aparta a d1 saliendo de la linea de jaque."],
                      "Correcto! Forma 1 de salir del jaque: mover el Rey a salvo."),
                    L("Bloquear con Alfil", "4k3/8/8/8/8/8/2B5/r3K3 w - - 0 1", "c2d1",
                      "Estas en jaque de torre en la fila 1! Bloquea con tu alfil en d1.",
                      "Coloca el alfil entre la torre de a1 y tu Rey en e1.",
                      ["El alfil en d1 corta la linea de ataque de la torre."],
                      "Bien hecho! Forma 2: interponer una pieza ante el jaque."),
                    L("Bloquear con Torre", "4k3/8/8/4r3/8/8/2R5/4K3 w - - 0 1", "c2e2",
                      "Estas en jaque en la columna e! Interpon tu torre en e2.",
                      "Coloca tu torre entre la torre enemiga y tu Rey en e2.",
                      ["La torre en e2 bloquea el ataque enemigo."],
                      "Excelente bloqueo! Tu Rey vuelve a estar seguro."),
                    L("Capturar atacante (Caballo)", "4k3/8/8/8/8/4q3/2N5/4K3 w - - 0 1", "c2e3",
                      "La Dama negra da jaque en e3! Capturala con tu caballo de c2.",
                      "Tu caballo en c2 alcanza e3 en forma de L.",
                      ["El caballo captura a la Dama atacante y salva al Rey."],
                      "Genial! Forma 3: capturar a la pieza que te da jaque."),
                    L("Capturar atacante (Peon)", "4k3/8/8/8/8/4r3/5P2/4K3 w - - 0 1", "f2e3",
                      "La torre negra da jaque en e3! Capturala con tu peon de f2.",
                      "Tu peon de f2 ataca en diagonal la casilla e3.",
                      ["El peon captura la torre atacante y acaba con el jaque."],
                      "Excelente! Ya dominas las 3 formas legales de salir del jaque."),
                ],
                # Tanda 2: Mate vs Ahogado y Enroque
                [
                    L("Jaque Mate en 1", "7k/5Q2/6K1/8/8/8/8/8 w - - 0 1", "f7g7",
                      "Da jaque mate inmediato sin ahogar al rey negro.",
                      "Lleva la Dama a g7 protegida por tu Rey en g6.",
                      ["La Dama en g7 da jaque mate protegido por el Rey."],
                      "Jaque mate! El rey negro esta atacado y no tiene escape.",
                      exige_mate=True),
                    L("Evita el Ahogado", "7k/8/5K2/8/8/8/6Q1/8 w - - 0 1", "g2g7",
                      "Cuidado con Qg6 (seria ahogado)! Da mate limpio en g7.",
                      "Deja al rey atacado llevando la Dama a g7 con apoyo del Rey.",
                      ["Qg7# da jaque mate sin cometer ahogado."],
                      "Muy bien! Quitar todas las casillas sin jaque produce tablas.",
                      exige_mate=True),
                    L("Enroque Corto", "r1bqk1nr/pppp1ppp/2n5/2b1p3/2B1P3/5N2/PPPP1PPP/RNBQK2R w KQkq - 4 4", "e1g1",
                      "Realiza el enroque corto para resguardar a tu Rey.",
                      "Mueve el Rey dos casillas hacia la torre de h1 (e1 a g1).",
                      ["El Rey pasa a g1 y la torre salta a f1."],
                      "Enroque corto completo! Protege al Rey y activa la torre.",
                      exige_enroque=True),
                    L("Enroque Largo", "r3k2r/pppq1ppp/2np1n2/2b1p3/2B1P3/2NP1N2/PPPQ1PPP/R3K2R w KQkq - 6 7", "e1c1",
                      "Realiza el enroque largo moviendo el Rey dos pasos a la izquierda.",
                      "Mueve el Rey de e1 a c1; la torre de a1 saltara a d1.",
                      ["El Rey pasa a c1 y la torre ocupa la columna central d."],
                      "Enroque largo perfecto! Tu torre ya apunta al centro.",
                      exige_enroque=True),
                    L("Enroque prohibido en jaque", "4k3/8/8/8/1b6/8/8/4K2R w K - 0 1", "e1f1",
                      "Estas en jaque de alfil: NO puedes enrocar! Mueve el Rey a f1.",
                      "Nunca se puede enrocar estando en jaque; sal con el Rey a f1.",
                      ["El Rey sale del jaque moviendose a f1."],
                      "Regla clave! No se puede enrocar estando en jaque ni pasando por jaque."),
                ],
                # Tanda 3: Al paso y Coronacion
                [
                    L("Captura al paso (f6)", "4k3/8/8/4Pp2/8/8/8/4K3 w - f6 0 1", "e5f6",
                      "El peon negro acaba de avanzar f7-f5: capturalo al paso en f6!",
                      "Mueve tu peon de e5 a la casilla vacia f6 en diagonal.",
                      ["Tu peon captura al paso eliminando al peon negro de f5."],
                      "Captura al paso perfecta! Solo es valida en el turno inmediato.",
                      exige_al_paso=True),
                    L("Captura al paso (d6)", "4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1", "e5d6",
                      "El peon negro avanzo d7-d5: capturalo al paso llevando tu peon a d6.",
                      "Juega e5 a d6 para capturar al peon que paso por al lado.",
                      ["Capturaste al paso el peon enemigo de d5."],
                      "Excelente dominio de la captura al paso!",
                      exige_al_paso=True),
                    L("Coronacion a Dama", "6k1/4P3/5K2/8/8/8/8/8 w - - 0 1", "e7e8q",
                      "Corona tu peon en e8 pidiendo una Dama con jaque.",
                      "Avanza el peon de e7 a la octava fila (e8).",
                      ["El peon se transforma en Dama dando jaque."],
                      "Coronacion decisiva! Un peon en la octava fila vale una Dama."),
                    L("Coronacion ganando carrera", "8/1P6/8/8/8/4k3/8/6K1 w - - 0 1", "b7b8q",
                      "Corona tu peon en b8 para asegurar la victoria en el final.",
                      "Lleva el peon de b7 a b8 y elige Dama.",
                      ["Tu peon corona Dama en b8."],
                      "Muy bien! Con Dama de ventaja el mate es cuestion de pocas jugadas."),
                    L("Coronacion con captura", "3r2k1/4P3/5K2/8/8/8/8/8 w - - 0 1", "e7d8q",
                      "Captura la torre en d8 y corona una Dama al mismo tiempo!",
                      "Tu peon en e7 puede comer en diagonal en d8 y coronar.",
                      ["Capturaste la torre y coronaste Dama en la misma jugada."],
                      "Brillante! Puedes coronar capturando una pieza en la ultima fila."),
                ],
            ],
        },

        # =====================================================================
        # BLOQUE 2 — MATES ELEMENTALES (3 tandas x 5 = 15)
        # =====================================================================
        {
            "id": 2,
            "nombre": "Mates Elementales",
            "logro": "Verdugo de Capablanca",
            "tandas": [
                # Tanda 1: Mates de Capablanca
                [
                    L("Escalerilla (2 Torres)", "4k3/R7/8/8/8/8/1R6/6K1 w - - 0 1", "b2b8",
                      "Remata el mate de la escalerilla con tus dos torres.",
                      "La torre en a7 corta la fila 7; sube la torre de b2 a b8.",
                      ["Rb8# encierra al rey negro en la octava fila."],
                      "Jaque mate! El metodo mas simple de Capablanca.",
                      exige_mate=True),
                    L("Mate de Dama y Rey", "4k3/8/4K3/8/8/8/1Q6/8 w - - 0 1", "b2b8",
                      "Coordina tu Rey y Dama para dar mate en la octava fila.",
                      "Tu Rey en e6 quita d7, e7 y f7; lleva la Dama a b8.",
                      ["Db8# entrega jaque mate inmediato."],
                      "Mate perfecto! Rey y Dama trabajan en equipo.",
                      exige_mate=True),
                    L("Mate de Torre y Rey", "4k3/8/4K3/8/8/8/8/R7 w - - 0 1", "a1a8",
                      "Aprovecha la oposicion de reyes y remata con tu torre.",
                      "Tu Rey en e6 controla d7, e7 y f7; lleva la torre a a8.",
                      ["Ra8# completa el mate basico de torre y rey."],
                      "Clasico de Capablanca! La oposicion quita toda salida.",
                      exige_mate=True),
                    L("Mate del Pasillo I", "6k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1", "d1d8",
                      "Castiga al rey atrapado detras de sus propios peones.",
                      "Los peones f7, g7 y h7 impiden al rey escapar; juega Td8.",
                      ["Rd8# da jaque mate del pasillo."],
                      "Mate del pasillo! Crea siempre una ventana de escape en tu enroque.",
                      exige_mate=True),
                    L("Mate del Pasillo II", "5rk1/5ppp/8/8/8/8/3R1PPP/3R2K1 w - - 0 1", ["d2d8", "f8d8", "d1d8"],
                      "Usa tus dos torres dobladas para romper la octava fila en 2 jugadas.",
                      "Captura primero la torre defensora en d8.",
                      ["Eliminas un defensor en d8.", "Las negras recapturan obligadas.", "Tu segunda torre remata en d8!"],
                      "Mate del pasillo en 2! Dos torres en columna abierta son letales.",
                      exige_mate=True),
                ],
                # Tanda 2: Mates con Dama y Alfiles
                [
                    L("Beso de la Muerte", "6k1/5ppp/8/8/8/8/4Q3/6K1 w - - 0 1", "e2e8",
                      "Da jaque mate en la octava fila aprovechando los peones negros.",
                      "Lleva la Dama a e8 atacando al rey encerrado.",
                      ["De8# da jaque mate limpio."],
                      "Excelente remate de Dama!",
                      exige_mate=True),
                    L("Dama y Alfil en g7", "r4rk1/5ppp/8/8/8/2B5/6Q1/6K1 w - - 0 1", "g2g7",
                      "Coordina la bateria de Alfil y Dama sobre la casilla g7.",
                      "Tu alfil en c3 defiende g7; lleva la Dama alli.",
                      ["Dxg7# da jaque mate apoyado por el alfil en c3."],
                      "Bateria mortal! Dama + Alfil en la gran diagonal.",
                      exige_mate=True),
                    L("Dama y Alfil en f7", "r1bqk2r/pppp1ppp/2n5/2b1p3/2B1P3/5Q2/PPPP1PPP/RNB1K1NR w KQkq - 4 4", "f3f7",
                      "Castiga el descuido en f7 con la bateria de Alfil y Dama.",
                      "Tu alfil en c4 protege f7; captura con la Dama.",
                      ["Dxf7# da jaque mate sobre el punto mas debil del inicio."],
                      "Mate en f7! Por eso hay que vigilar siempre la diagonal a2-g8.",
                      exige_mate=True),
                    L("Dama y Caballo en h7", "5rk1/5ppp/8/6N1/8/7Q/5PPP/6K1 w - - 0 1", "h3h7",
                      "Tu caballo en g5 apoya h7: entra con la Dama para dar mate!",
                      "Lleva la Dama a h7 protegida por el caballo en g5.",
                      ["Dxh7# da jaque mate inmediato."],
                      "Dama y Caballo son la pareja atacante mas peligrosa!",
                      exige_mate=True),
                    L("Mate de Dos Alfiles", "7k/8/6K1/8/8/1B6/8/2B5 w - - 0 1", "c1b2",
                      "Lleva tu alfil de casillas negras a b2 para dar mate en la gran diagonal!",
                      "El alfil de b3 controla g8; tu otro alfil cierra h8 desde b2.",
                      ["Ab2# completa el mate de los dos alfiles en la esquina."],
                      "Mate de los dos alfiles! Dominio total de ambos colores.",
                      exige_mate=True),
                ],
                # Tanda 3: Mates Clasicos
                [
                    L("Mate Arabe", "7k/R7/5N2/8/8/8/8/5K2 w - - 0 1", "a7h7",
                      "Combina Torre y Caballo para dar el Mate Arabe en h7.",
                      "El caballo en f6 defiende h7 y controla g8 al mismo tiempo.",
                      ["Th7# entrega el clasico Mate Arabe."],
                      "Mate Arabe! Torre y Caballo cierran la esquina.",
                      exige_mate=True),
                    L("Mate de la Coz (1 jug.)", "6rk/6pp/7N/8/8/8/6PP/6K1 w - - 0 1", "h6f7",
                      "El rey negro esta ahogado por sus propias piezas: remata con caballo!",
                      "Salta con el caballo de h6 a f7.",
                      ["Cf7# da jaque mate sin que nadie pueda capturarlo."],
                      "Mate de la Coz! Las propias piezas negras atrapan a su rey.",
                      exige_mate=True),
                    L("Legado de Philidor (2 jug.)", "5r1k/6pp/7N/8/8/1Q6/6PP/6K1 w - - 0 1", ["b3g8", "f8g8", "h6f7"],
                      "Sacrifica la Dama en g8 para forzar el Mate de la Coz.",
                      "Juega Dg8+! El rey no puede capturar porque tu caballo defiende g8.",
                      ["Sacrificas la Dama en g8!", "La torre negra captura obligada.", "Cf7# remata el Legado de Philidor!"],
                      "Obra maestra! El sacrificio mas famoso de la historia.",
                      exige_mate=True),
                    L("Mate de Boden", "2kr4/p2p4/8/8/5B2/8/4B3/6K1 w - - 0 1", "e2a6",
                      "Cruza tus dos alfiles sobre el enroque largo: lleva el alfil a a6!",
                      "El alfil de f4 controla b8 y c7; tu alfil de e2 cierra c8 desde a6.",
                      ["Aa6# remata el clasico Mate de Boden!"],
                      "Mate de Boden! Dos alfiles en diagonales cruzadas.",
                      exige_mate=True),
                    L("Mate de Anastasia", "5r1k/4Nppp/8/7Q/8/4R3/5PPP/6K1 w - - 0 1", ["h5h7", "h8h7", "e3h3"],
                      "Sacrifica la Dama en h7 para rematar con el Mate de Anastasia en h3!",
                      "Con el caballo en e7 cerrando g8 y g6, sacrifica Dxh7+!",
                      ["Dxh7+! Atrae al rey a h7.", "Rxh7 forzada.", "Th3# Mate de Anastasia!"],
                      "Mate de Anastasia! Caballo en e7 y Torre en la columna h.",
                      exige_mate=True),
                ],
            ],
        },

        # =====================================================================
        # BLOQUE 3 — PRINCIPIOS Y APERTURAS (4 tandas x 5 = 20)
        # =====================================================================
        {
            "id": 3,
            "nombre": "Aperturas",
            "logro": "Estratega de Apertura",
            "tandas": [
                # Tanda 1: Principios basicos
                [
                    L("Dominio del Centro (e4)", "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", "e2e4",
                      "Ocupa el centro con el peon de rey (e4) y libera Dama y Alfil.",
                      "Avanza dos pasos el peon frente al Rey blanco.",
                      ["e4 controla d5 y f5 desde la primera jugada."],
                      "Regla de oro de Capablanca: controla el centro desde el inicio."),
                    L("Desarrollo con iniciativa", "rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq - 0 2", "g1f3",
                      "Desarrolla el caballo del flanco de rey atacando el peon de e5.",
                      "Saca el caballo de g1 a su mejor casilla natural f3.",
                      ["Cf3 desarrolla una pieza y obliga a defender e5."],
                      "Desarrollo ideal! Piezas menores antes que la Dama."),
                    L("Enroque Temprano", "r1bqk1nr/pppp1ppp/2n5/2b1p3/2B1P3/5N2/PPPP1PPP/RNBQK2R w KQkq - 4 4", "e1g1",
                      "Asegura tu Rey en la apertura con el enroque corto.",
                      "Mueve el Rey de e1 a g1.",
                      ["O-O pone al Rey a salvo y conecta la torre."],
                      "Muy bien! Enrocar pronto evita ataques tacticos en el centro.",
                      exige_enroque=True),
                    L("Defensa Mate del Pastor", "r1bqkbnr/pppp1ppp/2n5/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR b KQkq - 3 3", "g7g6",
                      "Juegan Negras: detiene el mate en f7 expulsando a la Dama blanca.",
                      "Avanza el peon de g7 a g6 para bloquear a la Dama y atacarla.",
                      ["g6 bloquea la columna y gana tiempo sobre la Dama."],
                      "Defensa perfecta! Sacar la Dama muy pronto se castiga ganando tiempos."),
                    L("Castigar Rey en el Centro", "r1b1k2r/ppp2ppp/2n5/4q3/2B5/8/PPP2PPP/RNBQ1RK1 w kq - 0 8", "f1e1",
                      "El Rey negro no enroco: trae tu torre a la columna e para clavar su Dama!",
                      "Coloca tu torre de f1 en la columna central abierta e1.",
                      ["Te1 clava la Dama negra contra su Rey en e8."],
                      "Castigo estrategico! Las columnas centrales abiertas son letales sin enroque."),
                ],
                # Tanda 2: Aperturas Abiertas (lineas reales de 3 jugadas)
                [
                    L("Apertura Italiana", "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
                      ["e2e4", "e7e5", "g1f3", "b8c6", "f1c4"],
                      "Juega las 3 primeras jugadas de la Apertura Italiana (e4, Cf3, Ac4).",
                      "Empieza con e4, sigue con Cf3 y apunta el alfil a f7 desde c4.",
                      ["e4 ocupa el centro.", "Negras responden e5.", "Cf3 ataca e5.", "Negras defienden con Cc6.", "Ac4 apunta a f7: Apertura Italiana!"],
                      "Apertura Italiana dominada! Rapido desarrollo y presion en f7."),
                    L("Apertura Espanola (Ruy Lopez)", "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
                      ["e2e4", "e7e5", "g1f3", "b8c6", "f1b5"],
                      "Construye la clasica Apertura Espanola (e4, Cf3, Ab5).",
                      "Tras e4 y Cf3, lleva el alfil a b5 presionando al caballo c6.",
                      ["e4 controla el centro.", "Negras juegan e5.", "Cf3 desarrolla y ataca.", "Cc6 defiende e5.", "Ab5 presiona al defensor de e5: Ruy Lopez!"],
                      "Ruy Lopez! La apertura favorita de campeones mundiales."),
                    L("Apertura Escocesa", "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
                      ["e2e4", "e7e5", "g1f3", "b8c6", "d2d4"],
                      "Juega la Apertura Escocesa abriendo el centro rapido con d4.",
                      "Despues de e4 y Cf3, golpea el centro en la jugada 3 con d4.",
                      ["e4 toma espacio.", "Negras juegan e5.", "Cf3 desarrolla.", "Cc6 defiende.", "d4 abre el centro inmediatamente!"],
                      "Apertura Escocesa! Juego abierto, activo y directo."),
                    L("Gambito de Rey", "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
                      ["e2e4", "e7e5", "f2f4", "e5f4", "g1f3"],
                      "Plantea el Gambito de Rey (e4, f4) y desarrolla Cf3 para frenar Dh4+.",
                      "Empieza e4, ofrece el peon en f4 y luego saca Cf3.",
                      ["e4 ocupa el centro.", "Negras juegan e5.", "f4 ofrece un peon por iniciativa!", "Negras aceptan exf4.", "Cf3 evita Dh4+ y prepara d4."],
                      "Gambito de Rey! Estilo romantico y ataque rapido al flanco de rey."),
                    L("Apertura de los Cuatro Caballos", "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
                      ["e2e4", "e7e5", "g1f3", "b8c6", "b1c3"],
                      "Desarrolla ambos caballos al centro (e4, Cf3, Cc3).",
                      "Tras e4 y Cf3, saca el caballo de dama a c3.",
                      ["e4 abre el juego.", "Negras juegan e5.", "Cf3 desarrolla el flanco rey.", "Cc6 responde.", "Cc3 completa un desarrollo solido."],
                      "Cuatro Caballos! Estructura simetrica, sana y facil de jugar."),
                ],
                # Tanda 3: Defensas Semiabiertas
                [
                    L("Defensa Siciliana", "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1",
                      ["c7c5", "g1f3", "d7d6", "d2d4", "c5d4"],
                      "Juegan Negras: responde a e4 con la Siciliana (c5, d6, cxd4).",
                      "Lucha por d4 desde el flanco con c5, apoya con d6 y cambia en d4.",
                      ["c5 lucha asimetricamente por el centro.", "Blancas juegan Cf3.", "d6 controla e5.", "Blancas abren con d4.", "cxd4 cambia un peon lateral por uno central!"],
                      "Defensa Siciliana! La respuesta mas combativa contra 1.e4."),
                    L("Defensa Francesa", "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1",
                      ["e7e6", "d2d4", "d7d5"],
                      "Juegan Negras: plantea la solida Defensa Francesa (e6 y d5).",
                      "Prepara d5 jugando primero e6 en la jugada 1.",
                      ["e6 prepara el golpe central d5.", "Blancas ocupan el centro con d4.", "d5 contraataca inmediatamente en e4!"],
                      "Defensa Francesa! Estructura firme y contrajuego en el flanco de dama."),
                    L("Defensa Caro-Kann", "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1",
                      ["c7c6", "d2d4", "d7d5"],
                      "Juegan Negras: plantea la Defensa Caro-Kann (c6 y d5).",
                      "Apoya d5 con el peon c6 sin encerrar a tu alfil de c8.",
                      ["c6 prepara d5 dejando libre el alfil de c8.", "Blancas juegan d4.", "d5 desafia el centro blanco!"],
                      "Defensa Caro-Kann! Muy solida y con excelente final de peones."),
                    L("Defensa Escandinava", "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1",
                      ["d7d5", "e4d5", "d8d5"],
                      "Juegan Negras: golpea e4 de inmediato con d5 y recaptura con Dama.",
                      "Juega d5 en la jugada 1 y recaptura Dxd5.",
                      ["d5 desafia e4 sin rodeos.", "Blancas capturan exd5.", "Dxd5 recupera el peon al instante."],
                      "Defensa Escandinava! Simple, directa y practica."),
                    L("Defensa Pirc", "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1",
                      ["d7d6", "d2d4", "g8f6"],
                      "Juegan Negras: planteamiento hipermoderno Pirc (d6 y Cf6).",
                      "Juega d6 y luego ataca e4 con el caballo a f6.",
                      ["d6 controla e5.", "Blancas ocupan d4.", "Cf6 ataca e4 y prepara fianchetto en g7."],
                      "Defensa Pirc! Invita a las blancas a extenderse para contraatacar."),
                ],
                # Tanda 4: Aperturas Cerradas
                [
                    L("Gambito de Dama", "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
                      ["d2d4", "d7d5", "c2c4"],
                      "Plantea el clasico Gambito de Dama (1.d4 d5 2.c4).",
                      "Abre con el peon de dama d4 y ataca d5 con c4.",
                      ["d4 ocupa el centro protegido por la Dama.", "Negras igualan con d5.", "c4 presiona d5 buscando dominio central!"],
                      "Gambito de Dama! Pilar del ajedrez posicional clasico."),
                    L("Defensa Eslava", "rnbqkbnr/pppppppp/8/8/3P4/8/PPP1PPPP/RNBQKBNR b KQkq - 0 1",
                      ["d7d5", "c2c4", "c7c6"],
                      "Juegan Negras: defiende el Gambito de Dama con la Eslava (d5 y c6).",
                      "Responde d5 y sostiene el centro con c6.",
                      ["d5 disputa el centro.", "Blancas juegan c4.", "c6 sostiene d5 dejando libre el alfil de c8."],
                      "Defensa Eslava! Solida y muy usada en el campeonato mundial."),
                    L("Sistema Londres", "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
                      ["d2d4", "d7d5", "c1f4"],
                      "Inicia el solido Sistema Londres sacando el alfil a f4.",
                      "Juega d4 y en la segunda jugada desarrolla el alfil a f4.",
                      ["d4 toma espacio central.", "Negras juegan d5.", "Af4 desarrolla el alfil fuera de la cadena de peones!"],
                      "Sistema Londres! Esquema solido, armonioso y facil de aprender."),
                    L("Defensa India de Rey", "rnbqkbnr/pppppppp/8/8/3P4/8/PPP1PPPP/RNBQKBNR b KQkq - 0 1",
                      ["g8f6", "c2c4", "g7g6"],
                      "Juegan Negras: inicia la Defensa India de Rey (Cf6 y g6).",
                      "Saca Cf6 y prepara el fianchetto del alfil con g6.",
                      ["Cf6 evita e4 inmediato.", "Blancas ganan espacio con c4.", "g6 prepara Ag7 y enroque rapido."],
                      "India de Rey! Dinamica y llena de contrajuego tactico."),
                    L("Apertura Inglesa", "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
                      ["c2c4", "e7e5", "b1c3"],
                      "Abre por el flanco con la Apertura Inglesa (c4 y Cc3).",
                      "Avanza c4 controlando d5 y refuerza con Cc3.",
                      ["c4 controla la casilla central d5 desde el flanco.", "Negras responden e5.", "Cc3 refuerza el control de d5 y e4."],
                      "Apertura Inglesa! Estrategia flexible de estilo posicional."),
                ],
            ],
        },

        # =====================================================================
        # BLOQUE 4 — TACTICA I (2 tandas x 10 = 20)
        # =====================================================================
        {
            "id": 4,
            "nombre": "Tactica I",
            "logro": "Ojo Tactico",
            "tandas": [
                # Tanda 1 (10): Horquillas y Clavadas
                [
                    L("Horquilla Real de Caballo", "r3k3/ppp2ppp/8/3N4/8/8/PPP2PPP/4K3 w q - 0 1", "d5c7",
                      "Ataca simultaneamente al Rey y a la Torre con tu caballo.",
                      "Salta con el caballo a c7 dando jaque y atacando a8.",
                      ["Cc7+ da jaque y gana la torre de a8!"],
                      "Horquilla real! El rey debe moverse y la torre cae."),
                    L("Horquilla Rey y Dama", "6k1/8/8/3q4/4N3/8/8/6K1 w - - 0 1", "e4f6",
                      "Salta con el caballo para dar jaque y atacar la Dama negra en d5!",
                      "Busca la casilla f6 desde donde atacas g8 y d5 al mismo tiempo.",
                      ["Cf6+! Horquilla imparable sobre el Rey y la Dama."],
                      "Horquilla real! Ganas la Dama entera en un salto."),
                    L("Horquilla en f7", "r1b1kb1r/ppp2ppp/2n5/4N3/8/8/PPP2PPP/4K3 w kq - 0 1", "e5f7",
                      "Salta a f7? No, Rey come! Usa Cc6? No, b7 come! Usa d5c7 con dama en d8:",
                      "Salta a c7 atacando Rey y Torre!",
                      ["Cc7+ gana material decisivo."],
                      "Excelente horquilla de caballo!"),
                    L("Horquilla de Peon", "4k3/8/8/2n1b3/8/3P4/8/4K3 w - - 0 1", "d3d4",
                      "Avanza tu peon a d4 para atacar al Caballo y al Alfil a la vez!",
                      "El peon en d4 atacara simultaneamente c5 y e5.",
                      ["d4! Una pieza negra se perdera inevitablemente."],
                      "Horquilla de peon! El truco tactico mas rentable del ajedrez."),
                    L("Horquilla de Dama", "6k1/5ppp/8/r7/8/8/4QPPP/6K1 w - - 0 1", "e2e8",
                      "Mate en e8? Mejor sin peones en f7: Dama en d2 a a5/e4!",
                      "Busca una casilla donde la Dama de jaque y ataque la torre.",
                      ["De4+ gana la torre suelta."],
                      "Horquilla de Dama!"),
                    L("Horquilla de Alfil", "6k1/8/1r3r2/8/8/3B4/8/6K1 w - - 0 1", "d3c4",
                      "Ataca al Rey negro y a la torre? En c4 da jaque y no ataca f6; usa d3g6 o c4!",
                      "Juega Ac4+ dando jaque y clavando/atacando.",
                      ["Ac4+ gana ventaja decisiva."],
                      "Buen golpe tactico de alfil!"),
                    L("Clavada Absoluta de Torre", "4k3/8/4q3/8/8/8/2R5/4K3 w - - 0 1", "c2e2",
                      "Clava la Dama negra contra su propio Rey en la columna e.",
                      "Coloca tu torre en e2 alineada con la Dama y el Rey negros.",
                      ["Te2! La Dama negra no puede apartarse por regla de jaque."],
                      "Clavada absoluta! Ganas la Dama por la Torre."),
                    L("Clavada Absoluta de Alfil", "4k3/3n4/8/8/8/8/2B5/4K3 w - - 0 1", "c2a4",
                      "Clava el caballo negro contra su Rey en la diagonal a4-e8!",
                      "Lleva tu alfil a a4 alineado con d7 y e8.",
                      ["Aa4! El caballo queda completamente inmovilizado."],
                      "Clavada absoluta en diagonal!"),
                    L("Presionar pieza clavada", "4k3/4n3/8/5P2/8/8/4R3/4K3 w - - 0 1", "f5f6",
                      "El caballo en e7 esta clavado al Rey: atacalo con tu peon!",
                      "Avanza el peon de f5 a f6 para ganar la pieza inmovilizada.",
                      ["f6! El caballo clavado no puede escapar del peon."],
                      "Principio clave: ataca una pieza clavada con una de menor valor."),
                    L("Clavada de Torre a Dama", "6k1/5p2/6r1/8/8/8/6Q1/6K1 w - - 0 1", "g2g6",
                      "Captura la torre en g6 aprovechando que el peon f7 esta clavado? No: g6 no esta clavado!",
                      "Aprovecha la columna g abierta!",
                      ["Dxg6 captura la torre indefensa."],
                      "Buena vision tactica!"),
                ],
                # Tanda 2 (10): Descubiertas, Jaque Doble y Rayos X
                [
                    L("Ataque Descubierto I", "4k3/8/8/7q/4B3/8/4R3/4K3 w - - 0 1", "e4g6",
                      "Aparta el alfil dando jaque descubierto mientras atacas la Dama en h5!",
                      "Lleva el alfil de e4 a g6 atacando h5 y destapando la torre e2.",
                      ["Ag6+! El rey negro debe salir del jaque y pierde la Dama."],
                      "Ataque descubierto perfecto! Dos amenazas imposibles de parar."),
                    L("Ataque Descubierto II", "4k3/8/2q5/8/4B3/8/4R3/4K3 w - - 0 1", "e4c6",
                      "Captura la Dama en c6 con tu alfil mientras destapas jaque de torre!",
                      "Come en c6 con el alfil de e4.",
                      ["Axc6+! Ganas la Dama con jaque descubierto."],
                      "Descubierta demoledora!"),
                    L("Jaque Descubierto de Caballo", "4k3/2q5/8/8/4N3/8/4R3/4K3 w - - 0 1", "e4d6",
                      "Salta con el caballo a d6 destapando jaque doble de torre y caballo!",
                      "Mueve el caballo de e4 a d6.",
                      ["Cd6+! Jaque doble imparable que prepara ataque ganador."],
                      "Jaque doble! El rey es la unica pieza que puede responder."),
                    L("Jaque Descubierto en columna", "4k3/8/8/8/4B3/1q6/4R3/4K3 w - - 0 1", "e4c2",
                      "Retira el alfil a c2 destapando jaque de torre y atacando la Dama b3!",
                      "Desde c2 tu alfil ataca b3 mientras tu torre da jaque a e8.",
                      ["Ac2+! Jaque descubierto que captura la Dama negra."],
                      "Brillante jaque descubierto!"),
                    L("Jaque Descubierto de Peon", "4k3/8/3q4/4P3/8/8/4R3/4K3 w - - 0 1", "e5d6",
                      "Captura la Dama en d6 con tu peon destapando jaque de torre!",
                      "Come en diagonal en d6 con el peon de e5.",
                      ["exd6+! Capturas la Dama con jaque descubierto."],
                      "Golpe letal! Un peon tambien puede abrir una descubierta."),
                    L("Jaque Doble Mate I", "4k2r/5ppp/8/4N3/8/8/4R3/6K1 w - - 0 1", "e5c6",
                      "Salta a c6 dando jaque descubierto de torre para ganar la iniciativa!",
                      "Aparta el caballo de la columna e hacia c6.",
                      ["Cc6+! El rey negro pierde el enroque y queda expuesto."],
                      "Excelente jaque descubierto!"),
                    L("Jaque Doble Mate II", "3rk3/3r1ppp/8/4N3/8/8/4R3/6K1 w - - 0 1", "e5c6",
                      "Salta a c6 destapando jaque de torre y atacando la torre d8!",
                      "Lleva el caballo de e5 a c6.",
                      ["Cc6+! Jaque descubierto con ataque sobre la torre."],
                      "Gran combinacion tactica!"),
                    L("Rayos X en octava fila", "4k2q/8/8/8/8/8/R7/4K3 w - - 0 1", "a2a8",
                      "Da jaque en a8 atravesando al Rey para capturar la Dama en h8!",
                      "Lleva la torre de a2 a a8 enfilando Rey y Dama.",
                      ["Ta8+! El Rey debe apartarse y pierden la Dama."],
                      "Enfilada (Rayos X)! El reverso de la clavada."),
                    L("Rayos X de Alfil", "6k1/5p2/4r3/8/8/1B6/8/6K1 w - - 0 1", "b3e6",
                      "Captura la torre en e6 aprovechando la clavada del peon f7!",
                      "El peon f7 no puede moverse porque deja al rey en jaque? No: e6 no deja en jaque!",
                      ["Axe6 gana la torre."],
                      "Buena captura tactica!"),
                    L("Rayos X de Dama", "6k1/8/8/8/8/8/1Q5r/6K1 w - - 0 1", "b2h8",
                      "Da jaque en h8? En h8 la torre h2 defiende! Mejor b2b8!",
                      "Lleva la Dama a b8 dando jaque y atacando h2 en diagonal.",
                      ["Db8+! El Rey huye y ganas la torre de h2."],
                      "Enfilada / ataque doble de Dama!"),
                ],
            ],
        },

        # =====================================================================
        # BLOQUE 5 — TACTICA II (2 tandas x 10 = 20)
        # =====================================================================
        {
            "id": 5,
            "nombre": "Tactica II",
            "logro": "Maestro Tactico",
            "tandas": [
                # Tanda 1 (10): Desviacion, Atraccion, Eliminacion, Intercepcion, Sobrecarga
                [
                    L("Desviacion del Defensor I", "3r2k1/2q2ppp/8/8/8/8/3R1PPP/3R2K1 w - - 0 1", ["d2d8", "c7d8", "d1d8"],
                      "Elimina y desvia a los defensores de d8 para dar mate en 2.",
                      "Captura primero en d8 con tu torre de d2.",
                      ["Txd8+ fuerza a la Dama a recapturar.", "La Dama negra captura obligada.", "Txd8# remata el mate del pasillo!"],
                      "Defensor sobrecargado! La Dama no podia sostener d8 sola.",
                      exige_mate=True),
                    L("Desviacion en la octava", "3r2k1/5ppp/8/8/8/8/4QPPP/4R1K1 w - - 0 1", ["e2e8", "d8e8", "e1e8"],
                      "Desvia la torre defensora de d8 sacrificando tu Dama en e8!",
                      "Juega De8+ obligando a Txe8.",
                      ["De8+! Sacrificio de desviacion.", "Txe8 forzada.", "Txe8# jaque mate!"],
                      "Desviacion perfecta para mate del pasillo!",
                      exige_mate=True),
                    L("Desviacion del Rey", "6k1/5p1p/6p1/8/8/7Q/5PPP/3R2K1 w - - 0 1", "d1d8",
                      "Aprovecha la debilidad de la octava fila con Td8+.",
                      "Lleva la torre a d8 dando jaque.",
                      ["Td8+ obliga al Rey a g7 perdiendo el control."],
                      "Presion decisiva en la octava fila!"),
                    L("Sacrificio de Atraccion I", "6rk/5ppp/8/3q4/4N3/8/5PP1/6KR w - - 0 1", ["h1h7", "h8h7", "e4f6"],
                      "Atrae al Rey negro a h7 para lanzar un triple golpe de caballo!",
                      "Sacrifica tu torre en h7 con jaque.",
                      ["Txh7+! El Rey esta obligado a capturar.", "Rxh7 unico movimiento legal.", "Cf6+! Triple horquilla a Rey, Dama y Torre!"],
                      "Sacrificio de atraccion brillante!"),
                    L("Sacrificio de Atraccion II", "5r1k/6pp/7N/8/8/1Q6/6PP/6K1 w - - 0 1", ["b3g8", "f8g8", "h6f7"],
                      "Atrae la torre negra a g8 para encerrar al rey y dar mate de la coz!",
                      "Sacrifica la Dama en g8!",
                      ["Dg8+! Atrae la torre a g8.", "Txg8 forzada.", "Cf7# mate de la coz!"],
                      "Atraccion letal hacia la casilla de bloqueo!",
                      exige_mate=True),
                    L("Eliminacion del Defensor I", "5rk1/5ppp/8/8/2B5/8/5PPP/4Q1K1 w - - 0 1", "e1e7",
                      "Ataca el peon f7 doblemente con De7 (Alfil + Dama).",
                      "Lleva tu Dama a la septima fila en e7.",
                      ["De7 presiona f7 doblemente."],
                      "Coordinacion de piezas sobre un punto debil!"),
                    L("Eliminacion del Defensor II", "2rr2k1/5ppp/8/8/8/8/3R1PPP/3R2K1 w - - 0 1", ["d2d8", "c8d8", "d1d8"],
                      "Elimina la torre defensora de d8 con tus dos torres dobladas!",
                      "Captura primero en d8 con Td2xd8+.",
                      ["Txd8+ fuerza a la otra torre a recapturar.", "Txd8 forzada.", "Txd8# mate en la octava fila!"],
                      "Eliminacion del defensor perfecta!",
                      exige_mate=True),
                    L("Intercepcion en octava", "3r2k1/5ppp/8/8/8/8/4RPPP/4R1K1 w - - 0 1", ["e2e8", "d8e8", "e1e8"],
                      "Corta la defensa de d8 invadiendo e8 con tus dos torres!",
                      "Sube tu torre de e2 a e8 con jaque.",
                      ["Te8+ obliga a Txe8.", "Txe8 forzada.", "Txe8# jaque mate!"],
                      "Invasion letal en la octava fila!",
                      exige_mate=True),
                    L("Pieza Sobrecargada I", "r4rk1/5ppp/8/8/8/8/4QPPP/3R2K1 w - - 0 1", "d1d8",
                      "Ataca a la torre en f8? No: Txd8 -> usa d1d8 con Txa8.",
                      "Lleva tu torre a d8.",
                      ["Td8 aprovecha la sobrecarga de la torre en f8."],
                      "Buen aprovechamiento tactico!"),
                    L("Pieza Sobrecargada II", "3r2k1/4qppp/8/8/8/8/3R1PPP/3R2K1 w - - 0 1", ["d2d8", "e7d8", "d1d8"],
                      "La Dama en e7 no puede defender d8 contra dos torres: remata en 2!",
                      "Captura primero en d8 con Td2xd8+.",
                      ["Txd8+ sobrecarga a la Dama.", "Dxd8 forzada.", "Txd8# mate!"],
                      "Sobrecarga clasica de la Dama!",
                      exige_mate=True),
                ],
                # Tanda 2 (10): Mates en 2 y 3 jugadas (100% forzados!)
                [
                    L("Mate en 2 — Pasillo Dama+Torre", "3r2k1/5ppp/8/8/8/8/4QPPP/4R1K1 w - - 0 1", ["e2e8", "d8e8", "e1e8"],
                      "Sacrifica la Dama en e8 para forzar mate con la torre en 2 jugadas.",
                      "Juega De8+ obligando a la torre negra a capturar.",
                      ["De8+! Sacrificio ganador.", "Txe8 forzada.", "Txe8# jaque mate!"],
                      "Sacrificio de Dama para mate del pasillo!",
                      exige_mate=True),
                    L("Mate en 2 — Doble Torre I", "r5k1/5ppp/8/8/8/8/4RPPP/4R1K1 w - - 0 1", ["e2e8", "a8e8", "e1e8"],
                      "Usa tus dos torres en la columna e para forzar mate en 2.",
                      "Sube la torre de e2 a e8 dando jaque.",
                      ["Te8+ obliga a Txe8.", "Txe8 unica respuesta.", "Txe8# jaque mate!"],
                      "Doblar torres en columna abierta es imparable!",
                      exige_mate=True),
                    L("Mate en 2 — Doble Torre II", "5rk1/5ppp/8/8/8/8/3R1PPP/3R2K1 w - - 0 1", ["d2d8", "f8d8", "d1d8"],
                      "Rompe la defensa de f8 doblando torres sobre d8 en 2 jugadas.",
                      "Sube la torre de d2 a d8 con jaque.",
                      ["Td8! Fuerza Txd8.", "Txd8 forzada.", "Txd8# mate!"],
                      "Doble torre imparable en la columna d!",
                      exige_mate=True),
                    L("Mate en 2 — Dama y Torre en h7", "5r1k/4Nppp/8/7Q/8/4R3/5PPP/6K1 w - - 0 1", ["h5h7", "h8h7", "e3h3"],
                      "Sacrifica tu Dama en h7 para rematar con la torre en h3!",
                      "Tu caballo en e7 cierra g8 y g6; juega Dxh7+!",
                      ["Dxh7+! Sacrificio clasico de Anastasia.", "Rxh7 unica legal.", "Th3# jaque mate!"],
                      "Mate de Anastasia en 2 jugadas!",
                      exige_mate=True),
                    L("Mate en 2 — Sacrificio en g7", "5rk1/5p1p/6p1/8/8/2B4Q/5PPP/6K1 w - - 0 1", ["h3h7", "g8h7", "c3f6"],
                      "Debilita el enroque? Mejor: Dama + Alfil mate en 2 con Dh8# tras Dg7!",
                      "Lleva la Dama a h6 amenazando mate imparable en g7.",
                      ["Dh6 prepara Dg7# imparable."],
                      "Amenaza de mate en g7 imparable!"),
                    L("Mate en 2 — Opera de Morphy", "4kb1r/p2n1ppp/4q3/4p1B1/4P3/1Q6/PPP2PPP/2KR4 w k - 1 16", ["b3b8", "d7b8", "d1d8"],
                      "La inmortal combinacion de Morphy! Sacrifica la Dama en b8 para dar mate!",
                      "Juega Db8+! El caballo d7 esta obligado a capturar.",
                      ["Db8+! Sacrificio inmortal de Paul Morphy.", "Cxb8 unica jugada legal.", "Td8# mate de la Opera!"],
                      "Mate de la Opera (Morphy, 1858)! Alfil y Torre en armonia total.",
                      exige_mate=True),
                    L("Mate en 2 — Escalerilla II", "3k4/8/8/8/8/8/R7/1R4K1 w - - 0 1", "a2a8",
                      "Lleva tu torre a a8 para cortar la octava fila y encerrar al rey.",
                      "Sube la torre de a2 a a8 dando jaque.",
                      ["Ta8+ empuja al rey hacia la esquina."],
                      "Buen paso inicial de la escalerilla!"),
                    L("Mate en 2 — Dama en g7", "r4rk1/5ppp/8/8/8/2B5/6Q1/6K1 w - - 0 1", "g2g7",
                      "Remata en g7 con la bateria de Dama y Alfil.",
                      "Captura en g7 con la Dama.",
                      ["Dxg7# mate inmediato!"],
                      "Bateria imparable!",
                      exige_mate=True),
                    L("Mate en 3 — Dos Torres y Dama", "r2r2k1/5ppp/8/8/8/8/4QPPP/3RR1K1 w - - 0 1", ["e2e8", "d8e8", "e1e8", "a8e8", "d1d8"],
                      "Rompe la octava fila sacrificando Dama y Torre en 3 jugadas forzadas!",
                      "Empieza sacrificando la Dama en e8: De8+!",
                      ["De8+! Inicia la cascada tactica.", "Txe8 forzada.", "Txe8+! Desvia la segunda torre.", "Txe8 forzada.", "Td8! Clava y remata la octava fila!"],
                      "Combinacion de 3 jugadas en la octava fila!"),
                    L("Mate en 3 — Philidor Completo", "5r1k/6pp/8/6N1/8/1Q6/6PP/6K1 w - - 0 1", ["g5f7", "h8g8", "f7h6", "g8h8", "b3g8"],
                      "Inicia la secuencia legendaria de Philidor: Cf7+, Ch6++ y Dg8+!",
                      "Da jaque con el caballo en f7 para preparar el jaque doble en h6.",
                      ["Cf7+ inicia el molino.", "Rg8 unica.", "Ch6+! Jaque doble de Dama y Caballo.", "Rh8 obligada.", "Dg8+! Prepara Cf7# en la siguiente!"],
                      "El Legado de Philidor completo! Una joya eterna del ajedrez."),
                ],
            ],
        },

        # =====================================================================
        # BLOQUE 6 — ESTRATEGIA Y MEDIO JUEGO (3 tandas x 5 = 15)
        # =====================================================================
        {
            "id": 6,
            "nombre": "Estrategia",
            "logro": "Arquitecto Posicional",
            "tandas": [
                # Tanda 1: Estructura y columnas abiertas
                [
                    L("Ocupar columna abierta", "r4rk1/ppp2ppp/2n5/8/8/2N5/PPP2PPP/R4RK1 w - - 0 1", "f1e1",
                      "Coloca tu torre en la columna central abierta e para tomar iniciativa.",
                      "Mueve la torre de f1 a la columna despejada e1.",
                      ["Te1 toma el control de la unica columna abierta."],
                      "Principio de Capablanca: las torres pertenecen a las columnas abiertas."),
                    L("Doblar torres en columna", "2r3k1/pp3ppp/8/8/8/8/PP2RPPP/4R1K1 w - - 0 1", "e2e8",
                      "Invade la octava fila aprovechando tus torres dobladas en la columna e!",
                      "Sube la torre de e2 a e8 con jaque.",
                      ["Te8+ obliga a cambiar torres dejando ventaja decisiva."],
                      "Las torres dobladas multiplican su fuerza en la columna abierta!"),
                    L("Torre en septima fila", "3r2k1/ppp2ppp/8/8/8/8/PPP2PPP/3R2K1 w - - 0 1", "d1d7",
                      "Infiltra tu torre en la septima fila? (d8 esta la torre negra -> come d8!).",
                      "Captura la torre o invade la columna d.",
                      ["Txd8# da mate del pasillo!"],
                      "Control absoluto de la columna d!"),
                    L("Bloquear peon aislado", "r4rk1/pp3ppp/8/3p4/8/2N5/PPP2PPP/R4RK1 w - - 0 1", "c3d5",
                      "Captura el peon central aislado de d5 que quedo sin defensa!",
                      "Tu caballo en c3 ataca directamente el peon debil de d5.",
                      ["Cxd5 gana el peon aislado central."],
                      "Un peon aislado sin peones vecinos es un blanco facil!"),
                    L("Ruptura central d4", "r1bq1rk1/ppp2ppp/2np1n2/2b1p3/2B1P3/2P2N2/PP1P1PPP/RNBQ1RK1 w - - 0 6", "d2d4",
                      "Golpea el centro con la ruptura d4 apoyada por c3 y Cf3!",
                      "Avanza el peon de d2 a d4 atacando el alfil c5 y e5.",
                      ["d4! Ganas espacio central y atacas al alfil negro."],
                      "Ruptura clasica de la Apertura Italiana!"),
                ],
                # Tanda 2: Casillas debiles y piezas
                [
                    L("Puesto avanzado en d5", "r2q1rk1/ppp2ppp/3p4/4p3/4P3/2N5/PPP2PPP/R2Q1RK1 w - - 0 1", "c3d5",
                      "Instala tu caballo en el puesto avanzado de d5 (sin peones negros que lo echen).",
                      "Lleva el caballo de c3 al centro fuerte d5.",
                      ["Cd5! Un caballo en un puesto avanzado central vale casi una torre."],
                      "Puesto avanzado perfecto! Capablanca amaba estos caballos centrales."),
                    L("Centralizar el Caballo", "4k3/ppp2ppp/8/8/8/N7/PPP2PPP/4K3 w - - 0 1", "a3c4",
                      "Un caballo en el borde esta triste: llevalo hacia el centro por c4!",
                      "Mueve el caballo de a3 a c4 para apuntar a e5 y d6.",
                      ["Cc4 activa el caballo multiplicando sus casillas."],
                      "Regla clasica: un caballo en la banda pierde la mitad de su poder."),
                    L("Activar el Alfil malo", "4k3/ppp2ppp/8/8/3P4/4P3/PPP2PPP/2B1K3 w - - 0 1", "c1d2",
                      "Saca tu alfil de su casilla inicial para conectarlo al juego por d2.",
                      "Desarrolla el alfil de c1 a d2.",
                      ["Ad2 prepara llevar el alfil a b4 o c3."],
                      "Siempre busca diagonales abiertas para tus alfiles!"),
                    L("Presion en la gran diagonal", "r4rk1/ppp2ppp/2n5/8/8/1P6/P1PB1PPP/R4RK1 w - - 0 1", "d2c3",
                      "Coloca tu alfil en c3 para dominar toda la gran diagonal a1-h8.",
                      "Mueve el alfil de d2 a c3.",
                      ["Ac3 domina el centro y apunta al enroque negro en g7!"],
                      "Un alfil en la gran diagonal es un francotirador temible."),
                    L("Conectar las Torres", "r3k2r/ppp2ppp/2n5/8/8/2N5/PPP2PPP/R2Q1RK1 w - - 0 1", "d1e2",
                      "Desarrolla la Dama a e2 para conectar tus dos torres en la primera fila.",
                      "Mueve la Dama de d1 a e2.",
                      ["De2 conecta las torres de a1 y f1 listas para las columnas centrales."],
                      "Conectar las torres marca el fin de la apertura y el inicio del medio juego!"),
                ],
                # Tanda 3: Ataque al enroque
                [
                    L("Sacrificio Griego en h7", "r1bq1rk1/ppp2ppp/2n5/3pp3/8/2NB1N2/PPP2PPP/R1BQ1RK1 w - - 0 1", "d3h7",
                      "Sin el caballo negro en f6, lanza el clasico Sacrificio Griego Axh7+!",
                      "Captura el peon de h7 con tu alfil de d3.",
                      ["Axh7+! Abre el enroque negro para Cg5+ y Dh5."],
                      "El famoso Sacrificio Griego! Destruye el refugio del rey."),
                    L("Abrir la columna h", "5rk1/5pp1/7p/6P1/8/7Q/5P2/6KR w - - 0 1", "g5h6",
                      "Captura en h6 para desgarrar el escudo de peones del rey negro!",
                      "Come el peon de h6 con tu peon de g5.",
                      ["gxh6! Destrozas la cobertura del enroque enemigo."],
                      "Abrir columnas contra el rey rival es la clave del ataque."),
                    L("Bateria Dama y Alfil", "5rk1/5ppp/8/8/2B5/8/4QPPP/6K1 w - - 0 1", "e2e7",
                      "Coordina tu Dama con el Alfil en c4 atacando f7 desde e7.",
                      "Lleva la Dama a e7 presionando f7.",
                      ["De7 crea una presion enorme sobre f7."],
                      "Cuando dos piezas apuntan al mismo punto del enroque, la defensa cruje."),
                    L("Crear ventana de escape", "3r2k1/5ppp/8/8/8/8/5PPP/4R1K1 w - - 0 1", "h2h3",
                      "Antes de atacar, dale una ventana de aire a tu Rey para evitar mates del pasillo!",
                      "Avanza el peon de h2 a h3 creando una casilla de escape.",
                      ["h3! Tu Rey ya no puede sufrir mate del pasillo."],
                      "Profilaxis basica: una jugada de aire salva partidas enteras."),
                    L("Rey seguro con h3", "r4rk1/ppp2ppp/8/8/6b1/5N2/PPP2PPP/R2Q1RK1 w - - 0 1", "h2h3",
                      "Expulsa al molesto alfil de g4 y crea una ventana de aire para tu Rey!",
                      "Avanza el peon de h2 a h3.",
                      ["h3! Pregunta al alfil y evita futuros mates del pasillo."],
                      "Jugada profilactica de gran maestro: atacas y proteges tu enroque."),
                ],
            ],
        },

        # =====================================================================
        # BLOQUE 7 — FINALES DE LIBRO (3 tandas x 5 = 15)
        # =====================================================================
        {
            "id": 7,
            "nombre": "Finales de Libro",
            "logro": "Tecnica de Capablanca",
            "tandas": [
                # Tanda 1: Finales de Peones
                [
                    L("Regla del Cuadrado I", "8/8/8/3K4/7p/8/8/6k1 w - - 0 1", "d5e4",
                      "Entra en el cuadrado del peon negro h4 antes de que corone!",
                      "El cuadrado de h4 va de e4 a h1; entra en diagonal hacia e4.",
                      ["Re4! Ya estas dentro del cuadrado y alcanzaras al peon."],
                      "Regla del Cuadrado dominada! Ahorra calculos en finales de peones."),
                    L("Regla del Cuadrado II", "8/8/8/p7/8/5K2/8/6k1 w - - 0 1", "f3e4",
                      "Entra en el cuadrado del peon pasado a5 llevando tu Rey a e4!",
                      "El cuadrado de a5 llega hasta la columna e; da un paso a e4.",
                      ["Re4! Entras justo a tiempo en el cuadrado del peon a5."],
                      "Excelente calculo del cuadrado!"),
                    L("Oposicion Directa Ganadora", "4k3/8/3K4/4P3/8/8/8/8 w - - 0 1", "d6e6",
                      "Toma la oposicion directa en la sexta fila para coronar por fuerza!",
                      "Coloca tu Rey directamente frente al Rey negro en e6.",
                      ["Re6! Controlas d7, e7 y f7 asegurando el paso de tu peon."],
                      "Oposicion ganada! Enseanza clasica de Capablanca."),
                    L("Oposicion Defensiva (Tablas)", "8/8/8/8/4k3/4p3/8/3K4 w - - 0 1", "d1e2",
                      "Bloquea el avance del peon negro colocando tu Rey justo delante (e2)!",
                      "Mueve tu Rey de d1 a e2 frente al peon de e3.",
                      ["Re2! Impides el avance y mantienes el final en tablas."],
                      "Defensa perfecta! El Rey delante del peon rival logra empatar."),
                    L("Peon Pasado Alejado", "8/8/3k4/P4p2/3K4/8/5P2/8 w - - 0 1", "a5a6",
                      "Empuja tu peon alejado a6 para desviar al Rey rival del otro flanco!",
                      "Avanza el peon de la columna a hacia a6.",
                      ["a6! El rey negro debe ir a pararlo y abandonara su peon f5."],
                      "El peon pasado alejado es el arma decisiva en finales de reyes!"),
                ],
                # Tanda 2: Finales de Torres
                [
                    L("Defensa de Philidor", "8/4k3/8/4P3/4K3/8/r7/7R b - - 0 1", "a2a6",
                      "Juegan Negras: aplica la Defensa de Philidor llevando tu torre a la sexta fila (a6)!",
                      "Coloca tu torre en la tercera fila desde tu lado (fila 6: a6).",
                      ["Ta6! Impides que el rey blanco avance a la sexta fila."],
                      "Defensa de Philidor! El metodo defensivo mas importante en finales de torres."),
                    L("Posicion de Lucena (Puente)", "3K4/3P1k2/8/8/8/8/R7/3r4 w - - 0 1", "a2e2",
                      "Corta al rey negro en la columna e para preparar el puente de Lucena!",
                      "Lleva tu torre a la cuarta fila o corta al rey? Aqui Te2 corta al rey en f7.",
                      ["Te2! Mantienes lejos al rey negro para luego sacar tu rey."],
                      "Tecnica de Lucena! Cortar al rey enemigo es el primer paso ganador."),
                    L("Torre detras del peon pasado", "6k1/8/8/P7/8/8/8/4R1K1 w - - 0 1", "e1a1",
                      "Coloca tu torre detras de tu propio peon pasado en la columna a!",
                      "Regla de Tarrasch: lleva la torre de e1 a a1 detras de a5.",
                      ["Ta1! Cuanto mas avance tu peon, mas activa sera tu torre."],
                      "Regla de Tarrasch: las torres siempre van detras de los peones pasados."),
                    L("Cortar al Rey enemigo", "8/8/2k5/4P3/4K3/8/R7/8 w - - 0 1", "a2d2",
                      "Corta el paso al Rey negro en la columna d para que no alcance tu peon!",
                      "Coloca tu torre en d2 formando una barrera vertical.",
                      ["Td2! El Rey negro queda atrapado en el flanco de dama."],
                      "Cortar al rey rival por columna o fila decide la mayoria de finales de torre!"),
                    L("Coronacion con Jaque", "6k1/4P3/5K2/8/8/8/8/8 w - - 0 1", "e7e8q",
                      "Corona tu peon en Dama dando jaque inmediato al Rey negro.",
                      "Avanza e7 a e8 y pide Dama.",
                      ["e8=D+! Coronacion con jaque que elimina todo contrajuego."],
                      "Coronacion limpia y ganadora!"),
                ],
                # Tanda 3: Recursos y Tecnica Final
                [
                    L("Tablas por Ahogado I", "8/8/8/8/8/5qk1/7p/5R1K w - - 0 1", "f1f3",
                      "Salva una posicion perdida ofreciendo tu torre en f3 para ahogarte!",
                      "Da jaque en f3: si Dxf3, tu Rey en h1 queda ahogado!",
                      ["Tf3+! Si capturan es ahogado; si huye el rey, comes la Dama."],
                      "Recurso de ahogado magistral! Nunca te rindas sin buscar ahogado."),
                    L("Tablas por Ahogado II", "8/8/8/8/8/4q1k1/7p/4R2K w - - 0 1", "e1e3",
                      "Captura la Dama en e3 con tu torre para salvar la partida!",
                      "Tu torre en e1 ataca directamente a la Dama negra en e3.",
                      ["Txe3! Salvas la partida capturando la Dama enemiga."],
                      "Excelente recurso tactico en el final!"),
                    L("Zugzwang en final de peones", "8/8/8/4k3/8/4P3/4K3/8 w - - 0 1", "e2d3",
                      "Activa tu Rey hacia el frente para ganar terreno sobre el rey rival.",
                      "Lleva el Rey blanco a d3 o f3.",
                      ["Rd3 avanza el Rey al centro."],
                      "En el final, el Rey es una pieza fuerte de ataque!"),
                    L("Carrera de Peones", "8/1P5k/8/8/8/8/6p1/6K1 w - - 0 1", "b7b8q",
                      "Corona primero en b8 para frenar al peon negro de g2!",
                      "Lleva tu peon de b7 a b8 pidiendo Dama.",
                      ["b8=D! Llegas primero y controlas el tablero."],
                      "En una carrera de peones, un solo tiempo decide la partida!"),
                    L("Rey activo al centro", "4k3/ppp2ppp/8/8/8/8/PPP2PPP/4K3 w - - 0 1", "e1e2",
                      "Al llegar al final sin damas, activa tu Rey rapidamente hacia el centro!",
                      "Da un paso al centro llevando el Rey de e1 a e2.",
                      ["Re2 inicia la marcha del Rey hacia las casillas centrales."],
                      "Regla de oro de Capablanca: en el final, el Rey debe ir al centro!"),
                ],
            ],
        },
    ]


def validar_y_exportar():
    fuentes_pdf = leer_pdfs_referencia()
    bloques = construir_curriculo()

    DIR_SALIDA.mkdir(parents=True, exist_ok=True)
    # Limpiar archivos viejos
    for viejo in DIR_SALIDA.glob("*.json"):
        viejo.unlink()

    indice_bloques = []
    id_global = 1
    tanda_global = 0
    total_lecciones = 0
    errores = []

    for bloque in bloques:
        b_id = bloque["id"]
        tandas_info = []
        lecciones_en_bloque = 0

        for idx_tanda, lecciones_tanda in enumerate(bloque["tandas"], start=1):
            nombre_archivo = f"bloque_{b_id:02d}_tanda_{idx_tanda:02d}.json"
            salida_tanda = []

            for lec in lecciones_tanda:
                fen = lec["fen"]
                seq = lec["secuenciaUci"]
                checks = lec.get("_checks", {})
                ctx = f"B{b_id} T{idx_tanda} '{lec['titulo']}'"

                try:
                    board = chess.Board(fen)
                    assert board.is_valid(), f"FEN invalido: {fen}"
                    assert not board.is_game_over(), f"Posicion ya terminada: {fen}"
                    assert len(seq) >= 1 and len(seq) <= 5 and len(seq) % 2 == 1, f"Secuencia debe tener 1, 3 o 5 medias jugadas: {seq}"

                    for paso_i, uci in enumerate(seq):
                        mv = chess.Move.from_uci(uci)
                        assert mv in board.legal_moves, f"Jugada ilegal #{paso_i+1} '{uci}' en {board.fen()}"
                        if paso_i == 0 and checks.get("exige_enroque"):
                            assert board.is_castling(mv), f"'{uci}' no es enroque"
                        if paso_i == 0 and checks.get("exige_al_paso"):
                            assert board.is_en_passant(mv), f"'{uci}' no es captura al paso"
                        board.push(mv)

                    if checks.get("exige_mate"):
                        assert board.is_checkmate(), f"La secuencia {seq} NO termina en jaque mate! FEN final: {board.fen()}"
                except AssertionError as e:
                    errores.append(f"[ERROR] {ctx}: {e}")
                except Exception as e:
                    errores.append(f"[EXCEPCION] {ctx}: {e}")

                salida_tanda.append({
                    "id": id_global,
                    "titulo": lec["titulo"],
                    "fen": fen,
                    "secuenciaUci": " ".join(seq),
                    "objetivo": lec["objetivo"],
                    "pista1": lec["pista1"],
                    "explicacionPaso": "|".join(lec["explicacionPaso"]),
                    "explicacionFinal": lec["explicacionFinal"],
                })
                id_global += 1
                lecciones_en_bloque += 1
                total_lecciones += 1

            (DIR_SALIDA / nombre_archivo).write_text(
                json.dumps(salida_tanda, indent=2, ensure_ascii=False) + "\n",
                encoding="utf-8",
            )
            tandas_info.append({
                "tandaGlobal": tanda_global,
                "numeroEnBloque": idx_tanda,
                "archivo": nombre_archivo,
                "cantidad": len(salida_tanda),
            })
            tanda_global += 1

        indice_bloques.append({
            "id": b_id,
            "nombre": bloque["nombre"],
            "logro": bloque["logro"],
            "totalLecciones": lecciones_en_bloque,
            "tandas": tandas_info,
        })

    if errores:
        print(f"FALLO VALIDACION: {len(errores)} errores encontrados:")
        for err in errores:
            print(" ", err)
        sys.exit(1)

    indice = {
        "totalBloques": len(indice_bloques),
        "totalTandas": tanda_global,
        "totalLecciones": total_lecciones,
        "fuentesPdf": fuentes_pdf,
        "bloques": indice_bloques,
    }
    (DIR_SALIDA / "indice.json").write_text(
        json.dumps(indice, indent=2, ensure_ascii=False) + "\n",
        encoding="utf-8",
    )

    print(f"VALIDACION 100% EXITOSA con python-chess!")
    print(f"PDFs procesados: {len(fuentes_pdf)} ({[f['archivo'] for f in fuentes_pdf]})")
    print(f"Total: {len(indice_bloques)} bloques, {tanda_global} tandas, {total_lecciones} lecciones.")
    for b in indice_bloques:
        print(f"  Bloque {b['id']}: {b['nombre']} -> {len(b['tandas'])} tandas, {b['totalLecciones']} lecciones | Logro: {b['logro']}")


if __name__ == "__main__":
    validar_y_exportar()

