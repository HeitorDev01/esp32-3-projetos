# 👀 Olhos animados

Olhos de robô expressivos em uma telinha OLED, desenhados do zero (sem biblioteca de animação). Eles piscam, olham em volta, mudam de humor e **reagem ao toque** usando o sensor capacitivo embutido da ESP32-S3, sem nenhum componente extra.

## Expressões

`normal` · `feliz` · `bravo` · `triste` · `cansado` · `surpreso` · `dormindo`

## Comportamento

**Sozinho (modo demo):**
- Pisca em intervalos aleatórios (às vezes duas vezes seguidas)
- Olha em volta com movimento suave
- Troca de expressão a cada 4 segundos
- Depois de 30 s sem interação, fica com sono e **dorme** (com "zzz")

**Com toque:**

| Ação | Reação |
|---|---|
| Tocar no fio do GPIO 4 | Olha para a esquerda |
| Tocar no fio do GPIO 5 | Olha para a direita |
| Tocar nos dois | Fica feliz |
| Tocar enquanto dorme | Acorda surpreso |

**Pelo Serial Monitor (115200):** digite o nome de uma expressão (ex.: `bravo`) e aperte Enter. Ela fica ativa por 15 segundos.

## Ligação

Além do OLED (veja o [README principal](../README.md)):

| Jumper | ESP32-S3 |
|---|---|
| Sensor de toque esquerdo | GPIO 4 (outra ponta solta) |
| Sensor de toque direito | GPIO 5 (outra ponta solta) |

Os jumpers ficam com uma ponta livre. É nela que você encosta o dedo. Dá pra trocar por um pedaço de papel alumínio ou fita de cobre para ter uma área de toque maior.

## Como funciona

- **Desenho:** cada olho é um retângulo arredondado. As expressões são criadas desenhando "pálpebras" pretas por cima (triângulos para bravo/triste, uma curva para feliz, um retângulo para cansado).
- **Piscar:** a altura do olho diminui até quase zero e volta, em ~160 ms.
- **Movimento:** o olhar se move até um ponto aleatório com suavização (cada quadro anda 25% da distância que falta).
- **Toque:** na inicialização o código mede o valor "sem toque" de cada pino. Uma variação de mais de 30% indica um dedo encostando.
- **Fluidez:** o I2C roda a 400 kHz, para cerca de 50 quadros por segundo.

## Dicas

- **Não encoste nos fios** enquanto aparece "Calibrando toque..." na tela.
- Se o toque disparar sozinho ou não responder, ajuste os fatores `13 / 10` e `7 / 10` na função `tocando()`.
- Fica ótimo como "rosto" de robôs, braços robóticos ou assistentes de mesa.
