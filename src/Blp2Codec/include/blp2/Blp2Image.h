#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace blp2 {

struct Image {
	std::uint32_t width{};
	std::uint32_t height{};
	std::vector<std::uint8_t> rgba;
};

struct ImageResult {
	Image image;
	std::string error;
	[[nodiscard]] explicit operator bool() const noexcept { return error.empty(); }
};

struct EncodeResult {
	std::vector<std::byte> bytes;
	std::string error;
	[[nodiscard]] explicit operator bool() const noexcept { return error.empty(); }
};

[[nodiscard]] ImageResult decode(std::span<const std::byte> bytes);
[[nodiscard]] EncodeResult encode(const Image& image);

}  // namespace blp2
