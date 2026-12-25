#!/usr/bin/env python3
"""
Script de automatizacion de assets para Ajedrez 3DS.

Recorta, limpia fondos/marcos y redimensiona con Image.NEAREST (sin difuminar
pixeles) las 3 hojas de sprites adjuntas en gfx/originales/:
  1. hoja_p1_ui_hud.jpeg    -> gfx/ui_hud/
  2. hoja_p2_p3_extras.jpeg -> gfx/menu/, gfx/personajes/, gfx/cosmeticos/, gfx/mutadores/
  3. hoja_p4_sistema.jpeg   -> gfx/piezas_alternativas/, gfx/sistema/banner.png, icon.png
"""

from collections import deque
from pathlib import Path
from PIL import Image


RAIZ_PROYECTO = Path(__file__).resolve().parent.parent
CARPETA_ORIGINALES = RAIZ_PROYECTO / "gfx" / "originales"


def asegurar_carpeta(ruta: Path) -> None:
    ruta.mkdir(parents=True, exist_ok=True)


def color_similar(c1, c2, tolerancia: int) -> bool:
    return (
        abs(c1[0] - c2[0]) <= tolerancia
        and abs(c1[1] - c2[1]) <= tolerancia
        and abs(c1[2] - c2[2]) <= tolerancia
    )


def eliminar_fondo_por_inundacion(imagen: Image.Image, tolerancia: int = 24) -> Image.Image:
    """Elimina el fondo exterior mediante flood-fill desde los 4 bordes preservando contornos internos."""
    rgba = imagen.convert("RGBA")
    ancho, alto = rgba.size
    pixeles = rgba.load()

    # Tomar muestra de fondo de las 4 esquinas para mayor robustez
    colores_fondo = [
        pixeles[0, 0][:3],
        pixeles[ancho - 1, 0][:3],
        pixeles[0, alto - 1][:3],
        pixeles[ancho - 1, alto - 1][:3],
    ]

    visitado = [[False] * alto for _ in range(ancho)]
    cola = deque()

    def es_fondo(rgb) -> bool:
        return any(color_similar(rgb, cf, tolerancia) for cf in colores_fondo)

    def encolar(x: int, y: int) -> None:
        if 0 <= x < ancho and 0 <= y < alto and not visitado[x][y]:
            if es_fondo(pixeles[x, y][:3]):
                visitado[x][y] = True
                cola.append((x, y))

    for x in range(ancho):
        encolar(x, 0)
        encolar(x, alto - 1)
    for y in range(alto):
        encolar(0, y)
        encolar(ancho - 1, y)

    while cola:
        cx, cy = cola.popleft()
        pixeles[cx, cy] = (0, 0, 0, 0)
        encolar(cx + 1, cy)
        encolar(cx - 1, cy)
        encolar(cx, cy + 1)
        encolar(cx, cy - 1)

    return rgba


def recortar_contenido_opaco(imagen: Image.Image) -> Image.Image:
    bbox = imagen.getbbox()
    if bbox is None:
        return imagen
    return imagen.crop(bbox)


def ajustar_en_lienzo(
    sprite: Image.Image,
    ancho_destino: int,
    alto_destino: int,
    margen: int = 0,
    llenar: bool = False,
    alineacion_vertical: str = "centro",
) -> Image.Image:
    """Redimensiona con Image.NEAREST para mantener el pixel art nitido."""
    if llenar:
        return sprite.resize((ancho_destino, alto_destino), Image.NEAREST)

    max_ancho = max(1, ancho_destino - margen * 2)
    max_alto = max(1, alto_destino - margen * 2)
    escala = min(max_ancho / max(1, sprite.width), max_alto / max(1, sprite.height))
    nuevo_ancho = max(1, int(round(sprite.width * escala)))
    nuevo_alto = max(1, int(round(sprite.height * escala)))

    redimensionado = sprite.resize((nuevo_ancho, nuevo_alto), Image.NEAREST)
    lienzo = Image.new("RGBA", (ancho_destino, alto_destino), (0, 0, 0, 0))
    pos_x = (ancho_destino - nuevo_ancho) // 2

    if alineacion_vertical == "arriba":
        pos_y = margen
    elif alineacion_vertical == "abajo":
        pos_y = alto_destino - margen - nuevo_alto
    else:
        pos_y = (alto_destino - nuevo_alto) // 2

    lienzo.paste(redimensionado, (pos_x, pos_y), redimensionado)
    return lienzo


