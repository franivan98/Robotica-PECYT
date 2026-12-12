/*
  CALCULO EXPLOSIVO - juego de matemática
  ----------------------------------------
  Resolvé las cuentas antes de que explote la bomba.
  Arduino UNO + LCD 16x2 I2C + teclado 4x4 + buzzer PASIVO

  Conexiones:
    LCD I2C:  GND->GND, VCC->5V, SDA->A4, SCL->A5
    Teclado:  de izquierda a derecha -> 12, 11, 10, 9 (filas), 8, 7, 6, 5 (columnas)
    Buzzer:   + -> pin 3    - -> GND
              (opcional: resistencia de 220 a 1k en serie para bajar más el volumen)

  Librerías (Herramientas -> Administrar bibliotecas):
    - "LiquidCrystal I2C" de Frank de Brabander
    - "Keypad" de Mark Stanley, Alexander Brevig

  Cómo se juega:
    - Pantalla de inicio: cualquier tecla para empezar.
    - Elegir nivel: 1 Fácil, 2 Medio, 3 Difícil  (B vuelve al inicio).
    - Escribir el resultado con los números, A = enviar, B = borrar.
    - Respuesta mal en el nivel 3 = te descuenta segundos. Si el tiempo llega a 0, ¡BOOM!
*/

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Keypad.h>
#include <avr/pgmspace.h>

// ================== CONFIGURACIÓN ==================
#define BUZZER 3                 // tiene que ser el pin 3 (Timer2)
const bool SONIDO  = true;       // false = sin sonido
const byte VOLUMEN = 5;          // 1 (muy bajo) a 50 (máximo)

const unsigned int BEEP_FREC = 2100;   // tono del "bip" de la bomba
const int BEEP_MS = 70;

// Niveles:                     -    Fácil  Medio  Difícil
const char* NOMBRE_NIVEL[4]   = {"", "FACIL", "MEDIO", "DIFICIL"};
const byte  PREGUNTAS_NIVEL[4] = {0,   5,      7,      10};
const byte  TIEMPO_NIVEL[4]    = {0,   90,     90,     90};   // segundos
const byte  PENALIDAD_NIVEL[4] = {0,   0,      0,      3};   // segundos que resta un error (0 = no resta)

LiquidCrystal_I2C lcd(0x27, 16, 2);   // si no se ve nada, probá 0x3F

// ================== TECLADO ==================
const byte ROWS = 4;
const byte COLS = 4;
char keys[ROWS][COLS] = {
  {'1','2','3','A'},
  {'4','5','6','B'},
  {'7','8','9','C'},
  {'*','0','#','D'}
};
byte rowPins[ROWS] = {12, 11, 10, 9};
byte colPins[COLS] = {8, 7, 6, 5};
Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

// ================== CARACTERES ESPECIALES ==================
#define CH_DIV      0
#define CH_BOMBA    1
#define CH_BOMBA2   2   // bomba con chispa en la mecha
#define CH_CHISPA   3
#define CH_ESTRELLA 4
#define CH_CORAZON  5
#define CH_CARITA   6
#define CH_TROFEO   7
#define CH_BLOQUE   255 // bloque lleno (ya viene en el LCD)

byte charDiv[8]      = {0x00, 0x04, 0x00, 0x1F, 0x00, 0x04, 0x00, 0x00};
byte charBomba[8]    = {0x02, 0x04, 0x0E, 0x17, 0x1F, 0x1F, 0x0E, 0x00};
byte charBomba2[8]   = {0x05, 0x02, 0x0E, 0x17, 0x1F, 0x1F, 0x0E, 0x00};
byte charChispa[8]   = {0x00, 0x00, 0x04, 0x0E, 0x04, 0x00, 0x00, 0x00};
byte charEstrella[8] = {0x04, 0x15, 0x0E, 0x1F, 0x0E, 0x15, 0x04, 0x00};
byte charCorazon[8]  = {0x00, 0x0A, 0x1F, 0x1F, 0x0E, 0x04, 0x00, 0x00};
byte charCarita[8]   = {0x00, 0x0A, 0x0A, 0x00, 0x11, 0x0E, 0x00, 0x00};
byte charTrofeo[8]   = {0x1F, 0x1F, 0x0E, 0x0E, 0x04, 0x04, 0x0E, 0x1F};

// Caritas chicas de cada nivel (se muestran arriba a la derecha mientras se juega)
const byte CARITA_NIVEL[4][8] = {
  {0},
  {0x00, 0x0A, 0x0A, 0x00, 0x11, 0x0E, 0x00, 0x00},   // 1: feliz
  {0x00, 0x0A, 0x0A, 0x00, 0x00, 0x1F, 0x00, 0x00},   // 2: seria
  {0x11, 0x00, 0x11, 0x0A, 0x00, 0x1F, 0x15, 0x00}    // 3: diablo
};

