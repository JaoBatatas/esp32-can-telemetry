// ============================================================
// Polo Telemetry - ESP32 <-> CAN Bus <-> WebSocket
// (arquivo entregue como .txt -- renomeie para main.cpp no seu projeto)
// ------------------------------------------------------------
// NOVIDADES desta versao:
//   - Pinos CAN trocados para GPIO16 (RX) / GPIO17 (TX) -- adjacentes
//     na maioria das placas DevKit e sem funcao de strapping (o par
//     GPIO2/GPIO0 que ficava no meio do 2/4 anterior e' strapping pin,
//     GPIO16/17 e' o par que a Espressif reserva p/ UART2, mais seguro).
//   - Comando {"cmd":"rescan","deep":true|false} -- descobre os PIDs
//     Modo 01 suportados via bitmask (rapido, poucos requests), e no
//     modo "deep" tambem varre modulos fisicos e le o VIN completo
//     (agora com remontagem ISO-TP de verdade, a versao anterior so
//     detectava o inicio e nao remontava os frames seguintes).
//   - PID 0xA4 (Transmission Actual Gear) testado no rescan -- quando
//     o veiculo suporta, o dashboard usa a marcha real; quando nao
//     (a maioria dos carros, manuais e boa parte dos automaticos mais
//     antigos), continua caindo na estimativa por RPM/velocidade.
//   - Nomes de modulo especificos da VW foram removidos do scan fisico
//     -- agora reporta so os IDs de request/resposta, generico p/
//     qualquer marca.
//
// Dependencias (Library Manager do Arduino IDE):
//   - "WebSockets" de Links2004 (Markus Sattler)
//   - "ArduinoJson" (Benoit Blanchon)
//
// Protocolo:
//   Comando iPad -> ESP32 (texto, raro):
//     {"cmd":"set","pids":["0C","0D","05","0F","11","2F","42","0B"]}
//     {"cmd":"rescan","deep":false}   -- so bitmask de PIDs (rapido)
//     {"cmd":"rescan","deep":true}    -- + modulos fisicos + VIN
//
//   Telemetria ESP32 -> iPad (binario, todo ciclo):
//     byte 0: 0xAA (sync) | byte 1: N | por parametro (5 bytes):
//     [PID (1 byte)][valor float32 LE (4 bytes)]
//
//   Resultado do rescan ESP32 -> iPad (texto/JSON, raro):
//     {"type":"rescanResult","supportedPids":["01","04",...],
//      "hasRealGear":false,"vin":"...","modules":[{"req":"0x700","resp":"0x7E8"}]}
// ============================================================

#include <Arduino.h>
#include "driver/twai.h"
#include <WiFi.h>
#include "esp_wifi.h"
#include <WebServer.h>
#include <WebSocketsServer.h>
#include <ArduinoJson.h>
#include "dashboard_html.h"  // HTML do dashboard embutido (gerado a partir de dashboard.html)

// ---------------- Pinos CAN (SN65HVD230) ----------------
// GPIO16/17 -- adjacentes na maioria das DevKits, sem funcao de strapping.
// Confira a serigrafia da SUA placa antes de crimpar -- se nao forem
// vizinhos ai, qualquer par de GPIOs "normais" serve (evite 0,2,5,12,15
// que sao strapping pins, e 34-39 que sao so entrada).
#define CAN_RX_PIN GPIO_NUM_16
#define CAN_TX_PIN GPIO_NUM_17

// ---------------- WiFi AP ----------------
const char* AP_SSID = "Polo_Telemetry";
const char* AP_PASS = "esp32euteamo";

WebSocketsServer webSocket(81);
WebServer httpServer(80); // serve o dashboard.html embutido

// ============================================================
// Tabela de parametros (espelha o objeto PARAMS do dashboard.html)
// ============================================================
#define NUM_PARAMS 43
struct ParamDef { uint8_t pid; const char* name; };

