#pragma once

#include <pgmspace.h>

namespace app {

inline constexpr char kWebPage[] PROGMEM = R"HTML(

<!doctype html>
<html>
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width,initial-scale=1">
  <title>ESP32-S3 &#26412;&#22320;&#25511;&#21046;&#38754;&#26495;</title>
  <style>
    :root{
      --bg-deep:#07131f;
      --bg-mid:#102436;
      --paper:#fff7ee;
      --panel:#f4ecdf;
      --ink:#12253c;
      --muted:#6a7788;
      --line:rgba(18,37,60,.10);
      --accent-blue:#1f5f8c;
      --accent-teal:#2f8f83;
      --accent-amber:#d68632;
      --accent-red:#b94b3c;
      --shadow:0 18px 40px rgba(5,14,24,.20);
    }
    *{box-sizing:border-box}
    body{
      margin:0;
      min-height:100vh;
      padding:24px;
      color:var(--ink);
      font-family:"Avenir Next","PingFang SC","Microsoft YaHei","Segoe UI",sans-serif;
      background:
        radial-gradient(circle at top left, rgba(214,134,50,.18), transparent 28%),
        radial-gradient(circle at top right, rgba(47,143,131,.16), transparent 30%),
        linear-gradient(155deg,var(--bg-deep) 0%, var(--bg-mid) 52%, #183c59 100%);
    }
    body::before{
      content:"";
      position:fixed;
      inset:0;
      pointer-events:none;
      background:
        linear-gradient(rgba(255,255,255,.03) 1px, transparent 1px),
        linear-gradient(90deg, rgba(255,255,255,.03) 1px, transparent 1px);
      background-size:24px 24px;
      mask-image:linear-gradient(to bottom, rgba(0,0,0,.9), rgba(0,0,0,.25));
    }
    .wrap{
      position:relative;
      z-index:1;
      max-width:1460px;
      margin:0 auto;
      display:grid;
      grid-template-columns:repeat(12,minmax(0,1fr));
      gap:20px;
      align-items:start;
    }
    .masthead{
      grid-column:1 / -1;
      display:grid;
      grid-template-columns:minmax(0,1fr) minmax(220px,300px);
      gap:18px;
      align-items:start;
    }
    .masthead-copy{min-width:0}
    .mobile-tabs{display:none}
    .mobile-tabs button{
      width:100%;
      min-height:44px;
      padding:10px 12px;
      border-radius:14px;
      font-size:13px;
      box-shadow:none;
      background:rgba(255,249,240,.70);
      color:var(--ink);
      border:1px solid rgba(255,255,255,.26);
    }
    .mobile-tabs button.active{
      background:linear-gradient(135deg,var(--accent-blue),#2e7fb6);
      color:#fff;
      box-shadow:0 8px 18px rgba(17,51,82,.18);
    }
    .eyebrow{
      display:inline-block;
      margin-bottom:10px;
      padding:6px 10px;
      border-radius:999px;
      background:rgba(255,247,238,.14);
      border:1px solid rgba(255,255,255,.16);
      color:#ffd4ab;
      font-size:11px;
      letter-spacing:.16em;
      text-transform:uppercase;
    }
    h1,h2{margin:0}
    h1{
      font-family:"Georgia","Noto Serif SC","Songti SC",serif;
      font-size:clamp(28px,4vw,46px);
      line-height:1.02;
      letter-spacing:.02em;
      color:#fff5e8;
    }
    .subhead{
      margin:10px 0 0;
      max-width:700px;
      color:rgba(244,247,251,.78);
      font-size:14px;
      line-height:1.6;
    }
    .status{
      min-width:0;
      width:100%;
      max-width:340px;
      justify-self:end;
      padding:14px 16px;
      border-radius:20px;
      border:1px solid rgba(255,255,255,.18);
      background:rgba(255,249,240,.92);
      box-shadow:var(--shadow);
      font-size:14px;
      line-height:1.5;
    }
    .card{
      position:relative;
      overflow:hidden;
      grid-column:span 4;
      padding:18px;
      border-radius:24px;
      background:linear-gradient(180deg, rgba(255,249,240,.98), rgba(243,235,223,.98));
      border:1px solid var(--line);
      box-shadow:var(--shadow);
      backdrop-filter:blur(6px);
    }
    .card::after{
      content:"";
      position:absolute;
      inset:0;
      border-radius:inherit;
      border:1px solid rgba(255,255,255,.45);
      pointer-events:none;
    }
    .card::before{
      content:"";
      position:absolute;
      left:18px;
      right:18px;
      top:0;
      height:5px;
      border-radius:0 0 12px 12px;
      background:linear-gradient(90deg,var(--accent-amber),var(--accent-teal));
      opacity:.85;
    }
    .hero-card{grid-column:span 4;background:linear-gradient(135deg,rgba(255,248,238,.98),rgba(246,232,208,.96))}
    .system-card{grid-column:span 4}
    .alarm-card{grid-column:span 4;background:linear-gradient(180deg,rgba(255,246,241,.98),rgba(246,226,219,.98))}
    .weather-card{
      grid-column:span 4;
      background:
        radial-gradient(circle at top right, rgba(214,134,50,.18), transparent 34%),
        linear-gradient(180deg,rgba(255,248,238,.98),rgba(245,236,220,.98));
    }
    .city-card{grid-column:span 4}
    .settings-card{grid-column:1 / -1}
    .device-card{grid-column:span 4}
    .control-card{grid-column:span 4;background:linear-gradient(180deg,rgba(242,248,251,.98),rgba(228,239,245,.98))}
    .saved-card{grid-column:span 4}
    .scan-card{grid-column:span 4}
    h2{
      margin-bottom:14px;
      font-size:18px;
      letter-spacing:.04em;
    }
    .grid{
      display:grid;
      grid-template-columns:repeat(auto-fit,minmax(155px,1fr));
      gap:14px;
    }
    .weather-head{
      display:flex;
      align-items:flex-start;
      justify-content:space-between;
      gap:16px;
      margin-bottom:14px;
    }
    .weather-main{
      margin-top:8px;
      font-size:clamp(22px,2.6vw,34px);
      font-weight:800;
      line-height:1.05;
      letter-spacing:.02em;
    }
    .weather-temp{
      font-size:clamp(34px,4vw,56px);
      font-weight:800;
      line-height:1;
      color:#9f5518;
      text-align:right;
      white-space:nowrap;
    }
    .weather-grid{
      display:grid;
      grid-template-columns:repeat(2,minmax(0,1fr));
      gap:12px;
    }
    .weather-grid > div,
    .link-grid > div{
      padding:14px;
      border-radius:18px;
      background:rgba(255,255,255,.50);
      border:1px solid rgba(18,37,60,.08);
    }
    .weather-meta{
      margin-top:12px;
      display:flex;
      flex-wrap:wrap;
      gap:10px;
      align-items:center;
      justify-content:space-between;
    }
    .link-grid{
      margin-top:12px;
      display:grid;
      grid-template-columns:repeat(2,minmax(0,1fr));
      gap:12px;
    }
    .link-grid .value{
      font-size:15px;
      word-break:break-all;
    }
    .summary-note{
      margin-top:12px;
      padding:12px 14px;
      border-radius:16px;
      background:rgba(255,255,255,.48);
      border:1px solid rgba(18,37,60,.08);
    }
    .card .grid > div{
      padding:14px;
      border-radius:18px;
      background:rgba(255,255,255,.50);
      border:1px solid rgba(18,37,60,.08);
    }
    .row{display:flex;gap:10px;flex-wrap:wrap}
    .control-card .row{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:12px}
    .city-card .row input{flex:1 1 280px}
    .city-card .row button{flex:0 0 auto}
    .weather-card .row button{background:linear-gradient(135deg,#a95f21,var(--accent-amber))}
    button{
      appearance:none;
      border:0;
      border-radius:16px;
      background:linear-gradient(135deg,var(--accent-blue),#2e7fb6);
      color:#fff;
      padding:12px 16px;
      font-size:14px;
      font-weight:700;
      letter-spacing:.02em;
      box-shadow:0 10px 22px rgba(17,51,82,.18);
      transition:transform .18s ease, box-shadow .18s ease, opacity .18s ease;
    }
    button:hover{transform:translateY(-1px);box-shadow:0 14px 26px rgba(17,51,82,.22)}
    button:active{transform:translateY(1px) scale(.99)}
    button:disabled{opacity:.62;transform:none;box-shadow:none}
    button.warn{background:linear-gradient(135deg,#993123,var(--accent-red))}
    button.secondary{background:linear-gradient(135deg,#5a6876,#7d8b99)}
    #btn1{background:linear-gradient(135deg,#1d6e66,#2f8f83)}
    #btn2{background:linear-gradient(135deg,#a95f21,var(--accent-amber))}
    #btn3{background:linear-gradient(135deg,#7e2d39,#bf5160)}
    .control-card button{
      min-height:60px;
      width:100%;
      touch-action:none;
      user-select:none;
      -webkit-user-select:none;
    }
    .control-card button.is-on{
      box-shadow:0 14px 28px rgba(17,51,82,.26), inset 0 0 0 1px rgba(255,255,255,.22);
      filter:saturate(1.08) brightness(1.02);
    }
    .control-card button.is-pressed{
      transform:translateY(1px) scale(.985);
      box-shadow:inset 0 5px 16px rgba(0,0,0,.18), 0 10px 20px rgba(17,51,82,.18);
    }
    input{
      width:100%;
      padding:12px 14px;
      border:1px solid rgba(18,37,60,.12);
      border-radius:16px;
      background:rgba(255,255,255,.82);
      color:var(--ink);
      font-size:14px;
      box-shadow:inset 0 1px 0 rgba(255,255,255,.7);
    }
    input:focus{
      outline:none;
      border-color:rgba(31,95,140,.42);
      box-shadow:0 0 0 4px rgba(47,143,131,.14);
    }
    .mono{font-family:"IBM Plex Mono","SFMono-Regular",Consolas,monospace}
    .muted{color:var(--muted);font-size:13px;line-height:1.55}
    .tag{
      display:inline-block;
      margin-left:8px;
      padding:4px 9px;
      border-radius:999px;
      background:rgba(47,143,131,.12);
      color:#176d60;
      font-size:11px;
      font-weight:700;
      letter-spacing:.06em;
    }
    .list{display:grid;gap:10px}
    .item{
      padding:14px;
      border:1px solid rgba(18,37,60,.10);
      border-radius:18px;
      background:rgba(255,255,255,.50);
    }
    .dialog-backdrop{
      position:fixed;
      inset:0;
      z-index:20;
      display:flex;
      align-items:center;
      justify-content:center;
      padding:20px;
      background:rgba(7,19,31,.54);
      backdrop-filter:blur(8px);
    }
    .dialog-backdrop.hidden{display:none}
    .dialog-card{
      width:min(100%, 420px);
      padding:20px;
      border-radius:24px;
      background:linear-gradient(180deg, rgba(255,249,240,.98), rgba(243,235,223,.98));
      border:1px solid rgba(255,255,255,.26);
      box-shadow:var(--shadow);
    }
    .dialog-card h2{margin-bottom:10px}
    .dialog-card .value{font-size:20px}
    .dialog-actions{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:12px;margin-top:14px}
    .label{
      font-size:11px;
      color:var(--muted);
      text-transform:uppercase;
      letter-spacing:.14em;
      font-weight:700;
    }
    .value{
      margin-top:6px;
      font-size:clamp(17px,2.2vw,26px);
      font-weight:700;
      line-height:1.15;
    }
    .alarm-active{color:var(--accent-red);font-weight:700}
    .alarm-ok{color:#1a775f;font-weight:700}
    @media (max-width:980px){
      body{padding:16px}
      .wrap{grid-template-columns:repeat(6,minmax(0,1fr))}
      .masthead{grid-template-columns:minmax(0,1fr) minmax(180px,240px);gap:14px}
      .hero-card,.weather-card,.settings-card,.scan-card{grid-column:span 6}
      .system-card,.alarm-card,.city-card,.saved-card,.device-card,.control-card{grid-column:span 3}
    }
    @media (max-width:720px){
      .wrap{gap:14px}
      .card{padding:16px;border-radius:20px}
      .masthead{grid-template-columns:minmax(0,1fr) minmax(160px,220px);gap:12px}
      .subhead{display:none}
      .mobile-tabs{
        display:grid;
        grid-column:1 / -1;
        grid-template-columns:repeat(4,minmax(0,1fr));
        gap:10px;
      }
      .control-card .row{grid-template-columns:repeat(3,minmax(0,1fr))}
      .grid{grid-template-columns:1fr 1fr}
      .card{grid-column:1 / -1}
      body.mobile-device .card[data-section],
      body.mobile-network .card[data-section],
      body.mobile-settings .card[data-section]{display:none}
      body.mobile-device .card[data-section="device"],
      body.mobile-network .card[data-section="network"],
      body.mobile-settings .card[data-section="settings"]{display:block}
    }
    @media (max-width:520px){
      .grid{grid-template-columns:1fr}
      .weather-head,
      .weather-meta{flex-direction:column;align-items:flex-start}
      .weather-temp{text-align:left}
      .weather-grid,
      .link-grid{grid-template-columns:1fr}
      .masthead{grid-template-columns:minmax(0,1fr) minmax(146px,186px);gap:10px}
      .status{padding:12px;font-size:12px;line-height:1.35}
      .mobile-tabs{grid-template-columns:repeat(2,minmax(0,1fr))}
      .control-card .row{grid-template-columns:repeat(3,minmax(0,1fr))}
      h1{font-size:clamp(21px,7vw,28px)}
    }
  </style>
</head>
<body>
  <div class="wrap">
    <div class="masthead">
      <div class="masthead-copy">
        <div class="eyebrow">Lab Console</div>
        <h1>ESP32-S3 &#26412;&#22320;&#25511;&#21046;&#38754;&#26495;</h1>
        <p class="subhead">&#35774;&#22791;&#25511;&#21046;&#12289;&#23616;&#22495;&#32593;&#32476;&#12289;&#22825;&#27668;&#19982;&#35774;&#22791;&#25968;&#25454;&#22312;&#19968;&#20010;&#39029;&#38754;&#37324;&#21516;&#27493;&#23637;&#31034;&#12290;</p>
      </div>
      <div id="status" class="status muted">&#21152;&#36733;&#20013;...</div>
    </div>

    <div class="mobile-tabs">
      <button id="tabOverview" onclick="setMobileSection('overview')">&#24635;&#35272;</button>
      <button id="tabDevice" onclick="setMobileSection('device')">&#35774;&#22791;</button>
      <button id="tabNetwork" onclick="setMobileSection('network')">&#32593;&#32476;</button>
      <button id="tabSettings" onclick="setMobileSection('settings')">&#35774;&#32622;</button>
    </div>

    <div class="card hero-card" data-section="overview">
      <h2>&#24635;&#35272;</h2>
      <div class="grid">
        <div><div class="label">&#22478;&#24066;</div><div id="city" class="value">-</div></div>
        <div><div class="label">&#24403;&#21069;&#26102;&#38388;</div><div id="now" class="value mono">-</div></div>
        <div><div class="label">WiFi</div><div id="wifi" class="value">-</div></div>
        <div><div class="label">IP</div><div id="ip" class="value mono">-</div></div>
      </div>
      <div id="heroSummary" class="summary-note muted">&#31561;&#24453;&#35774;&#22791;&#29366;&#24577;&#21516;&#27493;</div>
    </div>

    <div class="card weather-card" data-section="overview">
      <h2>&#22825;&#27668;&#24635;&#35272;</h2>
      <div class="weather-head">
        <div>
          <div class="label">&#24403;&#21069;&#22825;&#27668;</div>
          <div id="weatherText" class="weather-main">-</div>
          <div id="weatherCity" class="muted" style="margin-top:8px">-</div>
        </div>
        <div id="temp" class="weather-temp">-</div>
      </div>
      <div class="weather-grid">
        <div><div class="label">&#31359;&#34915;</div><div id="dress" class="value">-</div></div>
        <div><div class="label">&#32043;&#22806;&#32447;</div><div id="uv" class="value">-</div></div>
        <div><div class="label">&#24863;&#20882;</div><div id="flu" class="value">-</div></div>
        <div><div class="label">&#26356;&#26032;&#29366;&#24577;</div><div id="weatherState" class="value">-</div></div>
      </div>
      <div class="weather-meta">
        <div class="muted" id="weatherTime">-</div>
        <button onclick="refreshWeather()">&#21047;&#26032;&#22825;&#27668;</button>
      </div>
    </div>

    <div class="card system-card" data-section="overview">
      <h2>&#31995;&#32479;&#29366;&#24577;</h2>
      <div class="grid">
        <div><div class="label">&#21327;&#35758;&#29256;&#26412;</div><div id="protoVer" class="value mono">-</div></div>
        <div><div class="label">&#36816;&#34892;&#26102;&#38271;</div><div id="uptime" class="value mono">-</div></div>
        <div><div class="label">&#21097;&#20313;&#20869;&#23384;</div><div id="heap" class="value mono">-</div></div>
        <div><div class="label">WiFi RSSI</div><div id="rssi" class="value mono">-</div></div>
        <div><div class="label">&#25512;&#36865;&#29366;&#24577;</div><div id="pushState" class="value">-</div></div>
        <div><div class="label">&#35775;&#38382;&#22320;&#22336;</div><div id="webUrl" class="value mono">-</div></div>
      </div>
    </div>

    <div class="card device-card" data-section="device">
      <h2>&#35774;&#22791;&#25968;&#25454;</h2>
      <div class="grid">
        <div><div class="label">&#36127;&#36733;&#26426;&#28201;&#24230;</div><div id="loadTemp" class="value">-</div></div>
        <div><div class="label">&#36127;&#36733;&#26426;&#21151;&#29575;</div><div id="loadPower" class="value">-</div></div>
        <div><div class="label">&#21487;&#35843;&#30005;&#28304;&#36755;&#20986;&#30005;&#21387;</div><div id="psuVoltage" class="value">-</div></div>
        <div><div class="label">&#21487;&#35843;&#30005;&#28304;&#36755;&#20986;&#30005;&#27969;</div><div id="psuCurrent" class="value">-</div></div>
      </div>
      <div class="muted" id="deviceTime" style="margin-top:10px">&#31561;&#24453; STM32 &#19978;&#25253;&#25968;&#25454;</div>
    </div>

    <div class="card control-card" data-section="device">
      <h2>&#35774;&#22791;&#25511;&#21046;</h2>
      <div class="row">
        <button id="btn1" onclick="toggleButton(1)" onpointerdown="startButtonPress(1, event)" onpointerup="endButtonPress(1, event)" onpointercancel="endButtonPress(1, event)" onlostpointercapture="endButtonPress(1, event)">&#21487;&#35843;&#30005;&#28304; &#20851;&#38381;</button>
        <button id="btn2" onclick="toggleButton(2)" onpointerdown="startButtonPress(2, event)" onpointerup="endButtonPress(2, event)" onpointercancel="endButtonPress(2, event)" onlostpointercapture="endButtonPress(2, event)">&#36127;&#36733;&#26426; &#20851;&#38381;</button>
        <button id="btn3" onclick="toggleButton(3)" onpointerdown="startButtonPress(3, event)" onpointerup="endButtonPress(3, event)" onpointercancel="endButtonPress(3, event)" onlostpointercapture="endButtonPress(3, event)">&#24635;&#24320;&#20851; &#20851;&#38381;</button>
      </div>
      <div class="muted" style="margin-top:10px">&#21333;&#20987;&#20999;&#25442;&#24320;&#20851;&#65292;&#25353;&#19979;/&#26494;&#25163;&#21160;&#30011;&#36319;&#25163;&#12290;</div>
    </div>

    <div class="card alarm-card" data-section="overview">
      <h2>&#21578;&#35686;&#29366;&#24577;</h2>
      <div class="grid">
        <div><div class="label">&#24403;&#21069;&#29366;&#24577;</div><div id="alarmSummary" class="value">-</div></div>
        <div><div class="label">&#35302;&#21457;&#25968;&#37327;</div><div id="alarmCount" class="value mono">-</div></div>
        <div><div class="label">&#36127;&#36733;&#28201;&#24230;</div><div id="alarmLoadTemp" class="value">-</div><div id="alarmLoadTempMeta" class="muted">-</div></div>
        <div><div class="label">&#36127;&#36733;&#21151;&#29575;</div><div id="alarmLoadPower" class="value">-</div><div id="alarmLoadPowerMeta" class="muted">-</div></div>
        <div><div class="label">&#30005;&#28304;&#30005;&#21387;</div><div id="alarmPsuVoltage" class="value">-</div><div id="alarmPsuVoltageMeta" class="muted">-</div></div>
        <div><div class="label">&#30005;&#28304;&#30005;&#27969;</div><div id="alarmPsuCurrent" class="value">-</div><div id="alarmPsuCurrentMeta" class="muted">-</div></div>
      </div>
    </div>

    <div class="card city-card" data-section="network">
      <h2>&#32593;&#32476;&#19982;&#22478;&#24066;</h2>
      <div class="row">
        <input id="cityInput" placeholder="Shanghai or &#21271;&#20140;">
        <button onclick="setCity()">&#20445;&#23384;&#22478;&#24066;</button>
      </div>
      <div class="link-grid">
        <div><div class="label">mDNS</div><div id="mdnsUrl" class="value mono">-</div></div>
        <div><div class="label">Push</div><div id="pushUrl" class="value mono">-</div></div>
      </div>
    </div>

    <div class="card saved-card" data-section="network">
      <h2>&#24050;&#20445;&#23384; WiFi</h2>
      <div id="savedList" class="list"></div>
    </div>

    <div class="card scan-card" data-section="network">
      <h2>&#38468;&#36817; WiFi</h2>
      <div class="row" style="margin-bottom:12px">
        <button onclick="scanWifi()">&#25195;&#25551;</button>
      </div>
      <div id="scanList" class="list"></div>
    </div>

    <div class="card settings-card" data-section="settings">
      <h2>&#36816;&#34892;&#35774;&#32622;</h2>
      <div class="grid">
        <div><div class="label">&#22825;&#27668;&#21047;&#26032;&#21608;&#26399; (s)</div><input id="settingWeatherInterval" type="number" min="10" max="3600" step="1"></div>
        <div><div class="label">&#35774;&#22791;&#36229;&#26102;&#21028;&#23450; (s)</div><input id="settingDeviceTimeout" type="number" min="5" max="600" step="1"></div>
        <div><div class="label">&#36127;&#36733;&#28201;&#24230;&#21578;&#35686; (&#8451;)</div><input id="settingLoadTempAlarm" type="number" min="0" max="200" step="0.1"></div>
        <div><div class="label">&#36127;&#36733;&#21151;&#29575;&#21578;&#35686; (W)</div><input id="settingLoadPowerAlarm" type="number" min="0" max="2000" step="0.1"></div>
        <div><div class="label">&#30005;&#28304;&#30005;&#21387;&#21578;&#35686; (V)</div><input id="settingPsuVoltageAlarm" type="number" min="0" max="100" step="0.01"></div>
        <div><div class="label">&#30005;&#28304;&#30005;&#27969;&#21578;&#35686; (A)</div><input id="settingPsuCurrentAlarm" type="number" min="0" max="50" step="0.01"></div>
      </div>
      <div class="summary-note muted">&#38408;&#20540;&#22635; 0 &#34920;&#31034;&#20851;&#38381;&#23545;&#24212;&#21578;&#35686;&#39033;&#12290;PC &#31471;&#39318;&#39029;&#30452;&#25509;&#26174;&#31034;&#35774;&#22791;&#12289;&#32593;&#32476;&#12289;&#22825;&#27668;&#19982;&#21578;&#35686;&#20851;&#38190;&#20449;&#24687;&#12290;</div>
      <div class="row" style="margin-top:12px">
        <button onclick="saveSettings()">&#20445;&#23384;&#35774;&#32622;</button>
      </div>
    </div>
  </div>

  <div id="wifiDialog" class="dialog-backdrop hidden">
    <div class="dialog-card">
      <h2>&#36755;&#20837; WiFi &#23494;&#30721;</h2>
      <div class="muted">&#23558;&#35201;&#36830;&#25509;&#21040;</div>
      <div id="wifiDialogSsid" class="value">-</div>
      <div class="muted" style="margin-top:14px">&#23494;&#30721;</div>
      <input id="wifiPasswordInput" type="password" placeholder="&#35831;&#36755;&#20837; WiFi &#23494;&#30721;" autocomplete="current-password">
      <div class="dialog-actions">
        <button class="secondary" onclick="closeWifiDialog()">&#21462;&#28040;</button>
        <button onclick="submitWifiDialog()">&#36830;&#25509;</button>
      </div>
    </div>
  </div>

  <script>
    let latest = null;
    let statusFetchBusy = false;
    let pushConnected = false;
    let pushSource = null;
    let clockBaseEpochSec = 0;
    let clockBaseMillis = 0;
    let clockHasSync = false;
    let pendingWifiSsid = '';
    const buttonVisualPressed = { 1: false, 2: false, 3: false };
    const buttonDesiredState = { 1: false, 2: false, 3: false };
    const buttonPendingCount = { 1: 0, 2: 0, 3: 0 };
    const buttonRequestChain = { 1: Promise.resolve(), 2: Promise.resolve(), 3: Promise.resolve() };

    const BUTTON_NAMES = {
      key1: '\u53ef\u8c03\u7535\u6e90',
      key2: '\u8d1f\u8f7d\u673a',
      key3: '\u603b\u5f00\u5173'
    };

    const ERROR_MESSAGES = {
      weather_refresh_failed: '\u5237\u65b0\u5929\u6c14\u5931\u8d25',
      missing_city: '\u7f3a\u5c11\u57ce\u5e02\u53c2\u6570',
      empty_city: '\u57ce\u5e02\u4e0d\u80fd\u4e3a\u7a7a',
      fetch_failed: '\u83b7\u53d6\u6570\u636e\u5931\u8d25',
      save_failed: '\u4fdd\u5b58\u5931\u8d25',
      missing_ssid: '\u7f3a\u5c11 WiFi \u540d\u79f0',
      empty_ssid: 'WiFi \u540d\u79f0\u4e0d\u80fd\u4e3a\u7a7a',
      unknown_ssid: '\u672a\u627e\u5230\u5df2\u4fdd\u5b58\u7684 WiFi',
      connect_failed: 'WiFi \u8fde\u63a5\u5931\u8d25',
      missing_button_args: '\u7f3a\u5c11\u6309\u952e\u53c2\u6570',
      invalid_button: '\u975e\u6cd5\u6309\u952e',
      missing_settings: '\u7f3a\u5c11\u8bbe\u7f6e\u53c2\u6570',
      invalid_weather_interval: '\u5929\u6c14\u5237\u65b0\u5468\u671f\u4e0d\u5408\u6cd5',
      invalid_device_timeout: '\u8bbe\u5907\u8d85\u65f6\u65f6\u95f4\u4e0d\u5408\u6cd5',
      invalid_load_temp_alarm: '\u8d1f\u8f7d\u6e29\u5ea6\u544a\u8b66\u9608\u503c\u4e0d\u5408\u6cd5',
      invalid_load_power_alarm: '\u8d1f\u8f7d\u529f\u7387\u544a\u8b66\u9608\u503c\u4e0d\u5408\u6cd5',
      invalid_psu_voltage_alarm: '\u7535\u6e90\u7535\u538b\u544a\u8b66\u9608\u503c\u4e0d\u5408\u6cd5',
      invalid_psu_current_alarm: '\u7535\u6e90\u7535\u6d41\u544a\u8b66\u9608\u503c\u4e0d\u5408\u6cd5',
      settings_save_failed: '\u8bbe\u7f6e\u4fdd\u5b58\u5931\u8d25',
      not_found: '\u63a5\u53e3\u4e0d\u5b58\u5728'
    };

    function translateMessage(text) {
      return ERROR_MESSAGES[text] || text;
    }

    function setStaticText() {
      document.getElementById('cityInput').placeholder = '\u4f8b\u5982\uff1aShanghai \u6216 \u5317\u4eac';
      document.getElementById('wifiPasswordInput').placeholder = '\u8bf7\u8f93\u5165 WiFi \u5bc6\u7801';
    }

    function setStatus(text, isError) {
      const node = document.getElementById('status');
      node.textContent = translateMessage(text);
      node.style.color = isError ? '#b71c1c' : '#5b6876';
    }

    function displayText(value, fallback) {
      if (value === null || value === undefined || value === '' || value === 'missing') {
        return fallback || '-';
      }
      return value;
    }

    function displayWithUnit(value, unit) {
      if (value === null || value === undefined || value === '' || value === 'missing') {
        return '-';
      }
      return value + unit;
    }

    function formatDuration(seconds) {
      if (seconds === null || seconds === undefined) return '-';
      const sec = Math.max(0, Number(seconds) || 0);
      const hour = Math.floor(sec / 3600);
      const minute = Math.floor((sec % 3600) / 60);
      const second = sec % 60;
      return String(hour).padStart(2, '0') + ':' +
             String(minute).padStart(2, '0') + ':' +
             String(second).padStart(2, '0');
    }

    function formatDateTime(date) {
      const yyyy = date.getFullYear();
      const mm = String(date.getMonth() + 1).padStart(2, '0');
      const dd = String(date.getDate()).padStart(2, '0');
      const hh = String(date.getHours()).padStart(2, '0');
      const mi = String(date.getMinutes()).padStart(2, '0');
      const ss = String(date.getSeconds()).padStart(2, '0');
      return yyyy + '-' + mm + '-' + dd + ' ' + hh + ':' + mi + ':' + ss;
    }

    function updateClockFromData(data) {
      const epoch = Number((data.now && data.now.epoch) || 0);
      if (epoch > 0) {
        clockBaseEpochSec = epoch;
        clockBaseMillis = Date.now();
        clockHasSync = true;
        renderClock();
        return;
      }
      clockHasSync = false;
      document.getElementById('now').textContent = displayText(data.now.date, '-') + ' ' + displayText(data.now.time, '-');
    }

    function renderClock() {
      if (!clockHasSync || clockBaseEpochSec <= 0) return;
      const elapsedMs = Date.now() - clockBaseMillis;
      const now = new Date((clockBaseEpochSec * 1000) + elapsedMs);
      document.getElementById('now').textContent = formatDateTime(now);
    }

    function setMobileSection(section) {
      const sections = ['overview', 'device', 'network', 'settings'];
      sections.forEach(name => document.body.classList.remove('mobile-' + name));
      document.body.classList.add('mobile-' + section);
      const tabs = {
        overview: document.getElementById('tabOverview'),
        device: document.getElementById('tabDevice'),
        network: document.getElementById('tabNetwork'),
        settings: document.getElementById('tabSettings')
      };
      Object.keys(tabs).forEach(name => {
        if (!tabs[name]) return;
        tabs[name].classList.toggle('active', name === section);
      });
    }

    function syncResponsiveSection() {
      if (window.innerWidth <= 720) {
        const hasMobileClass =
          document.body.classList.contains('mobile-overview') ||
          document.body.classList.contains('mobile-device') ||
          document.body.classList.contains('mobile-network') ||
          document.body.classList.contains('mobile-settings');
        if (!hasMobileClass) {
          setMobileSection('overview');
        }
      } else {
        document.body.classList.remove('mobile-overview', 'mobile-device', 'mobile-network', 'mobile-settings');
      }
    }

    function syncInputValue(id, value) {
      const node = document.getElementById(id);
      if (!node) return;
      if (document.activeElement === node) return;
      node.value = value;
    }

    function renderDiagnostics(data) {
      document.getElementById('protoVer').textContent = displayText(data.protocol.version, '-');
      document.getElementById('uptime').textContent = formatDuration(data.diag.uptimeSec);
      document.getElementById('heap').textContent = displayText(data.diag.heap, '-') + ' B';
      document.getElementById('rssi').textContent = data.wifi.connected ? String(data.diag.rssi) + ' dBm' : '-';
      document.getElementById('pushState').textContent = pushConnected ? '\u5b9e\u65f6\u63a8\u9001\u5df2\u8fde\u63a5' : '\u8f6e\u8be2\u514c\u5e95';
      document.getElementById('webUrl').textContent = displayText(data.web.url, '-');
    }

    function weatherStateText(weather) {
      if (!weather.valid) return '\u7b49\u5f85\u5929\u6c14';
      if (weather.stale) return '\u7f13\u5b58\u6570\u636e';
      return '\u6700\u65b0\u6570\u636e';
    }

    function renderWeatherPanel(data) {
      document.getElementById('weatherText').textContent = data.weather.valid
        ? displayText(data.weather.text, '\u5929\u6c14\u672a\u77e5')
        : '\u5929\u6c14\u672a\u5c31\u7eea';
      document.getElementById('weatherCity').textContent = '\u57ce\u5e02\uff1a' + displayText(data.city, '-');
      document.getElementById('temp').textContent = data.weather.valid ? displayWithUnit(data.weather.temp, ' \u2103') : '-';
      document.getElementById('dress').textContent = displayText(data.weather.dressing, '\u672a\u63d0\u4f9b');
      document.getElementById('uv').textContent = displayText(data.weather.uv, '\u672a\u63d0\u4f9b');
      document.getElementById('flu').textContent = displayText(data.weather.flu, '\u672a\u63d0\u4f9b');
      document.getElementById('weatherState').textContent = weatherStateText(data.weather);
      document.getElementById('weatherTime').textContent = data.weather.valid
        ? ('\u5929\u6c14\u66f4\u65b0\u65f6\u95f4\uff1a' + displayText(data.weather.date, '-') + ' ' + displayText(data.weather.time, '-'))
        : '\u5929\u6c14\u6570\u636e\u672a\u5c31\u7eea';
    }

    function renderNetworkSummary(data) {
      document.getElementById('mdnsUrl').textContent = displayText(data.web.mdns, '-');
      document.getElementById('pushUrl').textContent = displayText(data.web.push, '-');
      syncInputValue('cityInput', displayText(data.city, ''));
    }

    function renderHeroSummary(data) {
      const notes = [];
      if (data.weather.valid) {
        notes.push('\u5929\u6c14 ' + displayText(data.weather.text, '-') + ' ' + displayWithUnit(data.weather.temp, ' \u2103'));
      } else {
        notes.push('\u5929\u6c14\u5f85\u540c\u6b65');
      }
      if (data.device.valid) {
        notes.push(data.device.stale ? '\u8bbe\u5907\u6570\u636e\u8d85\u65f6' : 'STM32 \u6570\u636e\u5728\u7ebf');
      } else {
        notes.push('\u7b49\u5f85 STM32 \u6570\u636e');
      }
      notes.push((data.savedNetworks && data.savedNetworks.length)
        ? ('\u5df2\u4fdd\u5b58 ' + String(data.savedNetworks.length) + ' \u4e2a WiFi')
        : '\u672a\u4fdd\u5b58 WiFi');
      if (data.alarms.active) {
        notes.push('\u5f53\u524d\u6709 ' + String(data.alarms.count || 0) + ' \u9879\u544a\u8b66');
      } else if (data.alarms.summary === 'stale') {
        notes.push('\u544a\u8b66\u5224\u65ad\u7b49\u5f85\u65b0\u6570\u636e');
      } else {
        notes.push('\u5f53\u524d\u65e0\u544a\u8b66');
      }
      document.getElementById('heroSummary').textContent = notes.join('\uff0c') + '\u3002';
    }

    function renderButtons(buttons) {
      const safeButtons = buttons || {};
      for (let index = 1; index <= 3; index++) {
        const key = 'key' + index;
        const node = document.getElementById('btn' + index);
        const isOn = buttonPendingCount[index] > 0 ? !!buttonDesiredState[index] : !!safeButtons[key];
        node.textContent = BUTTON_NAMES[key] + ' ' + (isOn ? '\u5f00\u542f' : '\u5173\u95ed');
        node.classList.toggle('is-on', isOn);
        node.classList.toggle('is-pressed', !!buttonVisualPressed[index]);
        node.setAttribute('aria-pressed', isOn ? 'true' : 'false');
      }
    }

    function renderSettings(settings) {
      syncInputValue('settingWeatherInterval', String(settings.weatherIntervalSec || ''));
      syncInputValue('settingDeviceTimeout', String(settings.deviceTimeoutSec || ''));
      syncInputValue('settingLoadTempAlarm', displayText(settings.loadTempAlarm, '0'));
      syncInputValue('settingLoadPowerAlarm', displayText(settings.loadPowerAlarm, '0'));
      syncInputValue('settingPsuVoltageAlarm', displayText(settings.psuVoltageAlarm, '0'));
      syncInputValue('settingPsuCurrentAlarm', displayText(settings.psuCurrentAlarm, '0'));
    }

    function translateAlarmSummary(summary) {
      if (!summary || summary === 'normal') return '\u6b63\u5e38';
      const mapping = {
        load_temp: '\u8d1f\u8f7d\u6e29\u5ea6',
        load_power: '\u8d1f\u8f7d\u529f\u7387',
        psu_voltage: '\u7535\u6e90\u7535\u538b',
        psu_current: '\u7535\u6e90\u7535\u6d41'
      };
      return String(summary).split(',').map(part => mapping[part] || part).join('\u3001');
    }

    function renderAlarmMetric(stateId, metaId, metric, unit) {
      const stateNode = document.getElementById(stateId);
      const metaNode = document.getElementById(metaId);
      if (!metric.enabled) {
        stateNode.textContent = '\u5df2\u5173\u95ed';
        stateNode.className = 'value muted';
        metaNode.textContent = '\u5f53\u524d\u672a\u542f\u7528\u8be5\u9879\u544a\u8b66';
        return;
      }
      if (!metric.valid) {
        stateNode.textContent = '\u7b49\u5f85\u6570\u636e';
        stateNode.className = 'value muted';
        metaNode.textContent = '\u9608\u503c\uff1a' + displayText(metric.threshold, '-') + ' ' + unit;
        return;
      }
      stateNode.textContent = metric.active ? '\u544a\u8b66' : '\u6b63\u5e38';
      stateNode.className = metric.active ? 'value alarm-active' : 'value alarm-ok';
      metaNode.textContent = '\u5f53\u524d\uff1a' + metric.value + ' ' + unit + ' / \u9608\u503c\uff1a' + metric.threshold + ' ' + unit;
    }

    function renderAlarms(alarms) {
      const summaryNode = document.getElementById('alarmSummary');
      if (alarms.active) {
        summaryNode.textContent = '\u544a\u8b66\u4e2d\uff1a' + translateAlarmSummary(displayText(alarms.summary, '-'));
        summaryNode.className = 'value alarm-active';
      } else if (alarms.summary === 'stale') {
        summaryNode.textContent = '\u6570\u636e\u8d85\u65f6';
        summaryNode.className = 'value muted';
      } else if (alarms.summary === 'waiting') {
        summaryNode.textContent = '\u7b49\u5f85\u6570\u636e';
        summaryNode.className = 'value muted';
      } else {
        summaryNode.textContent = '\u6b63\u5e38';
        summaryNode.className = 'value alarm-ok';
      }
      document.getElementById('alarmCount').textContent = String(alarms.count || 0);
      renderAlarmMetric('alarmLoadTemp', 'alarmLoadTempMeta', alarms.loadTemp, '\u2103');
      renderAlarmMetric('alarmLoadPower', 'alarmLoadPowerMeta', alarms.loadPower, 'W');
      renderAlarmMetric('alarmPsuVoltage', 'alarmPsuVoltageMeta', alarms.psuVoltage, 'V');
      renderAlarmMetric('alarmPsuCurrent', 'alarmPsuCurrentMeta', alarms.psuCurrent, 'A');
    }

    function renderDeviceData(device) {
      document.getElementById('loadTemp').textContent = displayWithUnit(device.loadTemp, ' \u2103');
      document.getElementById('loadPower').textContent = displayWithUnit(device.loadPower, ' W');
      document.getElementById('psuVoltage').textContent = displayWithUnit(device.psuVoltage, ' V');
      document.getElementById('psuCurrent').textContent = displayWithUnit(device.psuCurrent, ' A');
      if (!device.valid) {
        document.getElementById('deviceTime').textContent = '\u7b49\u5f85 STM32 \u4e0a\u62a5\u6570\u636e';
        return;
      }
      document.getElementById('deviceTime').textContent = device.stale
        ? '\u8bbe\u5907\u6570\u636e\u5df2\u8d85\u65f6\uff0c\u6700\u540e\u4e0a\u62a5\uff1a' + displayText(device.updatedAt, '-')
        : '\u4e0a\u62a5\u65f6\u95f4\uff1a' + displayText(device.updatedAt, '-');
    }

    function createActionButton(label, className, handler) {
      const button = document.createElement('button');
      button.type = 'button';
      button.textContent = label;
      if (className) {
        button.className = className;
      }
      button.addEventListener('click', handler);
      return button;
    }

    function renderSaved(list) {
      const root = document.getElementById('savedList');
      root.innerHTML = '';
      if (!list.length) {
        root.innerHTML = '<div class="muted">\u6682\u65e0\u5df2\u4fdd\u5b58 WiFi</div>';
        return;
      }
      list.forEach(item => {
        const div = document.createElement('div');
        div.className = 'item';
        const title = document.createElement('div');
        const strong = document.createElement('strong');
        strong.textContent = item.ssid;
        title.appendChild(strong);
        if (item.isPrimary) {
          const tag = document.createElement('span');
          tag.className = 'tag';
          tag.textContent = '\u9ed8\u8ba4';
          title.appendChild(tag);
        }

        const actions = document.createElement('div');
        actions.className = 'row';
        actions.style.marginTop = '10px';
        actions.appendChild(createActionButton('\u8fde\u63a5', '', function() {
          selectWifi(item.ssid);
        }));
        actions.appendChild(createActionButton('\u5220\u9664', 'warn', function() {
          forgetWifi(item.ssid);
        }));

        div.appendChild(title);
        div.appendChild(actions);
        root.appendChild(div);
      });
    }

    function renderScan(list) {
      const root = document.getElementById('scanList');
      root.innerHTML = '';
      if (!list.length) {
        root.innerHTML = '<div class="muted">\u672a\u626b\u63cf\u5230 WiFi</div>';
        return;
      }
      list.forEach(item => {
        const div = document.createElement('div');
        div.className = 'item';
        const title = document.createElement('div');
        const strong = document.createElement('strong');
        strong.textContent = item.ssid;
        title.appendChild(strong);
        if (item.saved) {
          const tag = document.createElement('span');
          tag.className = 'tag';
          tag.textContent = '\u5df2\u4fdd\u5b58';
          title.appendChild(tag);
        }

        const meta = document.createElement('div');
        meta.className = 'muted';
        meta.textContent = '\u4fe1\u53f7 ' + item.rssi + ' | ' + item.encryption;

        const actions = document.createElement('div');
        actions.className = 'row';
        actions.style.marginTop = '10px';
        actions.appendChild(createActionButton('\u8fde\u63a5', '', function() {
          if (item.saved) {
            selectWifi(item.ssid);
          } else {
            connectWifi(item.ssid);
          }
        }));

        div.appendChild(title);
        div.appendChild(meta);
        div.appendChild(actions);
        root.appendChild(div);
      });
    }

    function renderStatus(data) {
      latest = data;
      setStaticText();
      document.getElementById('city').textContent = data.city;
      updateClockFromData(data);
      document.getElementById('wifi').textContent = data.wifi.connected ? data.wifi.ssid : '\u672a\u8fde\u63a5';
      document.getElementById('ip').textContent = data.wifi.connected ? data.wifi.ip : '-';
      renderWeatherPanel(data);
      renderNetworkSummary(data);
      renderHeroSummary(data);
      renderDiagnostics(data);
      renderSettings(data.settings);
      renderAlarms(data.alarms);
      renderDeviceData(data.device);
      renderButtons(data.buttons);
      renderSaved(data.savedNetworks);
      setStatus(data.wifi.connected ? '\u8bbe\u5907\u5df2\u8fde\u63a5\u5230\u5c40\u57df\u7f51\u3002' : '\u8bbe\u5907\u5f53\u524d\u672a\u8fde\u63a5 WiFi\u3002');
    }

    async function callApi(url, options) {
      const res = await fetch(url, options || {});
      const data = await res.json();
      if (!res.ok || data.ok === false) {
        throw new Error(translateMessage(data.message || ('HTTP ' + res.status)));
      }
      return data;
    }

    function connectRealtime() {
      if (!window.EventSource) {
        pushConnected = false;
        return;
      }
      if (pushSource) {
        pushSource.close();
      }
      pushSource = new EventSource('http://' + window.location.hostname + ':81/events');
      pushSource.onopen = function() {
        pushConnected = true;
        if (latest) renderDiagnostics(latest);
      };
      pushSource.onerror = function() {
        pushConnected = false;
        if (latest) renderDiagnostics(latest);
      };
      pushSource.addEventListener('status', function(event) {
        try {
          const data = JSON.parse(event.data);
          pushConnected = true;
          renderStatus(data);
        } catch (err) {
          setStatus('\u5b9e\u65f6\u63a8\u9001\u89e3\u6790\u5931\u8d25', true);
        }
      });
    }

    async function refreshStatus(force) {
      if (statusFetchBusy && !force) return;
      statusFetchBusy = true;
      try {
        const data = await callApi('/api/status');
        renderStatus(data);
      } catch (err) {
        setStatus(err.message, true);
      } finally {
        statusFetchBusy = false;
      }
    }

    async function refreshWeather() {
      setStatus('\u6b63\u5728\u5237\u65b0\u5929\u6c14...');
      try {
        const data = await callApi('/api/weather/refresh', { method: 'POST' });
        renderStatus(data);
        setStatus('\u5929\u6c14\u5df2\u5237\u65b0');
      } catch (err) {
        setStatus(err.message, true);
      }
    }

    async function setCity() {
      const city = document.getElementById('cityInput').value.trim();
      if (!city) return;
      setStatus('\u6b63\u5728\u66f4\u65b0\u57ce\u5e02...');
      try {
        const data = await callApi('/api/city', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json;charset=UTF-8' },
          body: JSON.stringify({ city })
        });
        renderStatus(data);
        document.getElementById('cityInput').value = '';
        setStatus('\u57ce\u5e02\u5df2\u66f4\u65b0');
      } catch (err) {
        setStatus(err.message, true);
      }
    }

    async function saveSettings() {
      setStatus('\u6b63\u5728\u4fdd\u5b58\u8bbe\u7f6e...');
      try {
        const data = await callApi('/api/settings', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json;charset=UTF-8' },
          body: JSON.stringify({
            weatherIntervalSec: document.getElementById('settingWeatherInterval').value.trim(),
            deviceTimeoutSec: document.getElementById('settingDeviceTimeout').value.trim(),
            loadTempAlarm: document.getElementById('settingLoadTempAlarm').value.trim(),
            loadPowerAlarm: document.getElementById('settingLoadPowerAlarm').value.trim(),
            psuVoltageAlarm: document.getElementById('settingPsuVoltageAlarm').value.trim(),
            psuCurrentAlarm: document.getElementById('settingPsuCurrentAlarm').value.trim()
          })
        });
        renderStatus(data);
        setStatus('\u8bbe\u7f6e\u5df2\u4fdd\u5b58');
      } catch (err) {
        setStatus(err.message, true);
      }
    }

    function queueButtonState(index, state) {
      if (!latest) return;
      const key = 'key' + index;
      buttonDesiredState[index] = state;
      latest.buttons[key] = state;
      buttonPendingCount[index] += 1;
      renderButtons(latest.buttons);

      buttonRequestChain[index] = buttonRequestChain[index]
        .catch(function() {})
        .then(function() {
          return callApi('/api/button', {
            method: 'POST',
            headers: { 'Content-Type': 'application/json;charset=UTF-8' },
            body: JSON.stringify({ index: String(index), state: state ? '1' : '0' })
          }).then(function(data) {
            renderStatus(data);
          }).catch(function(err) {
            setStatus(err.message, true);
            return refreshStatus(true).catch(function() {});
          });
        })
        .finally(function() {
          buttonPendingCount[index] = Math.max(0, buttonPendingCount[index] - 1);
          if (buttonPendingCount[index] === 0) {
            const fallbackButtons = latest && latest.buttons ? latest.buttons : {};
            buttonDesiredState[index] = !!fallbackButtons[key];
          }
          if (latest && latest.buttons) {
            renderButtons(latest.buttons);
          }
        });
    }

    function startButtonPress(index, event) {
      if (event) {
        if (event.currentTarget && event.currentTarget.setPointerCapture && event.pointerId !== undefined) {
          try {
            event.currentTarget.setPointerCapture(event.pointerId);
          } catch (err) {}
        }
      }
      buttonVisualPressed[index] = true;
      if (latest && latest.buttons) {
        renderButtons(latest.buttons);
      }
    }

    function endButtonPress(index, event) {
      if (event) {
      }
      if (!buttonVisualPressed[index]) return;
      buttonVisualPressed[index] = false;
      if (latest && latest.buttons) {
        renderButtons(latest.buttons);
      }
    }

    function toggleButton(index) {
      if (!latest || !latest.buttons) return;
      const key = 'key' + index;
      const currentState = buttonPendingCount[index] > 0 ? !!buttonDesiredState[index] : !!latest.buttons[key];
      queueButtonState(index, !currentState);
    }

    function clearButtonPressVisuals() {
      for (let index = 1; index <= 3; index++) {
        buttonVisualPressed[index] = false;
      }
      if (latest && latest.buttons) {
        renderButtons(latest.buttons);
      }
    }

    function openWifiDialog(ssid) {
      pendingWifiSsid = ssid;
      document.getElementById('wifiDialogSsid').textContent = ssid;
      document.getElementById('wifiPasswordInput').value = '';
      document.getElementById('wifiDialog').classList.remove('hidden');
      setTimeout(function() {
        document.getElementById('wifiPasswordInput').focus();
      }, 0);
    }

    function closeWifiDialog() {
      pendingWifiSsid = '';
      document.getElementById('wifiDialog').classList.add('hidden');
      document.getElementById('wifiPasswordInput').value = '';
    }

    async function connectWifiWithPassword(ssid, password) {
      setStatus('\u6b63\u5728\u8fde\u63a5 WiFi...');
      try {
        const data = await callApi('/api/wifi/connect', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json;charset=UTF-8' },
          body: JSON.stringify({ ssid, password })
        });
        renderStatus(data);
        closeWifiDialog();
        setStatus('WiFi \u5df2\u66f4\u65b0');
      } catch (err) {
        setStatus(err.message, true);
      }
    }

    async function submitWifiDialog() {
      if (!pendingWifiSsid) return;
      const password = document.getElementById('wifiPasswordInput').value;
      await connectWifiWithPassword(pendingWifiSsid, password);
    }

    async function scanWifi() {
      setStatus('\u6b63\u5728\u626b\u63cf WiFi...');
      try {
        const data = await callApi('/api/wifi/scan');
        renderScan(data.networks);
        setStatus('WiFi \u626b\u63cf\u5b8c\u6210');
      } catch (err) {
        setStatus(err.message, true);
      }
    }

    async function connectWifi(ssid) {
      openWifiDialog(ssid);
    }

    async function selectWifi(ssid) {
      setStatus('\u6b63\u5728\u5207\u6362 WiFi...');
      try {
        const data = await callApi('/api/wifi/select', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json;charset=UTF-8' },
          body: JSON.stringify({ ssid })
        });
        renderStatus(data);
        setStatus('WiFi \u5df2\u5207\u6362');
      } catch (err) {
        setStatus(err.message, true);
      }
    }

    async function forgetWifi(ssid) {
      if (!confirm('\u786e\u5b9a\u5220\u9664 ' + ssid + ' \uff1f')) return;
      try {
        const data = await callApi('/api/wifi/forget', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json;charset=UTF-8' },
          body: JSON.stringify({ ssid })
        });
        renderStatus(data);
        setStatus('WiFi \u5df2\u5220\u9664');
      } catch (err) {
        setStatus(err.message, true);
      }
    }

    setStaticText();
    syncResponsiveSection();
    refreshStatus();
    scanWifi();
    connectRealtime();
    window.addEventListener('resize', syncResponsiveSection);
    window.addEventListener('blur', clearButtonPressVisuals);
    document.getElementById('wifiDialog').addEventListener('click', function(event) {
      if (event.target === this) {
        closeWifiDialog();
      }
    });
    document.getElementById('wifiPasswordInput').addEventListener('keydown', function(event) {
      if (event.key === 'Enter') {
        event.preventDefault();
        submitWifiDialog();
      }
    });
    document.addEventListener('visibilitychange', function() {
      if (document.hidden) {
        clearButtonPressVisuals();
      }
    });
    setInterval(function() {
      if (!pushConnected) {
        refreshStatus();
      }
    }, 2000);
    setInterval(renderClock, 250);
    setInterval(function() {
      refreshStatus(true);
    }, 30000);
  </script>
</body>
</html>

)HTML";

}  // namespace app

