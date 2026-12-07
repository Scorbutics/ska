#include "Audio/__internalConfig/LoggerConfig.h"
#include "SoundRenderer.h"
#include "Music.h"

ska::Music::Music(const std::string& musicName) {
	if (!musicName.empty()) {
		loadFromKey(musicName);
	}
}

void ska::Music::setVolume(float vol) const{
	m_value->setVolume(vol);
}

void ska::Music::play(SoundRenderer& sndMgr) const{
	sndMgr.play(*this);
	if (m_value != nullptr && static_cast<int>(m_value->m_volume) != -1) {
		sndMgr.setMusicVolume(m_value->m_volume);
	}
}

MIX_Audio* ska::Music::audio() const {
	return m_value == nullptr ? nullptr : m_value->m_instance;
}

