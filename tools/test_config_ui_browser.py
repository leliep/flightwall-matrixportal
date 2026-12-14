#!/usr/bin/env python3
"""Exercise the real enhanced UI on local sanitized configuration-page fixtures."""
from pathlib import Path
import argparse,json,re,subprocess,tempfile
p=argparse.ArgumentParser();p.add_argument('fixtures',type=Path);p.add_argument('--chrome',default='/Applications/Google Chrome.app/Contents/MacOS/Google Chrome');p.add_argument('--screenshots',type=Path);p.add_argument('--profile-fixtures',type=Path,required=True);a=p.parse_args()
root=Path(__file__).resolve().parents[1]
raw=(root/'src/ConfigUi.cpp').read_text();style,script=re.findall(r'R"HTML\((.*?)\)HTML"',raw,re.S)
site=re.search(r'R"HTML\((.*?)\)HTML"',(root/'src/SiteProfilesUi.cpp').read_text(),re.S)[1]
profiles=re.search(r'R"HTML\((.*?)\)HTML"',(root/'src/SettingsProfilesUi.cpp').read_text(),re.S)[1]
checks=r'''<script>
(async()=>{try{
 const by=id=>document.getElementById(id),form=document.querySelector('form[action="/save"]'),field=k=>form.elements.namedItem(k),wait=()=>new Promise(r=>setTimeout(r,30)),assert=(ok,m)=>{if(!ok)throw Error(m)};
 await wait();assert(document.body.classList.contains('configEnhanced'),'UI initialization failed');assert(!document.querySelector('.configFallback'),'fallback used: '+window.uiError);
 assert(document.querySelectorAll('.configPanel').length===7,'seven panels missing');assert(!by('config-overview').hidden&&by('config-location').hidden,'initial section');assert(by('configSave').disabled,'initial form dirty');
 const counts={};for(const e of [...form.elements])if(e.name)counts[e.name]=(counts[e.name]||0)+1;
 assert(JSON.stringify(Object.entries(counts).sort())===JSON.stringify(Object.entries(window.initialNames).sort()),'named controls lost/duplicated');
 const current=window.snapshot();for(const [k,v]of Object.entries(window.initialValues))assert(current[k]===v,'initial value changed: '+k);
 const go=id=>document.querySelector('.configNavigation [data-area="'+id+'"]').click();
 field('radius').value='35';field('radius').dispatchEvent(new Event('input',{bubbles:true}));assert(!by('configSave').disabled,'draft not detected');
 go('network');go('location');assert(field('radius').value==='35','draft lost across sections');
 assert(field('wifiSsid').closest('.configPanel').id==='config-network','network section');assert(field('siteName').closest('.configPanel').id==='config-location','site section');assert(field('routeUrl').closest('.configPanel').id==='config-sources','route section');
 assert(field('routeTestCallsign').closest('.configPanel').id==='config-maintenance','test section');
 if(field('display')){
  const list=by('configPageList');assert(list.children.length===8,'page list');const first=list.children[0].dataset.page,second=list.children[1].dataset.page;list.children[1].querySelector('[data-delta="-1"]').click();assert(list.children[0].dataset.page===second&&field('order0').value===second&&field('order1').value===first,'reorder controls');
  const idle=by('configIdleChoice');idle.value='empty';idle.dispatchEvent(new Event('change'));assert(!field('matrixRain').checked&&!field('christmasIdle').checked&&!field('environmentIdle').checked,'blank idle flags');
  if(field('matrixIdleRadar'))assert(field('matrixIdleRadar').value==='off','large idle off');else assert(!field('radarIdleEnabled').checked,'small idle off');
  idle.value='christmas';idle.dispatchEvent(new Event('change'));assert(field('christmasIdle').checked&&!by('configChristmasOptions').hidden,'Christmas dependent controls');
 }else assert(!by('configIdleChoice')&&!by('configPageList'),'headless matrix controls introduced');
 // Native validation reveals the section containing an invalid hidden control.
 field('radius').value='0';go('overview');form.requestSubmit(by('configSave'));await wait();assert(!by('config-location').hidden&&field('radius').getAttribute('aria-invalid')==='true','invalid hidden section not revealed');assert(!window.requests.some(r=>r.path==='/save'),'invalid form submitted');
 field('radius').value='35';field('radius').dispatchEvent(new Event('input',{bubbles:true}));
 field('radius').value='0';go('maintenance');const test=document.querySelector('[data-test-path="/test-adsb"]');test.click();await new Promise(r=>setTimeout(r,1200));
 assert(window.requests.some(r=>r.path==='/test-adsb')&&!window.requests.some(r=>r.path==='/save'),'test saved settings');assert(by('configTestResult').querySelector('iframe').getAttribute('sandbox')==='','unsafe result frame');assert(field('radius').value==='0','test lost draft');field('radius').value='35';field('radius').dispatchEvent(new Event('input',{bubbles:true}));
 go('overview');form.requestSubmit(by('configSave'));await wait();assert(by('configFeedback').textContent.includes('Server rejects save'),'server error hidden');assert(field('radius').value==='35'&&!by('configSave').disabled,'server error lost draft');const saveRequest=window.requests.filter(r=>r.path==='/save').at(-1);assert(saveRequest.headers['X-FlightWall-Config']==='1','missing save API header');const posted=new URLSearchParams(saveRequest.body);assert(posted.get('radius')==='35'&&posted.get('wifiSsid')==='FlightWall-Demo'&&JSON.parse(posted.get('siteProfiles')).profiles.length===2,'incomplete save payload');
 // Restart warning names the changed access group before sending anything.
 const before=window.requests.length;field('wifiPassword').value='new-password-for-test';window.confirm=()=>false;form.requestSubmit(by('configSave'));await wait();assert(window.requests.length===before,'restart warning ignored');field('wifiPassword').value='';
 assert(document.documentElement.scrollWidth<=window.innerWidth+2,'horizontal viewport overflow');
 document.body.innerHTML='<pre id="result" style="white-space:pre-wrap;overflow-wrap:anywhere">PASS: navigation, unchanged controls/values, drafts, native hidden-field validation, page order/idle modes, isolated tests, save error and restart confirmation</pre>';
 }catch(e){document.body.insertAdjacentHTML('afterbegin','<pre id="result" style="white-space:pre-wrap;overflow-wrap:anywhere">FAIL: '+e.message+'</pre>')}})();
</script>'''
for file in sorted(a.fixtures.glob('*.html')):
 base=file.read_text();key=file.stem
 version=re.search(r'APP_VERSION\[\] = "([^"]+)"',(root/'src/main.cpp').read_text())[1]
 base=re.sub(r'3\.6\.1-dual-target\.\d+',version,base)
 values=json.loads((a.profile_fixtures/(key+'.json')).read_text())
 stub='''<script>
window.requests=[];window.confirm=()=>true;console.error=(e)=>{window.uiError=e.stack||String(e)};
const form=document.querySelector('form[action="/save"]');window.initialNames={};for(const e of [...form.elements])if(e.name)window.initialNames[e.name]=(window.initialNames[e.name]||0)+1;
window.snapshot=()=>Object.fromEntries([...form.elements].filter(e=>e.name).map(e=>[e.name,e.type==='checkbox'?e.checked:e.name==='siteProfiles'?JSON.stringify(JSON.parse(e.value)):e.value]));window.initialValues=window.snapshot();
window.fetch=async(path,opt={})=>{
 path=String(path);window.requests.push({path,method:opt.method||'GET',body:opt.body?.toString(),headers:opt.headers});
 if(path.startsWith('/api/site-airports'))return {ok:true,json:async()=>[]};
 if(path==='/api/settings-profiles')return {ok:true,json:async()=>({profiles:[],fields:PROFILE_FIELDS,storage_error:false})};
 if(path==='/test-adsb')return {ok:true,status:202,url:'/request-result?id=7',text:async()=>'<p>Pending</p>'};
 if(path==='/request-result?id=7')return {ok:true,status:200,url:path,text:async()=>'<p>Successful test</p>'};
 if(path==='/save')return {ok:false,status:400,text:async()=>'<p>Server rejects save</p>'};
 throw Error('Unexpected request: '+path);
};
</script>'''.replace('PROFILE_FIELDS',json.dumps(values['fields']))
 page=base.replace('</body>',style+stub+site+profiles+script+'</body>')
 if a.screenshots:
  a.screenshots.mkdir(parents=True,exist_ok=True)
  for width,height,section in [(1440,1050,'overview'),(1440,1250,'display'),(390,1000,'location')]:
   with tempfile.TemporaryDirectory(prefix='flightwall-config-preview-')as tmp:
    path=Path(tmp)/'preview.html';path.write_text(page)
    target=a.screenshots/(key+'-'+section+'-'+str(width)+'.png')
    result=json.loads(subprocess.check_output(['node',str(root/'tools/config_ui_browser.mjs'),'--chrome',a.chrome,'--url',path.as_uri()+'#'+section,'--width',str(width),'--height',str(height),'--screenshot',str(target.resolve())],text=True,timeout=45))
    assert result['width']==width and result['scroll']<=width+2,(key,width,result)

 for width,height in [(1440,1100),(390,1000)]:
  with tempfile.TemporaryDirectory(prefix='flightwall-config-test-')as tmp:
   path=Path(tmp)/'test.html';path.write_text(page.replace('</body>',checks+'</body>'))
   result=json.loads(subprocess.check_output(['node',str(root/'tools/config_ui_browser.mjs'),'--chrome',a.chrome,'--url',path.as_uri(),'--width',str(width),'--height',str(height)],text=True,timeout=45))
   assert result['width']==width and result['result'].startswith('PASS'),(key,width,result)
   print(key,width,result['result'],flush=True)
