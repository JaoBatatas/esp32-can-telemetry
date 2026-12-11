# ESP32 CAN Bus & OBD-II Telemetry Dashboard

Sistema de telemetria automotiva em tempo real, diagnóstico OBD-II / UDS completo e controlador seguro de atuadores desenvolvido em **C++** para **ESP32** e **ESP32-C3 Super Mini** com **PlatformIO**. O projeto realiza a aquisição direta de dados via barramento CAN veicular pela porta OBD-II, decodifica parâmetros padrão SAE J1979 (incluindo requisições **Multi-PID**) e estendidos VW UDS (`0x22`), suporta comunicação ISO-TP Multi-Frame em TX e RX, aciona atuadores via UDS `0x2F` (com **Modo Apresentação / Light Show**), atualiza firmware via **OTA Wi-Fi** e transmite tudo sem fio via WebSockets (~30 Hz) para um dashboard web embarcado compatível inclusive com **iPad Mini 1ª geração (Safari iOS 9.3.5 / ES5)**.

> **Calibração e Validação:** Projetado para **Volkswagen Polo 1.0 MPI 2020** (câmbio manual **MQ200** de 5 marchas, relação `4,167 / 2,300 / 1,433 / 0,975 / 0,776`, diferencial `4,929`), calibrado para pneus **205/50R17** (diâmetro `636,8 mm` vs `621,5 mm` original 185/65R15 — fator `1,0246`), em barramento CAN a **500 kbps**.

---

## Principais Funcionalidades

- **Catálogo Amplo de Telemetria:**
  - **75 PIDs SAE J1979 Modo 01** (RPM, velocidade, carga, MAP, avanço de ignição, MAF, borboleta/pedais, temperaturas de arrefecimento/admissão/óleo/catalisador, sondas lambda, correções STFT/LTFT, tensão da bateria, nível de combustível, % etanol, torque, consumo L/h, entre outros).
  - **24 PIDs Estendidos VW / UDS (`0x22 ReadDataByIdentifier`):** temperatura do óleo, atraso de detonação por cilindro (cil. 1–3), litros de combustível e odômetro do painel (`0x714`), velocidade individual das 4 rodas e pressão de freio no ABS/ESC (`0x713`), ângulo do volante (`0x712`) e tensão no Gateway (`0x710`).
  - **9 Parâmetros Virtuais / Derivados:** vácuo/boost (`bar`), AFR estimado flex, aceleração longitudinal (`G`), cronômetro 0–100, recorde 0–100, velocidade máxima, RPM máximo, trip parcial e km totais.
- **Polling Multi-PID CAN em Camadas (~29–30 Hz validados no carro):**
  - Agrupamento **Multi-PID OBD-II** (até 6 PIDs em uma única transação ISO-TP) com *fallback* automático para *single-PID* em caso de erro.
  - `TIER_FAST` em todo ciclo, `TIER_MED` em *round-robin*, `TIER_SLOW` a cada 8 ciclos e PIDs UDS `0x22` a cada 2 ciclos (`MAX_ACTIVE = 48`), atingindo **`29,17 Hz` reais em `LOG FULL`** com 40 colunas e 0 duplicatas.
  - Filtragem de PIDs de bitmap (`0x20`, `0x40`, ...) no scan Modo 01 e tratamento de valores sentinela (`0xFFE1`, `0x0000`, `0xFF`) no UDS `0x22`.
  - Recuperação automática de `TWAI_STATE_BUS_OFF` / `TWAI_STATE_STOPPED`, timestamp `esp_ms` (`0xFE`) + contador `can_seq` (`0xFF`) e fila de saída WebSocket protegida por mutex (`wsOutMutex`).
- **Arquitetura FreeRTOS Adaptativa:**
  - **ESP32-C3 (Single-Core):** `taskCAN` (prioridade `2`) e `taskNetwork` (prioridade `1`) no Core `0`, com potência Wi-Fi ajustada (`WIFI_POWER_8_5dBm`) para estabilidade da antena do C3 Super Mini.
  - **ESP32 DevKit (Dual-Core):** `taskCAN` dedicada no Core `1` e `taskNetwork` no Core `0`.
