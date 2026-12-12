/*
  Carita animada - Arduino UNO + matriz 8x8 con MAX7219
  ------------------------------------------------------
  No necesita librerías: el MAX7219 se maneja directamente con shiftOut().

  Conexión:
    VCC -> 5V
    GND -> GND
    DIN -> pin 12
    CLK -> pin 11
    CS  -> pin 10

  Buzzer PASIVO (opcional):
    +   -> pin 9  (con una resistencia de 220 a 1k en serie para bajar más el volumen)
    -   -> GND

  Comportamiento:
    - Modo idle: mira a los costados (tiempos aleatorios en cada lado),
      a veces vuelve al centro o mira hacia arriba, y parpadea al azar.
    - Cada tanto, al azar, hace una de estas animaciones:
        1) saca la lengua, guiña y se ríe
        2) texto "UNC" con música épica y después un corazón latiendo
        3) bosteza (con sonido)
        4) guiños
        5) estornudo (con amague y sonido), se sorprende y se ríe
        6) silbido (una "o" que se mueve, unos 20 s)
*/

// ---------- Configuración ----------
const int PIN_DIN = 12;
const int PIN_CLK = 11;
const int PIN_CS  = 10;

const byte BRILLO = 4;         // 0 a 15

// Sonido (pin 9 obligatorio: usa el Timer1 para poder bajar el volumen)
const int  PIN_BUZZER = 9;
const bool SONIDO     = true;   // false = sin sonido
const byte VOLUMEN    = 4;      // 1 (muy bajo) a 50 (máximo). 3-6 es suave

// Rotación de la imagen: 0, 90, 180 o 270 grados (sentido horario).
// Si gira para el lado contrario al que querés, usá 270 en vez de 90.
const int  ROTACION = 90;

// Si además se ve espejada, cambiá estos valores:
const bool FLIP_H = false;  // espejo horizontal
const bool FLIP_V = false;  // espejo vertical

// Notas (Hz)
#define N_G4  392
#define N_A4  440
#define N_B4  494
#define N_C5  523
#define N_D5  587
#define N_E5  659
#define N_F5  698
#define N_G5  784
#define N_A5  880
#define N_B5  988
#define N_C6 1047
#define N_D6 1175
#define N_E6 1319

// ---------- Sonido con volumen regulable ----------
// En vez de tone() se usa PWM del Timer1 en el pin 9: la frecuencia da la
// nota y el ancho del pulso da el volumen (pulso corto = más bajito).
unsigned int frecActual = 0;    // 0 = buzzer apagado

void silencio() {
  TCCR1A = 0;
  TCCR1B = 0;
  digitalWrite(PIN_BUZZER, LOW);
  frecActual = 0;
}

void sonido(unsigned int frec, byte vol) {
  if (!SONIDO || frec == 0 || vol == 0) {
    silencio();
    return;
  }
  unsigned int tope = 2000000UL / frec - 1;            // prescaler 8
  unsigned int ancho = (unsigned long)tope * vol / 100;
  if (ancho < 1) ancho = 1;
  if (frecActual == 0) {                                // arrancar el timer
    TCCR1A = _BV(COM1A1) | _BV(WGM11);                  // fast PWM, TOP = ICR1
    TCCR1B = _BV(WGM13) | _BV(WGM12) | _BV(CS11);
    ICR1 = tope;
    OCR1A = ancho;
    TCNT1 = 0;
  } else {                                              // cambiar nota sin cortar
    OCR1A = ancho;
    ICR1 = tope;
    if (TCNT1 > tope) TCNT1 = 0;
  }
  frecActual = frec;
}

const int VIBRATO_SUAVE[4] = {0, 1, 0, -1};   // +-1 %

// Desliza el tono de f1 a f2 en "ms" milisegundos (para el bostezo)
void deslizar(unsigned int f1, unsigned int f2, int ms, byte vIni, byte vFin) {
  int pasos = ms / 10;
  for (int i = 0; i < pasos; i++) {
    unsigned int f = f1 + ((long)f2 - (long)f1) * i / pasos;
    f += (long)f * VIBRATO_SUAVE[(i / 3) % 4] / 100;
    byte v = vIni + ((int)vFin - (int)vIni) * i / pasos;
    sonido(f, v);
    delay(10);
  }
}

