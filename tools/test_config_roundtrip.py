#!/usr/bin/env python3
"""Compile actual apply/save/JSON/reload code against an isolated NVS boundary."""
from pathlib import Path
import subprocess,tempfile,argparse,json
p=argparse.ArgumentParser();p.add_argument('--output',type=Path);p.add_argument('--matrix',type=int,default=1);p.add_argument('--height',type=int,default=64);args=p.parse_args()
root=Path(__file__).resolve().parents[1];s=(root/'src/main.cpp').read_text()
def function(sig):
 a=s.index(sig);return s[a:s.index('\n}\n',a)+3]
a=s.index('  bootShowIp.store(preferences.getBool("bootIp"',s.index('void setup()'));a=s.rfind('#if FLIGHTWALL_HAS_MATRIX',0,a);b=s.index('  updateColors();',a)
reload=s[a:b]
helpers='\n'.join(function(x)for x in ['bool applyActiveSiteProfile(', 'bool siteProfilesError(', 'bool prepareSiteProfilesSubmission(', 'bool validMqttClimateTopic(', 'bool validFlightWallHost(', 'bool applyWebSettings()', *(['String airportBoardCode('] if args.matrix else []), 'PsramBuffer configurationJson()'])
code=r'''
#include "SiteProfiles.hpp"
#include "WindWarning.hpp"
#include "AirportBoard.hpp"
#include "SettingsProfiles.hpp"
#include "SettingsProfileStorage.hpp"
#include "RadarSweep.hpp"
#include "RadarIdle.hpp"
#include "IdleRadarLabels.hpp"
#include "LargeMatrixLayout.hpp"
#include "SimpleMatrixPages.hpp"
#include "AutoMatrixOrientation.hpp"
#include <esp_heap_caps.h>
#include <atomic>
#include <cassert>
#include <cmath>
#include <cstdlib>
#include <map>
#include <iostream>
namespace ArduinoJson {template<>struct Converter<String>{static String fromJson(JsonVariantConst v){return String(v.as<const char*>());}static void toJson(const String&v,JsonVariant dst){dst.set(JsonString(v.c_str(),v.length(),false));}};}
bool operator!=(const String&a,const String&b){return !(a==b);}using std::isfinite;
template<class T,class L,class H>T constrain(T n,L lo,H hi){return n<lo?lo:n>hi?hi:n;}
void *heap_caps_realloc(void*p,size_t n,uint32_t){return std::realloc(p,n);}void *heap_caps_malloc(size_t n,uint32_t){return std::malloc(n);}void heap_caps_free(void*p){std::free(p);}
struct Prefs {
 std::map<std::string,std::string> texts,blobs;std::map<std::string,double> numbers;
 size_t putBytes(const char*k,const void*p,size_t n){blobs[k].assign(static_cast<const char*>(p),n);return n;}
 size_t getBytesLength(const char*k){return blobs[k].size();}size_t getBytes(const char*k,void*p,size_t n){if(n!=blobs[k].size())return 0;memcpy(p,blobs[k].data(),n);return n;}
 void putString(const char*k,const String&v){texts[k]=v.c_str();}size_t putBool(const char*k,bool v){numbers[k]=v;return sizeof(v);}void putUChar(const char*k,int v){numbers[k]=v;}size_t putUShort(const char*k,int v){numbers[k]=v;return sizeof(uint16_t);}size_t putUInt(const char*k,unsigned v){numbers[k]=v;return sizeof(v);}void putInt(const char*k,int v){numbers[k]=v;}void putFloat(const char*k,float v){numbers[k]=v;}void putDouble(const char*k,double v){numbers[k]=v;}
 String getString(const char*k,const String&v){return texts.count(k)?texts[k].c_str():v;}
 double getDouble(const char*k,double v){return numbers.count(k)?numbers[k]:v;}float getFloat(const char*k,float v){return getDouble(k,v);}bool getBool(const char*k,bool v){return getDouble(k,v)!=0;}uint8_t getUChar(const char*k,int v){return getDouble(k,v);}uint16_t getUShort(const char*k,int v){return getDouble(k,v);}uint32_t getUInt(const char*k,unsigned v){return getDouble(k,v);}int getInt(const char*k,int v){return getDouble(k,v);}
}preferences;
struct Server {int status=0;std::map<std::string,String> args;bool hasArg(const String&k){return args.count(k.c_str());}String arg(const String&k){return args[k.c_str()];}void send(int n,const char*,const String&){status=n;}}webServer;
constexpr int BRIGHTNESS_LEVEL_COUNT=7,PAGE_COUNT=8,pdTRUE=1;
const char *uiText(const char*d,const char*){return d;}int pdMS_TO_TICKS(int n){return n;}int xSemaphoreTake(int,int){return 1;}void xSemaphoreGive(int){}void vTaskDelay(int){}uint32_t millis(){return 100;}
int weatherMutex=3,preferencesMutex=1,flightMutex=2;bool settingsWritePreparing=false,settingsWriteInProgress=false;
String wifiSsid="FlightWall-Demo",wifiPassword="wifi-test-pass",otaPassword="ota-test-pass",wifiSettingsError,otaSettingsError;
bool wifiSettingsChanged=false,otaSettingsChanged=false,uiEnglish=false,displayEnabled=true,environmentIdleDisplayEnabled=false,mqttWeatherEnabled=false,quietHoursEnabled=false,automaticBrightnessEnabled=true,smoothTransitions=false;
String mqttHost="mqtt.example",mqttUser="demo",mqttPassword="mqtt-test-pass",windDirectionTopic,windSpeedTopic,windGustTopic,rainTopic,mqttTemperatureTopic,mqttHumidityTopic,mqttPressureTopic,mqttDewPointTopic;
uint16_t mqttPort=1883,quietHoursStartMinutes=0,quietHoursEndMinutes=0;float mqttWeatherElevationM=40;
uint8_t statusLedBrightnessMode=1,manualBrightnessIndex=1,activeAdsbSource=0,currentAdsbSource=0,customScrollSpeed=1,radarSweepIntervalSeconds=5;float displayRadiusKm=10,observerElevationM=40,viewHeading=0,farDirectionElevationDeg=30,lowLuxThreshold=20,highLuxThreshold=800;
String adsbUrl1="http://receiver.example/data/aircraft.json",adsbUrl2,routeUrl="https://adsb.im/api/0/routeset",siteName="Demo",routedFlight,customPageText;double siteLatitude=51,siteLongitude=6;
bool automaticAdsbFailover=false,routesEnabled=true,adsbDbFallbackEnabled=true,hideSportAircraft=false,altitudeFilterEnabled=false,radarTrailsEnabled=true,pollRequested=false,mqttConnected=false;int maximumAltitudeFt=15000,mqttConfigRevision=0;
uint32_t adsbFailoverSince=0,radarSweepStarted=0,radarSweepLastDraw=0,lastMqttAttempt=0,manualRebootAt=0,pageIntervalMs=5000;
std::atomic<uint32_t> weatherTrendEpoch{0};
std::atomic<bool> aircraftFinderEnabled{false};
std::atomic<bool>windWarningEnabled{false};std::atomic<uint16_t>windWarningThreshold{60};WindWarning::State windWarningState;std::atomic<bool>windWarningResetRequested{false};
std::atomic<bool> matrixSimplePages{false};
std::atomic<bool> quietMatrixDim{false};
std::atomic<uint32_t> airportBoardSetting{AirportBoard::DefaultCode};
std::atomic<bool>radarShowRadius{true},matrixRainEnabled{false},christmasIdleEnabled{false},christmasPterosaurEnabled{false},christmasUnicornEnabled{false},bootShowIp{true},matrixRotation180{false},matrixEffectiveRotation180{false},matrixAutoInvert{false},brightnessButtonsEnabled{true},matrixReducedWidth{false},radarHideGround{false},radarIdleEnabled{true},radarSweepLine{false};
std::atomic<uint8_t>matrixOrientationMode{0},matrixLargeLayout{1},matrixIdleRadar{2},matrixRadarLabels{0};std::atomic<uint16_t>radarSweepDurationMs{800};
bool pageEnabled[8]={true,true,true,true,true,true,true,true};uint32_t pageDurationMs[8]={5000,5000,5000,5000,5000,5000,5000,5000};uint8_t pageOrder[8]={0,1,2,3,4,5,6,7};
struct Manual{void clear(){}}manualAircraftSelection;struct Radar{Manual tracker;struct P{int trailCount=0;}network[64];}*radarTrailStorage=nullptr;
struct Flight{}networkFlight;struct Route{}currentRoute;size_t networkRadarPointCount=0;uint32_t networkLastSuccessfulPoll=0;
void setStatusLedBrightness(int){}void resetPageTransition(){}bool adsbSourceConfigured(int n){return n!=1||adsbUrl2.length();}
String displayAscii(String s){return s;}
bool parseTimeMinutes(const String&s,uint16_t&v){if(s.length()!=5||s[2]!=':')return false;int h=std::atoi(s.c_str()),m=std::atoi(s.c_str()+3);if(h<0||h>23||m<0||m>59)return false;v=h*60+m;return true;}
SiteProfiles &siteProfiles(){static SiteProfiles p;return p;}namespace SettingsProfileStorage {bool load(SettingsProfiles&){return true;}}
SettingsProfiles &settingsProfiles(){static SettingsProfiles p;return p;}bool settingsProfilesStorageError=false;
const char APP_VERSION[]="test",DEVICE_VARIANT[]="test";
constexpr const char *DEFAULT_MQTT_HOST="mqtt.example",*DEFAULT_MQTT_USER="demo",*MQTT_PASSWORD="mqtt-test-pass",*DEFAULT_WIND_DIRECTION_TOPIC="direction",*DEFAULT_WIND_SPEED_TOPIC="speed",*DEFAULT_WIND_GUST_TOPIC="gust",*DEFAULT_RAIN_TOPIC="rain",*DEFAULT_ADSB_URL="http://receiver.example/data/aircraft.json",*DEFAULT_ROUTE_URL="https://adsb.im/api/0/routeset";
constexpr int DEFAULT_MQTT_PORT=1883,DEFAULT_MAXIMUM_ALTITUDE_FT=15000,DEFAULT_PAGE_INTERVAL_MS=5000,DEFAULT_RADAR_SWEEP_INTERVAL_SECONDS=5;constexpr double DEFAULT_DISPLAY_RADIUS_KM=10,DEFAULT_FAR_ELEVATION_DEG=30,DEFAULT_SITE_LATITUDE=51,DEFAULT_SITE_LONGITUDE=6,DEFAULT_VIEW_HEADING=0;
'''+helpers+r'''
void reloadFromNvs(){
 const uint8_t settingsVersion=15;
 wifiSsid=preferences.getString("wifiSsid",wifiSsid);wifiPassword=preferences.getString("wifiPass",wifiPassword);otaPassword=preferences.getString("otaPass",otaPassword);manualBrightnessIndex=preferences.getUChar("brightness",1);
'''+reload+r'''
}
int main(){
 siteProfiles().legacy(siteName,siteLatitude,siteLongitude,observerElevationM,viewHeading);
 std::string line;while(std::getline(std::cin,line)){
  JsonDocument input;assert(!deserializeJson(input,line));webServer.args.clear();webServer.status=0;
  for(JsonPairConst p:input["args"].as<JsonObjectConst>())webServer.args[p.key().c_str()]=p.value().as<const char*>();
  bool ok=applyWebSettings();auto before=configurationJson();
  if(ok)reloadFromNvs();auto after=configurationJson();
  JsonDocument output;output["ok"]=ok;output["status"]=webServer.status;output["wifi_error"]=JsonString(wifiSettingsError.c_str(),false);output["ota_error"]=JsonString(otaSettingsError.c_str(),false);JsonDocument a,b;assert(!deserializeJson(a,before.c_str()));assert(!deserializeJson(b,after.c_str()));output["before_reload"]=a;output["after_reload"]=b;
  std::string out;serializeJson(output,out);std::cout<<out<<std::endl;
 }
}
'''
# Host String boundary needs the real methods used by apply/load (not firmware replacements).
with tempfile.TemporaryDirectory(prefix='flightwall-config-roundtrip-')as tmp:
 d=Path(tmp);(d/'test.cpp').write_text(code)
 h=(root/'tools/test_support/Arduino.h').read_text().replace('  long toInt() const', '  float toFloat() const { return std::strtof(value_.c_str(),nullptr); }\n  void remove(unsigned int start) { if(start<value_.size())value_.resize(start); }\n  long toInt() const');(d/'Arduino.h').write_text(h)
 binary=args.output or d/'test'
 command=['c++','-std=c++11','-pthread','-fsanitize=address,undefined','-DARDUINOJSON_ENABLE_ARDUINO_STRING=0','-DARDUINOJSON_ENABLE_ARDUINO_STREAM=0','-DARDUINOJSON_ENABLE_ARDUINO_PRINT=0',f'-DFLIGHTWALL_HAS_MATRIX={args.matrix}',f'-DFLIGHTWALL_MATRIX_HEIGHT={args.height}','-I'+str(d),'-I'+str(root/'tools/test_support'),'-I'+str(root/'include'),'-I'+str(root/'.pio/libdeps/adafruit_matrixportal_esp32s3/ArduinoJson/src'),str(d/'test.cpp')]+[str(root/'src'/x)for x in ['SiteProfiles.cpp','SettingsProfiles.cpp','TemporaryPsram.cpp','Geo.cpp','AirportCoordinates.generated.cpp','AirportNames.generated.cpp']]+['-o',str(binary)]
 # SiteProfiles also links nearby templates; provide the unchanged lookup boundary.
 with(d/'test.cpp').open('a')as f:f.write('\nbool lookupOverrideCoordinates(const String&,AirportCoordinates&){return false;}bool lookupOverrideAirport(const String&,String&){return false;}size_t lookupAirportCount(){return 0;}String lookupAirportCodeAt(size_t){return "";}\n')
 # AirportCoordinates type used by the independent template helper.
 t=(d/'test.cpp').read_text().replace('#include "SiteProfiles.hpp"','#include "SiteProfiles.hpp"\n#include "AirportCoordinates.hpp"');(d/'test.cpp').write_text(t)
 subprocess.run(command,check=True)
 if not args.output:
  base=dict(wifiSsid='FlightWall-Demo',wifiPassword='',otaPassword='',uiLanguage='de',radius='35',maximumAltitude='20500',siteName='Test',siteLat='51.79594',siteLon='6.14503',observerElevation='40',viewHeading='290',farElevation='25',statusLedBrightness='2',mqttHost='broker.example',mqttPort='1884',mqttUser='test',mqttPassword='mqtt-test-pass',mqttTemperatureTopic='zons/weather/outTemp_C',mqttHumidityTopic='zons/weather/outHumidity',mqttPressureTopic='zons/weather/pressure_mbar',mqttDewPointTopic='zons/weather/dewpoint_C',mqttWeatherElevation='40',quietStart='23:15',quietEnd='06:30',lowLux='15',highLux='900',brightness='4',adsbUrl1='http://receiver.example/data/aircraft.json',adsbUrl2='http://backup.example/aircraft.json',activeAdsbSource='2',routeUrl='https://adsb.im/api/0/routeset',radarSweepInterval='7',radarSweepDuration='4',radarSweepStyle='line',customText='Test text',customScrollSpeed='2',matrixOrientation='auto',matrixLayout='full',matrixIdleRadar='full',matrixRadarLabels='sidebar')
  for n in ['display','mqttWeather','quietHours','autoLight','radarTrails','radarHideGround','routesEnabled','adsbDbFallback','hideSport','altitudeFilter','adsbFailover','matrixAutoInvert','brightnessButtonsEnabled','bootShowIp','smooth']:base[n]='1'
  for i in range(8):base['page%dOn'%i]='1';base['page%dSec'%i]=str(i+3);base['order%d'%i]=str(7-i)
  cases=[('common',base)]
  for enabled in [True,False]:
   v=base.copy();v.update(windWarningThreshold='75',windGustTopic='zons/weather/windGust_kph')
   if enabled:v['windWarning']='1'
   cases.append(('wind-on'if enabled else 'wind-off',v))
  v=base.copy();v.update(windWarning='1',windWarningThreshold='75.0',windGustTopic='zons/weather/windGust_kph');cases.append(('wind-decimal-integer',v))
  v=base.copy();v.update(windWarningThreshold='60',windGustTopic='zons/weather/windGust_kph');cases.append(('wind-reset',v))
  if args.matrix:
   for mode in ['simple','classic']:
    v=base.copy();v['matrixPageProfile']=mode;cases.append(('page-profile-'+mode,v))
  if args.matrix:
   v=base.copy();v['radarShowRadius']='1';cases.append(('radius-on',v))
   cases.append(('radius-off',base.copy()))
  if args.matrix:
   for mode in ['empty','weather','radar','rain','christmas']:
    v=base.copy()
    for key in ['environmentIdle','matrixRain','christmasIdle','radarIdleEnabled']:v.pop(key,None)
    key={'weather':'environmentIdle','radar':'radarIdleEnabled','rain':'matrixRain','christmas':'christmasIdle'}.get(mode)
    if key:v[key]='1'
    if mode=='christmas':v['christmasUnicorn']='1'
    v['matrixIdleRadar']='full' if mode=='radar' else 'lower' if mode=='weather' else 'off'
    cases.append((mode,v))
  if args.matrix:
   v=base.copy();v.update(airportBoard='1',airportBoardCode='eddl',matrixIdleRadar='off');cases.append(('airport-board',v))
   v=base.copy();v.update(airportBoardCode='CGN',matrixIdleRadar='off');cases.append(('airport-board-off',v))
  if args.matrix:
   v=base.copy();v.update(quietMatrixMode='dim',matrixIdleRadar='off',airportBoardCode='DUS');cases.append(('quiet-dim',v))
   v=base.copy();v.update(quietMatrixMode='off',matrixIdleRadar='off',airportBoardCode='DUS');cases.append(('quiet-off',v))
  if args.matrix:
   v=base.copy();v.update(aircraftFinder='1',airportBoardCode='DUS',matrixIdleRadar='off');cases.append(('finder-on',v))
   v=base.copy();v.update(airportBoardCode='DUS',matrixIdleRadar='off');cases.append(('finder-off',v))
  data=''.join(json.dumps({'args':v})+'\n' for _,v in cases)
  result=subprocess.run([str(binary)],input=data,text=True,capture_output=True,check=True)
  outputs=[json.loads(line)for line in result.stdout.splitlines()]
  assert len(outputs)==len(cases),result.stderr
  for (name,_),out in zip(cases,outputs):
   assert out['ok'] and not out['wifi_error'] and not out['ota_error'],(name,out)
   before=out['before_reload']['settings'];after=out['after_reload']['settings']
   assert after['wind_warning_threshold_kph']==int(float(_.get('windWarningThreshold',before['wind_warning_threshold_kph'])))
   if 'windWarningThreshold'in _:assert after['wind_warning_enabled']==('windWarning'in _)
   assert before==after,(name,{k:(before.get(k),after.get(k))for k in before if before.get(k)!=after.get(k)})
   if args.matrix:assert after['radar_show_radius']==('radarShowRadius' in _),(name,after)
   if args.matrix:assert after['christmas_unicorn_enabled']==('christmasUnicorn' in _)
   if args.matrix:
    assert after['matrix_page_profile']==_.get('matrixPageProfile',before['matrix_page_profile'])
    assert after['aircraft_finder_enabled']==('aircraftFinder' in _)
    assert after['quiet_matrix_mode']==_.get('quietMatrixMode','off')
    assert after['airport_board_enabled']==('airportBoard' in _)
    assert after['airport_board_code']==_.get('airportBoardCode','DUS').upper()
   else:
    assert 'airport_board_enabled' not in after and 'quiet_matrix_mode' not in after
   expected=dict(display_radius_km=35,maximum_altitude_ft=20500,site_latitude=51.79594,site_longitude=6.14503,observer_elevation_m=40,view_heading=290,mqtt_host='broker.example',mqtt_port=1884,mqtt_weather_elevation_m=40,radar_sweep_duration_ms=4000,radar_sweep_interval_seconds=7,radar_sweep_style='line',quiet_start=1395,quiet_end=390,preferred_adsb_source=1)
   for k,v in expected.items():assert after[k]==v,(name,k,after[k],v)
   bools={'mqttWeather':'mqtt_enabled','quietHours':'quiet_hours','routesEnabled':'routes_enabled','adsbDbFallback':'adsbdb_fallback','hideSport':'hide_sport_aircraft','altitudeFilter':'altitude_filter','adsbFailover':'automatic_adsb_failover','radarTrails':'radar_trails_enabled','radarHideGround':'radar_hide_ground'}
   for control,setting in bools.items():assert after[setting]==(control in _),(name,setting)
   texts={'adsbUrl1':'adsb_url_1','adsbUrl2':'adsb_url_2','routeUrl':'route_url','mqttUser':'mqtt_user','mqttTemperatureTopic':'mqtt_temperature_topic','mqttHumidityTopic':'mqtt_humidity_topic','mqttPressureTopic':'mqtt_pressure_topic','mqttDewPointTopic':'mqtt_dew_point_topic'}
   for control,setting in texts.items():assert after[setting]==_[control],(name,setting)
   assert after['wifi_ssid']=='FlightWall-Demo' and after['wifi_password']=='wifi-test-pass' and after['ota_password']=='ota-test-pass','unchanged access data'
   if args.matrix:
    assert after['custom_text']=='Test text' and after['custom_scroll_speed']==2 and after['smooth_transitions'] and after['boot_show_ip'] and after['brightness_buttons_enabled']
    assert after['low_lux']==15 and after['high_lux']==900
    assert after['matrix_orientation']=='auto' and after['matrix_auto_invert'] and after['manual_brightness']==4,after
    assert [x['order']for x in after['pages']]==list(range(7,-1,-1)),after['pages']
    assert [x['duration_ms']for x in after['pages']]==list(range(3000,11000,1000)),after['pages']
    if name not in ('common','radius-on','radius-off'):
     assert after['environment_idle']==(name=='weather') and after['matrix_rain_enabled']==(name=='rain') and after['christmas_idle_enabled']==(name=='christmas'),(name,after)
     if args.height==64:assert after['matrix_idle_radar']==_.get('matrixIdleRadar','lower'),(name,after)
     else:assert after['radar_idle_enabled']==(name=='radar'),(name,after)
  # Access-validation errors must leave the entire configuration untouched.
  valid=base.copy()
  invalid=[]
  for field,value in [('wifiSsid',''),('wifiSsid','x'*33),('wifiPassword','short'),('otaPassword','short'),('adsbUrl1','ftp://receiver.example'),('adsbUrl2','file:///tmp/receiver'),('routeUrl','ftp://routes.example'),('mqttHost','mqtt://broker.example')]:
   v=base.copy();v[field]=value;v['radius']='47';invalid.append(v)
  for value in ['0','301','nan','60.5','','abc','-1']:
   v=base.copy();v.update(windWarningThreshold=value,radius='47');invalid.append(v)
  payload=[valid]+invalid
  result=subprocess.run([str(binary)],input=''.join(json.dumps({'args':v})+'\n'for v in payload),text=True,capture_output=True,check=True)
  rows=[json.loads(line)for line in result.stdout.splitlines()];baseline=rows[0]['after_reload']
  for out in rows[1:]:
   assert not out['ok'] and out['status']==400,(out['ok'],out['status'])
   assert out['before_reload']==baseline and out['after_reload']==baseline,'validation partially saved settings'
  print('PASS actual apply/JSON/NVS-load:',args.matrix,args.height,', '.join(name for name,_ in cases))
