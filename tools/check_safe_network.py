#!/usr/bin/env python3
"""Verify the linked HTTP/HTTPS/MQTT DNS shim and NTP core-thread dispatch."""
from pathlib import Path
import argparse,json,os,re,struct,subprocess
root=Path(__file__).resolve().parents[1]
environments=('adafruit_matrixportal_esp32s3','adafruit_matrixportal_esp32s3_128x64','esp32s3_n16r8_headless')
parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--environment',action='append',choices=environments);args=parser.parse_args()
core=Path(os.environ.get('PLATFORMIO_CORE_DIR',str(Path.home()/'.platformio')))
objdump=core/'packages/toolchain-xtensa-esp32s3/bin/xtensa-esp32s3-elf-objdump'
results=[]
for env in args.environment or environments:
 path=root/'.pio/build'/env/'firmware.elf';raw=path.read_bytes();header=struct.unpack_from('<16sHHIIIIIHHHHHH',raw)
 assert header[0][:6]==b'\x7fELF\x01\x01'
 sections=[struct.unpack_from('<10I',raw,header[6]+n*header[11]) for n in range(header[12])]
 def word(address):
  for section in sections:
   if section[1]==1 and section[3]<=address and address+4<=section[3]+section[5]:return struct.unpack_from('<I',raw,section[4]+address-section[3])[0]
  raise AssertionError(f'No ELF data at {address:x}')
 table=subprocess.check_output([str(objdump),'-t',str(path)],text=True);symbols={}
 for line in table.splitlines():
  match=re.match(r'^(\w+)\s+.*\s([FO])\s+(\S+)\s+(\w+)\s+(\S+)$',line)
  if match:symbols[match[5]]=int(match[1],16)
 text=subprocess.check_output([str(objdump),'-d',str(path)],text=True)
 def references(name):
  body=text.split('<'+name+'>:',1)[1].split('\n\n',1)[0]
  direct={int(x,16) for x in re.findall(r'\bcall\d*\s+([0-9a-f]+)',body)}
  literals={word(int(x,16)) for x in re.findall(r'l32r\s+\w+,\s*([0-9a-f]+)',body)}
  return direct|literals
 original='_ZN16WiFiGenericClass10hostByNameEPKcR9IPAddress';shim='__wrap_'+original
 assert original not in symbols,'Unsafe Arduino resolver still linked'
 assert not any('wifi_dns_found_callback' in name for name in symbols),'Unsafe stack callback retained'
 assert 'configTzTime' not in symbols,'Raw Arduino NTP setup still linked'
 for caller in ['_ZN10WiFiClient7connectEPKcti','_ZN16WiFiClientSecure7connectEPKctS1_S1_S1_','_ZN16WiFiClientSecure7connectEPKctS1_S1_','_ZN11MqttSession7connectEPKc']:
  assert symbols[shim] in references(caller),f'{env}: {caller} bypasses safe DNS'
 # TLS keeps its hostname-aware overload after resolving, preserving SNI/cert checks.
 assert symbols['_ZN16WiFiClientSecure7connectE9IPAddresstPKcS2_S2_S2_'] in references('_ZN16WiFiClientSecure7connectEPKctS1_S1_S1_')
 resolver='_ZN11SafeNetwork11resolveIPv4EPKcR9IPAddress' 
 assert symbols[resolver] in references(shim)
 for callee in ['lwip_getaddrinfo','lwip_freeaddrinfo']:assert symbols[callee] in references(resolver)
 assert symbols['netconn_gethostbyname_addrtype'] in references('lwip_getaddrinfo')
 assert any(symbols.get(name) in references('netconn_gethostbyname_addrtype') for name in ['tcpip_send_msg_wait_sem','tcpip_api_call']),'Resolver is not marshalled to TCPIP'
 setup='_ZN11SafeNetwork13configureTimeEPKcS1_S1_'
 for callee in ['esp_sntp_stop','esp_sntp_setoperatingmode','esp_sntp_setservername','esp_sntp_init']:
  assert symbols[callee] in references(setup)
 for callee in ['esp_sntp_stop','esp_sntp_setoperatingmode','esp_sntp_setservername','esp_sntp_init']:
  assert any(symbols.get(name) in references(callee) for name in ['tcpip_callback','tcpip_api_call']),f'{callee} bypasses TCPIP'
 assert symbols[setup] in references('_Z11connectWiFij')
 results.append(dict(variant=env,http_https_mqtt_safe_dns=True,unsafe_arduino_resolver_removed=True,ntp_dispatch_verified=True))
print(json.dumps(results,indent=2))
