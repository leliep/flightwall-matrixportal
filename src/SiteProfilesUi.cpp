#include "SiteProfiles.hpp"

const char *zonsAirportTemplatesHtml() {
  static const char html[] PROGMEM =
      "<script type='application/json' id='siteZonsAirportsData'>"
#include "ZonsAirports.generated.inc"
      "</script>";
  return html;
}

const char *siteProfilesEditorScript() {
  static const char script[] PROGMEM = R"HTML(<script>
(()=>{
const hidden=document.getElementById('siteProfilesData');if(!hidden)return;
const form=hidden.form,choose=document.getElementById('siteProfileChoice'),hint=document.getElementById('siteProfileHint'),group=document.getElementById('siteProfileFields');
const english=document.documentElement.lang==='en',text=(de,en)=>english?en:de;
const confirmChange=message=>window.flightwallConfirm?window.flightwallConfirm(message):Promise.resolve(confirm(message));
let model=JSON.parse(hidden.value),airports=JSON.parse(document.getElementById('siteAirportsData').value),request=0;
const zonsAirports=JSON.parse(document.getElementById('siteZonsAirportsData')?.textContent??'[]');
// Additional templates are not part of the 1,000 km Zons catalogue.
// OurAirports: https://ourairports.com/airports/OMDB/ and /OMAA/.
const additionalAirports=[{"code":"DXB","name":"Dubai International","latitude":25.24979,"longitude":55.370992,"elevation_m":19},{"code":"AUH","name":"Abu Dhabi / Zayed International","latitude":24.440966,"longitude":54.649237,"elevation_m":27}];
const fields={name:form.elements.namedItem('siteName'),latitude:form.elements.namedItem('siteLat'),longitude:form.elements.namedItem('siteLon'),elevation_m:form.elements.namedItem('observerElevation'),view_heading:form.elements.namedItem('viewHeading')};
// Keep the existing elevation input, but show all profile fields together.
if(group&&fields.elevation_m)group.append(fields.elevation_m.closest('label'));
for(const input of Object.values(fields)){
 if(input.type==='number')input.required=true;
 input.addEventListener('input',()=>{input.setCustomValidity('');input.removeAttribute('aria-invalid')});
 input.addEventListener('invalid',()=>{input.setAttribute('aria-invalid','true');hint.textContent=text('Bitte die markierten Standortangaben ausfüllen oder korrigieren.','Please complete or correct the highlighted site fields.')});
}
function sync(){hidden.value=JSON.stringify(model)}
function options(){
 choose.replaceChildren();const own=document.createElement('optgroup');own.label=text('Eigene Standorte','Saved sites');
 model.profiles.forEach((p,i)=>own.append(new Option(p.name||text('Standort ','Site ')+(i+1),'p:'+i)));
 choose.append(own);
 const localCodes=new Set(airports.map(airport=>airport.code));
 airportOptions(text('Flughafen-Vorlagen · 150 km','Airport templates · 150 km'), airports, 'a:');
 airportOptions(text('Großflughäfen · 1.000 km ab Zons','Large airports · 1,000 km from Zons'),
   zonsAirports.filter(airport=>!localCodes.has(airport.code)), 'z:');
 const listedCodes=new Set([...localCodes,...zonsAirports.map(airport=>airport.code)]);
 airportOptions(text('Weitere Flughäfen','Additional airports'),
   additionalAirports.filter(airport=>!listedCodes.has(airport.code)), 'x:');
 choose.value='p:'+model.active;sync();
}
function airportOptions(label, rows, prefix){
 const group=document.createElement('optgroup');
 group.label=label;
 const distance=airport=>Number.isFinite(airport.distance_km)?airport.distance_km:Infinity;
 for(const airport of [...rows].sort((a,b)=>distance(a)-distance(b)||a.name.localeCompare(b.name))){
  const suffix=Number.isFinite(airport.distance_km)?' · '+airport.distance_km.toFixed(0)+' km':'';
  group.append(new Option(airport.name+' ('+airport.code+')'+suffix,prefix+airport.code));
 }
 if(group.children.length)choose.append(group);
}
function fill(){const p=model.profiles[model.active];for(const [k,input] of Object.entries(fields))input.value=p[k];options()}
function remember(){
 for(const input of Object.values(fields)){
  const missing=input.type==='number'&&(input.value.trim()===''||!Number.isFinite(Number(input.value)));
  input.setCustomValidity(missing?text('Bitte einen gültigen Zahlenwert eingeben.','Please enter a valid number.'):'');
  if(!input.checkValidity()){input.reportValidity();return false}
 }
 model.profiles[model.active]=Object.fromEntries(Object.entries(fields).map(([k,input])=>[k,k==='name'?input.value:Number(input.value)]));sync();return true;
}
function pending(){hint.textContent=text('Änderungen werden erst mit „Änderungen speichern“ aktiviert.','Changes take effect only after Save changes.')}
async function nearby(){
 const serial=++request,lat=Number(fields.latitude.value),lon=Number(fields.longitude.value);
 airports=[];options();
 if(!Number.isFinite(lat)||!Number.isFinite(lon)||Math.abs(lat)>90||Math.abs(lon)>180)return;
 try{const r=await fetch('/api/site-airports?lat='+encodeURIComponent(lat)+'&lon='+encodeURIComponent(lon),{cache:'no-store'});if(!r.ok)throw Error();const rows=await r.json();if(serial!==request)return;airports=rows;options()}
 catch(e){if(serial===request){airports=[];options();hint.textContent=text('Flughafen-Vorlagen konnten nicht geladen werden.','Airport templates could not be loaded.')}}
}
choose.addEventListener('change',()=>{
 const selected=choose.value;if(!remember()){choose.value='p:'+model.active;return}
 if(selected.startsWith('p:'))model.active=Number(selected.slice(2));
 else {
  if(model.profiles.length>=16){hint.textContent=text('Maximal 16 Standorte.','Maximum 16 sites.');choose.value='p:'+model.active;return}
  const choices=selected.startsWith('z:')?zonsAirports:selected.startsWith('x:')?additionalAirports:airports;
  const a=choices.find(airport=>airport.code===selected.slice(2));if(!a)return;
  const previous=model.profiles[model.active];model.profiles.push({name:a.name+' ('+a.code+')',latitude:a.latitude,longitude:a.longitude,elevation_m:a.elevation_m??previous.elevation_m,view_heading:previous.view_heading});model.active=model.profiles.length-1;
 }
 fill();pending();nearby();
});
document.getElementById('siteProfileNew').addEventListener('click',()=>{
 if(!remember())return;if(model.profiles.length>=16){hint.textContent=text('Maximal 16 Standorte.','Maximum 16 sites.');return}
 model.profiles.push({...model.profiles[model.active],name:''});model.active=model.profiles.length-1;fill();fields.name.focus();pending();
});
document.getElementById('siteProfileApply').addEventListener('click',()=>{if(remember()){options();pending();nearby()}});
document.getElementById('siteProfileDelete').addEventListener('click',async()=>{
 if(model.profiles.length===1){hint.textContent=text('Mindestens ein Standort muss erhalten bleiben.','At least one site must remain.');return}
 if(!await confirmChange(text('Diesen Standort aus der Liste entfernen?','Remove this site from the list?')))return;
 model.profiles.splice(model.active,1);model.active=Math.min(model.active,model.profiles.length-1);fill();pending();nearby();
});
form.addEventListener('submit',e=>{if(e.submitter?.hasAttribute('formaction'))return;if(!remember())e.preventDefault()});
for(const input of [fields.latitude,fields.longitude])input.addEventListener('change',nearby);
options();
})();
</script>)HTML";
  return script;
}
