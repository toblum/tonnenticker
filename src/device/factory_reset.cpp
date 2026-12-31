#include "factory_reset.h"

#include <Arduino.h>
#include <esp_partition.h>
#include <nvs_flash.h>

#include <cstring>

namespace tonnenticker {

namespace {

constexpr char kMark[] = "Tonnenticker: erase everything";

// See partitions.csv. The mark is at the start of it.
const esp_partition_t* find_partition() {
    return esp_partition_find_first(ESP_PARTITION_TYPE_ANY, ESP_PARTITION_SUBTYPE_ANY, "reset");
}

bool is_marked(const esp_partition_t* partition) {
    char found[sizeof kMark];
    return esp_partition_read(partition, 0, found, sizeof found) == ESP_OK &&
           std::memcmp(found, kMark, sizeof kMark) == 0;
}

// Removing single values would only mark them as deleted. The partition also holds what the
// framework has stored, for example the calibration of the radio with the MAC address.
bool erase_everything(const esp_partition_t* partition) {
    const uint32_t sector = partition->erase_size;
    return nvs_flash_erase() == ESP_OK &&
           // Where other firmware usually keeps its settings, maybe from before Tonnenticker
           esp_partition_erase_range(partition, sector, partition->size - sector) == ESP_OK &&
           esp_partition_erase_range(partition, 0, sector) == ESP_OK;
}

}  // namespace

bool request_factory_reset() {
    const esp_partition_t* partition = find_partition();
    return partition && esp_partition_erase_range(partition, 0, partition->erase_size) == ESP_OK &&
           esp_partition_write(partition, 0, kMark, sizeof kMark) == ESP_OK && is_marked(partition);
}

void carry_out_factory_reset() {
    const esp_partition_t* partition = find_partition();
    if (!partition || !is_marked(partition)) return;
    // Never goes on with a part of the data. A flash that cannot be erased is broken anyway.
    while (!erase_everything(partition)) delay(1000);
    nvs_flash_init();
}

}  // namespace tonnenticker
