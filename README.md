# ESP32 CAN Bus & OBD-II Telemetry Dashboard

Sistema de telemetria automotiva em tempo real e diagnóstico OBD-II desenvolvido em **C++** com **ESP32** e **PlatformIO**. O projeto realiza a aquisição direta de dados via barramento CAN veicular através da porta OBD-II, decodifica os parâmetros de telemetria e transmite os dados sem fio via WebSockets de baixa latência para um dashboard interativo (executado em um iPad conectado ao Access Point do ESP32).

> **Validação em Veículo Real:** Testado e validado em um **Volkswagen Polo MPI 2020**, realizando a leitura fluida de parâmetros SAE J1979 via barramento CAN a 500 kbps (11 bits / 29 bits).

---

## 🚀 Principais Funcionalidades

- **Aquisição de Telemetria em Tempo Real:** Leitura direta de parâmetros via SAE J1979 Modo 01 (RPM, velocidade, temperatura do motor, pressão no coletor MAP, sonda lambda, avanço de ignição, posição do acelerador/TPS, tensão da bateria, nível de combustível, etc.).
- **Arquitetura Dual-Core (FreeRTOS):**
  - **Core 1 (`taskCAN`):** Dedicado à aquisição, envio de requests e decodificação contínua dos frames TWAI/CAN Bus com prioridade de tempo real.
  - **Core 0 (`taskNetwork`):** Gerenciamento do Access Point Wi-Fi, servidor HTTP (porta 80) e servidor WebSocket (porta 81).
- **Protocolo Binário Otimizado:** Transmissão empacotada com byte de sincronismo `0xAA` e double buffering sem locks (*lock-free*), garantindo taxa de atualização suave (30+ FPS) sem engasgos no microcontrolador.
- **Diagnóstico On-Board (OBD-II):**
  - Descoberta dinâmica de PIDs suportados através de máscaras de bits (*bitmask scanning*).
  - Consulta de códigos de falha armazenados e pendentes (Modo 03 e Modo 07).
  - Limpeza de códigos de falha e reset da luz de anomalia MIL (Modo 04).
  - Remontagem multi-frame de pacotes ISO-TP (ISO 15765-2) para leitura do chassi/VIN (Modo 09 PID 02).
- **Dashboard Web Embarcado (PROGMEM):** Interface completa em HTML5/Canvas servida diretamente pelo ESP32 via HTTP, com suporte a telas sensíveis ao toque (iPad / tablet / smartphone) e slots personalizáveis pelo usuário.

---

## 🛠️ Hardware Utilizado

- **Veículo de Teste:** Volkswagen Polo MPI 2020 (CAN 500 kbps)
- **Microcontrolador:** ESP32 DevKit V1 (ESP-WROOM-32)
- **Transceptor CAN:** Módulo SN65HVD230 (alimentação 3.3V, tolerante a 5V na linha de sinal)
- **Interface Veicular:** Cabo adaptador OBD-II macho 16 pinos para montagem
- **Display / Interface:** iPad Mini (1ª Geração) conectado via navegador Web ao Wi-Fi AP do ESP32

### Esquema de Ligação (ESP32 <-> SN65HVD230 <-> OBD-II)

| SN65HVD230 | ESP32 GPIO | Porta OBD-II (16 Pinos) |
| :--- | :--- | :--- |
| **3V3** | 3V3 | — |
| **GND** | GND | Pino 4 ou 5 (Chassi/Sinal GND) |
| **CTX** | GPIO 17 (CAN TX) | — |
| **CRX** | GPIO 16 (CAN RX) | — |
| **CANH** | — | **Pino 6** (CAN High - ISO 15765-4) |
| **CANL** | — | **Pino 14** (CAN Low - ISO 15765-4) |

---

## 💻 Estrutura do Repositório

```text
├── include/
│   └── README
├── src/
│   ├── main.cpp            # Firmware principal (TWAI, FreeRTOS tasks, WebSocket, OBD decoder)
│   └── dashboard_html.h    # Interface web do dashboard em PROGMEM (HTML/CSS/JS Canvas)
├── lib/                    # Bibliotecas complementares
├── platformio.ini          # Configurações de build e dependências PlatformIO
└── .gitignore              # Arquivos e pastas ignorados no versionamento
```

---

## ⚙️ Compilação e Gravação

Este projeto utiliza o ecossistema **PlatformIO** (extensão recomendada para VS Code ou CLI).

1. Clone o repositório:
   ```bash
   git clone https://github.com/JaoBatatas/esp32-can-telemetry.git
   cd esp32-can-telemetry
   ```
2. Instale as dependências via PlatformIO (configuradas no `platformio.ini`):
   - `WebSockets` (por Markus Sattler / Links2004)
   - `ArduinoJson` (v7 por Benoit Blanchon)
3. Conecte o ESP32 à porta USB e faça o build/upload:
   ```bash
   pio run --target upload
   ```

---

## 📱 Como Usar

1. Conecte o cabo OBD-II na tomada de diagnóstico do veículo com a ignição ligada.
2. No iPad ou celular, conecte-se à rede Wi-Fi criada pelo ESP32:
   - **SSID:** `Polo_Telemetry`
   - **Senha:** *(definida no código firmware)*
3. Abra o navegador web e acesse:
   ```text
   http://192.168.4.1/
   ```
4. O dashboard inicializará automaticamente recebendo as leituras em tempo real. Toque em **EDITAR** para configurar os mostradores ou **DIAGNOST.** para rodar varreduras de códigos de falha e VIN.

---

## ⚖️ Licença

Projeto desenvolvido para fins educacionais e de pesquisa em engenharia automotiva e sistemas embarcados.