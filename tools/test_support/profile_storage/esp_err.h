#pragma once
using esp_err_t = int;
constexpr int ESP_OK=0, ESP_FAIL=-1, ESP_ERR_NO_MEM=0x101, ESP_ERR_INVALID_SIZE=0x104;
constexpr int ESP_ERR_NVS_NOT_FOUND=0x1102, ESP_ERR_NVS_TYPE_MISMATCH=0x1103;
constexpr int ESP_ERR_NVS_NOT_ENOUGH_SPACE=0x1105, ESP_ERR_FLASH_OP_FAIL=0x6001;
const char *esp_err_to_name(esp_err_t);