- **Protocolo Binário Otimizado (30 Hz):** Empacotamento com byte de sincronismo `0xAA` e *double buffering*, enviando os PIDs OBD-II ativos, PIDs UDS (`0xB0`–`0xC7`) e telemetria virtual/NVS (`0xF0`–`0xFD`).
- **Cronômetro 0–100 km/h e 0–60 km/h + Recordes em NVS:**
  - Medição com precisão em microssegundos (`micros()`) e interpolação linear ao cruzar `60 km/h` e `100 km/h`, usando velocidade calibrada para `205/50R17`.
  - Persistência permanente na Flash via `Preferences` (NVS namespace `polotel`): melhor `0–100`, melhor `0–60`, velocidade máxima, RPM máximo, temperatura máxima do motor, trip parcial, km totais e horas de motor (gravação otimizada ao bater recordes, ao parar o carro ou a cada `60 s` dirigindo).
- **Marchas e Alertas:**
  - Estimativa de marcha calibrada para a caixa **MQ200** + **205/50R17** (`171,11 / 94,45 / 58,85 / 40,04 / 31,87` RPM/km/h, tolerância `±15%` e *debounce* de 2 frames).
  - Alerta visual de **SHIFT!** a partir de `6000 RPM` e barra de alerta no topo para temperatura `>= 102 °C` ou tensão fora da faixa (`< 12,2 V` ou `> 15,0 V` com motor ligado).
- **Diagnóstico OBD-II / UDS Real (`DIAGNOST.`):**
  - **ISO-TP Multi-Frame TX & RX** em `isoTpQuery()` (suporta envios até 48 bytes com `First Frame`, `Flow Control 0x30` e `Consecutive Frames`).
  - Scan de PIDs Modo 01 suportados (38 PIDs validados no Polo MPI) e scan automático dos 24 PIDs estendidos UDS `0x22` (com tentativa automática de sessão estendida `0x10 03` quando necessário).
  - **Scanner UDS Completo em Streaming (`0000..FFFF`)** para serviços `0x22`, `0x2F` (passivo) e `0x31` (passivo) em blocos de 32 DIDs com progresso ao vivo, botão **`PARAR`** e resultado completo salvo em `http://192.168.4.1/scanlog`.
  - Leitor **UDS `0x22` manual** (informando `TX` e `DID` em hexadecimal direto no navegador).
  - Scan de módulos físicos (`0x700`–`0x7E7`) com máscara de resposta estrita (`+8` para ECU/TCU `0x7E0..0x7E7` e `+0x6A` para módulos `0x701..0x7DE`), `TesterPresent (0x3E 00)` e leitura de Part Number (`0x22 F1 87`) — 9 módulos físicos mapeados no Polo 2020.
  - Leitura real de DTCs armazenados (Modo `03`), pendentes (Modo `07`) e permanentes (Modo `0A`), com opção de leitura periódica; limpeza de DTCs/MIL (Modo `04` com dupla confirmação).
  - Leitura de VIN, Calibration ID e ECU Name via ISO-TP (Modo `09`) e **Sniffer CAN passivo** de 2 segundos.
- **Controle de Atuadores UDS `0x2F` & Modo Apresentação (`SHOW / CTRL`):**
  - Coreografia executada localmente no ESP32 (independente da latência do Wi-Fi) nos padrões `SEQUENCIAL` (com status ao vivo por passo em inspeções `>= 800 ms`), `VAI E VOLTA`, `ALTERNADO`, `STROBO DUPLO` e `TODOS PULSANDO`.
  - Suporte a múltiplos canais/payloads por DID na mesma sequência (ex.: `0948` **Setas** com `01 00 00 00` Esq, `01 01 00 00` Dir e `01 02 00 00` Pisca-Alerta), presets prontos e mapa salvo em `localStorage`.
  - **Travas de segurança estritas:** whitelist exclusiva para BCM (`0x70E`) e Painel (`0x714`) com **Airbag (`0x715`) bloqueado**; exige `0 km/h` na entrada e a cada `300 ms`; limite máximo de `2 min`; `ReturnControlToECU (0x00)` garantido em parada manual, desconexão WebSocket, movimento ou OTA; bloqueio de padrões `0xFF` que reiniciam o Painel `0x714`.
  - **Atuadores validados na BCM `2QW937089A` (`EV_BCMA0`) do Polo 1.0 MPI:** Setas Esq/Dir/Pisca-Alerta (`0948`), Luz de Freio (`094D`), Luz Interna (`0957`), Iluminação de Botões (`0969`), LED Pisca-Alerta (`0940`), LED Trava (`0976`), LED Alarme (`8015`), Porta-Malas (`0942`), Buzina (`0966`), Desembaçador Traseiro (`095C`) e Limpador Dianteiro (`0965`/`0967`). *(Observação: na versão MPI com chave de farol física manual sem posição `AUTO`, faróis baixo/alto e lanterna não possuem saída cabeada pela BCM via `0x2F`.)*
