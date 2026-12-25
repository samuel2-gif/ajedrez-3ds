"""Validador matematico de FEN y soluciones UCI para romfs/datos/lecciones.json."""
import json
import sys

def parse_fen(fen):
    parts = fen.strip().split()
    rows = parts[0].split("/")
    assert len(rows) == 8, f"FEN invalido (filas): {fen}"
    board = [[None] * 8 for _ in range(8)]
    for r, row in enumerate(rows):
        c = 0
        for ch in row:
            if ch.isdigit():
                c += int(ch)
            else:
                board[r][c] = ch
                c += 1
        assert c == 8, f"FEN invalido (cols fila {r}): {fen}"
    turn = parts[1]
    castling = parts[2]
    return board, turn, castling

def find_king(board, color):
    target = "K" if color == "w" else "k"
    for r in range(8):
        for c in range(8):
            if board[r][c] == target:
                return (r, c)
    return None

def is_attacked(board, r, c, by_color):
    # Pawns
    pr = r + 1 if by_color == "w" else r - 1
    pchar = "P" if by_color == "w" else "p"
    for dc in (-1, 1):
        if 0 <= pr < 8 and 0 <= c + dc < 8 and board[pr][c + dc] == pchar:
            return True
    # Knights
    nchar = "N" if by_color == "w" else "n"
    for dr, dc in ((-2,-1),(-2,1),(-1,-2),(-1,2),(1,-2),(1,2),(2,-1),(2,1)):
        nr, nc = r + dr, c + dc
        if 0 <= nr < 8 and 0 <= nc < 8 and board[nr][nc] == nchar:
            return True
    # King
    kchar = "K" if by_color == "w" else "k"
    for dr in (-1, 0, 1):
        for dc in (-1, 0, 1):
            if dr == 0 and dc == 0:
                continue
            nr, nc = r + dr, c + dc
            if 0 <= nr < 8 and 0 <= nc < 8 and board[nr][nc] == kchar:
                return True
    # Sliders
    rchars = ("R", "Q") if by_color == "w" else ("r", "q")
    for dr, dc in ((-1,0),(1,0),(0,-1),(0,1)):
        nr, nc = r + dr, c + dc
        while 0 <= nr < 8 and 0 <= nc < 8:
            p = board[nr][nc]
            if p is not None:
                if p in rchars:
                    return True
                break
            nr += dr
            nc += dc
    bchars = ("B", "Q") if by_color == "w" else ("b", "q")
    for dr, dc in ((-1,-1),(-1,1),(1,-1),(1,1)):
        nr, nc = r + dr, c + dc
        while 0 <= nr < 8 and 0 <= nc < 8:
            p = board[nr][nc]
            if p is not None:
                if p in bchars:
                    return True
                break
            nr += dr
            nc += dc
    return False

def piece_color(ch):
    if ch is None:
        return None
    return "w" if ch.isupper() else "b"

def sq_to_rc(sq):
    return (8 - int(sq[1]), ord(sq[0]) - ord("a"))

