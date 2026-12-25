#include "ajedrez/Tablero.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace Ajedrez3DS {

namespace {

// Pieza vacia estatica devuelta cuando se consulta una coordenada fuera de rango
const Pieza PIEZA_VACIA{};

char convertirPiezaACaracterFEN(const Pieza& pieza) {
    char letra = '?';
    switch (pieza.tipo) {
        case TipoPieza::Peon:    letra = 'p'; break;
        case TipoPieza::Torre:   letra = 'r'; break;
        case TipoPieza::Caballo: letra = 'n'; break;
        case TipoPieza::Alfil:   letra = 'b'; break;
        case TipoPieza::Dama:    letra = 'q'; break;
        case TipoPieza::Rey:     letra = 'k'; break;
        default:                 return '?';
    }
    if (pieza.color == ColorPieza::Blancas) {
        letra = static_cast<char>(letra - 'a' + 'A');
    }
    return letra;
}

} // namespace

Tablero::Tablero() {
    reiniciarPosicionInicial();
}

void Tablero::reiniciarPosicionInicial() {
    // Limpiar todas las casillas del tablero
    for (int fila = 0; fila < 8; ++fila) {
        for (int columna = 0; columna < 8; ++columna) {
            casillas_[fila][columna] = Pieza{};
        }
    }

    const TipoPieza filaMayor[8] = {
        TipoPieza::Torre, TipoPieza::Caballo, TipoPieza::Alfil, TipoPieza::Dama,
        TipoPieza::Rey,   TipoPieza::Alfil,   TipoPieza::Caballo, TipoPieza::Torre
    };

    // Colocar piezas negras (filas 0 y 1 -> rangos 8 y 7)
    // y piezas blancas (filas 6 y 7 -> rangos 2 y 1)
    for (int columna = 0; columna < 8; ++columna) {
        casillas_[0][columna] = Pieza{filaMayor[columna], ColorPieza::Negras};
        casillas_[1][columna] = Pieza{TipoPieza::Peon,    ColorPieza::Negras};
        casillas_[6][columna] = Pieza{TipoPieza::Peon,    ColorPieza::Blancas};
        casillas_[7][columna] = Pieza{filaMayor[columna], ColorPieza::Blancas};
    }

    turnoActual_           = ColorPieza::Blancas;
    enroqueCortoBlancas_   = true;
    enroqueLargoBlancas_   = true;
    enroqueCortoNegras_    = true;
    enroqueLargoNegras_    = true;
    casillaAlPaso_         = Casilla{-1, -1};
    contadorMediasJugadas_ = 0;
    numeroTurnoCompleto_   = 1;
}

const Pieza& Tablero::obtenerPieza(int fila, int columna) const {
    if (fila < 0 || fila >= 8 || columna < 0 || columna >= 8) {
        return PIEZA_VACIA;
    }
    return casillas_[fila][columna];
}

const Pieza& Tablero::obtenerPieza(Casilla casilla) const {
    return obtenerPieza(casilla.fila, casilla.columna);
}

void Tablero::establecerPieza(int fila, int columna, const Pieza& pieza) {
    if (fila < 0 || fila >= 8 || columna < 0 || columna >= 8) {
        return;
    }
    casillas_[fila][columna] = pieza;
}

void Tablero::establecerPieza(Casilla casilla, const Pieza& pieza) {
    establecerPieza(casilla.fila, casilla.columna, pieza);
}