// Caras grandes de 2x2 caracteres para el anuncio del nivel
// (orden: arriba-izq, arriba-der, abajo-izq, abajo-der)
const byte CARA_FELIZ[4][8] = {
  {0x07, 0x08, 0x10, 0x10, 0x12, 0x12, 0x10, 0x10},
  {0x1C, 0x02, 0x01, 0x01, 0x09, 0x09, 0x01, 0x01},
  {0x10, 0x14, 0x13, 0x10, 0x10, 0x08, 0x07, 0x00},
  {0x01, 0x05, 0x19, 0x01, 0x01, 0x02, 0x1C, 0x00}
};
const byte CARA_SERIA[4][8] = {
  {0x07, 0x08, 0x10, 0x16, 0x10, 0x12, 0x12, 0x10},
  {0x1C, 0x02, 0x01, 0x0D, 0x01, 0x09, 0x09, 0x01},
  {0x10, 0x10, 0x13, 0x10, 0x10, 0x08, 0x07, 0x00},
  {0x01, 0x01, 0x19, 0x01, 0x01, 0x02, 0x1C, 0x00}
};
const byte CARA_DIABLO[4][8] = {
  {0x10, 0x18, 0x0F, 0x10, 0x14, 0x12, 0x16, 0x10},
  {0x01, 0x03, 0x1E, 0x01, 0x05, 0x09, 0x0D, 0x01},
  {0x10, 0x17, 0x15, 0x12, 0x10, 0x08, 0x07, 0x00},
  {0x01, 0x1D, 0x15, 0x09, 0x01, 0x02, 0x1C, 0x00}
};

// Bomba grande (2x2): parte de arriba con la mecha quemándose (4 cuadros x 2 chispas)
const byte BOMBA_ARRIBA[4][2][2][8] PROGMEM = {
  { { {0x00, 0x00, 0x00, 0x00, 0x01, 0x07, 0x0D, 0x1B}, {0x03, 0x03, 0x04, 0x08, 0x18, 0x1C, 0x1E, 0x1F} },
    { {0x00, 0x00, 0x00, 0x00, 0x01, 0x07, 0x0D, 0x1B}, {0x01, 0x02, 0x04, 0x08, 0x18, 0x1C, 0x1E, 0x1F} } },
  { { {0x00, 0x00, 0x00, 0x00, 0x01, 0x07, 0x0D, 0x1B}, {0x02, 0x07, 0x06, 0x08, 0x18, 0x1C, 0x1E, 0x1F} },
    { {0x00, 0x00, 0x00, 0x00, 0x01, 0x07, 0x0D, 0x1B}, {0x05, 0x02, 0x05, 0x08, 0x18, 0x1C, 0x1E, 0x1F} } },
  { { {0x00, 0x00, 0x00, 0x00, 0x01, 0x07, 0x0D, 0x1B}, {0x00, 0x04, 0x0E, 0x0C, 0x18, 0x1C, 0x1E, 0x1F} },
    { {0x00, 0x00, 0x00, 0x00, 0x01, 0x07, 0x0D, 0x1B}, {0x00, 0x0A, 0x04, 0x0A, 0x18, 0x1C, 0x1E, 0x1F} } },
  { { {0x00, 0x00, 0x00, 0x00, 0x01, 0x07, 0x0D, 0x1B}, {0x00, 0x00, 0x08, 0x1C, 0x18, 0x1C, 0x1E, 0x1F} },
    { {0x00, 0x00, 0x00, 0x00, 0x01, 0x07, 0x0D, 0x1B}, {0x00, 0x00, 0x14, 0x08, 0x1C, 0x1C, 0x1E, 0x1F} } }
};
const byte BOMBA_ABAJO[2][8] PROGMEM = { {0x1F, 0x1F, 0x1F, 0x1F, 0x0F, 0x07, 0x00, 0x00}, {0x1F, 0x1F, 0x1F, 0x1F, 0x1E, 0x1C, 0x00, 0x00} };
byte charNucleo[8]   = {0x15, 0x0E, 0x1F, 0x1F, 0x1F, 0x0E, 0x15, 0x00};   // centro de la explosión
byte charCalavera[8] = {0x0E, 0x1F, 0x15, 0x1F, 0x0E, 0x0A, 0x0E, 0x00};

// ================== ESTADO DEL JUEGO ==================
char preguntaTxt[12];      // ej: "12x7="
int  respuesta;
int  segundosSobrantes = 0;

unsigned long proximoBeep = 0;
unsigned long finBeep = 0;
bool beepSonando = false;

// ================== SONIDO (Timer2, pin 3, volumen regulable) ==================
const int  PRESC_VAL[6]  = {8, 32, 64, 128, 256, 1024};
const byte PRESC_BITS[6] = {2, 3, 4, 5, 6, 7};

void silencio() {
  TCCR2A = 0;
  TCCR2B = 0;
  digitalWrite(BUZZER, LOW);
}