ParamDef PARAM_TABLE[NUM_PARAMS] = {
  {0x01,"status"},   {0x03,"fuelSys"},    {0x04,"engineLoad"}, {0x05,"coolantTemp"},
  {0x06,"stft1"},    {0x07,"ltft1"},      {0x0B,"map"},        {0x0C,"rpm"},
  {0x0D,"speed"},    {0x0E,"timingAdv"},  {0x0F,"intakeTemp"}, {0x11,"throttlePos"},
  {0x13,"o2Present"},{0x14,"o2b1s1"},     {0x15,"o2b1s2"},     {0x1C,"obdStd"},
  {0x1F,"runTime"},  {0x20,"pids2140"},   {0x21,"milDist"},    {0x24,"lambdaB1S1"},
  {0x25,"lambdaB1S2"},{0x2E,"evapPurge"}, {0x2F,"fuelLevel"},  {0x30,"warmups"},
  {0x31,"distClear"},{0x33,"baro"},       {0x3C,"catTemp"},    {0x40,"pids4160"},
  {0x41,"statusDrive"},{0x42,"moduleV"},  {0x43,"absLoad"},    {0x44,"lambda"},
  {0x45,"relThrottle"},{0x46,"ambientTemp"},{0x47,"throttleB"},{0x49,"pedalD"},
  {0x4A,"pedalE"},   {0x4C,"cmdThrottle"},{0x4F,"maxVals"},    {0x50,"maxAirFlow"},
  {0x51,"fuelType"}, {0x52,"ethanol"},    {0xA4,"gearReal"}
};

int findParamIndexByPid(uint8_t pid){
  for (int i=0;i<NUM_PARAMS;i++) if (PARAM_TABLE[i].pid==pid) return i;
  return -1;
}

// Decodifica os bytes de payload (A, B, ...) conforme SAE J1979 / OBD-II.
// PIDs marcados "conferir" sao bitmask/tabela e foram simplificados.
float decodePID(uint8_t pid, uint8_t* d) {
  switch (pid) {
    case 0x01: return (float)(d[0] & 0x7F);
    case 0x03: return (float)d[0];
    case 0x04: return d[0]*100.0f/255.0f;
    case 0x05: return (float)(d[0]-40);
    case 0x06: return (d[0]-128)*100.0f/128.0f;
    case 0x07: return (d[0]-128)*100.0f/128.0f;
    case 0x0B: return (float)d[0];
    case 0x0C: return ((d[0]*256)+d[1])/4.0f;
    case 0x0D: return (float)d[0];
    case 0x0E: return d[0]/2.0f - 64;
    case 0x0F: return (float)(d[0]-40);
    case 0x11: return d[0]*100.0f/255.0f;
    case 0x13: return (float)d[0];
    case 0x14: return d[0]/200.0f;
    case 0x15: return d[0]/200.0f;
    case 0x1C: return (float)d[0];
    case 0x1F: return (float)((d[0]*256)+d[1]);
    case 0x20: return 0;
    case 0x21: return (float)((d[0]*256)+d[1]);
    // Razao lambda REAL medida (nao o alvo comandado) -- so existe se o
    // carro tiver sensores de O2 de banda larga (wideband). Formula:
    // ((A*256)+B)*2/65536 -- os bytes C,D (nao usados aqui) trariam a
    // tensao do sensor, se precisar dela no futuro.
    case 0x24: return ((d[0]*256)+d[1])*2.0f/65536.0f;
    case 0x25: return ((d[0]*256)+d[1])*2.0f/65536.0f;
    case 0x2E: return d[0]*100.0f/255.0f;
    case 0x2F: return d[0]*100.0f/255.0f;
    case 0x30: return (float)d[0];
    case 0x31: return (float)((d[0]*256)+d[1]);
    case 0x33: return (float)d[0];
    case 0x3C: return ((d[0]*256)+d[1])/10.0f - 40;
    case 0x40: return 0;
    case 0x41: return (float)d[0];
    case 0x42: return ((d[0]*256)+d[1])/1000.0f;
    case 0x43: return ((d[0]*256)+d[1])*100.0f/255.0f;
    case 0x44: return ((d[0]*256)+d[1])*2.0f/65536.0f;
    case 0x45: return d[0]*100.0f/255.0f;
    case 0x46: return (float)(d[0]-40);
    case 0x47: return d[0]*100.0f/255.0f;
    case 0x49: return d[0]*100.0f/255.0f;
    case 0x4A: return d[0]*100.0f/255.0f;
    case 0x4C: return d[0]*100.0f/255.0f;
    case 0x4F: return (float)d[0];
    case 0x50: return ((d[0]*256)+d[1])*0.1f;
    case 0x51: return (float)d[0];
    case 0x52: return d[0]*100.0f/255.0f;
    // PID mais recente da SAE, nem todo carro suporta. Reportado pela
    // maioria dos scanners como "marcha atual" quando o valor esta perto
    // de um numero inteiro -- confira contra a marcha real do seu carro
    // antes de confiar 100% nele.
    case 0xA4: return ((d[0]*256)+d[1])/1000.0f;
    default:   return 0;
  }
}

