#!/usr/bin/env python3
"""Guard the actual ELF: four statistics tables must no longer occupy internal RAM."""
import json,os,shutil,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1]
core=Path(os.environ.get('PLATFORMIO_CORE_DIR',str(Path.home()/'.platformio')))
nm=shutil.which('xtensa-esp32s3-elf-nm') or str(core/'packages/toolchain-xtensa-esp32s3/bin/xtensa-esp32s3-elf-nm')
prior={'seenAircraft':32768,'seenSpecialAircraft':4096,'dailyJournal':18432,'specialChronicle':4096}
results=[]
for env in ['adafruit_matrixportal_esp32s3','adafruit_matrixportal_esp32s3_128x64','esp32s3_n16r8_headless']:
 text=subprocess.check_output([nm,'-S','--radix=d',str(root/'.pio/build'/env/'firmware.elf')],text=True)
 sizes={parts[3]:int(parts[1]) for line in text.splitlines() if len(parts:=line.split())==4 and parts[3] in prior}
 assert set(sizes)==set(prior),f'{env}: missing statistics symbols'
 assert all(n<=16 for n in sizes.values()),f'{env}: large internal table reintroduced: {sizes}'
 saved=sum(prior.values())-sum(sizes.values());assert saved>=59000
 results.append({'variant':env,'internal_table_objects_bytes':sizes,'previous_table_bytes':sum(prior.values()),'saved_internal_bytes':saved})
print(json.dumps(results,indent=2))
