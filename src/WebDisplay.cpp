#include "FlightTrackingUi.hpp"
#include "WebDisplay.hpp"

namespace {
const char page[] PROGMEM = R"HTML(<!doctype html>
<html lang="%LANG%"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#071018"><title>FlightWall</title>
<style>
:root{color-scheme:dark;--bg:#071018;--panel:#0e1c27;--panel2:#122634;--line:#264252;--text:#f4f8fb;--muted:#96adba;--cyan:#39d5df;--blue:#62a8ff;--green:#4ee096;--yellow:#ffd166;--orange:#ff9b54;--red:#ff6475;--violet:#bd7aff}
*{box-sizing:border-box}body{margin:0;min-height:100svh;background:radial-gradient(circle at 15% 0,#163247 0,transparent 35%),linear-gradient(155deg,#071018,#03070a 75%);color:var(--text);font-family:-apple-system,BlinkMacSystemFont,"Segoe UI",sans-serif;padding:max(20px,env(safe-area-inset-top)) max(16px,env(safe-area-inset-right)) max(24px,env(safe-area-inset-bottom)) max(16px,env(safe-area-inset-left))}
main{width:min(1040px,100%);margin:auto}.top{display:flex;align-items:center;justify-content:space-between;gap:16px;margin-bottom:18px}.brand{display:flex;align-items:center;gap:11px;font-weight:800;letter-spacing:.02em}.wing{width:34px;height:34px;display:grid;place-items:center;border-radius:11px;background:linear-gradient(135deg,var(--cyan),var(--blue));color:#031016;font-size:20px}.live{display:flex;align-items:center;gap:8px;color:var(--muted);font-size:14px}.pulse{width:9px;height:9px;border-radius:50%;background:var(--green);box-shadow:0 0 13px var(--green)}
.hero{position:relative;overflow:hidden;background:linear-gradient(135deg,#142c3c,#0b1822);border:1px solid var(--line);border-radius:24px;padding:clamp(22px,5vw,44px);box-shadow:0 25px 70px #0008}.hero:after{content:"";position:absolute;width:360px;height:360px;border-radius:50%;right:-150px;top:-210px;background:#39d5df10;border:55px solid #62a8ff0a}.eyebrow{text-transform:uppercase;letter-spacing:.15em;color:var(--cyan);font-size:12px;font-weight:800}.flightline{display:flex;align-items:flex-end;justify-content:space-between;gap:16px;margin-top:9px}.callsign{font-size:clamp(48px,10vw,96px);font-weight:900;letter-spacing:-.055em;line-height:.9}.type{font:800 clamp(20px,4vw,34px) ui-monospace,monospace;padding:.35em .55em;border:1px solid #557284;border-radius:12px;background:#071018aa}.typeDescription{color:var(--muted);font-size:clamp(15px,2.4vw,21px);font-weight:600;line-height:1.3;margin-top:14px;max-width:46rem;overflow-wrap:anywhere}.airline{color:#c9d6dd;font-size:clamp(18px,3vw,28px);font-weight:650;margin-top:15px}.special{display:inline-block;margin-left:8px;padding:5px 9px;border-radius:999px;background:#ffd1661d;color:var(--yellow);font-size:12px;vertical-align:middle}
.alert{margin-bottom:14px;padding:12px 16px;border:2px solid var(--red);border-radius:16px;background:#ff334418;color:#ff9aa6;font-size:clamp(20px,4vw,34px);font-weight:900;letter-spacing:.06em;text-align:center}
.route{margin-top:32px;padding-top:28px;border-top:1px solid var(--line);text-align:center}.routeCodes{font-size:clamp(30px,6vw,54px);font-weight:850;line-height:1.15;overflow-wrap:anywhere}.routeCodes span{color:var(--cyan);padding:0 .16em}.routeNames{color:var(--muted);margin-top:9px;font-size:clamp(13px,2vw,17px);overflow-wrap:anywhere}
.grid{display:grid;grid-template-columns:repeat(4,1fr);gap:13px;margin-top:14px}.card{background:linear-gradient(145deg,var(--panel2),var(--panel));border:1px solid var(--line);border-radius:18px;padding:18px;min-width:0}.label{color:var(--muted);font-size:12px;text-transform:uppercase;letter-spacing:.11em;font-weight:750}.value{font-size:clamp(24px,4vw,38px);font-weight:850;margin-top:8px;white-space:nowrap}.unit{font-size:.5em;color:var(--muted);margin-left:4px}.trend{font-size:.65em;margin-left:7px}.up{color:var(--green)}.down{color:var(--orange)}
.lower{display:grid;grid-template-columns:1.2fr .8fr;gap:13px;margin-top:13px}.direction{display:flex;align-items:center;gap:20px}.compass{flex:0 0 88px;width:88px;height:88px;border-radius:50%;border:1px solid #426172;background:radial-gradient(circle,#193444,#09141c 70%);display:grid;place-items:center;position:relative}.compass:before,.compass:after{content:"";position:absolute;background:#42617255}.compass:before{width:1px;height:100%}.compass:after{height:1px;width:100%}.needle{position:relative;z-index:1;font-size:42px;color:var(--yellow);line-height:1}.look{font-size:clamp(25px,5vw,42px);font-weight:850}.bearing{color:var(--muted);margin-top:4px}.cpaState{color:var(--green);font-weight:700;margin-top:7px}.reason{color:var(--muted);font-size:13px;line-height:1.35;margin-top:9px}.departing{color:var(--orange)}
.radarPanel{max-width:560px;margin:14px auto 0;padding:12px;background:linear-gradient(145deg,var(--panel2),var(--panel));border:1px solid var(--line);border-radius:18px;box-shadow:0 18px 50px #0006}.radarPanel[hidden]{display:none}.radarControls{display:flex;align-items:center;justify-content:space-between;gap:10px;margin-top:8px;font-size:12px;color:var(--muted);flex-wrap:wrap}.radarControls button{font:inherit;color:var(--text);background:#193444;border:1px solid #426172;border-radius:8px;padding:7px 10px;cursor:pointer}.radarControls button[hidden]{display:none}.radarCanvas{cursor:crosshair;touch-action:pan-y}.radarTitle{display:flex;align-items:center;justify-content:space-between;gap:12px;margin:0 2px 9px}.radarTitle strong{font-size:13px;text-transform:uppercase;letter-spacing:.12em}.radarMeta{color:var(--muted);font-size:12px}.radarCanvas{display:block;width:100%;height:auto;aspect-ratio:4/1;background:#010406;border:1px solid #233945;border-radius:9px;image-rendering:pixelated;image-rendering:crisp-edges}
.grid.weatherGrid{grid-template-columns:repeat(3,minmax(0,1fr));gap:10px}.weatherGrid[hidden]{display:none}.weatherGrid .card{padding:12px}.weatherValue{font-size:clamp(18px,3vw,26px);font-weight:750;margin-top:6px;white-space:nowrap}.weatherTrend{display:flex;align-items:center;gap:6px;margin-top:5px;font-size:18px;color:var(--cyan)}.weatherTrend.stable{color:var(--muted)}.trendWord,.weatherRate{font-size:12px;color:var(--muted)}.weatherRate{min-height:1em;margin-top:3px}@media(max-width:720px){.weatherGrid .label{font-size:10px;letter-spacing:.03em}.weatherGrid .card{padding:10px 8px}.weatherGrid .trendWord{display:none}.weatherRate{font-size:10px}}
.siteName{color:var(--muted);font-size:13px;line-height:1.4;margin:-5px 0 14px;overflow-wrap:anywhere}.siteName[hidden]{display:none}
footer{display:flex;justify-content:space-between;gap:16px;margin-top:16px;color:var(--muted);font-size:13px}a{color:#76dce5;text-decoration:none}a:hover{text-decoration:underline}.empty{padding:60px 20px;text-align:center;color:var(--muted)}
/* Keep desktop/tablet displays about 10% shorter without shrinking text.
   Narrow phones retain their stacked, scrollable layout below. */
@media(min-width:721px){body{padding-top:max(16px,env(safe-area-inset-top));padding-bottom:max(18px,env(safe-area-inset-bottom))}.top{margin-bottom:14px}.hero{padding-block:clamp(18px,3.6vw,32px)}.typeDescription{margin-top:12px}.airline{margin-top:12px}.route{margin-top:24px;padding-top:20px}.routeNames{margin-top:7px}.grid{margin-top:12px}.card{padding-block:14px}.value{margin-top:6px}.lower{margin-top:11px}.cpaState{margin-top:6px}.reason{margin-top:7px}.radarPanel{margin-top:10px;padding-block:10px}.radarTitle{margin-bottom:7px}.siteName{margin-bottom:11px}footer{margin-top:12px}}
@media(max-width:720px){body{padding-left:12px;padding-right:12px}.top{margin-bottom:12px}.hero{border-radius:20px;padding:22px}.flightline{align-items:start}.callsign{font-size:clamp(45px,17vw,72px)}.type{font-size:20px}.route{margin-top:25px;padding-top:22px}.grid{grid-template-columns:repeat(2,1fr)}.card{padding:15px;border-radius:15px}.value{font-size:clamp(25px,8vw,34px)}.lower{grid-template-columns:1fr}.compass{width:72px;height:72px;flex-basis:72px}.needle{font-size:35px}footer{flex-direction:column-reverse;gap:7px}}
.windWarning{border:2px solid #ffc44d;border-radius:14px;background:#382600;color:#ffe0a0;padding:14px 18px;font-weight:700;line-height:1.5;margin:12px 0}.windWarning[hidden]{display:none}
</style></head><body><main><div class="top"><div class="brand"><span class="wing">✈</span><span>FlightWall</span></div><div class="live"><span class="pulse" id="pulse"></span><span id="status">verbinde…</span></div></div><div class="siteName" id="siteName" hidden></div><aside class="windWarning" id="windWarning" role="status" aria-live="polite" hidden></aside>%FLIGHT_TRACKING_UI%<div id="content"><section class="hero empty">Warte auf Flugzeugdaten…</section></div><section class="grid weatherGrid" id="weatherPanel" aria-label="Wetter" hidden></section><section class="radarPanel" id="radarPanel" hidden><div class="radarTitle"><strong>Radar</strong><span class="radarMeta" id="radarMeta">–</span></div><canvas class="radarCanvas" id="radarCanvas" width="128" height="32" aria-label="Radar: Flugzeug anklicken oder antippen"></canvas><div class="radarControls"><span id="radarSelectionHint" role="status" aria-live="polite">Flugzeug anklicken oder antippen</span><button id="radarAutomatic" type="button" hidden>Automatik fortsetzen</button></div></section><footer><span id="updated">–</span><span><a href="/status">Status</a> · <a href="/config">Konfiguration</a></span></footer></main>
<script>
const $=id=>document.getElementById(id),esc=v=>String(v??'').replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
let radarSelectionBusy=false;
let radarState=null,radarSweepEpoch=null,radarSweepSettings='',radarSweepNextDelay=250;
function num(v,d=0){return Number.isFinite(v)?Number(v).toFixed(d).replace('.',','):'–'}
function countdown(v){if(!Number.isFinite(v))return '';const s=Math.max(0,Math.round(v));return s<60?s+' s':Math.floor(s/60)+':'+String(s%60).padStart(2,'0')}
function directionSector(a){return Number.isFinite(a)?Math.floor((((a%360)+360)%360+22.5)/45)%8:-1}
function look(a){const i=directionSector(a);return i<0?'Richtung unbekannt':['vorne','rechts vorne','rechts','rechts hinten','hinten','links hinten','links','links vorne'][i]}
function arrow(a){const i=directionSector(a);return i<0?'•':['↑','↗','→','↘','↓','↙','←','↖'][i]}
function trend(f){if(f.vertical_motion==='steigt')return '<span class="trend up">▲</span>';if(f.vertical_motion==='sinkt')return '<span class="trend down">▼</span>';return ''}
function metric(label,value,unit,extra=''){return `<article class="card"><div class="label">${label}</div><div class="value">${value}<span class="unit">${unit}</span>${extra}</div></article>`}
function radarColor(flags){if(flags&4)return '#ff6475';if(flags&1)return '#ffd166';if(flags&2)return '#bd7aff';if(flags&8)return '#ff9b54';return '#39d5df'}
function radarSweepPosition(s,now){
  const raw=Number(s.radar_sweep_interval_seconds??5),interval=Number.isFinite(raw)?Math.max(0,Math.min(10,Math.floor(raw))):5;
  const requested=Number(s.radar_sweep_duration_ms??800),duration=Number.isFinite(requested)?Math.round(Math.max(800,Math.min(4000,requested))/100)*100:800;
  const line=s.radar_sweep_style==='line',settings=interval+':'+line+':'+duration;
  if(radarSweepEpoch===null||radarSweepSettings!==settings){radarSweepEpoch=now;radarSweepSettings=settings}
  radarSweepNextDelay=250;
  if(!interval)return null;
  const cycle=Math.max(interval*1000,duration),elapsed=Math.floor(Math.max(0,now-radarSweepEpoch))%cycle;
  if(elapsed>=duration){radarSweepNextDelay=Math.min(250,cycle-elapsed);return null}
  radarSweepNextDelay=25;
  const count=duration/25,endpoint=duration-25,step=Math.min(count,Math.floor((elapsed*count+Math.floor(endpoint/2))/endpoint)),angle=-Math.PI/2+2*Math.PI*step/count;
  return {x:64+Math.round(Math.cos(angle)*15),y:15+Math.round(Math.sin(angle)*15),line};
}
function drawRadarBeam(g,x,y){
  let x0=64,y0=15,dx=Math.abs(x-x0),dy=-Math.abs(y-y0),sx=x0<x?1:-1,sy=y0<y?1:-1,error=dx+dy;
  for(;;){g.fillRect(x0,y0,1,1);if(x0===x&&y0===y)break;const twice=2*error;if(twice>=dy){error+=dy;x0+=sx}if(twice<=dx){error+=dx;y0+=sy}}
}
function drawRadarRing(g){g.fillStyle='#276576';for(let i=0;i<32;i++){const a=2*Math.PI*i/32;g.fillRect(64+Math.round(Math.cos(a)*15),15+Math.round(Math.sin(a)*15),1,1)}}
function drawRadar(s){
  const panel=$('radarPanel');
  if(!s||!s.web_radar||!s.radar){panel.hidden=true;radarSweepEpoch=null;radarSweepNextDelay=250;return}
  panel.hidden=false;
  const c=$('radarCanvas'),g=c.getContext('2d'),r=s.radar.radius_km,heading=s.radar.view_heading,points=Array.isArray(s.radar.points)?s.radar.points:[],now=performance.now(),sweep=radarSweepPosition(s,now);
  g.globalAlpha=1;g.fillStyle='#010406';g.fillRect(0,0,128,32);
  // Beam endpoints remain visible; trails, own position and live targets win.
  if(s.radar_sweep_style==='line')drawRadarRing(g);
  if(sweep?.line){g.fillStyle='#0b552b';drawRadarBeam(g,sweep.x,sweep.y)}
  if(s.radar_trails_enabled&&s.radar_trails_available!==false){
    const elapsed=now-(s.radarReceivedAt??now);
    for(const p of points){g.fillStyle=radarColor(Number(p[2])||0);for(const dot of (Array.isArray(p[3])?p[3]:[])){const remaining=Number(dot[2])-elapsed;if(!(remaining>0))continue;g.globalAlpha=remaining>30000?0.43:0.15;g.fillRect(dot[0],dot[1],1,1)}}
    g.globalAlpha=1;
  }
  if(s.radar_sweep_style!=='line')drawRadarRing(g);
  if(sweep&&!sweep.line){g.fillStyle='#f3f8fc';g.fillRect(sweep.x,sweep.y,1,1)}
  g.fillStyle='#4ee096';[[64,15],[63,15],[65,15],[64,14],[64,16]].forEach(p=>g.fillRect(p[0],p[1],1,1));
  const blink=Math.floor(Date.now()/500)%2===0;
  for(let pass=0;pass<2;pass++)for(const p of points){
    const d=Number(p[0]),b=Number(p[1]),flags=Number(p[2])||0,selected=!!(flags&1);
    if(selected!==(pass===1)||((flags&4)&&!blink)||!Number.isFinite(d)||!Number.isFinite(b)||!(r>0))continue;
    const a=(b-heading)*Math.PI/180,x=64+Math.round(Math.sin(a)*d*15/r),y=15-Math.round(Math.cos(a)*d*15/r);
    if(x<0||x>127||y<0||y>31)continue;
    g.fillStyle=radarColor(flags);g.fillRect(x,y,1,1);
    if(s.manual_selection?.active&&p[4]===s.manual_selection.id){
      g.fillStyle='#f4f8fb';for(const dx of [-3,3])for(const dy of [-3,3])g.fillRect(x+dx,y+dy,1,1);
      g.fillStyle=radarColor(flags);
    }
    if(selected){g.fillRect(x-1,y,1,1);g.fillRect(x+1,y,1,1);g.fillRect(x,y-1,1,1);g.fillRect(x,y+1,1,1)}
  }
  $('radarMeta').textContent='Radius '+num(r,1)+' km · '+points.length+' '+(points.length===1?'Ziel':'Ziele')+(s.radar_trails_enabled&&s.radar_trails_available===false?' · Spuren nicht verfügbar':'');
}

function renderManualSelection(s){
  const hint=$('radarSelectionHint'),button=$('radarAutomatic');if(!hint||!button)return;
  const remaining=Math.max(0,Math.ceil((s.manual_selection?.remaining_seconds||0)-(performance.now()-(s.radarReceivedAt??performance.now()))/1000));
  const active=!!s.manual_selection?.active&&remaining>0;button.hidden=!active;button.disabled=radarSelectionBusy;
  hint.textContent=active?'Manuelle Auswahl · noch '+remaining+' s'+(s.flight?.emergency?' · Notfall hat Vorrang':''):'Flugzeug anklicken oder antippen';
}
function radarHit(s,clientX,clientY,rect){
  if(!s?.web_radar||!s.radar||performance.now()-(s.radarReceivedAt??0)>15000||!(s.radar.radius_km>0)||!rect.width||!rect.height)return null;
  let nearest=null,best=12*12;
  for(const p of s.radar.points||[]){
    if(!/^[a-fA-F0-9]{16}$/.test(p[4]||'')||!Number.isFinite(p[0])||!Number.isFinite(p[1]))continue;
    if((p[2]&4)&&Math.floor(Date.now()/500)%2!==0)continue;
    const a=(p[1]-s.radar.view_heading)*Math.PI/180,x=64+Math.round(Math.sin(a)*p[0]*15/s.radar.radius_km),y=15-Math.round(Math.cos(a)*p[0]*15/s.radar.radius_km);
    if(x<0||x>127||y<0||y>31)continue;
    const distance=(clientX-rect.left-(x+.5)*rect.width/128)**2+(clientY-rect.top-(y+.5)*rect.height/32)**2;
    if(distance<best){best=distance;nearest=p[4]}
  }
  return nearest;
}
async function selectRadarAircraft(id){
  if(radarSelectionBusy)return;radarSelectionBusy=true;
  try{
    const r=await fetch('/api/radar-selection',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:'id='+encodeURIComponent(id)});
    if(!r.ok)throw Error();await update();
  }catch(e){const hint=$('radarSelectionHint');if(hint)hint.textContent='Auswahl nicht möglich. Bitte erneut versuchen.'}
  finally{radarSelectionBusy=false;const button=$('radarAutomatic');if(button)button.disabled=false}
}
function weatherSample(s,field,trendField){
 const w=s.weather||{},t=w[trendField]||{};
 const age=t.age_seconds+(performance.now()-(s.radarReceivedAt??performance.now()))/1000;
 const ttl=t.source==='bme280'?15:900;
 return Number.isFinite(w[field])&&Number.isFinite(t.age_seconds)&&age<=ttl?{value:w[field],trend:t}:null;
}
function weatherTrendMarkup(sample,pressure=false){
 if(!sample)return '';
 const t=sample.trend,en=document.documentElement?.lang==='en';
 const directions={rising:['↑',en?'rising':'steigt'],falling:['↓',en?'falling':'fällt'],stable:['→',en?'stable':'stabil']};
 const direction=directions[t.direction];
 if(!direction)return '';
 const window=en?'over '+t.window_minutes+' min':'über '+t.window_minutes+' min';
 const label=direction[1]+' '+window;
 const rate=pressure&&Number.isFinite(t.per_hour)?'<div class="weatherRate">'+num(t.per_hour,1)+' hPa/h</div>':'';
 return '<div class="weatherTrend '+(t.direction==='stable'?'stable':'')+'" aria-label="'+esc(label)+'" title="'+esc(label)+'"><span aria-hidden="true">'+direction[0]+'</span><span class="trendWord">'+direction[1]+'</span></div>'+rate;
}
function renderWeather(s){
 const panel=$('weatherPanel');if(!panel)return;
 const samples=[weatherSample(s,'temperature_c','temperature_trend'),weatherSample(s,'humidity_percent','humidity_trend'),weatherSample(s,'pressure_hpa','pressure_trend')];
 panel.hidden=!samples.some(Boolean);
 if(panel.hidden){panel.innerHTML='';return}
 const en=document.documentElement?.lang==='en',labels=en?['Temperature','Humidity','Pressure']:['Temperatur','Feuchte','Luftdruck'];
 const units=['°C','%','hPa'];
 panel.innerHTML=samples.map((sample,i)=>'<article class="card"><div class="label">'+labels[i]+'</div><div class="weatherValue">'+num(sample?.value,i===0?1:0)+'<span class="unit">'+units[i]+'</span></div>'+weatherTrendMarkup(sample,i===2)+'</article>').join('');
}
function renderSiteName(s){const label=$('siteName');label.textContent=s.site_name||'';label.hidden=!s.site_name}
function renderWindWarning(s){
 const panel=$('windWarning');if(!panel)return;
 const w=s.wind_warning||{};panel.hidden=!(w.enabled&&w.active);
 if(panel.hidden){panel.textContent='';return}
 const remaining=Number.isFinite(w.remaining_seconds)?Math.max(0,Math.ceil(w.remaining_seconds)):0;
 const en=document.documentElement?.lang==='en';
 const hasDirection=Number.isFinite(w.direction_degrees)&&w.direction_degrees>=0&&w.direction_degrees<360&&w.direction_compass;
 const direction=hasDirection?(en?'current wind from ':'aktuell aus ')+w.direction_compass+' ('+(Math.round(w.direction_degrees)%360)+'°)':(en?'direction unknown':'Richtung unbekannt');
 panel.textContent=(en?'WIND WARNING · Gust up to ':'WINDWARNUNG · Böe bis ')+num(w.peak_kph,0)+' km/h · '+direction+(en?' · Threshold ':' · Grenzwert ')+num(w.threshold_kph,0)+(en?' km/h · left ':' km/h · noch ')+Math.floor(remaining/60)+':'+String(remaining%60).padStart(2,'0');
}
function render(s){renderWindWarning(s);renderWeather(s);renderSiteName(s);renderManualSelection(s);const f=s.flight;if(!f.available){$('content').innerHTML='<section class="hero empty">Im Moment ist kein Flugzeug im Anzeigeradius.</section>';return}const departing=f.motion==='departing',codes=(f.route_codes||[f.origin,f.destination].filter(Boolean).join('-')||'–').split('-').map(esc).join('<span>→</span>'),names=esc(f.route_names||[f.origin_name,f.destination_name].filter(Boolean).join(' › ')||'Route unbekannt'),typeDescription=f.aircraft_type_description&&f.aircraft_type_description.trim().toUpperCase()!==(f.aircraft_type||'').trim().toUpperCase()?`<div class="typeDescription">${esc(f.aircraft_type_description)}</div>`:'',alert=f.emergency?`<div class="alert">${esc(f.squawk)} · ${esc(f.emergency_meaning)}${f.emergency_count>1?` · ${f.emergency_index}/${f.emergency_count}`:''}</div>`:'';$('content').innerHTML=`${alert}<section class="hero"><div class="eyebrow">${f.emergency?'Transponder-Notfall':'Aktuelles Flugzeug'}</div><div class="flightline"><div class="callsign">${esc(f.flight||'–')}</div><div class="type">${esc(f.aircraft_type||'–')}</div></div>${typeDescription}<div class="airline">${esc(f.airline||'Airline unbekannt')}${f.special_type?`<span class="special">${esc(f.special_type)}</span>`:''}</div><div class="route"><div class="routeCodes">${codes}</div><div class="routeNames">${names}</div></div></section><section class="grid">${metric('Entfernung',num(f.distance_km,1),'km')}${metric('Höhe',num(f.altitude_ft),'ft',trend(f))}${metric('Geschwindigkeit',num(f.speed_kmh),'km/h')}${metric('CPA',num(f.cpa_km,1),'km')}</section><section class="lower"><article class="card direction"><div class="compass"><span class="needle">${arrow(f.relative_bearing)}</span></div><div><div class="label">Richtung zum Flugzeug</div><div class="look">${esc(look(f.relative_bearing))}</div><div class="bearing">${num(f.relative_bearing,0)}° relativ · ${esc(f.direction||'–')}</div></div></article><article class="card"><div class="label">Flugverlauf</div><div class="value">${esc(f.vertical_motion||'unbekannt')}</div><div class="bearing">Flugrichtung über Grund: ${esc(f.course_compass||'–')} · ${num(f.course_degrees,0)}°</div><div class="cpaState ${departing?'departing':''}">${departing?'Entfernt sich':Number.isFinite(f.cpa_seconds)?'CPA in '+countdown(f.cpa_seconds):Number.isFinite(f.cpa_minutes)?'CPA in '+num(f.cpa_minutes)+' min':'Nähert sich'}</div><div class="reason">${esc(f.selection_reason||'')}</div></article></section>`}
async function update(){try{const r=await fetch('/api/display',{cache:'no-store'});if(!r.ok)throw 0;const s=await r.json();s.radarReceivedAt=performance.now();radarState=s;render(s);drawRadar(s);$('status').textContent=s.error||'Live · ADS-B OK';$('pulse').style.background=s.error?'var(--red)':'var(--green)';$('updated').textContent='Aktualisiert vor '+(s.age_seconds??0)+' s'}catch(e){$('status').textContent='Verbindung unterbrochen';$('pulse').style.background='var(--red)'}}
setInterval(update,2000);
$('radarCanvas').addEventListener('click',event=>{const id=radarHit(radarState,event.clientX,event.clientY,$('radarCanvas').getBoundingClientRect());if(id)selectRadarAircraft(id)});
$('radarAutomatic').addEventListener('click',()=>selectRadarAircraft(''));
setInterval(()=>{if(radarState){renderManualSelection(radarState);renderWeather(radarState)}},1000);
function animateRadar(){drawRadar(radarState);setTimeout(animateRadar,radarSweepNextDelay)}animateRadar();update();
</script></body></html>)HTML";
}  // namespace

String webDisplayPage(bool english) {
  String html = FPSTR(page);
  html.replace("%LANG%", english ? "en" : "de");
  html.replace("%FLIGHT_TRACKING_UI%",flightTrackingUi(english));
  if (!english) return html;
  struct Translation { const char *de; const char *en; };
  static const Translation translations[] = {
    {"Radar: Flugzeug anklicken oder antippen", "Radar: click or tap an aircraft"},
    {"Flugzeug anklicken oder antippen", "Click or tap an aircraft"},
    {"Automatik fortsetzen", "Resume automatic selection"},
    {"Manuelle Auswahl · noch ", "Manual selection · remaining "},
    {" · Notfall hat Vorrang", " · emergency takes priority"},
    {"Auswahl nicht möglich. Bitte erneut versuchen.", "Selection unavailable. Please try again."},
    {"verbinde…", "connecting…"}, {"Warte auf Flugzeugdaten…", "Waiting for aircraft data…"},
    {"Richtung zum Flugzeug", "Direction to aircraft"},{"Flugrichtung über Grund: ", "Ground track: "},
    {"Konfiguration", "Configuration"},
    {"aria-label=\"Wetter\"", "aria-label=\"Weather\""},
    {"rechts vorne", "front right"},{"links vorne", "front left"},{"rechts hinten", "rear right"},{"links hinten", "rear left"},
    {"Richtung unbekannt", "Direction unknown"}, {"rechte Schulter", "right rear"},
    {"linke Schulter", "left rear"}, {"vorne", "front"}, {"hinten", "rear"},
    {"rechts", "right"}, {"links", "left"},
    {"Im Moment ist kein Flugzeug im Anzeigeradius.", "There is currently no aircraft within the display radius."},
    {"WINDWARNUNG · Böe bis ", "WIND WARNING · Gust up to "}, {" km/h · Grenzwert ", " km/h · Threshold "}, {" km/h · noch ", " km/h · remaining "},
    {"Route unbekannt", "Route unknown"}, {"Transponder-Notfall", "Transponder emergency"},
    {"Aktuelles Flugzeug", "Current aircraft"}, {"Airline unbekannt", "Airline unknown"},
    {"Entfernung", "Distance"}, {"Höhe", "Altitude"}, {"Geschwindigkeit", "Speed"},
    {"Spuren nicht verfügbar", "Trails unavailable"}, {"Ziele", "targets"}, {"Ziel", "target"},
    {"Blickrichtung", "Viewing direction"}, {" relativ ", " relative "},
    {"Flugverlauf", "Flight progress"}, {"Entfernt sich", "Departing"},
    {"Nähert sich", "Approaching"}, {"Aktualisiert vor", "Updated"},
    {"Verbindung unterbrochen", "Connection lost"}, {"unbekannt", "unknown"}
  };
  for (const auto &translation : translations) html.replace(translation.de, translation.en);
  // Keep the language-neutral API values for compatibility, but render their
  // English equivalents in the browser.
  html.replace("esc(f.vertical_motion||'unknown')",
               "esc(f.vertical_motion==='steigt'?'climbing':f.vertical_motion==='sinkt'?'descending':f.vertical_motion==='haelt'?'level':f.vertical_motion==='rollt'?'taxiing':f.vertical_motion==='steht'?'standing':f.vertical_motion==='am Boden'?'on ground':'unknown')");
  return html;
}