// ============================================================
// Lista de PIDs ativos -- double buffer
// ============================================================
#define MAX_ACTIVE 20
volatile int activeSel = 0;
uint8_t activePidsBuf[2][MAX_ACTIVE];
volatile int activeCountBuf[2] = {0,0};

void setActivePids(uint8_t* pids, int count) {
  int n = count > MAX_ACTIVE ? MAX_ACTIVE : count;
  int writeIdx = 1 - activeSel;
  for (int i=0;i<n;i++) activePidsBuf[writeIdx][i] = pids[i];
  activeCountBuf[writeIdx] = n;
  activeSel = writeIdx;
}
int getActivePids(uint8_t* out) {
  int idx = activeSel;
  int n = activeCountBuf[idx];
  memcpy(out, activePidsBuf[idx], n);
  return n;
}

// ============================================================
// Buffer de valores -- double buffer lock-free
// ============================================================
volatile int valueSel = 0;
float valueBuf[2][NUM_PARAMS];

float* getWriteValueBuf(){ return valueBuf[1-valueSel]; }
float* getReadValueBuf(){ return valueBuf[valueSel]; }
void publishValueBuf(){ valueSel = 1 - valueSel; }

// ============================================================
// Flags de rescan -- unico escritor (onWsEvent), unico leitor (taskCAN)
// ============================================================
volatile bool rescanRequested = false;
volatile bool rescanDeep = false;

// ============================================================
// CAN / OBD-II baixo nivel
// ============================================================
struct OBDResponse { uint32_t id; uint8_t len; uint8_t data[8]; };

bool initCAN() {
  twai_general_config_t g_config = TWAI_GENERAL_CONFIG_DEFAULT(CAN_TX_PIN, CAN_RX_PIN, TWAI_MODE_NORMAL);
  twai_timing_config_t t_config = TWAI_TIMING_CONFIG_500KBITS();
  twai_filter_config_t f_config = TWAI_FILTER_CONFIG_ACCEPT_ALL();
  if (twai_driver_install(&g_config, &t_config, &f_config) != ESP_OK) return false;
  if (twai_start() != ESP_OK) return false;
  return true;
}

bool sendCANFrame(uint32_t id, uint8_t *payload, uint8_t dlc) {
  twai_message_t msg;
  msg.identifier = id;
  msg.flags = TWAI_MSG_FLAG_NONE;
  msg.data_length_code = dlc;
  memcpy(msg.data, payload, dlc);
  return (twai_transmit(&msg, pdMS_TO_TICKS(20)) == ESP_OK);
}

bool waitForResponse(uint8_t expectedMode, uint8_t expectedPid, OBDResponse &resp, uint32_t timeoutMs = 20) {
  uint32_t start = millis();
  twai_message_t rx_msg;
  uint8_t expectedPositive = expectedMode + 0x40;
  while ((millis() - start) < timeoutMs) {
    if (twai_receive(&rx_msg, pdMS_TO_TICKS(4)) == ESP_OK) {
      if (rx_msg.data[1] == expectedPositive && rx_msg.data[2] == expectedPid) {
        resp.id = rx_msg.identifier;
        resp.len = rx_msg.data_length_code;
        memcpy(resp.data, rx_msg.data, 8);
        return true;
      }
      if (rx_msg.data[1] == 0x7F && rx_msg.data[2] == expectedMode) return false;
    }
  }
  return false;
}

