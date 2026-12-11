# Anotações Técnicas e Roadmap — Polo Telemetry (MQB-A0)

> Documento vivo com o levantamento real feito no veículo, restrições do hardware alvo e plano de evolução do projeto.

---

## 1. Perfil do Veículo e Contexto dos Testes (2026-12-11)

- **Veículo:** Volkswagen Polo 1.0 MPI 2020 (câmbio manual **MQ200** 5M, pneus **205/50R17**, fator de calibração de velocidade `1.0246` sobre `185/65R15`).
- **VIN:** `9BWAG5BZ6LP011188`
- **ECU Motor:** `04C906020EF` (Cal. ID `508`, `ECM-EngineControl`)

### Contexto das capturas iniciais
- **Prints de diagnóstico (`screenshots/`):** tirados via celular Android com **ignição ligada e motor desligado** (`12,39 V` na bateria, MAP `100 kPa`, arrefecimento `60 °C`).
- **Log CSV (`logs/polo_telemetry_20261211_144702.csv`):** gravado via celular Android com **motor ligado** (`514` amostras em `17,59 s`, ~`29,2 Hz` no navegador; marcha lenta e acelerada parado até `2538 RPM`, tensão `13,62–13,71 V`, água `58 → 60 °C`, etanol `100%`, combustível `71%`).

### Módulos físicos reais identificados (MQB-A0)

| TX (Req) | RX (Resp) | Módulo | Part Number | Observações |
| :--- | :--- | :--- | :--- | :--- |
| `0x7E0` | `0x7E8` | **Motor (ECU)** | `04C906020EF` | OBD-II Modo 01 + UDS `0x22` |
| `0x70E` | `0x778` | **BCM / Central Elétrica** | `2QW937089A` | **Alvo principal** para luzes, setas, travas e *Modo Apresentação* |
| `0x710` | `0x77A` | **Gateway (J533)** | `2QW909901B` | Isola o barramento Powertrain da porta OBD-II |
| `0x712` | `0x77C` | **Direção Elétrica** | `2Q1909144J` | Ângulo e torque de esterçamento |
| `0x713` | `0x77D` | **ABS / ESC** | `2Q0614517AE` | Velocidade das 4 rodas, pressão de freio |
| `0x714` | `0x77E` | **Painel / Cluster** | `6EA920740C` | Odômetro (`2203`), litros/nível, varredura de ponteiros/luzes |
| `0x715` | `0x77F` | **Airbag** | `2QB959655B` | **SOMENTE LEITURA — nunca acionar atuadores** |
| `0x746` | `0x7B0` | **Ar-Condicionado** | `6EA820045A` | Temperaturas e estados de climatização |
| `0x773` | `0x7DD` | **Multimídia** | `5G0035150C` | Infoentretenimento |

*(Os IDs `0x700`–`0x708` que apareceram no print são falsos positivos causados pelo broadcast funcional em `0x700` no scan atual.)*

### Barramento CAN, PIDs e Capacidade Real
- **Isolamento pelo Gateway J533:** o sniffer passivo de 2s capturou apenas `0x17F0001` (gerenciamento de rede). Não há tráfego passivo de sensores na porta OBD-II; toda leitura e comando dependem de **request/response** OBD-II ou UDS.
- **Capacidade real observada:** ~`16–19 Hz` na `taskCAN` com 5 PIDs rápidos ativos (~`95–100` requisições/s na ECU, ~`10 ms` por PID).
- **OBD-II Modo 01:** `38` PIDs reais suportados (`40` retornados menos as máscaras `0x20` e `0x40`), sendo ~`28` dinâmicos/úteis (RPM, velocidade, carga, MAP, borboleta/pedais, avanço, STFT/LTFT, sondas O2 B1S1/B1S2, lambda, temp. catalisador, água, admissão, externa, bateria, combustível, etanol, etc.) e ~`10` praticamente estáticos. Marcha real (`0xA4`) não é suportada (mantém estimativa pela relação MQ200 + `205/50R17`).
- **UDS `0x22` (testado com motor desligado):**
  - `0x714 [2203]` respondeu o odômetro real do painel (`100815 km`).
  - `0x7E0 [F442]`, `[F405]` e `[F40B]` duplicam PIDs do Modo 01 (`42`, `05`, `0B`).
  - `0x7E0 [11BE]` (`FF E1`) e `0x714 [202F]` (`FF`) retornaram valores sentinela — o 1.0 MPI não possui sensor físico de temperatura de óleo.
  - **Pendência de teste:** retestar módulos (ECU, ABS `0x713`, Direção `0x712`, BCM `0x70E`, Ar-Condicionado `0x746`) com o **motor ligado**, pois alguns DIDs/serviços só respondem ou atualizam valores fora de repouso com o motor em funcionamento.

