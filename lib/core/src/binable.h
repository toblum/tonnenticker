#pragma once

#include <string>
#include <utility>
#include <vector>

#include "json_reader.h"
#include "provider.h"

namespace tonnenticker {

// https://binable.app. The dates are below "collections", unlike in the published schema.
// The copies at the top level and "next" are ignored, the device calculates itself.
class Binable : public Provider {
public:
    Binable();

    HttpRequest request(const Location& location) const override;
    void read(std::string_view piece) override;
    std::optional<Schedule> finish() override;
    FetchError error(int status) const override;

private:
    void on_key(const JsonReader::Path& path);
    void on_value(const JsonReader::Path& path, JsonReader::Type type);
    void on_string(const JsonReader::Path& path, const std::string& value);
    void take_space(size_t size);
    void add_date(const std::string& key, const std::string& value);

    JsonReader json_;
    Schedule schedule_;
    std::vector<std::pair<std::string, std::string>> unknown_names_;  // by key
    bool has_collections_ = false;
    size_t stored_size_ = 0;  // of the short response below, at most
    bool dates_missing_ = false;  // in the waste type being read
    bool valid_ = true;
};

// The same dates as a short response. The device stores them in this form, whatever the provider.
std::string to_binable_response(const Schedule& schedule);

}  // namespace tonnenticker
