// ============================================================
// Polo Telemetry - ESP32 / ESP32-C3 <-> CAN Bus <-> WebSocket
// Calibrado para VW Polo 1.0 MPI 2020 (MQ200 5M) + 205/50R17
// ============================================================

#include <Arduino.h>
#include "driver/twai.h"
#include <WiFi.h>
#include "esp_wifi.h"
#include <WebServer.h>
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
  {0x49, TIER_FAST, "pedalD"},
  {0x4A, TIER_FAST, "pedalE"},
  {0x4B, TIER_FAST, "pedalF"},
  {0x4C, TIER_FAST, "cmdThrottle"},
  {0x5A, TIER_FAST, "relPedal"},
  {0xA4, TIER_FAST, "gearReal"},

  // Medium tier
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

float decodeUdsPID(uint8_t vid, const uint8_t* data, int dataLen) {
  if (dataLen < 1) return 0.0f;
  switch (vid) {
    case 0xB0: // 0x11BE: ((A*256+B) - 2731) / 10.0
      if (dataLen < 2) return 0.0f;
      return (((data[0] * 256) + data[1]) - 2731) / 10.0f;
    case 0xB1: // 0xF45C
    case 0xB7: // 0xF405
      return (float)data[0] - 40.0f;
    case 0xB2: // 0x202F (ECU)
    case 0xBE: // 0x202F (Cluster)
      return (float)data[0] - 58.0f;
    case 0xB3: // 0xF442
      if (dataLen < 2) return 0.0f;
      return ((data[0] * 256) + data[1]) / 1000.0f;
    case 0xB4: // 0xF45E
      if (dataLen < 2) return 0.0f;
      return ((data[0] * 256) + data[1]) / 20.0f;
    case 0xB5: // 0xF462
      return (float)data[0] - 125.0f;
    case 0xB6: // 0xF4A6
      if (dataLen < 4) return 0.0f;
      return ((uint32_t)data[0] << 24 | (uint32_t)data[1] << 16 |
              (uint32_t)data[2] << 8  | (uint32_t)data[3]) * 0.1f;
    case 0xB8: // 0xF40B
      return (float)data[0];
    case 0xB9: // 0x1173
    case 0xBA: // 0x1174
    case 0xBB: // 0x1175
      return (float)((int8_t)data[0]) * 0.75f;
    case 0xBC: // 0x2203 Cluster Odo
      if (dataLen >= 4) {
        return (float)(((uint32_t)data[0] << 24) | ((uint32_t)data[1] << 16) |
                       ((uint32_t)data[2] << 8)  | (uint32_t)data[3]);
      } else if (dataLen == 3) {
        return (float)(((uint32_t)data[0] << 16) | ((uint32_t)data[1] << 8) | (uint32_t)data[2]);
      } else if (dataLen == 2) {
        return (float)((data[0] << 8) | data[1]);
      }
      return (float)data[0];
    case 0xBD: // 0x2206 Fuel liters
      return (float)data[0];
    case 0xBF: // 0x2201 Ext temp
      return data[0] * 0.5f - 50.0f;
    case 0xC0: // 0x2200 Cluster volt
      return data[0] * 0.1f;
    case 0xC1: // 0x4C01..0x4C04 Wheel speeds
    case 0xC2:
    case 0xC3:
    case 0xC4:
      if (dataLen < 2) return 0.0f;
      return ((data[0] * 256) + data[1]) * 0.01f;
    case 0xC5: // 0x1001 Brake pressure
      if (dataLen < 2) return 0.0f;
      return (float)((int16_t)((data[0] << 8) | data[1])) * 0.1f;
    case 0xC6: // 0x1001 Steering angle
      if (dataLen < 2) return 0.0f;
      return (float)((int16_t)((data[0] << 8) | data[1])) * 0.01f;
    case 0xC7: // 0x2B00 Gateway batt
      if (dataLen >= 2) return ((data[0] * 256) + data[1]) * 0.001f;
      return data[0] * 0.1f;
    default:
      return 0.0f;
  }
}

// ============================================================
// Lista de PIDs ativos -- double buffer
// ============================================================
#define MAX_ACTIVE 32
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
};