void sonido(unsigned int frec, byte vol) {
  if (!SONIDO || frec == 0 || vol == 0) {
    silencio();
    return;
  }
  for (int i = 0; i < 6; i++) {
    unsigned long tope = 16000000UL / ((unsigned long)PRESC_VAL[i] * frec) - 1;
    if (tope <= 255) {
      unsigned int ancho = tope * vol / 100;
      if (ancho < 1) ancho = 1;
      TCCR2A = _BV(COM2B1) | _BV(WGM21) | _BV(WGM20);   // fast PWM, TOP = OCR2A
      TCCR2B = _BV(WGM22) | PRESC_BITS[i];
      OCR2A = tope;
      OCR2B = ancho;
      return;
    }
  }
  silencio();
}

void playBuzzer(unsigned int freq, int duration) {
  sonido(freq, VOLUMEN);
  delay(duration);
  silencio();
  beepSonando = false;
}

// Desliza el tono de f1 a f2 (silbido de los fuegos artificiales)
void deslizar(unsigned int f1, unsigned int f2, int ms) {
  int pasos = ms / 10;
  for (int i = 0; i < pasos; i++) {
    sonido(f1 + ((long)f2 - (long)f1) * i / pasos, VOLUMEN);
    delay(10);
  }
  silencio();
}

// Ruido: tonos al azar entre fMin y fMax, con volumen que va de vIni a vFin
void ruido(int ms, unsigned int fMin, unsigned int fMax, byte vIni, byte vFin) {
  int pasos = ms / 8;
  for (int i = 0; i < pasos; i++) {
    byte v = vIni + ((int)vFin - (int)vIni) * i / pasos;
    sonido(random(fMin, fMax), v < 1 ? 1 : v);
    delay(8);
  }
  silencio();
}

// Toca una melodía {frecuencia, ms}. 0 = silencio
void tocar(const unsigned int mel[][2], int n) {
  for (int i = 0; i < n; i++) {
    if (mel[i][0] == 0) {
      silencio();
      delay(mel[i][1]);
    } else {
      sonido(mel[i][0], VOLUMEN);
      delay(mel[i][1] - 20);
      silencio();
      delay(20);
    }
  }
}

void sonidoTecla()      { playBuzzer(900, 30); }
void sonidoBorrar()     { playBuzzer(500, 30); }
void sonidoCorrecto()   { playBuzzer(1500, 70); playBuzzer(2000, 100); }
void sonidoIncorrecto() { playBuzzer(250, 350); }

// Pitido de la bomba estilo Counter-Strike: cada vez más rápido
void tickBomba(long restanteMs, unsigned long totalMs) {
  unsigned long ahora = millis();

  if (restanteMs < 1000) {                     // último segundo: tono continuo
    sonido(BEEP_FREC + 300, VOLUMEN);
    beepSonando = true;
    finBeep = ahora + 1000;
    return;
  }
  if (beepSonando && (long)(ahora - finBeep) >= 0) {
    silencio();
    beepSonando = false;
  }
  if ((long)(ahora - proximoBeep) >= 0) {
    sonido(BEEP_FREC, VOLUMEN);
    beepSonando = true;
    finBeep = ahora + BEEP_MS;
    proximoBeep = ahora + 120 + (880UL * restanteMs) / totalMs;   // de ~1 s a ~0,12 s
  }
}

// ---------- Música en bucle que no traba el teclado ----------
const unsigned int (*musicaActual)[2] = 0;
int musicaN = 0;
int musicaNota = 0;
unsigned long musicaFin = 0;

void musicaIniciar(const unsigned int mel[][2], int n) {
  musicaActual = mel;
  musicaN = n;
  musicaNota = 0;
  musicaFin = millis() + mel[0][1];
  sonido(mel[0][0], VOLUMEN);
}

// Llamar muy seguido dentro del while
void musicaActualizar() {
  unsigned long ahora = millis();
  if ((long)(ahora - musicaFin) >= 0) {               // nota siguiente
    musicaNota = (musicaNota + 1) % musicaN;
    musicaFin = ahora + musicaActual[musicaNota][1];
    sonido(musicaActual[musicaNota][0], VOLUMEN);     // 0 = silencio
  } else if ((long)(musicaFin - ahora) <= 25) {       // separación entre notas
    silencio();
  }
}

// ---------- Músicas (todas originales) ----------
// Lobby para elegir nivel: tranquila y con onda
const unsigned int MUSICA_LOBBY[][2] = {
  {523,250},{659,250},{784,250},{659,250},{698,250},{880,250},{784,500},
  {587,250},{698,250},{880,250},{698,250},{659,250},{784,250},{523,500},{0,500}
};
const int N_MUSICA_LOBBY = sizeof(MUSICA_LOBBY) / sizeof(MUSICA_LOBBY[0]);

// Inicio de cada nivel: cada vez más seria
const unsigned int MUSICA_NIVEL1[][2] = {   // alegre
  {523,120},{659,120},{784,120},{1047,240},{784,120},{1047,400}
};
const unsigned int MUSICA_NIVEL2[][2] = {   // seria
  {587,220},{698,220},{880,440},{784,220},{698,220},{659,440},{587,600}
};
const unsigned int MUSICA_NIVEL3[][2] = {   // amenazante
  {440,350},{415,350},{440,350},{349,700},{0,150},
  {330,250},{330,250},{311,250},{294,900}
};

