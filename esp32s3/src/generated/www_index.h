/**
 * GuitarOS Chrome Edition - live web studio.
 * Deployed by storage_manager to /system/www/index.html on first boot.
 * Liquid Chrome styling, WebSocket live control (ws://host:81), XHR
 * uploads with progress bars into /music /drums /samples /avatars,
 * file browser with delete. REST fallback: POST /api/cmd, GET /api/state.
 */
#pragma once

static const char INDEX_HTML[] = R"html(<!DOCTYPE html>
<html lang="en"><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>GuitarOS Chrome Studio</title>
<style>
:root{--bg:#000;--card:#1a1a1a;--card2:#2a2a2a;--edge:#4a4a4a;--txt:#fff;--silver:#c0c0c0;--dim:#a0a0a0;--hi:#e0e0e0}
*{box-sizing:border-box;margin:0;padding:0;font-family:system-ui,Segoe UI,Roboto,sans-serif;-webkit-tap-highlight-color:transparent}
body{background:var(--bg);color:var(--txt);padding:14px;max-width:560px;margin:0 auto;user-select:none}
h1{font-size:22px;letter-spacing:2px;background:linear-gradient(90deg,#fff,#8a8a8a);-webkit-background-clip:text;background-clip:text;color:transparent;margin:2px 0}
.sub{color:var(--dim);font-size:12px;letter-spacing:1px;margin-bottom:12px}
nav{display:flex;gap:8px;margin-bottom:14px}
nav button{flex:1;background:var(--card);border:1px solid var(--edge);color:var(--silver);padding:10px 0;border-radius:20px;font-size:13px;cursor:pointer;letter-spacing:1px}
nav button.on{background:linear-gradient(180deg,#fff,#b8b8b8);color:#0a0a0a;border-color:#fff}
.card{background:linear-gradient(180deg,var(--card2),var(--card));border:1px solid var(--edge);border-radius:16px;padding:14px;margin-bottom:12px;box-shadow:0 6px 18px rgba(0,0,0,.5);border-top:1px solid #6a6a6a;border-left:1px solid #555}
.card h2{font-size:12px;color:var(--hi);letter-spacing:2px;margin-bottom:10px}
.row{display:flex;gap:10px;align-items:center;margin:8px 0}
label{font-size:12px;color:var(--dim);min-width:88px}
input[type=range]{flex:1;-webkit-appearance:none;height:14px;border-radius:7px;background:#101010;border:1px solid var(--edge);outline:none}
input[type=range]::-webkit-slider-thumb{-webkit-appearance:none;width:26px;height:26px;border-radius:50%;background:linear-gradient(180deg,#fff,#b0b0b0);border:1px solid #808080;box-shadow:0 2px 6px #000}
.val{font-size:13px;color:var(--hi);min-width:48px;text-align:right}
.seg{display:flex;gap:6px;flex:1}
.seg button{flex:1;background:var(--card);border:1px solid var(--edge);color:var(--silver);padding:10px 0;border-radius:16px;font-size:13px;cursor:pointer}
.seg button.on{background:#fff;color:#0a0a0a;border-color:#fff;font-weight:600}
.kv{display:flex;justify-content:space-between;font-size:13px;padding:6px 0;border-bottom:1px solid #222}
.kv b{font-weight:500;color:var(--hi)}
select,input[type=text]{background:#0d0d0d;border:1px solid var(--edge);color:var(--txt);padding:10px;border-radius:12px;font-size:14px}
.dirsel{display:flex;gap:6px;margin-bottom:8px;flex-wrap:wrap}
.dirsel button{background:var(--card);border:1px solid var(--edge);color:var(--silver);padding:8px 12px;border-radius:14px;font-size:12px;cursor:pointer}
.dirsel button.on{background:#fff;color:#0a0a0a;border-color:#fff}
.uprow{display:flex;gap:8px;align-items:center;flex-wrap:wrap}
input[type=file]{background:#0d0d0d;border:1px solid var(--edge);color:var(--dim);padding:8px;border-radius:12px;font-size:12px;max-width:100%}
button.act{background:linear-gradient(180deg,#fff,#b8b8b8);border:0;color:#0a0a0a;padding:10px 16px;border-radius:18px;font-weight:600;cursor:pointer}
table{width:100%;border-collapse:collapse;font-size:13px;margin-top:8px}
td,th{padding:7px 6px;text-align:left;border-bottom:1px solid #222}
th{color:var(--dim);letter-spacing:1px;font-weight:500}
td a{color:var(--silver);text-decoration:none;cursor:pointer}
.bar{height:10px;background:#0d0d0d;border-radius:5px;overflow:hidden;margin:8px 0;border:1px solid #2a2a2a}
.bar i{display:block;height:100%;width:0;background:linear-gradient(90deg,#7a7a7a,#fff);transition:width .2s}
#msg{position:fixed;bottom:14px;left:50%;transform:translateX(-50%);background:#fff;color:#0a0a0a;padding:9px 18px;border-radius:20px;font-size:13px;display:none;z-index:9;box-shadow:0 4px 16px rgba(255,255,255,.2)}
.dot{display:inline-block;width:9px;height:9px;border-radius:50%;background:#555;margin-right:6px}
.dot.on{background:#fff;box-shadow:0 0 8px rgba(255,255,255,.8)}
</style></head><body>
<h1>GUITAROS CHROME</h1>
<div class="sub">LIVE STUDIO - HELLO KITTY CHROME EDITION</div>
<nav>
<button id="t0" onclick="tab(0)" class="on">LIVE</button>
<button id="t1" onclick="tab(1)">LIBRARY</button>
<button id="t2" onclick="tab(2)">SETLIST</button>
<button id="t3" onclick="tab(3)">FW</button>
<button id="t4" onclick="tab(4)">INFO</button>
</nav>

<div id="p0">
  <div class="card"><h2><span class="dot" id="wsdot"></span>LIVE CONTROL</h2>
    <div class="row"><label>Master vol</label><input type="range" id="vol" min="0" max="100" oninput="send({vol:this.value/100})"><span class="val" id="volV">--</span></div>
    <div class="row"><label>Screen</label><input type="range" id="br" min="10" max="255" oninput="send({bright:+this.value})"><span class="val" id="brV">--</span></div>
    <div class="row"><label>Killswitch</label><div class="seg" id="ksSeg">
      <button data-k="live" onclick="ks(this)">LIVE</button>
      <button data-k="strobe" onclick="ks(this)">STROBE</button>
      <button data-k="mute" onclick="ks(this)">MUTE</button></div></div>
    <div class="row"><label>BPM</label><input type="range" id="bpm" min="40" max="240" oninput="send({bpm:+this.value})"><span class="val" id="bpmV">--</span></div>
    <div class="row"><label>LED mode</label><select id="ledMode" onchange="send({ledMode:+this.value})">
      <option value="0">Off</option><option value="1">Reactive</option><option value="2">Spectrum</option>
      <option value="3">Fire</option><option value="4">Neon</option><option value="5">Strobe</option><option value="6">Calm</option></select></div>
    <div class="row"><label>LED bright</label><input type="range" id="ledB" min="5" max="255" oninput="send({ledBright:+this.value})"><span class="val" id="ledBV">--</span></div>
    <div class="row"><label>Monitor TX</label><div class="seg">
      <button id="espBtn" onclick="send({espnow:st.espnow?0:1})">ESP-NOW TX</button></div>
      <span class="val" id="espV">--</span></div>
    <div class="kv" style="margin-top:8px"><span>Now playing</span><b id="ttl">-</b></div>
    <div class="bar"><i id="prog" style="width:0%"></i></div>
  </div>
</div>

<div id="p1" style="display:none">
  <div class="card"><h2>UPLOAD & FILES</h2>
    <div class="dirsel">
      <button data-d="/music" onclick="selDir(this)" class="on">MUSIC</button>
      <button data-d="/drums" onclick="selDir(this)">DRUMS</button>
      <button data-d="/samples" onclick="selDir(this)">SAMPLES</button>
      <button data-d="/avatars" onclick="selDir(this)">AVATARS</button>
    </div>
    <div class="uprow"><input type="file" id="f" multiple><button class="act" onclick="upload()">UPLOAD</button></div>
    <div class="bar"><i id="upBar" style="width:0%"></i></div>
    <div class="small" id="upTxt" style="color:var(--dim);font-size:11px">pick files, then UPLOAD - progress per file</div>
    <table id="files"><thead><tr><th>NAME</th><th>SIZE</th><th></th></tr></thead><tbody></tbody></table>
  </div>
</div>

<div id="p2" style="display:none">
  <div class="card"><h2>SETLIST EDITOR</h2>
    <div class="small">Format: {"songs":[{"name","tuning"(0-4: B STD, DROP A, DROP G, DROP F#, CHROM),"bpm","ledMode"(0-6),"ledBright","track"}]}</div>
    <textarea id="sl" style="width:100%;height:220px;background:#0d0d0d;color:var(--txt);border:1px solid var(--edge);border-radius:12px;padding:10px;font-family:monospace;font-size:12px;margin-top:8px"></textarea>
    <div class="row" style="margin-top:8px">
      <button class="act" onclick="saveSetlist()">SAVE SETLIST</button>
      <button class="act2" onclick="loadSetlist()">RELOAD</button>
    </div>
  </div>
</div>

<div id="p3" style="display:none">
  <div class="card"><h2>FIRMWARE UPDATE</h2>
    <div class="small">Drag firmware.bin here (built by <b>pio run</b>: .pio/build/guitaros_s3/firmware.bin).
    The device flashes into the spare OTA slot and reboots automatically.
    The guitar screen shows progress - <b>do not power off</b> while flashing.
    If the new firmware fails to boot, power-cycle three times to roll back.</div>
    <div class="uprow" style="margin-top:10px"><input type="file" id="fwfile" accept=".bin">
    <button class="act" onclick="flashFw()">FLASH</button></div>
    <div class="bar"><i id="fwBar" style="width:0%"></i></div>
    <div class="small" id="fwTxt">waiting for file</div>
  </div>
</div>

<div id="p4" style="display:none">
  <div class="card"><h2>DEVICE</h2><div id="info">...</div></div>
  <div class="card"><h2>FOLDER MAP</h2>
  <div class="card"><h2>FOLDER MAP</h2>
    <div class="kv"><span>Music</span><b>/music</b></div>
    <div class="kv"><span>Drum loops</span><b>/drums</b></div>
    <div class="kv"><span>Sample pads</span><b>/samples</b></div>
    <div class="kv"><span>Avatar sprites</span><b>/avatars/&lt;profile&gt;/</b></div>
    <div class="kv"><span>OTA</span><b>gutaria / gutaria</b></div>
  </div>
</div>

<div id="msg"></div>
<script>
let st={}, cur='/music', ws=null, wsTimer=0;
function $(i){return document.getElementById(i)}
function toast(t){const m=$('msg');m.textContent=t;m.style.display='block';clearTimeout(m._t);m._t=setTimeout(()=>m.style.display='none',2000)}
function tab(n){for(let i=0;i<5;i++){$('p'+i).style.display=i==n?'block':'none';$('t'+i).className=i==n?'on':''} if(n==1)list(cur)}
/* ---- WebSocket live link ---- */
function wsConnect(){
 try{ws=new WebSocket('ws://'+location.hostname+':81');
 ws.onopen=()=>{$('wsdot').classList.add('on')};
 ws.onclose=()=>{$('wsdot').classList.remove('on');wsTimer=setTimeout(wsConnect,1500)};
 ws.onmessage=e=>{try{st=JSON.parse(e.data);paint()}catch(_){}};
 }catch(e){setTimeout(wsConnect,1500)}
}
function send(o){if(ws&&ws.readyState==1)ws.send(JSON.stringify(o));else fetch('/api/cmd',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(o)})}
function paint(){
 $('vol').value=st.master*100;$('volV').textContent=Math.round(st.master*100)+'%';
 $('br').value=st.bright;$('brV').textContent=st.bright;
 $('bpm').value=st.bpm;$('bpmV').textContent=st.bpm;
 $('ledMode').value=st.ledMode;$('ledB').value=st.ledBright;$('ledBV').textContent=st.ledBright;
 $('ttl').textContent=st.playing?(st.title||'track'):'-';
 $('prog').style.width=(st.len?Math.round(st.pos*100/st.len):0)+'%';
 $('espV').textContent=st.espnow?'ON':'OFF';
 $('espBtn').classList.toggle('on',!!st.espnow);
 document.querySelectorAll('#ksSeg button').forEach(b=>{
   const on=(b.dataset.k=='mute'&&st.latch)||(b.dataset.k=='strobe'&&st.strobe)||(b.dataset.k=='live'&&!st.latch&&!st.strobe);
   b.classList.toggle('on',on)});
 $('info').innerHTML=
  '<div class="kv"><span>Battery</span><b>'+st.bat+'% ('+(st.mv/1000).toFixed(2)+' V)'+(st.eco?' ECO':'')+'</b></div>'+
  '<div class="kv"><span>Storage</span><b>'+(st.sd?'SD card':'LittleFS')+'</b></div>';
}
function ks(b){send({ks:b.dataset.k})}
/* ---- library ---- */
function selDir(b){document.querySelectorAll('.dirsel button').forEach(x=>x.classList.remove('on'));b.classList.add('on');cur=b.dataset.d;list(cur)}
async function list(p){
 try{const d=await(await fetch('/api/files?dir='+encodeURIComponent(p))).json();
 const tb=$('files').querySelector('tbody');tb.innerHTML='';
 d.sort((a,b)=>(b.dir-a.dir)||a.name.localeCompare(b.name));
 for(const e of d){
 const tr=document.createElement('tr');
 const path=(p=='/'?'':p)+'/'+e.name;
 const name=e.dir?'<a onclick="list(\''+path+'\')">[DIR] '+e.name+'</a>':e.name;
 tr.innerHTML='<td>'+name+'</td><td style="color:var(--dim)">'+(e.dir?'':(e.size/1024).toFixed(1)+' KB')+'</td>'+
 '<td><a onclick="del(\''+path+'\')">delete</a></td>';
 tb.appendChild(tr)}}catch(e){toast('list error')}}
function up(){const i=cur.lastIndexOf('/');list(i<=0?'/':cur.slice(0,i))}
async function del(p){if(!confirm('Delete '+p+'?'))return;await fetch('/api/delete?path='+encodeURIComponent(p),{method:'POST'});list(cur)}
function flashFw(){
 const f=$('fwfile').files;if(!f.length)return toast('choose firmware.bin first');
 const fd=new FormData();fd.append('file',f[0],f[0].name);
 const xhr=new XMLHttpRequest();
 xhr.open('POST','/api/firmware');
 xhr.upload.onprogress=e=>{if(e.lengthComputable){$('fwBar').style.width=Math.round(e.loaded*100/e.total)+'%';$('fwTxt').textContent=f[0].name+' - '+Math.round(e.loaded*100/e.total)+'%'}};
 xhr.onload=()=>{ if(xhr.status==200){$('fwTxt').textContent='flashed - device reboots';toast('OTA OK - rebooting')} else {$('fwBar').style.width='0%';$('fwTxt').textContent='flash FAILED - device aborted'} };
 xhr.send(fd);
}
function upload(){
 const fs=$('f').files;if(!fs.length)return toast('choose files first');
 let done=0;
 for(const f of fs){
  const fd=new FormData();fd.append('file',f,f.name);
  const xhr=new XMLHttpRequest();
  xhr.open('POST','/upload?dir='+encodeURIComponent(cur));
  xhr.upload.onprogress=e=>{if(e.lengthComputable){$('upBar').style.width=Math.round(e.loaded*100/e.total)+'%';$('upTxt').textContent=f.name+' - '+Math.round(e.loaded*100/e.total)+'%'}};
  xhr.onload=()=>{done++;$('upTxt').textContent='uploaded '+done+'/'+fs.length;if(done==fs.length){$('upBar').style.width='0%';toast('upload complete');list(cur)}};
  xhr.send(fd);
 }}
tab(0);wsConnect();list(cur);
</script></body></html>)html";
