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
struct Prefs { bool fail=false;int writes=0;std::string blob,pending; } preferences;
esp_err_t openError=ESP_OK,readError=ESP_OK,setError=ESP_OK,commitError=ESP_OK,statsError=ESP_OK;
int openHandles=0;
const char *esp_err_to_name(esp_err_t e){
 switch(e){case ESP_OK:return "ESP_OK";case ESP_ERR_NVS_NOT_FOUND:return "ESP_ERR_NVS_NOT_FOUND";
 case ESP_ERR_NVS_NOT_ENOUGH_SPACE:return "ESP_ERR_NVS_NOT_ENOUGH_SPACE";
 case ESP_ERR_NVS_READ_ONLY:return "ESP_ERR_NVS_READ_ONLY";case ESP_ERR_FLASH_OP_FAIL:return "ESP_ERR_FLASH_OP_FAIL";
 case ESP_ERR_NVS_TYPE_MISMATCH:return "ESP_ERR_NVS_TYPE_MISMATCH";default:return "ESP_FAIL";}
}
esp_err_t nvs_open(const char*ns,nvs_open_mode_t mode,nvs_handle_t*h){assert(std::string(ns)=="flightwall"&&mode==NVS_READWRITE);if(openError)return openError;*h=1;++openHandles;return ESP_OK;}
void nvs_close(nvs_handle_t h){assert(h==1&&openHandles==1);--openHandles;}
esp_err_t nvs_get_blob(nvs_handle_t h,const char*k,void*out,size_t*n){assert(h==1&&std::string(k)=="setProfiles"&&!out);if(readError)return readError;if(preferences.blob.empty())return ESP_ERR_NVS_NOT_FOUND;*n=preferences.blob.size();return ESP_OK;}
esp_err_t nvs_set_blob(nvs_handle_t h,const char*k,const void*p,size_t n){assert(h==1&&std::string(k)=="setProfiles");if(setError)return setError;if(preferences.fail)return ESP_ERR_NVS_NOT_ENOUGH_SPACE;preferences.pending.assign(static_cast<const char*>(p),n);return ESP_OK;}
esp_err_t nvs_commit(nvs_handle_t h){assert(h==1);if(commitError)return commitError;preferences.blob=preferences.pending;++preferences.writes;return ESP_OK;}
esp_err_t nvs_get_stats(const char*part,nvs_stats_t*out){assert(!part);if(statsError)return statsError;*out={110,400,510,3};return ESP_OK;}
SettingsProfileNvs::Diagnostic settingsProfileNvsDiagnostic;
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
  bool found=false;for(const char*s:{"0","1","2","10","50","1000","0.8","normal","dot","full","off","footer","de","00:00",""}){
   v.set(s);if(SettingsProfiles::fieldValue(k,v.as<JsonVariantConst>())){o[k]=s;found=true;break;}}
  assert(found);
 }
