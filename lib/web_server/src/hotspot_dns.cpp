#include "hotspot_dns.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <utility>

namespace tonnenticker {

namespace {

constexpr size_t kLongestQuestion = 512;  // RFC 1035
constexpr size_t kHeaderSize = 12;

}  // namespace

std::unique_ptr<HotspotDns> HotspotDns::open(const char* address, int port) {
    const int socket = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (socket < 0) return nullptr;
    sockaddr_in local{};
    local.sin_family = AF_INET;
    local.sin_port = htons(port);
    auto* const raw = reinterpret_cast<sockaddr*>(&local);
    socklen_t length = sizeof local;
    if (inet_pton(AF_INET, address, &local.sin_addr) != 1 || bind(socket, raw, length) != 0 ||
        getsockname(socket, raw, &length) != 0) {
        close(socket);
        return nullptr;
    }
    const std::string bytes(reinterpret_cast<const char*>(&local.sin_addr), 4);
    return std::unique_ptr<HotspotDns>(new HotspotDns(socket, bytes, ntohs(local.sin_port)));
}

HotspotDns::HotspotDns(int socket, std::string address, int port)
    : socket_(socket), address_(std::move(address)), port_(port) {}

HotspotDns::~HotspotDns() { close(socket_); }

void HotspotDns::poll() {
    // A few at once: phones ask for many names after connecting.
    for (int i = 0; i < 4; ++i) {
        char question[kLongestQuestion];
        sockaddr_in peer{};
        socklen_t length = sizeof peer;
        auto* const raw = reinterpret_cast<sockaddr*>(&peer);
        const ssize_t size =
            recvfrom(socket_, question, sizeof question, MSG_DONTWAIT, raw, &length);
        if (size < 0) return;
        const std::string reply = answer({question, static_cast<size_t>(size)});
        if (!reply.empty()) sendto(socket_, reply.data(), reply.size(), MSG_DONTWAIT, raw, length);
    }
}

std::string HotspotDns::answer(std::string_view question) const {
    if (question.size() < kHeaderSize) return "";
    // A standard query, not an answer, with exactly one question
    if ((question[2] & 0xF8) != 0 || question[4] != 0 || question[5] != 1) return "";
    size_t end = kHeaderSize;
    while (end < question.size() && question[end] != 0) {
        const size_t label = static_cast<unsigned char>(question[end]);
        if (label > 63) return "";
        end += 1 + label;
    }
    constexpr size_t kTypeAndClass = 4;
    if (end + 1 + kTypeAndClass > question.size()) return "";
    const std::string_view type_and_class = question.substr(end + 1, kTypeAndClass);
    const bool wants_address = type_and_class == std::string_view("\x00\x01\x00\x01", 4);

    std::string reply(question.substr(0, end + 1 + kTypeAndClass));
    reply[2] = static_cast<char>(0x84 | (question[2] & 0x01));  // an answer, authoritative
    reply[3] = static_cast<char>(0x80);                         // no error
    reply[7] = wants_address ? 1 : 0;
    for (const size_t count : {6, 8, 9, 10, 11}) reply[count] = 0;
    if (wants_address) {
        // Name as in the question, address, Internet, not to be remembered, four bytes
        reply += std::string_view("\xC0\x0C\x00\x01\x00\x01\x00\x00\x00\x00\x00\x04", 12);
        reply += address_;
    }
    return reply;
}

}  // namespace tonnenticker