// Toca la nota de una melodía {frecuencia, ms} que corresponde al instante tms
void musicaEn(const unsigned int mel[][2], int n, unsigned long tms) {
  unsigned long ini = 0;
  for (int i = 0; i < n; i++) {
    unsigned long dur = mel[i][1];
    if (tms < ini + dur) {
      unsigned int f = mel[i][0];
      unsigned long dentro = tms - ini;
      if (f == 0 || dentro + 25 >= dur) { silencio(); return; }   // separa las notas
      byte v = (dentro < 20) ? (VOLUMEN + 1) / 2 : VOLUMEN;        // ataque suave
      if (dur >= 400 && dentro > 150)                              // vibrato en notas largas
        f += (long)f * VIBRATO_SUAVE[(tms / 30) % 4] / 100;
      sonido(f, v);
      return;
    }
    ini += dur;
  }
  silencio();
}

// "Ja": un pitido cortito que baja de tono, como una risita
void risaJa(int i) {
  unsigned int base = ((i % 2) ? 1050 : 950) - i * 15;
  for (int k = 0; k < 4; k++) {
    byte v = (k == 0 || k == 3) ? (VOLUMEN + 1) / 2 : VOLUMEN;
    sonido(base - k * 45, v);
    delay(16);
  }
  silencio();
}

// ---------- Driver mínimo del MAX7219 (sin librerías) ----------
void maxEnviar(byte registro, byte dato) {
  digitalWrite(PIN_CS, LOW);
  shiftOut(PIN_DIN, PIN_CLK, MSBFIRST, registro);
  shiftOut(PIN_DIN, PIN_CLK, MSBFIRST, dato);
  digitalWrite(PIN_CS, HIGH);
}

void maxIniciar() {
  pinMode(PIN_DIN, OUTPUT);
  pinMode(PIN_CLK, OUTPUT);
  pinMode(PIN_CS, OUTPUT);
  digitalWrite(PIN_CS, HIGH);
  maxEnviar(0x0F, 0x00);     // display test apagado
  maxEnviar(0x09, 0x00);     // sin decodificación BCD
  maxEnviar(0x0B, 0x07);     // usar las 8 filas
  maxEnviar(0x0A, BRILLO);   // brillo
  maxEnviar(0x0C, 0x01);     // encender (salir de shutdown)
  for (byte r = 1; r <= 8; r++) maxEnviar(r, 0x00);  // limpiar
}

// ---------- Estados de ojos y boca ----------
const byte ABIERTO = 0;
const byte MEDIO   = 1;
const byte CERRADO = 2;
const byte FELIZ   = 3;   // ojos en forma de ^
const byte APRETADO = 4;  // ojos apretados > <

const byte SONRISA    = 0;
const byte RECTA      = 1;
const byte LENGUA     = 2;
const byte LENGUA_IZQ = 3;
const byte LENGUA_DER = 4;
const byte RISA_A     = 5;
const byte RISA_B     = 6;
const byte BOSTEZO_S  = 7;
const byte BOSTEZO_M  = 8;
const byte BOSTEZO_L  = 9;

// ---------- Variables globales ----------
byte buf[8];                 // una fila por byte, bit7 = columna 0
int yOff = 0;                // desplazamiento vertical (para que "rebote" al reír)
int xOff = 0;                // desplazamiento horizontal (sacudón del estornudo)
int pupilaX = 0;             // -1 izquierda, 0 centro, 1 derecha
int pupilaY = 0;             // -1 arriba, 0 centro
unsigned long proximoParpadeo = 0;
int ultimaAnim = -1;

// Fuente 5x7 (columnas, bit0 = fila de arriba)
const byte FUENTE_UNC[3][5] = {
  {0x3F, 0x40, 0x40, 0x40, 0x3F},  // U
  {0x7F, 0x04, 0x08, 0x10, 0x7F},  // N
  {0x3E, 0x41, 0x41, 0x41, 0x22}   // C
};

