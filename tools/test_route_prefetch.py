#!/usr/bin/env python3
"""Prediction geometry, fixed nearest-entry shortlist and unchanged selection acquisition."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
code=r'''
#include "RoutePrefetch.hpp"
#include "Geo.hpp"
#include <cassert>
#include <iostream>
Aircraft plane(float km,float kmh=600,float track=180){
 Aircraft a;a.flight="DLH072";a.hex="ABC123";a.hasPosition=true;
 a.latitude=51+km/110.574;a.longitude=6;a.distanceKm=distanceKm(51,6,a.latitude,a.longitude);
 a.hasSpeed=true;a.speedKn=kmh/1.852f;a.hasTrack=true;a.track=track;
 auto c=calculateCpa(51,6,a.latitude,a.longitude,a.speedKn,track);
 a.hasCpa=c.valid;a.hasCpaMinutes=c.valid;a.cpaKm=c.distanceKm;a.cpaMinutes=c.minutes;
 return a;
}
int main(){
 ProcessingConfig c;c.radiusKm=10;
 auto a=plane(30);assert(std::fabs(RoutePrefetch::entrySeconds(a,c)-120)<0.02);
 // CPA can be five minutes away while radius entry is only three minutes away.
 c.radiusKm=20;a=plane(50);assert(a.cpaMinutes>4.9);
 assert(std::fabs(RoutePrefetch::entrySeconds(a,c)-180)<0.02);
 a=plane(51);assert(RoutePrefetch::entrySeconds(a,c)<0);
 c.radiusKm=10;a=plane(40);assert(RoutePrefetch::entrySeconds(a,c)>179.9);
 a=plane(40.1);assert(RoutePrefetch::entrySeconds(a,c)<0);
 a=plane(30,600,0);assert(RoutePrefetch::entrySeconds(a,c)<0);
 a=plane(5);assert(RoutePrefetch::entrySeconds(a,c)<0);
 a=plane(30);a.cpaKm=11;assert(RoutePrefetch::entrySeconds(a,c)<0);
 for(int bad=0;bad<9;++bad){a=plane(30);
  if(bad==0)a.onGround=true;if(bad==1)a.hasPosition=false;if(bad==2)a.speedKn=0;
  if(bad==3)a.track=NAN;if(bad==4)a.cpaMinutes=NAN;if(bad==5)a.cpaKm=-1;
  if(bad==6)a.hasTrack=false;if(bad==7)a.hasCpa=false;if(bad==8)a.latitude=91;
  assert(RoutePrefetch::entrySeconds(a,c)<0);
 }
 a=plane(30);a.sportAircraft=true;c.hideSportAircraft=true;assert(RoutePrefetch::entrySeconds(a,c)<0);
 a.specialTypes.push_back("helicopter");assert(std::fabs(RoutePrefetch::entrySeconds(a,c)-60)<0.02);
 a.hasAltitude=true;a.altitudeFt=16000;c.maximumAltitudeFt=15000;assert(RoutePrefetch::entrySeconds(a,c)<0);
 a=plane(30);a.emergency=true;assert(RoutePrefetch::entrySeconds(a,c)<0);
 c.hideSportAircraft=false;c.maximumAltitudeFt=0;
 RoutePrefetch::Targets targets;
 for(int i=6;i>=1;--i){a=plane(10+i*2);a.flight=String("FLT")+String(i);targets.consider(a,c);}
 assert(targets.count==4);assert(!std::strcmp(targets.entries[0].callsign,"FLT1"));
 assert(!std::strcmp(targets.entries[3].callsign,"FLT4"));
 for(size_t i=1;i<targets.count;++i)assert(targets.entries[i-1].entrySeconds<=targets.entries[i].entrySeconds);
 a=plane(11);a.flight="FLT4";targets.consider(a,c);assert(targets.count==4);
 assert(!std::strcmp(targets.entries[0].callsign,"FLT4"));
 a.flight="A-CALLSIGN-TOO-LONG";targets.consider(a,c);assert(targets.count==4);
 static_assert(sizeof(RoutePrefetch::Targets)<=400,"Forecast storage must stay bounded");
 std::cout<<"Route prefetch: first crossing at 0–180 s, later CPA, away/ground/missing/filter exclusions, special radius, four earliest unique targets and fixed memory passed\n";
}
'''
m=(root/'src/main.cpp').read_text()
observation=m[m.index('struct RouteObservation {'):m.index('enum class SpecialStatisticCategory')]
code=code.replace('int main(){','bool operator!=(const String&a,const String&b){return !(a==b);}'+'\n'+observation+'\nint main(){')
code=code.replace(' ProcessingConfig c;c.radiusKm=10;',''' Aircraft known;known.flight="DLH072";known.hex="ABC123";
 assert(!routeObservationRequiresRefresh(known,100));
 assert(routeObservationRequiresRefresh(known,1800100)); // New flight session discovered during prefetch.
 assert(!routeObservationRequiresRefresh(known,1800101));
 assert(!routeObservationRequiresRefresh(known,1980000)); // Entering three minutes later keeps the prepared route.
 known.hex="DIFFERENT";assert(routeObservationRequiresRefresh(known,1980001));
 ProcessingConfig c;c.radiusKm=10;''')
with tempfile.TemporaryDirectory()as name:
 p=Path(name);(p/'test.cpp').write_text(code)
 subprocess.run(['c++','-std=c++11','-fsanitize=address,undefined','-DARDUINOJSON_ENABLE_ARDUINO_STRING=0','-DARDUINOJSON_ENABLE_ARDUINO_STREAM=0','-DARDUINOJSON_ENABLE_ARDUINO_PRINT=0','-I'+str(root/'tools/test_support'),'-I'+str(root/'include'),'-I'+str(root/'.pio/libdeps/adafruit_matrixportal_esp32s3/ArduinoJson/src'),str(p/'test.cpp'),str(root/'src/Geo.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
# Actual acquisition keeps the original candidate radius for radar/journals.
s=(root/'src/AdsbClient.cpp').read_text()
assert 'config.routePrefetch && fresh' in s
assert 'if (aircraft.emergency || aircraft.distanceKm<=normalRadius)' in s
m=(root/'src/main.cpp').read_text();f=m[m.index('bool fetchLocalFlight()'):m.index('\nString checked(',m.index('bool fetchLocalFlight()'))]
assert f.index('routeClient.lookup(selected.flight')<f.index('routeClient.finishPrefetch(')
assert 'config.routePrefetch=routesEnabled&&!manualRouteActive' in f
assert 'i<result.routeTargets.count' in f and '!worked' in f
