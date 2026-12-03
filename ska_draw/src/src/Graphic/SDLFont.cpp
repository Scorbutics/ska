#include <SDL3_ttf/SDL_ttf.h>

#include "Graphic/__internalConfig/LoggerConfig.h"
#include "SDLFont.h"
#include "Core/SDLLibrary.h"
#include "Core/Exceptions/FileException.h"
#include "Core/Exceptions/ExceptionTrigger.h"
#include "Graphic/SDLTTFLibrary.h"

std::string ska::SDLFont::DEFAULT_FONT_FILE = "resources/Fonts/FiraSans-Medium.ttf";
std::vector<std::string> ska::SDLFont::FAMILIES;

ska::SDLFont::SDLFont() {
	m_fontC = nullptr;
	open(DEFAULT_FONT_FILE, 12);
}

ska::SDLFont::SDLFont(unsigned int fontSize) {
	m_fontC = nullptr;
	const auto family = fontSize / FAMILY;
	open(family == 0 || family > FAMILIES.size() ? DEFAULT_FONT_FILE : FAMILIES[family - 1], fontSize % FAMILY);
}

void ska::SDLFont::open(const std::string& fontFile, unsigned int fontSize) {
	SDLTTFLibrary::get().closeFont(m_fontC);
	m_fontC = SDLTTFLibrary::get().openFont(fontFile.c_str(), fontSize);
	if (m_fontC == nullptr) {
		ExceptionTrigger<ska::FileException>("Erreur lors de l'ouverture de la police : " + std::string(SDLLibrary::get().getError()));
	}
#ifdef __EMSCRIPTEN__
	// The web : without hinting (the interpreter of the font was most of the time of a text first drawn, ex : the screen of
	// a clash on a phone ; drawn smooth, a letter hardly differs)
	SDLTTFLibrary::get().disableHinting(*m_fontC);
#endif
}

TTF_Font* ska::SDLFont::getInstance() {
	return m_fontC;
}

ska::SDLFont::~SDLFont() {
	SDLTTFLibrary::get().closeFont(m_fontC);
}
