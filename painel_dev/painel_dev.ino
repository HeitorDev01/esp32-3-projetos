/*
  PROJETO 2 - Painel de Dev (v3)
  Placa: ESP32-S3 N16R8
  Tela:  OLED 0.96" SSD1306 (I2C)  ->  GND=GND, VCC=3V3, SCL=9, SDA=8

  Alterna 4 telas:
    1) Relogio grande + data + clima da sua cidade (Open-Meteo, sem chave)
    2) Commits da semana + sequencia de dias com commit, hoje e total geral
    3) Grafico de commits por dia (ultimos 7 dias) + ultimo commit
    4) Repositorios mais ativos, com commits de cada um na semana

  Bibliotecas (Gerenciar Bibliotecas):
    - Adafruit SSD1306 + Adafruit GFX Library
    - ArduinoJson (by Benoit Blanchon)

  Seu nome de rede e senha ficam no arquivo secrets.h (mesma pasta).
*/

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <time.h>
#include "secrets.h"   // WIFI_SSID e WIFI_SENHA

// ---------- CONFIGURACOES ----------
const char* GITHUB_USER = "SEU_USUARIO";    // <-- coloque seu usuario do GitHub
const float LAT = -23.55;                   // <-- latitude da sua cidade (exemplo: Sao Paulo)
const float LON = -46.63;                   // <-- longitude da sua cidade
const char* CIDADE = "SP";                  // <-- nome curto que aparece na tela
const long  FUSO = -3 * 3600;               // horario de Brasilia

const unsigned long INTERVALO_DADOS = 5UL * 60UL * 1000UL; // atualiza APIs a cada 5 min
const unsigned long INTERVALO_TELA  = 5000;                // troca de tela a cada 5s
const int NUM_TELAS = 4;

#define SDA_PIN 8
#define SCL_PIN 9
Adafruit_SSD1306 oled(128, 64, &Wire, -1);

// ---------- DADOS ----------
bool  climaOk = false;
float temperatura = 0;
int   codigoTempo = -1;

bool ghOk = false;
int  totalRepos = 0;
long commitsTotal = 0;          // todos os commits (repos publicos)
int  commitsSemana = 0;         // ultimos 7 dias
const int DIAS_HIST = 30;       // quantos dias de historico buscar
int  commitsDia[DIAS_HIST];     // [0] = hoje, [1] = ontem, ...
int  sequencia = 0;             // dias seguidos com pelo menos 1 commit
String ultimoCommitRepo = "";
time_t ultimoCommitQuando = 0;

const int MAX_REPOS = 10;
String repoNome[MAX_REPOS];
int    repoCommits[MAX_REPOS];
int    numRepos = 0;

int pagina = 0;
unsigned long ultimaTroca = 0;
unsigned long ultimosDados = 0;
unsigned long ultimoRelogio = 0;

