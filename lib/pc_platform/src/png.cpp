#include "png.h"

#include <algorithm>

namespace tonnenticker {

namespace {

void append_u32(std::string& out, uint32_t value) {
    for (int shift = 24; shift >= 0; shift -= 8) out += static_cast<char>(value >> shift);
}

uint32_t crc32(const std::string& data) {
    uint32_t crc = 0xFFFFFFFF;
    for (const char c : data) {
        crc ^= static_cast<uint8_t>(c);
        for (int bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (crc & 1 ? 0xEDB88320 : 0);
    }
    return ~crc;
}

uint32_t adler32(const std::string& data) {
    uint32_t a = 1;
    uint32_t b = 0;
    for (const char c : data) {
        a = (a + static_cast<uint8_t>(c)) % 65521;
        b = (b + a) % 65521;
    }
    return b << 16 | a;
}

void append_chunk(std::string& out, const std::string& type, const std::string& body) {
    append_u32(out, body.size());
    out += type + body;
    append_u32(out, crc32(type + body));
}

// zlib stream made of "stored" blocks
std::string store(const std::string& data) {
    constexpr size_t kMaxBlock = 65535;
    std::string out = "\x78\x01";
    for (size_t start = 0; start < data.size(); start += kMaxBlock) {
        const size_t size = std::min(kMaxBlock, data.size() - start);
        out += static_cast<char>(start + size == data.size());  // last block?
        out += static_cast<char>(size);
        out += static_cast<char>(size >> 8);
        out += static_cast<char>(~size);
        out += static_cast<char>(~size >> 8);
        out.append(data, start, size);
    }
    append_u32(out, adler32(data));
    return out;
}

}  // namespace

std::string encode_png(const uint16_t* pixels, int width, int height) {
    std::string rows;
    for (int y = 0; y < height; ++y) {
        rows += '\0';  // no filter
        for (int x = 0; x < width; ++x) {
            const uint16_t pixel = *pixels++;
            const int red = pixel >> 11;
            const int green = pixel >> 5 & 0x3F;
            const int blue = pixel & 0x1F;
            rows += static_cast<char>(red << 3 | red >> 2);
            rows += static_cast<char>(green << 2 | green >> 4);
            rows += static_cast<char>(blue << 3 | blue >> 2);
        }
    }

    std::string header;
    append_u32(header, width);
    append_u32(header, height);
    header += std::string("\x08\x02\x00\x00\x00", 5);  // 8 bit RGB, not interlaced

    std::string png = "\x89PNG\r\n\x1a\n";
    append_chunk(png, "IHDR", header);
    append_chunk(png, "IDAT", store(rows));
    append_chunk(png, "IEND", "");
    return png;
}

}  // namespace tonnenticker
