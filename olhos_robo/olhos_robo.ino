/*
  PROJETO 3 - Olhos animados (robo que reage ao toque)
  Placa: ESP32-S3 N16R8
  Tela:  OLED 0.96" SSD1306 (I2C)  ->  GND=GND, VCC=3V3, SCL=9, SDA=8

  Toque (sem componente extra, so um jumper solto em cada pino):
    - Fio no pino 4  -> encostou o dedo: olha pra ESQUERDA
    - Fio no pino 5  -> encostou o dedo: olha pra DIREITA
    - Os dois juntos -> fica FELIZ
    - Ninguem mexe por 30s -> fica com sono e dorme (toque acorda)

  Sozinho, ele pisca, olha em volta e muda de humor (modo demo).

  Tambem da pra mudar o humor pelo Serial Monitor (115200), digitando:
    normal, feliz, bravo, triste, cansado, surpreso

  Biblioteca: Adafruit SSD1306 + Adafruit GFX Library
*/

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define SDA_PIN 8
#define SCL_PIN 9
Adafruit_SSD1306 oled(128, 64, &Wire, -1);

// pinos de toque (a ESP32-S3 tem sensor de toque nos GPIO 1 a 14)
const int TOQUE_ESQ = 4;
const int TOQUE_DIR = 5;
uint32_t baseEsq = 0, baseDir = 0;

// ---------- HUMORES ----------
enum Humor { NORMAL, FELIZ, BRAVO, TRISTE, CANSADO, SURPRESO, DORMINDO };
const char* nomeHumor[] = { "normal", "feliz", "bravo", "triste", "cansado", "surpreso", "dormindo" };
Humor humor = NORMAL;

// sequencia do modo demo
Humor demo[] = { NORMAL, FELIZ, NORMAL, BRAVO, NORMAL, TRISTE, SURPRESO, NORMAL, CANSADO };
const int TAM_DEMO = sizeof(demo) / sizeof(demo[0]);
int passoDemo = 0;

// ---------- ESTADO DOS OLHOS ----------
float olharX = 0, olharY = 0;     // posicao atual (suavizada)
float alvoX = 0, alvoY = 0;       // pra onde quer olhar
float aberto = 1.0;               // 1 = aberto, 0 = fechado

bool piscando = false;
unsigned long inicioPiscar = 0;
const int TEMPO_PISCAR = 160;     // ms

unsigned long proximoPiscar = 0;
unsigned long proximoOlhar = 0;
unsigned long proximoDemo = 0;
unsigned long ultimoToque = 0;
unsigned long pausaDemoAte = 0;   // comando do Serial pausa o demo
unsigned long ultimoFrame = 0;

const int CENTRO_ESQ = 39;        // centro X do olho esquerdo
const int CENTRO_DIR = 89;        // centro X do olho direito
const int CENTRO_Y = 32;

// ---------- DESENHO ----------
void desenhaOlho(int cx, bool esquerdo) {
  int w = 36, h = 36;
  if (humor == SURPRESO) { w = 44; h = 44; }

  float ab = aberto;
  if (humor == DORMINDO) ab = 0;

  int hh = max(2, (int)(h * ab));
  int limX = 39 - w / 2;          // quanto pode andar pros lados sem sair da tela
  int limY = 32 - h / 2;
  int ox = constrain((int)olharX, -limX, limX);
  int oy = constrain((int)olharY, -limY, limY);

  int x = cx - w / 2 + ox;
  int y = CENTRO_Y - hh / 2 + oy;
  int r = min(8, hh / 2);

  oled.fillRoundRect(x, y, w, hh, r, SSD1306_WHITE);

  if (hh < 8) return;  // olho quase fechado: nao precisa de palpebra

  switch (humor) {
    case FELIZ: {
      // "olho sorrindo": uma curva preta sobe por baixo
      int topo = y + hh * 55 / 100;
      int rr = min((w + 8) / 2, hh / 2);
      oled.fillRoundRect(x - 4, topo, w + 8, hh, rr, SSD1306_BLACK);
      break;
    }
    case CANSADO:
      // palpebra de cima caida
      oled.fillRect(x - 1, y - 1, w + 2, hh / 2 + 1, SSD1306_BLACK);
      break;
    case BRAVO:
      // sobrancelha inclinada pra dentro
      if (esquerdo) oled.fillTriangle(x - 1, y - 1, x + w + 1, y - 1, x + w + 1, y + hh / 2, SSD1306_BLACK);
      else          oled.fillTriangle(x - 1, y - 1, x + w + 1, y - 1, x - 1,     y + hh / 2, SSD1306_BLACK);
      break;
    case TRISTE:
      // inclinada pra fora
      if (esquerdo) oled.fillTriangle(x - 1, y - 1, x + w + 1, y - 1, x - 1,     y + hh / 2, SSD1306_BLACK);
      else          oled.fillTriangle(x - 1, y - 1, x + w + 1, y - 1, x + w + 1, y + hh / 2, SSD1306_BLACK);
      break;
    default:
      break;
  }
}

