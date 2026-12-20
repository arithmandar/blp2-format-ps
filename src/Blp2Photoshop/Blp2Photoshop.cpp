#include "PIDefines.h"
#include "PIFormat.h"
#include "blp2/Blp2Image.h"

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <new>
#include <string_view>
#include <vector>

namespace {
constexpr int32_t kMaxDimension = 32767;
constexpr int32_t kRowsPerTransfer = 64;

struct State {
	blp2::Image image;
	int32_t row = 0;
	int32_t endRow = 0;
	int16_t channels = 4;
};

int16 fail(FormatRecordPtr record, std::string_view message, int16 fallback = formatBadParameters) {
	if (!record->errorString) return fallback;
	const auto length = (std::min)(message.size(), size_t{255});
	auto* out = reinterpret_cast<unsigned char*>(record->errorString);
	out[0] = static_cast<unsigned char>(length);
	std::memcpy(out + 1, message.data(), length);
	return errReportString;
}

HANDLE file(FormatRecordPtr r) { return reinterpret_cast<HANDLE>(r->dataFork); }

bool seek(HANDLE handle, LONGLONG offset, DWORD origin = FILE_BEGIN, LARGE_INTEGER* position = nullptr) {
	LARGE_INTEGER move{};
	move.QuadPart = offset;
	return SetFilePointerEx(handle, move, position, origin) != FALSE;
}

bool transfer(HANDLE handle, std::byte* data, size_t size, bool writing) {
	while (size) {
		const DWORD count = static_cast<DWORD>((std::min)(size, size_t{1} << 30));
		DWORD done = 0;
		const BOOL ok = writing ? WriteFile(handle, data, count, &done, nullptr)
								: ReadFile(handle, data, count, &done, nullptr);
		if (!ok || done == 0 || done > count) return false;
		data += done;
		size -= done;
	}
	return true;
}

void rectangle(FormatRecordPtr r, int32_t width, int32_t top, int32_t bottom) {
	if (r->PluginUsing32BitCoordinates) {
		r->theRect32.left = 0; r->theRect32.top = top;
		r->theRect32.right = width; r->theRect32.bottom = bottom;
	} else {
		r->theRect.left = 0; r->theRect.top = static_cast<int16>(top);
		r->theRect.right = static_cast<int16>(width);
		r->theRect.bottom = static_cast<int16>(bottom);
	}
}

void setupRows(FormatRecordPtr r, State& state) {
	state.endRow = (std::min)(state.row + kRowsPerTransfer, static_cast<int32_t>(state.image.height));
	rectangle(r, static_cast<int32_t>(state.image.width), state.row, state.endRow);
	r->loPlane = 0;
	r->hiPlane = static_cast<int16>(state.channels - 1);
	r->colBytes = 4;
	r->planeBytes = 1;
	r->rowBytes = static_cast<int32>(state.image.width * 4);
	r->data = state.image.rgba.data() + static_cast<size_t>(state.row) * r->rowBytes;
}

void clearState(intptr_t* data, FormatRecordPtr r) {
	delete reinterpret_cast<State*>(*data);
	*data = 0;
	r->data = nullptr;
}

int16 readStart(FormatRecordPtr r, intptr_t* data) {
	LARGE_INTEGER size{};
	const HANDLE h = file(r);
	if (!GetFileSizeEx(h, &size) || size.QuadPart < 0 ||
		static_cast<unsigned long long>(size.QuadPart) > UINT32_MAX || !seek(h, 0))
		return fail(r, "Unable to read BLP2 file size.", formatCannotRead);
	std::vector<std::byte> bytes(static_cast<size_t>(size.QuadPart));
	if (!transfer(h, bytes.data(), bytes.size(), false))
		return fail(r, "Unable to read the complete BLP2 file.", formatCannotRead);
	auto decoded = blp2::decode(bytes);
	if (!decoded) return fail(r, decoded.error, formatCannotRead);
	if (!decoded.image.width || !decoded.image.height || decoded.image.width > kMaxDimension ||
		decoded.image.height > kMaxDimension ||
		decoded.image.rgba.size() != static_cast<size_t>(decoded.image.width) * decoded.image.height * 4)
		return fail(r, "BLP2 image dimensions or pixels are invalid.", formatCannotRead);
	if (r->transparencyPlane != -1)
		return fail(r, "The host does not support BLP2 transparency.", formatCannotRead);
	auto state = std::make_unique<State>();
	state->image = std::move(decoded.image);
	r->imageMode = plugInModeRGBColor;
	r->depth = 8; r->planes = 4;
	r->transparencyPlane = 3; r->transparencyMatting = 0;
	r->imageHRes = r->imageVRes = 72 << 16;
	if (r->PluginUsing32BitCoordinates) {
		r->imageSize32.h = static_cast<int32>(state->image.width);
		r->imageSize32.v = static_cast<int32>(state->image.height);
	} else {
		r->imageSize.h = static_cast<int16>(state->image.width);
		r->imageSize.v = static_cast<int16>(state->image.height);
	}
	setupRows(r, *state);
	*data = reinterpret_cast<intptr_t>(state.release());
	return noErr;
}

int16 validateWrite(FormatRecordPtr r, int32_t& width, int32_t& height) {
	width = r->PluginUsing32BitCoordinates ? r->imageSize32.h : r->imageSize.h;
	height = r->PluginUsing32BitCoordinates ? r->imageSize32.v : r->imageSize.v;
	if (r->imageMode != plugInModeRGBColor || r->depth != 8 || width <= 0 || height <= 0 ||
		width > kMaxDimension || height > kMaxDimension ||
		!((r->planes == 3 && r->transparencyPlane == 0) ||
		  (r->planes == 4 && r->transparencyPlane == 3)))
		return fail(r, "BLP2 supports 8-bit RGB with optional transparency and no extra channels.");
	if (148ull + static_cast<uint64_t>(width) * height * 4 > INT32_MAX)
		return fail(r, "BLP2 file exceeds the host size-estimate limit.");
	return noErr;
}

int16 writeStart(FormatRecordPtr r, intptr_t* data) {
	int32_t width = 0, height = 0;
	if (const auto error = validateWrite(r, width, height)) return error;
	auto state = std::make_unique<State>();
	state->image.width = static_cast<uint32_t>(width);
	state->image.height = static_cast<uint32_t>(height);
	state->channels = r->planes;
	state->image.rgba.resize(static_cast<size_t>(width) * height * 4, 255);
	r->transparencyMatting = 0;
	setupRows(r, *state);
	*data = reinterpret_cast<intptr_t>(state.release());
	return noErr;
}

int16 writeComplete(FormatRecordPtr r, State& state) {
	auto encoded = blp2::encode(state.image);
	if (!encoded) return fail(r, encoded.error);
	HANDLE h = file(r);
	if (!seek(h, 0) || !transfer(h, encoded.bytes.data(), encoded.bytes.size(), true) || !SetEndOfFile(h))
		return fail(r, "Unable to write the complete BLP2 file.");
	return noErr;
}

int16 filter(FormatRecordPtr r) {
	HANDLE h = file(r);
	LARGE_INTEGER saved{};
	if (!seek(h, 0, FILE_CURRENT, &saved) || !seek(h, 0)) return formatCannotRead;
	std::byte magic[4]{};
	const bool ok = transfer(h, magic, sizeof magic, false);
	if (!seek(h, saved.QuadPart)) return formatCannotRead;
	return ok && std::memcmp(magic, "BLP2", 4) == 0 ? noErr : formatCannotRead;
}
}

