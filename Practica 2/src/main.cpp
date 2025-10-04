#include <Arduino.h>
#include <LiquidCrystal.h>

// ---------------------
// LCD 
// ---------------------
LiquidCrystal lcd(7, 6, 5, 4, 3, 2);

// ---------------------
// Pines
// ---------------------
#define BOTON_UP A1
#define BOTON_DOWN A2
#define BUZZER A0  

// ---------------------
// Constantes generales
// ---------------------
const byte SCREEN_COLS = 16;
const byte SCREEN_ROWS = 2;
const int MAX_ENEMIGOS = 10;
const int MAX_BALAS = 5;

const unsigned long INITIAL_ENEMY_SPEED = 1000;
const unsigned long INITIAL_BULLET_SPEED = 100;
const unsigned long INITIAL_SHOOT_INTERVAL = 400;

const unsigned long DEBOUNCE_DELAY = 200;
const int META_ELIMINADOS = 20;
const int JEFE_VIDAS = 5;  

const unsigned long intervaloJefeFila = 1000; 

// ---------------------
// Definición de structs
// ---------------------
struct Enemigo {
  int row;
  int col;
  bool vivo;
  bool esJefe;
  int vidas;
};

struct Bala {
  int row;
  int col;
  bool activa;
};

// ---------------------
// Variables globales
// ---------------------
Enemigo enemigos[MAX_ENEMIGOS];
Bala balas[MAX_BALAS];

unsigned long lastButtonPressUp = 0;
unsigned long lastButtonPressDown = 0;
bool lastButtonStateUp = LOW;   
bool lastButtonStateDown = LOW;

unsigned long lastEnemyMove = 0;
unsigned long velocidadEnemigos = INITIAL_ENEMY_SPEED;

unsigned long lastBulletMove = 0;
unsigned long bulletSpeed = INITIAL_BULLET_SPEED;

unsigned long lastShot = 0;
unsigned long shootInterval = INITIAL_SHOOT_INTERVAL;

unsigned long lastJefeMoveFila = 0;
unsigned long lastJefeMoveCol = 0;

// Velocidad inicial del jefe para primer nivel más lenta
unsigned long velocidadJefe = 300; 

int enemigosEliminados = 0;
int nivel = 1;
bool hayJefeActivo = false;

int naveRow = 0;
int naveCol = 0;

// ---------------------
// Sprites personalizados
// ---------------------
byte naveSprite[8]   = {B00100,B01110,B11111,B10101,B11111,B01110,B00100,B00000};
byte enemigoSprite[8]= {B11111,B10101,B11111,B01110,B00100,B01110,B11111,B00000};
byte jefeSprite[8]   = {
  B01110,
  B11011,
  B10101,
  B11111,
  B10101,
  B11011,
  B01110,
  0b00000
};

// ---------------------
// Prototipos de funciones
// ---------------------
void manejarBotones(unsigned long tiempo);
void crearEnemigo(bool jefe = false);
void moverEnemigos(unsigned long tiempo);
void disparar(unsigned long tiempo);
void moverBalas(unsigned long tiempo);
bool chequearColisiones();
void dibujarNave();
void limpiarPantalla();
void dibujarTodo();
void mostrarGameOver();
void mostrarNuevoNivel();
void reiniciarJuego();
void sonidoTono(int freq, int duracion);

// ---------------------
// Setup inicial
// ---------------------
void setup() {
  lcd.begin(SCREEN_COLS, SCREEN_ROWS);

  pinMode(BOTON_UP, INPUT);
  pinMode(BOTON_DOWN, INPUT);
  pinMode(BUZZER, OUTPUT);

  lastButtonStateUp = digitalRead(BOTON_UP);
  lastButtonStateDown = digitalRead(BOTON_DOWN);

  lcd.setCursor(1,0); lcd.print("Bienvenido a");
  lcd.setCursor(0,1); lcd.print("Space Invaders!");

  sonidoTono(440, 100);
  sonidoTono(554, 100);
  sonidoTono(659, 100);
  sonidoTono(880, 200);

  delay(800);

  limpiarPantalla();
  lcd.setCursor(1,0); lcd.print("Presiona boton");
  lcd.setCursor(2,1); lcd.print("para iniciar");

  while (digitalRead(BOTON_UP) == LOW && digitalRead(BOTON_DOWN) == LOW) {
    delay(50);
  }

  delay(300);
  limpiarPantalla();

  lcd.createChar(0, naveSprite);
  lcd.createChar(1, enemigoSprite);
  lcd.createChar(2, jefeSprite);

  reiniciarJuego();
}