def apply_move(board, turn, castling, uci):
    r1, c1 = sq_to_rc(uci[0:2])
    r2, c2 = sq_to_rc(uci[2:4])
    promo = uci[4] if len(uci) >= 5 else None
    p = board[r1][c1]
    assert p is not None and piece_color(p) == turn, f"Sin pieza del bando {turn} en {uci[0:2]}"
    dest = board[r2][c2]
    assert dest is None or piece_color(dest) != turn, f"Captura propia en {uci}"

    # Basic geometry check
    dr, dc = r2 - r1, c2 - c1
    pt = p.lower()
    opp = "b" if turn == "w" else "w"
    nb = [row[:] for row in board]

    if pt == "p":
        step = -1 if turn == "w" else 1
        start_row = 6 if turn == "w" else 1
        if dc == 0:
            assert dest is None, f"Peon bloqueado en {uci}"
            if dr == step:
                pass
            elif dr == 2 * step and r1 == start_row and board[r1 + step][c1] is None:
                pass
            else:
                raise AssertionError(f"Movimiento de peon ilegal: {uci}")
        elif abs(dc) == 1 and dr == step:
            assert dest is not None, f"Captura de peon vacia: {uci}"
        else:
            raise AssertionError(f"Movimiento de peon ilegal: {uci}")
    elif pt == "n":
        assert sorted((abs(dr), abs(dc))) == [1, 2], f"Caballo ilegal: {uci}"
    elif pt == "b":
        assert abs(dr) == abs(dc) and dr != 0, f"Alfil ilegal: {uci}"
        sr, sc = (1 if dr > 0 else -1), (1 if dc > 0 else -1)
        cr, cc = r1 + sr, c1 + sc
        while (cr, cc) != (r2, c2):
            assert board[cr][cc] is None, f"Alfil bloqueado: {uci}"
            cr += sr; cc += sc
    elif pt == "r":
        assert (dr == 0 or dc == 0) and (dr != 0 or dc != 0), f"Torre ilegal: {uci}"
        sr = 0 if dr == 0 else (1 if dr > 0 else -1)
        sc = 0 if dc == 0 else (1 if dc > 0 else -1)
        cr, cc = r1 + sr, c1 + sc
        while (cr, cc) != (r2, c2):
            assert board[cr][cc] is None, f"Torre bloqueada: {uci}"
            cr += sr; cc += sc
    elif pt == "q":
        assert (dr == 0 or dc == 0 or abs(dr) == abs(dc)) and (dr != 0 or dc != 0), f"Dama ilegal: {uci}"
        sr = 0 if dr == 0 else (1 if dr > 0 else -1)
        sc = 0 if dc == 0 else (1 if dc > 0 else -1)
        cr, cc = r1 + sr, c1 + sc
        while (cr, cc) != (r2, c2):
            assert board[cr][cc] is None, f"Dama bloqueada: {uci}"
            cr += sr; cc += sc
    elif pt == "k":
        if abs(dr) <= 1 and abs(dc) <= 1:
            pass
        elif dr == 0 and abs(dc) == 2:
            # Castling
            if turn == "w" and dc == 2:
                assert "K" in castling and board[7][5] is None and board[7][6] is None
                assert not is_attacked(board, 7, 4, opp) and not is_attacked(board, 7, 5, opp) and not is_attacked(board, 7, 6, opp)
                nb[7][5] = nb[7][7]; nb[7][7] = None
            else:
                raise AssertionError(f"Enroque no soportado en validador: {uci}")
        else:
            raise AssertionError(f"Rey ilegal: {uci}")

    nb[r1][c1] = None
    if promo:
        nb[r2][c2] = promo.upper() if turn == "w" else promo.lower()
    else:
        nb[r2][c2] = p

    kr, kc = find_king(nb, turn)
    assert not is_attacked(nb, kr, kc, opp), f"Deja al propio rey en jaque: {uci}"
    return nb, opp, "-"

def main():
    with open("romfs/datos/lecciones.json", "r", encoding="utf-8") as f:
        lecciones = json.load(f)
    counts = [0, 0, 0, 0]
    for lec in lecciones:
        board, turn, castling = parse_fen(lec["fen"])
        wk = find_king(board, "w")
        bk = find_king(board, "b")
        assert wk is not None and bk is not None, f"Falta rey en leccion {lec['id']}"
        moves = lec["solucion"].split()
        assert len(moves) in (1, 3), f"Secuencia debe ser 1 o 3 medias jugadas en {lec['id']}"
        for mv in moves:
            board, turn, castling = apply_move(board, turn, castling, mv)
        counts[lec["modulo"]] += 1
        print(f"OK [{lec['id']:02d}] Mod {lec['modulo']+1} - {lec['titulo']} ({lec['solucion']})")
    print(f"TOTAL VERIFICADAS: {sum(counts)} -> por modulo: {counts}")

if __name__ == "__main__":
    main()
