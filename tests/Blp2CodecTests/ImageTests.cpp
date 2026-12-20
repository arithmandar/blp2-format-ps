#include "blp2/Blp2Image.h"

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <vector>

namespace {

void put32(std::vector<std::byte>& bytes, std::size_t offset, std::uint32_t value) {
	for (unsigned i = 0; i < 4; ++i) bytes[offset + i] = std::byte((value >> (8 * i)) & 255);
}

std::vector<std::byte> file(std::uint8_t encoding, std::uint8_t alpha_depth, std::uint8_t alpha_type,
							std::uint32_t width, std::uint32_t height, std::size_t size) {
	std::vector<std::byte> bytes(1172 + size);
	bytes[0] = std::byte{'B'}; bytes[1] = std::byte{'L'}; bytes[2] = std::byte{'P'}; bytes[3] = std::byte{'2'};
	put32(bytes, 4, 1); bytes[8] = std::byte{encoding}; bytes[9] = std::byte{alpha_depth}; bytes[10] = std::byte{alpha_type};
	put32(bytes, 12, width); put32(bytes, 16, height); put32(bytes, 20, 1172); put32(bytes, 84, static_cast<std::uint32_t>(size));
	return bytes;
}

bool check(bool condition, const char* message) {
	if (!condition) std::cerr << "FAIL: " << message << '\n';
	return condition;
}

}  // namespace

bool image_tests() {
	bool ok = true;
	const blp2::Image original{2, 1, {1, 2, 3, 4, 255, 128, 0, 255}};
	const auto encoded = blp2::encode(original);
	ok &= check(static_cast<bool>(encoded), "encode raw");
	if (encoded) {
		ok &= check(encoded.bytes.size() == 156 && encoded.bytes[20] == std::byte{148} && encoded.bytes[148] == std::byte{3} && encoded.bytes[150] == std::byte{1}, "raw BGRA layout");
		const auto decoded = blp2::decode(encoded.bytes);
		ok &= check(decoded && decoded.image.width == 2 && decoded.image.height == 1 && decoded.image.rgba == original.rgba, "raw round trip");
		auto truncated = encoded.bytes; truncated.pop_back();
		ok &= check(!blp2::decode(truncated), "reject truncated raw");
	}
	ok &= check(!blp2::encode({2, 1, {1, 2}}), "reject incorrect RGBA size");
	auto indexed = file(1, 4, 0, 2, 1, 3);
	indexed[148 + 4] = std::byte{30}; indexed[148 + 5] = std::byte{20}; indexed[148 + 6] = std::byte{10};
	indexed[1172] = std::byte{1}; indexed[1173] = std::byte{1}; indexed[1174] = std::byte{0xf1};
	auto result = blp2::decode(indexed);
	ok &= check(result && result.image.rgba == std::vector<std::uint8_t>({10, 20, 30, 17, 10, 20, 30, 255}), "indexed 4-bit alpha");
	indexed[9] = std::byte{1}; indexed[1174] = std::byte{2};
	result = blp2::decode(indexed);
	ok &= check(result && result.image.rgba == std::vector<std::uint8_t>({10, 20, 30, 0, 10, 20, 30, 255}), "indexed 1-bit alpha is LSB first");
	auto dxt1 = file(2, 1, 0, 3, 1, 8);
	dxt1[1172] = std::byte{0x00}; dxt1[1173] = std::byte{0xf8};
	dxt1[1174] = std::byte{0xe0}; dxt1[1175] = std::byte{0x07};
	dxt1[1176] = std::byte{0x04};
	result = blp2::decode(dxt1);
	ok &= check(result && result.image.rgba == std::vector<std::uint8_t>({255,0,0,255, 0,255,0,255, 255,0,0,255}), "DXT1 colors and partial block");
	dxt1[1172] = std::byte{0}; dxt1[1173] = std::byte{0}; dxt1[1176] = std::byte{3};
	result = blp2::decode(dxt1);
	ok &= check(result && result.image.rgba[3] == 0, "DXT1 transparent color");
	auto dxt3 = file(2, 8, 1, 1, 1, 16);
	dxt3[1172] = std::byte{0x05}; dxt3[1181] = std::byte{0xf8};
	result = blp2::decode(dxt3);
	ok &= check(result && result.image.rgba == std::vector<std::uint8_t>({255,0,0,85}), "DXT3 explicit alpha");
	auto dxt5 = file(2, 8, 7, 1, 1, 16);
	dxt5[1172] = std::byte{200}; dxt5[1173] = std::byte{100}; dxt5[1174] = std::byte{2}; dxt5[1181] = std::byte{0xf8};
	result = blp2::decode(dxt5);
	ok &= check(result && result.image.rgba == std::vector<std::uint8_t>({255,0,0,185}), "DXT5 interpolated alpha");
	dxt5[1172] = std::byte{20}; dxt5[1173] = std::byte{100}; dxt5[1174] = std::byte{7};
	result = blp2::decode(dxt5);
	ok &= check(result && result.image.rgba[3] == 255, "DXT5 six-alpha mode");
	dxt5[10] = std::byte{6};
	ok &= check(!blp2::decode(dxt5), "reject unsupported DXT format");
	auto short_block = file(2, 0, 0, 4, 4, 7);
	ok &= check(!blp2::decode(short_block), "reject truncated DXT block");
	return ok;
}