// ---------- DATAS (sem depender do fuso do sistema) ----------
// numero de dias desde 01/01/1970
long diasDesdeEpoch(int y, int m, int d) {
  y -= m <= 2;
  long era = (y >= 0 ? y : y - 399) / 400;
  long yoe = y - era * 400;
  long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

// o contrario: numero de dias -> ano, mes, dia
void diaParaData(long z, int& y, int& m, int& d) {
  z += 719468;
  long era = (z >= 0 ? z : z - 146096) / 146097;
  long doe = z - era * 146097;
  long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  long mp = (5 * doy + 2) / 153;
  d = doy - (153 * mp + 2) / 5 + 1;
  m = mp < 10 ? mp + 3 : mp - 9;
  y = yoe + era * 400 + (m <= 2);
}

// le datas tipo "2026-11-28T14:03:00Z" ou "2026-11-28T14:03:00.000-03:00"
time_t isoParaEpoch(const char* iso) {
  int y, mo, d, h, mi, s;
  if (sscanf(iso, "%d-%d-%dT%d:%d:%d", &y, &mo, &d, &h, &mi, &s) != 6) return 0;
  time_t t = diasDesdeEpoch(y, mo, d) * 86400L + h * 3600L + mi * 60L + s;

  // procura o fuso no final (Z, +hh:mm ou -hh:mm)
  const char* p = strchr(iso, 'T');
  if (p) {
    p += 9;  // pula "Thh:mm:ss"
    while (*p && *p != 'Z' && *p != '+' && *p != '-') p++;
    if (*p == '+' || *p == '-') {
      int fh = 0, fm = 0;
      sscanf(p + 1, "%d:%d", &fh, &fm);
      long off = fh * 3600L + fm * 60L;
      t -= (*p == '+') ? off : -off;
    }
  }
  return t;
}

long diaLocal(time_t t) { return (long)((t + FUSO) / 86400); }

String tempoAtras(time_t quando) {
  if (quando == 0) return "";
  long d = (long)(time(nullptr) - quando);
  if (d < 60)    return "agora";
  if (d < 3600)  return "ha " + String(d / 60) + "min";
  if (d < 86400) return "ha " + String(d / 3600) + "h";
  return "ha " + String(d / 86400) + "d";
}

// ---------- REDE ----------
void conectarWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_SENHA);

  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setCursor(0, 24);
  oled.print("Conectando Wi-Fi...");
  oled.display();

  unsigned long inicio = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - inicio < 20000) {
    delay(300);
    Serial.print(".");
  }
  Serial.println(WiFi.status() == WL_CONNECTED ? "\nWi-Fi conectado!" : "\nFalha no Wi-Fi");
}

// baixa um JSON de uma URL HTTPS
bool baixarJson(const String& url, JsonDocument& doc, JsonDocument* filtro = nullptr) {
  WiFiClientSecure client;
  client.setInsecure();   // ATENCAO: nao verifica o certificado do site (ok pra demo)

  HTTPClient http;
  http.useHTTP10(true);   // evita resposta "picotada" (chunked)
  if (!http.begin(client, url)) return false;
  http.setUserAgent("esp32-painel-dev");  // o GitHub exige um User-Agent
  http.addHeader("Accept", "application/vnd.github+json");

  int code = http.GET();
  if (code != 200) {
    Serial.printf("HTTP %d em %s\n", code, url.c_str());
    http.end();
    return false;
  }

  DeserializationError err = filtro
    ? deserializeJson(doc, http.getStream(), DeserializationOption::Filter(*filtro))
    : deserializeJson(doc, http.getStream());
  http.end();

  if (err) {
    Serial.printf("Erro no JSON: %s\n", err.c_str());
    return false;
  }
  return true;
}

// ---------- CLIMA ----------
const char* descricaoTempo(int c) {
  if (c == 0)             return "Ceu limpo";
  if (c == 1 || c == 2)   return "Parc nublado";
  if (c == 3)             return "Nublado";
  if (c == 45 || c == 48) return "Neblina";
  if (c >= 51 && c <= 57) return "Garoa";
  if (c >= 61 && c <= 67) return "Chuva";
  if (c >= 71 && c <= 77) return "Neve";
  if (c >= 80 && c <= 82) return "Pancadas";
  if (c >= 95)            return "Tempestade";
  return "";
}

void atualizarClima() {
  String url = "https://api.open-meteo.com/v1/forecast?latitude=" + String(LAT, 2) +
               "&longitude=" + String(LON, 2) +
               "&current=temperature_2m,weather_code";
  JsonDocument doc;
  if (baixarJson(url, doc)) {
    temperatura = doc["current"]["temperature_2m"] | 0.0;
    codigoTempo = doc["current"]["weather_code"] | -1;
    climaOk = true;
  }
}

// ---------- GITHUB ----------
void somaRepo(const String& nome, int qtd) {
  for (int i = 0; i < numRepos; i++) {
    if (repoNome[i] == nome) { repoCommits[i] += qtd; return; }
  }
  if (numRepos < MAX_REPOS) {
    repoNome[numRepos] = nome;
    repoCommits[numRepos] = qtd;
    numRepos++;
  }
}

