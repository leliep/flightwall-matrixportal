#!/usr/bin/env python3
"""Test the actual flight-loop publication branch against a concurrent mutation."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1];s=(root/'src/main.cpp').read_text()
a=s.index('    if (manualRouteActive && (selected.flight != routedFlight')
branch=s[a:s.index('\n\n    next.available =',a)]
code=r'''
#include <Arduino.h>
#include <cassert>
#include <cstdint>
#include <utility>
#include <iostream>
bool operator!=(const String &a,const String &b){return !(a==b);}
struct RouteResult {String status="unavailable",source,error,origin,destination;bool found()const{return origin.length()||destination.length();}};
struct RouteContext {bool hasPosition=false,hasAltitude=false,hasTrack=false,hasVerticalRate=false;double latitude=0,longitude=0;float altitudeFt=0,trackDegrees=0,verticalRateFpm=0;};
struct Selected {String hex="ABC123",flight="DLH072";bool hasPosition=true,hasAltitude=false,hasTrack=false,hasVerticalRate=false;double latitude=51,longitude=6;float altitudeFt=0,track=0,verticalRateFpm=0;} selected;
struct {String hex="ABC123";} networkFlight;
RouteResult currentRoute;String routedFlight,lastRouteError;
uint32_t lastRouteAttempt=77;
uint32_t millis(){return 100;}
bool cancelled=false,mutate=false,retryRoute=false,newRouteSession=false,manualRouteActive=false;
bool networkOperationCancelled(){return cancelled;}
double siteLatitude=50,siteLongitude=7;
struct {uint32_t feedTimestamp=123;} result;
enum class NetworkPhase {Route};struct NetworkPhaseScope {NetworkPhaseScope(NetworkPhase){}};
using Aircraft=Selected;
'''+s[s.index('RouteContext routeContextForAircraft('):s.index('\n}\n',s.index('RouteContext routeContextForAircraft('))+3]+r'''
struct Client {
 bool primaryResultReady(const String&)const{return false;}
 int calls=0;String error,nextStatus="current";
 RouteResult lookup(const String&,const RouteContext& context,uint32_t){
  ++calls;assert(context.latitude==51 && context.longitude==6);
  if(mutate){routedFlight="NEW-ACTION";currentRoute.status="not_found";currentRoute.error="fresh state";cancelled=true;}
  RouteResult fetched;fetched.status=nextStatus;fetched.source="old query";if(nextStatus=="current"){fetched.origin="AMS";fetched.destination="BOM";}return fetched;
 }
 const String &lastError(){return error;}
} routeClient;
bool process(){
'''+branch+r'''
 return true;
}
int main(){
 routedFlight="OLD";currentRoute.status="memory";mutate=true;
 assert(!process());assert(routedFlight==String("NEW-ACTION"));
 assert(currentRoute.status==String("not_found") && currentRoute.error==String("fresh state"));
 assert(lastRouteAttempt==77); // even the old attempt timestamp is not published
 mutate=false;cancelled=false;assert(process());
 assert(routedFlight==String("DLH072") && currentRoute.status==String("current"));
 assert(lastRouteAttempt==100);
 manualRouteActive=true;selected.flight="BAW9";currentRoute.status="current";
 auto pausedCalls=routeClient.calls;assert(process());
 assert(currentRoute.status==String("pending") && routedFlight==String("BAW9") && routeClient.calls==pausedCalls);
 manualRouteActive=false;
 selected.flight="TEST1";const int calls=routeClient.calls;assert(process());
 assert(routeClient.calls==calls && currentRoute.status==String("unavailable"));
 // Preserve only a valid route of this same aircraft/session while refreshing.
 selected.flight="DLH072";selected.hex="ABC123";routedFlight=selected.flight;
 networkFlight.hex=selected.hex;retryRoute=true;routeClient.nextStatus="current";assert(process());
 routeClient.nextStatus="pending";assert(process());
 assert(currentRoute.found()&&currentRoute.status==String("current"));
 networkFlight.hex="DIFFERENT";assert(process());
 assert(!currentRoute.found()&&currentRoute.status==String("pending"));
 networkFlight.hex=selected.hex;routeClient.nextStatus="current";assert(process());
 newRouteSession=true;routeClient.nextStatus="pending";assert(process());
 assert(!currentRoute.found());newRouteSession=false;
 routeClient.nextStatus="current";assert(process());routedFlight="OLD";
 routeClient.nextStatus="pending";assert(process());assert(!currentRoute.found());
 routeClient.nextStatus="current";assert(process());routeClient.nextStatus="rejected";
 assert(process());assert(!currentRoute.found()&&currentRoute.status==String("rejected"));
 std::cout<<"Actual flight-loop publication: newer config/cache state survives cancelled IO; valid and test routes commit correctly\n";
}
'''
with tempfile.TemporaryDirectory(prefix='flightwall-route-publication-') as folder:
 p=Path(folder);(p/'test.cpp').write_text(code)
 for variant in (0,1):
  binary=p/str(variant)
  subprocess.run(['c++','-std=c++11','-Wall','-Wextra','-pedantic','-fsanitize=address,undefined',f'-DFLIGHTWALL_HAS_MATRIX={variant}','-I'+str(root/'tools/test_support'),str(p/'test.cpp'),'-o',str(binary)],check=True)
  subprocess.run([str(binary)],check=True)
