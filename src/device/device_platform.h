#pragma once

#include "board.h"
#include "platform.h"

namespace tonnenticker {

class DevicePlatform : public Platform {
public:
    void begin();

    uint32_t uptime_ms() override;
    std::optional<std::time_t> utc_time() override;
    bool load(const char* key, const Receiver& receiver) override;
    std::optional<Point> touch() override;
    void draw(const Area& area, const uint16_t* pixels) override;

private:
    Display display_;
};

}  // namespace tonnenticker
