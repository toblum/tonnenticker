#include "firmware_image.h"

#include <cstring>

namespace tonnenticker {

namespace {

constexpr uint32_t rotate(uint32_t value, int count) {
    return value >> count | value << (32 - count);
}

uint32_t little_endian(std::string_view data, size_t at) {
    uint32_t value = 0;
    for (int i = 3; i >= 0; --i) value = value << 8 | static_cast<uint8_t>(data[at + i]);
    return value;
}

}  // namespace

// FIPS 180-4
std::array<uint8_t, 32> sha256(std::string_view data) {
    static constexpr uint32_t kRounds[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    uint32_t state[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                         0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::string padded(data);
    padded += '\x80';
    while (padded.size() % 64 != 56) padded += '\0';
    for (int shift = 56; shift >= 0; shift -= 8) {
        padded += static_cast<char>(uint64_t{data.size()} * 8 >> shift);
    }
    for (size_t block = 0; block < padded.size(); block += 64) {
        uint32_t words[64];
        for (int i = 0; i < 16; ++i) words[i] = __builtin_bswap32(little_endian(padded, block + 4 * i));
        for (int i = 16; i < 64; ++i) {
            const uint32_t a = words[i - 15], b = words[i - 2];
            words[i] = words[i - 16] + (rotate(a, 7) ^ rotate(a, 18) ^ a >> 3) + words[i - 7] +
                       (rotate(b, 17) ^ rotate(b, 19) ^ b >> 10);
        }
        uint32_t s[8];
        std::memcpy(s, state, sizeof s);
        for (int i = 0; i < 64; ++i) {
            const uint32_t first = s[7] + (rotate(s[4], 6) ^ rotate(s[4], 11) ^ rotate(s[4], 25)) +
                                   ((s[4] & s[5]) ^ (~s[4] & s[6])) + kRounds[i] + words[i];
            const uint32_t second = (rotate(s[0], 2) ^ rotate(s[0], 13) ^ rotate(s[0], 22)) +
                                    ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
            std::memmove(s + 1, s, 7 * sizeof *s);
            s[4] += first;
            s[0] = first + second;
        }
        for (int i = 0; i < 8; ++i) state[i] += s[i];
    }
    std::array<uint8_t, 32> hash;
    for (size_t i = 0; i < hash.size(); ++i) hash[i] = state[i / 4] >> (24 - 8 * (i % 4));
    return hash;
}

bool is_whole_image(std::string_view image) {
    if (image.size() < 24 || image[0] != '\xE9') return false;
    size_t at = 24;
    uint8_t checksum = 0xEF;
    for (int segments = static_cast<uint8_t>(image[1]); segments > 0; --segments) {
        if (image.size() < at + 8) return false;
        const size_t size = little_endian(image, at + 4);
        at += 8;
        if (image.size() - at < size) return false;
        for (size_t i = 0; i < size; ++i) checksum ^= static_cast<uint8_t>(image[at + i]);
        at += size;
    }
    at += 16 - at % 16;  // the checksum is the last byte of a block of 16
    if (image.size() != at + 32 || static_cast<uint8_t>(image[at - 1]) != checksum) return false;
    return std::memcmp(sha256(image.substr(0, at)).data(), image.data() + at, 32) == 0;
}

std::string version_of(std::string_view image) {
    return std::string(image.substr(48, 32)).c_str();
}

}  // namespace tonnenticker