// ============================================================
// RESCAN -- descoberta generica (qualquer marca/modelo)
// ============================================================
#define MAX_SUPPORTED 64
#define MAX_MODULES 24
struct ModuleInfo { uint32_t reqId; uint32_t respId; };

// Descobre PIDs suportados via bitmask (PID 0x00,0x20,0x40...) em vez
// de testar um por um -- poucos requests, resultado em bem menos tempo
// que a varredura por forca bruta original.
void scanSupportedPidsMode01(uint8_t* outPids, int* outCount, bool* hasGear) {
  int count = 0;
  bool gearFound = false;
  uint8_t payload[8] = {0x02,0x01,0x00,0x55,0x55,0x55,0x55,0x55};
  uint8_t bases[] = {0x00,0x20,0x40,0x60,0x80,0xA0,0xC0,0xE0};

  for (int b=0; b<8; b++) {
    uint8_t basePid = bases[b];
    payload[2] = basePid;
    sendCANFrame(0x7DF, payload, 8);

    OBDResponse resp;
    if (!waitForResponse(0x01, basePid, resp, 40)) break; // sem resposta = fim do suporte

    uint32_t mask = ((uint32_t)resp.data[3]<<24) | ((uint32_t)resp.data[4]<<16) |
                     ((uint32_t)resp.data[5]<<8)  |  (uint32_t)resp.data[6];

    for (int bit=0; bit<32; bit++) {
      if (mask & (0x80000000UL >> bit)) {
        uint8_t pid = basePid + bit + 1;
        if (count < MAX_SUPPORTED) outPids[count++] = pid;
        if (pid == 0xA4) gearFound = true;
      }
    }
    bool moreSupported = (mask & 0x00000001UL) != 0; // ultimo bit = ha proximo bloco
    if (!moreSupported) break;
    vTaskDelay(pdMS_TO_TICKS(1));
  }
  *outCount = count;
  *hasGear = gearFound;
}

// Descobre quais IDs fisicos respondem na faixa de diagnostico.
// Generico -- so reporta os IDs, sem chutar nome/marca do modulo.
void scanPhysicalModules(ModuleInfo* outModules, int* outCount) {
  int count = 0;
  uint8_t payload[8] = {0x02,0x01,0x00,0xAA,0xAA,0xAA,0xAA,0xAA};
  for (uint32_t modId = 0x700; modId <= 0x7E7 && count < MAX_MODULES; modId++) {
    sendCANFrame(modId, payload, 8);
    twai_message_t rx;
    uint32_t start = millis();
    while ((millis()-start) < 15) {
      if (twai_receive(&rx, pdMS_TO_TICKS(3)) == ESP_OK) {
        if (rx.data[1]==0x41 || rx.data[1]==0x7F) {
          outModules[count].reqId = modId;
          outModules[count].respId = rx.identifier;
          count++;
          break;
        }
      }
    }
  }
  *outCount = count;
}

// Le o VIN completo via Modo 09 PID 02, remontando os frames ISO-TP
// consecutivos (a versao anterior so detectava o inicio e nao fazia isso).
// Implementacao simplificada: assume 1 unico ECU respondendo e nao trata
// wait-frames (0x31) -- suficiente pra uma leitura pontual de VIN, nao e'
// uma pilha ISO 15765-2 completa.
bool queryVin(char* outVin) {
  uint8_t payload[8] = {0x02,0x09,0x02,0x00,0x00,0x00,0x00,0x00};
  sendCANFrame(0x7DF, payload, 8);

  twai_message_t rx;
  uint32_t start = millis();
  uint8_t raw[32]; int rawLen=0; int totalLen=-1;
  uint32_t respId = 0;

  while ((millis()-start) < 200) {
    if (twai_receive(&rx, pdMS_TO_TICKS(10)) == ESP_OK) {
      if ((rx.data[0] & 0xF0) == 0x10) {
        totalLen = ((rx.data[0] & 0x0F) << 8) | rx.data[1];
        respId = rx.identifier;
        for (int i=2;i<8 && rawLen<32;i++) raw[rawLen++] = rx.data[i];
        uint8_t fc[8] = {0x30,0x00,0x0A,0x00,0x00,0x00,0x00,0x00};
        sendCANFrame(respId - 8, fc, 8);
        break;
      }
    }
  }
  if (totalLen < 0) return false;

  uint8_t expectedSeq = 1;
  start = millis();
  while (rawLen < totalLen && (millis()-start) < 300) {
    if (twai_receive(&rx, pdMS_TO_TICKS(10)) == ESP_OK && rx.identifier == respId) {
      if ((rx.data[0] & 0xF0) == 0x20 && (rx.data[0] & 0x0F) == (expectedSeq & 0x0F)) {
        for (int i=1;i<8 && rawLen<32;i++) raw[rawLen++] = rx.data[i];
        expectedSeq++;
      }
    }
  }
  if (rawLen < totalLen) return false;

  int vinLen = totalLen - 2; // pula [modo+0x40][pid]
  if (vinLen > 17) vinLen = 17;
  for (int i=0;i<vinLen;i++) outVin[i] = (char) raw[2+i];
  outVin[vinLen] = 0;
  return true;
}

