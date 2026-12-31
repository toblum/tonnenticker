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
#include "local_name.h"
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

// Takes files, up to a certain size.
struct Receiver : WebReceiver {
    std::string file = {};
    size_t limit = SIZE_MAX;
    bool busy = false;
    int finished = 0;
    int cancelled = 0;

    bool ready() override { return !busy; }
    bool write(std::string_view piece) override {
        file += piece;
        return file.size() <= limit;
    }
    WebResponse finish() override {
        ++finished;
        return {200, "", file.size() <= limit ? "all there" : "enough"};
    }
    void cancel() override { ++cancelled; }
};

struct Server {
    Receiver receiver;  // for POST /file, lives longer than the server
    std::unique_ptr<WebServer> server = WebServer::open("127.0.0.1", 0);
    uint32_t now_ms = 0;
    std::vector<WebRequest> requests;
    std::string body = "hello";
    bool later = false;  // for GET /long

    Server() { TEST_ASSERT_NOT_NULL(server.get()); }

    // Even within one computer it takes a moment until something arrives.
    void run(int rounds = 5) {
        for (int i = 0; i < rounds; ++i) {
            usleep(50);
            server->poll(now_ms, [this](const WebRequest& request) {
                requests.push_back(request);
                if (request.target == "/file" && request.file_size) {
                    WebResponse response;
                    response.receiver = &receiver;
                    return response;
                }
                if (request.target == "/long" && later) {
                    WebResponse response;
                    response.later = true;
                    return response;
                }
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
    for (Client* client : {&first, &second}) assert_contains(client->ask(kGet), "hello");
    Client newcomer(server);
    newcomer.send(kGet);
    server.now_ms += 400;
    server.run();
    TEST_ASSERT_EQUAL(2, server.requests.size());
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
    for (const size_t count : {2u, 3u}) {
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
        TEST_ASSERT_EQUAL(count > 2, closed > 0);
    }
}

static void test_requests_sent_ahead_do_not_keep_a_place() {
    Server server;
    std::vector<std::unique_ptr<Client>> busy;
    for (int i = 0; i < 2; ++i) busy.push_back(std::make_unique<Client>(server));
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
    for (int i = 0; i < 2; ++i) {
        slow.push_back(std::make_unique<Client>(server));
        slow.back()->send(kGet);
    }
    server.body = "hello";
    TEST_ASSERT_EQUAL(2, server.server->answering());
    Client newcomer(server);
    newcomer.send(kGet);
    for (int second = 0; second < 10; ++second) {
        TEST_ASSERT_EQUAL(2, server.server->connections());
        TEST_ASSERT_EQUAL(2, server.requests.size());
        char some[100'000];
        for (const auto& client : slow) TEST_ASSERT_GREATER_THAN(0, recv(client->fd, some, sizeof some, 0));
        server.now_ms += 1000;
        server.run();
    }
    assert_contains(newcomer.receive(), "hello");
}

static std::string file_head(const std::string& target, size_t size) {
    return "POST " + target + " HTTP/1.1\r\nHost: x\r\nContent-Type: application/octet-stream\r\n"
           "Content-Length: " + std::to_string(size) + "\r\n\r\n";
}

// Sends all of it without waiting for the answer, as browsers do.
static std::string upload(Client& client, const std::string& data) {
    for (size_t sent = 0; sent < data.size();) {
        const ssize_t size = send(client.fd, data.data() + sent, data.size() - sent, MSG_NOSIGNAL);
        if (size > 0) sent += size;
        client.server.run(1);
        if (size < 0 && errno != EAGAIN) return "broken connection";
    }
    return client.receive();
}

static std::string some_file(size_t size) {
    std::string file;
    for (size_t i = 0; i < size; ++i) file += static_cast<char>(i * 7 + i / 251);
    return file;
}

static void test_a_file_arrives_in_pieces() {
    Server server;
    for (const size_t size : {0u, 1u, 700u, 300'000u}) {
        server.receiver.file.clear();
        const std::string file = some_file(size);
        Client client(server);
        assert_contains(upload(client, file_head("/file", size) + file), "all there");
        TEST_ASSERT_TRUE(server.receiver.file == file);
        TEST_ASSERT_TRUE(*server.requests.back().file_size == size);
        TEST_ASSERT_EQUAL_STRING("", server.requests.back().body.c_str());
    }
    TEST_ASSERT_EQUAL(4, server.receiver.finished);
    TEST_ASSERT_EQUAL(0, server.receiver.cancelled);
}

static void test_who_sends_an_unwanted_file_gets_the_answer_all_the_same() {
    Server server;
    const std::string file = some_file(500'000);
    Client client(server);
    assert_contains(upload(client, file_head("/", file.size()) + file), "hello");
    server.receiver.limit = 1000;
    Client other(server);
    assert_contains(upload(other, file_head("/file", file.size()) + file), "enough");
    TEST_ASSERT_LESS_THAN(2000, server.receiver.file.size());
    TEST_ASSERT_EQUAL(1, server.receiver.finished);
    TEST_ASSERT_EQUAL(0, server.receiver.cancelled);
}

// Otherwise the browser would never learn why.
static void test_the_rest_of_an_unwanted_file_may_take_a_while() {
    const std::string file = some_file(6000);
    for (const auto& [path, answer] : {std::pair{"/", "hello"}, std::pair{"/file", "enough"}}) {
        Server server;
        server.receiver.limit = 1000;
        Client slow(server);
        slow.send(file_head(path, file.size()) + file.substr(0, 1500));
        for (int i = 0; i < 4; ++i) {
            server.now_ms += 5000;
            slow.send(file.substr(0, 1000));
        }
        TEST_ASSERT_EQUAL_STRING("", slow.receive().c_str());
        slow.send(file.substr(0, 500));
        assert_contains(slow.receive(), answer);
    }
}

static void test_unwanted_files_are_not_in_the_way() {
    const std::string file = some_file(100'000);
    const std::string head = file_head("/", 2'000'000);
    Server server;
    {
        Client first(server), second(server);
        first.send(head + file.substr(0, 1000));
        second.send(head + file.substr(0, 1000));
        // Only one at a time may go on, the other one gets its answer now.
        assert_contains(second.receive(), "hello");
        TEST_ASSERT_EQUAL_STRING("", first.receive().c_str());
        for (int i = 0; i < 3; ++i) {
            Client other(server);
            assert_contains(other.ask(kGet), "hello");
            first.send(file.substr(0, 1000));
            Client again(server);
            again.send(head + file.substr(0, 1000));
        }
    }
    // The same if the device has wanted them at first.
    server.receiver.limit = 1000;
    Client first(server), second(server);
    for (Client* client : {&first, &second}) client->send(file_head("/file", 2'000'000) + file.substr(0, 2000));
    Client other(server);
    assert_contains(other.ask(kGet), "hello");
    TEST_ASSERT_EQUAL(0, server.now_ms);
}

static void test_a_file_that_stops_arriving_is_given_up() {
    Server server;
    {
        Client gone(server);
        gone.send(file_head("/file", 1000) + "abc");
    }
    server.run();
    TEST_ASSERT_EQUAL(1, server.receiver.cancelled);

    Client silent(server);
    silent.send(file_head("/file", 1000) + "abc");
    server.now_ms += 9000;
    silent.send("d");
    server.now_ms += 9000;
    server.run();
    TEST_ASSERT_EQUAL(1, server.receiver.cancelled);
    server.now_ms += 2000;
    server.run();
    TEST_ASSERT_EQUAL(2, server.receiver.cancelled);

    // Byte by byte, but not for ever
    Client slow(server);
    slow.send(file_head("/file", 1000));
    int seconds = 0;
    for (; server.receiver.cancelled < 3 && seconds < 900; seconds += 5) {
        slow.send("a");
        server.now_ms += 5000;
        server.run();
    }
    TEST_ASSERT_TRUE(seconds > 200 && seconds < 400);

    Client last(server);
    last.send(file_head("/file", 1000) + "abc");
    server.server.reset();
    TEST_ASSERT_EQUAL(4, server.receiver.cancelled);
    TEST_ASSERT_EQUAL(0, server.receiver.finished);
}

static void test_a_file_waits_until_it_is_wanted_and_others_are_served_meanwhile() {
    Server server;
    server.receiver.busy = true;
    Client client(server);
    client.send(file_head("/file", 3) + "ab");
    for (int second = 0; second < 30; ++second) {
        server.now_ms += 1000;
        auto other = std::make_unique<Client>(server);
        Client waiting(server);  // for the same place
        assert_contains(other->ask(kGet), "hello");
        other.reset();
        assert_contains(waiting.ask(kGet), "hello");
    }
    TEST_ASSERT_EQUAL_STRING("", server.receiver.file.c_str());
    server.receiver.busy = false;
    client.send("c");
    assert_contains(client.receive(), "all there");
    TEST_ASSERT_EQUAL_STRING("abc", server.receiver.file.c_str());
}

static void test_who_waits_for_an_answer_is_not_in_the_way() {
    const std::string kLong = "GET /long HTTP/1.1\r\nHost: test\r\n\r\n";
    Server server;
    server.later = true;
    Client first(server), second(server);
    first.send(kLong + kGet);  // does not get the second answer first
    second.send(kLong);
    TEST_ASSERT_FALSE(server.server->sends_much());
    for (int second = 0; second < 30; ++second) {
        server.now_ms += 1000;
        Client other(server);
        assert_contains(other.ask(kGet), "hello");
    }
    TEST_ASSERT_EQUAL_STRING("", first.receive().c_str());
    {
        Client gone(server);
        gone.send(kLong);
    }
    server.run();
    server.now_ms += 1000;
    server.run();
    TEST_ASSERT_EQUAL(2, server.server->connections());
    server.later = false;
    server.body = "here it is";
    const std::string both = first.receive();
    TEST_ASSERT_TRUE(both.find("here it is") != both.rfind("here it is"));
    assert_contains(second.receive(), "here it is");

    server.later = true;
    server.now_ms += 2000;  // the others have to make room
    Client forever(server);
    forever.send(kLong);
    server.now_ms += 41000;
    server.run();
    TEST_ASSERT_EQUAL_STRING("", forever.receive().c_str());
    TEST_ASSERT_TRUE(forever.closed);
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

// Plays the rest of the network for the name service: everything it says to all arrives here.
struct Network {
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    int port = 0;
    std::unique_ptr<LocalName> device;
    uint32_t now_ms = 0;

    explicit Network(int number = 1) {
        sockaddr_in address = local(0);
        socklen_t length = sizeof address;
        bind(fd, reinterpret_cast<sockaddr*>(&address), length);
        getsockname(fd, reinterpret_cast<sockaddr*>(&address), &length);
        fcntl(fd, F_SETFL, O_NONBLOCK);
        port = ntohs(address.sin_port);
        device = LocalName::open("127.0.0.1", "255.0.0.0", number, 0, "127.0.0.1", port);
        TEST_ASSERT_NOT_NULL(device.get());
    }
    ~Network() { close(fd); }

    void run_for(uint32_t ms) {
        for (const uint32_t end = now_ms + ms; now_ms < end; now_ms += 50) device->poll(now_ms);
    }
    // Everything heard meanwhile
    std::vector<std::string> hear() {
        std::vector<std::string> packets;
        char data[1500];
        for (int waited = 0; waited < 50; ++waited) {
            const ssize_t size = recv(fd, data, sizeof data, 0);
            if (size >= 0) packets.emplace_back(data, size);
            else usleep(100);
        }
        return packets;
    }
    void say(const std::string& packet) {
        const sockaddr_in address = local(device->port());
        sendto(fd, packet.data(), packet.size(), 0, reinterpret_cast<const sockaddr*>(&address),
               sizeof address);
        for (int i = 0; i < 20; ++i) {  // it takes a moment to arrive
            usleep(100);
            device->poll(now_ms);
        }
    }
    std::string ask(const std::string& packet) {
        hear();
        say(packet);
        const std::vector<std::string> answers = hear();
        return answers.empty() ? "" : answers[0];
    }
};

const std::string kLocalName = bytes("\x0ctonnenticker\5local\0");
const std::string kSecondName = bytes("\x0etonnenticker-2\5local\0");
const std::string kAskAddress = bytes("\0\1\0\1");

std::string question(const std::string& name, const std::string& type = kAskAddress) {
    return bytes("\x12\x34\0\0\0\1\0\0\0\0\0\0") + name + type;
}
std::string claim(const std::string& name, const std::string& address, const std::string& seconds = bytes("\0\0\0\x78")) {
    return bytes("\0\0\x84\0\0\0\0\1\0\0\0\0") + name + bytes("\0\1\x80\1") + seconds + bytes("\0\4") + address;
}

static void test_the_name_leads_to_the_device() {
    Network network;
    TEST_ASSERT_EQUAL_STRING("", network.device->name().c_str());
    network.run_for(700);
    TEST_ASSERT_EQUAL_STRING("", network.device->name().c_str());
    TEST_ASSERT_EQUAL(3, network.hear().size());  // asks whether it is free
    network.run_for(200);
    TEST_ASSERT_EQUAL_STRING("tonnenticker.local", network.device->name().c_str());
    TEST_ASSERT_EQUAL(1, network.hear().size());

    const std::string answer = network.ask(question(bytes("\x0cTonnenTicker\5LOCAL\0")));
    TEST_ASSERT_TRUE(answer.substr(0, 12) == bytes("\x12\x34\x84\0\0\1\0\1\0\0\0\1"));
    TEST_ASSERT_TRUE(contains(answer, kLocalName + bytes("\0\1\0\1\0\0\0\x0a\0\4\x7f\0\0\1")));
    // Nobody shall wait for an IPv6 address.
    const std::string other = network.ask(question(kLocalName, bytes("\0\x1c\0\1")));
    TEST_ASSERT_FALSE(contains(other, bytes("\x7f\0\0\1")));
    TEST_ASSERT_TRUE(contains(other, bytes("\0\x2f\0\1")));
    // Everybody else has to answer for themselves.
    TEST_ASSERT_EQUAL(0, network.ask(question(kSecondName)).size());
    TEST_ASSERT_EQUAL(0, network.ask(question(bytes("\x0ctonnenticker\3com\0"))).size());
    TEST_ASSERT_EQUAL(0, network.ask(question(kLocalName, bytes("\0\x10\0\1"))).size());
}

static void test_a_name_that_is_taken_gets_a_number() {
    Network network;
    network.run_for(100);
    network.say(claim(kLocalName, bytes("\x7f\0\0\2")));
    network.run_for(1000);
    TEST_ASSERT_EQUAL_STRING("tonnenticker-2.local", network.device->name().c_str());
    TEST_ASSERT_EQUAL(2, network.device->number());
    TEST_ASSERT_TRUE(contains(network.ask(question(kSecondName)), bytes("\x7f\0\0\1")));
    TEST_ASSERT_EQUAL(0, network.ask(question(kLocalName)).size());

    // The device asks for this name first the next time.
    Network later(2);
    later.run_for(1000);
    TEST_ASSERT_EQUAL_STRING("tonnenticker-2.local", later.device->name().c_str());

    // Somebody else suddenly has it, too: it asks again and makes way.
    network.say(claim(kSecondName, bytes("\x7f\0\0\2")));
    TEST_ASSERT_EQUAL_STRING("", network.device->name().c_str());
    network.run_for(100);
    network.say(claim(kSecondName, bytes("\x7f\0\0\2")));
    network.run_for(1000);
    TEST_ASSERT_EQUAL_STRING("tonnenticker-3.local", network.device->name().c_str());
}

static void test_the_own_address_and_goodbyes_are_no_conflict() {
    Network network;
    network.run_for(1000);
    network.say(claim(kLocalName, bytes("\x7f\0\0\1")));
    network.say(claim(kLocalName, bytes("\x7f\0\0\2"), bytes("\0\0\0\0")));
    TEST_ASSERT_EQUAL_STRING("tonnenticker.local", network.device->name().c_str());
}

static void test_two_devices_that_start_at_once_get_different_names() {
    // The other one is looking for the name, too. The higher address wins.
    const auto probe = [](const std::string& address) {
        return bytes("\0\0\0\0\0\1\0\0\0\1\0\0") + kLocalName + bytes("\0\xff\0\1") + kLocalName +
               bytes("\0\1\0\1\0\0\0\x78\0\4") + address;
    };
    Network network;
    network.run_for(100);
    network.say(probe(bytes("\x7f\0\0\0")));
    network.run_for(900);
    TEST_ASSERT_EQUAL_STRING("tonnenticker.local", network.device->name().c_str());

    Network loser;
    loser.run_for(100);
    loser.say(probe(bytes("\x7f\0\0\2")));
    loser.run_for(900);
    TEST_ASSERT_EQUAL_STRING("", loser.device->name().c_str());
    loser.say(claim(kLocalName, bytes("\x7f\0\0\2")));
    loser.run_for(1000);
    TEST_ASSERT_EQUAL_STRING("tonnenticker-2.local", loser.device->name().c_str());
}

static void test_nonsense_does_not_disturb_the_name_service() {
    Network network;
    network.run_for(1000);
    std::mt19937 random(11);
    const std::string good[] = {question(kLocalName), claim(kLocalName, bytes("\x7f\0\0\1")),
                                question(bytes("\xc0\x0c")), question(bytes("\xc0\xff"))};
    for (int i = 0; i < 4000; ++i) {
        std::string packet = good[i % 4];
        packet.resize(random() % (packet.size() + 1));
        for (int change = random() % 4; change > 0 && !packet.empty(); --change) {
            packet[random() % packet.size()] = static_cast<char>(random());
        }
        sockaddr_in address = local(network.device->port());
        sendto(network.fd, packet.data(), packet.size(), 0,
               reinterpret_cast<const sockaddr*>(&address), sizeof address);
        network.device->poll(network.now_ms);
    }
    network.run_for(120000);
    network.hear();
    TEST_ASSERT_TRUE(contains(network.device->name(), "tonnenticker"));
}

static void test_requests_carry_token_and_client() {
    Server server;
    Client client(server);
    client.ask("GET / HTTP/1.1\r\nHost: test\r\nAuthorization: Bearer abc\r\n\r\n");
    TEST_ASSERT_EQUAL_STRING("Bearer abc", server.requests.at(0).authorization.c_str());
    TEST_ASSERT_EQUAL(htonl(INADDR_LOOPBACK), server.requests.at(0).peer);
    client.ask(kGet);
    TEST_ASSERT_EQUAL_STRING("", server.requests.at(1).authorization.c_str());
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
    RUN_TEST(test_a_file_arrives_in_pieces);
    RUN_TEST(test_who_sends_an_unwanted_file_gets_the_answer_all_the_same);
    RUN_TEST(test_the_rest_of_an_unwanted_file_may_take_a_while);
    RUN_TEST(test_unwanted_files_are_not_in_the_way);
    RUN_TEST(test_a_file_that_stops_arriving_is_given_up);
    RUN_TEST(test_a_file_waits_until_it_is_wanted_and_others_are_served_meanwhile);
    RUN_TEST(test_who_waits_for_an_answer_is_not_in_the_way);
    RUN_TEST(test_random_requests_do_no_harm);
    RUN_TEST(test_every_name_leads_to_the_device);
    RUN_TEST(test_other_questions_get_an_empty_answer);
    RUN_TEST(test_damaged_questions_are_ignored);
    RUN_TEST(test_the_name_leads_to_the_device);
    RUN_TEST(test_a_name_that_is_taken_gets_a_number);
    RUN_TEST(test_the_own_address_and_goodbyes_are_no_conflict);
    RUN_TEST(test_two_devices_that_start_at_once_get_different_names);
    RUN_TEST(test_nonsense_does_not_disturb_the_name_service);
    RUN_TEST(test_requests_carry_token_and_client);
}
