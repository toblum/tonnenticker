#include "https_request.h"

#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <mbedtls/ssl.h>
#include <strings.h>

#include <algorithm>
#include <array>
#include <ctime>
#include <tuple>
#include <utility>

#include "network_clock.h"

namespace tonnenticker {

namespace {

constexpr int kTimeoutMs = 15000;  // for each step, for example connecting or one read
constexpr size_t kPieceSize = 512;
constexpr size_t kPiecesInTransit = 1024;
constexpr uint32_t kStackSize = 6144;
constexpr UBaseType_t kPriority = 1;
constexpr BaseType_t kNetworkCore = 0;  // the app runs on core 1

using VerifyCertificate = int (*)(void*, mbedtls_x509_crt*, int, uint32_t*);
VerifyCertificate verify_issuer = nullptr;

bool is_before(const mbedtls_x509_time& a, const std::tm& b) {
    return std::make_tuple(a.year, a.mon, a.day, a.hour, a.min, a.sec) <
           std::make_tuple(b.tm_year + 1900, b.tm_mon + 1, b.tm_mday, b.tm_hour, b.tm_min,
                           b.tm_sec);
}

// Called for each certificate of the server. The framework is built without a check of the dates.
int verify_issuer_and_dates(void* context, mbedtls_x509_crt* certificate, int depth,
                            uint32_t* flags) {
    const int error = verify_issuer(context, certificate, depth, flags);
    if (error != 0) return error;
    const std::optional<std::time_t> now = NetworkClock::utc_time();
    if (!now) return 0;
    std::tm utc{};
    gmtime_r(&*now, &utc);
    if (is_before(certificate->valid_to, utc)) *flags |= MBEDTLS_X509_BADCERT_EXPIRED;
    if (!is_before(certificate->valid_from, utc)) *flags |= MBEDTLS_X509_BADCERT_FUTURE;
    return 0;
}

esp_err_t check_certificates(void* tls_config) {
    const esp_err_t error = esp_crt_bundle_attach(tls_config);
    if (error != ESP_OK) return error;
    auto* config = static_cast<mbedtls_ssl_config*>(tls_config);
    verify_issuer = config->MBEDTLS_PRIVATE(f_vrfy);
    mbedtls_ssl_conf_verify(config, verify_issuer_and_dates, nullptr);
    return ESP_OK;
}

esp_err_t keep_header(esp_http_client_event_t* event) {
    if (event->event_id != HTTP_EVENT_ON_HEADER) return ESP_OK;
    auto* result = static_cast<HttpResult*>(event->user_data);
    if (strcasecmp(event->header_key, "Retry-After") == 0) {
        result->retry_after = event->header_value;
    } else if (strcasecmp(event->header_key, "X-RateLimit-Reset") == 0) {
        result->x_ratelimit_reset = event->header_value;
    }
    return ESP_OK;
}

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
    return std::move(result_);
}

void HttpsRequest::run(void* self) {
    auto* request = static_cast<HttpsRequest*>(self);
    request->result_ = request->perform();
#ifdef TONNENTICKER_DEV
    request->stack_reserve_ = uxTaskGetStackHighWaterMark(nullptr);
#endif
    request->finished_ = true;
    vTaskDelete(nullptr);
}

HttpResult HttpsRequest::perform() {
    HttpResult result{0};
    esp_http_client_config_t config{};
    config.url = request_.url.c_str();
    config.timeout_ms = kTimeoutMs;
    config.buffer_size = kPieceSize;
    config.buffer_size_tx = kPieceSize;
    config.crt_bundle_attach = check_certificates;
    config.user_agent = "Tonnenticker";
    config.event_handler = keep_header;
    config.user_data = &result;
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) return result;

    const std::string& json = request_.json;
    if (!json.empty()) {
        esp_http_client_set_method(client, HTTP_METHOD_POST);
        esp_http_client_set_header(client, "Content-Type", "application/json");
    }
    if (!request_.authorization.empty()) {
        esp_http_client_set_header(client, "Authorization", request_.authorization.c_str());
    }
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
            result.status = esp_http_client_get_status_code(client);
        }
    }
    esp_http_client_cleanup(client);
    return result;
}

}  // namespace tonnenticker