// Guarda o ultimo resultado pra Task CAN filtrar a selecao de PIDs contra
// o que o carro realmente suporta.
uint8_t lastSupportedPids[MAX_SUPPORTED];
int lastSupportedCount = 0;
bool lastHasRealGear = false;

void performRescan(bool deep) {
  bool hasGear=false;
  uint8_t supported[MAX_SUPPORTED]; int supportedCount=0;
  scanSupportedPidsMode01(supported, &supportedCount, &hasGear);

  static ModuleInfo modules[MAX_MODULES];
  int moduleCount=0;
  char vin[18]={0};
  bool vinOk=false;

  if (deep) {
    scanPhysicalModules(modules, &moduleCount);
    vinOk = queryVin(vin);
  }

  memcpy(lastSupportedPids, supported, supportedCount);
  lastSupportedCount = supportedCount;
  lastHasRealGear = hasGear;

  JsonDocument doc; // ArduinoJson v7: cresce dinamicamente, sem precisar de tamanho fixo
  doc["type"] = "rescanResult";
  doc["hasRealGear"] = hasGear;
  JsonArray pidsArr = doc["supportedPids"].to<JsonArray>();
  for (int i=0;i<supportedCount;i++) {
    char buf[3]; snprintf(buf,sizeof(buf),"%02X",supported[i]);
    pidsArr.add(String(buf));
  }
  if (deep) {
    doc["vin"] = vinOk ? String(vin) : String("indisponivel");
    JsonArray modArr = doc["modules"].to<JsonArray>();
    for (int i=0;i<moduleCount;i++) {
      JsonObject m = modArr.add<JsonObject>();
      char rq[8], rp[8];
      snprintf(rq,sizeof(rq),"0x%03X",modules[i].reqId);
      snprintf(rp,sizeof(rp),"0x%03X",modules[i].respId);
      m["req"]=rq; m["resp"]=rp;
    }
  }
  String out;
  serializeJson(doc, out);
  webSocket.broadcastTXT(out);

  // restaura a selecao anterior, filtrada pelo que o carro suporta de fato
  uint8_t prevActive[MAX_ACTIVE]; int prevCount = getActivePids(prevActive);
  uint8_t filtered[MAX_ACTIVE]; int filteredCount=0;
  for (int i=0;i<prevCount;i++) {
    for (int j=0;j<supportedCount;j++) {
      if (prevActive[i]==supported[j]) { filtered[filteredCount++]=prevActive[i]; break; }
    }
  }
  setActivePids(filtered, filteredCount);
}

