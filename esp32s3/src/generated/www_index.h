/**
 * GuitarOS embedded web console. Deployed by storage_manager to
 * /system/www/index.html on the first boot; afterwards the site is served
 * straight from SD/LittleFS and can be edited without reflashing.
 */
#pragma once

static const char INDEX_HTML[] = R"html(<!DOCTYPE html>
<html lang="ru"><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>GuitarOS Console</title>
<style>
:root{--bg:#0b0b14;--card:#171724;--acc:#ff5fa2;--acc2:#37e6ff;--txt:#f4f4f8;--dim:#8a8aa0}
*{box-sizing:border-box;margin:0;padding:0;font-family:system-ui,Segoe UI,Roboto,sans-serif}
body{background:var(--bg);color:var(--txt);padding:14px;max-width:760px;margin:0 auto}
h1{font-size:22px;color:var(--acc);letter-spacing:1px;margin:6px 0 2px}
.sub{color:var(--dim);font-size:13px;margin-bottom:12px}
nav{display:flex;gap:8px;margin-bottom:14px;flex-wrap:wrap}
nav button{background:var(--card);border:1px solid #2a2a3d;color:var(--txt);padding:8px 14px;border-radius:10px;font-size:14px;cursor:pointer}
nav button.on{background:var(--acc);color:#141018;border-color:var(--acc)}
.card{background:var(--card);border:1px solid #2a2a3d;border-radius:14px;padding:14px;margin-bottom:14px}
.card h2{font-size:16px;color:var(--acc2);margin-bottom:10px}
.row{display:flex;gap:8px;flex-wrap:wrap;align-items:center;margin:6px 0}
button.act{background:var(--acc);border:0;color:#141018;padding:7px 12px;border-radius:8px;cursor:pointer;font-weight:600}
button.act2{background:#23233a;border:1px solid #34344f;color:var(--txt);padding:7px 12px;border-radius:8px;cursor:pointer}
input[type=text],input[type=password],select{background:#101020;border:1px solid #34344f;color:var(--txt);padding:7px 10px;border-radius:8px;font-size:14px;min-width:160px}
table{width:100%;border-collapse:collapse;font-size:14px}
td,th{padding:6px 4px;text-align:left;border-bottom:1px solid #23233a}
td a{color:var(--acc2);text-decoration:none;cursor:pointer}
.small{color:var(--dim);font-size:12px}
.kv{display:flex;justify-content:space-between;padding:4px 0;font-size:14px}
.bar{height:10px;background:#101020;border-radius:6px;overflow:hidden;flex:1}
.bar i{display:block;height:100%;background:linear-gradient(90deg,var(--acc),var(--acc2))}
label{font-size:13px;color:var(--dim)}
#msg{position:fixed;bottom:14px;left:50%;transform:translateX(-50%);background:var(--acc);color:#141018;padding:8px 16px;border-radius:20px;font-size:13px;display:none;z-index:9}
</style></head><body>
<h1>GUITAROS</h1>
<div class="sub">Hello Kitty / Cyber-Metal baritone station</div>
<nav>
<button id="t0" onclick="tab(0)" class="on">Статус</button>
<button id="t1" onclick="tab(1)">Файлы</button>
<button id="t2" onclick="tab(2)">Аватар</button>
<button id="t3" onclick="tab(3)">Настройки</button>
</nav>

<div id="p0">
  <div class="card"><h2>Живой статус</h2><div id="status">загрузка…</div></div>
  <div class="card"><h2>Быстрые команды</h2>
    <div class="row">
      <button class="act2" onclick="cmd({cmd:'stop'})">Стоп музыки</button>
      <button class="act2" onclick="cmd({cmd:'metro',on:true,bpm:140})">Метроном 140</button>
      <button class="act2" onclick="cmd({cmd:'metro',on:false})">Метроном выкл</button>
      <button class="act2" onclick="reboot()">Перезагрузка</button>
    </div>
  </div>
</div>

<div id="p1" style="display:none">
  <div class="card"><h2>Файловый менеджер</h2>
    <div class="row"><span id="path" class="small">/music</span>
      <button class="act2" onclick="up()">Наверх</button>
      <button class="act2" onclick="mkdir()">Новая папка</button>
      <button class="act2" onclick="reload()">Обновить</button></div>
    <div class="row"><input type="file" id="f" multiple>
      <button class="act" onclick="upload()">Загрузить сюда</button></div>
    <div class="small">Музыка: /music, сэмплы: /samples, лупы: /drums, кадры аватаров: /avatars/&lt;профиль&gt;/</div>
    <table id="files"><thead><tr><th>Имя</th><th>Размер</th><th></th></tr></thead><tbody></tbody></table>
  </div>
</div>

<div id="p2" style="display:none">
  <div class="card"><h2>Аватары</h2>
    <div class="row"><label>Профиль</label><select id="avsel"></select>
      <button class="act" onclick="applyAvatar()">Применить</button></div>
    <div class="row"><input type="file" id="avfile" multiple>
      <button class="act2" onclick="uploadAvatar()">Загрузить кадры в профиль</button></div>
    <div class="small">Кадры: .bmp или .bin (RGB565 240x240). Профиль хранится в /avatars/&lt;профиль&gt;/. Файл profile.json описывает кадры по состояниям (idle, smile, rage, solo, sleep, strobe).</div>
    <textarea id="profjson" rows="8" style="width:100%;background:#101020;color:var(--txt);border:1px solid #34344f;border-radius:8px;padding:8px;margin-top:8px;font-family:monospace"></textarea>
    <div class="row"><button class="act2" onclick="saveProfile()">Сохранить profile.json</button></div>
  </div>
</div>

<div id="p3" style="display:none">
  <div class="card"><h2>Wi-Fi</h2>
    <div class="row"><label>Режим</label><select id="cwifi"><option value="0">Точка доступа</option><option value="1">Клиент (STA)</option><option value="2">Выключен</option></select></div>
    <div class="row"><label>SSID сети</label><input type="text" id="cssid"></div>
    <div class="row"><label>Пароль сети</label><input type="password" id="cpass"></div>
    <div class="row"><label>Имя точки</label><input type="text" id="caps"></div>
    <div class="row"><label>Пароль точки</label><input type="password" id="capp"></div>
  </div>
  <div class="card"><h2>Экран и звук</h2>
    <div class="kv"><span>Яркость</span><input type="text" id="cbr" style="width:70px"></div>
    <div class="kv"><span>Громкость общая (0..1)</span><input type="text" id="cmaster" style="width:70px"></div>
    <div class="kv"><span>Чувствительность гитары</span><input type="text" id="cgain" style="width:70px"></div>
    <div class="kv"><span>LED яркость</span><input type="text" id="cledb" style="width:70px"></div>
    <div class="kv"><span>LED режим (0 выкл,1 реактив,2 спектр,3 огонь,4 неон,5 строб,6 пульс)</span><input type="text" id="cledm" style="width:70px"></div>
  </div>
  <div class="card"><h2>Bluetooth</h2>
    <div class="kv"><span>Включён</span><select id="cbt"><option value="1">да</option><option value="0">нет</option></select></div>
    <div class="kv"><span>Имя BLE MIDI</span><input type="text" id="cbtname"></div>
    <div class="row"><button class="act" onclick="saveCfg()">Сохранить настройки</button></div>
    <div class="small">OTA прошивки: ArduinoOTA, хост guitaros.local, пароль guitaros</div>
  </div>
</div>

<div id="msg"></div>
<script>
let cur='/music';
function $(i){return document.getElementById(i)}
function toast(t){const m=$('msg');m.textContent=t;m.style.display='block';clearTimeout(m._t);m._t=setTimeout(()=>m.style.display='none',2200)}
async function api(u,o){const r=await fetch(u,o);if(!r.ok)throw new Error(await r.text());return r.status==200?r.json():null}
async function jget(u){const r=await fetch(u);return await r.json()}
function tab(n){for(let i=0;i<4;i++){$('p'+i).style.display=i==n?'block':'none';$('t'+i).className=i==n?'on':''}
 if(n==0)st();if(n==1)list(cur);if(n==2)avatars();if(n==3)cfg()}
async function st(){
 try{const s=await jget('/api/status');
 $('status').innerHTML=
 '<div class="kv"><span>Батарея</span><span>'+s.battery.pct+'% ('+s.battery.volt.toFixed(2)+' V)</span></div>'+
 '<div class="bar"><i style="width:'+s.battery.pct+'%"></i></div>'+
 '<div class="kv"><span>Wi-Fi</span><span>'+s.wifi.mode+' / '+s.wifi.ip+'</span></div>'+
 '<div class="kv"><span>Bluetooth</span><span>'+(s.bt.on?'on':'off')+(s.bt.connected?', подключён':'')+'</span></div>'+
 '<div class="kv"><span>Гитара (env)</span><span>'+(s.guitar.env*100).toFixed(0)+'%</span></div>'+
 '<div class="kv"><span>Нота</span><span>'+s.guitar.note+' ('+(s.guitar.pitch||0).toFixed(1)+' Hz, '+s.guitar.bpm.toFixed(0)+' BPM)</span></div>'+
 '<div class="kv"><span>Плеер</span><span>'+(s.player.title||'—')+'</span></div>'+
 '<div class="kv"><span>Хранилище</span><span>'+s.storage+'</span></div>';
 }catch(e){$('status').textContent='ошибка связи'}}
async function list(p){
 try{const d=await jget('/api/list?path='+encodeURIComponent(p));cur=p;$('path').textContent=p;
 const tb=$('files').querySelector('tbody');tb.innerHTML='';
 d.sort((a,b)=>(b.dir-a.dir)||a.name.localeCompare(b.name));
 for(const e of d){
 const tr=document.createElement('tr');
 const name=e.dir?'<a onclick="list(\''+(p=='/'?'':p)+'/'+e.name+'\')">[DIR] '+e.name+'</a>':e.name;
 tr.innerHTML='<td>'+name+'</td><td class="small">'+(e.dir?'':(e.size/1024).toFixed(1)+' KB')+'</td>'+
 '<td><a class="small" onclick="del(\''+(p=='/'?'':p)+'/'+e.name+'\')">удалить</a></td>';
 tb.appendChild(tr);}}catch(e){toast(e.message)}}
function up(){const i=cur.lastIndexOf('/');list(i<=0?'/':cur.slice(0,i))}
async function del(p){if(!confirm('Удалить '+p+'?'))return;await fetch('/api/delete?path='+encodeURIComponent(p));list(cur)}
async function mkdir(){const n=prompt('Имя папки');if(!n)return;await fetch('/api/mkdir?path='+encodeURIComponent(cur)+'&name='+encodeURIComponent(n));list(cur)}
async function upload(){
 const fs=$('f').files;if(!fs.length)return toast('выберите файлы');
 for(const f of fs){const fd=new FormData();fd.append('file',f,f.name);
 await fetch('/api/upload?path='+encodeURIComponent(cur),{method:'POST',body:fd});toast('загружен '+f.name)}
 list(cur)}
async function avatars(){const d=await jget('/api/avatars');const s=$('avsel');s.innerHTML='';
 for(const a of d){const o=document.createElement('option');o.value=a;o.textContent=a;s.appendChild(o)}
 if(d.length)loadProfile(d[0]);}
async function loadProfile(name){$('profjson').value='{}';
 try{const t=await fetch('/api/file?path='+encodeURIComponent('/avatars/'+name+'/profile.json'));
 if(t.ok)$('profjson').value=await t.text()}catch(e){}}
async function applyAvatar(){const n=$('avsel').value;await fetch('/api/avatar',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({profile:n})});toast('аватар: '+n)}
async function uploadAvatar(){const fs=$('avfile').files;const n=$('avsel').value;if(!fs.length)return toast('выберите файлы');
 for(const f of fs){const fd=new FormData();fd.append('file',f,f.name);
 await fetch('/api/upload?path='+encodeURIComponent('/avatars/'+n),{method:'POST',body:fd})}
 toast('кадры загружены в '+n)}
async function saveProfile(){const n=$('avsel').value;
 await fetch('/api/writefile?path='+encodeURIComponent('/avatars/'+n+'/profile.json'),{method:'POST',headers:{'Content-Type':'application/json'},body:$('profjson').value});
 toast('profile.json сохранён');}
async function cfg(){const c=await jget('/api/config');
 $('cwifi').value=c.wifi.mode;$('cssid').value=c.wifi.staSsid;$('cpass').value=c.wifi.staPass;
 $('caps').value=c.wifi.apSsid;$('capp').value=c.wifi.apPass;$('cbt').value=c.bt.enabled?1:0;
 $('cbtname').value=c.bt.name;$('cbr').value=c.screen.brightness;$('cmaster').value=c.audio.master;
 $('cgain').value=c.guitar.gain;$('cledb').value=c.led.brightness;$('cledm').value=c.led.mode;}
async function saveCfg(){
 const body={wifi:{mode:+$('cwifi').value,staSsid:$('cssid').value,staPass:$('cpass').value,apSsid:$('caps').value,apPass:$('capp').value},
 bt:{enabled:$('cbt').value=='1',name:$('cbtname').value},
 screen:{brightness:+$('cbr').value},audio:{master:+$('cmaster').value},
 guitar:{gain:+$('cgain').value},led:{brightness:+$('cledb').value,mode:+$('cledm').value}};
 await fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)});
 toast('настройки сохранены')}
async function cmd(b){await fetch('/api/cmd',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(b)});toast('ок')}
async function reboot(){if(!confirm('Перезагрузить устройство?'))return;await cmd({cmd:'reboot'})}
function reload(){list(cur)}
tab(0);setInterval(()=>{if($('p0').style.display=='block')st()},3000);
</script></body></html>)html";
