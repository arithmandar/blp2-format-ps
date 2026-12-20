#include "blp2/Blp2Image.h"
#include "blp2/Blp2Header.h"

#include <array>
#include <limits>

namespace blp2 {
namespace {

constexpr std::size_t kHeaderSize = 148;
constexpr std::size_t kFullHeaderSize = 1172;

std::uint8_t byte_at(std::span<const std::byte> bytes, std::size_t offset) {
	return std::to_integer<std::uint8_t>(bytes[offset]);
}

std::uint16_t u16(std::span<const std::byte> bytes, std::size_t offset) {
	return static_cast<std::uint16_t>(byte_at(bytes, offset) | (byte_at(bytes, offset + 1) << 8));
}

void put_u32(std::vector<std::byte>& bytes, std::size_t offset, std::uint32_t value) {
	for (unsigned i = 0; i < 4; ++i) bytes[offset + i] = std::byte((value >> (8 * i)) & 255);
}

using Color = std::array<std::uint8_t, 4>;

Color color565(std::uint16_t value) {
	const unsigned r = (value >> 11) & 31, g = (value >> 5) & 63, b = value & 31;
	return {static_cast<std::uint8_t>((r << 3) | (r >> 2)),
			static_cast<std::uint8_t>((g << 2) | (g >> 4)),
			static_cast<std::uint8_t>((b << 3) | (b >> 2)), 255};
}

void decode_blocks(const Header& header, std::span<const std::byte> data, Image& image) {
	const bool bc1 = header.alpha_encoding == 0;
	const std::size_t block_size = bc1 ? 8 : 16;
	const std::size_t blocks_x = (static_cast<std::size_t>(header.width) + 3) / 4;
	const std::size_t blocks_y = (static_cast<std::size_t>(header.height) + 3) / 4;
	for (std::size_t by = 0; by < blocks_y; ++by) {
		for (std::size_t bx = 0; bx < blocks_x; ++bx) {
			const std::size_t pos = (by * blocks_x + bx) * block_size;
			const std::size_t cp = pos + (bc1 ? 0 : 8);
			const auto c0 = u16(data, cp), c1 = u16(data, cp + 2);
			std::array<Color, 4> colors{color565(c0), color565(c1), {}, {}};
			const bool three = bc1 && c0 <= c1;
			for (std::size_t c = 0; c < 3; ++c) {
				colors[2][c] = static_cast<std::uint8_t>(three ? (colors[0][c] + colors[1][c]) / 2 : (2 * colors[0][c] + colors[1][c]) / 3);
				colors[3][c] = static_cast<std::uint8_t>(three ? 0 : (colors[0][c] + 2 * colors[1][c]) / 3);
			}
			colors[2][3] = 255;
			colors[3][3] = static_cast<std::uint8_t>(three && header.alpha_depth != 0 ? 0 : 255);
			std::array<std::uint8_t, 8> alpha{};
			std::uint64_t alpha_bits = 0;
			if (!bc1 && header.alpha_encoding == 7) {
				alpha[0] = byte_at(data, pos); alpha[1] = byte_at(data, pos + 1);
				if (alpha[0] > alpha[1]) {
					for (unsigned i = 1; i <= 6; ++i) alpha[i + 1] = static_cast<std::uint8_t>(((7 - i) * alpha[0] + i * alpha[1]) / 7);
				} else {
					for (unsigned i = 1; i <= 4; ++i) alpha[i + 1] = static_cast<std::uint8_t>(((5 - i) * alpha[0] + i * alpha[1]) / 5);
					alpha[6] = 0; alpha[7] = 255;
				}
				for (unsigned i = 0; i < 6; ++i) alpha_bits |= std::uint64_t(byte_at(data, pos + 2 + i)) << (8 * i);
			} else if (!bc1) {
				for (unsigned i = 0; i < 8; ++i) alpha_bits |= std::uint64_t(byte_at(data, pos + i)) << (8 * i);
			}
			std::uint32_t indices = 0;
			for (unsigned i = 0; i < 4; ++i) indices |= std::uint32_t(byte_at(data, cp + 4 + i)) << (8 * i);
			for (unsigned py = 0; py < 4; ++py) for (unsigned px = 0; px < 4; ++px) {
				const auto x = bx * 4 + px, y = by * 4 + py;
				if (x >= header.width || y >= header.height) continue;
				const unsigned n = py * 4 + px;
				auto color = colors[(indices >> (2 * n)) & 3];
				if (!bc1) color[3] = header.alpha_encoding == 1
					? static_cast<std::uint8_t>(((alpha_bits >> (4 * n)) & 15) * 17)
					: alpha[(alpha_bits >> (3 * n)) & 7];
				const auto out = (y * header.width + x) * 4;
				for (unsigned c = 0; c < 4; ++c) image.rgba[out + c] = color[c];
			}
		}
	}
}

}  // namespace

ImageResult decode(std::span<const std::byte> bytes) {
	const auto parsed = parse_header(bytes);
	if (!parsed) return {.error = parsed.error};
	const auto& h = parsed.header;
	if (h.type != 1) return {.error = "unsupported BLP2 version"};
	if (h.alpha_depth != 0 && h.alpha_depth != 1 && h.alpha_depth != 4 && h.alpha_depth != 8)
		return {.error = "unsupported BLP2 alpha depth"};
	const std::uint64_t pixels = std::uint64_t(h.width) * h.height;
	if (pixels > std::numeric_limits<std::uint32_t>::max() / 4)
		return {.error = "BLP2 image is too large"};
	const auto data = bytes.subspan(h.mipmaps[0].offset, h.mipmaps[0].size);
	std::uint64_t required = 0;
	if (h.encoding == Encoding::Raw) required = pixels * 4;
	else if (h.encoding == Encoding::Indexed) required = pixels + (pixels * h.alpha_depth + 7) / 8;
	else {
		if (h.alpha_encoding != 0 && h.alpha_encoding != 1 && h.alpha_encoding != 7)
			return {.error = "unsupported BLP2 DXT encoding"};
		required = ((std::uint64_t(h.width) + 3) / 4) * ((std::uint64_t(h.height) + 3) / 4) * (h.alpha_encoding == 0 ? 8 : 16);
	}
	if (required > data.size()) return {.error = "truncated BLP2 base mipmap"};
	Image image{h.width, h.height, std::vector<std::uint8_t>(static_cast<std::size_t>(pixels) * 4)};
	if (h.encoding == Encoding::Dxt) decode_blocks(h, data, image);
	else for (std::size_t i = 0; i < static_cast<std::size_t>(pixels); ++i) {
		const auto color = h.encoding == Encoding::Raw ? i * 4 : kHeaderSize + byte_at(data, i) * 4;
		const auto source = h.encoding == Encoding::Raw ? data : bytes;
		image.rgba[i * 4] = byte_at(source, color + 2);
		image.rgba[i * 4 + 1] = byte_at(source, color + 1);
		image.rgba[i * 4 + 2] = byte_at(source, color);
		if (h.encoding == Encoding::Raw) image.rgba[i * 4 + 3] = byte_at(source, color + 3);
		else if (h.alpha_depth == 0) image.rgba[i * 4 + 3] = 255;
		else {
			const auto bit = i * h.alpha_depth;
			const auto value = (byte_at(data, static_cast<std::size_t>(pixels) + bit / 8) >> (bit % 8)) & ((1U << h.alpha_depth) - 1);
			image.rgba[i * 4 + 3] = static_cast<std::uint8_t>(value * 255 / ((1U << h.alpha_depth) - 1));
		}
	}
	return {.image = std::move(image), .error = {}};
}

EncodeResult encode(const Image& image) {
	const std::uint64_t pixels = std::uint64_t(image.width) * image.height;
	if (!image.width || !image.height || pixels > (std::numeric_limits<std::uint32_t>::max() - kFullHeaderSize) / 4)
		return {.error = "invalid or oversized BLP2 image"};
	if (image.rgba.size() != pixels * 4) return {.error = "RGBA buffer size does not match image dimensions"};
	std::vector<std::byte> bytes(kFullHeaderSize + static_cast<std::size_t>(pixels) * 4);
	bytes[0] = std::byte{'B'}; bytes[1] = std::byte{'L'}; bytes[2] = std::byte{'P'}; bytes[3] = std::byte{'2'};
	put_u32(bytes, 4, 1); bytes[8] = std::byte{3}; bytes[9] = std::byte{8}; bytes[10] = std::byte{2};
	put_u32(bytes, 12, image.width); put_u32(bytes, 16, image.height);
	put_u32(bytes, 20, static_cast<std::uint32_t>(kFullHeaderSize)); put_u32(bytes, 84, static_cast<std::uint32_t>(pixels * 4));
	for (std::size_t i = 0; i < static_cast<std::size_t>(pixels); ++i) {
		bytes[kFullHeaderSize + i * 4] = std::byte(image.rgba[i * 4 + 2]);
		bytes[kFullHeaderSize + i * 4 + 1] = std::byte(image.rgba[i * 4 + 1]);
		bytes[kFullHeaderSize + i * 4 + 2] = std::byte(image.rgba[i * 4]);
		bytes[kFullHeaderSize + i * 4 + 3] = std::byte(image.rgba[i * 4 + 3]);
	}
	return {.bytes = std::move(bytes), .error = {}};
}

}  // namespace blp2
