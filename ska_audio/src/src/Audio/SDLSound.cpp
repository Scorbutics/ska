#include "Audio/__internalConfig/LoggerConfig.h"
#include "SDLSound.h"
#include "SDLMixerLibrary.h"
#include <string>
#include <unordered_map>

namespace {
	// The sounds loaded, kept : a screen made again and again (a battle) asks the same ones, their reading and decoding
	// held the frame for a tenth of a second on a phone (the mixer frees them when it closes)
	std::unordered_map<std::string, MIX_Audio*>& Loaded() {
		static auto loaded = std::unordered_map<std::string, MIX_Audio*>{};
		return loaded;
	}
}

ska::SDLSound::SDLSound(const std::string& soundName) : m_instance(nullptr) {
	const auto found = Loaded().find(soundName);
	if (found != Loaded().end()) {
		m_instance = found->second;
		return;
	}
	m_instance = SDLMixerLibrary::get().loadSound(soundName);
	if (m_instance != nullptr) {
		Loaded().emplace(soundName, m_instance);
	}
}

ska::SDLSound::~SDLSound() = default;

void ska::SDLSound::play(float gain) const {
	SDLMixerLibrary::get().playSound(m_instance, gain);
}
