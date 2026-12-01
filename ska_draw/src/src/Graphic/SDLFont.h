#pragma once
#include <string>
#include <vector>

extern "C" {
	typedef struct TTF_Font TTF_Font;
    
}

namespace ska {
	/**
	 * \brief SDL specific, a RAII wrapper of a TTF_Font instance
	 */
	class SDLFont {
	public:
		SDLFont();

		SDLFont(SDLFont&) = delete;
		SDLFont(SDLFont&&) = default;
		SDLFont& operator=(const SDLFont&) = delete;
		SDLFont& operator=(SDLFont&&) = default;

		explicit SDLFont(unsigned int fontSize);
		~SDLFont();

		TTF_Font* getInstance();

		static std::string DEFAULT_FONT_FILE;
		// Other families of fonts (files) : the size of a font of the family n (1 : the first one) is n * FAMILY + its size
		static constexpr unsigned int FAMILY = 1000;
		static std::vector<std::string> FAMILIES;

	private:
		void open(const std::string& fontFile, unsigned int fontSize);
		TTF_Font* m_fontC;

	};
}