void ordenaRepos() {
  for (int i = 0; i < numRepos - 1; i++)
    for (int j = i + 1; j < numRepos; j++)
      if (repoCommits[j] > repoCommits[i]) {
        int c = repoCommits[i]; repoCommits[i] = repoCommits[j]; repoCommits[j] = c;
        String n = repoNome[i]; repoNome[i] = repoNome[j]; repoNome[j] = n;
      }
}

void atualizarGitHub() {
  String user = String(GITHUB_USER);
  bool algumOk = false;

  // 1) quantos repositorios publicos
  JsonDocument filtroPerfil;
  filtroPerfil["public_repos"] = true;
  JsonDocument perfil;
  if (baixarJson("https://api.github.com/users/" + user, perfil, &filtroPerfil)) {
    totalRepos = perfil["public_repos"] | 0;
    algumOk = true;
  }

  // 2) total de commits de todos os tempos
  JsonDocument filtroTotal;
  filtroTotal["total_count"] = true;
  JsonDocument total;
  if (baixarJson("https://api.github.com/search/commits?q=author:" + user + "&per_page=1",
                 total, &filtroTotal)) {
    commitsTotal = total["total_count"] | 0;
    algumOk = true;
  }

  // 3) commits dos ultimos 30 dias (data, repositorio)
  long hoje = diaLocal(time(nullptr));
  int y, m, d;
  diaParaData(hoje - DIAS_HIST - 1, y, m, d);   // um dia de folga por causa do fuso
  char desde[11];
  snprintf(desde, sizeof(desde), "%04d-%02d-%02d", y, m, d);

  JsonDocument filtroSemana;
  filtroSemana["items"][0]["commit"]["author"]["date"] = true;
  filtroSemana["items"][0]["repository"]["name"] = true;

  bool buscaOk = false;
  bool primeiro = true;
  for (int pag = 1; pag <= 3; pag++) {   // ate 300 commits (3 paginas de 100)
    JsonDocument resultado;
    String url = "https://api.github.com/search/commits?q=author:" + user +
                 "+author-date:%3E%3D" + String(desde) +
                 "&sort=author-date&order=desc&per_page=100&page=" + String(pag);
    if (!baixarJson(url, resultado, &filtroSemana)) break;

    if (pag == 1) {   // so zera os dados depois que a primeira pagina chegou
      memset(commitsDia, 0, sizeof(commitsDia));
      commitsSemana = 0;
      numRepos = 0;
      buscaOk = true;
    }

    JsonArray itens = resultado["items"].as<JsonArray>();
    for (JsonVariant it : itens) {
      time_t quando = isoParaEpoch(it["commit"]["author"]["date"] | "");
      if (quando == 0) continue;
      String repo = it["repository"]["name"] | "";

      if (primeiro) {  // a lista vem do mais recente pro mais antigo
        ultimoCommitRepo = repo;
        ultimoCommitQuando = quando;
        primeiro = false;
      }

      long dif = hoje - diaLocal(quando);
      if (dif >= 0 && dif < DIAS_HIST) {
        commitsDia[dif]++;
        if (dif < 7) {
          commitsSemana++;
          somaRepo(repo, 1);
        }
      }
    }
    if (itens.size() < 100) break;   // nao tem mais paginas
  }

  if (buscaOk) {
    ordenaRepos();

    // sequencia: dias seguidos com commit, contando a partir de hoje
    // (se hoje ainda nao teve commit, comeca de ontem pra nao "quebrar" a sequencia)
    sequencia = 0;
    int i = (commitsDia[0] > 0) ? 0 : 1;
    while (i < DIAS_HIST && commitsDia[i] > 0) { sequencia++; i++; }

    algumOk = true;
  }

  // 4) completa a lista com repos atualizados recentemente (mesmo sem commit na semana)
  if (numRepos < 4) {
    JsonDocument filtroRepos;
    filtroRepos[0]["name"] = true;
    JsonDocument lista;
    if (baixarJson("https://api.github.com/users/" + user + "/repos?sort=pushed&per_page=6",
                   lista, &filtroRepos)) {
      for (JsonVariant r : lista.as<JsonArray>()) {
        if (numRepos >= 4) break;
        somaRepo(r["name"] | "", 0);
      }
    }
  }

  ghOk = algumOk;
}