// ---------- Dibujo básico ----------
void limpiar() {
  memset(buf, 0, sizeof(buf));
}

void px(int x, int y) {
  x += xOff;
  y += yOff;
  if (x < 0 || x > 7 || y < 0 || y > 7) return;
  buf[y] |= (0x80 >> x);
}

void linea(int x1, int x2, int y) {
  for (int x = x1; x <= x2; x++) px(x, y);
}

byte invertirBits(byte b) {
  byte r = 0;
  for (int i = 0; i < 8; i++) {
    r <<= 1;
    r |= (b & 1);
    b >>= 1;
  }
  return r;
}

void mostrar() {
  byte salida[8];
  memset(salida, 0, sizeof(salida));
  for (int y = 0; y < 8; y++) {
    for (int x = 0; x < 8; x++) {
      if (!(buf[y] & (0x80 >> x))) continue;
      int nx = x, ny = y;
      switch (ROTACION) {
        case 90:  nx = 7 - y; ny = x;     break;
        case 180: nx = 7 - x; ny = 7 - y; break;
        case 270: nx = y;     ny = 7 - x; break;
      }
      if (FLIP_H) nx = 7 - nx;
      if (FLIP_V) ny = 7 - ny;
      salida[ny] |= (0x80 >> nx);
    }
  }
  for (int r = 0; r < 8; r++) maxEnviar(r + 1, salida[r]);
}

// ---------- Partes de la cara ----------
// Ojos: bloque de 3x3 en filas 1-3. La pupila es el pixel apagado.
void dibujarOjo(int x0, byte estado) {
  switch (estado) {
    case ABIERTO:
      for (int r = 1; r <= 3; r++)
        for (int c = 0; c < 3; c++)
          if (!(c == 1 + pupilaX && r == 2 + pupilaY)) px(x0 + c, r);
      break;
    case MEDIO:
      for (int r = 2; r <= 3; r++)
        for (int c = 0; c < 3; c++)
          if (!(c == 1 + pupilaX && r == 2 + pupilaY)) px(x0 + c, r);
      break;
    case CERRADO:
      linea(x0, x0 + 2, 3);
      break;
    case FELIZ:
      px(x0 + 1, 1);
      px(x0, 2);
      px(x0 + 2, 2);
      break;
    case APRETADO:
      if (x0 == 0) {        // ojo izquierdo: >
        px(x0, 1); px(x0 + 1, 2); px(x0 + 2, 2); px(x0, 3);
      } else {              // ojo derecho: <
        px(x0 + 2, 1); px(x0 + 1, 2); px(x0, 2); px(x0 + 2, 3);
      }
      break;
  }
}

// Boca: filas 5-7
void dibujarBoca(byte boca) {
  switch (boca) {
    case SONRISA:
      px(1, 5); px(6, 5);
      linea(2, 5, 6);
      break;
    case RECTA:
      linea(2, 5, 6);
      break;
    case LENGUA:
      linea(1, 6, 5);
      linea(3, 4, 6); linea(3, 4, 7);
      break;
    case LENGUA_IZQ:
      linea(1, 6, 5);
      linea(2, 3, 6); linea(2, 3, 7);
      break;
    case LENGUA_DER:
      linea(1, 6, 5);
      linea(4, 5, 6); linea(4, 5, 7);
      break;
    case RISA_A:            // boca grande en forma de D
      linea(1, 6, 5);
      linea(2, 5, 6);
      linea(3, 4, 7);
      break;
    case RISA_B:
      linea(1, 6, 5);
      linea(2, 5, 6);
      break;
    case BOSTEZO_S:         // "o" chiquita
      linea(3, 4, 6);
      linea(3, 4, 7);
      break;
    case BOSTEZO_M:
      linea(3, 4, 5);
      px(2, 6); px(5, 6);
      linea(3, 4, 7);
      break;
    case BOSTEZO_L:         // "O" grande
      linea(2, 5, 5);
      px(1, 6); px(6, 6);
      linea(2, 5, 7);
      break;
  }
}