portMUX_TYPE statsMux = portMUX_INITIALIZER_UNLOCKED;
StatsData stats = {0, 0, 0, 0, 0, 0, 0, 0};
LivePerf livePerf = {0, 0, 0, 0, 0, 0};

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
static const int WS_OUTBOX_CAP = 4;
String wsPendingTxt[WS_OUTBOX_CAP];
int wsOutHead = 0, wsOutTail = 0, wsOutCount = 0;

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
    twai_initiate_recovery();
    vTaskDelay(pdMS_TO_TICKS(20));
  } else if (st.state == TWAI_STATE_STOPPED) {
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

// Troca generica ISO-TP (ISO 15765-2): suporta Single Frame (0x0X) e Multi-Frame (0x1X)
int isoTpQuery(uint32_t txId, const uint8_t* req, uint8_t reqLen,
               uint8_t* outBuf, int maxOut, uint32_t* outRespId, uint32_t timeoutMs = 250,
               uint8_t* outNrc = NULL) {
  if (outNrc) *outNrc = 0;
  if (reqLen > 7) return -1;
  uint8_t frame[8];
  memset(frame, 0x55, 8);
  frame[0] = reqLen;
  memcpy(&frame[1], req, reqLen);

  // Drena fila RX antes da consulta
  twai_message_t rx;
  while (twai_receive(&rx, 0) == ESP_OK) {}

  if (!sendCANFrame(txId, frame, 8)) return -1;

  uint32_t start = millis();
  uint32_t respId = 0;
  int totalLen = -1;
  int copied = 0;
  uint8_t expectedPos = req[0] + 0x40;

  while ((millis() - start) < timeoutMs) {
    if (twai_receive(&rx, pdMS_TO_TICKS(5)) != ESP_OK) continue;
    if (rx.identifier < 0x700 || rx.identifier > 0x7FF) continue;
    if (txId != 0x7DF && rx.identifier < 0x700) continue;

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

    for (int bit = 0; bit < 32; bit++) {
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

void readUdsPartNumber(uint32_t reqId, char* outPart, int maxLen) {
  outPart[0] = 0;
  uint8_t req[3] = {0x22, 0xF1, 0x87};
  uint8_t resp[48];
  int n = isoTpQuery(reqId, req, 3, resp, sizeof(resp), NULL, 80);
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
  // Usa UDS TesterPresent (0x3E 0x00) que responde em modulos VW MQB, mais 01 00 em 0x7E0..0x7E7
  uint8_t udsTp[8] = {0x02, 0x3E, 0x00, 0x55, 0x55, 0x55, 0x55, 0x55};
  uint8_t obdReq[8] = {0x02, 0x01, 0x00, 0x55, 0x55, 0x55, 0x55, 0x55};

  for (uint32_t modId = 0x700; modId <= 0x7E7 && count < MAX_MODULES; modId++) {
    twai_message_t rx;
    while (twai_receive(&rx, 0) == ESP_OK) {}

    sendCANFrame(modId, (modId >= 0x7E0) ? obdReq : udsTp, 8);
    uint32_t start = millis();
    while ((millis() - start) < 12) {
      if (twai_receive(&rx, pdMS_TO_TICKS(2)) == ESP_OK) {
        if (rx.identifier < 0x700 || rx.identifier > 0x7FF) continue;
        uint8_t sid = rx.data[1];
        if (sid == 0x7E || sid == 0x41 || sid == 0x7F) {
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
    readUdsPartNumber(outModules[i].reqId, outModules[i].partNo, sizeof(outModules[i].partNo));
  }
  *outCount = count;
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

void performRescan(bool deep) {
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
  enqueueWsTxt(out);

  uint8_t prevActive[MAX_ACTIVE];
  int prevCount = getActivePids(prevActive);
  uint8_t filtered[MAX_ACTIVE];
  int filteredCount = 0;
  for (int i = 0; i < prevCount; i++) {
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
      float val = decodeUdsPID(UDS_TABLE[i].vid, data, dLen);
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

      vidsArr.add(String(vidHex));
      JsonObject it = itemsArr.add<JsonObject>();
      it["vid"]  = vidHex;
      it["tx"]   = txHex;
      it["did"]  = didHex;
      it["name"] = UDS_TABLE[i].name;
      it["val"]  = val;
      it["raw"]  = rawHex;
    }
    vTaskDelay(pdMS_TO_TICKS(1));
  }

  String out;
  serializeJson(doc, out);
  enqueueWsTxt(out);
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

  for (;;) {
    recoverCANIfNeeded();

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

    int count = getActivePids(activePids);
    uint8_t pollList[MAX_ACTIVE + 2];
    int pollCount = 0;
    int medCount = 0;
    int slowCount = 0;
    int udsPollCount = 0;

    bool hasRpm = false, hasSpeed = false;
    for (int i = 0; i < count; i++) {
      uint8_t pid = activePids[i];
      if (findUdsIndexByVid(pid) >= 0) {
        udsPollList[udsPollCount++] = pid;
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
        slowList[slowCount++] = pid;
      }
    }

    // Sempre consulta RPM e Velocidade mesmo sem clientes para manter stats/0-100
    if (!hasRpm)   pollList[pollCount++] = 0x0C;
    if (!hasSpeed) pollList[pollCount++] = 0x0D;
    if (medCount > 0) {
      pollList[pollCount++] = medList[medIdx % medCount];
      medIdx++;
    }
    if (slowCount > 0 && (cycleNum % 8) == 0) {
      pollList[pollCount++] = slowList[slowIdx % slowCount];
      slowIdx++;
    }
    cycleNum++;

    float* writeBuf = getWriteValueBuf();
    for (int i = 0; i < pollCount; i++) {
      uint8_t pid = pollList[i];
      payload[2] = pid;
      sendCANFrame(0x7DF, payload, 8);

      OBDResponse resp;
      if (waitForResponse(0x01, pid, resp, 15)) {
        int idx = findParamIndexByPid(pid);
        if (idx >= 0) {
          float val = decodePID(pid, &resp.data[3]);
          writeBuf[idx] = val;

          if (pid == 0x0D) {
            updateSpeedTelemetryAndTimer(val);
          } else if (pid == 0x0C) {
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
      }
    }
    publishValueBuf();

    if (udsPollCount > 0 && (cycleNum % 2) == 0) {
      uint8_t vid = udsPollList[udsIdx % udsPollCount];
      udsIdx++;
      int uIdx = findUdsIndexByVid(vid);
      if (uIdx >= 0) {
        uint8_t uData[32];
        int uLen = 0;
        if (queryUdsDid(UDS_TABLE[uIdx].txId, UDS_TABLE[uIdx].did, uData, sizeof(uData), &uLen, 20)) {
          float* writeUdsBuf = getWriteUdsValueBuf();
          writeUdsBuf[uIdx] = decodeUdsPID(vid, uData, uLen);
          publishUdsValueBuf();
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
// HTTP
// ============================================================
void handleRoot() {
  httpServer.send_P(200, "text/html", DASHBOARD_HTML);
}

// ============================================================
// WebSocket: comandos
// ============================================================
void onWsEvent(uint8_t num, WStype_t type, uint8_t* payload, size_t length) {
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

void taskNetwork(void* pv) {
  uint8_t activePids[MAX_ACTIVE];
  uint32_t lastBroadcastMs = 0;

  for (;;) {
    webSocket.loop();
    httpServer.handleClient();
    flushWsTxtOutbox();

    uint32_t nowMs = millis();
    if (webSocket.connectedClients() > 0 && (nowMs - lastBroadcastMs) >= 33) {
      lastBroadcastMs = nowMs;

      int count = getActivePids(activePids);
      uint8_t buf[2 + (MAX_ACTIVE + 16) * 5];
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

      buf[0] = 0xAA;
      buf[1] = (uint8_t)(count + 14);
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
  }
  for (int i = 0; i < NUM_UDS_PARAMS; i++) {
    udsValueBuf[0][i] = 0.0f;
    udsValueBuf[1][i] = 0.0f;
  }

  wsOutMutex = xSemaphoreCreateMutex();
  loadStatsFromNVS();

  if (!initCAN()) {
    Serial.println("[ERRO] Falha ao iniciar CAN.");
    while (true) delay(1000);
  }

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);
#ifdef CONFIG_IDF_TARGET_ESP32C3
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
#endif
  esp_wifi_set_ps(WIFI_PS_NONE);
  Serial.print("AP iniciado. IP: ");
  Serial.println(WiFi.softAPIP());

  httpServer.on("/", handleRoot);
  httpServer.begin();
  Serial.println("Servidor HTTP iniciado na porta 80 (dashboard).");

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