---

## 2. Dispositivo Principal: iPad Mini 1ª Geração

Embora os testes iniciais tenham sido capturados em um celular Android, o **dispositivo de visualização principal no carro é um iPad Mini de 1ª geração**.

### Restrições e cuidados obrigatórios
- **Navegador e Sistema:** Safari iOS `9.3.5`, `512 MB` de RAM total, tela `1024×768` (proporção `4:3`).
- **JavaScript ES5 estrito:** todo código em `src/dashboard_html.h` deve permanecer compatível com ES5 (`var`, `function()`, sem `let`/`const`, arrow functions, template literals, `Promise`, `fetch`, `Object.assign`, CSS Grid ou APIs modernas).
- **Memória do Log CSV:** gravar 30+ colunas a 30 Hz diretamente em arrays JS no Safari do iPad Mini 1 pode pressionar os `512 MB` de RAM em viagens longas.
  - Controlar a taxa efetiva de gravação (gravar apenas quando houver nova leitura da CAN em vez de duplicar pacotes de 30 Hz, ou aplicar *downsampling* configurável).
  - Manter o painel de exportação em texto (`#logPanel`) como fallback caso `a.download` / `Blob` não funcione no Safari iOS 9.
  - Avaliar no futuro gravação direta no ESP32 (LittleFS ou módulo microSD) com download posterior via HTTP.
- **Interface e Desempenho:** manter o Canvas 2D leve (`< 10 ms/frame`), com alvos de toque grandes e layout limpo para `1024×768`.

---

## 3. Correções Técnicas Mapeadas (Backlog Imediato)

1. **[FEITO no Lote 1 + Lote 2] Corrigir falsos positivos no scan de módulos (`scanPhysicalModules` em `src/main.cpp`):**
   - Varre `0x7E0..0x7E7` exigindo `respId == modId + 8`, e depois `0x701..0x7DE` exigindo `respId == modId + 0x6A` (evita também que `0x703` capture `0x7E8` da ECU).
2. **[FEITO no Lote 1] Filtrar PIDs de bitmap no scan Modo 01 (`scanSupportedPidsMode01`):**
   - Ignora o bit 31 (`0x20`, `0x40`, `0x60`, ...) da lista de PIDs suportados (38 PIDs reais validados).
3. **[FEITO no Lote 1] Tratar valores sentinela na decodificação UDS (`decodeUdsPIDValid`):**
   - Rejeita `0xFFE1`/`0x0000` em `0x7E0 [11BE]` e `0xFF` em `0x714 [202F]`, exibindo `[SENTINELA / AUSENTE]` no scan UDS sem poluir os slots.
4. **[FEITO no Lote 1 + Lote 2] Timestamp do ESP32, desduplicação e limpeza de simulação no CSV:**
   - Frame binário `0xAA` envia `espMs` (`0xFE`) e `canSeq` (`0xFF`); `LOG FULL` validado com `44` colunas, `0` duplicatas e `13,70 Hz` em single-PID.
   - No Lote 2: `D = {}` ao abrir o WebSocket (evita vazar `48210`/`14.40`/`86` da simulação nas primeiras linhas) e filtra espelhos UDS redundantes (`B3`, `B7`, `B8`).
5. **[FEITO no Lote 2 + Lote 3] Layout no iPad Mini 1 (`layout_ipad.jpeg`):**
   - Botões do topo e barra de alerta movidos para `top:26px` (abaixo da barra de status de 20px do iOS 9); gauges reposicionados em `topPad`/`gearPad`.
   - Lote 3: caixa de marchas estreitada (`w:0.265`, `x:0.715`) para afastar ~66 px do velocímetro e alinhar à direita com os 8 slots.

---

## 4. Roadmap de Evolução do Projeto

