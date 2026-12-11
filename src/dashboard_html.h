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
  .topBtn { position:absolute; top:26px; width:9.8%; min-width:68px; height:28px;
    background:rgba(30,30,30,0.9); border:1px solid #444; color:#ccc;
    font-family:Helvetica,Arial,sans-serif; font-size:11px; font-weight:bold;
    text-align:center; line-height:26px; z-index:50; cursor:pointer; }
  .topBtn.active { background:#a30; color:#fff; border-color:#d40; }
  .topBtn.rec { background:#b11; color:#fff; border-color:#f44; }
  #btnEdit { right:0.8%; }
  #btnDiag { right:11.4%; }
  #btnPerf { right:22.0%; }
  #btnLog  { right:32.6%; }
  #btnCtrl { right:43.2%; }
  .ctrlHead { overflow:hidden; margin-bottom:6px; }
  .ctrlTab { display:inline-block; padding:5px 10px; background:#1c252c; border:1px solid #354a5a;
    color:#bfe; font-size:11px; font-weight:bold; cursor:pointer; margin-right:6px; }
  .ctrlTab.active { background:#063; border-color:#0a5; color:#fff; }
  .ctrlStop { float:right; padding:5px 12px; background:#a11; border:1px solid #f55; color:#fff;
    font-size:11px; font-weight:bold; cursor:pointer; }
  #ctrlStatus { font-family:monospace; font-size:11px; color:#8fd; background:#0a0a0a;
    border:1px solid #333; padding:5px 8px; margin-bottom:6px; white-space:nowrap; overflow:hidden; text-overflow:ellipsis; }
  #ctrlDidGrid { height:50%; overflow-y:auto; -webkit-overflow-scrolling:touch; border:1px solid #2a2a2a;
    background:#0d0d0d; padding:4px; }
  .didCard { display:inline-block; float:left; width:19%; min-height:46px; margin:0.5%;
    background:#1b2228; border:1px solid #354552; color:#eee; font-size:11px; text-align:center;
    padding:4px 3px; cursor:pointer; overflow:hidden; }
  .didCard.sel { border-color:#1fb6ff; background:#132b3a; }
  .didCard.mapped { border-color:#2ad17a; }
  .ctrlTagBar { margin-top:6px; padding:6px 8px; background:#161616; border:1px solid #333; font-size:11px; }
  #ctrlShowList { height:50%; overflow-y:auto; -webkit-overflow-scrolling:touch; border:1px solid #2a2a2a;
    background:#0d0d0d; padding:6px; margin-top:6px; }
  .showRow { overflow:hidden; padding:5px 6px; border-bottom:1px solid #222; font-size:12px; }
  #alertBar { position:absolute; top:26px; left:1%; padding:4px 10px; background:#a11; color:#fff;
    border:1px solid #f55; font-family:Helvetica,Arial,sans-serif; font-size:12px; font-weight:bold;
    display:none; z-index:55; }
  .panel { position:absolute; top:7.5%; left:6%; width:88%; height:85%; background:#111;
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
  .udsRow { margin:4px 0 6px 0; font-size:11px; color:#ccc; overflow:hidden; white-space:nowrap; }
  .udsIn { width:46px; background:#0a0a0a; border:1px solid #444; color:#fff; padding:4px 4px;
    font-family:monospace; font-size:11px; margin:0 4px 0 2px; text-transform:uppercase; }
  .udsGo { display:inline-block; padding:4px 6px; background:#1c3526; border:1px solid #2e6b46;
    color:#9fe; font-size:11px; font-weight:bold; cursor:pointer; margin-right:4px; }
  .udsGo.active { background:#a30; border-color:#d40; color:#fff; }
  #diagOut { background:#0a0a0a; border:1px solid #333; padding:8px 10px; height:31%;
    overflow-y:auto; -webkit-overflow-scrolling:touch; font-family:monospace; font-size:12px;
    color:#8fd; white-space:pre-wrap; margin-top:4px; }
  #diagPeriodic { margin-top:6px; font-size:11px; color:#ccc; line-height:1.8; }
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
  <div id="btnCtrl" class="topBtn">SHOW / CTRL</div>
  <div id="btnLog" class="topBtn">LOG FULL</div>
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
      <div class="diagBtn" id="diagMultiPid">TESTAR MULTI-PID (01)</div>
      <div class="diagBtn" id="diagProbeCtrl">SONDAR BCM 0x2F (SEG.)</div>
      <div class="diagBtn" id="diagCopy">EXPORTAR / COPIAR SAIDA</div>
    </div>
    <div class="udsRow">
      <select id="udsPreset" style="background:#0a0a0a;border:1px solid #444;color:#bfe;font-size:11px;padding:3px 4px;margin-right:4px;">
        <option value="">Presets MQB...</option>
        <option value="70E,0000,FFFF">BCM 0x70E TOTAL (0000-FFFF)</option>
        <option value="714,0000,FFFF">Painel 0x714 TOTAL (0000-FFFF)</option>
        <option value="713,0000,FFFF">ABS 0x713 TOTAL (0000-FFFF)</option>
        <option value="712,0000,FFFF">Direcao 0x712 TOTAL (0000-FFFF)</option>
        <option value="746,0000,FFFF">A/C 0x746 TOTAL (0000-FFFF)</option>
        <option value="7E0,0000,FFFF">Motor 0x7E0 TOTAL (0000-FFFF)</option>
        <option value="714,2200,22FF">Painel 2200-22FF</option>
        <option value="70E,0000,3FFF">BCM 0000-3FFF (rapido)</option>
      </select>
      TX<input id="udsTxIn" class="udsIn" value="70E" maxlength="3">
      DID<input id="udsDidIn" class="udsIn" value="0000" maxlength="4">
      <span id="diagUdsRead" class="udsGo">LER</span>
      ATE<input id="udsEndIn" class="udsIn" value="FFFF" maxlength="4">
      <span id="diagUdsRange" class="udsGo">22</span>
      <span id="diagUds2fRange" class="udsGo" style="background:#332614; border-color:#8a6220; color:#fd9;">2F SEG</span>
      <span id="diagUds31Range" class="udsGo" style="background:#241c38; border-color:#5a3e94; color:#dcf;">31 SEG</span>
      <span id="diagScanStop" class="udsGo" style="background:#3a1414; border-color:#842; color:#fbb;">PARAR</span>
    </div>
    <div id="diagOut">Selecione uma acao acima.</div>
    <div id="diagPeriodic">
      <label><input type="checkbox" id="diagPeriodicChk"> Modo 03 a cada</label>
      <select id="diagPeriodicInterval"><option value="30">30s</option><option value="60" selected>60s</option><option value="120">120s</option></select>
      <span id="diagPeriodicStatus" style="color:#999;"></span>
      <label style="margin-left:10px; color:#9fd;"><input type="checkbox" id="fullLogChk"> Log completo (todos PIDs)</label>
      <span id="btnDbgConsole" class="udsGo" style="margin-left:8px; background:#1b2638; border-color:#355680; color:#bdf;">CONSOLE DEBUG</span>
      <span id="btnOtaLink" class="udsGo" style="background:#262616; border-color:#665c28; color:#ee9;">OTA (/update)</span>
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

  <div id="ctrlPanel" class="panel">
    <div class="ctrlHead">
      <span id="tabCtrlMap" class="ctrlTab active">MAPEAR SAIDAS</span>
      <span id="tabCtrlShow" class="ctrlTab">LIGHT SHOW (APRESENT.)</span>
      <span id="btnIoStopAll" class="ctrlStop">PARAR TUDO</span>
    </div>
    <div id="ctrlStatus">Somente com carro parado (0 km/h). Toque em um DID para pulsar 2s e identificar a luz.</div>

    <div id="ctrlMapView" style="height:76%;">
      <div style="margin-bottom:5px; font-size:11px; color:#ccc; overflow:hidden;">
        <span id="btnModBcm" class="udsGo active">BCM 0x70E (46)</span>
        <span id="btnModCluster" class="udsGo">PAINEL 0x714 (7)</span>
        <span id="btnBcmFilter" class="udsGo active">SO ATIVOS (27)</span>
        Payload:<select id="ctrlPaySel" style="background:#0a0a0a;border:1px solid #444;color:#fff;font-size:11px;padding:2px 4px;margin:0 4px 0 3px;">
          <option value="AUTO" selected>AUTO (nao-zero primeiro)</option>
          <option value="64 00 00 00">64 00 00 00 (4B PWM B0)</option>
          <option value="00 64 00 00">00 64 00 00 (4B PWM B1)</option>
          <option value="64 64 64 64">64 64 64 64 (4B Tudo 100%)</option>
          <option value="01 00 00 00">01 00 00 00 (4B B0=01)</option>
          <option value="01 01 00 00">01 01 00 00 (4B ON Canal 1)</option>
          <option value="01 02 00 00">01 02 00 00 (4B ON Canal 2)</option>
          <option value="00 02 00 00">00 02 00 00 (4B Pulso Canal 2)</option>
          <option value="01 64 00 00">01 64 00 00 (4B ON+100%)</option>
          <option value="64 01 00 00">64 01 00 00 (4B 64+C1)</option>
          <option value="64 01 00 64">64 01 00 64 (4B 80A5)</option>
          <option value="00 01 00 00">00 01 00 00 (4B B1=01)</option>
          <option value="00 00 64 00">00 00 64 00 (4B B2=64)</option>
          <option value="00 00 00 64">00 00 00 64 (4B B3=64)</option>
          <option value="FF FF FF FF">FF FF FF FF (4B All FF)</option>
          <option value="00 00 00 00">00 00 00 00 (4B Zeros)</option>
          <option value="64">64 (1B 100%)</option>
          <option value="64 00">64 00 (2B B0=64)</option>
          <option value="00 64">00 64 (2B B1=64)</option>
          <option value="CUSTOM">Custom HEX...</option>
          <option value="EMPTY">Vazio (0B)</option>
        </select><input id="ctrlPayCustom" placeholder="ex:64 00 00" style="display:none;width:82px;background:#0a0a0a;border:1px solid #444;color:#fff;font-size:11px;padding:2px 4px;margin-right:4px;">
        Dur:<select id="ctrlDurSel" style="background:#0a0a0a;border:1px solid #444;color:#fff;font-size:11px;padding:2px 4px;margin-left:3px;">
          <option value="1000">1s</option>
          <option value="2000" selected>2s</option>
          <option value="3500">3.5s</option>
          <option value="5000">5s</option>
          <option value="8000">8s</option>
        </select>
      </div>
      <div id="ctrlDidGrid"></div>
      <div class="ctrlTagBar">
        <div style="margin-bottom:4px;">
          <strong id="ctrlSelInfo" style="color:#1fb6ff;">Nenhum DID selecionado</strong>
          <select id="ctrlQuickTag" style="background:#0a0a0a;border:1px solid #444;color:#bfe;font-size:11px;padding:2px 4px;margin-left:8px;">
            <option value="">Rotulo rapido...</option>
            <option value="Seta Diant Esq">Seta Diant Esq</option>
            <option value="Seta Diant Dir">Seta Diant Dir</option>
            <option value="Seta Tras Esq">Seta Tras Esq</option>
            <option value="Seta Tras Dir">Seta Tras Dir</option>
            <option value="DRL Esq">DRL Esq</option>
            <option value="DRL Dir">DRL Dir</option>
            <option value="Farol Baixo Esq">Farol Baixo Esq</option>
            <option value="Farol Baixo Dir">Farol Baixo Dir</option>
            <option value="Farol Alto Esq">Farol Alto Esq</option>
            <option value="Farol Alto Dir">Farol Alto Dir</option>
            <option value="Lanterna Esq">Lanterna Esq</option>
            <option value="Lanterna Dir">Lanterna Dir</option>
            <option value="Neblina">Neblina</option>
            <option value="Luz Freio">Luz Freio</option>
            <option value="Luz Re">Luz Re</option>
            <option value="Luz Placa">Luz Placa</option>
            <option value="Luz Interna">Luz Interna</option>
            <option value="Ponteiro/Painel">Ponteiro/Painel</option>
            <option value="Buzina">Buzina</option>
            <option value="Limpador">Limpador</option>
            <option value="Trava">Trava</option>
            <option value="Nada / Sem efeito">Nada / Sem efeito</option>
          </select>
        </div>
        <div>
          Nome:<input id="ctrlNameIn" style="width:120px;background:#0a0a0a;border:1px solid #444;color:#fff;padding:3px 5px;font-size:11px;margin:0 4px 0 3px;">
          <span id="btnSaveTag" class="udsGo">SALVAR</span>
          <span id="btnAddShow" class="udsGo" style="background:#193044;border-color:#2c5d88;color:#bde;">+ SHOW</span>
          <span id="btnExportMap" class="udsGo" style="background:#2a2614;border-color:#6a5d24;color:#fe9;">EXPORTAR</span>
          <span id="btnProbe27" class="udsGo" style="background:#192e24;border-color:#3a6a52;color:#9fd;">SONDAR 0x27 + ODX (SEG.)</span>
        </div>
      </div>
    </div>

    <div id="ctrlShowView" style="display:none; height:76%;">
      <div style="font-size:11px; color:#ccc; margin-bottom:4px;">
        Padrao:<select id="showPatSel" style="background:#0a0a0a;border:1px solid #444;color:#fff;font-size:11px;padding:3px 5px;margin:0 8px 0 4px;">
          <option value="0">SEQUENCIAL (1 por vez)</option>
          <option value="1">VAI E VOLTA (scanner)</option>
          <option value="2">ALTERNADO (par/impar)</option>
          <option value="3">STROBO DUPLO</option>
          <option value="4">TODOS PULSANDO</option>
        </select>
        Velocidade:<select id="showSpeedSel" style="background:#0a0a0a;border:1px solid #444;color:#fff;font-size:11px;padding:3px 5px;margin:0 8px 0 4px;">
          <option value="450">Lento (450 ms)</option>
          <option value="250" selected>Medio (250 ms)</option>
          <option value="140">Rapido (140 ms)</option>
          <option value="1500">Inspecao (1.5s)</option>
          <option value="2500">Fora do carro (2.5s)</option>
        </select>
        <span id="btnShowClear" class="udsGo" style="background:#331a1a;border-color:#5a2a2a;color:#eba;">LIMPAR LISTA</span>
        <span id="btnShowPreset" class="udsGo" style="background:#193044;border-color:#2c5d88;color:#9ef;">PRESET: SETAS + FREIO</span>
        <span id="btnShowPresetFull" class="udsGo" style="background:#1c3326;border-color:#2e6b48;color:#9fd;">PRESET: SHOW COMPLETO</span>
        <span id="btnShowHunt" class="udsGo" style="background:#3a2812;border-color:#8a6224;color:#fd9;">CACAR FAROIS #2 (16)</span>
      </div>
      <div id="ctrlShowList"></div>
      <div style="margin-top:8px; overflow:hidden;">
        <div id="btnShowStart" class="perfBtn" style="background:#063;border-color:#0a5;color:#fff;">INICIAR MODO APRESENTACAO</div>
        <div id="btnShowStop" class="perfBtn danger">PARAR TUDO</div>
      </div>
      <div style="font-size:10px; color:#ff9a1f; margin-top:6px;">Seguranca: exige 0 km/h. Aborta e devolve controle automaticamente se o carro se mover ou desconectar.</div>
    </div>
    <div id="ctrlClose" class="closeBtn">FECHAR</div>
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
    ws.onopen = function() { D = {}; liveMode = true; sendActivePids(); };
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
        if (id === 0xFE) {
          D.espMs = dv.getUint32(off + 1, true);
        } else if (id === 0xFF) {
          D.canSeq = dv.getUint32(off + 1, true);
        } else {
          var val = dv.getFloat32(off + 1, true);
          var key = VIRT_MAP[id] || PID_TO_KEY[id];
          if (key) D[key] = val;
        }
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
    var lines = [(msg.auto ? 'Auto-scan inicial concluido.' : 'Rescan concluido.'), (msg.supportedPids || []).length + ' PID(s) Modo 01 suportado(s):'];
    lines.push((msg.supportedPids || []).join(', '));
    lines.push('Marcha real (PID A4): ' + (hasRealGear ? 'disponivel' : 'nao suportada (usando relacao Polo MPI)'));
    if (msg.vin) lines.push('', 'VIN: ' + msg.vin);
    if (msg.modules) {
      lines.push('', msg.modules.length + ' modulo(s) fisico(s) detectado(s):');
      msg.modules.forEach(function(m) {
        lines.push('  ' + m.req + ' -> ' + m.resp + ' | ' + (m.name || '') + (m.part ? ' [' + m.part + ']' : ''));
      });
    }
    if (!msg.auto || diagOut.innerHTML === 'Selecione uma acao acima.') {
      diagOut.innerHTML = lines.join('\n');
    }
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
        var valTxt = (it.valid === false) ? '[SENTINELA / AUSENTE]' : Number(it.val).toFixed(2);
        uLines.push('  ' + it.tx + ' [' + it.did + '] ' + it.name + ': ' + valTxt + ' (raw: ' + it.raw + ')');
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
  } else if (msg.type === 'multiPidResult') {
    var mLines = ['Teste Multi-PID OBD-II Modo 01 (ECU 0x7DF):'];
    mLines.push('  1 PID (0C): ' + (msg.singleUs ? (msg.singleUs / 1000).toFixed(2) + ' ms' : 'sem resposta'));
    (msg.tests || []).forEach(function(t) {
      mLines.push('  ' + t.n + ' PIDs: ' + (t.ok ? 'OK' : 'NAO SUP.') + ' | ' + (t.us / 1000).toFixed(2) + ' ms | len=' + t.len + (t.raw ? ' | ' + t.raw : ''));
    });
    diagOut.innerHTML = mLines.join('\n');
  } else if (msg.type === 'udsRangeResult') {
    if (!msg.ok) {
      diagOut.innerHTML = 'Varredura UDS 0x22 bloqueada/erro: ' + (msg.err || 'erro desconhecido');
      return;
    }
    var hits = msg.hits || [];
    var rOut = ['Varredura UDS 0x22 ' + msg.tx + ' [' + msg.start + '..' + msg.end + '] (' + msg.scanned + ' testados): ' + hits.length + ' DID(s) encontrado(s)' + (msg.truncated ? ' (truncado em 48)' : '')];
    if (hits.length === 0) {
      rOut.push('  Nenhum DID respondeu nesta faixa.');
    } else {
      hits.forEach(function(h) {
        rOut.push('  [' + h.did + '] (' + h.len + 'B): ' + h.raw);
      });
    }
    diagOut.innerHTML = rOut.join('\n');
  } else if (msg.type === 'controlProbeResult') {
    if (!msg.ok) {
      diagOut.innerHTML = 'Sonda 0x2F bloqueada: ' + (msg.err || 'erro');
      return;
    }
    var pLines = ['Sonda Passiva UDS 0x2F (sem acionamento):'];
    (msg.modules || []).forEach(function(m) {
      var extTxt = m.extOk ? 'OK (0x50)' : ('NRC 0x' + (m.extNrc || 0).toString(16).toUpperCase());
      var ioTxt  = m.ioOk  ? 'OK (0x6F)' : ('NRC 0x' + (m.ioNrc  || 0).toString(16).toUpperCase());
      pLines.push('  ' + m.tx + ' ' + m.name + ' [' + (m.part || '-') + ']');
      pLines.push('    SW: ' + (m.sw || '-') + ' | HW: ' + (m.hw || '-'));
      pLines.push('    Sessao Estendida (10 03): ' + extTxt + ' | UDS 0x2F: ' + ioTxt);
    });
    diagOut.innerHTML = pLines.join('\n');
  } else if (msg.type === 'fullScanErr') {
    diagOut.innerHTML = 'Scan 0x' + (msg.mode || '') + ' ' + (msg.tx || '') + ' bloqueado/erro: ' + (msg.err || 'erro');
  } else if (msg.type === 'fullScanProg') {
    if (msg.scanned === 0 && msg.running) fullScanHits = [];
    var nh = msg.newHits || [];
    for (var hi = 0; hi < nh.length; hi++) fullScanHits.push(nh[hi]);
    var tot = msg.total || 1;
    var pct = Math.min(100, Math.floor((msg.scanned || 0) * 100 / tot));
    var statusTxt = msg.running ? ('RODANDO (atual ' + (msg.cur || '') + ')') : (msg.reason || 'Concluido');
    var fLines = ['Scan 0x' + msg.mode + ' ' + msg.tx + ' [' + msg.start + '..' + msg.end + '] | ' + pct + '% (' + (msg.scanned || 0) + '/' + tot + ') | ' + (msg.hitsCount || 0) + ' achado(s) | ' + statusTxt];
    var maxShow = 150;
    var startShow = fullScanHits.length > maxShow ? (fullScanHits.length - maxShow) : 0;
    if (startShow > 0) fLines.push('  (... ' + startShow + ' anteriores ocultos na tela; veja todos em /scanlog)');
    for (var hj = startShow; hj < fullScanHits.length; hj++) {
      fLines.push('  ' + fullScanHits[hj]);
    }
    if (!msg.running) {
      fLines.push('', 'Resultado completo salvo na placa: http://192.168.4.1/scanlog (ou toque em EXPORTAR / COPIAR SAIDA).');
    }
    diagOut.innerHTML = fLines.join('\n');
    diagOut.scrollTop = diagOut.scrollHeight;
  } else if (msg.type === 'dbgDump') {
    dbgLines = msg.lines || [];
    if (dbgLines.length > 80) dbgLines = dbgLines.slice(dbgLines.length - 80);
    if (dbgActive) {
      diagOut.innerHTML = dbgLines.length ? dbgLines.join('\n') : '(console debug vazio)';
      diagOut.scrollTop = diagOut.scrollHeight;
    }
  } else if (msg.type === 'dbgLine') {
    if (msg.line) {
      dbgLines.push(msg.line);
      if (dbgLines.length > 80) dbgLines.shift();
      if (dbgActive) {
        diagOut.innerHTML = dbgLines.join('\n');
        diagOut.scrollTop = diagOut.scrollHeight;
      }
    }
  } else if (msg.type === 'ioPulseResult') {
    if (!msg.ok) {
      var errTxt = msg.err || ('NRC 0x' + (msg.nrc || 0).toString(16).toUpperCase());
      ctrlStatusEl.style.color = '#ff7b7b';
      ctrlStatusEl.innerHTML = 'Falha ' + msg.tx + ' [' + msg.did + ']: ' + errTxt;
    } else {
      ctrlStatusEl.style.color = '#2ad17a';
      ctrlStatusEl.innerHTML = 'OK! ' + msg.tx + ' [' + msg.did + '] pay=' + (msg.payHex || '-') + ' por ' + (msg.ms || 2000) + 'ms (' + (msg.raw || '') + ')';
      var mKey = msg.tx.replace('0x', '') + ':' + msg.did;
      if (!ioMap[mKey]) ioMap[mKey] = {};
      if (msg.payHex) ioMap[mKey].pay = (msg.payHex === '-') ? 'EMPTY' : msg.payHex;
      saveIoMap();
      renderCtrlGrid();
      renderShowList();
    }
  } else if (msg.type === 'ioStatus') {
    ctrlStatusEl.style.color = msg.running ? '#1fb6ff' : '#ff9a1f';
    ctrlStatusEl.innerHTML = msg.reason || (msg.running ? 'Light Show ativo!' : 'Encerrado.');
  } else if (msg.type === 'probe2fLensResult') {
    if (!msg.ok) {
      ctrlStatusEl.style.color = '#ff7b7b';
      ctrlStatusEl.innerHTML = msg.err || 'Erro na sonda de tamanhos 0x2F.';
    } else {
      ctrlStatusEl.style.color = '#2ad17a';
      ctrlStatusEl.innerHTML = 'Sonda de tamanhos 0x2F concluida! Resultado aberto (e salvo em /scanlog).';
      closeAllPanels();
      logInfo.innerHTML = 'Tamanhos UDS 0x22 + 0x2F descobertos (tambem em http://192.168.4.1/scanlog):';
      logText.value = msg.text || '';
      logPanel.style.display = 'block';
    }
  } else if (msg.type === 'probe2fValsResult') {
    if (!msg.ok) {
      ctrlStatusEl.style.color = '#ff7b7b';
      ctrlStatusEl.innerHTML = msg.err || 'Erro na sonda de payloads NRC 0x31.';
    } else {
      ctrlStatusEl.style.color = '#2ad17a';
      ctrlStatusEl.innerHTML = 'Sonda NRC 0x31 concluida! Resultado aberto (e salvo em /scanlog).';
      closeAllPanels();
      logInfo.innerHTML = 'Payloads 0x2F para DIDs NRC 0x31 (tambem salvo em http://192.168.4.1/scanlog):';
      logText.value = msg.text || '';
      logPanel.style.display = 'block';
    }
  } else if (msg.type === 'probe4bProfResult') {
    if (!msg.ok) {
      ctrlStatusEl.style.color = '#ff7b7b';
      ctrlStatusEl.innerHTML = msg.err || 'Erro ao perfilar DIDs 4B.';
    } else {
      ctrlStatusEl.style.color = '#2ad17a';
      ctrlStatusEl.innerHTML = 'Perfil 4B concluido! Resultado aberto (e salvo em /scanlog).';
      closeAllPanels();
      logInfo.innerHTML = 'Perfil B0..B3 dos DIDs ativos BCM (tambem em http://192.168.4.1/scanlog):';
      logText.value = msg.text || '';
      logPanel.style.display = 'block';
    }
  } else if (msg.type === 'probeB1Result') {
    if (!msg.ok) {
      ctrlStatusEl.style.color = '#ff7b7b';
      ctrlStatusEl.innerHTML = msg.err || 'Erro ao mapear canais B1.';
    } else {
      ctrlStatusEl.style.color = '#2ad17a';
      ctrlStatusEl.innerHTML = 'Mapeamento B1 concluido! Resultado aberto (e salvo em /scanlog).';
      closeAllPanels();
      logInfo.innerHTML = 'Canais B1 e B0 do BCM 0x70E (tambem salvo em http://192.168.4.1/scanlog):';
      logText.value = msg.text || '';
      logPanel.style.display = 'block';
    }
  } else if (msg.type === 'probe27Result') {
    if (!msg.ok) {
      ctrlStatusEl.style.color = '#ff7b7b';
      ctrlStatusEl.innerHTML = msg.err || 'Erro na sonda 0x27.';
    } else {
      ctrlStatusEl.style.color = '#2ad17a';
      ctrlStatusEl.innerHTML = 'Sonda 0x27 + ODX concluida! Resultado aberto (e salvo em /scanlog).';
      closeAllPanels();
      logInfo.innerHTML = 'RequestSeed 0x27 + ODX do BCM 0x70E (tambem salvo em http://192.168.4.1/scanlog):';
      logText.value = msg.text || '';
      logPanel.style.display = 'block';
    }
  }
}

var STATIC_LOG_PIDS = { '13':1, '1C':1, '21':1, '30':1, '31':1, '41':1, '4D':1, '4E':1, '4F':1, '50':1, '51':1 };
var REDUNDANT_UDS_PIDS = { 'B3':1, 'B7':1, 'B8':1 };
var DEFAULT_FULL_FALLBACK = ['03','04','05','06','07','0B','0E','0F','11','14','15','1F','2E','2F','33','3C','42','43','44','45','46','47','49','4A','4C','52'];

function loadFullLogPref() {
  try {
    var v = window.localStorage.getItem('candash_full_log');
    if (v === '0') return false;
  } catch (e) {}
  return true;
}
function saveFullLogPref(val) {
  try { window.localStorage.setItem('candash_full_log', val ? '1' : '0'); } catch (e) {}
}
var fullLogMode = loadFullLogPref();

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
  if (logActive && fullLogMode) {
    if (supportedPids) {
      for (var sp in supportedPids) if (supportedPids.hasOwnProperty(sp)) {
        var pidNum = parseInt(sp, 16);
        if (PID_TO_KEY[pidNum] && !STATIC_LOG_PIDS[sp] && !REDUNDANT_UDS_PIDS[sp]) set[sp] = 1;
      }
    } else {
      for (var f = 0; f < DEFAULT_FULL_FALLBACK.length; f++) set[DEFAULT_FULL_FALLBACK[f]] = 1;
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

  var topH = H * 0.47;
  var topPad = Math.max(H * 0.085, 58);
  var gearPad = Math.max(H * 0.105, 64);
  rpmRegion  = { x:W*0.02,  y:topPad,  w:W*0.305, h:topH - topPad };
  spdRegion  = { x:W*0.345, y:topPad,  w:W*0.305, h:topH - topPad };
  gearRegion = { x:W*0.715, y:gearPad, w:W*0.265, h:topH - gearPad - H * 0.01 };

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

var logActive = false, logStartMs = 0, logStartEspMs = null, lastLoggedCanSeq = -1, logCols = [], logRows = [], LOG_MAX_ROWS = 36000;
var btnLog = document.getElementById('btnLog'),
    logPanel = document.getElementById('logPanel'),
    logText = document.getElementById('logText'),
    logInfo = document.getElementById('logInfo');

function updateLogBtnLabel() {
  if (!logActive) btnLog.innerHTML = fullLogMode ? 'LOG FULL' : 'LOG TELA';
}
updateLogBtnLabel();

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
  if (fullLogMode) {
    var listPids = [];
    if (supportedPids) {
      for (var sp in supportedPids) if (supportedPids.hasOwnProperty(sp)) listPids.push(sp);
      listPids.sort();
    } else {
      listPids = DEFAULT_FULL_FALLBACK.slice(0);
    }
    for (var m = 0; m < listPids.length; m++) {
      var code = listPids[m];
      if (STATIC_LOG_PIDS[code] || REDUNDANT_UDS_PIDS[code]) continue;
      var key = PID_TO_KEY[parseInt(code, 16)];
      if (key && PARAMS[key] && !seen[key]) {
        seen[key] = 1;
        logCols.push(key);
      }
    }
    if (!seen['vacuum'] && (!supportedPids || (supportedPids['0B'] && supportedPids['33']))) {
      seen['vacuum'] = 1; logCols.push('vacuum');
    }
    if (!seen['afr'] && (!supportedPids || (supportedPids['44'] && supportedPids['52']))) {
      seen['afr'] = 1; logCols.push('afr');
    }
  }
  var hdr = ['esp_ms', 'client_ms', 'elapsed_s', 'can_seq', 'mode', 'rpm', 'speed_real_kmh', 'speed_obd_kmh', 'gear', 'accel_g', 'trip_km'];
  for (var c = 0; c < logCols.length; c++) hdr.push(logCols[c]);
  logRows = [hdr.join(',')];
  logStartMs = Date.now();
  logStartEspMs = null;
  lastLoggedCanSeq = -1;
  logActive = true;
  sendActivePids();
  btnLog.className = 'topBtn rec';
  btnLog.innerHTML = 'REC 00:00';
}

function stopLog() {
  if (!logActive) return;
  logActive = false;
  sendActivePids();
  btnLog.className = 'topBtn';
  updateLogBtnLabel();

  var d = new Date(logStartMs || Date.now());
  var prefix = fullLogMode ? 'polo_full_' : 'polo_tela_';
  var fname = prefix + d.getFullYear() + pad2(d.getMonth() + 1) + pad2(d.getDate()) +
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
  if (liveMode && D.canSeq !== undefined) {
    if (D.canSeq === lastLoggedCanSeq) return;
    lastLoggedCanSeq = D.canSeq;
  }
  var now = Date.now();
  var espMs = (liveMode && D.espMs !== undefined) ? D.espMs : now;
  if (liveMode && D.espMs !== undefined) {
    if (logStartEspMs === null) logStartEspMs = D.espMs;
  }
  var elapsed = (liveMode && logStartEspMs !== null)
    ? ((D.espMs - logStartEspMs) / 1000).toFixed(3)
    : ((now - logStartMs) / 1000).toFixed(3);
  var spdReal = (D.speedReal !== undefined) ? D.speedReal : (D.speed || 0);
  var row = [
    espMs,
    now,
    elapsed,
    (liveMode && D.canSeq !== undefined) ? D.canSeq : 0,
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
var editMode = false, diagActive = false, perfActive = false, ctrlActive = false;
var editPanel = document.getElementById('editPanel'),
    editOpts = document.getElementById('editOpts'),
    editTitle = document.getElementById('editTitle'),
    editTarget = null;
var diagPanel = document.getElementById('diagPanel'),
    diagOut = document.getElementById('diagOut');
var perfPanel = document.getElementById('perfPanel');
var ctrlPanel = document.getElementById('ctrlPanel');
var btnEdit = document.getElementById('btnEdit'),
    btnDiag = document.getElementById('btnDiag'),
    btnPerf = document.getElementById('btnPerf'),
    btnCtrl = document.getElementById('btnCtrl');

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
  ctrlPanel.style.display = 'none';
  diagActive = false; perfActive = false; ctrlActive = false;
  btnDiag.className = 'topBtn';
  btnPerf.className = 'topBtn';
  btnCtrl.className = 'topBtn';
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

bind(btnCtrl, function() {
  var next = !ctrlActive;
  closeAllPanels();
  editMode = false; btnEdit.className = 'topBtn'; btnEdit.innerHTML = 'EDITAR';
  ctrlActive = next;
  btnCtrl.className = ctrlActive ? 'topBtn active' : 'topBtn';
  ctrlPanel.style.display = ctrlActive ? 'block' : 'none';
  if (ctrlActive) { renderCtrlGrid(); renderShowList(); }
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
bind(document.getElementById('ctrlClose'), function() { ctrlActive = false; btnCtrl.className = 'topBtn'; ctrlPanel.style.display = 'none'; });

// ============================================================
// 4b. CONTROLE DE SAIDAS (0x2F) & LIGHT SHOW
// ============================================================
var BCM_DIDS = [
  '0358','0940','0941','0942','0946','0948','094A','094B','094C','094D','094E','094F',
  '0950','0951','0953','0955','0957','095A','095B','095C','095D','0962','0963','0964',
  '0965','0966','0967','0968','0969','096B','096C','096F','0971','0972','0974','0976',
  '0977','097B','09A2','09AD','09AE','09FB','8015','80A5','80AE','80BD'
];
var BCM_ACTIVE_DIDS = [
  '0358','0940','0941','0942','0946','0948','094D','0950','0951','0953','0957','095A',
  '095C','095D','0965','0966','0967','0969','0971','0972','0976','097B','09AD','09AE',
  '09FB','8015','80A5'
];
var CLUSTER_DIDS = ['0144','0147','0148','024B','024C','024D','0348'];
var ctrlCurTx = '70E', ctrlSelDid = '0940', bcmOnlyActive = true;
var ctrlStatusEl = document.getElementById('ctrlStatus');
var ctrlDidGrid = document.getElementById('ctrlDidGrid');
var ctrlShowListEl = document.getElementById('ctrlShowList');

function loadJsonLS(key, defVal) {
  try {
    var r = window.localStorage.getItem(key);
    if (r) return JSON.parse(r);
  } catch (e) {}
  return defVal;
}
var ioMap = loadJsonLS('candash_io_map_v1', {});
var IO_MAP_SEEDS = {
  '70E:0940': { name:'LED Pisca Alerta', pay:'64 00 00 00' },
  '70E:0942': { name:'Porta Malas',      pay:'64' },
  '70E:0946': { pay:'00 64 00 00' },
  '70E:0948': { name:'Setas (00=Esq/01=Dir/02=Ambas)', pay:'01 00 00 00' },
  '70E:094D': { name:'Luz Freio',        pay:'64 00' },
  '70E:0957': { name:'Luz Interna',      pay:'64 00 00 00' },
  '70E:095C': { name:'Desembacador Traseiro', pay:'64 00 00 00' },
  '70E:0965': { name:'Limpador Frente (01 01)', pay:'01 01 00 00' },
  '70E:0966': { name:'Buzina',           pay:'64' },
  '70E:0967': { name:'Limpador Frente (5 modos)', pay:'01 00 00 00' },
  '70E:0969': { name:'Luz Botoes Int',   pay:'00 00 00 00' },
  '70E:0971': { pay:'64' },
  '70E:0976': { name:'LED Trava Portas', pay:'00 00 00 00' },
  '70E:09FB': { pay:'64 00' },
  '70E:8015': { name:'LED Alarme',       pay:'00 00 00 00' },
  '714:0148': { name:'[CUIDADO] Reseta Painel' },
  '714:024B': { name:'[CUIDADO] Reinicia Painel' },
  '714:024C': { name:'[CUIDADO] Desliga Painel' },
  '714:024D': { name:'[CUIDADO] Desliga Painel' }
};
var ioMapDirty = false;
var DANGEROUS_CLUSTER_KEYS = { '714:0148':1, '714:024B':1, '714:024C':1, '714:024D':1 };
for (var mk in ioMap) if (ioMap.hasOwnProperty(mk)) {
  if (!ioMap[mk].name && ioMap[mk].pay === '00 00 00 00') {
    delete ioMap[mk].pay;
    ioMapDirty = true;
  }
  if (DANGEROUS_CLUSTER_KEYS[mk] && ioMap[mk].pay === 'FF FF FF FF') {
    delete ioMap[mk].pay;
    ioMapDirty = true;
  }
}
if (ioMap['70E:0957'] && ioMap['70E:0957'].pay === '00 00 00 00') {
  ioMap['70E:0957'].pay = '64 00 00 00';
  ioMapDirty = true;
}
if (ioMap['70E:095C'] && (ioMap['70E:095C'].name === 'Rele (barulho)' || ioMap['70E:095C'].name === 'Um rel\u00e9 faz barulho')) {
  ioMap['70E:095C'].name = 'Desembacador Traseiro';
  ioMapDirty = true;
}
for (var sk in IO_MAP_SEEDS) if (IO_MAP_SEEDS.hasOwnProperty(sk)) {
  if (!ioMap[sk]) {
    ioMap[sk] = IO_MAP_SEEDS[sk];
    ioMapDirty = true;
  } else {
    if (!ioMap[sk].name && IO_MAP_SEEDS[sk].name) { ioMap[sk].name = IO_MAP_SEEDS[sk].name; ioMapDirty = true; }
    if (!ioMap[sk].pay && IO_MAP_SEEDS[sk].pay) { ioMap[sk].pay = IO_MAP_SEEDS[sk].pay; ioMapDirty = true; }
  }
}
var ioShowItems = loadJsonLS('candash_io_show_v1', []);
function saveIoMap() { try { window.localStorage.setItem('candash_io_map_v1', JSON.stringify(ioMap)); } catch (e) {} }
if (ioMapDirty) saveIoMap();
function saveIoShow() { try { window.localStorage.setItem('candash_io_show_v1', JSON.stringify(ioShowItems)); } catch (e) {} }

function updateSelInfo() {
  var k = ctrlCurTx + ':' + ctrlSelDid;
  var info = ioMap[k] || {};
  document.getElementById('ctrlSelInfo').innerHTML = 'Selecionado: 0x' + ctrlCurTx + ' [' + ctrlSelDid + ']';
  document.getElementById('ctrlNameIn').value = info.name || '';
}

function pulseDid(tx, did) {
  if (!liveMode || !ws || ws.readyState !== 1) {
    ctrlStatusEl.style.color = '#ff7b7b';
    ctrlStatusEl.innerHTML = 'ESP32 desconectado (conecte no Wi-Fi Polo_Telemetry).';
    return;
  }
  var pay = document.getElementById('ctrlPaySel').value || 'AUTO';
  var ms = parseInt(document.getElementById('ctrlDurSel').value || '2000', 10);
  if (pay === 'CUSTOM') {
    pay = (document.getElementById('ctrlPayCustom').value || '').replace(/^\s+|\s+$/g, '').toUpperCase();
    if (!pay) {
      ctrlStatusEl.style.color = '#ff9a1f';
      ctrlStatusEl.innerHTML = 'Digite os bytes hex no campo Custom HEX (ex: 64 00 00).';
      return;
    }
  } else if (pay === 'AUTO') {
    var info = ioMap[tx + ':' + did];
    if (info && info.name && info.pay) pay = info.pay;
  }
  ctrlStatusEl.style.color = '#1fb6ff';
  ctrlStatusEl.innerHTML = 'Pulsando 0x' + tx + ' [' + did + '] (pay=' + pay + ')...';
  sendCmd({cmd:'ioPulse', tx:tx, did:did, pay:pay, ms:ms});
}

function renderCtrlGrid() {
  var list = (ctrlCurTx === '714') ? CLUSTER_DIDS : (bcmOnlyActive ? BCM_ACTIVE_DIDS : BCM_DIDS);
  ctrlDidGrid.innerHTML = '';
  for (var i = 0; i < list.length; i++) {
    (function(did) {
      var k = ctrlCurTx + ':' + did;
      var info = ioMap[k] || {};
      var d = document.createElement('div');
      d.className = 'didCard' + (did === ctrlSelDid ? ' sel' : '') + (info.name ? ' mapped' : '');
      var sub = info.name ? info.name : (info.pay ? ('pay: ' + info.pay) : '--');
      d.innerHTML = '<strong>' + did + '</strong><br><small style="color:' + (info.name ? '#2ad17a' : '#8fd') + ';">' + sub + '</small>';
      d.addEventListener('click', function() {
        ctrlSelDid = did;
        updateSelInfo();
        renderCtrlGrid();
        pulseDid(ctrlCurTx, did);
      }, false);
      ctrlDidGrid.appendChild(d);
    })(list[i]);
  }
  updateSelInfo();
}

function renderShowList() {
  ctrlShowListEl.innerHTML = '';
  if (!ioShowItems.length) {
    ctrlShowListEl.innerHTML = '<div style="color:#888;font-size:12px;padding:8px;">Lista vazia. Na aba MAPEAR SAIDAS, toque nos DIDs e clique em + ADD AO SHOW.</div>';
    return;
  }
  for (var i = 0; i < ioShowItems.length; i++) {
    (function(idx) {
      var it = ioShowItems[idx];
      var info = ioMap[it.tx + ':' + it.did] || {};
      var row = document.createElement('div');
      row.className = 'showRow';
      var lbl = (idx + 1) + '. 0x' + it.tx + ' [' + it.did + '] ' + (it.name || info.name || '(sem nome)') + ' (pay:' + (it.pay || info.pay || 'AUTO') + ')';
      var txt = document.createElement('span');
      txt.innerHTML = lbl;
      row.appendChild(txt);

      var bRem = document.createElement('span');
      bRem.className = 'udsGo';
      bRem.style.cssFloat = 'right';
      bRem.style.background = '#3a1414';
      bRem.style.borderColor = '#842';
      bRem.innerHTML = 'X';
      bRem.addEventListener('click', function() {
        ioShowItems.splice(idx, 1);
        saveIoShow();
        renderShowList();
      }, false);
      row.appendChild(bRem);

      if (idx > 0) {
        var bUp = document.createElement('span');
        bUp.className = 'udsGo';
        bUp.style.cssFloat = 'right';
        bUp.innerHTML = 'SUBIR';
        bUp.addEventListener('click', function() {
          var tmp = ioShowItems[idx - 1];
          ioShowItems[idx - 1] = ioShowItems[idx];
          ioShowItems[idx] = tmp;
          saveIoShow();
          renderShowList();
        }, false);
        row.appendChild(bUp);
      }
      ctrlShowListEl.appendChild(row);
    })(i);
  }
}

bind(document.getElementById('tabCtrlMap'), function() {
  document.getElementById('tabCtrlMap').className = 'ctrlTab active';
  document.getElementById('tabCtrlShow').className = 'ctrlTab';
  document.getElementById('ctrlMapView').style.display = 'block';
  document.getElementById('ctrlShowView').style.display = 'none';
});
bind(document.getElementById('tabCtrlShow'), function() {
  document.getElementById('tabCtrlShow').className = 'ctrlTab active';
  document.getElementById('tabCtrlMap').className = 'ctrlTab';
  document.getElementById('ctrlShowView').style.display = 'block';
  document.getElementById('ctrlMapView').style.display = 'none';
  renderShowList();
});
bind(document.getElementById('btnModBcm'), function() {
  ctrlCurTx = '70E'; ctrlSelDid = '0940';
  document.getElementById('btnModBcm').className = 'udsGo active';
  document.getElementById('btnModCluster').className = 'udsGo';
  renderCtrlGrid();
});
bind(document.getElementById('btnModCluster'), function() {
  ctrlCurTx = '714'; ctrlSelDid = '0144';
  document.getElementById('btnModCluster').className = 'udsGo active';
  document.getElementById('btnModBcm').className = 'udsGo';
  renderCtrlGrid();
});
bind(document.getElementById('btnBcmFilter'), function() {
  bcmOnlyActive = !bcmOnlyActive;
  ctrlCurTx = '70E';
  document.getElementById('btnModBcm').className = 'udsGo active';
  document.getElementById('btnModCluster').className = 'udsGo';
  var bf = document.getElementById('btnBcmFilter');
  bf.innerHTML = bcmOnlyActive ? 'SO ATIVOS (27)' : 'TODOS BCM (46)';
  bf.className = bcmOnlyActive ? 'udsGo active' : 'udsGo';
  renderCtrlGrid();
});
document.getElementById('ctrlPaySel').addEventListener('change', function() {
  document.getElementById('ctrlPayCustom').style.display = (this.value === 'CUSTOM') ? 'inline-block' : 'none';
}, false);
bind(document.getElementById('btnProbe27'), function() {
  if (!liveMode || !ws || ws.readyState !== 1) {
    ctrlStatusEl.style.color = '#ff7b7b';
    ctrlStatusEl.innerHTML = 'ESP32 desconectado (conecte no Wi-Fi Polo_Telemetry).';
    return;
  }
  ctrlStatusEl.style.color = '#1fb6ff';
  ctrlStatusEl.innerHTML = 'Consultando RequestSeed 0x27 e ODX do BCM 0x70E (100% passivo)...';
  sendCmd({ cmd:'probe27' });
});
document.getElementById('ctrlQuickTag').addEventListener('change', function() {
  if (this.value) {
    document.getElementById('ctrlNameIn').value = this.value;
    this.value = '';
  }
}, false);
bind(document.getElementById('btnSaveTag'), function() {
  var k = ctrlCurTx + ':' + ctrlSelDid;
  if (!ioMap[k]) ioMap[k] = {};
  ioMap[k].name = (document.getElementById('ctrlNameIn').value || '').replace(/^\s+|\s+$/g, '');
  saveIoMap();
  renderCtrlGrid();
  renderShowList();
});
bind(document.getElementById('btnAddShow'), function() {
  if (ioShowItems.length >= 16) {
    ctrlStatusEl.style.color = '#ff9a1f';
    ctrlStatusEl.innerHTML = 'Limite maximo de 16 itens no Show.';
    return;
  }
  var k = ctrlCurTx + ':' + ctrlSelDid;
  var info = ioMap[k] || {};
  var selPay = document.getElementById('ctrlPaySel').value || 'AUTO';
  var chosenPay = selPay;
  if (selPay === 'CUSTOM') {
    chosenPay = (document.getElementById('ctrlPayCustom').value || '').replace(/^\s+|\s+$/g, '').toUpperCase();
    if (!chosenPay) {
      ctrlStatusEl.style.color = '#ff9a1f';
      ctrlStatusEl.innerHTML = 'Digite os bytes hex no campo Custom HEX antes de adicionar ao Show.';
      return;
    }
  } else if (selPay === 'AUTO') {
    chosenPay = info.pay || 'AUTO';
  }
  var chosenName = (document.getElementById('ctrlNameIn').value || '').replace(/^\s+|\s+$/g, '') || info.name || '';
  ioShowItems.push({ tx:ctrlCurTx, did:ctrlSelDid, pay:chosenPay, name:chosenName });
  saveIoShow();
  ctrlStatusEl.style.color = '#2ad17a';
  ctrlStatusEl.innerHTML = 'Adicionado 0x' + ctrlCurTx + ' [' + ctrlSelDid + '] (pay:' + chosenPay + ') ao Show (' + ioShowItems.length + ' itens).';
});
bind(document.getElementById('btnExportMap'), function() {
  var lines = ['=== MAPA 0x2F DESCOBERTO ==='];
  for (var k in ioMap) if (ioMap.hasOwnProperty(k)) {
    var it = ioMap[k];
    if (it.name || it.pay) {
      lines.push(k + ' | nome=' + (it.name || '-') + ' | pay=' + (it.pay || 'AUTO'));
    }
  }
  if (ioShowItems.length) {
    lines.push('', '=== SHOW CONFIGURADO ===');
    for (var s = 0; s < ioShowItems.length; s++) {
      var si = ioShowItems[s];
      var inf = ioMap[si.tx + ':' + si.did] || {};
      lines.push((s + 1) + '. ' + si.tx + ':' + si.did + ' (' + (si.name || inf.name || '-') + ') pay=' + (si.pay || inf.pay || 'AUTO'));
    }
  }
  closeAllPanels();
  logInfo.innerHTML = 'Mapa de saidas 0x2F (copie ou selecione tudo abaixo):';
  logText.value = lines.join('\n');
  logPanel.style.display = 'block';
});
bind(document.getElementById('btnShowClear'), function() {
  ioShowItems = [];
  saveIoShow();
  renderShowList();
});
bind(document.getElementById('btnShowPreset'), function() {
  ioShowItems = [
    { tx:'70E', did:'0948', pay:'01 00 00 00', name:'Seta Esquerda (F+T)' },
    { tx:'70E', did:'0948', pay:'01 01 00 00', name:'Seta Direita (F+T)' },
    { tx:'70E', did:'094D', pay:'64 00',       name:'Luz Freio' },
    { tx:'70E', did:'0957', pay:'64 00 00 00', name:'Luz Interna' }
  ];
  saveIoShow();
  renderShowList();
  ctrlStatusEl.style.color = '#2ad17a';
  ctrlStatusEl.innerHTML = 'Preset carregado (Setas Esq+Dir, Freio e Luz Interna continua). Teste SEQUENCIAL, ALTERNADO ou STROBO DUPLO!';
});
bind(document.getElementById('btnShowPresetFull'), function() {
  ioShowItems = [
    { tx:'70E', did:'0948', pay:'01 00 00 00', name:'Seta Esquerda (F+T)' },
    { tx:'70E', did:'0948', pay:'01 01 00 00', name:'Seta Direita (F+T)' },
    { tx:'70E', did:'0948', pay:'01 02 00 00', name:'Pisca-Alerta (Ambas)' },
    { tx:'70E', did:'094D', pay:'64 00',       name:'Luz Freio' },
    { tx:'70E', did:'0957', pay:'64 00 00 00', name:'Luz Interna' },
    { tx:'70E', did:'0940', pay:'64 00 00 00', name:'LED Pisca Alerta' }
  ];
  saveIoShow();
  renderShowList();
  ctrlStatusEl.style.color = '#2ad17a';
  ctrlStatusEl.innerHTML = 'Show Completo carregado (Setas Esq/Dir/Alerta, Freio, Luz Interna e LED).';
});
bind(document.getElementById('btnShowHunt'), function() {
  ioShowItems = [
    { tx:'70E', did:'0941', pay:'64 00 00 00', name:'0941 B0=64' },
    { tx:'70E', did:'0941', pay:'FF FF FF FF', name:'0941 FFx4' },
    { tx:'70E', did:'095A', pay:'64 00 00 00', name:'095A B0=64' },
    { tx:'70E', did:'095A', pay:'FF FF FF FF', name:'095A FFx4' },
    { tx:'70E', did:'095D', pay:'64 00 00 00', name:'095D B0=64' },
    { tx:'70E', did:'095D', pay:'FF FF FF FF', name:'095D FFx4' },
    { tx:'70E', did:'097B', pay:'64 00 00 00', name:'097B B0=64' },
    { tx:'70E', did:'097B', pay:'FF FF FF FF', name:'097B FFx4' },
    { tx:'70E', did:'09AD', pay:'64 00 00 00', name:'09AD B0=64' },
    { tx:'70E', did:'09AE', pay:'64 00 00 00', name:'09AE B0=64' },
    { tx:'70E', did:'0358', pay:'64 00 00 00', name:'0358 B0=64' },
    { tx:'70E', did:'0971', pay:'64',          name:'0971 1B=64' },
    { tx:'70E', did:'0950', pay:'64 02 00 00', name:'0950 64+B1=02' },
    { tx:'70E', did:'0951', pay:'64 02 00 00', name:'0951 64+B1=02' },
    { tx:'70E', did:'0953', pay:'64 02 00 00', name:'0953 64+B1=02' },
    { tx:'70E', did:'80A5', pay:'64 02 00 64', name:'80A5 64+B1=02+B3=64' }
  ];
  document.getElementById('showPatSel').value = '0';
  document.getElementById('showSpeedSel').value = '1500';
  saveIoShow();
  renderShowList();
  ctrlStatusEl.style.color = '#fd9';
  ctrlStatusEl.innerHTML = 'CACAR FAROIS #2 pronta (SEM limpadores, SEQUENCIAL 1.5s)! Olhe frente e traseira do carro.';
});
bind(document.getElementById('btnShowStart'), function() {
  if (!liveMode || !ws || ws.readyState !== 1) {
    ctrlStatusEl.style.color = '#ff7b7b';
    ctrlStatusEl.innerHTML = 'ESP32 desconectado.';
    return;
  }
  if (!ioShowItems.length) {
    ctrlStatusEl.style.color = '#ff9a1f';
    ctrlStatusEl.innerHTML = 'Adicione saidas ao Show antes de iniciar.';
    return;
  }
  var payloadItems = [];
  for (var i = 0; i < ioShowItems.length; i++) {
    var si = ioShowItems[i];
    var inf = ioMap[si.tx + ':' + si.did] || {};
    payloadItems.push({ tx:si.tx, did:si.did, pay:(si.pay || inf.pay || 'AUTO') });
  }
  var pat = parseInt(document.getElementById('showPatSel').value || '0', 10);
  var stp = parseInt(document.getElementById('showSpeedSel').value || '250', 10);
  sendCmd({ cmd:'ioShow', pattern:pat, stepMs:stp, items:payloadItems });
});
function sendIoStopAll() { sendCmd({ cmd:'ioStop' }); }
bind(document.getElementById('btnIoStopAll'), sendIoStopAll);
bind(document.getElementById('btnShowStop'), sendIoStopAll);

// ============================================================
// 5. DIAGNOSTICO REAL E CRONOMETRO
// ============================================================
var clearArmed = false, recResetArmed = false, periodicTimer = null;
var dbgActive = false, dbgLines = [], fullScanHits = [];
var btnDbgConsole = document.getElementById('btnDbgConsole');

function setDbgMode(on) {
  dbgActive = !!on;
  btnDbgConsole.className = dbgActive ? 'udsGo active' : 'udsGo';
  sendCmd({cmd:'dbg', enable:dbgActive});
}

function requireLive(msg) {
  if (dbgActive) setDbgMode(false);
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
  var tx  = (document.getElementById('udsTxIn').value || '70E').replace(/[^0-9a-fA-F]/g, '');
  var did = (document.getElementById('udsDidIn').value || '2200').replace(/[^0-9a-fA-F]/g, '');
  if (requireLive('Consultando UDS 0x22 TX 0x' + tx.toUpperCase() + ' DID 0x' + did.toUpperCase() + '...')) {
    sendCmd({cmd:'udsRead', tx:tx, did:did});
  }
});
function startFullScanUI(mode) {
  clearArmed = false;
  var tx = (document.getElementById('udsTxIn').value || '70E').replace(/[^0-9a-fA-F]/g, '').toUpperCase();
  var st = (document.getElementById('udsDidIn').value || '0000').replace(/[^0-9a-fA-F]/g, '').toUpperCase();
  var en = (document.getElementById('udsEndIn').value || 'FFFF').replace(/[^0-9a-fA-F]/g, '').toUpperCase();
  if (tx === '715') {
    diagOut.innerHTML = 'Modulo Airbag (0x715) bloqueado por seguranca.';
    return;
  }
  fullScanHits = [];
  if (requireLive('Iniciando scan 0x' + mode + ' TX 0x' + tx + ' [' + st + '..' + en + ']...')) {
    sendCmd({cmd:'fullScan', mode:mode, tx:tx, start:st, end:en});
  }
}
bind(document.getElementById('diagUdsRange'), function() { startFullScanUI('22'); });
bind(document.getElementById('diagUds2fRange'), function() { startFullScanUI('2F'); });
bind(document.getElementById('diagUds31Range'), function() { startFullScanUI('31'); });
bind(document.getElementById('diagScanStop'), function() {
  if (liveMode && ws && ws.readyState === 1) sendCmd({cmd:'stopScan'});
});
document.getElementById('udsPreset').addEventListener('change', function() {
  var v = this.value;
  if (!v) return;
  var parts = v.split(',');
  if (parts.length === 3) {
    document.getElementById('udsTxIn').value  = parts[0];
    document.getElementById('udsDidIn').value = parts[1];
    document.getElementById('udsEndIn').value = parts[2];
  }
}, false);
bind(btnDbgConsole, function() {
  if (!liveMode || !ws || ws.readyState !== 1) {
    diagOut.innerHTML = 'ESP32 desconectado (modo simulacao). Conecte no Wi-Fi Polo_Telemetry.';
    return;
  }
  setDbgMode(!dbgActive);
  if (dbgActive) diagOut.innerHTML = 'Carregando console de debug...';
});
bind(document.getElementById('btnOtaLink'), function() {
  window.location.href = '/update';
});
bind(document.getElementById('diagMultiPid'), function() {
  clearArmed = false;
  if (requireLive('Testando Multi-PID OBD-II Modo 01 (2, 3 e 6 PIDs)...')) sendCmd({cmd:'testMultiPid'});
});
bind(document.getElementById('diagProbeCtrl'), function() {
  clearArmed = false;
  if (requireLive('Sondando BCM (0x70E) e Painel (0x714) para UDS 0x2F (somente leitura/retorno)...')) sendCmd({cmd:'probeControl'});
});
bind(document.getElementById('diagCopy'), function() {
  var txt = diagOut.innerText || diagOut.textContent || '';
  closeAllPanels();
  logInfo.innerHTML = 'Saida do diagnostico (copie ou selecione tudo abaixo):';
  logText.value = txt;
  logPanel.style.display = 'block';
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

var fullLogChk = document.getElementById('fullLogChk');
fullLogChk.checked = fullLogMode;
fullLogChk.addEventListener('change', function() {
  fullLogMode = !!fullLogChk.checked;
  saveFullLogPref(fullLogMode);
  updateLogBtnLabel();
  if (logActive) sendActivePids();
}, false);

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