// Derrota (GAME OVER): se repite en bucle hasta que se apriete una tecla.
// Para poner otra melodía, reemplazá los pares {frecuencia Hz, duración ms}; 0 = silencio
// Notas de la melodía del GAME OVER (original, Mi menor, lenta y dramática)
#define NOTE_B3  247
#define NOTE_E4  330
#define NOTE_FS4 370
#define NOTE_G4  392
#define NOTE_GS4 415
#define NOTE_A4  440
#define NOTE_B4  494
#define NOTE_C5  523
#define NOTE_D5  587
#define NOTE_E5  659

// Duraciones (tempo lento)
#define CORCHEA      220   // 1/8
#define NEGRA        440   // 1/4
#define BLANCA       880   // 1/2
#define BLANCA_PUNT  1320  // 1/2 con puntillo
#define REDONDA      1760  // 1/1

const unsigned int MUSICA_DERROTA[][2] = {
  // Frase 1: empieza arriba y cae despacio
  {NOTE_E5,BLANCA},{NOTE_B4,NEGRA},{NOTE_G4,NEGRA},
  {NOTE_A4,BLANCA_PUNT},{0,NEGRA},
  {NOTE_G4,NEGRA},{NOTE_FS4,NEGRA},{NOTE_E4,NEGRA},{NOTE_G4,NEGRA},
  {NOTE_FS4,REDONDA},
  // Frase 2: el momento más dramático, salta hacia arriba
  {NOTE_C5,BLANCA},{NOTE_B4,NEGRA},{NOTE_A4,NEGRA},
  {NOTE_B4,BLANCA},{NOTE_E5,BLANCA},
  {NOTE_D5,NEGRA},{NOTE_C5,NEGRA},{NOTE_B4,NEGRA},{NOTE_A4,NEGRA},
  {NOTE_B4,REDONDA},
  // Frase 3: bajada cromática y final grave
  {NOTE_A4,NEGRA},{NOTE_GS4,NEGRA},{NOTE_G4,NEGRA},{NOTE_FS4,NEGRA},
  {NOTE_E4,BLANCA_PUNT},{0,NEGRA},
  {NOTE_B3,BLANCA},{NOTE_E4,REDONDA},
  // Silencio antes de que vuelva a empezar el bucle
  {0,1500}
};
const int N_MUSICA_DERROTA = sizeof(MUSICA_DERROTA) / sizeof(MUSICA_DERROTA[0]);

// ================== PANTALLA ==================
// (se arman a mano porque el printf del Arduino no soporta todos los formatos)
void linea(byte fila, const char* txt) {
  char b[17];
  int i = 0;
  while (txt[i] && i < 16) { b[i] = txt[i]; i++; }
  while (i < 16) b[i++] = ' ';
  b[16] = 0;
  lcd.setCursor(0, fila);
  lcd.print(b);
}

void lineaCentro(byte fila, const char* txt) {
  char b[17];
  int largo = strlen(txt);
  if (largo > 16) largo = 16;
  int izq = (16 - largo) / 2;
  for (int i = 0; i < 16; i++) b[i] = ' ';
  for (int i = 0; i < largo; i++) b[izq + i] = txt[i];
  b[16] = 0;
  lcd.setCursor(0, fila);
  lcd.print(b);
}

void caracter(byte col, byte fila, byte c) {
  lcd.setCursor(col, fila);
  lcd.write(c);
}

// Espera una tecla hasta "ms" milisegundos. Devuelve 0 si no se apretó nada
char esperarTecla(unsigned long ms) {
  unsigned long t0 = millis();
  while (millis() - t0 < ms) {
    char k = keypad.getKey();
    if (k) return k;
  }
  return 0;
}

// ================== PREGUNTAS ==================
// Se generan al azar según el nivel. La división siempre es exacta
// y la resta nunca da negativo.
void generarPregunta(byte nivel) {
  int a, b, r;
  char op;
  switch (random(4)) {
    case 0:   // suma
      if (nivel == 1)      { a = random(1, 11);   b = random(1, 11); }
      else if (nivel == 2) { a = random(10, 31);  b = random(1, 21); }
      else                 { a = random(50, 151); b = random(25, 151); }
      r = a + b; op = '+';
      break;
    case 1:   // resta
      if (nivel == 1)      { a = random(2, 16);    b = random(1, a + 1); }
      else if (nivel == 2) { a = random(10, 51);   b = random(1, (a < 20 ? a : 20) + 1); }
      else                 { a = random(100, 251); b = random(25, a + 1); }
      r = a - b; op = '-';
      break;
    case 2:   // multiplicación
      if (nivel == 1)      { a = random(1, 6);  b = random(1, 6); }
      else if (nivel == 2) { a = random(2, 7);  b = random(1, 11); }
      else if (random(2))  { a = random(3, 13); b = random(3, 13); }
      else                 { a = random(11, 26); b = random(2, 10); }
      r = a * b; op = 'x';
      break;
    default: {  // división exacta
      int q;
      if (nivel == 1)      { b = random(1, 6);  q = random(1, 6); }
      else if (nivel == 2) { b = random(2, 7);  q = random(1, 11); }
      else                 { b = random(3, 13); q = random(3, 16); }
      a = b * q; r = q; op = 8;   // 8 = carácter especial "÷"
      break;
    }
  }
  snprintf(preguntaTxt, sizeof(preguntaTxt), "%d%c%d=", a, op, b);
  respuesta = r;
}

