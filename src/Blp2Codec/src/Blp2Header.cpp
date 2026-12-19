#include "blp2/Blp2Header.h"

#include <limits>

namespace blp2 {
namespace {

constexpr std::size_t kFixedHeaderSize = 148;
constexpr std::size_t kPaletteSize = 256 * 4;
constexpr std::size_t kMipmapCount = 16;

std::uint32_t read_u32_le(std::span<const std::byte> bytes, std::size_t offset) {
    return std::to_integer<std::uint32_t>(bytes[offset]) |
           (std::to_integer<std::uint32_t>(bytes[offset + 1]) << 8) |
           (std::to_integer<std::uint32_t>(bytes[offset + 2]) << 16) |
           (std::to_integer<std::uint32_t>(bytes[offset + 3]) << 24);
}

HeaderParseResult failure(const char* message) {
    return HeaderParseResult{.error = message};
}

}  // namespace

HeaderParseResult parse_header(std::span<const std::byte> bytes) {
    if (bytes.size() < kFixedHeaderSize) {
        return failure("truncated BLP2 header");
    }

    if (bytes[0] != std::byte{'B'} || bytes[1] != std::byte{'L'} ||
        bytes[2] != std::byte{'P'} || bytes[3] != std::byte{'2'}) {
        return failure("invalid BLP2 signature");
    }

    Header header;
    header.type = read_u32_le(bytes, 4);
    const auto encoding_value = std::to_integer<std::uint8_t>(bytes[8]);
    if (encoding_value < static_cast<std::uint8_t>(Encoding::Indexed) ||
        encoding_value > static_cast<std::uint8_t>(Encoding::Raw)) {
        return failure("unsupported BLP2 encoding");
    }
    header.encoding = static_cast<Encoding>(encoding_value);
    header.alpha_depth = std::to_integer<std::uint8_t>(bytes[9]);
    header.alpha_encoding = std::to_integer<std::uint8_t>(bytes[10]);
    const auto mipmap_flag = std::to_integer<std::uint8_t>(bytes[11]);
    if (mipmap_flag > 1) {
        return failure("invalid BLP2 mipmap flag");
    }
    header.has_mipmaps = mipmap_flag != 0;
    header.width = read_u32_le(bytes, 12);
    header.height = read_u32_le(bytes, 16);
    if (header.width == 0 || header.height == 0) {
        return failure("BLP2 dimensions must be nonzero");
    }

    for (std::size_t i = 0; i < kMipmapCount; ++i) {
        header.mipmaps[i].offset = read_u32_le(bytes, 20 + i * 4);
        header.mipmaps[i].size = read_u32_le(bytes, 84 + i * 4);
    }

    const std::size_t data_start =
        kFixedHeaderSize + (header.encoding == Encoding::Indexed ? kPaletteSize : 0);
    if (bytes.size() < data_start) {
        return failure("truncated BLP2 palette");
    }

    if (header.mipmaps[0].offset == 0 || header.mipmaps[0].size == 0) {
        return failure("BLP2 base mipmap is missing");
    }

    for (const Mipmap& mipmap : header.mipmaps) {
        if ((mipmap.offset == 0) != (mipmap.size == 0)) {
            return failure("BLP2 mipmap offset and size must both be zero or nonzero");
        }
        if (mipmap.size == 0) {
            continue;
        }
        if (mipmap.offset < data_start) {
            return failure("BLP2 mipmap overlaps its header or palette");
        }
        const auto end = static_cast<std::uint64_t>(mipmap.offset) + mipmap.size;
        if (end > bytes.size() || end > std::numeric_limits<std::uint32_t>::max()) {
            return failure("BLP2 mipmap range exceeds file size");
        }
    }

    if (!header.has_mipmaps) {
        for (std::size_t i = 1; i < kMipmapCount; ++i) {
            if (header.mipmaps[i].size != 0) {
                return failure("BLP2 mipmaps are present but the flag is unset");
            }
        }
    }

    return HeaderParseResult{.header = header, .error = {}};
}

}  // namespace blp2