def detectar_columnas(imagen_rgb: Image.Image, y0: int, y1: int, bg, tol: int = 22, hueco_minimo: int = 8):
    """Detecta segmentos horizontales de sprites dentro de una banda [y0, y1] fusionando huecos menores a hueco_minimo."""
    ancho, _ = imagen_rgb.size
    px = imagen_rgb.load()
    segmentos = []
    en_seg = False
    x_ini = 0

    for x in range(ancho):
        activos = 0
        for y in range(y0, y1, 2):
            if not color_similar(px[x, y], bg, tol):
                activos += 1
        if activos > 2 and not en_seg:
            en_seg = True
            x_ini = x
        elif activos <= 2 and en_seg:
            en_seg = False
            if x - x_ini > 8:
                segmentos.append([x_ini, x])
    if en_seg and ancho - x_ini > 8:
        segmentos.append([x_ini, ancho])

    # Fusionar partes muy cercanas del mismo icono (ej. barras de pausa o volumen)
    fusionados = []
    for seg in segmentos:
        if fusionados and (seg[0] - fusionados[-1][1]) < hueco_minimo:
            fusionados[-1][1] = seg[1]
        else:
            fusionados.append(seg)
    return [(a, b) for a, b in fusionados]


def limpiar_islas_pequenas(imagen_rgba: Image.Image, min_pixeles: int = 8) -> Image.Image:
    """Elimina pixeles aislados de ruido de textura (componentes conexas menores a min_pixeles)."""
    ancho, alto = imagen_rgba.size
    px = imagen_rgba.load()
    visitado = [[False] * alto for _ in range(ancho)]

    for y in range(alto):
        for x in range(ancho):
            if px[x, y][3] == 0 or visitado[x][y]:
                continue
            componente = []
            cola = deque([(x, y)])
            visitado[x][y] = True
            while cola:
                cx, cy = cola.popleft()
                componente.append((cx, cy))
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    nx, ny = cx + dx, cy + dy
                    if 0 <= nx < ancho and 0 <= ny < alto and not visitado[nx][ny] and px[nx, ny][3] > 0:
                        visitado[nx][ny] = True
                        cola.append((nx, ny))
            if len(componente) < min_pixeles:
                for cx, cy in componente:
                    px[cx, cy] = (0, 0, 0, 0)
    return imagen_rgba


