"""Reproducibly instrument only the dedicated timing environment's pinned dependency."""
from pathlib import Path
import hashlib

def instrument_core(s):
 def replace(old,new):
  nonlocal s
  assert s.count(old)==1,old[:100];s=s.replace(old,new,1)
 replace('#include "arch/arch.h"', '#include "FlightWallTiming.h"\n#include "arch/arch.h"')
 replace('// ISR function (in arch.h)', '#define FW_TIMING_IMPLEMENTATION\n#include "FlightWallTiming.h"\n\n// ISR function (in arch.h)')
 replace('IRAM_ATTR void _PM_row_handler(Protomatter_core* core) {', 'IRAM_ATTR void _PM_row_handler(Protomatter_core* core) {\n  const uint32_t fwEntry=fwTimingCycles();')
 replace('  (void)_PM_timerStop(core);', '  const uint32_t fwBeforeStop=fwTimingCycles();\n  (void)_PM_timerStop(core);\n  const uint32_t fwAfterStop=fwTimingCycles();')
 replace('  if (prevPlane == 0) { // Plane 0 just finished loading', '''  const uint8_t fwSample=(--_PM_timingCountdown==0);
  if(fwSample)_PM_timingCountdown=FW_TIMING_STRIDE;
  if(fwSample||_PM_timingPending){
    const uint32_t raw=fwSample?(uint32_t)timerRead((hw_timer_t*)core->timer):0;
    _PM_timingBegin(fwSample,prevPlane,fwEntry,fwBeforeStop,fwAfterStop,raw,core->bitZeroPeriod,core->minPeriod);
  }
  if (prevPlane == 0) { // Plane 0 just finished loading''')
 replace('  _PM_timerStart(core, core->bitZeroPeriod << prevPlane);', '''  if(_PM_timingActive)_PM_timingMark(FW_PT_START_BEFORE);
  _PM_timerStart(core, core->bitZeroPeriod << prevPlane);
  if(_PM_timingActive)_PM_timingMark(FW_PT_START_AFTER);''')
 replace('  _PM_clearReg(core->oe);   // Enable LED output', '  _PM_clearReg(core->oe);   // Enable LED output\n  if(_PM_timingActive)_PM_timingMark(FW_PT_OE);')
 replace('  }\n}\n\n#if !defined _PM_CUSTOM_BLAST', '  }\n  if(_PM_timingActive)_PM_timingFinish(core->bitZeroPeriod,_PM_timerGetCount(core));\n}\n\n#if !defined _PM_CUSTOM_BLAST')
 return s

def instrument_s3(s):
 def replace(old,new):
  nonlocal s
  assert s.count(old)==1,old[:100];s=s.replace(old,new,1)
 replace('IRAM_ATTR static void blast_byte(Protomatter_core* core, uint8_t* data) {', 'IRAM_ATTR static void blast_byte(Protomatter_core* core, uint8_t* data) {\n  if(_PM_timingActive)_PM_timingMark(FW_PT_DMA_PREPARE);')
 replace('  gdma_start(dma_chan, (intptr_t)&desc);\n  esp_rom_delay_us(1);', '''  if(_PM_timingActive)_PM_timingMark(FW_PT_GDMA_BEFORE);
  gdma_start(dma_chan, (intptr_t)&desc);
  if(_PM_timingActive)_PM_timingMark(FW_PT_GDMA_AFTER);
  esp_rom_delay_us(1);''')
 replace('  LCD_CAM.lcd_user.lcd_start = 1; // Begin LCD DMA xfer', '  LCD_CAM.lcd_user.lcd_start = 1; // Begin LCD DMA xfer\n  if(_PM_timingActive)_PM_timingMark(FW_PT_DMA_START);')
 replace('  while (LCD_CAM.lcd_user.lcd_start) {\n  }\n  esp_rom_delay_us(1);', '''  while (LCD_CAM.lcd_user.lcd_start) {
  }
  if(_PM_timingActive)_PM_timingMark(FW_PT_DMA_DONE);
  esp_rom_delay_us(1);
  if(_PM_timingActive)_PM_timingMark(FW_PT_DMA_GUARD);''')
 return s

BASE={'core.c':'edfb9f4fc6a80f5c5995972c02e3acf6908f7a0903e5e40e5eb8966dd4c054ce','arch/esp32-s3.h':'e4b3e03ede9a2bc071a85adb15c2b9213f8d99e0da99fbae19287a12e520258a'}
def pinned_source(root, name):
 candidates = ('flightwall_128x64_four_bitplane_test','adafruit_matrixportal_esp32s3',
               'adafruit_matrixportal_esp32s3_128x64')
 expected = BASE.get(name, 'd8875a22af3a561afbac92498b576e74bfdd8d24045e03b6196180cdfbeacc95')
 for environment in candidates:
  p = Path(root)/'.pio/libdeps'/environment/'Adafruit Protomatter/src'/name
  original = p.with_name(p.name+'.flightwall-original')
  source = original if original.exists() else p
  if source.exists() and hashlib.sha256(source.read_bytes()).hexdigest()==expected:
   return source.read_text()
 raise FileNotFoundError('Build a MatrixPortal environment to install pinned source: '+name)

def prepare(root,library):
 for name,fn in [('core.c',instrument_core),('arch/esp32-s3.h',instrument_s3)]:
  p=library/'src'/name;original=p.with_name(p.name+'.flightwall-original')
  if not original.exists():
   raw=p.read_bytes();assert hashlib.sha256(raw).hexdigest()==BASE[name],f'Unexpected pinned source: {p}'
   original.write_bytes(raw)
  raw=original.read_bytes();assert hashlib.sha256(raw).hexdigest()==BASE[name]
  patched=fn(raw.decode());
  if p.read_text()!=patched:p.write_text(patched)
 print('Pinned Protomatter instrumented for timing diagnostic only')

try:
 Import
except NameError:
 pass
else:
 Import('env')
 assert env['PIOENV']=='flightwall_128x64_timing_diagnostic'
 root=Path(env.subst('$PROJECT_DIR'));library=Path(env.subst('$PROJECT_LIBDEPS_DIR'))/env['PIOENV']/'Adafruit Protomatter'
 prepare(root,library)
