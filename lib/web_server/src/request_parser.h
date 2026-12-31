#pragma once

#include <cstddef>
#include <string>
#include <string_view>

#include "platform.h"

namespace tonnenticker {

// Reads one HTTP request in pieces. Keeps nothing but what WebRequest needs, so that neither long
// headers nor nonsense take up memory.
class RequestParser {
public:
    static constexpr size_t kLongestLine = 512;  // of those that matter
    static constexpr size_t kLongestHead = 16 * 1024;
    static constexpr size_t kLongestBody = 1024;

    // Returns how much it has used. Stops at the end of the request or at an error. A file is not part
    // of it, see WebRequest::file_size: it follows on the connection.
    size_t read(std::string_view data);

    bool started() const { return head_size_ > 0; }
    bool complete() const { return state_ == State::kComplete; }
    // The status to answer with if this is no request the device understands, otherwise 0. What
    // follows on the connection is useless then.
    int error() const { return error_; }

    // Whether the client may send another request on the same connection.
    bool keep_alive() const { return keep_alive_; }
    bool head_only() const { return head_only_; }  // HEAD, passed on as GET
    const WebRequest& request() const { return request_; }

private:
    enum class State { kRequestLine, kHeaders, kBody, kComplete, kError };

    void read_line();
    void read_request_line();
    void read_header();
    void end_head();
    void fail(int status);

    State state_ = State::kRequestLine;
    int error_ = 0;
    WebRequest request_;
    bool keep_alive_ = true;
    bool head_only_ = false;
    bool has_host_ = false;
    bool has_length_ = false;
    size_t head_size_ = 0;
    size_t body_size_ = 0;
    std::string line_;
    bool line_too_long_ = false;
};

}  // namespace tonnenticker
