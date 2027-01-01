#!/usr/bin/env python3
"""Ten-minute event hold, redraw stability, rollover and actual matrix warning page."""
from pathlib import Path
import subprocess,tempfile,json
root=Path(__file__).resolve().parents[1];main=(root/'src/main.cpp').read_text()
a=main.index('bool serviceWindWarning() {');renderer=main[a:main.index('\n}\n',a)+3]
a=main.index('void publishMqttWeather(const MqttReport &report) {');publisher=main[a:main.index('\n}\n',a)+3]
a=main.index('WindWarning::Snapshot windWarningSnapshot() {');snapshot=main[a:main.index('\n}\n',a)+3]
a=main.index('String weatherCompassDirection(float degrees) {');compass=main[a:main.index('\n}\n',a)+3]
a=main.index('String trackingDegrees(float value,bool signedValue=false) {');degrees=main[a:main.index('\n}\n',a)+3]
a=main.index('PsramBuffer windWarningJson() {');jsonFunction=main[a:main.index('\n}\n',a)+3]
code=r'''
#include "WindWarning.hpp"
#include "SimpleMatrixPages.hpp"
#include <Arduino.h>
#include <cassert>
#include <iostream>
#include <vector>
#include <atomic>
using namespace WindWarning;
using std::isfinite;
using PsramBuffer=String;
bool uiEnglish=false,windWarningDirectionValid=false;
constexpr uint32_t MQTT_VALUE_STALE_MS=900000;
String jsonNumberOrNull(float value){return isfinite(value)?String(value,1):String("null");}
uint32_t now=0,currentPageStarted=1000,transitionStarted=500;
uint32_t millis(){return now;}
State state;
WindWarning::State &windWarningState=state;
std::atomic<bool>windWarningResetRequested{false};std::atomic<bool>windWarningEnabled{true};std::atomic<uint16_t>windWarningThreshold{60};
uint32_t consumedWindGustSequence=0,lastMqttMessage=0;
float windDirectionDegrees=0,windSpeedKph=0,windGustKph=0,rain24Mm=0;
uint32_t windDirectionUpdated=0,windSpeedUpdated=0,windGustUpdated=0,rainUpdated=0;
struct {float values[4]{};uint32_t updated[4]{};}mqttClimate;
struct MqttReport {uint32_t valid[8]{},updated[8]{};float values[8]{};uint32_t liveGustSequence=0,liveGustUpdated=0;float liveGustKph=0;bool lastValid[8]{};};
int weatherMutex=1;constexpr int pdTRUE=1;int pdMS_TO_TICKS(int v){return v;}int xSemaphoreTake(int,int){return 1;}void xSemaphoreGive(int){}

struct {bool emergency=false;}flight;
SimpleMatrixPages::Cycle simplePageCycle;
enum class TransitionPhase{Normal,FadeOut};TransitionPhase transitionPhase=TransitionPhase::Normal;
int activeRenderedPage=121;uint8_t transitionPercent=100;
void setTransitionPercent(uint8_t p){transitionPercent=p;}
int width=128;int16_t matrixLayoutWidth(){return width;}
std::vector<std::string>texts;int shows=0;
struct {void fillScreen(int){texts.clear();}}matrix;
const uint16_t white=1,orange=2,yellow=3;
const char*uiText(const char*d,const char*e){return uiEnglish?e:d;}
void simplePageText(const String&t,uint8_t y,uint16_t,int16_t region=0,int16_t x=0,uint8_t size=1){
 assert(x>=0&&y+size*8<=FLIGHTWALL_MATRIX_HEIGHT);
 assert(int(t.length())*6*size<=(region?region:width));texts.emplace_back(t.c_str());
}
void drawTrackingText(const String&t,int16_t y,uint8_t size,uint16_t color){
 std::string text=t.c_str();auto p=text.find("°");if(p!=std::string::npos)text.replace(p,2,"o");
 simplePageText(String(text.c_str()),y,color,0,0,size);
}
void showMatrix(){++shows;}
'''+compass+'\n'+snapshot+'\n'+degrees+'\n'+renderer+'\n'+publisher+'\n'+jsonFunction+r'''
int main(){
 assert(topicRequired(false,0)&&topicRequired(false,2));
 for(unsigned i=0;i<8;++i){assert(topicRequired(true,i));assert(topicRequired(false,i)==(i==0||i==2));}
 assert(freshDirection(0,100,1100,1000)==0&&freshDirection(359.9,100,1100,1000)>359);
 for(float value:{-1.f,360.f,NAN,INFINITY})assert(!isfinite(freshDirection(value,100,101,1000)));
 assert(!isfinite(freshDirection(225,0,100,1000))&&!isfinite(freshDirection(225,100,1101,1000)));
 assert(freshDirection(225,UINT32_MAX-200,100,500)==225);
 assert(!isfinite(freshDirection(225,UINT32_MAX-200,301,500)));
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
 // Direction-only updates never renew the warning or replace its peak.
 r.valid[0]=1;r.lastValid[0]=true;r.values[0]=225;r.updated[0]=now;
 publishMqttWeather(r);const auto held=windWarningSnapshot();assert(held.active&&held.direction==225);
 std::cout<<"JSON:"<<windWarningJson().c_str()<<"\n";
 now+=1000;r.lastValid[0]=false;publishMqttWeather(r);
 assert(!isfinite(windWarningSnapshot().direction)&&windWarningSnapshot().remainingSeconds==held.remainingSeconds-1);
 std::cout<<"JSON:"<<windWarningJson().c_str()<<"\n";
 r.lastValid[0]=true;r.values[0]=0;r.updated[0]=now;publishMqttWeather(r);
 assert(windWarningSnapshot().direction==0);std::cout<<"JSON:"<<windWarningJson().c_str()<<"\n";
 r.values[0]=45;uiEnglish=true;publishMqttWeather(r);std::cout<<"JSON:"<<windWarningJson().c_str()<<"\n";uiEnglish=false;
 r.values[0]=359.99f;publishMqttWeather(r);std::cout<<"JSON:"<<windWarningJson().c_str()<<"\n";
 r.updated[0]=now-MQTT_VALUE_STALE_MS-1;publishMqttWeather(r);assert(!isfinite(windWarningSnapshot().direction));
 assert(windWarningSnapshot().peak==held.peak&&windWarningSnapshot().startedMs==held.startedMs);
 r.valid[0]=0;publishMqttWeather(r);assert(!isfinite(windWarningSnapshot().direction));
 for(int w:{125,128})for(bool english:{false,true}){
  uiEnglish=english;
  width=w;now+=2000000;state.configure(false,60);state.configure(true,60);state.receive(90,now,now);
  windWarningDirectionValid=true;windDirectionDegrees=225;windDirectionUpdated=now;
  assert(serviceWindWarning());assert(shows>0);const auto first=now;
  bool directionShown=false;for(const auto&t:texts)directionShown|=t.find(english?"FROM SW":"AUS SW")!=std::string::npos;assert(directionShown);
#if FLIGHTWALL_MATRIX_HEIGHT == 64
  bool degreesShown=false;for(const auto&t:texts)degreesShown|=t.find("225o")!=std::string::npos;assert(degreesShown);
#endif
  const uint32_t page=currentPageStarted,cycle=simplePageCycle.started;
  simplePageCycle.active=true;now+=50;assert(serviceWindWarning());
  assert(currentPageStarted==page+50&&simplePageCycle.started==cycle+50);
  now=first+4000;assert(!serviceWindWarning());
  assert(state.snapshot(now).active);now=first+20000;assert(serviceWindWarning());
  state.receive(80,now+1,now+1);now+=1;assert(serviceWindWarning());
  assert(state.snapshot(now).startedMs==first); // renewals do not monopolize aircraft pages
  flight.emergency=true;assert(!serviceWindWarning());flight.emergency=false;
  now=first+700001;assert(!serviceWindWarning());
  windWarningThreshold=300;state.configure(true,300);state.receive(500,now,now);
  windWarningDirectionValid=false;assert(serviceWindWarning());
  bool unknown=false;for(const auto&t:texts)unknown|=t.find(english?"DIRECTION UNKNOWN":"RICHTUNG UNBEKANNT")!=std::string::npos;assert(unknown);
  windWarningThreshold=60;state.configure(true,60);
 }
 std::cout<<"Wind warning: threshold equality, hold/renewal, peak, invalid/stale data, disable/change, wrap, 32/64 and 125/128 bounds, page cadence/pause and emergency priority passed\n";
}
'''
with tempfile.TemporaryDirectory()as d:
 p=Path(d);h=(root/'tools/test_support/Arduino.h').read_text().replace('  const char *c_str()', '  String(char c):value_(1,c){}\n  String(float n,int places){char out[64];std::snprintf(out,sizeof(out),"%.*f",places,n);value_=out;}\n  const char *c_str()')
 (p/'Arduino.h').write_text('#include <cstdio>\n'+h);(p/'test.cpp').write_text(code)
 for height in (32,64):
  subprocess.run(['c++','-std=c++11','-fsanitize=address,undefined',f'-DFLIGHTWALL_MATRIX_HEIGHT={height}','-I'+d,'-I'+str(root/'include'),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
  output=subprocess.check_output([str(p/'test')],text=True)
  rows=[json.loads(line[5:]) for line in output.splitlines() if line.startswith('JSON:')]
  assert [(r['direction_degrees'],r['direction_compass']) for r in rows]==[(225,'SW'),(None,''),(0,'N'),(45,'NE'),(0,'N')]
  assert all(r['active'] and r['peak_kph']==90 for r in rows)
  print(output.splitlines()[-1])
f=main[main.index('void drawDisplay() {'):main.index('\nvoid applyBrightnessIndex(',main.index('void drawDisplay() {'))]
for guard in ('wifiSetupAccessPointActive','quietHoursAreActive()','!displayEnabled','bootScreenVisible'):assert f.index(guard)<f.index('serviceWindWarning()')
assert f.index('serviceWindWarning()')<f.index('!aircraftIsInsideDisplayRadius()')
assert 'if(!WindWarning::topicRequired(false,i))runtime->settings.topics[i]="";' in main
assert 'mqttClimate={};windWarningDirectionValid=false;' in main
print('Direction: current/fresh/invalid/stale/wrap, warning-only direction subscription, no hold renewal, actual JSON and bilingual matrix bounds passed')
