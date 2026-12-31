#include "pc_platform.h"

#include <fstream>

#include "png.h"

namespace tonnenticker {

namespace {

// Small, odd pieces, so a reader cannot rely on where they end.
void pass_on(std::string_view value, const Platform::Receiver& receiver) {
    constexpr size_t kPieceSize = 61;
    for (size_t i = 0; i < value.size(); i += kPieceSize) receiver(value.substr(i, kPieceSize));
}

}  // namespace

void PcPlatform::set_utc_time(std::optional<std::time_t> time) {
    time_ = time;
    time_set_at_ms_ = uptime_ms_;
}

std::optional<std::time_t> PcPlatform::utc_time() {
    if (!time_) return std::nullopt;
    return *time_ + (uptime_ms_ - time_set_at_ms_) / 1000;
}

bool PcPlatform::load(const char* key, const Receiver& receiver) {
    const auto found = stored_.find(key);
    if (found == stored_.end()) return false;
    pass_on(found->second, receiver);
    return true;
}

bool PcPlatform::save(const char* key, std::string_view value) {
    ++writes_;
    if (storage_broken_ || (writes_left_ && (*writes_left_)-- <= 0)) return false;
    if (failing_write_ >= 0 && failing_write_-- == 0) return false;
    stored_[key] = value;
    return true;
}

bool PcPlatform::factory_reset() {
    if (storage_broken_) return false;
    stored_.clear();
    stored_ssid_.clear();
    reset_ = true;
    return true;
}

const PcNetwork* PcPlatform::find_network(const std::string& ssid) const {
    for (const PcNetwork& network : networks_) {
        if (network.ssid == ssid) return &network;
    }
    return nullptr;
}

std::optional<std::vector<WifiNetwork>> PcPlatform::poll_wifi_scan() {
    if (!scan_ends_at_ms_ || uptime_ms_ < *scan_ends_at_ms_) return std::nullopt;
    scan_ends_at_ms_.reset();
    std::vector<WifiNetwork> found;
    for (const PcNetwork& network : networks_) {
        found.push_back({network.hidden ? "" : network.ssid, network.signal,
                         !network.password.empty()});
    }
    return found;
}

void PcPlatform::start_wifi(const std::string& ssid, const std::string& password) {
    attempted_ssid_ = ssid;
    attempted_password_ = password;
    attempt_ends_at_ms_ = uptime_ms_ + kConnectMs;
}

std::optional<WifiResult> PcPlatform::poll_wifi() {
    if (!attempt_ends_at_ms_ || uptime_ms_ < *attempt_ends_at_ms_) return std::nullopt;
    attempt_ends_at_ms_.reset();
    const PcNetwork* network = find_network(attempted_ssid_);
    if (!network) return WifiResult::kNotFound;
    if (network->broken) return WifiResult::kFailed;
    if (network->password != attempted_password_) return WifiResult::kWrongPassword;
    if (storage_broken_) return WifiResult::kNotStored;
    stored_ssid_ = attempted_ssid_;
    return WifiResult::kConnected;
}

bool PcPlatform::serve_web(const WebHandler& handler) {
    if (hotspot_ ? !servers_work_ : !online()) return false;
    if (web_request_) web_response_ = handler(*web_request_);
    web_request_.reset();
    return true;
}

bool PcPlatform::start_http(const HttpRequest& request) {
    if (answer_) return false;
    answer_ = online() && server_ ? server_(request) : Answer{HttpResult{0}};
    answered_at_ms_ = uptime_ms_ + answer_time_ms_;
    return true;
}

std::optional<HttpResult> PcPlatform::poll_http(const Receiver& receiver) {
    if (!answer_ || uptime_ms_ < answered_at_ms_) return std::nullopt;
    const Answer answer = std::move(*answer_);
    answer_.reset();
    pass_on(answer.body, receiver);
    return answer.result;
}

void PcPlatform::draw(const Area& area, const uint16_t* pixels) {
    for (int row = 0; row < area.height; ++row) {
        for (int column = 0; column < area.width; ++column) {
            const Point point = on_glass({area.x + column, area.y + row});
            pixels_.at(point.y * kScreenWidth + point.x) = *pixels++;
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
