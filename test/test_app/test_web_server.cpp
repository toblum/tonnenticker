// The web server and the name server of the hotspot, over real connections within this computer.

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#include <unity.h>

#include <algorithm>
#include <random>
#include <string>
#include <vector>

#include "hotspot_dns.h"
#include "web_server.h"

using namespace tonnenticker;

namespace {

constexpr char kFile[] = "from the flash";

// With zeros inside
template <size_t kSize>
std::string bytes(const char (&literal)[kSize]) {
    return {literal, kSize - 1};
}

sockaddr_in local(int port) {
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    return address;
}

struct Server {
    std::unique_ptr<WebServer> server = WebServer::open("127.0.0.1", 0);
    uint32_t now_ms = 0;
    std::vector<WebRequest> requests;
    std::string body = "hello";

    Server() { TEST_ASSERT_NOT_NULL(server.get()); }

    // Even within one computer it takes a moment until something arrives.
    void run(int rounds = 5) {
        for (int i = 0; i < rounds; ++i) {
            usleep(50);
            server->poll(now_ms, [this](const WebRequest& request) {
                requests.push_back(request);
                if (request.target == "/file") {
                    return WebResponse{200, "Content-Type: text/plain\r\n", "", kFile};
                }
                return WebResponse{200, "X-Test: yes\r\n", body};
            });
        }
    }
};

struct Client {
    Server& server;
    int fd = socket(AF_INET, SOCK_STREAM, 0);

    explicit Client(Server& server) : server(server) {
        const sockaddr_in address = local(server.server->port());
        TEST_ASSERT_EQUAL(0, connect(fd, reinterpret_cast<const sockaddr*>(&address),
                                     sizeof address));
        fcntl(fd, F_SETFL, O_NONBLOCK);
    }
    ~Client() { close(fd); }

    void send(const std::string& data) {
        ::send(fd, data.data(), data.size(), MSG_NOSIGNAL);
        server.run();
    }
    // Waits up to a second for something to arrive, then takes all of it. `closed` tells whether the
    // server has hung up.
    std::string receive() {
        std::string text;
        char data[65536];
        for (int waited = 0; waited < 2000 && !closed;) {
            const ssize_t size = recv(fd, data, sizeof data, 0);
            if (size > 0) {
                text.append(data, size);
                server.run(1);
                continue;
            }
            closed = size == 0 || errno != EAGAIN;
            waited += text.empty() ? 1 : 20;
            server.run();
        }
        return text;
    }
    bool closed = false;

    std::string ask(const std::string& request) {
        send(request);
        return receive();
    }
};

const std::string kGet = "GET / HTTP/1.1\r\nHost: test\r\n\r\n";

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

void assert_contains(const std::string& text, const std::string& part) {
    TEST_ASSERT_TRUE_MESSAGE(contains(text, part), text.c_str());
}

}  // namespace

static void test_answers_a_request() {
    Server server;
    Client client(server);
    const std::string answer = client.ask(
        "POST /a?b=c HTTP/1.1\r\nhost: 4.3.2.1 \r\nORIGIN:http://4.3.2.1\r\nCookie: x\r\n"
        "Content-Type: application/json\r\nContent-Length: 2\r\n\r\n{}");

    TEST_ASSERT_EQUAL(1, server.requests.size());
    const WebRequest& request = server.requests[0];
    TEST_ASSERT_EQUAL_STRING("POST", request.method.c_str());
    TEST_ASSERT_EQUAL_STRING("/a?b=c", request.target.c_str());
    TEST_ASSERT_EQUAL_STRING("4.3.2.1", request.host.c_str());
    TEST_ASSERT_EQUAL_STRING("http://4.3.2.1", request.origin.c_str());
    TEST_ASSERT_EQUAL_STRING("application/json", request.content_type.c_str());
    TEST_ASSERT_EQUAL_STRING("{}", request.body.c_str());
    TEST_ASSERT_EQUAL(0, answer.find("HTTP/1.1 200 "));
    assert_contains(answer, "\r\nX-Test: yes\r\n");
    assert_contains(answer, "\r\nContent-Length: 5\r\n");
    assert_contains(answer, "\r\n\r\nhello");
}

