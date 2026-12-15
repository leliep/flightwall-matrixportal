#!/usr/bin/env python3
"""Compile the real profile storage and models against fault-injected FS/NVS drivers."""
from pathlib import Path
import subprocess,tempfile,argparse
parser=argparse.ArgumentParser();parser.add_argument('--live-backups',type=Path);args=parser.parse_args()
root=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(prefix='flightwall-profile-storage-') as tmp:
 p=Path(tmp);fixtures=p/'fixtures'
 subprocess.run(['python3',str(root/'tools/test_settings_profiles.py'),'--fixtures',str(fixtures)],check=True)
 for matrix,height in ((0,32),(1,32),(1,64)):
  binary=p/f'test-{matrix}-{height}'
  subprocess.run(['c++','-std=c++11','-Wall','-Wextra','-pedantic','-pthread','-fsanitize=address,undefined',f'-DFLIGHTWALL_HAS_MATRIX={matrix}',f'-DFLIGHTWALL_MATRIX_HEIGHT={height}',
   '-DARDUINOJSON_ENABLE_ARDUINO_STRING=0','-DARDUINOJSON_ENABLE_ARDUINO_STREAM=0','-DARDUINOJSON_ENABLE_ARDUINO_PRINT=0',
   '-I'+str(root/'tools/test_support/profile_storage'),'-I'+str(root/'tools/test_support'),'-I'+str(root/'include'),'-I'+str(root/'.pio/libdeps/adafruit_matrixportal_esp32s3/ArduinoJson/src'),
   str(root/'tools/test_settings_profile_storage.cpp'),*[str(root/'src'/f)for f in ['SettingsProfileStorage.cpp','SettingsProfiles.cpp','TemporaryPsram.cpp']],'-o',str(binary)],check=True)
  subprocess.run([str(binary),str(fixtures/f'{matrix}-{height}.json')],check=True)

  if args.live_backups:
   for last in ({(0,32):[189],(1,32):[105],(1,64):[188,196]}[(matrix,height)]):
    saved=args.live_backups/f'192.168.10.{last}-profiles-before.json'
    subprocess.run([str(binary),str(fixtures/f'{matrix}-{height}.json'),str(saved)],check=True)
