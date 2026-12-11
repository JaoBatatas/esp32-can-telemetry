// ============================================================
// Polo Telemetry - ESP32 / ESP32-C3 <-> CAN Bus <-> WebSocket
// Calibrado para VW Polo 1.0 MPI 2020 (MQ200 5M) + 205/50R17
// ============================================================

#include <Arduino.h>
#include <stdarg.h>
#include "driver/twai.h"
#include <WiFi.h>
#include "esp_wifi.h"
#include <WebServer.h>
#include <Update.h>
#include <WebSocketsServer.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include "dashboard_html.h"

// ---------------- Pinos CAN (SN65HVD230) ----------------
#ifdef CONFIG_IDF_TARGET_ESP32C3
// No ESP32-C3 Super Mini, GPIO12-17 pertencem a Flash SPI interna.
// GPIO6/7 sao adjacentes na placa e livres (sem strapping nem USB/UART).
#define CAN_RX_PIN GPIO_NUM_6
#define CAN_TX_PIN GPIO_NUM_7
#else
#define CAN_RX_PIN GPIO_NUM_16
#define CAN_TX_PIN GPIO_NUM_17
#endif

// ---------------- WiFi AP ----------------
const char* AP_SSID = "Polo_Telemetry";
const char* AP_PASS = "esp32euteamo";

WebSocketsServer webSocket(81);
WebServer httpServer(80);
Preferences prefs;

// ---------------- Calibracao Pneu 205/50R17 ----------------
// Original de fabrica (185/65R15): ~621.5 mm -> Atual (205/50R17): ~636.8 mm
static const float STOCK_TIRE_DIAM_MM  = 621.5f;
static const float ACTUAL_TIRE_DIAM_MM = 636.8f;
static const float TIRE_SPEED_FACTOR   = ACTUAL_TIRE_DIAM_MM / STOCK_TIRE_DIAM_MM;

// ============================================================
// Tabela de PIDs SAE J1979 Modo 01 com prioridade (tier)
// ============================================================
enum PidTier : uint8_t {
  TIER_FAST = 0, // todo ciclo
  TIER_MED  = 1, // 1 por ciclo (round-robin)
  TIER_SLOW = 2  // 1 a cada 8 ciclos (round-robin)
};

struct ParamDef {
  uint8_t pid;
  uint8_t tier;
  const char* name;
};

static const ParamDef PARAM_TABLE[] = {
  // Fast tier
  {0x04, TIER_FAST, "engineLoad"},
  {0x0B, TIER_FAST, "map"},
  {0x0C, TIER_FAST, "rpm"},
  {0x0D, TIER_FAST, "speed"},
  {0x0E, TIER_FAST, "timingAdv"},
  {0x10, TIER_FAST, "maf"},
  {0x11, TIER_FAST, "throttlePos"},
  {0xA4, TIER_FAST, "gearReal"},

  // Medium tier
  {0x49, TIER_MED, "pedalD"},
  {0x4A, TIER_MED, "pedalE"},
  {0x4B, TIER_MED, "pedalF"},
  {0x4C, TIER_MED, "cmdThrottle"},
  {0x5A, TIER_MED, "relPedal"},
  {0x06, TIER_MED, "stft1"},
  {0x08, TIER_MED, "stft2"},
  {0x0A, TIER_MED, "fuelPress"},
  {0x14, TIER_MED, "o2b1s1"},
  {0x15, TIER_MED, "o2b1s2"},
  {0x16, TIER_MED, "o2b1s3"},
  {0x17, TIER_MED, "o2b1s4"},
  {0x18, TIER_MED, "o2b2s1"},
  {0x19, TIER_MED, "o2b2s2"},
  {0x1A, TIER_MED, "o2b2s3"},
  {0x1B, TIER_MED, "o2b2s4"},
  {0x22, TIER_MED, "fuelRailRel"},
  {0x23, TIER_MED, "fuelRailDir"},
  {0x24, TIER_MED, "lambdaB1S1"},
  {0x25, TIER_MED, "lambdaB1S2"},
  {0x26, TIER_MED, "lambdaB1S3"},
  {0x27, TIER_MED, "lambdaB1S4"},
  {0x2C, TIER_MED, "cmdEgr"},
  {0x2D, TIER_MED, "egrErr"},
  {0x2E, TIER_MED, "evapPurge"},
  {0x34, TIER_MED, "lambdaCurB1S1"},
  {0x35, TIER_MED, "lambdaCurB1S2"},
  {0x3C, TIER_MED, "catTempB1S1"},
  {0x3D, TIER_MED, "catTempB2S1"},
  {0x43, TIER_MED, "absLoad"},
  {0x44, TIER_MED, "lambda"},
  {0x45, TIER_MED, "relThrottle"},
  {0x47, TIER_MED, "throttleB"},
  {0x48, TIER_MED, "throttleC"},
  {0x59, TIER_MED, "fuelRailAbs"},
  {0x5D, TIER_MED, "injTiming"},
  {0x5E, TIER_MED, "fuelRate"},
  {0x61, TIER_MED, "demandTorque"},
  {0x62, TIER_MED, "actualTorque"},

  // Slow tier
  {0x01, TIER_SLOW, "status"},
  {0x03, TIER_SLOW, "fuelSys"},
  {0x05, TIER_SLOW, "coolantTemp"},
  {0x07, TIER_SLOW, "ltft1"},
  {0x09, TIER_SLOW, "ltft2"},
  {0x0F, TIER_SLOW, "intakeTemp"},
  {0x13, TIER_SLOW, "o2Present"},
  {0x1C, TIER_SLOW, "obdStd"},
  {0x1F, TIER_SLOW, "runTime"},
  {0x21, TIER_SLOW, "milDist"},
  {0x2F, TIER_SLOW, "fuelLevel"},
  {0x30, TIER_SLOW, "warmups"},
  {0x31, TIER_SLOW, "distClear"},
  {0x32, TIER_SLOW, "evapVaporP"},
  {0x33, TIER_SLOW, "baro"},
  {0x41, TIER_SLOW, "statusDrive"},
  {0x42, TIER_SLOW, "moduleV"},
  {0x46, TIER_SLOW, "ambientTemp"},
  {0x4D, TIER_SLOW, "milTime"},
  {0x4E, TIER_SLOW, "timeClear"},
  {0x4F, TIER_SLOW, "maxVals"},
  {0x50, TIER_SLOW, "maxAirFlow"},
  {0x51, TIER_SLOW, "fuelType"},
  {0x52, TIER_SLOW, "ethanol"},
  {0x53, TIER_SLOW, "evapAbsP"},
  {0x5C, TIER_SLOW, "oilTemp"},
  {0x63, TIER_SLOW, "refTorque"},
  {0xA6, TIER_SLOW, "obdOdo"}
};

static const int NUM_PARAMS = sizeof(PARAM_TABLE) / sizeof(PARAM_TABLE[0]);

int findParamIndexByPid(uint8_t pid) {
  for (int i = 0; i < NUM_PARAMS; i++) {
    if (PARAM_TABLE[i].pid == pid) return i;
  }
  return -1;
}

float decodePID(uint8_t pid, const uint8_t* d) {
  switch (pid) {
    case 0x01: return (float)d[0]; // Bit 7 = MIL, bits 0..6 = DTC count
    case 0x03: return (float)d[0];
    case 0x04: return d[0] * 100.0f / 255.0f;
    case 0x05: return (float)d[0] - 40.0f;
    case 0x06:
    case 0x07:
    case 0x08:
    case 0x09: return (d[0] - 128) * 100.0f / 128.0f;
    case 0x0A: return (float)d[0] * 3.0f;
    case 0x0B: return (float)d[0];
    case 0x0C: return ((d[0] * 256) + d[1]) / 4.0f;
    case 0x0D: return (float)d[0];
    case 0x0E: return d[0] / 2.0f - 64.0f;
    case 0x0F: return (float)d[0] - 40.0f;
    case 0x10: return ((d[0] * 256) + d[1]) / 100.0f;
    case 0x11: return d[0] * 100.0f / 255.0f;
    case 0x13: return (float)d[0];
    case 0x14:
    case 0x15:
    case 0x16:
    case 0x17:
    case 0x18:
    case 0x19:
    case 0x1A:
    case 0x1B: return d[0] / 200.0f;
    case 0x1C: return (float)d[0];
    case 0x1F: return (float)((d[0] * 256) + d[1]);
    case 0x21: return (float)((d[0] * 256) + d[1]);
    case 0x22: return ((d[0] * 256) + d[1]) * 0.079f;
    case 0x23: return ((d[0] * 256) + d[1]) * 10.0f;
    case 0x24:
    case 0x25:
    case 0x26:
    case 0x27: return ((d[0] * 256) + d[1]) * 2.0f / 65536.0f;
    case 0x2C: return d[0] * 100.0f / 255.0f;
    case 0x2D: return (d[0] - 128) * 100.0f / 128.0f;
    case 0x2E: return d[0] * 100.0f / 255.0f;
    case 0x2F: return d[0] * 100.0f / 255.0f;
    case 0x30: return (float)d[0];
    case 0x31: return (float)((d[0] * 256) + d[1]);
    case 0x32: return ((int16_t)((d[0] << 8) | d[1])) / 4.0f;
    case 0x33: return (float)d[0];
    case 0x34:
    case 0x35: return ((d[0] * 256) + d[1]) * 2.0f / 65536.0f;
    case 0x3C:
    case 0x3D: return ((d[0] * 256) + d[1]) / 10.0f - 40.0f;
    case 0x41: return (float)(((uint32_t)d[1]) | ((uint32_t)d[2] << 8) | ((uint32_t)d[3] << 16));
    case 0x42: return ((d[0] * 256) + d[1]) / 1000.0f;
    case 0x43: return ((d[0] * 256) + d[1]) * 100.0f / 255.0f;
    case 0x44: return ((d[0] * 256) + d[1]) * 2.0f / 65536.0f;
    case 0x45: return d[0] * 100.0f / 255.0f;
    case 0x46: return (float)d[0] - 40.0f;
    case 0x47:
    case 0x48:
    case 0x49:
    case 0x4A:
    case 0x4B:
    case 0x4C: return d[0] * 100.0f / 255.0f;
    case 0x4D:
    case 0x4E: return (float)((d[0] * 256) + d[1]);
    case 0x4F: return (float)(((uint32_t)d[0]) | ((uint32_t)d[1] << 8) | ((uint32_t)d[3] << 16));
    case 0x50: return (float)d[0] * 10.0f;
    case 0x51: return (float)d[0];
    case 0x52: return d[0] * 100.0f / 255.0f;
    case 0x53: return ((d[0] * 256) + d[1]) / 200.0f;
    case 0x59: return ((d[0] * 256) + d[1]) * 10.0f;
    case 0x5A: return d[0] * 100.0f / 255.0f;
    case 0x5C: return (float)d[0] - 40.0f;
    case 0x5D: return (((d[0] * 256) + d[1]) / 128.0f) - 210.0f;
    case 0x5E: return ((d[0] * 256) + d[1]) / 20.0f;
    case 0x61: return (float)d[0] - 125.0f;
    case 0x62: return (float)d[0] - 125.0f;
    case 0x63: return (float)((d[0] * 256) + d[1]);
    case 0xA4: return (float)(d[1] >> 4);
    case 0xA6: return ((uint32_t)d[0] << 24 | (uint32_t)d[1] << 16 | (uint32_t)d[2] << 8 | (uint32_t)d[3]) * 0.1f;
    default:   return 0.0f;
  }
}

// ============================================================
// Tabela de PIDs Estendidos VW / UDS (Servico 0x22)
// IDs virtuais 0xB0..0xC7 no frame binario 0xAA
// ============================================================
struct UdsParamDef {
  uint8_t vid;
  uint32_t txId;
  uint16_t did;
  uint8_t tier;
  const char* name;
};

static const UdsParamDef UDS_TABLE[] = {
  // Motor (0x7E0)
  {0xB0, 0x7E0, 0x11BE, TIER_MED,  "oilTempUds1"},
  {0xB1, 0x7E0, 0xF45C, TIER_MED,  "oilTempUds2"},
  {0xB2, 0x7E0, 0x202F, TIER_MED,  "oilTempUds3"},
  {0xB3, 0x7E0, 0xF442, TIER_MED,  "battUds"},
  {0xB4, 0x7E0, 0xF45E, TIER_MED,  "fuelRateUds"},
  {0xB5, 0x7E0, 0xF462, TIER_MED,  "torqueUds"},
  {0xB6, 0x7E0, 0xF4A6, TIER_SLOW, "odoEcuUds"},
  {0xB7, 0x7E0, 0xF405, TIER_SLOW, "coolantUds"},
  {0xB8, 0x7E0, 0xF40B, TIER_MED,  "mapUds"},
  {0xB9, 0x7E0, 0x1173, TIER_MED,  "knockCyl1"},
  {0xBA, 0x7E0, 0x1174, TIER_MED,  "knockCyl2"},
  {0xBB, 0x7E0, 0x1175, TIER_MED,  "knockCyl3"},
  // Painel / Cluster (0x714)
  {0xBC, 0x714, 0x2203, TIER_SLOW, "odoCluster"},
  {0xBD, 0x714, 0x2206, TIER_SLOW, "fuelLiters"},
  {0xBE, 0x714, 0x202F, TIER_SLOW, "oilTempCluster"},
  {0xBF, 0x714, 0x2201, TIER_SLOW, "extTempCluster"},
  {0xC0, 0x714, 0x2200, TIER_SLOW, "voltCluster"},
  // ABS / ESC (0x713)
  {0xC1, 0x713, 0x4C01, TIER_MED,  "wheelFL"},
  {0xC2, 0x713, 0x4C02, TIER_MED,  "wheelFR"},
  {0xC3, 0x713, 0x4C03, TIER_MED,  "wheelRL"},
  {0xC4, 0x713, 0x4C04, TIER_MED,  "wheelRR"},
  {0xC5, 0x713, 0x1001, TIER_MED,  "brakePress"},
  // Direcao Eletrica (0x712)
  {0xC6, 0x712, 0x1001, TIER_MED,  "steerAngle"},
  // Gateway J533 (0x710)
  {0xC7, 0x710, 0x2B00, TIER_SLOW, "battGateway"}
};

static const int NUM_UDS_PARAMS = sizeof(UDS_TABLE) / sizeof(UDS_TABLE[0]);

int findUdsIndexByVid(uint8_t vid) {
  for (int i = 0; i < NUM_UDS_PARAMS; i++) {
    if (UDS_TABLE[i].vid == vid) return i;
  }
  return -1;
}

bool decodeUdsPIDValid(uint8_t vid, const uint8_t* data, int dataLen, float* outVal) {
  if (dataLen < 1) return false;
  float v = 0.0f;
  switch (vid) {
    case 0xB0: { // 0x11BE: ((A*256+B) - 2731) / 10.0
      if (dataLen < 2) return false;
      uint16_t raw16 = (uint16_t)((data[0] * 256) + data[1]);
      if (raw16 == 0x0000 || raw16 >= 0xFE00) return false;
      v = ((int32_t)raw16 - 2731) / 10.0f;
      if (v < -40.0f || v > 200.0f) return false;
      break;
    }
    case 0xB1: // 0xF45C
    case 0xB7: // 0xF405
      if (data[0] == 0xFF) return false;
      v = (float)data[0] - 40.0f;
      break;
    case 0xB2: // 0x202F (ECU)
    case 0xBE: // 0x202F (Cluster)
      if (data[0] >= 0xFE) return false;
      v = (float)data[0] - 58.0f;
      break;
    case 0xB3: // 0xF442
      if (dataLen < 2) return false;
      v = ((data[0] * 256) + data[1]) / 1000.0f;
      break;
    case 0xB4: // 0xF45E
      if (dataLen < 2) return false;
      v = ((data[0] * 256) + data[1]) / 20.0f;
      break;
    case 0xB5: // 0xF462
      v = (float)data[0] - 125.0f;
      break;
    case 0xB6: // 0xF4A6
      if (dataLen < 4) return false;
      v = ((uint32_t)data[0] << 24 | (uint32_t)data[1] << 16 |
           (uint32_t)data[2] << 8  | (uint32_t)data[3]) * 0.1f;
      break;
    case 0xB8: // 0xF40B
      v = (float)data[0];
      break;
    case 0xB9: // 0x1173
    case 0xBA: // 0x1174
    case 0xBB: // 0x1175
      v = (float)((int8_t)data[0]) * 0.75f;
      break;
    case 0xBC: // 0x2203 Cluster Odo
      if (dataLen >= 4) {
        v = (float)(((uint32_t)data[0] << 24) | ((uint32_t)data[1] << 16) |
                    ((uint32_t)data[2] << 8)  | (uint32_t)data[3]);
      } else if (dataLen == 3) {
        v = (float)(((uint32_t)data[0] << 16) | ((uint32_t)data[1] << 8) | (uint32_t)data[2]);
      } else if (dataLen == 2) {
        v = (float)((data[0] << 8) | data[1]);
      } else {
        v = (float)data[0];
      }
      break;
    case 0xBD: // 0x2206 Fuel liters
      v = (float)data[0];
      break;
    case 0xBF: // 0x2201 Ext temp
      if (data[0] == 0x00 || data[0] == 0xFF) return false;
      v = data[0] * 0.5f - 50.0f;
      break;
    case 0xC0: // 0x2200 Cluster volt
      v = data[0] * 0.1f;
      break;
    case 0xC1: // 0x4C01..0x4C04 Wheel speeds
    case 0xC2:
    case 0xC3:
    case 0xC4:
      if (dataLen < 2) return false;
      v = ((data[0] * 256) + data[1]) * 0.01f;
      break;
    case 0xC5: // 0x1001 Brake pressure
      if (dataLen < 2) return false;
      v = (float)((int16_t)((data[0] << 8) | data[1])) * 0.1f;
      break;
    case 0xC6: // 0x1001 Steering angle
      if (dataLen < 2) return false;
      v = (float)((int16_t)((data[0] << 8) | data[1])) * 0.01f;
      break;
    case 0xC7: // 0x2B00 Gateway batt
      if (dataLen >= 2) v = ((data[0] * 256) + data[1]) * 0.001f;
      else v = data[0] * 0.1f;
      break;
    default:
      return false;
  }
  if (outVal) *outVal = v;
  return true;
}

float decodeUdsPID(uint8_t vid, const uint8_t* data, int dataLen) {
  float v = 0.0f;
  decodeUdsPIDValid(vid, data, dataLen, &v);
  return v;
}

// ============================================================
// Lista de PIDs ativos -- double buffer
// ============================================================
#define MAX_ACTIVE 48
volatile int activeSel = 0;
uint8_t activePidsBuf[2][MAX_ACTIVE];
volatile int activeCountBuf[2] = {0, 0};

void setActivePids(const uint8_t* pids, int count) {
  int n = count > MAX_ACTIVE ? MAX_ACTIVE : count;
  int writeIdx = 1 - activeSel;
  for (int i = 0; i < n; i++) activePidsBuf[writeIdx][i] = pids[i];
  activeCountBuf[writeIdx] = n;
  activeSel = writeIdx;
}

int getActivePids(uint8_t* out) {
  int idx = activeSel;
  int n = activeCountBuf[idx];
  if (n > 0) memcpy(out, activePidsBuf[idx], n);
  return n;
}

// ============================================================
// Buffer de valores -- double buffer
// ============================================================
volatile int valueSel = 0;
float valueBuf[2][NUM_PARAMS];
bool paramHasVal[NUM_PARAMS];

float* getWriteValueBuf() { return valueBuf[1 - valueSel]; }
float* getReadValueBuf()  { return valueBuf[valueSel]; }
void publishValueBuf() {
  int next = 1 - valueSel;
  memcpy(valueBuf[1 - next], valueBuf[next], sizeof(valueBuf[0]));
  valueSel = next;
}

volatile int udsValueSel = 0;
float udsValueBuf[2][NUM_UDS_PARAMS];

float* getWriteUdsValueBuf() { return udsValueBuf[1 - udsValueSel]; }
float* getReadUdsValueBuf()  { return udsValueBuf[udsValueSel]; }
void publishUdsValueBuf() {
  int next = 1 - udsValueSel;
  memcpy(udsValueBuf[1 - next], udsValueBuf[next], sizeof(udsValueBuf[0]));
  udsValueSel = next;
}

// ============================================================
// Recordes permanentes (NVS) e cronometro 0-100 km/h
// ============================================================
struct StatsData {
  float maxSpeed;
  float maxRpm;
  float maxCoolant;
  float totalKm;
  float totalHours;
  float best0100;
  float best060;
  float tripKm;
};

struct LivePerf {
  float speedReal;
  uint8_t timerState; // 0=IDLE, 1=ARMED, 2=RUNNING, 3=DONE
  float timerCurrent;
  float timer060;
  float accelG;
  uint16_t canHz;
  uint32_t espMs;
  uint32_t canSeq;
};

portMUX_TYPE statsMux = portMUX_INITIALIZER_UNLOCKED;
StatsData stats = {0, 0, 0, 0, 0, 0, 0, 0};
LivePerf livePerf = {0, 0, 0, 0, 0, 0, 0, 0};

bool statsDirty = false;
uint32_t lastNvsSaveMs = 0;

void loadStatsFromNVS() {
  prefs.begin("polotel", false);
  stats.maxSpeed   = prefs.getFloat("maxSpd",  0.0f);
  stats.maxRpm     = prefs.getFloat("maxRpm",  0.0f);
  stats.maxCoolant = prefs.getFloat("maxClt",  0.0f);
  stats.totalKm    = prefs.getFloat("totKm",   0.0f);
  stats.totalHours = prefs.getFloat("totHrs",  0.0f);
  stats.best0100   = prefs.getFloat("best100", 0.0f);
  stats.best060    = prefs.getFloat("best060", 0.0f);
  stats.tripKm     = prefs.getFloat("tripKm",  0.0f);
}