void atualizarDados() {
  if (WiFi.status() != WL_CONNECTED) {
    WiFi.reconnect();
    return;
  }
  atualizarClima();
  atualizarGitHub();
}

// ---------- TELAS ----------
void cabecalho(const String& texto) {
  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextSize(1);
  oled.setCursor(0, 0);
  oled.print(texto);
  oled.drawLine(0, 9, 127, 9, SSD1306_WHITE);
}

// bolinhas no canto mostrando em qual tela esta
void indicadorPagina() {
  for (int i = 1; i < NUM_TELAS; i++) {
    int x = 110 + (i - 1) * 7;
    if (i == pagina) oled.fillCircle(x, 3, 2, SSD1306_WHITE);
    else             oled.drawCircle(x, 3, 2, SSD1306_WHITE);
  }
}

bool semDados() {
  if (ghOk) return false;
  oled.setCursor(0, 30);
  oled.print("Sem dados do GitHub");
  oled.display();
  return true;
}

// texto alinhado a direita
void printDireita(const String& s, int y) {
  oled.setCursor(128 - s.length() * 6, y);
  oled.print(s);
}

// TELA 1 - relogio e clima
void telaRelogio() {
  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);

  struct tm agora;
  if (!getLocalTime(&agora, 10)) {
    oled.setTextSize(1);
    oled.setCursor(0, 28);
    oled.print("Sincronizando hora...");
    oled.display();
    return;
  }

  char hora[6];
  strftime(hora, sizeof(hora), "%H:%M", &agora);
  oled.setTextSize(3);
  oled.setCursor(19, 4);
  oled.print(hora);

  const char* dias[] = {"dom", "seg", "ter", "qua", "qui", "sex", "sab"};
  oled.setTextSize(1);
  oled.setCursor(22, 32);
  oled.printf("%s, %02d/%02d/%d", dias[agora.tm_wday], agora.tm_mday,
              agora.tm_mon + 1, agora.tm_year + 1900);

  oled.drawLine(0, 43, 127, 43, SSD1306_WHITE);
  oled.setCursor(0, 51);
  if (climaOk) {
    oled.print(CIDADE);
    oled.print(" ");
    oled.print((int)round(temperatura));
    oled.write(248);            // simbolo de grau
    oled.print("C ");
    oled.print(descricaoTempo(codigoTempo));
  } else {
    oled.print("Clima indisponivel");
  }
  oled.display();
}

// TELA 2 - numeros de commits
void telaCommits() {
  cabecalho("@" + String(GITHUB_USER));
  indicadorPagina();
  if (semDados()) return;

  // dois numeros grandes: commits da semana | sequencia de dias
  String n = String(commitsSemana);
  String s = String(sequencia);
  oled.setTextSize(3);
  oled.setCursor((64 - n.length() * 18) / 2, 14);
  oled.print(n);
  oled.setCursor(64 + (64 - s.length() * 18) / 2, 14);
  oled.print(s);

  oled.drawLine(64, 13, 64, 46, SSD1306_WHITE);   // divisoria

  oled.setTextSize(1);
  oled.setCursor(2, 40);
  oled.print("commits 7d");
  oled.setCursor(69, 40);
  oled.print("dias seg.");

  oled.drawLine(0, 50, 127, 50, SSD1306_WHITE);
  oled.setCursor(0, 55);
  oled.print("Hoje: ");
  oled.print(commitsDia[0]);
  printDireita("Total: " + String(commitsTotal), 55);

  oled.display();
}

