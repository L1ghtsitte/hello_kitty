/**
 * GuitarOS Chrome Edition embedded web console. Deployed by
 * storage_manager to /system/www/index.html on first boot; afterwards
 * the page is served straight from SD/LittleFS and can be edited
 * without reflashing. Uses only the endpoints served by
 * wireless_manager: /api/status, /api/files, /api/delete, /upload.
 */
#pragma once

static const char INDEX_HTML[] = R"html(<!DOCTYPE html>
<html lang="en"><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>GuitarOS Chrome Console</title>
<style>
:root{--bg:#000000;--card:#1a1a1a;--card2:#2a2a2a;--edge:#4a4a4a;--txt:#ffffff;--silver:#c0c0c0;--dim:#a0a0a0;--hi:#e0e0e0}
*{box-sizing:border-box;margin:0;padding:0;font-family:system-ui,Segoe UI,Roboto,sans-serif}
body{background:var(--bg);color:var(--txt);padding:16px;max-width:760px;margin:0 auto}
h1{font-size:24px;letter-spacing:2px;background:linear-gradient(90deg,#ffffff,#8a8a8a);-webkit-background-clip:text;background-clip:text;color:transparent;margin:4px 0 2px}
.sub{color:var(--dim);font-size:13px;margin-bottom:14px;letter-spacing:1px}
nav{display:flex;gap:8px;margin-bottom:14px;flex-wrap:wrap}
nav button{background:var(--card);border:1px solid var(--edge);color:var(--silver);padding:8px 16px;border-radius:20px;font-size:14px;cursor:pointer;letter-spacing:1px}
nav button.on{background:var(--txt);color:#0a0a0a;border-color:var(--txt)}
.card{background:linear-gradient(180deg,var(--card2),var(--card));border:1px solid var(--edge);border-radius:16px;padding:14px;margin-bottom:14px}
.card h2{font-size:14px;color:var(--hi);letter-spacing:2px;margin-bottom:10px}
.row{display:flex;gap:8px;flex-wrap:wrap;align-items:center;margin:6px 0}
button.act{background:linear-gradient(180deg,#ffffff,#b8b8b8);border:0;color:#0a0a0a;padding:8px 14px;border-radius:18px;cursor:pointer;font-weight:600}
button.act2{background:var(--card);border:1px solid var(--edge);color:var(--txt);padding:8px 14px;border-radius:18px;cursor:pointer}
input[type=text],input[type=password],input[type=file]{background:#0d0d0d;border:1px solid var(--edge);color:var(--txt);padding:8px 10px;border-radius:10px;font-size:14px}
table{width:100%;border-collapse:collapse;font-size:14px}
td,th{padding:7px 6px;text-align:left;border-bottom:1px solid #262626}
th{color:var(--dim);font-weight:500;letter-spacing:1px}
td a{color:var(--silver);text-decoration:none;cursor:pointer}
td a:hover{color:var(--txt)}
.small{color:var(--dim);font-size:12px}
.kv{display:flex;justify-content:space-between;padding:5px 0;font-size:14px;border-bottom:1px solid #1f1f1f}
.kv b{font-weight:500;color:var(--hi)}
.bar{height:8px;background:#0d0d0d;border-radius:4px;overflow:hidden;flex:1;margin:6px 0}
.bar i{display:block;height:100%;background:linear-gradient(90deg,#7a7a7a,#ffffff)}
#msg{position:fixed;bottom:16px;left:50%;transform:translateX(-50%);background:var(--txt);color:#0a0a0a;padding:9px 18px;border-radius:20px;font-size:13px;display:none;z-index:9;box-shadow:0 4px 18px rgba(255,255,255,.15)}
</style></head><body>
<h1>GUITAROS CHROME</h1>
<div class="sub">HELLO KITTY CHROME EDITION - BARITONE STATION</div>
<nav>
<button id="t0" onclick="tab(0)" class="on">STATUS</button>
<button id="t1" onclick="tab(1)">FILES</button>
<button id="t2" onclick="tab(2)">HELP</button>
</nav>

<div id="p0">
  <div class="card"><h2>LIVE STATUS</h2><div id="status">loading...</div></div>
</div>

<div id="p1" style="display:none">
  <div class="card"><h2>FILE MANAGER</h2>
    <div class="row"><span id="path" class="small">/music</span>
      <button class="act2" onclick="up()">UP</button>
      <button class="act2" onclick="reload()">RELOAD</button></div>
    <div class="row"><input type="file" id="f" multiple>
      <button class="act" onclick="upload()">UPLOAD HERE</button></div>
    <div class="small">Music: /music - Samples: /samples - Drum loops: /drums - Avatar frames: /avatars/&lt;profile&gt;/</div>
    <table id="files"><thead><tr><th>NAME</th><th>SIZE</th><th></th></tr></thead><tbody></tbody></table>
  </div>
</div>

<div id="p2" style="display:none">
  <div class="card"><h2>FOLDER MAP</h2>
    <div class="kv"><span>Background music</span><b>/music</b></div>
    <div class="kv"><span>One-shot sample pads</span><b>/samples</b></div>
    <div class="kv"><span>Rhythm drum loops</span><b>/drums</b></div>
    <div class="kv"><span>Avatar sprite sets</span><b>/avatars/&lt;profile&gt;/</b></div>
    <div class="kv"><span>System, config, records</span><b>/system</b></div>
  </div>
  <div class="card"><h2>AVATAR SPRITES</h2>
    <div class="small">Frames are .bmp or .bin (RGB565, any square side, auto-scaled).
    A profile.json in the avatar folder maps states (idle, smile, rage, solo,
    sleep, strobe) to frame lists. Turn the encoder knob inside the Avatar
    app to switch profiles.</div>
  </div>
  <div class="card"><h2>OTA FIRMWARE</h2>
    <div class="small">ArduinoOTA is active: host <b>gutaria</b>, password <b>gutaria</b>.</div>
  </div>
</div>

<div id="msg"></div>
<script>
let cur='/music';
function $(i){return document.getElementById(i)}
function toast(t){const m=$('msg');m.textContent=t;m.style.display='block';clearTimeout(m._t);m._t=setTimeout(()=>m.style.display='none',2200)}
async function jget(u){const r=await fetch(u);return await r.json()}
function tab(n){for(let i=0;i<3;i++){$('p'+i).style.display=i==n?'block':'none';$('t'+i).className=i==n?'on':''}
 if(n==0)st();if(n==1)list(cur)}
async function st(){
 try{const s=await jget('/api/status');
 $('status').innerHTML=
 '<div class="kv"><span>Host</span><b>'+s.host+'</b></div>'+
 '<div class="kv"><span>Storage</span><b>'+(s.sd?'SD card':'LittleFS fallback')+'</b></div>'+
 '<div class="kv"><span>Wi-Fi mode</span><b>'+['AP','STA','OFF'][s.wifiMode]+'</b></div>'+
 '<div class="kv"><span>IP</span><b>'+s.ip+'</b></div>'+
 '<div class="kv"><span>Bluetooth</span><b>'+(s.ble?'on':'off')+'</b></div>'+
 '<div class="kv"><span>Avatar profile</span><b>'+s.avatar+'</b></div>'+
 '<div class="bar"><i style="width:100%"></i></div>';
 }catch(e){$('status').textContent='communication error'}}
async function list(p){
 try{const d=await jget('/api/files?dir='+encodeURIComponent(p));cur=p;$('path').textContent=p;
 const tb=$('files').querySelector('tbody');tb.innerHTML='';
 d.sort((a,b)=>(b.dir-a.dir)||a.name.localeCompare(b.name));
 for(const e of d){
 const tr=document.createElement('tr');
 const name=e.dir?'<a onclick="list(\''+(p=='/'?'':p)+'/'+e.name+'\')">[DIR] '+e.name+'</a>':e.name;
 tr.innerHTML='<td>'+name+'</td><td class="small">'+(e.dir?'':(e.size/1024).toFixed(1)+' KB')+'</td>'+
 '<td><a class="small" onclick="del(\''+(p=='/'?'':p)+'/'+e.name+'\')">delete</a></td>';
 tb.appendChild(tr);}}catch(e){toast(e.message)}}
function up(){const i=cur.lastIndexOf('/');list(i<=0?'/':cur.slice(0,i))}
async function del(p){if(!confirm('Delete '+p+'?'))return;await fetch('/api/delete?path='+encodeURIComponent(p),{method:'POST'});list(cur)}
async function upload(){
 const fs=$('f').files;if(!fs.length)return toast('choose files first');
 for(const f of fs){
 const fd=new FormData();
 fd.append('file',f,f.name);
 const r=await fetch('/upload?dir='+encodeURIComponent(cur),{method:'POST',body:fd});
 if(!r.ok)return toast('upload failed: '+f.name);
 toast('uploaded '+f.name)}
 list(cur)}
function reload(){list(cur)}
tab(0);setInterval(()=>{if($('p0').style.display=='block')st()},3000);
</script></body></html>)html";