def extraer_overlay_por_diferencia(
    casilla_con_overlay: Image.Image,
    casilla_base: Image.Image,
    tipo_overlay: str,
) -> Image.Image:
    """
    Extrae limpiamente los overlays de 28x28 px con fondo transparente sin restos de veta de madera.
    """
    base = casilla_base.convert("RGB").resize((28, 28), Image.NEAREST)
    obj = casilla_con_overlay.convert("RGB").resize((28, 28), Image.NEAREST)
    px_base = base.load()
    px_obj = obj.load()

    salida = Image.new("RGBA", (28, 28), (0, 0, 0, 0))
    px_sal = salida.load()

    if tipo_overlay == "sombra":
        # Sombra eliptica suave en la base de la pieza (limpia y reutilizable sobre clara/oscura)
        for y in range(28):
            for x in range(28):
                dx = (x - 13.5) / 9.5
                dy = (y - 21.5) / 4.2
                dist2 = dx * dx + dy * dy
                if dist2 <= 1.0:
                    alfa = int(115 * (1.0 - 0.55 * dist2))
                    px_sal[x, y] = (12, 8, 6, alfa)
        return salida

    if tipo_overlay == "legal":
        # Extraer el circulo central claro dentro de un radio de 6 px del centro
        for y in range(28):
            for x in range(28):
                dx = x - 13.5
                dy = y - 13.5
                if dx * dx + dy * dy <= 5.2 * 5.2:
                    ro, go, bo = px_obj[x, y]
                    rb, gb, bb = px_base[x, y]
                    if (ro + go + bo) - (rb + gb + bb) > 35:
                        px_sal[x, y] = (ro, go, bo, 235)
        return limpiar_islas_pequenas(salida, min_pixeles=10)

    if tipo_overlay == "captura":
        # Solo conservar las 4 esquinas rojas/oscuras interiores (zona de los corchetes)
        for y in range(4, 24):
            for x in range(4, 24):
                ro, go, bo = px_obj[x, y]
                rb, gb, bb = px_base[x, y]
                diff = abs(ro - rb) + abs(go - gb) + abs(bo - bb)
                es_oscuro_o_rojo = (ro > go + 25) or ((ro + go + bo) < 160)
                if diff > 55 and es_oscuro_o_rojo:
                    px_sal[x, y] = (ro, go, bo, 255)
        return limpiar_islas_pequenas(salida, min_pixeles=6)

    if tipo_overlay == "seleccion":
        # Brillo dorado en el perimetro (borde de 4 px)
        for y in range(28):
            for x in range(28):
                en_borde = x < 4 or x >= 24 or y < 4 or y >= 24
                if en_borde:
                    ro, go, bo = px_obj[x, y]
                    rb, gb, bb = px_base[x, y]
                    if (ro + go + bo) - (rb + gb + bb) > 35:
                        px_sal[x, y] = (ro, go, bo, 240)
        return limpiar_islas_pequenas(salida, min_pixeles=6)

    if tipo_overlay == "marco_dorado":
        for y in range(28):
            for x in range(28):
                en_borde = x < 5 or x >= 23 or y < 5 or y >= 23
                if en_borde:
                    ro, go, bo = px_obj[x, y]
                    rb, gb, bb = px_base[x, y]
                    if abs(ro - rb) + abs(go - gb) + abs(bo - bb) > 45:
                        px_sal[x, y] = (ro, go, bo, 255)
        return limpiar_islas_pequenas(salida, min_pixeles=6)

    if tipo_overlay == "jaque":
        # Tinte rojo sutil en toda la casilla + esquinas rojas intensas
        for y in range(28):
            for x in range(28):
                ro, go, bo = px_obj[x, y]
                rb, gb, bb = px_base[x, y]
                en_borde = x < 6 or x >= 22 or y < 6 or y >= 22
                if en_borde and (ro - go) > 35 and (abs(ro - rb) + abs(go - gb) + abs(bo - bb) > 35):
                    px_sal[x, y] = (ro, go, bo, 245)
                else:
                    px_sal[x, y] = (220, 35, 35, 95)
        return salida

    # borde_punteado
    for y in range(28):
        for x in range(28):
            en_borde = x < 4 or x >= 24 or y < 4 or y >= 24
            if en_borde:
                ro, go, bo = px_obj[x, y]
                rb, gb, bb = px_base[x, y]
                if abs(ro - rb) + abs(go - gb) + abs(bo - bb) > 45:
                    px_sal[x, y] = (ro, go, bo, 255)
    return limpiar_islas_pequenas(salida, min_pixeles=2)


