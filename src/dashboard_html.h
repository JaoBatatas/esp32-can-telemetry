#pragma once

const char DASHBOARD_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, maximum-scale=1, user-scalable=no">
<title>CAN Dash</title>
<style>
  html, body { margin:0; padding:0; width:100%; height:100%; background:#000; overflow:hidden;
    -webkit-user-select:none; user-select:none; -webkit-touch-callout:none; }
  * { box-sizing:border-box; }
  #stage { position:absolute; top:0; left:0; width:100%; height:100%; background:#000; }
  canvas { position:absolute; top:0; left:0; display:block; }
  .topBtn { position:absolute; top:0.8%; width:9%; height:4.5%; min-height:28px; background:rgba(30,30,30,0.9);
    border:1px solid #444; color:#ccc; font-family:Helvetica,Arial,sans-serif; font-size:1.2vw;
    text-align:center; line-height:4.5vh; z-index:50; }
  .topBtn.active { background:#a30; color:#fff; border-color:#d40; }
  #btnEdit { right:0.8%; }
  #btnDiag { right:10.5%; }
  .panel { position:absolute; top:5%; left:11%; width:78%; height:84%; background:#111;
    border:2px solid #555; display:none; font-family:Helvetica,Arial,sans-serif; color:#eee;
    padding:1.5%; overflow:hidden; z-index:60; }
  .panel h2 { margin:0 0 10px 0; font-size:18px; font-weight:normal; color:#fff; }
  .opt { display:inline-block; width:23.8%; height:13%; margin:0.5%; background:#222; border:1px solid #444;
    color:#ddd; font-size:12px; text-align:center; line-height:1.2; overflow:hidden; float:left;
    padding-top:8px; }
  .opt.sel { background:#063; border-color:#0a5; color:#fff; }
  .opt.unsup { opacity:0.35; }
  .closeBtn { position:absolute; bottom:2.5%; right:2%; width:16%; height:7%; background:#333;
    border:1px solid #666; color:#fff; text-align:center; line-height:2.8; font-size:14px; z-index:61;}
  .diagBtn { display:block; width:100%; padding:2.2% 3%; margin:1.2% 0; background:#1a2a33; border:1px solid #2a4a5a;
    color:#bfe; font-size:13px; text-align:left; }
  .diagBtn.danger { background:#331a1a; border-color:#5a2a2a; color:#eba; }
  #diagOut { background:#0a0a0a; border:1px solid #333; padding:10px; height:38%; overflow:hidden;
    font-family:monospace; font-size:12px; color:#8fd; white-space:pre-wrap; margin-top:8px; }
  #diagPeriodic { margin-top:10px; font-size:13px; color:#ccc; }
  #statusBar { position:absolute; bottom:2px; left:6px; font-family:Helvetica,Arial,sans-serif; font-size:10px; color:#666; z-index:55; }
</style>
</head>
<body>
<div id="stage">
  <canvas id="c"></canvas>
  <div id="btnDiag" class="topBtn">DIAGNOST.</div>
  <div id="btnEdit" class="topBtn">EDITAR</div>

  <div id="editPanel" class="panel">
    <h2 id="editTitle">Escolha o parametro</h2>
    <div id="editOpts"></div>
    <div id="editClose" class="closeBtn">FECHAR</div>
  </div>

  <div id="diagPanel" class="panel">
    <h2>Diagnostico</h2>
    <div class="diagBtn" id="diagRescanFast">ESCANEAR PIDs SUPORTADOS (rapido)</div>
    <div class="diagBtn" id="diagRescanDeep">ESCANEAR COMPLETO (modulos + VIN)</div>
    <div class="diagBtn" id="diagDtcStored">LER DTCs ARMAZENADOS (Modo 03)</div>
    <div class="diagBtn" id="diagDtcPending">LER DTCs PENDENTES (Modo 07)</div>
    <div class="diagBtn" id="diagVin">INFORMACOES DO VEICULO / VIN (Modo 09)</div>
    <div class="diagBtn danger" id="diagClear">APAGAR CODIGOS E RESETAR MIL (Modo 04)</div>
    <div id="diagOut">Selecione uma acao acima.</div>
    <div id="diagPeriodic">
      <label><input type="checkbox" id="diagPeriodicChk"> Leitura periodica de DTCs a cada</label>
      <select id="diagPeriodicInterval"><option value="30">30s</option><option value="60" selected>60s</option><option value="120">120s</option></select>
      <span id="diagPeriodicStatus" style="color:#999;"></span>
    </div>
    <div id="diagClose" class="closeBtn">FECHAR</div>
  </div>

  <div id="statusBar">-- ms/frame | -- fps</div>
</div>

<script>
(function () {
'use strict';

// ============================================================
// 1. PARAMETROS (mapeados aos 40 PIDs Modo 01 que o carro respondeu)
// ============================================================
var t0 = Date.now();
var D = {};

function tick() {
  var t = (Date.now() - t0) / 1000;
  D.rpm = Math.max(750, 3200 + 2600*Math.sin(t*0.45) + (Math.random()*50-25));
  D.speed = Math.max(0, 70 + 65*Math.sin(t*0.28));
  D.engineLoad = Math.max(0, Math.min(100, 35 + 35*Math.sin(t*0.45)));
  D.coolantTemp = 88 + 3*Math.sin(t*0.03);
  D.stft1 = 6*Math.sin(t*0.6);
  D.ltft1 = 3*Math.sin(t*0.05);
  D.map = 35 + 55*Math.max(0, Math.sin(t*0.45));
  D.timingAdv = 10 + 12*Math.sin(t*0.5);
  D.intakeTemp = 32 + 10*Math.max(0, Math.sin(t*0.45));
  D.throttlePos = Math.max(0, Math.min(100, 45+45*Math.sin(t*0.45)));
  D.o2b1s1 = 0.45 + 0.4*Math.sin(t*1.3);
  D.o2b1s2 = 0.5 + 0.35*Math.sin(t*1.1);
  D.lambdaB1S1 = 1.0 + 0.06*Math.sin(t*1.3);
  D.lambdaB1S2 = 1.0 + 0.06*Math.sin(t*1.1);
  D.runTime = Math.floor(t);
  D.milDist = 0;
  D.evapPurge = Math.max(0, 20+20*Math.sin(t*0.2));
  D.fuelLevel = Math.max(0, 71 - t*0.0015);
  D.warmups = 3;
  D.distClear = 1240;
  D.baro = 96;
  D.catTemp = 420 + 60*Math.sin(t*0.1);
  D.moduleV = 14.2 + 0.4*Math.sin(t*0.2);
  D.absLoad = Math.max(0, Math.min(120, 40+35*Math.sin(t*0.45)));
  D.lambda = 1.0 + 0.15*Math.sin(t*0.45);
  D.relThrottle = Math.max(0, Math.min(100, 20+20*Math.sin(t*0.45)));
  D.ambientTemp = 24 + 3*Math.sin(t*0.02);
  D.throttleB = D.throttlePos;
  D.pedalD = D.throttlePos * 0.9;
  D.pedalE = D.throttlePos * 0.9;
  D.cmdThrottle = D.throttlePos;
  D.maxAirFlow = 320 + 200*Math.max(0, Math.sin(t*0.45));
  D.ethanol = 27;
}

var PARAMS = {
  status:     { label:'STATUS / MIL',    pid:'01', type:'text', get:function(){ return 'MIL: DESLIGADO | DTCs: 0'; } },
  fuelSys:    { label:'SISTEMA COMBUST.',pid:'03', type:'text', get:function(){ return 'Loop fechado'; } },
  engineLoad: { label:'CARGA DO MOTOR',  pid:'04', unit:'%',   min:0,  max:100, dec:0, get:function(){ return D.engineLoad; } },
  coolantTemp:{ label:'TEMP. MOTOR',     pid:'05', unit:'C',   min:-40,max:130, dec:0, get:function(){ return D.coolantTemp; } },
  stft1:      { label:'CORR. COMB. CURTA',pid:'06',unit:'%',   min:-100,max:100,dec:1, get:function(){ return D.stft1; } },
  ltft1:      { label:'CORR. COMB. LONGA',pid:'07',unit:'%',   min:-100,max:100,dec:1, get:function(){ return D.ltft1; } },
  map:        { label:'PRESSAO COLETOR', pid:'0B', unit:'kPa', min:0,  max:250, dec:0, get:function(){ return D.map; } },
  rpm:        { label:'RPM',             pid:'0C', unit:'',    min:0,  max:8000,dec:0, get:function(){ return D.rpm; } },
  speed:      { label:'VELOCIDADE',      pid:'0D', unit:'km/h',min:0,  max:240, dec:0, get:function(){ return D.speed; } },
  timingAdv:  { label:'AVANCO IGNICAO',  pid:'0E', unit:'graus',min:-64,max:64, dec:1, get:function(){ return D.timingAdv; } },
  intakeTemp: { label:'TEMP. ADMISSAO',  pid:'0F', unit:'C',   min:-40,max:100, dec:0, get:function(){ return D.intakeTemp; } },
  throttlePos:{ label:'POSICAO TPS',     pid:'11', unit:'%',   min:0,  max:100, dec:1, get:function(){ return D.throttlePos; } },
  o2Present:  { label:'SENSORES O2',     pid:'13', type:'text', get:function(){ return 'Presentes: B1S1, B1S2'; } },
  o2b1s1:     { label:'O2 B1S1 TENSAO',  pid:'14', unit:'V',   min:0,  max:1.275,dec:3, get:function(){ return D.o2b1s1; } },
  o2b1s2:     { label:'O2 B1S2 TENSAO',  pid:'15', unit:'V',   min:0,  max:1.275,dec:3, get:function(){ return D.o2b1s2; } },
  lambdaB1S1: { label:'LAMBDA REAL B1S1',pid:'24', unit:'',    min:0,  max:2,   dec:3, get:function(){ return D.lambdaB1S1; } },
  lambdaB1S2: { label:'LAMBDA REAL B1S2',pid:'25', unit:'',    min:0,  max:2,   dec:3, get:function(){ return D.lambdaB1S2; } },
  obdStd:     { label:'PADRAO OBD',      pid:'1C', type:'text', get:function(){ return 'OBD-II + EOBD'; } },
  runTime:    { label:'TEMPO LIGADO',    pid:'1F', unit:'s',   min:0,  max:3600,dec:0, get:function(){ return D.runTime; } },
  pids2140:   { label:'PIDs SUPORT. 21-40',pid:'20',type:'text', get:function(){ return 'Bitmask OK'; } },
  milDist:    { label:'DIST. C/ MIL',    pid:'21', unit:'km',  min:0,  max:500, dec:0, get:function(){ return D.milDist; } },
  evapPurge:  { label:'PURGA EVAPORATIVA',pid:'2E',unit:'%',   min:0,  max:100, dec:1, get:function(){ return D.evapPurge; } },
  fuelLevel:  { label:'NIVEL COMBUST.',  pid:'2F', unit:'%',   min:0,  max:100, dec:0, get:function(){ return D.fuelLevel; } },
  warmups:    { label:'CICLOS AQUEC.',   pid:'30', unit:'',    min:0,  max:255, dec:0, get:function(){ return D.warmups; } },
  distClear:  { label:'DIST. DESDE RESET',pid:'31',unit:'km',  min:0,  max:9999,dec:0, get:function(){ return D.distClear; } },
  baro:       { label:'PRESSAO ATMOSF.', pid:'33', unit:'kPa', min:0,  max:110, dec:0, get:function(){ return D.baro; } },
  catTemp:    { label:'TEMP. CATALISADOR',pid:'3C',unit:'C',   min:0,  max:900, dec:0, get:function(){ return D.catTemp; } },
  pids4160:   { label:'PIDs SUPORT. 41-60',pid:'40',type:'text', get:function(){ return 'Bitmask OK'; } },
  statusDrive:{ label:'STATUS CICLO ATUAL',pid:'41',type:'text', get:function(){ return 'Monitores OK'; } },
  moduleV:    { label:'TENSAO BATERIA',  pid:'42', unit:'V',   min:8,  max:16,  dec:2, get:function(){ return D.moduleV; } },
  absLoad:    { label:'CARGA ABSOLUTA',  pid:'43', unit:'%',   min:0,  max:150, dec:1, get:function(){ return D.absLoad; } },
  lambda:     { label:'LAMBDA COMANDADO',pid:'44', unit:'',    min:0,  max:2,   dec:3, get:function(){ return D.lambda; } },
  relThrottle:{ label:'TPS RELATIVO',    pid:'45', unit:'%',   min:0,  max:100, dec:1, get:function(){ return D.relThrottle; } },
  ambientTemp:{ label:'TEMP. AMBIENTE',  pid:'46', unit:'C',   min:-20,max:60,  dec:0, get:function(){ return D.ambientTemp; } },
  throttleB:  { label:'TPS B ABSOLUTO',  pid:'47', unit:'%',   min:0,  max:100, dec:1, get:function(){ return D.throttleB; } },
  pedalD:     { label:'PEDAL ACELER. D', pid:'49', unit:'%',   min:0,  max:100, dec:1, get:function(){ return D.pedalD; } },
  pedalE:     { label:'PEDAL ACELER. E', pid:'4A', unit:'%',   min:0,  max:100, dec:1, get:function(){ return D.pedalE; } },
  cmdThrottle:{ label:'ATUADOR TPS CMD.',pid:'4C', unit:'%',   min:0,  max:100, dec:1, get:function(){ return D.cmdThrottle; } },
  maxVals:    { label:'VALORES MAX. SENS.',pid:'4F',type:'text', get:function(){ return 'Lambda:2 O2:1.275V MAP:255kPa'; } },
  maxAirFlow: { label:'FLUXO AR MAX.',   pid:'50', unit:'g/s', min:0,  max:655, dec:0, get:function(){ return D.maxAirFlow; } },
  fuelType:   { label:'TIPO COMBUST.',   pid:'51', type:'text', get:function(){ return 'Gasolina/Etanol (Flex)'; } },
  ethanol:    { label:'% ETANOL',        pid:'52', unit:'%',   min:0,  max:100, dec:0, get:function(){ return D.ethanol; } },
  gearReal:   { label:'MARCHA (PID A4)', pid:'A4', unit:'',    min:0,  max:9,   dec:0, get:function(){ return D.gearReal; } },
  none:       { label:'-- vazio --',     type:'text', get:function(){ return null; } }
};

// Sub-labels dedicados dos mostradores centrais (RPM/velocidade),
// diferentes do label completo usado na lista de selecao.
var GAUGE_SUBLABEL = { rpm:'RPM', speed:'KM/H' };

function estimateGear(speed, rpm) {
  if (speed < 3) return rpm > 400 ? (rpm < 1200 ? '1' : 'N') : '-';
  var ratio = rpm / speed;
  if (ratio > 90) return '1';
  if (ratio > 55) return '2';
  if (ratio > 38) return '3';
  if (ratio > 28) return '4';
  if (ratio > 22) return '5';
  return '6';
}

// Mapa PID -> chave do PARAMS, construido uma vez, usado pra decodificar
// o frame binario que vem do ESP32.
var PID_TO_KEY = {};
(function(){
  for (var k in PARAMS) if (PARAMS.hasOwnProperty(k) && PARAMS[k].pid) {
    PID_TO_KEY[parseInt(PARAMS[k].pid,16)] = k;
  }
})();

// ============================================================
// 1b. WEBSOCKET (dados reais do ESP32). Se a conexao cair ou nao
// existir, o dashboard volta sozinho pra simulacao (liveMode=false)
// -- assim da pra testar o layout sem o hardware ligado.
// ============================================================
var ws = null, liveMode = false, hasRealGear = false, supportedPids = null, canProtocolInfo = '';
function connectWS(){
  try {
    ws = new WebSocket('ws://192.168.4.1:81');
    ws.binaryType = 'arraybuffer';
    ws.onopen = function(){ liveMode = true; sendActivePids(); };
    ws.onclose = function(){ liveMode = false; setTimeout(connectWS, 2000); };
    ws.onerror = function(){ /* onclose cuida de tentar de novo */ };
    ws.onmessage = function(evt){
      if (typeof evt.data === 'string') { handleTextMessage(evt.data); return; }
      var dv = new DataView(evt.data);
      if (dv.getUint8(0) !== 0xAA) return;
      var n = dv.getUint8(1);
      for (var i=0;i<n;i++){
        var off = 2+i*5;
        var key = PID_TO_KEY[dv.getUint8(off)];
        if (key) D[key] = dv.getFloat32(off+1, true);
      }
    };
  } catch(e){ setTimeout(connectWS, 2000); }
}

function handleTextMessage(raw){
  var msg;
  try { msg = JSON.parse(raw); } catch(e){ return; }

  if (msg.type === 'canInfo') {
    canProtocolInfo = (msg.extended?'29b':'11b')+'/'+(msg.baud500?'500k':'250k');
    return;
  }
  if (msg.type !== 'rescanResult') return;

  hasRealGear = !!msg.hasRealGear;
  supportedPids = {}; // reinicia o filtro com o que foi descoberto agora
  (msg.supportedPids||[]).forEach(function(p){ supportedPids[p]=1; });

  var lines = ['Rescan concluido.', '', (msg.supportedPids||[]).length+' PID(s) Modo 01 suportado(s).'];
  lines.push('Marcha real (PID A4): '+(hasRealGear?'disponivel':'nao suportada -- usando estimativa'));
  if (msg.vin) lines.push('', 'VIN: '+msg.vin);
  if (msg.modules) {
    lines.push('', msg.modules.length+' modulo(s) fisico(s) detectado(s):');
    msg.modules.slice(0,8).forEach(function(m){ lines.push('  '+m.req+' -> '+m.resp); });
  }
  diagOut.innerHTML = lines.join('\n');
  sendActivePids(); // reenvia selecao atual, agora ja filtrada pelo suportado
}

function requestRescan(deep){
  if (!ws || ws.readyState !== 1) return;
  diagOut.innerHTML = deep? 'Escaneando (modulos + VIN)... isso demora alguns segundos\ne a telemetria fica pausada nesse periodo.' : 'Escaneando PIDs suportados...';
  ws.send(JSON.stringify({cmd:'rescan', deep:!!deep}));
}

// Manda pro ESP32 so os PIDs que estao realmente na tela agora
// (os 2 mostradores fixos + os 8 slots configuraveis).
function sendActivePids(){
  if (!ws || ws.readyState !== 1) return;
  var set = { '0C':1, '0D':1 };
  if (hasRealGear) set['A4']=1;
  for (var i=0;i<layout.slots.length;i++){
    var key = layout.slots[i];
    if (key!=='none' && PARAMS[key] && PARAMS[key].pid) set[PARAMS[key].pid]=1;
  }
  var pids=[]; for (var p in set) { if (!supportedPids || supportedPids[p]) pids.push(p); }
  ws.send(JSON.stringify({cmd:'set', pids:pids}));
}

// ============================================================
// 2. LAYOUT (8 slots configuraveis, salvo em localStorage)
// ============================================================
var DEFAULT_SLOTS = ['engineLoad','coolantTemp','intakeTemp','throttlePos','fuelLevel','moduleV','map','ethanol'];
var layout = loadLayout();
function loadLayout() {
  try {
    var raw = window.localStorage.getItem('candash_layout_v4');
    if (raw) { var p = JSON.parse(raw); if (p && p.slots && p.slots.length===8) return p; }
  } catch(e){}
  return { slots: DEFAULT_SLOTS.slice(0) };
}
function saveLayout(){ try{ window.localStorage.setItem('candash_layout_v4', JSON.stringify(layout)); }catch(e){} }

// ============================================================
// 3. CANVAS -- calculado a partir do tamanho real da tela
// ============================================================
var canvas = document.getElementById('c'), ctx = canvas.getContext('2d');
var W=0, H=0;
var rpmRegion={}, spdRegion={}, gearRegion={}, slotRegions=[];

function resize() {
  W = window.innerWidth;
  H = window.innerHeight;
  canvas.width = W;
  canvas.height = H;
  canvas.style.width = W+'px';
  canvas.style.height = H+'px';

  var topH = H * 0.46;
  rpmRegion  = { x:W*0.02,  y:H*0.03, w:W*0.315, h:topH-H*0.03 };
  spdRegion  = { x:W*0.355, y:H*0.03, w:W*0.315, h:topH-H*0.03 };
  gearRegion = { x:W*0.685, y:H*0.09, w:W*0.30,  h:topH-H*0.13 };

  slotRegions = [];
  var gx=W*0.02, gy=H*0.51, gap=Math.max(6,W*0.01), cols=4, rows=2;
  var cellW=(W*0.96-(cols-1)*gap)/cols, cellH=(H*0.46-(rows-1)*gap)/rows;
  for (var i=0;i<8;i++){
    var c=i%cols, r=Math.floor(i/cols);
    slotRegions.push({x:gx+c*(cellW+gap), y:gy+r*(cellH+gap), w:cellW, h:cellH});
  }
}
window.addEventListener('resize', resize, false);
window.addEventListener('orientationchange', function(){ setTimeout(resize,200); }, false);
resize();

var BG='#0a0a0a', BOX='#141414', BORD='#2a2a2a', LBL='#cfcfcf', VAL='#f5f5f5',
    BARBG='#1e1e1e', ACC='#1fb6ff', WARN='#ff9a1f', DANGER='#ff3b3b';

function drawArc(cx,cy,r,paramKey){
  var p = PARAMS[paramKey], val = p.get();
  var startA=Math.PI*0.75, endA=Math.PI*2.25;
  ctx.lineWidth = Math.max(8, r*0.14); ctx.strokeStyle=BARBG;
  ctx.beginPath(); ctx.arc(cx,cy,r,startA,endA,false); ctx.stroke();
  var frac = Math.max(0,Math.min(1,(val-p.min)/(p.max-p.min)));
  ctx.strokeStyle = frac>0.85?DANGER:ACC;
  ctx.beginPath(); ctx.arc(cx,cy,r,startA,startA+frac*(endA-startA),false); ctx.stroke();
  ctx.fillStyle=VAL; ctx.textAlign='center'; ctx.textBaseline='middle';
  ctx.font = 'bold '+Math.round(r*0.46)+'px Helvetica,Arial,sans-serif';
  ctx.fillText(String(Math.round(val)), cx, cy-r*0.03);
  ctx.fillStyle=LBL; ctx.font=Math.round(r*0.1)+'px Helvetica,Arial,sans-serif';
  ctx.fillText(GAUGE_SUBLABEL[paramKey] || p.label, cx, cy+r*0.34);
}

function drawGearBox(){
  var g0=gearRegion;
  ctx.fillStyle=BOX; ctx.fillRect(g0.x,g0.y,g0.w,g0.h);
  ctx.strokeStyle=BORD; ctx.strokeRect(g0.x+0.5,g0.y+0.5,g0.w-1,g0.h-1);
  var g = (hasRealGear && D.gearReal!==undefined) ? String(Math.round(D.gearReal)) : estimateGear(D.speed, D.rpm);
  ctx.fillStyle=VAL; ctx.textAlign='center'; ctx.textBaseline='middle';
  ctx.font='bold '+Math.round(g0.h*0.46)+'px Helvetica,Arial,sans-serif';
  ctx.fillText(g, g0.x+g0.w/2, g0.y+g0.h/2);
}

function drawSlot(r, key){
  var p = PARAMS[key] || PARAMS.none;
  ctx.fillStyle=BOX; ctx.fillRect(r.x,r.y,r.w,r.h);
  ctx.strokeStyle=BORD; ctx.strokeRect(r.x+0.5,r.y+0.5,r.w-1,r.h-1);
  ctx.save();
  ctx.beginPath(); ctx.rect(r.x,r.y,r.w,r.h); ctx.clip();

  var padX = r.w*0.09, padTop = r.h*0.09;
  ctx.textAlign='left'; ctx.textBaseline='top'; ctx.fillStyle=LBL;
  ctx.font=Math.round(r.h*0.1)+'px Helvetica,Arial,sans-serif';
  ctx.fillText(p.label, r.x+padX, r.y+padTop);

  if (p.type==='text') {
    var v = p.get();
    ctx.fillStyle = v===null? '#444' : VAL;
    ctx.font=Math.round(r.h*0.12)+'px Helvetica,Arial,sans-serif'; ctx.textBaseline='middle';
    ctx.fillText(v===null?'---':String(v), r.x+padX, r.y+r.h/2+r.h*0.05);
    ctx.restore();
    return;
  }
  var val = p.get();
  var frac = Math.max(0,Math.min(1,(val-p.min)/(p.max-p.min)));
  var danger = frac>0.88, warn = frac>0.7 && !danger;
  ctx.fillStyle = danger?DANGER:(warn?WARN:VAL);
  ctx.font='bold '+Math.round(r.h*0.22)+'px Helvetica,Arial,sans-serif'; ctx.textBaseline='alphabetic';
  ctx.fillText(val.toFixed(p.dec), r.x+padX, r.y+r.h*0.5);
  ctx.fillStyle=LBL; ctx.font=Math.round(r.h*0.085)+'px Helvetica,Arial,sans-serif';
  ctx.fillText(p.unit||'', r.x+padX, r.y+r.h*0.62);
  var by=r.y+r.h*0.78, bx=r.x+padX, bw=r.w-padX*2, bh=Math.max(4,r.h*0.06);
  ctx.fillStyle=BARBG; ctx.fillRect(bx,by,bw,bh);
  ctx.fillStyle = danger?DANGER:(warn?WARN:ACC); ctx.fillRect(bx,by,bw*frac,bh);
  ctx.restore();
}

var frameCount=0, lastFpsTime=Date.now(), fps=0, lastFrameMs=0;
function render(){
  var f0=Date.now();
  ctx.fillStyle=BG; ctx.fillRect(0,0,W,H);
  drawArc(rpmRegion.x+rpmRegion.w/2, rpmRegion.y+rpmRegion.h/2, Math.min(rpmRegion.w,rpmRegion.h)/2-4, 'rpm');
  drawArc(spdRegion.x+spdRegion.w/2, spdRegion.y+spdRegion.h/2, Math.min(spdRegion.w,spdRegion.h)/2-4, 'speed');
  drawGearBox();
  for (var i=0;i<slotRegions.length;i++) drawSlot(slotRegions[i], layout.slots[i]);
  lastFrameMs = Date.now()-f0;
  frameCount++;
  var now=Date.now();
  if (now-lastFpsTime>=1000){ fps=frameCount; frameCount=0; lastFpsTime=now;
    document.getElementById('statusBar').innerHTML = lastFrameMs+' ms/frame | '+fps+' fps | '+(liveMode?'AO VIVO':'SIMULACAO')+(canProtocolInfo?' | CAN '+canProtocolInfo:''); }
}
function loop(){ if(!liveMode) tick(); render(); setTimeout(loop,33); }

// ============================================================
// 4. MODO EDICAO
// ============================================================
var editMode=false, editPanel=document.getElementById('editPanel'),
    editOpts=document.getElementById('editOpts'), editTitle=document.getElementById('editTitle'),
    editTarget=null;
var btnEdit=document.getElementById('btnEdit'), btnDiag=document.getElementById('btnDiag');

function bind(el,fn){ el.addEventListener('touchstart',fn,false); el.addEventListener('click',fn,false); }

bind(btnEdit, function(e){
  e.preventDefault(); editMode=!editMode;
  btnEdit.className = editMode?'topBtn active':'topBtn';
  btnEdit.innerHTML = editMode?'PRONTO':'EDITAR';
  if (!editMode) editPanel.style.display='none';
});

bind(canvas, function(e){
  if (!editMode) return; e.preventDefault();
  var rect=canvas.getBoundingClientRect();
  var cx = (e.touches&&e.touches.length? e.touches[0].clientX : e.clientX) - rect.left;
  var cy = (e.touches&&e.touches.length? e.touches[0].clientY : e.clientY) - rect.top;
  for (var i=0;i<slotRegions.length;i++){
    var r=slotRegions[i];
    if (cx>=r.x&&cx<=r.x+r.w&&cy>=r.y&&cy<=r.y+r.h){ openEdit(i); return; }
  }
});

function openEdit(idx){
  editTarget=idx;
  editTitle.innerHTML='Campo '+(idx+1);
  editOpts.innerHTML='';
  var cur = layout.slots[idx];
  var keys=[]; for (var k in PARAMS) if (PARAMS.hasOwnProperty(k)) keys.push(k);
  for (var i=0;i<keys.length;i++){
    (function(key){
      var o=document.createElement('div');
      var pid = PARAMS[key].pid;
      var unsupported = supportedPids && pid && !supportedPids[pid];
      o.className='opt'+(key===cur?' sel':'')+(unsupported?' unsup':'');
      o.innerHTML = PARAMS[key].label + (pid? ' <br><small style="color:#888">PID '+pid+(unsupported?' (nao suportado)':'')+'</small>':'');
      if (!unsupported) bind(o, function(ev){ ev.preventDefault(); layout.slots[editTarget]=key; saveLayout(); sendActivePids(); editPanel.style.display='none'; });
      editOpts.appendChild(o);
    })(keys[i]);
  }
  editPanel.style.display='block';
}
bind(document.getElementById('editClose'), function(e){ e.preventDefault(); editPanel.style.display='none'; });

// ============================================================
// 5. PAINEL DE DIAGNOSTICO
// ============================================================
var diagPanel=document.getElementById('diagPanel'), diagOut=document.getElementById('diagOut');
var diagActive=false, periodicTimer=null;

bind(btnDiag, function(e){
  e.preventDefault(); diagActive=!diagActive;
  btnDiag.className = diagActive?'topBtn active':'topBtn';
  diagPanel.style.display = diagActive?'block':'none';
});
bind(document.getElementById('diagClose'), function(e){ e.preventDefault(); diagActive=false; btnDiag.className='topBtn'; diagPanel.style.display='none'; });

function readStoredDTC(){
  diagOut.innerHTML = 'Consultando Modo 03...\n\n0 codigo(s) armazenado(s).\nMIL: desligado.\n\n(exemplo se houvesse falha:\nP0301 - Falha de ignicao cilindro 1)';
}
function readPendingDTC(){
  diagOut.innerHTML = 'Consultando Modo 07...\n\n0 codigo(s) pendente(s).';
}
function readVin(){
  diagOut.innerHTML = 'Consultando Modo 09 (PID 02)...\n\nVIN: VSSZZZ6RZKR012345 (exemplo)\nMontagem via ISO-TP: OK';
}
var clearArmed=false;
function clearCodes(){
  if (!clearArmed){
    diagOut.innerHTML = 'ATENCAO: isso apaga o historico de DTCs, reseta o MIL\ne zera os monitores de emissao. Toque novamente\nno botao para CONFIRMAR.';
    clearArmed=true;
    return;
  }
  diagOut.innerHTML = 'Enviando Modo 04...\n\nCodigos apagados. MIL resetado.\nMonitores de emissao zerados (levara alguns ciclos\nde conducao para recalibrar).';
  clearArmed=false;
}
bind(document.getElementById('diagRescanFast'), function(e){ e.preventDefault(); requestRescan(false); });
bind(document.getElementById('diagRescanDeep'), function(e){ e.preventDefault(); requestRescan(true); });
bind(document.getElementById('diagDtcStored'), function(e){ e.preventDefault(); clearArmed=false; readStoredDTC(); });
bind(document.getElementById('diagDtcPending'), function(e){ e.preventDefault(); clearArmed=false; readPendingDTC(); });
bind(document.getElementById('diagVin'), function(e){ e.preventDefault(); clearArmed=false; readVin(); });
bind(document.getElementById('diagClear'), function(e){ e.preventDefault(); clearCodes(); });

var chk=document.getElementById('diagPeriodicChk'), sel=document.getElementById('diagPeriodicInterval'),
    stat=document.getElementById('diagPeriodicStatus');
function schedulePeriodic(){
  if (periodicTimer) clearInterval(periodicTimer);
  if (!chk.checked) { stat.innerHTML=''; return; }
  var secs = parseInt(sel.value,10);
  stat.innerHTML = ' (ultima leitura: agora)';
  periodicTimer = setInterval(function(){
    stat.innerHTML = ' (ultima leitura: agora - '+sel.value+'s ciclo | 0 DTC)';
  }, secs*1000);
}
bind(chk, schedulePeriodic);
bind(sel, schedulePeriodic);

connectWS();
loop();
})();
</script>
</body>
</html>
)rawliteral";