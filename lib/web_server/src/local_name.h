#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

namespace tonnenticker {

// Makes the device known as "tonnenticker.local" in the network at home (multicast DNS, RFC 6762).
// Only what that takes, so it is much smaller than the library of the framework: one name, one IPv4
// address, no services. If another device already has the name, this one becomes
// "tonnenticker-2.local" and so on.
//
// Never blocks and needs no task: whoever owns it calls poll() all the time.
class LocalName {
public:
    // `number` is the one to try first. The group is only different in tests. Null if that failed.
    static std::unique_ptr<LocalName> open(const std::string& address, const std::string& netmask,
                                           int number = 1, int port = 5353,
                                           const char* group = "224.0.0.251", int group_port = 5353);
    ~LocalName();
    LocalName(const LocalName&) = delete;
    LocalName& operator=(const LocalName&) = delete;

    int port() const { return port_; }

    void poll(uint32_t now_ms);

    // Empty until it is clear that nobody else has it.
    std::string name() const { return state_ == State::kOwned ? host() + ".local" : ""; }
    int number() const { return number_; }

private:
    enum class State { kProbing, kOwned };
    struct Record;

    LocalName(int socket, uint32_t address, uint32_t netmask, int number, int port,
              const char* group, int group_port);

    std::string host() const;
    std::string encoded_name() const;
    std::string address_record(bool legacy) const;
    std::string no_other_record(bool legacy) const;
    void probe_again(uint32_t now_ms, uint32_t delay_ms);
    void read(std::string_view packet, uint32_t peer, int peer_port, uint32_t now_ms);
    void read_question(std::string_view packet, uint32_t peer, int peer_port, uint32_t now_ms);
    void read_answer(std::string_view packet, uint32_t now_ms);
    void send(const std::string& packet, uint32_t address, int port) const;

    const int socket_;
    const uint32_t address_;  // this and the others in network byte order
    const uint32_t netmask_;
    uint32_t group_;
    const int group_port_;
    const int port_;
    int number_;
    State state_ = State::kProbing;
    bool started_ = false;
    int sent_ = 0;  // probes, afterwards announcements
    int conflicts_ = 0;
    uint32_t next_at_ms_ = 0;
};

}  // namespace tonnenticker
