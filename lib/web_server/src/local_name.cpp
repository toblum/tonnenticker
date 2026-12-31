#include "local_name.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstring>

namespace tonnenticker {

namespace {

constexpr size_t kLongestPacket = 1500;
constexpr size_t kHeaderSize = 12;
constexpr uint16_t kTypeA = 1;
constexpr uint16_t kTypeAaaa = 28;
constexpr uint16_t kTypeNsec = 47;
constexpr uint16_t kTypeAny = 255;
constexpr uint16_t kInternet = 1;
constexpr uint16_t kTopBit = 0x8000;  // "answer me directly" or "forget what others have said"

constexpr int kProbes = 3;
constexpr uint32_t kProbeMs = 250;
constexpr int kAnnouncements = 2;
constexpr uint32_t kAnnounceMs = 1000;
constexpr int kHighestNumber = 9;
// Somebody contradicts all the time
constexpr int kManyConflicts = 15;
constexpr uint32_t kLongPauseMs = 60000;

std::string two_bytes(uint16_t value) {
    return {static_cast<char>(value >> 8), static_cast<char>(value & 0xFF)};
}

std::string header(uint16_t id, uint16_t flags, uint16_t questions, uint16_t answers,
                   uint16_t authorities, uint16_t additional) {
    return two_bytes(id) + two_bytes(flags) + two_bytes(questions) + two_bytes(answers) +
           two_bytes(authorities) + two_bytes(additional);
}

// Takes a packet apart. After anything damaged, ok() is false for good.
class Reader {
public:
    explicit Reader(std::string_view packet) : packet_(packet) {}

    bool ok() const { return ok_; }

    uint16_t number() {
        const std::string_view bytes = take(2);
        if (!ok_) return 0;
        return static_cast<uint8_t>(bytes[0]) << 8 | static_cast<uint8_t>(bytes[1]);
    }

    std::string_view take(size_t size) {
        if (!ok_ || size > packet_.size() - at_) {
            ok_ = false;
            return {};
        }
        at_ += size;
        return packet_.substr(at_ - size, size);
    }

    // In lower case and in the long form, each part after its length.
    std::string name() {
        std::string name;
        size_t at = at_;
        bool jumped = false;
        for (int parts = 0; parts < 64; ++parts) {
            if (at >= packet_.size()) break;
            const size_t length = static_cast<uint8_t>(packet_[at]);
            if (length >= 0xC0) {  // goes on elsewhere
                if (at + 1 >= packet_.size()) break;
                if (!jumped) at_ = at + 2;
                jumped = true;
                at = (length & 0x3F) << 8 | static_cast<uint8_t>(packet_[at + 1]);
                continue;
            }
            if (length > 63 || at + 1 + length > packet_.size()) break;
            for (const char c : packet_.substr(at, 1 + length)) {
                name += c >= 'A' && c <= 'Z' ? static_cast<char>(c + 'a' - 'A') : c;
            }
            at += 1 + length;
            if (length == 0) {
                if (!jumped) at_ = at;
                return name;
            }
        }
        ok_ = false;
        return "";
    }

private:
    const std::string_view packet_;
    size_t at_ = 0;
    bool ok_ = true;
};

}  // namespace

struct LocalName::Record {
    std::string name;
    uint16_t type;
    uint32_t seconds;
    std::string_view data;

    explicit Record(Reader& reader) {
        name = reader.name();
        type = reader.number();
        reader.number();  // class
        seconds = static_cast<uint32_t>(reader.number()) << 16;
        seconds |= reader.number();
        data = reader.take(reader.number());
    }

