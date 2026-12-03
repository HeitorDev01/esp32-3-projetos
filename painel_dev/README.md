# 💻 Painel de Dev

Um painel de mesa para desenvolvedores: relógio, clima e suas estatísticas de commits do GitHub, tudo numa telinha OLED. A ESP32-S3 conecta no Wi-Fi e atualiza os dados sozinha.

## Telas (trocam a cada 5 segundos)

1. **Relógio:** hora grande, data e clima atual da sua cidade
2. **Commits:** commits dos últimos 7 dias, **sequência de dias seguidos com commit**, commits de hoje e total geral
3. **Commits por dia:** gráfico de barras dos últimos 7 dias, com o número de cada dia e o último repositório com commit
4. **Repositórios:** os 4 repositórios mais ativos da semana, com a quantidade de commits de cada um

## Configuração

### 1. Wi-Fi
Copie `secrets.example.h` como **`secrets.h`** (na mesma pasta) e preencha:

```cpp
#define WIFI_SSID  "NOME_DA_SUA_REDE"
#define WIFI_SENHA "SENHA_DA_SUA_REDE"
```

> 🔒 O `secrets.h` está no `.gitignore`. **Nunca** envie esse arquivo para o GitHub.

### 2. Usuário e cidade
No começo do `painel_dev.ino`:

```cpp
const char* GITHUB_USER = "SEU_USUARIO";
const float LAT = -23.55;    // latitude da sua cidade
const float LON = -46.63;    // longitude da sua cidade
const char* CIDADE = "SP";   // nome curto que aparece na tela
```

Você encontra a latitude e a longitude da sua cidade no Google Maps (clique com o botão direito no mapa).

### 3. Biblioteca extra
Instale **ArduinoJson** (by Benoit Blanchon) no Gerenciador de Bibliotecas.

## APIs usadas

| Dado | Fonte | Precisa de chave? |
|---|---|---|
| Hora | NTP (`pool.ntp.org`) | Não |
| Clima | [Open-Meteo](https://open-meteo.com/) | Não |
| Repositórios | GitHub REST API | Não |
| Commits | GitHub Search API (`/search/commits`) | Não |

Os dados atualizam a cada **5 minutos**, dentro do limite da API pública do GitHub.

## Limitações

- Conta apenas commits em **repositórios públicos**, na **branch principal**.
- O commit precisa ter sido feito com um **e-mail vinculado à sua conta** do GitHub.
- A sequência considera os últimos **30 dias** (máximo de 30).
- A ESP32 só conecta em redes **2.4 GHz**.

## ⚠️ Nota de segurança

Para simplificar, o código usa `client.setInsecure()`, que **não valida o certificado HTTPS** dos sites. Isso deixa a conexão vulnerável a ataques *man-in-the-middle*. Para uso real, troque por `client.setCACert(...)` com o certificado raiz de cada site.
