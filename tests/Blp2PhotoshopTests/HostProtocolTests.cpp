#include "PIDefines.h"
#include "PIFormat.h"

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using Entry = void (*)(int16, FormatRecordPtr, intptr_t*, int16*);

#define CHECK(condition) do { if (!(condition)) throw std::runtime_error( \
	std::string("line ") + std::to_string(__LINE__) + ": " #condition); } while (false)

std::filesystem::path executableDirectory() {
	std::vector<wchar_t> path(32768);
	DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
	CHECK(length > 0 && length < path.size());
	return std::filesystem::path(std::wstring(path.data(), length)).parent_path();
}

struct Module {
	HMODULE handle;
	Entry entry;
	Module() : handle(LoadLibraryW((executableDirectory() / L"Blp2Photoshop.8bi").c_str())), entry(nullptr) {
		CHECK(handle != nullptr);
		entry = reinterpret_cast<Entry>(GetProcAddress(handle, "PluginMain"));
		CHECK(entry != nullptr);
	}
	~Module() { if (handle) FreeLibrary(handle); }
	Module(const Module&) = delete;
	Module& operator=(const Module&) = delete;
};

struct File {
	HANDLE handle = INVALID_HANDLE_VALUE;
	explicit File(const wchar_t* name) {
		const auto path = executableDirectory() / (std::wstring(L"host-protocol-") +
			std::to_wstring(GetCurrentProcessId()) + L"-" + name + L".blp");
		handle = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
							 CREATE_NEW, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
		CHECK(handle != INVALID_HANDLE_VALUE);
	}
	~File() { if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle); }
	File(const File&) = delete;
	File& operator=(const File&) = delete;
	void seek(LONGLONG position) {
		LARGE_INTEGER offset{}; offset.QuadPart = position;
		CHECK(SetFilePointerEx(handle, offset, nullptr, FILE_BEGIN));
	}
	LONGLONG position() {
		LARGE_INTEGER zero{}, current{};
		CHECK(SetFilePointerEx(handle, zero, &current, FILE_CURRENT));
		return current.QuadPart;
	}
	void replace(const std::vector<uint8_t>& bytes) {
		seek(0);
		DWORD written = 0;
		CHECK(WriteFile(handle, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr));
		CHECK(written == bytes.size());
		CHECK(SetEndOfFile(handle));
	}
	std::vector<uint8_t> contents() {
		LARGE_INTEGER size{}; CHECK(GetFileSizeEx(handle, &size));
		CHECK(size.QuadPart >= 0 && size.QuadPart < 100000);
		std::vector<uint8_t> bytes(static_cast<size_t>(size.QuadPart));
		seek(0); DWORD read = 0;
		CHECK(ReadFile(handle, bytes.data(), static_cast<DWORD>(bytes.size()), &read, nullptr));
		CHECK(read == bytes.size());
		return bytes;
	}
};

struct Host {
	Entry entry;
	FormatRecord record{};
	intptr_t state = 0;
	int16 result = 0;
	Str255 error{};
	explicit Host(Entry entryPoint, HANDLE file, bool coordinates32 = true) : entry(entryPoint) {
		record.dataFork = reinterpret_cast<intptr_t>(file);
		record.HostSupports32BitCoordinates = coordinates32;
		record.errorString = &error;
	}
	~Host() { if (state) entry(formatSelectorReadFinish, &record, &state, &result); }
	int16 call(int16 selector) { entry(selector, &record, &state, &result); return result; }
	std::string message() const {
		return std::string(reinterpret_cast<const char*>(error + 1), error[0]);
	}
	void saveParameters(bool alpha, bool coordinates32 = true) {
		record.HostSupports32BitCoordinates = coordinates32;
		record.PluginUsing32BitCoordinates = coordinates32;
		if (coordinates32) { record.imageSize32.h = 2; record.imageSize32.v = 2; }
		else { record.imageSize.h = 2; record.imageSize.v = 2; }
		record.imageMode = plugInModeRGBColor;
		record.depth = 8; record.planes = alpha ? 4 : 3;
		record.transparencyPlane = alpha ? 3 : 0;
	}
	void checkRow(int row, int planes, bool coordinates32 = true) const {
		CHECK(record.data != nullptr);
		CHECK(record.loPlane == 0 && record.hiPlane == planes - 1);
		CHECK(record.colBytes == 4 && record.planeBytes == 1 && record.rowBytes == 8);
		if (coordinates32) {
			CHECK(record.theRect32.left == 0 && record.theRect32.right == 2);
			CHECK(record.theRect32.top == row && record.theRect32.bottom == row + 1);
		} else {
			CHECK(record.theRect.left == 0 && record.theRect.right == 2);
			CHECK(record.theRect.top == row && record.theRect.bottom == row + 1);
		}
	}
};