### Fase 1 — Log Completo em Camadas (Tiers) + Otimização CAN
- **[FEITO no Lote 1 + Lote 2] Modo "Log Completo" (`LOG FULL`) + Multi-PID OBD-II:**
  - **Validado no carro (`logs/polo_full_20261211_171320.csv`):** Multi-PID elevou a gravação real para **`29,17 Hz`** com **`40` colunas**, **`0` duplicatas**, `esp_ms` mediano de `39 ms` e zero vazamento de simulação.
  - Também disponíveis **OTA HTTP (`/update`)** travado em `0 km/h` e **Console de Debug Wi-Fi (`/debug` + `CONSOLE DEBUG`)**.

### Fase 2 — Leitura Completa dos Módulos MQB-A0 (UDS `0x22`)
- **[FEITO no Lote 1..3] Scanner Passivo Completo em Streaming (`0000..FFFF`) + `/scanlog`:**
  - Achados já confirmados em `0x22`: `0x714` Painel (`2200..22FF`, 48+ DIDs), `0x713` ABS (`1003`, `1008`), `0x712` Direção (`1000`, `1003`, `1004`), `0x70E` BCM (`0102`, `0103`, `24A6`, `2B16`).
  - Lote 3 removeu o limite de 256 DIDs: varre qualquer faixa até `0000..FFFF` em blocos de 32 DIDs com progresso ao vivo, botão **`PARAR`** e log completo em `/scanlog`.

### Fase 3 — Controle de Atuadores e "Modo Apresentação" (Light Show)
- **[VALIDADO NO CARRO — Lote 3] Mapeamento completo `0000..FFFF`:**
  - **BCM `0x70E` (`2QW937089A`) — 45 DIDs `0x2F` (`0x6F` OK):** `0358`, `0940`, `0941`, `0942`, `0946`, `0948`, `094A`, `094B`, `094C`, `094D`, `094E`, `094F`, `0950`, `0951`, `0953`, `0955`, `0957`, `095A`, `095B`, `095C`, `095D`, `0962`, `0963`, `0964`, `0965`, `0966`, `0967`, `0968`, `0969`, `096B`, `096C`, `096F`, `0971`, `0972`, `0974`, `0976`, `0977`, `097B`, `09A2`, `09AD`, `09AE`, `09FB`, `8015`, `80A5`, `80AE`/`80BD`.
  - **BCM `0x70E` — 12 RIDs `0x31` (`0x71` OK):** `0203`, `02EF`, `0317`, `0430`, `047D`/`046D`, `0485`, `0486`, `0492`, `04A8`, `04B5`/`04AA`, `04D2`/`04C0`, `C003`.
  - **Painel `0x714` (`6EA920740C`) — 7 DIDs `0x2F` (`NRC 0x24`):** `0144`, `0147`, `0148`, `024B`, `024C`, `024D`, `0348`.
  - **Painel `0x714` — 5 RIDs `0x31`:** `0203` (`NRC 0x12`), `02F1`/`02EF`, `0374`, `0375` (`0x71` OK), `043D` (`NRC 0x22`).
- **[VALIDADO NO CARRO — Lote 4] Controlador Seguro `0x2F` (`SHOW / CTRL`) + primeiros DIDs mapeados + diagnóstico `NRC 0x13`/`0x31`:**
  - Controlador com whitelist (`0x70E`/`0x714`), trava `0 km/h`, abort automático (`0x2F 00`), 5 padrões de coreografia no ESP32 e mapa/`Show` salvos em `localStorage`.
  - Confirmados e pré-mapeados no BCM `0x70E`: `0942` (**Porta Malas**, `pay=64`), `094D` (**Luz Freio**, `pay=64 00`), `0966` (**Buzina**, `pay=64`), `0971` (`pay=64`), `09FB` (`pay=64 00`).
  - Aceitaram tamanho <= 2B porém retornaram `NRC 0x31` nos padrões testados: `094C`, `094F`, `096C`, `096F`, `09A2`, `80BD`.
  - Demais ~35 DIDs do BCM `0x70E` e todos os 7 DIDs do Painel `0x714` retornaram `NRC 0x13` (*incorrectMessageLengthOrInvalidFormat*), indicando payloads >= 3 bytes (vários acima do limite de 7 bytes do *Single Frame* CAN).
