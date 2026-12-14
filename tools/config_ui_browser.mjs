// Isolated Chrome + built-in CDP client. No dependencies and no live controller access.
import {spawn} from 'node:child_process';
import {mkdtemp,readFile,rm,writeFile} from 'node:fs/promises';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
const args=Object.fromEntries(process.argv.slice(2).reduce((a,v,i,all)=>{if(v.startsWith('--'))a.push([v.slice(2),all[i+1]]);return a},[]));
const pause=ms=>new Promise(r=>setTimeout(r,ms));
const folder=await mkdtemp(join(tmpdir(),'flightwall-config-cdp-'));
let chrome,socket;
try{
 chrome=spawn(args.chrome,['--headless','--no-sandbox','--disable-gpu','--remote-debugging-port=0','--user-data-dir='+folder,'about:blank'],{stdio:'ignore'});
 let port;for(let i=0;i<100;i++){try{port=Number((await readFile(join(folder,'DevToolsActivePort'),'utf8')).split('\n')[0]);break}catch{}await pause(50)}
 if(!port)throw Error('Isolated Chrome did not start');
 const tab=await(await fetch('http://127.0.0.1:'+port+'/json/new?about:blank',{method:'PUT'})).json();
 socket=new WebSocket(tab.webSocketDebuggerUrl);await new Promise((ok,no)=>{socket.onopen=ok;socket.onerror=no});
 let serial=0;const pending=new Map();socket.onmessage=e=>{const r=JSON.parse(e.data);if(r.id&&pending.has(r.id)){const p=pending.get(r.id);pending.delete(r.id);clearTimeout(p.timer);r.error?p.no(Error(r.error.message)):p.ok(r.result)}};
 const call=(method,params={})=>new Promise((ok,no)=>{const id=++serial;pending.set(id,{ok,no,timer:setTimeout(()=>{pending.delete(id);no(Error('CDP timeout: '+method))},15000)});socket.send(JSON.stringify({id,method,params}))});
 const evaluate=async expression=>{const r=await call('Runtime.evaluate',{expression,returnByValue:true,awaitPromise:true});if(r.exceptionDetails)throw Error(r.exceptionDetails.text);return r.result.value};
 const width=Number(args.width),height=Number(args.height);
 await call('Page.enable');await call('Emulation.setDeviceMetricsOverride',{width,height,deviceScaleFactor:1,mobile:width<600});
 await call('Page.navigate',{url:args.url});
 const end=Date.now()+25000;let result;
 while(Date.now()<end){await pause(100);result=await evaluate(`({ready:document.readyState,enhanced:document.body?.classList.contains('configEnhanced'),result:document.getElementById('result')?.textContent||'',width:innerWidth,scroll:document.documentElement.scrollWidth,feedback:document.getElementById('configFeedback')?.textContent,invalid:[...document.querySelectorAll(':invalid')].map(e=>e.name||e.tagName)})`);if(args.screenshot||args.nativeIdle?result.ready==='complete'&&result.enhanced:result.result)break}
 if(args.nativeIdle){
  await evaluate(`window.nativeEvents=[];document.querySelector('.configNavigation [data-area=display]').click();document.getElementById('configIdleChoice').size=5;document.getElementById('configIdleChoice').value='empty';document.getElementById('configIdleChoice').dispatchEvent(new Event('input',{bubbles:true}));document.getElementById('configIdleChoice').dispatchEvent(new Event('change',{bubbles:true}));document.getElementById('configIdleChoice').focus();for(const kind of ['input','change'])document.getElementById('configIdleChoice').addEventListener(kind,e=>window.nativeEvents.push({kind:e.type,trusted:e.isTrusted}));true`);
  await call('Page.bringToFront');await call('Emulation.setFocusEmulationEnabled',{enabled:true});
  const key=async(name,code)=>{await call('Input.dispatchKeyEvent',{type:'rawKeyDown',key:name,windowsVirtualKeyCode:code});await call('Input.dispatchKeyEvent',{type:'keyUp',key:name,windowsVirtualKeyCode:code})};
  // Expanded native select avoids the OS-owned popup in headless macOS.
  for(const value of ['weather','radar','rain','christmas']){
   await key('ArrowDown',40);
   const selected=await evaluate(`document.getElementById('configIdleChoice').value`);if(selected!==value)throw Error('Native keyboard idle reverted: '+selected+' expected '+value+' '+JSON.stringify(await evaluate('({active:document.activeElement?.id,events:window.nativeEvents})')));
  }
  const events=await evaluate('window.nativeEvents');if(events.length<8||events.some(e=>!e.trusted))throw Error('Missing trusted browser select events: '+JSON.stringify(events));
  result.result='PASS: trusted native keyboard input/change events retain every idle choice';
 }
 if(args.screenshot){if(!result.enhanced)throw Error('UI not initialized');await pause(250);const r=await call('Page.captureScreenshot',{format:'png',captureBeyondViewport:false,fromSurface:true});await writeFile(args.screenshot,Buffer.from(r.data,'base64'))}
 else if(!result.result)throw Error('Browser tests did not finish: '+JSON.stringify(result));
 console.log(JSON.stringify(result));
}finally{
 if(socket)socket.close();if(chrome){chrome.kill('SIGTERM');await new Promise(r=>{if(chrome.exitCode!==null)r();else{chrome.once('exit',r);setTimeout(r,2000)}})}await rm(folder,{recursive:true,force:true,maxRetries:5,retryDelay:100});
}