void Tablero::aplicarMovimiento(const Movimiento& movimiento) {
    if (!movimiento.esValido()) {
        return;
    }

    Pieza piezaMovida   = obtenerPieza(movimiento.posicionOrigen);
    Pieza piezaDestino  = obtenerPieza(movimiento.posicionDestino);
    const bool fueCaptura = !piezaDestino.estaVacia() || movimiento.esCapturaAlPaso;

    // 1. Limpiar casilla origen
    establecerPieza(movimiento.posicionOrigen, Pieza{});

    // 2. Si es captura al paso, retirar el peon enemigo que quedo detras del destino
    if (movimiento.esCapturaAlPaso && piezaMovida.tipo == TipoPieza::Peon) {
        int filaPeonCapturado = movimiento.posicionOrigen.fila;
        establecerPieza(filaPeonCapturado, movimiento.posicionDestino.columna, Pieza{});
    }

    // 3. Si es enroque, desplazar tambien la torre correspondiente
    if (movimiento.esEnroque && piezaMovida.tipo == TipoPieza::Rey) {
        int filaRey = movimiento.posicionOrigen.fila;
        if (movimiento.posicionDestino.columna == 6) {
            // Enroque corto: torre de h -> f
            Pieza torre = obtenerPieza(filaRey, 7);
            establecerPieza(filaRey, 7, Pieza{});
            establecerPieza(filaRey, 5, torre);
        } else if (movimiento.posicionDestino.columna == 2) {
            // Enroque largo: torre de a -> d
            Pieza torre = obtenerPieza(filaRey, 0);
            establecerPieza(filaRey, 0, Pieza{});
            establecerPieza(filaRey, 3, torre);
        }
    }

    // 4. Aplicar coronacion si el peon llego a la ultima fila
    if (piezaMovida.tipo == TipoPieza::Peon && movimiento.coronacion != TipoPieza::Ninguna) {
        piezaMovida.tipo = movimiento.coronacion;
    }

    // 5. Colocar la pieza en su casilla de destino
    establecerPieza(movimiento.posicionDestino, piezaMovida);

    // 6. Actualizar casilla disponible para captura al paso
    casillaAlPaso_ = Casilla{-1, -1};
    if (piezaMovida.tipo == TipoPieza::Peon) {
        int diferenciaFilas = movimiento.posicionDestino.fila - movimiento.posicionOrigen.fila;
        if (std::abs(diferenciaFilas) == 2) {
            int8_t filaIntermedia = static_cast<int8_t>(
                (movimiento.posicionOrigen.fila + movimiento.posicionDestino.fila) / 2
            );
            casillaAlPaso_ = Casilla{filaIntermedia, movimiento.posicionOrigen.columna};
        }
    }

    // 7. Actualizar derechos de enroque si se movio rey o torre (o se capturo una torre)
    if (piezaMovida.tipo == TipoPieza::Rey) {
        if (piezaMovida.color == ColorPieza::Blancas) {
            enroqueCortoBlancas_ = false;
            enroqueLargoBlancas_ = false;
        } else {
            enroqueCortoNegras_ = false;
            enroqueLargoNegras_ = false;
        }
    }

    auto revocarEnroquePorEsquina = [this](Casilla casilla) {
        if (casilla.fila == 7 && casilla.columna == 0) enroqueLargoBlancas_ = false;
        if (casilla.fila == 7 && casilla.columna == 7) enroqueCortoBlancas_ = false;
        if (casilla.fila == 0 && casilla.columna == 0) enroqueLargoNegras_  = false;
        if (casilla.fila == 0 && casilla.columna == 7) enroqueCortoNegras_  = false;
    };
    revocarEnroquePorEsquina(movimiento.posicionOrigen);
    revocarEnroquePorEsquina(movimiento.posicionDestino);

    // 8. Actualizar regla de 50 jugadas y numero de turno completo
    if (piezaMovida.tipo == TipoPieza::Peon || fueCaptura) {
        contadorMediasJugadas_ = 0;
    } else {
        ++contadorMediasJugadas_;
    }

    if (turnoActual_ == ColorPieza::Negras) {
        ++numeroTurnoCompleto_;
    }

    // 9. Cambiar el turno al bando contrario
    turnoActual_ = obtenerColorContrario(turnoActual_);
}

void Tablero::pasarTurnoSinMover() {
    casillaAlPaso_ = Casilla{-1, -1};
    ++contadorMediasJugadas_;
    if (turnoActual_ == ColorPieza::Negras) {
        ++numeroTurnoCompleto_;
    }
    turnoActual_ = obtenerColorContrario(turnoActual_);
}

bool Tablero::tieneMaterialInsuficiente() const {
    int alfilesOCaballos = 0;
    for (int f = 0; f < 8; ++f) {
        for (int c = 0; c < 8; ++c) {
            const Pieza& p = casillas_[f][c];
            if (p.estaVacia() || p.tipo == TipoPieza::Rey) {
                continue;
            }
            if (p.tipo == TipoPieza::Peon || p.tipo == TipoPieza::Torre || p.tipo == TipoPieza::Dama) {
                return false;
            }
            ++alfilesOCaballos;
            if (alfilesOCaballos > 1) {
                return false;
            }
        }
    }
    return true; // Solo K vs K, K+B vs K o K+N vs K
}

