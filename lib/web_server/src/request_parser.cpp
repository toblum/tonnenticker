#include "request_parser.h"

#include <algorithm>
#include <charconv>

namespace tonnenticker {

namespace {

bool is_visible(char c) { return c > ' ' && c < 0x7F; }

std::string lower(std::string text) {
    for (char& c : text) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 'a' - 'A');
    }
    return text;
}

std::string trim_blanks(const std::string& text) {
    const size_t start = text.find_first_not_of(" \t");
    if (start == std::string::npos) return "";
    return text.substr(start, text.find_last_not_of(" \t") - start + 1);
}

}  // namespace

size_t RequestParser::read(std::string_view data) {
    size_t used = 0;
    while (used < data.size() && state_ != State::kComplete && state_ != State::kError) {
        if (state_ == State::kBody) {
            const size_t size = std::min(data.size() - used, body_size_ - request_.body.size());
            request_.body.append(data.substr(used, size));
            used += size;
            if (request_.body.size() == body_size_) state_ = State::kComplete;
            continue;
        }
        const char c = data[used++];
        if (++head_size_ > kLongestHead) {
            fail(431);
        } else if (c == '\n') {
            read_line();
            line_.clear();
            line_too_long_ = false;
        } else if (line_.size() < kLongestLine) {
            line_ += c;
        } else {
            line_too_long_ = true;
        }
    }
    return used;
}

void RequestParser::fail(int status) {
    state_ = State::kError;
    error_ = status;
}

void RequestParser::read_line() {
    if (!line_.empty() && line_.back() == '\r') line_.pop_back();
    if (std::any_of(line_.begin(), line_.end(), [](char c) {
            return (static_cast<unsigned char>(c) < ' ' && c != '\t') || c == 0x7F;
        })) {
        fail(400);
    } else if (state_ == State::kRequestLine) {
        read_request_line();
    } else if (line_.empty()) {
        end_head();
    } else {
        read_header();
    }
}

void RequestParser::read_request_line() {
    if (line_too_long_) return fail(414);
    const size_t first = line_.find(' ');
    const size_t second = line_.find(' ', first + 1);
    if (first == std::string::npos || second == std::string::npos) return fail(400);
    request_.method = line_.substr(0, first);
    request_.target = line_.substr(first + 1, second - first - 1);
    const std::string version = line_.substr(second + 1);
    if (version != "HTTP/1.1" && version != "HTTP/1.0") return fail(400);
    if (request_.target.empty() || request_.target[0] != '/' ||
        !std::all_of(request_.target.begin(), request_.target.end(), is_visible)) {
        return fail(400);
    }
    keep_alive_ = version == "HTTP/1.1";
    head_only_ = request_.method == "HEAD";
    if (head_only_) request_.method = "GET";
    if (request_.method != "GET" && request_.method != "POST") return fail(405);
    state_ = State::kHeaders;
}

void RequestParser::read_header() {
    const size_t colon = line_.find(':');
    // A blank before the colon or at the start of the line has led to different readings of the
    // same request before, so it is forbidden.
    if (colon == std::string::npos || colon == 0 ||
        !std::all_of(line_.begin(), line_.begin() + colon, is_visible)) {
        return fail(400);
    }
    const std::string name = lower(line_.substr(0, colon));
    const std::string value = trim_blanks(line_.substr(colon + 1));
    if (name == "host") {
        if (line_too_long_) return fail(431);
        if (has_host_) return fail(400);
        has_host_ = true;
        request_.host = lower(value);
    } else if (name == "origin") {
        if (line_too_long_) return fail(431);
        request_.origin = value;
    } else if (name == "authorization") {
        if (line_too_long_) return fail(431);
        request_.authorization = value;
    } else if (name == "content-type") {
        if (line_too_long_) return fail(431);
        request_.content_type = lower(value);
    } else if (name == "connection") {
        if (lower(value).find("close") != std::string::npos) keep_alive_ = false;
    } else if (name == "transfer-encoding") {
        fail(411);
    } else if (name == "content-length") {
        if (line_too_long_) return fail(431);  // the number may have been cut off
        if (has_length_ || value.empty() ||
            value.find_first_not_of("0123456789") != std::string::npos) {
            return fail(400);
        }
        has_length_ = true;
        const auto result = std::from_chars(value.data(), value.data() + value.size(), body_size_);
        if (result.ec != std::errc{}) fail(413);
    }
}

void RequestParser::end_head() {
    if (!has_host_) return fail(400);
    if (request_.method == "POST" && !has_length_) return fail(411);
    if (request_.method == "POST" && request_.content_type == "application/octet-stream") {
        request_.file_size = body_size_;
        state_ = State::kComplete;
        return;
    }
    if (body_size_ > kLongestBody) return fail(413);
    state_ = body_size_ == 0 ? State::kComplete : State::kBody;
}

}  // namespace tonnenticker
