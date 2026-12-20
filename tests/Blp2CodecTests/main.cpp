#include "blp2/Blp2Header.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <span>
#include <string_view>
#include <vector>

namespace {

void write_u32_le(std::vector<std::byte>& bytes, std::size_t offset, std::uint32_t value) {
    for (std::size_t i = 0; i < 4; ++i) {
        bytes[offset + i] = static_cast<std::byte>((value >> (i * 8)) & 0xff);
    }
}

std::vector<std::byte> make_dxt1_file() {
    std::vector<std::byte> bytes(148 + 8);
    bytes[0] = std::byte{'B'};
    bytes[1] = std::byte{'L'};
    bytes[2] = std::byte{'P'};
    bytes[3] = std::byte{'2'};
    write_u32_le(bytes, 4, 1);
    bytes[8] = std::byte{2};
    bytes[9] = std::byte{0};
    bytes[10] = std::byte{0};
    bytes[11] = std::byte{0};
    write_u32_le(bytes, 12, 4);
    write_u32_le(bytes, 16, 4);
    write_u32_le(bytes, 20, 148);
    write_u32_le(bytes, 84, 8);
    return bytes;
}

bool check(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        return false;
    }
    return true;
}

}  // namespace

bool image_tests();

int main() {
    bool passed = image_tests();
    auto valid = make_dxt1_file();
    const auto parsed = blp2::parse_header(valid);
    passed &= check(static_cast<bool>(parsed), "accepts a valid BLP2 DXT header");
    if (parsed) {
        passed &= check(parsed.header.width == 4 && parsed.header.height == 4,
                        "reads dimensions");
        passed &= check(parsed.header.mipmaps[0].offset == 148 &&
                            parsed.header.mipmaps[0].size == 8,
                        "reads base mipmap range");
    }

    auto bad_signature = valid;
    bad_signature[0] = std::byte{'X'};
    passed &= check(!blp2::parse_header(bad_signature), "rejects a bad signature");
    passed &= check(!blp2::parse_header(std::span<const std::byte>(valid).first(147)),
                    "rejects a truncated header");

    auto handmade = valid;
    handmade[11] = std::byte{2};
    passed &= check(static_cast<bool>(blp2::parse_header(handmade)), "accepts handmade mipmap flag");
    handmade[11] = std::byte{3};
    passed &= check(!blp2::parse_header(handmade), "rejects invalid mipmap flag");

    auto out_of_range = valid;
    write_u32_le(out_of_range, 20, 149);
    passed &= check(!blp2::parse_header(out_of_range), "rejects an out-of-range mipmap");

    auto paletted = valid;
    paletted[8] = std::byte{1};
    write_u32_le(paletted, 20, 1172);
    write_u32_le(paletted, 84, 1);
    paletted.resize(1173);
    passed &= check(static_cast<bool>(blp2::parse_header(paletted)),
                    "accounts for the palette before indexed mip data");

    if (passed) {
        std::cout << "All BLP2 header tests passed.\n";
        return 0;
    }
    return 1;
}