#if FLIGHTWALL_HAS_MATRIX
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
 auto f=fixture();assert(SettingsProfiles::validValues(f.as<JsonVariantConst>()));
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
 assert(settingsProfileNvsDiagnostic.attempted&&settingsProfileNvsDiagnostic.error==ESP_OK&&openHandles==0);
 const auto priorMemory=std::string(settingsProfiles().encode().c_str());
 req["action"]="rename";req["name"]="New name";
 for(int failure=0;failure<4;++failure){
  if(failure==0)openError=ESP_ERR_NVS_READ_ONLY;
  if(failure==1)readError=ESP_ERR_NVS_TYPE_MISMATCH;
  if(failure==2)setError=ESP_ERR_NVS_NOT_ENOUGH_SPACE;
  if(failure==3)commitError=ESP_ERR_FLASH_OP_FAIL;
  post(req);assert(webServer.status==503&&openHandles==0);
  assert(std::string(settingsProfiles().encode().c_str())==priorMemory);
  const char*step[]={"nvs_open","nvs_get_blob_size","nvs_set_blob","nvs_commit"};
  const char*error[]={"ESP_ERR_NVS_READ_ONLY","ESP_ERR_NVS_TYPE_MISMATCH","ESP_ERR_NVS_NOT_ENOUGH_SPACE","ESP_ERR_FLASH_OP_FAIL"};
  assert(webServer.response.find(step[failure])!=std::string::npos&&webServer.response.find(error[failure])!=std::string::npos);
  assert(webServer.response.find("NVS entries used/free/total: 110/400/510")!=std::string::npos);
  handleSettingsProfiles(false);JsonDocument diagnosis;assert(!deserializeJson(diagnosis,webServer.response));
  assert(std::string(diagnosis["nvs_diagnostic"]["last_write"]["step"].as<const char*>())==step[failure]);
  assert(diagnosis["nvs_diagnostic"]["last_write"]["requested_bytes"].as<size_t>()>0);
  if(failure<=1)assert(diagnosis["nvs_diagnostic"]["last_write"]["previous_bytes"].isUnbound());
  else assert(diagnosis["nvs_diagnostic"]["last_write"]["previous_bytes"].as<size_t>()==preferences.blob.size());
  openError=readError=setError=commitError=ESP_OK;
 }
 // A failed statistics query must not replace the original write error or invent free space.
 statsError=ESP_ERR_FLASH_OP_FAIL;setError=ESP_ERR_NVS_NOT_ENOUGH_SPACE;
 post(req);assert(webServer.response.find("ESP_ERR_NVS_NOT_ENOUGH_SPACE")!=std::string::npos&&webServer.response.find("nvs_get_stats: ESP_ERR_FLASH_OP_FAIL")!=std::string::npos);
 handleSettingsProfiles(false);JsonDocument statsFailure;assert(!deserializeJson(statsFailure,webServer.response));
 assert(statsFailure["nvs_diagnostic"]["current"]["free_entries"].isUnbound());
 statsError=setError=ESP_OK;assert(preferences.writes==1);
 req["action"]="new";
 auto saved=preferences.blob;SettingsProfiles reboot;assert(reboot.decodeStorage(saved.c_str(),saved.size()));assert(reboot.profiles().size()==1);
 req["values"]["otaDisable"]=true;post(req);assert(webServer.status==400&&preferences.writes==1&&preferences.blob==saved);req["values"]=f;
 req["action"]="rename";req["name"]="Night";post(req);assert(webServer.status==200&&std::string(settingsProfiles().profiles()[0]["name"].as<const char*>())=="Night");
 req["action"]="delete";post(req);assert(webServer.status==200&&settingsProfiles().profiles().size()==0);
 std::cout<<"Settings profiles: strict complete allowlist, secrets rejected, 8 presets, precision, PSRAM/OOM, compact NVS/reboot, HTTP auth/errors, exact NVS open/read/write/commit diagnostics and CRUD passed\n";
}
'''
with tempfile.TemporaryDirectory(prefix='flightwall-presets-') as tmp:
 p=Path(tmp);(p/'test.cpp').write_text(code)
 (p/'esp_err.h').write_text("#pragma once\nusing esp_err_t=int;\nconstexpr int ESP_OK=0,ESP_ERR_NVS_NOT_FOUND=0x1102,ESP_ERR_NVS_TYPE_MISMATCH=0x1103,ESP_ERR_NVS_READ_ONLY=0x1104,ESP_ERR_NVS_NOT_ENOUGH_SPACE=0x1105,ESP_ERR_FLASH_OP_FAIL=0x6001;\nconst char *esp_err_to_name(esp_err_t);\n")
 (p/'nvs.h').write_text("#pragma once\n#include <cstddef>\n#include <esp_err.h>\nusing nvs_handle_t=unsigned;enum nvs_open_mode_t{NVS_READONLY,NVS_READWRITE};struct nvs_stats_t{size_t used_entries,free_entries,total_entries,namespace_count;};\nesp_err_t nvs_open(const char*,nvs_open_mode_t,nvs_handle_t*);void nvs_close(nvs_handle_t);esp_err_t nvs_get_blob(nvs_handle_t,const char*,void*,size_t*);esp_err_t nvs_set_blob(nvs_handle_t,const char*,const void*,size_t);esp_err_t nvs_commit(nvs_handle_t);esp_err_t nvs_get_stats(const char*,nvs_stats_t*);\n")

 args=['c++','-std=c++11','-DPROGMEM=','-Wall','-Wextra','-pedantic','-pthread','-fsanitize=address,undefined','-I'+str(p),'-DARDUINOJSON_ENABLE_ARDUINO_STRING=0','-DARDUINOJSON_ENABLE_ARDUINO_STREAM=0','-DARDUINOJSON_ENABLE_ARDUINO_PRINT=0','-I'+str(root/'tools/test_support'),'-I'+str(root/'include'),'-I'+str(root/'.pio/libdeps/adafruit_matrixportal_esp32s3/ArduinoJson/src'),str(p/'test.cpp'),str(root/'src/SettingsProfiles.cpp'),str(root/'src/SettingsProfilesUi.cpp'),str(root/'src/TemporaryPsram.cpp'),'-o',str(p/'test')]
 for matrix,height in ((0,32),(1,32),(1,64)):
  subprocess.run(args+[f'-DFLIGHTWALL_HAS_MATRIX={matrix}',f'-DFLIGHTWALL_MATRIX_HEIGHT={height}'],check=True);subprocess.run([str(p/'test')],check=True)
  if args_cli.fixtures:
   args_cli.fixtures.mkdir(parents=True,exist_ok=True)
   (args_cli.fixtures/f'{matrix}-{height}.json').write_text(subprocess.check_output([str(p/'test'),'fixture'],text=True))

  if args_cli.forms:
   subprocess.run([str(p/'test'),'validate',str(args_cli.forms/f'{matrix}-{height}.json')],check=True)