void desenha() {
  oled.clearDisplay();
  desenhaOlho(CENTRO_ESQ, true);
  desenhaOlho(CENTRO_DIR, false);

  // "zzz" quando esta dormindo
  if (humor == DORMINDO) {
    int fase = (millis() / 400) % 4;
    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);
    for (int i = 0; i < fase; i++) {
      oled.setCursor(100 + i * 7, 18 - i * 6);
      oled.print("z");
    }
  }
  oled.display();
}

// ---------- COMPORTAMENTO ----------
void mudaHumor(Humor h) {
  if (h == humor) return;
  humor = h;
  Serial.printf("Humor: %s\n", nomeHumor[h]);
}

void atualizaPiscar(unsigned long agora) {
  if (humor == DORMINDO) return;

  if (!piscando && agora > proximoPiscar) {
    piscando = true;
    inicioPiscar = agora;
  }
  if (piscando) {
    float t = (float)(agora - inicioPiscar) / TEMPO_PISCAR;
    if (t >= 1.0) {
      piscando = false;
      aberto = 1.0;
      proximoPiscar = agora + random(2000, 5000);
      if (random(0, 5) == 0) proximoPiscar = agora + 250;  // as vezes pisca 2x
    } else {
      aberto = (t < 0.5) ? 1.0 - t * 2 : (t - 0.5) * 2;    // fecha e abre
    }
  }
}

void atualizaOlhar(unsigned long agora) {
  if (agora > proximoOlhar) {
    if (random(0, 3) == 0) { alvoX = 0; alvoY = 0; }        // volta pro centro
    else { alvoX = random(-18, 19); alvoY = random(-8, 9); }
    proximoOlhar = agora + random(1200, 3500);
  }
  // movimento suave ate o alvo
  olharX += (alvoX - olharX) * 0.25;
  olharY += (alvoY - olharY) * 0.25;
}

// detecta toque comparando com o valor de quando ninguem esta tocando
bool tocando(int pino, uint32_t base) {
  uint32_t v = touchRead(pino);
  return (v > base * 13 / 10) || (v < base * 7 / 10);
}

void atualizaToque(unsigned long agora) {
  bool esq = tocando(TOQUE_ESQ, baseEsq);
  bool dir = tocando(TOQUE_DIR, baseDir);
  if (!esq && !dir) return;

  if (humor == DORMINDO) {          // acorda assustado
    mudaHumor(SURPRESO);
    aberto = 1.0;
  } else if (esq && dir) {
    mudaHumor(FELIZ);
    alvoX = 0; alvoY = 0;
  } else if (esq) {
    alvoX = -18; alvoY = 0;
  } else {
    alvoX = 18; alvoY = 0;
  }
  ultimoToque = agora;
  proximoOlhar = agora + 1500;      // segura o olhar um pouco
  proximoDemo = agora + 3000;       // e o humor tambem
}

void atualizaDemo(unsigned long agora) {
  // depois de 30s sem toque, fica com sono e dorme
  if (agora - ultimoToque > 30000 && agora > pausaDemoAte) {
    if (humor != CANSADO && humor != DORMINDO) { mudaHumor(CANSADO); proximoDemo = agora + 4000; }
    else if (humor == CANSADO && agora > proximoDemo) mudaHumor(DORMINDO);
    return;
  }
  if (humor == DORMINDO) return;
  if (agora < pausaDemoAte || agora < proximoDemo) return;

  passoDemo = (passoDemo + 1) % TAM_DEMO;
  mudaHumor(demo[passoDemo]);
  proximoDemo = agora + 4000;
}

void lerSerial(unsigned long agora) {
  if (!Serial.available()) return;
  String cmd = Serial.readStringUntil('\n');
  cmd.trim();
  cmd.toLowerCase();
  for (int i = 0; i <= DORMINDO; i++) {
    if (cmd == nomeHumor[i]) {
      mudaHumor((Humor)i);
      pausaDemoAte = agora + 15000;  // segura esse humor por 15s
      ultimoToque = agora;
      return;
    }
  }
  Serial.println("Comandos: normal, feliz, bravo, triste, cansado, surpreso, dormindo");
}

// ---------- SETUP / LOOP ----------
uint32_t calibra(int pino) {
  uint32_t soma = 0;
  for (int i = 0; i < 20; i++) { soma += touchRead(pino); delay(10); }
  return soma / 20;
}

void setup() {
  Serial.begin(115200);
  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setClock(400000);   // I2C mais rapido = animacao mais lisa
  oled.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  randomSeed(esp_random());

  // calibra o toque (nao encoste nos fios nesse momento!)
  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(10, 28);
  oled.print("Calibrando toque...");
  oled.display();
  baseEsq = calibra(TOQUE_ESQ);
  baseDir = calibra(TOQUE_DIR);
  Serial.printf("Base toque: esq=%u dir=%u\n", baseEsq, baseDir);

  unsigned long agora = millis();
  ultimoToque = agora;
  proximoPiscar = agora + 1000;
  proximoOlhar = agora + 1500;
  proximoDemo = agora + 4000;
}

void loop() {
  unsigned long agora = millis();
  if (agora - ultimoFrame < 20) return;   // ~50 quadros por segundo
  ultimoFrame = agora;

  lerSerial(agora);
  atualizaToque(agora);
  atualizaDemo(agora);
  atualizaPiscar(agora);
  if (humor != DORMINDO) atualizaOlhar(agora);
  desenha();
}
