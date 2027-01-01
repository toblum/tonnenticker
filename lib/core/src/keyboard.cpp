#include "keyboard.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <utility>

#include "icons.h"
#include "platform.h"
#include "widgets.h"

namespace tonnenticker {

namespace {

constexpr int kColumnWidth = 32;  // ten keys in a row, as wide as on a small phone
constexpr int kEdgeKeyWidth = 48;

constexpr uint32_t kSpecialKey = 0x52616F;
constexpr uint32_t kPressedKey = 0xFFC46B;

struct PageKeys {
    const char* rows[3];
};

// In the order of Keyboard::Page. The two edge keys complete the third row.
constexpr PageKeys kPages[] = {
    {{"qwertzuiop", "asdfghjkl", "yxcvbnm"}},
    {{"1234567890", "-_/:;()&@", ".,?!'\"+"}},
    {{"[]{}<>\\|~^", "$%*=`#€§°", ".,?!'\"+"}},
    {{"äöüßéèêàâç", "ñøåæœëïîôõ", "ûùáíóúì"}},
    {{"ąćęłńśźżőű", "čďěňřšťůžÿ", "ýľĺŕđòã"}},
    {{"ðþāēīōūģķļ", "ņėįųășşțţğ", "ıħġċŵŷŋ"}},
};
constexpr char kEnglishLetters[3][11] = {"qwertyuiop", "asdfghjkl", "zxcvbnm"};

// The UTF-8 character at the start of the text.
std::string first_character(const char* text) {
    const auto lead = static_cast<uint8_t>(*text);
    const size_t length = lead < 0x80 ? 1 : lead < 0xE0 ? 2 : 3;
    return std::string(text, length);
}

// For the letters on the keys, all of which have at most two bytes.
std::string upper_case(const std::string& character) {
    if (character.size() == 1) {
        const char c = character[0];
        return std::string(1, c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c);
    }
    if (character.size() != 2 || character == "ß") return character;  // the capital is too rare
    if (character == "ÿ") return "Ÿ";
    int code = (character[0] & 0x1F) << 6 | (character[1] & 0x3F);
    if (code >= 0xE0 && code <= 0xFE) {
        code -= 0x20;
    } else if ((code >= 0x100 && code < 0x180) || code == 0x219 || code == 0x21B) {
        code -= 1;  // Latin Extended-A alternates between the cases, as ș and ț do. ı becomes İ
    } else {
        return character;
    }
    return {static_cast<char>(0xC0 | code >> 6), static_cast<char>(0x80 | (code & 0x3F))};
}

}  // namespace

Keyboard::Keyboard(lv_obj_t* parent, int top, Language language, Layout layout,
                   const char* confirm, Actions actions)
    : language_(language),
      layout_(layout),
      row_height_((kScreenHeight - top) / kRows),
      confirm_(confirm),
      actions_(std::move(actions)) {
    object_ = add_box(parent, area(0, top, kScreenWidth, kScreenHeight - top), kStreet);
    lv_obj_set_clickable(object_, true);
    shown_ = this;
    lv_obj_add_event_cb(
        object_,
        [](lv_event_t* event) {
            static_cast<Keyboard*>(lv_event_get_user_data(event))->handle(event);
        },
        LV_EVENT_ALL, this);
    lv_obj_refresh_ext_draw_size(object_);
    if (layout == Layout::kName) shift_ = Shift::kOnce;
    if (layout == Layout::kCapitals) shift_ = Shift::kLocked;
    show(layout >= Layout::kNumber ? Page::kNumbers : Page::kLetters);
}

Keyboard::~Keyboard() {
    if (shown_ == this) shown_ = nullptr;
}

std::optional<lv_point_t> Keyboard::find_key(const std::string& text) {
    if (!shown_) return std::nullopt;
    lv_area_t origin;
    lv_obj_get_coords(shown_->object_, &origin);
    for (int i = 0; i < shown_->key_count_; ++i) {
        const Key& key = shown_->keys_[i];
        if (text != key.text) continue;
        return lv_point_t{origin.x1 + (key.area.x1 + key.area.x2) / 2,
                          origin.y1 + (key.area.y1 + key.area.y2) / 2};
    }
    return std::nullopt;
}

void Keyboard::add_key(int row, int left, int right, Role role, const char* text,
                       int rows) {
    Key& key = keys_[key_count_++];
    key.area = area(left, row * row_height_, right - left, rows * row_height_);
    key.role = role;
    std::snprintf(key.text, sizeof key.text, "%s", text);
}

void Keyboard::add_row(int row, const char* characters, int left, int right) {
    int count = 0;
    for (const char* c = characters; *c; c += first_character(c).size()) ++count;
    for (int i = 0; i < count; ++i) {
        const std::string character = first_character(characters);
        characters += character.size();
        add_key(row, left + (right - left) * i / count, left + (right - left) * (i + 1) / count,
                Role::kCharacter,
                (shift_ == Shift::kOff ? character : upper_case(character)).c_str());
    }
}

void Keyboard::show(Page page) {
    page_ = page;
    key_count_ = 0;
    pressed_ = kNoKey;
    lv_obj_invalidate(object_);
    if (page == Page::kNumbers) {
        show_numbers();
        return;
    }

    const bool symbols = page == Page::kDigits || page == Page::kSymbols;
    const auto characters = [&](int row) {
        return page == Page::kLetters && language_ == Language::kEnglish
                   ? kEnglishLetters[row]
                   : kPages[static_cast<int>(page)].rows[row];
    };
    add_row(0, characters(0), 0, kScreenWidth);
    add_row(1, characters(1), 0, kScreenWidth);
    if (page == Page::kDigits) {
        add_key(2, 0, kEdgeKeyWidth, Role::kSymbols, "#=<");
    } else if (page == Page::kSymbols) {
        add_key(2, 0, kEdgeKeyWidth, Role::kDigits, "123");
    } else {
        add_key(2, 0, kEdgeKeyWidth, Role::kShift, kIconShift);
    }
    add_row(2, characters(2), kEdgeKeyWidth, kScreenWidth - kEdgeKeyWidth);
    add_key(2, kScreenWidth - kEdgeKeyWidth, kScreenWidth, Role::kBackspace, kIconBackspace);

    constexpr int kSwitchWidth = 52;
    constexpr int kConfirmLeft = kScreenWidth - 84;
    if (page == Page::kLetters) {
        add_key(3, 0, kSwitchWidth, Role::kDigits, "123");
    } else {
        add_key(3, 0, kSwitchWidth, Role::kLetters, "abc");
    }
    // The accents take several pages. The same key leads to the next one.
    const char* accents = page == Page::kAccents1   ? "1/3"
                          : page == Page::kAccents2 ? "2/3"
                          : page == Page::kAccents3 ? "3/3"
                                                    : "äöé";
    add_key(3, kSwitchWidth, 2 * kSwitchWidth, Role::kAccents, accents);
    const int space_right = symbols ? kConfirmLeft : kConfirmLeft - 2 * kColumnWidth;
    add_key(3, 2 * kSwitchWidth, space_right, Role::kCharacter, " ");
    if (!symbols) {
        add_key(3, space_right, space_right + kColumnWidth, Role::kCharacter, "-");
        add_key(3, space_right + kColumnWidth, kConfirmLeft, Role::kCharacter, ".");
    }
    add_key(3, kConfirmLeft, kScreenWidth, Role::kConfirm, confirm_);
}

void Keyboard::show_numbers() {
    const bool letters = layout_ == Layout::kNumberAndLetters;
    const int width = kScreenWidth / (letters ? 5 : 4);
    const char* const rows[] = {letters ? "123a" : "123", letters ? "456b" : "456",
                                letters ? "789c" : "789"};
    const int right = letters ? 4 * width : 3 * width;
    for (int row = 0; row < 3; ++row) add_row(row, rows[row], 0, right);
    if (letters) {
        add_key(0, right, kScreenWidth, Role::kBackspace, kIconBackspace);
        add_key(1, right, kScreenWidth, Role::kCharacter, "-");
        add_key(2, right, kScreenWidth, Role::kCharacter, "/");
        add_key(3, 0, width, Role::kLetters, "abc");
        add_key(3, width, 2 * width, Role::kCharacter, "0");
        add_key(3, 2 * width, 3 * width, Role::kCharacter, "d");
        add_key(3, 3 * width, kScreenWidth, Role::kConfirm, confirm_);
    } else {
        add_key(0, right, kScreenWidth, Role::kBackspace, kIconBackspace, 2);
        add_key(2, right, kScreenWidth, Role::kConfirm, confirm_, 2);
        add_key(3, 0, right, Role::kCharacter, "0");
    }
}

int Keyboard::key_at_finger() const {
    lv_point_t point;
    lv_indev_get_point(lv_indev_active(), &point);
    lv_area_t origin;
    lv_obj_get_coords(object_, &origin);
    point.x -= origin.x1;
    point.y -= origin.y1;
    for (int i = 0; i < key_count_; ++i) {
        const lv_area_t& key = keys_[i].area;
        if (point.x >= key.x1 && point.x <= key.x2 && point.y >= key.y1 && point.y <= key.y2) {
            return i;
        }
    }
    return kNoKey;
}

lv_area_t Keyboard::bubble(const Key& key) const {
    constexpr int kWidth = 44;
    const int center = std::clamp<int>((key.area.x1 + key.area.x2) / 2, kWidth / 2,
                                       kScreenWidth - kWidth / 2);
    return area(center - kWidth / 2, key.area.y1 - row_height_, kWidth, row_height_);
}

void Keyboard::press(int key) {
    if (key == pressed_) return;
    lv_area_t origin;
    lv_obj_get_coords(object_, &origin);
    for (const int changed : {pressed_, key}) {
        if (changed == kNoKey) continue;
        for (lv_area_t part : {keys_[changed].area, bubble(keys_[changed])}) {
            lv_area_move(&part, origin.x1, origin.y1);
            lv_obj_invalidate_area(object_, &part);
        }
    }
    pressed_ = key;
}

void Keyboard::type(const char* character) {
    actions_.type(character);
    if (shift_ == Shift::kOnce) shift_ = Shift::kOff;
    // Accents and umlauts stand alone between other letters.
    const bool accents = page_ >= Page::kAccents1 && page_ <= Page::kAccents3;
    show(accents ? Page::kLetters : page_);
}

void Keyboard::act(int index) {
    const Key key = keys_[index];  // show() replaces the keys
    switch (key.role) {
        case Role::kCharacter:
            type(key.text);
            break;
        case Role::kShift:
            shift_ = shift_ == Shift::kOff    ? Shift::kOnce
                     : shift_ == Shift::kOnce ? Shift::kLocked
                                              : Shift::kOff;
            show(page_);
            break;
        case Role::kBackspace:
            actions_.backspace();
            break;
        case Role::kLetters:
            show(Page::kLetters);
            break;
        case Role::kDigits:
            show(layout_ == Layout::kNumberAndLetters ? Page::kNumbers : Page::kDigits);
            break;
        case Role::kSymbols:
            show(Page::kSymbols);
            break;
        case Role::kAccents:
            show(page_ == Page::kAccents1   ? Page::kAccents2
                 : page_ == Page::kAccents2 ? Page::kAccents3
                                            : Page::kAccents1);
            break;
        case Role::kConfirm:
            actions_.confirm();
            break;
    }
}

void Keyboard::handle(lv_event_t* event) {
    const auto on_backspace = [&] {
        return pressed_ != kNoKey && keys_[pressed_].role == Role::kBackspace;
    };
    switch (lv_event_get_code(event)) {
        case LV_EVENT_PRESSED:
            press(key_at_finger());
            if (on_backspace()) act(pressed_);
            break;
        case LV_EVENT_PRESSING: {
            const int key = key_at_finger();
            // Backspace acts at once, so sliding to or from it means nothing.
            if (on_backspace() || (key != kNoKey && keys_[key].role == Role::kBackspace)) break;
            press(key);
            break;
        }
        case LV_EVENT_LONG_PRESSED_REPEAT:
            if (on_backspace()) act(pressed_);
            break;
        case LV_EVENT_RELEASED: {
            const int key = pressed_;
            const bool done = on_backspace();
            press(kNoKey);
            if (key != kNoKey && !done) act(key);
            break;
        }
        case LV_EVENT_PRESS_LOST:
            press(kNoKey);
            break;
        case LV_EVENT_REFR_EXT_DRAW_SIZE:
            lv_event_set_ext_draw_size(event, row_height_);  // for the bubble
            break;
        case LV_EVENT_DRAW_MAIN_END:
            draw(lv_event_get_layer(event));
            break;
        default:
            break;
    }
}

void Keyboard::draw(lv_layer_t* layer) const {
    lv_area_t origin;
    lv_obj_get_coords(object_, &origin);

    const auto draw_key = [&](lv_area_t box, uint32_t color, uint32_t text_color,
                              const char* text, const lv_font_t* font) {
        lv_area_move(&box, origin.x1, origin.y1);
        const lv_area_t& clip = layer->_clip_area;
        if (box.x1 > clip.x2 || box.x2 < clip.x1 || box.y1 > clip.y2 || box.y2 < clip.y1) return;
        lv_draw_rect_dsc_t rect;
        lv_draw_rect_dsc_init(&rect);
        rect.bg_color = lv_color_hex(color);
        rect.radius = 6;
        lv_draw_rect(layer, &rect, &box);

        lv_draw_label_dsc_t label;
        lv_draw_label_dsc_init(&label);
        label.text = text;
        label.text_local = true;
        label.font = font;
        label.color = lv_color_hex(text_color);
        label.align = LV_TEXT_ALIGN_CENTER;
        box.y1 += (lv_area_get_height(&box) - lv_font_get_line_height(font)) / 2;
        lv_draw_label(layer, &label, &box);
    };

    for (int i = 0; i < key_count_; ++i) {
        const Key& key = keys_[i];
        const bool icon = key.role == Role::kShift || key.role == Role::kBackspace;
        const bool shifted = key.role == Role::kShift && shift_ != Shift::kOff;
        const bool light = key.role == Role::kCharacter || shifted;
        uint32_t color = light ? kCard : kSpecialKey;
        if (key.role == Role::kConfirm) color = kDoneGreen;
        if (i == pressed_) color = kPressedKey;
        lv_area_t box = key.area;
        lv_area_increase(&box, -1, -2);
        draw_key(box, color, light || i == pressed_ ? kInk : kOnStreet, key.text,
                 icon                           ? &font_icons
                 : key.role == Role::kCharacter ? &font_condensed_22
                                                : &font_condensed_17);
        if (key.role == Role::kShift && shift_ == Shift::kLocked) {  // underlined
            draw_key(area(box.x1 + 14, box.y2 - 10, kEdgeKeyWidth - 30, 3), kInk, kInk, "",
                     &font_condensed_12);
        }
    }
    // The large digits remain visible beside the finger.
    if (page_ != Page::kNumbers && pressed_ != kNoKey && keys_[pressed_].role == Role::kCharacter &&
        *keys_[pressed_].text != ' ') {
        draw_key(bubble(keys_[pressed_]), kPressedKey, kInk, keys_[pressed_].text,
                 &font_condensed_22);
    }
}

}  // namespace tonnenticker
