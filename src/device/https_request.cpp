#include "https_request.h"

#include <esp_crt_bundle.h>
#include <esp_http_client.h>

#include <algorithm>
#include <array>

namespace tonnenticker {

namespace {

constexpr int kTimeoutMs = 15000;  // for each step, for example connecting or one read
constexpr size_t kPieceSize = 512;
constexpr size_t kPiecesInTransit = 1024;
constexpr uint32_t kStackSize = 6144;
constexpr UBaseType_t kPriority = 1;
constexpr BaseType_t kNetworkCore = 0;  // the app runs on core 1

}  // namespace

// Allocated once at the start, so it cannot tear a hole into the heap later.
HttpsRequest::HttpsRequest() : pieces_(xStreamBufferCreate(kPiecesInTransit, 1)) {}

bool HttpsRequest::start(const HttpRequest& request) {
    if (active_ || request.url.rfind("https://", 0) != 0) return false;
    request_ = request;
    finished_ = false;
    active_ = xTaskCreatePinnedToCore(run, "https", kStackSize, this, kPriority, nullptr,
                                      kNetworkCore) == pdPASS;
    return active_;
}

std::optional<HttpResult> HttpsRequest::poll(const Platform::Receiver& receiver) {
    if (!active_) return std::nullopt;
    const bool finished = finished_;  // before reading, so nothing can arrive unnoticed
    std::array<char, kPieceSize> piece;
    // At most one filling per call, otherwise a fast server could hold up the app.
    for (size_t taken = 0; finished || taken < kPiecesInTransit;) {
        const size_t size = xStreamBufferReceive(pieces_, piece.data(), piece.size(), 0);
        if (size == 0) break;
        taken += size;
        receiver({piece.data(), size});
    }
    if (!finished) return std::nullopt;
    active_ = false;
    request_ = {};  // it contains the address
    return HttpResult{status_};
}

void HttpsRequest::run(void* self) {
    auto* request = static_cast<HttpsRequest*>(self);
    request->status_ = request->perform();
#ifdef TONNENTICKER_DEV
    request->stack_reserve_ = uxTaskGetStackHighWaterMark(nullptr);
#endif
    request->finished_ = true;
    vTaskDelete(nullptr);
}

// Returns the HTTP status, or 0 if the response is not complete.
int HttpsRequest::perform() {
    esp_http_client_config_t config{};
    config.url = request_.url.c_str();
    config.timeout_ms = kTimeoutMs;
    config.buffer_size = kPieceSize;
    config.buffer_size_tx = kPieceSize;
    config.crt_bundle_attach = esp_crt_bundle_attach;
    config.user_agent = "Tonnenticker";
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) return 0;

    const std::string& json = request_.json;
    if (!json.empty()) {
        esp_http_client_set_method(client, HTTP_METHOD_POST);
        esp_http_client_set_header(client, "Content-Type", "application/json");
    }
    int status = 0;
    if (esp_http_client_open(client, json.size()) == ESP_OK &&
        esp_http_client_write(client, json.data(), json.size()) ==
            static_cast<int>(json.size()) &&
        esp_http_client_fetch_headers(client) >= 0) {
        std::array<char, kPieceSize> piece;
        int size = 0;
        while ((size = esp_http_client_read(client, piece.data(), piece.size())) > 0) {
            xStreamBufferSend(pieces_, piece.data(), size, portMAX_DELAY);
        }
        if (size == 0 && esp_http_client_is_complete_data_received(client)) {
            status = esp_http_client_get_status_code(client);
        }
    }
    esp_http_client_cleanup(client);
    return status;
}

}  // namespace tonnenticker
