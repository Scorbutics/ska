#pragma once
#include <cstddef>
#include <string>

extern "C" {
	typedef struct MIX_Audio MIX_Audio;
}

namespace ska {
	// A sound played for ever on a track of its own (the wind, the waves, the rain : SDLMixerLibrary LoopTracks), its gain
	// (0 .. 1, times the volume of the sounds) faded towards what it is asked : started when it is first heard, stopped once
	// faded out. Nothing without an audio device, nor once the tracks of the loops are all taken
	class SoundLoop {
	public:
		explicit SoundLoop(const std::string& soundName);
		SoundLoop(const SoundLoop&) = delete;
		SoundLoop& operator=(const SoundLoop&) = delete;
		~SoundLoop();

		// Its gain fades towards "gain" in "fadeMs" (from 0 to 1)
		void fade(float gain, unsigned int fadeMs = 1500);
		// The fade goes on (each logic step)
		void refresh(unsigned int ellapsedTime);
		float gain() const { return m_gain; }
		bool playing() const { return m_playing; }

	private:
		MIX_Audio* m_audio = nullptr;
		std::size_t m_slot;
		float m_gain = 0.F;
		float m_target = 0.F;
		float m_speed = 0.F;
		bool m_playing = false;
	};
}
