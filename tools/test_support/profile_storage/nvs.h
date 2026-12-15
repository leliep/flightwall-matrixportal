#pragma once
#include <cstddef>
#include <esp_err.h>
using nvs_handle_t=unsigned;
enum nvs_open_mode_t {NVS_READONLY,NVS_READWRITE};
struct nvs_stats_t {size_t used_entries,free_entries,total_entries,namespace_count;};
esp_err_t nvs_open(const char*,nvs_open_mode_t,nvs_handle_t*);
void nvs_close(nvs_handle_t);
esp_err_t nvs_get_blob(nvs_handle_t,const char*,void*,size_t*);
esp_err_t nvs_set_blob(nvs_handle_t,const char*,const void*,size_t);
esp_err_t nvs_erase_key(nvs_handle_t,const char*);
esp_err_t nvs_commit(nvs_handle_t);
esp_err_t nvs_get_stats(const char*,nvs_stats_t*);