void saveStatsToNVS() {
  StatsData snap;
  portENTER_CRITICAL(&statsMux);
  snap = stats;
  portEXIT_CRITICAL(&statsMux);

  prefs.putFloat("maxSpd",  snap.maxSpeed);
  prefs.putFloat("maxRpm",  snap.maxRpm);
  prefs.putFloat("maxClt",  snap.maxCoolant);
  prefs.putFloat("totKm",   snap.totalKm);
  prefs.putFloat("totHrs",  snap.totalHours);
  prefs.putFloat("best100", snap.best0100);
  prefs.putFloat("best060", snap.best060);
  prefs.putFloat("tripKm",  snap.tripKm);
  statsDirty = false;
  lastNvsSaveMs = millis();
}

// Estado interno do cronometro (so acessado pela taskCAN)
static uint8_t  tmState = 0; // 0=IDLE, 1=ARMED, 2=RUNNING, 3=DONE
static uint32_t tmStopStartMs = 0;
static uint32_t tmRunStartUs  = 0;
static uint32_t tmBelow2StartMs = 0;
static float    tmCurTime = 0.0f;
static float    tm060Time = 0.0f;
static bool     tm060Captured = false;
static float    prevSpeedReal = 0.0f;
static uint32_t prevSpeedUs   = 0;
static float    smoothAccelG  = 0.0f;
static uint32_t prevRpmMs     = 0;
static bool     wasDriving    = false;

void updateSpeedTelemetryAndTimer(float obdSpeedKmh) {
  uint32_t nowMs = millis();
  uint32_t nowUs = micros();
  float speedReal = obdSpeedKmh * TIRE_SPEED_FACTOR;

  float dtS = (prevSpeedUs > 0) ? ((nowUs - prevSpeedUs) * 1e-6f) : 0.0f;
  if (dtS > 0.001f && dtS < 1.0f) {
    float dvMs = (speedReal - prevSpeedReal) / 3.6f;
    float instG = (dvMs / dtS) / 9.80665f;
    smoothAccelG = smoothAccelG * 0.70f + instG * 0.30f;

    if (speedReal >= 2.0f) {
      float dk = speedReal * (dtS / 3600.0f);
      portENTER_CRITICAL(&statsMux);
      stats.tripKm  += dk;
      stats.totalKm += dk;
      portEXIT_CRITICAL(&statsMux);
      statsDirty = true;
      wasDriving = true;
    }
  }

  if (speedReal > stats.maxSpeed) {
    portENTER_CRITICAL(&statsMux);
    stats.maxSpeed = speedReal;
    portEXIT_CRITICAL(&statsMux);
    statsDirty = true;
  }

  // Maquina de estados do cronometro 0-100 km/h e 0-60 km/h
  bool saveImmediately = false;
  switch (tmState) {
    case 0: // IDLE: aguarda carro parado >= 500 ms
      if (speedReal < 1.0f) {
        if (tmStopStartMs == 0) tmStopStartMs = nowMs;
        if ((nowMs - tmStopStartMs) >= 500) {
          tmState = 1; // ARMED
          tmCurTime = 0.0f;
          tm060Time = 0.0f;
          tm060Captured = false;
        }
      } else {
        tmStopStartMs = 0;
      }
      break;

    case 1: // ARMED: pronto para arrancada
      if (speedReal >= 2.0f) {
        tmState = 2; // RUNNING
        tmRunStartUs = nowUs;
        tmBelow2StartMs = 0;
        tmCurTime = 0.0f;
        tm060Time = 0.0f;
        tm060Captured = false;
      }
      break;

    case 2: { // RUNNING
      float elapsed = (nowUs - tmRunStartUs) * 1e-6f;
      if (!tm060Captured && speedReal >= 60.0f) {
        float frac = (speedReal > prevSpeedReal) ? (60.0f - prevSpeedReal) / (speedReal - prevSpeedReal) : 1.0f;
        if (frac < 0.0f) frac = 0.0f;
        if (frac > 1.0f) frac = 1.0f;
        float prevElapsed = (prevSpeedUs >= tmRunStartUs) ? ((prevSpeedUs - tmRunStartUs) * 1e-6f) : elapsed;
        tm060Time = prevElapsed + frac * (elapsed - prevElapsed);
        tm060Captured = true;
        portENTER_CRITICAL(&statsMux);
        if (stats.best060 <= 0.0f || tm060Time < stats.best060) {
          stats.best060 = tm060Time;
          statsDirty = true;
          saveImmediately = true;
        }
        portEXIT_CRITICAL(&statsMux);
      }

      if (speedReal >= 100.0f) {
        float frac = (speedReal > prevSpeedReal) ? (100.0f - prevSpeedReal) / (speedReal - prevSpeedReal) : 1.0f;
        if (frac < 0.0f) frac = 0.0f;
        if (frac > 1.0f) frac = 1.0f;
        float prevElapsed = (prevSpeedUs >= tmRunStartUs) ? ((prevSpeedUs - tmRunStartUs) * 1e-6f) : elapsed;
        tmCurTime = prevElapsed + frac * (elapsed - prevElapsed);
        tmState = 3; // DONE
        tmStopStartMs = 0;
        portENTER_CRITICAL(&statsMux);
        if (stats.best0100 <= 0.0f || tmCurTime < stats.best0100) {
          stats.best0100 = tmCurTime;
          statsDirty = true;
          saveImmediately = true;
        }
        portEXIT_CRITICAL(&statsMux);
      } else if (speedReal < 2.0f) {
        if (tmBelow2StartMs == 0) tmBelow2StartMs = nowMs;
        if ((nowMs - tmBelow2StartMs) >= 2000) {
          tmState = 0;
          tmStopStartMs = nowMs;
          tmCurTime = 0.0f;
        } else {
          tmCurTime = elapsed;
        }
      } else if (elapsed > 45.0f) {
        tmState = 0;
        tmStopStartMs = 0;
        tmCurTime = 0.0f;
      } else {
        tmBelow2StartMs = 0;
        tmCurTime = elapsed;
      }
      break;
    }

    case 3: // DONE: mantem resultado; se parar por 3s, rearma automaticamente
      if (speedReal < 1.0f) {
        if (tmStopStartMs == 0) tmStopStartMs = nowMs;
        if ((nowMs - tmStopStartMs) >= 3000) {
          tmState = 1; // ARMED
          tmCurTime = 0.0f;
          tm060Time = 0.0f;
          tm060Captured = false;
        }
      } else {
        tmStopStartMs = 0;
      }
      break;
  }

  // Salva ao parar apos rodar, ou a cada 60s se houver alteracoes
  if (saveImmediately ||
      (wasDriving && speedReal < 1.0f && statsDirty) ||
      (statsDirty && (nowMs - lastNvsSaveMs) >= 60000)) {
    if (speedReal < 1.0f) wasDriving = false;
    saveStatsToNVS();
  }

  prevSpeedReal = speedReal;
  prevSpeedUs   = nowUs;

  portENTER_CRITICAL(&statsMux);
  livePerf.speedReal    = speedReal;
  livePerf.timerState   = tmState;
  livePerf.timerCurrent = tmCurTime;
  livePerf.timer060     = tm060Time;
  livePerf.accelG       = smoothAccelG;
  portEXIT_CRITICAL(&statsMux);
}

// ============================================================
// Outbox WebSocket thread-safe (taskCAN -> taskNetwork)
// ============================================================
SemaphoreHandle_t wsOutMutex = NULL;
static const int WS_OUTBOX_CAP = 8;
String wsPendingTxt[WS_OUTBOX_CAP];
int wsOutHead = 0, wsOutTail = 0, wsOutCount = 0;
String cachedRescanJson;
void enqueueWsTxt(const String& msg);

// ============================================================
// Console de Debug Wi-Fi + Buffer de Scan Completo
// ============================================================
#define DBG_LOG_CAP 48
#define DBG_LINE_LEN 112
#define SCAN_LOG_MAX_BYTES 16384
SemaphoreHandle_t dbgMutex = NULL;
char dbgRing[DBG_LOG_CAP][DBG_LINE_LEN];
int dbgHead = 0;
int dbgCount = 0;
String scanLogText;
volatile bool dbgStreamEnabled = false;
volatile bool otaInProgress = false;

void appendScanLogLine(const char* line) {
  if (!dbgMutex) return;
  if (xSemaphoreTake(dbgMutex, pdMS_TO_TICKS(15)) == pdTRUE) {
    if ((int)scanLogText.length() < SCAN_LOG_MAX_BYTES) {
      scanLogText += line;
      scanLogText += '\n';
    }
    xSemaphoreGive(dbgMutex);
  }
}