// TELA 3 - grafico de commits por dia
void telaGrafico() {
  cabecalho("COMMITS POR DIA");
  indicadorPagina();
  if (semDados()) return;

  int maxv = 1;
  for (int d = 0; d < 7; d++) maxv = max(maxv, commitsDia[d]);

  long hoje = diaLocal(time(nullptr));
  const char letras[] = "DSTQQSS";   // dom, seg, ter, qua, qui, sex, sab

  for (int k = 0; k < 7; k++) {
    int d = 6 - k;                   // esquerda = mais antigo, direita = hoje
    int x = 4 + k * 18;
    int v = commitsDia[d];
    int h = map(v, 0, maxv, 0, 24);
    if (v > 0 && h < 2) h = 2;

    if (h > 0) {
      oled.fillRect(x, 44 - h, 12, h, SSD1306_WHITE);
      String s = String(v);                         // numero em cima da barra
      oled.setCursor(x + 6 - s.length() * 3, 44 - h - 9);
      oled.print(s);
    } else {
      oled.drawLine(x, 44, x + 11, 44, SSD1306_WHITE);
    }

    int diaSemana = (int)((hoje - d + 4) % 7);   // 01/01/1970 foi quinta
    oled.setCursor(x + 3, 47);
    oled.print(letras[diaSemana]);
  }

  // ultimo commit
  String linha = ultimoCommitRepo + " " + tempoAtras(ultimoCommitQuando);
  if (ultimoCommitRepo.length() == 0) linha = "Sem commits na semana";
  if (linha.length() > 21) linha = linha.substring(0, 21);
  oled.setCursor(0, 56);
  oled.print(linha);

  oled.display();
}

// TELA 4 - repositorios mais ativos
void telaRepos() {
  cabecalho("REPOS (" + String(totalRepos) + ")");
  indicadorPagina();
  if (semDados()) return;

  int maxc = 1;
  for (int i = 0; i < numRepos; i++) maxc = max(maxc, repoCommits[i]);

  for (int i = 0; i < 4 && i < numRepos; i++) {
    int y = 13 + i * 12;
    String nome = repoNome[i];
    if (nome.length() > 16) nome = nome.substring(0, 15) + ".";
    oled.setCursor(0, y);
    oled.print(nome);

    printDireita(repoCommits[i] > 0 ? String(repoCommits[i]) : String("-"), y);

    // barrinha proporcional aos commits da semana
    int w = map(repoCommits[i], 0, maxc, 0, 100);
    if (w > 0) oled.drawLine(0, y + 9, w, y + 9, SSD1306_WHITE);
  }

  if (numRepos == 0) {
    oled.setCursor(0, 30);
    oled.print("Nenhum repo publico");
  }
  oled.display();
}

void mostraPagina() {
  if (pagina == 0)      telaRelogio();
  else if (pagina == 1) telaCommits();
  else if (pagina == 2) telaGrafico();
  else                  telaRepos();
}

// ---------- SETUP / LOOP ----------
void setup() {
  Serial.begin(115200);

  Wire.begin(SDA_PIN, SCL_PIN);
  oled.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  oled.cp437(true);   // habilita caracteres especiais (como o simbolo de grau)

  // tela de abertura
  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextSize(2);
  oled.setCursor(16, 14);
  oled.print("PAINEL");
  oled.setCursor(40, 36);
  oled.print("DEV");
  oled.display();
  delay(1500);

  conectarWiFi();

  // horario de Brasilia (UTC-3) pela internet
  configTzTime("<-03>3", "pool.ntp.org", "time.google.com");

  // espera a hora sincronizar (o grafico de dias depende dela)
  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setCursor(0, 24);
  oled.print("Buscando dados...");
  oled.display();
  struct tm tmp;
  getLocalTime(&tmp, 10000);

  atualizarDados();
  ultimosDados = millis();

  mostraPagina();
  ultimaTroca = millis();
}

void loop() {
  unsigned long agora = millis();

  if (agora - ultimosDados > INTERVALO_DADOS) {
    atualizarDados();
    ultimosDados = millis();
  }

  if (agora - ultimaTroca > INTERVALO_TELA) {
    pagina = (pagina + 1) % NUM_TELAS;
    mostraPagina();
    ultimaTroca = millis();
  }

  // na tela do relogio, atualiza a cada segundo
  if (pagina == 0 && agora - ultimoRelogio > 1000) {
    telaRelogio();
    ultimoRelogio = millis();
  }
}
