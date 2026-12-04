#pragma once

#include <stddef.h>
#include <stdint.h>

using esp_err_t = int;
using nvs_handle_t = unsigned;
enum nvs_open_mode_t { NVS_READONLY, NVS_READWRITE };
constexpr esp_err_t ESP_OK = 0;
constexpr esp_err_t ESP_FAIL = -1;
constexpr esp_err_t ESP_ERR_NVS_NOT_FOUND = 1;
constexpr esp_err_t ESP_ERR_NVS_INVALID_LENGTH = 2;
constexpr esp_err_t ESP_ERR_NVS_NO_FREE_PAGES = 3;
constexpr esp_err_t ESP_ERR_NVS_NEW_VERSION_FOUND = 4;
constexpr esp_err_t ESP_ERR_NVS_PART_NOT_FOUND = 5;

esp_err_t nvs_open_from_partition(const char* partition, const char* name, nvs_open_mode_t mode, nvs_handle_t* handle);
esp_err_t nvs_get_blob(nvs_handle_t handle, const char* key, void* out, size_t* length);
esp_err_t nvs_set_blob(nvs_handle_t handle, const char* key, const void* value, size_t length);
esp_err_t nvs_commit(nvs_handle_t handle);
void nvs_close(nvs_handle_t handle);
