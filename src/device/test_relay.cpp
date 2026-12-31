#ifdef TONNENTICKER_DEV

#include "test_relay.h"

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <lwip/sockets.h>

#include <algorithm>
#include <array>

namespace tonnenticker {

namespace {

int open_listener(int port) {
    const int listener = lwip_socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in local{};
    local.sin_family = AF_INET;
    local.sin_port = htons(port);
    local.sin_addr.s_addr = htonl(INADDR_ANY);
    if (lwip_bind(listener, reinterpret_cast<sockaddr*>(&local), sizeof local) != 0 ||
        lwip_listen(listener, 2) != 0) {
        lwip_close(listener);
        return -1;
    }
    return listener;
}

// False when the sender has closed the connection.
bool pass_on(int from, int to) {
    char data[512];
    const int size = lwip_recv(from, data, sizeof data, 0);
    if (size <= 0) return false;
    for (int sent = 0; sent < size;) {
        const int count = lwip_send(to, data + sent, size - sent, 0);
        if (count <= 0) return false;
        sent += count;
    }
    return true;
}

int listener = -1;

void run(void*) {
    for (;;) {
        // The computer comes from outside, the request from the board itself.
        int computer = -1;
        int request = -1;
        while (computer < 0 || request < 0) {
            sockaddr_in peer{};
            socklen_t length = sizeof peer;
            const int accepted = lwip_accept(listener, reinterpret_cast<sockaddr*>(&peer), &length);
            if (accepted < 0) continue;
            int& side = (ntohl(peer.sin_addr.s_addr) >> 24) == 127 ? request : computer;
            if (side >= 0) lwip_close(side);
            side = accepted;
        }
        for (bool open = true; open;) {
            fd_set readable;
            FD_ZERO(&readable);
            FD_SET(computer, &readable);
            FD_SET(request, &readable);
            lwip_select(std::max(computer, request) + 1, &readable, nullptr, nullptr, nullptr);
            if (FD_ISSET(computer, &readable)) open = pass_on(computer, request);
            if (open && FD_ISSET(request, &readable)) open = pass_on(request, computer);
        }
        lwip_close(computer);
        lwip_close(request);
    }
}

// --- Hotspot ---

int web_listener = -1;
int dns_socket = -1;

sockaddr_in on_board(int port) {
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    return address;
}

// Negative if there is none.
int connect_to_web_server() {
    const int client = lwip_socket(AF_INET, SOCK_STREAM, 0);
    if (client < 0) return -1;
    const sockaddr_in server = on_board(80);
    if (lwip_connect(client, reinterpret_cast<const sockaddr*>(&server), sizeof server) == 0) {
        return client;
    }
    lwip_close(client);
    return -1;
}

void pass_on_question() {
    static char data[600];
    sockaddr_in computer{};
    socklen_t length = sizeof computer;
    const int size = lwip_recvfrom(dns_socket, data, sizeof data, 0,
                                   reinterpret_cast<sockaddr*>(&computer), &length);
    const int question = lwip_socket(AF_INET, SOCK_DGRAM, 0);
    if (size <= 0 || question < 0) return;
    const timeval patience{1, 0};
    lwip_setsockopt(question, SOL_SOCKET, SO_RCVTIMEO, &patience, sizeof patience);
    const sockaddr_in server = on_board(53);
    lwip_sendto(question, data, size, 0, reinterpret_cast<const sockaddr*>(&server), sizeof server);
    const int answer = lwip_recv(question, data, sizeof data, 0);
    if (answer > 0) {
        lwip_sendto(dns_socket, data, answer, 0, reinterpret_cast<sockaddr*>(&computer), length);
    }
    lwip_close(question);
}

void run_hotspot_relay(void*) {
    struct Pair {
        int computer = -1;
        int server = -1;
    };
    std::array<Pair, 4> pairs;
    for (;;) {
        fd_set readable;
        FD_ZERO(&readable);
        FD_SET(web_listener, &readable);
        FD_SET(dns_socket, &readable);
        int last = std::max(web_listener, dns_socket);
        for (const Pair& pair : pairs) {
            if (pair.computer < 0) continue;
            FD_SET(pair.computer, &readable);
            FD_SET(pair.server, &readable);
            last = std::max({last, pair.computer, pair.server});
        }
        if (lwip_select(last + 1, &readable, nullptr, nullptr, nullptr) <= 0) continue;
        if (FD_ISSET(dns_socket, &readable)) pass_on_question();
        for (Pair& pair : pairs) {
            if (pair.computer < 0) continue;
            const bool open =
                (!FD_ISSET(pair.computer, &readable) || pass_on(pair.computer, pair.server)) &&
                (!FD_ISSET(pair.server, &readable) || pass_on(pair.server, pair.computer));
            if (open) continue;
            lwip_close(pair.computer);
            lwip_close(pair.server);
            pair = {};
        }
        if (!FD_ISSET(web_listener, &readable)) continue;
        const int computer = lwip_accept(web_listener, nullptr, nullptr);
        const auto free = std::find_if(pairs.begin(), pairs.end(),
                                       [](const Pair& pair) { return pair.computer < 0; });
        const int server = connect_to_web_server();
        if (computer >= 0 && free != pairs.end() && server >= 0) {
            *free = {computer, server};
            continue;
        }
        if (computer >= 0) lwip_close(computer);
        if (server >= 0) lwip_close(server);
    }
}

int usb_client = -1;

}  // namespace

bool TestRelay::start() {
    static StackType_t stack[3072];
    static StaticTask_t task;
    if (listener >= 0) return true;
    listener = open_listener(kPort);
    if (listener < 0) return false;
    xTaskCreateStaticPinnedToCore(run, "relay", sizeof stack, nullptr, 2, stack, &task, 0);
    return true;
}

bool HotspotRelay::start() {
    static StackType_t stack[3072];
    static StaticTask_t task;
    if (web_listener >= 0) return true;
    // lwIP has 16 sockets, and every connection through this relay takes three of them.
    if (usb_client >= 0) lwip_close(usb_client);
    usb_client = -1;
    dns_socket = lwip_socket(AF_INET, SOCK_DGRAM, 0);
    sockaddr_in local{};
    local.sin_family = AF_INET;
    local.sin_port = htons(kDnsPort);
    if (lwip_bind(dns_socket, reinterpret_cast<sockaddr*>(&local), sizeof local) != 0) return false;
    web_listener = open_listener(kWebPort);
    if (web_listener < 0) return false;
    xTaskCreateStaticPinnedToCore(run_hotspot_relay, "hotspot relay", sizeof stack, nullptr, 2,
                                  stack, &task, 0);
    return true;
}

bool HotspotRelay::ask(const std::string& request) {
    if (usb_client >= 0) lwip_close(usb_client);
    usb_client = connect_to_web_server();
    return usb_client >= 0 && lwip_send(usb_client, request.data(), request.size(), 0) ==
                                  static_cast<int>(request.size());
}

std::string HotspotRelay::answer() {
    char data[300];
    const int size = lwip_recv(usb_client, data, sizeof data, MSG_DONTWAIT);
    return size > 0 ? std::string(data, size) : "";
}

}  // namespace tonnenticker

#endif
