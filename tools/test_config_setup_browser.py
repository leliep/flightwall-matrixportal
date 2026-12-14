#!/usr/bin/env python3
"""Exercise setup/autofill/save with actual UI scripts and isolated responses."""
from pathlib import Path
import argparse,json,re,subprocess,tempfile
p=argparse.ArgumentParser();p.add_argument('fixtures',type=Path);p.add_argument('--profile-fixtures',type=Path,required=True);p.add_argument('--chrome',default='/Applications/Google Chrome.app/Contents/MacOS/Google Chrome');a=p.parse_args()
root=Path(__file__).resolve().parents[1]
style,script=re.findall(r'R"HTML\((.*?)\)HTML"',(root/'src/ConfigUi.cpp').read_text(),re.S)
site=re.search(r'R"HTML\((.*?)\)HTML"',(root/'src/SiteProfilesUi.cpp').read_text(),re.S)[1]
profiles=re.search(r'R"HTML\((.*?)\)HTML"',(root/'src/SettingsProfilesUi.cpp').read_text(),re.S)[1]
checks=r'''<script>
(async()=>{try{
 const by=id=>document.getElementById(id),form=document.querySelector('form[action="/save"]'),f=n=>form.elements.namedItem(n),assert=(v,m)=>{if(!v)throw Error(m)};
 await new Promise(r=>setTimeout(r,40));assert(document.body.classList.contains('configEnhanced')&&!document.querySelector('.configFallback'),'setup init failed');
 assert(!by('configSave').disabled,'save disabled after init');
 if(window.mode==='before')assert(!by('configDiscard').disabled,'initial autofill mistaken for stored settings');
 if(window.mode==='after'){f('wifiSsid').value='Autofill-Demo';f('wifiPassword').value='autofill-test-pass'}
 if(window.mode==='manual'||window.mode==='history'){f('wifiSsid').value='Autofill-Demo';f('wifiSsid').dispatchEvent(new Event('input',{bubbles:true}));f('wifiPassword').value='autofill-test-pass';f('wifiPassword').dispatchEvent(new Event('input',{bubbles:true}));assert(!by('configDiscard').disabled,'manual edit ignored')}
 // Native confirm() is disabled, as in constrained captive WLAN windows.
 if(window.mode!=='unchanged'){
  form.requestSubmit(by('configSave'));await new Promise(r=>setTimeout(r,20));
  assert(window.posts.length===0&&!by('configConfirm').hidden&&/WLAN-Zugang|Wi-Fi access/.test(by('configConfirmText').textContent),'HTML restart confirmation missing');
  assert(document.activeElement===by('configConfirmCancel'),'confirmation focus');
  document.dispatchEvent(new KeyboardEvent('keydown',{key:'Escape',bubbles:true}));await new Promise(r=>setTimeout(r,20));assert(by('configConfirm').hidden&&window.posts.length===0,'Escape did not cancel');
  form.requestSubmit(by('configSave'));await new Promise(r=>setTimeout(r,20));form.requestSubmit(by('configSave'));await new Promise(r=>setTimeout(r,20));
  assert(window.posts.length===0&&!by('configConfirm').hidden,'parallel submit bypassed confirmation');
  by('configConfirmCancel').click();await new Promise(r=>setTimeout(r,20));assert(window.posts.length===0&&!by('configSave').disabled,'cancel lost retry');
 }
 form.requestSubmit(by('configSave'));await new Promise(r=>setTimeout(r,20));if(window.mode!=='unchanged')by('configConfirmAccept').click();await new Promise(r=>setTimeout(r,40));assert(window.posts.length===1,'save not submitted');
 assert(window.nativeConfirmCalls===0,'native confirm used');
 const body=new URLSearchParams(window.posts[0].body);assert(window.posts[0].headers['X-FlightWall-Config']==='1','API header');
 assert(body.get('wifiSsid')===(window.mode==='unchanged'?'FlightWall-Demo':'Autofill-Demo'),'wrong SSID posted');
 assert(body.get('wifiPassword')===(window.mode==='unchanged'?'':'autofill-test-pass'),'wrong password posted');
 assert(by('configFeedback').textContent==='Simulated save error'&&!by('configSave').disabled,'error prevents retry');
 document.body.innerHTML='<pre id="result" style="white-space:pre-wrap;overflow-wrap:anywhere">PASS: '+window.mode+' setup/autofill, enabled save, HTML confirmation, Escape/cancel/parallel protection, exact POST and retry without native confirm</pre>';
}catch(e){document.body.insertAdjacentHTML('afterbegin','<pre id="result" style="white-space:pre-wrap;overflow-wrap:anywhere">FAIL: '+window.mode+' '+e.message+'</pre>')}})();
</script>'''
for fixture in sorted(a.fixtures.glob('*.html')):
 key=fixture.stem;fields=json.loads((a.profile_fixtures/(key+'.json')).read_text())['fields']
 for mode in ['unchanged','before','after','manual','history']:
  stub='''<script>window.mode=MODE;window.posts=[];window.nativeConfirmCalls=0;window.confirm=()=>{window.nativeConfirmCalls++;return false};window.fetch=async(path,opt={})=>{
 if(path==='/save'){window.posts.push({body:opt.body.toString(),headers:opt.headers});return {ok:false,status:400,text:async()=>'Simulated save error'}}
 if(String(path).startsWith('/api/site-airports'))return {ok:true,json:async()=>[]};
 return {ok:true,json:async()=>({profiles:[],fields:FIELDS,storage_error:false})};};
 if(window.mode==='history')history.replaceState=()=>{throw new DOMException('Captive history restricted','SecurityError')};
 if(window.mode==='before'){const form=document.querySelector('form[action="/save"]');form.elements.namedItem('wifiSsid').value='Autofill-Demo';form.elements.namedItem('wifiPassword').value='autofill-test-pass'}
 </script>'''.replace('MODE',json.dumps(mode)).replace('FIELDS',json.dumps(fields))
  page=fixture.read_text().replace('</body>',style+stub+site+profiles+script+checks+'</body>')
  for width in [1440,390]:
   with tempfile.TemporaryDirectory(prefix='flightwall-setup-browser-')as tmp:
    path=Path(tmp)/'test.html';path.write_text(page)
    result=json.loads(subprocess.check_output(['node',str(root/'tools/config_ui_browser.mjs'),'--chrome',a.chrome,'--url',path.as_uri(),'--width',str(width),'--height','1100'],text=True,timeout=45))
    assert result['result'].startswith('PASS')and result['width']==width,(key,width,result)
    print(key,width,result['result'],flush=True)