// Cada ojo con su propio estado (para guiños)
void caraOjos(byte ojoIzq, byte ojoDer, byte boca) {
  limpiar();
  dibujarOjo(0, ojoIzq);
  dibujarOjo(5, ojoDer);
  dibujarBoca(boca);
  mostrar();
}

void cara(byte ojos, byte boca) {
  caraOjos(ojos, ojos, boca);
}

// ---------- Parpadeo ----------
void programarParpadeo() {
  proximoParpadeo = millis() + random(1500, 5500);
}

void parpadear() {
  cara(MEDIO, SONRISA);   delay(40);
  cara(CERRADO, SONRISA); delay(90);
  cara(MEDIO, SONRISA);   delay(40);
  cara(ABIERTO, SONRISA);
}

// Espera "ms" milisegundos, pero parpadeando cuando toca
void esperar(unsigned long ms) {
  unsigned long t0 = millis();
  while (millis() - t0 < ms) {
    if ((long)(millis() - proximoParpadeo) >= 0) {
      parpadear();
      if (random(100) < 20) {      // a veces parpadea dos veces
        delay(120);
        parpadear();
      }
      programarParpadeo();
    }
    delay(10);
  }
}

// ---------- Movimiento de la mirada ----------
void moverPupila(int tx, int ty) {
  while (pupilaX != tx || pupilaY != ty) {
    if (pupilaX < tx) pupilaX++;
    else if (pupilaX > tx) pupilaX--;
    if (pupilaY < ty) pupilaY++;
    else if (pupilaY > ty) pupilaY--;
    cara(ABIERTO, SONRISA);
    delay(70);
  }
}

// ---------- Modo idle ----------
void modoIdle(unsigned long duracion) {
  unsigned long t0 = millis();
  while (millis() - t0 < duracion) {
    int tx, ty = 0;

    if (pupilaX == 0) {
      tx = random(2) ? 1 : -1;                // desde el centro va a un costado
    } else {
      tx = (random(100) < 35) ? 0 : -pupilaX; // vuelve al centro o cruza al otro lado
    }
    if (tx != 0 && random(100) < 12) ty = -1; // de vez en cuando mira un poco arriba

    // Tiempo aleatorio en cada posición: a veces se queda mucho más en un lado
    unsigned long quieto;
    if (tx == 0)                quieto = random(300, 1500);
    else if (random(100) < 25)  quieto = random(2500, 6000);
    else                        quieto = random(500, 2500);

    moverPupila(tx, ty);
    esperar(quieto);
  }
  moverPupila(0, 0);
}

// ---------- Animación 1: lengua + risa ----------
void animLengua() {
  cara(ABIERTO, RECTA);  delay(300);
  cara(ABIERTO, LENGUA); delay(400);

  for (int i = 0; i < 4; i++) {           // mueve la lengua
    cara(ABIERTO, LENGUA_IZQ); delay(150);
    cara(ABIERTO, LENGUA_DER); delay(150);
  }

  // guiño
  limpiar();
  dibujarOjo(0, CERRADO);
  dibujarOjo(5, ABIERTO);
  dibujarBoca(LENGUA);
  mostrar();
  delay(500);
  cara(ABIERTO, LENGUA); delay(300);

  // risa: ojos ^ y la cara rebota
  for (int i = 0; i < 12; i++) {
    yOff = i % 2;
    cara(FELIZ, (i % 2) ? RISA_B : RISA_A);
    risaJa(i);      // ~65 ms de sonido
    delay(65);
  }
  yOff = 0;
  cara(FELIZ, RISA_A); delay(500);
  cara(ABIERTO, SONRISA);
}

