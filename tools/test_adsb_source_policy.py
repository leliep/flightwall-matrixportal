#!/usr/bin/env python3
"""Exercise the actual failover block and per-source HTML/JSON diagnostics."""
from pathlib import Path
import json,subprocess,tempfile
root=Path(__file__).resolve().parents[1]
s=(root/'src/main.cpp').read_text()
def function(sig):
 a=s.index(sig+' {');return s[a:s.index('\n}\n',a)+3]
a=s.index('  AdsbResult result;',s.index('bool fetchLocalFlight()'))
b=s.index('  lastReceivedAircraft =',a)
selection=s[a:b]
code=r'''
#include "AdsbClient.hpp"
#include "AdsbPacing.hpp"
#include <cassert>
#include <iostream>
#include <vector>
#include <utility>
#include <string>
using std::isfinite;using std::min;using std::max;
using PsramBuffer=String;
uint32_t now=100000;uint32_t millis(){return now;}
uint8_t currentAdsbSource=2,activeAdsbSource=2;
uint32_t lastPreferredAdsbProbe=0,adsbFailoverSince=0;
constexpr uint32_t ADSB_PREFERRED_RETRY_MS=60000;
constexpr uint32_t POLL_INTERVAL_MS=5000;
uint32_t lastAdsbAttempt=0;bool adsbPollDeferred=false;uint32_t adsbDeferredMs=5000;
namespace AdsbPeerPacing {
bool allowed=true;unsigned limitedCount=0;uint32_t lastSeconds=0;AdsbPacing::Wait waitMode=AdsbPacing::Wait::RateLimit;
bool acquire(){return allowed;}
AdsbPacing::Snapshot snapshot(){AdsbPacing::Snapshot s;s.wait=waitMode;s.waitMs=30000;s.pauseMs=30000;s.peers=4;s.slot=2;s.intervalMs=8000;s.grants=25;s.limited=2;s.sharedPauses=1;return s;}
void limited(uint32_t seconds){++limitedCount;lastSeconds=seconds;}void success(){}
uint32_t stackFreeBytes(){return 3072;}
}
bool automaticAdsbFailover=true,cancelled=false,cancelOnFetch=false;
bool configured[]={true,false,true};
AdsbSourcePolicy::Record adsbSourceDiagnostics[3];
ProcessingConfig config;
bool networkOperationCancelled(){return cancelled;}
String adsbSourceName(uint8_t n){return String("Source ")+String(n+1);}
String adsbUrlForSource(uint8_t n){return String(n);}
bool adsbSourceConfigured(uint8_t n){return configured[n];}
struct Recovery{int progressCount=0,failures=0;void progress(){++progressCount;}void transportFailure(uint32_t){++failures;}}networkRecovery;
enum class NetworkPhase{Adsb};struct NetworkPhaseScope{explicit NetworkPhaseScope(NetworkPhase){}};
AdsbResult replies[3],outcome;
std::vector<int>requests;
struct FakeClient{
 int n=0;void setUrl(const String&s){n=s.toInt();}
 AdsbResult fetch(const ProcessingConfig&){requests.push_back(n);if(cancelOnFetch)cancelled=true;return replies[n];}
}adsbClient;
const char*uiText(const char*d,const char*){return d;}
String ageText(uint32_t n){return String(uint32_t(now-n)/1000)+"s";}
'''
code+=function('String jsonEscape(String value)')+function('String htmlEscape(String value)')
code+=function('const char* adsbPacingState(AdsbPacing::Wait state)')+function('void appendAdsbPacingHtml(PsramBuffer &html)')+function('void appendAdsbPacingJson(PsramBuffer &json)')
code+=function('void appendAdsbSourceDiagnosticsJson(PsramBuffer &json)')+function('void appendAdsbSourceDiagnosticsHtml(PsramBuffer &html)')
code+='bool run(){\n'+selection+'outcome=std::move(result);return outcome.ok;\n}\n'
code+=r'''
AdsbResult good(float distance=-1){AdsbResult r;r.ok=true;r.httpResponded=true;r.httpStatus=200;if(distance>=0)r.coverage.observe(distance,48);return r;}
AdsbResult bad(int http){AdsbResult r;r.httpStatus=http;r.httpResponded=http>0;r.transportFailed=http<0;r.error=String("ADS-B HTTP ")+String(http);return r;}
void reset(){
 adsbPollDeferred=false;adsbDeferredMs=5000;AdsbPeerPacing::allowed=true;AdsbPeerPacing::waitMode=AdsbPacing::Wait::RateLimit;
 currentAdsbSource=activeAdsbSource=2;lastPreferredAdsbProbe=now;adsbFailoverSince=0;
 automaticAdsbFailover=true;cancelled=cancelOnFetch=false;configured[1]=false;
 requests.clear();networkRecovery={};config.latitude=50.026706;config.longitude=8.558350;config.candidateRadiusKm=48;
 for(int i=0;i<3;++i){adsbSourceDiagnostics[i]={};replies[i]=bad(-11);}
}
int main(){
 // Frankfurt: primary error must survive, Dusseldorf fallback must not become an empty success.
 reset();replies[2]=bad(403);replies[0]=good(115.5f);
 assert(!run()&&currentAdsbSource==2&&requests==std::vector<int>({2,0}));
 assert(adsbSourceDiagnostics[2].failures==1&&adsbSourceDiagnostics[2].errorHttpStatus==403);
 assert(adsbSourceDiagnostics[0].geographicRejection&&adsbSourceDiagnostics[0].errorGeographic);
 assert(adsbSourceDiagnostics[0].httpStatus==200&&adsbSourceDiagnostics[0].coverage.nearestKm==115.5f);
 assert(networkRecovery.failures==0); // regional rejection must not trigger Wi-Fi recovery
 const std::string firstError=adsbSourceDiagnostics[2].lastError;
 now+=5000;replies[2]=good(5);assert(run()&&currentAdsbSource==2);
 assert(adsbSourceDiagnostics[2].successes==1&&firstError==adsbSourceDiagnostics[2].lastError);
 // Raw geographic evidence is independent of empty candidates caused by user filters.
 reset();replies[0]=good(40);assert(replies[0].candidates.empty());assert(run()&&currentAdsbSource==0);
 assert(adsbSourceDiagnostics[2].errorHttpStatus==-11&&adsbSourceDiagnostics[0].accepted);
 // A previously selected fallback is checked again, then preferred is retried immediately.
 currentAdsbSource=0;requests.clear();replies[0]=good(115);replies[2]=good();now+=5001;
 assert(run()&&currentAdsbSource==2&&requests==std::vector<int>({0,2}));
 // Empty local fallback has unknown geographic suitability; preferred empty remains valid.
 reset();replies[0]=good();assert(!run()&&adsbSourceDiagnostics[0].geographicRejection);
 reset();replies[2]=good();assert(run()&&requests==std::vector<int>({2}));
 // adsb.fi is site-scoped, including as fallback to a preferred local feed.
 reset();activeAdsbSource=currentAdsbSource=0;replies[2]=good();assert(run()&&currentAdsbSource==2);
 assert(adsbSourceDiagnostics[0].failures==1);
 // Even a scoped fallback is rejected if its actual fresh coordinates contradict the query.
 reset();activeAdsbSource=currentAdsbSource=0;replies[2]=good(115);assert(!run());
 assert(adsbSourceDiagnostics[2].geographicRejection);
 // Both local slots use the same guard, disabled failover does not query any alternative.
 reset();configured[1]=true;replies[1]=good(48);assert(run()&&currentAdsbSource==1);
 reset();automaticAdsbFailover=false;assert(!run()&&requests==std::vector<int>({2}));
 // Local pacing measures request starts, not completion times, and never starts failover.
 reset();activeAdsbSource=currentAdsbSource=0;replies[0]=good();
 adsbSourceDiagnostics[0].finish(now-4500,1000,200,true,false,"",{},50,8,48);
 assert(run()&&requests==std::vector<int>({0}));
 reset();activeAdsbSource=currentAdsbSource=0;replies[0]=good();
 adsbSourceDiagnostics[0].finish(now-1000,100,200,true,false,"",{},50,8,48);
 assert(!run()&&adsbPollDeferred&&requests.empty()&&adsbSourceDiagnostics[2].attempts==0);
 // A throttled known failure can still try a fallback immediately in its next slot.
 reset();activeAdsbSource=currentAdsbSource=0;replies[2]=good();
 adsbSourceDiagnostics[0].finish(now-1000,100,-11,false,false,"timeout",{},50,8,48);
 assert(run()&&requests==std::vector<int>({2})&&currentAdsbSource==2);
 // A normal slot wait is not failover: no irrelevant local query is issued.
 reset();AdsbPeerPacing::allowed=false;AdsbPeerPacing::waitMode=AdsbPacing::Wait::Slot;
 assert(!run()&&adsbPollDeferred&&requests.empty()&&adsbSourceDiagnostics[0].attempts==0);
 // Real 429 feeds Retry-After to the shared limiter before using a suitable local fallback.
 reset();replies[2]=bad(429);replies[2].retryAfterSeconds=120;replies[0]=good(40);
 auto previousLimited=AdsbPeerPacing::limitedCount;assert(run());
 assert(AdsbPeerPacing::limitedCount==previousLimited+1&&AdsbPeerPacing::lastSeconds==120);
 // Deferred pacing is not a failed network attempt and cannot cause recovery.
 reset();AdsbPeerPacing::allowed=false;replies[0]=good(40);assert(run()&&currentAdsbSource==0);
 assert(adsbSourceDiagnostics[2].attempts==0&&networkRecovery.failures==0);
 reset();AdsbPeerPacing::allowed=false;configured[0]=false;assert(!run());
 assert(adsbPollDeferred&&requests.empty()&&networkRecovery.failures==0);
 configured[0]=true;AdsbPeerPacing::allowed=true;
 // Cancellation/configuration change during I/O must not publish diagnostics or select a source.
 reset();cancelOnFetch=true;replies[2]=good(1);assert(!run());
 for(const auto&d:adsbSourceDiagnostics)assert(d.attempts==0);
 // Invalid, boundary and wrap cases; bounded diagnostic messages visibly truncate.
 AdsbSourcePolicy::Coverage c;c.observe(NAN,48);c.observe(-1,48);c.observe(1,NAN);assert(c.freshPositions==0);
 c.observe(48,48);c.observe(48.01f,48);assert(c.freshPositions==2&&c.positionsInRange==1&&c.nearestKm==48);
 assert(AdsbSourcePolicy::usable(false,false,c));
 AdsbSourcePolicy::Record r;std::string longError(600,'x');
 r.finish(0xfffffff0,123,-11,false,false,longError.c_str(),c,50,8,48);
 assert(std::strlen(r.lastError)==255&&std::string(r.lastError).substr(252)=="...");
 r.finish(20,12,200,true,false,"",c,51,6,48);assert(r.errorLatitude==50&&r.latitude==51&&r.failures==1);
 assert(uint32_t(20-r.lastErrorMs)==36&&r.errorHttpStatus==-11);
 // Serialize actual UI functions, with retained error escaping after a success and reboot defaults.
 reset();now=100000;auto&d=adsbSourceDiagnostics[0];
 d.finish(90000,333,-11,false,false,"<bad>\"\\\n",c,50.026706,8.558350,48);
 d.finish(95000,42,200,true,false,"",c,51.1225,6.839444,48);
 PsramBuffer json;appendAdsbSourceDiagnosticsJson(json);std::cout<<json.c_str()<<"\n";
 PsramBuffer html;appendAdsbSourceDiagnosticsHtml(html);std::cout<<html.c_str()<<"\n";
 PsramBuffer pacing;appendAdsbPacingJson(pacing);std::cout<<"PACING "<<pacing.c_str()<<"\n";
 assert(std::strstr(html.c_str(),"&lt;bad&gt;")&&std::strstr(html.c_str(),"adsbSourceDiagnosis"));
}
'''
with tempfile.TemporaryDirectory()as tmp:
 p=Path(tmp);(p/'test.cpp').write_text(code)
 h=(root/'tools/test_support/Arduino.h').read_text().replace('  const char *c_str()', '  String(double n,int places){char out[80];std::snprintf(out,sizeof(out),"%.*f",places,n);value_=out;}\n  const char *c_str()')
 (p/'Arduino.h').write_text('#include <cstdio>\n'+h)
 subprocess.run(['c++','-std=c++11','-Wall','-Wextra','-fsanitize=address,undefined','-I'+str(p),'-I'+str(root/'include'),'-I'+str(root/'.pio/libdeps/adafruit_matrixportal_esp32s3/ArduinoJson/src'),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 result=subprocess.check_output([str(p/'test')],text=True).splitlines()
 rows=json.loads(result[0]);assert len(rows)==3
 assert rows[0]['accepted']and rows[0]['http_status']==200
 assert rows[0]['last_error']['text']=='<bad>"'+chr(92)+' 'and rows[0]['last_error']['http_status']==-11
 assert rows[0]['last_error']['age_seconds']==10 and rows[0]['last_success_age_seconds']==5
 assert rows[0]['last_error']['latitude']==50.026706 and rows[0]['latitude']==51.1225
 assert rows[1]['last_error']is None and rows[1]['last_attempt_age_seconds']is None and not rows[1]['configured']
 assert all(x in "\n".join(result[1:])for x in ['bis zum Neustart','Source 1','Source 2','Source 3'])
 pacing=json.loads(next(line[7:]for line in result if line.startswith('PACING ')))
 assert pacing['peer_count']==4 and pacing['slot']==3 and pacing['interval_ms']==8000
 assert pacing['state']=='rate_limit'and pacing['pause_ms']==30000 and pacing['coordination_stack_free_bytes']==3072
assert 'appendAdsbSourceDiagnosticsHtml(html);'in s and 'appendAdsbSourceDiagnosticsJson(json);'in s
print('ADS-B sources: real failover selection, both local slots, raw coverage/filter independence, empty preferred/scoped/fallback feeds, cancellation, retained errors, transport recovery, bounds/wrap and escaped HTML/JSON passed')