// ================== PANTALLA DE INICIO ==================
// Música de la pantalla de inicio (original, en tono de misterio).
// Se repite en bucle sin trabar el teclado. {frecuencia, ms}, 0 = silencio
const unsigned int MUSICA_INICIO[][2] = {
  {440,200},{523,200},{659,200},{880,400},{784,200},{659,200},
  {698,400},{659,200},{587,200},{659,600},{0,200},
  {440,200},{523,200},{659,200},{880,400},{988,200},{1047,200},
  {988,400},{784,200},{659,200},{880,600},{0,1200}
};
const int N_MUSICA_INICIO = sizeof(MUSICA_INICIO) / sizeof(MUSICA_INICIO[0]);

void pantallaInicio() {
  lcd.createChar(CH_BOMBA2, charBomba2);   // por si el juego usó este lugar
  lcd.clear();

  unsigned long ultimo = 0;
  int fase = 0;
  musicaIniciar(MUSICA_INICIO, N_MUSICA_INICIO);

  while (true) {
    musicaActualizar();

    if (millis() - ultimo >= 300) {
      ultimo = millis();
      fase++;
      // fila de arriba: bombas con la mecha chispeando
      byte b = (fase % 2) ? CH_BOMBA2 : CH_BOMBA;
      caracter(0, 0, b);
      lcd.print("   CALCULO    ");
      lcd.write(b);
      // fila de abajo: alterna el texto cada 1,2 s
      if ((fase / 4) % 2 == 0) lineaCentro(1, "EXPLOSIVO!");
      else                     lineaCentro(1, "Pulsa una tecla");
    }

    if (keypad.getKey()) {
      silencio();
      delay(50);
      playBuzzer(1200, 80);
      return;
    }
  }
}

// ================== ELEGIR NIVEL ==================
// Devuelve 1, 2 o 3. Devuelve 0 si apretó B (volver al inicio)
byte elegirNivel() {
  lcd.clear();
  linea(0, "Elegi el nivel:");
  linea(1, "1Facil 2Med 3Dif");
  musicaIniciar(MUSICA_LOBBY, N_MUSICA_LOBBY);
  while (true) {
    musicaActualizar();
    char k = keypad.getKey();
    if (k >= '1' && k <= '3') {
      silencio();
      delay(50);
      sonidoTecla();
      return k - '0';
    }
    if (k == 'B') {
      silencio();
      delay(50);
      sonidoBorrar();
      return 0;
    }
  }
}

// Carga la cara grande del nivel en 4 lugares de caracteres especiales
// que no se usan durante el anuncio (después se restauran)
void cargarCaraGrande(byte nivel) {
  const byte (*cara)[8] = (nivel == 1) ? CARA_FELIZ : (nivel == 2) ? CARA_SERIA : CARA_DIABLO;
  const byte lugares[4] = {CH_CHISPA, CH_ESTRELLA, CH_CORAZON, CH_TROFEO};
  for (int i = 0; i < 4; i++) {
    byte tmp[8];
    memcpy(tmp, cara[i], 8);
    lcd.createChar(lugares[i], tmp);
  }
}

void dibujarCaraGrande(byte col) {
  caracter(col,     0, CH_CHISPA);
  caracter(col + 1, 0, CH_ESTRELLA);
  caracter(col,     1, CH_CORAZON);
  caracter(col + 1, 1, CH_TROFEO);
}

void restaurarCaracteres() {
  lcd.createChar(CH_CHISPA, charChispa);
  lcd.createChar(CH_ESTRELLA, charEstrella);
  lcd.createChar(CH_CORAZON, charCorazon);
  lcd.createChar(CH_TROFEO, charTrofeo);
}

