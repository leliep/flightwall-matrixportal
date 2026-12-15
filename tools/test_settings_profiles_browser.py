#!/usr/bin/env python3
"""Run actual preset/site editors together in isolated headless Chrome fixtures.
Generate fixtures first with test_settings_profiles.py --fixtures DIR.
"""
from pathlib import Path
import argparse,json,re,html,subprocess,tempfile
p=argparse.ArgumentParser();p.add_argument('fixtures',type=Path);p.add_argument('--chrome',default='/Applications/Google Chrome.app/Contents/MacOS/Google Chrome');a=p.parse_args()
root=Path(__file__).resolve().parents[1]
site=re.search(r'R"HTML\((.*?)\)HTML"',(root/'src/SiteProfilesUi.cpp').read_text(),re.S)[1]
checks=r'''<script>
(async()=>{try{
 const by=id=>document.getElementById(id),field=k=>document.querySelector('[name="'+k+'"]'),wait=()=>new Promise(r=>setTimeout(r,30)),assert=(ok,m)=>{if(!ok)throw Error(m)};
 await wait();assert(!by('settingsProfileNew').disabled,'initial ready');
 const click=async id=>{by('settingsProfile'+id).click();await wait()};
 field('radius').value='35';field('maximumAltitude').value='20000';field('viewHeading').value='290';field('siteLat').value='51.795940';field('siteLon').value='6.145030';field('siteName').value='Büro <b>';
 by('settingsProfileName').value='Normal <b>';await click('New');assert(window.saved.length===1,'new persistent');
 assert(!('wifiPassword'in window.saved[0].values)&&!('mqttHost'in window.saved[0].values)&&!('siteProfiles'in window.saved[0].values),'secret/site list copied');
 assert(!document.querySelector('#settingsProfileChoice b'),'name injected HTML');
 assert(window.posts===1&&window.submits===0,'new must not apply running settings');
 field('radius').value='5';field('maximumAltitude').value='1000';field('siteLat').value='0';await click('Load');
 assert(field('radius').value==='35'&&field('maximumAltitude').value==='20000'&&field('siteLat').value==='51.795940','load values');
 assert(field('wifiPassword').value==='keep-secret'&&field('mqttHost').value==='keep-mqtt','network changed');
 assert(window.posts===1&&window.submits===0,'load not automatically saved');
 document.querySelector('form').dispatchEvent(new Event('submit',{cancelable:true}));
 const sites=JSON.parse(by('siteProfilesData').value);assert(sites.profiles.length===2&&sites.profiles[0].latitude===51.79594&&sites.profiles[1].name==='Other','site editor lost list or stale data');
 by('settingsProfileName').value='Renamed';await click('Rename');assert(window.saved[0].name==='Renamed','rename');
 field('radius').value='45';await click('Overwrite');assert(window.saved[0].values.radius==='45','overwrite');
 window.failRequest=true;
 for(const action of ['New','Rename','Overwrite','Delete']){
  const prior=JSON.stringify(window.saved);by('settingsProfileName').value='Must fail';await click(action);
  assert(JSON.stringify(window.saved)===prior&&by('settingsProfileHint').textContent.includes('HTTP 503'),'write failure hidden');
  assert(by('settingsProfileHint').textContent.includes('ESP_ERR_NVS_NOT_ENOUGH_SPACE'),'server diagnostic hidden');
  assert(by('settingsProfileHint').textContent.includes('<img src=x onerror=alert(1)>')&&!by('settingsProfileHint').querySelector('img'),'server response interpreted as HTML');
  assert(by('settingsProfileName').value==='Must fail'&&!by('settingsProfileNew').disabled,'failed request lost input/controls');
 }
 window.failureBody='';await click('New');assert(by('settingsProfileHint').textContent.includes('HTTP 503'),'empty body lost HTTP status');
 window.failureBody='x'.repeat(10000);await click('New');assert(by('settingsProfileHint').textContent.length<1800,'unbounded server error');
 window.failRequest=false;
 await click('Delete');assert(window.saved.length===0&&by('settingsProfileLoad').disabled&&!by('settingsProfileNew').disabled,'delete last profile');
 for(let i=0;i<8;i++){by('settingsProfileName').value='P'+i;await click('New')}
 assert(window.saved.length===8&&by('settingsProfileNew').disabled,'eight limit');
 document.body.innerHTML='<pre id="result">PASS: save/load/rename/overwrite/delete, protected controls, site editor, failure and eight-profile limit</pre>';
 }catch(e){document.body.innerHTML='<pre id="result">FAIL: '+e.message+'</pre>'}})();
</script>'''
for file in sorted(a.fixtures.glob('*.json')):
 for unavailable in (False,True):
  model=json.loads(file.read_text());values=model['values'];fields=''
  for k,v in values.items():
   typ='checkbox' if type(v)is bool else 'text'
   fields+=f"<label><input name='{k}' type='{typ}' value='{html.escape(str(v),quote=True)}' {'checked' if v is True else ''}></label>"
  sites={'profiles':[{'name':'Original','latitude':0,'longitude':0,'elevation_m':0,'view_heading':0},{'name':'Other','latitude':52,'longitude':7,'elevation_m':1,'view_heading':0}],'active':0}
  controls="<input type='hidden' id='siteProfilesData' name='siteProfiles' value='"+html.escape(json.dumps(sites),quote=True)+"'><input id='siteAirportsData' value='[]'><select id='siteProfileChoice'></select><p id='siteProfileHint'></p><div id='siteProfileFields'></div>"+''.join("<button type='button' id='siteProfile"+x+"'></button>" for x in ['New','Apply','Delete'])
  stub='''<script>window.failureBody='nvs_set_blob: ESP_ERR_NVS_NOT_ENOUGH_SPACE <img src=x onerror=alert(1)>';window.saved=[];window.posts=0;window.submits=0;window.confirm=()=>true;document.querySelector('form').addEventListener('submit',e=>{window.submits++;e.preventDefault()});window.fetch=async(url,opt)=>{
  if(url.startsWith('/api/site-airports'))return {ok:true,json:async()=>[]};
  if(opt?.method==='POST'){
  if(window.failRequest)return {ok:false,status:503,text:async()=>window.failureBody};window.posts++;const p=JSON.parse(opt.body);
  if(p.action==='new')window.saved.push({name:p.name,values:p.values});
  if(p.action==='rename')window.saved[p.index].name=p.name;
  if(p.action==='overwrite')window.saved[p.index].values=p.values;
  if(p.action==='delete')window.saved.splice(p.index,1);
  }
  return {ok:true,json:async()=>({profiles:structuredClone(window.saved),fields:window.profileFields})};};window.profileFields='''+json.dumps(model['fields'])+';</script>'
  stub=stub.replace('<script>','<script>window.storageUnavailable='+json.dumps(unavailable)+';',1).replace('fields:window.profileFields','fields:window.profileFields,storage_error:window.storageUnavailable,storage_diagnostic:{ready:!window.storageUnavailable}')
  activeChecks=checks if not unavailable else "<script>setTimeout(()=>{const h=document.getElementById('settingsProfileHint');document.body.innerHTML='<pre id=\"result\">'+(h.textContent.includes('/lookups')&&document.getElementById('settingsProfileNew').disabled?'PASS: unavailable filesystem guidance':'FAIL: missing filesystem guidance')+'</pre>'},100)</script>"
  page="<!doctype html><html lang='de'><meta charset='utf-8'><form>"+model['html']+fields+controls+"<input name='wifiPassword' value='keep-secret'><input name='mqttHost' value='keep-mqtt'></form>"+stub+site+model['script']+activeChecks
  with tempfile.TemporaryDirectory(prefix='flightwall-profile-browser-')as tmp:
   path=Path(tmp)/'test.html';path.write_text(page)
   r=subprocess.run([a.chrome,'--headless','--no-sandbox','--disable-gpu','--allow-file-access-from-files','--virtual-time-budget=10000','--dump-dom','--user-data-dir='+str(Path(tmp)/'chrome'),path.as_uri()],capture_output=True,text=True,timeout=45)
   m=re.search(r'<pre id="result">(.*?)</pre>',r.stdout,re.S)
   assert r.returncode==0 and m and m[1].startswith('PASS'),(file.name,m[1] if m else r.stderr[-1000:]);print(file.name,m[1])
