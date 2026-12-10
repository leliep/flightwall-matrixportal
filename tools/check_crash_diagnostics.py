#!/usr/bin/env python3
"""Check real linked panic interposition, IRAM closure, RTC budgets and matching ELF hashes."""
from pathlib import Path
import hashlib,json,os,re,struct,subprocess
root=Path(__file__).resolve().parents[1]
core=Path(os.environ.get('PLATFORMIO_CORE_DIR',str(Path.home()/'.platformio')))
objdump=core/'packages/toolchain-xtensa-esp32s3/bin/xtensa-esp32s3-elf-objdump'
results=[]
for env in ('adafruit_matrixportal_esp32s3','adafruit_matrixportal_esp32s3_128x64','esp32s3_n16r8_headless'):
 path=root/'.pio/build'/env/'firmware.elf';raw=path.read_bytes()
 header=struct.unpack_from('<16sHHIIIIIHHHHHH',raw)
 assert header[0][:6]==b'\x7fELF\x01\x01'
 sections=[struct.unpack_from('<10I',raw,header[6]+n*header[11]) for n in range(header[12])]
 def word(address):
  for section in sections:
   if section[1]==1 and section[3]<=address and address+4<=section[3]+section[5]:
    return struct.unpack_from('<I',raw,section[4]+address-section[3])[0]
  raise AssertionError(f'No ELF data at {address:x}')
 table=subprocess.check_output([str(objdump),'-t',str(path)],text=True)
 symbols={}
 for line in table.splitlines():
  match=re.match(r'^(\w+)\s+.*\s([FO])\s+(\S+)\s+(\w+)\s+(\S+)$',line)
  if match:symbols[match[5]]=(int(match[1],16),match[3],int(match[4],16))
 disassembly=subprocess.check_output([str(objdump),'-d',str(path)],text=True)
 def block(name):
  return disassembly.split('<'+name+'>:',1)[1].split('\n\n',1)[0]
 wrapper=symbols['__wrap_esp_panic_handler'];capture=symbols['_ZN16CrashDiagnostics7captureEP12panic_info_t']
 assert wrapper[1]==capture[1]=='.iram0.text'
 # Port panic_handler must actually target the wrapper through its resolved literal.
 literals=re.findall(r'l32r\s+\w+,\s*([0-9a-f]+)',block('panic_handler'))
 assert wrapper[0] in [word(int(x,16)) for x in literals], 'SDK bypasses capture hook'
 assert '_ZN16CrashDiagnostics7captureEP12panic_info_t' in block('__wrap_esp_panic_handler')
 # The SDK handler is still called by the wrapper; never replace the normal reset path.
 literals=re.findall(r'l32r\s+\w+,\s*([0-9a-f]+)',block('__wrap_esp_panic_handler'))
 assert symbols['esp_panic_handler'][0] in [word(int(x,16)) for x in literals]
 # Capture is allocation/lock/libc/flash-call free. Any future helper must remain IRAM.
 pending=[capture[0]];seen=set()
 by_address={value[0]:(name,value) for name,value in symbols.items() if value[1]=='.iram0.text'}
 while pending:
  address=pending.pop()
  if address in seen:continue
  seen.add(address);name,value=by_address[address];body=block(name)
  assert not re.search(r'\bcallx\d*\b',body),f'Indirect call in panic capture: {name}'
  for target in re.findall(r'\bcall\d*\s+([0-9a-f]+)',body):
   target=int(target,16);assert target in by_address,f'Non-IRAM call in {name}: {target:x}';pending.append(target)
  for literal in re.findall(r'l32r\s+\w+,\s*([0-9a-f]+)',body):
   literal=int(literal,16);assert 0x40370000<=literal<0x403e0000,'Flash literal in panic handler'
 rtc=[value for name,value in symbols.items() if name in ('_ZN16CrashDiagnosticsL7pendingE','_ZN16CrashDiagnosticsL4liveE')]
 assert len(rtc)==2 and all(value[1]=='.rtc_noinit' for value in rtc)
 assert sum(value[2] for value in rtc)<=1024
 # Binary descriptor must identify this exact ELF, for reliable offline symbolization.
 firmware=(path.parent/'firmware.bin').read_bytes();assert firmware[32:36]==bytes.fromhex('3254cdab')
 sha=hashlib.sha256(raw).digest();assert firmware[176:208]==sha,'Firmware/ELF mismatch'
 results.append(dict(variant=env,capture_iram_bytes=capture[2],rtc_bytes=sum(x[2] for x in rtc),hook_verified=True,panic_calls_iram_only=True,elf_sha256=sha.hex()))
print(json.dumps(results,indent=2))