def procesar_hoja_p1_ui_hud() -> None:
    ruta = CARPETA_ORIGINALES / "hoja_p1_ui_hud.jpeg"
    carpeta_salida = RAIZ_PROYECTO / "gfx" / "ui_hud"
    asegurar_carpeta(carpeta_salida)

    imagen = Image.open(ruta).convert("RGB")
    bg = imagen.getpixel((10, 10))

    # --- FILA 1: Overlays sobre casillas (28x28 px, fondo transparente) ---
    cols_f1 = detectar_columnas(imagen, 128, 301, bg, tol=22, hueco_minimo=10)
    casilla_clara_ref = imagen.crop((cols_f1[0][0], 128, cols_f1[0][1], 301))
    casilla_oscura_ref = imagen.crop((cols_f1[1][0], 128, cols_f1[1][1], 301))

    mapa_overlays = [
        (2, "overlay_sombra_pieza.png", casilla_clara_ref, "sombra"),
        (3, "overlay_movimiento_legal.png", casilla_clara_ref, "legal"),
        (4, "overlay_seleccion_dorada.png", casilla_clara_ref, "seleccion"),
        (5, "overlay_captura_esquinas.png", casilla_clara_ref, "captura"),
        (6, "overlay_marco_dorado.png", casilla_clara_ref, "marco_dorado"),
        (7, "overlay_jaque_rojo.png", casilla_oscura_ref, "jaque"),
        (8, "overlay_borde_punteado.png", casilla_clara_ref, "borde_punteado"),
    ]
    for indice, nombre, referencia, tipo_overlay in mapa_overlays:
        recorte = imagen.crop((cols_f1[indice][0], 128, cols_f1[indice][1], 301))
        overlay = extraer_overlay_por_diferencia(recorte, referencia, tipo_overlay)
        overlay.save(carpeta_salida / nombre)

    # --- FILA 2 IZQUIERDA: Panel nine-slice de madera (9 piezas de 16x16 px) ---
    # Detectamos exactamente las 3 filas y 3 columnas del bloque nine-slice (x=175..605, y=348..775)
    cols_ns = detectar_columnas(imagen, 350, 772, bg, tol=22, hueco_minimo=6)
    # Filtramos solo las 3 columnas del nine-slice (x < 650)
    cols_ns = [c for c in cols_ns if c[1] < 650]

    # Detectar las 3 bandas verticales dentro de x=181..600
    px = imagen.load()
    bandas_ns = []
    en_b = False
    yb0 = 0
    for y in range(348, 775):
        activos = sum(1 for x in range(181, 600, 3) if not color_similar(px[x, y], bg, 22))
        if activos > 5 and not en_b:
            en_b = True
            yb0 = y
        elif activos <= 5 and en_b:
            en_b = False
            if y - yb0 > 20:
                bandas_ns.append((yb0, y))
    if en_b and 775 - yb0 > 20:
        bandas_ns.append((yb0, 775))

    nombres_ns = [
        ["panel_sup_izq.png", "panel_sup_centro.png", "panel_sup_der.png"],
        ["panel_med_izq.png", "panel_med_centro.png", "panel_med_der.png"],
        ["panel_inf_izq.png", "panel_inf_centro.png", "panel_inf_der.png"],
    ]
    for fila_idx in range(3):
        for col_idx in range(3):
            x0, x1 = cols_ns[col_idx]
            y0, y1 = bandas_ns[fila_idx]
            bloque = imagen.crop((x0, y0, x1, y1)).convert("RGBA")
            bloque = ajustar_en_lienzo(bloque, 16, 16, llenar=True)
            bloque.save(carpeta_salida / nombres_ns[fila_idx][col_idx])

    # --- FILA 2 CENTRO: Marco del selector de coronacion y sus 4 botones ---
    recorte_modal = eliminar_fondo_por_inundacion(imagen.crop((698, 430, 1304, 700)), tolerancia=24)
    recorte_modal = recortar_contenido_opaco(recorte_modal)
    marco_coronacion = ajustar_en_lienzo(recorte_modal, 200, 80, llenar=True)
    marco_coronacion.save(carpeta_salida / "marco_coronacion.png")

    # Los 4 botones interiores dentro del modal (Dama, Torre, Alfil, Caballo)
    # En coordenadas de la hoja original: y ~ [503..620], 4 cajas uniformes dentro de x=[742..1258]
    ancho_caja = (1258 - 742) / 4.0
    nombres_coronacion = [
        "boton_coronacion_dama.png",
        "boton_coronacion_torre.png",
        "boton_coronacion_alfil.png",
        "boton_coronacion_caballo.png",
    ]
    for i, nombre in enumerate(nombres_coronacion):
        bx0 = int(742 + i * ancho_caja + 6)
        bx1 = int(742 + (i + 1) * ancho_caja - 6)
        boton = imagen.crop((bx0, 502, bx1, 622)).convert("RGBA")
        boton = ajustar_en_lienzo(boton, 36, 36, llenar=True)
        boton.save(carpeta_salida / nombre)

    # --- FILA 2 DERECHA: Esquinas ornamentales y divisores ---
    esquinas_coords = [
        ("ornamento_esquina_sup_izq.png", (1410, 405, 1515, 510)),
        ("ornamento_esquina_sup_der.png", (1600, 405, 1706, 510)),
        ("ornamento_esquina_inf_izq.png", (1410, 625, 1515, 730)),
        ("ornamento_esquina_inf_der.png", (1600, 625, 1706, 730)),
    ]
    for nombre, caja in esquinas_coords:
        spr = recortar_contenido_opaco(eliminar_fondo_por_inundacion(imagen.crop(caja), 24))
        ajustar_en_lienzo(spr, 16, 16, margen=0).save(carpeta_salida / nombre)

    div_h = recortar_contenido_opaco(eliminar_fondo_por_inundacion(imagen.crop((1410, 540, 1706, 592)), 24))
    ajustar_en_lienzo(div_h, 64, 8, llenar=True).save(carpeta_salida / "divisor_horizontal.png")

    div_v = recortar_contenido_opaco(eliminar_fondo_por_inundacion(imagen.crop((1755, 405, 1800, 730)), 24))
    ajustar_en_lienzo(div_v, 8, 64, llenar=True).save(carpeta_salida / "divisor_vertical.png")

    # --- FILA 3: 11 iconos utilitarios de HUD (16x16 px, fondo transparente) ---
    cols_f3 = detectar_columnas(imagen, 820, 908, bg, tol=22, hueco_minimo=20)
    nombres_hud = [
        "icono_reloj.png",
        "icono_volumen.png",
        "icono_candado_fairplay.png",
        "icono_deshacer.png",
        "icono_tablas.png",
        "icono_rendirse.png",
        "icono_pausa.png",
        "icono_inicio_partida.png",
        "icono_jugada_anterior.png",
        "icono_jugada_siguiente.png",
        "icono_fin_partida.png",
    ]
    assert len(cols_f3) == len(nombres_hud), f"Esperaba 11 iconos HUD, detecte {len(cols_f3)}: {cols_f3}"
    for (x0, x1), nombre in zip(cols_f3, nombres_hud):
        recorte = eliminar_fondo_por_inundacion(imagen.crop((x0 - 4, 820, x1 + 4, 908)), 24)
        recorte = recortar_contenido_opaco(recorte)
        ajustar_en_lienzo(recorte, 16, 16, margen=1).save(carpeta_salida / nombre)

    # --- FILA 4: 11 botones fisicos de Nintendo 3DS ---
    cols_f4 = detectar_columnas(imagen, 930, 1035, bg, tol=22, hueco_minimo=16)
    espec_botones = [
        ("boton_a.png", 16, 16),
        ("boton_b.png", 16, 16),
        ("boton_x.png", 16, 16),
        ("boton_y.png", 16, 16),
        ("boton_l.png", 24, 16),
        ("boton_r.png", 24, 16),
        ("boton_start.png", 24, 16),
        ("boton_select.png", 24, 16),
        ("boton_dpad.png", 16, 16),
        ("boton_stylus.png", 16, 16),
        ("boton_circlepad.png", 16, 16),
    ]
    assert len(cols_f4) == len(espec_botones), f"Esperaba 11 botones 3DS, detecte {len(cols_f4)}: {cols_f4}"
    for (x0, x1), (nombre, ancho_d, alto_d) in zip(cols_f4, espec_botones):
        recorte = eliminar_fondo_por_inundacion(imagen.crop((x0 - 4, 930, x1 + 4, 1035)), 24)
        recorte = recortar_contenido_opaco(recorte)
        ajustar_en_lienzo(recorte, ancho_d, alto_d, margen=0).save(carpeta_salida / nombre)