- **[VALIDADO NO CARRO — Lote 5] Tamanhos `0x2F` mapeados + novos DIDs descobertos:**
  - `isoTpQuery()` Multi-Frame TX funcionou: maioria do BCM `0x70E` usa **4 bytes** (20 aceitaram `00 00 00 00`, 10 `NRC 0x31`, `0972` `NRC 0x22`, `80AE`/`80BD` sem resposta); 5 DIDs usam **2 bytes** (`094C`, `094F`, `096C`, `096F`, `09A2`); 3 DIDs usam **1 byte** (`0962`, `0963`, `0964`). Painel `0x714` usa **4 bytes** em todos os 7 DIDs.
  - Novos DIDs identificados no BCM `0x70E`: `0948` (**Seta esquerda frente e trás**), `0957` (**Luz Interna**), `0969` (**Luzes botões internos**), `0976` (**Luz botão travar portas**), `8015` (**Luz indicativa alarme ligado**), `0946` (aceitou `00 64 00 00`).
  - **CUIDADO no Painel `0x714`:** `0148`, `024B`, `024C`, `024D` aceitaram `FF FF FF FF`, mas **reiniciam/desligam o painel** — bloqueados de padrões `0xFF` no `AUTO` e pulados nas sondas automáticas.
- **[VALIDADO NO CARRO — Lote 6] Canal múltiplo no `0948` (Setas Esq+Dir) + `0940`/`095C` + confirmação dos `NRC 0x31`:**
  - **`0948` decifrado:** byte 0 controla duração/modo e byte 1 seleciona o lado — `01 00 00 00` = **Seta Esquerda (F+T)** contínua (`00 00 00 00` pisca 1x), `01 01 00 00` = **Seta Direita (F+T)** contínua (`00 01 00 00` pisca 1x), `00 64 00 00` = `NRC 0x31`.
  - Confirmados no BCM `0x70E`: `0940` (**LED botão pisca-alerta**, `64 00 00 00`) e `095C` (**Relé acionando**, `64 00 00 00`).
  - Todos os 17 DIDs `NRC 0x31` do BCM mantiveram `NRC 0x31` em todas as variações (opcionais não codificados/não equipados no Polo 1.0 MPI); os 4 DIDs de reset do Painel `0x714` retornaram `NRC 0x31` propositalmente após o bloqueio de `0xFF`.
- **[VALIDADO NO CARRO — Lote 7] `PRESET: SETAS + FREIO` + Pisca-Alerta `01 02 00 00` + Desembaçador Traseiro `095C`:**
  - `PRESET: SETAS + FREIO` validado no carro; `0957` (Luz Interna) piscava rápido com `00 00 00 00` e fica **acesa contínua** com `64 00 00 00` / `01 00 00 00`.
  - **`0948` canal 2 (`01 02 00 00`):** confirmado como **Pisca-Alerta (liga os dois lados simultaneamente)**.
  - **`095C`** identificado como **Desembaçador Traseiro** (relé).
  - **`0972`** manteve `NRC 0x22` mesmo com motor ligado; 14 DIDs 4B sem rótulo + `0971` + `09FB` não responderam visualmente em `AUTO` (motor ligado).
- **[VALIDADO NO CARRO — Lote 8] Perfilador `PERFIL 4B` revelou 3 famílias nos DIDs do BCM `0x70E`:**
  - **5 gêmeos multi-canal de `0948` (Setas)** (`B0:OK/OK`, `B1:OK/31`, `B2/B3/64x4/FFx4:31`): **`0950`**, **`0951`**, **`0953`**, **`0965`**, **`0967`**.
  - **2 especiais com `B1`/`B3`:** **`80A5`** (`B0:OK`, `B1:OK/31`, **`B3:OK/OK`**) e **`0946`** (`B0:31/31`, `B1:OK/OK`).
  - **6 gêmeos de `0957` (Luz Interna)** (`B0:OK/OK`, `B1..B3:31`, **`FFx4:OK`**): **`0941`**, **`095A`**, **`095D`**, **`097B`**, **`09AD`**, **`09AE`** (plus `0358`, `0971` 1B, `09FB` 2B).