// ---------- Animación 2: texto UNC + música épica + corazón ----------
// Fanfarria original, dura lo mismo que el texto (~4,9 s)
const unsigned int EPICA[][2] = {
  {N_G4,150},{N_G4,150},{N_G4,150},{N_C5,600},{0,100},
  {N_G4,150},{N_C5,150},{N_E5,150},{N_G5,600},{0,100},
  {N_E5,200},{N_F5,200},{N_G5,200},{N_A5,400},{N_G5,200},
  {N_G5,200},{N_C6,1000},{0,160}
};
const int N_EPICA = sizeof(EPICA) / sizeof(EPICA[0]);

const byte CORAZON_GRANDE[8] = {0x66, 0xFF, 0xFF, 0xFF, 0x7E, 0x3C, 0x18, 0x00};
const byte CORAZON_CHICO[8]  = {0x00, 0x24, 0x7E, 0x7E, 0x3C, 0x18, 0x00, 0x00};

void mostrarDibujo(const byte d[8]) {
  memcpy(buf, d, 8);
  mostrar();
}

// "pum": golpecito grave y corto
void pum(byte vol, int ms) {
  sonido(170, vol);
  delay(45);
  silencio();
  delay(ms - 45);
}

void animCorazon() {
  for (int i = 0; i < 6; i++) {              // 6 latidos, ~5 s
    mostrarDibujo(CORAZON_GRANDE); pum(VOLUMEN, 130);
    mostrarDibujo(CORAZON_CHICO);  delay(110);
    mostrarDibujo(CORAZON_GRANDE); pum((VOLUMEN + 1) / 2, 130);
    mostrarDibujo(CORAZON_CHICO);  delay(500);
  }
}

void animTexto() {
  byte cols[40];
  int n = 0;
  for (int i = 0; i < 8; i++) cols[n++] = 0;      // entra desde la derecha
  for (int l = 0; l < 3; l++) {
    for (int c = 0; c < 5; c++) cols[n++] = FUENTE_UNC[l][c];
    cols[n++] = 0;                                 // espacio entre letras
  }
  for (int i = 0; i < 8; i++) cols[n++] = 0;      // sale por la izquierda

  const int CUADRO_MS = 90;
  unsigned long t0 = millis();
  int cuadro = 0;
  for (int vuelta = 0; vuelta < 2; vuelta++) {
    for (int off = 0; off <= n - 8; off++, cuadro++) {
      limpiar();
      for (int x = 0; x < 8; x++) {
        byte c = cols[off + x];
        for (int y = 0; y < 7; y++)
          if (c & (1 << y)) px(x, y);
      }
      mostrar();
      // mientras dura el cuadro, la música sigue sonando
      unsigned long fin = t0 + (unsigned long)(cuadro + 1) * CUADRO_MS;
      while ((long)(millis() - fin) < 0) {
        musicaEn(EPICA, N_EPICA, millis() - t0);
        delay(5);
      }
    }
  }
  silencio();
  delay(200);
  animCorazon();
  cara(ABIERTO, SONRISA);
}

// ---------- Animación 3: bostezo ----------
void animBostezo() {
  cara(ABIERTO, RECTA);     delay(300);
  // "aaaaahhh": sube un poco al abrir la boca y baja despacio
  byte vMed = VOLUMEN / 2 + 1;
  cara(MEDIO, BOSTEZO_S);   deslizar(330, 420, 300, 1, vMed);
  cara(MEDIO, BOSTEZO_M);   deslizar(420, 520, 350, vMed, VOLUMEN);
  cara(CERRADO, BOSTEZO_L); deslizar(520, 380, 1500, VOLUMEN, VOLUMEN);
  cara(CERRADO, BOSTEZO_M); deslizar(380, 330, 300, VOLUMEN, vMed);
  cara(CERRADO, BOSTEZO_S); deslizar(330, 300, 250, vMed, 1);
  silencio();
  cara(CERRADO, RECTA);     delay(500);
  // parpadeo con sueño
  cara(MEDIO, RECTA);       delay(400);
  cara(CERRADO, RECTA);     delay(300);
  cara(MEDIO, RECTA);       delay(300);
  cara(ABIERTO, SONRISA);
}

