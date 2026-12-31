#include "packed_image.h"

#include <lvgl.h>
#include <lvgl_private.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <new>

namespace tonnenticker {

namespace {

constexpr int kWidestImage = 320;

// Set by the generator to tell packed images from others
constexpr uint32_t kPacked = LV_IMAGE_FLAGS_USER1;

// The data is a sequence of a count and one value to repeat, or 128 + a count and that many values.
struct Unpacker {
    const uint8_t* next;
    const uint8_t* end;
    int left = 0;  // of the current run
    bool repeats = false;
    int next_row = 0;
    lv_draw_buf_t picture{};
    uint8_t row[kWidestImage];

    explicit Unpacker(const lv_image_dsc_t& image)
        : next(image.data), end(image.data + image.data_size) {
        picture.header = image.header;
        picture.header.h = 1;
        picture.data = row;
        picture.unaligned_data = row;
        picture.data_size = image.header.w;
    }

    bool unpack_row() {
        const int width = picture.header.w;
        for (int x = 0; x < width;) {
            if (left == 0) {
                if (repeats) ++next;
                if (end - next < 2) return false;
                repeats = *next < 128;
                left = *next++ & 127;
            }
            const int count = std::min(left, width - x);
            if (repeats) {
                std::memset(row + x, *next, count);
            } else {
                if (end - next < count) return false;
                std::memcpy(row + x, next, count);
                next += count;
            }
            left -= count;
            x += count;
        }
        ++next_row;
        return true;
    }
};

lv_result_t read_header(lv_image_decoder_t*, lv_image_decoder_dsc_t* source,
                        lv_image_header_t* header) {
    if (source->src_type != LV_IMAGE_SRC_VARIABLE) return LV_RESULT_INVALID;
    const auto* image = static_cast<const lv_image_dsc_t*>(source->src);
    if (!(image->header.flags & kPacked) || image->header.w > kWidestImage) return LV_RESULT_INVALID;
    *header = image->header;
    return LV_RESULT_OK;
}

lv_result_t open(lv_image_decoder_t*, lv_image_decoder_dsc_t* source) {
    auto* unpacker =
        new (std::nothrow) Unpacker(*static_cast<const lv_image_dsc_t*>(source->src));
    source->user_data = unpacker;
    return unpacker ? LV_RESULT_OK : LV_RESULT_INVALID;
}

// Delivers the next row of the wanted area.
lv_result_t read_row(lv_image_decoder_t*, lv_image_decoder_dsc_t* source, const lv_area_t* wanted,
                     lv_area_t* delivered) {
    auto* unpacker = static_cast<Unpacker*>(source->user_data);
    const bool first = delivered->y1 == LV_COORD_MIN;
    const int row = first ? wanted->y1 : delivered->y1 + 1;
    if (row > wanted->y2) return LV_RESULT_INVALID;
    while (unpacker->next_row <= row) {
        if (!unpacker->unpack_row()) return LV_RESULT_INVALID;
    }
    lv_area_set(delivered, 0, row, unpacker->picture.header.w - 1, row);
    source->decoded = &unpacker->picture;
    return LV_RESULT_OK;
}

void close(lv_image_decoder_t*, lv_image_decoder_dsc_t* source) {
    delete static_cast<Unpacker*>(source->user_data);
    source->user_data = nullptr;
}

}  // namespace

void support_packed_images() {
    lv_image_decoder_t* decoder = lv_image_decoder_create();
    lv_image_decoder_set_info_cb(decoder, read_header);
    lv_image_decoder_set_open_cb(decoder, open);
    lv_image_decoder_set_get_area_cb(decoder, read_row);
    lv_image_decoder_set_close_cb(decoder, close);
}

}  // namespace tonnenticker
