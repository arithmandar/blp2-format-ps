#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace blp2 {

enum class Encoding : std::uint8_t {
    Indexed = 1,
    Dxt = 2,
    Raw = 3,
};

struct Mipmap {
    std::uint32_t offset{};
    std::uint32_t size{};
};

struct Header {
    std::uint32_t type{};
    Encoding encoding{};
    std::uint8_t alpha_depth{};
    std::uint8_t alpha_encoding{};
    bool has_mipmaps{};
    std::uint32_t width{};
    std::uint32_t height{};
    std::array<Mipmap, 16> mipmaps{};
};

struct HeaderParseResult {
    Header header{};
    std::string error;

    [[nodiscard]] explicit operator bool() const noexcept {
        return error.empty();
    }
};

[[nodiscard]] HeaderParseResult parse_header(std::span<const std::byte> bytes);

}  // namespace blp2
