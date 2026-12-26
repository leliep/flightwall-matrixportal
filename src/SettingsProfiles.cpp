#include "SettingsProfiles.hpp"
#include "SiteName.hpp"
#include "AirportBoard.hpp"
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace {
struct Field { const char *name; const char *choices; double low, high; bool integer; };
// choices: ! checkbox, # number, @ time, * bounded text, otherwise | enums.
const Field fields[] = {
 {"windWarning","!",0,0,false}, {"windWarningThreshold","#",1,300,true},
 {"uiLanguage","de|en",0,0,false}, {"statusLedBrightness","0|1|2",0,0,false},
 {"radius","#",1,100,false}, {"maximumAltitude","#",1000,100000,true},
 {"farElevation","#",10,45,false}, {"quietHours","!",0,0,false},
 {"quietStart","@",0,0,false}, {"quietEnd","@",0,0,false},
 {"routesEnabled","!",0,0,false}, {"adsbDbFallback","!",0,0,false},
 {"hideSport","!",0,0,false}, {"altitudeFilter","!",0,0,false},
 {"radarTrails","!",0,0,false}, {"radarHideGround","!",0,0,false},
 {"radarSweepInterval","0|1|2|3|4|5|6|7|8|9|10",0,0,false}, {"radarSweepDuration","#",0.8,4,false},
 {"radarSweepStyle","dot|line",0,0,false},
 {"siteName","*",0,192,false}, {"siteLat","#",-90,90,false},
 {"siteLon","#",-180,180,false}, {"observerElevation","#",-500,9000,false},
 {"viewHeading","#",0,359,false},
#if FLIGHTWALL_HAS_MATRIX
 {"radarShowRadius","!",0,0,false}, {"display","!",0,0,false}, {"environmentIdle","!",0,0,false},
 {"aircraftFinder","!",0,0,false}, {"matrixPageProfile","classic|simple",0,0,false},
 {"quietMatrixMode","off|dim",0,0,false},
 {"airportBoard","!",0,0,false}, {"airportBoardCode","*",0,4,false},
 {"matrixRain","!",0,0,false}, {"christmasIdle","!",0,0,false},
 {"christmasPterosaur","!",0,0,false}, {"christmasUnicorn","!",0,0,false}, {"bootShowIp","!",0,0,false},
 {"matrixOrientation","auto|normal|180",0,0,false}, {"matrixAutoInvert","!",0,0,false},
 {"brightnessButtonsEnabled","!",0,0,false}, {"matrixReducedWidth","!",0,0,false},
 {"autoLight","!",0,0,false}, {"brightness","0|1|2|3|4|5|6",0,0,false},
 {"lowLux","#",1,500,false}, {"highLux","#",50,50000,false},
 {"customText","*",0,128,false}, {"customScrollSpeed","0|1|2",0,0,false},
 {"smooth","!",0,0,false},
#if FLIGHTWALL_MATRIX_HEIGHT == 64
 {"matrixLayout","full|split",0,0,false}, {"matrixIdleRadar","off|lower|full",0,0,false},
 {"matrixRadarLabels","footer|sidebar",0,0,false},
#else
 {"radarIdleEnabled","!",0,0,false},
#endif
#endif
};
bool text(JsonVariantConst v, size_t max, bool nonempty=false) {
 if (!v.is<const char*>()) return false;
 const JsonString s=v.as<JsonString>();
 if ((nonempty&&!s.size())||s.size()>max||std::strlen(s.c_str())!=s.size()) return false;
 for (size_t i=0;i<s.size();++i) if(static_cast<unsigned char>(s.c_str()[i])<32||s.c_str()[i]==127)return false;
 return true;
}
bool valueFor(const Field &f, JsonVariantConst v) {
 if (!std::strcmp(f.choices,"!")) return v.is<bool>();
 if (!text(v,static_cast<size_t>(!std::strcmp(f.choices,"*")?f.high:128)))return false;
 const char *s=v.as<const char*>();
 if (!std::strcmp(f.choices,"*")) {
   if (!std::strcmp(f.name,"siteName"))return validSiteName(s,std::strlen(s));
   return true;
 }
 if (!std::strcmp(f.choices,"#")) {
   if (!*s || *s==' ' || *s=='\t')return false;
   char *end=nullptr;double n=std::strtod(s,&end);
   return end!=s&&!*end&&std::isfinite(n)&&n>=f.low&&n<=f.high&&(!f.integer||std::floor(n)==n);
 }
 if (!std::strcmp(f.choices,"@"))return std::strlen(s)==5&&s[2]==':'&&s[0]>='0'&&s[0]<='2'&&s[1]>='0'&&s[1]<='9'&&s[3]>='0'&&s[3]<='5'&&s[4]>='0'&&s[4]<='9'&&((s[0]-'0')*10+s[1]-'0')<24;
 for (const char *p=f.choices;*p;) {
  const char *end=std::strchr(p,'|');size_t n=end?size_t(end-p):std::strlen(p);
  if(std::strlen(s)==n&&!std::strncmp(s,p,n))return true;
  if(!end)break;
  p=end+1;
 }
 return false;
}
bool nameValid(const char *name) {
 if(!name||!*name||!validSiteName(name,std::strlen(name)))return false;
 return name[0]!=' '&&name[std::strlen(name)-1]!=' ';
}
}
bool SettingsProfiles::fieldValue(const char *name, JsonVariantConst v) {
#if FLIGHTWALL_HAS_MATRIX
 if (!std::strcmp(name,"airportBoardCode")) {
  const auto code = v.as<JsonString>();
  return AirportBoard::packCode(code.c_str(), code.size()) != 0;
 }
#endif
 for (const auto &f:fields)if(!std::strcmp(f.name,name))return valueFor(f,v);
#if FLIGHTWALL_HAS_MATRIX
 for(int i=0;i<8;++i){
  char key[16];std::snprintf(key,sizeof(key),"page%dOn",i);if(!std::strcmp(name,key))return v.is<bool>();
  std::snprintf(key,sizeof(key),"page%dSec",i);if(!std::strcmp(name,key))return valueFor({key,"#",2,60,true},v);
  std::snprintf(key,sizeof(key),"order%d",i);if(!std::strcmp(name,key))return valueFor({key,"0|1|2|3|4|5|6|7",0,0,false},v);
 }
#endif
 return false;
}
bool SettingsProfiles::validValues(JsonVariantConst value) {
 if(!value.is<JsonObjectConst>())return false;
 auto o=value.as<JsonObjectConst>();size_t expected=sizeof(fields)/sizeof(fields[0]);
#if FLIGHTWALL_HAS_MATRIX
 expected+=24;
#endif
 if(o.size()!=expected)return false;
 for(JsonPairConst p:o)if(!fieldValue(p.key().c_str(),p.value()))return false;
 // Exact size + allowlist makes every eligible control mandatory.
#if FLIGHTWALL_HAS_MATRIX
 bool used[8]={};bool any=false;
 for(int i=0;i<8;++i){char k[16];std::snprintf(k,sizeof(k),"order%d",i);int n=std::atoi(o[k].as<const char*>());if(used[n])return false;used[n]=true;
 std::snprintf(k,sizeof(k),"page%dOn",i);any|=o[k].as<bool>();}
 if(!any)return false;
 if(std::strtod(o["highLux"].as<const char*>(),nullptr)<=std::strtod(o["lowLux"].as<const char*>(),nullptr))return false;
#endif
 return true;
}
bool SettingsProfiles::valid(JsonVariantConst value) {
 if(!value.is<JsonArrayConst>())return false;
 auto a=value.as<JsonArrayConst>();if(a.size()>Limit)return false;
 for(size_t i=0;i<a.size();++i){auto p=a[i];if(!p.is<JsonObjectConst>()||p.size()!=2||!text(p["name"],192,true)||!nameValid(p["name"].as<const char*>())||!validValues(p["values"]))return false;
 for(size_t j=0;j<i;++j)if(!std::strcmp(a[j]["name"].as<const char*>(),p["name"].as<const char*>()))return false;}
 return true;
}
bool SettingsProfiles::assign(JsonVariantConst value) {
 if(measureJson(value)>MaxBytes)return false;
 JsonDocument stage(&temporaryJsonAllocator());stage.set(value);
 if(stage.is<JsonArray>()) for(JsonObject profile:stage.as<JsonArray>())if(profile["values"].is<JsonObject>()){
   auto values=profile["values"].as<JsonObject>();
   if(values["windWarning"].isUnbound())values["windWarning"]=false;
   if(values["windWarningThreshold"].isUnbound())values["windWarningThreshold"]="60";
 }
#if FLIGHTWALL_HAS_MATRIX
 // Older backups/compact files predate this optional display control.
 // Only these known missing fields get defaults; all other validation stays strict.
 if(stage.is<JsonArray>()) for(JsonObject profile:stage.as<JsonArray>()) {
   if(profile["values"].is<JsonObject>()) {
     auto values=profile["values"].as<JsonObject>();
     if(values["radarShowRadius"].isUnbound()) values["radarShowRadius"]=true;
     if(values["christmasUnicorn"].isUnbound()) values["christmasUnicorn"]=false;
     if(values["matrixPageProfile"].isUnbound()) values["matrixPageProfile"]="classic";
     if(values["aircraftFinder"].isUnbound()) values["aircraftFinder"]=false;
     if(values["quietMatrixMode"].isUnbound()) values["quietMatrixMode"]="off";
     if(values["airportBoard"].isUnbound()) values["airportBoard"]=false;
     if(values["airportBoardCode"].isUnbound()) values["airportBoardCode"]="DUS";
   }
 }
#endif
 if(stage.overflowed()||measureJson(stage)>MaxBytes||!valid(stage.as<JsonVariantConst>()))return false;
 using std::swap;swap(data_,stage);return true;
}
bool SettingsProfiles::decode(const char *json,size_t bytes) {
 if(!json||!bytes||bytes>MaxBytes)return false;
 JsonDocument stage(&temporaryJsonAllocator());
 if(deserializeJson(stage,json,bytes)||stage.overflowed())return false;
 return assign(stage.as<JsonVariantConst>());
}
bool SettingsProfiles::change(const char *action,int index,const char *name,JsonVariantConst values) {
 JsonDocument stage(&temporaryJsonAllocator());stage.set(data_);auto a=stage.as<JsonArray>();
 if(!std::strcmp(action,"new")){
  if(a.size()>=Limit)return false;
  auto p=a.add<JsonObject>();p["name"]=JsonString(name?name:"",false);p["values"]=values;
 }else{
  if(index<0||static_cast<size_t>(index)>=a.size())return false;
  if(!std::strcmp(action,"delete"))a.remove(index);
  else if(!std::strcmp(action,"rename"))a[index]["name"]=JsonString(name?name:"",false);
  else if(!std::strcmp(action,"overwrite"))a[index]["values"]=values;
  else return false;
 }
 if(stage.overflowed())return false;
 return assign(stage.as<JsonVariantConst>());
}
PsramBuffer SettingsProfiles::encode() const {PsramBuffer out;serializeJson(data_,out);return out;}