// ---------- Animación 4: guiños ----------
void guino(bool izquierdo, int sostener) {
  byte i1 = izquierdo ? MEDIO : ABIERTO;
  byte d1 = izquierdo ? ABIERTO : MEDIO;
  byte i2 = izquierdo ? CERRADO : ABIERTO;
  byte d2 = izquierdo ? ABIERTO : CERRADO;
  caraOjos(i1, d1, SONRISA); delay(50);
  caraOjos(i2, d2, SONRISA); delay(sostener);
  caraOjos(i1, d1, SONRISA); delay(50);
  cara(ABIERTO, SONRISA);
}

void animGuinos() {
  cara(ABIERTO, SONRISA); delay(300);
  guino(true, 450);  delay(500);     // guiño izquierdo
  guino(false, 450); delay(500);     // guiño derecho
  // guiños rápidos alternados
  for (int i = 0; i < 3; i++) {
    guino(true, 120);  delay(120);
    guino(false, 120); delay(120);
  }
  delay(300);
  cara(FELIZ, RISA_B); delay(700);   // cierre contento
  cara(ABIERTO, SONRISA);
}

// ---------- Animación 5: estornudo ----------
// Ruido tipo "chís": tonos agudos al azar que cambian muy rápido
void ruido(int ms, byte vIni, byte vFin) {
  int pasos = ms / 5;
  for (int i = 0; i < pasos; i++) {
    byte v = vIni + ((int)vFin - (int)vIni) * i / pasos;
    sonido(random(1500, 4000), v);
    delay(5);
  }
}

// Sorbe por la nariz: chirrido cortito que sube
void sorber() {
  deslizar(1200, 1700, 90, 1, VOLUMEN / 2 + 1);
  silencio();
}

void animEstornudo() {
  byte vMed = VOLUMEN / 2 + 1;
  cara(ABIERTO, RECTA); delay(300);

  // "a..." (amague: no estornuda)
  yOff = -1;                          // levanta la cabeza
  cara(MEDIO, BOSTEZO_S);   deslizar(500, 650, 500, 1, vMed);
  cara(CERRADO, BOSTEZO_M); deslizar(650, 800, 600, vMed, VOLUMEN);
  yOff = 0;
  cara(MEDIO, RECTA);       deslizar(700, 450, 300, vMed, 1);   // se desinfla
  silencio();               delay(400);
  cara(ABIERTO, RECTA);     delay(500);

  // "a... a... a..." (esta vez sí)
  yOff = -1;
  cara(MEDIO, BOSTEZO_S);   deslizar(500, 650, 350, 1, vMed);
  cara(MEDIO, BOSTEZO_M);   deslizar(650, 800, 350, vMed, VOLUMEN);
  cara(CERRADO, BOSTEZO_M); deslizar(800, 950, 300, VOLUMEN, VOLUMEN);
  cara(CERRADO, BOSTEZO_L); deslizar(950, 1100, 400, VOLUMEN, VOLUMEN);
  silencio();               delay(60);                         // se aguanta...

  // "¡CHÍS!": cabeza para adelante, ojos apretados, sacudón y ruido
  yOff = 1;
  for (int i = 0; i < 8; i++) {
    xOff = (i % 2) ? 1 : -1;
    cara(APRETADO, BOSTEZO_L);
    ruido(45, VOLUMEN, VOLUMEN);
  }
  xOff = 0;
  // gotitas (el ruido se va apagando)
  for (int i = 0; i < 3; i++) {
    cara(APRETADO, BOSTEZO_L);
    for (int k = 0; k < 6; k++) {
      int gx = random(0, 8), gy = random(0, 8);
      buf[gy] |= (0x80 >> gx);
    }
    mostrar();
    ruido(70, VOLUMEN - (VOLUMEN * i) / 3, VOLUMEN - (VOLUMEN * (i + 1)) / 3);
  }
  silencio();
  yOff = 0;

  // se recupera y sorbe
  cara(APRETADO, RECTA);  delay(400);
  cara(MEDIO, RECTA);     delay(300);
  cara(MEDIO, BOSTEZO_S); sorber(); delay(60);
  cara(MEDIO, RECTA);     delay(150);
  cara(MEDIO, BOSTEZO_S); sorber(); delay(60);
  cara(ABIERTO, RECTA);   delay(300);

  // mira a los costados...
  moverPupila(-1, 0); delay(400);
  moverPupila(1, 0);  delay(400);
  moverPupila(0, 0);  delay(200);

  // ...¡y se sorprende! ("¡oh!" con saltito)
  yOff = -1;
  cara(ABIERTO, BOSTEZO_L);
  deslizar(600, 1300, 180, vMed, VOLUMEN);
  deslizar(1300, 1300, 300, VOLUMEN, VOLUMEN);   // se sostiene con vibrato
  silencio();
  yOff = 0;
  cara(ABIERTO, BOSTEZO_L); delay(400);
  cara(ABIERTO, BOSTEZO_M); delay(300);

  // termina riéndose
  for (int i = 0; i < 12; i++) {
    yOff = i % 2;
    cara(FELIZ, (i % 2) ? RISA_B : RISA_A);
    risaJa(i);      // ~65 ms de sonido
    delay(65);
  }
  yOff = 0;
  cara(FELIZ, RISA_A); delay(500);
  cara(ABIERTO, SONRISA);
}

