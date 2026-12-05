#include <algorithm>
#include <cstdlib>
#include "Core/__internalConfig/LoggerConfig.h"
#include "SDLAssets.h"
#include "SDLLibrary.h"

std::optional<std::string> ska::SDLAssets::read(const std::string& path) const {
	const auto& sdl = SDLLibrary::get();
	auto size = std::size_t{ 0 };
	auto* data = sdl.loadFile(path.c_str(), &size);
	if (data == nullptr) {
		return std::nullopt;
	}
	auto content = std::string{ static_cast<const char*>(data), size };
	sdl.freeMemory(data);
	return content;
}

bool ska::SDLAssets::exists(const std::string& path) const {
	auto info = SDL_PathInfo{};
	return SDLLibrary::get().pathInfo(path.c_str(), info) && info.type == SDL_PATHTYPE_FILE;
}

std::vector<std::string> ska::SDLAssets::list(const std::string& directory) const {
	auto names = std::vector<std::string>{};
	SDLLibrary::get().enumerateDirectory(directory.c_str(), [](void* data, const char*, const char* name) {
		static_cast<std::vector<std::string>*>(data)->emplace_back(name);
		return SDL_ENUM_CONTINUE;
	}, &names);
	std::sort(names.begin(), names.end());
	return names;
}

void ska::UseSDLAssets() {
	const auto* asked = std::getenv("SKA_ASSETS");
#if defined(__ANDROID__)
	const auto sdl = true;
#else
	const auto sdl = asked != nullptr && std::string{ asked } == "sdl";
#endif
	if (sdl) {
		Assets::use(std::make_unique<SDLAssets>());
		SLOG_STATIC(LogLevel::Info, SDLAssets) << "Files : read through SDL";
	}
}
