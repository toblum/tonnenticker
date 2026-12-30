#include "json_reader.h"

#include <cstring>
#include <utility>

namespace tonnenticker {

namespace {

// Far more than any real response needs, so a broken one cannot fill the memory.
constexpr size_t kMaxDepth = 16;
constexpr size_t kMaxTextLength = 255;

}  // namespace

JsonReader::JsonReader(OnKey on_key, OnString on_string)
    : on_key_(std::move(on_key)), on_string_(std::move(on_string)) {}

void JsonReader::read(std::string_view piece) {
    for (const char c : piece) read(c);
}

void JsonReader::read(char c) {
    switch (state_) {
        case State::kString:
            if (c == '"') {
                string_done();
            } else if (c == '\\') {
                state_ = State::kEscape;
            } else if (text_.size() < kMaxTextLength) {
                text_ += c;
            } else {
                state_ = State::kError;
            }
            return;

        case State::kEscape: {
            static constexpr char kNames[] = "\"\\/bfnrt";
            static constexpr char kValues[] = "\"\\/\b\f\n\r\t";
            const char* name = c ? std::strchr(kNames, c) : nullptr;
            if (c == 'u') {
                code_ = 0;
                code_digits_ = 0;
                state_ = State::kUnicode;
            } else if (name) {
                text_ += kValues[name - kNames];
                state_ = State::kString;
            } else {
                state_ = State::kError;
            }
            return;
        }

        case State::kUnicode: {
            static constexpr char kDigits[] = "0123456789abcdef";
            const char lower = c >= 'A' && c <= 'F' ? static_cast<char>(c + 32) : c;
            const char* digit = c ? std::strchr(kDigits, lower) : nullptr;
            if (!digit) {
                state_ = State::kError;
                return;
            }
            code_ = code_ * 16 + (digit - kDigits);
            if (++code_digits_ == 4) {
                append_unicode();
                state_ = State::kString;
            }
            return;
        }

        case State::kOther:
            if (c == '+' || c == '-' || c == '.' || (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') ||
                c == 'E') {
                return;
            }
            value_done();
            break;  // c already belongs to what follows

        default:
            break;
    }

    if (c == ' ' || c == '\n' || c == '\r' || c == '\t') return;

    switch (state_) {
        case State::kKeyOrEnd:
        case State::kKey:
            if (c == '"') {
                text_.clear();
                text_is_key_ = true;
                state_ = State::kString;
            } else if (c == '}' && state_ == State::kKeyOrEnd) {
                close(c);
            } else {
                state_ = State::kError;
            }
            return;

        case State::kColon:
            state_ = c == ':' ? State::kValue : State::kError;
            return;

        case State::kValueOrEnd:
        case State::kValue:
            if (c == '"') {
                text_.clear();
                text_is_key_ = false;
                state_ = State::kString;
            } else if (c == '{' || c == '[') {
                open(c);
            } else if (c == ']' && state_ == State::kValueOrEnd) {
                close(c);
            } else if (c == '-' || (c >= '0' && c <= '9') || c == 't' || c == 'f' || c == 'n') {
                state_ = State::kOther;
            } else {
                state_ = State::kError;
            }
            return;

        case State::kNext:
            if (c == ',') {
                state_ = brackets_.back() == '{' ? State::kKey : State::kValue;
            } else {
                close(c);
            }
            return;

        default:  // nothing may follow the end, and an error stays one
            state_ = State::kError;
    }
}

void JsonReader::open(char bracket) {
    if (brackets_.size() == kMaxDepth) {
        state_ = State::kError;
        return;
    }
    brackets_ += bracket;
    path_.emplace_back();
    state_ = bracket == '{' ? State::kKeyOrEnd : State::kValueOrEnd;
}

void JsonReader::close(char bracket) {
    const char expected = brackets_.back() == '{' ? '}' : ']';
    if (bracket != expected) {
        state_ = State::kError;
        return;
    }
    brackets_.pop_back();
    path_.pop_back();
    value_done();
}

void JsonReader::string_done() {
    if (text_is_key_) {
        path_.back() = text_;
        on_key_(path_);
        state_ = State::kColon;
    } else {
        on_string_(path_, text_);
        value_done();
    }
}

void JsonReader::value_done() { state_ = brackets_.empty() ? State::kEnd : State::kNext; }

// JSON writes characters beyond U+FFFF as two halves, the high one first.
void JsonReader::append_unicode() {
    uint32_t code = code_;
    if (code >= 0xD800 && code < 0xDC00) {
        high_surrogate_ = code;
        return;
    }
    if (code >= 0xDC00 && code < 0xE000) {
        code = 0x10000 + ((high_surrogate_ & 0x3FF) << 10) + (code & 0x3FF);
    }
    if (code < 0x80) {
        text_ += static_cast<char>(code);
    } else if (code < 0x800) {
        text_ += static_cast<char>(0xC0 | code >> 6);
        text_ += static_cast<char>(0x80 | (code & 0x3F));
    } else if (code < 0x10000) {
        text_ += static_cast<char>(0xE0 | code >> 12);
        text_ += static_cast<char>(0x80 | (code >> 6 & 0x3F));
        text_ += static_cast<char>(0x80 | (code & 0x3F));
    } else {
        text_ += static_cast<char>(0xF0 | code >> 18);
        text_ += static_cast<char>(0x80 | (code >> 12 & 0x3F));
        text_ += static_cast<char>(0x80 | (code >> 6 & 0x3F));
        text_ += static_cast<char>(0x80 | (code & 0x3F));
    }
}

}  // namespace tonnenticker