constexpr std::array<uint8_t, 16> rgba = {
	10, 20, 30, 40, 50, 60, 70, 80,
	90, 100, 110, 120, 130, 140, 150, 160
};

void put32(std::vector<uint8_t>& bytes, size_t offset, uint32_t value) {
	for (size_t i = 0; i < 4; ++i) bytes[offset + i] = static_cast<uint8_t>(value >> (8 * i));
}

// A self-contained raw BLP2 fixture, independent of the production encoder.
std::vector<uint8_t> fixture(bool alpha) {
	std::vector<uint8_t> bytes(1172 + rgba.size());
	std::memcpy(bytes.data(), "BLP2", 4);
	put32(bytes, 4, 1); bytes[8] = 3; bytes[9] = 8; bytes[10] = 2;
	put32(bytes, 12, 2); put32(bytes, 16, 2);
	put32(bytes, 20, 1172); put32(bytes, 84, static_cast<uint32_t>(rgba.size()));
	for (size_t i = 0; i < rgba.size(); i += 4) {
		bytes[1172 + i] = rgba[i + 2]; bytes[1172 + i + 1] = rgba[i + 1];
		bytes[1172 + i + 2] = rgba[i]; bytes[1172 + i + 3] = alpha ? rgba[i + 3] : 255;
	}
	return bytes;
}

void readImage(Entry entry, bool alpha, bool coordinates32) {
	File file(alpha ? L"read-alpha" : L"read-rgb");
	file.replace(fixture(alpha)); file.seek(7);
	Host host(entry, file.handle, coordinates32);
	CHECK(host.call(formatSelectorFilterFile) == noErr && file.position() == 7);
	host.record.transparencyPlane = -1;
	CHECK(host.call(formatSelectorReadPrepare) == noErr && host.record.maxData == 0);
	CHECK(host.call(formatSelectorReadStart) == noErr && host.state != 0);
	CHECK(host.record.imageMode == plugInModeRGBColor && host.record.depth == 8);
	CHECK(host.record.planes == 4 && host.record.transparencyPlane == 3 && host.record.transparencyMatting == 0);
	CHECK(host.record.imageHRes == (72 << 16) && host.record.imageVRes == (72 << 16));
	if (coordinates32) CHECK(host.record.imageSize32.h == 2 && host.record.imageSize32.v == 2);
	else CHECK(host.record.imageSize.h == 2 && host.record.imageSize.v == 2);
	for (int row = 0; row < 2; ++row) {
		host.checkRow(row, 4, coordinates32);
		const auto* pixels = static_cast<const uint8_t*>(host.record.data);
		for (int x = 0; x < 2; ++x) {
			const size_t i = static_cast<size_t>(row * 2 + x) * 4;
			CHECK(pixels[x * 4] == rgba[i] && pixels[x * 4 + 1] == rgba[i + 1]);
			CHECK(pixels[x * 4 + 2] == rgba[i + 2] && pixels[x * 4 + 3] == (alpha ? rgba[i + 3] : 255));
		}
		CHECK(host.call(formatSelectorReadContinue) == noErr);
	}
	CHECK(host.record.data == nullptr);
	CHECK(host.call(formatSelectorReadFinish) == noErr && host.state == 0);
}

void writeImage(Entry entry, bool alpha, bool coordinates32) {
	File file(alpha ? L"write-alpha" : L"write-rgb");
	file.replace(std::vector<uint8_t>(4096, 0xcc));
	Host host(entry, file.handle, coordinates32);
	host.saveParameters(alpha, coordinates32);
	CHECK(host.call(formatSelectorOptionsPrepare) == noErr);
	CHECK(host.call(formatSelectorOptionsStart) == noErr && host.record.data == nullptr);
	CHECK(host.call(formatSelectorEstimatePrepare) == noErr);
	CHECK(host.call(formatSelectorEstimateStart) == noErr);
	CHECK(host.record.minDataBytes == 1188 && host.record.maxDataBytes == 1188);
	CHECK(host.record.minRsrcBytes == 0 && host.record.maxRsrcBytes == 0);
	CHECK(host.call(formatSelectorWritePrepare) == noErr);
	CHECK(host.call(formatSelectorWriteStart) == noErr && host.state != 0);
	CHECK(host.record.transparencyMatting == 0);
	for (int row = 0; row < 2; ++row) {
		host.checkRow(row, alpha ? 4 : 3, coordinates32);
		auto* pixels = static_cast<uint8_t*>(host.record.data);
		for (int x = 0; x < 2; ++x) {
			const size_t i = static_cast<size_t>(row * 2 + x) * 4;
			for (int c = 0; c < (alpha ? 4 : 3); ++c) pixels[x * 4 + c] = rgba[i + c];
		}
		CHECK(host.call(formatSelectorWriteContinue) == noErr);
	}
	CHECK(host.record.data == nullptr);
	if (coordinates32) CHECK(host.record.theRect32.right == 0 && host.record.theRect32.bottom == 0);
	else CHECK(host.record.theRect.right == 0 && host.record.theRect.bottom == 0);
	CHECK(host.call(formatSelectorWriteFinish) == noErr && host.state == 0);
	CHECK(file.contents() == fixture(alpha));
}

