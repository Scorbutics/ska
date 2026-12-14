#pragma once
#include <functional>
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

		// A pack : a folder laid over the files. One that replaces cuts the merged files and folders it has (merge) : those below it
		// are not read (a pack played alone, whatever is under it)
		struct Layer {
			std::string root;
			bool replaces = false;
			// The folders it answers for ("Data/Monsters", "Sprites/Charsets"... : what is under them) ; empty : all its files. A pack
			// that is there for some of its files only (its creatures, not its places)
			std::vector<std::string> only;
		};

		// The packs : folders laid over the files, the last one on top. A relative path is read from the first of them, from the
		// top, that has it, else as given ; a folder lists what all of them hold. Before the threads that read start (at the start of
		// the game) ; empty : none
		static void layer(std::vector<Layer> layers);
		static const std::vector<Layer>& layers();
		// The files and folders the packs add to rather than replace (relative paths, as read) : a file read is each of its
		// versions joined (a line between them), the base first, from the top pack that replaces it and has it ; a folder lists
		// the names of those versions only
		static void merge(std::vector<std::string> paths);
		// The path a file is read from : its pack's (<root>/<path>) when one has it, else as given. For what SDL opens itself from a
		// path (the images, the sounds, the fonts)
		static std::string resolve(const std::string& path);
		// Each version of a file, from the bottom (as given) to the top pack (from the top pack that replaces it, when it is merged)
		static std::vector<std::string> readAll(const std::string& path);

		// What is read, changed on the way (ex : the words of the packs filled into the texts), by path ; nullptr : as it is. Before the
		// threads that read start
		using Filter = std::function<void(const std::string& path, std::string& content)>;
		static void filter(Filter filter);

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