- **OTA Wi-Fi (`/update`) e Console Debug (`/debug`):**
  - Atualização de firmware pela rede `Polo_Telemetry` em `http://192.168.4.1/update` ou via `curl` (com **trava de `0 km/h`** antes de gravar).
  - *Ring buffer* de logs acessível em `http://192.168.4.1/debug` ou ao vivo pelo botão **`CONSOLE DEBUG`**.
- **Dashboard Web Embarcado (`PROGMEM`):** Interface HTML5/Canvas em ES5 puro, otimizada para **iPad Mini 1ª geração (Safari iOS 9.3.5, `1024×768`)** (abaixo da barra de status do iOS e com caixa de marchas calibrada para os 8 slots), com 8 mostradores personalizáveis e abas `0-100 / REC`, `DIAGNOST.` e `SHOW / CTRL`.
- **Log CSV Completo no Navegador (`LOG FULL`):** Grava a telemetria a **~29–30 Hz** diretamente na memória do navegador (RPM, velocidade calibrada, velocidade OBD, marcha, força G, trip, `esp_ms`, `can_seq` + todos os PIDs suportados em camadas no modo `LOG FULL`, ou apenas os slots ativos), zerando estado de simulação ao conectar para evitar vazamentos e exportando o `.csv` com **zero desgaste na Flash do ESP32**.

---

## Hardware e Esquema de Ligação

- **Veículo Alvo:** Volkswagen Polo 1.0 MPI 2020 (pneus `205/50R17`, CAN `500 kbps`)
- **Microcontrolador suportado:**
  - **ESP32-C3 Super Mini** (ambiente `esp32-c3-devkitc-02`)
  - **ESP32 DevKit V1** (ambiente `esp32dev`)
- **Transceptor CAN:** Módulo **SN65HVD230** (`3.3V`)
- **Interface Veicular:** Conector OBD-II macho 16 pinos

> **Atenção:** No barramento CAN **não se cruza TX com RX** — ligue `CTX` no pino `CAN_TX` e `CRX` no pino `CAN_RX`.

### Ligação no ESP32-C3 Super Mini (`esp32-c3-devkitc-02`)

| SN65HVD230 | ESP32-C3 Super Mini | Porta OBD-II (16 Pinos) |
| :--- | :--- | :--- |
| **`CTX`** | **`GPIO 7`** (`CAN_TX_PIN`) | — |
| **`CRX`** | **`GPIO 6`** (`CAN_RX_PIN`) | — |
| **`3V3`** | **`3V3`** | — |
| **`GND`** | **`GND`** | **Pino 4 ou 5** (GND) |
| **`CANH`** | — | **Pino 6** (CAN High) |
| **`CANL`** | — | **Pino 14** (CAN Low) |

*(No ESP32-C3, os pinos `GPIO12`–`GPIO17` são ligados à Flash SPI interna e não devem ser usados para CAN.)*

### Ligação no ESP32 DevKit V1 (`esp32dev`)

| SN65HVD230 | ESP32 DevKit V1 | Porta OBD-II (16 Pinos) |
| :--- | :--- | :--- |
| **`CTX`** | **`GPIO 17`** (`CAN_TX_PIN`) | — |
| **`CRX`** | **`GPIO 16`** (`CAN_RX_PIN`) | — |
| **`3V3`** | **`3V3`** | — |
| **`GND`** | **`GND`** | **Pino 4 ou 5** (GND) |
| **`CANH`** | — | **Pino 6** (CAN High) |
| **`CANL`** | — | **Pino 14** (CAN Low) |