    // Says that somebody else is at this name.
    bool contradicts(const std::string& own_name, uint32_t own_address) const {
        return type == kTypeA && seconds > 0 && data.size() == 4 && name == own_name &&
               std::memcmp(data.data(), &own_address, 4) != 0;
    }
};

std::unique_ptr<LocalName> LocalName::open(const std::string& address, const std::string& netmask,
                                           int number, int port, const char* group,
                                           int group_port) {
    const int socket = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (socket < 0) return nullptr;
    in_addr own{}, mask{};
    ip_mreq membership{};
    sockaddr_in local{};
    local.sin_family = AF_INET;
    local.sin_port = htons(port);
    local.sin_addr.s_addr = htonl(INADDR_ANY);
    auto* const raw = reinterpret_cast<sockaddr*>(&local);
    socklen_t length = sizeof local;
    const int on = 1;
    setsockopt(socket, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
    bool works = inet_pton(AF_INET, address.c_str(), &own) == 1 &&
                 inet_pton(AF_INET, netmask.c_str(), &mask) == 1 &&
                 inet_pton(AF_INET, group, &membership.imr_multiaddr) == 1 &&
                 bind(socket, raw, length) == 0 && getsockname(socket, raw, &length) == 0;
    if (works && IN_MULTICAST(ntohl(membership.imr_multiaddr.s_addr))) {
        membership.imr_interface = own;
        const uint8_t farthest = 255;
        setsockopt(socket, IPPROTO_IP, IP_MULTICAST_IF, &own, sizeof own);
        setsockopt(socket, IPPROTO_IP, IP_MULTICAST_TTL, &farthest, sizeof farthest);
        works = setsockopt(socket, IPPROTO_IP, IP_ADD_MEMBERSHIP, &membership,
                           sizeof membership) == 0;
    }
    if (!works) {
        close(socket);
        return nullptr;
    }
    return std::unique_ptr<LocalName>(new LocalName(socket, own.s_addr, mask.s_addr, number,
                                                    ntohs(local.sin_port), group, group_port));
}

LocalName::LocalName(int socket, uint32_t address, uint32_t netmask, int number, int port,
                     const char* group, int group_port)
    : socket_(socket), address_(address), netmask_(netmask), group_port_(group_port), port_(port),
      number_(number >= 1 && number <= kHighestNumber ? number : 1) {
    inet_pton(AF_INET, group, &group_);
}

LocalName::~LocalName() { close(socket_); }

std::string LocalName::host() const {
    return number_ == 1 ? "tonnenticker" : "tonnenticker-" + std::to_string(number_);
}

std::string LocalName::encoded_name() const {
    const std::string host = this->host();
    return static_cast<char>(host.size()) + host + std::string("\5local\0", 7);
}

std::string LocalName::address_record(bool legacy) const {
    return encoded_name() + two_bytes(kTypeA) + two_bytes(kInternet | (legacy ? 0 : kTopBit)) +
           two_bytes(0) + two_bytes(legacy ? 10 : 120) + two_bytes(4) +
           std::string(reinterpret_cast<const char*>(&address_), 4);
}

// There is no IPv6 address. Without this, some clients would wait for one before they go on.
std::string LocalName::no_other_record(bool legacy) const {
    const std::string name = encoded_name();
    const std::string only_type_a("\0\1\x40", 3);
    return name + two_bytes(kTypeNsec) + two_bytes(kInternet | (legacy ? 0 : kTopBit)) +
           two_bytes(0) + two_bytes(legacy ? 10 : 120) +
           two_bytes(static_cast<uint16_t>(name.size() + only_type_a.size())) + name + only_type_a;
}

void LocalName::poll(uint32_t now_ms) {
    if (!started_) {
        started_ = true;
        next_at_ms_ = now_ms;
    }
    for (int i = 0; i < 4; ++i) {
        char packet[kLongestPacket];
        sockaddr_in peer{};
        socklen_t length = sizeof peer;
        const ssize_t size = recvfrom(socket_, packet, sizeof packet, MSG_DONTWAIT,
                                      reinterpret_cast<sockaddr*>(&peer), &length);
        if (size < 0) break;
        // Nobody from another network has any business here.
        if (((peer.sin_addr.s_addr ^ address_) & netmask_) != 0) continue;
        read({packet, static_cast<size_t>(size)}, peer.sin_addr.s_addr, ntohs(peer.sin_port), now_ms);
    }
    if (static_cast<int32_t>(now_ms - next_at_ms_) < 0) return;
    if (state_ == State::kProbing) {
        next_at_ms_ = now_ms + kProbeMs;
        if (sent_ < kProbes) {
            ++sent_;
            send(header(0, 0, 1, 0, 1, 0) + encoded_name() + two_bytes(kTypeAny) +
                     two_bytes(kInternet | kTopBit) + address_record(true),
                 group_, group_port_);
            return;
        }
        state_ = State::kOwned;
        sent_ = 0;
    }
    if (sent_ < kAnnouncements) {
        ++sent_;
        next_at_ms_ = now_ms + kAnnounceMs;
        send(header(0, 0x8400, 0, 1, 0, 1) + address_record(false) + no_other_record(false),
             group_, group_port_);
    }
}

void LocalName::probe_again(uint32_t now_ms, uint32_t delay_ms) {
    state_ = State::kProbing;
    sent_ = 0;
    next_at_ms_ = now_ms + (++conflicts_ % kManyConflicts == 0 ? kLongPauseMs : delay_ms);
}

void LocalName::read(std::string_view packet, uint32_t peer, int peer_port, uint32_t now_ms) {
    if (packet.size() < kHeaderSize || (packet[2] & 0x78) != 0) return;  // no standard query
    if (packet[2] & 0x80) {
        read_answer(packet, now_ms);
    } else {
        read_question(packet, peer, peer_port, now_ms);
    }
}

void LocalName::read_answer(std::string_view packet, uint32_t now_ms) {
    Reader reader(packet);
    reader.take(4);
    const int questions = reader.number();
    int records = reader.number();
    records += reader.number();
    records += reader.number();
    for (int i = 0; i < questions && reader.ok(); ++i) {
        reader.name();
        reader.take(4);
    }
    for (int i = 0; i < records; ++i) {
        const Record record(reader);
        if (!reader.ok()) return;
        if (!record.contradicts(encoded_name(), address_)) continue;
        // During the search for a name, it belongs to the other one. Later both have to search again.
        if (state_ == State::kProbing) number_ = number_ % kHighestNumber + 1;
        probe_again(now_ms, 0);
        return;
    }
}

void LocalName::read_question(std::string_view packet, uint32_t peer, int peer_port,
                              uint32_t now_ms) {
    Reader reader(packet);
    const uint16_t id = reader.number();
    reader.number();
    const int questions = reader.number();
    const int answers = reader.number();
    const int authorities = reader.number();
    reader.number();
    const bool legacy = peer_port != 5353;  // a client that knows only ordinary DNS
    bool asked = false;
    bool wants_address = false;
    bool directly = legacy;
    std::string question;  // repeated for such a client, written out because its form may be short
    for (int i = 0; i < questions; ++i) {
        const std::string name = reader.name();
        const uint16_t type = reader.number();
        const uint16_t kind = reader.number();
        if (!reader.ok()) return;
        if (name != encoded_name() || (kind & ~kTopBit) != kInternet) continue;
        if (type != kTypeA && type != kTypeAny && type != kTypeAaaa) continue;
        if (!asked && legacy) question = name + two_bytes(type) + two_bytes(kInternet);
        asked = true;
        wants_address = wants_address || type != kTypeAaaa;
        directly = directly || (kind & kTopBit);
    }
    if (state_ == State::kOwned) {
        if (!asked) return;
        send(header(legacy ? id : 0, 0x8400, legacy ? 1 : 0, 1, 0, wants_address ? 1 : 0) + question +
                 (wants_address ? address_record(legacy) : "") + no_other_record(legacy),
             directly ? peer : group_, directly ? peer_port : group_port_);
        return;
    }
    // Two devices want the name at the same moment. The one with the higher address gets it, the
    // other one tries again and is told then.
    for (int i = 0; i < answers + authorities; ++i) {
        const Record record(reader);
        if (!reader.ok()) return;
        if (record.contradicts(encoded_name(), address_) &&
            std::memcmp(record.data.data(), &address_, 4) > 0) {
            return probe_again(now_ms, 1000);
        }
    }
}

void LocalName::send(const std::string& packet, uint32_t address, int port) const {
    sockaddr_in to{};
    to.sin_family = AF_INET;
    to.sin_port = htons(port);
    to.sin_addr.s_addr = address;
    // Lost packets do no harm, everything is said more than once or asked again.
    sendto(socket_, packet.data(), packet.size(), MSG_DONTWAIT,
           reinterpret_cast<const sockaddr*>(&to), sizeof to);
}

}  // namespace tonnenticker
