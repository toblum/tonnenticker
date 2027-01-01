#include "firmware_update.h"

#include <algorithm>
#include <cstring>

#include "web_answers.h"

namespace tonnenticker {

namespace {

// The network stack repeats a lost packet only after three seconds. Without its answer the browser would
// not know what happened.
constexpr uint32_t kRestartAfterMs = 7000;
constexpr uint32_t kTrialMs = 30000;

// The beginning of an image: 24 bytes about the image, 8 about its first segment, which starts with
// the description of the app. See esp_image_header_t and esp_app_desc_t in ESP-IDF.
constexpr size_t kChipAt = 12;
constexpr size_t kHashAt = 23;
constexpr size_t kDescriptionAt = 32;
constexpr size_t kVersionAt = kDescriptionAt + 16;
constexpr size_t kProjectAt = kVersionAt + 32;
constexpr size_t kNameSize = 32;
constexpr size_t kHeadSize = kProjectAt + kNameSize;
constexpr uint8_t kImageMagic = 0xE9;
constexpr std::string_view kDescriptionMagic{"\x32\x54\xCD\xAB", 4};

// Without the zeros behind it. What it says may be made up.
std::string name_at(const std::string& head, size_t start) {
    std::string name = head.substr(start, kNameSize);
    name.resize(std::strlen(name.c_str()));
    std::replace_if(name.begin(), name.end(), [](char c) { return c < ' ' || c > '~'; }, '?');
    return name;
}

}  // namespace

const char* FirmwareUpdate::start(size_t size, const Texts& text, const std::string& authorization,
                                  const std::string& id) {
    if (active() || platform_.firmware().state == Firmware::State::kOnTrial) return text.device_busy;
    if (size < kHeadSize) return text.update_no_firmware;
    if (size > platform_.firmware_limit()) return text.update_too_large;
    text_ = &text;
    authorization_ = authorization;
    id_ = id;
    state_ = State::kReceiving;
    size_ = size;
    written_ = 0;
    problem_ = nullptr;
    version_.clear();
    return nullptr;
}

// A request for dates needs a lot of memory, so the file waits until it is over. The next one waits for
// the file, see HttpClient::hold().
bool FirmwareUpdate::ready() { return !http_.running(); }

const char* FirmwareUpdate::check_head() {
    const auto byte = [&](size_t at) { return static_cast<uint8_t>(head_[at]); };
    if (byte(0) != kImageMagic) return text_->update_no_firmware;
    // The original ESP32 has the number 0. Without its own hash nobody could tell whether the image is
    // whole.
    const bool fits = byte(kChipAt) == 0 && byte(kChipAt + 1) == 0 && byte(kHashAt) == 1 &&
                      head_.compare(kDescriptionAt, kDescriptionMagic.size(), kDescriptionMagic) == 0 &&
                      name_at(head_, kProjectAt) == kFirmwareProject;
    if (!fits) return text_->update_other_firmware;
    version_ = name_at(head_, kVersionAt);
    return nullptr;
}

bool FirmwareUpdate::write(std::string_view piece) {
    if (!login_.allows(authorization_)) return fail(text_->update_logged_out);
    if (written_ == 0) {
        const size_t size = std::min(piece.size(), kHeadSize - head_.size());
        head_.append(piece.substr(0, size));
        piece.remove_prefix(size);
        if (head_.size() < kHeadSize) return true;
        if (const char* problem = check_head()) return fail(problem);
        // Nothing has touched the other slot so far.
        if (!platform_.start_firmware(size_)) return fail(text_->settings_not_stored);
        if (!platform_.write_firmware(head_)) return fail(text_->settings_not_stored);
        written_ = kHeadSize;
        std::string().swap(head_);
    }
    if (piece.empty()) return true;
    if (!platform_.write_firmware(piece)) return fail(text_->settings_not_stored);
    written_ += piece.size();
    return true;
}

bool FirmwareUpdate::fail(const char* problem) {
    cancel();
    problem_ = problem;
    return false;
}

void FirmwareUpdate::cancel() {
    platform_.cancel_firmware();
    std::string().swap(head_);
    std::string().swap(authorization_);
    std::string().swap(id_);
    written_ = 0;
    state_ = State::kIdle;
}

WebResponse FirmwareUpdate::finish() {
    if (!problem_ && !login_.allows(authorization_)) fail(text_->update_logged_out);
    if (!problem_) {
        switch (platform_.finish_firmware()) {
            case FirmwareResult::kInstalled:
                state_ = State::kInstalled;
                installed_at_ms_ = platform_.uptime_ms();
                return installed_answer();
            case FirmwareResult::kDamaged: problem_ = text_->update_damaged; break;
            case FirmwareResult::kNotStored: problem_ = text_->settings_not_stored; break;
        }
        state_ = State::kIdle;
    }
    const bool logged_out = problem_ == text_->update_logged_out;
    return json(JsonObject().add_text("problem", problem_).add("logged_out", logged_out).finish());
}

WebResponse FirmwareUpdate::installed_answer() const {
    return json(JsonObject().add_text("version", version_).finish());
}

void FirmwareUpdate::update() {
    if (installed() && platform_.uptime_ms() - installed_at_ms_ > kRestartAfterMs) {
        platform_.restart();
    }
}

void FirmwareTrial::update(bool web_works) {
    const uint32_t now_ms = platform_.uptime_ms();
    if (!web_works) since_ms_ = now_ms;
    if (!running_ || now_ms - since_ms_ < kTrialMs) return;
    platform_.confirm_firmware();
    running_ = false;
}

}  // namespace tonnenticker
