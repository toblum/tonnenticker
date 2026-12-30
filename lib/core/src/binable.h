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

    void read(std::string_view piece) override;
    std::optional<Schedule> finish() override;

private:
    void on_key(const JsonReader::Path& path);
    void on_string(const JsonReader::Path& path, const std::string& value);
    void add_date(const std::string& key, const std::string& value);

    JsonReader json_;
    Schedule schedule_;
    std::vector<std::string> keys_;  // for each bin in the schedule
    std::vector<std::pair<std::string, std::string>> unknown_names_;  // by key
    bool has_collections_ = false;
    bool valid_ = true;
};

}  // namespace tonnenticker
