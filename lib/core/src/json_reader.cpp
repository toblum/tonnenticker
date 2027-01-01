#include "json_reader.h"

#include <cstring>
#include <utility>

namespace tonnenticker {

namespace {

// Far more than any real response needs, so a broken one cannot fill the memory.
constexpr size_t kMaxDepth = 16;
constexpr size_t kMaxTextLength = 255;

bool is_digit(char c) { return c >= '0' && c <= '9'; }

bool is_number(const std::string& text) {
    const char* next = text.c_str();
    const auto skip_digits = [&] {
        const char* first = next;
        while (is_digit(*next)) ++next;
        return next != first;
    };
    if (*next == '-') ++next;
    if (*next == '0') {
        ++next;
    } else if (!skip_digits()) {
        return false;
    }
    if (*next == '.' && (++next, !skip_digits())) return false;
    if (*next == 'e' || *next == 'E') {
        ++next;
        if (*next == '+' || *next == '-') ++next;
        if (!skip_digits()) return false;
    }
    return *next == '\0';
}

}  // namespace

JsonReader::JsonReader(OnKey on_key, OnString on_string, OnValue on_value)
    : on_key_(std::move(on_key)),
      on_string_(std::move(on_string)),
      on_value_(std::move(on_value)) {}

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
            } else if (static_cast<unsigned char>(c) < 0x20) {
                state_ = State::kError;  // only allowed as an escape
            } else {
                append(c);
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
                state_ = State::kString;
                append(kValues[name - kNames]);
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
                state_ = State::kString;
                append_unicode();
            }
            return;
        }

        case State::kOther:
            if (c == '+' || c == '-' || c == '.' || is_digit(c) || (c >= 'a' && c <= 'z') || c == 'E') {
                append(c);
                return;
            }
            other_done();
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
                if (on_value_) on_value_(path_, Type::kString);
                state_ = State::kString;
            } else if (c == '{' || c == '[') {
                open(c);
            } else if (c == ']' && state_ == State::kValueOrEnd) {
                close(c);
            } else if (c == '-' || is_digit(c) || c == 't' || c == 'f' || c == 'n') {
                text_ = c;
                if (on_value_) on_value_(path_, Type::kOther);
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
    if (on_value_) on_value_(path_, bracket == '{' ? Type::kObject : Type::kArray);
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

void JsonReader::other_done() {
    if (text_ == "true" || text_ == "false" || text_ == "null" || is_number(text_)) {
        value_done();
    } else {
        state_ = State::kError;
    }
}

void JsonReader::value_done() { state_ = brackets_.empty() ? State::kEnd : State::kNext; }

void JsonReader::append(char c) {
    if (text_.size() < kMaxTextLength) {
        text_ += c;
    } else {
        state_ = State::kError;
    }
}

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
        append(static_cast<char>(code));
    } else if (code < 0x800) {
        append(static_cast<char>(0xC0 | code >> 6));
        append(static_cast<char>(0x80 | (code & 0x3F)));
    } else if (code < 0x10000) {
        append(static_cast<char>(0xE0 | code >> 12));
        append(static_cast<char>(0x80 | (code >> 6 & 0x3F)));
        append(static_cast<char>(0x80 | (code & 0x3F)));
    } else {
        append(static_cast<char>(0xF0 | code >> 18));
        append(static_cast<char>(0x80 | (code >> 12 & 0x3F)));
        append(static_cast<char>(0x80 | (code >> 6 & 0x3F)));
        append(static_cast<char>(0x80 | (code & 0x3F)));
    }
}

}  // namespace tonnenticker
