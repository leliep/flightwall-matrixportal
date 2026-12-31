"""Scoped ESP-IDF 4.4/S3 timer experiment; pinned LCD and DMA remain unchanged."""
from pathlib import Path
import hashlib, importlib.util
spec=importlib.util.spec_from_file_location('timing_patch',Path(__file__).with_name('prepare_protomatter_timing.py') if '__file__' in globals() else Path('tools/prepare_protomatter_timing.py').resolve())
timing=importlib.util.module_from_spec(spec);spec.loader.exec_module(timing)
COMMON_SHA='d8875a22af3a561afbac92498b576e74bfdd8d24045e03b6196180cdfbeacc95'
def once(s,old,new):
 assert s.count(old)==1,old[:120]
 return s.replace(old,new,1)
def common(s):
 s,tail=s.split('#elif defined(CIRCUITPY)',1)
 s=once(s,'extern void _PM_row_handler(Protomatter_core* core); // In core.c','''// Dedicated timer0, group0: Arduino owns allocation/ISR registration only.
// Never dereference Arduino's opaque timer handle. Runtime LL operations share
// our own mux; no SDK calls are made while it is held (SDK ISR has its own mux).
#include "hal/timer_ll.h"
#include "soc/timer_group_struct.h"
#if !defined(CONFIG_IDF_TARGET_ESP32S3) || ESP_IDF_VERSION != ESP_IDF_VERSION_VAL(4,4,7)
#error Fast timer requires the verified ESP32-S3 / IDF 4.4.7 implementation
#endif
static portMUX_TYPE fwTimerMux = portMUX_INITIALIZER_UNLOCKED;
static volatile uint32_t fwTimerStarts=0,fwTimerOverruns=0;
static inline __attribute__((always_inline)) uint32_t fwFastTimerRead(void) {
 uint64_t value;timer_ll_get_counter_value(&TIMERG0,TIMER_0,&value);return (uint32_t)value;
}
void fwFastTimerSnapshot(uint32_t* starts,uint32_t* overruns) {
 portENTER_CRITICAL_SAFE(&fwTimerMux);
 *starts=fwTimerStarts;*overruns=fwTimerOverruns;
 portEXIT_CRITICAL_SAFE(&fwTimerMux);
}
extern void _PM_row_handler(Protomatter_core* core); // In core.c''')
 s=once(s,'    _PM_row_handler(_PM_protoPtr); // In core.c','    _PM_row_handler(_PM_protoPtr); // In core.c\n    uint32_t pending;timer_ll_get_intr_status(&TIMERG0,&pending);\n    if(pending & timer_ll_get_intr_mask_bit(&TIMERG0,TIMER_0))++fwTimerOverruns;')
 a=s.index('  hw_timer_t* timer = (hw_timer_t*)core->timer;',s.index('IRAM_ATTR inline void _PM_timerStart'))
 b=s.index('\n}',a)
 s=s[:a]+'''  (void)core;
  portENTER_CRITICAL_SAFE(&fwTimerMux);
  timer_ll_set_counter_enable(&TIMERG0,TIMER_0,false);
  timer_ll_set_alarm_enable(&TIMERG0,TIMER_0,false);
  timer_ll_clear_intr_status(&TIMERG0,TIMER_0);
  timer_ll_set_counter_value(&TIMERG0,TIMER_0,0);
  timer_ll_set_alarm_value(&TIMERG0,TIMER_0,period ? period : 1);
  _PM_esp32timerRunning=true;
  ++fwTimerStarts;
  timer_ll_set_alarm_enable(&TIMERG0,TIMER_0,true);
  timer_ll_set_counter_enable(&TIMERG0,TIMER_0,true);
  portEXIT_CRITICAL_SAFE(&fwTimerMux);'''+s[b:]
 s=once(s,'  _PM_esp32timerRunning = false;\n  timerStop((hw_timer_t*)core->timer);','''  portENTER_CRITICAL_SAFE(&fwTimerMux);
  _PM_esp32timerRunning = false;
  timer_ll_set_counter_enable(&TIMERG0,TIMER_0,false);
  timer_ll_set_alarm_enable(&TIMERG0,TIMER_0,false);
  portEXIT_CRITICAL_SAFE(&fwTimerMux);''')
 s=once(s,'  timerAttachInterrupt(core->timer, &_PM_esp32timerCallback, true);','''  // API setup outside our mux. Keep autoreload for the SDK callback rearm.
  timerAlarmWrite((hw_timer_t*)core->timer,1000,true);
  timerStop((hw_timer_t*)core->timer);
  timerAttachInterrupt(core->timer, &_PM_esp32timerCallback, true);''')
 return s+'#elif defined(CIRCUITPY)'+tail
def core(s):
 s=timing.instrument_core(s)
 s=s.replace('(uint32_t)timerRead((hw_timer_t*)core->timer)','fwFastTimerRead()')
 s=once(s,'  if(_PM_timingActive)_PM_timingMark(FW_PT_START_BEFORE);','''  // Bound the complete callback budget, not just plane0: retain 1:2:4:8.
  if(core->bitZeroPeriod<FW_TIMER_CALLBACK_GUARD_TICKS)core->bitZeroPeriod=FW_TIMER_CALLBACK_GUARD_TICKS;
  if(_PM_timingActive)_PM_timingMark(FW_PT_START_BEFORE);''')
 s=once(s,'  if(_PM_timingActive)_PM_timingFinish','''  if(core->bitZeroPeriod<FW_TIMER_CALLBACK_GUARD_TICKS)core->bitZeroPeriod=FW_TIMER_CALLBACK_GUARD_TICKS;
  if(_PM_timingActive)_PM_timingFinish''')
 return s
def s3(s):
 return timing.instrument_s3(s).replace('(uint32_t)timerRead((hw_timer_t*)core->timer)','fwFastTimerRead()')
def prepare(library):
 for name,fn,sha in [('core.c',core,timing.BASE['core.c']),('arch/esp32-s3.h',s3,timing.BASE['arch/esp32-s3.h']),('arch/esp32-common.h',common,COMMON_SHA)]:
  p=library/'src'/name;orig=p.with_name(p.name+'.flightwall-original')
  if not orig.exists():
   assert hashlib.sha256(p.read_bytes()).hexdigest()==sha,name
   orig.write_bytes(p.read_bytes())
  raw=orig.read_bytes();assert hashlib.sha256(raw).hexdigest()==sha,name
  result=fn(raw.decode())
  if p.read_text()!=result:p.write_text(result)
 print('Private ESP32-S3 fast timer installed; LCD/DMA timing unchanged')
try:
 Import
except NameError:pass
else:
 Import('env')
 assert env['PIOENV']=='flightwall_128x64_timer_fast1'
 prepare(Path(env.subst('$PROJECT_LIBDEPS_DIR'))/env['PIOENV']/'Adafruit Protomatter')
