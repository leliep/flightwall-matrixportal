#include "SettingsProfiles.hpp"
PsramBuffer settingsProfilesUi(bool english) {
 PsramBuffer html;
 html += "<fieldset id='settingsProfilesPanel'><legend>";
 html += english?"Settings profiles":"Einstellungsprofile";
 html += "</legend><div class='fieldGrid'><label>";
 html += english?"Saved profile":"Gespeichertes Profil";
 html += "<select id='settingsProfileChoice'></select></label><label>";
 html += english?"Profile name":"Profilname";
 html += "<input id='settingsProfileName' type='text' maxlength='48'></label><div class='buttonRow fieldWide'>";
 const char *ids[]={"Load","New","Overwrite","Rename","Delete"};
 const char *de[]={"Profil laden","Als neues Profil speichern","Profil überschreiben","Umbenennen","Löschen"};
 const char *en[]={"Load profile","Save as new profile","Overwrite profile","Rename","Delete"};
 for(size_t i=0;i<5;++i){html += "<button type='button' disabled id='settingsProfile";html += ids[i];html += "'>";html += english?en[i]:de[i];html += "</button>";}
 html += "</div></div><p class='muted'>";
 html += english?"Up to eight profiles for this controller. Includes display, radar, filters, brightness, quiet hours and current location. Network/MQTT settings, passwords, lookup data and the saved site list remain separate. Loading fills the form; Save changes activates it without a restart.":"Bis zu acht Profile für diesen Controller: Anzeige, Radar, Filter, Helligkeit, Nachtruhe und aktueller Standort. Netzwerk-/MQTT-Einstellungen, Passwörter, Lookups und die gespeicherte Standortliste bleiben separat. Laden füllt das Formular; „Änderungen speichern“ aktiviert die Werte ohne Neustart.";
 html += "</p><p id='settingsProfileHint' class='muted' role='status'></p></fieldset>";
 return html;
}
const char *settingsProfilesEditorScript() {
 static const char script[] PROGMEM=R"HTML(<script>
(()=>{
const panel=document.getElementById('settingsProfilesPanel');if(!panel)return;
const form=panel.closest('form'),choose=document.getElementById('settingsProfileChoice'),name=document.getElementById('settingsProfileName'),hint=document.getElementById('settingsProfileHint');
const en=document.documentElement.lang==='en',text=(de,enText)=>en?enText:de;
const confirmChange=message=>window.flightwallConfirm?window.flightwallConfirm(message):Promise.resolve(confirm(message));
let profiles=[],fields=[],busy=true;
const buttons=[...panel.querySelectorAll('button')];
const input=k=>form.elements.namedItem(k);
function render(selected=0){
 choose.replaceChildren();profiles.forEach((p,i)=>choose.append(new Option(p.name,String(i))));if(!profiles.length)choose.append(new Option(text('Noch keine Betriebsprofile','No operating profiles yet'),''));
 if(profiles.length){choose.value=String(Math.min(selected,profiles.length-1));name.value=profiles[Number(choose.value)].name}else name.value='';
 for(const b of buttons)b.disabled=busy||(!profiles.length&&b.id!=='settingsProfileNew')||(profiles.length>=8&&b.id==='settingsProfileNew');
 choose.disabled=busy||!profiles.length;
}
choose.addEventListener('change',()=>{name.value=profiles[Number(choose.value)].name});
async function request(payload){
 const r=await fetch('/api/settings-profiles',payload?{method:'POST',headers:{'Content-Type':'application/json','X-FlightWall-Profiles':'1'},body:JSON.stringify(payload)}:{cache:'no-store'});
 if(!r.ok){
  let detail='';try{detail=(await r.text()).trim().slice(0,1600)}catch(e){}
  throw Error(text('Profile konnten nicht gespeichert oder geladen werden (HTTP ','Could not save or load profiles (HTTP ')+r.status+').'+(detail?' '+detail:''));
 }
 return r.json();
}
function capture(){
 const values={};
 for(const k of fields){const e=input(k);if(!e)throw Error(text('Profilfeld fehlt: ','Missing profile field: ')+k);
 if(!e.checkValidity()){e.reportValidity();throw Error(text('Bitte die markierten Einstellungen korrigieren.','Please correct the highlighted settings.'))}
 values[k]=e.type==='checkbox'?e.checked:e.value;
 }
 return values;
}
async function change(action){
 if(busy)return;
 const selected=Number(choose.value)||0,draftName=name.value;
 if(['delete','overwrite'].includes(action)&&!await confirmChange(text('Profil „','Profile “')+(profiles[selected]?.name||'')+text('“ wirklich '+(action==='delete'?'löschen':'überschreiben')+'?','”: '+action+'?')))return;
 try{
 const payload={action,index:selected,name:name.value.trim()};if(action==='new'||action==='overwrite')payload.values=capture();
 busy=true;render(selected);const result=await request(payload);profiles=result.profiles;
 busy=false;render(action==='new'?profiles.length-1:selected);
 hint.textContent=text('Profilliste gespeichert. Die laufenden Einstellungen bleiben unverändert.','Profile list saved. Running settings remain unchanged.');
 }catch(e){hint.textContent=e.message;busy=false;render(selected);name.value=draftName}
}
for(const [id,action]of [['New','new'],['Overwrite','overwrite'],['Rename','rename'],['Delete','delete']])document.getElementById('settingsProfile'+id).addEventListener('click',()=>change(action));
document.getElementById('settingsProfileLoad').addEventListener('click',()=>{
 if(busy||!profiles.length)return;const p=profiles[Number(choose.value)];
 // Preflight every control before changing any field (e.g. incompatible backups).
 for(const [k,v]of Object.entries(p.values)){const e=input(k);if(!e||e.type==='checkbox'&&typeof v!=='boolean'||e.tagName==='SELECT'&&![...e.options].some(o=>o.value===v)){hint.textContent=text('Dieses Profil passt nicht zum Formular.','This profile is incompatible with the form.');return}}
 for(const [k,v]of Object.entries(p.values)){const e=input(k);if(e.type==='checkbox')e.checked=v;else e.value=v;e.dispatchEvent(new Event('input',{bubbles:true}))}
 // The site editor updates only the selected site on submit; its list survives.
 hint.textContent=text('Profil geladen. Mit „Änderungen speichern“ aktivieren. Der aktive Standort wird dabei aktualisiert.','Profile loaded. Save changes to activate; this updates the active site.');
});
request().then(result=>{if(result.storage_error){hint.textContent=result.storage_diagnostic?.ready===false?text('Der Dateispeicher für Profile ist nicht verfügbar. Unter /lookups den Dateispeicher prüfen oder einrichten, danach die Konfigurationsseite neu öffnen.','Profile file storage is unavailable. Check or initialize storage at /lookups, then reopen configuration.'):text('Gespeicherte Profile konnten nicht gelesen werden. Bitte eine Konfigurationssicherung wiederherstellen.','Stored profiles could not be read. Please restore a configuration backup.');return}profiles=result.profiles;fields=result.fields;busy=false;render();hint.textContent=text('Bereit. Profile werden dauerhaft auf diesem Controller gespeichert.','Ready. Profiles are stored permanently on this controller.')}).catch(e=>{hint.textContent=e.message});
})();
</script>)HTML";
 return script;
}