def extraer_sprite_sin_marco(imagen: Image.Image, caja, margen_marco: int = 16, tol_interior: int = 24) -> Image.Image:
    """Recorta el interior de una celda con marco de madera y elimina su fondo azulado/oscuro."""
    x0, y0, x1, y1 = caja
    interior = imagen.crop((x0 + margen_marco, y0 + margen_marco, x1 - margen_marco, y1 - margen_marco))
    limpio = eliminar_fondo_por_inundacion(interior, tolerancia=tol_interior)
    return recortar_contenido_opaco(limpio)


def procesar_hoja_p2_p3_extras() -> None:
    ruta = CARPETA_ORIGINALES / "hoja_p2_p3_extras.jpeg"
    imagen = Image.open(ruta).convert("RGB")
    bg = imagen.getpixel((10, 10))

    carpeta_menu = RAIZ_PROYECTO / "gfx" / "menu"
    carpeta_personajes = RAIZ_PROYECTO / "gfx" / "personajes"
    carpeta_cosmeticos = RAIZ_PROYECTO / "gfx" / "cosmeticos"
    carpeta_mutadores = RAIZ_PROYECTO / "gfx" / "mutadores"
    for carpeta in (carpeta_menu, carpeta_personajes, carpeta_cosmeticos, carpeta_mutadores):
        asegurar_carpeta(carpeta)

    # --- FILA 1 -> menu.t3s (cabecera, fondo madera 64x64, 8 iconos de modo 32x32) ---
    cols_f1 = detectar_columnas(imagen, 190, 375, bg, tol=22, hueco_minimo=10)
    assert len(cols_f1) == 10, f"Esperaba 10 elementos en Fila 1 de extras, detecte {len(cols_f1)}"

    logo = recortar_contenido_opaco(eliminar_fondo_por_inundacion(imagen.crop((cols_f1[0][0] - 4, 188, cols_f1[0][1] + 4, 376)), 24))
    ajustar_en_lienzo(logo, 200, 96, margen=0).save(carpeta_menu / "cabecera_logo.png")

    fondo_madera = imagen.crop((cols_f1[1][0], 212, cols_f1[1][1], 370)).convert("RGBA")
    ajustar_en_lienzo(fondo_madera, 64, 64, llenar=True).save(carpeta_menu / "fondo_madera_tile.png")

    nombres_modos = [
        "modo_pass_and_play.png",
        "modo_bot.png",
        "modo_entrenador.png",
        "modo_puzzles.png",
        "modo_arcade.png",
        "modo_online.png",
        "modo_logros.png",
        "modo_ajustes.png",
    ]
    for i, nombre in enumerate(nombres_modos):
        x0, x1 = cols_f1[2 + i]
        icono = recortar_contenido_opaco(eliminar_fondo_por_inundacion(imagen.crop((x0 - 2, 205, x1 + 2, 374)), 22))
        ajustar_en_lienzo(icono, 32, 32, llenar=True).save(carpeta_menu / nombre)

    # --- FILA 2 -> personajes.t3s (2 retratos entrenador + 5 avatares ELO, 48x48 px) ---
    cols_f2 = detectar_columnas(imagen, 428, 602, bg, tol=22, hueco_minimo=10)
    nombres_personajes = [
        "entrenador_neutral.png",
        "entrenador_celebrando.png",
        "rival_elo_1.png",
        "rival_elo_2.png",
        "rival_elo_3.png",
        "rival_elo_4.png",
        "rival_elo_5.png",
    ]
    assert len(cols_f2) == len(nombres_personajes), f"Esperaba 7 personajes, detecte {len(cols_f2)}"
    for (x0, x1), nombre in zip(cols_f2, nombres_personajes):
        retrato = recortar_contenido_opaco(eliminar_fondo_por_inundacion(imagen.crop((x0 - 2, 428, x1 + 2, 602)), 22))
        ajustar_en_lienzo(retrato, 48, 48, llenar=True).save(carpeta_personajes / nombre)

    # --- FILA 3 -> cosmeticos.t3s (8 accesorios sin marco, 28x28 px alineados arriba) ---
    cols_f3 = detectar_columnas(imagen, 730, 882, bg, tol=22, hueco_minimo=10)
    nombres_cosmeticos = [
        "cosmetico_gorra_roja.png",
        "cosmetico_corona.png",
        "cosmetico_gafas.png",
        "cosmetico_gorro_verde.png",
        "cosmetico_lazo.png",
        "cosmetico_casco.png",
        "cosmetico_estrella.png",
        "cosmetico_insignia_alada.png",
    ]
    assert len(cols_f3) == len(nombres_cosmeticos), f"Esperaba 8 cosmeticos, detecte {len(cols_f3)}"
    for (x0, x1), nombre in zip(cols_f3, nombres_cosmeticos):
        spr = extraer_sprite_sin_marco(imagen, (x0, 734, x1, 878), margen_marco=15, tol_interior=24)
        ajustar_en_lienzo(spr, 28, 28, margen=2, alineacion_vertical="arriba").save(carpeta_cosmeticos / nombre)

    # --- FILA 4 -> mutadores.t3s (9 mutadores 28x28 + reticula 16x16 + cartuchos 12x12) ---
    cols_f4 = detectar_columnas(imagen, 920, 1072, bg, tol=22, hueco_minimo=10)
    assert len(cols_f4) == 11, f"Esperaba 11 elementos en Fila 4 de mutadores, detecte {len(cols_f4)}"

    espec_mutadores = [
        ("mutador_teletransporte.png", True),
        ("mutador_escudo.png", True),
        ("mutador_rey_colina.png", False),  # Marca de casilla completa
        ("mutador_niebla_guerra.png", True),
        ("mutador_bomba.png", True),
        ("mutador_explosion_1.png", True),
        ("mutador_explosion_2.png", True),
        ("mutador_explosion_3.png", True),
        ("mutador_escopeta.png", True),
    ]
    for i, (nombre, quitar_fondo_interior) in enumerate(espec_mutadores):
        x0, x1 = cols_f4[i]
        if quitar_fondo_interior:
            spr = extraer_sprite_sin_marco(imagen, (x0, 924, x1, 1068), margen_marco=15, tol_interior=26)
            ajustar_en_lienzo(spr, 28, 28, margen=1).save(carpeta_mutadores / nombre)
        else:
            interior = imagen.crop((x0 + 14, 924 + 14, x1 - 14, 1068 - 14)).convert("RGBA")
            ajustar_en_lienzo(interior, 28, 28, llenar=True).save(carpeta_mutadores / nombre)

    # Reticula (16x16 px) y cartuchos (12x12 px)
    x0, x1 = cols_f4[9]
    reticula = extraer_sprite_sin_marco(imagen, (x0, 995, x1, 1068), margen_marco=8, tol_interior=24)
    ajustar_en_lienzo(reticula, 16, 16, margen=1).save(carpeta_mutadores / "mutador_reticula.png")

    x0, x1 = cols_f4[10]
    cartuchos = extraer_sprite_sin_marco(imagen, (x0, 995, x1, 1068), margen_marco=8, tol_interior=24)
    ajustar_en_lienzo(cartuchos, 12, 12, margen=0).save(carpeta_mutadores / "mutador_cartuchos.png")


