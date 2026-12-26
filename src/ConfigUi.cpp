#include <Arduino.h>
#include "ConfigUi.hpp"
const char *configUiStyle() {
 static const char css[] PROGMEM=R"HTML(<style>
body.configEnhanced{max-width:1440px;padding-bottom:110px;background:#0b111a;color:#e5edf6}
.configLayout{display:grid;grid-template-columns:220px minmax(0,1fr);gap:30px;align-items:start;margin-top:26px}
.configNavigation{position:sticky;top:20px;display:grid;gap:6px;padding:12px;background:#111c29;border:1px solid #263749;border-radius:14px}
.configNavigation button{background:transparent;color:#aabed1;text-align:left;font-weight:500;line-height:1.35;padding:12px}
.configNavigation button[aria-current=page]{background:#183c48;color:#93edf0;font-weight:700}
.configMobileLabel{display:none}.configContent{min-width:0}.configPanel>h2{font-size:1.55rem;margin:4px 0 8px}.configIntro{color:#9eafc0;line-height:1.6;margin:0 0 24px;max-width:75ch}
.configEnhanced fieldset{background:#111c29;border:1px solid #263749;border-radius:14px;padding:22px;margin:0 0 22px}
.configEnhanced legend{font-weight:650;font-size:1.04rem;padding:0 8px;color:#deebf7}.configEnhanced label{color:#cfdae5;font-size:.95rem;line-height:1.5}
.configEnhanced .fieldGrid{gap:16px 22px}.configEnhanced input:not([type=checkbox]),.configEnhanced select,.configEnhanced textarea{border:1px solid #415267;border-radius:8px;background:#0c1622;color:#edf5fc;font:inherit;min-height:44px;padding:10px 12px;max-width:100%}
.configEnhanced input[type=checkbox]{accent-color:#58d4dd;width:18px;height:18px;vertical-align:middle;margin-right:8px}
.configEnhanced .muted{color:#9dafc0;line-height:1.55;font-size:.9rem}.configEnhanced .buttonRow{gap:10px}.configEnhanced button{cursor:pointer;min-height:44px}
.configEnhanced button:disabled{opacity:.5;cursor:default}.configEnhanced button.secondary{background:#223347;color:#d9e8f4;border:1px solid #3c526a}.configEnhanced button.danger{background:#462833;color:#ffc8cc;border:1px solid #82414e}
.configEnhanced :focus-visible{outline:3px solid #77e7f2;outline-offset:3px}.configEnhanced [aria-invalid=true]{border-color:#ff8597;outline:2px solid #ff8597}
.configEnhanced details{padding:10px 0}.configEnhanced summary{color:#a5dce3;padding:6px 0}.configEnhanced details>p{max-width:75ch}
.configCard{background:#111c29;border:1px solid #263749;border-radius:14px;padding:12px 20px!important;margin-bottom:16px}.configCard>summary{font-weight:650;color:#deebf7;padding:8px 0}.configCard>fieldset{border:0;margin:12px 0 0;padding:0;background:transparent}.configCard>fieldset>legend{display:none}.configSaveBar{position:fixed;bottom:0;left:0;right:0;z-index:20;background:#111d2bf5;border-top:1px solid #395168;backdrop-filter:blur(12px);padding:14px max(20px,calc((100vw - 1400px)/2));display:flex;align-items:center;justify-content:space-between;gap:16px;box-shadow:0 -8px 26px #0005}
.configSaveBar p{margin:0;line-height:1.35}.configSaveBar .buttonRow{margin:0;flex-shrink:0}.configMessage{border-left:3px solid #55d0d8;background:#102732;padding:14px 18px;white-space:pre-line;line-height:1.5;margin-bottom:20px}.configMessage.error{border-color:#ff8597;background:#321f2a}
.configSummary{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:14px;margin-bottom:24px}.configSummary article{background:#111c29;border:1px solid #263749;border-radius:12px;padding:18px}.configSummary small{display:block;color:#9dafc0;margin-bottom:7px}.configSummary strong{font-size:1.12rem;overflow-wrap:anywhere;display:block}.configQuick{display:flex;flex-wrap:wrap;gap:10px;margin-bottom:24px}
.configPageList{list-style:none;padding:0;margin:0;display:grid;gap:10px}.configPageList li{display:grid;grid-template-columns:minmax(0,1fr) 140px auto;align-items:center;gap:18px;background:#0d1722;border:1px solid #2b3c50;border-radius:10px;padding:12px 16px}.configPageList label{margin:0}.configPageList .pageMoves{display:flex;gap:6px}.configPageList button{padding:8px 13px}.configTestFrame{display:block;border:1px solid #40536a;border-radius:10px;background:white;width:100%;height:430px;box-sizing:border-box}.configTestResult{margin:14px 0}.configTestResult p{white-space:pre-line}
.configEnhanced [hidden]{display:none!important}.configFallback{padding:14px;border:1px solid #ffbc64;color:#ffd9a1}
.configConfirmOverlay{position:fixed;inset:0;z-index:10000;display:grid;place-items:center;padding:20px;background:#000b}.configConfirmOverlay[hidden]{display:none}.configConfirmCard{background:#111c29;color:#e5edf6;border:1px solid #526a82;border-radius:14px;padding:24px;width:min(460px,100%);box-sizing:border-box;max-height:80vh;overflow:auto;box-shadow:0 12px 60px #0009}.configConfirmCard h2{margin:0 0 16px;font-size:1.3rem}.configConfirmCard p{white-space:pre-line;overflow-wrap:anywhere;line-height:1.6}.configConfirmActions{display:flex;justify-content:flex-end;gap:12px;margin-top:24px}.configConfirmActions button{min-width:88px}
@media(max-width:850px){.configLayout{grid-template-columns:1fr;gap:18px}.configNavigation{display:none}.configMobileLabel{display:block!important;margin:0 0 20px}.configSummary{grid-template-columns:1fr 1fr}.configEnhanced fieldset{padding:18px}}
@media(max-width:520px){.configSummary{grid-template-columns:1fr}.configSaveBar{padding:10px 12px;gap:8px;align-items:center}.configSaveBar p{font-size:.8rem;max-width:35vw}.configSaveBar button{padding:10px;font-size:.85rem}.configPageList li{grid-template-columns:minmax(0,1fr) 95px;gap:10px}.configPageList .pageMoves{grid-column:1/-1;justify-content:flex-end}.configEnhanced fieldset{padding:14px}.configLayout{margin-top:16px}}
</style>)HTML";
 return css;
}
const char *configUiScript() {
 static const char script[] PROGMEM=R"HTML(<script>
(()=>{'use strict';
const form=document.querySelector('form[action="/save"]');if(!form)return;
const en=document.documentElement.lang==='en',t=(de,english)=>en?english:de;
const by=id=>document.getElementById(id),control=n=>form.elements.namedItem(n);
const make=(tag,cls,text)=>{const e=document.createElement(tag);if(cls)e.className=cls;if(text!==undefined)e.textContent=text;return e};
// Captive WLAN browsers can suppress native confirm() dialogs. Use DOM buttons.
let confirmation=null,confirmOverlay,confirmCard,confirmText,confirmCancel,confirmAccept;
function finishConfirmation(accepted){
 if(!confirmation)return;const pending=confirmation;confirmation=null;confirmOverlay.hidden=true;
 if(pending.focus?.isConnected)pending.focus.focus({preventScroll:true});pending.resolve(accepted);
}
window.flightwallConfirm=message=>{
 if(confirmation)return Promise.resolve(false);
 if(!confirmOverlay){
  confirmOverlay=make('div','configConfirmOverlay');confirmOverlay.id='configConfirm';confirmOverlay.hidden=true;
  confirmCard=make('section','configConfirmCard');confirmCard.setAttribute('role','dialog');confirmCard.setAttribute('aria-modal','true');confirmCard.setAttribute('aria-labelledby','configConfirmTitle');confirmCard.setAttribute('aria-describedby','configConfirmText');
  const title=make('h2','',t('Bitte bestätigen','Please confirm'));title.id='configConfirmTitle';confirmText=make('p');confirmText.id='configConfirmText';
  const actions=make('div','configConfirmActions');confirmCancel=make('button','secondary',t('Abbruch','Cancel'));confirmCancel.type='button';confirmCancel.id='configConfirmCancel';confirmAccept=make('button','','OK');confirmAccept.type='button';confirmAccept.id='configConfirmAccept';
  confirmCancel.addEventListener('click',()=>finishConfirmation(false));confirmAccept.addEventListener('click',()=>finishConfirmation(true));actions.append(confirmCancel,confirmAccept);confirmCard.append(title,confirmText,actions);confirmOverlay.append(confirmCard);document.body.append(confirmOverlay);
  confirmOverlay.addEventListener('click',e=>{if(e.target===confirmOverlay)finishConfirmation(false)});
  document.addEventListener('keydown',e=>{if(!confirmation)return;if(e.key==='Escape'){e.preventDefault();finishConfirmation(false)}else if(e.key==='Tab'){e.preventDefault();(document.activeElement===confirmCancel?confirmAccept:confirmCancel).focus()}},true);
  document.addEventListener('focusin',e=>{if(confirmation&&!confirmCard.contains(e.target))confirmCancel.focus()});
 }
 return new Promise(resolve=>{confirmation={resolve,focus:document.activeElement};confirmText.textContent=String(message);confirmOverlay.hidden=false;confirmCancel.focus()});
};
const originalFields=[...form.querySelectorAll('fieldset')],originalControls=[...form.elements];
const originalField=n=>originalControls.find(e=>e.name===n)?.closest('fieldset');
// HTML defaults reflect the server, unlike current values restored by autofill.
const savedAccess=new Map(['wifiSsid','wifiPassword','wifiOpen','otaPassword','otaDisable'].map(n=>{const e=control(n);return [n,e.type==='checkbox'?e.defaultChecked:e.defaultValue]}));
let active='overview',saving=false,testing=false,baseline,ready=false;
try{
const layout=make('div','configLayout'),nav=make('nav','configNavigation'),content=make('main','configContent');nav.setAttribute('aria-label',t('Konfigurationsbereiche','Configuration sections'));layout.append(nav,content);form.prepend(layout);
const mobileLabel=make('label','configMobileLabel',t('Bereich','Section')),mobile=make('select');mobile.id='configSectionChoice';mobileLabel.hidden=true;mobileLabel.append(mobile);content.append(mobileLabel);
const areas=[['overview',t('Übersicht','Overview'),t('Die wichtigsten Werte auf einen Blick. Betriebsprofile laden oder die aktuellen Formularwerte als Profil sichern.','Key settings at a glance. Load an operating profile or save the current form as a profile.')],['location',t('Standort & Flugauswahl','Location & aircraft'),t('Wo steht FlightWall, und welche Flugzeuge sollen angezeigt werden?','Where is FlightWall, and which aircraft should be displayed?')],['display',t('Anzeige & Radar','Display & radar'),t('Anzeige bei Flugverkehr, Ruheanzeige und allgemeine Darstellung getrennt einstellen.','Configure aircraft display, idle display and general appearance separately.')],['sources',t('Datenquellen & Routen','Sources & routes'),t('Empfänger und Routendienste. Verbindungstests stehen unter Tests & Wartung.','Receivers and route services. Connection tests are under Tests & maintenance.')],['weather',t('Wetter','Weather'),t('Wetterdaten über MQTT ergänzen. Lokale Sensorwerte haben weiterhin Vorrang.','Add weather data via MQTT. Local sensor readings retain priority.')],['network',t('Netzwerk & System','Network & system'),t('Verbindung, Sprache und Zugangsschutz. WLAN- und OTA-Änderungen benötigen einen Neustart.','Connection, language and access control. Wi-Fi and OTA changes require a restart.')],['maintenance',t('Tests & Wartung','Tests & maintenance'),t('Tests speichern keine Einstellungen. Sicherungen und Lookup-Dateien werden separat verwaltet.','Tests do not save settings. Backups and lookup files are managed separately.')]];
const panels=new Map(),navButtons=new Map();
for(const [id,title,intro]of areas){const section=make('section','configPanel');section.id='config-'+id;section.append(make('h2','',title),make('p','configIntro',intro));panels.set(id,section);content.append(section);const b=make('button','',title);b.type='button';b.dataset.area=id;b.addEventListener('click',()=>show(id,true));nav.append(b);navButtons.set(id,b);mobile.append(new Option(title,id))}
const feedback=make('div','configMessage');feedback.id='configFeedback';feedback.hidden=true;feedback.setAttribute('role','status');content.insertBefore(feedback,mobileLabel.nextSibling);
function message(text,error=false){feedback.textContent=text;feedback.classList.toggle('error',error);feedback.hidden=false}
function show(id,focus=false){if(!panels.has(id))id='overview';active=id;for(const [key,p]of panels)p.hidden=key!==id;for(const [key,b]of navButtons){if(key===id)b.setAttribute('aria-current','page');else b.removeAttribute('aria-current')}mobile.value=id;try{history.replaceState(null,'','#'+id)}catch(_){/* Captive browsers may restrict history. */}if(focus){const h=panels.get(id).querySelector('h2');h.tabIndex=-1;h.focus({preventScroll:true});layout.scrollIntoView({block:'start',behavior:'smooth'})}}
mobile.addEventListener('change',()=>show(mobile.value));
function card(area,title){const f=make('fieldset');f.append(make('legend','',title));panels.get(area).append(f);return f}
function grid(parent){const d=make('div','fieldGrid');parent.append(d);return d}
function take(names,dest){for(const name of names){const e=control(name),label=e?.closest('label');if(label)dest.append(label)}}
const mixed=originalField('activeAdsbSource'),displayOriginal=originalField('display');
const siteCard=card('location',t('Standortprofile','Site profiles'));
for(const node of [by('siteProfileChoice')?.closest('.fieldGrid'),by('siteProfilesData'),by('siteAirportsData'),by('siteProfileHint'),by('siteProfileFields')])if(node)siteCard.append(node);
for(const [id,de,english]of [['New','Standort hinzufügen','Add site'],['Apply','Standort im Formular übernehmen','Update site in form'],['Delete','Standort entfernen','Remove site']]){const b=by('siteProfile'+id);if(b){b.textContent=t(de,english);b.classList.add(id==='Delete'?'danger':'secondary')}}
const siteHint=by('siteProfileHint');if(siteHint){const more=make('details');more.append(make('summary','',t('Flughafen-Vorlagen · 150 km','Airport templates · 150 km')),make('p','muted',siteHint.textContent));siteCard.append(more);siteHint.textContent=t('Auswahl und Änderungen werden erst mit „Änderungen speichern“ aktiviert.','Selection and changes take effect only after Save changes.')}
const mqttLabel=control('mqttWeather')?.closest('label');if(mqttLabel){for(const node of [...mqttLabel.childNodes])if(node.nodeType===Node.TEXT_NODE)node.remove();mqttLabel.append(document.createTextNode(t(' MQTT-Wetterdaten empfangen',' Receive MQTT weather data')))}
const filters=card('location',t('Flugzeugauswahl','Aircraft selection'));take(['radius','farElevation','hideSport','altitudeFilter','maximumAltitude'],grid(filters));
const siteFields=by('siteProfileFields');if(siteFields)take(['observerElevation'],siteFields);
const routes=card('sources',t('Routen ergänzen','Route enrichment'));take(['routesEnabled','adsbDbFallback','routeUrl'],grid(routes));
const diagnostics=card('maintenance',t('Verbindungstests','Connection tests'));take(['routeTestCallsign'],grid(diagnostics));
diagnostics.append(make('p','muted',t('ADS-B prüft die gespeicherten Quellen. Routen- und MQTT-Test verwenden die Formularwerte, ohne sie zu speichern.','ADS-B checks saved sources. Route and MQTT tests use form values without saving them.')));
const testButtons=make('div','buttonRow');diagnostics.append(testButtons);
const testResult=make('div','configTestResult');testResult.id='configTestResult';testResult.setAttribute('role','status');diagnostics.append(testResult);
const emergency=card('maintenance',t('Anzeigen prüfen','Display tests'));take(['emergencyTestCode','emergencyTestCount'],grid(emergency));const displayButtons=make('div','buttonRow');emergency.append(displayButtons);emergency.append(make('p','muted',t('Die Notfallsimulation endet spätestens nach zwei Minuten. Der Matrix-Test läuft etwa 23 Sekunden.','The emergency simulation ends after two minutes. The matrix test runs for about 23 seconds.')));
const allTestButtons=[...form.querySelectorAll('button[formaction]')];
for(const b of allTestButtons){const path=b.getAttribute('formaction');b.formNoValidate=true;b.type='button';b.dataset.testPath=path;b.addEventListener('click',()=>{show('maintenance');test(path)});(path==='/test-route'||path==='/test-adsb'||path==='/test-mqtt'?testButtons:displayButtons).append(b)}
// All remaining original cards retain their controls and names.
for(const f of originalFields){
 let area='display';
 if(f.id==='settingsProfilesPanel')area='overview';
 else if(f===mixed)area='sources';
 else if(f.contains(control('wifiSsid'))||f.contains(control('otaPassword'))||f.contains(control('uiLanguage')))area='network';
 else if(f.contains(control('mqttWeather')))area='weather';
 else if(f.contains(by('configRestoreFile'))||f.querySelector('a[href="/lookups"]'))area='maintenance';
 else if(!control('display')&&f===originalField('radius'))area='location';
 if(f===mixed){f.querySelector('legend').textContent=t('ADS-B-Quellen','ADS-B sources');f.querySelectorAll('hr').forEach(e=>e.remove());for(const p of [...f.querySelectorAll('p')])if(p.textContent.includes('Notfalltest')||p.textContent.includes('emergency test'))p.remove()}
 if(f.querySelector('input,select,textarea,a'))panels.get(area).append(f);else f.remove();
}
// Brightness and quiet hours belong together, including on headless devices.
const brightness=originalField('autoLight')||card('display',t('Helligkeit & Nachtruhe','Brightness & quiet hours'));brightness.querySelector('legend').textContent=t('Helligkeit & Nachtruhe','Brightness & quiet hours');
take(['statusLedBrightness','quietHours','quietMatrixMode','quietStart','quietEnd'],grid(brightness));brightness.append(make('p','muted',t('Nachtruhe darf über Mitternacht reichen. Gleiche Anfangs- und Endzeit deaktiviert sie.','Quiet hours may span midnight. Equal start and end times disable them.')));
if(displayOriginal){for(const p of [...displayOriginal.querySelectorAll('p')])p.remove();displayOriginal.querySelector('legend').textContent=t('Matrixdisplay','Matrix display')}
if(control('aircraftFinder')){
 const finder=card('display',t('Flugzeug-Finder','Aircraft finder'));
 take(['aircraftFinder'],finder);
 finder.append(make('p','muted',t('Nach einem Radarklick zeigt die Matrix acht Sekunden Richtung, Höhenwinkel und nächste Annäherung. Bezug ist die eingestellte Blickrichtung. Fehlende Höhenwerte werden ausgelassen.','After a radar click, the matrix shows direction, elevation and closest approach for eight seconds. Directions use the configured viewing heading. Missing altitude values are omitted.')));
}
// Unified idle choice is a view over the existing stored flags; initial combinations are never rewritten.
const idle=control('matrixRain')?card('display',t('Ohne angezeigtes Flugzeug','Without a displayed aircraft')):null;
let idleChoice=null;
if(idle){
 const flags=make('div');flags.hidden=true;idle.append(flags);take(['environmentIdle','matrixRain','christmasIdle','airportBoard','radarIdleEnabled','matrixIdleRadar'],flags);
 const label=make('label','',t('Ruheanzeige','Idle display'));idleChoice=make('select');idleChoice.id='configIdleChoice';label.append(idleChoice);idle.append(label);
 const big=!!control('matrixIdleRadar');
 for(const [v,de,english]of [['empty','Leer / nur Betriebspunkt','Blank / activity pixel only'],['weather',big?'Wetter oben, Radar unten':'Wetter','Weather'+(big?' above radar':'')],['radar','Radar','Radar'],['rain','Matrix-Regen','Matrix rain'],['christmas','Weihnachten','Christmas']])idleChoice.append(new Option(t(de,english),v));
 if(control('airportBoard')){
  idleChoice.append(new Option(t('Flughafentafel','Airport board'),'airport-board'));
  const airport=make('div');airport.id='configAirportBoardOptions';take(['airportBoardCode'],airport);
  const list=make('datalist');list.id='airportBoardAirports';const seen=new Set();
  for(const rows of [by('siteAirportsData')?.value,by('siteZonsAirportsData')?.textContent]){
   for(const item of JSON.parse(rows||'[]')){
    if(seen.has(item.code))continue;
    seen.add(item.code);const option=make('option');option.value=item.code;option.label=item.name;list.append(option);
   }
  }
  airport.append(list,make('p','muted',t('Flughafencode wählen oder eingeben. Die Tafel zeigt passende Beobachtungen aus dem Tagesjournal.','Choose or enter an airport code. The board shows matching observations from the daily journal.')));
  idle.append(airport);
 }
 const extra=make('div');extra.id='configChristmasOptions';take(['christmasPterosaur','christmasUnicorn'],extra);idle.append(extra);
 const previewLabel=make('label','',t('Figur zur Vorschau','Figure to preview'));
 const preview=make('select');preview.id='christmasPreviewFigure';
 const figures=[
  ['Weihnachtsmann','Santa'],['Flugzeug','Airplane'],['Flugsaurier','Pterosaur'],
  ['Einhorn','Unicorn'],['Pinguin','Penguin'],['Schneemann','Snowman'],
  ['Wichtel auf dem Stern','Elf on a star'],['Weihnachtseule','Christmas owl'],
  ['Laufender Elefant','Walking elephant'],['Giraffe','Giraffe'],
  ['Bagger','Excavator'],['Hubschrauber mit Päckchen','Helicopter with gift'],['Trabendes Pferd','Trotting horse'],
  ['Weihnachtsengel','Christmas angel']
 ];
 figures.forEach(([de,en],index)=>preview.append(new Option(t(de,en),String(index+1))));
 preview.value='7';previewLabel.append(preview);
 const play=make('button','',t('Auf der Matrix abspielen','Play on the matrix'));
 play.type='button';play.id='playChristmasPreview';
 const previewStatus=make('p','muted');previewStatus.setAttribute('role','status');
 play.addEventListener('click',async()=>{
  play.disabled=true;previewStatus.textContent='';
  try{
   const response=await fetch('/christmas-preview',{
    method:'POST',headers:{'X-FlightWall-Config':'1'},body:new URLSearchParams({figure:preview.value})
   });
   previewStatus.textContent=await response.text();
  }catch{
   previewStatus.textContent=t('Vorschau konnte nicht gestartet werden.','Could not start preview.');
  }finally{play.disabled=false}
 });
 idle.append(previewLabel,play,previewStatus);
 idle.append(make('p','muted',t('Nachtruhe und ausgeschaltetes Display haben Vorrang. Die Radarseite während der Flugzeuganzeige wird separat gewählt.','Quiet hours and display off take priority. The radar page during aircraft display is configured separately.')));
 function applyIdleChoice(){
  const v=idleChoice.value;for(const n of ['environmentIdle','matrixRain','christmasIdle','airportBoard','radarIdleEnabled']){const e=control(n);if(e)e.checked=n==='environmentIdle'?v==='weather':n==='matrixRain'?v==='rain':n==='christmasIdle'?v==='christmas':n==='airportBoard'?v==='airport-board':v==='radar'}
  if(big)control('matrixIdleRadar').value=v==='radar'?'full':v==='weather'?'lower':'off';refresh();
 }
 // Native selects emit input before change; update stored fields before the form's refresh.
 idleChoice.addEventListener('input',applyIdleChoice);
 idleChoice.addEventListener('change',applyIdleChoice);
}
// Replace the separate order selectors with a keyboard/touch-friendly ordered list.
let pageList=null;
if(control('page0On')){
 const pageCard=originalField('page0On'),oldGrid=pageCard.querySelector('.pageSettings'),orders=pageCard.querySelector('.orderGrid');
 pageList=make('ol','configPageList');pageList.id='configPageList';oldGrid.before(pageList);orders.hidden=true;const preceding=orders.previousElementSibling;if(preceding?.tagName==='P')preceding.hidden=true;
 const rows=new Map();for(let i=0;i<8;i++){const li=make('li');li.dataset.page=String(i);const on=control('page'+i+'On').closest('label'),duration=control('page'+i+'Sec').closest('label');li.append(on,duration);const moves=make('div','pageMoves');
  for(const [delta,symbol]of [[-1,'↑'],[1,'↓']]){const b=make('button','secondary',symbol);b.type='button';b.dataset.delta=String(delta);b.setAttribute('aria-label',on.textContent.trim()+t(delta<0?' nach oben':' nach unten',delta<0?' up':' down'));b.addEventListener('click',()=>{const order=[...pageList.children].map(e=>Number(e.dataset.page));const at=order.indexOf(i),to=at+delta;if(to<0||to>=8)return;[order[at],order[to]]=[order[to],order[at]];order.forEach((v,n)=>control('order'+n).value=String(v));refresh()});moves.append(b)}li.append(moves);rows.set(i,li);pageList.append(li);
 }
 oldGrid.remove();pageList._rows=rows;
}
// Keep immediate profile-management actions secondary to load/save-as-new.
const profilePanel=by('settingsProfilesPanel');if(profilePanel){profilePanel.querySelector('legend').textContent=t('Betriebsprofile','Operating profiles');const details=make('details'),summary=make('summary','',t('Profile verwalten · wird sofort gespeichert','Manage profiles · saved immediately'));details.append(summary);const actions=make('div','buttonRow');details.append(actions);for(const id of ['Overwrite','Rename','Delete']){const b=by('settingsProfile'+id);b.classList.add(id==='Delete'?'danger':'secondary');actions.append(b)}profilePanel.append(details);by('settingsProfileLoad').classList.add('secondary');by('settingsProfileName').addEventListener('keydown',e=>{if(e.key==='Enter')e.preventDefault()})}
// De-emphasize technical options without disabling or omitting any submitted value.
for(const names of [['adsbUrl1','adsbUrl2'],['routeUrl'],['windDirectionTopic','windSpeedTopic','windGustTopic','rainTopic','mqttTemperatureTopic','mqttHumidityTopic','mqttPressureTopic','mqttDewPointTopic','mqttWeatherElevation'],['customText','customScrollSpeed']]){
 const owner=control(names[0])?.closest('fieldset');if(!owner)continue;const d=make('details');d.append(make('summary','',t('Erweitert','Advanced')));take(names,grid(d));owner.append(d)
}
// Put common idle choice first; disclose longer page/radar/mounting cards on demand.
const displayPanel=panels.get('display'),pageCard=control('page0On')?.closest('fieldset'),radarCard=control('radarTrails')?.closest('fieldset');
if(pageCard&&control('matrixPageProfile')){
 take(['matrixPageProfile'],grid(pageCard));
 const hint=make('p','muted',t('Vereinfacht: 8 s Beobachten, mindestens 6 s Fluginformationen, 4 s Radar. Bei nahem CPA bleibt Beobachten 12 s sichtbar. Beide Matrixgrößen nutzen die ganze Fläche. Bisherige Seitenwahl, Zeiten und Anordnung bleiben gespeichert.','Simplified: observe for 8 s, flight information for at least 6 s, radar for 4 s. Near CPA, observe lasts 12 s. Both matrix sizes use the full screen. Existing page choices, timings and layout stay saved.'));
 pageCard.append(hint);
}
if(pageCard&&control('matrixLayout'))take(['matrixLayout'],grid(pageCard));
if(idle&&control('matrixRadarLabels'))take(['matrixRadarLabels'],grid(idle));
if(radarCard){
 const g=grid(radarCard);take(['radarTrails','radarShowRadius','radarHideGround','radarSweepStyle','radarSweepInterval','radarSweepDuration'],g);
 for(const name of ['radarSweepStyle','radarSweepInterval','radarSweepDuration'])control(name)?.closest('label').classList.add('third');
 const d=make('details');d.append(make('summary','',t('Hinweise zum Radar','Radar notes')));for(const p of [...radarCard.querySelectorAll('p')])d.append(p);radarCard.append(d);
}
function disclose(f,title){if(!f)return;const d=make('details','configCard');d.append(make('summary','',title));f.before(d);d.append(f)}
if(displayOriginal)displayPanel.append(displayOriginal);
if(idle)displayPanel.append(idle);
if(pageCard){displayPanel.append(pageCard);disclose(pageCard,t('Bei Flugzeuganzeige · Seiten & Reihenfolge','When displaying aircraft · pages & order'))}
if(radarCard){displayPanel.append(radarCard);disclose(radarCard,t('Radardarstellung','Radar appearance'))}
displayPanel.append(brightness);disclose(brightness,t('Helligkeit & Nachtruhe','Brightness & quiet hours'));
for(const n of ['bootShowIp','matrixOrientation','matrixReducedWidth']){const f=control(n)?.closest('fieldset');if(f&&f.parentElement===displayPanel){displayPanel.append(f);disclose(f,f.querySelector('legend').textContent)}}
for(const p of [...document.body.querySelectorAll('p.muted')])if(p.textContent.startsWith('UP/DOWN:'))p.remove();
// Compact overview is derived from draft fields, using textContent for all user data.
const summary=make('div','configSummary');summary.id='configSummary';panels.get('overview').insertBefore(summary,panels.get('overview').children[2]);
const summaries=[];for(const title of [t('Standort','Location'),t('Flugzeugauswahl','Aircraft selection'),t('Darstellung','Appearance')]){const a=make('article');a.append(make('small','',title));const v=make('strong');a.append(v);summary.append(a);summaries.push(v)}
const quick=make('div','configQuick');for(const id of ['location','display','maintenance']){const b=make('button','secondary',areas.find(a=>a[0]===id)[1]);b.type='button';b.addEventListener('click',()=>show(id,true));quick.append(b)}summary.after(quick);
const footer=make('div','configSaveBar'),state=make('p');state.id='configSaveState';state.setAttribute('aria-live','polite');const actions=make('div','buttonRow'),discard=make('button','secondary',t('Verwerfen','Discard')),save=make('button','',t('Änderungen speichern','Save changes'));discard.type='button';save.type='submit';save.id='configSave';discard.id='configDiscard';actions.append(discard,save);footer.append(state,actions);form.append(footer);
for(const b of [...form.querySelectorAll('button[type=submit]')])if(b!==save&&!b.hasAttribute('formaction'))b.remove();
const testNames=new Set(['routeTestCallsign','emergencyTestCode','emergencyTestCount']);
function values(){return [...form.elements].filter(e=>e.name&&!testNames.has(e.name)&&e.type!=='file'&&e.type!=='submit').map(e=>[e.name,e.type==='checkbox'?e.checked:e.value]).sort((a,b)=>a[0].localeCompare(b[0]))}
function dirty(){return JSON.stringify(values())!==baseline}
function reveal(e){const panel=e.closest('.configPanel');if(panel)show(panel.id.slice(7));for(let p=e.parentElement;p&&p!==form;p=p.parentElement)if(p.tagName==='DETAILS')p.open=true}
function refresh(){
 if(!ready)return;
 summaries[0].textContent=control('siteName').value||t('Ohne Bezeichnung','Unnamed');summaries[1].textContent=control('radius').value+' km'+(control('altitudeFilter').checked?' · ≤ '+control('maximumAltitude').value+' ft':'');summaries[2].textContent=control('display')?(control('display').checked?t('Matrix eingeschaltet','Matrix on'):t('Matrix ausgeschaltet','Matrix off')):t('Webdisplay / Headless','Web display / headless');
 if(idleChoice){const v=control('airportBoard')?.checked?'airport-board':control('christmasIdle').checked?'christmas':control('matrixRain').checked?'rain':control('matrixIdleRadar')?(control('matrixIdleRadar').value==='off'?'empty':control('matrixIdleRadar').value==='full'||!control('environmentIdle').checked?'radar':'weather'):control('environmentIdle').checked?'weather':control('radarIdleEnabled')?.checked?'radar':'empty';idleChoice.value=v;by('configChristmasOptions').hidden=v!=='christmas';const airport=by('configAirportBoardOptions');if(airport)airport.hidden=v!=='airport-board'}
 control('maximumAltitude').closest('label').hidden=!control('altitudeFilter').checked;
 for(const n of ['radarSweepStyle','radarSweepDuration'])if(control(n))control(n).closest('label').hidden=control('radarSweepInterval').value==='0';
 if(pageList){const simple=control('matrixPageProfile')?.value==='simple';pageList.hidden=simple;for(const name of ['matrixLayout','smooth']){const field=control(name)?.closest('label');if(field)field.hidden=simple}for(let i=0;i<8;i++){const row=pageList._rows.get(Number(control('order'+i).value));if(row)pageList.append(row)}[...pageList.children].forEach((li,i)=>{const bs=li.querySelectorAll('button');bs[0].disabled=i===0;bs[1].disabled=i===7})}
 const changed=dirty();state.textContent=saving?t('Wird gespeichert …','Saving …'):changed?t('Ungespeicherte Änderungen','Unsaved changes'):t('Keine erkannten Änderungen','No detected changes');save.disabled=saving;discard.disabled=saving||!changed;
}
form.addEventListener('input',refresh);form.addEventListener('change',refresh);form.addEventListener('click',()=>setTimeout(refresh,0));
form.addEventListener('focusin',()=>setTimeout(refresh,0));window.addEventListener('pageshow',refresh);
form.addEventListener('invalid',e=>{reveal(e.target);e.target.setAttribute('aria-invalid','true');message(t('Bitte das markierte Feld prüfen.','Please check the highlighted field.'),true)},true);
form.addEventListener('input',e=>e.target.removeAttribute('aria-invalid'));
window.addEventListener('beforeunload',e=>{if(ready&&!saving&&dirty()){e.preventDefault();e.returnValue=''}});
discard.addEventListener('click',async()=>{if(!await window.flightwallConfirm(t('Ungespeicherte Einstellungen verwerfen? Bereits gespeicherte Betriebsprofile bleiben erhalten.','Discard unsaved settings? Already saved operating profiles are retained.')))return;saving=true;location.reload()});
async function test(path){
 if(testing)return;testing=true;allTestButtons.forEach(b=>b.disabled=true);testResult.replaceChildren(make('p','',t('Test läuft … Die Einstellungen werden nicht gespeichert.','Test running … Settings will not be saved.')));
 try{let r=await fetch(path,{method:'POST',body:new URLSearchParams(new FormData(form))});let body=await r.text();const resultUrl=r.url;
  if(['/test-route','/test-adsb','/test-mqtt'].includes(path)){
   let rounds=0;while(r.status===202&&rounds++<180){await new Promise(resolve=>setTimeout(resolve,1000));r=await fetch(resultUrl,{cache:'no-store'});body=await r.text()}
   const note=make('p','',r.status===202?t('Test läuft noch. Bitte später erneut prüfen.','Test is still running. Please check again later.'):r.ok?t('Test abgeschlossen.','Test completed.'):t('Test meldet einen Fehler.','Test reported an error.'));testResult.replaceChildren(note);
   const frame=make('iframe','configTestFrame');frame.title=t('Testergebnis','Test result');frame.setAttribute('sandbox','');frame.srcdoc=body;testResult.append(frame);
  }else testResult.replaceChildren(make('p','',r.ok?t('Anzeige-Test umgeschaltet. Ergebnis auf der Anzeige beziehungsweise Statusseite prüfen.','Display test toggled. Check the display or status page.'):t('Test konnte nicht gestartet werden.','Could not start test.')));
 }catch(e){testResult.replaceChildren(make('p','',t('Test nicht erreichbar. Eingaben bleiben erhalten.','Test unavailable. Form values retained.')))}finally{testing=false;allTestButtons.forEach(b=>b.disabled=false)}
}
form.addEventListener('submit',async e=>{
 if(e.defaultPrevented)return;const path=e.submitter?.getAttribute('formaction');if(path){e.preventDefault();show('maintenance');test(path);return}
 e.preventDefault();if(saving)return;
 // Site editor has synchronized its hidden model in its earlier submit listener.
 if(!form.checkValidity())return;
 const changedNetwork=[];const old=new Map(JSON.parse(baseline));
 if(control('wifiSsid').value!==old.get('wifiSsid')||control('wifiPassword').value||control('wifiOpen').checked!==old.get('wifiOpen'))changedNetwork.push(t('WLAN-Zugang','Wi-Fi access'));
 if(control('otaPassword').value||control('otaDisable').checked!==old.get('otaDisable'))changedNetwork.push(t('OTA-Zugangsschutz','OTA access control'));
 if(changedNetwork.length&&!await window.flightwallConfirm(t('Nach dem Speichern ist ein Neustart erforderlich für: ','Saving requires a restart for: ')+changedNetwork.join(', ')))return;
 saving=true;refresh();
 try{const r=await fetch('/save',{method:'POST',headers:{'X-FlightWall-Config':'1'},body:new URLSearchParams(new FormData(form))});
  if(!r.ok){const doc=new DOMParser().parseFromString(await r.text(),'text/html');throw Error(doc.body.textContent.trim()||'HTTP '+r.status)}
  const result=await r.json();if(!result.ok)throw Error(t('Speichern fehlgeschlagen.','Save failed.'));
  if(result.restart){message(t('Gespeichert. Der Controller startet neu; die Verbindung wird anschließend erneut geöffnet.','Saved. Controller restarting; reconnecting shortly.'));setTimeout(()=>location.reload(),9000)}
  else{try{sessionStorage.setItem('flightwall-config-saved','1')}catch(_){}location.reload()}
 }catch(err){saving=false;message(err.message,true);refresh()}
});
const wifi=control('wifiSsid');if(wifi)wifi.required=true;
ready=true;baseline=JSON.stringify(values().map(([n,v])=>[n,savedAccess.has(n)?savedAccess.get(n):v]));document.body.classList.add('configEnhanced');mobileLabel.hidden=false;show(location.hash.slice(1));refresh();
try{if(sessionStorage.getItem('flightwall-config-saved')){sessionStorage.removeItem('flightwall-config-saved');message(t('Einstellungen gespeichert.','Settings saved.'))}}catch(_){}
}catch(error){const note=make('p','configFallback',t('Die vereinfachte Navigation konnte nicht geladen werden. Alle vorhandenen Eingabefelder bleiben verfügbar.','Simplified navigation could not be loaded. All existing controls remain available.'));form.prepend(note);console.error(error)}
})();
</script>)HTML";
 return script;
}