// ---------- Animación 6: silbido ----------
// La boca es una "o" que se va moviendo de lado y cambiando de tamaño,
// mientras suena la melodía (dos vueltas, unos 20 segundos).

// "o" de la boca, corrida dx columnas. tam 0 = chiquita, 1 = mediana
void dibujarO(int dx, byte tam) {
  if (tam == 0) {
    linea(3 + dx, 4 + dx, 6);
    linea(3 + dx, 4 + dx, 7);
  } else {
    linea(3 + dx, 4 + dx, 5);
    px(2 + dx, 6); px(5 + dx, 6);
    linea(3 + dx, 4 + dx, 7);
  }
}


// Melodía del silbido: {frecuencia, duración en ticks de 120 ms}. 0 = silencio
const unsigned int MELODIA[][2] = {
  {N_G5,2},{N_C6,2},{N_E6,2},{N_D6,2},{N_C6,4},{0,2},
  {N_A5,2},{N_C6,2},{N_D6,2},{N_C6,2},{N_A5,2},{N_G5,4},{0,2},
  {N_C6,2},{N_B5,1},{N_A5,1},{N_G5,2},{N_E5,2},{N_G5,4},{0,2},
  {N_A5,2},{N_G5,1},{N_F5,1},{N_E5,2},{N_D5,2},{N_G5,4},{0,2},
  {N_F5,2},{N_A5,2},{N_C6,2},{N_B5,2},{N_A5,2},{N_G5,4},{0,2},
  {N_G5,2},{N_E6,3},{N_D6,1},{N_C6,2},{N_B5,2},{N_C6,6},{0,4}
};
const int N_NOTAS = sizeof(MELODIA) / sizeof(MELODIA[0]);

