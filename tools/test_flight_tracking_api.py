#!/usr/bin/env python3
"""Compile actual request validation and JSON with a controlled web boundary."""
from pathlib import Path
import subprocess,tempfile,json
root=Path(__file__).resolve().parents[1];s=(root/'src/main.cpp').read_text()
def fn(sig):
 a=s.index(sig+' {');return s[a:s.index('\n}\n',a)+3]
code=r'''
#include <Arduino.h>
#include "FlightTracking.hpp"
#include "TrackingNavigation.hpp"
#include "TrackingDestination.hpp"
#include "FlightRegions.hpp"
#include "Aircraft.hpp"
#include "PsramTable.hpp"
#include <map>
#include <cassert>
#include <cstdlib>
#include <iostream>
using PsramBuffer=String;
String jsonNumberOrNull(float value,uint8_t decimals=1);
void*heap_caps_malloc(size_t n,uint32_t caps){assert(caps==(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));return malloc(n);}void heap_caps_free(void*p){free(p);}
uint32_t clockMs=10000;uint32_t millis(){return clockMs;}
double siteLatitude=51,siteLongitude=5;float viewHeading=45;TrackingNavigation::Cache trackingNavigationCache;
FlightTracking::Tracker flightTracker;PsramTable<Aircraft,1>trackedAircraft;
FlightRegions::Place trackingPlace;char trackingAirport[8]={};bool uiEnglish=false,trackingAlternate=false;
String trackingError,trackingSource;uint32_t trackingLocalSeen=0,trackingLastQuery=0;int trackingHttp=0;
const char*uiText(const char*d,const char*e){return uiEnglish?e:d;}
constexpr int HTTP_POST=1,pdTRUE=1;int flightMutex=0;int pdMS_TO_TICKS(int n){return n;}int xSemaphoreTake(int,int){return pdTRUE;}void xSemaphoreGive(int){}
struct{bool available=true,tracked=true;String flight="DLH123",hex="ABCDEF",routeCodes="DUS-LHR",origin="DUS",destination="LHR",destinationName="London Heathrow";}networkFlight;
struct{void clear(){}}manualAircraftSelection;
int mutations=0;void noteWebMutation(){++mutations;}void publishTrackingView(){}void stopFlightTracking(){flightTracker.stop();}
struct Server{
 std::map<std::string,String>args,headers;int verb=0,status=0;String body;
 int method(){return verb;}String arg(const char*k){return args[k];}String header(const char*k){return headers[k];}
 void sendHeader(const char*,const char*){}void send(int n,const char*,const String&b){status=n;body=b;}
}webServer;
bool authorized=true;bool otaAuthenticated(){if(!authorized)webServer.send(401,"application/json","{}");return authorized;}
bool operator!=(const String&a,const String&b){return !(a==b);}
void sendPsramResponse(const char*,const PsramBuffer&j){webServer.status=200;webServer.body=j;}
'''+fn('TrackingNavigation::Values currentTrackingNavigation()')+fn('TrackingDestination::Value currentTrackingDestination()')+fn('String jsonNumberOrNull(float value, uint8_t decimals)')+fn('String jsonEscape(String value)')+fn('void appendFlightTrackingJson(PsramBuffer &json)')+fn('void handleFlightTracking()')+r'''
int main(){
 handleFlightTracking();assert(webServer.status==200);std::cout<<webServer.body.c_str()<<"\n";
 webServer.verb=HTTP_POST;webServer.args={{"action","start"},{"callsign","DLH123"},{"minutes","60"}};
 authorized=false;handleFlightTracking();assert(webServer.status==401&&mutations==0);authorized=true;
 handleFlightTracking();assert(webServer.status==403&&mutations==0);webServer.headers["X-FlightWall-Tracking"]="1";
 handleFlightTracking();assert(webServer.status==503&&!flightTracker.active(clockMs));trackedAircraft.allocate();
 for(const char*call:{"","AA","DLH 123","<script>"}){webServer.args["callsign"]=call;handleFlightTracking();assert(webServer.status==400&&mutations==0);}
 webServer.args["callsign"]="DLH123";
 for(const char*m:{"","-1","1441","99999","1x"}){webServer.args["minutes"]=m;handleFlightTracking();assert(webServer.status==400&&mutations==0);}
 webServer.args["minutes"]="60";handleFlightTracking();assert(webServer.status==200&&mutations==1&&flightTracker.active(clockMs));std::cout<<webServer.body.c_str()<<"\n";
 FlightTracking::Sample sample;sample.latitude=51;sample.longitude=6;sample.altitudeFt=35000;sample.verticalFpm=0;sample.groundKnown=true;sample.positionEpoch=100;
 assert(flightTracker.observe("DLH123","ABCDEF",sample,clockMs));clockMs+=5000;sample.positionEpoch++;assert(flightTracker.observe("DLH123","ABCDEF",sample,clockMs));trackingPlace.name="England";strcpy(trackingAirport,"LHR");
 trackedAircraft[0].hasPosition=true;trackedAircraft[0].latitude=51;trackedAircraft[0].longitude=6;trackedAircraft[0].hasTrack=true;trackedAircraft[0].track=270;
 webServer.verb=0;handleFlightTracking();assert(webServer.status==200);std::cout<<webServer.body.c_str()<<"\n";
 networkFlight.hex="OTHER";assert(!currentTrackingDestination().code[0]);networkFlight.hex="ABCDEF";
 networkFlight.flight="BAW123";assert(!currentTrackingDestination().code[0]);networkFlight.flight="DLH123";
 networkFlight.tracked=false;assert(!currentTrackingDestination().code[0]);networkFlight.tracked=true;
 networkFlight.routeCodes="DUS-FRA-LHR";assert(!currentTrackingDestination().code[0]);networkFlight.routeCodes="DUS-LHR";
 networkFlight.destination="";assert(!currentTrackingDestination().code[0]);networkFlight.destination="LHR";
 networkFlight.origin="LHR";assert(!currentTrackingDestination().code[0]);networkFlight.origin="DUS";
 networkFlight.destination="<x>";assert(!currentTrackingDestination().code[0]);networkFlight.destination="LHR";
 const char*longName="Flughafen mit sehr langem Namen und Unicode München München München München München München München München";
 auto destination=TrackingDestination::resolve("DLH0123","ABCDEF","DLH123","ABCDEF",true,true,"DUS-LHR","DUS","LHR",longName);
 assert(!strcmp(destination.code,"LHR")&&strlen(destination.name)<sizeof(destination.name));
 std::string full(longName);assert(full.compare(0,strlen(destination.name),destination.name)==0);
 const auto nextByte=static_cast<unsigned char>(longName[strlen(destination.name)]);assert((nextByte&0xc0)!=0x80);
 siteLongitude=7;viewHeading=45;{auto v=currentTrackingNavigation();assert(v.bearing>269&&v.bearing<271&&v.course==270);}siteLongitude=5;
 clockMs+=50000;handleFlightTracking();std::cout<<webServer.body.c_str()<<"\n";
 webServer.verb=HTTP_POST;webServer.args["action"]="current";networkFlight.flight=networkFlight.hex;handleFlightTracking();assert(webServer.status==400&&mutations==1);
 webServer.args["action"]="stop";handleFlightTracking();assert(webServer.status==200&&!flightTracker.active(clockMs)&&mutations==2);std::cout<<webServer.body.c_str()<<"\n";
}
'''
with tempfile.TemporaryDirectory()as d:
 p=Path(d);(p/'test.cpp').write_text(code)
 h=(root/'tools/test_support/Arduino.h').read_text().replace('  const char *c_str()', '  String(float n,int places){char out[64];std::snprintf(out,sizeof(out),"%.*f",places,n);value_=out;}\n  const char *c_str()');(p/'Arduino.h').write_text('#include <cstdio>\n#include <cmath>\nusing std::isnan;\n'+h)
 subprocess.run(['c++','-std=c++17','-I'+str(p),'-I'+str(root/'tools/test_support'),'-I'+str(root/'include'),str(p/'test.cpp'),str(root/'src/Geo.cpp'),'-o',str(p/'test')],check=True)
 rows=[json.loads(line)for line in subprocess.check_output([str(p/'test')],text=True).splitlines()]
 assert [x['state']for x in rows]==['off','waiting','tracking','lost','off']
 assert rows[2]['phase']=='cruise'and rows[2]['geographic_text']=='England'and rows[2]['near_airport']=='LHR'
 assert not rows[3]['geographic_text']and rows[3]['phase']=='unknown'and not rows[3]['fresh']
 assert rows[2]['destination']=='LHR' and rows[2]['destination_name']=='London Heathrow'
 assert all(not x['destination'] and not x['destination_name'] for i,x in enumerate(rows) if i!=2)
 assert rows[1]['psram_bytes']>0
 assert 69<rows[2]['distance_km']<71 and 89<rows[2]['bearing_degrees']<91 and 44<rows[2]['relative_bearing']<46 and rows[2]['course_degrees']==270
 assert rows[2]['course_compass']=='W' and rows[2]['look_direction']=='rechts vorne'
 assert all(rows[3][k]is None for k in ('distance_km','bearing_degrees','relative_bearing','course_degrees'))
print('Actual tracking API: authentication, request validation, allocation failure, start/current/stop, fresh/lost JSON passed')