void anunciarNivel(byte nivel) {
  char b[17];
  lcd.clear();
  snprintf(b, sizeof(b), "NIVEL %d", nivel);
  lineaCentro(0, b);
  lineaCentro(1, NOMBRE_NIVEL[nivel]);
  cargarCaraGrande(nivel);
  dibujarCaraGrande(0);                  // cara a la izquierda
  dibujarCaraGrande(14);                 // y a la derecha

  if (nivel == 1)      tocar(MUSICA_NIVEL1, sizeof(MUSICA_NIVEL1) / sizeof(MUSICA_NIVEL1[0]));
  else if (nivel == 2) tocar(MUSICA_NIVEL2, sizeof(MUSICA_NIVEL2) / sizeof(MUSICA_NIVEL2[0]));
  else                 tocar(MUSICA_NIVEL3, sizeof(MUSICA_NIVEL3) / sizeof(MUSICA_NIVEL3[0]));
  delay(800);
  restaurarCaracteres();                 // devuelve estrella, corazón, etc.

  snprintf(b, sizeof(b), "%d preguntas", PREGUNTAS_NIVEL[nivel]);
  lineaCentro(0, b);
  snprintf(b, sizeof(b), "en %d segundos", TIEMPO_NIVEL[nivel]);
  lineaCentro(1, b);
  delay(1800);

  lineaCentro(0, "A = enviar");
  lineaCentro(1, "B = borrar");
  delay(1800);

  // cuenta regresiva
  lcd.clear();
  const char* cuenta[3] = {"3", "2", "1"};
  for (int i = 0; i < 3; i++) {
    lineaCentro(0, cuenta[i]);
    playBuzzer(700, 150);
    delay(750);
  }
  lineaCentro(0, "YA!");
  playBuzzer(1400, 300);
  delay(300);
}

// ================== JUEGO ==================
void dibujarEstado(int seg, byte actual, byte total) {
  char b[17];
  snprintf(b, sizeof(b), "T:%2ds P:%d/%d", seg, actual + 1, total);
  linea(0, b);
  caracter(14, 0, CH_BOMBA2);   // carita del nivel
  caracter(15, 0, CH_BOMBA);
}

void dibujarEntrada(const char* entrada) {
  char b[17];
  snprintf(b, sizeof(b), "%s%s_", preguntaTxt, entrada);
  linea(1, b);
}

// Devuelve true si desactivó la bomba
bool jugar(byte nivel) {
  byte total = PREGUNTAS_NIVEL[nivel];
  unsigned long tiempoTotal = TIEMPO_NIVEL[nivel] * 1000UL;
  unsigned long fin = millis() + tiempoTotal;
  byte actual = 0;
  char entrada[5] = "";
  byte largo = 0;
  int tiempoMostrado = -1;

  // la carita del nivel usa el lugar de la "bomba con chispa" mientras se juega
  byte tmp[8];
  memcpy(tmp, CARITA_NIVEL[nivel], 8);
  lcd.createChar(CH_BOMBA2, tmp);

  proximoBeep = millis();
  generarPregunta(nivel);
  lcd.clear();
  dibujarEntrada(entrada);

  while (true) {
    long restante = (long)(fin - millis());
    if (restante <= 0) {
      silencio();
      return false;
    }

    int seg = (restante + 999) / 1000;
    if (seg != tiempoMostrado) {
      dibujarEstado(seg, actual, total);
      tiempoMostrado = seg;
    }

    tickBomba(restante, tiempoTotal);

    char k = keypad.getKey();
    if (!k) continue;

    if (k >= '0' && k <= '9') {               // número
      if (largo < 4) {
        entrada[largo++] = k;
        entrada[largo] = 0;
        sonidoTecla();
        dibujarEntrada(entrada);
      }
    } else if (k == 'B') {                    // borrar
      if (largo > 0) {
        entrada[--largo] = 0;
        sonidoBorrar();
        dibujarEntrada(entrada);
      }
    } else if (k == 'A' && largo > 0) {       // enviar
      if (atoi(entrada) == respuesta) {
        actual++;
        lcd.setCursor(0, 1);
        lcd.print("   Correcto!    ");
        caracter(13, 1, CH_CARITA);
        sonidoCorrecto();
        delay(350);
        if (actual >= total) {
          silencio();
          segundosSobrantes = (fin - millis()) / 1000;
          return true;
        }
        generarPregunta(nivel);
      } else {
        char b[17];
        if (PENALIDAD_NIVEL[nivel] > 0) {
          fin -= PENALIDAD_NIVEL[nivel] * 1000UL;
          snprintf(b, sizeof(b), "Incorrecto! -%ds", PENALIDAD_NIVEL[nivel]);
        } else {
          snprintf(b, sizeof(b), "Incorrecto!");
        }
        lineaCentro(1, b);
        sonidoIncorrecto();
        delay(400);
      }
      largo = 0;
      entrada[0] = 0;
      dibujarEntrada(entrada);
      tiempoMostrado = -1;
    }
  }
}

// ================== FESTEJOS (mejores en cada nivel) ==================
void mostrarSobrante() {
  char b[17];
  snprintf(b, sizeof(b), "Te sobraron %ds", segundosSobrantes);
  lineaCentro(1, b);
  esperarTecla(2500);
}

// Nivel 1: texto que titila y una melodía corta
void festejoNivel1() {
  const unsigned int MEL[][2] = {{1047,150},{1319,150},{1568,150},{2093,350}};
  lcd.clear();
  lineaCentro(0, "DESACTIVADA!");
  lineaCentro(1, "Muy bien!");
  caracter(13, 1, CH_CARITA);
  tocar(MEL, 4);
  for (int i = 0; i < 3; i++) {
    lcd.noDisplay(); delay(250);
    lcd.display();   delay(250);
  }
  mostrarSobrante();
}