void badInput(Entry entry) {
	File file(L"bad-input"); Host host(entry, file.handle);
	file.replace({ 'B', 'L', 'P', '2' }); file.seek(2);
	CHECK(host.call(formatSelectorFilterFile) == noErr && file.position() == 2);
	host.record.transparencyPlane = -1;
	CHECK(host.call(formatSelectorReadStart) == errReportString);
	CHECK(!host.message().empty() && host.state == 0);
	file.replace({ 'N', 'O' }); file.seek(1);
	CHECK(host.call(formatSelectorFilterFile) == formatCannotRead && file.position() == 1);
	file.replace(fixture(true));
	host.record.transparencyPlane = 0;
	CHECK(host.call(formatSelectorReadStart) == errReportString);
	CHECK(host.message().find("transparency") != std::string::npos && host.state == 0);
	host.record.dataFork = reinterpret_cast<intptr_t>(INVALID_HANDLE_VALUE);
	CHECK(host.call(formatSelectorReadStart) == errReportString);
	CHECK(host.message().find("file size") != std::string::npos && host.state == 0);
	CHECK(host.call(formatSelectorFilterFile) == formatCannotRead);
}

void badOutput(Entry entry) {
	File file(L"bad-output"); Host host(entry, file.handle);
	host.saveParameters(false);
	host.record.depth = 16;
	CHECK(host.call(formatSelectorWriteStart) == errReportString && host.state == 0);
	CHECK(host.message().find("8-bit RGB") != std::string::npos);
	host.saveParameters(false); host.record.planes = 4;
	CHECK(host.call(formatSelectorEstimateStart) == errReportString && host.state == 0);
	host.saveParameters(false); host.record.imageSize32.h = 32767; host.record.imageSize32.v = 32767;
	CHECK(host.call(formatSelectorEstimateStart) == errReportString);
	CHECK(host.message().find("size-estimate") != std::string::npos);
	host.saveParameters(true);
	CHECK(host.call(formatSelectorWriteStart) == noErr && host.state != 0);
	host.record.dataFork = reinterpret_cast<intptr_t>(INVALID_HANDLE_VALUE);
	CHECK(host.call(formatSelectorWriteContinue) == noErr);
	CHECK(host.call(formatSelectorWriteContinue) == errReportString);
	CHECK(host.message().find("write") != std::string::npos && host.state == 0 && host.record.data == nullptr);
	CHECK(host.call(formatSelectorWriteFinish) == noErr && host.state == 0);
	CHECK(host.call(formatSelectorReadContinue) == errReportString);
	CHECK(host.message().find("state") != std::string::npos);
}

void cancelCleanup(Entry entry) {
	File file(L"cancel"); file.replace(fixture(true));
	Host host(entry, file.handle); host.record.transparencyPlane = -1;
	CHECK(host.call(formatSelectorReadStart) == noErr && host.state != 0);
	CHECK(host.call(formatSelectorReadFinish) == noErr && host.state == 0 && host.record.data == nullptr);
	host.saveParameters(true);
	CHECK(host.call(formatSelectorWriteStart) == noErr && host.state != 0);
	CHECK(host.call(formatSelectorWriteFinish) == noErr && host.state == 0 && host.record.data == nullptr);
	CHECK(file.contents() == fixture(true));
}
}

int main() {
	try {
		Module module;
		CHECK(FindResourceW(module.handle, L"JSON_PIPL", L"JSON") != nullptr);
		struct Test { const char* name; void (*run)(Entry); };
		const Test tests[] = {
			{"read RGBA 32-bit coordinates", [](Entry e) { readImage(e, true, true); }},
			{"read opaque RGB 16-bit coordinates", [](Entry e) { readImage(e, false, false); }},
			{"write RGBA 32-bit coordinates", [](Entry e) { writeImage(e, true, true); }},
			{"write RGB 16-bit coordinates", [](Entry e) { writeImage(e, false, false); }},
			{"invalid input and file handles", badInput},
			{"invalid output and file handles", badOutput},
			{"cancellation cleanup", cancelCleanup}
		};
		int failures = 0;
		for (const auto& test : tests) {
			try { test.run(module.entry); std::cout << "PASS " << test.name << '\n'; }
			catch (const std::exception& e) { ++failures; std::cerr << "FAIL " << test.name << ": " << e.what() << '\n'; }
		}
		return failures ? 1 : 0;
	} catch (const std::exception& e) {
		std::cerr << "FAIL test setup: " << e.what() << '\n';
		return 1;
	}
}