void dbgLog(const char* fmt, ...) {
  char msg[DBG_LINE_LEN - 16];
  va_list args;
  va_start(args, fmt);
  vsnprintf(msg, sizeof(msg), fmt, args);
  va_end(args);

  char line[DBG_LINE_LEN];
  snprintf(line, sizeof(line), "[%lu] %s", (unsigned long)millis(), msg);
  Serial.println(line);

  if (dbgMutex && xSemaphoreTake(dbgMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
    int slot = (dbgHead + dbgCount) % DBG_LOG_CAP;
    if (dbgCount == DBG_LOG_CAP) {
      dbgHead = (dbgHead + 1) % DBG_LOG_CAP;
    } else {
      dbgCount++;
    }
    strncpy(dbgRing[slot], line, DBG_LINE_LEN - 1);
    dbgRing[slot][DBG_LINE_LEN - 1] = 0;
    xSemaphoreGive(dbgMutex);
  }

  if (dbgStreamEnabled && !otaInProgress) {
    JsonDocument doc;
    doc["type"] = "dbgLine";
    doc["line"] = line;
    String out;
    serializeJson(doc, out);
    enqueueWsTxt(out);
  }
}

String buildDbgDumpJson() {
  JsonDocument doc;
  doc["type"] = "dbgDump";
  JsonArray arr = doc["lines"].to<JsonArray>();
  if (dbgMutex && xSemaphoreTake(dbgMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
    for (int i = 0; i < dbgCount; i++) {
      int idx = (dbgHead + i) % DBG_LOG_CAP;
      arr.add(String(dbgRing[idx]));
    }
    xSemaphoreGive(dbgMutex);
  }
  String out;
  serializeJson(doc, out);
  return out;
}

void enqueueWsTxt(const String& msg) {
  if (!wsOutMutex) return;
  if (xSemaphoreTake(wsOutMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
    if (wsOutCount == WS_OUTBOX_CAP) {
      wsOutHead = (wsOutHead + 1) % WS_OUTBOX_CAP;
      wsOutCount--;
    }
    wsPendingTxt[wsOutTail] = msg;
    wsOutTail = (wsOutTail + 1) % WS_OUTBOX_CAP;
    wsOutCount++;
    xSemaphoreGive(wsOutMutex);
  }
}

void flushWsTxtOutbox() {
  if (!wsOutMutex) return;
  for (;;) {
    String msg;
    bool hasMsg = false;
    if (xSemaphoreTake(wsOutMutex, pdMS_TO_TICKS(5)) == pdTRUE) {
      if (wsOutCount > 0) {
        msg = wsPendingTxt[wsOutHead];
        wsPendingTxt[wsOutHead] = String();
        wsOutHead = (wsOutHead + 1) % WS_OUTBOX_CAP;
        wsOutCount--;
        hasMsg = true;
      }
      xSemaphoreGive(wsOutMutex);
    }
    if (!hasMsg) break;
    webSocket.broadcastTXT(msg);
  }
}

// ============================================================
// Flags de comandos (unico leitor: taskCAN)
// ============================================================
volatile bool rescanRequested  = false;
volatile bool rescanDeep       = false;
volatile uint8_t dtcModeReq    = 0;     // 0x03, 0x07 ou 0x0A
volatile bool clearDtcReq      = false;
volatile bool vinReq           = false;
volatile bool sniffReq         = false;
volatile bool resetTimerReq    = false;
volatile bool resetTripReq     = false;
volatile bool resetRecordsReq  = false;
volatile bool scanUdsReq       = false;
volatile bool udsReadReq       = false;
volatile uint32_t udsReadTx    = 0x7E0;
volatile uint16_t udsReadDid   = 0x11BE;
volatile bool autoScanDone     = false;
volatile bool testMultiPidReq  = false;
volatile bool probeControlReq  = false;
volatile bool probe2fLensReq   = false;
volatile bool probe2fValsReq   = false;
volatile bool probe4bProfReq   = false;
volatile bool probeB1Req       = false;
volatile bool probe27Req       = false;
volatile bool startFullScanReq = false;
volatile bool stopFullScanReq  = false;
volatile uint8_t  fullScanModeReq  = 0; // 0=0x22, 1=0x2F(passivo), 2=0x31(passivo)
volatile uint32_t fullScanTxReq    = 0x70E;
volatile uint16_t fullScanStartReq = 0x0000;
volatile uint16_t fullScanEndReq   = 0xFFFF;

// Controle de Saidas UDS 0x2F & Modo Apresentacao
#define MAX_SHOW_ITEMS 16
struct IoShowItem {
  uint32_t txId;
  uint16_t did;
  uint8_t payLen;
  uint8_t pay[12];
  bool autoPay;
};

volatile bool wsHasClients = false;
volatile bool ioPulseReq   = false;
volatile bool ioShowReq    = false;
volatile bool ioStopReq    = false;

IoShowItem pendingPulse = {};
uint16_t   pendingPulseMs = 2000;
IoShowItem pendingShowItems[MAX_SHOW_ITEMS];
int        pendingShowCount   = 0;
uint8_t    pendingShowPattern = 0;
uint16_t   pendingShowStepMs  = 250;

// ============================================================
// CAN / TWAI baixo nivel + recuperacao de Bus-Off
// ============================================================
struct OBDResponse { uint32_t id; uint8_t len; uint8_t data[8]; };

bool initCAN() {
  twai_general_config_t g_config = TWAI_GENERAL_CONFIG_DEFAULT(CAN_TX_PIN, CAN_RX_PIN, TWAI_MODE_NORMAL);
  g_config.rx_queue_len = 24;
  g_config.tx_queue_len = 8;
  twai_timing_config_t t_config = TWAI_TIMING_CONFIG_500KBITS();
  twai_filter_config_t f_config = TWAI_FILTER_CONFIG_ACCEPT_ALL();
  if (twai_driver_install(&g_config, &t_config, &f_config) != ESP_OK) return false;
  if (twai_start() != ESP_OK) return false;
  return true;
}

void recoverCANIfNeeded() {
  twai_status_info_t st;
  if (twai_get_status_info(&st) != ESP_OK) return;
  if (st.state == TWAI_STATE_BUS_OFF) {
    dbgLog("CAN BUS_OFF: iniciando recuperacao");
    twai_initiate_recovery();
    vTaskDelay(pdMS_TO_TICKS(20));
  } else if (st.state == TWAI_STATE_STOPPED) {
    dbgLog("CAN STOPPED: reiniciando TWAI");
    twai_start();
  }
}

bool sendCANFrame(uint32_t id, const uint8_t* payload, uint8_t dlc) {
  twai_message_t msg;
  msg.identifier = id;
  msg.flags = TWAI_MSG_FLAG_NONE;
  msg.data_length_code = dlc;
  memset(msg.data, 0x55, 8);
  memcpy(msg.data, payload, dlc);
  return (twai_transmit(&msg, pdMS_TO_TICKS(15)) == ESP_OK);
}

bool waitForResponse(uint8_t expectedMode, uint8_t expectedPid, OBDResponse& resp, uint32_t timeoutMs = 15) {
  uint32_t start = millis();
  twai_message_t rx_msg;
  uint8_t expectedPositive = expectedMode + 0x40;
  while ((millis() - start) < timeoutMs) {
    if (twai_receive(&rx_msg, pdMS_TO_TICKS(2)) == ESP_OK) {
      if (rx_msg.identifier < 0x700 || rx_msg.identifier > 0x7FF) continue;
      if (rx_msg.data_length_code < 4) continue;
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

// Troca generica ISO-TP (ISO 15765-2): suporta Single Frame (0x0X) e Multi-Frame (0x1X) em TX e RX
int isoTpQuery(uint32_t txId, const uint8_t* req, uint8_t reqLen,
               uint8_t* outBuf, int maxOut, uint32_t* outRespId, uint32_t timeoutMs = 250,
               uint8_t* outNrc = NULL, uint32_t expectedRespId = 0) {
  if (outNrc) *outNrc = 0;
  if (reqLen == 0 || reqLen > 48) return -1;

  // Drena fila RX antes da consulta
  twai_message_t rx;
  while (twai_receive(&rx, 0) == ESP_OK) {}

  if (reqLen <= 7) {
    uint8_t frame[8];
    memset(frame, 0x55, 8);
    frame[0] = reqLen;
    memcpy(&frame[1], req, reqLen);
    if (!sendCANFrame(txId, frame, 8)) return -1;
  } else {
    // ISO-TP Multi-Frame TX: First Frame + espera Flow Control (0x30) + Consecutive Frames (0x21..0x2F, 0x20)
    uint8_t ff[8];
    ff[0] = (uint8_t)(0x10 | ((reqLen >> 8) & 0x0F));
    ff[1] = (uint8_t)(reqLen & 0xFF);
    memcpy(&ff[2], req, 6);
    if (!sendCANFrame(txId, ff, 8)) return -1;

    int txOffset = 6;
    uint8_t txSeq = 1;
    uint8_t bs = 0;
    uint8_t stMin = 0;
    uint8_t blockSent = 0;
    bool needFc = true;
    uint32_t fcTimeout = (timeoutMs < 250) ? 250 : timeoutMs;

    while (txOffset < reqLen) {
      if (needFc) {
        uint32_t fcStart = millis();
        bool gotFc = false;
        while ((millis() - fcStart) < fcTimeout) {
          if (twai_receive(&rx, pdMS_TO_TICKS(5)) != ESP_OK) continue;
          if (rx.identifier < 0x700 || rx.identifier > 0x7FF) continue;
          if (rx.identifier == txId) continue;
          if (expectedRespId != 0 && rx.identifier != expectedRespId) continue;
          uint8_t pci = rx.data[0] & 0xF0;
          if (pci == 0x30) {
            uint8_t fs = rx.data[0] & 0x0F;
            if (fs == 0x01) { // Flow Control: Wait
              fcStart = millis();
              continue;
            }
            if (fs != 0x00) return -1; // Overflow ou reservado
            bs = rx.data[1];
            stMin = rx.data[2];
            blockSent = 0;
            needFc = false;
            gotFc = true;
            break;
          } else if (pci == 0x00 && rx.data[1] == 0x7F && rx.data[2] == req[0]) {
            if (rx.data[3] == 0x78) { fcStart = millis(); continue; }
            if (outNrc) *outNrc = rx.data[3];
            return -1;
          }
        }
        if (!gotFc) return -1;
      }

      uint8_t cf[8];
      memset(cf, 0x55, 8);
      cf[0] = (uint8_t)(0x20 | (txSeq & 0x0F));
      int chunk = reqLen - txOffset;
      if (chunk > 7) chunk = 7;
      memcpy(&cf[1], &req[txOffset], chunk);
      if (!sendCANFrame(txId, cf, 8)) return -1;
      txOffset += chunk;
      txSeq++;
      blockSent++;

      if (txOffset < reqLen) {
        if (bs != 0 && blockSent >= bs) {
          needFc = true;
        } else {
          uint32_t gapMs = (stMin <= 0x7F) ? stMin : 1;
          if (gapMs > 20) gapMs = 20;
          if (gapMs > 0) vTaskDelay(pdMS_TO_TICKS(gapMs));
          else delayMicroseconds(400);
        }
      }
    }
  }

  uint32_t start = millis();
  uint32_t respId = 0;
  int totalLen = -1;
  int copied = 0;
  uint8_t expectedPos = req[0] + 0x40;

  while ((millis() - start) < timeoutMs) {
    if (twai_receive(&rx, pdMS_TO_TICKS(5)) != ESP_OK) continue;
    if (rx.identifier < 0x700 || rx.identifier > 0x7FF) continue;
    if (rx.identifier == txId) continue;
    if (expectedRespId != 0 && rx.identifier != expectedRespId) continue;

    uint8_t pci = rx.data[0] & 0xF0;
    if (pci == 0x00) { // Single Frame
      uint8_t sfLen = rx.data[0] & 0x0F;
      if (sfLen == 0 || sfLen > 7) continue;
      if (rx.data[1] == 0x7F && rx.data[2] == req[0]) {
        if (rx.data[3] == 0x78) { start = millis(); continue; } // responsePending
        if (outNrc) *outNrc = rx.data[3];
        return -1;
      }
      if (rx.data[1] != expectedPos) continue;
      int n = sfLen > maxOut ? maxOut : sfLen;
      memcpy(outBuf, &rx.data[1], n);
      if (outRespId) *outRespId = rx.identifier;
      return n;
    } else if (pci == 0x10) { // First Frame
      totalLen = ((rx.data[0] & 0x0F) << 8) | rx.data[1];
      if (totalLen <= 0 || rx.data[2] != expectedPos) continue;
      respId = rx.identifier;
      for (int i = 2; i < 8 && copied < totalLen && copied < maxOut; i++) {
        outBuf[copied++] = rx.data[i];
      }
      uint32_t fcTxId = (txId == 0x7DF) ? (respId >= 8 ? respId - 8 : 0x7E0) : txId;
      uint8_t fc[8] = {0x30, 0x00, 0x05, 0x55, 0x55, 0x55, 0x55, 0x55};
      sendCANFrame(fcTxId, fc, 8);
      break;
    }
  }

  if (totalLen < 0) return -1;

  uint8_t expectedSeq = 1;
  start = millis();
  while (copied < totalLen && copied < maxOut && (millis() - start) < 350) {
    if (twai_receive(&rx, pdMS_TO_TICKS(5)) != ESP_OK) continue;
    if (rx.identifier != respId) continue;
    if ((rx.data[0] & 0xF0) == 0x20 && (rx.data[0] & 0x0F) == (expectedSeq & 0x0F)) {
      for (int i = 1; i < 8 && copied < totalLen && copied < maxOut; i++) {
        outBuf[copied++] = rx.data[i];
      }
      expectedSeq++;
      start = millis();
    }
  }
  if (outRespId) *outRespId = respId;
  return copied;
}

// ============================================================
// RESCAN / UDS / DTC / VIN / SNIFFER
// ============================================================
#define MAX_SUPPORTED 80
#define MAX_MODULES 24
struct ModuleInfo {
  uint32_t reqId;
  uint32_t respId;
  const char* label;
  char partNo[24];
};

const char* guessVwModuleLabel(uint32_t reqId) {
  switch (reqId) {
    case 0x7E0: return "Motor (ECU)";
    case 0x7E1: return "Cambio (TCU)";
    case 0x710: return "Gateway (J533)";
    case 0x713: return "ABS / ESC";
    case 0x714: return "Painel (Cluster)";
    case 0x70E: return "BCM / Central Eletrica";
    case 0x712: return "Direcao Eletrica";
    case 0x715: return "Airbag";
    case 0x746: return "Ar-Condicionado";
    case 0x767: return "Multimidia";
    case 0x773: return "Multimidia";
    default:    return "Modulo CAN";
  }
}

void scanSupportedPidsMode01(uint8_t* outPids, int* outCount, bool* hasGear) {
  int count = 0;
  bool gearFound = false;
  uint8_t payload[8] = {0x02, 0x01, 0x00, 0x55, 0x55, 0x55, 0x55, 0x55};
  uint8_t bases[] = {0x00, 0x20, 0x40, 0x60, 0x80, 0xA0, 0xC0, 0xE0};

  for (int b = 0; b < 8; b++) {
    uint8_t basePid = bases[b];
    payload[2] = basePid;
    sendCANFrame(0x7DF, payload, 8);

    OBDResponse resp;
    if (!waitForResponse(0x01, basePid, resp, 40)) break;

    uint32_t mask = ((uint32_t)resp.data[3] << 24) | ((uint32_t)resp.data[4] << 16) |
                    ((uint32_t)resp.data[5] << 8)  |  (uint32_t)resp.data[6];

    for (int bit = 0; bit < 31; bit++) {
      if (mask & (0x80000000UL >> bit)) {
        uint8_t pid = basePid + bit + 1;
        if (count < MAX_SUPPORTED) outPids[count++] = pid;
        if (pid == 0xA4) gearFound = true;
      }
    }
    bool moreSupported = (mask & 0x00000001UL) != 0;
    if (!moreSupported) break;
    vTaskDelay(pdMS_TO_TICKS(1));
  }
  *outCount = count;
  *hasGear = gearFound;
}

void readUdsPartNumber(uint32_t reqId, uint32_t expectedRespId, char* outPart, int maxLen) {
  outPart[0] = 0;
  uint8_t req[3] = {0x22, 0xF1, 0x87};
  uint8_t resp[48];
  int n = isoTpQuery(reqId, req, 3, resp, sizeof(resp), NULL, 80, NULL, expectedRespId);
  if (n > 3 && resp[0] == 0x62 && resp[1] == 0xF1 && resp[2] == 0x87) {
    int p = 0;
    for (int i = 3; i < n && p < maxLen - 1; i++) {
      char c = (char)resp[i];
      if (c >= 0x20 && c <= 0x7E) outPart[p++] = c;
    }
    while (p > 0 && outPart[p - 1] == ' ') p--;
    outPart[p] = 0;
  }
}

void scanPhysicalModules(ModuleInfo* outModules, int* outCount) {
  int count = 0;
  // Passo 1: ECU/TCU OBD-II (0x7E0..0x7E7) -> resposta fisica obrigatoria modId + 8
  uint8_t obdReq[8] = {0x02, 0x01, 0x00, 0x55, 0x55, 0x55, 0x55, 0x55};
  for (uint32_t modId = 0x7E0; modId <= 0x7E7 && count < MAX_MODULES; modId++) {
    twai_message_t rx;
    while (twai_receive(&rx, 0) == ESP_OK) {}

    sendCANFrame(modId, obdReq, 8);
    uint32_t expectedRx = modId + 8;
    uint32_t start = millis();
    while ((millis() - start) < 12) {
      if (twai_receive(&rx, pdMS_TO_TICKS(2)) == ESP_OK) {
        if (rx.identifier != expectedRx) continue;
        uint8_t sid = rx.data[1];
        if (sid == 0x41 || sid == 0x7E || sid == 0x7F) {
          outModules[count].reqId = modId;
          outModules[count].respId = rx.identifier;
          outModules[count].label = guessVwModuleLabel(modId);
          outModules[count].partNo[0] = 0;
          count++;
          break;
        }
      }
    }
  }

  // Passo 2: Modulos VW MQB UDS (0x701..0x7DE) -> padrao fisico respId = modId + 0x6A
  uint8_t udsTp[8] = {0x02, 0x3E, 0x00, 0x55, 0x55, 0x55, 0x55, 0x55};
  for (uint32_t modId = 0x701; modId <= 0x7DE && count < MAX_MODULES; modId++) {
    twai_message_t rx;
    while (twai_receive(&rx, 0) == ESP_OK) {}

    sendCANFrame(modId, udsTp, 8);
    uint32_t expectedRx = modId + 0x6A;
    uint32_t start = millis();
    while ((millis() - start) < 12) {
      if (twai_receive(&rx, pdMS_TO_TICKS(2)) == ESP_OK) {
        if (rx.identifier != expectedRx) continue;
        bool dupResp = false;
        for (int k = 0; k < count; k++) {
          if (outModules[k].respId == rx.identifier) { dupResp = true; break; }
        }
        if (dupResp) continue;
        uint8_t sid = rx.data[1];
        if (sid == 0x7E || sid == 0x7F) {
          outModules[count].reqId = modId;
          outModules[count].respId = rx.identifier;
          outModules[count].label = guessVwModuleLabel(modId);
          outModules[count].partNo[0] = 0;
          count++;
          break;
        }
      }
    }
  }

  for (int i = 0; i < count; i++) {
    readUdsPartNumber(outModules[i].reqId, outModules[i].respId, outModules[i].partNo, sizeof(outModules[i].partNo));
  }
  *outCount = count;
  dbgLog("Scan modulos concluido: %d modulo(s)", count);
}

void cleanAsciiStr(const uint8_t* src, int len, char* dst, int maxDst) {
  int p = 0;
  for (int i = 0; i < len && p < maxDst - 1; i++) {
    char c = (char)src[i];
    if (c >= 0x20 && c <= 0x7E) dst[p++] = c;
  }
  while (p > 0 && dst[p - 1] == ' ') p--;
  dst[p] = 0;
}

bool queryVin(char* outVin) {
  uint8_t req[2] = {0x09, 0x02};
  uint8_t raw[32];
  int n = isoTpQuery(0x7DF, req, 2, raw, sizeof(raw), NULL, 250);
  // Resposta Modo 09 PID 02: [0x49][0x02][N_items(0x01)][17 bytes VIN]
  if (n < 20 || raw[0] != 0x49 || raw[1] != 0x02) return false;
  cleanAsciiStr(&raw[3], 17, outVin, 18);
  return strlen(outVin) >= 10;
}

void queryVehicleInfoExtra(char* outCalId, char* outEcuName) {
  outCalId[0] = 0;
  outEcuName[0] = 0;
  uint8_t raw[40];

  uint8_t reqCal[2] = {0x09, 0x04};
  int nCal = isoTpQuery(0x7DF, reqCal, 2, raw, sizeof(raw), NULL, 220);
  if (nCal > 3 && raw[0] == 0x49 && raw[1] == 0x04) {
    cleanAsciiStr(&raw[3], nCal - 3, outCalId, 24);
  }

  uint8_t reqEcu[2] = {0x09, 0x0A};
  int nEcu = isoTpQuery(0x7DF, reqEcu, 2, raw, sizeof(raw), NULL, 220);
  if (nEcu > 3 && raw[0] == 0x49 && raw[1] == 0x0A) {
    cleanAsciiStr(&raw[3], nEcu - 3, outEcuName, 24);
  }
}

void decodeDtcCode(uint8_t b1, uint8_t b2, char* out) {
  static const char prefixes[4] = {'P', 'C', 'B', 'U'};
  out[0] = prefixes[(b1 >> 6) & 0x03];
  snprintf(&out[1], 5, "%X%X%02X", (b1 >> 4) & 0x03, b1 & 0x0F, b2);
}

void performDtcRead(uint8_t mode) {
  uint8_t req[1] = {mode};
  uint8_t raw[64];
  int n = isoTpQuery(0x7DF, req, 1, raw, sizeof(raw), NULL, 250);

  // Checa MIL atual via Modo 01 PID 01
  bool milOn = false;
  uint8_t milReq[8] = {0x02, 0x01, 0x01, 0x55, 0x55, 0x55, 0x55, 0x55};
  sendCANFrame(0x7DF, milReq, 8);
  OBDResponse milResp;
  if (waitForResponse(0x01, 0x01, milResp, 25)) {
    milOn = (milResp.data[3] & 0x80) != 0;
  }

  JsonDocument doc;
  doc["type"] = "dtcResult";
  char modeStr[4];
  snprintf(modeStr, sizeof(modeStr), "%02X", mode);
  doc["mode"] = modeStr;
  doc["mil"] = milOn;
  doc["ok"] = (n >= 1);
  JsonArray arr = doc["dtcs"].to<JsonArray>();

  if (n >= 2 && raw[0] == (mode + 0x40)) {
    // Modo 03/07/0A em CAN (ISO 15765-4): [sid][count_or_dtc_msb]...
    // Se numero de bytes apos sid for impar, raw[1] e' contagem de DTCs (CAN)
    int startIdx = (n >= 2 && ((n - 1) % 2 != 0)) ? 2 : 1;
    for (int i = startIdx; i + 1 < n; i += 2) {
      uint8_t b1 = raw[i];
      uint8_t b2 = raw[i + 1];
      if (b1 == 0 && b2 == 0) continue;
      char code[8];
      decodeDtcCode(b1, b2, code);
      arr.add(String(code));
    }
  }

  String out;
  serializeJson(doc, out);
  enqueueWsTxt(out);
}

void performClearDtc() {
  uint8_t req[8] = {0x01, 0x04, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55};
  twai_message_t rx;
  while (twai_receive(&rx, 0) == ESP_OK) {}

  bool ok = false;
  if (sendCANFrame(0x7DF, req, 8)) {
    uint32_t start = millis();
    while ((millis() - start) < 150) {
      if (twai_receive(&rx, pdMS_TO_TICKS(5)) == ESP_OK) {
        if (rx.data[1] == 0x44) { ok = true; break; }
      }
    }
  }

  JsonDocument doc;
  doc["type"] = "clearResult";
  doc["ok"] = ok;
  String out;
  serializeJson(doc, out);
  enqueueWsTxt(out);
}

void performVinQuery() {
  char vin[18] = {0};
  char calId[24] = {0};
  char ecuName[24] = {0};
  bool vinOk = queryVin(vin);
  queryVehicleInfoExtra(calId, ecuName);

  JsonDocument doc;
  doc["type"] = "vinResult";
  doc["vin"] = vinOk ? String(vin) : String("indisponivel");
  doc["calId"] = calId[0] ? String(calId) : String("indisponivel");
  doc["ecuName"] = ecuName[0] ? String(ecuName) : String("indisponivel");
  String out;
  serializeJson(doc, out);
  enqueueWsTxt(out);
}

struct SniffEntry {
  uint32_t id;
  uint16_t count;
  uint8_t len;
  uint8_t data[8];
};

void performSniff() {
  static SniffEntry entries[32];
  int numEntries = 0;

  twai_message_t rx;
  while (twai_receive(&rx, 0) == ESP_OK) {}

  uint32_t start = millis();
  while ((millis() - start) < 2000) {
    if (twai_receive(&rx, pdMS_TO_TICKS(10)) == ESP_OK) {
      int idx = -1;
      for (int i = 0; i < numEntries; i++) {
        if (entries[i].id == rx.identifier) { idx = i; break; }
      }
      if (idx < 0 && numEntries < 32) {
        idx = numEntries++;
        entries[idx].id = rx.identifier;
        entries[idx].count = 0;
      }
      if (idx >= 0) {
        entries[idx].count++;
        entries[idx].len = rx.data_length_code;
        memcpy(entries[idx].data, rx.data, 8);
      }
    }
  }

  JsonDocument doc;
  doc["type"] = "sniffResult";
  JsonArray arr = doc["frames"].to<JsonArray>();
  for (int i = 0; i < numEntries; i++) {
    JsonObject f = arr.add<JsonObject>();
    char idStr[10], hexStr[28];
    snprintf(idStr, sizeof(idStr), "0x%03X", entries[i].id);
    int pos = 0;
    for (int j = 0; j < entries[i].len && j < 8; j++) {
      pos += snprintf(hexStr + pos, sizeof(hexStr) - pos, "%02X ", entries[i].data[j]);
    }
    if (pos > 0) hexStr[pos - 1] = 0;
    else hexStr[0] = 0;
    f["id"] = idStr;
    f["cnt"] = entries[i].count;
    f["data"] = hexStr;
  }
  String out;
  serializeJson(doc, out);
  enqueueWsTxt(out);
}

uint8_t lastSupportedPids[MAX_SUPPORTED];
int lastSupportedCount = 0;
bool lastHasRealGear = false;

void performRescan(bool deep, bool isAuto = false) {
  bool hasGear = false;
  uint8_t supported[MAX_SUPPORTED];
  int supportedCount = 0;
  scanSupportedPidsMode01(supported, &supportedCount, &hasGear);

  static ModuleInfo modules[MAX_MODULES];
  int moduleCount = 0;
  char vin[18] = {0};
  bool vinOk = false;

  if (deep) {
    scanPhysicalModules(modules, &moduleCount);
    vinOk = queryVin(vin);
  }

  memcpy(lastSupportedPids, supported, supportedCount);
  lastSupportedCount = supportedCount;
  lastHasRealGear = hasGear;

  JsonDocument doc;
  doc["type"] = "rescanResult";
  doc["auto"] = isAuto;
  doc["hasRealGear"] = hasGear;
  JsonArray pidsArr = doc["supportedPids"].to<JsonArray>();
  for (int i = 0; i < supportedCount; i++) {
    char buf[3];
    snprintf(buf, sizeof(buf), "%02X", supported[i]);
    pidsArr.add(String(buf));
  }
  if (deep) {
    doc["vin"] = vinOk ? String(vin) : String("indisponivel");
    JsonArray modArr = doc["modules"].to<JsonArray>();
    for (int i = 0; i < moduleCount; i++) {
      JsonObject m = modArr.add<JsonObject>();
      char rq[8], rp[8];
      snprintf(rq, sizeof(rq), "0x%03X", modules[i].reqId);
      snprintf(rp, sizeof(rp), "0x%03X", modules[i].respId);
      m["req"] = rq;
      m["resp"] = rp;
      m["name"] = modules[i].label;
      if (modules[i].partNo[0]) m["part"] = modules[i].partNo;
    }
  }
  String out;
  serializeJson(doc, out);
  if (!deep && supportedCount > 0 && wsOutMutex) {
    if (xSemaphoreTake(wsOutMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
      cachedRescanJson = out;
      xSemaphoreGive(wsOutMutex);
    }
  }
  enqueueWsTxt(out);

  uint8_t prevActive[MAX_ACTIVE];
  int prevCount = getActivePids(prevActive);
  uint8_t filtered[MAX_ACTIVE];
  int filteredCount = 0;
  for (int i = 0; i < prevCount; i++) {
    if (findUdsIndexByVid(prevActive[i]) >= 0) {
      filtered[filteredCount++] = prevActive[i];
      continue;
    }
    for (int j = 0; j < supportedCount; j++) {
      if (prevActive[i] == supported[j]) {
        filtered[filteredCount++] = prevActive[i];
        break;
      }
    }
  }
  if (filteredCount > 0) setActivePids(filtered, filteredCount);
}

bool queryUdsDid(uint32_t txId, uint16_t did, uint8_t* outData, int maxData,
                 int* outLen, uint32_t timeoutMs = 25, uint8_t* outNrc = NULL) {
  if (outLen) *outLen = 0;
  uint8_t req[3] = {0x22, (uint8_t)(did >> 8), (uint8_t)(did & 0xFF)};
  uint8_t resp[48];
  int n = isoTpQuery(txId, req, 3, resp, sizeof(resp), NULL, timeoutMs, outNrc);
  if (n >= 3 && resp[0] == 0x62 && resp[1] == req[1] && resp[2] == req[2]) {
    int payLen = n - 3;
    int copyLen = payLen > maxData ? maxData : payLen;
    if (copyLen > 0) memcpy(outData, &resp[3], copyLen);
    if (outLen) *outLen = copyLen;
    return true;
  }
  return false;
}

void tryOpenExtendedSession(uint32_t txId) {
  uint8_t req[2] = {0x10, 0x03};
  uint8_t resp[16];
  isoTpQuery(txId, req, 2, resp, sizeof(resp), NULL, 40, NULL);
}

void performUdsScan() {
  JsonDocument doc;
  doc["type"] = "udsScanResult";
  JsonArray vidsArr  = doc["supportedVids"].to<JsonArray>();
  JsonArray itemsArr = doc["items"].to<JsonArray>();

  uint32_t extSessionTriedTx[8];
  int extTriedCount = 0;

  for (int i = 0; i < NUM_UDS_PARAMS; i++) {
    uint8_t data[32];
    int dLen = 0;
    uint8_t nrc = 0;
    uint32_t txId = UDS_TABLE[i].txId;
    bool ok = queryUdsDid(txId, UDS_TABLE[i].did, data, sizeof(data), &dLen, 35, &nrc);

    if (!ok && (nrc == 0x7E || nrc == 0x7F || nrc == 0x31 || nrc == 0x22)) {
      bool tried = false;
      for (int t = 0; t < extTriedCount; t++) {
        if (extSessionTriedTx[t] == txId) { tried = true; break; }
      }
      if (!tried && extTriedCount < 8) {
        extSessionTriedTx[extTriedCount++] = txId;
        tryOpenExtendedSession(txId);
        ok = queryUdsDid(txId, UDS_TABLE[i].did, data, sizeof(data), &dLen, 35, NULL);
      }
    }

    if (ok && dLen > 0) {
      float val = 0.0f;
      bool valid = decodeUdsPIDValid(UDS_TABLE[i].vid, data, dLen, &val);
      char vidHex[4], txHex[8], didHex[8], rawHex[64];
      snprintf(vidHex, sizeof(vidHex), "%02X", UDS_TABLE[i].vid);
      snprintf(txHex,  sizeof(txHex),  "0x%03X", txId);
      snprintf(didHex, sizeof(didHex), "%04X", UDS_TABLE[i].did);

      int pos = 0;
      for (int b = 0; b < dLen && b < 16 && pos < (int)sizeof(rawHex) - 4; b++) {
        pos += snprintf(rawHex + pos, sizeof(rawHex) - pos, "%02X ", data[b]);
      }
      if (pos > 0) rawHex[pos - 1] = 0;
      else rawHex[0] = 0;

      if (valid) vidsArr.add(String(vidHex));
      JsonObject it = itemsArr.add<JsonObject>();
      it["vid"]   = vidHex;
      it["tx"]    = txHex;
      it["did"]   = didHex;
      it["name"]  = UDS_TABLE[i].name;
      it["val"]   = val;
      it["raw"]   = rawHex;
      it["valid"] = valid;
    }
    vTaskDelay(pdMS_TO_TICKS(1));
  }

  String out;
  serializeJson(doc, out);
  enqueueWsTxt(out);
}

void formatHexBytes(const uint8_t* data, int len, int maxBytes, char* out, int outSize) {
  int pos = 0;
  for (int b = 0; b < len && b < maxBytes && pos < outSize - 4; b++) {
    pos += snprintf(out + pos, outSize - pos, "%02X ", data[b]);
  }
  if (pos > 0) out[pos - 1] = 0;
  else out[0] = 0;
}

void performMultiPidTest() {
  uint8_t singleFrame[8] = {0x02, 0x01, 0x0C, 0x55, 0x55, 0x55, 0x55, 0x55};
  twai_message_t rx;
  while (twai_receive(&rx, 0) == ESP_OK) {}
  uint32_t t0 = micros();
  sendCANFrame(0x7DF, singleFrame, 8);
  OBDResponse singleResp;
  bool singleOk = waitForResponse(0x01, 0x0C, singleResp, 40);
  uint32_t singleUs = singleOk ? (micros() - t0) : 0;

  static const uint8_t req2[] = {0x01, 0x0C, 0x0D};
  static const uint8_t req3[] = {0x01, 0x0C, 0x0D, 0x04};
  static const uint8_t req6[] = {0x01, 0x0C, 0x0D, 0x04, 0x0B, 0x11, 0x0E};
  const uint8_t* reqs[] = {req2, req3, req6};
  const uint8_t lens[]  = {sizeof(req2), sizeof(req3), sizeof(req6)};
  const int counts[]    = {2, 3, 6};

  JsonDocument doc;
  doc["type"] = "multiPidResult";
  doc["singleUs"] = singleUs;
  JsonArray arr = doc["tests"].to<JsonArray>();

  uint8_t resp[48];
  for (int i = 0; i < 3; i++) {
    uint32_t start = micros();
    int n = isoTpQuery(0x7DF, reqs[i], lens[i], resp, sizeof(resp), NULL, 120);
    uint32_t us = micros() - start;
    bool ok = (n > 1 && resp[0] == 0x41);
    char rawHex[80];
    formatHexBytes(resp, (n > 0) ? n : 0, 24, rawHex, sizeof(rawHex));

    JsonObject t = arr.add<JsonObject>();
    t["n"] = counts[i];
    t["ok"] = ok;
    t["us"] = us;
    t["len"] = (n > 0) ? n : 0;
    t["raw"] = rawHex;
    vTaskDelay(pdMS_TO_TICKS(5));
  }

  String out;
  serializeJson(doc, out);
  enqueueWsTxt(out);
}

void readUdsAsciiDid(uint32_t txId, uint32_t expectedRespId, uint16_t did, char* outStr, int maxLen) {
  outStr[0] = 0;
  uint8_t req[3] = {0x22, (uint8_t)(did >> 8), (uint8_t)(did & 0xFF)};
  uint8_t resp[48];
  int n = isoTpQuery(txId, req, 3, resp, sizeof(resp), NULL, 60, NULL, expectedRespId);
  if (n > 3 && resp[0] == 0x62 && resp[1] == req[1] && resp[2] == req[2]) {
    cleanAsciiStr(&resp[3], n - 3, outStr, maxLen);
  }
}

void performControlProbe() {
  float curSpeed = 0.0f;
  portENTER_CRITICAL(&statsMux);
  curSpeed = livePerf.speedReal;
  portEXIT_CRITICAL(&statsMux);

  JsonDocument doc;
  doc["type"] = "controlProbeResult";
  if (curSpeed >= 1.0f) {
    doc["ok"] = false;
    doc["err"] = "Carro em movimento! Pare o veiculo (0 km/h) antes de sondar.";
    String out;
    serializeJson(doc, out);
    enqueueWsTxt(out);
    return;
  }

  doc["ok"] = true;
  JsonArray mods = doc["modules"].to<JsonArray>();
  const uint32_t txIds[2]   = {0x70E, 0x714};
  const uint32_t respIds[2] = {0x778, 0x77E};
  const char* names[2]      = {"BCM / Central Eletrica", "Painel (Cluster)"};

  for (int i = 0; i < 2; i++) {
    uint32_t tx = txIds[i];
    uint32_t rxExpected = respIds[i];
    char part[24], sw[16], hw[16];
    readUdsAsciiDid(tx, rxExpected, 0xF187, part, sizeof(part));
    readUdsAsciiDid(tx, rxExpected, 0xF189, sw, sizeof(sw));
    readUdsAsciiDid(tx, rxExpected, 0xF191, hw, sizeof(hw));

    uint8_t extReq[2] = {0x10, 0x03};
    uint8_t tmp[16];
    uint8_t extNrc = 0;
    int extN = isoTpQuery(tx, extReq, 2, tmp, sizeof(tmp), NULL, 60, &extNrc, rxExpected);
    bool extOk = (extN >= 2 && tmp[0] == 0x50);

    // Sonda passiva: 0x2F DID 0x0000 controlOption 0x00 (ReturnControlToECU — nao aciona nenhuma saida)
    uint8_t ioReq[4] = {0x2F, 0x00, 0x00, 0x00};
    uint8_t ioNrc = 0;
    int ioN = isoTpQuery(tx, ioReq, 4, tmp, sizeof(tmp), NULL, 60, &ioNrc, rxExpected);
    bool ioOk = (ioN >= 1 && tmp[0] == 0x6F);

    if (extOk) {
      uint8_t defReq[2] = {0x10, 0x01};
      isoTpQuery(tx, defReq, 2, tmp, sizeof(tmp), NULL, 40, NULL, rxExpected);
    }

    char txHex[8];
    snprintf(txHex, sizeof(txHex), "0x%03X", tx);
    JsonObject m = mods.add<JsonObject>();
    m["tx"] = txHex;
    m["name"] = names[i];
    m["part"] = part;
    m["sw"] = sw;
    m["hw"] = hw;
    m["extOk"] = extOk;
    m["extNrc"] = extNrc;
    m["ioOk"] = ioOk;
    m["ioNrc"] = ioNrc;
  }

  String out;
  serializeJson(doc, out);
  enqueueWsTxt(out);
  dbgLog("Sonda 0x2F concluida");
}

// ============================================================
// Scanner Passivo em Streaming (0000..FFFF) sem bloqueio
// ============================================================
struct FullScanJob {
  bool active;
  uint8_t mode;      // 0=22, 1=2F passivo, 2=31 passivo
  uint32_t txId;
  uint32_t respId;
  uint32_t startDid;
  uint32_t endDid;
  uint32_t curDid;
  uint32_t scanned;
  uint32_t hitCount;
  uint32_t lastTpMs;
  uint32_t lastSpeedChkMs;
  uint32_t lastProgMs;
  bool extOpened;
};

const char* fullScanModeStr(uint8_t m) {
  if (m == 1) return "2F";
  if (m == 2) return "31";
  return "22";
}

void sendFullScanErr(const char* modeLabel, uint32_t txId, const char* errMsg) {
  JsonDocument doc;
  doc["type"] = "fullScanErr";
  doc["mode"] = modeLabel;
  char txHex[8];
  snprintf(txHex, sizeof(txHex), "0x%03X", txId);
  doc["tx"] = txHex;
  doc["err"] = errMsg;
  String out;
  serializeJson(doc, out);
  enqueueWsTxt(out);
}

void finishFullScanJob(FullScanJob& job, const char* reason) {
  if (!job.active) return;
  if (job.extOpened) {
    uint8_t defSess[2] = {0x10, 0x01};
    uint8_t tmp[8];
    isoTpQuery(job.txId, defSess, 2, tmp, sizeof(tmp), NULL, 30, NULL, job.respId);
  }
  job.active = false;
  job.extOpened = false;

  char summary[96];
  snprintf(summary, sizeof(summary), "--- %s: %lu testados, %lu achado(s) ---",
           reason, (unsigned long)job.scanned, (unsigned long)job.hitCount);
  appendScanLogLine(summary);
  dbgLog("Scan %s 0x%03X %s (%lu/%lu)", fullScanModeStr(job.mode), job.txId, reason,
         (unsigned long)job.hitCount, (unsigned long)job.scanned);

  JsonDocument doc;
  doc["type"] = "fullScanProg";
  doc["running"] = false;
  doc["reason"] = reason;
  doc["mode"] = fullScanModeStr(job.mode);
  char txHex[8], stHex[8], enHex[8], curHex[8];
  snprintf(txHex, sizeof(txHex), "0x%03X", job.txId);
  snprintf(stHex, sizeof(stHex), "%04X", (uint16_t)job.startDid);
  snprintf(enHex, sizeof(enHex), "%04X", (uint16_t)job.endDid);
  snprintf(curHex, sizeof(curHex), "%04X", (uint16_t)(job.curDid > job.endDid ? job.endDid : job.curDid));
  doc["tx"] = txHex;
  doc["start"] = stHex;
  doc["end"] = enHex;
  doc["cur"] = curHex;
  doc["total"] = (job.endDid - job.startDid) + 1;
  doc["scanned"] = job.scanned;
  doc["hitsCount"] = job.hitCount;
  String out;
  serializeJson(doc, out);
  enqueueWsTxt(out);
}

void startFullScanJob(FullScanJob& job, uint8_t mode, uint32_t txId, uint16_t startDid, uint16_t endDid) {
  if (job.active) finishFullScanJob(job, "Substituido");
  const char* mStr = fullScanModeStr(mode);

  if (txId == 0x715 || txId < 0x701 || txId > 0x7E7 || txId == 0x7DF) {
    sendFullScanErr(mStr, txId, (txId == 0x715) ? "Modulo Airbag (0x715) bloqueado por seguranca." : "Endereco TX invalido.");
    return;
  }

  if (mode != 0) {
    float curSpeed = 0.0f;
    portENTER_CRITICAL(&statsMux);
    curSpeed = livePerf.speedReal;
    portEXIT_CRITICAL(&statsMux);
    if (curSpeed >= 1.0f) {
      sendFullScanErr(mStr, txId, "Carro em movimento! Pare o veiculo (0 km/h) antes de varrer 0x2F/0x31.");
      return;
    }
  }

  if (endDid < startDid) endDid = startDid;
  uint32_t respId = (txId >= 0x7E0) ? (txId + 8) : (txId + 0x6A);

  job.active = true;
  job.mode = mode;
  job.txId = txId;
  job.respId = respId;
  job.startDid = startDid;
  job.endDid = endDid;
  job.curDid = startDid;
  job.scanned = 0;
  job.hitCount = 0;
  job.lastTpMs = millis();
  job.lastSpeedChkMs = millis();
  job.lastProgMs = millis();
  job.extOpened = false;

  char hdr[96];
  snprintf(hdr, sizeof(hdr), "Scan %s 0x%03X [%04X..%04X]", mStr, txId, startDid, endDid);
  if (dbgMutex && xSemaphoreTake(dbgMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
    scanLogText = String(hdr) + "\n";
    xSemaphoreGive(dbgMutex);
  }
  dbgLog("Iniciando %s", hdr);

  if (mode != 0) {
    uint8_t extReq[2] = {0x10, 0x03};
    uint8_t tmp[16];
    int en = isoTpQuery(txId, extReq, 2, tmp, sizeof(tmp), NULL, 40, NULL, respId);
    job.extOpened = (en >= 2 && tmp[0] == 0x50);
  }

  JsonDocument doc;
  doc["type"] = "fullScanProg";
  doc["running"] = true;
  doc["mode"] = mStr;
  char txHex[8], stHex[8], enHex[8];
  snprintf(txHex, sizeof(txHex), "0x%03X", txId);
  snprintf(stHex, sizeof(stHex), "%04X", startDid);
  snprintf(enHex, sizeof(enHex), "%04X", endDid);
  doc["tx"] = txHex;
  doc["start"] = stHex;
  doc["end"] = enHex;
  doc["cur"] = stHex;
  doc["total"] = (job.endDid - job.startDid) + 1;
  doc["scanned"] = 0;
  doc["hitsCount"] = 0;
  String out;
  serializeJson(doc, out);
  enqueueWsTxt(out);
}

void stepFullScanJob(FullScanJob& job) {
  if (!job.active) return;

  if (otaInProgress) {
    finishFullScanJob(job, "Interrompido por OTA");
    return;
  }
  if (stopFullScanReq) {
    stopFullScanReq = false;
    finishFullScanJob(job, "Cancelado pelo usuario");
    return;
  }

  uint32_t nowMs = millis();
  if (job.mode != 0 && (nowMs - job.lastSpeedChkMs) >= 500) {
    job.lastSpeedChkMs = nowMs;
    uint8_t spdReq[8] = {0x02, 0x01, 0x0D, 0x55, 0x55, 0x55, 0x55, 0x55};
    sendCANFrame(0x7DF, spdReq, 8);
    OBDResponse spdResp;
    if (waitForResponse(0x01, 0x0D, spdResp, 15)) {
      float spdReal = (float)spdResp.data[3] * TIRE_SPEED_FACTOR;
      if (spdReal >= 1.0f) {
        finishFullScanJob(job, "ABORTADO: carro em movimento!");
        return;
      }
    }
  }

  if (job.extOpened && (nowMs - job.lastTpMs) >= 1200) {
    uint8_t tp[8] = {0x02, 0x3E, 0x80, 0x55, 0x55, 0x55, 0x55, 0x55};
    sendCANFrame(job.txId, tp, 8);
    job.lastTpMs = nowMs;
  }

  JsonDocument doc;
  doc["type"] = "fullScanProg";
  JsonArray newHits = doc["newHits"].to<JsonArray>();
  int newHitCount = 0;

  for (int k = 0; k < 32 && job.curDid <= job.endDid; k++) {
    uint16_t did = (uint16_t)job.curDid;
    uint8_t hi = (uint8_t)(did >> 8);
    uint8_t lo = (uint8_t)(did & 0xFF);
    uint8_t resp[40];
    uint8_t nrc = 0;
    int n = -1;
    bool hit = false;
    char hitLine[80];
    hitLine[0] = 0;

    if (job.mode == 0) { // UDS 0x22
      uint8_t req[3] = {0x22, hi, lo};
      n = isoTpQuery(job.txId, req, 3, resp, sizeof(resp), NULL, 12, &nrc, job.respId);
      if (n < 0 && !job.extOpened && (nrc == 0x7E || nrc == 0x7F)) {
        uint8_t extReq[2] = {0x10, 0x03};
        uint8_t tmp[16];
        int en = isoTpQuery(job.txId, extReq, 2, tmp, sizeof(tmp), NULL, 40, NULL, job.respId);
        job.extOpened = (en >= 2 && tmp[0] == 0x50);
        job.lastTpMs = millis();
        n = isoTpQuery(job.txId, req, 3, resp, sizeof(resp), NULL, 14, &nrc, job.respId);
      }
      if (n > 3 && resp[0] == 0x62 && resp[1] == hi && resp[2] == lo) {
        int dLen = n - 3;
        char rawHex[48];
        formatHexBytes(&resp[3], dLen, 12, rawHex, sizeof(rawHex));
        snprintf(hitLine, sizeof(hitLine), "[%04X] (%dB): %s", did, dLen, rawHex);
        hit = true;
      }
    } else if (job.mode == 1) { // UDS 0x2F passivo (0x00 ReturnControlToECU)
      uint8_t req[4] = {0x2F, hi, lo, 0x00};
      n = isoTpQuery(job.txId, req, 4, resp, sizeof(resp), NULL, 12, &nrc, job.respId);
      if (n >= 1 && resp[0] == 0x6F) {
        char rawHex[36];
        formatHexBytes(resp, n, 8, rawHex, sizeof(rawHex));
        snprintf(hitLine, sizeof(hitLine), "[%04X] OK (0x6F) | %s", did, rawHex);
        hit = true;
      } else if (nrc != 0 && nrc != 0x31) {
        snprintf(hitLine, sizeof(hitLine), "[%04X] NRC 0x%02X", did, nrc);
        hit = true;
      }
    } else { // UDS 0x31 passivo (0x03 requestRoutineResults)
      uint8_t req[4] = {0x31, 0x03, hi, lo};
      n = isoTpQuery(job.txId, req, 4, resp, sizeof(resp), NULL, 12, &nrc, job.respId);
      if (n >= 1 && resp[0] == 0x71) {
        char rawHex[36];
        formatHexBytes(resp, n, 8, rawHex, sizeof(rawHex));
        snprintf(hitLine, sizeof(hitLine), "[%04X] OK (0x71) | %s", did, rawHex);
        hit = true;
      } else if (nrc != 0 && nrc != 0x31) {
        snprintf(hitLine, sizeof(hitLine), "[%04X] NRC 0x%02X", did, nrc);
        hit = true;
      }
    }

    if (hit) {
      job.hitCount++;
      appendScanLogLine(hitLine);
      newHits.add(String(hitLine));
      newHitCount++;
    }
    job.scanned++;
    job.curDid++;
  }

  if (job.curDid > job.endDid) {
    if (newHitCount > 0) {
      doc["running"] = true;
      doc["mode"] = fullScanModeStr(job.mode);
      char txHex[8], stHex[8], enHex[8], curHex[8];
      snprintf(txHex, sizeof(txHex), "0x%03X", job.txId);
      snprintf(stHex, sizeof(stHex), "%04X", (uint16_t)job.startDid);
      snprintf(enHex, sizeof(enHex), "%04X", (uint16_t)job.endDid);
      snprintf(curHex, sizeof(curHex), "%04X", (uint16_t)job.endDid);
      doc["tx"] = txHex;
      doc["start"] = stHex;
      doc["end"] = enHex;
      doc["cur"] = curHex;
      doc["total"] = (job.endDid - job.startDid) + 1;
      doc["scanned"] = job.scanned;
      doc["hitsCount"] = job.hitCount;
      String out;
      serializeJson(doc, out);
      enqueueWsTxt(out);
    }
    finishFullScanJob(job, "Concluido");
    return;
  }

  if (newHitCount > 0 || (millis() - job.lastProgMs) >= 400) {
    doc["running"] = true;
    doc["mode"] = fullScanModeStr(job.mode);
    char txHex[8], stHex[8], enHex[8], curHex[8];
    snprintf(txHex, sizeof(txHex), "0x%03X", job.txId);
    snprintf(stHex, sizeof(stHex), "%04X", (uint16_t)job.startDid);
    snprintf(enHex, sizeof(enHex), "%04X", (uint16_t)job.endDid);
    snprintf(curHex, sizeof(curHex), "%04X", (uint16_t)job.curDid);
    doc["tx"] = txHex;
    doc["start"] = stHex;
    doc["end"] = enHex;
    doc["cur"] = curHex;
    doc["total"] = (job.endDid - job.startDid) + 1;
    doc["scanned"] = job.scanned;
    doc["hitsCount"] = job.hitCount;
    String out;
    serializeJson(doc, out);
    enqueueWsTxt(out);
    job.lastProgMs = millis();
  }
}

uint8_t getPidDataLen(uint8_t pid) {
  switch (pid) {
    case 0x01:
    case 0x24:
    case 0x25:
    case 0x26:
    case 0x27:
    case 0x34:
    case 0x35:
    case 0x41:
    case 0x4F:
    case 0xA4:
    case 0xA6:
      return 4;
    case 0x03:
    case 0x0C:
    case 0x10:
    case 0x14:
    case 0x15:
    case 0x16:
    case 0x17:
    case 0x18:
    case 0x19:
    case 0x1A:
    case 0x1B:
    case 0x1F:
    case 0x21:
    case 0x22:
    case 0x23:
    case 0x31:
    case 0x32:
    case 0x3C:
    case 0x3D:
    case 0x42:
    case 0x43:
    case 0x44:
    case 0x4D:
    case 0x4E:
    case 0x53:
    case 0x59:
    case 0x5D:
    case 0x5E:
    case 0x63:
      return 2;
    default:
      return (findParamIndexByPid(pid) >= 0) ? 1 : 0;
  }
}

void applyDecodedPid(uint8_t pid, const uint8_t* data, float* writeBuf, bool& triggerAutoScan) {
  int idx = findParamIndexByPid(pid);
  if (idx < 0) return;

  float val = decodePID(pid, data);
  writeBuf[idx] = val;
  paramHasVal[idx] = true;

  if (pid == 0x0D) {
    updateSpeedTelemetryAndTimer(val);
  } else if (pid == 0x0C) {
    if (!autoScanDone) {
      autoScanDone = true;
      triggerAutoScan = true;
    }
    uint32_t nowMs = millis();
    if (val > stats.maxRpm) {
      portENTER_CRITICAL(&statsMux);
      stats.maxRpm = val;
      portEXIT_CRITICAL(&statsMux);
      statsDirty = true;
    }
    if (prevRpmMs > 0 && val >= 400.0f) {
      uint32_t dtMs = nowMs - prevRpmMs;
      if (dtMs > 0 && dtMs < 5000) {
        portENTER_CRITICAL(&statsMux);
        stats.totalHours += dtMs / 3600000.0f;
        portEXIT_CRITICAL(&statsMux);
        statsDirty = true;
      }
    }
    prevRpmMs = nowMs;
  } else if (pid == 0x05) {
    if (val > stats.maxCoolant && val < 200.0f) {
      portENTER_CRITICAL(&statsMux);
      stats.maxCoolant = val;
      portEXIT_CRITICAL(&statsMux);
      statsDirty = true;
    }
  }
}

int queryMultiPidBatch(const uint8_t* pids, int count, float* writeBuf, bool& triggerAutoScan) {
  if (count < 2 || count > 6) return 0;
  uint8_t req[7];
  req[0] = 0x01;
  for (int i = 0; i < count; i++) req[1 + i] = pids[i];

  uint8_t resp[48];
  int n = isoTpQuery(0x7DF, req, (uint8_t)(1 + count), resp, sizeof(resp), NULL, 40);
  if (n < 2 || resp[0] != 0x41) return 0;

  int decoded = 0;
  int pos = 1;
  while (pos < n) {
    uint8_t p = resp[pos++];
    uint8_t dLen = getPidDataLen(p);
    if (dLen == 0 || (pos + dLen) > n) break;
    applyDecodedPid(p, &resp[pos], writeBuf, triggerAutoScan);
    pos += dLen;
    decoded++;
  }
  return decoded;
}

// ============================================================
// Controle de Saidas UDS 0x2F & Modo Apresentacao (Light Show)
// ============================================================
struct IoCtrlJob {
  uint8_t mode; // 0=IDLE, 1=PULSE, 2=SHOW
  uint32_t startedMs;
  uint32_t endMs;
  uint32_t lastStepMs;
  uint32_t lastTpMs;
  uint32_t lastSpdChkMs;
  uint8_t pattern;
  uint16_t stepMs;
  int itemCount;
  IoShowItem items[MAX_SHOW_ITEMS];
  bool itemOn[MAX_SHOW_ITEMS];
  bool extOpenBcm;
  bool extOpenCluster;
  int stepIdx;
  int dir;
};

bool isAllowedIoTx(uint32_t txId) {
  // Whitelist estrita: somente BCM (0x70E) e Painel (0x714). Airbag 0x715 e powertrain bloqueados.
  return (txId == 0x70E || txId == 0x714);
}

uint32_t getIoRespId(uint32_t txId) {
  return txId + 0x6A;
}

bool checkVehicleStoppedNow() {
  float cachedSpd = 0.0f;
  portENTER_CRITICAL(&statsMux);
  cachedSpd = livePerf.speedReal;
  portEXIT_CRITICAL(&statsMux);
  if (cachedSpd >= 1.0f) return false;

  uint8_t spdReq[8] = {0x02, 0x01, 0x0D, 0x55, 0x55, 0x55, 0x55, 0x55};
  sendCANFrame(0x7DF, spdReq, 8);
  OBDResponse spdResp;
  if (waitForResponse(0x01, 0x0D, spdResp, 20)) {
    float spdReal = (float)spdResp.data[3] * TIRE_SPEED_FACTOR;
    if (spdReal >= 1.0f) return false;
  }
  return true;
}

void ensureIoExtSession(IoCtrlJob& job, uint32_t txId) {
  bool alreadyOpen = (txId == 0x70E) ? job.extOpenBcm : (txId == 0x714 ? job.extOpenCluster : false);
  if (alreadyOpen) return;

  uint8_t extReq[2] = {0x10, 0x03};
  uint8_t tmp[16];
  int en = isoTpQuery(txId, extReq, 2, tmp, sizeof(tmp), NULL, 40, NULL, getIoRespId(txId));
  if (en >= 2 && tmp[0] == 0x50) {
    if (txId == 0x70E) job.extOpenBcm = true;
    else if (txId == 0x714) job.extOpenCluster = true;
  }
}

bool send2fReturn(uint32_t txId, uint16_t did) {
  if (!isAllowedIoTx(txId)) return false;
  uint8_t req[4] = {0x2F, (uint8_t)(did >> 8), (uint8_t)(did & 0xFF), 0x00};
  uint8_t resp[16];
  int n = isoTpQuery(txId, req, 4, resp, sizeof(resp), NULL, 25, NULL, getIoRespId(txId));
  return (n >= 1 && resp[0] == 0x6F);
}

static const uint8_t IO_PATS_1B[10] = {0x64, 0x01, 0x02, 0x03, 0xC8, 0x32, 0x04, 0x05, 0x0A, 0xFF};

static const uint8_t IO_PATS_2B[30][2] = {
  {0x64, 0x00}, {0x00, 0x64}, {0x64, 0x64}, {0x01, 0x00}, {0x00, 0x01}, {0x01, 0x01},
  {0x01, 0x64}, {0x02, 0x00}, {0x00, 0x02}, {0x00, 0xC8}, {0xC8, 0x00}, {0x03, 0x00},
  {0x00, 0x03}, {0xFF, 0x00}, {0x00, 0xFF}, {0xFF, 0xFF}, {0x00, 0x04}, {0x04, 0x00},
  {0x00, 0x0A}, {0x0A, 0x00}, {0x00, 0x32}, {0x32, 0x00}, {0x01, 0x02}, {0x02, 0x01},
  {0x64, 0x01}, {0x01, 0xC8}, {0xC8, 0x01}, {0x03, 0xE8}, {0x01, 0xFF}, {0xFF, 0x01}
};

// Primeiros 24 nao possuem 0xFF (seguro para Painel 0x714); ultimos 5 incluem 0xFF (somente BCM)
static const uint8_t IO_PATS_4B[29][4] = {
  {0x64, 0x00, 0x00, 0x00}, {0x00, 0x64, 0x00, 0x00}, {0x64, 0x64, 0x64, 0x64},
  {0x01, 0x00, 0x00, 0x00}, {0x00, 0x01, 0x00, 0x00}, {0x00, 0x00, 0x01, 0x00}, {0x00, 0x00, 0x00, 0x01},
  {0x00, 0x00, 0x64, 0x00}, {0x00, 0x00, 0x00, 0x64}, {0x64, 0x64, 0x00, 0x00}, {0x00, 0x00, 0x64, 0x64},
  {0x01, 0x64, 0x00, 0x00}, {0x01, 0x01, 0x01, 0x01},
  {0x00, 0xC8, 0x00, 0x00}, {0xC8, 0x00, 0x00, 0x00}, {0x02, 0x00, 0x00, 0x00},
  {0x00, 0x02, 0x00, 0x00}, {0x00, 0x00, 0x02, 0x00}, {0x00, 0x00, 0x00, 0x02},
  {0x03, 0xE8, 0x00, 0x00}, {0x00, 0x00, 0x03, 0xE8}, {0x01, 0x00, 0x01, 0x00},
  {0x01, 0x01, 0x00, 0x00}, {0x00, 0x00, 0x01, 0x01},
  {0xFF, 0x00, 0x00, 0x00}, {0x00, 0xFF, 0x00, 0x00}, {0x00, 0x00, 0xFF, 0x00},
  {0x00, 0x00, 0x00, 0xFF}, {0xFF, 0xFF, 0xFF, 0xFF}
};

int send2fCandQuery(uint32_t txId, uint32_t rxId, uint16_t did, const uint8_t* pat, uint8_t pLen,
                    uint32_t timeoutMs, uint8_t* outNrc, uint8_t* outResp, int maxResp) {
  uint8_t req[16];
  memset(req, 0, sizeof(req));
  req[0] = 0x2F;
  req[1] = (uint8_t)(did >> 8);
  req[2] = (uint8_t)(did & 0xFF);
  req[3] = 0x03;
  uint8_t clamped = (pLen > 12) ? 12 : pLen;
  if (pat && clamped > 0) memcpy(&req[4], pat, clamped);
  return isoTpQuery(txId, req, (uint8_t)(4 + clamped), outResp, maxResp, NULL, timeoutMs, outNrc, rxId);
}

bool send2fActivate(IoCtrlJob& job, IoShowItem& it, uint8_t* outNrc, char* outRaw, int outRawSize) {
  if (outNrc) *outNrc = 0;
  if (outRaw && outRawSize > 0) outRaw[0] = 0;
  if (!isAllowedIoTx(it.txId)) return false;

  ensureIoExtSession(job, it.txId);
  uint32_t rxId = getIoRespId(it.txId);

  if (!it.autoPay) {
    uint8_t resp[24];
    uint8_t nrc = 0;
    int n = send2fCandQuery(it.txId, rxId, it.did, it.pay, it.payLen, 50, &nrc, resp, sizeof(resp));
    if (outNrc) *outNrc = nrc;
    if (n >= 1 && resp[0] == 0x6F) {
      if (outRaw) formatHexBytes(resp, n, 10, outRaw, outRawSize);
      return true;
    }
    return false;
  }

  // Passo 1 (AUTO): descobre o tamanho exato esperado sem assumir que zeros ligam a saida PWM
  static const uint8_t probeOrder[11] = {1, 2, 3, 4, 5, 6, 7, 8, 0, 9, 10};
  int foundLen = -1;
  bool zeroAccepted = false;
  uint8_t lastNrc = 0;
  for (int idx = 0; idx < 11; idx++) {
    uint8_t pLen = probeOrder[idx];
    uint8_t zeros[12];
    memset(zeros, 0, sizeof(zeros));
    uint8_t resp[24];
    uint8_t nrc = 0;
    int n = send2fCandQuery(it.txId, rxId, it.did, zeros, pLen, 45, &nrc, resp, sizeof(resp));
    lastNrc = nrc;
    if (n >= 1 && resp[0] == 0x6F) {
      if (pLen == 0) {
        it.payLen = 0;
        memset(it.pay, 0, sizeof(it.pay));
        it.autoPay = false;
        if (outNrc) *outNrc = 0;
        if (outRaw) formatHexBytes(resp, n, 10, outRaw, outRawSize);
        return true;
      }
      foundLen = pLen;
      zeroAccepted = true;
      send2fReturn(it.txId, it.did);
      break;
    }
    if (nrc == 0x31 || nrc == 0x24) {
      foundLen = pLen;
      break;
    }
    if (nrc != 0x13 && nrc != 0) {
      if (outNrc) *outNrc = nrc;
      return false;
    }
  }

  if (foundLen <= 0) {
    if (outNrc) *outNrc = lastNrc;
    return false;
  }

  // Passo 2 (AUTO): testa payloads NAO-ZERO compativeis com o tamanho descoberto
  auto finishOk = [&](const uint8_t* pat, uint8_t len, const uint8_t* resp, int n) -> bool {
    it.payLen = len;
    memset(it.pay, 0, sizeof(it.pay));
    if (pat && len > 0) memcpy(it.pay, pat, len);
    it.autoPay = false;
    if (outNrc) *outNrc = 0;
    if (outRaw) formatHexBytes(resp, n, 10, outRaw, outRawSize);
    return true;
  };

  if (foundLen == 1) {
    for (int p = 0; p < 10; p++) {
      uint8_t resp[24];
      uint8_t nrc = 0;
      int n = send2fCandQuery(it.txId, rxId, it.did, &IO_PATS_1B[p], 1, 45, &nrc, resp, sizeof(resp));
      lastNrc = nrc;
      if (n >= 1 && resp[0] == 0x6F) return finishOk(&IO_PATS_1B[p], 1, resp, n);
      if (nrc != 0x13 && nrc != 0x31) break;
    }
  } else if (foundLen == 2) {
    for (int p = 0; p < 16; p++) {
      uint8_t resp[24];
      uint8_t nrc = 0;
      int n = send2fCandQuery(it.txId, rxId, it.did, IO_PATS_2B[p], 2, 45, &nrc, resp, sizeof(resp));
      lastNrc = nrc;
      if (n >= 1 && resp[0] == 0x6F) return finishOk(IO_PATS_2B[p], 2, resp, n);
      if (nrc != 0x13 && nrc != 0x31) break;
    }
  } else if (foundLen == 4) {
    int maxPats = (it.txId == 0x714) ? 24 : 29;
    for (int p = 0; p < maxPats; p++) {
      uint8_t resp[24];
      uint8_t nrc = 0;
      int n = send2fCandQuery(it.txId, rxId, it.did, IO_PATS_4B[p], 4, 55, &nrc, resp, sizeof(resp));
      lastNrc = nrc;
      if (n >= 1 && resp[0] == 0x6F) return finishOk(IO_PATS_4B[p], 4, resp, n);
      if (nrc != 0x13 && nrc != 0x31) break;
    }
  } else {
    // Outros tamanhos (3 ou 5..10 bytes): 64..00, 00 64.., all 64, 01..00, 00 01.., all 01, 01 64.., all FF (exceto 0x714)
    int patCount = (it.txId == 0x714) ? 7 : 8;
    for (int p = 0; p < patCount; p++) {
      uint8_t pat[12];
      memset(pat, 0, sizeof(pat));
      if (p == 0) pat[0] = 0x64;
      else if (p == 1) pat[1] = 0x64;
      else if (p == 2) { for (int b = 0; b < foundLen; b++) pat[b] = 0x64; }
      else if (p == 3) pat[0] = 0x01;
      else if (p == 4) pat[1] = 0x01;
      else if (p == 5) { for (int b = 0; b < foundLen; b++) pat[b] = 0x01; }
      else if (p == 6) { pat[0] = 0x01; pat[1] = 0x64; }
      else { for (int b = 0; b < foundLen; b++) pat[b] = 0xFF; }
      uint8_t resp[24];
      uint8_t nrc = 0;
      int n = send2fCandQuery(it.txId, rxId, it.did, pat, (uint8_t)foundLen, 55, &nrc, resp, sizeof(resp));
      lastNrc = nrc;
      if (n >= 1 && resp[0] == 0x6F) return finishOk(pat, (uint8_t)foundLen, resp, n);
      if (nrc != 0x13 && nrc != 0x31) break;
    }
  }

  // Passo 3 (AUTO fallback): se nenhum nao-zero passou, mas zeros foram aceitos antes
  if (zeroAccepted) {
    uint8_t zeros[12];
    memset(zeros, 0, sizeof(zeros));
    uint8_t resp[24];
    uint8_t nrc = 0;
    int n = send2fCandQuery(it.txId, rxId, it.did, zeros, (uint8_t)foundLen, 55, &nrc, resp, sizeof(resp));
    lastNrc = nrc;
    if (n >= 1 && resp[0] == 0x6F) return finishOk(zeros, (uint8_t)foundLen, resp, n);
  }

  if (outNrc) *outNrc = lastNrc;
  return false;
}

void setIoItemState(IoCtrlJob& job, int idx, bool wantOn) {
  if (idx < 0 || idx >= job.itemCount) return;
  if (job.itemOn[idx] == wantOn) return;
  if (wantOn) {
    if (send2fActivate(job, job.items[idx], NULL, NULL, 0)) {
      job.itemOn[idx] = true;
    }
  } else {
    send2fReturn(job.items[idx].txId, job.items[idx].did);
    job.itemOn[idx] = false;
  }
}

void sendIoStatus(bool running, const char* reason, uint8_t pattern = 0, int count = 0) {
  JsonDocument doc;
  doc["type"] = "ioStatus";
  doc["running"] = running;
  doc["reason"] = reason;
  doc["pattern"] = pattern;
  doc["count"] = count;
  String out;
  serializeJson(doc, out);
  enqueueWsTxt(out);
}

void stopIoCtrlJob(IoCtrlJob& job, const char* reason) {
  for (int i = 0; i < job.itemCount; i++) {
    if (job.itemOn[i]) {
      send2fReturn(job.items[i].txId, job.items[i].did);
      job.itemOn[i] = false;
    }
  }
  uint8_t defReq[2] = {0x10, 0x01};
  uint8_t tmp[12];
  if (job.extOpenBcm) {
    isoTpQuery(0x70E, defReq, 2, tmp, sizeof(tmp), NULL, 30, NULL, getIoRespId(0x70E));
  }
  if (job.extOpenCluster) {
    isoTpQuery(0x714, defReq, 2, tmp, sizeof(tmp), NULL, 30, NULL, getIoRespId(0x714));
  }
  job.mode = 0;
  job.itemCount = 0;
  job.extOpenBcm = false;
  job.extOpenCluster = false;
  dbgLog("IO 0x2F encerrado: %s", reason);
  sendIoStatus(false, reason);
}

void perform2fLenProbe() {
  JsonDocument doc;
  doc["type"] = "probe2fLensResult";
  if (!checkVehicleStoppedNow()) {
    doc["ok"] = false;
    doc["err"] = "Carro em movimento! Pare o veiculo (0 km/h) antes de sondar tamanhos 0x2F.";
    String out;
    serializeJson(doc, out);
    enqueueWsTxt(out);
    return;
  }

  static const uint16_t bcmDids[46] = {
    0x0358,0x0940,0x0941,0x0942,0x0946,0x0948,0x094A,0x094B,0x094C,0x094D,0x094E,0x094F,
    0x0950,0x0951,0x0953,0x0955,0x0957,0x095A,0x095B,0x095C,0x095D,0x0962,0x0963,0x0964,
    0x0965,0x0966,0x0967,0x0968,0x0969,0x096B,0x096C,0x096F,0x0971,0x0972,0x0974,0x0976,
    0x0977,0x097B,0x09A2,0x09AD,0x09AE,0x09FB,0x8015,0x80A5,0x80AE,0x80BD
  };
  static const uint16_t clusterDids[7] = {
    0x0144,0x0147,0x0148,0x024B,0x024C,0x024D,0x0348
  };

  String report = "=== SONDA TAMANHOS UDS 0x22 + 0x2F (0x70E & 0x714) ===\n";
  bool abortedBySpeed = false;

  for (int m = 0; m < 2 && !abortedBySpeed; m++) {
    uint32_t txId = (m == 0) ? 0x70E : 0x714;
    uint32_t rxId = getIoRespId(txId);
    const uint16_t* list = (m == 0) ? bcmDids : clusterDids;
    int count = (m == 0) ? 46 : 7;

    uint8_t extReq[2] = {0x10, 0x03};
    uint8_t tmp[36];
    int extN = isoTpQuery(txId, extReq, 2, tmp, sizeof(tmp), NULL, 60, NULL, rxId);
    report += String("\n-- Modulo 0x") + String(txId, HEX) + ((extN >= 2 && tmp[0] == 0x50) ? " (10 03 OK) --\n" : " (10 03 FALHOU) --\n");

    for (int i = 0; i < count; i++) {
      if ((i % 12) == 11 && !checkVehicleStoppedNow()) {
        report += "ABORTADO: veiculo entrou em movimento!\n";
        abortedBySpeed = true;
        break;
      }
      if ((i % 8) == 7) {
        uint8_t tp[8] = {0x02, 0x3E, 0x80, 0x55, 0x55, 0x55, 0x55, 0x55};
        sendCANFrame(txId, tp, 8);
      }

      uint16_t did = list[i];
      char didHex[8];
      snprintf(didHex, sizeof(didHex), "%04X", did);

      if (txId == 0x70E && (did == 0x0942 || did == 0x0966)) {
        report += String("[") + didHex + "] PULADO (" + ((did == 0x0942) ? "Porta Malas" : "Buzina") + ")\n";
        continue;
      }

      uint8_t hi = (uint8_t)(did >> 8);
      uint8_t lo = (uint8_t)(did & 0xFF);

      // 1) Leitura passiva 0x22 para descobrir tamanho e estado atual
      uint8_t req22[3] = {0x22, hi, lo};
      uint8_t nrc22 = 0;
      int n22 = isoTpQuery(txId, req22, 3, tmp, sizeof(tmp), NULL, 30, &nrc22, rxId);
      String r22Str = "22:-";
      if (n22 >= 3 && tmp[0] == 0x62) {
        int dLen = n22 - 3;
        char bHex[32];
        formatHexBytes(&tmp[3], dLen, 6, bHex, sizeof(bHex));
        r22Str = String("22:") + dLen + "B(" + bHex + ")";
      } else if (nrc22 != 0) {
        char nHex[8];
        snprintf(nHex, sizeof(nHex), "NRC%02X", nrc22);
        r22Str = String("22:") + nHex;
      }

      // 2) Sonda de tamanho 0x2F (0..12 bytes 0x00)
      int foundLen = -1;
      uint8_t foundNrc = 0;
      bool got6F = false;
      uint8_t timeouts = 0;
      for (int pLen = 0; pLen <= 12; pLen++) {
        uint8_t req2f[16];
        memset(req2f, 0, sizeof(req2f));
        req2f[0] = 0x2F; req2f[1] = hi; req2f[2] = lo; req2f[3] = 0x03;
        uint8_t nrc2f = 0;
        int n2f = isoTpQuery(txId, req2f, (uint8_t)(4 + pLen), tmp, sizeof(tmp), NULL, 35, &nrc2f, rxId);
        if (n2f >= 1 && tmp[0] == 0x6F) {
          send2fReturn(txId, did);
          foundLen = pLen;
          got6F = true;
          break;
        }
        if (nrc2f == 0) {
          timeouts++;
          if (timeouts >= 2) break;
          continue;
        }
        if (nrc2f != 0x13) {
          foundLen = pLen;
          foundNrc = nrc2f;
          break;
        }
      }

      String r2fStr;
      if (got6F) {
        r2fStr = String("2F len=") + foundLen + "B (OK 0x6F!)";
      } else if (foundLen >= 0) {
        char nHex[12];
        snprintf(nHex, sizeof(nHex), "NRC 0x%02X", foundNrc);
        r2fStr = String("2F len=") + foundLen + "B (" + nHex + ")";
      } else {
        r2fStr = (timeouts >= 2) ? "2F: sem resp" : "2F: >12B ou NRC 0x13";
      }

      report += String("[") + didHex + "] " + r22Str + " | " + r2fStr + "\n";
    }

    uint8_t defReq[2] = {0x10, 0x01};
    isoTpQuery(txId, defReq, 2, tmp, sizeof(tmp), NULL, 40, NULL, rxId);
  }

  if (dbgMutex && xSemaphoreTake(dbgMutex, pdMS_TO_TICKS(30)) == pdTRUE) {
    scanLogText = report;
    if ((int)scanLogText.length() > SCAN_LOG_MAX_BYTES) {
      scanLogText = scanLogText.substring(0, SCAN_LOG_MAX_BYTES);
    }
    xSemaphoreGive(dbgMutex);
  }

  dbgLog("Sonda tamanhos 0x2F concluida (%d chars)", report.length());
  doc["ok"] = true;
  doc["text"] = report;
  String out;
  serializeJson(doc, out);
  enqueueWsTxt(out);
}

void perform2fValProbe() {
  JsonDocument doc;
  doc["type"] = "probe2fValsResult";
  if (!checkVehicleStoppedNow()) {
    doc["ok"] = false;
    doc["err"] = "Carro em movimento! Pare o veiculo (0 km/h) antes de sondar NRC 0x31.";
    String out;
    serializeJson(doc, out);
    enqueueWsTxt(out);
    return;
  }

  struct ValProbeTarget { uint16_t did; uint8_t len; };
  static const ValProbeTarget bcmTargets[17] = {
    {0x0962, 1}, {0x0963, 1}, {0x0964, 1},
    {0x094C, 2}, {0x094F, 2}, {0x096C, 2}, {0x096F, 2}, {0x09A2, 2},
    {0x094A, 4}, {0x094B, 4}, {0x094E, 4}, {0x0955, 4}, {0x095B, 4},
    {0x0968, 4}, {0x096B, 4}, {0x0974, 4}, {0x0977, 4}
  };
  static const uint16_t clusterTargets[3] = { 0x0144, 0x0147, 0x0348 };

  static const uint8_t extra1B[8] = {0x32, 0x50, 0x64, 0x7F, 0x80, 0xC8, 0xFE, 0xFF};
  static const uint8_t extra4BBytes[5] = {0x03, 0x04, 0x05, 0x0A, 0x32};

  String report = "=== SONDA PAYLOADS NRC 0x31 (0x70E & 0x714 SEGUROS) ===\n";
  bool abortedBySpeed = false;

  auto formatHit = [&](uint32_t txId, uint16_t did, const uint8_t* pat, uint8_t len, const uint8_t* resp, int n) -> String {
    send2fReturn(txId, did);
    char payHex[20], rawHex[40];
    formatHexBytes(pat, len, 4, payHex, sizeof(payHex));
    formatHexBytes(resp, n, 10, rawHex, sizeof(rawHex));
    return String("OK! pay=") + payHex + " | resp=" + rawHex;
  };

  // --- BCM 0x70E ---
  {
    uint32_t txId = 0x70E;
    uint32_t rxId = getIoRespId(txId);
    uint8_t extReq[2] = {0x10, 0x03};
    uint8_t tmp[32];
    int extN = isoTpQuery(txId, extReq, 2, tmp, sizeof(tmp), NULL, 60, NULL, rxId);
    report += String("\n-- BCM 0x70E ") + ((extN >= 2 && tmp[0] == 0x50) ? "(10 03 OK) --\n" : "(10 03 FALHOU) --\n");

    for (int i = 0; i < 17; i++) {
      if ((i % 4) == 3) {
        if (!checkVehicleStoppedNow()) {
          report += "ABORTADO: veiculo entrou em movimento!\n";
          abortedBySpeed = true;
          break;
        }
        uint8_t tp[8] = {0x02, 0x3E, 0x80, 0x55, 0x55, 0x55, 0x55, 0x55};
        sendCANFrame(txId, tp, 8);
      }

      uint16_t did = bcmTargets[i].did;
      uint8_t dLen = bcmTargets[i].len;
      char didHex[8];
      snprintf(didHex, sizeof(didHex), "%04X", did);

      if (did == 0x0942 || did == 0x0966) {
        report += String("[") + didHex + "] PULADO\n";
        continue;
      }

      bool hit = false;
      uint8_t lastNrc = 0;
      String resStr;

      if (dLen == 1) {
        for (int v = 0x01; v <= 0x20 && !hit; v++) {
          uint8_t b = (uint8_t)v;
          uint8_t nrc = 0;
          int n = send2fCandQuery(txId, rxId, did, &b, 1, 35, &nrc, tmp, sizeof(tmp));
          if (nrc != 0) lastNrc = nrc;
          if (n >= 1 && tmp[0] == 0x6F) { resStr = formatHit(txId, did, &b, 1, tmp, n); hit = true; }
          else if (nrc != 0x31 && nrc != 0x13 && nrc != 0) break;
        }
        for (int k = 0; k < 8 && !hit; k++) {
          uint8_t nrc = 0;
          int n = send2fCandQuery(txId, rxId, did, &extra1B[k], 1, 35, &nrc, tmp, sizeof(tmp));
          if (nrc != 0) lastNrc = nrc;
          if (n >= 1 && tmp[0] == 0x6F) { resStr = formatHit(txId, did, &extra1B[k], 1, tmp, n); hit = true; }
          else if (nrc != 0x31 && nrc != 0x13 && nrc != 0) break;
        }
      } else if (dLen == 2) {
        for (int p = 0; p < 30 && !hit; p++) {
          uint8_t nrc = 0;
          int n = send2fCandQuery(txId, rxId, did, IO_PATS_2B[p], 2, 35, &nrc, tmp, sizeof(tmp));
          if (nrc != 0) lastNrc = nrc;
          if (n >= 1 && tmp[0] == 0x6F) { resStr = formatHit(txId, did, IO_PATS_2B[p], 2, tmp, n); hit = true; }
          else if (nrc != 0x31 && nrc != 0x13 && nrc != 0) break;
        }
      } else if (dLen == 4) {
        for (int p = 0; p < 29 && !hit; p++) {
          uint8_t nrc = 0;
          int n = send2fCandQuery(txId, rxId, did, IO_PATS_4B[p], 4, 45, &nrc, tmp, sizeof(tmp));
          if (nrc != 0) lastNrc = nrc;
          if (n >= 1 && tmp[0] == 0x6F) { resStr = formatHit(txId, did, IO_PATS_4B[p], 4, tmp, n); hit = true; }
          else if (nrc != 0x31 && nrc != 0x13 && nrc != 0) break;
        }
        for (int e = 0; e < 5 && !hit; e++) {
          uint8_t val = extra4BBytes[e];
          for (int pos = 0; pos < 4 && !hit; pos++) {
            uint8_t pat[4] = {0, 0, 0, 0};
            pat[pos] = val;
            uint8_t nrc = 0;
            int n = send2fCandQuery(txId, rxId, did, pat, 4, 45, &nrc, tmp, sizeof(tmp));
            if (nrc != 0) lastNrc = nrc;
            if (n >= 1 && tmp[0] == 0x6F) { resStr = formatHit(txId, did, pat, 4, tmp, n); hit = true; }
            else if (nrc != 0x31 && nrc != 0x13 && nrc != 0) { e = 5; break; }
          }
        }
      }

      if (!hit) {
        char nHex[16];
        snprintf(nHex, sizeof(nHex), "NRC 0x%02X", lastNrc);
        resStr = String("nenhum padrao passou (ultimo ") + nHex + ")";
      }
      report += String("[") + didHex + "] (" + dLen + "B) " + resStr + "\n";
    }

    uint8_t defReq[2] = {0x10, 0x01};
    isoTpQuery(txId, defReq, 2, tmp, sizeof(tmp), NULL, 40, NULL, rxId);
  }

  // --- Painel 0x714 (somente 0144, 0147, 0348 e SEM 0xFF) ---
  if (!abortedBySpeed) {
    uint32_t txId = 0x714;
    uint32_t rxId = getIoRespId(txId);
    uint8_t extReq[2] = {0x10, 0x03};
    uint8_t tmp[32];
    int extN = isoTpQuery(txId, extReq, 2, tmp, sizeof(tmp), NULL, 60, NULL, rxId);
    report += String("\n-- Painel 0x714 seguros ") + ((extN >= 2 && tmp[0] == 0x50) ? "(10 03 OK) --\n" : "(10 03 FALHOU) --\n");
    report += "[0148,024B,024C,024D] PULADOS (reiniciam/desligam painel)\n";

    for (int i = 0; i < 3; i++) {
      if (!checkVehicleStoppedNow()) {
        report += "ABORTADO: veiculo entrou em movimento!\n";
        break;
      }
      uint16_t did = clusterTargets[i];
      char didHex[8];
      snprintf(didHex, sizeof(didHex), "%04X", did);
      bool hit = false;
      uint8_t lastNrc = 0;
      String resStr;
      for (int p = 0; p < 24 && !hit; p++) {
        uint8_t nrc = 0;
        int n = send2fCandQuery(txId, rxId, did, IO_PATS_4B[p], 4, 45, &nrc, tmp, sizeof(tmp));
        if (nrc != 0) lastNrc = nrc;
        if (n >= 1 && tmp[0] == 0x6F) { resStr = formatHit(txId, did, IO_PATS_4B[p], 4, tmp, n); hit = true; }
        else if (nrc != 0x31 && nrc != 0x13 && nrc != 0) break;
      }
      if (!hit) {
        char nHex[16];
        snprintf(nHex, sizeof(nHex), "NRC 0x%02X", lastNrc);
        resStr = String("nenhum padrao passou (ultimo ") + nHex + ")";
      }
      report += String("[") + didHex + "] (4B) " + resStr + "\n";
    }

    uint8_t defReq[2] = {0x10, 0x01};
    isoTpQuery(txId, defReq, 2, tmp, sizeof(tmp), NULL, 40, NULL, rxId);
  }

  if (dbgMutex && xSemaphoreTake(dbgMutex, pdMS_TO_TICKS(30)) == pdTRUE) {
    scanLogText = report;
    if ((int)scanLogText.length() > SCAN_LOG_MAX_BYTES) {
      scanLogText = scanLogText.substring(0, SCAN_LOG_MAX_BYTES);
    }
    xSemaphoreGive(dbgMutex);
  }

  dbgLog("Sonda NRC 0x31 concluida (%d chars)", report.length());
  doc["ok"] = true;
  doc["text"] = report;
  String out;
  serializeJson(doc, out);
  enqueueWsTxt(out);
}

void perform4bProfile() {
  JsonDocument doc;
  doc["type"] = "probe4bProfResult";
  if (!checkVehicleStoppedNow()) {
    doc["ok"] = false;
    doc["err"] = "Carro em movimento! Pare o veiculo (0 km/h) antes de perfilar 4B.";
    String out;
    serializeJson(doc, out);
    enqueueWsTxt(out);
    return;
  }

  static const uint16_t dids4b[16] = {
    0x0948, 0x0957,
    0x0358, 0x0941, 0x0946, 0x0950, 0x0951, 0x0953, 0x095A,
    0x095D, 0x0965, 0x0967, 0x097B, 0x09AD, 0x09AE, 0x80A5
  };
  static const uint8_t profPats4b[10][4] = {
    {0x01, 0x00, 0x00, 0x00}, {0x64, 0x00, 0x00, 0x00},
    {0x00, 0x01, 0x00, 0x00}, {0x00, 0x64, 0x00, 0x00},
    {0x00, 0x00, 0x01, 0x00}, {0x00, 0x00, 0x64, 0x00},
    {0x00, 0x00, 0x00, 0x01}, {0x00, 0x00, 0x00, 0x64},
    {0x64, 0x64, 0x64, 0x64}, {0xFF, 0xFF, 0xFF, 0xFF}
  };

  uint32_t txId = 0x70E;
  uint32_t rxId = getIoRespId(txId);
  uint8_t extReq[2] = {0x10, 0x03};
  uint8_t tmp[32];
  int extN = isoTpQuery(txId, extReq, 2, tmp, sizeof(tmp), NULL, 60, NULL, rxId);

  String report = "=== PERFIL 4B BCM 0x70E ";
  report += (extN >= 2 && tmp[0] == 0x50) ? "(10 03 OK) ===\n" : "(10 03 FALHOU) ===\n";
  report += "Ordem: B0(01/64) B1(01/64) B2(01/64) B3(01/64) 64x4 FFx4\n\n";

  auto runCode = [&](uint16_t did, const uint8_t* pat, uint8_t pLen, char* codeBuf, int codeBufSz, char* firstRespHex, int firstRespSz) {
    uint8_t nrc = 0;
    int n = send2fCandQuery(txId, rxId, did, pat, pLen, 35, &nrc, tmp, sizeof(tmp));
    if (n >= 1 && tmp[0] == 0x6F) {
      send2fReturn(txId, did);
      snprintf(codeBuf, codeBufSz, "OK");
      if (firstRespHex[0] == 0) formatHexBytes(tmp, n, 10, firstRespHex, firstRespSz);
    } else if (nrc != 0) {
      snprintf(codeBuf, codeBufSz, "%02X", nrc);
    } else {
      snprintf(codeBuf, codeBufSz, "--");
    }
  };

  bool abortedBySpeed = false;
  for (int i = 0; i < 16; i++) {
    if ((i % 4) == 3) {
      if (!checkVehicleStoppedNow()) {
        report += "ABORTADO: veiculo entrou em movimento!\n";
        abortedBySpeed = true;
        break;
      }
      uint8_t tp[8] = {0x02, 0x3E, 0x80, 0x55, 0x55, 0x55, 0x55, 0x55};
      sendCANFrame(txId, tp, 8);
    }

    uint16_t did = dids4b[i];
    char codes[10][6];
    char firstResp[40];
    firstResp[0] = 0;
    for (int k = 0; k < 10; k++) {
      runCode(did, profPats4b[k], 4, codes[k], sizeof(codes[k]), firstResp, sizeof(firstResp));
    }

    char line[160];
    const char* tag = (i == 0) ? " (REF Setas)" : ((i == 1) ? " (REF Int)" : "");
    snprintf(line, sizeof(line),
      "[%04X]%s B0:%s/%s B1:%s/%s B2:%s/%s B3:%s/%s 64x4:%s FFx4:%s | resp=%s\n",
      did, tag, codes[0], codes[1], codes[2], codes[3], codes[4], codes[5],
      codes[6], codes[7], codes[8], codes[9], firstResp[0] ? firstResp : "(sem 0x6F)");
    report += line;
  }

  if (!abortedBySpeed) {
    // Inclui os 2 DIDs 1B/2B sem rotulo: 0971 (1B) e 09FB (2B)
    static const uint8_t p1b[3] = {0x01, 0x64, 0xFF};
    char c1[3][6], r1[40];
    r1[0] = 0;
    for (int k = 0; k < 3; k++) runCode(0x0971, &p1b[k], 1, c1[k], sizeof(c1[k]), r1, sizeof(r1));
    char l1[120];
    snprintf(l1, sizeof(l1), "[0971] (1B) 01:%s 64:%s FF:%s | resp=%s\n", c1[0], c1[1], c1[2], r1[0] ? r1 : "(sem 0x6F)");
    report += l1;

    static const uint8_t p2b[6][2] = {{0x01,0x00},{0x64,0x00},{0x00,0x01},{0x00,0x64},{0x64,0x64},{0xFF,0xFF}};
    char c2[6][6], r2[40];
    r2[0] = 0;
    for (int k = 0; k < 6; k++) runCode(0x09FB, p2b[k], 2, c2[k], sizeof(c2[k]), r2, sizeof(r2));
    char l2[140];
    snprintf(l2, sizeof(l2), "[09FB] (2B) 0100:%s 6400:%s 0001:%s 0064:%s 6464:%s FFFF:%s | resp=%s\n",
      c2[0], c2[1], c2[2], c2[3], c2[4], c2[5], r2[0] ? r2 : "(sem 0x6F)");
    report += l2;
  }

  uint8_t defReq[2] = {0x10, 0x01};
  isoTpQuery(txId, defReq, 2, tmp, sizeof(tmp), NULL, 40, NULL, rxId);

  if (dbgMutex && xSemaphoreTake(dbgMutex, pdMS_TO_TICKS(30)) == pdTRUE) {
    scanLogText = report;
    if ((int)scanLogText.length() > SCAN_LOG_MAX_BYTES) {
      scanLogText = scanLogText.substring(0, SCAN_LOG_MAX_BYTES);
    }
    xSemaphoreGive(dbgMutex);
  }

  dbgLog("Perfil 4B concluido (%d chars)", report.length());
  doc["ok"] = true;
  doc["text"] = report;
  String out;
  serializeJson(doc, out);
  enqueueWsTxt(out);
}

void performB1RangeProbe() {
  JsonDocument doc;
  doc["type"] = "probeB1Result";
  if (!checkVehicleStoppedNow()) {
    doc["ok"] = false;
    doc["err"] = "Carro em movimento! Pare o veiculo (0 km/h) antes de mapear B1.";
    String out;
    serializeJson(doc, out);
    enqueueWsTxt(out);
    return;
  }

  static const uint16_t b1Dids[7] = { 0x0948, 0x0950, 0x0951, 0x0953, 0x0965, 0x0967, 0x80A5 };
  static const uint8_t b0Cands[7] = { 0x00, 0x01, 0x02, 0x03, 0x64, 0x7F, 0xFF };
  static const uint8_t d946Cands[7] = { 0x00, 0x01, 0x02, 0x32, 0x64, 0xC8, 0xFF };

  uint32_t txId = 0x70E;
  uint32_t rxId = getIoRespId(txId);
  uint8_t extReq[2] = {0x10, 0x03};
  uint8_t tmp[32];
  int extN = isoTpQuery(txId, extReq, 2, tmp, sizeof(tmp), NULL, 60, NULL, rxId);

  String report = "=== MAPA CANAIS B1 (00..25) & B0 BCM 0x70E ";
  report += (extN >= 2 && tmp[0] == 0x50) ? "(10 03 OK) ===\n" : "(10 03 FALHOU) ===\n";
  bool abortedBySpeed = false;

  for (int i = 0; i < 7; i++) {
    if ((i % 2) == 1 && !checkVehicleStoppedNow()) {
      report += "ABORTADO: veiculo entrou em movimento!\n";
      abortedBySpeed = true;
      break;
    }
    uint8_t tp[8] = {0x02, 0x3E, 0x80, 0x55, 0x55, 0x55, 0x55, 0x55};
    sendCANFrame(txId, tp, 8);

    uint16_t did = b1Dids[i];
    String b0Ok = "";
    for (int k = 0; k < 7; k++) {
      uint8_t pat[4] = {b0Cands[k], 0x00, 0x00, 0x00};
      uint8_t nrc = 0;
      int n = send2fCandQuery(txId, rxId, did, pat, 4, 30, &nrc, tmp, sizeof(tmp));
      if (n >= 1 && tmp[0] == 0x6F) {
        send2fReturn(txId, did);
        char hx[6];
        snprintf(hx, sizeof(hx), "%02X", b0Cands[k]);
        if (b0Ok.length() > 0) b0Ok += ",";
        b0Ok += hx;
      }
    }

    String b1Ok = "";
    int b1Cnt = 0;
    for (int b1 = 0x00; b1 <= 0x25; b1++) {
      uint8_t pat[4] = {0x64, (uint8_t)b1, 0x00, (uint8_t)(did == 0x80A5 ? 0x64 : 0x00)};
      uint8_t nrc = 0;
      int n = send2fCandQuery(txId, rxId, did, pat, 4, 30, &nrc, tmp, sizeof(tmp));
      if (n >= 1 && tmp[0] == 0x6F) {
        send2fReturn(txId, did);
        char hx[6];
        snprintf(hx, sizeof(hx), "%02X", b1);
        if (b1Ok.length() > 0) b1Ok += ",";
        b1Ok += hx;
        b1Cnt++;
      }
    }

    char hdr[32];
    snprintf(hdr, sizeof(hdr), "[%04X]%s ", did, (i == 0) ? "(REF)" : "");
    report += String(hdr) + "B0=[" + (b0Ok.length() ? b0Ok : String("nenhum")) + "] | B1(" + b1Cnt + ")=[" + (b1Ok.length() ? b1Ok : String("nenhum")) + "]\n";
  }

  if (!abortedBySpeed) {
    uint8_t tp[8] = {0x02, 0x3E, 0x80, 0x55, 0x55, 0x55, 0x55, 0x55};
    sendCANFrame(txId, tp, 8);
    String b1_946 = "";
    for (int k = 0; k < 7; k++) {
      uint8_t pat[4] = {0x00, d946Cands[k], 0x00, 0x00};
      uint8_t nrc = 0;
      int n = send2fCandQuery(txId, rxId, 0x0946, pat, 4, 30, &nrc, tmp, sizeof(tmp));
      if (n >= 1 && tmp[0] == 0x6F) {
        send2fReturn(txId, 0x0946);
        char hx[6];
        snprintf(hx, sizeof(hx), "%02X", d946Cands[k]);
        if (b1_946.length() > 0) b1_946 += ",";
        b1_946 += hx;
      }
    }
    report += "[0946] (B0=00) B1=[" + (b1_946.length() ? b1_946 : String("nenhum")) + "]\n";
  }

  uint8_t defReq[2] = {0x10, 0x01};
  isoTpQuery(txId, defReq, 2, tmp, sizeof(tmp), NULL, 40, NULL, rxId);

  if (dbgMutex && xSemaphoreTake(dbgMutex, pdMS_TO_TICKS(30)) == pdTRUE) {
    scanLogText = report;
    if ((int)scanLogText.length() > SCAN_LOG_MAX_BYTES) {
      scanLogText = scanLogText.substring(0, SCAN_LOG_MAX_BYTES);
    }
    xSemaphoreGive(dbgMutex);
  }

  dbgLog("Mapa B1 concluido (%d chars)", report.length());
  doc["ok"] = true;
  doc["text"] = report;
  String out;
  serializeJson(doc, out);
  enqueueWsTxt(out);
}

void perform27SeedProbe() {
  JsonDocument doc;
  doc["type"] = "probe27Result";
  if (!checkVehicleStoppedNow()) {
    doc["ok"] = false;
    doc["err"] = "Carro em movimento! Pare o veiculo (0 km/h) antes de sondar 0x27.";
    String out;
    serializeJson(doc, out);
    enqueueWsTxt(out);
    return;
  }

  uint32_t txId = 0x70E;
  uint32_t rxId = getIoRespId(txId);
  char odxId[44], odxVer[20];
  readUdsAsciiDid(txId, rxId, 0xF19E, odxId, sizeof(odxId));
  readUdsAsciiDid(txId, rxId, 0xF1A2, odxVer, sizeof(odxVer));

  String report = "=== SONDA PASSIVA 0x27 + ODX BCM 0x70E ===\n";
  report += String("ODX File (F19E): ") + (odxId[0] ? odxId : "-") + "\n";
  report += String("ODX Ver  (F1A2): ") + (odxVer[0] ? odxVer : "-") + "\n";

  uint8_t extReq[2] = {0x10, 0x03};
  uint8_t tmp[32];
  int extN = isoTpQuery(txId, extReq, 2, tmp, sizeof(tmp), NULL, 60, NULL, rxId);
  report += String("Sessao Estendida (10 03): ") + ((extN >= 2 && tmp[0] == 0x50) ? "OK (0x50)\n\n" : "FALHOU\n\n");

  static const uint8_t seedSubs[5] = {0x01, 0x03, 0x05, 0x09, 0x11};
  for (int i = 0; i < 5; i++) {
    uint8_t req[2] = {0x27, seedSubs[i]};
    uint8_t nrc = 0;
    int n = isoTpQuery(txId, req, 2, tmp, sizeof(tmp), NULL, 50, &nrc, rxId);
    char line[80];
    if (n >= 2 && tmp[0] == 0x67) {
      char rHex[40];
      formatHexBytes(tmp, n, 12, rHex, sizeof(rHex));
      snprintf(line, sizeof(line), "27 %02X: OK -> %s\n", seedSubs[i], rHex);
    } else if (nrc != 0) {
      snprintf(line, sizeof(line), "27 %02X: NRC 0x%02X\n", seedSubs[i], nrc);
    } else {
      snprintf(line, sizeof(line), "27 %02X: sem resp\n", seedSubs[i]);
    }
    report += line;
  }

  uint8_t defReq[2] = {0x10, 0x01};
  isoTpQuery(txId, defReq, 2, tmp, sizeof(tmp), NULL, 40, NULL, rxId);

  if (dbgMutex && xSemaphoreTake(dbgMutex, pdMS_TO_TICKS(30)) == pdTRUE) {
    scanLogText = report;
    if ((int)scanLogText.length() > SCAN_LOG_MAX_BYTES) {
      scanLogText = scanLogText.substring(0, SCAN_LOG_MAX_BYTES);
    }
    xSemaphoreGive(dbgMutex);
  }

  dbgLog("Sonda 0x27 + ODX concluida (%d chars)", report.length());
  doc["ok"] = true;
  doc["text"] = report;
  String out;
  serializeJson(doc, out);
  enqueueWsTxt(out);
}

void startIoPulse(IoCtrlJob& job, IoShowItem item, uint16_t durationMs) {
  if (job.mode != 0) stopIoCtrlJob(job, "Substituido");
  if (durationMs < 300) durationMs = 300;
  if (durationMs > 10000) durationMs = 10000;

  JsonDocument doc;
  doc["type"] = "ioPulseResult";
  char txHex[8], didHex[8];
  snprintf(txHex, sizeof(txHex), "0x%03X", item.txId);
  snprintf(didHex, sizeof(didHex), "%04X", item.did);
  doc["tx"] = txHex;
  doc["did"] = didHex;
  doc["ms"] = durationMs;

  if (!isAllowedIoTx(item.txId)) {
    doc["ok"] = false;
    doc["err"] = "Modulo nao permitido para 0x2F (somente BCM 0x70E e Painel 0x714).";
    String out; serializeJson(doc, out); enqueueWsTxt(out);
    return;
  }

  if (!checkVehicleStoppedNow()) {
    doc["ok"] = false;
    doc["err"] = "Carro em movimento! Pare o veiculo (0 km/h).";
    String out; serializeJson(doc, out); enqueueWsTxt(out);
    return;
  }

  uint8_t nrc = 0;
  char rawHex[40];
  bool ok = send2fActivate(job, item, &nrc, rawHex, sizeof(rawHex));

  char payHex[40];
  if (item.payLen == 0) {
    strcpy(payHex, "-");
  } else {
    int p = 0;
    for (int i = 0; i < item.payLen && i < 12 && p < (int)sizeof(payHex) - 3; i++) {
      p += snprintf(payHex + p, sizeof(payHex) - p, "%02X ", item.pay[i]);
    }
    if (p > 0) payHex[p - 1] = 0;
  }

  doc["ok"] = ok;
  doc["nrc"] = nrc;
  doc["payHex"] = payHex;
  doc["raw"] = rawHex;
  String out;
  serializeJson(doc, out);
  enqueueWsTxt(out);

  if (!ok) {
    uint8_t defReq[2] = {0x10, 0x01};
    uint8_t tmp[12];
    if (job.extOpenBcm) isoTpQuery(0x70E, defReq, 2, tmp, sizeof(tmp), NULL, 30, NULL, getIoRespId(0x70E));
    if (job.extOpenCluster) isoTpQuery(0x714, defReq, 2, tmp, sizeof(tmp), NULL, 30, NULL, getIoRespId(0x714));
    job.extOpenBcm = false;
    job.extOpenCluster = false;
    dbgLog("Pulso 0x%03X [%04X] falhou (NRC 0x%02X)", item.txId, item.did, nrc);
    return;
  }

  job.mode = 1;
  job.startedMs = millis();
  job.endMs = job.startedMs + durationMs;
  job.lastTpMs = job.startedMs;
  job.lastSpdChkMs = job.startedMs;
  job.itemCount = 1;
  job.items[0] = item;
  job.itemOn[0] = true;
  dbgLog("Pulso 0x%03X [%04X] pay=%s por %ums", item.txId, item.did, payHex, durationMs);
}

void startIoShow(IoCtrlJob& job, const IoShowItem* items, int count, uint8_t pattern, uint16_t stepMs) {
  if (job.mode != 0) stopIoCtrlJob(job, "Substituido");
  if (count <= 0) {
    sendIoStatus(false, "Adicione ao menos 1 saida ao Show.");
    return;
  }
  if (!checkVehicleStoppedNow()) {
    sendIoStatus(false, "ABORTADO: pare o veiculo (0 km/h)!");
    return;
  }
  if (count > MAX_SHOW_ITEMS) count = MAX_SHOW_ITEMS;
  for (int i = 0; i < count; i++) {
    if (!isAllowedIoTx(items[i].txId)) {
      sendIoStatus(false, "Item invalido na lista do Show.");
      return;
    }
    job.items[i] = items[i];
    job.itemOn[i] = false;
  }
  if (stepMs < 120) stepMs = 120;
  if (stepMs > 2500) stepMs = 2500;

  job.mode = 2;
  job.itemCount = count;
  job.pattern = pattern;
  job.stepMs = stepMs;
  job.startedMs = millis();
  job.endMs = job.startedMs + 120000UL; // limite de seguranca: 2 min
  job.lastStepMs = 0; // executa o passo 0 imediatamente
  job.lastTpMs = job.startedMs;
  job.lastSpdChkMs = job.startedMs;
  job.stepIdx = 0;
  job.dir = 1;

  dbgLog("Light Show iniciado: %d item(ns), padrao=%u, %ums", count, pattern, stepMs);
  sendIoStatus(true, "Light Show ativo!", pattern, count);
}

void stepIoCtrlJob(IoCtrlJob& job) {
  if (job.mode == 0) return;

  if (otaInProgress) {
    stopIoCtrlJob(job, "Interrompido por OTA");
    return;
  }
  if (ioStopReq) {
    ioStopReq = false;
    stopIoCtrlJob(job, "Parado pelo usuario");
    return;
  }
  if (!wsHasClients) {
    stopIoCtrlJob(job, "ABORTADO: painel desconectado");
    return;
  }

  uint32_t nowMs = millis();
  if ((int32_t)(nowMs - job.endMs) >= 0) {
    stopIoCtrlJob(job, (job.mode == 1) ? "Pulso concluido" : "Show encerrado (limite 2 min)");
    return;
  }

  if ((nowMs - job.lastSpdChkMs) >= 300) {
    job.lastSpdChkMs = nowMs;
    if (!checkVehicleStoppedNow()) {
      stopIoCtrlJob(job, "ABORTADO: carro em movimento!");
      return;
    }
  }

  if ((nowMs - job.lastTpMs) >= 1000) {
    job.lastTpMs = nowMs;
    uint8_t tp[8] = {0x02, 0x3E, 0x80, 0x55, 0x55, 0x55, 0x55, 0x55};
    if (job.extOpenBcm) sendCANFrame(0x70E, tp, 8);
    if (job.extOpenCluster) sendCANFrame(0x714, tp, 8);
  }

  if (job.mode != 2) return;
  if (job.lastStepMs != 0 && (nowMs - job.lastStepMs) < job.stepMs) return;
  job.lastStepMs = nowMs;

  int n = job.itemCount;
  if (n <= 0) return;

  if (job.pattern == 0) { // SEQUENCIAL
    int active = job.stepIdx % n;
    for (int i = 0; i < n; i++) if (i != active) setIoItemState(job, i, false);
    setIoItemState(job, active, true);
    if (job.stepMs >= 800) {
      char payHex[36];
      if (job.items[active].autoPay) {
        strcpy(payHex, "AUTO");
      } else if (job.items[active].payLen == 0) {
        strcpy(payHex, "-");
      } else {
        formatHexBytes(job.items[active].pay, job.items[active].payLen, 8, payHex, sizeof(payHex));
      }
      char stepMsg[112];
      snprintf(stepMsg, sizeof(stepMsg), "Passo %d/%d: 0x%03X [%04X] pay=%s %s",
        active + 1, n, job.items[active].txId, job.items[active].did, payHex,
        job.itemOn[active] ? "(OK)" : "(FALHOU)");
      sendIoStatus(true, stepMsg, job.pattern, job.itemCount);
    }
    job.stepIdx++;
  } else if (job.pattern == 1) { // VAI E VOLTA
    if (n == 1) {
      setIoItemState(job, 0, (job.stepIdx % 2) == 0);
      job.stepIdx++;
    } else {
      int active = job.stepIdx;
      for (int i = 0; i < n; i++) if (i != active) setIoItemState(job, i, false);
      setIoItemState(job, active, true);
      if (job.stepIdx >= n - 1) job.dir = -1;
      else if (job.stepIdx <= 0) job.dir = 1;
      job.stepIdx += job.dir;
    }
  } else if (job.pattern == 2) { // ALTERNADO PAR / IMPAR
    int parity = job.stepIdx % 2;
    if (n == 1) {
      setIoItemState(job, 0, parity == 0);
    } else {
      for (int i = 0; i < n; i++) if ((i % 2) != parity) setIoItemState(job, i, false);
      for (int i = 0; i < n; i++) if ((i % 2) == parity) setIoItemState(job, i, true);
    }
    job.stepIdx++;
  } else if (job.pattern == 3) { // STROBO DUPLO
    int ph = job.stepIdx % 8;
    if (ph == 1 || ph == 3 || ph == 5 || ph == 7) {
      for (int i = 0; i < n; i++) setIoItemState(job, i, false);
    } else {
      int parity = (ph < 4) ? 0 : 1;
      if (n == 1) parity = 0;
      for (int i = 0; i < n; i++) {
        bool on = (n == 1) ? true : ((i % 2) == parity);
        if (!on) setIoItemState(job, i, false);
      }
      for (int i = 0; i < n; i++) {
        bool on = (n == 1) ? true : ((i % 2) == parity);
        if (on) setIoItemState(job, i, true);
      }
    }
    job.stepIdx++;
  } else { // 4: TODOS PULSANDO
    bool on = (job.stepIdx % 2) == 0;
    for (int i = 0; i < n; i++) setIoItemState(job, i, on);
    job.stepIdx++;
  }
}

void performUdsRead(uint32_t txId, uint16_t did) {
  uint8_t data[32];
  int dLen = 0;
  uint8_t nrc = 0;
  bool ok = queryUdsDid(txId, did, data, sizeof(data), &dLen, 80, &nrc);
  if (!ok && (nrc == 0x7E || nrc == 0x7F || nrc == 0x31 || nrc == 0x22)) {
    tryOpenExtendedSession(txId);
    ok = queryUdsDid(txId, did, data, sizeof(data), &dLen, 80, &nrc);
  }

  JsonDocument doc;
  doc["type"] = "udsReadResult";
  doc["ok"] = ok;
  char txHex[8], didHex[8], rawHex[80];
  snprintf(txHex,  sizeof(txHex),  "0x%03X", txId);
  snprintf(didHex, sizeof(didHex), "%04X", did);
  doc["tx"]  = txHex;
  doc["did"] = didHex;
  doc["len"] = dLen;
  if (!ok && nrc != 0) doc["nrc"] = nrc;

  int pos = 0;
  for (int b = 0; b < dLen && b < 24 && pos < (int)sizeof(rawHex) - 4; b++) {
    pos += snprintf(rawHex + pos, sizeof(rawHex) - pos, "%02X ", data[b]);
  }
  if (pos > 0) rawHex[pos - 1] = 0;
  else rawHex[0] = 0;
  doc["raw"] = rawHex;

  if (ok && dLen >= 1) doc["u8"] = data[0];
  if (ok && dLen >= 2) {
    doc["u16"] = (uint16_t)((data[0] << 8) | data[1]);
    doc["s16"] = (int16_t)((data[0] << 8) | data[1]);
  }

  String out;
  serializeJson(doc, out);
  enqueueWsTxt(out);
}

// ============================================================
// Task CAN (priorizada com tiers + telemetria + NVS)
// ============================================================
void taskCAN(void* pv) {
  uint8_t payload[8] = {0x02, 0x01, 0x00, 0x55, 0x55, 0x55, 0x55, 0x55};
  uint8_t activePids[MAX_ACTIVE];
  uint8_t medList[MAX_ACTIVE];
  uint8_t slowList[MAX_ACTIVE];
  uint8_t udsPollList[MAX_ACTIVE];
  uint32_t cycleNum = 0;
  uint32_t medIdx = 0;
  uint32_t slowIdx = 0;
  uint32_t udsIdx = 0;
  uint32_t hzCounter = 0;
  uint32_t hzWindowStart = millis();
  uint32_t canDataSeq = 0;
  bool multiPidEnabled = true;
  uint8_t multiPidFailStreak = 0;
  FullScanJob scanJob = {};
  IoCtrlJob ioJob = {};
  dbgLog("taskCAN iniciada (Multi-PID ativo)");

  for (;;) {
    if (otaInProgress) {
      if (scanJob.active) finishFullScanJob(scanJob, "Interrompido por OTA");
      if (ioJob.mode != 0) stopIoCtrlJob(ioJob, "Interrompido por OTA");
      vTaskDelay(pdMS_TO_TICKS(50));
      continue;
    }

    recoverCANIfNeeded();

    if (ioStopReq) {
      ioStopReq = false;
      if (ioJob.mode != 0) stopIoCtrlJob(ioJob, "Parado pelo usuario");
    }

    if (ioPulseReq) {
      IoShowItem itemSnap = {};
      uint16_t durSnap = 2000;
      if (dbgMutex && xSemaphoreTake(dbgMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
        itemSnap = pendingPulse;
        durSnap = pendingPulseMs;
        xSemaphoreGive(dbgMutex);
      }
      ioPulseReq = false;
      if (scanJob.active) finishFullScanJob(scanJob, "Interrompido para pulso 0x2F");
      startIoPulse(ioJob, itemSnap, durSnap);
      continue;
    }

    if (ioShowReq) {
      IoShowItem itemsSnap[MAX_SHOW_ITEMS];
      int cntSnap = 0;
      uint8_t patSnap = 0;
      uint16_t stpSnap = 250;
      if (dbgMutex && xSemaphoreTake(dbgMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
        cntSnap = pendingShowCount;
        if (cntSnap > MAX_SHOW_ITEMS) cntSnap = MAX_SHOW_ITEMS;
        for (int i = 0; i < cntSnap; i++) itemsSnap[i] = pendingShowItems[i];
        patSnap = pendingShowPattern;
        stpSnap = pendingShowStepMs;
        xSemaphoreGive(dbgMutex);
      }
      ioShowReq = false;
      if (scanJob.active) finishFullScanJob(scanJob, "Interrompido para Light Show");
      startIoShow(ioJob, itemsSnap, cntSnap, patSnap, stpSnap);
      continue;
    }

    if (ioJob.mode != 0) {
      stepIoCtrlJob(ioJob);
      vTaskDelay(pdMS_TO_TICKS(15));
      continue;
    }

    if (startFullScanReq) {
      uint8_t m = fullScanModeReq;
      uint32_t tx = fullScanTxReq;
      uint16_t st = fullScanStartReq;
      uint16_t en = fullScanEndReq;
      startFullScanReq = false;
      stopFullScanReq = false;
      startFullScanJob(scanJob, m, tx, st, en);
      continue;
    }

    if (scanJob.active) {
      stepFullScanJob(scanJob);
      vTaskDelay(pdMS_TO_TICKS(5));
      continue;
    }

    if (stopFullScanReq) stopFullScanReq = false;

    if (resetTimerReq) {
      resetTimerReq = false;
      tmState = 0;
      tmStopStartMs = 0;
      tmCurTime = 0.0f;
      tm060Time = 0.0f;
      tm060Captured = false;
      portENTER_CRITICAL(&statsMux);
      livePerf.timerState = 0;
      livePerf.timerCurrent = 0.0f;
      livePerf.timer060 = 0.0f;
      portEXIT_CRITICAL(&statsMux);
    }

    if (resetTripReq) {
      resetTripReq = false;
      portENTER_CRITICAL(&statsMux);
      stats.tripKm = 0.0f;
      portEXIT_CRITICAL(&statsMux);
      saveStatsToNVS();
    }

    if (resetRecordsReq) {
      resetRecordsReq = false;
      portENTER_CRITICAL(&statsMux);
      stats.maxSpeed   = 0.0f;
      stats.maxRpm     = 0.0f;
      stats.maxCoolant = 0.0f;
      stats.best0100   = 0.0f;
      stats.best060    = 0.0f;
      portEXIT_CRITICAL(&statsMux);
      saveStatsToNVS();
    }

    if (rescanRequested) {
      bool deep = rescanDeep;
      rescanRequested = false;
      performRescan(deep);
      continue;
    }

    if (dtcModeReq != 0) {
      uint8_t mode = dtcModeReq;
      dtcModeReq = 0;
      performDtcRead(mode);
      continue;
    }

    if (clearDtcReq) {
      clearDtcReq = false;
      performClearDtc();
      continue;
    }

    if (vinReq) {
      vinReq = false;
      performVinQuery();
      continue;
    }

    if (sniffReq) {
      sniffReq = false;
      performSniff();
      continue;
    }

    if (scanUdsReq) {
      scanUdsReq = false;
      performUdsScan();
      continue;
    }

    if (udsReadReq) {
      uint32_t tx = udsReadTx;
      uint16_t did = udsReadDid;
      udsReadReq = false;
      performUdsRead(tx, did);
      continue;
    }

    if (testMultiPidReq) {
      testMultiPidReq = false;
      performMultiPidTest();
      continue;
    }

    if (probeControlReq) {
      probeControlReq = false;
      performControlProbe();
      continue;
    }

    if (probe2fLensReq) {
      probe2fLensReq = false;
      perform2fLenProbe();
      continue;
    }

    if (probe2fValsReq) {
      probe2fValsReq = false;
      perform2fValProbe();
      continue;
    }

    if (probe4bProfReq) {
      probe4bProfReq = false;
      perform4bProfile();
      continue;
    }

    if (probeB1Req) {
      probeB1Req = false;
      performB1RangeProbe();
      continue;
    }

    if (probe27Req) {
      probe27Req = false;
      perform27SeedProbe();
      continue;
    }

    int count = getActivePids(activePids);
    uint8_t pollList[MAX_ACTIVE + 2];
    int pollCount = 0;
    int medCount = 0;
    int slowCount = 0;
    int udsPollCount = 0;

    bool hasRpm = false, hasSpeed = false;
    bool udsAllSlow = true;
    int slowUninitIdxs[2] = {-1, -1};
    int slowUninitFound = 0;
    for (int i = 0; i < count; i++) {
      uint8_t pid = activePids[i];
      int uIdx = findUdsIndexByVid(pid);
      if (uIdx >= 0) {
        udsPollList[udsPollCount++] = pid;
        if (UDS_TABLE[uIdx].tier != TIER_SLOW) udsAllSlow = false;
        continue;
      }
      if (pid == 0x0C) hasRpm = true;
      if (pid == 0x0D) hasSpeed = true;
      int idx = findParamIndexByPid(pid);
      uint8_t tier = (idx >= 0) ? PARAM_TABLE[idx].tier : TIER_FAST;
      if (tier == TIER_FAST) {
        pollList[pollCount++] = pid;
      } else if (tier == TIER_MED) {
        medList[medCount++] = pid;
      } else {
        if (idx >= 0 && !paramHasVal[idx] && slowUninitFound < 2) {
          slowUninitIdxs[slowUninitFound++] = slowCount;
        }
        slowList[slowCount++] = pid;
      }
    }

    // Sempre consulta RPM e Velocidade mesmo sem clientes para manter stats/0-100
    if (!hasRpm)   pollList[pollCount++] = 0x0C;
    if (!hasSpeed) pollList[pollCount++] = 0x0D;
    if (medCount > 0) {
      int medBudget = multiPidEnabled ? 3 : 1;
      if (medBudget > medCount) medBudget = medCount;
      for (int m = 0; m < medBudget; m++) {
        pollList[pollCount++] = medList[medIdx % medCount];
        medIdx++;
      }
    }
    if (slowCount > 0) {
      if (slowUninitFound > 0) {
        int lim = multiPidEnabled ? slowUninitFound : 1;
        for (int s = 0; s < lim; s++) {
          pollList[pollCount++] = slowList[slowUninitIdxs[s]];
        }
      } else if ((cycleNum % (multiPidEnabled ? 4 : 8)) == 0) {
        pollList[pollCount++] = slowList[slowIdx % slowCount];
        slowIdx++;
      }
    }
    cycleNum++;

    bool gotAnyResp = false;
    bool triggerAutoScan = false;
    float* writeBuf = getWriteValueBuf();

    int offset = 0;
    while (offset < pollCount) {
      int chunk = pollCount - offset;
      if (chunk > 6) chunk = 6;

      bool handledBatch = false;
      if (multiPidEnabled && chunk >= 2) {
        int dec = queryMultiPidBatch(&pollList[offset], chunk, writeBuf, triggerAutoScan);
        if (dec > 0) {
          gotAnyResp = true;
          multiPidFailStreak = 0;
          handledBatch = true;
        } else {
          multiPidFailStreak++;
          if (multiPidFailStreak >= 5) {
            multiPidEnabled = false;
            dbgLog("Multi-PID falhou 5x seguidas; fallback para single-PID");
          }
        }
      }

      if (!handledBatch) {
        for (int i = 0; i < chunk; i++) {
          uint8_t pid = pollList[offset + i];
          payload[2] = pid;
          sendCANFrame(0x7DF, payload, 8);

          OBDResponse resp;
          if (waitForResponse(0x01, pid, resp, 15)) {
            gotAnyResp = true;
            applyDecodedPid(pid, &resp.data[3], writeBuf, triggerAutoScan);
          }
        }
      }
      offset += chunk;
    }
    publishValueBuf();
    if (gotAnyResp) {
      canDataSeq++;
      portENTER_CRITICAL(&statsMux);
      livePerf.espMs  = millis();
      livePerf.canSeq = canDataSeq;
      portEXIT_CRITICAL(&statsMux);
    }

    if (triggerAutoScan) {
      dbgLog("ECU respondeu 0x0C; executando auto-scan Modo 01");
      performRescan(false, true);
    }

    uint32_t udsPeriod = udsAllSlow ? 16 : 4;
    if (udsPollCount > 0 && (cycleNum % udsPeriod) == 0) {
      uint8_t vid = udsPollList[udsIdx % udsPollCount];
      udsIdx++;
      int uIdx = findUdsIndexByVid(vid);
      if (uIdx >= 0) {
        uint8_t uData[32];
        int uLen = 0;
        if (queryUdsDid(UDS_TABLE[uIdx].txId, UDS_TABLE[uIdx].did, uData, sizeof(uData), &uLen, 20)) {
          float decoded = 0.0f;
          if (decodeUdsPIDValid(vid, uData, uLen, &decoded)) {
            float* writeUdsBuf = getWriteUdsValueBuf();
            writeUdsBuf[uIdx] = decoded;
            publishUdsValueBuf();
          }
        }
      }
    }

    hzCounter++;
    uint32_t nowMs = millis();
    if ((nowMs - hzWindowStart) >= 1000) {
      uint16_t hz = (uint16_t)((hzCounter * 1000UL) / (nowMs - hzWindowStart));
      portENTER_CRITICAL(&statsMux);
      livePerf.canHz = hz;
      portEXIT_CRITICAL(&statsMux);
      hzCounter = 0;
      hzWindowStart = nowMs;
    }

    vTaskDelay(pdMS_TO_TICKS(2));
  }
}

// ============================================================
// HTTP (Dashboard, Console Debug /debug, OTA /update)
// ============================================================
void handleRoot() {
  httpServer.send_P(200, "text/html", DASHBOARD_HTML);
}

void handleDebugHttp() {
  String txt;
  txt.reserve(2048);
  if (dbgMutex && xSemaphoreTake(dbgMutex, pdMS_TO_TICKS(30)) == pdTRUE) {
    for (int i = 0; i < dbgCount; i++) {
      int idx = (dbgHead + i) % DBG_LOG_CAP;
      txt += dbgRing[idx];
      txt += '\n';
    }
    xSemaphoreGive(dbgMutex);
  }
  if (txt.length() == 0) txt = "(sem logs ainda)\n";
  httpServer.send(200, "text/plain; charset=utf-8", txt);
}

void handleScanLogHttp() {
  String txt;
  if (dbgMutex && xSemaphoreTake(dbgMutex, pdMS_TO_TICKS(40)) == pdTRUE) {
    txt = scanLogText;
    xSemaphoreGive(dbgMutex);
  }
  if (txt.length() == 0) txt = "(nenhum scan completo executado ainda)\n";
  httpServer.send(200, "text/plain; charset=utf-8", txt);
}

static bool otaRejected = false;
static bool otaSuccess  = false;
static String otaErrMsg;

void handleOtaPage() {
  char html[1800];
  snprintf(html, sizeof(html),
    "<!DOCTYPE html><html><head><meta charset='utf-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>Polo Telemetry OTA</title>"
    "<style>body{background:#111;color:#eee;font-family:Helvetica,Arial,sans-serif;padding:18px;max-width:520px;margin:0 auto;}"
    "h2{color:#1fb6ff;margin-top:0;} .box{background:#1b1b1b;border:1px solid #333;padding:14px;margin:12px 0;}"
    "input,button{font-size:14px;padding:8px 12px;margin-top:8px;} button{background:#063;color:#fff;border:1px solid #0a5;font-weight:bold;cursor:pointer;}"
    "code{background:#0a0a0a;padding:2px 6px;color:#8fd;display:block;margin-top:6px;overflow-x:auto;}"
    "a{color:#1fb6ff;}</style></head><body>"
    "<h2>Atualizacao OTA - Polo Telemetry</h2>"
    "<div class='box'><div>Build atual: <strong>%s %s</strong></div>"
    "<div style='margin-top:4px;'>Espaco livre OTA: <strong>%u bytes</strong></div>"
    "<div style='margin-top:6px;color:#ff9a1f;'>Seguranca: so funciona com veiculo parado (0 km/h).</div></div>"
    "<div class='box'><form method='POST' action='/update' enctype='multipart/form-data'>"
    "<div>Selecione <b>firmware.bin</b>:</div>"
    "<input type='file' name='firmware' accept='.bin' required><br>"
    "<button type='submit'>ENVIAR E GRAVAR FIRMWARE</button></form></div>"
    "<div class='box'>Via terminal (conectado no Wi-Fi Polo_Telemetry):"
    "<code>curl -F firmware=@.pio/build/esp32-c3-devkitc-02/firmware.bin http://192.168.4.1/update</code>"
    "<div style='font-size:11px;color:#999;margin-top:4px;'>(Para ESP32 DevKit, troque para .pio/build/esp32dev/firmware.bin)</div></div>"
    "<p><a href='/'>Dashboard</a> | <a href='/debug'>Console /debug</a> | <a href='/scanlog'>Resultado /scanlog</a></p>"
    "</body></html>",
    __DATE__, __TIME__, (unsigned int)ESP.getFreeSketchSpace());
  httpServer.send(200, "text/html", html);
}

void handleOtaUpload() {
  HTTPUpload& upload = httpServer.upload();
  if (upload.status == UPLOAD_FILE_START) {
    float spd = 0.0f;
    portENTER_CRITICAL(&statsMux);
    spd = livePerf.speedReal;
    portEXIT_CRITICAL(&statsMux);

    otaRejected = false;
    otaSuccess  = false;
    otaErrMsg   = "";

    if (spd >= 1.0f) {
      otaRejected = true;
      dbgLog("OTA bloqueado: veiculo em movimento (%.1f km/h)", spd);
      return;
    }

    otaInProgress = true;
    dbgLog("OTA iniciado: %s", upload.filename.c_str());
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
      otaErrMsg = Update.errorString();
      otaInProgress = false;
      dbgLog("OTA Update.begin falhou: %s", otaErrMsg.c_str());
    }
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    if (!otaRejected && otaInProgress) {
      if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
        otaErrMsg = Update.errorString();
        otaInProgress = false;
        dbgLog("OTA Update.write falhou: %s", otaErrMsg.c_str());
      }
    }
  } else if (upload.status == UPLOAD_FILE_END) {
    if (!otaRejected && otaInProgress) {
      if (Update.end(true)) {
        otaSuccess = true;
        dbgLog("OTA concluido (%u bytes), reiniciando...", (unsigned int)upload.totalSize);
      } else {
        otaErrMsg = Update.errorString();
        otaInProgress = false;
        dbgLog("OTA Update.end falhou: %s", otaErrMsg.c_str());
      }
    }
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    Update.abort();
    otaInProgress = false;
    otaErrMsg = "Upload abortado";
    dbgLog("OTA abortado");
  }
}

void handleOtaDone() {
  if (otaRejected) {
    httpServer.send(403, "text/plain", "OTA bloqueado: pare o veiculo (0 km/h) antes de atualizar.");
    return;
  }
  if (otaSuccess) {
    httpServer.send(200, "text/html",
      "<!DOCTYPE html><html><body style='background:#111;color:#8fd;font-family:sans-serif;padding:20px;'>"
      "<h2>OTA concluido com sucesso!</h2><p>Reiniciando ESP32... Aguarde ~5s e <a href='/' style='color:#1fb6ff;'>clique aqui para voltar</a>.</p>"
      "</body></html>");
    delay(500);
    ESP.restart();
    return;
  }
  otaInProgress = false;
  httpServer.send(500, "text/plain", String("Falha no OTA: ") + (otaErrMsg.length() ? otaErrMsg : String("erro desconhecido")));
}

// ============================================================
// WebSocket: comandos
// ============================================================
IoShowItem parseIoShowItem(const char* txStr, const char* didStr, const char* payStr) {
  IoShowItem it = {};
  it.txId = (uint32_t)strtoul(txStr ? txStr : "70E", NULL, 16);
  it.did  = (uint16_t)strtoul(didStr ? didStr : "0940", NULL, 16);
  if (!payStr || !payStr[0] || strcasecmp(payStr, "AUTO") == 0) {
    it.autoPay = true;
    it.payLen = 0;
  } else if (strcasecmp(payStr, "EMPTY") == 0 || strcmp(payStr, "-") == 0) {
    it.autoPay = false;
    it.payLen = 0;
  } else {
    it.autoPay = false;
    it.payLen = 0;
    const char* p = payStr;
    while (*p && it.payLen < 12) {
      while (*p == ' ' || *p == ',') p++;
      if (!*p) break;
      char c2 = (p[1] && p[1] != ' ' && p[1] != ',') ? p[1] : '\0';
      char bStr[3] = {p[0], c2, '\0'};
      it.pay[it.payLen++] = (uint8_t)strtoul(bStr, NULL, 16);
      p += (c2 ? 2 : 1);
    }
  }
  return it;
}

void onWsEvent(uint8_t num, WStype_t type, uint8_t* payload, size_t length) {
  if (type == WStype_CONNECTED) {
    dbgLog("WS cliente #%u conectado", num);
    String snapJson;
    if (wsOutMutex && xSemaphoreTake(wsOutMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
      snapJson = cachedRescanJson;
      xSemaphoreGive(wsOutMutex);
    }
    if (snapJson.length() > 0) webSocket.sendTXT(num, snapJson);
    return;
  }
  if (type == WStype_DISCONNECTED) {
    dbgLog("WS cliente #%u desconectado", num);
    return;
  }
  if (type != WStype_TEXT) return;

  JsonDocument doc;
  if (deserializeJson(doc, payload, length) != DeserializationError::Ok) return;
  const char* cmd = doc["cmd"] | "";

  if (strcmp(cmd, "set") == 0) {
    JsonArray arr = doc["pids"];
    uint8_t pids[MAX_ACTIVE];
    int n = 0;
    for (JsonVariant v : arr) {
      if (n >= MAX_ACTIVE) break;
      pids[n++] = (uint8_t)strtol(v.as<const char*>(), NULL, 16);
    }
    setActivePids(pids, n);
  } else if (strcmp(cmd, "rescan") == 0) {
    rescanDeep = doc["deep"] | false;
    rescanRequested = true;
  } else if (strcmp(cmd, "dtc") == 0) {
    const char* m = doc["mode"] | "03";
    uint8_t mode = (uint8_t)strtol(m, NULL, 16);
    if (mode == 0x03 || mode == 0x07 || mode == 0x0A) dtcModeReq = mode;
  } else if (strcmp(cmd, "clearDtc") == 0) {
    clearDtcReq = true;
  } else if (strcmp(cmd, "vin") == 0) {
    vinReq = true;
  } else if (strcmp(cmd, "sniff") == 0) {
    sniffReq = true;
  } else if (strcmp(cmd, "resetTimer") == 0) {
    resetTimerReq = true;
  } else if (strcmp(cmd, "resetTrip") == 0) {
    resetTripReq = true;
  } else if (strcmp(cmd, "resetRecords") == 0) {
    resetRecordsReq = true;
  } else if (strcmp(cmd, "scanUds") == 0) {
    scanUdsReq = true;
  } else if (strcmp(cmd, "udsRead") == 0) {
    const char* txStr  = doc["tx"]  | "7E0";
    const char* didStr = doc["did"] | "11BE";
    uint32_t tx  = (uint32_t)strtoul(txStr, NULL, 16);
    uint16_t did = (uint16_t)strtoul(didStr, NULL, 16);
    if (tx >= 0x700 && tx <= 0x7FF) {
      udsReadTx  = tx;
      udsReadDid = did;
      udsReadReq = true;
    }
  } else if (strcmp(cmd, "testMultiPid") == 0) {
    testMultiPidReq = true;
  } else if (strcmp(cmd, "udsRange") == 0) {
    const char* txStr    = doc["tx"]    | "70E";
    const char* startStr = doc["start"] | "0000";
    const char* endStr   = doc["end"]   | "FFFF";
    fullScanModeReq  = 0;
    fullScanTxReq    = (uint32_t)strtoul(txStr, NULL, 16);
    fullScanStartReq = (uint16_t)strtoul(startStr, NULL, 16);
    fullScanEndReq   = (uint16_t)strtoul(endStr, NULL, 16);
    startFullScanReq = true;
  } else if (strcmp(cmd, "probeControl") == 0) {
    probeControlReq = true;
  } else if (strcmp(cmd, "probe2fLens") == 0) {
    probe2fLensReq = true;
  } else if (strcmp(cmd, "probe2fVals") == 0) {
    probe2fValsReq = true;
  } else if (strcmp(cmd, "probe4bProfile") == 0) {
    probe4bProfReq = true;
  } else if (strcmp(cmd, "probeB1") == 0) {
    probeB1Req = true;
  } else if (strcmp(cmd, "probe27") == 0) {
    probe27Req = true;
  } else if (strcmp(cmd, "uds2fRange") == 0) {
    const char* txStr    = doc["tx"]    | "70E";
    const char* startStr = doc["start"] | "0000";
    const char* endStr   = doc["end"]   | "FFFF";
    fullScanModeReq  = 1;
    fullScanTxReq    = (uint32_t)strtoul(txStr, NULL, 16);
    fullScanStartReq = (uint16_t)strtoul(startStr, NULL, 16);
    fullScanEndReq   = (uint16_t)strtoul(endStr, NULL, 16);
    startFullScanReq = true;
  } else if (strcmp(cmd, "fullScan") == 0) {
    const char* mStr     = doc["mode"]  | "22";
    const char* txStr    = doc["tx"]    | "70E";
    const char* startStr = doc["start"] | "0000";
    const char* endStr   = doc["end"]   | "FFFF";
    uint8_t m = 0;
    if (strcmp(mStr, "2F") == 0 || strcmp(mStr, "2f") == 0) m = 1;
    else if (strcmp(mStr, "31") == 0) m = 2;
    fullScanModeReq  = m;
    fullScanTxReq    = (uint32_t)strtoul(txStr, NULL, 16);
    fullScanStartReq = (uint16_t)strtoul(startStr, NULL, 16);
    fullScanEndReq   = (uint16_t)strtoul(endStr, NULL, 16);
    startFullScanReq = true;
  } else if (strcmp(cmd, "stopScan") == 0) {
    stopFullScanReq = true;
  } else if (strcmp(cmd, "ioStop") == 0) {
    ioStopReq = true;
  } else if (strcmp(cmd, "ioPulse") == 0) {
    IoShowItem it = parseIoShowItem(doc["tx"] | "70E", doc["did"] | "0940", doc["pay"] | "AUTO");
    uint16_t durMs = doc["ms"] | 2000;
    if (dbgMutex && xSemaphoreTake(dbgMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
      pendingPulse = it;
      pendingPulseMs = durMs;
      xSemaphoreGive(dbgMutex);
    }
    ioPulseReq = true;
  } else if (strcmp(cmd, "ioShow") == 0) {
    uint8_t pat = doc["pattern"] | 0;
    uint16_t stp = doc["stepMs"] | 250;
    JsonArray arr = doc["items"];
    IoShowItem tmpItems[MAX_SHOW_ITEMS];
    int cnt = 0;
    for (JsonVariant v : arr) {
      if (cnt >= MAX_SHOW_ITEMS) break;
      tmpItems[cnt++] = parseIoShowItem(v["tx"] | "70E", v["did"] | "0940", v["pay"] | "AUTO");
    }
    if (dbgMutex && xSemaphoreTake(dbgMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
      pendingShowCount = cnt;
      pendingShowPattern = pat;
      pendingShowStepMs = stp;
      for (int i = 0; i < cnt; i++) pendingShowItems[i] = tmpItems[i];
      xSemaphoreGive(dbgMutex);
    }
    ioShowReq = true;
  } else if (strcmp(cmd, "dbg") == 0) {
    bool en = doc["enable"] | false;
    dbgStreamEnabled = en;
    if (en) {
      String dump = buildDbgDumpJson();
      webSocket.sendTXT(num, dump);
    }
  }
}

// ============================================================
// Task Rede (30 Hz broadcast + HTTP + WS)
// ============================================================
static inline void appendTelemetryItem(uint8_t* buf, int& off, uint8_t id, float val) {
  buf[off] = id;
  memcpy(&buf[off + 1], &val, 4);
  off += 5;
}

static inline void appendTelemetryU32(uint8_t* buf, int& off, uint8_t id, uint32_t val) {
  buf[off] = id;
  memcpy(&buf[off + 1], &val, 4);
  off += 5;
}

void taskNetwork(void* pv) {
  uint8_t activePids[MAX_ACTIVE];
  uint32_t lastBroadcastMs = 0;

  for (;;) {
    webSocket.loop();
    httpServer.handleClient();
    flushWsTxtOutbox();
    wsHasClients = (webSocket.connectedClients() > 0);

    uint32_t nowMs = millis();
    if (!otaInProgress && webSocket.connectedClients() > 0 && (nowMs - lastBroadcastMs) >= 33) {
      lastBroadcastMs = nowMs;

      int count = getActivePids(activePids);
      uint8_t buf[2 + (MAX_ACTIVE + 20) * 5];
      int off = 2;
      float* readBuf = getReadValueBuf();
      float* readUdsBuf = getReadUdsValueBuf();

      for (int i = 0; i < count; i++) {
        uint8_t id = activePids[i];
        int uIdx = findUdsIndexByVid(id);
        float v = 0.0f;
        if (uIdx >= 0) {
          v = readUdsBuf[uIdx];
        } else {
          int idx = findParamIndexByPid(id);
          v = (idx >= 0) ? readBuf[idx] : 0.0f;
        }
        appendTelemetryItem(buf, off, id, v);
      }

      StatsData snapStats;
      LivePerf snapPerf;
      portENTER_CRITICAL(&statsMux);
      snapStats = stats;
      snapPerf  = livePerf;
      portEXIT_CRITICAL(&statsMux);

      appendTelemetryItem(buf, off, 0xF0, snapPerf.speedReal);
      appendTelemetryItem(buf, off, 0xF1, (float)snapPerf.timerState);
      appendTelemetryItem(buf, off, 0xF2, snapPerf.timerCurrent);
      appendTelemetryItem(buf, off, 0xF3, snapPerf.timer060);
      appendTelemetryItem(buf, off, 0xF4, snapStats.best0100);
      appendTelemetryItem(buf, off, 0xF5, snapStats.best060);
      appendTelemetryItem(buf, off, 0xF6, snapStats.maxSpeed);
      appendTelemetryItem(buf, off, 0xF7, snapStats.maxRpm);
      appendTelemetryItem(buf, off, 0xF8, snapStats.tripKm);
      appendTelemetryItem(buf, off, 0xF9, snapStats.totalKm);
      appendTelemetryItem(buf, off, 0xFA, snapPerf.accelG);
      appendTelemetryItem(buf, off, 0xFB, snapStats.maxCoolant);
      appendTelemetryItem(buf, off, 0xFC, snapStats.totalHours);
      appendTelemetryItem(buf, off, 0xFD, (float)snapPerf.canHz);
      appendTelemetryU32(buf, off, 0xFE, snapPerf.espMs);
      appendTelemetryU32(buf, off, 0xFF, snapPerf.canSeq);

      buf[0] = 0xAA;
      buf[1] = (uint8_t)(count + 16);
      webSocket.broadcastBIN(buf, off);
    }
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

// ============================================================
// SETUP / LOOP
// ============================================================
void setup() {
  Serial.begin(115200);
  delay(500);

  for (int i = 0; i < NUM_PARAMS; i++) {
    valueBuf[0][i] = 0.0f;
    valueBuf[1][i] = 0.0f;
    paramHasVal[i] = false;
  }
  for (int i = 0; i < NUM_UDS_PARAMS; i++) {
    udsValueBuf[0][i] = 0.0f;
    udsValueBuf[1][i] = 0.0f;
  }

  wsOutMutex = xSemaphoreCreateMutex();
  dbgMutex   = xSemaphoreCreateMutex();
  loadStatsFromNVS();
  dbgLog("Boot Polo Telemetry (%s %s)", __DATE__, __TIME__);

  if (!initCAN()) {
    dbgLog("[ERRO] Falha ao iniciar CAN");
    while (true) delay(1000);
  }
  dbgLog("TWAI CAN 500 kbps iniciado");

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);
#ifdef CONFIG_IDF_TARGET_ESP32C3
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
#endif
  esp_wifi_set_ps(WIFI_PS_NONE);
  Serial.print("AP iniciado. IP: ");
  Serial.println(WiFi.softAPIP());

  httpServer.on("/", handleRoot);
  httpServer.on("/debug", HTTP_GET, handleDebugHttp);
  httpServer.on("/scanlog", HTTP_GET, handleScanLogHttp);
  httpServer.on("/update", HTTP_GET, handleOtaPage);
  httpServer.on("/update", HTTP_POST, handleOtaDone, handleOtaUpload);
  httpServer.begin();
  Serial.println("Servidor HTTP iniciado na porta 80 (dashboard, /debug, /scanlog, /update).");

  webSocket.begin();
  webSocket.onEvent(onWsEvent);
  webSocket.enableHeartbeat(15000, 3000, 2);

  // Lista inicial padrao ate o dashboard conectar e enviar "set"
  const uint8_t initPids[] = {0x0C, 0x0D, 0x04, 0x05, 0x0F, 0x11, 0x2F, 0x42, 0x0B, 0x52};
  setActivePids(initPids, sizeof(initPids));

#ifdef CONFIG_FREERTOS_UNICORE
  xTaskCreatePinnedToCore(taskCAN, "taskCAN", 6144, NULL, 2, NULL, 0);
  xTaskCreatePinnedToCore(taskNetwork, "taskNetwork", 5120, NULL, 1, NULL, 0);
#else
  xTaskCreatePinnedToCore(taskCAN, "taskCAN", 6144, NULL, configMAX_PRIORITIES - 2, NULL, 1);
  xTaskCreatePinnedToCore(taskNetwork, "taskNetwork", 5120, NULL, 1, NULL, 0);
#endif
}

void loop() {
  vTaskDelay(pdMS_TO_TICKS(1000));
}
