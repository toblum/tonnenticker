#pragma once

#include <esp_ota_ops.h>

#include <string_view>

#include "platform.h"

namespace tonnenticker {

// The two slots for firmware, see docs/adr/0002-zwei-firmware-bereiche.md. The boot loader checks an
// image each time it starts it. A new one it starts only once: without confirm() it takes the one
// before at the next restart, whatever has caused that. For a firmware that neither crashes nor gets
// anywhere, a timer causes the restart.
class FirmwareSlot {
public:
    // Call at the start.
    void begin();
    const Firmware& running() const { return running_; }
    void confirm();

    // The free slot, as in Platform
    size_t limit() const { return free_slot_ ? free_slot_->size : 0; }
    bool start(size_t size);
    bool write(std::string_view piece);
    FirmwareResult finish();
    void cancel();

private:
    Firmware running_{"", Firmware::State::kProven};
    const esp_partition_t* free_slot_ = nullptr;
    esp_ota_handle_t handle_ = 0;  // 0 while nothing is being written
    size_t size_ = 0;
};

}  // namespace tonnenticker
