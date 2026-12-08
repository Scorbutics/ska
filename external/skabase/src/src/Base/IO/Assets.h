#pragma once
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace ska {
	/**
	 * \brief The files read by the engine and the games (their data, the scripts, the saves, the worlds), from where the platform keeps
	 * them : a folder by default (the paths as given : relative ones from the working directory), else what a Reader says (an Android
	 * app : its package, SDL, Core/SDLAssets.h). Every read goes through it, never a std::ifstream (tests/assets_seam.py) ; the
	 * writes stay std::filesystem / std::ofstream (the saves, the worlds : the storage of the app, a folder anyway).
	 */
	class Assets {
	public:
		class Reader {
		public:
			virtual ~Reader() = default;
			// The whole file (bytes), nothing when it cannot be read
			virtual std::optional<std::string> read(const std::string& path) const = 0;
			// A file there (not a folder)
			virtual bool exists(const std::string& path) const = 0;
			// The names of the files and folders in a folder (sorted ; nothing when there is no such folder)
			virtual std::vector<std::string> list(const std::string& directory) const = 0;
		};

		// Reads from now on with "reader" (nullptr : the folder again). Before the threads that read start (at the start of the game)
		static void use(std::unique_ptr<Reader> reader);

		// The packs : folders laid over the files, the last one on top. A relative path is read from the first of them, from the
		// top, that has it, else as given ; a folder lists what all of them hold. Before the threads that read start (at the start of
		// the game) ; empty : none
		static void layer(std::vector<std::string> roots);
		static const std::vector<std::string>& layers();
		// The path a file is read from : its pack's (<root>/<path>) when one has it, else as given. For what SDL opens itself from a
		// path (the images, the sounds, the fonts)
		static std::string resolve(const std::string& path);
		// Each version of a file, from the bottom (as given) to the top pack : the lists the packs add to (one version where none has it)
		static std::vector<std::string> readAll(const std::string& path);

		static std::optional<std::string> read(const std::string& path);
		static bool exists(const std::string& path);
		static std::vector<std::string> list(const std::string& directory);
		// A stream over the whole file, as std::ifstream{ path } : failed (!stream) when it cannot be read
		static std::istringstream stream(const std::string& path);

		// The folder : the paths as given, std::filesystem
		class Folder : public Reader {
		public:
			std::optional<std::string> read(const std::string& path) const override;
			bool exists(const std::string& path) const override;
			std::vector<std::string> list(const std::string& directory) const override;
		};
	};
}