void animSilbido() {
  const int VUELTAS = 2;                  // 2 vueltas de la melodía = unos 20 s
  const int TICK_MS = 104;                // duración de cada tick
  const int VIBRATO[4] = {0, 1, 0, -1};   // vibrato suave de +-1 %
  int parpadeoTick = random(20, 40);
  int dx = 0;                             // posición de la "o" (-1, 0, 1)
  int proximoMov = random(6, 14);
  int dirMirada = 1;
  int guinoTick = random(25, 45);
  bool guinoIzq = random(2);
  unsigned int frecAnterior = 0;
  int t = 0;                              // tick global

  pupilaX = 0;
  pupilaY = 0;
  cara(ABIERTO, RECTA); delay(300);

  for (int vuelta = 0; vuelta < VUELTAS; vuelta++) {
    for (int n = 0; n < N_NOTAS; n++) {
      unsigned int frec = MELODIA[n][0];
      int largo = MELODIA[n][1];

      for (int p = 0; p < largo; p++, t++) {
        // la "o" se corre de lado cada tanto
        if (t == proximoMov) {
          int nuevo;
          do { nuevo = random(-1, 2); } while (nuevo == dx);
          dx = nuevo;
          proximoMov = t + random(6, 14);
        }

        // --- estilo de los ojos ---
        // la mirada va y viene despacio de un lado al otro, como disimulando
        if (t % 14 == 0) dirMirada = -dirMirada;
        if (t % 3 == 0) {
          if (pupilaX < dirMirada) pupilaX++;
          else if (pupilaX > dirMirada) pupilaX--;
        }

        byte ojoIzq, ojoDer;
        if (largo >= 4 && frec > 0) {
          ojoIzq = ojoDer = FELIZ;         // nota larga: ojos ^ ^ disfrutando
        } else if (frec == 0) {
          ojoIzq = ojoDer = ABIERTO;       // silencio: ojos bien abiertos
        } else {
          ojoIzq = ojoDer = MEDIO;         // mientras silba: ojos relajados
        }

        // guiño al ritmo, cada tanto
        if (t >= guinoTick && t < guinoTick + 3 && frec > 0 && largo < 4) {
          if (guinoIzq) ojoIzq = CERRADO; else ojoDer = CERRADO;
        }
        if (t == guinoTick + 3) {
          guinoTick = t + random(40, 70);
          guinoIzq = random(2);
        }

        // parpadeo ocasional (solo con los ojos abiertos)
        if ((t == parpadeoTick || t == parpadeoTick + 1) && ojoIzq == ABIERTO) {
          ojoIzq = ojoDer = CERRADO;
        }
        if (t == parpadeoTick + 1) parpadeoTick = t + random(20, 40);

        // chiquita cuando suena; más grande en los silencios y al empezar notas largas
        byte tam = (frec == 0 || (p == 0 && largo >= 4)) ? 1 : 0;

        limpiar();
        dibujarOjo(0, ojoIzq);
        dibujarOjo(5, ojoDer);
        dibujarO(dx, tam);
        mostrar();

        // sonido: 4 pasos con deslizamiento, vibrato y envolvente
        for (int s = 0; s < 4; s++) {
          int sub = p * 4 + s;
          int total = largo * 4;
          if (frec == 0) {
            silencio();
          } else {
            unsigned int f = frec;
            if (sub == 0 && frecAnterior > 0) f = (frecAnterior + frec) / 2;  // desliza
            f += (long)f * VIBRATO[(t * 4 + s) % 4] / 100;
            byte v;
            if (sub == 0)              v = (VOLUMEN + 2) / 3;          // entra suave
            else if (sub == 1)         v = (VOLUMEN * 2 + 2) / 3;
            else if (sub >= total - 1) v = (VOLUMEN + 1) / 2;          // se apaga suave
            else                       v = VOLUMEN;
            sonido(f, v);
          }
          delay(TICK_MS / 4);
        }
      }
      frecAnterior = frec;
    }
  }
  silencio();

  // termina: deja de silbar, centra la mirada y sonríe
  pupilaX = 0;
  cara(ABIERTO, RECTA);   delay(300);
  cara(ABIERTO, SONRISA);
}

// ---------- Setup / Loop ----------
void setup() {
  maxIniciar();
  pinMode(PIN_BUZZER, OUTPUT);
  silencio();

  randomSeed(analogRead(A0));   // A0 sin conectar = semilla aleatoria
  programarParpadeo();
  cara(ABIERTO, SONRISA);
}

void loop() {
  modoIdle(random(6000, 15000));   // entre 6 y 15 s mirando alrededor

  int anim;
  do {
    anim = random(6);
  } while (anim == ultimaAnim);    // no repite la misma dos veces seguidas
  ultimaAnim = anim;

  switch (anim) {
    case 0: animLengua();  break;
    case 1: animTexto();   break;
    case 2: animBostezo(); break;
    case 3: animGuinos();  break;
    case 4: animEstornudo(); break;
    case 5: animSilbido(); break;
  }
  programarParpadeo();
}
