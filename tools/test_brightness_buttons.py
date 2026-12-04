#!/usr/bin/env python3
"""Exercise the actual button handler: disabled edges, gestures, debounce, auto/manual."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1];s=(root/'src/main.cpp').read_text()
a=s.index('void handleBrightnessButtons() {');handler=s[a:s.index('\n}\n',a)+3]
code=r'''
#define FLIGHTWALL_HAS_MATRIX 1
#include <atomic>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <string>
using String=std::string;
std::atomic<bool> brightnessButtonsEnabled{true};
uint8_t pendingButtonEvents=0;constexpr int BUTTON_EVENT_UP=1,BUTTON_EVENT_DOWN=2;
constexpr int BUTTON_UP_PIN=6,BUTTON_DOWN_PIN=7,LOW=0,BRIGHTNESS_LEVEL_COUNT=7;
constexpr uint32_t BUTTON_DEBOUNCE_MS=100,BRIGHTNESS_MESSAGE_MS=1000;
uint32_t lastButtonEvent=0,brightnessMessageUntil=0,clockMs=1000;
bool both=false,automaticBrightnessEnabled=true,buttonSettingsWritePending=false,lightSensorAvailable=true;
float filteredLux=50;using std::isnan;
int brightnessIndex=2,manualBrightnessIndex=2,applies=0;
String brightnessMessageTitle,brightnessMessageValue;
void noInterrupts(){}void interrupts(){}uint32_t millis(){return clockMs;}
int digitalRead(int){return both?LOW:1;}
int automaticBrightnessIndex(float){return 4;}
void applyBrightnessIndex(int i,bool){brightnessIndex=i;++applies;}
const char*uiText(const char*d,const char*){return d;}
'''+handler+r'''
int main(){
 for(int event:{1,2,3})for(bool together:{false,true}){
  brightnessButtonsEnabled=false;pendingButtonEvents=event;both=together;
  handleBrightnessButtons();assert(!pendingButtonEvents&&automaticBrightnessEnabled&&manualBrightnessIndex==2&&brightnessIndex==2&&!buttonSettingsWritePending&&brightnessMessageUntil==0&&applies==0);
 }
 brightnessButtonsEnabled=true;both=false;handleBrightnessButtons();assert(!applies);
 pendingButtonEvents=1;handleBrightnessButtons();assert(!automaticBrightnessEnabled&&manualBrightnessIndex==3&&brightnessIndex==3&&buttonSettingsWritePending);
 clockMs+=200;pendingButtonEvents=2;handleBrightnessButtons();assert(manualBrightnessIndex==2);
 clockMs+=200;both=true;pendingButtonEvents=3;handleBrightnessButtons();assert(automaticBrightnessEnabled&&brightnessIndex==4&&brightnessMessageUntil>clockMs);
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d);(p/'test.cpp').write_text(code)
 subprocess.run(['c++','-std=c++11','-Wall','-Wextra','-fsanitize=address,undefined',str(p/'test.cpp'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
print('Brightness buttons: disabled single/both gestures drained, re-enable without stale input, manual and automatic gestures passed')
