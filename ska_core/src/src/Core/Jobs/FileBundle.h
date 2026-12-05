#pragma once
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include "Base/IO/Assets.h"

// Files as one block of bytes (header only, standard C++ ; read through ska::Assets, skabase) : the messages of a web worker (Core/Jobs/Worker.h) that is given
// files or writes some.
namespace ska {
	namespace jobs {
		// Their paths (relative, "/" between the folders) and their bytes
		using FileBundle = std::vector<std::pair<std::string, std::vector<std::uint8_t>>>;

		namespace bundle {
	inline void Put32(std::vector<std::uint8_t>& out, std::uint32_t value) {
		for (auto k = 0; k < 4; k++) {
			out.push_back(static_cast<std::uint8_t>(value >> (8 * k)));
		}
	}

	inline std::uint32_t Get32(const std::uint8_t* data, std::size_t size, std::size_t& at) {
		if (at + 4 > size) {
			throw std::runtime_error{ "file bundle : cut short" };
		}
		auto value = std::uint32_t{ 0 };
		for (auto k = 0; k < 4; k++) {
			value |= static_cast<std::uint32_t>(data[at + static_cast<std::size_t>(k)]) << (8 * k);
		}
		at += 4;
		return value;
	}
}

// Throws std::runtime_error on bytes that are not a bundle (UnpackBundle). ReadBundle : the files under a folder
// (recursively ; their paths from it) ; WriteBundle : written under a folder (the folders made, the files there replaced)
inline std::vector<std::uint8_t> PackBundle(const FileBundle& files) {
	auto out = std::vector<std::uint8_t>{};
	bundle::Put32(out, static_cast<std::uint32_t>(files.size()));
	for (const auto& [path, bytes] : files) {
		bundle::Put32(out, static_cast<std::uint32_t>(path.size()));
		out.insert(out.end(), path.begin(), path.end());
		bundle::Put32(out, static_cast<std::uint32_t>(bytes.size()));
		out.insert(out.end(), bytes.begin(), bytes.end());
	}
	return out;
}

inline FileBundle UnpackBundle(const std::uint8_t* data, std::size_t size) {
	auto at = std::size_t{ 0 };
	const auto count = bundle::Get32(data, size, at);
	auto files = FileBundle{};
	for (auto i = 0u; i < count; i++) {
		const auto pathSize = bundle::Get32(data, size, at);
		if (at + pathSize > size) {
			throw std::runtime_error{ "file bundle : cut short" };
		}
		auto path = std::string(reinterpret_cast<const char*>(data + at), pathSize);
		at += pathSize;
		const auto bytesSize = bundle::Get32(data, size, at);
		if (at + bytesSize > size) {
			throw std::runtime_error{ "file bundle : cut short" };
		}
		files.emplace_back(std::move(path), std::vector<std::uint8_t>(data + at, data + at + bytesSize));
		at += bytesSize;
	}
	return files;
}

inline FileBundle ReadBundle(const std::string& folder) {
	auto files = FileBundle{};
	if (!std::filesystem::exists(folder)) {
		return files;
	}
	for (const auto& entry : std::filesystem::recursive_directory_iterator{ folder }) {
		if (!entry.is_regular_file()) {
			continue;
		}
		const auto file = ska::Assets::read(entry.path().string()).value_or(std::string{});
		files.emplace_back(std::filesystem::relative(entry.path(), folder).generic_string(), std::vector<std::uint8_t>(file.begin(), file.end()));
	}
	return files;
}

inline void WriteBundle(const FileBundle& files, const std::string& folder) {
	for (const auto& [path, bytes] : files) {
		const auto file = std::filesystem::path{ folder } / path;
		std::filesystem::create_directories(file.parent_path());
		auto out = std::ofstream{ file, std::ios::binary | std::ios::trunc };
		if (!out) {
			throw std::runtime_error{ "file bundle : cannot write " + file.string() };
		}
		out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
	}
}
	}
}