void Tablero::escribirNotacionFEN(char* buferSalida, std::size_t capacidad) const {
    if (buferSalida == nullptr || capacidad == 0) {
        return;
    }
    std::size_t pos = 0;
    auto agregarChar = [&](char c) {
        if (pos + 1 < capacidad) {
            buferSalida[pos++] = c;
        }
    };

    for (int fila = 0; fila < 8; ++fila) {
        int vaciasConsecutivas = 0;
        for (int columna = 0; columna < 8; ++columna) {
            const Pieza& pieza = casillas_[fila][columna];
            if (pieza.estaVacia()) {
                ++vaciasConsecutivas;
            } else {
                if (vaciasConsecutivas > 0) {
                    agregarChar(static_cast<char>('0' + vaciasConsecutivas));
                    vaciasConsecutivas = 0;
                }
                agregarChar(convertirPiezaACaracterFEN(pieza));
            }
        }
        if (vaciasConsecutivas > 0) {
            agregarChar(static_cast<char>('0' + vaciasConsecutivas));
        }
        if (fila < 7) {
            agregarChar('/');
        }
    }

    agregarChar(' ');
    agregarChar((turnoActual_ == ColorPieza::Blancas) ? 'w' : 'b');
    agregarChar(' ');

    bool algunEnroque = false;
    if (enroqueCortoBlancas_) { agregarChar('K'); algunEnroque = true; }
    if (enroqueLargoBlancas_) { agregarChar('Q'); algunEnroque = true; }
    if (enroqueCortoNegras_)  { agregarChar('k'); algunEnroque = true; }
    if (enroqueLargoNegras_)  { agregarChar('q'); algunEnroque = true; }
    if (!algunEnroque) agregarChar('-');

    agregarChar(' ');
    if (casillaAlPaso_.esValida()) {
        agregarChar(static_cast<char>('a' + casillaAlPaso_.columna));
        agregarChar(static_cast<char>('8' - casillaAlPaso_.fila));
    } else {
        agregarChar('-');
    }

    if (pos + 1 < capacidad) {
        std::snprintf(buferSalida + pos, capacidad - pos, " %d %d",
                      contadorMediasJugadas_, numeroTurnoCompleto_);
    } else {
        buferSalida[capacidad - 1] = '\0';
    }
}

Casilla Tablero::encontrarRey(ColorPieza color) const {
    for (int fila = 0; fila < 8; ++fila) {
        for (int columna = 0; columna < 8; ++columna) {
            const Pieza& pieza = casillas_[fila][columna];
            if (pieza.tipo == TipoPieza::Rey && pieza.color == color) {
                return Casilla{static_cast<int8_t>(fila), static_cast<int8_t>(columna)};
            }
        }
    }
    return Casilla{-1, -1};
}

std::string Tablero::obtenerNotacionFEN() const {
    std::string fen;
    fen.reserve(96);

    // 1. Disposicion de las piezas fila por fila (de rango 8 a rango 1)
    for (int fila = 0; fila < 8; ++fila) {
        int vaciasConsecutivas = 0;
        for (int columna = 0; columna < 8; ++columna) {
            const Pieza& pieza = casillas_[fila][columna];
            if (pieza.estaVacia()) {
                ++vaciasConsecutivas;
            } else {
                if (vaciasConsecutivas > 0) {
                    fen.push_back(static_cast<char>('0' + vaciasConsecutivas));
                    vaciasConsecutivas = 0;
                }
                fen.push_back(convertirPiezaACaracterFEN(pieza));
            }
        }
        if (vaciasConsecutivas > 0) {
            fen.push_back(static_cast<char>('0' + vaciasConsecutivas));
        }
        if (fila < 7) {
            fen.push_back('/');
        }
    }

    // 2. Turno activo
    fen += (turnoActual_ == ColorPieza::Blancas) ? " w " : " b ";

    // 3. Derechos de enroque
    std::string derechosEnroque;
    if (enroqueCortoBlancas_) derechosEnroque.push_back('K');
    if (enroqueLargoBlancas_) derechosEnroque.push_back('Q');
    if (enroqueCortoNegras_)  derechosEnroque.push_back('k');
    if (enroqueLargoNegras_)  derechosEnroque.push_back('q');
    fen += derechosEnroque.empty() ? "-" : derechosEnroque;

    // 4. Casilla de captura al paso
    fen.push_back(' ');
    fen += casillaAlPaso_.esValida() ? casillaAlPaso_.aNotacionAlgebraica() : "-";

    // 5. Contadores de medias jugadas y turno completo
    fen.push_back(' ');
    fen += std::to_string(contadorMediasJugadas_);
    fen.push_back(' ');
    fen += std::to_string(numeroTurnoCompleto_);

    return fen;
}

