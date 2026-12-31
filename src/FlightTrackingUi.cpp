#include "FlightTrackingUi.hpp"
String flightTrackingUi(bool english){
 String page=FPSTR(R"TRACK(<details id="flightTracking" style="border:1px solid #426172;border-radius:12px;padding:12px;margin:12px 0"><summary style="cursor:pointer;color:#7ee7f0;font-weight:bold">Flugverfolgung</summary><p>ADS-B-Rufzeichen eingeben, z. B. DLH123. Verfolgung bis zum Beenden, Ablauf oder Neustart. Notfälle haben Vorrang. Ein Radar-Klick beendet die Verfolgung.</p><form id="trackingForm" style="display:flex;flex-wrap:wrap;gap:8px;align-items:end"><label>Rufzeichen<input id="trackingCallsign" type="text" maxlength="12" pattern="[A-Za-z0-9]{3,12}" required autocomplete="off" style="display:block;padding:8px;max-width:180px"></label><label>Dauer<select id="trackingMinutes" style="display:block;padding:8px"><option value="15">15 min</option><option value="60" selected>60 min</option><option value="180">3 h</option><option value="1440">24 h</option><option value="0">Bis zum Beenden</option></select></label><button type="submit">Verfolgen</button><button type="button" id="trackingCurrent">Aktuellen Flug verfolgen</button><button type="button" id="trackingStop">Beenden</button></form><p id="trackingSummary" role="status" aria-live="polite">Verfolgung aus</p><style>#trackingNavigation[hidden]{display:none!important}</style><div id="trackingNavigation" hidden style="display:grid;grid-template-columns:repeat(auto-fit,minmax(170px,1fr));gap:10px;margin:10px 0"><div><b>Entfernung</b><div id="trackingDistance">–</div></div><div><b>Richtung zum Flugzeug</b><div id="trackingTarget">–</div></div><div id="trackingDestinationRow" hidden><b>Ziel</b><div id="trackingDestination">–</div></div><div><b>Flugrichtung über Grund</b><div id="trackingCourse">–</div></div></div><p style="font-size:.85em;color:#96adba">Flugphasen werden aus frischen Positionsmeldungen abgeleitet. Start/Landung nur bei beobachtetem Bodenwechsel; Anflug ist eine Vermutung. Länder und Meeresgebiete sind geografische Näherungen. Datenlücken werden nicht als Landung gewertet.</p></details><script>
(()=>{
 const byId=id=>document.getElementById(id);let busy=false;
 function paint(t){
  const out=byId('trackingSummary');if(!out)return;
  const nav=byId('trackingNavigation');
  if(nav){
   nav.hidden=!(t.active&&t.fresh);
   const target=byId('trackingDestinationRow'),destination=byId('trackingDestination');
   if(target){target.hidden=nav.hidden||!t.destination;destination.textContent=target.hidden?'':t.destination+(t.destination_name&&t.destination_name!==t.destination?' · '+t.destination_name:'');}
   const finite=Number.isFinite,english=document.documentElement?.lang==='en';
   const missing='Nicht verfügbar',number=v=>v.toLocaleString(english?'en-GB':'de-DE',{minimumFractionDigits:1,maximumFractionDigits:1});
   byId('trackingDistance').textContent=!nav.hidden&&finite(t.distance_km)?number(t.distance_km)+' km':missing;
   const absolute=finite(t.bearing_degrees)?(t.bearing_compass||'')+' '+Math.round(t.bearing_degrees)%360+'°':missing;
   const relative=finite(t.relative_bearing)?' · '+(t.look_direction||'')+' ('+(t.relative_bearing>0?'+':'')+Math.round(t.relative_bearing)+'° relativ)':'';
   byId('trackingTarget').textContent=!nav.hidden?absolute+relative:missing;
   byId('trackingCourse').textContent=!nav.hidden&&finite(t.course_degrees)?(t.course_compass||'')+' '+Math.round(t.course_degrees)%360+'°':missing;
  }
  if(!t.active){out.textContent='Verfolgung aus';return}
  const state=t.state==='waiting'?'Warte auf Position':t.state==='lost'?'Signal verloren':t.phase_text;
  let text=t.callsign+' · '+state;
  if(t.fresh&&t.geographic_text)text+=' · über '+t.geographic_text+' (ungefähr)';
  if(t.fresh&&t.near_airport)text+=' · nahe '+t.near_airport;
  if(t.age_seconds!==null)text+=' · letzte Position vor '+t.age_seconds+' s';
  if(t.remaining_seconds)text+=' · noch '+Math.ceil(t.remaining_seconds/60)+' min';
  if(t.error)text+=' · '+t.error;
  out.textContent=text;byId('flightTracking').open=true;
 }
 async function refresh(){if(busy)return;try{const r=await fetch('/api/flight-tracking',{cache:'no-store'});if(!r.ok)throw Error('HTTP '+r.status);paint(await r.json())}catch(e){byId('trackingSummary').textContent='Verfolgungsstatus nicht erreichbar: '+e.message;const n=byId('trackingNavigation');if(n)n.hidden=true;const d=byId('trackingDestinationRow');if(d)d.hidden=true}}
 async function change(action){
  if(busy)return;busy=true;const buttons=byId('trackingForm').querySelectorAll('button');buttons.forEach(b=>b.disabled=true);
  try{const body=new URLSearchParams({action,callsign:byId('trackingCallsign').value,minutes:byId('trackingMinutes').value});const r=await fetch('/api/flight-tracking',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded','X-FlightWall-Tracking':'1'},body:body.toString()});const t=await r.json();if(!r.ok)throw Error(t.error||'HTTP '+r.status);paint(t)}catch(e){byId('trackingSummary').textContent='Verfolgung fehlgeschlagen: '+e.message}finally{busy=false;buttons.forEach(b=>b.disabled=false)}
 }
 byId('trackingForm').addEventListener('submit',e=>{e.preventDefault();change('start')});byId('trackingCurrent').addEventListener('click',()=>change('current'));byId('trackingStop').addEventListener('click',()=>change('stop'));setInterval(refresh,3000);refresh();
})();
</script>)TRACK");
 if(english){
  const char*translations[][2]={
   {"<b>Ziel</b>","<b>Destination</b>"},{"Entfernung","Distance"},{"Richtung zum Flugzeug","Direction to aircraft"},{"Flugrichtung über Grund","Ground track"},{"Nicht verfügbar","Unavailable"},{"° relativ","° relative"},
   {"Flugverfolgung","Flight tracking"},{"ADS-B-Rufzeichen eingeben, z. B. DLH123. Verfolgung bis zum Beenden, Ablauf oder Neustart. Notfälle haben Vorrang. Ein Radar-Klick beendet die Verfolgung.","Enter an ADS-B callsign, e.g. DLH123. Track until stopped, timeout or reboot. Emergencies take priority. A radar click stops tracking."},
   {"Aktuellen Flug verfolgen","Track current aircraft"},{"Bis zum Beenden","Until stopped"},{"Rufzeichen","Callsign"},{"Dauer","Duration"},{"Verfolgen","Track"},{"Beenden","Stop"},{"Verfolgung aus","Tracking off"},
   {"Flugphasen werden aus frischen Positionsmeldungen abgeleitet. Start/Landung nur bei beobachtetem Bodenwechsel; Anflug ist eine Vermutung. Länder und Meeresgebiete sind geografische Näherungen. Datenlücken werden nicht als Landung gewertet.","Phases are inferred from fresh positions. Departure/landing require an observed ground transition; approach is an estimate. Countries and seas are approximate. Missing data do not imply landing."},
   {"Warte auf Position","Waiting for position"},{"Signal verloren","Signal lost"},{" · über "," · over "},{" (ungefähr)"," (approximate)"},{" · nahe "," · near "},{" · letzte Position vor "," · last position "},{" · noch "," · remaining "},{"Verfolgungsstatus nicht erreichbar: ","Tracking status unavailable: "},{"Verfolgung fehlgeschlagen: ","Tracking failed: "}
  };for(const auto&t:translations)page.replace(t[0],t[1]);
 }
 return page;
}