// Nivel 2: estrella que recorre la pantalla dejando corazones + melodía más larga
void festejoNivel2() {
  const unsigned int ARPEGIO[8] = {1047, 1319, 1568, 2093, 1568, 1319, 1047, 1319};
  const unsigned int FINAL[][2] = {{1568,150},{1760,150},{1976,150},{2093,500}};
  lcd.clear();
  lineaCentro(0, "EXCELENTE!");

  for (int vuelta = 0; vuelta < 2; vuelta++) {
    for (int p = 0; p < 16; p++) {
      int col = (vuelta == 0) ? p : 15 - p;
      if (p > 0) {
        int ant = (vuelta == 0) ? col - 1 : col + 1;
        caracter(ant, 1, (p % 2) ? CH_CORAZON : ' ');
      }
      caracter(col, 1, CH_ESTRELLA);
      sonido(ARPEGIO[p % 8], VOLUMEN);
      delay(70);
      silencio();
      delay(20);
    }
  }
  lineaCentro(1, "Nivel 2 superado");
  caracter(0, 0, CH_CORAZON);
  caracter(15, 0, CH_CORAZON);
  tocar(FINAL, 4);
  delay(800);
  mostrarSobrante();
}

// Nivel 3: fuegos artificiales, luz que titila con fanfarria y trofeo
void festejoNivel3() {
  const unsigned int FANFARRIA[][2] = {
    {784,150},{1047,150},{1319,150},{1568,400},{1319,150},{1568,600},{0,100},
    {1397,150},{1760,150},{2093,150},{2349,400},{2093,150},{2637,800}
  };
  lcd.clear();
  lineaCentro(0, "INCREIBLE!!");
  delay(500);

  // fuegos artificiales
  for (int f = 0; f < 7; f++) {
    int col = random(1, 15);
    int fila = random(2);
    caracter(col, fila, '.');
    deslizar(700, 1900, 220);                 // silbido que sube
    caracter(col, fila, CH_CHISPA);
    delay(60);
    caracter(col, fila, CH_ESTRELLA);         // ¡pum!
    caracter(col - 1, fila, '*');
    caracter(col + 1, fila, '*');
    ruido(120, 300, 2500, VOLUMEN, 1);
    delay(80);
    caracter(col - 1, fila, ' ');
    caracter(col + 1, fila, ' ');
    caracter(col, fila, ' ');
    if (fila == 0) lineaCentro(0, "INCREIBLE!!");
  }

  // fanfarria con la luz titilando
  lcd.clear();
  caracter(1, 0, CH_TROFEO);
  lcd.print("  MAESTRO   ");
  lcd.write(CH_TROFEO);
  lineaCentro(1, "ANTI-BOMBAS!");
  caracter(0, 1, CH_ESTRELLA);
  caracter(15, 1, CH_ESTRELLA);
  int n = sizeof(FANFARRIA) / sizeof(FANFARRIA[0]);
  for (int i = 0; i < n; i++) {
    if (i % 2) lcd.noBacklight(); else lcd.backlight();
    if (FANFARRIA[i][0] == 0) {
      silencio();
      delay(FANFARRIA[i][1]);
    } else {
      sonido(FANFARRIA[i][0], VOLUMEN);
      delay(FANFARRIA[i][1] - 20);
      silencio();
      delay(20);
    }
  }
  lcd.backlight();
  delay(1500);
  lineaCentro(0, "Nivel 3 superado");
  mostrarSobrante();
}

// ================== EXPLOSIÓN ==================
// Copia un carácter guardado en PROGMEM a un lugar del LCD
void cargarCharP(byte lugar, const byte* datos) {
  byte tmp[8];
  memcpy_P(tmp, datos, 8);
  lcd.createChar(lugar, tmp);
}

void restaurarTodo() {
  restaurarCaracteres();
  lcd.createChar(CH_BOMBA2, charBomba2);
  lcd.createChar(CH_CARITA, charCarita);
}