- **[VALIDADO NO CARRO — Lote 9] `MAPA CANAIS B1` + Limpadores identificados (`0965`/`0967`):**
  - Todos os 7 multi-canal aceitam `B0` em `[01,02,03,64,7F,FF]`: **`0948, 0950, 0951, 0953, 0965, 80A5`** aceitam `B1=[00,01,02]` (3 canais) e **`0967`** aceita `B1=[00,01,02,03,04]` (5 canais). **`0946`** (`B0=00`) aceita `B1=[01,02,32,64,C8,FF]`.
  - **`0965`** e **`0967`** identificados como **Limpador da Frente** (excluídos das caças de farol para não riscar vidro seco).
  - Passos de `0950/0951/0953/0946/80A5` com `B1=00/01` e `09FB` não acenderam a frente do carro.
- **[VALIDADO NO CARRO — Lote 10] Sonda `0x27` / ODX + Mapa Final de Atuadores `0x2F` no Polo 1.0 MPI:**
  - Adicionado `perform27SeedProbe()` (`SONDAR 0x27 + ODX (SEG.)`) em [src/main.cpp](src/main.cpp) e atualizado **`CACAR FAROIS #2 (16)`** em [src/dashboard_html.h](src/dashboard_html.h).
  - Resposta ODX da BCM `0x70E` (`2QW937089A`): **`F19E: EV_BCMA0`**, **`F1A2: 104001`**, `27 03 -> 67 03 9A EB BA 6A` (seed dinâmico `SA2`), `27 01/05/09 -> NRC 0x12`, `27 11 -> NRC 0x7E`.
  - **Conclusão sobre os faróis:** com a chave física manual (sem posição `AUTO`), farol baixo, farol alto e lanterna passam pelo interruptor físico — não existem saídas `Leuchte` cabeadas pela BCM Standard `2QW937089A` para acionamento via `0x2F` (embora DIDs como `0950/0951/0953/80A5` respondam `0x6F` no firmware compartilhado `EV_BCMA0`).
  - **Atuadores `0x2F` 100% funcionais via CAN no Polo 1.0 MPI (`0x70E`):**
    - **Setas e Emergência (`0948`):** Seta Esq F+T (`01 00 00 00`), Seta Dir F+T (`01 01 00 00`), Pisca-Alerta Ambas (`01 02 00 00`).
    - **Iluminação e Cabine:** Luz de Freio (`094D`, `64 00`), Luz Interna (`0957`, `64 00 00 00` contínua / `00 00 00 00` piscada), Iluminação Botões Internos (`0969`), LED Botão Pisca-Alerta (`0940`, `64 00 00 00`), LED Trava Portas (`0976`), LED Alarme (`8015`).
    - **Atuadores / Relés:** Porta-Malas (`0942`, `64`), Buzina (`0966`, `64`), Desembaçador Traseiro (`095C`, `64 00 00 00`), Limpador Dianteiro (`0965`/`0967`).
  - **Próximos passos acordados:**
    1. Polimento final do Light Show e painel de Controle Rápido (limpar botões de sonda temporários, atalhos seguros e coreografias prontas).
    2. Fase 2 — decodificação e integração dos sensores UDS `0x22` dos demais módulos (`0x714` Painel, `0x713` ABS, `0x712` Direção, `0x746` Ar-Condicionado, `0x710` Gateway).
- **Sequenciador de Apresentação:**
  - Rodar a coreografia/temporização no ESP32 (independente de latência do Wi-Fi), com rotinas pré-programadas (ex.: sequência de setas/luzes em ordem, boas-vindas) e acionamento simples pelo dashboard no iPad Mini 1.
- **Travas de segurança obrigatórias (inalienáveis):**
  1. **Bloqueio por movimento:** só permitir iniciar ou manter qualquer comando `0x2F` com **velocidade == 0 km/h** (idealmente também verificar freio/estacionado ou motor desligado conforme o teste).
  2. **Abort automático:** monitoramento contínuo durante o show — se `speed > 0` ou o WebSocket desconectar (ou por botão de emergência **"PARAR TUDO"**), enviar imediatamente `0x2F ... 0x00` (*ReturnControlToECU*) para todos os DIDs ativos e encerrar a sessão.
  3. **Módulos proibidos:** nunca enviar `0x2F` ou comandos de atuação para o **Airbag (`0x715`)** e nunca gravar *coding*/adaptação/EEPROM (`0x2E`/`0x31`) sem fluxo dedicado e confirmação explícita.
