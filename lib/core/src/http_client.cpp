#include "http_client.h"

#include <utility>

namespace tonnenticker {

void HttpClient::update() {
    refused_before_ = std::exchange(refused_, false);
    if (!running_) return;
    std::optional<HttpResult> result = platform_.poll_http([this](std::string_view piece) {
        if (caller_) caller_->receiver_(piece);
    });
    if (!result) return;
    running_ = false;
    if (caller_) caller_->result_ = std::move(result);
    caller_ = nullptr;
}

bool HttpCall::start(const HttpRequest& request, Platform::Receiver receiver) {
    if (running() || client_.running_) return false;
    if (client_.held_) {
        client_.refused_ = true;
        return false;
    }
    if (!client_.platform_.start_http(request)) return false;
    receiver_ = std::move(receiver);
    client_.running_ = true;
    client_.caller_ = this;
    return true;
}

std::optional<HttpResult> HttpCall::poll() {
    if (!result_) return std::nullopt;
    receiver_ = nullptr;
    return std::exchange(result_, std::nullopt);
}

void HttpCall::abandon() {
    if (client_.caller_ == this) client_.caller_ = nullptr;
    receiver_ = nullptr;
    result_.reset();
}

}  // namespace tonnenticker
