#!/usr/bin/env python3
"""Exercise bounded operating presets and the real HTTP handler for all builds."""
from pathlib import Path
import subprocess,tempfile,argparse,json
parser=argparse.ArgumentParser();parser.add_argument("--fixtures",type=Path);parser.add_argument("--forms",type=Path);args_cli=parser.parse_args()
root=Path(__file__).resolve().parents[1];main=(root/'src/main.cpp').read_text()
def function(sig):
 a=main.index(sig);return main[a:main.index('\n}\n',a)+3]
code=r'''
#include "SettingsProfiles.hpp"
#include "SettingsProfileNvs.hpp"
#include "SettingsProfileStorage.hpp"
#include "FakeStorage.hpp"
#include <cassert>
#include <cstdlib>
#include <map>
#include <string>
#include <iostream>
#include <fstream>
#include <esp_heap_caps.h>
bool failAllocation=false;
void *heap_caps_realloc(void*p,size_t n,uint32_t caps){assert(caps==(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));return failAllocation?nullptr:std::realloc(p,n);}
void *heap_caps_malloc(size_t n,uint32_t caps){return heap_caps_realloc(nullptr,n,caps);}
void heap_caps_free(void*p){std::free(p);}
struct Server {
 int status=0;bool auth=true;std::string body,response,flag="1";
 void send(int n,const char*,const String&value){status=n;response=value.c_str();}
 bool authenticate(const char*,const char*){return auth;}
 void requestAuthentication(){status=401;}
 void sendHeader(const char*,const char*){}
 String header(const char*){return flag.c_str();}
 String arg(const char*){return body.c_str();}
}webServer;
bool operator!=(const String&a,const String&b){return !(a==b);}
FakeProfileStorage::State FakeProfileStorage::state;
FakeFilesystem FFat,LittleFS;
struct Prefs { bool fail=false;int writes=0;std::string blob; } preferences;
namespace SettingsProfileStorage {
 bool save(const SettingsProfiles&p,bool){if(preferences.fail)return false;auto b=p.encodeStorage();preferences.blob=b.c_str();++preferences.writes;return true;}
 void appendDiagnostic(JsonObject out){out["backend"]="filesystem";}
 void failureText(bool,char*out,size_t n){std::snprintf(out,n,"Filesystem step: write_data; active profiles retained");}
}
bool uiEnglish=false;
SettingsProfiles &settingsProfiles(){static SettingsProfiles p;return p;}
bool settingsProfilesStorageError=false,settingsWritePreparing=false,settingsWriteInProgress=false;
String otaPassword="test-only-password";int preferencesMutex=1;constexpr int pdTRUE=1;
bool busy=false;int pdMS_TO_TICKS(int n){return n;}int xSemaphoreTake(int,int){return busy?0:1;}void xSemaphoreGive(int){}
const char *uiText(const char*d,const char*){return d;}
void sendPsramResponse(const char*,const PsramBuffer&p){webServer.status=p.failed()?503:200;webServer.response=p.c_str();}
'''+function('PsramBuffer settingsProfilesJson()')+function('void handleSettingsProfiles(bool write)')+r'''
JsonDocument fixture(){
 JsonDocument d;auto o=d.to<JsonObject>();JsonDocument names;SettingsProfiles::fieldNames(names.to<JsonArray>());
 for(const char*k:names.as<JsonArray>()){
  JsonDocument v;v.set(true);if(SettingsProfiles::fieldValue(k,v.as<JsonVariantConst>())){o[k]=true;continue;}
  bool found=false;for(const char*s:{"0","1","2","10","50","1000","DUS","0.8","classic","normal","dot","full","off","footer","de","00:00",""}){
   v.set(s);if(SettingsProfiles::fieldValue(k,v.as<JsonVariantConst>())){o[k]=s;found=true;break;}}
  assert(found);
 }
#if FLIGHTWALL_HAS_MATRIX
 o["christmasUnicorn"]=false;
 o["aircraftFinder"]=false;
 o["quietMatrixMode"]="off";
 o["airportBoard"]=false;o["airportBoardCode"]="DUS";
 o["lowLux"]="1";o["highLux"]="500";
 for(int i=0;i<8;++i){char k[16];std::snprintf(k,sizeof(k),"order%d",i);o[k]=std::to_string(i);}
#endif
 return d;
}
void post(const JsonDocument&d){std::string s;serializeJson(d,s);webServer.body=s;webServer.status=0;handleSettingsProfiles(true);assert(!settingsWritePreparing&&!settingsWriteInProgress);}
int main(int argc,char**argv){
 if(argc>2){std::ifstream input(argv[2]);std::string json((std::istreambuf_iterator<char>(input)),std::istreambuf_iterator<char>());JsonDocument values;assert(!deserializeJson(values,json));assert(SettingsProfiles::validValues(values.as<JsonVariantConst>()));std::cout<<"Actual configuration form matches preset allowlist\n";return 0;}
 if(argc>1){
  auto values=fixture();JsonDocument d;auto html=settingsProfilesUi(false);
  d["html"]=JsonString(html.c_str(),false);d["script"]=settingsProfilesEditorScript();d["values"]=values;
  SettingsProfiles::fieldNames(d["fields"].to<JsonArray>());
  std::string out;serializeJson(d,out);std::cout<<out;return 0;
 }
 auto f=fixture();f["windWarning"]=false;f["windWarningThreshold"]="60";assert(SettingsProfiles::validValues(f.as<JsonVariantConst>()));
 assert(!SettingsProfiles::validValues(JsonVariantConst()));
 JsonDocument extra;extra.set(f);extra["wifiPassword"]="MUST NOT BE SAVED";assert(!SettingsProfiles::validValues(extra.as<JsonVariantConst>()));
 extra.set(f);extra.remove("radius");assert(!SettingsProfiles::validValues(extra.as<JsonVariantConst>()));
 for(const char*v:{"nan","inf","101","","12junk"," 5"}){extra.set(f);extra["radius"]=v;assert(!SettingsProfiles::validValues(extra.as<JsonVariantConst>()));}
 extra.set(f);extra["siteName"]="<script> & Büro";extra["siteLat"]="51.795940";extra["siteLon"]="6.145030";assert(SettingsProfiles::validValues(extra.as<JsonVariantConst>()));
 SettingsProfiles p;
 for(int i=0;i<8;++i)assert(p.change("new",0,("Preset "+std::to_string(i)).c_str(),extra.as<JsonVariantConst>()));
 // Maximum-length names/text and all eight profiles still fit compact storage.
 SettingsProfiles worst;JsonDocument maxValues;maxValues.set(f);
 std::string longName;for(int j=0;j<47;++j)longName+="🌲";
 maxValues["siteName"]=longName+"X";
#if FLIGHTWALL_HAS_MATRIX
 maxValues["customText"]=std::string(128,'X');
#endif
 for(int i=0;i<8;++i)assert(worst.change("new",0,(longName+std::to_string(i)).c_str(),maxValues.as<JsonVariantConst>()));
 assert(!worst.encodeStorage().failed()&&worst.encodeStorage().length()<=8192);
 auto baseline=p.encode();assert(!p.change("new",0,"Too many",f.as<JsonVariantConst>()));
 assert(!p.change("rename",1,"Preset 0",JsonVariantConst()));assert(!p.change("rename",-1,"Invalid",JsonVariantConst()));
 assert(!p.change("rename",0," ",JsonVariantConst()));assert(!p.change("overwrite",0,"",JsonVariantConst()));
 auto compact=p.encodeStorage();assert(!compact.failed()&&compact.length()<8192);SettingsProfiles loaded;
 assert(loaded.decodeStorage(compact.c_str(),compact.length()));assert(std::string(loaded.encode().c_str())==baseline.c_str());
 JsonDocument oldWind;assert(!deserializeJson(oldWind,baseline.c_str()));
 for(JsonObject row:oldWind.as<JsonArray>()){row["values"].remove("windWarning");row["values"].remove("windWarningThreshold");}
 SettingsProfiles windMigrated;assert(windMigrated.assign(oldWind.as<JsonVariantConst>()));
 assert(windMigrated.profiles()[0]["values"]["windWarning"]==false);
 assert(windMigrated.profiles()[0]["values"]["windWarningThreshold"]=="60");
 // Older public and compact profiles lack the radius and unicorn options.
#if FLIGHTWALL_HAS_MATRIX
 JsonDocument legacy;assert(!deserializeJson(legacy,baseline.c_str()));
 for(JsonObject profile:legacy.as<JsonArray>()) {
  profile["values"].remove("radarShowRadius");profile["values"].remove("christmasUnicorn");
  profile["values"].remove("matrixPageProfile");
  profile["values"].remove("aircraftFinder");
  profile["values"].remove("quietMatrixMode");
  profile["values"].remove("airportBoard");profile["values"].remove("airportBoardCode");
 }
 SettingsProfiles migrated;assert(migrated.assign(legacy.as<JsonVariantConst>()));
 assert(migrated.profiles()[0]["values"]["radarShowRadius"].as<bool>());
 assert(migrated.profiles()[0]["values"]["christmasUnicorn"]==false);
 JsonDocument oldCompact;assert(!deserializeJson(oldCompact,compact.c_str()));
 auto keys=oldCompact["fields"].as<JsonArray>();
 for(const char *field:{"radarShowRadius","christmasUnicorn","airportBoard","airportBoardCode","quietMatrixMode","aircraftFinder","matrixPageProfile"}){
  for(size_t i=0;i<keys.size();++i) if(!strcmp(keys[i].as<const char*>(),field)){
   keys.remove(i);for(JsonArray row:oldCompact["rows"].as<JsonArray>())row.remove(i+1);break;
  }
 }
 std::string oldJson;serializeJson(oldCompact,oldJson);
 assert(migrated.decodeStorage(oldJson.c_str(),oldJson.size()));
 assert(std::string(migrated.encodeStorage().c_str())==compact.c_str());
 legacy[0]["values"]["radarShowRadius"]="true";assert(!migrated.assign(legacy.as<JsonVariantConst>()));
 legacy[0]["values"].remove("radarShowRadius");legacy[0]["values"].remove("radius");assert(!migrated.assign(legacy.as<JsonVariantConst>()));
#endif
 assert(!loaded.decodeStorage("{}",2));assert(std::string(loaded.encode().c_str())==baseline.c_str());
 assert(!loaded.decode("[]",SettingsProfiles::MaxBytes+1));
 failAllocation=true;assert(!p.change("rename",0,"OOM",JsonVariantConst()));failAllocation=false;assert(std::string(p.encode().c_str())==baseline.c_str());
 assert(p.change("rename",0,"<b> & Büro",JsonVariantConst()));
 assert(p.change("overwrite",0,"ignored",f.as<JsonVariantConst>()));assert(p.change("delete",0,"",JsonVariantConst()));
 JsonDocument req;req["action"]="new";req["index"]=0;req["name"]="Radar";req["values"]=f;
 webServer.auth=false;post(req);assert(webServer.status==401&&preferences.writes==0);webServer.auth=true;
 webServer.flag="";post(req);assert(webServer.status==400&&preferences.writes==0);webServer.flag="1";
 preferences.fail=true;post(req);assert(webServer.status==503&&settingsProfiles().profiles().size()==0);preferences.fail=false;
 busy=true;post(req);assert(webServer.status==503&&preferences.writes==0);busy=false;
 post(req);assert(webServer.status==200&&preferences.writes==1&&settingsProfiles().profiles().size()==1);
 const auto priorMemory=std::string(settingsProfiles().encode().c_str());
 preferences.fail=true;req["action"]="rename";req["name"]="New name";post(req);
 assert(webServer.status==503&&std::string(settingsProfiles().encode().c_str())==priorMemory&&webServer.response.find("write_data")!=std::string::npos);
 handleSettingsProfiles(false);JsonDocument diagnosis;assert(!deserializeJson(diagnosis,webServer.response));
 assert(std::string(diagnosis["storage_diagnostic"]["backend"].as<const char*>())=="filesystem");
 preferences.fail=false;assert(preferences.writes==1);req["action"]="new";
 auto saved=preferences.blob;SettingsProfiles reboot;assert(reboot.decodeStorage(saved.c_str(),saved.size()));assert(reboot.profiles().size()==1);
 req["values"]["otaDisable"]=true;post(req);assert(webServer.status==400&&preferences.writes==1&&preferences.blob==saved);req["values"]=f;
 req["action"]="rename";req["name"]="Night";post(req);assert(webServer.status==200&&std::string(settingsProfiles().profiles()[0]["name"].as<const char*>())=="Night");
 req["action"]="delete";post(req);assert(webServer.status==200&&settingsProfiles().profiles().size()==0);
 std::cout<<"Settings profiles: strict complete allowlist, secrets rejected, 8 presets, precision, PSRAM/OOM, compact storage/reboot, HTTP auth/errors, filesystem rollback and CRUD passed\n";
}
'''
with tempfile.TemporaryDirectory(prefix='flightwall-presets-') as tmp:
 p=Path(tmp);(p/'test.cpp').write_text(code)
 args=['c++','-std=c++11','-DPROGMEM=','-Wall','-Wextra','-pedantic','-pthread','-fsanitize=address,undefined','-I'+str(root/'tools/test_support/profile_storage'),'-DARDUINOJSON_ENABLE_ARDUINO_STRING=0','-DARDUINOJSON_ENABLE_ARDUINO_STREAM=0','-DARDUINOJSON_ENABLE_ARDUINO_PRINT=0','-I'+str(root/'tools/test_support'),'-I'+str(root/'include'),'-I'+str(root/'.pio/libdeps/adafruit_matrixportal_esp32s3/ArduinoJson/src'),str(p/'test.cpp'),str(root/'src/SettingsProfiles.cpp'),str(root/'src/SettingsProfilesUi.cpp'),str(root/'src/TemporaryPsram.cpp'),'-o',str(p/'test')]
 for matrix,height in ((0,32),(1,32),(1,64)):
  subprocess.run(args+[f'-DFLIGHTWALL_HAS_MATRIX={matrix}',f'-DFLIGHTWALL_MATRIX_HEIGHT={height}'],check=True);subprocess.run([str(p/'test')],check=True)
  if args_cli.fixtures:
   args_cli.fixtures.mkdir(parents=True,exist_ok=True)
   (args_cli.fixtures/f'{matrix}-{height}.json').write_text(subprocess.check_output([str(p/'test'),'fixture'],text=True))

  if args_cli.forms:
   subprocess.run([str(p/'test'),'validate',str(args_cli.forms/f'{matrix}-{height}.json')],check=True)