def procesar_hoja_p4_sistema() -> None:
    ruta = CARPETA_ORIGINALES / "hoja_p4_sistema.jpeg"
    imagen = Image.open(ruta).convert("RGB")
    bg = imagen.getpixel((10, 10))

    carpeta_alt = RAIZ_PROYECTO / "gfx" / "piezas_alternativas"
    carpeta_sistema = RAIZ_PROYECTO / "gfx" / "sistema"
    asegurar_carpeta(carpeta_alt)
    asegurar_carpeta(carpeta_sistema)

    # --- FILA 1: 6 piezas alternativas sin marco (28x28 px, fondo transparente) ---
    cols_f1 = detectar_columnas(imagen, 155, 458, bg, tol=22, hueco_minimo=10)
    nombres_alt = [
        "rey_blanco_alt.png",
        "dama_blanca_alt.png",
        "alfil_blanco_alt.png",
        "rey_negro_alt.png",
        "dama_negra_alt.png",
        "alfil_negro_alt.png",
    ]
    assert len(cols_f1) == len(nombres_alt), f"Esperaba 6 piezas alternativas, detecte {len(cols_f1)}"
    for (x0, x1), nombre in zip(cols_f1, nombres_alt):
        spr = extraer_sprite_sin_marco(imagen, (x0, 157, x1, 456), margen_marco=22, tol_interior=26)
        ajustar_en_lienzo(spr, 28, 28, margen=1, alineacion_vertical="abajo").save(carpeta_alt / nombre)

    # --- FILA 2: icon.png (48x48 px en la raiz) y gfx/sistema/banner.png ---
    cols_f2 = detectar_columnas(imagen, 625, 980, bg, tol=22, hueco_minimo=10)
    assert len(cols_f2) == 3, f"Esperaba 3 elementos en Fila 2 de sistema, detecte {len(cols_f2)}"

    # Usamos el icono del caballo dorado (elemento 0) para icon.png (48x48 px, estandar SMDH 3DS)
    icono_caballo = recortar_contenido_opaco(
        eliminar_fondo_por_inundacion(imagen.crop((cols_f2[0][0] - 4, 625, cols_f2[0][1] + 4, 980)), 24)
    )
    ajustar_en_lienzo(icono_caballo, 48, 48, llenar=True).save(RAIZ_PROYECTO / "icon.png")

    # Guardamos el banner ancho en gfx/sistema/banner.png (256x128 proporcional o 256x100)
    banner = recortar_contenido_opaco(
        eliminar_fondo_por_inundacion(imagen.crop((cols_f2[1][0] - 4, 625, cols_f2[1][1] + 4, 980)), 24)
    )
    ajustar_en_lienzo(banner, 256, 104, llenar=True).save(carpeta_sistema / "banner.png")


def main() -> None:
    print("Procesando hoja_p1_ui_hud.jpeg...")
    procesar_hoja_p1_ui_hud()
    print("Procesando hoja_p2_p3_extras.jpeg...")
    procesar_hoja_p2_p3_extras()
    print("Procesando hoja_p4_sistema.jpeg...")
    procesar_hoja_p4_sistema()
    print("Todas las texturas fueron recortadas y guardadas correctamente.")


if __name__ == "__main__":
    main()
