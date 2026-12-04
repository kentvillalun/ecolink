#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <nvs_flash.h>
#include "commands/NvsCommandStorage.h"

namespace {
using namespace RemoteCommands;

#define CHECK(condition) do { \
    if (!(condition)) { \
        std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
        std::exit(1); \
    } \
} while (false)

esp_err_t initResult = ESP_OK, openResult = ESP_OK, readResult = ESP_ERR_NVS_NOT_FOUND;
esp_err_t setResult = ESP_OK, commitResult = ESP_OK;
LedgerImage pendingImage, committedImage;
size_t storedBytes = ledgerBytes;
unsigned opens = 0, closes = 0, writes = 0, commits = 0;
nvs_open_mode_t lastMode = NVS_READONLY;
constexpr nvs_handle_t handleId = 1;
}

esp_err_t nvs_flash_init_partition(const char* partition) {
    CHECK(std::strcmp(partition, "cmd_nvs") == 0);
    return initResult;
}
esp_err_t nvs_open_from_partition(const char* partition, const char* name, nvs_open_mode_t mode, nvs_handle_t* handle) {
    CHECK(std::strcmp(partition, "cmd_nvs") == 0 && std::strcmp(name, "ecolink_cmd") == 0);
    lastMode = mode;
    if (openResult == ESP_OK) ++opens;
    *handle = handleId;
    return openResult;
}
esp_err_t nvs_get_blob(nvs_handle_t handle, const char* key, void* out, size_t* length) {
    CHECK(handle == handleId && std::strcmp(key, "ledger") == 0 && lastMode == NVS_READONLY);
    if (readResult != ESP_OK) return readResult;
    if (*length < storedBytes) return ESP_ERR_NVS_INVALID_LENGTH;
    *length = storedBytes;
    std::memcpy(out, committedImage.bytes, storedBytes);
    return ESP_OK;
}
esp_err_t nvs_set_blob(nvs_handle_t handle, const char* key, const void* value, size_t length) {
    CHECK(handle == handleId && std::strcmp(key, "ledger") == 0 && lastMode == NVS_READWRITE &&
          length == ledgerBytes);
    ++writes;
    if (setResult == ESP_OK) std::memcpy(pendingImage.bytes, value, length);
    return setResult;
}
esp_err_t nvs_commit(nvs_handle_t handle) {
    CHECK(handle == handleId && lastMode == NVS_READWRITE);
    ++commits;
    if (commitResult == ESP_OK) {
        committedImage = pendingImage;
        readResult = ESP_OK;
    }
    return commitResult;
}
void nvs_close(nvs_handle_t handle) {
    CHECK(handle == handleId);
    ++closes;
}

int main() {
    NvsCommandStorage nvs;
    LedgerImage image;
    CHECK(nvs.read(image) == ReadStatus::Failed && !nvs.write(image));
    initResult = ESP_ERR_NVS_NO_FREE_PAGES;
    CHECK(!nvs.begin() && !nvs.write(image) && opens == 0);
    initResult = ESP_ERR_NVS_NEW_VERSION_FOUND;
    CHECK(!nvs.begin() && nvs.read(image) == ReadStatus::Failed && opens == 0);
    initResult = ESP_ERR_NVS_PART_NOT_FOUND;
    CHECK(!nvs.begin() && !nvs.write(image) && opens == 0);
    initResult = ESP_OK;
    CHECK(nvs.begin());
    openResult = ESP_ERR_NVS_NOT_FOUND;
    CHECK(nvs.read(image) == ReadStatus::Missing && !nvs.write(image) && opens == 0 && closes == 0);
    openResult = ESP_OK;
    CHECK(nvs.read(image) == ReadStatus::Missing);
    readResult = ESP_FAIL;
    CHECK(nvs.read(image) == ReadStatus::Failed);
    readResult = ESP_ERR_NVS_NOT_FOUND;

    image.bytes[30] = 42;
    CHECK(nvs.write(image) && writes == 1 && commits == 1);
    CHECK(nvs.read(image) == ReadStatus::Found && image.bytes[30] == 42);
    storedBytes = ledgerBytes + 1;
    CHECK(nvs.read(image) == ReadStatus::InvalidSize);
    storedBytes = ledgerBytes - 1;
    CHECK(nvs.read(image) == ReadStatus::InvalidSize);
    storedBytes = ledgerBytes;
    commitResult = ESP_FAIL;
    image.bytes[30] = 99;
    CHECK(!nvs.write(image) && writes == 2 && commits == 2);
    CHECK(nvs.read(image) == ReadStatus::Found && image.bytes[30] == 42);
    setResult = ESP_FAIL;
    CHECK(!nvs.write(image) && writes == 3 && commits == 2 && opens == closes);
    std::puts("PASS: NVS init, exact-size reads, commit propagation, previous blob after interrupted commit, and handle cleanup.");
}
