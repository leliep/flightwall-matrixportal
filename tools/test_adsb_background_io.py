#!/usr/bin/env python3
"""Compile real ADS-B fetch with delayed HTTP/stream boundaries and a web peer."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
fake=r'''
#pragma once
#include <Arduino.h>
#include <istream>
#include <streambuf>
#include <string>
extern int blockAt,endCalls,httpCode;
extern std::string aircraftBody,retryHeader;
void awaitWeb(int);
class WiFiClient {};
class WiFiClientSecure {public:void setInsecure(){}};
struct Buffer:std::streambuf {
 std::string body=aircraftBody;
 size_t pos=0;char c=0;bool first=true;
 int_type underflow()override{
  if(pos>=body.size())return traits_type::eof();
  if(first){first=false;awaitWeb(2);}
  c=body[pos++];setg(&c,&c,&c+1);return traits_type::to_int_type(c);
 }
};
class HTTPClient {
 Buffer buffer;std::istream stream{&buffer};
 public:
 void collectHeaders(const char**,size_t){} String header(const char*){return String(retryHeader.c_str());}
 void useHTTP10(bool){} void setConnectTimeout(int){} void setTimeout(int){}
 bool begin(WiFiClient&,const String&){return true;}
 bool begin(WiFiClientSecure&,const String&){return true;}
 void addHeader(const char*,const char*){}
 int GET(){awaitWeb(1);return httpCode;}
 std::istream &getStream(){return stream;}
 void end(){++endCalls;}
};
constexpr int HTTP_CODE_OK=200;
'''
code=r'''
#include "AdsbClient.hpp"
#include "TemporaryPsram.hpp"
#include "NetworkIo.hpp"
#include "FakeHttp.hpp"
#include <esp_heap_caps.h>
#include <cassert>
#include <cstdlib>
#include <atomic>
#include <thread>
#include <mutex>
#include <chrono>
#include <iostream>
std::string aircraftBody=R"({"now":123,"aircraft":[{"hex":"abc123","flight":"DLH072","seen":0}]})";
std::string retryHeader="";
int blockAt=0,endCalls=0,conversions=0,httpCode=200;
std::timed_mutex state;
std::atomic<bool> entered(false),finish(false);
bool cancelled=false;
void release(){state.unlock();} void acquire(){state.lock();} bool isCancelled(){return cancelled;}
void awaitWeb(int phase){if(blockAt!=phase)return;entered=true;while(!finish)std::this_thread::sleep_for(std::chrono::milliseconds(1));}
void *heap_caps_realloc(void *p,size_t n,uint32_t caps){assert(caps==(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));return std::realloc(p,n);}
void *heap_caps_malloc(size_t n,uint32_t caps){return heap_caps_realloc(nullptr,n,caps);}
void heap_caps_free(void *p){std::free(p);}
// Controlled converter fixture: lat encodes radial distance for acquisition tests.
bool aircraftFromJson(JsonObjectConst raw,const ProcessingConfig&c,Aircraft&a){
 ++conversions;if(raw["lat"].isNull())return true;
 const float d=raw["lat"];
 const float radius=c.candidateRadiusKm>0?c.candidateRadiusKm:c.radiusKm*2;
 if(d>radius || (raw["seen_pos"]|0.0f)>c.maxPositionAgeSeconds)return false;
 a.flight=raw["flight"]|"";a.hasPosition=true;a.latitude=51+d/110.574;a.longitude=6;a.distanceKm=d;
 a.hasSpeed=true;a.speedKn=raw["gs"]|0.0f;a.hasTrack=true;a.track=180;
 a.hasCpa=true;a.cpaKm=0;a.hasCpaMinutes=true;a.cpaMinutes=(raw["track"].as<float>()==180?1:-1)*d/(a.speedKn*1.852f)*60;
 return true;
}
uint64_t aircraftIdentityFromJson(JsonObjectConst){return 1;}
int main(){
 for(int phase:{1,2})for(bool abort:{false,true}){
  entered=false;finish=false;cancelled=false;blockAt=phase;endCalls=0;conversions=0;
  AdsbResult result;AdsbClient client("https://example.invalid/aircraft.json");ProcessingConfig config;
  configureNetworkIo({release,acquire,isCancelled});
  std::thread worker([&]{state.lock();result=client.fetch(config);state.unlock();});
  auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(2);
  while(!entered && std::chrono::steady_clock::now()<deadline)std::this_thread::yield();
  assert(entered && state.try_lock_for(std::chrono::milliseconds(250)));
  assert(!finish);cancelled=abort;finish=true;state.unlock();worker.join();
  assert(result.ok==!abort && result.candidates.size()==(abort?0:1));
  assert(conversions==(abort?0:1));assert(endCalls==1);
  assert(temporaryPsramStats().allocatedBytes==0);configureNetworkIo({});
 }
 aircraftBody=R"({"now":123,"aircraft":[
  {"flight":"NEAR","lat":5,"gs":323.974,"track":180,"seen":0},
  {"flight":"INBOUND","lat":35,"gs":323.974,"track":180,"seen":0},
  {"flight":"FAR","lat":49,"gs":323.974,"track":180,"seen":0},
  {"flight":"AWAY","lat":35,"gs":323.974,"track":0,"seen":0},
  {"flight":"STALE","lat":35,"gs":323.974,"track":180,"seen":100}]})";
 blockAt=0;cancelled=false;AdsbClient forecast("http://example.invalid/aircraft.json");ProcessingConfig config;config.radiusKm=10;
 auto normal=forecast.fetch(config);assert(normal.candidates.size()==1&&normal.routeTargets.count==0);
 config.routePrefetch=true;auto ahead=forecast.fetch(config);
 assert(ahead.candidates.size()==1&&ahead.candidates[0].flight==String("NEAR"));
 assert(ahead.routeTargets.count==1&&!std::strcmp(ahead.routeTargets.entries[0].callsign,"INBOUND"));
 // Geographic evidence comes from raw, fresh, valid coordinates before converter filters.
 config.routePrefetch=false;config.latitude=50.026706;config.longitude=8.558350;config.candidateRadiusKm=48;
 aircraftBody=R"({"now":123,"aircraft":[
  {"lat":50.026706,"lon":8.558350,"seen":0,"seen_pos":0},
  {"lat":51.1225,"lon":6.839444,"seen":0,"seen_pos":0},
  {"lat":50.026706,"lon":8.558350,"seen":100,"seen_pos":0},
  {"lat":50.026706,"lon":8.558350,"seen":0,"seen_pos":100},
  {"lat":999,"lon":8.558350,"seen":0},
  {"lat":50.026706,"lon":999,"seen":0},
  {"lat":"50.026706","lon":8.558350,"seen":0},
  {"lat":50.026706,"seen":0},
  {"lat":null,"lon":8.558350,"seen":0},
  {"lat":50.026706,"lon":8.558350,"seen":-1},
  {"lat":50.026706,"lon":8.558350,"seen_pos":-1}]})";
 auto evidence=forecast.fetch(config);
 assert(evidence.ok&&evidence.httpStatus==200&&evidence.coverage.freshPositions==2);
 assert(evidence.coverage.positionsInRange==1&&evidence.coverage.nearestKm<0.01f);
 aircraftBody=R"({"now":123,"ac":[{"lat":50.026706,"lon":8.558350,"seen":0,"seen_pos":0}]})";
 auto scoped=forecast.fetch(config);assert(scoped.ok&&scoped.coverage.positionsInRange==1);
 aircraftBody=R"({"now":123,"ac":[]})";auto empty=forecast.fetch(config);
 assert(empty.ok&&empty.coverage.freshPositions==0);
 // Explicit tracking survives radius/altitude filters but rejects old/invalid positions.
 config.trackedCallsign="DLH072";config.maximumAltitudeFt=100;
 aircraftBody=R"({"now":1800000000123,"ac":[
  {"flight":"DLH072 ","lat":51,"lon":6,"seen":0,"seen_pos":2,"alt_baro":35000},
  {"flight":"DLH072","lat":51,"lon":6,"seen":100,"seen_pos":0},
  {"flight":"DLH072","lat":51,"lon":6,"seen_pos":100},
  {"flight":"DLH072","lat":999,"lon":6,"seen":0},
  {"flight":"OTHER","lat":51,"lon":6,"seen":0}]})";
 auto tracked=forecast.fetch(config);assert(tracked.tracked.size()==1);
 assert(tracked.tracked[0].positionEpoch==1799999998);
 config.trackedCallsign=nullptr;assert(forecast.fetch(config).tracked.empty());
 retryHeader="120";httpCode=429;auto limited=forecast.fetch(config);assert(limited.httpStatus==429&&limited.retryAfterSeconds==120);
 httpCode=403;auto forbidden=forecast.fetch(config);assert(!forbidden.ok&&forbidden.httpStatus==403&&forbidden.httpResponded);
 httpCode=-11;auto timeout=forecast.fetch(config);assert(!timeout.ok&&timeout.httpStatus==-11&&timeout.transportFailed);
 httpCode=200;aircraftBody="{}";auto malformed=forecast.fetch(config);assert(!malformed.ok&&malformed.httpStatus==200);
 std::cout<<"Real ADS-B fetch: web access during HTTP and JSON stream stalls, cancellation before conversion/publication, cleanup, raw geographic evidence, stale/invalid coordinates, HTTP errors and successful completion passed\n";
}
'''
with tempfile.TemporaryDirectory(prefix='flightwall-adsb-io-') as folder:
 p=Path(folder);(p/'FakeHttp.hpp').write_text(fake);(p/'test.cpp').write_text(code)
 for name in ['HTTPClient.h','WiFiClient.h','WiFiClientSecure.h']:(p/name).write_text('#include "FakeHttp.hpp"\n')
 for variant in (0,1):
  binary=p/str(variant)
  subprocess.run(['c++','-std=c++11','-pthread','-Wall','-Wextra','-pedantic','-fsanitize=address,undefined',f'-DFLIGHTWALL_HAS_MATRIX={variant}',
   '-DARDUINOJSON_ENABLE_ARDUINO_STRING=0','-DARDUINOJSON_ENABLE_ARDUINO_STREAM=0','-DARDUINOJSON_ENABLE_ARDUINO_PRINT=0',
   '-I'+str(p),'-I'+str(root/'tools/test_support'),'-I'+str(root/'include'),'-I'+str(root/'.pio/libdeps/adafruit_matrixportal_esp32s3/ArduinoJson/src'),
   str(p/'test.cpp'),str(root/'src/AdsbClient.cpp'),str(root/'src/TemporaryPsram.cpp'),str(root/'src/NetworkIo.cpp'),str(root/'src/Geo.cpp'),'-o',str(binary)],check=True)
  subprocess.run([str(binary)],check=True)
