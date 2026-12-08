#pragma once
#include "Base/DynamicLibrary/DynamicLibrary.h"
#include "Base/IO/Assets.h"
#include <SDL3_ttf/SDL_ttf.h>
#include <gsl/pointers>

namespace ska {
		template<int Id>
		struct TTFIdNamedFunction {
			static constexpr auto id = Id;
			static std::string name;
		};

		// The SDL3_ttf functions used by the engine, loaded at run time (libSDL3_ttf)
		enum TTFCalls {
			TTF_INIT,
			TTF_QUIT,
			TTF_OPEN_FONT,
			TTF_CLOSE_FONT,
			TTF_RENDER_TEXT_BLENDED,
			TTF_SET_FONT_HINTING
		};

	#define SKA_TTF_LIB_CALLS_DEFINE(ENUM, FUNCTION) \
			SKA_LIB_CALLS_DEFINE(TTFIdNamedFunction, ENUM, FUNCTION)

		SKA_TTF_LIB_CALLS_DEFINE(TTF_INIT, bool());
		SKA_TTF_LIB_CALLS_DEFINE(TTF_QUIT, void());
		SKA_TTF_LIB_CALLS_DEFINE(TTF_OPEN_FONT, TTF_Font*(const char*, float));
		SKA_TTF_LIB_CALLS_DEFINE(TTF_CLOSE_FONT, void(TTF_Font*));
		SKA_TTF_LIB_CALLS_DEFINE(TTF_RENDER_TEXT_BLENDED, SDL_Surface*(TTF_Font *, const char *, size_t, SDL_Color));
		SKA_TTF_LIB_CALLS_DEFINE(TTF_SET_FONT_HINTING, void(TTF_Font*, TTF_HintingFlags));

		using SDLTFFDynLib = ska::DynamicLibrary <
			TTFIdNamedFunction<TTFCalls::TTF_INIT>,
			TTFIdNamedFunction<TTFCalls::TTF_QUIT>,
			TTFIdNamedFunction<TTFCalls::TTF_OPEN_FONT>,
			TTFIdNamedFunction<TTFCalls::TTF_CLOSE_FONT>,
			TTFIdNamedFunction<TTFCalls::TTF_RENDER_TEXT_BLENDED>,
			TTFIdNamedFunction<TTFCalls::TTF_SET_FONT_HINTING>
		>;

	class SDLTTFLibrary : public SDLTFFDynLib {
	public:
		// 0 on success
		int init() const {
			return call<TTFIdNamedFunction<TTF_INIT>>() ? 0 : -1;
		}

		void quit() const {
			call<TTFIdNamedFunction<TTF_QUIT>>();
		}

		gsl::owner<TTF_Font*> openFont(const std::string& file, int ptsize) const {
			return call<TTFIdNamedFunction<TTF_OPEN_FONT>>(Assets::resolve(file).c_str(), static_cast<float>(ptsize));
		}

		void closeFont(gsl::owner<TTF_Font*> font) const {
			call<TTFIdNamedFunction<TTF_CLOSE_FONT>>(std::move(font));
		}

		// The texts of the engine are UTF-8
		gsl::owner<SDL_Surface*> renderTextBlended(TTF_Font& font, const std::string& text, SDL_Color color) const {
			return call<TTFIdNamedFunction<TTF_RENDER_TEXT_BLENDED>>(&font, text.c_str(), text.size(), std::move(color));
		}

		// The glyphs drawn as their outlines are, not moved to the pixels
		void disableHinting(TTF_Font& font) const {
			call<TTFIdNamedFunction<TTF_SET_FONT_HINTING>>(&font, TTF_HINTING_NONE);
		}

		static const SDLTTFLibrary& get();

	private:
		SDLTTFLibrary() : SDLTFFDynLib("SDL3_ttf") {}
	};
}
