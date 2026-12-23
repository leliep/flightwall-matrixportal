#!/usr/bin/env python3
"""Exercise real trend histories and publication with synthetic sensor/MQTT time."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
source = (root / "src/main.cpp").read_text()

def function(signature):
    start = source.index(signature + " {")
    return source[start:source.index("\n}\n", start) + 3]

start = source.index("struct WeatherSnapshot {")
snapshot = source[start:source.index("\n};", start) + 3]
helpers = "\n".join(function(name) for name in [
    "void updateWeatherTrends(const WeatherFallback::Resolved &weather, uint32_t now)",
    "WeatherSnapshot captureWeatherSnapshot()",
    "void drawWeatherTrend(int centerX, int top, WeatherTrends::Direction direction, uint16_t color)",
])
code = r"""
#include "WeatherTrends.hpp"
#include "WeatherFallback.hpp"
#include <atomic>
#include <cassert>
#include <cmath>
#include <iostream>
using namespace WeatherTrends;
static_assert(sizeof(History)<=600,"Bounded history per metric");
uint32_t clockMs=1000;
uint32_t millis(){return clockMs;}
std::atomic<uint32_t>weatherTrendEpoch{0};
constexpr int pdTRUE=1;
int weatherMutex=1;
bool locked=false;
int pdMS_TO_TICKS(int v){return v;}
int xSemaphoreTake(int,int){return locked?0:1;}
void xSemaphoreGive(int){}
struct Table {
 History data[3];
 bool ready=true;
 bool available()const{return ready;}
 History&operator[](unsigned i){return data[i];}
}weatherTrendHistory;
struct Matrix {
 int count=0,width=128;
 void drawPixel(int x,int y,int){
  assert(x>=0&&x<width&&y>=13&&y<18);++count;
 }
 void drawFastHLine(int x,int y,int w,int c){for(int i=0;i<w;++i)drawPixel(x+i,y,c);}
 void drawFastVLine(int x,int y,int h,int c){for(int i=0;i<h;++i)drawPixel(x,y+i,c);}
}matrix;
""" + snapshot + r"""
WeatherSnapshot displayWeatherSnapshot,sharedWeatherSnapshot;
""" + helpers + r"""
int main(){
 History h;
 Result r;
 for(uint32_t t=0;t<=60*MinuteMs;t+=1000){
  const uint32_t stamp=1000+t;
  r=h.observe(1000+2.0f*t/(60*MinuteMs),stamp,2,0,stamp,PressureWindowMs,0.5f,900000);
  if(t<PressureWindowMs)assert(r.direction==Unavailable);
 }
 assert(r.direction==Rising&&r.perHour>1.8f&&r.perHour<2.1f);
 History temp,humidity,stable;
 for(uint32_t t=0;t<=30*MinuteMs;t+=5000){
  const uint32_t stamp=1000+t;
  const auto a=temp.observe(20-0.8f*t/ClimateWindowMs,stamp,2,0,stamp,ClimateWindowMs,0.3f,900000);
  const auto b=humidity.observe(50+4.0f*t/ClimateWindowMs,stamp,1,0,stamp,ClimateWindowMs,2.0f,15000);
  const auto c=stable.observe(20+0.05f*std::sin(float(t)/7000),stamp,1,0,stamp,ClimateWindowMs,0.3f,15000);
  if(t>=ClimateWindowMs){
   assert(a.direction==Falling&&b.direction==Rising&&c.direction==Stable);
  }
 }
 // Repeated reads of one MQTT update must never build a history.
 History retained;
 for(uint32_t t=1000;t<=901001;t+=1000)
  assert(retained.observe(20,1000,2,0,t,ClimateWindowMs,.3f,900000).direction==Unavailable);
 // Source/context switches, invalid samples and expired data clear prior evidence.
 const uint32_t now=30*MinuteMs+1000;
 assert(temp.observe(20,now+1,1,0,now+1,ClimateWindowMs,.3f,15000).direction==Unavailable);
 assert(humidity.observe(70,now+1,1,1,now+1,ClimateWindowMs,2,15000).direction==Unavailable);
 assert(stable.observe(NAN,now+1,1,0,now+1,ClimateWindowMs,.3f,15000).direction==Unavailable);
 assert(h.observe(1002,now,2,0,now+900001,PressureWindowMs,.5f,900000).direction==Unavailable);
 // Sparse but refreshed MQTT reports remain comparable.
 History sparse;
 for(uint32_t t=0;t<=60*MinuteMs;t+=5*MinuteMs)
  r=sparse.observe(1000-2.0f*t/(60*MinuteMs),t+1,2,0,t+1,PressureWindowMs,.5f,900000);
 assert(r.direction==Falling);
 // Clock rollover does not change trend direction or warm-up timing.
 History rollover;
 for(uint32_t t=0;t<=20*MinuteMs;t+=MinuteMs){
  const uint32_t stamp=UINT32_MAX-10*MinuteMs+t;
  r=rollover.observe(20+float(t)/ClimateWindowMs,stamp,2,0,stamp,ClimateWindowMs,.3f,900000);
 }
 assert(r.direction==Rising);

 WeatherFallback::Resolved weather;
 weather.temperature=20;weather.humidity=50;weather.seaPressure=1000;
 for(unsigned i=0;i<3;++i)weather.sources[i]=WeatherFallback::MqttOutdoor;
 for(uint32_t t=0;t<=60*MinuteMs;t+=MinuteMs){
  clockMs=1000+t;
  weather.temperature=20+float(t)/ClimateWindowMs;
  weather.humidity=50-float(t)*4/ClimateWindowMs;
  weather.seaPressure=1000+float(t)*2/PressureWindowMs;
  for(unsigned i=0;i<3;++i)weather.updated[i]=clockMs;
  updateWeatherTrends(weather,clockMs);
 }
 auto snapshot=captureWeatherSnapshot();
 assert(snapshot.trends[0].direction==Rising&&snapshot.trends[1].direction==Falling);
 assert(snapshot.trends[2].direction==Rising&&snapshot.values[2]==1002);
 ++weatherTrendEpoch;
 snapshot=captureWeatherSnapshot();assert(snapshot.trends[0].direction==Unavailable);
 updateWeatherTrends(weather,clockMs);assert(displayWeatherSnapshot.trends[2].direction==Unavailable);
 clockMs+=900001;
 snapshot=captureWeatherSnapshot();
 for(unsigned i=0;i<3;++i)assert(!std::isfinite(snapshot.values[i])&&snapshot.trends[i].direction==Unavailable);
 locked=true;
 snapshot=captureWeatherSnapshot();assert(!std::isfinite(snapshot.values[0]));
 locked=false;
 weatherTrendHistory.ready=false;
 updateWeatherTrends(weather,clockMs);assert(displayWeatherSnapshot.trends[0].direction==Unavailable);
 // Glyphs fit between the metric and wind rows at both usable widths.
 for(int width:{125,128})for(int kind=0;kind<4;++kind){
  matrix.width=width;matrix.count=0;
  for(int x:{width/6,width/2,width*5/6})drawWeatherTrend(x,13,Direction(kind),1);
  assert((matrix.count==0)==(kind==0));
 }
 std::cout<<"Weather trends: smoothing, horizons, drift/noise, duplicate MQTT, missing/stale/source/context resets, sparse reports, wrap, shared snapshots, allocation loss and glyph bounds passed\n";
}
"""
with tempfile.TemporaryDirectory(prefix="flightwall-weather-trends-") as directory:
    path = Path(directory)
    (path / "test.cpp").write_text(code)
    subprocess.run([
        "c++", "-std=c++11", "-Wall", "-Wextra", "-pedantic",
        "-fsanitize=address,undefined", "-I" + str(root / "include"),
        str(path / "test.cpp"), "-o", str(path / "test"),
    ], check=True)
    subprocess.run([str(path / "test")], check=True)
