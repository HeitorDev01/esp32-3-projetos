# 📡 Scanner de Wi-Fi

Um mini analisador de redes Wi-Fi em uma telinha OLED. A ESP32-S3 escuta as redes ao redor (sem se conectar a nenhuma) e mostra, a cada 4 segundos, três telas diferentes.

## Telas

1. **Redes Wi-Fi:** as 5 redes com sinal mais forte, com barras de sinal e o tipo de segurança
   - `ok` → protegida (WPA/WPA2/WPA3)
   - `AB` → **aberta**, sem senha
   - `WEP` → criptografia antiga e **fraca**
2. **Ocupação dos canais:** gráfico com quantas redes usam cada canal (1 a 13)
3. **Resumo:** total de redes, quantas são inseguras, alerta de rede aberta e o **melhor canal** pro seu roteador (o menos ocupado entre 1, 6 e 11, que não se sobrepõem)

## Por que isso importa

- **Redes abertas** permitem que qualquer pessoa por perto veja o tráfego não criptografado.
- **WEP** pode ser quebrado em minutos e não deve mais ser usado.
- **Canais lotados** causam interferência e deixam o Wi-Fi lento. Trocar o roteador para um canal livre pode melhorar bastante a conexão.

## Como usar

1. Monte a ligação do OLED (veja o [README principal](../README.md)).
2. Abra `scanner_wifi.ino` na Arduino IDE e envie para a placa.

Configurações no começo do código:

| Constante | Padrão | O que faz |
|---|---|---|
| `INTERVALO_SCAN` | 10 s | De quanto em quanto tempo escaneia |
| `INTERVALO_TELA` | 4 s | Tempo de cada tela |

## Observações

- O scan é **passivo**: a placa só lê os anúncios (beacons) que as redes já transmitem publicamente. Nenhum dado é enviado para as redes.
- A ESP32 só enxerga redes **2.4 GHz**.
- Ao gravar ou publicar fotos do projeto funcionando, lembre de esconder os nomes das redes de terceiros.