// ---------------------
// Loop principal
// ---------------------
void loop() {
  unsigned long tiempo = millis();

  manejarBotones(tiempo);

  if (!hayJefeActivo) {
    if (random(0, 100) < (15 + nivel * 3)) {
      crearEnemigo(false);
    }
  }

  moverEnemigos(tiempo);
  disparar(tiempo);
  moverBalas(tiempo);

  if (hayJefeActivo) {
    if (tiempo - lastJefeMoveFila >= intervaloJefeFila) {
      lastJefeMoveFila = tiempo;
      for (int i = 0; i < MAX_ENEMIGOS; i++) {
        if (enemigos[i].esJefe && enemigos[i].vivo) {
          enemigos[i].row = (enemigos[i].row == 0) ? 1 : 0;
          break;
        }
      }
    }
    if (tiempo - lastJefeMoveCol >= velocidadJefe) {
      lastJefeMoveCol = tiempo;
      for (int i = 0; i < MAX_ENEMIGOS; i++) {
        if (enemigos[i].esJefe && enemigos[i].vivo) {
          enemigos[i].col--;
          if (enemigos[i].col < 0) enemigos[i].vivo = false;
          break;
        }
      }
    }
  }

  for (int i = 0; i < MAX_ENEMIGOS; i++) {
    if (enemigos[i].vivo && enemigos[i].col == naveCol) {
      mostrarGameOver();
      reiniciarJuego();
      return;
    }
  }

  if (enemigosEliminados >= META_ELIMINADOS && !hayJefeActivo) {
    for (int i = 0; i < MAX_ENEMIGOS; i++) enemigos[i].vivo = false;
    limpiarPantalla();

    hayJefeActivo = true;
    crearEnemigo(true);
    lcd.setCursor(2,0);
    lcd.print("JEFE !");
    delay(800);
    limpiarPantalla();
  }

  if (hayJefeActivo) {
    bool jefeVivo = false;
    for (int i = 0; i < MAX_ENEMIGOS; i++) {
      if (enemigos[i].esJefe && enemigos[i].vivo) {
        jefeVivo = true;
        break;
      }
    }
    if (!jefeVivo) {
      hayJefeActivo = false;
      mostrarNuevoNivel();
      nivel++;
      enemigosEliminados = 0;

      if (velocidadJefe > 80) velocidadJefe -= 10;
      if (velocidadEnemigos > 200) velocidadEnemigos -= 100;
      if (bulletSpeed > 50) bulletSpeed -= 10;
      if (shootInterval > 200) shootInterval -= 50;

      limpiarPantalla();
    }
  }

  dibujarTodo();

  delay(30);
}

void manejarBotones(unsigned long tiempo) {
  bool currentButtonStateUp = digitalRead(BOTON_UP);
  bool currentButtonStateDown = digitalRead(BOTON_DOWN);

  if (currentButtonStateUp == HIGH && lastButtonStateUp == LOW) {
    if (tiempo - lastButtonPressUp > DEBOUNCE_DELAY) {
      naveRow = 0;
      lastButtonPressUp = tiempo;
    }
  }

  if (currentButtonStateDown == HIGH && lastButtonStateDown == LOW) {
    if (tiempo - lastButtonPressDown > DEBOUNCE_DELAY) {
      naveRow = 1;
      lastButtonPressDown = tiempo;
    }
  }

  lastButtonStateUp = currentButtonStateUp;
  lastButtonStateDown = currentButtonStateDown;
}

void crearEnemigo(bool jefe) {
  for (int i = 0; i < MAX_ENEMIGOS; i++) {
    if (!enemigos[i].vivo) {
      enemigos[i].vivo = true;
      enemigos[i].esJefe = jefe;
      enemigos[i].row = random(0, SCREEN_ROWS);
      enemigos[i].col = SCREEN_COLS - 1;
      enemigos[i].vidas = jefe ? JEFE_VIDAS : 1;
      return;
    }
  }
}

void moverEnemigos(unsigned long tiempo) {
  if (tiempo - lastEnemyMove > velocidadEnemigos) {
    for (int i = 0; i < MAX_ENEMIGOS; i++) {
      if (enemigos[i].vivo && !enemigos[i].esJefe) {
        enemigos[i].col--;
        if (enemigos[i].col < 0) enemigos[i].vivo = false;
      }
    }
    lastEnemyMove = tiempo;
  }
}

