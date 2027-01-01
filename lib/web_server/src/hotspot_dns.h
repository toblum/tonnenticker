#pragma once

#include <memory>
#include <string>
#include <string_view>

namespace tonnenticker {

// Leads every name to the same IPv4 address, so that a phone in the hotspot ends up at the page of
// the device whatever it asks for.
class HotspotDns {
public:
    // Listens there and answers with it. Port 0 picks a free one. Null if it is not available.
    static std::unique_ptr<HotspotDns> open(const char* address, int port);
    ~HotspotDns();
    HotspotDns(const HotspotDns&) = delete;
    HotspotDns& operator=(const HotspotDns&) = delete;

    int port() const { return port_; }

    // Call continuously, never blocks.
    void poll();

private:
    HotspotDns(int socket, std::string address, int port);
    // Empty if the question makes no sense.
    std::string answer(std::string_view question) const;

    const int socket_;
    const std::string address_;  // four bytes
    const int port_;
};

}  // namespace tonnenticker
