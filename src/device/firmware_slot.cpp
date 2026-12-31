#include "firmware_slot.h"

#include <esp_app_desc.h>
#include <esp_image_format.h>
#include <esp_system.h>
#include <esp_timer.h>

#include <cstring>
#include <utility>

#include "firmware_update.h"

// Set when a release is built.
#ifndef TONNENTICKER_VERSION
#define TONNENTICKER_VERSION ""
#endif

namespace {

// Several times what a good firmware needs, see FirmwareTrial.
constexpr uint64_t kLongestTrialUs = 120ull * 1000 * 1000;

constexpr bool kReleased = sizeof TONNENTICKER_VERSION > 1;

esp_timer_handle_t trial_timer = nullptr;

bool on_trial() {
    esp_ota_img_states_t state;
    return esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK &&
           state == ESP_OTA_IMG_PENDING_VERIFY;
}

constexpr esp_app_desc_t describe() {
    esp_app_desc_t description{};
    description.magic_word = ESP_APP_DESC_MAGIC_WORD;
    const auto copy = [](char (&target)[32], const char* source) {
        for (size_t i = 0; i + 1 < sizeof target && source[i]; ++i) target[i] = source[i];
    };
    copy(description.version, kReleased ? TONNENTICKER_VERSION : "unreleased");
    copy(description.project_name, tonnenticker::kFirmwareProject);
    copy(description.idf_ver, IDF_VER);
    description.max_efuse_blk_rev_full = CONFIG_ESP_EFUSE_BLOCK_REV_MAX_FULL;
    description.mmu_page_size = 31 - __builtin_clz(CONFIG_MMU_PAGE_SIZE);
    return description;
}

}  // namespace

// Stands at the beginning of the image. Instead of the one that all projects with this framework share.
// esptool adds the hash.
extern "C" {
extern const esp_app_desc_t esp_app_desc;
constinit const esp_app_desc_t esp_app_desc
    __attribute__((used, section(".rodata_desc"))) = describe();
}

// The framework asks this before it starts anything of ours. Otherwise it would confirm every firmware
// right here, before that has done anything.
extern "C" bool verifyRollbackLater() {
    if (on_trial()) {
        esp_timer_create_args_t timer{};
        timer.callback = [](void*) { esp_restart(); };
        timer.name = "trial";
        if (esp_timer_create(&timer, &trial_timer) == ESP_OK) {
            esp_timer_start_once(trial_timer, kLongestTrialUs);
        }
    }
    return true;
}

namespace tonnenticker {

void FirmwareSlot::begin() {
    // With 32 characters there is no zero at the end.
    const char* version = esp_app_get_description()->version;
    running_.version.assign(version, strnlen(version, sizeof(esp_app_desc_t::version)));
    if (on_trial()) {
        running_.state = Firmware::State::kOnTrial;
    } else if (esp_ota_get_last_invalid_partition()) {
        running_.state = Firmware::State::kReturned;
    }
    free_slot_ = esp_ota_get_next_update_partition(nullptr);
}

void FirmwareSlot::confirm() {
    if (esp_ota_mark_app_valid_cancel_rollback() != ESP_OK) return;
    if (trial_timer) esp_timer_stop(trial_timer);
    running_.state = Firmware::State::kProven;
}

bool FirmwareSlot::start(size_t size) {
    cancel();
    if (size > limit()) return false;
    size_ = size;
    // Erases one sector after the other while writing. All at once would take many seconds.
    return esp_ota_begin(free_slot_, OTA_WITH_SEQUENTIAL_WRITES, &handle_) == ESP_OK;
}

bool FirmwareSlot::write(std::string_view piece) {
    return handle_ && esp_ota_write(handle_, piece.data(), piece.size()) == ESP_OK;
}

FirmwareResult FirmwareSlot::finish() {
    const esp_err_t checked = esp_ota_end(std::exchange(handle_, 0));
    if (checked == ESP_ERR_OTA_VALIDATE_FAILED) return FirmwareResult::kDamaged;
    if (checked != ESP_OK) return FirmwareResult::kNotStored;
    const esp_partition_pos_t place{free_slot_->address, free_slot_->size};
    esp_image_metadata_t image{};
    if (esp_image_get_metadata(&place, &image) != ESP_OK || image.image_len != size_) {
        return FirmwareResult::kDamaged;
    }
    return esp_ota_set_boot_partition(free_slot_) == ESP_OK ? FirmwareResult::kInstalled
                                                           : FirmwareResult::kNotStored;
}

void FirmwareSlot::cancel() {
    if (handle_) esp_ota_abort(std::exchange(handle_, 0));
}

}  // namespace tonnenticker
