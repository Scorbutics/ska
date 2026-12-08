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

	std::vector<std::string>& Roots() {
		static auto roots = std::vector<std::string>{};
		return roots;
	}

	// (An absolute path is the file itself, in no pack)
	bool Absolute(const std::string& path) {
		return !path.empty() && (path[0] == '/' || path[0] == '\\' || (path.size() > 1 && path[1] == ':'));
	}

	// The path in a pack : "./Data/a.ini" in "packs/kanto" is "packs/kanto/Data/a.ini"
	std::string InPack(const std::string& root, const std::string& path) {
		auto start = std::size_t{ 0 };
		while (path.compare(start, 2, "./") == 0) {
			start += 2;
		}
		return root + "/" + path.substr(start);
	}
}

void ska::Assets::use(std::unique_ptr<Reader> reader) {
	Current() = reader != nullptr ? std::move(reader) : std::make_unique<Folder>();
}

void ska::Assets::layer(std::vector<std::string> roots) {
	for (auto& root : roots) {
		while (root.size() > 1 && (root.back() == '/' || root.back() == '\\')) {
			root.pop_back();
		}
	}
	Roots() = std::move(roots);
}

const std::vector<std::string>& ska::Assets::layers() {
	return Roots();
}

std::string ska::Assets::resolve(const std::string& path) {
	const auto& roots = Roots();
	if (roots.empty() || Absolute(path)) {
		return path;
	}
	for (auto root = roots.rbegin(); root != roots.rend(); ++root) {
		auto packed = InPack(*root, path);
		if (Current()->exists(packed)) {
			return packed;
		}
	}
	return path;
}

std::vector<std::string> ska::Assets::readAll(const std::string& path) {
	auto versions = std::vector<std::string>{};
	if (auto content = Current()->read(path)) {
		versions.push_back(std::move(*content));
	}
	if (!Absolute(path)) {
		for (const auto& root : Roots()) {
			if (auto content = Current()->read(InPack(root, path))) {
				versions.push_back(std::move(*content));
			}
		}
	}
	return versions;
}

std::optional<std::string> ska::Assets::read(const std::string& path) {
	return Current()->read(resolve(path));
}

bool ska::Assets::exists(const std::string& path) {
	return Current()->exists(resolve(path));
}

std::vector<std::string> ska::Assets::list(const std::string& directory) {
	auto names = Current()->list(directory);
	if (Roots().empty() || Absolute(directory)) {
		return names;
	}
	for (const auto& root : Roots()) {
		const auto packed = Current()->list(InPack(root, directory));
		names.insert(names.end(), packed.begin(), packed.end());
	}
	std::sort(names.begin(), names.end());
	names.erase(std::unique(names.begin(), names.end()), names.end());
	return names;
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