void disparar(unsigned long tiempo) {
  if (tiempo - lastShot > shootInterval) {
    for (int i = 0; i < MAX_BALAS; i++) {
      if (!balas[i].activa) {
        balas[i].activa = true;
        balas[i].row = naveRow;
        balas[i].col = naveCol + 1;
        lastShot = tiempo;
        sonidoTono(800, 30);
        break;
      }
    }
  }
}

void moverBalas(unsigned long tiempo) {
  if (tiempo - lastBulletMove > bulletSpeed) {
    for (int i = 0; i < MAX_BALAS; i++) {
      if (balas[i].activa) {
        balas[i].col++;

        for (int j = 0; j < MAX_ENEMIGOS; j++) {
          if (enemigos[j].vivo &&
              balas[i].row == enemigos[j].row &&
              (balas[i].col == enemigos[j].col || balas[i].col == enemigos[j].col - 1)) {

            enemigos[j].vidas--;
            balas[i].activa = false;
            if (enemigos[j].vidas <= 0) {
              enemigos[j].vivo = false;
              if (!enemigos[j].esJefe) enemigosEliminados++;
              else enemigosEliminados = META_ELIMINADOS;
              sonidoTono(1200, 50);
            }
            break;
          }
        }
        if (balas[i].col >= SCREEN_COLS) balas[i].activa = false;
      }
    }
    lastBulletMove = tiempo;
  }
}

void dibujarNave() {
  lcd.setCursor(naveCol, naveRow);
  lcd.write((byte)0);
}

void limpiarPantalla() {
  for (int col = 0; col < SCREEN_COLS; col++) {
    for (int row = 0; row < SCREEN_ROWS; row++) {
      lcd.setCursor(col, row);
      lcd.print(' ');
    }
  }
}

void dibujarTodo() {
  limpiarPantalla();

  for (int i = 0; i < MAX_ENEMIGOS; i++) {
    if (enemigos[i].vivo && enemigos[i].col >= 0 && enemigos[i].col < SCREEN_COLS &&
        enemigos[i].row >= 0 && enemigos[i].row < SCREEN_ROWS) {
      lcd.setCursor(enemigos[i].col, enemigos[i].row);
      lcd.write((byte)(enemigos[i].esJefe ? 2 : 1));
    }
  }

  for (int i = 0; i < MAX_BALAS; i++) {
    if (balas[i].activa && balas[i].col >= 0 && balas[i].col < SCREEN_COLS &&
        balas[i].row >= 0 && balas[i].row < SCREEN_ROWS) {
      lcd.setCursor(balas[i].col, balas[i].row);
      lcd.print('-');
    }
  }

  dibujarNave();
}

void mostrarGameOver() {
  limpiarPantalla();
  lcd.setCursor(3, 0);
  lcd.print("GAME OVER!");
  lcd.setCursor(1, 1);
  lcd.print("Puntos: ");
  lcd.print(enemigosEliminados);

  sonidoTono(200, 150); delay(200);
  sonidoTono(150, 150); delay(200);
  sonidoTono(100, 250); delay(300);

  delay(1000);
}

void mostrarNuevoNivel() {
  limpiarPantalla();
  lcd.setCursor(4, 0);
  lcd.print("NIVEL ");
  lcd.print(nivel);
  lcd.setCursor(2, 1);
  lcd.print("Completado!");

  sonidoTono(600, 100); delay(120);
  sonidoTono(800, 100); delay(120);
  sonidoTono(1000, 150); delay(150);

  delay(800);
}

void reiniciarJuego() {
  for (int i = 0; i < MAX_ENEMIGOS; i++) enemigos[i].vivo = false;
  for (int i = 0; i < MAX_BALAS; i++) balas[i].activa = false;

  naveRow = 0;
  naveCol = 0;

  enemigosEliminados = 0;
  nivel = 1;
  velocidadEnemigos = INITIAL_ENEMY_SPEED;
  bulletSpeed = INITIAL_BULLET_SPEED;
  shootInterval = INITIAL_SHOOT_INTERVAL;
  velocidadJefe = 300; // Velocidad inicial jefe reducida para nivel 1
  hayJefeActivo = false;

  for (int i = 0; i < 2; i++) crearEnemigo(false);

  limpiarPantalla();
}

void sonidoTono(int freq, int duracion) {
  tone(BUZZER, freq, duracion);
  delay(duracion + 50);
  noTone(BUZZER);
}
