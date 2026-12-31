#!/usr/bin/env python3
"""Verify real timing instrumentation code/data locations and ISR callees."""
from pathlib import Path
import subprocess,re,json,hashlib
import argparse
parser=argparse.ArgumentParser();parser.add_argument('--environment',choices=['flightwall_128x64_timing_diagnostic','flightwall_128x64_timer_fast1','flightwall_128x64_dma_prepare1','flightwall_128x64_dma_prepare16','flightwall_128x64_dma_prepare15','flightwall_128x64_dma_prepare14','flightwall_128x64_dma_prepare13','flightwall_128x32_dma_prepare13','adafruit_matrixportal_esp32s3','adafruit_matrixportal_esp32s3_128x64'],default='flightwall_128x64_timing_diagnostic');env=parser.parse_args().environment
root=Path(__file__).resolve().parents[1]
exe=Path.home()/'.platformio/packages/toolchain-xtensa-esp32s3/bin/xtensa-esp32s3-elf-objdump';p=root/'.pio/build'/env/'firmware.elf'
table=subprocess.check_output([str(exe),'-t',str(p)],text=True);symbols={}
for line in table.splitlines():
 m=re.match(r'^(\w+)\s+.*\s([FO])\s+(\S+)\s+(\w+)\s+(\S+)$',line)
 if m:symbols[m[5]]=(int(m[1],16),m[3],int(m[4],16))
functions=['_PM_timingBegin','_PM_timingFinish','fwTimingAdd']
for n in functions:assert symbols[n][1]=='.iram0.text',(n,symbols.get(n))
for n in ('fwTimingStats','fwTimingCurrent','fwTimingSequence','_PM_timingActive','_PM_timingPending'):assert symbols[n][1]=='.dram0.bss',(n,symbols.get(n))
assert symbols['fwTimingStats'][2]<=2048
text=subprocess.check_output([str(exe),'-d',str(p)],text=True)
for n in functions:
 match=re.search(r'<'+re.escape(n)+r'>:\n(.*?)(?=\n\n|\Z)',text,re.S);assert match,n
 for target in re.findall(r'\bcall\w*\s+[\da-f]+\s+<([^>]+)>',match[1]):
  assert target in symbols and symbols[target][1]=='.iram0.text',(n,target,symbols.get(target))
 assert not any(x in match[1]for x in ('malloc','printf','Serial','free'))
 frames=re.search(r'entry\s+a1,\s*(\S+)',match[1]);assert frames and int(frames[1],0)<=512,(n,frames)
if env!='flightwall_128x64_timing_diagnostic':
 for n in ('_PM_timerStop','_PM_esp32timerCallback','_PM_row_handler'):
  assert symbols[n][1]=='.iram0.text',(n,symbols.get(n))
  match=re.search(r'<'+re.escape(n)+r'>:\n(.*?)(?=\n\n|\Z)',text,re.S);assert match,n
  for target in re.findall(r'\bcall\w*\s+[\da-f]+\s+<([^>]+)>',match[1]):
   assert symbols[target][1]=='.iram0.text',(n,target,symbols.get(target))
  assert not any('<'+x+'>' in match[1] for x in ('timerRead','timerStart','timerStop','timerAlarmWrite'))
 for n in ('fwTimerMux','fwTimerStarts','fwTimerOverruns'):
  assert symbols[n][1]in ('.dram0.data','.dram0.bss'),(n,symbols.get(n))
raw=(p.parent/'firmware.bin').read_bytes();assert hashlib.sha256(p.read_bytes()).digest()==raw[176:208]
print(json.dumps(dict(variant=env,isr_functions_iram=functions,collector_bytes=symbols['fwTimingStats'][2],scratch_bytes=symbols['fwTimingCurrent'][2],gdma_start_section=symbols['gdma_start'][1],indirect_flash_gdma_call_retained=True,elf_binding_valid=True,sha256=hashlib.sha256(raw).hexdigest()),indent=2))