void SettingsProfiles::fieldNames(JsonArray names) {
 for(const auto &f:fields)names.add(f.name);
#if FLIGHTWALL_HAS_MATRIX
 for(int i=0;i<8;++i){char k[16];for(const char *pattern:{"page%dOn","page%dSec","order%d"}){std::snprintf(k,sizeof(k),pattern,i);names.add(JsonString(k,false));}}
#endif
}

// Store field names once, with ordered rows, to protect the small NVS partition.
// Public backups retain the self-describing objects; decimal strings round-trip.
PsramBuffer SettingsProfiles::encodeStorage() const {
 JsonDocument d(&temporaryJsonAllocator());d["version"]=1;
 auto keys=d["fields"].to<JsonArray>();fieldNames(keys);
 auto rows=d["rows"].to<JsonArray>();
 for(JsonObjectConst p:profiles()){
  auto row=rows.add<JsonArray>();row.add(p["name"]);
  for(const char *key:keys)row.add(p["values"][key]);
 }
 PsramBuffer out;
 if(d.overflowed()||measureJson(d)>8192)out.reserve(PsramBuffer::maximumSize+1);
 else serializeJson(d,out);
 return out;
}
bool SettingsProfiles::decodeStorage(const char *json,size_t bytes) {
 if(!json||!bytes||bytes>8192)return false;
 JsonDocument d(&temporaryJsonAllocator()),expanded(&temporaryJsonAllocator());
 if(deserializeJson(d,json,bytes)||d.overflowed()||(!d["version"].is<int>()||d["version"].as<int>()!=1)||d.size()!=3||!d["fields"].is<JsonArrayConst>()||!d["rows"].is<JsonArrayConst>())return false;
 auto keys=d["fields"].as<JsonArrayConst>();auto rows=d["rows"].as<JsonArrayConst>();
 if(keys.size()>100||rows.size()>Limit)return false;
 auto all=expanded.to<JsonArray>();
 for(JsonVariantConst raw:rows){
  if(!raw.is<JsonArrayConst>()||raw.size()!=keys.size()+1)return false;
  auto p=all.add<JsonObject>();p["name"]=raw[0];auto values=p["values"].to<JsonObject>();
  size_t i=1;for(JsonVariantConst key:keys){if(!key.is<const char*>()||!values[key.as<const char*>()].isUnbound())return false;values[key.as<const char*>()]=raw[i++];}
 }
 if(expanded.overflowed())return false;
 return assign(expanded.as<JsonVariantConst>());
}
