#include "NvsCommandStorage.h"

#include <nvs.h>
#include <nvs_flash.h>

namespace RemoteCommands {
namespace {
constexpr char storagePartition[] = "cmd_nvs";
constexpr char storageNamespace[] = "ecolink_cmd";
constexpr char storageKey[] = "ledger";
}

bool NvsCommandStorage::begin() {
    ready_ = nvs_flash_init_partition(storagePartition) == ESP_OK;
    return ready_;
}

ReadStatus NvsCommandStorage::read(LedgerImage& image) {
    if (!ready_) return ReadStatus::Failed;
    nvs_handle_t handle;
    const esp_err_t opened = nvs_open_from_partition(storagePartition, storageNamespace, NVS_READONLY, &handle);
    if (opened == ESP_ERR_NVS_NOT_FOUND) return ReadStatus::Missing;
    if (opened != ESP_OK) return ReadStatus::Failed;
    size_t size = sizeof(image.bytes);
    const esp_err_t result = nvs_get_blob(handle, storageKey, image.bytes, &size);
    nvs_close(handle);
    if (result == ESP_ERR_NVS_NOT_FOUND) return ReadStatus::Missing;
    if (result == ESP_ERR_NVS_INVALID_LENGTH || (result == ESP_OK && size != sizeof(image.bytes))) {
        return ReadStatus::InvalidSize;
    }
    return result == ESP_OK ? ReadStatus::Found : ReadStatus::Failed;
}

bool NvsCommandStorage::write(const LedgerImage& image) {
    if (!ready_) return false;
    nvs_handle_t handle;
    if (nvs_open_from_partition(storagePartition, storageNamespace, NVS_READWRITE, &handle) != ESP_OK) return false;
    const bool committed = nvs_set_blob(handle, storageKey, image.bytes, sizeof(image.bytes)) == ESP_OK &&
                           nvs_commit(handle) == ESP_OK;
    nvs_close(handle);
    return committed;
}
}