static void test_a_request_may_arrive_byte_by_byte() {
    Server server;
    Client client(server);
    for (const char byte : std::string("POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 3\r\n\r\nabc")) {
        client.send(std::string(1, byte));
    }
    TEST_ASSERT_EQUAL(1, server.requests.size());
    TEST_ASSERT_EQUAL_STRING("abc", server.requests[0].body.c_str());
    assert_contains(client.receive(), "hello");
}

static void test_a_connection_can_be_used_again() {
    Server server;
    Client client(server);
    assert_contains(client.ask(kGet), "hello");
    assert_contains(client.ask("GET /file HTTP/1.1\r\nHost: x\r\n\r\n"), kFile);
    client.ask(kGet + kGet);  // both at once
    TEST_ASSERT_EQUAL(4, server.requests.size());
    TEST_ASSERT_FALSE(client.closed);

    client.ask("GET / HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n");
    client.receive();
    TEST_ASSERT_TRUE(client.closed);
    Client old(server);
    old.ask("GET / HTTP/1.0\r\nHost: x\r\n\r\n");
    old.receive();
    TEST_ASSERT_TRUE(old.closed);
}

static void test_head_gets_no_body() {
    Server server;
    Client client(server);
    const std::string answer = client.ask("HEAD / HTTP/1.1\r\nHost: x\r\n\r\n");
    TEST_ASSERT_EQUAL_STRING("GET", server.requests[0].method.c_str());
    assert_contains(answer, "Content-Length: 5\r\n");
    TEST_ASSERT_FALSE(contains(answer, "hello"));
}

static void test_a_large_answer_does_not_wait_for_a_slow_client() {
    Server server;
    server.body = std::string(20'000'000, 'x');
    Client slow(server);
    slow.send(kGet);
    server.body = "hello";
    Client other(server);
    assert_contains(other.ask(kGet), "hello");
    std::string answer;
    for (int i = 0; i < 100 && answer.size() < 20'000'000; ++i) answer += slow.receive();
    TEST_ASSERT_GREATER_THAN(20'000'000, answer.size());
}

