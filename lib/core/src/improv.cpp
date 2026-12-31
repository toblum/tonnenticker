#include "improv.h"

#include <string_view>

// Set when a release is built.
#ifndef TONNENTICKER_VERSION
#define TONNENTICKER_VERSION ""
#endif

namespace tonnenticker {

namespace {

constexpr std::string_view kVersion{TONNENTICKER_VERSION};

constexpr std::string_view kHeader{"IMPROV\x01"};
// Header, type, length, data, checksum
constexpr size_t kLengthAt = 8;
constexpr size_t kDataAt = 9;
constexpr uint32_t kLongestGapMs = 500;  // inside of a packet

// The browser asks again every few seconds while it shows the list.
constexpr uint32_t kSameListMs = 10000;

enum Type { kState = 1, kError = 2, kCommand = 3, kResult = 4 };
enum State { kReady = 2, kProvisioning = 3, kProvisioned = 4 };
enum Error { kNoError = 0, kInvalidCommand = 1, kUnknownCommand = 2, kUnableToConnect = 3 };
enum Command { kConnect = 1, kAskState = 2, kAskInfo = 3, kAskNetworks = 4 };

char checksum(std::string_view bytes) {
    uint8_t sum = 0;
    for (const char byte : bytes) sum += static_cast<uint8_t>(byte);
    return static_cast<char>(sum);
}

// Strings are preceded by their length. Removes the first one, or returns nothing if damaged.
std::optional<std::string> take_string(std::string_view& data) {
    if (data.empty()) return std::nullopt;
    const size_t length = static_cast<uint8_t>(data[0]);
    if (data.size() < 1 + length) return std::nullopt;
    const std::string text(data.substr(1, length));
    data.remove_prefix(1 + length);
    return text;
}

}  // namespace

void Improv::update() {
    const std::string input = platform_.read_usb();
    if (!input.empty()) {
        // The rest of a damaged packet must not swallow the next one.
        if (platform_.uptime_ms() - received_at_ms_ > kLongestGapMs) packet_.clear();
        received_at_ms_ = platform_.uptime_ms();
        for (const char byte : input) receive(byte);
    }
    if (connecting_ && !setup_.connecting()) {
        connecting_ = false;
        send_state();
        if (setup_.failure()) {
            send_error(kUnableToConnect);
        } else {
            send_result(kConnect, {});
        }
    }
    if (networks_wanted_ && !setup_.scanning()) send_networks();
}

void Improv::receive(char byte) {
    packet_ += byte;
    const size_t size = packet_.size();
    if (size <= kHeader.size()) {
        if (byte == kHeader[size - 1]) return;
        packet_.clear();
        if (byte == kHeader[0]) packet_ += byte;
        return;
    }
    if (size <= kLengthAt) return;
    if (size < kDataAt + static_cast<uint8_t>(packet_[kLengthAt]) + 1) return;

    const std::string packet = std::move(packet_);
    packet_.clear();
    if (packet[kHeader.size()] != kCommand) return;
    const std::string_view content = std::string_view(packet).substr(0, size - 1);
    std::string_view data = content.substr(kDataAt);
    const int command = data.empty() ? 0 : data[0];
    if (!data.empty()) data.remove_prefix(1);
    const std::optional<std::string> arguments = take_string(data);
    if (checksum(content) != packet.back() || !arguments || !data.empty()) {
        send_error(kInvalidCommand);
        return;
    }
    execute(command, *arguments);
}

void Improv::execute(int command, const std::string& data) {
    switch (command) {
        case kConnect: connect(data); break;
        case kAskState:
            send_error(kNoError);
            send_state();
            // The browser waits for this only if there is a network.
            if (!platform_.wifi_ssid().empty() && !setup_.connecting()) send_result(command, {});
            break;
        case kAskInfo:
            send_error(kNoError);
            // The web flasher compares name and version with its own.
            send_result(command, {"Tonnenticker",
                                  std::string(kVersion.empty() ? "unreleased" : kVersion), "ESP32",
                                  "Tonnenticker"});
            break;
        case kAskNetworks:
            send_error(kNoError);
            ask_for_networks();
            break;
        default: send_error(kUnknownCommand);
    }
}

void Improv::connect(const std::string& data) {
    send_error(kNoError);
    std::string_view rest = data;
    const std::optional<std::string> ssid = take_string(rest);
    const std::optional<std::string> password = take_string(rest);
    if (!ssid || !password || !rest.empty()) {
        send_error(kInvalidCommand);
        return;
    }
    // While somebody connects at the display, the browser has to wait.
    if (setup_.connecting() || setup_.connect(*ssid, *password) != InputProblem::kNone) {
        send_error(kUnableToConnect);
        return;
    }
    connecting_ = true;
    send_state();
}

void Improv::ask_for_networks() {
    const bool same_list = networks_sent_at_ms_ && !setup_.networks().empty() &&
                           platform_.uptime_ms() - *networks_sent_at_ms_ < kSameListMs;
    // Each search clears the list on the display.
    if (!same_list) setup_.scan();
    networks_wanted_ = true;
}

void Improv::send_networks() {
    networks_wanted_ = false;
    networks_sent_at_ms_ = platform_.uptime_ms();
    for (const WifiNetwork& network : setup_.networks()) {
        send_result(kAskNetworks,
                    {network.ssid, std::to_string(network.signal), network.secured ? "YES" : "NO"});
    }
    send_result(kAskNetworks, {});
}

void Improv::send_state() {
    const State state = setup_.connecting()                ? kProvisioning
                        : platform_.wifi_ssid().empty() ? kReady
                                                           : kProvisioned;
    send(kState, std::string(1, static_cast<char>(state)));
}

void Improv::send_error(int error) { send(kError, std::string(1, static_cast<char>(error))); }

void Improv::send_result(int command, const std::vector<std::string>& strings) {
    std::string data;
    for (const std::string& text : strings) {
        data += static_cast<char>(text.size());
        data += text;
    }
    send(kResult, std::string{static_cast<char>(command), static_cast<char>(data.size())} + data);
}

void Improv::send(int type, const std::string& data) {
    std::string packet(kHeader);
    packet += static_cast<char>(type);
    packet += static_cast<char>(data.size());
    packet += data;
    packet += checksum(packet);
    // The browser only finds packets at the start of a line.
    platform_.write_usb("\n" + packet + "\n");
}

}  // namespace tonnenticker