bool Tablero::cargarDesdeFEN(const std::string& notacionFen) {
    if (notacionFen.empty()) {
        return false;
    }

    for (int f = 0; f < 8; ++f) {
        for (int c = 0; c < 8; ++c) {
            casillas_[f][c] = Pieza{};
        }
    }

    int fila = 0;
    int columna = 0;
    std::size_t indice = 0;

    // 1. Piezas
    while (indice < notacionFen.size() && notacionFen[indice] != ' ') {
        const char caracter = notacionFen[indice++];
        if (caracter == '/') {
            ++fila;
            columna = 0;
            if (fila >= 8) return false;
        } else if (caracter >= '1' && caracter <= '8') {
            columna += (caracter - '0');
        } else {
            if (columna >= 8 || fila >= 8) return false;
            Pieza pieza;
            pieza.color = (caracter >= 'A' && caracter <= 'Z') ? ColorPieza::Blancas : ColorPieza::Negras;
            const char minuscula = (caracter >= 'A' && caracter <= 'Z')
                                       ? static_cast<char>(caracter - 'A' + 'a')
                                       : caracter;
            switch (minuscula) {
                case 'p': pieza.tipo = TipoPieza::Peon;    break;
                case 'r': pieza.tipo = TipoPieza::Torre;   break;
                case 'n': pieza.tipo = TipoPieza::Caballo; break;
                case 'b': pieza.tipo = TipoPieza::Alfil;   break;
                case 'q': pieza.tipo = TipoPieza::Dama;    break;
                case 'k': pieza.tipo = TipoPieza::Rey;     break;
                default:  return false;
            }
            casillas_[fila][columna++] = pieza;
        }
    }

    while (indice < notacionFen.size() && notacionFen[indice] == ' ') ++indice;

    // 2. Turno activo
    turnoActual_ = ColorPieza::Blancas;
    if (indice < notacionFen.size()) {
        turnoActual_ = (notacionFen[indice] == 'b') ? ColorPieza::Negras : ColorPieza::Blancas;
        while (indice < notacionFen.size() && notacionFen[indice] != ' ') ++indice;
    }
    while (indice < notacionFen.size() && notacionFen[indice] == ' ') ++indice;

    // 3. Derechos de enroque
    enroqueCortoBlancas_ = false;
    enroqueLargoBlancas_ = false;
    enroqueCortoNegras_  = false;
    enroqueLargoNegras_  = false;
    while (indice < notacionFen.size() && notacionFen[indice] != ' ') {
        switch (notacionFen[indice++]) {
            case 'K': enroqueCortoBlancas_ = true; break;
            case 'Q': enroqueLargoBlancas_ = true; break;
            case 'k': enroqueCortoNegras_  = true; break;
            case 'q': enroqueLargoNegras_  = true; break;
            default: break;
        }
    }
    while (indice < notacionFen.size() && notacionFen[indice] == ' ') ++indice;

    // 4. Casilla al paso
    casillaAlPaso_ = Casilla{-1, -1};
    if (indice + 1 < notacionFen.size() && notacionFen[indice] != '-') {
        casillaAlPaso_ = Casilla::desdeNotacionAlgebraica(notacionFen.substr(indice, 2));
    }
    while (indice < notacionFen.size() && notacionFen[indice] != ' ') ++indice;
    while (indice < notacionFen.size() && notacionFen[indice] == ' ') ++indice;

    // 5. Contadores opcionales
    contadorMediasJugadas_ = 0;
    numeroTurnoCompleto_   = 1;
    if (indice < notacionFen.size()) {
        contadorMediasJugadas_ = std::atoi(notacionFen.c_str() + indice);
        while (indice < notacionFen.size() && notacionFen[indice] != ' ') ++indice;
        while (indice < notacionFen.size() && notacionFen[indice] == ' ') ++indice;
        if (indice < notacionFen.size()) {
            const int turno = std::atoi(notacionFen.c_str() + indice);
            if (turno > 0) numeroTurnoCompleto_ = turno;
        }
    }

    return true;
}

} // namespace Ajedrez3DS
