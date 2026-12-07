#pragma once
#include <array>
#include <vector>
#include "Base/Patterns/Observer.h"
#include "Core/Data/Events/WorldEvent.h"
#include "Core/Data/Events/SoundEvent.h"
#include "Core/Data/Events/EventDispatcher.h"
#include "Core/Data/Events/GameEventDispatcher.h"
#include "Base/Patterns/SubObserver.h"
#include "Music.h"

namespace ska {

	// The music and its changes : a music faded into the one played (two tracks of the music, SDLMixerLibrary), a music
	// over another one (a battle, a clash over it) and back to the one under it where it was, a jingle (once, on its
	// own track, the music lowered meanwhile). The fades go on at each logic step (refresh : the SoundModule)
	class SoundRenderer :
		public SubObserver<SoundEvent>,
		public SubObserver<WorldEvent> {
	public:
		// The fade between two musics (ms)
		static constexpr unsigned int FadeMs = 700;

		explicit SoundRenderer(GameEventDispatcher& em);
		// The music now, faded into the one played ; already played : it goes on. No audio : the music fades out
		void play(const Music& music, unsigned int fadeMs = FadeMs);
		// A music over the one played ; pop : back to the one under it, where it was
		void push(const Music& music, unsigned int fadeMs = FadeMs);
		void pop(unsigned int fadeMs = FadeMs);
		// A short music once, the music lowered meanwhile and raised again after it
		void jingle(const Music& music);
		// The fades, by the time gone (ms)
		void refresh(unsigned int ellapsedTime);
		// The volumes (percents) : of everything, of the music, of the sounds. They stay for what is played next
		void setMasterVolume(float volPcts) const;
		void setMusicVolume(float volPcts) const;
		void setSoundVolume(float volPcts) const;
		bool handleSoundEvent(SoundEvent& se);
		bool handleWorldEvent(WorldEvent& we);
		virtual ~SoundRenderer() = default;

	private:
		// A track of the music : its music, its gain going to "target" at "speed" (per ms)
		struct Deck {
			Music music{ std::string{} };
			float gain = 0.F;
			float target = 0.F;
			float speed = 1.F;
			bool playing = false;
		};
		// A music under the one played, and where it was
		struct Held {
			Music music;
			long long positionMs;
		};

		void start(const Music& music, unsigned int fadeMs, long long startMs);
		void apply(std::size_t deck) const;

		std::array<Deck, 2> m_decks;
		std::size_t m_current = 0;
		std::vector<Held> m_held;
		Music m_jingle{ std::string{} };
		bool m_jinglePlaying = false;
		// The music lowered under a jingle (1 : as it is)
		float m_duck = 1.F;
		float m_duckTarget = 1.F;
		float m_duckSpeed = 1.F;
	};

}
