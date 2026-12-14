#!/usr/bin/env python3
"""Local browser save/reload/discard against actual C++ apply/NVS-load code.
No device access. Generate sanitized HTML/profile fixtures with the existing UI
fixture tools and compile backends with test_config_roundtrip.py --output PATH.
"""
from pathlib import Path
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
from urllib.parse import parse_qs
import argparse,json,re,subprocess,threading
p=argparse.ArgumentParser();p.add_argument('fixtures',type=Path);p.add_argument('--profile-fixtures',type=Path,required=True);p.add_argument('--backends',type=Path,required=True);p.add_argument('--chrome',default='/Applications/Google Chrome.app/Contents/MacOS/Google Chrome');a=p.parse_args()
root=Path(__file__).resolve().parents[1]
style,script=re.findall(r'R"HTML\((.*?)\)HTML"',(root/'src/ConfigUi.cpp').read_text(),re.S)
site=re.search(r'R"HTML\((.*?)\)HTML"',(root/'src/SiteProfilesUi.cpp').read_text(),re.S)[1]
profiles=re.search(r'R"HTML\((.*?)\)HTML"',(root/'src/SettingsProfilesUi.cpp').read_text(),re.S)[1]
checks=r'''<script>
(async()=>{try{
 const by=id=>document.getElementById(id),form=document.querySelector('form[action="/save"]'),f=n=>form.elements.namedItem(n),assert=(v,m)=>{if(!v)throw Error(m)},set=(n,v)=>{if(!f(n))return;f(n).value=v;f(n).dispatchEvent(new Event('input',{bubbles:true}));f(n).dispatchEvent(new Event('change',{bubbles:true}))};
 const realConfirm=window.flightwallConfirm;window.flightwallConfirm=message=>{const pending=realConfirm(message);setTimeout(()=>document.getElementById('configConfirmAccept').click(),0);return pending};
 await new Promise(r=>setTimeout(r,40));assert(document.body.classList.contains('configEnhanced'),'initialization');
 const modes=by('configIdleChoice')?['empty','weather','radar','rain','christmas']:['headless'];
 let step=Number(sessionStorage.getItem('step')||0);
 if(step>0){assert(f('radius').value==='37'&&f('maximumAltitude').value==='20500','scalar values not reloaded');assert(f('siteName').value==='Saved demo','site not reloaded');if(by('configIdleChoice'))assert(by('configIdleChoice').value===modes[step-1],'idle not reloaded '+modes[step-1]);assert(!by('configSave').disabled&&by('configDiscard').disabled,'saved form still dirty')}
 if(step<modes.length){
  set('radius','37');set('maximumAltitude','20500');set('siteName','Saved demo');set('mqttWeatherElevation','40');
  if(by('configIdleChoice')){const idle=by('configIdleChoice');idle.value=modes[step];idle.dispatchEvent(new Event('input',{bubbles:true}));idle.dispatchEvent(new Event('change',{bubbles:true}));assert(idle.value===modes[step],'idle reverted before save')}
  sessionStorage.setItem('step',String(step+1));form.requestSubmit(by('configSave'));return;
 }
 if(!sessionStorage.getItem('discarded')){set('radius','49');assert(!by('configDiscard').disabled,'discard disabled');sessionStorage.setItem('discarded','1');window.confirm=()=>true;by('configDiscard').click();return}
 assert(f('radius').value==='37','discard not reloaded');document.body.innerHTML='<pre id="result">PASS: real POST, actual C++ apply/NVS-load, all idle modes persist after reload, discard restores saved values</pre>';
}catch(e){document.body.insertAdjacentHTML('afterbegin','<pre id="result">FAIL: '+e.message+'</pre>')}})();
</script>'''
for fixture in sorted(a.fixtures.glob('*.html')):
 key=fixture.stem;fields=json.loads((a.profile_fixtures/(key+'.json')).read_text())['fields']
 for width in [1440,390]:
  backend=subprocess.Popen([str((a.backends/('backend-'+key)).resolve())],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
  state={'posted':None,'saves':0,'error':None}
  class Handler(BaseHTTPRequestHandler):
   def log_message(self,*args):pass
   def send(self,status,body,kind='application/json'):
    data=body.encode();self.send_response(status);self.send_header('Content-Type',kind+'; charset=utf-8');self.send_header('Content-Length',str(len(data)));self.send_header('Cache-Control','no-store');self.end_headers();self.wfile.write(data)
   def do_GET(self):
    if self.path.startswith('/api/settings-profiles'):return self.send(200,json.dumps(dict(profiles=[],fields=fields,storage_error=False)))
    if self.path.startswith('/api/site-airports'):return self.send(200,'[]')
    preload='<script>window.confirm=()=>true;const saved='+json.dumps(state['posted'])+''';if(saved){const form=document.querySelector('form[action="/save"]');for(const e of [...form.elements]){if(!e.name)continue;if(e.type==='checkbox')e.checked=e.name in saved;else if(e.name in saved)e.value=saved[e.name]}}</script>'''
    page=fixture.read_text().replace('</body>',style+preload+site+profiles+script+checks+'</body>')
    self.send(200,page,'text/html')
   def do_POST(self):
    if self.path!='/save':return self.send(404,'{}')
    posted={k:v[-1]for k,v in parse_qs(self.rfile.read(int(self.headers['Content-Length'])).decode(),keep_blank_values=True).items()}
    try:
     assert self.headers.get('X-FlightWall-Config')=='1','missing API header'
     backend.stdin.write(json.dumps({'args':posted})+'\n');backend.stdin.flush();result=json.loads(backend.stdout.readline())
     assert result['ok'] and not result['wifi_error'] and not result['ota_error'],'backend rejected valid browser form'
     assert result['before_reload']==result['after_reload'],'NVS reload differs from save'
     stored=result['after_reload']['settings'];assert stored['display_radius_km']==37 and stored['maximum_altitude_ft']==20500 and stored['site_name']=='Saved demo','backend mapping'
     if key!='0-32':
      assert stored['matrix_rain_enabled']==('matrixRain'in posted) and stored['christmas_idle_enabled']==('christmasIdle'in posted) and stored['environment_idle']==('environmentIdle'in posted),'idle storage mapping'
      if key=='1-64':assert stored['matrix_idle_radar']==posted['matrixIdleRadar'],'large radar storage'
      else:assert stored['radar_idle_enabled']==('radarIdleEnabled'in posted),'small radar storage'
     state['posted']=posted;state['saves']+=1;self.send(200,'{"ok":true,"restart":false}')
    except Exception as e:
     state['error']=str(e);self.send(500,str(e),'text/plain')
  server=ThreadingHTTPServer(('127.0.0.1',0),Handler);threading.Thread(target=server.serve_forever,daemon=True).start()
  try:
   result=json.loads(subprocess.check_output(['node',str(root/'tools/config_ui_browser.mjs'),'--chrome',a.chrome,'--url','http://127.0.0.1:'+str(server.server_port)+'/config','--width',str(width),'--height','1100'],text=True,timeout=45))
   assert result['result'].startswith('PASS')and state['saves']==(1 if key=='0-32'else 5),(key,width,result,state)
   print(key,width,result['result'],flush=True)
  finally:
   server.shutdown();server.server_close();backend.stdin.close();backend.wait(timeout=5)
   assert backend.returncode==0,backend.stderr.read()
