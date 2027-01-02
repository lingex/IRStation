#pragma once

const char INDEX_HTML[] PROGMEM = R"HTML(
<!doctype html>
<html lang="en-GB">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>IRStation</title>
<style>
*{box-sizing:border-box}
:root{--blue:#2264e8;--ink:#182641;--dim:#64748c;--line:#e1e7ef;--soft:#eff5ff;accent-color:var(--blue)}
body{margin:0;background:#f3f6fb;color:var(--ink);font:15px/1.45 "Segoe UI",system-ui,sans-serif}
header{background:white;border-bottom:1px solid var(--line)}
.top,main{width:min(980px,94%);margin:auto}
.top,.row,.brand,nav,button,.seg,.step,.foot,.configHead{display:flex;align-items:center;gap:10px}
.top,.row,.configHead{justify-content:space-between}
.top{height:80px;display:grid;grid-template-columns:1fr auto 1fr}
.brand{font-size:22px;letter-spacing:-.8px;font-weight:700}
svg{width:21px;height:21px;fill:none;stroke:currentColor;stroke-width:1.8;stroke-linecap:round;stroke-linejoin:round;flex:none}
.brand svg,.moon{background:var(--blue);color:white;padding:7px;width:37px;height:37px;border-radius:12px}
#net{justify-self:end;color:var(--dim);font-size:14px}
#net:before{content:"";display:inline-block;width:8px;height:8px;margin-right:8px;background:#e59931;border-radius:50%}
#net.online:before{background:#13b486;box-shadow:0 0 0 4px #e6f8f3}
button,input,select,textarea{font:inherit;color:inherit;border:1px solid var(--line);background:white;border-radius:12px;padding:10px 14px;min-width:0}
button,summary{cursor:pointer;touch-action:manipulation}
button{justify-content:center;font-weight:600;font-size:14px;min-height:44px;transition:background .15s,transform .15s}
button:disabled{opacity:.45;cursor:default}
@media(hover:hover){button:enabled:hover{border-color:#93b8ff;background:var(--soft);color:var(--blue)}}
button:enabled:active{transform:scale(.96)}
:focus-visible{outline:3px solid #86b6ff;outline-offset:2px}
nav{background:#f0f3f8;padding:4px;border-radius:14px;gap:3px}
nav button{background:none;border:none;color:var(--dim);min-height:36px;padding:7px 19px;gap:8px}
nav svg,button svg{width:18px;height:18px}
nav .active{background:white;color:var(--blue);box-shadow:0 1px 5px #142c5520}
main{padding:32px 0}
.page{display:none}
.page.active,.advancedGrid,.controls,.backlightGrid,.nightTimes,.form,.configActions{display:grid;gap:18px}
#dailyPage,.advancedGrid,.nightTimes{grid-template-columns:repeat(2,minmax(0,1fr))}
.controls{gap:0;align-content:space-between}
.panel{min-width:0;background:white;border:1px solid var(--line);box-shadow:0 4px 14px #20386606;border-radius:22px;padding:24px}
.wide{grid-column:1/-1}
.label,summary{font-size:16px;font-weight:600}
h1{font-size:20px;letter-spacing:-.5px;margin:0}
.seg{margin-top:14px;gap:8px}
.seg button{flex:1;padding:10px 0;flex-direction:column;gap:6px;color:#53627b}
.seg .active,.sleepActions .active{background:var(--soft);color:var(--blue);border-color:var(--blue);box-shadow:inset 0 0 0 .5px var(--blue)}
#modes svg{width:25px;height:25px}
.controls>div+div{border-top:1px solid var(--line);padding-top:20px;margin-top:20px}
.toggle{border:0;border-radius:22px;background:#ced7e4;min-height:28px;width:48px;padding:4px;display:block}
.toggle:after{content:"";display:block;border-radius:100%;width:20px;height:20px;background:white;box-shadow:0 1px 4px #0002;transition:transform .18s}
.toggle[aria-checked=true]:after{transform:translateX(20px)}
button.toggle[aria-checked=true],button.primary,#power[aria-pressed=true]{background:var(--blue);color:white;border-color:transparent}
button.toggle[aria-checked=false]{background:#ced7e4}
#power{border-radius:28px;min-width:90px}
.thermostat{display:flex;flex-direction:column;justify-content:space-between;background:linear-gradient(165deg,#fff 35%,#f5f9ff);--accent:var(--blue)}
.thermostat[data-mode=heat]{--accent:#ed732e}
.thermostat[data-off=true]{--accent:#8494ac}
.dial{position:relative;width:min(100%,330px);margin:6px auto}
#scale{display:block;width:100%;height:auto;touch-action:none;cursor:pointer;stroke-width:10;stroke:#e5ecf6}
#progress{stroke:var(--accent)}
#knob{stroke:white;stroke-width:4;fill:var(--accent);filter:drop-shadow(0 2px 3px #152f5f40)}
.reading{position:absolute;inset:31% 22% auto;text-align:center;color:var(--dim);touch-action:pan-y;user-select:none}
.degrees{font-size:clamp(60px,8vw,82px);line-height:1.22;color:var(--ink);font-weight:600;letter-spacing:-4px;padding-left:.3em}
sup{font-size:.36em;vertical-align:top;display:inline-block;margin-top:.48em;letter-spacing:-1px}
#mode{display:inline-flex;align-items:center;gap:6px;color:var(--accent);font-weight:600}
.step{justify-content:space-between}
.adjust{justify-content:center;gap:20px}
.adjust button{width:98px;border-radius:30px;font:26px/1 system-ui;box-shadow:0 3px 6px #1c41800a;color:var(--blue)}
.sleepActions{display:flex;gap:10px;flex-wrap:wrap}
.moon{background:#f1eeff;color:#7252d7;padding:10px;width:46px;height:46px;border-radius:15px}
.sleepHead,.foot{flex-wrap:wrap}
.muted,.foot,.configStatus{font-size:13px;color:var(--dim);overflow-wrap:anywhere}
.foot{justify-content:center;gap:8px 22px;margin-top:22px}
#irPanel .foot{justify-content:start;margin:0}
#irMessages{margin-top:12px;overflow-wrap:anywhere}
#irMessages article+article{border-top:1px solid var(--line);margin-top:14px;padding-top:14px}
.irHead{display:flex;gap:4px 12px;align-items:center;flex-wrap:wrap;font-variant-numeric:tabular-nums}
.irHead strong{color:var(--ink);font-size:14px}
.irHead span:last-child{margin-left:auto}
#irMessages code{display:block;color:var(--ink);margin-top:6px}
#irMessages summary{font:inherit;color:var(--blue);margin-top:4px}
#irMessages textarea{height:112px;font-size:13px}
#irMessages button{margin-top:5px;min-height:36px;padding:6px 12px}
.presetConfig{margin:12px 0}
.profileTabs{display:flex;gap:18px;flex-wrap:wrap;margin-top:16px}
.profileTabs .seg{flex:1;margin:0;gap:4px}
.profileTabs button{min-width:68px}
.presetStep{display:grid;grid-template-columns:1.7fr 1fr 1fr 44px;gap:8px;align-items:end;margin-top:10px}
.presetStep+.presetStep label{font-size:0}
.presetStep+.presetStep input,.presetStep+.presetStep select{margin-top:0}
.presetStep label{font-size:13px;color:var(--dim);min-width:0}
.presetStep input,.presetStep select{height:44px;padding:6px;color:var(--ink)}
.presetStep button{font-size:20px;padding:0}
.addStep{color:var(--blue);margin-top:12px}
.preview{font-size:14px;font-variant-numeric:tabular-nums;color:var(--ink);margin-top:12px;display:flex;flex-wrap:wrap;gap:6px 14px}
.preview span+span:before{content:"→";color:var(--dim);margin-right:12px}
#firmwareForm input{margin:0}
#firmwareProgress{width:100%;margin-top:14px}
.presetProfile,[data-backlight]{background:#f6f8fc;padding:14px;border-radius:14px;min-width:0}
.inputs{display:flex;gap:8px;margin-top:8px}
.inputs label{flex:1;min-width:0;font-size:13px;color:var(--dim)}
.inputs label:nth-child(2){flex:1.45}
input,select,textarea{width:100%;font-size:16px;margin-top:5px}
.inputs input{padding:9px 5px;color:var(--ink)}
.backlightGrid,.configActions{grid-template-columns:repeat(4,minmax(0,1fr));gap:10px}
.backlightGrid,.nightTimes,.form,.step,.configEditor,.panel>.muted,.configStatus:not(:empty){margin-top:12px}
.form{grid-template-columns:1fr 1fr auto;align-items:end}
textarea,pre{font:14px/1.6 Consolas,monospace;background:#f6f8fc;padding:14px;overflow:auto}
textarea{height:360px;resize:vertical}
pre{max-height:300px}
.configActions{margin-top:12px}
.error,#restartDevice{color:#bb3535}.ok{color:#00805c}
#toast{position:fixed;bottom:22px;left:50%;transform:translateX(-50%);background:#182641;color:white;border-radius:12px;padding:12px 20px;width:max-content;max-width:92%;overflow-wrap:anywhere}
[hidden]{display:none!important}
@media(max-width:850px){
 .panel{padding:18px}.backlightGrid,.configActions{grid-template-columns:1fr 1fr}
 .seg{gap:5px}.sleepActions{flex:1;justify-content:end}.sleepActions button{padding:9px}
}
@media(max-width:720px){
 .top{height:auto;padding:14px 0;grid-template-columns:1fr auto}
 nav{grid-area:2/1/3/3}nav button{flex:1;padding:8px}
 main{padding:14px 0}.page.active,.advancedGrid,.form{grid-template-columns:minmax(0,1fr)!important;gap:12px}
 .dial{width:min(100%,265px);margin:0 auto}.reading{font-size:13px}.degrees{font-size:clamp(48px,15vw,62px)}
 .adjust{margin-top:3px}.controls>div+div{padding-top:14px;margin-top:14px}
 .seg{margin-top:10px}.seg button{font-size:13px}.sleepActions{flex-basis:100%}.sleepActions button{flex:auto}
 .configHead{align-items:start;flex-direction:column}.foot{font-size:12px}
 [data-backlight]{padding:9px}.step{gap:4px}.step button{padding:8px 11px}
 .row .label{font-size:15px}
}
@media(max-width:490px){
 .profileTabs{gap:8px;display:grid;grid-template-columns:1fr}
 .presetStep{grid-template-columns:minmax(0,1fr) 68px 58px 36px;gap:5px}
 .presetStep input,.presetStep select{font-size:14px;padding:4px}
 .presetStep input::-webkit-inner-spin-button{display:none}
}
@media(max-width:360px){
 .presetStep{grid-template-columns:1fr 1fr 40px}
 .presetStep label:first-child{grid-column:1/-1}
}
@media(max-width:375px){.panel{padding:13px}.backlightGrid,.configActions{grid-template-columns:1fr}.presetProfile{padding:9px}.inputs{gap:4px}}
</style>
</head>
<body>
<header><div class="top">
 <div class="brand"><svg viewBox="0 0 24 24"><circle cx="5" cy="19" r="1.5" fill="currentColor"/><path d="M4 12a8 8 0 0 1 8 8M4 6a14 14 0 0 1 14 14M11 2a19 19 0 0 1 11 11"/></svg>IRStation</div>
 <nav aria-label="Page navigation">
  <button data-page="daily" aria-controls="dailyPage"><svg viewBox="0 0 24 24"><rect x="6" y="2" width="12" height="20" rx="4"/><circle cx="12" cy="9" r="2.5"/><path d="M10 16h4"/></svg>Remote</button>
  <button data-page="advanced" aria-controls="advancedPage"><svg viewBox="0 0 24 24"><path d="M3 7h3m6 0h9M3 17h9m6 0h3"/><circle cx="9" cy="7" r="3"/><circle cx="15" cy="17" r="3"/></svg>Settings</button>
 </nav>
 <span id="net" role="status">Connecting</span>
</div></header>
<main>
<section class="page" id="dailyPage" data-view="daily">
 <div class="panel thermostat">
  <div class="row"><h1>Air conditioner</h1><button id="power" aria-label="Power"><svg viewBox="0 0 24 24"><path d="M12 2v10M6 5a9 9 0 1 0 12 0"/></svg><span id="powerText">--</span></button></div>
  <div class="dial">
   <svg id="scale" viewBox="0 0 300 260" role="slider" aria-label="Set temperature" tabindex="0">
    <defs><path id="arc" d="M55.01 229.7A124 124 0 1 1 244.99 229.7" pathLength="100"/></defs>
    <use href="#arc"/><use href="#arc" id="progress" stroke-dasharray="0 100"/>
    <g id="ticks" stroke-width="1.6" stroke="#cad6e8"></g>
    <circle id="knob" cx="150" cy="26" r="10" transform="rotate(-130 150 150)"/>
    <g fill="#64748c" stroke="none" font-size="13" text-anchor="middle"><text id="low" x="55" y="255"></text><text id="high" x="245" y="255"></text></g>
   </svg>
   <div class="reading">Set temperature<div class="degrees"><span id="temp">--</span><sup>°C</sup></div><span id="mode"></span></div>
  </div>
  <div class="step adjust"><button id="down" aria-label="Decrease temperature">−</button><button id="up" aria-label="Increase temperature">+</button></div>
 </div>
 <div class="panel controls">
  <div><div class="label">Mode</div><div class="seg" id="modes">
   <button data-v="auto"><svg viewBox="0 0 24 24"><path d="M3 10a9 9 0 0 1 16-4l2 3m0-5v5h-5M21 14a9 9 0 0 1-16 4l-2-3m0 5v-5h5M9 15l3-7 3 7m-5-2h4"/></svg>Auto</button>
   <button data-v="cool"><svg viewBox="0 0 24 24"><path d="M12 2v20M9 4l3 3 3-3M9 20l3-3 3 3M3 7l18 10M3 17 21 7M3 11l4-2-1-4m15 6-4-2 1-4M3 13l4 2-1 4m15-6-4 2 1 4"/></svg>Cool</button>
   <button data-v="heat"><svg viewBox="0 0 24 24"><circle cx="12" cy="12" r="5"/><path d="M12 1v3m0 16v3M1 12h3m16 0h3M4 4l2 2m12 12 2 2M4 20l2-2M18 6l2-2"/></svg>Heat</button>
   <button data-v="dry"><svg viewBox="0 0 24 24"><path d="M12 2C9 7 5 10 5 14a7 7 0 0 0 14 0c0-4-4-7-7-12ZM9 14q0 3 3 3"/></svg>Dry</button>
   <button data-v="fan"><svg viewBox="0 0 24 24"><circle cx="12" cy="12" r="2"/><path d="M10 11C5 2 17 0 16 5l-3 5m0 4c10 0 5 11 2 7l-4-7m-1-1C5 22-2 12 3 11l7-1"/></svg>Fan</button>
  </div></div>
  <div><div class="row label"><span>Fan speed</span><svg viewBox="0 0 24 24"><path d="M3 8h9a3 3 0 1 0-3-3M2 12h17a3 3 0 1 0-3-3M4 16h9a3 3 0 1 1-3 3"/></svg></div>
   <div class="seg" id="fans"><button data-v="auto">Auto</button><button data-v="1">1</button><button data-v="2">2</button><button data-v="3">3</button><button data-v="4">4</button><button data-v="5">5</button></div>
  </div>
  <div class="row label" id="swingPanel"><label for="swing">Swing</label><button class="toggle" id="swing" role="switch" aria-checked="false"></button></div>
  <div class="row label" id="lightPanel"><label for="light">Display light</label><button class="toggle" id="light" role="switch" aria-checked="false"></button></div>
 </div>
 <div class="panel wide" id="presetPanel">
  <div class="row sleepHead">
   <div class="row"><svg class="moon" viewBox="0 0 24 24"><path d="M20 15A9 9 0 0 1 9 4a9 9 0 1 0 11 11ZM17 3v6m-3-3h6"/></svg><div><div class="label">Sleep presets</div><div class="muted" id="presetNote"></div></div></div>
   <div class="sleepActions"><button id="runWeekday">Workday</button><button id="runWeekend">Weekend</button><button id="cancelPreset" hidden>Cancel</button><button disabled id="editPreset" aria-controls="profiles" aria-expanded="false"><svg viewBox="0 0 24 24"><path d="m4 16 13-13 4 4-13 13-5 1zM14 6l4 4"/></svg>Edit</button></div>
  </div>
  <form id="profiles" hidden novalidate>
   <div class="profileTabs">
    <div class="seg" id="presetDay"><button type="button" data-v="wd">Workday</button><button type="button" data-v="we">Weekend</button></div>
    <div class="seg" id="presetMode"><button type="button" data-v="Cool">Cool</button><button type="button" data-v="Heat">Heat</button></div>
   </div>
   <datalist id="presetMinutes"><option value="15"><option value="30"><option value="45"><option value="60"><option value="90"><option value="120"></datalist>
   <div class="presetConfig"></div>
   <div class="row"><span class="muted">Set start to 0 to keep the current temperature.</span><button class="primary" id="savePreset">Save</button></div>
  </form>
 </div>
</section>
  <section class="page" id="advancedPage" data-view="advanced">
    <div class="advancedGrid">
      <div class="panel wide" id="protocolPanel"><div class="label">AC brand</div><select id="protocolSelect"></select></div>
      <div class="panel" id="modelPanel" style="display:none"><div class="label">Remote profile</div><select id="modelSelect"></select><div class="muted">Remote model, not the indoor-unit product model.</div></div>
      <div class="panel wide" id="backlightPanel">
        <div class="label">LCD backlight</div><div class="backlightGrid" id="backlightControls"></div>
        <div class="nightTimes"><label for="nightStart">Night start<input id="nightStart" type="time" required></label><label for="nightEnd">Night end<input id="nightEnd" type="time" required></label></div>
        <div class="muted">Wake: 15s after requests or buttons. Idle: A/C on. A/C off: backlight off after 15s. All brightness values allow 0%.</div>
        <div class="muted">Night can span midnight. Equal start/end times disable the night period.</div>
        <div class="muted" id="backlightCurrent"></div><div class="configStatus" id="backlightStatus" role="status"></div>
      </div>
      <div class="panel wide" id="irPanel"><div class="label">IR receiver</div><div class="foot"><span id="irrx">No signal</span></div><button id="applyIr" disabled style="margin-top:8px">Apply learned state</button></div>
      <div class="panel wide" id="wifiPanel"><div class="label">Wi-Fi setup</div><div class="form"><input id="ssid" placeholder="SSID"><input id="password" type="password" placeholder="Password"><button id="saveWifi">Save</button></div><div class="muted" id="wifiNote"></div></div>
      <div class="panel wide" id="configFilePanel"><div class="configHead"><div><div class="label">Configuration file</div><div class="muted" style="margin-top:0">Directly edit /config.json. Saving validates and hot-loads supported settings.</div></div><button id="toggleConfigFile">Edit config.json</button></div><div class="configEditor" id="configEditorWrap" hidden><textarea id="configEditor" aria-label="config.json editor" spellcheck="false"></textarea><div class="configStatus" id="configStatus">Not loaded</div><div class="configActions"><button id="formatConfig">Check & format</button><button id="reloadConfigFile">Reload file</button><button id="saveConfigFile">Save & hot-load</button><button id="restartDevice">Restart device</button></div></div></div>
      <details class="panel wide" id="firmwarePanel">
        <summary>Firmware update</summary>
        <form class="form" id="firmwareForm">
          <input id="firmwareFile" type="file" accept=".bin" aria-label="Firmware .bin" required>
          <input id="otaPassword" type="password" placeholder="OTA password" aria-label="OTA password" autocomplete="off" maxlength="128" required>
          <button class="primary">Update firmware</button>
        </form>
        <progress id="firmwareProgress" max="100" hidden></progress>
        <div class="configStatus" id="firmwareStatus" role="status"></div>
      </details>
      <div class="panel wide"><div class="label">IR messages</div><div class="muted" id="irMessages">No IR messages</div></div>
      <div class="panel wide" id="debugPanel"><div class="label">ESP-NOW messages</div><pre class="debugMsgs" id="debugMsg">No ESP-NOW messages</pre></div>
    </div>
  </section>

  <div class="foot"><span id="proto">Protocol --</span><span id="ip">IP --</span><span id="mdns">mDNS --</span><span id="channel">CH --</span><span id="rssi">RSSI --</span></div>
</main>
<div role="status" id="toast" hidden></div>
<script>
const byId=id=>document.getElementById(id);
const scale=byId('scale'), profiles=byId('profiles');
let state=null, minimum, maximum, dragging=false, draft=false, toastTimer;
function notify(message){
 const toast=byId('toast');
 toast.textContent=message;
 toast.hidden=false;
 clearTimeout(toastTimer);
 toastTimer=setTimeout(()=>toast.hidden=true,3500);
}
function showTemperature(value){
 const fraction=(value-minimum)/(maximum-minimum||1);
 byId('temp').textContent=value;
 byId('progress').setAttribute('stroke-dasharray',fraction*100+' 100');
 byId('knob').setAttribute('transform','rotate('+(fraction*260-130)+' 150 150)');
 scale.setAttribute('aria-valuenow',value);
 scale.setAttribute('aria-valuetext',value+' °C');
 byId('down').disabled=value<=minimum;
 byId('up').disabled=value>=maximum;
}
function renderTemperature(c){
 if(minimum!==c.tempMin||maximum!==c.tempMax){
  minimum=c.tempMin;
  maximum=c.tempMax;
  scale.setAttribute('aria-valuemin',minimum);
  scale.setAttribute('aria-valuemax',maximum);
  byId('low').textContent=minimum+'°';
  byId('high').textContent=maximum+'°';
  const steps=maximum-minimum;
  byId('ticks').innerHTML=Array.from({length:steps+1},(_,i)=>
   '<path transform="rotate('+(260*i/(steps||1)-130)+' 150 150)" d="M150 40v7"/>').join('');
  profiles.querySelectorAll('[type=number]:not(.minutes)').forEach(input=>{
   input.min=input.id.endsWith('Temp')?0:minimum;
   input.max=maximum;
  });
 }
 if(!dragging)showTemperature(state.temp);
}
function dialPosition(e){
 const point=new DOMPoint(e.clientX,e.clientY).matrixTransform(scale.getScreenCTM().inverse());
 const x=point.x-150,y=150-point.y;
 return {radius:Math.hypot(x,y),angle:Math.atan2(x,y)*180/Math.PI};
}
function previewDial(e){
 const {radius,angle}=dialPosition(e);
 if(radius<60||Math.abs(angle)>155)return;
 const fraction=Math.max(0,Math.min(1,(angle+130)/260));
 showTemperature(Math.round(minimum+fraction*(maximum-minimum)));
}
scale.onpointerdown=e=>{
 if(!state||!e.isPrimary||e.button!==0||dialPosition(e).radius<90)return;
 scale.setPointerCapture(e.pointerId);
 dragging=true;
 previewDial(e);
};
scale.onpointermove=e=>{if(dragging&&scale.hasPointerCapture(e.pointerId))previewDial(e);};
scale.onpointerup=e=>{
 if(!dragging||!e.isPrimary)return;
 previewDial(e);
 dragging=false;
 const value=Number(byId('temp').textContent);
 if(value!==state.temp)command('/api/temp?value='+value);
};
scale.onlostpointercapture=()=>{
 if(dragging){dragging=false;showTemperature(state.temp);}
};
scale.onkeydown=e=>{
 if(!state)return;
 const values={ArrowLeft:state.temp-1,ArrowDown:state.temp-1,ArrowRight:state.temp+1,ArrowUp:state.temp+1,Home:minimum,End:maximum};
 const value=values[e.key];
 if(value===undefined)return;
 e.preventDefault();
 if(value>=minimum&&value<=maximum&&value!==state.temp)command('/api/temp?value='+value);
};

const presetKeys=['wdCool','wdHeat','weCool','weHeat'];
let presetDay='wd', presetMode='Cool', deviceTime='';
for(const prefix of presetKeys){
 const weekend=prefix.startsWith('we');
 const panel=document.createElement('div');
 panel.id=prefix;
 panel.className='presetProfile';
 panel.innerHTML='<div class="inputs">'+
  '<label>Start °C<input required type="number" id="'+prefix+'Temp"></label>'+
  '<label>'+(weekend?'Change at':'Off at')+'<input required type="time" id="'+prefix+'Time"></label>'+
  (weekend?'<label>Target °C<input required type="number" id="'+prefix+'Target"></label>':'')+'</div>'+
  '<div class="steps"></div><button type="button" class="addStep">+ Add step</button><div class="preview"></div>';
 profiles.querySelector('.presetConfig').append(panel);
 panel.querySelector('.addStep').onclick=()=>{
  const start=Number(byId(prefix+'Temp').value)||state.temp;
  const temp=weekend?Number(byId(prefix+'Target').value):start+1;
  const used=readSteps(prefix).map(s=>s.beforeEnd);
  const beforeEnd=[30,60,90,120].find(minutes=>!used.includes(minutes));
  addStep(panel,{beforeEnd,temp:Math.min(maximum,Math.max(minimum,temp))});
  editProfile();
 };
}
function selectProfile(prefix){
 presetDay=prefix.slice(0,2);
 presetMode=prefix.slice(2);
 mark('#presetDay',presetDay);
 mark('#presetMode',presetMode);
 for(const key of presetKeys)byId(key).hidden=key!==prefix;
 previewProfile();
}
byId('presetDay').querySelectorAll('button').forEach(b=>b.onclick=()=>selectProfile(b.dataset.v+presetMode));
byId('presetMode').querySelectorAll('button').forEach(b=>b.onclick=()=>selectProfile(presetDay+b.dataset.v));
function addStep(panel,step){
 const list=panel.querySelector('.steps');
 const row=document.createElement('div');
 row.className='presetStep';
 row.innerHTML='<label>Timing<select><option value="beforeEnd">Before '+(panel.id.startsWith('we')?'change':'off')+'</option><option value="afterStart">After start</option></select></label>'+
  '<label>Minutes<input class="minutes" type="number" required min="1" max="1439" list="presetMinutes"></label>'+
  '<label>°C<input class="stepTemp" type="number" required min="'+minimum+'" max="'+maximum+'"></label>'+
  '<button type="button" aria-label="Remove step">×</button>';
 row.querySelector('select').value='beforeEnd' in step?'beforeEnd':'afterStart';
 row.querySelector('.minutes').value=step.beforeEnd??step.afterStart;
 row.querySelector('.stepTemp').value=step.temp;
 row.querySelector('button').onclick=()=>{row.remove();editProfile();};
 list.append(row);
 panel.querySelector('.addStep').hidden=list.children.length>=4;
}
function readSteps(prefix){
 return Array.from(byId(prefix).querySelectorAll('.presetStep'),row=>({
  [row.querySelector('select').value]:Number(row.querySelector('.minutes').value),
  temp:Number(row.querySelector('.stepTemp').value)
 }));
}
function editProfile(){
 draft=true;
 const panel=byId(presetDay+presetMode);
 panel.querySelector('.addStep').hidden=panel.querySelector('.steps').children.length>=4;
 previewProfile();
}
function previewProfile(){
 const key=presetDay+presetMode, panel=byId(key);
 const preview=panel.querySelector('.preview');
 preview.replaceChildren();
 const steps=readSteps(key);
 if(!steps.length||!deviceTime||panel.querySelector(':invalid'))return;
 const [h,m,s]=deviceTime.split('T')[1].split(':').map(Number);
 const start=h*3600+m*60+s;
 const [eh,em]=byId(key+'Time').value.split(':').map(Number);
 let end=eh*3600+em*60;
 if(end<=start)end+=86400;
 const events=new Map();
 for(const step of steps){
  const t=step.beforeEnd?end-60*step.beforeEnd:start+60*step.afterStart;
  if(t<end)events.set(t,step.temp+'°');
 }
 let initial=Number(byId(key+'Temp').value)?byId(key+'Temp').value+'°':'Current';
 for(const t of [...events.keys()].sort((a,b)=>a-b)){
  if(t<=start){initial=events.get(t);events.delete(t);}
 }
 events.set(start,initial);
 events.set(end,presetDay==='wd'?'Off':byId(key+'Target').value+'°');
 const pad=n=>String(n).padStart(2,'0');
 for(const t of [...events.keys()].sort((a,b)=>a-b)){
  const label=document.createElement('span');
  label.textContent=(t===start?'Now':pad(Math.floor(t/3600)%24)+':'+pad(Math.floor(t/60)%60))+' · '+events.get(t);
  preview.append(label);
 }
}
function toggleProfiles(){
 profiles.hidden=!profiles.hidden;
 byId('runWeekday').hidden=byId('runWeekend').hidden=!profiles.hidden;
 if(!profiles.hidden)selectProfile(presetDay+presetMode);
 byId('editPreset').setAttribute('aria-expanded',!profiles.hidden);
 byId('editPreset').lastChild.textContent=profiles.hidden?'Edit':'Close';
}
byId('editPreset').onclick=toggleProfiles;
profiles.oninput=e=>{e.target.setCustomValidity('');editProfile();};
profiles.onsubmit=async e=>{
 e.preventDefault();
 for(const prefix of presetKeys){
  const start=byId(prefix+'Temp');
  start.setCustomValidity(Number(start.value)&&Number(start.value)<minimum?'Use '+minimum+'–'+maximum+' °C or 0.':'');
  const invalid=byId(prefix).querySelector(':invalid');
  if(invalid){selectProfile(prefix);invalid.reportValidity();return;}
 }
 const query=presetConfigQuery();
 byId('savePreset').disabled=true;
 const saved=await command('/api/preset?'+query);
 byId('savePreset').disabled=false;
 if(saved&&query===presetConfigQuery()){
  draft=false;
  if(!profiles.hidden)toggleProfiles();
  notify('Sleep settings saved');
 }
};

let lcdConfig=null;
const BACKLIGHT_FIELDS={dayActive:{group:'brightness',value:'active',label:'Day wake'},dayIdle:{group:'brightness',value:'idle',label:'Day idle'},nightActive:{group:'night',value:'active',label:'Night wake'},nightIdle:{group:'night',value:'idle',label:'Night idle'}};
let protocolModels={};
let configEditorLoaded=false;
let configValidationTimer=0;
const PAGE_STORAGE_KEY='irstation.activePage';
function savedPage(){
 try{const page=localStorage.getItem(PAGE_STORAGE_KEY); return page==='advanced'?'advanced':'daily';}catch(e){return 'daily';}
}
function selectPage(page,persist=true){
 const selected=page==='advanced'?'advanced':'daily';
 document.querySelectorAll('[data-view]').forEach(el=>{const active=el.dataset.view===selected; el.classList.toggle('active',active); el.setAttribute('aria-hidden',active?'false':'true');});
 document.querySelectorAll('[data-page]').forEach(el=>{const active=el.dataset.page===selected; el.classList.toggle('active',active); el.setAttribute('aria-pressed',active?'true':'false');});
 if(selected==='advanced')refreshIrMessages();
 if(persist){try{localStorage.setItem(PAGE_STORAGE_KEY,selected);}catch(e){} window.scrollTo(0,0);}
}
async function apiRequest(path,options={}){
 const r=await fetch(path,Object.assign({cache:'no-store'},options)); const text=await r.text(); let data=null;
 try{data=text?JSON.parse(text):{};}catch(e){if(r.ok)throw new Error('Invalid JSON response');}
 if(!r.ok)throw new Error(data&&data.error?data.error:(text||('HTTP '+r.status)));
 return data;
}
async function api(path){return apiRequest(path);}
function mark(group,value){document.querySelectorAll(group+' button').forEach(b=>b.setAttribute('aria-pressed',b.classList.toggle('active',b.dataset.v==value)));}
async function loadProtocols(){
 const s=await api('/api/protocols'); protocolModels=s.models||{};
 const el=document.getElementById('protocolSelect'); el.innerHTML='';
 s.protocols.forEach(p=>{const o=document.createElement('option'); o.value=p; o.textContent=p; el.appendChild(o);});
}
function renderModelSelect(protocol,model){
 const options=protocolModels[protocol]||[]; const panel=document.getElementById('modelPanel'); const el=document.getElementById('modelSelect');
 panel.style.display=options.length>1?'block':'none';
 document.getElementById('protocolPanel').classList.toggle('wide',options.length<=1);
 if(el.dataset.protocol!==protocol){
  el.dataset.protocol=protocol; el.innerHTML='';
  options.forEach(m=>{const o=document.createElement('option'); o.value=String(m.value); o.textContent=m.name+' ('+m.value+')'; el.appendChild(o);});
 }
 if(options.length)el.value=String(model);
}
function renderCaps(s){
 const c=s.capabilities; document.querySelectorAll('#fans button').forEach(b=>{const v=b.dataset.v; b.style.display=(v=='auto'||Number(v)<=c.fanMax)?'':'none';});
 byId('lightPanel').hidden=!c.displayLight;
 byId('swingPanel').hidden=!c.swing;
 renderTemperature(c);
}
function clampBacklight(v){const b=Number(v); return Math.max(0,Math.min(100,Number.isFinite(b)?Math.round(b):0));}
function backlightValue(key){const field=BACKLIGHT_FIELDS[key]; return lcdConfig?lcdConfig[field.group][field.value]:0;}
function updateBacklightUi(key,v){
 const b=clampBacklight(v); const field=BACKLIGHT_FIELDS[key]; if(lcdConfig)lcdConfig[field.group][field.value]=b;
 document.getElementById(key+'Value').textContent=b+'%'; document.getElementById(key+'Slider').value=b;
 return b;
}
function renderBacklight(s){
 lcdConfig=s.lcd;
 Object.keys(BACKLIGHT_FIELDS).forEach(key=>{if(document.activeElement!==document.getElementById(key+'Slider'))updateBacklightUi(key,backlightValue(key));});
 setValue('nightStart',lcdConfig.night.start); setValue('nightEnd',lcdConfig.night.end);
 document.getElementById('backlightCurrent').textContent='Current backlight: '+s.device.currentBacklightBrightness+'%';
}
function setBacklightStatus(message,kind=''){
 const el=document.getElementById('backlightStatus'); el.textContent=message; el.className='configStatus'+(kind?' '+kind:'');
}
function setValue(id,v){const el=document.getElementById(id); if(el&&document.activeElement!==el)el.value=v==null?'':v;}
function profileTime(p){return p&&p.time?p.time:'07:50';}
function fillPresetProfile(prefix,p,withTarget){
 setValue(prefix+'Temp',p&&p.startTemp); setValue(prefix+'Time',profileTime(p));
 if(withTarget)setValue(prefix+'Target',p&&p.targetTemp);
 const panel=byId(prefix),steps=p?.steps||[];
 if(JSON.stringify(readSteps(prefix))!==JSON.stringify(steps)){
  panel.querySelector('.steps').replaceChildren();
  panel.querySelector('.addStep').hidden=false;
  steps.forEach(step=>addStep(panel,step));
 }
}
function presetLabel(p){
 if(!p||!p.active)return ['cool','heat'].includes(state.mode)?'Ready · '+byId('mode').textContent:'Select Cool or Heat to start';
 const kind=p.kind=='weekend'?'Weekend':'Workday';
 const mode=(p.mode||'').toUpperCase();
 const action=p.action=='temp'?('→ '+p.targetTemp+'°C'):'→ Off';
 const end=p.endTime?' · '+p.endTime+' → '+(p.kind==='weekend'?p.endTargetTemp+'°C':'Off'):'';
 return kind+' '+mode+' '+(p.time||'--:--')+' '+action+end;
}
// Candidate brands by protocol family from IRremoteESP8266/SupportedProtocols.md.
const irBrands={
 BOSCH:'Bosch, Durastar',CARRIER:'Carrier, Surrey',COOLIX:'Beko, Midea',
 ELECTRA:'Electra, AEG, AUX, Centek, Electrolux, Frigidaire, Subtropic',
 FUJITSU:'Fujitsu, Fujitsu General, OGeneral',
 GREE:'Gree, Amana, Cooper & Hunter, EKOKAI, Green, RusClimate, Soleus Air, Ultimate, Vailland',
 HAIER:'Haier, Daichi, Mabe',KELON:'Kelon, Hisense',KELVINATOR:'Kelvinator, Gree, Sharp',
 LG:'LG, General Electric',MIDEA:'Midea, Comfee, Danby, Kaysun, Keystone, Lennox, MrCool, Pioneer System, Trotec',
 MIRAGE:'Mirage, Maxell, Tronitechnik',MITSUBISHI:'Mitsubishi Electric',MITSUBISHI_HEAVY:'Mitsubishi Heavy Industries',
 NEOCLIMA:'Neoclima, Soleus Air',TCL:'TCL, Daewoo, Electrolux, Leberg, Teknopoint',
 TECO:'Alaska',TOSHIBA:'Toshiba, Carrier',TROTEC:'Trotec, Duux'
};
function irTimings(sequence){
 const details=document.createElement('details'),label=document.createElement('summary');
 const text=document.createElement('textarea'),copy=document.createElement('button');
 label.textContent='Raw pulses (µs)';
 text.readOnly=true;
 text.setAttribute('aria-label','Pulse durations in microseconds');
 copy.textContent='Copy pulses';
 copy.hidden=true;
 copy.onclick=async()=>{
  text.select();
  try{
   if(navigator.clipboard)await navigator.clipboard.writeText(text.value);
   else if(!document.execCommand('copy'))throw new Error();
   notify('Pulses copied');
  }catch{notify('Select and copy the pulse data');}
 };
 let loading=false;
 details.ontoggle=async()=>{
  if(!details.open||loading||!copy.hidden)return;
  loading=true;
  text.value='Loading…';
  try{
   const raw=await api('/api/ir/raw?sequence='+sequence);
   text.value=raw.durationsUs.join(', ');
   label.textContent='Raw pulses (µs) · '+raw.durationsUs.length;
   copy.hidden=false;
  }catch(error){text.value=error.message;}
  finally{loading=false;}
 };
 details.append(label,text,copy);
 return details;
}
function irMessage(event,protocol){
 const row=document.createElement('article');
 const head=document.createElement('div');
 head.className='irHead';
 const time=event.timestamp?event.timestamp.replace('T',' '):'Uptime '+Math.floor(event.lastMs/1000)+'s';
 const name=document.createElement('strong');
 name.textContent=event.noise?'Unknown':event.protocol;
 const match=document.createElement('span');
 const same=event.acDecoded&&event.protocol===protocol;
 match.textContent=event.error||(!event.acDecoded?'No AC match':same?'Protocol match':'Differs from '+protocol);
 if(event.partial)match.className='error';
 if(event.recovered)match.textContent='Recovered · '+match.textContent;
 if(same)match.className='ok';
 head.append(time,name,match);
 row.append(head);
 if(event.acDecoded){
  const family=event.protocol.replace(/(_AC|_?\d).*$/,'');
  row.append('Possible brands · '+(irBrands[family]||family));
 }
 const data=document.createElement('code');
 data.textContent=[event.bits?event.bits+' bit':'','rawlen '+event.rawlen,event.hex].filter(Boolean).join(' · ');
 row.append(data);
 if(event.acDecoded&&event.summary){
  const details=document.createElement('details'),label=document.createElement('summary');
  label.textContent='Decoded state';
  details.append(label,event.summary);
  row.append(details);
 }
 row.append(irTimings(event.sequence));
 return row;
}
let currentIr,irHistoryKey='',irLoading=false;
async function refreshIrMessages(){
 if(!currentIr||irLoading||!byId('advancedPage').classList.contains('active'))return;
 const {protocol,rxSequence}=currentIr;
 const key=protocol+'/'+rxSequence;
 if(key===irHistoryKey)return;
 irLoading=true;
 try{
  const events=rxSequence?(await api('/api/ir')).queue.events.slice(0,3):[];
  const list=byId('irMessages');
  list.replaceChildren(...events.map(event=>irMessage(event,protocol)));
  if(!events.length)list.textContent='No IR messages';
  irHistoryKey=key;
 }catch(error){
  byId('irMessages').textContent='Unable to load IR messages';
  irHistoryKey='';
 }finally{
  irLoading=false;
  if(currentIr.protocol!==protocol||currentIr.rxSequence!==rxSequence)refreshIrMessages();
 }
}
function renderDebugMsg(s){
 currentIr=s.ir;
 refreshIrMessages();
 const msgs=(s.espnow&&s.espnow.debugMsg)||[];
 document.getElementById('debugMsg').textContent=msgs.length?msgs.join('\n'):'No ESP-NOW messages';
}
function setConfigStatus(message,kind=''){
 const el=document.getElementById('configStatus'); el.textContent=message; el.className='configStatus'+(kind?' '+kind:'');
}
function configJsonError(error,text){
 const message=error&&error.message?error.message:String(error); const match=message.match(/position\s+(\d+)/i);
 if(!match)return message;
 const position=Math.min(Number(match[1]),text.length); const before=text.slice(0,position); const lines=before.split('\n');
 return 'JSON error at line '+lines.length+', column '+(lines[lines.length-1].length+1)+': '+message;
}
function parseConfigEditor(showValid=true){
 const text=document.getElementById('configEditor').value;
 try{
  const value=JSON.parse(text);
  if(!value||Array.isArray(value)||typeof value!=='object')throw new Error('The JSON root must be an object');
  if(showValid)setConfigStatus('JSON syntax is valid','ok');
  return value;
 }catch(error){
  setConfigStatus(configJsonError(error,text),'error');
  return null;
 }
}
async function loadConfigEditor(){
 setConfigStatus('Loading config.json...');
 const response=await fetch('/api/config-file',{cache:'no-store'}); const text=await response.text();
 if(!response.ok){
  let message=text; try{const data=JSON.parse(text); message=data.error||message;}catch(e){}
  throw new Error(message);
 }
 document.getElementById('configEditor').value=text; configEditorLoaded=true;
 parseConfigEditor(true);
}
async function toggleConfigEditor(){
 const wrap=document.getElementById('configEditorWrap'); const button=document.getElementById('toggleConfigFile'); const opening=wrap.hidden;
 wrap.hidden=!opening; button.textContent=opening?'Hide config.json':'Edit config.json';
 if(opening&&!configEditorLoaded){
  try{await loadConfigEditor();}catch(error){setConfigStatus(error.message,'error');}
 }
}
function formatConfigEditor(){
 const value=parseConfigEditor(false); if(!value)return;
 document.getElementById('configEditor').value=JSON.stringify(value,null,2)+'\n';
 setConfigStatus('JSON syntax is valid and formatting has been applied','ok');
}
async function saveConfigEditor(){
 if(!parseConfigEditor(false))return;
 const button=document.getElementById('saveConfigFile'); button.disabled=true; setConfigStatus('Saving and hot-loading...');
 try{
  const result=await apiRequest('/api/config-file',{method:'POST',headers:{'Content-Type':'application/json'},body:document.getElementById('configEditor').value});
  await loadConfigEditor(); await refresh();
  setConfigStatus(result.wifiRestartRequired?'Saved and hot-loaded. Wi-Fi changed; restart is required.':'Saved and hot-loaded successfully.','ok');
 }catch(error){setConfigStatus(error.message,'error');}
 finally{button.disabled=false;}
}
async function restartDevice(){
 if(!confirm('Restart IRStation now? Unsaved editor changes will be lost.'))return;
 const button=document.getElementById('restartDevice'); button.disabled=true;
 try{
  await apiRequest('/api/restart',{method:'POST'}); setConfigStatus('Restart command sent. Reconnect in a few seconds.','ok');
  document.getElementById('net').textContent='Restarting';
  setTimeout(()=>location.reload(),5000);
 }catch(error){setConfigStatus(error.message,'error'); button.disabled=false;}
}
const firmwareForm=byId('firmwareForm');
firmwareForm.onsubmit=e=>{
 e.preventDefault();
 const file=byId('firmwareFile').files[0],password=byId('otaPassword');
 const status=byId('firmwareStatus'),progress=byId('firmwareProgress');
 const message=(text,kind='')=>{status.textContent=text;status.className='configStatus '+kind;};
 if(!file||!file.name.toLowerCase().endsWith('.bin')||file.size<4096||file.size>1966080)
  return message('Select an ESP32-C3 firmware.bin up to 1,966,080 bytes.','error');
 if(!confirm('Install '+file.name+' and restart IRStation? Any active preset will end. Keep the device powered on.'))return;
 const xhr=new XMLHttpRequest();
 xhr.open('POST','/api/firmware');
 xhr.setRequestHeader('Content-Type','application/octet-stream');
 xhr.setRequestHeader('Authorization','Basic '+btoa(String.fromCharCode(...new TextEncoder().encode('ota:'+password.value))));
 password.value='';
 xhr.responseType='json';
 xhr.timeout=180000;
 pending++;
 revision++;
 for(const field of firmwareForm.elements)field.disabled=true;
 progress.hidden=false;
 progress.value=0;
 message('Uploading…');
 xhr.upload.onprogress=event=>{
  progress.value=Math.floor(event.loaded*100/file.size);
  message(progress.value<100?'Uploading '+progress.value+'%':'Verifying firmware…');
 };
 xhr.onloadend=()=>{
  progress.hidden=true;
  if(xhr.status===200&&xhr.response?.restarting){
   message('Firmware installed. Restarting…','ok');
   byId('net').textContent='Restarting';
   const reconnect=async()=>{
    try{await api('/api/state');location.reload();}
    catch{message('Waiting for IRStation to reconnect…');setTimeout(reconnect,3000);}
   };
   setTimeout(reconnect,5000);
   return;
  }
  pending--;
  for(const field of firmwareForm.elements)field.disabled=false;
  message(xhr.response?.error||'Update interrupted. Check the device connection.','error');
 };
 xhr.send(file);
};
function render(s){
 const firstRender=!state;
 state=s.state;
 deviceTime=s.time||'';
 const panel=document.querySelector('.thermostat');
 panel.dataset.mode=state.mode;
 panel.dataset.off=!state.power;
 byId('power').setAttribute('aria-pressed',state.power);
 byId('powerText').textContent=state.power?'On':'Off';
 const mode=Array.from(byId('modes').children).find(b=>b.dataset.v===state.mode);
 byId('mode').replaceChildren(...(mode?[mode.firstChild.cloneNode(true),mode.textContent]:[state.mode]));
 byId('swing').setAttribute('aria-checked',state.swing);
 byId('light').setAttribute('aria-checked',state.displayLight);
 byId('net').classList.add('online');
 setupActive=s.device.wifi==='ap';
 byId('net').textContent=s.device.wifi==='ap'?'Access point':'Connected';
 byId('ip').textContent='IP '+s.device.ip;
 const mdns=s.device.mdns||{}; document.getElementById('mdns').textContent=mdns.ready?('mDNS '+mdns.hostname+'.local'):'mDNS unavailable';
 document.getElementById('rssi').textContent='RSSI '+s.device.rssi; document.getElementById('channel').textContent='CH '+((s.espnow&&s.espnow.channel)||'--'); document.getElementById('proto').textContent='Protocol '+s.ir.protocol+'/'+s.ir.model;
 const protocolSelect=document.getElementById('protocolSelect'); if(protocolSelect.options.length) protocolSelect.value=s.ir.protocol;
 renderModelSelect(s.ir.protocol,s.ir.model);
 renderBacklight(s);
 renderCaps(s);
 mark('#modes',state.mode); mark('#fans',state.fan);
 const preset=s.preset||{}, weekday=preset.profiles?.weekday||{}, weekend=preset.profiles?.weekend||{};
 if(!draft){
  fillPresetProfile('wdCool',weekday.cool,false); fillPresetProfile('wdHeat',weekday.heat,false); fillPresetProfile('weCool',weekend.cool,true); fillPresetProfile('weHeat',weekend.heat,true);
 }
 byId('editPreset').disabled=false;
 if(firstRender)selectProfile((preset.kind==='weekend'?'we':'wd')+(state.mode==='heat'?'Heat':'Cool'));
 else if(!profiles.hidden)previewProfile();
 document.getElementById('presetNote').textContent=presetLabel(preset); byId('cancelPreset').hidden=!preset.active;
 for(const [id,kind] of [['runWeekday','weekday'],['runWeekend','weekend']]){
  byId(id).disabled=!['cool','heat'].includes(state.mode);
  byId(id).classList.toggle('active',!!preset.active&&preset.kind===kind);
 }
 const rx=s.ir.rx||{};
 byId('irrx').textContent=s.ir.learningBlocked?'Partial decode. Press the remote again.':
  rx.acDecoded?rx.protocol+' AC '+rx.summary:'No signal';
 byId('applyIr').disabled=s.ir.learningBlocked||!rx.acDecoded;
 document.getElementById('wifiPanel').style.display=(s.device.wifi=='ap'||s.config.wifiRestartRequired)?'block':'none'; document.getElementById('wifiNote').textContent=s.config.wifiRestartRequired?'Saved. Wait 10s, then reboot to use the new Wi-Fi.':'AP mode setup';
 document.getElementById('restartDevice').classList.toggle('restartNeeded',!!s.config.wifiRestartRequired);
 renderDebugMsg(s);
}
let setupActive=false, lastSetupInput=0;
document.addEventListener('input',()=>{
 const now=Date.now();
 if(!setupActive||now-lastSetupInput<10000)return;
 lastSetupInput=now;
 fetch('/api/setup-activity',{method:'POST'}).catch(()=>{});
});
let revision=0, pending=0;
async function refresh(){
 if(pending)return;
 const request=++revision;
 try{
  const data=await api('/api/state');
  if(request===revision)render(data);
 }catch(error){
  if(request!==revision)return;
  byId('net').classList.remove('online');
  byId('net').textContent='Offline';
 }
}
async function command(path){
 revision++;
 pending++;
 try{render(await api(path));return true;}
 catch(error){notify(error.message);return false;}
 finally{
  pending--;
  if(!pending&&state&&!dragging)showTemperature(state.temp);
 }
}
function control(q){return command('/api/control?'+q);}
async function saveBacklight(query){
 try{render(await api('/api/config?'+query)); setBacklightStatus('Updated. Saving automatically.','ok');}
 catch(error){setBacklightStatus(error.message,'error'); await refresh();}
}
function setBacklightBrightness(key,v){const b=updateBacklightUi(key,v); return saveBacklight(key+'='+b);}
function presetConfigQuery(){
 const ids=['wdCoolTemp','wdCoolTime','wdHeatTemp','wdHeatTime','weCoolTemp','weCoolTime','weCoolTarget','weHeatTemp','weHeatTime','weHeatTarget'];
 const args=new URLSearchParams();
 ids.forEach(id=>args.set(id,byId(id).value));
 presetKeys.forEach(key=>args.set(key+'Steps',JSON.stringify(readSteps(key))));
 return args.toString();
}
document.getElementById('power').onclick=()=>command('/api/power?value=toggle');
document.getElementById('up').onclick=()=>command('/api/temp?delta=1');
document.getElementById('down').onclick=()=>command('/api/temp?delta=-1');
document.querySelectorAll('#modes button').forEach(b=>b.onclick=()=>control('mode='+b.dataset.v));
document.querySelectorAll('#fans button').forEach(b=>b.onclick=()=>control('fan='+b.dataset.v));
byId('swing').onclick=()=>state&&control('swing='+(state.swing?'off':'on'));
byId('light').onclick=()=>state&&control('light='+(state.displayLight?'off':'on'));
document.getElementById('backlightControls').innerHTML=Object.entries(BACKLIGHT_FIELDS).map(([key,field])=>
 '<div data-backlight="'+key+'"><div class="label">'+field.label+'</div><div class="step"><button data-delta="-5" aria-label="Decrease '+field.label+'">-</button><div class="value" id="'+key+'Value">--%</div><button data-delta="5" aria-label="Increase '+field.label+'">+</button></div><input class="backlightSlider" id="'+key+'Slider" aria-label="'+field.label+' brightness" type="range" min="0" max="100" step="1"></div>'
).join('');
document.querySelectorAll('[data-backlight]').forEach(row=>{
 const key=row.dataset.backlight;
 row.querySelectorAll('button').forEach(b=>b.onclick=()=>setBacklightBrightness(key,backlightValue(key)+Number(b.dataset.delta)));
 const slider=row.querySelector('input'); slider.oninput=e=>updateBacklightUi(key,e.target.value); slider.onchange=e=>setBacklightBrightness(key,e.target.value);
});
['nightStart','nightEnd'].forEach(key=>document.getElementById(key).onchange=e=>{
 if(e.target.checkValidity())saveBacklight(key+'='+encodeURIComponent(e.target.value));
 else setBacklightStatus('Use a valid time in HH:MM format.','error');
});
document.getElementById('protocolSelect').onchange=e=>command('/api/config?protocol='+encodeURIComponent(e.target.value));
document.getElementById('modelSelect').onchange=e=>command('/api/config?model='+encodeURIComponent(e.target.value));
byId('applyIr').onclick=async()=>{
 if(!await command('/api/ir/apply?sequence='+currentIr.rx.sequence))await refresh();
};
document.getElementById('runWeekday').onclick=()=>command('/api/preset/run?kind=weekday');
document.getElementById('runWeekend').onclick=()=>command('/api/preset/run?kind=weekend');
document.getElementById('cancelPreset').onclick=()=>command('/api/preset/cancel');
document.getElementById('saveWifi').onclick=()=>command('/api/config?ssid='+encodeURIComponent(document.getElementById('ssid').value)+'&password='+encodeURIComponent(document.getElementById('password').value));
document.getElementById('toggleConfigFile').onclick=toggleConfigEditor;
document.getElementById('formatConfig').onclick=formatConfigEditor;
document.getElementById('reloadConfigFile').onclick=()=>loadConfigEditor().catch(error=>setConfigStatus(error.message,'error'));
document.getElementById('saveConfigFile').onclick=saveConfigEditor;
document.getElementById('restartDevice').onclick=restartDevice;
document.getElementById('configEditor').oninput=()=>{
 clearTimeout(configValidationTimer);
 configValidationTimer=setTimeout(()=>parseConfigEditor(true),250);
};
document.querySelectorAll('[data-page]').forEach(el=>el.onclick=()=>selectPage(el.dataset.page));
selectPage(savedPage(),false);
loadProtocols().then(refresh).catch(refresh); setInterval(refresh,5000);
</script>
</body>
</html>
)HTML";
