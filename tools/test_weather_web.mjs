import fs from 'node:fs';
import vm from 'node:vm';
import assert from 'node:assert/strict';

const source=fs.readFileSync(new URL('../src/WebDisplay.cpp',import.meta.url),'utf8');
const script=source.match(/<script>([\s\S]*?)<\/script>/)[1];
let now=0;
const panel={hidden:true,innerHTML:''};
const elements={weatherPanel:panel,siteName:{},content:{innerHTML:''}};
const document={documentElement:{lang:'de'},getElementById:id=>elements[id]};
const sandbox=vm.createContext({document,performance:{now:()=>now},console});
new vm.Script(script);
vm.runInContext(script.slice(0,script.indexOf('setInterval(update,2000)')),sandbox);
const sample=(direction,source='mqtt_outdoor',age=0)=>({direction,source,age_seconds:age,window_minutes:15,change:0.6,per_hour:1.2});
const state={radarReceivedAt:0,flight:{available:false},weather:{
 temperature_c:21.3,humidity_percent:61,pressure_hpa:1018.6,
 temperature_trend:sample('rising','bme280'),
 humidity_trend:sample('falling'),
 pressure_trend:{...sample('stable'),window_minutes:60,per_hour:0.1},
}};
sandbox.state=state;
const render=()=>vm.runInContext('render(state)',sandbox);
const original=JSON.stringify(state);
render();
assert.equal(panel.hidden,false);
for(const value of ['21,3','61','1019','↑','↓','→','steigt','fällt','stabil','hPa/h','60 min'])
 assert(panel.innerHTML.includes(value),value);
assert(elements.content.innerHTML.includes('kein Flugzeug'));
assert.equal(JSON.stringify(state),original);
now=16000;
render();
assert(!panel.innerHTML.includes('21,3')&&!panel.innerHTML.includes('↑'));
assert(panel.innerHTML.includes('↓'));
now=901000;
render();
assert.equal(panel.hidden,true);
now=0;
document.documentElement.lang='en';
render();
assert(panel.innerHTML.includes('Temperature')&&panel.innerHTML.includes('rising'));
state.weather.pressure_trend.direction='<img src=x onerror=alert(1)>';
render();
assert(!panel.innerHTML.includes('<img'));
for(const key of ['temperature_trend','humidity_trend','pressure_trend'])
 state.weather[key].direction='unavailable';
render();
assert(!panel.innerHTML.includes('↑')&&!panel.innerHTML.includes('↓')&&!panel.innerHTML.includes('→'));
assert(panel.innerHTML.includes('21,3'));
delete state.weather;
render();
assert.equal(panel.hidden,true);
console.log('Weather web: arrows, labels, pressure rate, no-aircraft state, old payloads, stale sources, English and escaped input passed');
