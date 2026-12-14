#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include "Assets.h"

namespace {
	std::unique_ptr<ska::Assets::Reader>& Current() {
		static auto reader = std::unique_ptr<ska::Assets::Reader>{ std::make_unique<ska::Assets::Folder>() };
		return reader;
	}

	std::vector<ska::Assets::Layer>& Layers() {
		static auto layers = std::vector<ska::Assets::Layer>{};
		return layers;
	}

	ska::Assets::Filter& Filtered() {
		static auto filter = ska::Assets::Filter{};
		return filter;
	}

	std::optional<std::string> Filtering(const std::string& path, std::optional<std::string> content) {
		if (content && Filtered()) {
			Filtered()(path, *content);
		}
		return content;
	}

	std::vector<std::string>& Merged() {
		static auto merged = std::vector<std::string>{};
		return merged;
	}

	// The folder of the game when the packs were laid, "/" at its end : an absolute path in it is a file of the game, in the packs
	// too (the scripts imported "wd:" are named by their absolute path)
	std::optional<std::string>& Root() {
		static auto root = std::optional<std::string>{};
		return root;
	}

	// "/game/Data/a.ini" (the game in /game) : "Data/a.ini" ; "/game/src/../Data/a.ini" too
	std::string Local(const std::string& given) {
		const auto& root = Root();
		const auto path = given.find("..") != std::string::npos && !given.empty() && given[0] == '/'
			? std::filesystem::path{ given }.lexically_normal().generic_string() : given;
		if (root && path.size() > root->size() && path.compare(0, root->size(), *root) == 0) {
			return path.substr(root->size());
		}
		return path;
	}

	// (An absolute path out of the game is the file itself, in no pack)
	bool Absolute(const std::string& given) {
		const auto path = Local(given);
		return !path.empty() && (path[0] == '/' || path[0] == '\\' || (path.size() > 1 && path[1] == ':'));
	}

	// "./Data/a.ini", "Data/a.ini/" : "Data/a.ini"
	std::string Relative(const std::string& given) {
		const auto path = Local(given);
		auto start = std::size_t{ 0 };
		while (path.compare(start, 2, "./") == 0) {
			start += 2;
		}
		auto end = path.size();
		while (end > start + 1 && (path[end - 1] == '/' || path[end - 1] == '\\')) {
			end--;
		}
		return path.substr(start, end - start);
	}

	// The path in a pack : "./Data/a.ini" in "packs/kanto" is "packs/kanto/Data/a.ini"
	std::string InPack(const std::string& root, const std::string& path) {
		return root + "/" + Relative(path);
	}

	// The layer answers for this path (its folders "only", when it has some)
	bool Serves(const ska::Assets::Layer& layer, const std::string& path) {
		if (layer.only.empty()) {
			return true;
		}
		const auto relative = Relative(path);
		for (const auto& folder : layer.only) {
			if (relative == folder || (relative.size() > folder.size() && relative.compare(0, folder.size(), folder) == 0 && relative[folder.size()] == '/')) {
				return true;
			}
		}
		return false;
	}

	bool IsMerged(const std::string& path) {
		const auto& merged = Merged();
		return !Absolute(path) && std::find(merged.begin(), merged.end(), Relative(path)) != merged.end();
	}

	// The first layer read for a merged path (-1 : the base) : the top one that replaces it and has it ("has" : a file there, or a folder)
	template <class Has>
	int FirstLayer(const std::string& path, Has has) {
		const auto& layers = Layers();
		for (auto k = static_cast<int>(layers.size()) - 1; k >= 0; k--) {
			if (layers[k].replaces && Serves(layers[k], path) && has(InPack(layers[k].root, path))) {
				return k;
			}
		}
		return -1;
	}
}

void ska::Assets::use(std::unique_ptr<Reader> reader) {
	Current() = reader != nullptr ? std::move(reader) : std::make_unique<Folder>();
}

void ska::Assets::layer(std::vector<Layer> layers) {
	for (auto& layer : layers) {
		while (layer.root.size() > 1 && (layer.root.back() == '/' || layer.root.back() == '\\')) {
			layer.root.pop_back();
		}
		for (auto& folder : layer.only) {
			folder = Relative(folder);
		}
	}
	Layers() = std::move(layers);
	auto error = std::error_code{};
	auto root = std::filesystem::current_path(error).generic_string();
	if (error || root.empty()) {
		Root().reset();
		return;
	}
	if (root.back() != '/') {
		root += '/';
	}
	Root() = root;
}

const std::vector<ska::Assets::Layer>& ska::Assets::layers() {
	return Layers();
}

void ska::Assets::filter(Filter filter) {
	Filtered() = std::move(filter);
}

void ska::Assets::merge(std::vector<std::string> paths) {
	for (auto& path : paths) {
		path = Relative(path);
	}
	Merged() = std::move(paths);
}

std::string ska::Assets::resolve(const std::string& path) {
	const auto& layers = Layers();
	if (layers.empty() || Absolute(path)) {
		return path;
	}
	for (auto layer = layers.rbegin(); layer != layers.rend(); ++layer) {
		if (!Serves(*layer, path)) {
			continue;
		}
		auto packed = InPack(layer->root, path);
		if (Current()->exists(packed)) {
			return packed;
		}
	}
	return path;
}

std::vector<std::string> ska::Assets::readAll(const std::string& path) {
	auto versions = std::vector<std::string>{};
	const auto& reader = *Current();
	const auto first = IsMerged(path) ? FirstLayer(path, [&reader](const std::string& p) { return reader.exists(p); }) : -1;
	if (first < 0) {
		if (auto content = Filtering(path, reader.read(path))) {
			versions.push_back(std::move(*content));
		}
	}
	if (!Absolute(path)) {
		const auto& layers = Layers();
		for (auto k = std::max(first, 0); k < static_cast<int>(layers.size()); k++) {
			if (!Serves(layers[k], path)) {
				continue;
			}
			if (auto content = Filtering(path, reader.read(InPack(layers[k].root, path)))) {
				versions.push_back(std::move(*content));
			}
		}
	}
	return versions;
}

std::optional<std::string> ska::Assets::read(const std::string& path) {
	if (!IsMerged(path)) {
		return Filtering(path, Current()->read(resolve(path)));
	}
	const auto versions = readAll(path);
	if (versions.empty()) {
		return std::nullopt;
	}
	auto joined = std::string{};
	for (const auto& version : versions) {
		if (!joined.empty() && joined.back() != '\n') {
			joined += '\n';
		}
		joined += version;
	}
	return joined;
}

bool ska::Assets::exists(const std::string& path) {
	return Current()->exists(resolve(path));
}

std::vector<std::string> ska::Assets::list(const std::string& directory) {
	const auto& layers = Layers();
	if (layers.empty() || Absolute(directory)) {
		return Current()->list(directory);
	}
	const auto& reader = *Current();
	const auto first = IsMerged(directory) ? FirstLayer(directory, [&reader](const std::string& p) { return !reader.list(p).empty(); }) : -1;
	auto names = first < 0 ? reader.list(directory) : std::vector<std::string>{};
	for (auto k = std::max(first, 0); k < static_cast<int>(layers.size()); k++) {
		if (!Serves(layers[k], directory)) {
			continue;
		}
		const auto packed = reader.list(InPack(layers[k].root, directory));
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
