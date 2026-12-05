#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include "Assets.h"

namespace {
	std::unique_ptr<ska::Assets::Reader>& Current() {
		static auto reader = std::unique_ptr<ska::Assets::Reader>{ std::make_unique<ska::Assets::Folder>() };
		return reader;
	}
}

void ska::Assets::use(std::unique_ptr<Reader> reader) {
	Current() = reader != nullptr ? std::move(reader) : std::make_unique<Folder>();
}

std::optional<std::string> ska::Assets::read(const std::string& path) {
	return Current()->read(path);
}

bool ska::Assets::exists(const std::string& path) {
	return Current()->exists(path);
}

std::vector<std::string> ska::Assets::list(const std::string& directory) {
	return Current()->list(directory);
}

std::istringstream ska::Assets::stream(const std::string& path) {
	auto content = read(path);
	auto in = std::istringstream{ content ? std::move(*content) : std::string{} };
	if (!content) {
		in.setstate(std::ios::failbit);
	}
	return in;
}

std::optional<std::string> ska::Assets::Folder::read(const std::string& path) const {
	// (A folder opens as a file on some systems : not a file)
	auto error = std::error_code{};
	if (std::filesystem::is_directory(path, error)) {
		return std::nullopt;
	}
	auto file = std::ifstream{ path, std::ios::binary };
	if (!file) {
		return std::nullopt;
	}
	return std::string{ std::istreambuf_iterator<char>{ file }, std::istreambuf_iterator<char>{} };
}

bool ska::Assets::Folder::exists(const std::string& path) const {
	auto error = std::error_code{};
	return std::filesystem::is_regular_file(path, error);
}

std::vector<std::string> ska::Assets::Folder::list(const std::string& directory) const {
	auto names = std::vector<std::string>{};
	auto error = std::error_code{};
	for (auto it = std::filesystem::directory_iterator{ directory, error }; !error && it != std::filesystem::directory_iterator{}; it.increment(error)) {
		names.push_back(it->path().filename().string());
	}
	std::sort(names.begin(), names.end());
	return names;
}