### Alimentação no Veículo (12V da porta OBD-II)

- Nunca ligue `12V` diretamente nos pinos `5V` ou `3V3` do ESP32.
- **Opção 1 (Buck 12V → 5V):** ligue na entrada `5V` do ESP32 (o regulador LDO da placa reduzirá para `3.3V`, o que gera aquecimento normal na placa).
- **Opção 2 (Buck 12V → 3.3V regulado):** ligue diretamente no pino `3V3` do ESP32 e do SN65HVD230 com `GND` em comum (evita o aquecimento do regulador linear da placa). **Nunca conecte o cabo USB no computador enquanto o buck estiver alimentando o pino `3V3`.**

---

## Estrutura do Repositório

```text
├── include/
│   └── README
├── src/
│   ├── main.cpp            # Firmware principal (TWAI, ISO-TP Multi-Frame, UDS 0x22/0x2F, OTA, Debug, FreeRTOS, WS/HTTP)
│   └── dashboard_html.h    # Interface web embarcada em PROGMEM (HTML/CSS/JS ES5 Canvas)
├── lib/                    # Bibliotecas complementares
├── NOTES.md                # Notas técnicas de engenharia reversa, mapeamento CAN/UDS do Polo MPI e roadmap
├── platformio.ini          # Ambientes PlatformIO (esp32dev e esp32-c3-devkitc-02)
└── .gitignore              # Arquivos e pastas ignorados no versionamento
```

---

## Compilação e Gravação

Este projeto utiliza **PlatformIO** (VS Code ou CLI) com as dependências `links2004/WebSockets@^2.7.3` e `bblanchon/ArduinoJson@^7.4.3`.

1. Clone o repositório:
   ```bash
   git clone https://github.com/JaoBatatas/esp32-can-telemetry.git
   cd esp32-can-telemetry
   ```

2. Compile e grave de acordo com a sua placa:
   - **ESP32-C3 Super Mini:**
     ```bash
     pio run -e esp32-c3-devkitc-02 -t upload
     ```
     *(Se entrou em modo de gravação segurando o botão `BOOT`, aperte `RST` ou reconecte o cabo USB ao final do upload para iniciar o firmware.)*
   - **ESP32 DevKit V1:**
     ```bash
     pio run -e esp32dev -t upload
     ```
   - **Atualização OTA via Wi-Fi (com o veículo parado a `0 km/h`, conectado à rede `Polo_Telemetry`):**
     ```bash
     pio run -e esp32-c3-devkitc-02
     curl -F "update=@.pio/build/esp32-c3-devkitc-02/firmware.bin" http://192.168.4.1/update
     ```
     *(Também é possível enviar o `.bin` pelo navegador em `http://192.168.4.1/update`.)*

---

## Como Usar

1. Conecte o conjunto à tomada OBD-II do carro com a ignição ligada.
2. No iPad, celular ou notebook, conecte-se ao Wi-Fi criado pelo ESP32:
   - **SSID:** `Polo_Telemetry`
   - **Senha:** `esp32euteamo`
3. Abra o navegador em:
   ```text
   http://192.168.4.1/
   ```
4. Na primeira conexão ao carro, abra **`DIAGNOST.`** e execute **`PIDs MODO 01 (rapido)`** e **`PIDs ESTENDIDOS (UDS 22)`** para descobrir tudo o que os módulos do seu veículo respondem.
5. Use **`EDITAR`** para escolher os 8 mostradores da tela principal, **`0-100 / REC`** para acompanhar o cronômetro de arrancada e os recordes permanentes salvos na placa, **`LOG FULL` / `LOG CSV`** para gravar telemetria completa em `.csv` direto no navegador, e **`SHOW / CTRL`** (somente com carro parado a `0 km/h`) para testar atuadores `0x2F` e rodar coreografias no Modo Apresentação.

---

## Licença

Projeto desenvolvido para fins educacionais e de pesquisa em engenharia automotiva e sistemas embarcados.
