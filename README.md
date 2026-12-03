# 3 projetos com ESP32-S3 + tela OLED

Três projetos simples e visuais pra fazer com uma **ESP32-S3** e uma telinha **OLED 0.96"**. Os três usam a mesma ligação de 4 fios: monte uma vez e só troque o código.

| # | Projeto | O que faz | Código |
|---|---|---|---|
| 1 | 📡 **Scanner de Wi-Fi** | Lista as redes próximas, mostra a ocupação dos canais e alerta sobre redes inseguras | [scanner_wifi.ino](scanner_wifi/scanner_wifi.ino) |
| 2 | 💻 **Painel de Dev** | Relógio, clima e seus commits do GitHub na mesa | [painel_dev.ino](painel_dev/painel_dev.ino) |
| 3 | 👀 **Olhos animados** | Olhos de robô com expressões que reagem ao toque | [olhos_robo.ino](olhos_robo/olhos_robo.ino) |

---

## 🧰 Peças

Todos os projetos usam a mesma base:

| Peça | Qtd | Observação |
|---|---|---|
| ESP32-S3 DevKit | 1 | Testado na versão N16R8 |
| Display OLED 0.96" 128x64 (SSD1306, I2C) | 1 | O de 4 pinos: GND, VCC, SCL, SDA |
| Protoboard | 1 | |
| Jumpers macho-macho | 4 | Pra ligar o OLED |
| Cabo USB-C **de dados** | 1 | Cabo só de carregar não funciona |

Extras por projeto:

| Projeto | Precisa de mais alguma coisa? |
|---|---|
| 1. Scanner de Wi-Fi | Nada |
| 2. Painel de Dev | Uma rede Wi-Fi **2.4 GHz** |
| 3. Olhos animados | **+2 jumpers** (viram sensores de toque) |

### Ligação do OLED (igual nos 3)

| OLED | ESP32-S3 |
|---|---|
| GND | GND |
| VCC | **3V3** ⚠️ (não ligue no 5V) |
| SCL | GPIO 9 |
| SDA | GPIO 8 |

---

## 🚀 Passo a passo

### 1. Instalar a Arduino IDE (só na primeira vez)
1. Baixe e instale a **Arduino IDE 2** em [arduino.cc/en/software](https://www.arduino.cc/en/software).
2. Em **File → Preferences**, no campo *Additional boards manager URLs*, cole:
   ```
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
   ```
3. No **Gerenciador de Placas** (ícone de placa na barra lateral), pesquise `esp32` e instale **esp32 by Espressif Systems**.
4. No **Gerenciador de Bibliotecas** (ícone de livros), instale **Adafruit SSD1306** (aceite instalar as dependências).
5. Em **Tools**, escolha:
   - Board: **ESP32S3 Dev Module**
   - Flash Size: **16MB**
   - PSRAM: **OPI PSRAM**
   - USB CDC On Boot: **Enabled**

### 2. Colar o código
1. Abra o código do projeto (links na tabela lá em cima) e copie tudo.
2. Na IDE: **File → New Sketch**, apague o que estiver lá e cole.
3. Salve com o nome do projeto (ex.: `scanner_wifi`).

### 3. Enviar pra ESP32
1. Ligue a ESP32 no PC pela entrada USB marcada **"USB"**.
2. Em **Tools → Port**, escolha a porta COM que aparecer.
3. Clique na **setinha →** (Upload) e espere aparecer **"Hard resetting..."**.

> 💡 Se der *"Failed to connect"*: segure **BOOT**, aperte e solte **RST**, solte **BOOT** e envie de novo.

---

## 📡 Projeto 1 — Scanner de Wi-Fi

**Peças:** só a base.
**Código:** [`scanner_wifi/scanner_wifi.ino`](scanner_wifi/scanner_wifi.ino) · [detalhes](scanner_wifi/README.md)

Passos:
1. Ligue o OLED.
2. Cole o código e envie.
3. Pronto: a tela alterna entre a lista de redes, o gráfico de canais e um resumo com o melhor canal pro seu roteador.

---

## 💻 Projeto 2 — Painel de Dev

**Peças:** a base + Wi-Fi 2.4 GHz.
**Código:** [`painel_dev/painel_dev.ino`](painel_dev/painel_dev.ino) + [`secrets.example.h`](painel_dev/secrets.example.h) · [detalhes](painel_dev/README.md)

Passos:
1. Ligue o OLED.
2. Instale também a biblioteca **ArduinoJson** (by Benoit Blanchon).
3. Crie a pasta `painel_dev` e coloque dentro o `painel_dev.ino` e uma cópia do `secrets.example.h` renomeada pra **`secrets.h`**.
4. No `secrets.h`, coloque o nome e a senha do seu Wi-Fi.
5. No começo do `painel_dev.ino`, troque `SEU_USUARIO` pelo seu usuário do GitHub e, se quiser, a latitude e a longitude da sua cidade.
6. Envie.

> 🔒 Nunca suba o `secrets.h` pro GitHub. Ele já está no `.gitignore`.

---

## 👀 Projeto 3 — Olhos animados

**Peças:** a base + 2 jumpers.
**Código:** [`olhos_robo/olhos_robo.ino`](olhos_robo/olhos_robo.ino) · [detalhes](olhos_robo/README.md)

Passos:
1. Ligue o OLED.
2. Encaixe um jumper no **GPIO 4** e outro no **GPIO 5**, deixando a outra ponta de cada um **solta**.
3. Cole o código e envie. Não encoste nos fios enquanto aparece *"Calibrando toque..."*.
4. Toque na ponta dos fios: ele olha pro lado, fica feliz se você tocar nos dois e acorda se estiver dormindo.

---

## 🛠️ Problemas comuns

| Problema | Solução |
|---|---|
| Tela apagada | Confira os 4 fios. No código, troque `0x3C` por `0x3D` |
| Nenhuma porta COM aparece | Troque o cabo USB (pode ser só de carregar) |
| Erro `Wire.begin` ou `avr` na compilação | A placa selecionada está errada: escolha **ESP32S3 Dev Module** |
| Nada no Serial Monitor | **USB CDC On Boot** precisa estar *Enabled*; monitor em **115200** |
