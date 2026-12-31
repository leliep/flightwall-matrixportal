#!/usr/bin/env python3
"""Exercise the actual generated fast timer sequence and preserve DMA timing."""
from pathlib import Path
import importlib.util,subprocess,tempfile
r=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('fast',r/'tools/prepare_protomatter_fast_timer.py');m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
b=r/'.pio/libdeps/flightwall_128x64_four_bitplane_test/Adafruit Protomatter/src'
s=m.common(m.timing.pinned_source(r,'arch/esp32-common.h'))
a=s.index('IRAM_ATTR inline void _PM_timerStart');z=s.index('// Initialize, but do not start, timer.',a);functions=s[a:z].replace('IRAM_ATTR inline void','IRAM_ATTR static inline void')
code=r'''
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#define IRAM_ATTR
#define TIMER_0 0
#define portENTER_CRITICAL_SAFE(p) event(1)
#define portEXIT_CRITICAL_SAFE(p) event(9)
static int TIMERG0,fwTimerMux,trace[32],n;
static bool _PM_esp32timerRunning;
static uint32_t fwTimerStarts,counter,alarm;
typedef struct{void* timer;}Protomatter_core;
static void event(int x){trace[n++]=x;}
static void timer_ll_set_counter_enable(int*h,int t,bool on){event(on?8:2);}
static void timer_ll_set_alarm_enable(int*h,int t,bool on){event(on?7:3);}
static void timer_ll_clear_intr_status(int*h,int t){event(4);}
static void timer_ll_set_counter_value(int*h,int t,uint64_t v){event(5);counter=v;}
static void timer_ll_set_alarm_value(int*h,int t,uint64_t v){event(6);alarm=v;}
static uint32_t _PM_timerGetCount(Protomatter_core*c){return 278;}
'''+functions+r'''
int main(void){
 Protomatter_core c={0};const int expected[]={1,2,3,4,5,6,7,8,9};
 for(unsigned p=0;p<4;++p){n=0;counter=12345;_PM_timerStart(&c,720U<<p);assert(n==9);for(int i=0;i<n;++i)assert(trace[i]==expected[i]);assert(counter==0&&alarm==(720U<<p)&&_PM_esp32timerRunning);}
 assert(fwTimerStarts==4);n=0;assert(_PM_timerStop(&c)==278&&!_PM_esp32timerRunning);assert(n==4&&trace[0]==1&&trace[1]==2&&trace[2]==3&&trace[3]==9);
 n=0;_PM_timerStart(&c,0);assert(alarm==1);return 0;
}
'''
with tempfile.TemporaryDirectory()as d:
 p=Path(d);(p/'test.c').write_text(code);subprocess.run(['cc','-std=c11','-fsanitize=address,undefined',str(p/'test.c'),'-o',str(p/'test')],check=True);subprocess.run([str(p/'test')],check=True)
original=m.timing.pinned_source(r,'arch/esp32-s3.h');patched=m.s3(original)
assert patched.replace('fwFastTimerRead()','(uint32_t)timerRead((hw_timer_t*)core->timer)')==m.timing.instrument_s3(original)
core=m.core(m.timing.pinned_source(r,'core.c'));assert core.count('if(core->bitZeroPeriod<FW_TIMER_CALLBACK_GUARD_TICKS)')==2
for x in ('#define LCD_CLK_PRESCALE 9','esp_rom_delay_us(1);','while (LCD_CAM.lcd_user.lcd_start) {'):
 assert original.count(x)==patched.count(x)
assert 'timerAlarmWrite((hw_timer_t*)core->timer,1000,true)'in s
assert 'timer_ll_get_intr_status'in s and '++fwTimerOverruns'in s
print('Fast timer: pause/clear/reset/rearm/start ordering, stop/resume, four PWM weights and unchanged LCD/DMA guards passed')
