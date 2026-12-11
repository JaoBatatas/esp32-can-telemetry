#pragma once

const char DASHBOARD_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, maximum-scale=1, user-scalable=no">
<title>Polo Telemetry</title>
<style>
  html, body { margin:0; padding:0; width:100%; height:100%; background:#000; overflow:hidden;
    -webkit-user-select:none; user-select:none; -webkit-touch-callout:none; }
  * { box-sizing:border-box; }
  #stage { position:absolute; top:0; left:0; width:100%; height:100%; background:#000; }
  canvas { position:absolute; top:0; left:0; display:block; }
  .topBtn { position:absolute; top:0.8%; width:9.8%; min-width:68px; height:4.5%; min-height:28px;
    background:rgba(30,30,30,0.9); border:1px solid #444; color:#ccc;
    font-family:Helvetica,Arial,sans-serif; font-size:11px; font-weight:bold;
    text-align:center; line-height:28px; z-index:50; cursor:pointer; }
  .topBtn.active { background:#a30; color:#fff; border-color:#d40; }
  .topBtn.rec { background:#b11; color:#fff; border-color:#f44; }
  #btnEdit { right:0.8%; }
  #btnDiag { right:11.4%; }
  #btnPerf { right:22.0%; }
  #btnLog  { right:32.6%; }
  #alertBar { position:absolute; top:0.8%; left:1%; padding:4px 10px; background:#a11; color:#fff;
    border:1px solid #f55; font-family:Helvetica,Arial,sans-serif; font-size:12px; font-weight:bold;
    display:none; z-index:55; }
  .panel { position:absolute; top:5.5%; left:6%; width:88%; height:86%; background:#111;
    border:2px solid #555; display:none; font-family:Helvetica,Arial,sans-serif; color:#eee;
    padding:12px 14px; overflow:hidden; z-index:60; }
  .panel h2 { margin:0 0 8px 0; font-size:17px; font-weight:bold; color:#fff; }
  #editOpts { height:82%; overflow-y:auto; -webkit-overflow-scrolling:touch; padding-right:4px; }
  .opt { display:inline-block; width:23.8%; min-height:54px; margin:0.5%; background:#222;
    border:1px solid #444; color:#ddd; font-size:11px; text-align:center; line-height:1.25;
    overflow:hidden; float:left; padding:7px 4px; cursor:pointer; }
  .opt.sel { background:#063; border-color:#0a5; color:#fff; }
  .opt.unsup { opacity:0.35; }
  .closeBtn { position:absolute; bottom:10px; right:12px; width:110px; height:36px; background:#333;
    border:1px solid #666; color:#fff; text-align:center; line-height:36px; font-size:13px;
    font-weight:bold; z-index:61; cursor:pointer; }
  .diagGrid { overflow:hidden; margin-bottom:4px; }
  .diagBtn { display:inline-block; float:left; width:32.3%; padding:6px 7px; margin:0.4% 0.5%;
    background:#1a2a33; border:1px solid #2a4a5a; color:#bfe; font-size:11px; text-align:left; cursor:pointer;
    white-space:nowrap; overflow:hidden; text-overflow:ellipsis; }
  .diagBtn.danger { background:#331a1a; border-color:#5a2a2a; color:#eba; }
  .udsRow { margin:4px 0 6px 0; font-size:12px; color:#ccc; overflow:hidden; }
  .udsIn { width:64px; background:#0a0a0a; border:1px solid #444; color:#fff; padding:4px 6px;
    font-family:monospace; font-size:12px; margin:0 8px 0 4px; text-transform:uppercase; }
  .udsGo { display:inline-block; padding:4px 10px; background:#1c3526; border:1px solid #2e6b46;
    color:#9fe; font-size:11px; font-weight:bold; cursor:pointer; }
  #diagOut { background:#0a0a0a; border:1px solid #333; padding:8px 10px; height:40%;
    overflow-y:auto; -webkit-overflow-scrolling:touch; font-family:monospace; font-size:12px;
    color:#8fd; white-space:pre-wrap; margin-top:4px; }
  #diagPeriodic { margin-top:6px; font-size:12px; color:#ccc; }
  .perfHero { background:#0a0a0a; border:1px solid #333; padding:10px 14px; margin-bottom:10px; overflow:hidden; }
  .perfBig { float:left; width:48%; }
  .perfTime { font-size:42px; font-weight:bold; color:#1fb6ff; font-family:monospace; line-height:1.05; }
  .perfState { font-size:13px; font-weight:bold; color:#ff9a1f; margin-top:4px; }
  .perfSplit { float:right; width:48%; text-align:right; font-size:15px; color:#ddd; padding-top:8px; }
  .recGrid { overflow:hidden; margin-bottom:10px; }
  .recCard { float:left; width:24%; margin:0.5%; background:#181818; border:1px solid #333; padding:8px; }
  .recLbl { font-size:10px; color:#999; margin-bottom:4px; }
  .recVal { font-size:18px; font-weight:bold; color:#f5f5f5; font-family:monospace; }
  .perfActions { overflow:hidden; margin-top:6px; }
  .perfBtn { float:left; padding:9px 14px; margin-right:8px; background:#1a2a33; border:1px solid #2a4a5a;
    color:#bfe; font-size:12px; font-weight:bold; cursor:pointer; }
  .perfBtn.danger { background:#331a1a; border-color:#5a2a2a; color:#eba; }
  #statusBar { position:absolute; bottom:2px; left:6px; font-family:Helvetica,Arial,sans-serif;
    font-size:10px; color:#666; z-index:55; }
</style>
</head>
<body>
<div id="stage">
  <canvas id="c"></canvas>
  <div id="alertBar"></div>
  <div id="btnLog" class="topBtn">LOG CSV</div>
  <div id="btnPerf" class="topBtn">0-100 / REC</div>
  <div id="btnDiag" class="topBtn">DIAGNOST.</div>
  <div id="btnEdit" class="topBtn">EDITAR</div>

  <div id="editPanel" class="panel">
    <h2 id="editTitle">Escolha o parametro</h2>
    <div id="editOpts"></div>
    <div id="editClose" class="closeBtn">FECHAR</div>
  </div>

  <div id="perfPanel" class="panel">
    <h2>Cronometro 0-100 km/h &amp; Recordes (NVS)</h2>
    <div class="perfHero">
      <div class="perfBig">
        <div class="perfTime" id="perfTimerTxt">0.00 s</div>
        <div class="perfState" id="perfStateTxt">AGUARDANDO PARAR</div>
      </div>
      <div class="perfSplit">
        <div>0-60 km/h: <strong id="perf060Txt">--</strong></div>
        <div style="margin-top:6px;">Vel. Calibrada (205/50R17): <strong id="perfSpdTxt">0.0 km/h</strong></div>
        <div style="margin-top:6px;">Forca G Longitudinal: <strong id="perfGTxt">0.00 G</strong></div>
      </div>
    </div>
    <div class="recGrid">
      <div class="recCard"><div class="recLbl">MELHOR 0-100</div><div class="recVal" id="recBest100">--</div></div>
      <div class="recCard"><div class="recLbl">MELHOR 0-60</div><div class="recVal" id="recBest060">--</div></div>
      <div class="recCard"><div class="recLbl">VEL. MAXIMA</div><div class="recVal" id="recMaxSpd">--</div></div>
      <div class="recCard"><div class="recLbl">RPM MAXIMO</div><div class="recVal" id="recMaxRpm">--</div></div>
      <div class="recCard"><div class="recLbl">TEMP. MAX. MOTOR</div><div class="recVal" id="recMaxClt">--</div></div>
      <div class="recCard"><div class="recLbl">TRIP (PARCIAL)</div><div class="recVal" id="recTripKm">--</div></div>
      <div class="recCard"><div class="recLbl">KM TOTAIS (NVS)</div><div class="recVal" id="recTotalKm">--</div></div>
      <div class="recCard"><div class="recLbl">HORAS MOTOR</div><div class="recVal" id="recTotalHrs">--</div></div>
    </div>
    <div class="perfActions">
      <div class="perfBtn" id="btnResetTimer">REARMAR 0-100</div>
      <div class="perfBtn" id="btnResetTrip">ZERAR TRIP</div>
      <div class="perfBtn danger" id="btnResetRec">ZERAR RECORDES</div>
    </div>
    <div id="perfClose" class="closeBtn">FECHAR</div>
  </div>

  <div id="diagPanel" class="panel">
    <h2>Diagnostico OBD-II / UDS</h2>
    <div class="diagGrid">
      <div class="diagBtn" id="diagRescanFast">PIDs MODO 01 (rapido)</div>
      <div class="diagBtn" id="diagRescanDeep">MODULOS UDS + VIN</div>
      <div class="diagBtn" id="diagScanUds">PIDs ESTENDIDOS (UDS 22)</div>
      <div class="diagBtn" id="diagDtcStored">DTCs ARMAZENADOS (03)</div>
      <div class="diagBtn" id="diagDtcPending">DTCs PENDENTES (07)</div>
      <div class="diagBtn" id="diagDtcPerm">DTCs PERMANENTES (0A)</div>
      <div class="diagBtn" id="diagVin">VEICULO / VIN (Modo 09)</div>
      <div class="diagBtn" id="diagSniff">SNIFFER CAN PASSIVO (2s)</div>
      <div class="diagBtn danger" id="diagClear">APAGAR DTCs E MIL (04)</div>
    </div>
    <div class="udsRow">
      UDS 22 manual: TX<input id="udsTxIn" class="udsIn" value="7E0" maxlength="3">
      DID<input id="udsDidIn" class="udsIn" value="11BE" maxlength="4">
      <span id="diagUdsRead" class="udsGo">LER UDS 22</span>
    </div>
    <div id="diagOut">Selecione uma acao acima.</div>
    <div id="diagPeriodic">
      <label><input type="checkbox" id="diagPeriodicChk"> Leitura periodica Modo 03 a cada</label>
      <select id="diagPeriodicInterval"><option value="30">30s</option><option value="60" selected>60s</option><option value="120">120s</option></select>
      <span id="diagPeriodicStatus" style="color:#999;"></span>
    </div>
    <div id="diagClose" class="closeBtn">FECHAR</div>
  </div>

  <div id="logPanel" class="panel">
    <h2>Exportar Log CSV</h2>
    <div id="logInfo" style="font-size:12px; color:#9fd; margin-bottom:8px;"></div>
    <textarea id="logText" readonly style="width:100%; height:68%; background:#0a0a0a; color:#8fd; border:1px solid #333; font-family:monospace; font-size:11px; padding:8px;"></textarea>
    <div class="perfActions" style="margin-top:8px;">
      <div class="perfBtn" id="btnLogSelect">SELECIONAR TUDO</div>
    </div>
    <div id="logClose" class="closeBtn">FECHAR</div>
  </div>

  <div id="statusBar">-- ms/frame | -- fps</div>
</div>

<script>
(function () {
'use strict';

// ============================================================
// 1. DADOS E PARAMETROS (OBD-II + Virtuais NVS / Performance)
// ============================================================
var t0 = Date.now();
var D = {};

function tick() {
  var t = (Date.now() - t0) / 1000;
  D.rpm = Math.max(780, 3100 + 2600 * Math.sin(t * 0.45) + (Math.random() * 40 - 20));
  D.speed = Math.max(0, 65 + 60 * Math.sin(t * 0.28));
  D.speedReal = D.speed * 1.0246;
  D.engineLoad = Math.max(0, Math.min(100, 35 + 35 * Math.sin(t * 0.45)));
  D.coolantTemp = 89 + 3 * Math.sin(t * 0.03);
  D.oilTemp = 94 + 4 * Math.sin(t * 0.025);
  D.stft1 = 5 * Math.sin(t * 0.6);
  D.ltft1 = 2.4 * Math.sin(t * 0.05);
  D.map = 32 + 65 * Math.max(0, Math.sin(t * 0.45));
  D.timingAdv = 12 + 12 * Math.sin(t * 0.5);
  D.intakeTemp = 34 + 8 * Math.max(0, Math.sin(t * 0.45));
  D.maf = 6 + 38 * Math.max(0, Math.sin(t * 0.45));
  D.throttlePos = Math.max(0, Math.min(100, 40 + 45 * Math.sin(t * 0.45)));
  D.o2b1s1 = 0.45 + 0.4 * Math.sin(t * 1.3);
  D.o2b1s2 = 0.5 + 0.35 * Math.sin(t * 1.1);
  D.lambdaB1S1 = 1.0 + 0.05 * Math.sin(t * 1.3);
  D.lambdaB1S2 = 1.0 + 0.05 * Math.sin(t * 1.1);
  D.runTime = Math.floor(t);
  D.milDist = 0;
  D.evapPurge = Math.max(0, 20 + 20 * Math.sin(t * 0.2));
  D.fuelLevel = Math.max(0, 71 - t * 0.0015);
  D.warmups = 4;
  D.distClear = 1240;
  D.baro = 96;
  D.catTempB1S1 = 440 + 70 * Math.sin(t * 0.1);
  D.moduleV = 14.1 + 0.3 * Math.sin(t * 0.2);
  D.absLoad = Math.max(0, Math.min(120, 40 + 35 * Math.sin(t * 0.45)));
  D.lambda = 1.0 + 0.12 * Math.sin(t * 0.45);
  D.relThrottle = Math.max(0, Math.min(100, 20 + 20 * Math.sin(t * 0.45)));
  D.ambientTemp = 25 + 2 * Math.sin(t * 0.02);
  D.throttleB = D.throttlePos;
  D.pedalD = D.throttlePos * 0.9;
  D.pedalE = D.throttlePos * 0.9;
  D.cmdThrottle = D.throttlePos;
  D.maxAirFlow = 120;
  D.ethanol = 27;
  D.fuelRate = 1.2 + 8.5 * Math.max(0, Math.sin(t * 0.45));
  D.actualTorque = 25 + 65 * Math.max(0, Math.sin(t * 0.45));
  D.demandTorque = D.actualTorque + 3;
  D.status = 0;
  D.fuelSys = 2;
  D.o2Present = 3;
  D.obdStd = 6;
  D.fuelType = 17;
  D.timerState = 1;
  D.timerCurrent = 0;
  D.timer060 = 0;
  D.best0100 = 12.84;
  D.best060 = 5.42;
  D.maxSpeed = 128.4;
  D.maxRpm = 5920;
  D.tripKm = 14.6;
  D.totalKm = 1842.3;
  D.accelG = 0.28 * Math.cos(t * 0.28);
  D.maxCoolant = 93;
  D.totalHours = 42.5;
  D.canHz = 0;
  D.oilTempUds1 = 94 + 4 * Math.sin(t * 0.025);
  D.oilTempUds2 = D.oilTempUds1;
  D.oilTempUds3 = D.oilTempUds1;
  D.battUds = D.moduleV;
  D.fuelRateUds = D.fuelRate;
  D.torqueUds = D.actualTorque;
  D.odoEcuUds = 48210.4;
  D.coolantUds = D.coolantTemp;
  D.mapUds = D.map;
  D.knockCyl1 = 0;
  D.knockCyl2 = -0.75 * Math.max(0, Math.sin(t * 0.7));
  D.knockCyl3 = 0;
  D.odoCluster = 48210;
  D.fuelLiters = 28;
  D.oilTempCluster = D.oilTempUds1;
  D.extTempCluster = D.ambientTemp;
  D.voltCluster = D.moduleV;
  D.wheelFL = D.speedReal;
  D.wheelFR = D.speedReal;
  D.wheelRL = D.speedReal;
  D.wheelRR = D.speedReal;
  D.brakePress = Math.max(0, -18 * Math.sin(t * 0.28));
  D.steerAngle = 25 * Math.sin(t * 0.35);
  D.battGateway = D.moduleV;
}

function decodeFuelSysText(v) {
  var c = Math.round(v || 0);
  if (c === 1) return 'Malha aberta (frio)';
  if (c === 2) return 'Malha fechada (O2)';
  if (c === 4) return 'Aberta (carga/corte)';
  if (c === 8) return 'Aberta (falha)';
  if (c === 16) return 'Fechada c/ falha';
  return c === 0 ? 'Desligado' : 'Codigo ' + c;
}

function decodeO2PresentText(v) {
  var m = Math.round(v || 0), list = [];
  var names = ['B1S1','B1S2','B1S3','B1S4','B2S1','B2S2','B2S3','B2S4'];
  for (var i = 0; i < 8; i++) if (m & (1 << i)) list.push(names[i]);
  return list.length ? list.join(', ') : 'Nenhum';
}

function decodeObdStdText(v) {
  var c = Math.round(v || 0);
  var map = {1:'OBD-II CARB',2:'OBD EPA',3:'OBD + OBD-II',4:'OBD-I',5:'Nao OBD',6:'EOBD',
             7:'EOBD + OBD-II',8:'EOBD + OBD',9:'EOBD+OBD+OBD-II',10:'JOBD',11:'JOBD + OBD-II',
             12:'JOBD + EOBD',13:'JOBD+EOBD+OBD-II',17:'EMD',28:'OBDBr-1',29:'OBDBr-2'};
  return map[c] || ('Padrao #' + c);
}

function decodeFuelTypeText(v) {
  var c = Math.round(v || 0);
  var map = {0:'N/D',1:'Gasolina',2:'Metanol',3:'Etanol',4:'Diesel',5:'GLP',6:'GNV',
             7:'Propano',8:'Eletrico',17:'Flex (Gas/Et)',18:'Flex (Gas/Et)',
             19:'Flex (Gas/Met)',20:'Flex (Et/Gas)',21:'Hibrido Gas.'};
  return map[c] || ('Tipo #' + c);
}

var PARAMS = {
  status:       { label:'STATUS / MIL',       pid:'01', type:'text', get:function(){ var v=Math.round(D.status||0); return 'MIL: '+((v&128)?'LIGADO':'DESL.')+' | DTCs: '+(v&127); } },
  fuelSys:      { label:'SISTEMA COMBUST.',   pid:'03', type:'text', get:function(){ return decodeFuelSysText(D.fuelSys); } },
  engineLoad:   { label:'CARGA DO MOTOR',     pid:'04', unit:'%',   min:0,    max:100,   dec:0, get:function(){ return D.engineLoad||0; } },
  coolantTemp:  { label:'TEMP. LIQUIDO ARREF.',pid:'05',unit:'C',   min:-40,  max:130,   dec:0, get:function(){ return D.coolantTemp||0; } },
  stft1:        { label:'CORR. CURTA B1',     pid:'06', unit:'%',   min:-100, max:100,   dec:1, get:function(){ return D.stft1||0; } },
  ltft1:        { label:'CORR. LONGA B1',     pid:'07', unit:'%',   min:-100, max:100,   dec:1, get:function(){ return D.ltft1||0; } },
  stft2:        { label:'CORR. CURTA B2',     pid:'08', unit:'%',   min:-100, max:100,   dec:1, get:function(){ return D.stft2||0; } },
  ltft2:        { label:'CORR. LONGA B2',     pid:'09', unit:'%',   min:-100, max:100,   dec:1, get:function(){ return D.ltft2||0; } },
  fuelPress:    { label:'PRESSAO COMBUST.',   pid:'0A', unit:'kPa', min:0,    max:765,   dec:0, get:function(){ return D.fuelPress||0; } },
  map:          { label:'PRESSAO COLETOR MAP',pid:'0B', unit:'kPa', min:0,    max:255,   dec:0, get:function(){ return D.map||0; } },
  rpm:          { label:'RPM',                pid:'0C', unit:'',    min:0,    max:7000,  dec:0, get:function(){ return D.rpm||0; } },
  speed:        { label:'VELOCIDADE OBD',     pid:'0D', unit:'km/h',min:0,    max:200,   dec:0, get:function(){ return D.speedReal!==undefined?D.speedReal:(D.speed||0); } },
  timingAdv:    { label:'AVANCO IGNICAO',     pid:'0E', unit:'graus',min:-64, max:64,    dec:1, get:function(){ return D.timingAdv||0; } },
  intakeTemp:   { label:'TEMP. ADMISSAO',     pid:'0F', unit:'C',   min:-40,  max:100,   dec:0, get:function(){ return D.intakeTemp||0; } },
  maf:          { label:'FLUXO DE AR MAF',    pid:'10', unit:'g/s', min:0,    max:200,   dec:1, get:function(){ return D.maf||0; } },
  throttlePos:  { label:'BORBOLETA TPS',      pid:'11', unit:'%',   min:0,    max:100,   dec:1, get:function(){ return D.throttlePos||0; } },
  o2Present:    { label:'SENSORES O2 ATIVOS', pid:'13', type:'text', get:function(){ return decodeO2PresentText(D.o2Present); } },
  o2b1s1:       { label:'O2 B1S1 TENSAO',     pid:'14', unit:'V',   min:0,    max:1.275, dec:3, get:function(){ return D.o2b1s1||0; } },
  o2b1s2:       { label:'O2 B1S2 TENSAO',     pid:'15', unit:'V',   min:0,    max:1.275, dec:3, get:function(){ return D.o2b1s2||0; } },
  o2b1s3:       { label:'O2 B1S3 TENSAO',     pid:'16', unit:'V',   min:0,    max:1.275, dec:3, get:function(){ return D.o2b1s3||0; } },
  o2b1s4:       { label:'O2 B1S4 TENSAO',     pid:'17', unit:'V',   min:0,    max:1.275, dec:3, get:function(){ return D.o2b1s4||0; } },
  o2b2s1:       { label:'O2 B2S1 TENSAO',     pid:'18', unit:'V',   min:0,    max:1.275, dec:3, get:function(){ return D.o2b2s1||0; } },
  o2b2s2:       { label:'O2 B2S2 TENSAO',     pid:'19', unit:'V',   min:0,    max:1.275, dec:3, get:function(){ return D.o2b2s2||0; } },
  o2b2s3:       { label:'O2 B2S3 TENSAO',     pid:'1A', unit:'V',   min:0,    max:1.275, dec:3, get:function(){ return D.o2b2s3||0; } },
  o2b2s4:       { label:'O2 B2S4 TENSAO',     pid:'1B', unit:'V',   min:0,    max:1.275, dec:3, get:function(){ return D.o2b2s4||0; } },
  obdStd:       { label:'PADRAO OBD',         pid:'1C', type:'text', get:function(){ return decodeObdStdText(D.obdStd); } },
  runTime:      { label:'TEMPO MOTOR LIGADO', pid:'1F', unit:'s',   min:0,    max:3600,  dec:0, get:function(){ return D.runTime||0; } },
  milDist:      { label:'DIST. COM MIL',      pid:'21', unit:'km',  min:0,    max:500,   dec:0, get:function(){ return D.milDist||0; } },
  fuelRailRel:  { label:'RAIL COMBUST. REL.', pid:'22', unit:'kPa', min:0,    max:5178,  dec:0, get:function(){ return D.fuelRailRel||0; } },
  fuelRailDir:  { label:'RAIL INJECAO DIR.',  pid:'23', unit:'kPa', min:0,    max:655350,dec:0, get:function(){ return D.fuelRailDir||0; } },
  lambdaB1S1:   { label:'LAMBDA B1S1',        pid:'24', unit:'',    min:0,    max:2,     dec:3, get:function(){ return D.lambdaB1S1||0; } },
  lambdaB1S2:   { label:'LAMBDA B1S2',        pid:'25', unit:'',    min:0,    max:2,     dec:3, get:function(){ return D.lambdaB1S2||0; } },
  lambdaB1S3:   { label:'LAMBDA B1S3',        pid:'26', unit:'',    min:0,    max:2,     dec:3, get:function(){ return D.lambdaB1S3||0; } },
  lambdaB1S4:   { label:'LAMBDA B1S4',        pid:'27', unit:'',    min:0,    max:2,     dec:3, get:function(){ return D.lambdaB1S4||0; } },
  cmdEgr:       { label:'EGR COMANDADO',      pid:'2C', unit:'%',   min:0,    max:100,   dec:1, get:function(){ return D.cmdEgr||0; } },
  egrErr:       { label:'ERRO EGR',           pid:'2D', unit:'%',   min:-100, max:100,   dec:1, get:function(){ return D.egrErr||0; } },
  evapPurge:    { label:'PURGA EVAPORATIVA',  pid:'2E', unit:'%',   min:0,    max:100,   dec:1, get:function(){ return D.evapPurge||0; } },
  fuelLevel:    { label:'NIVEL COMBUSTIVEL',  pid:'2F', unit:'%',   min:0,    max:100,   dec:0, get:function(){ return D.fuelLevel||0; } },
  warmups:      { label:'CICLOS AQUECIMENTO', pid:'30', unit:'',    min:0,    max:255,   dec:0, get:function(){ return D.warmups||0; } },
  distClear:    { label:'DIST. DESDE RESET',  pid:'31', unit:'km',  min:0,    max:9999,  dec:0, get:function(){ return D.distClear||0; } },
  evapVaporP:   { label:'PRESSAO VAPOR EVAP', pid:'32', unit:'Pa',  min:-8192,max:8192,  dec:0, get:function(){ return D.evapVaporP||0; } },
  baro:         { label:'PRESSAO BAROMETRICA',pid:'33', unit:'kPa', min:50,   max:110,   dec:0, get:function(){ return D.baro||0; } },
  lambdaCurB1S1:{ label:'LAMBDA WIDE B1S1',   pid:'34', unit:'',    min:0,    max:2,     dec:3, get:function(){ return D.lambdaCurB1S1||0; } },
  lambdaCurB1S2:{ label:'LAMBDA WIDE B1S2',   pid:'35', unit:'',    min:0,    max:2,     dec:3, get:function(){ return D.lambdaCurB1S2||0; } },
  catTempB1S1:  { label:'TEMP. CATALIS. B1',  pid:'3C', unit:'C',   min:0,    max:950,   dec:0, get:function(){ return D.catTempB1S1||0; } },
  catTempB2S1:  { label:'TEMP. CATALIS. B2',  pid:'3D', unit:'C',   min:0,    max:950,   dec:0, get:function(){ return D.catTempB2S1||0; } },
  statusDrive:  { label:'MONITORES CICLO',    pid:'41', type:'text', get:function(){ var v=Math.round(D.statusDrive||0); var comp=(v>>16)&0xFF; return 'Prontos mask: 0x'+comp.toString(16).toUpperCase(); } },
  moduleV:      { label:'TENSAO BATERIA',     pid:'42', unit:'V',   min:8,    max:16,    dec:2, get:function(){ return D.moduleV||0; } },
  absLoad:      { label:'CARGA ABSOLUTA',     pid:'43', unit:'%',   min:0,    max:150,   dec:1, get:function(){ return D.absLoad||0; } },
  lambda:       { label:'LAMBDA COMANDADO',   pid:'44', unit:'',    min:0,    max:2,     dec:3, get:function(){ return D.lambda||0; } },
  relThrottle:  { label:'TPS RELATIVO',       pid:'45', unit:'%',   min:0,    max:100,   dec:1, get:function(){ return D.relThrottle||0; } },
  ambientTemp:  { label:'TEMP. EXTERNA',      pid:'46', unit:'C',   min:-20,  max:60,    dec:0, get:function(){ return D.ambientTemp||0; } },
  throttleB:    { label:'TPS B ABSOLUTO',     pid:'47', unit:'%',   min:0,    max:100,   dec:1, get:function(){ return D.throttleB||0; } },
  throttleC:    { label:'TPS C ABSOLUTO',     pid:'48', unit:'%',   min:0,    max:100,   dec:1, get:function(){ return D.throttleC||0; } },
  pedalD:       { label:'PEDAL ACELER. D',    pid:'49', unit:'%',   min:0,    max:100,   dec:1, get:function(){ return D.pedalD||0; } },
  pedalE:       { label:'PEDAL ACELER. E',    pid:'4A', unit:'%',   min:0,    max:100,   dec:1, get:function(){ return D.pedalE||0; } },
  pedalF:       { label:'PEDAL ACELER. F',    pid:'4B', unit:'%',   min:0,    max:100,   dec:1, get:function(){ return D.pedalF||0; } },
  cmdThrottle:  { label:'ATUADOR TPS CMD.',   pid:'4C', unit:'%',   min:0,    max:100,   dec:1, get:function(){ return D.cmdThrottle||0; } },
  milTime:      { label:'TEMPO COM MIL',      pid:'4D', unit:'min', min:0,    max:6000,  dec:0, get:function(){ return D.milTime||0; } },
  timeClear:    { label:'TEMPO DESDE RESET',  pid:'4E', unit:'min', min:0,    max:6000,  dec:0, get:function(){ return D.timeClear||0; } },
  maxVals:      { label:'ESCALA MAX. SENS.',  pid:'4F', type:'text', get:function(){ var v=Math.round(D.maxVals||0); return 'L:'+(v&255)+' O2:'+((v>>8)&255)+'V MAP:'+(((v>>16)&255)*10)+'kPa'; } },
  maxAirFlow:   { label:'FLUXO AR MAX. MAF',  pid:'50', unit:'g/s', min:0,    max:2550,  dec:0, get:function(){ return D.maxAirFlow||0; } },
  fuelType:     { label:'TIPO COMBUSTIVEL',   pid:'51', type:'text', get:function(){ return decodeFuelTypeText(D.fuelType); } },
  ethanol:      { label:'% ETANOL (FLEX)',    pid:'52', unit:'%',   min:0,    max:100,   dec:0, get:function(){ return D.ethanol||0; } },
  evapAbsP:     { label:'PRESSAO EVAP ABS.',  pid:'53', unit:'kPa', min:0,    max:328,   dec:1, get:function(){ return D.evapAbsP||0; } },
  fuelRailAbs:  { label:'RAIL COMBUST. ABS.', pid:'59', unit:'kPa', min:0,    max:655350,dec:0, get:function(){ return D.fuelRailAbs||0; } },
  relPedal:     { label:'PEDAL RELATIVO',     pid:'5A', unit:'%',   min:0,    max:100,   dec:1, get:function(){ return D.relPedal||0; } },
  oilTemp:      { label:'TEMP. OLEO MOTOR',   pid:'5C', unit:'C',   min:-40,  max:150,   dec:0, get:function(){ return D.oilTemp||0; } },
  injTiming:    { label:'ANGULO INJECAO',     pid:'5D', unit:'graus',min:-210,max:300,   dec:1, get:function(){ return D.injTiming||0; } },
  fuelRate:     { label:'CONSUMO INST. L/H',  pid:'5E', unit:'L/h', min:0,    max:40,    dec:2, get:function(){ return D.fuelRate||0; } },
  demandTorque: { label:'TORQUE SOLICITADO',  pid:'61', unit:'%',   min:-125, max:130,   dec:0, get:function(){ return D.demandTorque||0; } },
  actualTorque: { label:'TORQUE REAL MOTOR',  pid:'62', unit:'%',   min:-125, max:130,   dec:0, get:function(){ return D.actualTorque||0; } },
  refTorque:    { label:'TORQUE REFERENCIA',  pid:'63', unit:'Nm',  min:0,    max:500,   dec:0, get:function(){ return D.refTorque||0; } },
  gearReal:     { label:'MARCHA (PID A4)',    pid:'A4', unit:'',    min:0,    max:9,     dec:0, get:function(){ return D.gearReal||0; } },
  obdOdo:       { label:'HODOMETRO ECU',      pid:'A6', unit:'km',  min:0,    max:500000,dec:1, get:function(){ return D.obdOdo||0; } },

  // PIDs Estendidos VW / UDS 0x22 (IDs virtuais B0..C7)
  oilTempUds1:   { label:'OLEO MOTOR (UDS 11BE)',  pid:'B0', uds:true, unit:'C',    min:-40,  max:150,   dec:1, get:function(){ return D.oilTempUds1||0; } },
  oilTempUds2:   { label:'OLEO MOTOR (UDS F45C)',  pid:'B1', uds:true, unit:'C',    min:-40,  max:150,   dec:0, get:function(){ return D.oilTempUds2||0; } },
  oilTempUds3:   { label:'OLEO MOTOR (UDS 202F)',  pid:'B2', uds:true, unit:'C',    min:-40,  max:150,   dec:0, get:function(){ return D.oilTempUds3||0; } },
  battUds:       { label:'BATERIA ECU (UDS F442)', pid:'B3', uds:true, unit:'V',    min:8,    max:16,    dec:2, get:function(){ return D.battUds||0; } },
  fuelRateUds:   { label:'CONSUMO (UDS F45E)',     pid:'B4', uds:true, unit:'L/h',  min:0,    max:40,    dec:2, get:function(){ return D.fuelRateUds||0; } },
  torqueUds:     { label:'TORQUE (UDS F462)',      pid:'B5', uds:true, unit:'%',    min:-125, max:130,   dec:0, get:function(){ return D.torqueUds||0; } },
  odoEcuUds:     { label:'HODOMETRO (UDS F4A6)',   pid:'B6', uds:true, unit:'km',   min:0,    max:500000,dec:1, get:function(){ return D.odoEcuUds||0; } },
  coolantUds:    { label:'ARREF. ECU (UDS F405)',  pid:'B7', uds:true, unit:'C',    min:-40,  max:130,   dec:0, get:function(){ return D.coolantUds||0; } },
  mapUds:        { label:'MAP ECU (UDS F40B)',     pid:'B8', uds:true, unit:'kPa',  min:0,    max:255,   dec:0, get:function(){ return D.mapUds||0; } },
  knockCyl1:     { label:'DETONACAO CIL 1 (UDS)',  pid:'B9', uds:true, unit:'graus',min:-20,  max:5,     dec:2, get:function(){ return D.knockCyl1||0; } },
  knockCyl2:     { label:'DETONACAO CIL 2 (UDS)',  pid:'BA', uds:true, unit:'graus',min:-20,  max:5,     dec:2, get:function(){ return D.knockCyl2||0; } },
  knockCyl3:     { label:'DETONACAO CIL 3 (UDS)',  pid:'BB', uds:true, unit:'graus',min:-20,  max:5,     dec:2, get:function(){ return D.knockCyl3||0; } },
  odoCluster:    { label:'HODOM. PAINEL (714)',    pid:'BC', uds:true, unit:'km',   min:0,    max:500000,dec:0, get:function(){ return D.odoCluster||0; } },
  fuelLiters:    { label:'COMBUST. LITROS (714)',  pid:'BD', uds:true, unit:'L',    min:0,    max:60,    dec:0, get:function(){ return D.fuelLiters||0; } },
  oilTempCluster:{ label:'OLEO PAINEL (714)',      pid:'BE', uds:true, unit:'C',    min:-40,  max:150,   dec:0, get:function(){ return D.oilTempCluster||0; } },
  extTempCluster:{ label:'TEMP. EXT. PAINEL (714)',pid:'BF', uds:true, unit:'C',    min:-40,  max:60,    dec:1, get:function(){ return D.extTempCluster||0; } },
  voltCluster:   { label:'TENSAO PAINEL (714)',    pid:'C0', uds:true, unit:'V',    min:8,    max:16,    dec:1, get:function(){ return D.voltCluster||0; } },
  wheelFL:       { label:'RODA DIANT. ESQ (ABS)',  pid:'C1', uds:true, unit:'km/h', min:0,    max:220,   dec:1, get:function(){ return D.wheelFL||0; } },
  wheelFR:       { label:'RODA DIANT. DIR (ABS)',  pid:'C2', uds:true, unit:'km/h', min:0,    max:220,   dec:1, get:function(){ return D.wheelFR||0; } },
  wheelRL:       { label:'RODA TRAS. ESQ (ABS)',   pid:'C3', uds:true, unit:'km/h', min:0,    max:220,   dec:1, get:function(){ return D.wheelRL||0; } },
  wheelRR:       { label:'RODA TRAS. DIR (ABS)',   pid:'C4', uds:true, unit:'km/h', min:0,    max:220,   dec:1, get:function(){ return D.wheelRR||0; } },
  brakePress:    { label:'PRESSAO FREIO (ABS)',    pid:'C5', uds:true, unit:'bar',  min:0,    max:200,   dec:1, get:function(){ return D.brakePress||0; } },
  steerAngle:    { label:'ANGULO VOLANTE (712)',   pid:'C6', uds:true, unit:'graus',min:-540, max:540,   dec:1, get:function(){ return D.steerAngle||0; } },
  battGateway:   { label:'BATERIA GATEWAY (710)',  pid:'C7', uds:true, unit:'V',    min:8,    max:16,    dec:2, get:function(){ return D.battGateway||0; } },

  // Virtuais / Derivados
  vacuum:       { label:'VACUO / BOOST',      reqPids:['0B','33'], unit:'bar', min:-1.0, max:1.5, dec:2, get:function(){ return ((D.map||0)-(D.baro||101.3))/100.0; } },
  afr:          { label:'AFR ESTIMADO',       reqPids:['44','52'], unit:':1',  min:8,    max:22,  dec:2, get:function(){ var e=(D.ethanol!==undefined?D.ethanol:27)/100.0; return (D.lambda||1.0)*(14.7*(1-e)+9.0*e); } },
  accelG:       { label:'ACELERACAO LONG.',   unit:'G',    min:-1.5, max:1.5,   dec:2, get:function(){ return D.accelG||0; } },
  zero100:      { label:'CRONOMETRO 0-100',   unit:'s',    min:0,    max:30,    dec:2, get:function(){ return D.timerCurrent||0; } },
  best0100:     { label:'RECORDE 0-100',      unit:'s',    min:0,    max:30,    dec:2, get:function(){ return D.best0100||0; } },
  maxSpeed:     { label:'VELOCIDADE MAXIMA',  unit:'km/h', min:0,    max:220,   dec:1, get:function(){ return D.maxSpeed||0; } },
  maxRpm:       { label:'RPM MAXIMO',         unit:'rpm',  min:0,    max:7000,  dec:0, get:function(){ return D.maxRpm||0; } },
  tripKm:       { label:'TRIP PARCIAL (NVS)', unit:'km',   min:0,    max:999,   dec:2, get:function(){ return D.tripKm||0; } },
  totalKm:      { label:'KM TOTAIS (NVS)',    unit:'km',   min:0,    max:99999, dec:1, get:function(){ return D.totalKm||0; } },
  none:         { label:'-- vazio --',        type:'text', get:function(){ return null; } }
};

var GAUGE_SUBLABEL = { rpm:'RPM', speed:'KM/H (205/50R17)' };

// ============================================================
// 1a. ESTIMATIVA DE MARCHA - VW Polo 1.0 MPI 2020 (MQ200) + 205/50R17
// Circunferencia 205/50R17 = 2.0006 m | Diferencial = 4.929
// Marchas = [4.167, 2.300, 1.433, 0.975, 0.776]
// Razao teorica RPM / km/h = (G * 4.929 * 1000) / (60 * 2.0006)
// ============================================================
var GEAR_RATIOS = [171.11, 94.45, 58.85, 40.04, 31.87];
var gearStable = '-', gearCandidate = '-', gearStableCnt = 0;

function computeRawGear(speed, rpm) {
  if (rpm < 400) return '-';
  if (speed < 3) return 'N';
  var ratio = rpm / speed;
  var bestIdx = -1, bestErr = 999;
  for (var i = 0; i < GEAR_RATIOS.length; i++) {
    var err = Math.abs(ratio - GEAR_RATIOS[i]) / GEAR_RATIOS[i];
    if (err < bestErr) { bestErr = err; bestIdx = i; }
  }
  return (bestErr <= 0.15 && bestIdx >= 0) ? String(bestIdx + 1) : 'N';
}

function estimateGear(speed, rpm) {
  var raw = computeRawGear(speed, rpm);
  if (raw === gearCandidate) {
    if (gearStableCnt < 4) gearStableCnt++;
  } else {
    gearCandidate = raw;
    gearStableCnt = 1;
  }
  if (gearStableCnt >= 2) gearStable = gearCandidate;
  return gearStable;
}

// Mapa PID -> chave do PARAMS + virtuais 0xF0..0xFD
var PID_TO_KEY = {};
(function(){
  for (var k in PARAMS) if (PARAMS.hasOwnProperty(k) && PARAMS[k].pid) {
    PID_TO_KEY[parseInt(PARAMS[k].pid, 16)] = k;
  }
})();
var VIRT_MAP = {
  0xF0:'speedReal', 0xF1:'timerState', 0xF2:'timerCurrent', 0xF3:'timer060',
  0xF4:'best0100',  0xF5:'best060',    0xF6:'maxSpeed',     0xF7:'maxRpm',
  0xF8:'tripKm',    0xF9:'totalKm',    0xFA:'accelG',       0xFB:'maxCoolant',
  0xFC:'totalHours',0xFD:'canHz'
};

// ============================================================
// 1b. WEBSOCKET (ESP32)
// ============================================================
var ws = null, liveMode = false, hasRealGear = false, supportedPids = null;
function connectWS() {
  try {
    ws = new WebSocket('ws://192.168.4.1:81');
    ws.binaryType = 'arraybuffer';
    ws.onopen = function() { liveMode = true; sendActivePids(); };
    ws.onclose = function() { liveMode = false; setTimeout(connectWS, 2000); };
    ws.onerror = function() {};
    ws.onmessage = function(evt) {
      if (typeof evt.data === 'string') { handleTextMessage(evt.data); return; }
      var dv = new DataView(evt.data);
      if (dv.byteLength < 2 || dv.getUint8(0) !== 0xAA) return;
      var n = dv.getUint8(1);
      for (var i = 0; i < n; i++) {
        var off = 2 + i * 5;
        if (off + 5 > dv.byteLength) break;
        var id = dv.getUint8(off);
        var val = dv.getFloat32(off + 1, true);
        var key = VIRT_MAP[id] || PID_TO_KEY[id];
        if (key) D[key] = val;
      }
      recordLogSample();
    };
  } catch (e) { setTimeout(connectWS, 2000); }
}

function sendCmd(obj) {
  if (!ws || ws.readyState !== 1) return false;
  ws.send(JSON.stringify(obj));
  return true;
}

function handleTextMessage(raw) {
  var msg;
  try { msg = JSON.parse(raw); } catch (e) { return; }

  if (msg.type === 'rescanResult') {
    hasRealGear = !!msg.hasRealGear;
    var nextSup = {};
    if (supportedPids) {
      for (var sk in supportedPids) if (supportedPids.hasOwnProperty(sk) && parseInt(sk, 16) >= 0xB0) {
        nextSup[sk] = 1;
      }
    }
    supportedPids = nextSup;
    (msg.supportedPids || []).forEach(function(p) { supportedPids[p] = 1; });
    var lines = ['Rescan concluido.', (msg.supportedPids || []).length + ' PID(s) Modo 01 suportado(s):'];
    lines.push((msg.supportedPids || []).join(', '));
    lines.push('Marcha real (PID A4): ' + (hasRealGear ? 'disponivel' : 'nao suportada (usando relacao Polo MPI)'));
    if (msg.vin) lines.push('', 'VIN: ' + msg.vin);
    if (msg.modules) {
      lines.push('', msg.modules.length + ' modulo(s) fisico(s) detectado(s):');
      msg.modules.forEach(function(m) {
        lines.push('  ' + m.req + ' -> ' + m.resp + ' | ' + (m.name || '') + (m.part ? ' [' + m.part + ']' : ''));
      });
    }
    diagOut.innerHTML = lines.join('\n');
    sendActivePids();
  } else if (msg.type === 'udsScanResult') {
    if (!supportedPids) {
      supportedPids = {};
      for (var pk in PARAMS) if (PARAMS.hasOwnProperty(pk) && PARAMS[pk].pid && !PARAMS[pk].uds) {
        supportedPids[PARAMS[pk].pid] = 1;
      }
    }
    for (var uk in PARAMS) if (PARAMS.hasOwnProperty(uk) && PARAMS[uk].uds) {
      delete supportedPids[PARAMS[uk].pid];
    }
    var uItems = msg.items || [];
    (msg.supportedVids || []).forEach(function(v) { supportedPids[v] = 1; });
    var uLines = ['Scan UDS 0x22 concluido: ' + uItems.length + ' DID(s) respondido(s).'];
    if (uItems.length === 0) {
      uLines.push('Nenhum DID estendido respondeu (verifique ignicao ligada).');
    } else {
      uItems.forEach(function(it) {
        uLines.push('  ' + it.tx + ' [' + it.did + '] ' + it.name + ': ' + Number(it.val).toFixed(2) + ' (raw: ' + it.raw + ')');
      });
    }
    diagOut.innerHTML = uLines.join('\n');
    sendActivePids();
  } else if (msg.type === 'udsReadResult') {
    if (!msg.ok) {
      diagOut.innerHTML = 'UDS 0x22 ' + msg.tx + ' [' + msg.did + ']: sem resposta' + (msg.nrc ? ' (NRC 0x' + msg.nrc.toString(16).toUpperCase() + ')' : '.');
    } else {
      var rLines = [
        'UDS 0x22 ' + msg.tx + ' [' + msg.did + '] (' + msg.len + ' bytes):',
        '  RAW HEX: ' + msg.raw
      ];
      if (msg.u8 !== undefined)  rLines.push('  uint8:   ' + msg.u8 + ' (u8-40=' + (msg.u8 - 40) + ', u8-58=' + (msg.u8 - 58) + ')');
      if (msg.u16 !== undefined) rLines.push('  uint16:  ' + msg.u16 + ' | int16: ' + msg.s16 + ' | (u16-2731)/10=' + ((msg.u16 - 2731) / 10).toFixed(1));
      diagOut.innerHTML = rLines.join('\n');
    }
  } else if (msg.type === 'dtcResult') {
    var dtcs = msg.dtcs || [];
    var dLines = ['Modo ' + msg.mode + ' - MIL: ' + (msg.mil ? 'LIGADO' : 'desligado')];
    if (!msg.ok) {
      dLines.push('Sem resposta da ECU (verifique ignicao/cabo CAN).');
    } else if (dtcs.length === 0) {
      dLines.push('Nenhum codigo de falha encontrado.');
    } else {
      dLines.push(dtcs.length + ' codigo(s) encontrado(s):');
      dtcs.forEach(function(c) { dLines.push('  - ' + c); });
    }
    diagOut.innerHTML = dLines.join('\n');
    if (chk.checked && msg.mode === '03') {
      stat.innerHTML = ' (ultimo ciclo: ' + dtcs.length + ' DTC)';
    }
  } else if (msg.type === 'clearResult') {
    diagOut.innerHTML = msg.ok
      ? 'Modo 04 confirmado pela ECU.\nCodigos apagados e MIL resetado.'
      : 'Sem confirmacao da ECU ao enviar Modo 04.';
  } else if (msg.type === 'vinResult') {
    diagOut.innerHTML = [
      'Informacoes do Veiculo (Modo 09):',
      '  VIN:     ' + (msg.vin || 'indisponivel'),
      '  Cal. ID: ' + (msg.calId || 'indisponivel'),
      '  ECU:     ' + (msg.ecuName || 'indisponivel')
    ].join('\n');
  } else if (msg.type === 'sniffResult') {
    var frames = msg.frames || [];
    var sLines = ['Sniffer CAN passivo (2s) - ' + frames.length + ' ID(s) capturado(s):'];
    frames.forEach(function(f) {
      sLines.push('  ' + f.id + ' (' + f.cnt + 'x): ' + f.data);
    });
    diagOut.innerHTML = sLines.join('\n');
  }
}

function sendActivePids() {
  if (!ws || ws.readyState !== 1) return;
  var set = { '0C':1, '0D':1 };
  if (hasRealGear) set['A4'] = 1;
  for (var i = 0; i < layout.slots.length; i++) {
    var key = layout.slots[i];
    var p = PARAMS[key];
    if (!p || key === 'none') continue;
    if (p.pid) set[p.pid] = 1;
    if (p.reqPids) {
      for (var j = 0; j < p.reqPids.length; j++) set[p.reqPids[j]] = 1;
    }
  }
  var pids = [];
  for (var k in set) if (set.hasOwnProperty(k)) {
    if (!supportedPids || supportedPids[k]) pids.push(k);
  }
  sendCmd({cmd:'set', pids:pids});
}

// ============================================================
// 2. LAYOUT (8 slots configuraveis, salvo em localStorage)
// ============================================================
var DEFAULT_SLOTS = ['engineLoad','coolantTemp','intakeTemp','throttlePos','fuelLevel','moduleV','vacuum','ethanol'];
var layout = loadLayout();
function loadLayout() {
  try {
    var raw = window.localStorage.getItem('candash_layout_v5');
    if (raw) { var p = JSON.parse(raw); if (p && p.slots && p.slots.length === 8) return p; }
  } catch (e) {}
  return { slots: DEFAULT_SLOTS.slice(0) };
}
function saveLayout() { try { window.localStorage.setItem('candash_layout_v5', JSON.stringify(layout)); } catch (e) {} }

// ============================================================
// 3. CANVAS E RENDERIZACAO 30 FPS
// ============================================================
var canvas = document.getElementById('c'), ctx = canvas.getContext('2d');
var W = 0, H = 0;
var rpmRegion = {}, spdRegion = {}, gearRegion = {}, slotRegions = [];

function resize() {
  W = window.innerWidth;
  H = window.innerHeight;
  canvas.width = W;
  canvas.height = H;
  canvas.style.width = W + 'px';
  canvas.style.height = H + 'px';

  var topH = H * 0.46;
  rpmRegion  = { x:W*0.02,  y:H*0.04, w:W*0.315, h:topH-H*0.04 };
  spdRegion  = { x:W*0.355, y:H*0.04, w:W*0.315, h:topH-H*0.04 };
  gearRegion = { x:W*0.685, y:H*0.08, w:W*0.30,  h:topH-H*0.11 };

  slotRegions = [];
  var gx = W * 0.02, gy = H * 0.51, gap = Math.max(6, W * 0.01), cols = 4, rows = 2;
  var cellW = (W * 0.96 - (cols - 1) * gap) / cols;
  var cellH = (H * 0.46 - (rows - 1) * gap) / rows;
  for (var i = 0; i < 8; i++) {
    var c = i % cols, r = Math.floor(i / cols);
    slotRegions.push({x:gx + c*(cellW+gap), y:gy + r*(cellH+gap), w:cellW, h:cellH});
  }
}
window.addEventListener('resize', resize, false);
window.addEventListener('orientationchange', function() { setTimeout(resize, 200); }, false);
resize();

var BG='#0a0a0a', BOX='#141414', BORD='#2a2a2a', LBL='#cfcfcf', VAL='#f5f5f5',
    BARBG='#1e1e1e', ACC='#1fb6ff', WARN='#ff9a1f', DANGER='#ff3b3b', OKCOL='#2ad17a';

function drawArc(cx, cy, r, paramKey) {
  var p = PARAMS[paramKey], val = p.get();
  var startA = Math.PI * 0.75, endA = Math.PI * 2.25;
  var isShift = (paramKey === 'rpm' && val >= 6000);
  ctx.lineWidth = Math.max(8, r * 0.14);
  ctx.strokeStyle = isShift ? '#440a0a' : BARBG;
  ctx.beginPath(); ctx.arc(cx, cy, r, startA, endA, false); ctx.stroke();

  var frac = Math.max(0, Math.min(1, (val - p.min) / (p.max - p.min)));
  ctx.strokeStyle = (isShift || frac > 0.85) ? DANGER : ACC;
  ctx.beginPath(); ctx.arc(cx, cy, r, startA, startA + frac * (endA - startA), false); ctx.stroke();

  ctx.fillStyle = isShift ? DANGER : VAL;
  ctx.textAlign = 'center'; ctx.textBaseline = 'middle';
  ctx.font = 'bold ' + Math.round(r * 0.46) + 'px Helvetica,Arial,sans-serif';
  ctx.fillText(String(Math.round(val)), cx, cy - r * 0.03);

  ctx.fillStyle = isShift ? DANGER : LBL;
  ctx.font = Math.round(r * 0.1) + 'px Helvetica,Arial,sans-serif';
  ctx.fillText(isShift ? 'SHIFT!' : (GAUGE_SUBLABEL[paramKey] || p.label), cx, cy + r * 0.34);
}

function getTimerBadgeText() {
  var st = Math.round(D.timerState || 0);
  if (st === 1) return '0-100: PRONTO';
  if (st === 2) return '0-100: ' + (D.timerCurrent || 0).toFixed(2) + 's';
  if (st === 3) return '0-100: ' + (D.timerCurrent || 0).toFixed(2) + 's OK';
  return '0-100: PARE P/ ARMAR';
}

function getCurrentGear() {
  var spd = (D.speedReal !== undefined) ? D.speedReal : (D.speed || 0);
  return (hasRealGear && D.gearReal !== undefined && D.gearReal > 0)
    ? String(Math.round(D.gearReal))
    : estimateGear(spd, D.rpm || 0);
}

function drawGearBox() {
  var g0 = gearRegion;
  ctx.fillStyle = BOX; ctx.fillRect(g0.x, g0.y, g0.w, g0.h);
  ctx.strokeStyle = BORD; ctx.strokeRect(g0.x + 0.5, g0.y + 0.5, g0.w - 1, g0.h - 1);

  var g = getCurrentGear();

  ctx.fillStyle = VAL; ctx.textAlign = 'center'; ctx.textBaseline = 'middle';
  ctx.font = 'bold ' + Math.round(g0.h * 0.44) + 'px Helvetica,Arial,sans-serif';
  ctx.fillText(g, g0.x + g0.w / 2, g0.y + g0.h * 0.42);

  var st = Math.round(D.timerState || 0);
  ctx.fillStyle = (st === 2) ? WARN : (st === 3 ? OKCOL : (st === 1 ? ACC : '#888'));
  ctx.font = 'bold ' + Math.max(11, Math.round(g0.h * 0.09)) + 'px monospace';
  ctx.fillText(getTimerBadgeText(), g0.x + g0.w / 2, g0.y + g0.h * 0.84);
}

function drawSlot(r, key) {
  var p = PARAMS[key] || PARAMS.none;
  ctx.fillStyle = BOX; ctx.fillRect(r.x, r.y, r.w, r.h);
  ctx.strokeStyle = BORD; ctx.strokeRect(r.x + 0.5, r.y + 0.5, r.w - 1, r.h - 1);
  ctx.save();
  ctx.beginPath(); ctx.rect(r.x, r.y, r.w, r.h); ctx.clip();

  var padX = r.w * 0.09, padTop = r.h * 0.09;
  ctx.textAlign = 'left'; ctx.textBaseline = 'top'; ctx.fillStyle = LBL;
  ctx.font = Math.round(r.h * 0.1) + 'px Helvetica,Arial,sans-serif';
  ctx.fillText(p.label, r.x + padX, r.y + padTop);

  if (p.type === 'text') {
    var v = p.get();
    ctx.fillStyle = v === null ? '#444' : VAL;
    ctx.font = Math.round(r.h * 0.115) + 'px Helvetica,Arial,sans-serif';
    ctx.textBaseline = 'middle';
    ctx.fillText(v === null ? '---' : String(v), r.x + padX, r.y + r.h / 2 + r.h * 0.05);
    ctx.restore();
    return;
  }

  var val = p.get();
  var frac = Math.max(0, Math.min(1, (val - p.min) / (p.max - p.min)));
  var danger = frac > 0.88, warn = frac > 0.7 && !danger;
  ctx.fillStyle = danger ? DANGER : (warn ? WARN : VAL);
  ctx.font = 'bold ' + Math.round(r.h * 0.22) + 'px Helvetica,Arial,sans-serif';
  ctx.textBaseline = 'alphabetic';
  ctx.fillText(val.toFixed(p.dec), r.x + padX, r.y + r.h * 0.52);

  ctx.fillStyle = LBL; ctx.font = Math.round(r.h * 0.085) + 'px Helvetica,Arial,sans-serif';
  ctx.fillText(p.unit || '', r.x + padX, r.y + r.h * 0.64);

  var by = r.y + r.h * 0.78, bx = r.x + padX, bw = r.w - padX * 2, bh = Math.max(4, r.h * 0.06);
  ctx.fillStyle = BARBG; ctx.fillRect(bx, by, bw, bh);
  ctx.fillStyle = danger ? DANGER : (warn ? WARN : ACC);
  ctx.fillRect(bx, by, bw * frac, bh);
  ctx.restore();
}

var alertBar = document.getElementById('alertBar');
function updateAlerts() {
  var warns = [];
  if ((D.coolantTemp || 0) >= 102) warns.push('TEMP. ALTA: ' + Math.round(D.coolantTemp) + ' C');
  if ((D.rpm || 0) > 400 && (D.moduleV || 0) > 0 && (D.moduleV < 12.2 || D.moduleV > 15.0)) {
    warns.push('BATERIA: ' + D.moduleV.toFixed(2) + ' V');
  }
  if (warns.length) {
    alertBar.style.display = 'block';
    alertBar.innerHTML = warns.join(' | ');
  } else {
    alertBar.style.display = 'none';
  }
}

function updatePerfPanel() {
  if (!perfActive) return;
  var st = Math.round(D.timerState || 0);
  var stNames = ['AGUARDANDO PARAR', 'PRONTO - ACELERE!', 'CRONOMETRANDO...', 'CONCLUIDO'];
  var stCols  = ['#999', '#1fb6ff', '#ff9a1f', '#2ad17a'];
  document.getElementById('perfTimerTxt').innerHTML = (D.timerCurrent || 0).toFixed(2) + ' s';
  var stEl = document.getElementById('perfStateTxt');
  stEl.innerHTML = stNames[st] || stNames[0];
  stEl.style.color = stCols[st] || '#999';
  document.getElementById('perf060Txt').innerHTML = (D.timer060 > 0) ? D.timer060.toFixed(2) + ' s' : '--';
  document.getElementById('perfSpdTxt').innerHTML = ((D.speedReal !== undefined ? D.speedReal : D.speed) || 0).toFixed(1) + ' km/h';
  document.getElementById('perfGTxt').innerHTML = (D.accelG || 0).toFixed(2) + ' G';

  document.getElementById('recBest100').innerHTML = (D.best0100 > 0) ? D.best0100.toFixed(2) + ' s' : '--';
  document.getElementById('recBest060').innerHTML = (D.best060 > 0) ? D.best060.toFixed(2) + ' s' : '--';
  document.getElementById('recMaxSpd').innerHTML  = (D.maxSpeed > 0) ? D.maxSpeed.toFixed(1) + ' km/h' : '--';
  document.getElementById('recMaxRpm').innerHTML  = (D.maxRpm > 0) ? Math.round(D.maxRpm) : '--';
  document.getElementById('recMaxClt').innerHTML  = (D.maxCoolant > 0) ? Math.round(D.maxCoolant) + ' C' : '--';
  document.getElementById('recTripKm').innerHTML  = (D.tripKm || 0).toFixed(2) + ' km';
  document.getElementById('recTotalKm').innerHTML = (D.totalKm || 0).toFixed(1) + ' km';
  document.getElementById('recTotalHrs').innerHTML= (D.totalHours || 0).toFixed(1) + ' h';
}

var logActive = false, logStartMs = 0, logCols = [], logRows = [], LOG_MAX_ROWS = 108000;
var btnLog = document.getElementById('btnLog'),
    logPanel = document.getElementById('logPanel'),
    logText = document.getElementById('logText'),
    logInfo = document.getElementById('logInfo');

function pad2(n) { return n < 10 ? '0' + n : String(n); }

function csvCell(v) {
  var s = String(v);
  if (s.indexOf(',') >= 0 || s.indexOf('"') >= 0 || s.indexOf('\n') >= 0) {
    return '"' + s.replace(/"/g, '""') + '"';
  }
  return s;
}

function startLog() {
  var base = ['rpm', 'speedReal', 'speed', 'gear', 'accelG', 'tripKm'];
  var seen = {};
  for (var i = 0; i < base.length; i++) seen[base[i]] = 1;
  logCols = [];
  for (var j = 0; j < layout.slots.length; j++) {
    var k = layout.slots[j];
    if (k && k !== 'none' && PARAMS[k] && !seen[k]) {
      seen[k] = 1;
      logCols.push(k);
    }
  }
  var hdr = ['timestamp_ms', 'elapsed_s', 'mode', 'rpm', 'speed_real_kmh', 'speed_obd_kmh', 'gear', 'accel_g', 'trip_km'];
  for (var c = 0; c < logCols.length; c++) hdr.push(logCols[c]);
  logRows = [hdr.join(',')];
  logStartMs = Date.now();
  logActive = true;
  btnLog.className = 'topBtn rec';
  btnLog.innerHTML = 'REC 00:00';
}

function stopLog() {
  if (!logActive) return;
  logActive = false;
  btnLog.className = 'topBtn';
  btnLog.innerHTML = 'LOG CSV';

  var d = new Date(logStartMs || Date.now());
  var fname = 'polo_telemetry_' + d.getFullYear() + pad2(d.getMonth() + 1) + pad2(d.getDate()) +
              '_' + pad2(d.getHours()) + pad2(d.getMinutes()) + pad2(d.getSeconds()) + '.csv';
  var csv = logRows.join('\n');
  var totalSamples = Math.max(0, logRows.length - 1);

  var canDownload = ('download' in document.createElement('a')) && window.Blob && window.URL && window.URL.createObjectURL;
  if (canDownload) {
    try {
      var blob = new Blob([csv], { type: 'text/csv;charset=utf-8;' });
      var url = window.URL.createObjectURL(blob);
      var a = document.createElement('a');
      a.href = url;
      a.download = fname;
      a.style.display = 'none';
      document.body.appendChild(a);
      a.click();
      setTimeout(function() {
        document.body.removeChild(a);
        window.URL.revokeObjectURL(url);
      }, 1000);
      logRows = [];
      return;
    } catch (e) {}
  }

  closeAllPanels();
  logInfo.innerHTML = 'Arquivo: ' + fname + ' | ' + totalSamples + ' amostras (copie ou selecione tudo abaixo):';
  logText.value = csv;
  logPanel.style.display = 'block';
  logRows = [];
}

function recordLogSample() {
  if (!logActive) return;
  var now = Date.now();
  var elapsed = ((now - logStartMs) / 1000).toFixed(3);
  var spdReal = (D.speedReal !== undefined) ? D.speedReal : (D.speed || 0);
  var row = [
    now,
    elapsed,
    liveMode ? 'LIVE' : 'SIM',
    Math.round(D.rpm || 0),
    spdReal.toFixed(1),
    Math.round(D.speed || 0),
    csvCell(getCurrentGear()),
    (D.accelG || 0).toFixed(2),
    (D.tripKm || 0).toFixed(3)
  ];
  for (var i = 0; i < logCols.length; i++) {
    var p = PARAMS[logCols[i]];
    if (!p) { row.push(''); continue; }
    var v = p.get();
    if (p.type === 'text') {
      row.push(csvCell(v === null ? '' : v));
    } else {
      row.push(typeof v === 'number' ? v.toFixed(p.dec || 0) : '');
    }
  }
  logRows.push(row.join(','));
  if (logRows.length >= LOG_MAX_ROWS) stopLog();
}

var frameCount = 0, lastFpsTime = Date.now(), fps = 0, lastFrameMs = 0, lastRenderAt = 0;
function render() {
  var f0 = Date.now();
  ctx.fillStyle = BG; ctx.fillRect(0, 0, W, H);
  drawArc(rpmRegion.x + rpmRegion.w/2, rpmRegion.y + rpmRegion.h/2, Math.min(rpmRegion.w, rpmRegion.h)/2 - 4, 'rpm');
  drawArc(spdRegion.x + spdRegion.w/2, spdRegion.y + spdRegion.h/2, Math.min(spdRegion.w, spdRegion.h)/2 - 4, 'speed');
  drawGearBox();
  for (var i = 0; i < slotRegions.length; i++) drawSlot(slotRegions[i], layout.slots[i]);
  updateAlerts();
  updatePerfPanel();

  lastFrameMs = Date.now() - f0;
  frameCount++;
  var now = Date.now();
  if (now - lastFpsTime >= 1000) {
    fps = frameCount;
    frameCount = 0;
    lastFpsTime = now;
    if (logActive) {
      var recSecs = Math.floor((now - logStartMs) / 1000);
      btnLog.innerHTML = 'REC ' + pad2(Math.floor(recSecs / 60)) + ':' + pad2(recSecs % 60);
    }
    var hzTxt = liveMode ? (' | CAN ' + Math.round(D.canHz || 0) + ' Hz') : '';
    var logTxt = logActive ? (' | LOG: ' + Math.max(0, logRows.length - 1) + ' linhas') : '';
    document.getElementById('statusBar').innerHTML =
      lastFrameMs + ' ms/frame | ' + fps + ' fps' + hzTxt + ' | ' + (liveMode ? 'AO VIVO' : 'SIMULACAO') + logTxt;
  }
}

var raf = window.requestAnimationFrame || function(cb) { return setTimeout(cb, 33); };
function loop() {
  var now = Date.now();
  if (now - lastRenderAt >= 32) {
    lastRenderAt = now;
    if (!liveMode) { tick(); recordLogSample(); }
    render();
  }
  raf(loop);
}

// ============================================================
// 4. CONTROLE DE PAINEIS E EVENTOS TOUCH
// ============================================================
var editMode = false, diagActive = false, perfActive = false;
var editPanel = document.getElementById('editPanel'),
    editOpts = document.getElementById('editOpts'),
    editTitle = document.getElementById('editTitle'),
    editTarget = null;
var diagPanel = document.getElementById('diagPanel'),
    diagOut = document.getElementById('diagOut');
var perfPanel = document.getElementById('perfPanel');
var btnEdit = document.getElementById('btnEdit'),
    btnDiag = document.getElementById('btnDiag'),
    btnPerf = document.getElementById('btnPerf');

function bind(el, fn) {
  var touched = false;
  el.addEventListener('touchstart', function(e) { touched = true; e.preventDefault(); fn(e); }, false);
  el.addEventListener('click', function(e) { if (touched) { touched = false; return; } fn(e); }, false);
}

function closeAllPanels() {
  editPanel.style.display = 'none';
  diagPanel.style.display = 'none';
  perfPanel.style.display = 'none';
  logPanel.style.display  = 'none';
  diagActive = false; perfActive = false;
  btnDiag.className = 'topBtn';
  btnPerf.className = 'topBtn';
}

bind(btnLog, function() {
  if (logActive) stopLog();
  else startLog();
});

bind(document.getElementById('btnLogSelect'), function() {
  logText.focus();
  logText.select();
});
bind(document.getElementById('logClose'), function() {
  logPanel.style.display = 'none';
  logText.value = '';
});

bind(btnEdit, function() {
  editMode = !editMode;
  if (editMode) closeAllPanels();
  btnEdit.className = editMode ? 'topBtn active' : 'topBtn';
  btnEdit.innerHTML = editMode ? 'PRONTO' : 'EDITAR';
  if (!editMode) editPanel.style.display = 'none';
});

bind(btnDiag, function() {
  var next = !diagActive;
  closeAllPanels();
  editMode = false; btnEdit.className = 'topBtn'; btnEdit.innerHTML = 'EDITAR';
  diagActive = next;
  btnDiag.className = diagActive ? 'topBtn active' : 'topBtn';
  diagPanel.style.display = diagActive ? 'block' : 'none';
});

bind(btnPerf, function() {
  var next = !perfActive;
  closeAllPanels();
  editMode = false; btnEdit.className = 'topBtn'; btnEdit.innerHTML = 'EDITAR';
  perfActive = next;
  btnPerf.className = perfActive ? 'topBtn active' : 'topBtn';
  perfPanel.style.display = perfActive ? 'block' : 'none';
  updatePerfPanel();
});

bind(canvas, function(e) {
  if (!editMode) return;
  var rect = canvas.getBoundingClientRect();
  var cx = (e.touches && e.touches.length ? e.touches[0].clientX : e.clientX) - rect.left;
  var cy = (e.touches && e.touches.length ? e.touches[0].clientY : e.clientY) - rect.top;
  for (var i = 0; i < slotRegions.length; i++) {
    var r = slotRegions[i];
    if (cx >= r.x && cx <= r.x + r.w && cy >= r.y && cy <= r.y + r.h) { openEdit(i); return; }
  }
});

function openEdit(idx) {
  editTarget = idx;
  editTitle.innerHTML = 'Campo ' + (idx + 1);
  editOpts.innerHTML = '';
  var cur = layout.slots[idx];
  var keys = [];
  for (var k in PARAMS) if (PARAMS.hasOwnProperty(k)) keys.push(k);
  for (var i = 0; i < keys.length; i++) {
    (function(key) {
      var o = document.createElement('div');
      var pid = PARAMS[key].pid;
      var isUds = !!PARAMS[key].uds;
      var unsupported = supportedPids && pid && !supportedPids[pid];
      o.className = 'opt' + (key === cur ? ' sel' : '') + (unsupported ? ' unsup' : '');
      var tag = pid ? ((isUds ? 'UDS 22 (' + pid + ')' : 'PID ' + pid) + (unsupported ? ' (nao sup.)' : '')) : 'VIRTUAL / CALC';
      o.innerHTML = PARAMS[key].label + '<br><small style="color:' + (pid ? (isUds ? '#9c6' : '#888') : '#69b') + '">' + tag + '</small>';
      if (!unsupported) {
        o.addEventListener('click', function() {
          layout.slots[editTarget] = key;
          saveLayout();
          sendActivePids();
          editPanel.style.display = 'none';
        }, false);
      }
      editOpts.appendChild(o);
    })(keys[i]);
  }
  editPanel.style.display = 'block';
}
bind(document.getElementById('editClose'), function() { editPanel.style.display = 'none'; });
bind(document.getElementById('diagClose'), function() { diagActive = false; btnDiag.className = 'topBtn'; diagPanel.style.display = 'none'; });
bind(document.getElementById('perfClose'), function() { perfActive = false; btnPerf.className = 'topBtn'; perfPanel.style.display = 'none'; });

// ============================================================
// 5. DIAGNOSTICO REAL E CRONOMETRO
// ============================================================
var clearArmed = false, recResetArmed = false, periodicTimer = null;

function requireLive(msg) {
  if (!liveMode || !ws || ws.readyState !== 1) {
    diagOut.innerHTML = 'ESP32 desconectado (modo simulacao). Conecte no Wi-Fi Polo_Telemetry.';
    return false;
  }
  diagOut.innerHTML = msg;
  return true;
}

bind(document.getElementById('diagRescanFast'), function() {
  clearArmed = false;
  if (requireLive('Escaneando PIDs Modo 01 suportados...')) sendCmd({cmd:'rescan', deep:false});
});
bind(document.getElementById('diagRescanDeep'), function() {
  clearArmed = false;
  if (requireLive('Escaneando PIDs, modulos UDS (0x700-0x7E7) e VIN...\nAguarde alguns segundos.')) sendCmd({cmd:'rescan', deep:true});
});
bind(document.getElementById('diagScanUds'), function() {
  clearArmed = false;
  if (requireLive('Escaneando PIDs estendidos VW (UDS 0x22) em Motor, Painel, ABS, Direcao e Gateway...')) sendCmd({cmd:'scanUds'});
});
bind(document.getElementById('diagUdsRead'), function() {
  clearArmed = false;
  var tx  = (document.getElementById('udsTxIn').value || '7E0').replace(/[^0-9a-fA-F]/g, '');
  var did = (document.getElementById('udsDidIn').value || '11BE').replace(/[^0-9a-fA-F]/g, '');
  if (requireLive('Consultando UDS 0x22 TX 0x' + tx.toUpperCase() + ' DID 0x' + did.toUpperCase() + '...')) {
    sendCmd({cmd:'udsRead', tx:tx, did:did});
  }
});
bind(document.getElementById('diagDtcStored'), function() {
  clearArmed = false;
  if (requireLive('Consultando DTCs armazenados (Modo 03)...')) sendCmd({cmd:'dtc', mode:'03'});
});
bind(document.getElementById('diagDtcPending'), function() {
  clearArmed = false;
  if (requireLive('Consultando DTCs pendentes (Modo 07)...')) sendCmd({cmd:'dtc', mode:'07'});
});
bind(document.getElementById('diagDtcPerm'), function() {
  clearArmed = false;
  if (requireLive('Consultando DTCs permanentes (Modo 0A)...')) sendCmd({cmd:'dtc', mode:'0A'});
});
bind(document.getElementById('diagVin'), function() {
  clearArmed = false;
  if (requireLive('Consultando VIN, Cal ID e ECU Name (Modo 09)...')) sendCmd({cmd:'vin'});
});
bind(document.getElementById('diagSniff'), function() {
  clearArmed = false;
  if (requireLive('Escutando barramento CAN passivamente por 2s...')) sendCmd({cmd:'sniff'});
});
bind(document.getElementById('diagClear'), function() {
  if (!clearArmed) {
    diagOut.innerHTML = 'ATENCAO: isso apaga DTCs, reseta a luz MIL e zera os monitores.\nToque novamente em APAGAR DTCs E MIL para CONFIRMAR.';
    clearArmed = true;
    return;
  }
  clearArmed = false;
  if (requireLive('Enviando Modo 04 para ECU...')) sendCmd({cmd:'clearDtc'});
});

var chk = document.getElementById('diagPeriodicChk'),
    sel = document.getElementById('diagPeriodicInterval'),
    stat = document.getElementById('diagPeriodicStatus');
function schedulePeriodic() {
  if (periodicTimer) clearInterval(periodicTimer);
  if (!chk.checked) { stat.innerHTML = ''; return; }
  var secs = parseInt(sel.value, 10);
  stat.innerHTML = ' (ativo: a cada ' + secs + 's)';
  if (liveMode) sendCmd({cmd:'dtc', mode:'03'});
  periodicTimer = setInterval(function() {
    if (liveMode) sendCmd({cmd:'dtc', mode:'03'});
  }, secs * 1000);
}
chk.addEventListener('change', schedulePeriodic, false);
sel.addEventListener('change', schedulePeriodic, false);

bind(document.getElementById('btnResetTimer'), function() { sendCmd({cmd:'resetTimer'}); });
bind(document.getElementById('btnResetTrip'),  function() { sendCmd({cmd:'resetTrip'}); });
bind(document.getElementById('btnResetRec'),   function() {
  var btn = document.getElementById('btnResetRec');
  if (!recResetArmed) {
    recResetArmed = true;
    btn.innerHTML = 'CONFIRMAR ZERAR?';
    setTimeout(function() { recResetArmed = false; btn.innerHTML = 'ZERAR RECORDES'; }, 4000);
    return;
  }
  recResetArmed = false;
  btn.innerHTML = 'ZERAR RECORDES';
  sendCmd({cmd:'resetRecords'});
});

connectWS();
loop();
})();
</script>
</body>
</html>
)rawliteral";
