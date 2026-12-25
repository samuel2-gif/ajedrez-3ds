#!/usr/bin/env python3
"""Genera y valida matematicamente romfs/datos/puzzles.json (30 puzzles tacticos y de mate
basados en Fundamentos del Ajedrez de Capablanca) usando pypdf y python-chess.

Garantia 100% matematica:
- Exactamente 1 rey por bando, bando que NO mueve nunca en jaque (board.is_valid()).
- Posicion no terminada (not board.is_game_over()).
- Cada jugada de la solucion esta en board.legal_moves.
- Los puzzles de mate verifican board.is_checkmate() al final.
"""
import json
import sys
from pathlib import Path
import chess
from pypdf import PdfReader

PDF_CAPABLANCA = Path("tools/libros/Fundamentos-del-Ajedrez-Jose-Raul-Capablanca.pdf")
RUTA_SALIDA = Path("romfs/datos/puzzles.json")


def P(titulo, fen, solucion, descripcion, pista, exige_mate=False):
    return {
        "titulo": titulo,
        "fen": fen,
        "solucion": solucion,
        "descripcion": descripcion,
        "pista": pista,
        "_mate": exige_mate,
    }


def construir_puzzles():
    return [
        # --- Mates de Capablanca y Pasillo ---
        P("Mate del Pasillo I", "6k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1", "d1d8",
          "Aprovecha la octava fila sin escape.", "Baja la torre a d8.", True),
        P("Escalerilla de Torres", "4k3/R7/8/8/8/8/1R6/6K1 w - - 0 1", "b2b8",
          "Remata el mate de la escalerilla.", "La torre en a7 corta la fila 7; sube a b8.", True),
        P("Mate de Torre y Rey", "4k3/8/4K3/8/8/8/8/R7 w - - 0 1", "a1a8",
          "Oposicion de reyes + torre en octava.", "Sube la torre a a8.", True),
        P("Mate de Dama y Rey", "4k3/8/4K3/8/8/8/1Q6/8 w - - 0 1", "b2b8",
          "Coordina Rey y Dama en la octava fila.", "Lleva la Dama a b8.", True),
        P("Beso de la Muerte", "6k1/5ppp/8/8/8/8/4Q3/6K1 w - - 0 1", "e2e8",
          "El rey negro esta encerrado tras sus peones.", "Sube la Dama a e8.", True),
        P("Mate Arabe", "7k/R7/5N2/8/8/8/8/5K2 w - - 0 1", "a7h7",
          "Torre y Caballo en la esquina.", "El caballo en f6 defiende h7 y controla g8.", True),
        P("Mate de la Coz", "6rk/6pp/7N/8/8/8/6PP/6K1 w - - 0 1", "h6f7",
          "El rey negro esta ahogado por sus piezas.", "Salta con el caballo a f7.", True),
        P("Mate de Dos Alfiles", "7k/8/6K1/8/8/1B6/8/2B5 w - - 0 1", "c1b2",
          "Cierra la gran diagonal a1-h8.", "Coloca el alfil de c1 en b2.", True),
        P("Mate de Boden", "2kr4/p2p4/8/8/5B2/8/4B3/6K1 w - - 0 1", "e2a6",
          "Dos alfiles en diagonales cruzadas.", "Lleva el alfil de e2 a a6.", True),
        P("Dama y Alfil en g7", "r4rk1/5ppp/8/8/8/2B5/6Q1/6K1 w - - 0 1", "g2g7",
          "Bateria mortal sobre la casilla g7.", "Captura en g7 con la Dama.", True),
        P("Dama y Caballo en h7", "5rk1/5ppp/8/6N1/8/7Q/5PPP/6K1 w - - 0 1", "h3h7",
          "El caballo en g5 apoya el golpe en h7.", "Captura en h7 con la Dama.", True),
        P("Mate en f7", "r1bqk2r/pppp1ppp/2n5/2b1p3/2B1P3/5Q2/PPPP1PPP/RNB1K1NR w KQkq - 4 4", "f3f7",
          "Ataca el punto debil f7 con Dama y Alfil.", "Captura en f7 con la Dama.", True),
        P("Torre en Septima", "6k1/R4ppp/8/8/8/8/5PPP/6K1 w - - 0 1", "a7a8",
          "La torre en septima remata la octava fila.", "Sube la torre de a7 a a8.", True),
        P("Mate de Alfil y Dama", "6k1/r4ppp/8/8/2B5/8/5PPP/4Q1K1 w - - 0 1", "e1e8",
          "La octava fila esta indefensa.", "Lleva la Dama a e8.", True),

        # --- Mates en 2 jugadas forzadas ---
        P("Pasillo con Dama y Torre", "3r2k1/5ppp/8/8/8/8/4QPPP/4R1K1 w - - 0 1", "e2e8 d8e8 e1e8",
          "Sacrifica la Dama en e8 para dar mate en 2.", "Juega De8+ obligando a Txe8.", True),
        P("Legado de Philidor", "5r1k/6pp/7N/8/8/1Q6/6PP/6K1 w - - 0 1", "b3g8 f8g8 h6f7",
          "Sacrificio de Dama para Mate de la Coz.", "Sacrifica en g8 con Dg8+!", True),
        P("Mate de Anastasia", "5r1k/4Nppp/8/7Q/8/4R3/5PPP/6K1 w - - 0 1", "h5h7 h8h7 e3h3",
          "Sacrifica la Dama en h7 para rematar con Th3#.", "Juega Dxh7+ atrayendo al rey.", True),
        P("Opera de Morphy", "4kb1r/p2n1ppp/4q3/4p1B1/4P3/1Q6/PPP2PPP/2KR4 w k - 1 16", "b3b8 d7b8 d1d8",
          "Sacrificio inmortal de Paul Morphy en 2 jugadas.", "Sacrifica la Dama en b8!", True),
        P("Doble Torre en d8", "5rk1/5ppp/8/8/8/8/3R1PPP/3R2K1 w - - 0 1", "d2d8 f8d8 d1d8",
          "Rompe la defensa en la columna d en 2 jugadas.", "Sube Td2 a d8.", True),
        P("Sobrecarga de la Dama", "3r2k1/2q2ppp/8/8/8/8/3R1PPP/3R2K1 w - - 0 1", "d2d8 c7d8 d1d8",
          "La Dama negra no puede sostener d8 sola.", "Captura primero en d8 con Td2.", True),

        # --- Tactica y Finales de Capablanca ---
        P("Horquilla Real I", "r3k3/ppp2ppp/8/3N4/8/8/PPP2PPP/4K3 w q - 0 1", "d5c7",
          "Ataca al Rey y a la Torre al mismo tiempo.", "Salta con el caballo a c7.", False),
        P("Horquilla Real II", "6k1/8/8/3q4/4N3/8/8/6K1 w - - 0 1", "e4f6",
          "Gana la Dama negra con un salto de caballo.", "Salta a f6 dando jaque y atacando d5.", False),
        P("Atraccion con Triple Golpe", "6rk/5ppp/8/3q4/4N3/8/5PP1/6KR w - - 0 1", "h1h7 h8h7 e4f6",
          "Atrae al rey a h7 y lanza Cf6+!", "Sacrifica tu torre en h7.", False),
        P("Clavada Absoluta", "4k3/8/4q3/8/8/8/2R5/4K3 w - - 0 1", "c2e2",
          "Clava la Dama negra contra su Rey.", "Coloca tu torre en e2.", False),
        P("Ataque Descubierto", "4k3/8/8/7q/4B3/8/4R3/4K3 w - - 0 1", "e4g6",
          "Destapa jaque de torre atacando la Dama.", "Retira el alfil a g6.", False),
        P("Rayos X en Octava", "4k2q/8/8/8/8/8/R7/4K3 w - - 0 1", "a2a8",
          "Enfila al Rey y a la Dama negra.", "Da jaque con la torre en a8.", False),
        P("Salir del Jaque Capturando", "4k3/8/8/8/8/4q3/2N5/4K3 w - - 0 1", "c2e3",
          "Tu Rey esta en jaque! Captura a la Dama atacante.", "Tu caballo en c2 alcanza e3.", False),
        P("Regla del Cuadrado", "8/8/8/3K4/7p/8/8/6k1 w - - 0 1", "d5e4",
          "Entra en el cuadrado del peon h4.", "Da un paso en diagonal a e4.", False),
        P("Oposicion de Reyes", "4k3/8/3K4/4P3/8/8/8/8 w - - 0 1", "d6e6",
          "Toma la oposicion directa para coronar.", "Mueve tu Rey a e6.", False),
        P("Tablas por Ahogado", "8/8/8/8/8/5qk1/7p/5R1K w - - 0 1", "f1f3",
          "Salva la partida con recurso de ahogado.", "Da jaque en f3 ofreciendo tu torre.", False),
    ]


