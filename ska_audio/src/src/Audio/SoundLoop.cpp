#include "Audio/__internalConfig/LoggerConfig.h"
#include "SoundLoop.h"
#include <algorithm>
#include <array>
#include <unordered_map>
#include "SDLMixerLibrary.h"

namespace {
	// The tracks of the loops taken
	std::array<bool, ska::SDLMixerLibrary::LoopTracks>& Taken() {
		static auto taken = std::array<bool, ska::SDLMixerLibrary::LoopTracks>{};
		return taken;
	}

	// The loops decoded, kept (the mixer frees them when it closes)
	std::unordered_map<std::string, MIX_Audio*>& Loaded() {
		static auto loaded = std::unordered_map<std::string, MIX_Audio*>{};
		return loaded;
	}
}

ska::SoundLoop::SoundLoop(const std::string& soundName) : m_slot(SDLMixerLibrary::LoopTracks) {
	auto& taken = Taken();
	for (auto slot = std::size_t{ 0 }; slot < taken.size(); slot++) {
		if (!taken[slot]) {
			taken[slot] = true;
			m_slot = slot;
			break;
		}
	}
	if (m_slot == SDLMixerLibrary::LoopTracks) {
		SLOG(LogLevel::Warn) << "No track left for the loop " << soundName;
		return;
	}
	const auto found = Loaded().find(soundName);
	if (found != Loaded().end()) {
		m_audio = found->second;
		return;
	}
	m_audio = SDLMixerLibrary::get().loadSound(soundName);
	if (m_audio != nullptr) {
		Loaded().emplace(soundName, m_audio);
	}
}

ska::SoundLoop::~SoundLoop() {
	if (m_slot < SDLMixerLibrary::LoopTracks) {
		SDLMixerLibrary::get().stopLoop(m_slot);
		Taken()[m_slot] = false;
	}
}

void ska::SoundLoop::fade(const float gain, const unsigned int fadeMs) {
	m_target = std::clamp(gain, 0.F, 1.F);
	m_speed = fadeMs == 0 ? 1000.F : 1.F / static_cast<float>(fadeMs);
}

void ska::SoundLoop::refresh(const unsigned int ellapsedTime) {
	if (m_audio == nullptr || m_slot >= SDLMixerLibrary::LoopTracks || m_gain == m_target) {
		return;
	}
	const auto step = m_speed * static_cast<float>(ellapsedTime);
	m_gain = m_gain < m_target ? std::min(m_target, m_gain + step) : std::max(m_target, m_gain - step);
	const auto& mixer = SDLMixerLibrary::get();
	if (!m_playing && m_gain > 0.F) {
		m_playing = mixer.playLoop(m_slot, m_audio, m_gain) == 0;
		return;
	}
	if (m_playing && m_gain <= 0.F) {
		mixer.stopLoop(m_slot);
		m_playing = false;
		return;
	}
	mixer.setLoopGain(m_slot, m_gain);
}
