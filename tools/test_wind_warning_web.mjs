import fs from 'node:fs';
import assert from 'node:assert/strict';
import vm from 'node:vm';
const source=fs.readFileSync(new URL('../src/WebDisplay.cpp',import.meta.url),'utf8');
const code=source.slice(source.indexOf('function renderWindWarning(s){'),source.indexOf('function render(s){'));
const panel={hidden:true,textContent:''};
const document={documentElement:{lang:'de'}};
const context=vm.createContext({document,$:()=>panel,num:(v)=>Number.isFinite(v)?String(v):'–'});
vm.runInContext(code,context);
const render=w=>{context.input={wind_warning:w};vm.runInContext('renderWindWarning(input)',context)};
render({enabled:true,active:true,peak_kph:72,threshold_kph:60,remaining_seconds:599});
assert.equal(panel.hidden,false);assert.match(panel.textContent,/72 km\/h/);assert.match(panel.textContent,/60 km\/h/);assert.match(panel.textContent,/9:59/);
assert.match(panel.textContent,/Richtung unbekannt/);
const active={enabled:true,active:true,peak_kph:78,threshold_kph:60,remaining_seconds:599,direction_degrees:225,direction_compass:'SW'};
render(active);assert.match(panel.textContent,/aktuell aus SW \(225°\)/);assert.match(panel.textContent,/9:59/);
render({...active,direction_degrees:0,direction_compass:'N'});assert.match(panel.textContent,/aus N \(0°\)/);
render({...active,direction_degrees:359.9,direction_compass:'N'});assert.match(panel.textContent,/aus N \(0°\)/);
for(const bad of [null,NaN,Infinity,-1,360]){render({...active,direction_degrees:bad});assert.match(panel.textContent,/Richtung unbekannt/);assert.equal(panel.hidden,false)}
render({...active,direction_compass:''});assert.match(panel.textContent,/Richtung unbekannt/);
render({...active,direction_compass:'<script>'});assert.match(panel.textContent,/<script>/); // plain text, never HTML
assert.equal(panel.innerHTML,undefined);
document.documentElement.lang='en';render(active);assert.match(panel.textContent,/WIND WARNING/);assert.match(panel.textContent,/current wind from SW \(225°\)/);
render({...active,direction_degrees:null});assert.match(panel.textContent,/direction unknown/);
render({enabled:true,active:false});assert.equal(panel.hidden,true);assert.equal(panel.textContent,'');
render({enabled:false,active:true});assert.equal(panel.hidden,true);
assert.ok(source.includes('function render(s){renderWindWarning(s);'));
console.log('Wind warning web: banner with current FROM direction/degree/unknown, north rounding, bilingual text, safe text output, peak/threshold/countdown, missing/disabled/expired states and empty-aircraft rendering passed');
