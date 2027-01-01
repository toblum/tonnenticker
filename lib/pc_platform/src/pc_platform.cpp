#include "pc_platform.h"

#include <algorithm>
#include <fstream>

#include "firmware_image.h"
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
    if (!servers_work_ || (!hotspot_ && !online())) return false;
    if (web_request_) {
        web_response_ = handler(*web_request_);
        if (web_response_->later) {
            web_response_.reset();
            pass_file_on();
            return true;
        }
        if (std::exchange(file_announced_, false) && web_response_->receiver) {
            file_receiver_ = web_response_->receiver;
            web_response_.reset();
        }
    }
    web_request_.reset();
    pass_file_on();
    return true;
}

void PcPlatform::send_file(WebRequest request, std::string file, size_t stop_after) {
    request.file_size = file.size();
    file_announced_ = true;
    file_ = std::move(file);
    file_sent_ = 0;
    file_stop_ = stop_after;
    send_web(std::move(request));
}

void PcPlatform::hang_up() {
    if (file_receiver_) std::exchange(file_receiver_, nullptr)->cancel();
    file_.clear();
}

void PcPlatform::pass_file_on() {
    constexpr size_t kPieceSize = 509;
    if (web_response_) return;  // to somebody else, who has not taken it yet
    for (int i = 0; i < 8 && file_receiver_ && file_receiver_->ready(); ++i) {
        const size_t size = std::min({kPieceSize, file_.size() - file_sent_, file_stop_ - file_sent_});
        if (size == 0) return;
        const bool wanted = file_receiver_->write(std::string_view(file_).substr(file_sent_, size));
        file_sent_ += size;
        if (wanted && file_sent_ < file_.size()) continue;
        web_response_ = std::exchange(file_receiver_, nullptr)->finish();
        file_.clear();
    }
}

void PcPlatform::start_firmware_slot() {
    file_receiver_ = nullptr;
    file_.clear();
    restart_wanted_ = false;
    slot_open_ = false;
    if (std::exchange(switched_, false)) {
        firmware_ = {version_of(free_slot_), Firmware::State::kOnTrial};
    } else if (firmware_.state == Firmware::State::kOnTrial) {
        firmware_ = {proven_version_, Firmware::State::kReturned};
    }
}

bool PcPlatform::start_firmware(size_t size) {
    if (size > firmware_limit() || firmware_.state == Firmware::State::kOnTrial) return false;
    free_slot_.clear();
    slot_open_ = true;
    return true;
}

bool PcPlatform::write_firmware(std::string_view piece) {
    if (!slot_open_ || (slot_works_until_ && free_slot_.size() + piece.size() > *slot_works_until_)) {
        return false;
    }
    if (slot_damages_ && free_slot_.size() > 1000) {
        free_slot_ += std::string(piece.size(), '\0');
    } else {
        free_slot_ += piece;
    }
    return true;
}

FirmwareResult PcPlatform::finish_firmware() {
    if (!std::exchange(slot_open_, false)) return FirmwareResult::kNotStored;
    if (!is_whole_image(free_slot_)) return FirmwareResult::kDamaged;
    proven_version_ = firmware_.version;
    switched_ = true;
    return FirmwareResult::kInstalled;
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
