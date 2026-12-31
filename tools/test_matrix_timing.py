#!/usr/bin/env python3
"""Exercise the ISR collector, cycle wrap, coherent snapshots, JSON units and pinned hooks."""
from pathlib import Path
import subprocess,tempfile,importlib.util,hashlib,json
root=Path(__file__).resolve().parents[1]
code=r'''
#define FW_TIMING_TESTING
#define FW_TIMING_IMPLEMENTATION
#include "FlightWallTiming.h"
#include <assert.h>
#include <stdio.h>
uint32_t fwTimingTestCycles;
int main(void){
 FwTimingSnapshot out;
 for(unsigned p=0;p<4;++p){
  uint32_t entry=p==3?0xffffff9bU:10000+p*2000;fwTimingTestCycles=entry+12;
  _PM_timingBegin(1,p,entry,entry+2,entry+5,75,700,488);
  const uint32_t points[]={40,60,65,70,75,80,95,120,124,140};
  for(unsigned i=0;i<FW_TIMING_POINTS;++i){fwTimingTestCycles=entry+points[i];_PM_timingMark(i);}
  fwTimingTestCycles=entry+140;_PM_timingFinish(702,710);
  _PM_timingBegin(0,0,entry+1000,0,0,0,0,0);assert(_PM_timingSnapshot(&out));
  assert(out.plane[p][FW_IRQ_INTERVAL].count==1&&out.plane[p][FW_IRQ_INTERVAL].min==1000);
  assert(out.plane[p][FW_OE_WINDOW].total==935&&out.plane[p][FW_HANDLER].total==140);
  assert(out.plane[p][FW_TIMER_STOP].total==3&&out.plane[p][FW_TIMER_START].total==20);
  assert(out.plane[p][FW_PRE_START_BLANK].total==35&&out.plane[p][FW_DMA_PREPARE].total==25);
  assert(out.plane[p][FW_GDMA_START].total==5&&out.plane[p][FW_DMA_OBSERVED].total==25);
  assert(out.plane[p][FW_BASE_BEFORE].total==700&&out.plane[p][FW_BASE_AFTER].total==702);
  assert(out.plane[p][FW_STOPPED_COUNTER].total==75&&out.plane[p][FW_REQUESTED_PERIOD].total==(700U<<p));
 }
 assert(out.samples==4);fwTimingSequence|=1;assert(!_PM_timingSnapshot(&out));fwTimingSequence++;
 fwTimingTestCycles=10;_PM_timingBegin(1,0,10,11,12,0,700,488);_PM_timingFinish(700,710);
 _PM_timingBegin(0,0,240000100U,0,0,0,0,0);assert(_PM_timingSnapshot(&out)&&out.dropped==1&&out.samples==4);
 assert(!_PM_timingSnapshot(0));puts("ISR collector: all planes/metrics, 32-bit cycle wrap, odd-sequence retry and paused samples passed");
}
'''
with tempfile.TemporaryDirectory()as d:
 p=Path(d);(p/'test.c').write_text(code)
 subprocess.run(['cc','-std=c11','-fsanitize=address,undefined','-I'+str(root/'include'),str(p/'test.c'),'-o',str(p/'test')],check=True);subprocess.run([str(p/'test')],check=True)
 # Compile the actual JSON serializer with the established host Arduino String.
 h=(root/'tools/test_support/Arduino.h').read_text().replace('  const char *c_str()', '  String(double n,int places){char out[64];std::snprintf(out,sizeof(out),"%.*f",places,n);value_=out;}\n  bool reserve(unsigned int n){value_.reserve(n);return true;}\n  const char *c_str()')
 (p/'Arduino.h').write_text('#include <cstdio>\n'+h)
 helper=(root/'include/MatrixTimingDiagnostics.hpp').read_text();funcs=helper[helper.index('static const char*const matrixTimingNames'):helper.index('static const char matrixTimingPage')]
 cpp='#include <Arduino.h>\n#include "FlightWallTiming.h"\n#include <iostream>\nusing PsramBuffer=String;\n'+funcs+r'''
int main(){FwTimingSnapshot s{};s.samples=4;for(unsigned p=0;p<4;++p)for(unsigned m=0;m<FW_TIMING_METRICS;++m){auto&v=s.plane[p][m];v.count=2;v.min=240;v.max=480;v.total=720;}PsramBuffer j;appendMatrixTimingJson(j,s,240,99,14);std::cout<<j.c_str();}
'''
 (p/'json.cpp').write_text(cpp);subprocess.run(['c++','-std=c++11','-DFW_TIMING_TESTING=1','-I'+str(p),'-I'+str(root/'include'),str(p/'json.cpp'),'-o',str(p/'json')],check=True)
 j=json.loads(subprocess.check_output([str(p/'json')],text=True));assert j['sample_stride_interrupts']==127 and len(j['planes'])==4
 # Exercise optional fast-timer metadata through the actual serializer.
 (p/'fast-json.cpp').write_text(cpp.replace('int main(){','extern "C" void fwFastTimerSnapshot(uint32_t* starts,uint32_t* overruns){*starts=1234;*overruns=5;}\nint main(){'))
 subprocess.run(['c++','-std=c++11','-DFW_TIMING_TESTING=1','-DFLIGHTWALL_S3_FAST_TIMER=1','-I'+str(p),'-I'+str(root/'include'),str(p/'fast-json.cpp'),'-o',str(p/'fast-json')],check=True)
 fast=json.loads(subprocess.check_output([str(p/'fast-json')],text=True));assert fast['callback_guard_us']==18 and fast['timer_starts']==1234 and fast['alarms_due_before_callback_return']==5 and fast['timer_path']=='esp32s3_ll_reset_rearm'
 subprocess.run(['c++','-std=c++11','-DFW_TIMING_TESTING=1','-DFLIGHTWALL_S3_FAST_TIMER=1','-DFLIGHTWALL_S3_PREPARE_BEFORE_TIMER=1','-I'+str(p),'-I'+str(root/'include'),str(p/'fast-json.cpp'),'-o',str(p/'prepare-json')],check=True)
 prepare=json.loads(subprocess.check_output([str(p/'prepare-json')],text=True));assert prepare['dma_preparation_before_timer'] and prepare['callback_guard_us']==18 and not 'dma_preparation_before_timer' in fast
 subprocess.run(['c++','-std=c++11','-DFW_TIMING_TESTING=1','-DFLIGHTWALL_S3_FAST_TIMER=1','-DFLIGHTWALL_S3_PREPARE_BEFORE_TIMER=1','-DFLIGHTWALL_S3_TIMER_16US=1','-I'+str(p),'-I'+str(root/'include'),str(p/'fast-json.cpp'),'-o',str(p/'prepare16-json')],check=True)
 prepare16=json.loads(subprocess.check_output([str(p/'prepare16-json')],text=True));assert prepare16['callback_guard_us']==16 and prepare16['dma_preparation_before_timer']
 subprocess.run(['c++','-std=c++11','-DFW_TIMING_TESTING=1','-DFLIGHTWALL_S3_FAST_TIMER=1','-DFLIGHTWALL_S3_PREPARE_BEFORE_TIMER=1','-DFLIGHTWALL_S3_TIMER_15US=1','-I'+str(p),'-I'+str(root/'include'),str(p/'fast-json.cpp'),'-o',str(p/'prepare15-json')],check=True)
 prepare15=json.loads(subprocess.check_output([str(p/'prepare15-json')],text=True));assert prepare15['callback_guard_us']==15 and prepare15['dma_preparation_before_timer']
 subprocess.run(['c++','-std=c++11','-DFW_TIMING_TESTING=1','-DFLIGHTWALL_S3_FAST_TIMER=1','-DFLIGHTWALL_S3_PREPARE_BEFORE_TIMER=1','-DFLIGHTWALL_S3_TIMER_14US=1','-I'+str(p),'-I'+str(root/'include'),str(p/'fast-json.cpp'),'-o',str(p/'prepare14-json')],check=True)
 prepare14=json.loads(subprocess.check_output([str(p/'prepare14-json')],text=True));assert prepare14['callback_guard_us']==14 and prepare14['dma_preparation_before_timer']
 subprocess.run(['c++','-std=c++11','-DFW_TIMING_TESTING=1','-DFLIGHTWALL_S3_FAST_TIMER=1','-DFLIGHTWALL_S3_PREPARE_BEFORE_TIMER=1','-DFLIGHTWALL_S3_TIMER_13US=1','-I'+str(p),'-I'+str(root/'include'),str(p/'fast-json.cpp'),'-o',str(p/'prepare13-json')],check=True)
 prepare13=json.loads(subprocess.check_output([str(p/'prepare13-json')],text=True));assert prepare13['callback_guard_us']==13 and prepare13['dma_preparation_before_timer']
 (p/'small-json.cpp').write_text((p/'fast-json.cpp').read_text().replace('appendMatrixTimingJson(j,s,240,99,14);','appendMatrixTimingJson(j,s,240,246,14,32);'))
 subprocess.run(['c++','-std=c++11','-DFW_TIMING_TESTING=1','-DFLIGHTWALL_S3_FAST_TIMER=1','-DFLIGHTWALL_S3_PREPARE_BEFORE_TIMER=1','-DFLIGHTWALL_S3_TIMER_13US=1','-I'+str(p),'-I'+str(root/'include'),str(p/'small-json.cpp'),'-o',str(p/'small-json')],check=True)
 small=json.loads(subprocess.check_output([str(p/'small-json')],text=True));assert small['matrix_height']==32 and small['row_pairs']==16 and small['callback_guard_us']==13
 assert prepare13['matrix_height']==64 and prepare13['row_pairs']==32







 for row in j['planes']:
  assert len(row['metrics'])==19
  assert row['metrics']['timer_start_call']['mean_us']==1.5
  assert row['metrics']['bit_zero_before']['mean_us']==9
  assert row['metrics']['sample_setup_work']['mean_us']==1.5
 page=helper.split('R"TIMING(')[1].split(')TIMING"')[0];assert 'innerHTML'not in page and 'textContent'in page
