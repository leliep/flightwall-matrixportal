#pragma once
#include <nvs.h>
#include <cassert>
#include <algorithm>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <limits>
namespace FakeProfileStorage {
struct State {
 std::map<std::string,std::string> files;
 std::string legacy,unrelated="keep all other NVS settings";
 bool mountFailure=false,readFailure=false,corruptWrites=false,mounted=false,erasePending=false;
 size_t writeBudget=std::numeric_limits<size_t>::max();
 int filesOpen=0,nvsOpen=0,formats=0,nvsPayloadWrites=0,erases=0,commits=0;
 esp_err_t openError=ESP_OK,readError=ESP_OK,eraseError=ESP_OK,commitError=ESP_OK,statsError=ESP_OK;
};
extern State state;
}
#define FILE_READ "r"
#define FILE_WRITE "w"
#define FILE_APPEND "a"
class File {
 struct Handle {
  std::string path;size_t position=0;bool opened=true;
  explicit Handle(std::string p):path(std::move(p)){assert(FakeProfileStorage::state.filesOpen++==0);}
  void close(){if(opened){--FakeProfileStorage::state.filesOpen;opened=false;}}
  ~Handle(){close();}
 };
 std::shared_ptr<Handle> handle;
 public:
 File()=default;
 File(const char*path,const char*mode){auto&s=FakeProfileStorage::state;assert(s.mounted);
  if(*mode=='r'&&!s.files.count(path))return;
  handle=std::make_shared<Handle>(path);
  if(*mode=='w')s.files[path].clear();
  if(*mode=='a')handle->position=s.files[path].size();
 }
 explicit operator bool()const{return handle&&handle->opened;}
 size_t size()const{return FakeProfileStorage::state.files.at(handle->path).size();}
 size_t readBytes(char*out,size_t count){auto&s=FakeProfileStorage::state;if(s.readFailure)return 0;auto&b=s.files[handle->path];count=std::min(count,b.size()-handle->position);memcpy(out,b.data()+handle->position,count);handle->position+=count;return count;}
 size_t write(const uint8_t*data,size_t count){auto&s=FakeProfileStorage::state;count=std::min(count,s.writeBudget);s.writeBudget-=count;auto&b=s.files[handle->path];b.append(reinterpret_cast<const char*>(data),count);handle->position+=count;if(s.corruptWrites&&count)b.back()^=1;return count;}
 void flush(){}void close(){if(handle)handle->close();}
};
struct FakeFilesystem {
 bool begin(bool format,const char* ="",unsigned maxOpen=1){auto&s=FakeProfileStorage::state;assert(!format&&maxOpen==1&&!s.mounted);if(s.mountFailure)return false;s.mounted=true;return true;}
 void end(){auto&s=FakeProfileStorage::state;assert(s.filesOpen==0);s.mounted=false;}
 bool format(bool=false){++FakeProfileStorage::state.formats;assert(false);return false;}
 bool exists(const char*p){assert(FakeProfileStorage::state.mounted);return FakeProfileStorage::state.files.count(p);}
 File open(const char*p,const char*m){return File(p,m);}
};
extern FakeFilesystem FFat,LittleFS;
inline const char*esp_err_to_name(esp_err_t e){switch(e){case ESP_OK:return "ESP_OK";case ESP_ERR_NVS_NOT_FOUND:return "ESP_ERR_NVS_NOT_FOUND";case ESP_ERR_NVS_NOT_ENOUGH_SPACE:return "ESP_ERR_NVS_NOT_ENOUGH_SPACE";case ESP_ERR_NVS_TYPE_MISMATCH:return "ESP_ERR_NVS_TYPE_MISMATCH";case ESP_ERR_FLASH_OP_FAIL:return "ESP_ERR_FLASH_OP_FAIL";default:return "ESP_FAIL";}}
inline esp_err_t nvs_open(const char*n,nvs_open_mode_t,nvs_handle_t*h){auto&s=FakeProfileStorage::state;assert(std::string(n)=="flightwall");if(s.openError)return s.openError;assert(s.nvsOpen++==0);*h=1;return ESP_OK;}
inline void nvs_close(nvs_handle_t h){auto&s=FakeProfileStorage::state;assert(h==1&&s.nvsOpen==1);s.nvsOpen=0;s.erasePending=false;}
inline esp_err_t nvs_get_blob(nvs_handle_t h,const char*k,void*out,size_t*n){auto&s=FakeProfileStorage::state;assert(h==1&&std::string(k)=="setProfiles");if(s.readError)return s.readError;if(s.legacy.empty())return ESP_ERR_NVS_NOT_FOUND;if(!out){*n=s.legacy.size();return ESP_OK;}assert(*n>=s.legacy.size());*n=s.legacy.size();memcpy(out,s.legacy.data(),*n);return ESP_OK;}
inline esp_err_t nvs_set_blob(nvs_handle_t,const char*,const void*,size_t){++FakeProfileStorage::state.nvsPayloadWrites;return ESP_ERR_NVS_NOT_ENOUGH_SPACE;}
inline esp_err_t nvs_erase_key(nvs_handle_t h,const char*k){auto&s=FakeProfileStorage::state;assert(h==1&&std::string(k)=="setProfiles"&&!s.mounted);if(s.eraseError)return s.eraseError;if(s.legacy.empty())return ESP_ERR_NVS_NOT_FOUND;s.erasePending=true;return ESP_OK;}
inline esp_err_t nvs_commit(nvs_handle_t h){auto&s=FakeProfileStorage::state;assert(h==1);if(s.commitError)return s.commitError;++s.commits;if(s.erasePending){s.legacy.clear();s.erasePending=false;++s.erases;}return ESP_OK;}
inline esp_err_t nvs_get_stats(const char*,nvs_stats_t*out){auto&s=FakeProfileStorage::state;if(s.statsError)return s.statsError;size_t used=400+(s.legacy.size()+31)/32;*out={used,630-used,630,8};return ESP_OK;}