extern "C" __declspec(dllexport) void PluginMain(const int16 selector, FormatRecordPtr r, intptr_t* data, int16* result) {
	if (!result) return;
	*result = noErr;
	if (selector == formatSelectorAbout) return;
	if (!r || !data) { *result = formatBadParameters; return; }
	try {
		if (r->HostSupports32BitCoordinates) r->PluginUsing32BitCoordinates = true;
		switch (selector) {
		case formatSelectorReadPrepare: case formatSelectorWritePrepare:
		case formatSelectorOptionsPrepare: case formatSelectorEstimatePrepare:
			r->maxData = 0; break;
		case formatSelectorFilterFile: *result = filter(r); break;
		case formatSelectorReadStart: *result = readStart(r, data); break;
		case formatSelectorWriteStart: *result = writeStart(r, data); break;
		case formatSelectorReadContinue: case formatSelectorWriteContinue: {
			auto* state = reinterpret_cast<State*>(*data);
			if (!state) { *result = fail(r, "Missing BLP2 operation state."); break; }
			state->row = state->endRow;
			if (state->row < static_cast<int32_t>(state->image.height)) setupRows(r, *state);
			else {
				if (selector == formatSelectorWriteContinue) *result = writeComplete(r, *state);
				rectangle(r, 0, 0, 0);
				r->data = nullptr;
				if (*result != noErr) clearState(data, r);
			}
			break;
		}
		case formatSelectorReadFinish: case formatSelectorWriteFinish: clearState(data, r); break;
		case formatSelectorOptionsStart: r->data = nullptr; break;
		case formatSelectorEstimateStart: {
			int32_t width = 0, height = 0;
			*result = validateWrite(r, width, height);
			if (*result == noErr) {
				const uint64_t estimate = 148ull + static_cast<uint64_t>(width) * height * 4;
				r->minDataBytes = r->maxDataBytes = static_cast<int32>(estimate);
				r->minRsrcBytes = r->maxRsrcBytes = 0;
				r->data = nullptr;
			}
			break;
		}
		default: break;
		}
	} catch (const std::bad_alloc&) {
		clearState(data, r); *result = memFullErr;
	} catch (...) {
		clearState(data, r); *result = fail(r, "Unexpected BLP2 plug-in error.");
	}
}
