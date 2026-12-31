#include "setup_info.h"

#include <algorithm>
#include <cstdio>

namespace tonnenticker {

namespace {

constexpr int kShortestWaitMinutes = 2;

}  // namespace

const char* describe(InputProblem problem, const Texts& text) {
    switch (problem) {
        case InputProblem::kSsidMissing: return text.ssid_missing;
        case InputProblem::kSsidTooLong: return text.ssid_too_long;
        case InputProblem::kPasswordTooShort: return text.password_too_short;
        case InputProblem::kPasswordTooLong: return text.password_too_long;
        case InputProblem::kZipInvalid: return text.zip_invalid;
        case InputProblem::kCityMissing: return text.city_missing;
        case InputProblem::kCityTooLong: return text.city_too_long;
        case InputProblem::kStreetMissing: return text.street_missing;
        case InputProblem::kStreetTooLong: return text.street_too_long;
        case InputProblem::kHouseNumberTooLong: return text.house_number_too_long;
        case InputProblem::kNone: break;
    }
    return "";
}

Explanation describe(WifiResult failure, const Texts& text) {
    switch (failure) {
        case WifiResult::kWrongPassword: return {text.wrong_password, text.wrong_password_hint};
        case WifiResult::kNotFound: return {text.wifi_not_found, text.wifi_not_found_hint};
        case WifiResult::kNotStored: return {text.not_stored, text.wifi_not_stored_hint};
        case WifiResult::kConnected:
        case WifiResult::kFailed: break;
    }
    return {text.wifi_failed, text.wifi_failed_hint};
}

Explanation describe(const Setup::AddressFailure& failure, const Texts& text) {
    if (!failure.error) return {text.not_stored, text.address_not_stored_hint};
    switch (*failure.error) {
        case FetchError::kUnknownAddress: return {text.unknown_address, text.unknown_address_hint};
        case FetchError::kNoResult: return {text.no_result, text.no_result_hint};
        case FetchError::kRateLimited: {
            if (!failure.wait_s) return {text.rate_limited, text.rate_limited_hint};
            char hint[100];
            std::snprintf(hint, sizeof hint, text.rate_limited_format,
                          std::max(kShortestWaitMinutes,
                                   static_cast<int>((*failure.wait_s + 59) / 60)));
            return {text.rate_limited, hint};
        }
        case FetchError::kOffline: return {text.no_internet, text.no_internet_hint};
        case FetchError::kInvalidApiKey: return {text.invalid_api_key, text.invalid_api_key_hint};
        case FetchError::kProviderFailed: break;
    }
    return {text.provider_failed, text.provider_failed_hint};
}

int signal_bars(int signal) { return signal >= -55 ? 4 : signal >= -67 ? 3 : signal >= -78 ? 2 : 1; }

}  // namespace tonnenticker
