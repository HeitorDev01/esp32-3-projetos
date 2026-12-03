/*
  PROJETO 1 - Scanner de Wi-Fi (versao so com OLED)
  Placa: ESP32-S3 N16R8
  Tela:  OLED 0.96" SSD1306 (I2C)  ->  GND=GND, VCC=3V3, SCL=9, SDA=8

  Alterna 3 telas a cada 4 segundos:
    1) Lista das 5 redes mais fortes (sinal + seguranca)
    2) Grafico de ocupacao dos canais 1 a 13
    3) Resumo: total de redes, inseguras, alerta e melhor canal

  Bibliotecas: Adafruit SSD1306 + Adafruit GFX Library
*/

#include <WiFi.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define SDA_PIN 8
#define SCL_PIN 9

Adafruit_SSD1306 oled(128, 64, &Wire, -1);

// ---------- DADOS DO SCAN ----------
const int MAX_REDES = 30;
int ordem[MAX_REDES];   // indices das redes ordenados pelo sinal
int total = 0;          // redes encontradas
int inseguras = 0;      // abertas ou WEP
int canais[14];         // quantas redes em cada canal (1 a 13)

int pagina = 0;
unsigned long ultimoScan = 0;
unsigned long ultimaTroca = 0;

const unsigned long INTERVALO_SCAN = 10000; // escaneia a cada 10s
const unsigned long INTERVALO_TELA = 4000;  // troca de tela a cada 4s

// ---------- SCAN ----------
bool ehInsegura(int i) {
  wifi_auth_mode_t t = WiFi.encryptionType(i);
  return (t == WIFI_AUTH_OPEN || t == WIFI_AUTH_WEP);
}

void escanear() {
  int n = WiFi.scanNetworks(false, true); // espera terminar, inclui redes ocultas
  if (n < 0) n = 0;
  total = min(n, MAX_REDES);

  inseguras = 0;
  memset(canais, 0, sizeof(canais));

  for (int i = 0; i < total; i++) {
    ordem[i] = i;
    if (ehInsegura(i)) inseguras++;
    int c = WiFi.channel(i);
    if (c >= 1 && c <= 13) canais[c]++;
  }

  // ordena da rede mais forte pra mais fraca
  for (int i = 0; i < total - 1; i++) {
    for (int j = i + 1; j < total; j++) {
      if (WiFi.RSSI(ordem[j]) > WiFi.RSSI(ordem[i])) {
        int tmp = ordem[i]; ordem[i] = ordem[j]; ordem[j] = tmp;
      }
    }
  }
}

// melhor canal = o menos ocupado entre 1, 6 e 11 (os que nao se sobrepoem)
int melhorCanal() {
  int opcoes[3] = {1, 6, 11};
  int melhor = 1;
  for (int k = 0; k < 3; k++) {
    if (canais[opcoes[k]] < canais[melhor]) melhor = opcoes[k];
  }
  return melhor;
}

// ---------- DESENHOS ----------
int barras(int rssi) {
  if (rssi > -55) return 4;
  if (rssi > -65) return 3;
  if (rssi > -75) return 2;
  if (rssi > -85) return 1;
  return 0;
}

void desenhaBarras(int x, int y, int qtd) {
  for (int i = 0; i < 4; i++) {
    int h = 2 + i * 2;
    if (i < qtd) oled.fillRect(x + i * 3, y + 8 - h, 2, h, SSD1306_WHITE);
    else         oled.drawPixel(x + i * 3, y + 7, SSD1306_WHITE);
  }
}

void titulo(const char* texto) {
  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(0, 0);
  oled.print(texto);
  oled.drawLine(0, 9, 127, 9, SSD1306_WHITE);
}

// TELA 1 - lista de redes
void telaLista() {
  titulo("REDES WI-FI");
  oled.setCursor(98, 0);
  oled.print("(");
  oled.print(total);
  oled.print(")");

  for (int k = 0; k < 5 && k < total; k++) {
    int i = ordem[k];
    int y = 12 + k * 10;

    String nome = WiFi.SSID(i);
    if (nome.length() == 0) nome = "(oculta)";
    if (nome.length() > 13) nome = nome.substring(0, 13);

    oled.setCursor(0, y);
    oled.print(nome);

    oled.setCursor(84, y);
    wifi_auth_mode_t t = WiFi.encryptionType(i);
    if (t == WIFI_AUTH_OPEN)     oled.print("AB");   // aberta
    else if (t == WIFI_AUTH_WEP) oled.print("WEP");  // fraca
    else                         oled.print("ok");

    desenhaBarras(112, y, barras(WiFi.RSSI(i)));
  }

  if (total == 0) {
    oled.setCursor(0, 30);
    oled.print("Nenhuma rede...");
  }
  oled.display();
}

// TELA 2 - grafico de canais
void telaCanais() {
  titulo("OCUPACAO DOS CANAIS");

  int maxv = 1;
  for (int c = 1; c <= 13; c++) maxv = max(maxv, canais[c]);

  for (int c = 1; c <= 13; c++) {
    int x = 4 + (c - 1) * 9;
    int h = map(canais[c], 0, maxv, 0, 38);
    if (canais[c] > 0 && h < 2) h = 2;
    oled.fillRect(x, 52 - h, 7, h, SSD1306_WHITE);
  }
  oled.drawLine(0, 53, 127, 53, SSD1306_WHITE);

  oled.setCursor(5, 56);   oled.print("1");
  oled.setCursor(50, 56);  oled.print("6");
  oled.setCursor(92, 56);  oled.print("11");
  oled.setCursor(112, 56); oled.print("13");
  oled.display();
}

// TELA 3 - resumo
void telaResumo() {
  titulo("RESUMO");

  oled.setCursor(0, 14);
  oled.print("Redes encontradas: ");
  oled.print(total);

  oled.setCursor(0, 26);
  oled.print("Inseguras: ");
  oled.print(inseguras);

  oled.setCursor(0, 38);
  if (inseguras > 0) oled.print("! ALERTA: rede aberta");
  else               oled.print("Tudo protegido");

  oled.setCursor(0, 52);
  oled.print("Melhor canal: ");
  oled.setTextSize(1);
  oled.print(melhorCanal());

  oled.display();
}

void mostraPagina() {
  if (pagina == 0)      telaLista();
  else if (pagina == 1) telaCanais();
  else                  telaResumo();
}

// ---------- SETUP / LOOP ----------
void setup() {
  Serial.begin(115200);

  Wire.begin(SDA_PIN, SCL_PIN);
  if (!oled.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED nao encontrado!");
  }

  // tela de abertura (boa pro comeco do video)
  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextSize(2);
  oled.setCursor(10, 14);
  oled.print("SCANNER");
  oled.setCursor(22, 36);
  oled.print("WI-FI");
  oled.display();

  WiFi.mode(WIFI_STA);   // so escuta, nao conecta em nada
  WiFi.disconnect();
  delay(1500);

  escanear();
  ultimoScan = millis();
  mostraPagina();
  ultimaTroca = millis();
}

void loop() {
  if (millis() - ultimoScan > INTERVALO_SCAN) {
    escanear();
    ultimoScan = millis();
  }

  if (millis() - ultimaTroca > INTERVALO_TELA) {
    pagina = (pagina + 1) % 3;
    mostraPagina();
    ultimaTroca = millis();
  }
}