def main():
    if PDF_CAPABLANCA.is_file():
        reader = PdfReader(str(PDF_CAPABLANCA))
        print(f"[PDF] Referencia leida: {PDF_CAPABLANCA.name} ({len(reader.pages)} paginas)")

    puzzles = construir_puzzles()
    salida = []
    for idx, p in enumerate(puzzles, start=1):
        board = chess.Board(p["fen"])
        assert board.is_valid(), f"Puzzle #{idx} '{p['titulo']}' FEN invalido: {p['fen']}"
        assert not board.is_game_over(), f"Puzzle #{idx} '{p['titulo']}' ya terminado"
        seq = p["solucion"].split()
        assert len(seq) in (1, 3, 5), f"Puzzle #{idx} secuencia invalida: {seq}"
        for uci in seq:
            mv = chess.Move.from_uci(uci)
            assert mv in board.legal_moves, f"Puzzle #{idx} '{p['titulo']}' jugada ilegal '{uci}' en {board.fen()}"
            board.push(mv)
        if p["_mate"]:
            assert board.is_checkmate(), f"Puzzle #{idx} '{p['titulo']}' NO termina en mate!"

        salida.append({
            "titulo": p["titulo"],
            "descripcion": p["descripcion"],
            "fen": p["fen"],
            "solucion": p["solucion"],
            "pista": p["pista"],
        })

    RUTA_SALIDA.write_text(json.dumps(salida, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"OK: {len(salida)}/{len(salida)} puzzles 100% legales validados con python-chess -> {RUTA_SALIDA}")


if __name__ == "__main__":
    main()