// ============================================================
// Task CAN (core 1)
// ============================================================
void taskCAN(void* pv) {
  uint8_t payload[8] = {0x02, 0x01, 0x00, 0x55, 0x55, 0x55, 0x55, 0x55};
  uint8_t activePids[MAX_ACTIVE];

  for (;;) {
    if (rescanRequested) {
      bool deep = rescanDeep;
      rescanRequested = false;
      performRescan(deep);
      continue;
    }

    int count = getActivePids(activePids);
    if (count == 0) { vTaskDelay(pdMS_TO_TICKS(20)); continue; }

    float* writeBuf = getWriteValueBuf();
    for (int i=0;i<count;i++) {
      uint8_t pid = activePids[i];
      payload[2] = pid;
      sendCANFrame(0x7DF, payload, 8);

      OBDResponse resp;
      if (waitForResponse(0x01, pid, resp, 20)) {
        int idx = findParamIndexByPid(pid);
        if (idx >= 0) writeBuf[idx] = decodePID(pid, &resp.data[3]);
      }
      vTaskDelay(pdMS_TO_TICKS(1));
    }
    publishValueBuf();
  }
}

// ============================================================
// HTTP: serve o dashboard.html embutido (PROGMEM) na raiz "/"
// ============================================================
void handleRoot() {
  httpServer.send_P(200, "text/html", DASHBOARD_HTML);
}

// ============================================================
// WebSocket: comandos (set / rescan) + broadcast
// ============================================================
void onWsEvent(uint8_t num, WStype_t type, uint8_t* payload, size_t length) {
  if (type != WStype_TEXT) return;

  JsonDocument doc; // ArduinoJson v7
  if (deserializeJson(doc, payload, length) != DeserializationError::Ok) return;
  const char* cmd = doc["cmd"] | "";

  if (strcmp(cmd, "set") == 0) {
    JsonArray arr = doc["pids"];
    uint8_t pids[MAX_ACTIVE];
    int n = 0;
    for (JsonVariant v : arr) {
      if (n >= MAX_ACTIVE) break;
      pids[n++] = (uint8_t) strtol(v.as<const char*>(), NULL, 16);
    }
    setActivePids(pids, n);
  } else if (strcmp(cmd, "rescan") == 0) {
    rescanDeep = doc["deep"] | false;
    rescanRequested = true;
  }
  // TODO: readDtcStored/readDtcPending/getVin(avulso)/clearCodes continuam
  // pendentes -- sao raros e toleram mais latencia, plugam aqui depois.
}

// ============================================================
// Task Rede (core 0)
// ============================================================
void taskNetwork(void* pv) {
  uint8_t activePids[MAX_ACTIVE];
  for (;;) {
    webSocket.loop();
    httpServer.handleClient();

    int count = getActivePids(activePids);
    if (count > 0 && webSocket.connectedClients() > 0) {
      uint8_t buf[2 + MAX_ACTIVE*5];
      buf[0] = 0xAA;
      buf[1] = (uint8_t)count;
      float* readBuf = getReadValueBuf();
      for (int i=0;i<count;i++) {
        int idx = findParamIndexByPid(activePids[i]);
        float v = (idx >= 0) ? readBuf[idx] : 0.0f;
        int off = 2 + i*5;
        buf[off] = activePids[i];
        memcpy(&buf[off+1], &v, 4);
      }
      webSocket.broadcastBIN(buf, 2 + count*5);
    }
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

// ============================================================
// SETUP / LOOP
// ============================================================
void setup() {
  Serial.begin(115200);
  delay(500);

  for (int i=0;i<NUM_PARAMS;i++) { valueBuf[0][i]=0; valueBuf[1][i]=0; }

  if (!initCAN()) {
    Serial.println("[ERRO] Falha ao iniciar CAN.");
    while (true) delay(1000);
  }

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);
  esp_wifi_set_ps(WIFI_PS_NONE);
  Serial.print("AP iniciado. IP: ");
  Serial.println(WiFi.softAPIP());

  httpServer.on("/", handleRoot);
  httpServer.begin();
  Serial.println("Servidor HTTP iniciado na porta 80 (dashboard).");

  webSocket.begin();
  webSocket.onEvent(onWsEvent);
  webSocket.enableHeartbeat(15000, 3000, 2);

  xTaskCreatePinnedToCore(taskCAN, "taskCAN", 4096, NULL, configMAX_PRIORITIES-2, NULL, 1);
  xTaskCreatePinnedToCore(taskNetwork, "taskNetwork", 4096, NULL, 1, NULL, 0);
}

void loop() {
  vTaskDelay(pdMS_TO_TICKS(1000));
}