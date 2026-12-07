#include "Audio/__internalConfig/LoggerConfig.h"
#include <algorithm>
#include "Music.h"
#include "SoundRenderer.h"
#include "Logging/Logger.h"
#include "Core/SDLLibrary.h"
#include "SDLMixerLibrary.h"

namespace {
	// The music under a jingle, how fast it is lowered and raised again (ms)
	constexpr auto Ducked = 0.15F;
	constexpr auto DuckMs = 150.F;
	constexpr auto UnduckMs = 900.F;

	float Speed(unsigned int fadeMs) {
		return fadeMs == 0 ? 1000000.F : 1.F / static_cast<float>(fadeMs);
	}

	float Towards(float value, float target, float step) {
		return value < target ? std::min(target, value + step) : std::max(target, value - step);
	}
}

ska::SoundRenderer::SoundRenderer(ska::GameEventDispatcher& ged) :
	ska::SubObserver<SoundEvent>(std::bind(&SoundRenderer::handleSoundEvent, this, std::placeholders::_1), ged),
	ska::SubObserver<WorldEvent>(std::bind(&SoundRenderer::handleWorldEvent, this, std::placeholders::_1), ged) {
}

void ska::SoundRenderer::start(const Music& music, unsigned int fadeMs, long long startMs) {
	const auto& mixer = SDLMixerLibrary::get();
	auto* audio = music.audio();
	auto& current = m_decks[m_current];
	// Already played (ex : the next map has the same music) : it goes on
	if (audio != nullptr && current.playing && current.target > 0.F && current.music.audio() == audio) {
		return;
	}
	if (current.playing) {
		current.target = 0.F;
		current.speed = Speed(fadeMs);
	}
	if (audio == nullptr) {
		return;
	}
	m_current = 1 - m_current;
	auto& next = m_decks[m_current];
	if (next.playing) {
		mixer.stopMusic(m_current);
	}
	if (mixer.playMusic(m_current, audio, -1, startMs) != 0) {
		SLOG(LogLevel::Error) << "SoundManager error : " << ska::SDLLibrary::get().getError();
		next.playing = false;
		next.music = Music{ std::string{} };
		return;
	}
	next.music = music;
	next.playing = true;
	next.gain = fadeMs == 0 ? 1.F : 0.F;
	next.target = 1.F;
	next.speed = Speed(fadeMs);
	apply(m_current);
	SLOG(LogLevel::Info) << "Music played" << (startMs > 0 ? " from " + std::to_string(startMs) + " ms" : std::string{});
}

void ska::SoundRenderer::apply(std::size_t deck) const {
	SDLMixerLibrary::get().setMusicTrackGain(deck, m_decks[deck].gain * m_duck);
}

void ska::SoundRenderer::play(const Music& music, unsigned int fadeMs) {
	start(music, fadeMs, 0);
}

void ska::SoundRenderer::push(const Music& music, unsigned int fadeMs) {
	const auto& current = m_decks[m_current];
	const auto playing = current.playing && current.target > 0.F;
	m_held.push_back(Held{ playing ? current.music : Music{ std::string{} }, playing ? SDLMixerLibrary::get().musicPosition(m_current) : 0 });
	start(music, fadeMs, 0);
}

void ska::SoundRenderer::pop(unsigned int fadeMs) {
	if (m_held.empty()) {
		return;
	}
	const auto held = m_held.back();
	m_held.pop_back();
	start(held.music, fadeMs, held.positionMs);
}

void ska::SoundRenderer::jingle(const Music& music) {
	auto* audio = music.audio();
	const auto& mixer = SDLMixerLibrary::get();
	if (audio == nullptr || mixer.playMusic(SDLMixerLibrary::JingleTrack, audio, 0) != 0) {
		return;
	}
	mixer.setMusicTrackGain(SDLMixerLibrary::JingleTrack, 1.F);
	m_jingle = music;
	m_jinglePlaying = true;
	m_duckTarget = Ducked;
	m_duckSpeed = 1.F / DuckMs;
	SLOG(LogLevel::Info) << "Jingle played";
}

void ska::SoundRenderer::refresh(unsigned int ellapsedTime) {
	const auto& mixer = SDLMixerLibrary::get();
	const auto time = static_cast<float>(ellapsedTime);
	if (m_jinglePlaying && !mixer.musicPlaying(SDLMixerLibrary::JingleTrack)) {
		m_jinglePlaying = false;
		m_jingle = Music{ std::string{} };
		m_duckTarget = 1.F;
		m_duckSpeed = 1.F / UnduckMs;
	}
	const auto duck = Towards(m_duck, m_duckTarget, m_duckSpeed * time);
	const auto ducked = duck != m_duck;
	m_duck = duck;
	for (auto index = std::size_t{ 0 }; index < m_decks.size(); index++) {
		auto& deck = m_decks[index];
		if (!deck.playing) {
			continue;
		}
		const auto gain = Towards(deck.gain, deck.target, deck.speed * time);
		if (gain == deck.gain && !ducked) {
			continue;
		}
		deck.gain = gain;
		if (deck.target <= 0.F && deck.gain <= 0.F) {
			mixer.stopMusic(index);
			deck.playing = false;
			deck.music = Music{ std::string{} };
			continue;
		}
		apply(index);
	}
}

void ska::SoundRenderer::setMasterVolume(float volPcts) const {
	SDLMixerLibrary::get().setMasterVolume(volPcts / 100.F);
}

void ska::SoundRenderer::setMusicVolume(float volPcts) const {
	SDLMixerLibrary::get().setMusicVolume(volPcts / 100.F);
}

void ska::SoundRenderer::setSoundVolume(float volPcts) const {
	SDLMixerLibrary::get().setSoundVolume(volPcts / 100.F);
}

bool ska::SoundRenderer::handleSoundEvent(SoundEvent& se) {
	auto* music = se.getMusic();
	switch (se.getEventType()) {
	case SoundEventType::PLAY_MUSIC:
		if (music != nullptr) {
			music->play(*this);
		}
		break;
	case SoundEventType::PUSH_MUSIC:
		if (music != nullptr) {
			push(*music);
		}
		break;
	case SoundEventType::POP_MUSIC:
		pop();
		break;
	case SoundEventType::PLAY_JINGLE:
		if (music != nullptr) {
			jingle(*music);
		}
		break;
	case SoundEventType::STOP_MUSIC:
		play(Music{ std::string{} });
		break;
	default:
		break;
	}
	return false;
}

bool ska::SoundRenderer::handleWorldEvent(WorldEvent& we) {
	auto music = we.bgm;
	if (music != nullptr && (we.type == WorldEventType::WORLD_CREATE ||
		we.type == WorldEventType::WORLD_CHANGE)) {
		music->play(*this);
	}
	return false;
}
