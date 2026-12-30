// Web stranica: kompas, brzina, grafikon poslednjih 5 min, brojevi, kalibracija nule. Čita /data jednom u sekundi.
#pragma once
const char PAGE[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="sr"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Anemometar</title>
<style>
body{font-family:system-ui,sans-serif;background:#111;color:#eee;margin:0;padding:16px;max-width:520px;margin:auto}
h1{font-size:20px;margin:0 0 12px}
.row{display:flex;gap:16px;align-items:center}
#v{font-size:56px;font-weight:600}#u{font-size:18px;color:#aaa}
#st{color:#fa0;min-height:1.2em}
canvas{width:100%;height:160px;background:#1b1b1b;border-radius:6px}
table{width:100%;border-collapse:collapse;margin:12px 0}td{padding:3px 0;border-bottom:1px solid #222}td:last-child{text-align:right}
input,button{font-size:16px;padding:6px 10px;background:#222;color:#eee;border:1px solid #444;border-radius:4px}
</style></head><body>
<h1>Anemometar</h1>
<div class="row">
<svg id="k" viewBox="-60 -60 120 120" width="150" height="150">
<circle r="52" fill="none" stroke="#444" stroke-width="2"/>
<g fill="#aaa" font-size="11" text-anchor="middle"><text y="-40">S</text><text x="44" y="4">I</text><text y="48">J</text><text x="-44" y="4">Z</text></g>
<polygon id="a" points="0,-46 7,6 0,0 -7,6" fill="#4af"/></svg>
<div><div><span id="v">–</span> <span id="u">m/s</span></div><div id="d">–</div><div id="st"></div></div>
</div>
<canvas id="g" width="500" height="160"></canvas>
<table id="t"></table>
<div class="row">Kalibracija nule (bez vetra): <input id="tc" type="number" step="0.1" value="20" style="width:70px"> °C
<button onclick="kal()">Kalibriši</button></div>
<h1 style="margin-top:24px">MQTT (Home Assistant) <span id="mq" style="font-size:14px;color:#aaa"></span></h1>
<form method="post" action="/mqtt" style="display:grid;grid-template-columns:auto 1fr;gap:6px;align-items:center">
<label>Broker</label><input name="h" id="mh" placeholder="192.168.88.10">
<label>Port</label><input name="p" id="mp" type="number" value="1883">
<label>Korisnik</label><input name="u" id="mu">
<label>Lozinka</label><input name="w" type="password" placeholder="prazno = ostaje ista">
<span></span><button>Sačuvaj</button></form>
<script>
const S=["S","SSI","SI","ISI","I","IJI","JI","JJI","J","JJZ","JZ","ZJZ","Z","ZSZ","SZ","SSZ"],H=[];
function kal(){if(confirm("Senzori pokriveni, bez vetra?"))fetch("/kal?t="+document.getElementById("tc").value).then(r=>r.json()).then(j=>st(j.err||"Kalibracija u toku (11 s)"))}
function st(s){document.getElementById("st").textContent=s}
function draw(){const c=document.getElementById("g"),x=c.getContext("2d"),w=c.width,h=c.height,m=Math.max(2,...H.filter(v=>v!=null))*1.2;
x.clearRect(0,0,w,h);x.strokeStyle="#333";x.fillStyle="#777";x.font="11px sans-serif";
for(let i=0;i<=4;i++){const y=h-h*i/4;x.beginPath();x.moveTo(0,y);x.lineTo(w,y);x.stroke();x.fillText((m*i/4).toFixed(1),2,y-2)}
x.strokeStyle="#4af";x.lineWidth=2;x.beginPath();let p=false;
H.forEach((v,i)=>{const X=w-(H.length-1-i)*w/300;if(v==null){p=false;return}const Y=h-v/m*h;p?x.lineTo(X,Y):x.moveTo(X,Y);p=true});x.stroke()}
async function tick(){try{const j=await(await fetch("/data")).json();
if(j.ok){document.getElementById("v").textContent=j.v.toFixed(1);
document.getElementById("d").textContent=j.dir+"° "+S[Math.round(j.dir/22.5)%16];
document.getElementById("a").setAttribute("transform","rotate("+(j.dir+180)+")");st("")}
else st(j.kal!=null?"Kalibracija: još "+j.kal+" s":(j.err||"Preskok periode, merenje odbačeno"));
H.push(j.ok?j.v:null);if(H.length>300)H.shift();draw();
document.getElementById("t").innerHTML=j.t?[["vx (ka istoku)",j.vx+" m/s"],["vy (ka severu)",j.vy+" m/s"],["brzina zvuka",j.c+" m/s"],
["t12 / t21",j.t[0]+" / "+j.t[1]+" µs"],["t34 / t43",j.t[2]+" / "+j.t[3]+" µs"],["preskok (slip)",j.slip+" µs"],["merenja/s",j.n]]
.map(r=>"<tr><td>"+r[0]+"</td><td>"+r[1]+"</td></tr>").join(""):""}catch(e){st("Nema veze sa uređajem")}}
fetch("/mqtt").then(r=>r.json()).then(j=>{mh.value=j.h;mp.value=j.p;mu.value=j.u;mq.textContent=j.h?(j.conn?"povezan":"nije povezan"):"nije podešen"});
setInterval(tick,1000);tick();
</script></body></html>)HTML";
