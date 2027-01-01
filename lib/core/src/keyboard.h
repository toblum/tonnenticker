#pragma once

#include <lvgl.h>

#include <array>
#include <functional>
#include <optional>
#include <string>

#include "texts.h"

namespace tonnenticker {

// On-screen keyboard over the full width: letters, digits, all symbols of ASCII and the accents of
// European languages. A key acts when let go, so the finger can still slide to the right one. While
// pressed it shows its character above the finger.
class Keyboard {
public:
    struct Actions {
        std::function<void(const char* character)> type;
        std::function<void()> backspace;  // repeats while held
        std::function<void()> confirm;
    };

    enum class Layout {
        kText,
        kName,              // starts with a capital letter
        kCapitals,
        kNumber,            // large digits only
        kNumberAndLetters,  // large digits, the first letters and the way to all others
    };

    static constexpr int kRows = 4;

    // From `top` to the lower edge of the screen. `confirm` is the text on the key that finishes
    // the input. The keyboard must outlive its object, which `parent` deletes.
    Keyboard(lv_obj_t* parent, int top, Language language, Layout layout, const char* confirm,
             Actions actions);
    ~Keyboard();
    Keyboard(const Keyboard&) = delete;
    Keyboard& operator=(const Keyboard&) = delete;

    // The centre of the key with this text if a keyboard is on the screen and shows it.
    static std::optional<lv_point_t> find_key(const std::string& text);

private:
    enum class Page { kLetters, kDigits, kSymbols, kAccents1, kAccents2, kAccents3, kNumbers };
    enum class Shift { kOff, kOnce, kLocked };
    enum class Role { kCharacter, kShift, kBackspace, kLetters, kDigits, kSymbols, kAccents,
                      kConfirm };

    struct Key {
        lv_area_t area;  // where it reacts, without gaps in between, relative to the keyboard
        Role role;
        char text[16];
    };

    static constexpr int kNoKey = -1;

    void show(Page page);
    void show_numbers();
    void add_row(int row, const char* characters, int left, int right);
    void add_key(int row, int left, int right, Role role, const char* text,
                 int rows = 1);
    int key_at_finger() const;
    void press(int key);
    void act(int key);
    void type(const char* character);
    void draw(lv_layer_t* layer) const;
    lv_area_t bubble(const Key& key) const;  // the character above the finger
    void handle(lv_event_t* event);

    static inline Keyboard* shown_ = nullptr;

    const Language language_;
    const Layout layout_;
    const int row_height_;
    const char* const confirm_;
    const Actions actions_;
    lv_obj_t* object_;
    Page page_ = Page::kLetters;
    Shift shift_ = Shift::kOff;
    std::array<Key, 35> keys_;
    int key_count_ = 0;
    int pressed_ = kNoKey;
};

}  // namespace tonnenticker
