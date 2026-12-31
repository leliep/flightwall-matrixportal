#!/usr/bin/env python3
"""Run the generated scan/prepare/launch code against an observable LCD model."""
from pathlib import Path
import importlib.util,subprocess,tempfile,argparse
parser=argparse.ArgumentParser();parser.add_argument("--guard-us",type=int,choices=[18,16,15,14,13],default=18);parser.add_argument("--height",type=int,choices=[32,64],default=64);args=parser.parse_args();guard=args.guard_us;height=args.height
root=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('prepare_dma',root/'tools/prepare_protomatter_dma_prepare.py');m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
base=root/'.pio/libdeps/flightwall_128x64_four_bitplane_test/Adafruit Protomatter/src'
rawCore=m.fast.timing.pinned_source(root,'core.c');rawS3=m.fast.timing.pinned_source(root,'arch/esp32-s3.h');core=m.instrument_core(rawCore,small=height==32);s3=m.instrument_s3(rawS3)
a=core.index('IRAM_ATTR void _PM_row_handler(');handler=core[a:core.index('\n#if !defined _PM_CUSTOM_BLAST',a)]
a=s3.index('IRAM_ATTR static void _PM_prepare_byte(');functions=s3[a:s3.index('static void _PM_timerInit(',a)]
code=r'''
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <vector>
#include "FlightWallTiming.h"
#define IRAM_ATTR
#define _PM_chunkSize 1
#define _PM_ROW_DELAY 8
#define PROTOMATTER_ROW_ADDRESS_ABC 1
#define LCD_CLK_PRESCALE 9
constexpr unsigned TestRows=FW_TEST_HEIGHT/2;
struct Protomatter_core {
 uint32_t chainBits=128,bitZeroPeriod=FW_TIMER_CALLBACK_GUARD_TICKS,minPeriod=488;
 uint8_t plane=3,row=TestRows-1,prevRow=TestRows-2,numPlanes=4,numRowPairs=TestRows,numAddressLines=(TestRows==16?4:5);
 int rowAddressMode=0,oe=1,latch=2,addr[5]={3,4,5,6,7};
 bool doubleBuffer=true,swapBuffers=true;uint8_t activeBuffer=0;
 uint32_t bytesPerElement=1,bufferSize=128*4*TestRows,frameCount=0;uint8_t*screenData;
};
static bool timerRunning=false,oeEnabled=false,prepared=false,completed=false;
static uint32_t cycle=0,timerZero=0,period=0,dmaSetupTime=100;
static uint8_t*expectedData=nullptr;
static std::vector<int> events;
struct StartRegister {
 uint32_t value=0;
 StartRegister&operator=(uint32_t x){
  assert(x==1&&timerRunning&&oeEnabled&&prepared&&!completed);
  value=x;events.push_back(4);return *this;
 }
 operator uint32_t(){if(value){value=0;completed=true;cycle+=8;events.push_back(5);}return 0;}
};
static struct{struct{uint32_t lcd_dout_cyclelen,lcd_dout,lcd_update;StartRegister lcd_start;}lcd_user;struct{uint32_t lcd_afifo_reset;}lcd_misc;} LCD_CAM;
static struct{struct{uint32_t size,length;}dw0;uint8_t*buffer;}desc;
static int dma_chan;
uint32_t fwTimingTestCycles;
volatile uint8_t _PM_timingActive=0,_PM_timingPending=0;
volatile uint32_t _PM_timingCountdown=100000;
void _PM_timingBegin(uint8_t,uint8_t,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t){}
void _PM_timingMark(uint8_t){}
void _PM_timingFinish(uint32_t,uint32_t){}
static uint32_t fwFastTimerRead(){assert(timerRunning);return (cycle-timerZero)*40;}
static void gdma_start(int,intptr_t ptr){
 assert(!timerRunning&&!oeEnabled&&!LCD_CAM.lcd_user.lcd_start.value);
 assert(ptr==(intptr_t)&desc&&desc.buffer==expectedData&&desc.dw0.size==128&&desc.dw0.length==128);
 assert(LCD_CAM.lcd_misc.lcd_afifo_reset==1&&LCD_CAM.lcd_user.lcd_dout_cyclelen==128);
 prepared=true;events.push_back(1);
}
static void esp_rom_delay_us(unsigned us){assert(us==1);++cycle;
 if(!timerRunning){assert(prepared);events.push_back(2);}else{assert(completed);events.push_back(6);}}
static void _PM_delayMicroseconds(unsigned us){assert(us==1||us==8);cycle+=us;}
static void _PM_setReg(int reg){if(reg==1)oeEnabled=false;}
static void _PM_clearReg(int reg){if(reg==1){assert(timerRunning&&prepared);oeEnabled=true;events.push_back(3);}}
static uint32_t _PM_timerGetCount(Protomatter_core*c){return dmaSetupTime+c->chainBits*40*9/160-10;}
static uint32_t _PM_timerStop(Protomatter_core*c){timerRunning=false;return _PM_timerGetCount(c);}
static void _PM_timerStart(Protomatter_core*,uint32_t value){
 assert(prepared&&!oeEnabled);timerRunning=true;timerZero=cycle;period=value;events.push_back(7);}
static void _PM_shiftRow(Protomatter_core*,bool){}
static void blast_word(Protomatter_core*,uint16_t*){assert(false);}
static void blast_long(Protomatter_core*,uint32_t*){assert(false);}
'''+functions+handler+r'''
int main(){
 std::vector<uint8_t> pixels(2*128*4*TestRows);Protomatter_core c;c.screenData=pixels.data();
 const std::vector<int> expectedEvents={1,2,7,3,4,5,6};
 for(unsigned step=0;step<2*TestRows*4+4;++step){
  const unsigned displayed=c.plane,next=(displayed+1)%4,nextRow=(c.row+(next==0))%TestRows;
  const unsigned active=c.activeBuffer ^ ((next==0&&nextRow==0&&c.swapBuffers)?1:0);
  expectedData=c.screenData+active*c.bufferSize+128*(4*nextRow+next);
  prepared=completed=false;events.clear();_PM_row_handler(&c);
  assert(c.plane==next&&c.row==nextRow&&c.activeBuffer==active);
  assert(desc.buffer==expectedData&&period==(FW_TIMER_CALLBACK_GUARD_TICKS<<displayed));
  if(events!=expectedEvents){for(int e:events)std::fprintf(stderr,"%d ",e);std::fprintf(stderr,"step %u\n",step);}
  assert(events==expectedEvents&&completed&&LCD_CAM.lcd_user.lcd_start.value==0);
  assert(c.bitZeroPeriod==FW_TIMER_CALLBACK_GUARD_TICKS&&timerRunning&&oeEnabled);
  if(step==TestRows*4+2)c.swapBuffers=true;
 }
 assert(c.frameCount==3&&c.activeBuffer==0&&!c.swapBuffers);
 return 0;
}
'''
with tempfile.TemporaryDirectory()as d:
 p=Path(d);(p/'scan.cpp').write_text(code)
 subprocess.run(['c++','-std=c++11','-fsanitize=address,undefined',f'-DFW_TEST_HEIGHT={height}','-DARDUINO=10819','-DFW_TIMING_TESTING=1','-DFLIGHTWALL_S3_FAST_TIMER=1','-DFLIGHTWALL_S3_PREPARE_BEFORE_TIMER=1',*([f'-DFLIGHTWALL_S3_TIMER_{guard}US=1']if guard!=18 else []),'-I'+str(root/'include'),str(p/'scan.cpp'),'-o',str(p/'scan')],check=True)
 subprocess.run([str(p/'scan')],check=True)