static void test_refuses_what_is_no_proper_request() {
    const std::string long_line(5000, 'a');
    const struct {
        const char* status;
        std::string request;
    } kCases[] = {
        {"400", "nonsense\r\n\r\n"},
        {"400", "\x16\x03\x01\x02\r\n\r\n"},  // HTTPS
        {"400", "GET http://4.3.2.1/ HTTP/1.1\r\nHost: x\r\n\r\n"},
        {"400", "GET / HTTP/2.0\r\n\r\n"},
        {"400", "GET / HTTP/1.1\r\n\r\n"},  // without a host
        {"400", "GET / HTTP/1.1\r\nHost: a\r\nHost: b\r\n\r\n"},
        {"400", "GET / HTTP/1.1\r\nHost : a\r\n\r\n"},
        {"400", "GET / HTTP/1.1\r\nno colon\r\n\r\n"},
        {"400", bytes("GET / HTTP/1.1\r\nHost: a\0b\r\n\r\n")},
        {"400", "POST / HTTP/1.1\r\nHost: x\r\nContent-Length: -1\r\n\r\n"},
        {"400", "POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 1\r\nContent-Length: 2\r\n\r\n"},
        {"405", "PUT / HTTP/1.1\r\nHost: x\r\n\r\n"},
        {"411", "POST / HTTP/1.1\r\nHost: x\r\n\r\n"},
        {"411", "POST / HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: chunked\r\n\r\n0\r\n\r\n"},
        {"413", "POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 1025\r\n\r\n"},
        {"413", "POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 99999999999999999999\r\n\r\n"},
        {"414", "GET /" + long_line + " HTTP/1.1\r\nHost: x\r\n\r\n"},
        {"431", "GET / HTTP/1.1\r\nHost: x\r\n" + std::string(20000, 'b')},
        {"431", "GET / HTTP/1.1\r\nHost: " + long_line + "\r\n\r\n"},
        // Only the first digit fits into the longest line, the number would be another one.
        {"431", "POST / HTTP/1.1\r\nHost: x\r\nContent-Length:" +
                    std::string(RequestParser::kLongestLine - 16, ' ') + "12\r\n\r\na"},
    };
    Server server;
    for (const auto& test : kCases) {
        Client client(server);
        std::string answer = client.ask(test.request);
        answer += client.receive();
        TEST_ASSERT_EQUAL_MESSAGE(0, answer.find(std::string("HTTP/1.1 ") + test.status),
                                  test.request.substr(0, 80).c_str());
        TEST_ASSERT_TRUE(client.closed);
    }
    TEST_ASSERT_EQUAL(0, server.requests.size());

    // A line of exactly the longest length counts in full.
    Client full(server);
    assert_contains(full.ask("POST / HTTP/1.1\r\nHost: x\r\nContent-Length:" +
                             std::string(RequestParser::kLongestLine - 18, ' ') +
                             "12\r\n\r\nabcdefghijkl"),
                    "hello");
    TEST_ASSERT_EQUAL_STRING("abcdefghijkl", server.requests.back().body.c_str());

    // Long headers that nobody needs are fine.
    Client client(server);
    assert_contains(client.ask("GET / HTTP/1.1\r\nCookie: " + long_line + "\r\nHost: x\r\n\r\n"),
                    "hello");
}

static void test_silent_clients_do_not_keep_others_out() {
    Server server;
    std::vector<std::unique_ptr<Client>> silent;
    for (int i = 0; i < 12; ++i) {
        silent.push_back(std::make_unique<Client>(server));
        silent.back()->send(i % 2 ? "GET / HT" : "");
        server.now_ms += 1000;
    }
    Client client(server);
    assert_contains(client.ask(kGet), "hello");
    TEST_ASSERT_FALSE(client.closed);

    // Afterwards every connection ends some time.
    server.now_ms += 60'000;
    server.run();
    client.receive();
    TEST_ASSERT_TRUE(client.closed);
}

static void test_a_newcomer_waits_for_connections_in_use() {
    Server server;
    Client first(server);
    Client second(server);
    Client third(server);
    for (Client* client : {&first, &second, &third}) assert_contains(client->ask(kGet), "hello");
    Client newcomer(server);
    newcomer.send(kGet);
    server.now_ms += 400;
    server.run();
    TEST_ASSERT_EQUAL(3, server.requests.size());
    // A request that has arrived is always answered, however long the pause before it was.
    server.now_ms += 5000;
    ::send(first.fd, kGet.data(), kGet.size(), 0);
    usleep(1000);
    assert_contains(first.receive(), "hello");
    assert_contains(newcomer.receive(), "hello");
}

