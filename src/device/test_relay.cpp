#ifdef TONNENTICKER_DEV

#include "test_relay.h"

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <lwip/sockets.h>

#include <algorithm>

namespace tonnenticker {

namespace {

int open_listener() {
    const int listener = lwip_socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in local{};
    local.sin_family = AF_INET;
    local.sin_port = htons(TestRelay::kPort);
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
    static char data[1024];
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

}  // namespace

bool TestRelay::start() {
    static StackType_t stack[3072];
    static StaticTask_t task;
    if (listener >= 0) return true;
    listener = open_listener();
    if (listener < 0) return false;
    xTaskCreateStaticPinnedToCore(run, "relay", sizeof stack, nullptr, 2, stack, &task, 0);
    return true;
}

}  // namespace tonnenticker

#endif