# The original initialization/stop/resume paths are retained verbatim.
for name,begin,end,raw,patched in [('resume','void _PM_resume(', '// Free memory associated',rawCore,core),('stop','void _PM_stop(', '// Reset plane/row counters',rawCore,core)]:
 a=raw.index(begin);b=raw.find(end,a)
 if b<0:b=raw.index('void _PM_resume(',a)
 chunk=raw[a:b];assert chunk in patched,name
baseline=m.fast.s3(rawS3)
assert s3[s3.index('static void _PM_timerInit('):]==baseline[baseline.index('static void _PM_timerInit('):]
for value in ['#define LCD_CLK_PRESCALE 9','esp_rom_delay_us(1);','while (LCD_CAM.lcd_user.lcd_start) {']:
 assert s3.count(value)==rawS3.count(value),value
assert 'gdma_start(dma_chan, (intptr_t)&desc);'in s3
# The timer sequence itself is executed by test_fast_matrix_timer.py; no
# previously built private experiment is required by these CI tests.
cap=350 if height==32 else 250
assert f'#define _PM_MAX_REFRESH_HZ {cap}'in core
assert max(((40000000//cap)//(height//2))//15,488)==488
print(str(height)+' rows / '+str(guard)+' us DMA preparation: actual scan code passed two full frames plus wrap, all rows, two buffer swaps, prepare-before-timer, launch-after-OE, complete-before-next-latch, PWM weights and retained guards')