# Every 127th interrupt covers all 128 row/plane positions rather than one plane.
assert len({(i*127)%128 for i in range(128)})==128
spec=importlib.util.spec_from_file_location('prepare',root/'tools/prepare_protomatter_timing.py');mod=importlib.util.module_from_spec(spec);spec.loader.exec_module(mod)
base=root/'.pio/libdeps/flightwall_128x64_four_bitplane_test/Adafruit Protomatter/src'
for name,fn in [('core.c',mod.instrument_core),('arch/esp32-s3.h',mod.instrument_s3)]:
 raw=mod.pinned_source(root,name).encode();assert hashlib.sha256(raw).hexdigest()==mod.BASE[name];patched=fn(raw.decode())
 for retained in ('#define _PM_MAX_REFRESH_HZ 250','#define _PM_ROW_DELAY 8','core->bitZeroPeriod = ((core->bitZeroPeriod * 7) + elapsed + 4) / 8;','_PM_timerStart(core, core->bitZeroPeriod << prevPlane);','#define LCD_CLK_PRESCALE 9','while (LCD_CAM.lcd_user.lcd_start) {'):
  if retained in raw.decode():assert retained in patched
 assert patched.count('esp_rom_delay_us(1)')==raw.decode().count('esp_rom_delay_us(1)')
print('JSON units, safe display, unbiased sampling and unchanged timing formula/guards passed')
main=(root/'src/main.cpp').read_text()
serial=next(x for x in main.splitlines()if 'Serial.printf("Matrix timing P'in x)
ending=serial.split('counter=%.3fus',1)[1]
assert [ord(c)for c in ending[:4]]==[92,114,92,110], 'Serial output must use C CRLF escapes'
