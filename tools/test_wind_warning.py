#!/usr/bin/env python3
"""Ten-minute event hold, redraw stability, rollover and actual matrix warning page."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1];main=(root/'src/main.cpp').read_text()
a=main.index('bool serviceWindWarning() {');renderer=main[a:main.index('\n}\n',a)+3]
a=main.index('void publishMqttWeather(const MqttReport &report) {');publisher=main[a:main.index('\n}\n',a)+3]
code=r'''
#include "WindWarning.hpp"
#include "SimpleMatrixPages.hpp"
#include <Arduino.h>
#include <cassert>
#include <iostream>
#include <vector>
#include <atomic>
using namespace WindWarning;
uint32_t now=0,currentPageStarted=1000,transitionStarted=500;
uint32_t millis(){return now;}
State state;
WindWarning::State &windWarningState=state;
std::atomic<bool>windWarningResetRequested{false};std::atomic<bool>windWarningEnabled{true};std::atomic<uint16_t>windWarningThreshold{60};
uint32_t consumedWindGustSequence=0,lastMqttMessage=0;
float windDirectionDegrees=0,windSpeedKph=0,windGustKph=0,rain24Mm=0;
uint32_t windDirectionUpdated=0,windSpeedUpdated=0,windGustUpdated=0,rainUpdated=0;
struct {float values[4]{};uint32_t updated[4]{};}mqttClimate;
struct MqttReport {uint32_t valid[8]{},updated[8]{};float values[8]{};uint32_t liveGustSequence=0,liveGustUpdated=0;float liveGustKph=0;};
int weatherMutex=1;constexpr int pdTRUE=1;int pdMS_TO_TICKS(int v){return v;}int xSemaphoreTake(int,int){return 1;}void xSemaphoreGive(int){}
Snapshot windWarningSnapshot(){return state.snapshot(now);}
struct {bool emergency=false;}flight;
SimpleMatrixPages::Cycle simplePageCycle;
enum class TransitionPhase{Normal,FadeOut};TransitionPhase transitionPhase=TransitionPhase::Normal;
int activeRenderedPage=121;uint8_t transitionPercent=100;
void setTransitionPercent(uint8_t p){transitionPercent=p;}
int width=128;int16_t matrixLayoutWidth(){return width;}
std::vector<std::string>texts;int shows=0;
struct {void fillScreen(int){texts.clear();}}matrix;
const uint16_t white=1,orange=2,yellow=3;
const char*uiText(const char*d,const char*){return d;}
void simplePageText(const String&t,uint8_t y,uint16_t,int16_t region=0,int16_t x=0,uint8_t size=1){
 assert(x>=0&&y+size*8<=FLIGHTWALL_MATRIX_HEIGHT);
 assert(int(t.length())*6*size<=(region?region:width));texts.emplace_back(t.c_str());
}
void showMatrix(){++shows;}
'''+renderer+'\n'+publisher+r'''
int main(){
 State m;assert(!m.snapshot(0).active);m.configure(true,60);
 assert(!m.receive(59.9,0,0));assert(m.receive(60,0,0));
 assert(m.snapshot(0).remainingSeconds==600);
 assert(m.snapshot(599999).active);assert(!m.snapshot(600000).active);
 assert(m.receive(80,600001,600001));assert(m.receive(70,700000,700000));
 assert(m.snapshot(700000).peak==80&&m.snapshot(700000).remainingSeconds==600);
 assert(!m.receive(20,800000,800000));assert(m.snapshot(800000).active);
 assert(!m.receive(NAN,800001,800001));assert(!m.receive(-1,800001,800001));assert(!m.receive(501,800001,800001));
 assert(!m.receive(90,800000,820000));assert(!m.snapshot(1300000).active);
 m.configure(false,60);assert(!m.receive(90,1300001,1300001));assert(!m.snapshot(1300001).active);
 m.configure(true,60);assert(!m.snapshot(1300001).active); // enabling never uses a cached high value
 assert(m.receive(90,1300002,1300002));m.configure(true,100);assert(!m.snapshot(1300002).active);
 m.configure(true,60);uint32_t start=UINT32_MAX-1000;assert(m.receive(60,start,start));
 assert(m.snapshot(start+599999).active);assert(!m.snapshot(start+600000).active);
 MqttReport r;r.liveGustSequence=1;r.liveGustUpdated=0;r.liveGustKph=90;
 now=0;publishMqttWeather(r);assert(state.snapshot(now).active);
 now=599999;publishMqttWeather(r);assert(state.snapshot(now).remainingSeconds==1);
 now=600000;publishMqttWeather(r);assert(!state.snapshot(now).active);
 ++r.liveGustSequence;r.liveGustUpdated=now;publishMqttWeather(r);assert(state.snapshot(now).remainingSeconds==600);
 windWarningEnabled=false;++r.liveGustSequence;publishMqttWeather(r);assert(!state.snapshot(now).active);
 windWarningEnabled=true;publishMqttWeather(r);assert(!state.snapshot(now).active);
 ++r.liveGustSequence;r.liveGustUpdated=now;publishMqttWeather(r);assert(state.snapshot(now).active);
 for(int w:{125,128}){
  width=w;now+=2000000;state.configure(false,60);state.configure(true,60);state.receive(90,now,now);
  assert(serviceWindWarning());assert(shows>0);const auto first=now;
  const uint32_t page=currentPageStarted,cycle=simplePageCycle.started;
  simplePageCycle.active=true;now+=50;assert(serviceWindWarning());
  assert(currentPageStarted==page+50&&simplePageCycle.started==cycle+50);
  now=first+4000;assert(!serviceWindWarning());
  assert(state.snapshot(now).active);now=first+20000;assert(serviceWindWarning());
  state.receive(80,now+1,now+1);now+=1;assert(serviceWindWarning());
  assert(state.snapshot(now).startedMs==first); // renewals do not monopolize aircraft pages
  flight.emergency=true;assert(!serviceWindWarning());flight.emergency=false;
  now=first+700001;assert(!serviceWindWarning());
 }
 std::cout<<"Wind warning: threshold equality, hold/renewal, peak, invalid/stale data, disable/change, wrap, 32/64 and 125/128 bounds, page cadence/pause and emergency priority passed\n";
}
'''
with tempfile.TemporaryDirectory()as d:
 p=Path(d);h=(root/'tools/test_support/Arduino.h').read_text().replace('  const char *c_str()', '  String(float n,int places){char out[64];std::snprintf(out,sizeof(out),"%.*f",places,n);value_=out;}\n  const char *c_str()')
 (p/'Arduino.h').write_text('#include <cstdio>\n'+h);(p/'test.cpp').write_text(code)
 for height in (32,64):
  subprocess.run(['c++','-std=c++11','-fsanitize=address,undefined',f'-DFLIGHTWALL_MATRIX_HEIGHT={height}','-I'+d,'-I'+str(root/'include'),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
  subprocess.run([str(p/'test')],check=True)
f=main[main.index('void drawDisplay() {'):main.index('\nvoid applyBrightnessIndex(',main.index('void drawDisplay() {'))]
for guard in ('wifiSetupAccessPointActive','quietHoursAreActive()','!displayEnabled','bootScreenVisible'):assert f.index(guard)<f.index('serviceWindWarning()')
assert f.index('serviceWindWarning()')<f.index('!aircraftIsInsideDisplayRadius()')
