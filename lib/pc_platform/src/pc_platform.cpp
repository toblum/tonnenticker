#include "pc_platform.h"

#include <fstream>

#include "png.h"

namespace tonnenticker {

void PcPlatform::set_utc_time(std::optional<std::time_t> time) {
    time_ = time;
    time_set_at_ms_ = uptime_ms_;
}

std::optional<std::time_t> PcPlatform::utc_time() {
    if (!time_) return std::nullopt;
    return *time_ + (uptime_ms_ - time_set_at_ms_) / 1000;
}

void PcPlatform::draw(const Area& area, const uint16_t* pixels) {
    for (int row = 0; row < area.height; ++row) {
        for (int column = 0; column < area.width; ++column) {
            pixels_.at((area.y + row) * kScreenWidth + area.x + column) = *pixels++;
        }
    }
    ++revision_;
}

std::string PcPlatform::png() const {
    return encode_png(pixels_.data(), kScreenWidth, kScreenHeight);
}

bool PcPlatform::save_png(const std::string& path) const {
    std::ofstream file(path, std::ios::binary);
    file << png();
    file.close();
    return !file.fail();
}

}  // namespace tonnenticker