void explotar() {
  silencio();
  lcd.clear();

  // --- 1) bomba grande en el centro con la mecha quemándose ---
  // usa los lugares 2-5 para la bomba (se restauran al final)
  cargarCharP(CH_ESTRELLA, BOMBA_ABAJO[0]);
  cargarCharP(CH_CORAZON,  BOMBA_ABAJO[1]);
  for (int k = 0; k < 4; k++) {
    for (int ch = 0; ch < 4; ch++) {
      cargarCharP(CH_BOMBA2, BOMBA_ARRIBA[k][ch % 2][0]);
      cargarCharP(CH_CHISPA, BOMBA_ARRIBA[k][ch % 2][1]);
      if (k == 0 && ch == 0) {
        caracter(7, 0, CH_BOMBA2);   caracter(8, 0, CH_CHISPA);
        caracter(7, 1, CH_ESTRELLA); caracter(8, 1, CH_CORAZON);
      }
      ruido(90, 3000, 5000, VOLUMEN / 2 + 1, VOLUMEN / 2 + 1);   // chisporroteo
    }
  }
  silencio();
  delay(250);                                      // silencio de suspenso...

  // --- 2) ¡BOOM! el núcleo aparece en el centro ---
  lcd.createChar(CH_CARITA, charNucleo);
  for (int fila = 0; fila < 2; fila++) {
    caracter(7, fila, CH_CARITA);
    caracter(8, fila, CH_CARITA);
  }
  ruido(80, 200, 3000, VOLUMEN, VOLUMEN);

  // --- 3) onda expansiva: anillo de chispas y bloques hacia los bordes ---
  for (int d = 1; d < 8; d++) {
    for (int fila = 0; fila < 2; fila++) {
      if (d > 1) {                                  // lo de atrás queda lleno
        caracter(8 - d, fila, CH_BLOQUE);
        caracter(7 + d, fila, CH_BLOQUE);
      }
      caracter(7 - d, fila, '*');                   // borde de la onda
      caracter(8 + d, fila, '*');
    }
    ruido(55, 150, 2000 - d * 200, VOLUMEN, VOLUMEN);
  }
  for (int fila = 0; fila < 2; fila++) {
    caracter(0, fila, CH_BLOQUE);
    caracter(15, fila, CH_BLOQUE);
  }

  // --- 4) destello: la luz parpadea con un estruendo grave ---
  for (int i = 0; i < 8; i++) {
    if (i % 2) lcd.backlight(); else lcd.noBacklight();
    ruido(70, 80, 900 - i * 80, VOLUMEN, VOLUMEN);
  }
  lcd.backlight();

  // --- 5) escombros y humo que se van apagando ---
  const char particulas[4] = {'*', 'o', '.', CH_CARITA};
  for (int i = 0; i < 14; i++) {
    lcd.clear();
    int cantidad = 10 - i * 10 / 14;               // cada vez menos
    for (int k = 0; k < cantidad; k++) {
      char c = (i < 8) ? particulas[random(4)] : '.';   // al final solo humo
      caracter(random(16), random(2), c);
    }
    byte v = VOLUMEN - (VOLUMEN * i) / 15;
    ruido(90, 60, 400, v < 1 ? 1 : v, v < 1 ? 1 : v);
  }
  silencio();
  lcd.clear();
  delay(600);

  // --- 6) GAME OVER, letra por letra ---
  lcd.createChar(CH_TROFEO, charCalavera);
  const char* texto = "GAME OVER";
  for (int i = 0; texto[i]; i++) {
    lcd.setCursor(3 + i, 0);
    lcd.write(texto[i]);
    if (texto[i] != ' ') playBuzzer(330 - i * 20, 90);
    delay(70);
  }
  caracter(1, 0, CH_TROFEO);                       // calaveras a los lados
  caracter(14, 0, CH_TROFEO);
  lineaCentro(1, "Exploto la bomba");
  delay(300);

  // música de game over en bucle hasta que se apriete una tecla
  musicaIniciar(MUSICA_DERROTA, N_MUSICA_DERROTA);
  unsigned long ultimoTexto = millis();
  bool textoAyuda = false;
  while (!keypad.getKey()) {
    musicaActualizar();
    if (millis() - ultimoTexto >= 2000) {          // alterna el texto de abajo
      ultimoTexto = millis();
      textoAyuda = !textoAyuda;
      lineaCentro(1, textoAyuda ? "Pulsa una tecla" : "Exploto la bomba");
    }
  }
  silencio();
  delay(50);
  sonidoTecla();

  // --- 7) muestra la respuesta de la pregunta en la que se quedó ---
  char b[17];
  linea(0, "La respuesta era");
  snprintf(b, sizeof(b), "%s%d", preguntaTxt, respuesta);
  lineaCentro(1, b);
  esperarTecla(3000);

  restaurarTodo();
}

// ================== SETUP / LOOP ==================
void setup() {
  lcd.init();
  lcd.backlight();
  lcd.createChar(CH_DIV, charDiv);
  lcd.createChar(CH_BOMBA, charBomba);
  lcd.createChar(CH_BOMBA2, charBomba2);
  lcd.createChar(CH_CHISPA, charChispa);
  lcd.createChar(CH_ESTRELLA, charEstrella);
  lcd.createChar(CH_CORAZON, charCorazon);
  lcd.createChar(CH_CARITA, charCarita);
  lcd.createChar(CH_TROFEO, charTrofeo);

  pinMode(BUZZER, OUTPUT);
  silencio();
  randomSeed(analogRead(A0));   // A0 sin conectar = semilla aleatoria
}

void loop() {
  pantallaInicio();

  byte nivel = elegirNivel();
  if (nivel == 0) return;          // apretó B: vuelve al inicio

  anunciarNivel(nivel);

  if (jugar(nivel)) {
    if (nivel == 1)      festejoNivel1();
    else if (nivel == 2) festejoNivel2();
    else                 festejoNivel3();
  } else {
    explotar();
  }
  // al terminar (gane o pierda) vuelve a la pantalla de inicio
}
