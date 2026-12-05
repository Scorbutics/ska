#pragma once
#include "Base/IO/Assets.h"

namespace ska {
	/**
	 * \brief The files read through SDL (Base/IO/Assets.h) : on Android, a relative path is found in the storage of the app, else in
	 * its package (its "assets" : SDL_IOFromFile, SDL_GetPathInfo, SDL_EnumerateDirectory) ; elsewhere the files as the folder reads
	 * them. Used on Android, and with SKA_ASSETS=sdl (to try it on a desktop) : UseSDLAssets, at the start of the game.
	 */
	class SDLAssets : public Assets::Reader {
	public:
		std::optional<std::string> read(const std::string& path) const override;
		bool exists(const std::string& path) const override;
		std::vector<std::string> list(const std::string& directory) const override;
	};

	// The files through SDL when the platform needs it (Android) or SKA_ASSETS=sdl asks for it
	void UseSDLAssets();
}
