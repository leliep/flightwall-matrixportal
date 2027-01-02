#!/usr/bin/env python3
"""Exercise the real enhanced UI on local sanitized configuration-page fixtures."""
from pathlib import Path
import argparse,json,re,subprocess,tempfile
p=argparse.ArgumentParser();p.add_argument('fixtures',type=Path);p.add_argument('--chrome',default='/Applications/Google Chrome.app/Contents/MacOS/Google Chrome');p.add_argument('--screenshots',type=Path);p.add_argument('--profile-fixtures',type=Path,required=True);a=p.parse_args()
root=Path(__file__).resolve().parents[1]
raw=(root/'src/ConfigUi.cpp').read_text();style,script=re.findall(r'R"HTML\((.*?)\)HTML"',raw,re.S)
site=re.search(r'R"HTML\((.*?)\)HTML"',(root/'src/SiteProfilesUi.cpp').read_text(),re.S)[1]
wifi=re.search(r'R"HTML\((<script>\s*const wifiScanButton=.*?)\)HTML"',(root/'src/main.cpp').read_text(),re.S)[1]
restore='<script>'+re.search(r'async function restoreConfiguration\(\).*?</script>',(root/'src/main.cpp').read_text())[0]
profiles=re.search(r'R"HTML\((.*?)\)HTML"',(root/'src/SettingsProfilesUi.cpp').read_text(),re.S)[1]
checks=r'''<script>
(async()=>{try{
 const by=id=>document.getElementById(id),form=document.querySelector('form[action="/save"]'),field=k=>form.elements.namedItem(k),wait=()=>new Promise(r=>setTimeout(r,30)),assert=(ok,m)=>{if(!ok)throw Error(m)};
 const realConfirm=window.flightwallConfirm;window.flightwallConfirm=message=>{const pending=realConfirm(message);setTimeout(()=>{const dialog=by('configConfirm');if(dialog&&!dialog.hidden)by(window.confirm(message)?'configConfirmAccept':'configConfirmCancel').click()},0);return pending};
 await wait();assert(document.body.classList.contains('configEnhanced'),'UI initialization failed');assert(!document.querySelector('.configFallback'),'fallback used: '+window.uiError);
 assert(document.querySelectorAll('.configPanel').length===7,'seven panels missing');assert(!by('config-overview').hidden&&by('config-location').hidden,'initial section');assert(!by('configSave').disabled&&by('configDiscard').disabled,'initial save/dirty state');
 const counts={};for(const e of [...form.elements])if(e.name)counts[e.name]=(counts[e.name]||0)+1;
 assert(JSON.stringify(Object.entries(counts).sort())===JSON.stringify(Object.entries(window.initialNames).sort()),'named controls lost/duplicated');
 const current=window.snapshot();for(const [k,v]of Object.entries(window.initialValues))assert(current[k]===v,'initial value changed: '+k);
 const go=id=>document.querySelector('.configNavigation [data-area="'+id+'"]').click();
 field('radius').value='35';field('radius').dispatchEvent(new Event('input',{bubbles:true}));assert(!by('configSave').disabled&&!by('configDiscard').disabled,'draft not detected');
 go('network');go('location');assert(field('radius').value==='35','draft lost across sections');
 assert(field('wifiSsid').closest('.configPanel').id==='config-network','network section');assert(field('siteName').closest('.configPanel').id==='config-location','site section');assert(field('routeUrl').closest('.configPanel').id==='config-sources','route section');
 assert(field('routeTestCallsign').closest('.configPanel').id==='config-maintenance','test section');
 if(field('display')){
  const list=by('configPageList');assert(list.children.length===8,'page list');const first=list.children[0].dataset.page,second=list.children[1].dataset.page;list.children[1].querySelector('[data-delta="-1"]').click();assert(list.children[0].dataset.page===second&&field('order0').value===second&&field('order1').value===first,'reorder controls');
  const idle=by('configIdleChoice');
  // Match a native select's input -> bubbling form refresh -> change sequence.
  for(const previous of ['empty','weather','radar','rain','christmas'])for(const mode of ['empty','weather','radar','rain','christmas']){
   for(const v of [previous,mode]){
    idle.value=v;idle.dispatchEvent(new Event('input',{bubbles:true}));assert(idle.value===v,'input reverted idle '+v);
    idle.dispatchEvent(new Event('change',{bubbles:true}));assert(idle.value===v,'change reverted idle '+v);
    assert(field('matrixRain').checked===(v==='rain')&&field('christmasIdle').checked===(v==='christmas')&&field('environmentIdle').checked===(v==='weather'),'idle flags '+v);
    if(field('matrixIdleRadar'))assert(field('matrixIdleRadar').value===(v==='radar'?'full':v==='weather'?'lower':'off'),'large idle '+v);else assert(field('radarIdleEnabled').checked===(v==='radar'),'small idle '+v);
    assert(by('configChristmasOptions').hidden===(v!=='christmas'),'Christmas dependent controls');
    const data=new URLSearchParams(new FormData(form));assert(data.has('christmasIdle')===(v==='christmas')&&data.has('matrixRain')===(v==='rain'),'idle posted flags');
   }
  }
  idle.value='empty';idle.dispatchEvent(new Event('change',{bubbles:true}));assert(idle.value==='empty','change-only compatibility');
 }else assert(!by('configIdleChoice')&&!by('configPageList'),'headless matrix controls introduced');
 // Every ordinary checkbox/select must retain its selected value after both events.
 const projected=new Set(['environmentIdle','matrixRain','christmasIdle','radarIdleEnabled','matrixIdleRadar']);
 for(const e of [...form.elements]){
  if(!e.name||projected.has(e.name)||e.name.startsWith('order')||e.name==='siteProfiles')continue;
  if(e.type==='checkbox'){const was=e.checked;e.click();assert(e.checked!==was,'checkbox reverted '+e.name);e.click();assert(e.checked===was,'checkbox restore '+e.name)}
  else if(e.tagName==='SELECT'){const was=e.value;for(const o of [...e.options]){e.value=o.value;e.dispatchEvent(new Event('input',{bubbles:true}));e.dispatchEvent(new Event('change',{bubbles:true}));assert(e.value===o.value,'select reverted '+e.name)}e.value=was;e.dispatchEvent(new Event('input',{bubbles:true}));e.dispatchEvent(new Event('change',{bubbles:true}))}
 }
 // Scanning fills only the access draft, never saves it; failure re-enables retry.
 by('wifiScanButton').click();await wait();assert(!by('wifiScanLabel').hidden&&!by('wifiScanButton').disabled,'scan completion');
 const scanned=by('wifiScanResults');scanned.value='Open-Demo';scanned.dispatchEvent(new Event('input',{bubbles:true}));scanned.dispatchEvent(new Event('change',{bubbles:true}));assert(field('wifiSsid').value==='Open-Demo'&&field('wifiOpen').checked,'scan selection');
 field('wifiSsid').value='FlightWall-Demo';field('wifiOpen').checked=false;field('wifiSsid').dispatchEvent(new Event('input',{bubbles:true}));
 window.scanFail=true;by('wifiScanButton').click();await wait();assert(by('wifiScanStatus').textContent.includes('scan-test-failure')&&!by('wifiScanButton').disabled,'scan error/retry');window.scanFail=false;
 // Backup dialog: missing file, cancel, HTTP failure and successful request.
 await restoreConfiguration();assert(by('configRestoreResult').textContent.includes('JSON-Datei'),'restore missing file');
 const transfer=new DataTransfer();transfer.items.add(new File(['{"format":"flightwall-config-v1"}'],'backup.json',{type:'application/json'}));by('configRestoreFile').files=transfer.files;
 window.confirm=()=>false;await restoreConfiguration();assert(!window.requests.some(r=>r.path==='/configuration/restore'),'restore cancel');window.confirm=()=>true;
 await restoreConfiguration();assert(by('configRestoreResult').textContent==='Restore rejected','restore HTTP failure');
 const timeout=window.setTimeout;window.setTimeout=(fn,ms,...args)=>ms===5000?(window.restoreScheduled=true,0):timeout(fn,ms,...args);window.restoreSuccess=true;await restoreConfiguration();window.setTimeout=timeout;assert(by('configRestoreResult').textContent==='Restore accepted'&&window.restoreScheduled,'restore success/redirect');
 // Discard cancellation and restart cancellation retain the draft.
 window.confirm=()=>false;by('configDiscard').click();await wait();assert(field('radius').value==='35','discard cancel lost draft');window.confirm=()=>true;
 // Native validation reveals the section containing an invalid hidden control.
 field('radius').value='0';go('overview');form.requestSubmit(by('configSave'));await wait();assert(!by('config-location').hidden&&field('radius').getAttribute('aria-invalid')==='true','invalid hidden section not revealed');assert(!window.requests.some(r=>r.path==='/save'),'invalid form submitted');
 field('radius').value='35';field('radius').dispatchEvent(new Event('input',{bubbles:true}));
 field('radius').value='0';go('maintenance');
 for(const test of document.querySelectorAll('[data-test-path]')){
  test.click();const pending=document.querySelector('[data-test-path="/test-route"]');assert(pending.disabled,'duplicate test permitted');
  await new Promise(r=>setTimeout(r,1100));assert(!pending.disabled,'test controls remain disabled');
  assert(window.requests.some(r=>r.path===test.dataset.testPath)&&!window.requests.some(r=>r.path==='/save'),'test saved settings');
  if(['/test-route','/test-adsb','/test-mqtt'].includes(test.dataset.testPath))assert(by('configTestResult').querySelector('iframe').getAttribute('sandbox')==='','unsafe result frame');
  assert(field('radius').value==='0','test lost draft');
 }
 window.failTest=true;document.querySelector('[data-test-path="/test-mqtt"]').click();await wait();assert(/nicht erreichbar|Test unavailable/.test(by('configTestResult').textContent),'test network failure hidden');window.failTest=false;
 field('radius').value='35';field('radius').dispatchEvent(new Event('input',{bubbles:true}));
 go('overview');form.requestSubmit(by('configSave'));await wait();assert(by('configFeedback').textContent.includes('Server rejects save'),'server error hidden');assert(field('radius').value==='35'&&!by('configSave').disabled,'server error lost draft');const saveRequest=window.requests.filter(r=>r.path==='/save').at(-1);assert(saveRequest.headers['X-FlightWall-Config']==='1','missing save API header');const posted=new URLSearchParams(saveRequest.body);assert(posted.get('radius')==='35'&&posted.get('wifiSsid')==='FlightWall-Demo'&&JSON.parse(posted.get('siteProfiles')).profiles.length===2,'incomplete save payload');
 // Restart warning names the changed access group before sending anything.
 const before=window.requests.length;field('wifiPassword').value='new-password-for-test';window.confirm=()=>false;form.requestSubmit(by('configSave'));await wait();assert(window.requests.length===before,'restart warning ignored');field('wifiPassword').value='';
 assert(document.documentElement.scrollWidth<=window.innerWidth+2,'horizontal viewport overflow');
 document.body.innerHTML='<pre id="result" style="white-space:pre-wrap;overflow-wrap:anywhere">PASS: navigation, unchanged controls/values, drafts, native hidden-field validation, all native selects/checkboxes, 25 idle transitions, Wi-Fi scan, backup/cancel, all isolated tests, save error and restart confirmation</pre>';
 }catch(e){document.body.insertAdjacentHTML('afterbegin','<pre id="result" style="white-space:pre-wrap;overflow-wrap:anywhere">FAIL: '+e.message+'</pre>')}})();
</script>'''
for file in sorted(a.fixtures.glob('*.html')):
 base=file.read_text();key=file.stem
 version=re.search(r'APP_VERSION\[\] = "([^"]+)"',(root/'src/main.cpp').read_text())[1]
 base=re.sub(r'3\.6\.1(?:-dual-target)?\.\d+',version,base)
 values=json.loads((a.profile_fixtures/(key+'.json')).read_text())
 stub='''<script>
window.requests=[];window.confirm=()=>true;console.error=(e)=>{window.uiError=e.stack||String(e)};
const form=document.querySelector('form[action="/save"]');window.initialNames={};for(const e of [...form.elements])if(e.name)window.initialNames[e.name]=(window.initialNames[e.name]||0)+1;
window.snapshot=()=>Object.fromEntries([...form.elements].filter(e=>e.name).map(e=>[e.name,e.type==='checkbox'?e.checked:e.name==='siteProfiles'?JSON.stringify(JSON.parse(e.value)):e.value]));window.initialValues=window.snapshot();
window.fetch=async(path,opt={})=>{
 path=String(path);window.requests.push({path,method:opt.method||'GET',body:opt.body?.toString(),headers:opt.headers});
 if(path.startsWith('/api/site-airports'))return {ok:true,json:async()=>[]};
 if(path==='/api/settings-profiles')return {ok:true,json:async()=>({profiles:[],fields:PROFILE_FIELDS,storage_error:false})};
 if(path==='/configuration/restore')return {ok:!!window.restoreSuccess,status:window.restoreSuccess?200:400,text:async()=>window.restoreSuccess?'Restore accepted':'Restore rejected'};
 if(path==='/api/wifi-scan')return window.scanFail?{ok:false,json:async()=>({message:'scan-test-failure'})}:{ok:true,json:async()=>({state:'ready',networks:[{ssid:'Open-Demo',open:true,rssi:-55,security:'open'}]})};
 if(window.failTest&&path.startsWith('/test-'))throw Error('offline-test');
 if(['/test-route','/test-adsb','/test-mqtt'].includes(path))return {ok:true,status:202,url:'/request-result?id=7',text:async()=>'<p>Pending</p>'};
 if(path==='/request-result?id=7')return {ok:true,status:200,url:path,text:async()=>'<p>Successful test</p>'};
 if(path.startsWith('/test-'))return {ok:true,status:200,text:async()=>'<p>Test</p>'};
 if(path==='/save')return {ok:false,status:400,text:async()=>'<p>Server rejects save</p>'};
 throw Error('Unexpected request: '+path);
};
</script>'''.replace('PROFILE_FIELDS',json.dumps(values['fields']))
 page=base.replace('</body>',style+stub+wifi+restore+site+profiles+script+'</body>')
 if a.screenshots:
  a.screenshots.mkdir(parents=True,exist_ok=True)
  for width,height,section in [(1440,1050,'overview'),(1440,1250,'display'),(390,1000,'location')]:
   with tempfile.TemporaryDirectory(prefix='flightwall-config-preview-')as tmp:
    path=Path(tmp)/'preview.html';path.write_text(page)
    target=a.screenshots/(key+'-'+section+'-'+str(width)+'.png')
    result=json.loads(subprocess.check_output(['node',str(root/'tools/config_ui_browser.mjs'),'--chrome',a.chrome,'--url',path.as_uri()+'#'+section,'--width',str(width),'--height',str(height),'--screenshot',str(target.resolve())],text=True,timeout=45))
    assert result['width']==width and result['scroll']<=width+2,(key,width,result)

 if key!='0-32':
  with tempfile.TemporaryDirectory(prefix='flightwall-config-native-')as tmp:
   path=Path(tmp)/'native.html';path.write_text(page)
   result=json.loads(subprocess.check_output(['node',str(root/'tools/config_ui_browser.mjs'),'--chrome',a.chrome,'--url',path.as_uri(),'--width','1440','--height','1100','--nativeIdle','1'],text=True,timeout=45))
   assert result['result'].startswith('PASS'),result
   print(key,result['result'],flush=True)

 for width,height in [(1440,1100),(390,1000)]:
  with tempfile.TemporaryDirectory(prefix='flightwall-config-test-')as tmp:
   path=Path(tmp)/'test.html';path.write_text(page.replace('</body>',checks+'</body>'))
   result=json.loads(subprocess.check_output(['node',str(root/'tools/config_ui_browser.mjs'),'--chrome',a.chrome,'--url',path.as_uri()+'#overview','--width',str(width),'--height',str(height)],text=True,timeout=45))
   assert result['width']==width and result['result'].startswith('PASS'),(key,width,result)
   print(key,width,result['result'],flush=True)
