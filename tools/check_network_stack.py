#!/usr/bin/env python3
"""Guard Xtensa handler stack frames in both actual target binaries.

This checks compiler output, not host stack usage. The 4 KiB per-handler limit
leaves most of the 12 KiB network stack for WebServer, formatting and callers;
it does not replace runtime stack high-water measurements.
"""
import json,os,re,shutil,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1]
core=Path(os.environ.get('PLATFORMIO_CORE_DIR',str(Path.home()/'.platformio')))
name='xtensa-esp32s3-elf-objdump'
objdump=shutil.which(name) or str(core/'packages/toolchain-xtensa-esp32s3/bin'/name)
results=[]
for env in ('adafruit_matrixportal_esp32s3','esp32s3_n16r8_headless','adafruit_matrixportal_esp32s3_128x64'):
 disassembly=subprocess.check_output([objdump,'-d',str(root/'.pio/build'/env/'firmware.elf')],text=True)
 frames={}
 for symbol,label in [('_Z21serviceFlightTrackingv','tracking_worker'),('_Z20handleFlightTrackingv','tracking_handler'),('_ZN11RouteClient14requestPrimaryERK6StringRK12RouteContextb','primary_http_request'),('_ZN11RouteClient14processPendingEv','primary_batch_worker'),('_ZN11RouteClient12fetchPrimaryERK6StringRK12RouteContext','primary_queue'),('_Z16fetchLocalFlightv','adsb_route_cycle'),('_Z15handleStatusApiv','status_api'),('_Z19handleWifiScanStartv','wifi_scan_start'),('_Z20handleWifiScanResultv','wifi_scan_result'),('_Z22wifiScanDiagnosticJsonv','wifi_scan_diagnostic'),('_Z15handleRouteTestv','route_test_submit'),('_Z15runRouteTestJobv','route_test_worker'),('_Z16handleDisplayApiv','display_api'),('_Z8mqttTaskPv','mqtt_task'),('_Z14handleMqttTestv','mqtt_test_submit'),('_ZN11MqttSession7connectEPKc','mqtt_connect'),('_Z7webPagebb','config_status_page'),('_Z26handleConfigurationRestorev','configuration_restore'),('_Z16applyWebSettingsv','settings_apply'),('_Z18sampleCrashContextj','crash_context_sample'),('_ZN11SafeNetwork11resolveIPv4EPKcR9IPAddress','safe_dns_resolver'),('_ZN11SafeNetwork13configureTimeEPKcS1_S1_','safe_ntp_setup'),('_ZN16CrashDiagnostics10initializeEPKcS1_','crash_boot_persistence'),('_Z22handleSettingsProfilesb','settings_profiles_handler'),('_Z20settingsProfilesJsonv','settings_profiles_json'),('_Z18handleSiteAirportsv','site_airports'),('_Z22nearbyAirportTemplatesdd','nearby_airport_templates'),('_ZN14AdsbPeerPacing12_GLOBAL__N_13runEPv','adsb_coordination')]:
  match=re.search('<'+symbol+r'>:\s*\n[^\n]*entry\s+a1,\s*(\S+)',disassembly)
  assert match, f'Missing frame for {symbol} in {env}'
  size=int(match.group(1),0);frames[label]=size
  if label=='adsb_coordination':assert size<=768, f'{env}: coordinator frame exceeds 768 bytes'
  assert size<=4096, f'{env} {label}: {size} bytes exceeds 4096-byte frame budget'
 results.append({'variant':env,'handler_stack_frames_bytes':frames,'network_task_stack_bytes':12288,'web_task_stack_bytes':12288,'mqtt_task_stack_bytes':8192,'adsb_coordination_stack_bytes':4096})
print(json.dumps(results,indent=2))
