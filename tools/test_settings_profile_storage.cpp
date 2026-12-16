#include "SettingsProfileStorage.hpp"
#include "FakeStorage.hpp"
#include <esp_heap_caps.h>
#include <cassert>
#include <cstdlib>
#include <fstream>
#include <iostream>
FakeProfileStorage::State FakeProfileStorage::state;
FakeFilesystem FFat, LittleFS;
bool failAllocation=false;
void *heap_caps_realloc(void*p,size_t n,uint32_t caps){assert(caps==(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));return failAllocation?nullptr:std::realloc(p,n);}
void *heap_caps_malloc(size_t n,uint32_t caps){return heap_caps_realloc(nullptr,n,caps);}
void heap_caps_free(void*p){std::free(p);}
using namespace SettingsProfileStorage;
auto &hardware=FakeProfileStorage::state;
std::string plain(const SettingsProfiles&p){return p.encode().c_str();}
std::string compact(const SettingsProfiles&p){return p.encodeStorage().c_str();}
JsonDocument diagnosis(){JsonDocument d;appendDiagnostic(d.to<JsonObject>());return d;}
void clean(){hardware=FakeProfileStorage::State{};hardware.files["/flightwall-lookup-0.json"]="keep lookups";SettingsProfiles p;assert(load(p));}
void intact(){assert(hardware.formats==0&&hardware.nvsPayloadWrites==0&&hardware.unrelated=="keep all other NVS settings"&&hardware.files.at("/flightwall-lookup-0.json")=="keep lookups"&&!hardware.mounted&&!hardware.filesOpen&&!hardware.nvsOpen);}
int main(int argc,char**argv){
 assert(argc==2||argc==3);std::ifstream input(argv[1]);std::string fixture((std::istreambuf_iterator<char>(input)),{});JsonDocument model;assert(!deserializeJson(model,fixture));JsonVariantConst values=model["values"];
 if(argc==3){
  std::ifstream saved(argv[2]);std::string json((std::istreambuf_iterator<char>(saved)),{});JsonDocument source;assert(!deserializeJson(source,json));
  SettingsProfiles live,restored;assert(live.assign(source["profiles"]));clean();hardware.legacy=compact(live);
  assert(load(restored)&&compact(restored)==compact(live)&&hardware.legacy.empty());
  SettingsProfiles boot;assert(load(boot)&&compact(boot)==compact(live));intact();
  std::cout<<"Actual saved profiles: exact migration and reload passed\n";return 0;
 }
 SettingsProfiles old,next;assert(old.change("new",0,"Original",values));assert(next.assign(old.profiles()));assert(next.change("rename",0,"Renamed",JsonVariantConst()));
 clean();SettingsProfiles reused;assert(reused.assign(old.profiles()));assert(load(reused)&&reused.profiles().size()==0);
 hardware.legacy=compact(old);SettingsProfiles migrated;
 assert(load(migrated)&&plain(migrated)==plain(old)&&hardware.legacy.empty()&&hardware.erases==1);
 assert(hardware.commits==1);auto d=diagnosis();assert(d["backend"]=="filesystem"&&!d["migration_pending"].as<bool>());
 SettingsProfiles reboot;assert(load(reboot)&&plain(reboot)==plain(old));intact();
 // A full/unwritable NVS payload area cannot prevent profile CRUD in files.
 for(int i=1;i<8;++i)assert(reboot.change("new",0,("Preset "+std::to_string(i)).c_str(),values));
 assert(save(reboot));assert(reboot.change("overwrite",0,"",values));assert(save(reboot));
 assert(reboot.change("rename",0,"Different",JsonVariantConst()));assert(save(reboot));
 assert(reboot.change("delete",2,"",JsonVariantConst()));assert(save(reboot));
 SettingsProfiles again;assert(load(again)&&plain(again)==plain(reboot));intact();
 // Deleting the final profile must persist an authoritative empty list.
 while(reboot.profiles().size())assert(reboot.change("delete",0,"",JsonVariantConst()));
 assert(save(reboot));hardware.legacy=compact(old);assert(load(again)&&again.profiles().size()==0&&hardware.legacy.empty());intact();
 // Maximum length fields / all eight profiles fit the old bounded payload format.
 SettingsProfiles worst;JsonDocument largest;largest.set(values);
 std::string label;for(int i=0;i<47;++i)label+="🌲";largest["siteName"]=label+"X";
#if FLIGHTWALL_HAS_MATRIX
 largest["customText"]=std::string(128,'X');
#endif
 for(int i=0;i<8;++i)assert(worst.change("new",0,(label+std::to_string(i)).c_str(),largest.as<JsonVariantConst>()));
 assert(save(worst));assert(load(again)&&plain(again)==plain(worst));intact();
 // Every possible partial record write (header, payload and commit footer).
 clean();assert(save(old));const auto baseline=hardware.files;
 const size_t recordSize=32+compact(next).size()+16;
 for(size_t cut=0;cut<=recordSize;++cut){
  hardware.files=baseline;hardware.writeBudget=cut;
  const bool saved=save(next);assert(saved==(cut==recordSize));
  hardware.writeBudget=std::numeric_limits<size_t>::max();SettingsProfiles recovered;
  assert(load(recovered));assert(plain(recovered)==plain(saved?next:old));intact();
 }
 // Bad new record / missing commit footer / CRC failure fall back to the prior slot.
 clean();assert(save(old));assert(save(next));d=diagnosis();int slot=d["active_slot"];
 const std::string path=std::string("/flightwall-profiles-")+std::to_string(slot)+".bin";
 auto complete=hardware.files[path];hardware.files[path].back()^=1;assert(load(again)&&plain(again)==plain(old));
 hardware.files[path]=complete.substr(0,complete.size()-16);assert(load(again)&&plain(again)==plain(old));
 hardware.files[path]=complete;hardware.files[path][35]^=1;assert(load(again)&&plain(again)==plain(old));intact();
 // Mount failure must retain valid legacy data and never format or erase it.
 clean();hardware.legacy=compact(old);hardware.mountFailure=true;
 assert(load(again)&&plain(again)==plain(old));assert(!save(next)&&!hardware.legacy.empty());
 d=diagnosis();assert(d["migration_pending"]==true&&d["backend"]=="nvs-legacy");
 hardware.mountFailure=false;assert(save(next)&&hardware.legacy.empty());assert(load(again)&&plain(again)==plain(next));intact();
 // Failure during migration cannot remove the NVS source. Retry can succeed.
 clean();hardware.legacy=compact(old);hardware.writeBudget=40;
 assert(load(again)&&plain(again)==plain(old)&&hardware.legacy==compact(old)&&hardware.erases==0);
 hardware.writeBudget=std::numeric_limits<size_t>::max();
 // A partial file now exists: load uses NVS but does not silently overwrite it.
 assert(load(again)&&plain(again)==plain(old)&&!hardware.legacy.empty());
 assert(!save(old));assert(save(old,true));assert(hardware.legacy.empty());intact();
 // Do not clean NVS after unreadable/corrupt filesystem data. Explicit restore is allowed.
 clean();hardware.legacy=compact(old);hardware.files["/flightwall-profiles-0.bin"]="bad";
 assert(load(again)&&plain(again)==plain(old)&&!hardware.legacy.empty());assert(!save(next));
 assert(save(next,true)&&hardware.legacy.empty());intact();
 // Bad legacy input cannot be deleted automatically; configuration restore repairs it.
 clean();hardware.legacy="not JSON";assert(!load(again)&&hardware.legacy=="not JSON"&&hardware.erases==0);
 assert(save(old,true)&&hardware.legacy.empty());assert(load(again)&&plain(again)==plain(old));intact();
 // Cleanup errors remain diagnosable without rejecting verified filesystem data.
 for(int failure=0;failure<3;++failure){
  clean();hardware.legacy=compact(old);
  if(failure==0)hardware.openError=ESP_ERR_NVS_NOT_ENOUGH_SPACE;
  if(failure==1)hardware.eraseError=ESP_ERR_FLASH_OP_FAIL;
  if(failure==2)hardware.commitError=ESP_ERR_FLASH_OP_FAIL;
  assert(save(next,true));d=diagnosis();assert(d["nvs_cleanup"]["error_code"].as<int>()!=0&&!hardware.legacy.empty());
  hardware.openError=hardware.eraseError=hardware.commitError=ESP_OK;
  assert(load(again)&&plain(again)==plain(next)&&hardware.legacy.empty());intact();
 }
 // Read errors / allocation failures never turn into an empty committed list.
 clean();hardware.legacy=compact(old);hardware.readError=ESP_ERR_FLASH_OP_FAIL;
 assert(!load(again)&&hardware.erases==0);hardware.readError=ESP_OK;
 const auto retainedLegacy=hardware.legacy;failAllocation=true;assert(!save(next)&&hardware.legacy==retainedLegacy);failAllocation=false;
 assert(load(again)&&plain(again)==plain(old));
 hardware.readFailure=true;assert(!save(next));hardware.readFailure=false;
 assert(load(again)&&plain(again)==plain(old));intact();
 for(int i=0;i<100;++i){assert(save(i%2?old:next));assert(load(again)&&plain(again)==plain(i%2?old:next));intact();}
 std::cout<<"Profile storage: full NVS, migration, 8 maximum profiles, all partial-write cuts, CRC/fallback, empty-list reboot, no formatting, rollback, cleanup errors, restore and lookup preservation passed\n";
}