static void test_places_rotate_while_somebody_waits() {
    // More phones than connections, all of which ask more than once a second.
    struct Phone {
        std::unique_ptr<Client> client = {};  // no more than the server lets wait, or connecting blocks
        std::string answer = {};
        bool asked = false;
        uint32_t since_ms = 0;  // the question or the answer
        int answers = 0;
        uint32_t longest_wait_ms = 0;
    };
    Server server;
    for (const size_t count : {3u, 4u}) {
        std::vector<Phone> phones(count);
        int closed = 0;
        for (int i = 0; i < 6000; ++i) {
            ++server.now_ms;
            server.run(1);
            for (Phone& phone : phones) {
                if (!phone.client) {
                    phone.client = std::make_unique<Client>(server);
                    break;  // the next one only after the server has had its turn
                }
                const uint32_t passed_ms = server.now_ms - phone.since_ms;
                if (!phone.asked) {
                    if (passed_ms < 300) continue;
                    ::send(phone.client->fd, kGet.data(), kGet.size(), MSG_NOSIGNAL);
                    phone.asked = true;
                    phone.since_ms = server.now_ms;
                    phone.answer.clear();
                    continue;
                }
                phone.longest_wait_ms = std::max(phone.longest_wait_ms, passed_ms);
                char data[500];
                const ssize_t size = recv(phone.client->fd, data, sizeof data, 0);
                if (size > 0) phone.answer.append(data, size);
                const bool complete = contains(phone.answer, "\r\n\r\nhello");
                const bool last = contains(phone.answer, "Connection: close\r\n");
                // Never cut, and the end is announced.
                if (size == 0) TEST_ASSERT_TRUE(complete && last);
                if (!complete || (last && size != 0)) continue;
                if (last) phone.client.reset();
                closed += last;
                phone.asked = false;
                phone.since_ms = server.now_ms;
                ++phone.answers;
            }
        }
        for (const Phone& phone : phones) {
            TEST_ASSERT_GREATER_THAN(8, phone.answers);
            TEST_ASSERT_LESS_THAN(700, phone.longest_wait_ms);
        }
        TEST_ASSERT_EQUAL(count > 3, closed > 0);
    }
}

static void test_requests_sent_ahead_do_not_keep_a_place() {
    Server server;
    std::vector<std::unique_ptr<Client>> busy;
    for (int i = 0; i < 3; ++i) busy.push_back(std::make_unique<Client>(server));
    server.run();
    Client newcomer(server);
    ::send(newcomer.fd, kGet.data(), kGet.size(), 0);
    std::string answers;
    for (int second = 0; second < 12; ++second) {
        for (std::unique_ptr<Client>& client : busy) {
            if (!client) continue;
            client->send(kGet + kGet + kGet);
            answers = client->receive();
            if (client->closed) client.reset();
        }
        server.now_ms += 1000;
    }
    assert_contains(newcomer.receive(), "hello");
}

