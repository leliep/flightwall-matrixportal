#!/usr/bin/env python3
"""Exercise the real panic capture, boot persistence and JSON with simulated hardware/NVS.
No device is crashed. Also validate corruption, incomplete writes and bounded walks.
"""
from pathlib import Path
import subprocess, tempfile
root=Path(__file__).resolve().parents[1]
source=(root/'src/CrashDiagnostics.cpp').read_text()
source='\n'.join(line for line in source.splitlines() if not line.startswith('#include'))
main=(root/'src/main.cpp').read_text()
a=main.index('    webServer.on("/diagnostics/crash.json", HTTP_GET, []() {')
a=main.index('{',a)+1;b=main.index('    });',a)
endpoint=main[a:b]
assert endpoint.index('otaAuthenticated()')<endpoint.index('CrashDiagnostics::json(true)')
code=r'''
#include "CrashDiagnostics.hpp"
#include <cassert>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <vector>
#include <string>
#include <limits>
#define IRAM_ATTR
#define RTC_NOINIT_ATTR
void* allocateTemporaryPsram(size_t n){return std::malloc(n);}
void* resizeTemporaryPsram(void*p,size_t n){return std::realloc(p,n);}
void freeTemporaryPsram(void*p){std::free(p);}
constexpr uintptr_t SOC_DRAM_LOW=0x100000000ULL,SOC_DRAM_HIGH=UINTPTR_MAX;
bool esp_ptr_executable(void*p){const uintptr_t a=reinterpret_cast<uintptr_t>(p);return a>=0x40000000&&a<0x44000000;}
uint32_t esp_cpu_process_stack_pc(uint32_t pc){return ((pc&0x80000000)?(pc&0x3fffffff)|0x40000000:pc)-3;}
enum esp_reset_reason_t{ESP_RST_UNKNOWN,ESP_RST_POWERON,ESP_RST_EXT,ESP_RST_SW,ESP_RST_PANIC,ESP_RST_INT_WDT,ESP_RST_TASK_WDT,ESP_RST_WDT,ESP_RST_DEEPSLEEP,ESP_RST_BROWNOUT};
esp_reset_reason_t reset=ESP_RST_POWERON;esp_reset_reason_t esp_reset_reason(){return reset;}
enum panic_exception_t{PANIC_EXCEPTION_DEBUG,PANIC_EXCEPTION_IWDT,PANIC_EXCEPTION_TWDT,PANIC_EXCEPTION_ABORT,PANIC_EXCEPTION_FAULT};
struct XtExcFrame{uint32_t pc,ps,a0,a1,exccause,excvaddr;};
struct panic_info_t{int core;panic_exception_t exception;const void* frame;};
bool g_panic_abort=false;
struct App{uint8_t app_elf_sha256[32]{};}app;
const App*esp_ota_get_app_description(){return &app;}
std::vector<uint8_t>blob;bool failWrite=false,failRead=false;int writes=0,realPanics=0;
struct Preferences{
 bool begin(const char*name,bool){assert(std::strcmp(name,"fwcrash")==0);return true;}
 size_t getBytesLength(const char*){return blob.size();}
 size_t getBytes(const char*,void*out,size_t n){if(failRead||n!=blob.size())return 0;std::memcpy(out,blob.data(),n);return n;}
 size_t putBytes(const char*,const void*in,size_t n){++writes;if(failWrite)return 0;blob.assign((const uint8_t*)in,(const uint8_t*)in+n);return n;}
 void end(){}
};
extern "C" void __real_esp_panic_handler(panic_info_t*){++realPanics;}
'''+source+r'''
bool authorized=false;int headers=0,responses=0;
bool otaAuthenticated(){return authorized;}
struct Web{void sendHeader(const char*,const char*){++headers;}}webServer;
void sendPsramResponse(const char*,const PsramBuffer&body){assert(!body.failed());++responses;}
void endpoint(){
'''+endpoint+r'''
}
int main(){
 using namespace CrashDiagnostics;
 static_assert(sizeof(Record)<=512,"bounded record");
 initialize("test.102","matrix");assert(!available()&&!durable()&&writes==0);
 endpoint();assert(headers==0&&responses==0);authorized=true;endpoint();assert(headers==2&&responses==1);
 JsonDocument doc;auto decode=[&](bool details){auto text=json(details);assert(!text.failed());assert(!deserializeJson(doc,text.c_str()));};
 decode(true);assert(doc["available"]==false);
 Snapshot s{};s.uptimeMs=123400;s.epoch=1796920000;s.freeInternal=150000;s.freePsram=1800000;s.displayStack=6000;sample(s);
 XtExcFrame frame{0x42001000,0x60020,0x82002003,0,28,0x00000008};panic_info_t info{1,PANIC_EXCEPTION_FAULT,&frame};
 __wrap_esp_panic_handler(&info);assert(realPanics==1&&valid(pending)&&pending.traceCount==1&&pending.traceIncomplete);
 // No NVS writes during panic. Firmware belongs to the failing image, not the next one.
 assert(writes==0&&pending.snapshot.uptimeMs==123400);
 // Re-entrant panic handling preserves the first completed capture.
 const auto firstChecksum=pending.checksum;frame.pc=0x42009999;capture(&info);
 assert(valid(pending)&&pending.checksum==firstChecksum&&pending.pc==0x42001000);frame.pc=0x42001000;
 reset=ESP_RST_PANIC;initialize("new.103","headless");
 assert(available()&&durable()&&pending.magic==0&&writes==1&&latest().snapshot.uptimeMs==123400);
 decode(true);assert(doc["firmware"]=="test.102"&&doc["variant"]=="matrix"&&doc["reason"]=="LoadProhibited");
 assert(doc["pc"]=="0x42001000"&&doc["excvaddr"]=="0x00000008"&&doc["backtrace"].size()==1);
 decode(false);assert(doc["backtrace"].isNull()&&doc["last_sample"].isNull());
 const auto original=blob;reset=ESP_RST_SW;initialize("new.104","headless");assert(blob==original&&writes==1&&available());
 reset=ESP_RST_POWERON;initialize("new.105","headless");assert(blob==original&&writes==1&&available());
 // Failed atomic writes retain the old durable blob AND the newer pending RTC crash.
 reset=ESP_RST_PANIC;g_panic_abort=true;__wrap_esp_panic_handler(&info);failWrite=true;
 initialize("new.106","matrix");assert(available()&&!durable()&&valid(pending)&&blob==original);
 decode(true);assert(doc["reason"]=="Abort/assertion"&&doc["storage_error"]==true);
 failWrite=false;reset=ESP_RST_SW;initialize("new.107","matrix");assert(durable()&&pending.magic==0&&blob!=original);
 // Read-back failure also retains the pending capture for the next boot.
 capture(&info);failRead=true;initialize("read.failed","matrix");assert(available()&&!durable()&&valid(pending));
 failRead=false;initialize("read.retried","matrix");assert(durable()&&pending.magic==0);
 // Unsupported/corrupt records are rejected; normal boots do not invent a crash.
 blob[40]^=1;initialize("new.108","matrix");assert(!available());decode(false);assert(doc["storage_error"]==true);
 pending.magic=Writing;initialize("new.108","matrix");assert(!available()&&pending.magic==0);
 // Invalid exception frame remains a valid partial panic record.
 g_panic_abort=false;info.frame=nullptr;capture(&info);assert(valid(pending)&&!pending.registersValid&&!pending.traceCount);
 reset=ESP_RST_PANIC;initialize("new.109","matrix");assert(available()&&durable()&&!latest().registersValid);
 // Reset without a captured frame is explicit, never a fake register/backtrace report.
 pending.magic=0;reset=ESP_RST_TASK_WDT;initialize("new.110","matrix");assert(latest().kind==2&&!latest().registersValid);
 // An interrupted live sample cannot be mistaken for a coherent snapshot.
 live.sequence=3;capture(&info);assert(valid(pending)&&!pending.snapshotValid);
 reset=ESP_RST_SW;initialize("new.111","matrix");
 // Checksum catches every single byte corruption, and torn commit is rejected.
 Record record{};begin(record);record.kind=1;seal(record);assert(valid(record));
 for(size_t n=0;n<sizeof(record);++n){Record copy=record;reinterpret_cast<uint8_t*>(&copy)[n]^=1;assert(!valid(copy));}
 record.magic=Writing;assert(!valid(record));
 // Bounded backtrace: complete, corrupt, cyclic, and maximum depth cases.
 for(int mode=0;mode<4;++mode){
  begin(record);record.sp=0x1000;record.traceCount=1;
  int calls=0;
  walk(record,0x42000003,[&](uint32_t sp,uint32_t next,uint32_t&pc,uint32_t&nextSp,uint32_t&following){
   ++calls;pc=next-3;nextSp=mode==2?sp:sp+16;following=mode==0?0:next+16;return mode!=1;
  });
  assert(calls<=15);
  if(mode==0)assert(record.traceCount==2&&!record.traceIncomplete);
  if(mode==1||mode==2)assert(record.traceCount==1&&record.traceIncomplete);
  if(mode==3)assert(record.traceCount==16&&record.traceIncomplete);
 }
 // Power loss before promotion cannot make arbitrary RTC content a new report.
 capture(&info);reset=ESP_RST_POWERON;const auto durableBefore=blob;initialize("new.112","matrix");assert(blob==durableBefore&&pending.magic==0);
}
'''
with tempfile.TemporaryDirectory(prefix='flightwall-crash-') as folder:
 p=Path(folder);(p/'test.cpp').write_text(code)
 subprocess.run(['c++','-std=c++11','-Wall','-Wextra','-fsanitize=address,undefined',
 '-DARDUINOJSON_ENABLE_ARDUINO_STRING=0','-DARDUINOJSON_ENABLE_ARDUINO_STREAM=0','-DARDUINOJSON_ENABLE_ARDUINO_PRINT=0',
 '-I'+str(root/'tools/test_support'),'-I'+str(root/'include'),'-I'+str(root/'.pio/libdeps/adafruit_matrixportal_esp32s3/ArduinoJson/src'),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
print('Crash diagnostics: actual capture/boot/NVS/JSON, original handler, ELF identity, restart/OTA/power retention, atomic failure recovery, checksum/torn records, partial frames, live snapshot and bounded/cyclic backtrace passed')
