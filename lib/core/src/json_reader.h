#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace tonnenticker {

// Reads JSON in pieces and reports keys and strings as they arrive. Keeps only the
// current path in memory. Other values are skipped.
class JsonReader {
public:
    // The keys leading to a value, outermost first. An array counts as an empty key.
    using Path = std::vector<std::string>;
    using OnKey = std::function<void(const Path& path)>;
    using OnString = std::function<void(const Path& path, const std::string& value)>;

    JsonReader(OnKey on_key, OnString on_string);

    void read(std::string_view piece);

    // True if everything so far is exactly one intact JSON value.
    bool complete() const { return state_ == State::kEnd; }

private:
    enum class State : uint8_t {
        kValue,
        kValueOrEnd,  // after [
        kKey,
        kKeyOrEnd,  // after {
        kColon,
        kNext,  // after a value inside an object or array
        kString,
        kEscape,
        kUnicode,
        kOther,  // number, true, false, null
        kEnd,
        kError,
    };

    void read(char c);
    void open(char bracket);
    void close(char bracket);
    void string_done();
    void value_done();
    void append_unicode();

    OnKey on_key_;
    OnString on_string_;
    State state_ = State::kValue;
    std::string brackets_;  // the open ones, { or [
    Path path_;             // one entry per open bracket
    std::string text_;
    bool text_is_key_ = false;
    uint32_t code_ = 0;
    int code_digits_ = 0;
    uint32_t high_surrogate_ = 0;
};

}  // namespace tonnenticker