static void test_an_answer_ends_although_somebody_takes_it_slowly() {
    Server server;
    server.body = std::string(20'000'000, 'x');
    std::vector<std::unique_ptr<Client>> slow;
    for (int i = 0; i < 3; ++i) {
        slow.push_back(std::make_unique<Client>(server));
        slow.back()->send(kGet);
    }
    server.body = "hello";
    TEST_ASSERT_EQUAL(3, server.server->answering());
    Client newcomer(server);
    newcomer.send(kGet);
    for (int second = 0; second < 10; ++second) {
        TEST_ASSERT_EQUAL(3, server.server->connections());
        TEST_ASSERT_EQUAL(3, server.requests.size());
        char some[100'000];
        for (const auto& client : slow) TEST_ASSERT_GREATER_THAN(0, recv(client->fd, some, sizeof some, 0));
        server.now_ms += 1000;
        server.run();
    }
    assert_contains(newcomer.receive(), "hello");
}

static void test_random_requests_do_no_harm() {
    std::mt19937 random(1);
    Server server;
    const std::string valid =
        "POST /state HTTP/1.1\r\nHost: 4.3.2.1\r\nContent-Length: 12\r\n\r\n{\"a\":\"b\"}   ";
    for (int i = 0; i < 3000; ++i) {
        std::string request = valid;
        for (int k = 0; k < 4; ++k) {
            const size_t at = random() % request.size();
            switch (random() % 3) {
                case 0: request[at] = static_cast<char>(random()); break;
                case 1: request.erase(at, random() % 9); break;
                default: request.insert(at, request.substr(random() % request.size(), 9));
            }
        }
        Client client(server);
        client.send(request);
    }
    Client client(server);
    assert_contains(client.ask(kGet), "hello");
}

static std::string ask_name_server(const std::string& question) {
    const std::unique_ptr<HotspotDns> dns = HotspotDns::open("127.0.0.1", 0);
    TEST_ASSERT_NOT_NULL(dns.get());
    const int fd = socket(AF_INET, SOCK_DGRAM, 0);
    const sockaddr_in address = local(dns->port());
    connect(fd, reinterpret_cast<const sockaddr*>(&address), sizeof address);
    send(fd, question.data(), question.size(), 0);
    for (int i = 0; i < 5; ++i) {
        usleep(50);
        dns->poll();
    }
    char data[600];
    const ssize_t size = recv(fd, data, sizeof data, MSG_DONTWAIT);
    close(fd);
    return size > 0 ? std::string(data, size) : "";
}

// Built by hand from RFC 1035
const std::string kHeader = bytes("\x12\x34\x01\x00\x00\x01\x00\x00\x00\x00\x00\x00");
const std::string kName = bytes("\x07" "captive\x05" "apple\x03" "com\x00");

static void test_every_name_leads_to_the_device() {
    const std::string question = kHeader + kName + bytes("\x00\x01\x00\x01");
    const std::string expected =
        bytes("\x12\x34\x85\x80\x00\x01\x00\x01\x00\x00\x00\x00") + kName +
        bytes("\x00\x01\x00\x01") +
        bytes("\xC0\x0C\x00\x01\x00\x01\x00\x00\x00\x00\x00\x04\x7F\x00\x00\x01");
    TEST_ASSERT_TRUE(ask_name_server(question) == expected);

    // The same with an extension (EDNS) behind it
    std::string extended = question + bytes("\x00\x00\x29\x04\xD0\x00\x00\x00\x00\x00\x00");
    extended[11] = 1;
    TEST_ASSERT_TRUE(ask_name_server(extended) == expected);
}

static void test_other_questions_get_an_empty_answer() {
    // There is no IPv6 address (type 28), but the name exists.
    const std::string answer = ask_name_server(kHeader + kName + bytes("\x00\x1C\x00\x01"));
    TEST_ASSERT_TRUE(answer.substr(0, 12) ==
                     bytes("\x12\x34\x85\x80\x00\x01\x00\x00\x00\x00\x00\x00"));
}

static void test_damaged_questions_are_ignored() {
    const std::string question = kHeader + kName + bytes("\x00\x01\x00\x01");
    for (size_t length = 0; length < question.size(); ++length) {
        TEST_ASSERT_EQUAL(0, ask_name_server(question.substr(0, length)).size());
    }
    std::string answer = question;
    answer[2] = static_cast<char>(0x81);  // never answer an answer
    TEST_ASSERT_EQUAL(0, ask_name_server(answer).size());
    TEST_ASSERT_EQUAL(0, ask_name_server(kHeader + bytes("\xC0\x0C\x00\x01\x00\x01")).size());
    TEST_ASSERT_EQUAL(0, ask_name_server(kHeader + std::string(300, '\x3F')).size());
}

void run_web_server_tests() {
    RUN_TEST(test_answers_a_request);
    RUN_TEST(test_a_request_may_arrive_byte_by_byte);
    RUN_TEST(test_a_connection_can_be_used_again);
    RUN_TEST(test_head_gets_no_body);
    RUN_TEST(test_a_large_answer_does_not_wait_for_a_slow_client);
    RUN_TEST(test_refuses_what_is_no_proper_request);
    RUN_TEST(test_silent_clients_do_not_keep_others_out);
    RUN_TEST(test_a_newcomer_waits_for_connections_in_use);
    RUN_TEST(test_places_rotate_while_somebody_waits);
    RUN_TEST(test_requests_sent_ahead_do_not_keep_a_place);
    RUN_TEST(test_an_answer_ends_although_somebody_takes_it_slowly);
    RUN_TEST(test_random_requests_do_no_harm);
    RUN_TEST(test_every_name_leads_to_the_device);
    RUN_TEST(test_other_questions_get_an_empty_answer);
    RUN_TEST(test_damaged_questions_are_ignored);
}
