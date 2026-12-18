// =============================================================================
//  WebPage.h — page de pilotage servie sur http://192.168.4.1 (embarquée dans
//  le firmware : rien à téléverser). Le jeu est dessiné par l'ESP32, la page
//  affiche le flux et envoie les commandes à l'API.
// =============================================================================
#pragma once

static const char kIndexHtml[] = R"HTML(<!DOCTYPE html>
<html lang="fr"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,user-scalable=no">
<title>KartCam</title>
<style>
html,body{margin:0;height:100%;background:#140c28;color:#fff;font-family:system-ui,sans-serif;overflow:hidden}
#v{position:fixed;inset:0;width:100%;height:100%;object-fit:contain;image-rendering:pixelated}
#bar{position:fixed;left:0;right:0;bottom:0;display:flex;flex-wrap:wrap;gap:6px;justify-content:center;padding:6px;
 background:linear-gradient(transparent,#140c28cc)}
button{font:800 14px system-ui;padding:10px 14px;border:3px solid #140c28;border-radius:12px;color:#140c28;
 box-shadow:0 4px 0 #140c28;text-transform:uppercase}
button:active{transform:translateY(3px);box-shadow:0 1px 0 #140c28}
.g{background:#3cdc3c}.y{background:#ffdc00}.o{background:#ff8c00}.p{background:#ff50c8}.c{background:#00dcff}.w{background:#ddd}
#st{position:fixed;top:4px;left:50%;transform:translateX(-50%);font:12px monospace;opacity:.7}
#bar.hide{display:none}
</style></head><body>
<img id="v" alt="flux">
<div id="st">connexion…</div>
<div id="bar">
 <button class="g" onclick="api('start')">Start</button>
 <button class="y" onclick="api('use')">Objet</button>
 <button class="p" onclick="api('effect?name=glitch&i=0.9&ms=2000')">Glitch</button>
 <button class="c" onclick="api('effect?name=wave&i=0.9&ms=3000')">Tournis</button>
 <button class="o" onclick="api('effect?name=speed&i=1&ms=3000')">Vitesse</button>
 <button class="w" onclick="api('debug')">Sol</button>
 <button class="w" onclick="api('perf')">Perf</button>
 <button class="w" onclick="fs()">Plein écran</button>
</div>
<script>
const v=document.getElementById('v'),st=document.getElementById('st');
function startStream(){v.src='http://'+location.hostname+':81/stream?t='+Date.now();}
v.onerror=()=>setTimeout(startStream,800);
startStream();
function api(p){fetch('/api/'+p).catch(()=>{});}
function fs(){const d=document.documentElement;(d.requestFullscreen||d.webkitRequestFullscreen).call(d);
 if(screen.orientation&&screen.orientation.lock)screen.orientation.lock('landscape').catch(()=>{});}
let hideT;document.body.onclick=e=>{if(e.target.tagName!=='BUTTON'){bar.classList.toggle('hide');}};
setInterval(()=>fetch('/api/status').then(r=>r.json()).then(s=>{
 st.textContent=s.fps.toFixed(1)+' fps · sol '+Math.round(s.ground*100)+'% · '+s.kb+' Ko · '+s.state;
}).catch(()=>{st.textContent='hors ligne';}),1000);
</script></body></html>)HTML";
