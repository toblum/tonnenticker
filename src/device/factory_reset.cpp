#include "factory_reset.h"

#include <Arduino.h>
#include <esp_partition.h>
#include <nvs_flash.h>

#include <cstring>
#include <utility>

#include "pending_reset.h"

namespace tonnenticker {

namespace {

constexpr char kMark[] = "Tonnenticker: erase everything";
constexpr int kReportAfter = 5;  // failures, one each second

const esp_partition_t* find_partition(const char* name) {
    return esp_partition_find_first(ESP_PARTITION_TYPE_ANY, ESP_PARTITION_SUBTYPE_ANY, name);
}

class DeviceFlash : public ResetFlash {
public:
    explicit DeviceFlash(std::function<void()> report = {}) : report_(std::move(report)) {}

    Mark read_mark() override {
        if (!find()) {
            // Without any other partition the table could not be read. Otherwise the board has an
            // old one, which has no place for a mark, so nobody can have left one.
            return find_partition("nvs") ? Mark::kMissing : Mark::kUnreadable;
        }
        char found[sizeof kMark];
        if (esp_partition_read(partition_, 0, found, sizeof found) != ESP_OK) {
            return Mark::kUnreadable;
        }
        return std::memcmp(found, kMark, sizeof kMark) == 0 ? Mark::kThere : Mark::kMissing;
    }

    bool write_mark() {
        return find() && erase_mark() &&
               esp_partition_write(partition_, 0, kMark, sizeof kMark) == ESP_OK &&
               read_mark() == Mark::kThere;
    }

    // Removing single values would only mark them as deleted. The partition also holds what the
    // framework has stored, for example the calibration of the radio with the MAC address.
    bool erase_data() override {
        const uint32_t sector = partition_->erase_size;
        return nvs_flash_erase() == ESP_OK &&
               // Where other firmware usually keeps its settings, maybe from before Tonnenticker
               esp_partition_erase_range(partition_, sector, partition_->size - sector) == ESP_OK &&
               nvs_flash_init() == ESP_OK;
    }

    // At the start of the partition, see partitions.csv
    bool erase_mark() override {
        return esp_partition_erase_range(partition_, 0, partition_->erase_size) == ESP_OK;
    }

    void wait(int failures) override {
        if (failures == kReportAfter && report_) report_();
        delay(1000);
    }

private:
    bool find() {
        if (!partition_) partition_ = find_partition("reset");
        return partition_;
    }

    const std::function<void()> report_;
    const esp_partition_t* partition_ = nullptr;
};

}  // namespace

bool request_factory_reset() { return DeviceFlash().write_mark(); }

void carry_out_factory_reset(const std::function<void()>& report) {
    DeviceFlash flash(report);
    complete_pending_reset(flash);
}

}  // namespace tonnenticker
