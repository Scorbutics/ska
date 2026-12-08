#pragma once
#include "Base/DynamicLibrary/DynamicLibrary.h"
#include "Base/IO/Assets.h"
#include <array>
#include <SDL3/SDL.h>
#include <SDL3_mixer/SDL_mixer.h>
#include <gsl/pointers>

namespace ska {
	template<int Id>
	struct MixerIdNamedFunction {
		static constexpr auto id = Id;
		static std::string name;
	};

	// The SDL3_mixer functions used by the engine, loaded at run time (libSDL3_mixer)
	enum class MixerCalls {
		MIX_INIT,
		MIX_QUIT,
		MIX_CREATE_MIXER_DEVICE,
		MIX_DESTROY_MIXER,
		MIX_LOAD_AUDIO,
		MIX_DESTROY_AUDIO,
		MIX_CREATE_TRACK,
		MIX_DESTROY_TRACK,
		MIX_SET_TRACK_AUDIO,
		MIX_SET_TRACK_LOOPS,
		MIX_PLAY_TRACK,
		MIX_STOP_TRACK,
		MIX_SET_TRACK_GAIN,
		MIX_PLAY_AUDIO,
		MIX_SET_MASTER_GAIN,
		MIX_TRACK_PLAYING,
		MIX_GET_TRACK_PLAYBACK_POSITION,
		MIX_SET_TRACK_PLAYBACK_POSITION,
		MIX_TRACK_MS_TO_FRAMES,
		MIX_TRACK_FRAMES_TO_MS
	};

#define SKA_MIXER_LIB_CALLS_DEFINE(ENUM, FUNCTION) \
			SKA_LIB_CALLS_DEFINE(MixerIdNamedFunction, static_cast<int>(MixerCalls::ENUM), FUNCTION)

	SKA_MIXER_LIB_CALLS_DEFINE(MIX_INIT, bool());
	SKA_MIXER_LIB_CALLS_DEFINE(MIX_QUIT, void());
	SKA_MIXER_LIB_CALLS_DEFINE(MIX_CREATE_MIXER_DEVICE, MIX_Mixer*(SDL_AudioDeviceID, const SDL_AudioSpec*));
	SKA_MIXER_LIB_CALLS_DEFINE(MIX_DESTROY_MIXER, void(MIX_Mixer*));
	SKA_MIXER_LIB_CALLS_DEFINE(MIX_LOAD_AUDIO, MIX_Audio*(MIX_Mixer*, const char*, bool));
	SKA_MIXER_LIB_CALLS_DEFINE(MIX_DESTROY_AUDIO, void(MIX_Audio*));
	SKA_MIXER_LIB_CALLS_DEFINE(MIX_CREATE_TRACK, MIX_Track*(MIX_Mixer*));
	SKA_MIXER_LIB_CALLS_DEFINE(MIX_DESTROY_TRACK, void(MIX_Track*));
	SKA_MIXER_LIB_CALLS_DEFINE(MIX_SET_TRACK_AUDIO, bool(MIX_Track*, MIX_Audio*));
	SKA_MIXER_LIB_CALLS_DEFINE(MIX_SET_TRACK_LOOPS, bool(MIX_Track*, int));
	SKA_MIXER_LIB_CALLS_DEFINE(MIX_PLAY_TRACK, bool(MIX_Track*, SDL_PropertiesID));
	SKA_MIXER_LIB_CALLS_DEFINE(MIX_STOP_TRACK, bool(MIX_Track*, Sint64));
	SKA_MIXER_LIB_CALLS_DEFINE(MIX_SET_TRACK_GAIN, bool(MIX_Track*, float));
	SKA_MIXER_LIB_CALLS_DEFINE(MIX_PLAY_AUDIO, bool(MIX_Mixer*, MIX_Audio*));
	SKA_MIXER_LIB_CALLS_DEFINE(MIX_SET_MASTER_GAIN, bool(MIX_Mixer*, float));
	SKA_MIXER_LIB_CALLS_DEFINE(MIX_TRACK_PLAYING, bool(MIX_Track*));
	SKA_MIXER_LIB_CALLS_DEFINE(MIX_GET_TRACK_PLAYBACK_POSITION, Sint64(MIX_Track*));
	SKA_MIXER_LIB_CALLS_DEFINE(MIX_SET_TRACK_PLAYBACK_POSITION, bool(MIX_Track*, Sint64));
	SKA_MIXER_LIB_CALLS_DEFINE(MIX_TRACK_MS_TO_FRAMES, Sint64(MIX_Track*, Sint64));
	SKA_MIXER_LIB_CALLS_DEFINE(MIX_TRACK_FRAMES_TO_MS, Sint64(MIX_Track*, Sint64));

	#define SKA_MIXER_DYN_LIB_NAME_ENTRY(ENUM) MixerIdNamedFunction<static_cast<int>(MixerCalls::ENUM)>

	using SDLMixerDynLib = DynamicLibrary <
		SKA_MIXER_DYN_LIB_NAME_ENTRY(MIX_INIT),
		SKA_MIXER_DYN_LIB_NAME_ENTRY(MIX_QUIT),
		SKA_MIXER_DYN_LIB_NAME_ENTRY(MIX_CREATE_MIXER_DEVICE),
		SKA_MIXER_DYN_LIB_NAME_ENTRY(MIX_DESTROY_MIXER),
		SKA_MIXER_DYN_LIB_NAME_ENTRY(MIX_LOAD_AUDIO),
		SKA_MIXER_DYN_LIB_NAME_ENTRY(MIX_DESTROY_AUDIO),
		SKA_MIXER_DYN_LIB_NAME_ENTRY(MIX_CREATE_TRACK),
		SKA_MIXER_DYN_LIB_NAME_ENTRY(MIX_DESTROY_TRACK),
		SKA_MIXER_DYN_LIB_NAME_ENTRY(MIX_SET_TRACK_AUDIO),
		SKA_MIXER_DYN_LIB_NAME_ENTRY(MIX_SET_TRACK_LOOPS),
		SKA_MIXER_DYN_LIB_NAME_ENTRY(MIX_PLAY_TRACK),
		SKA_MIXER_DYN_LIB_NAME_ENTRY(MIX_STOP_TRACK),
		SKA_MIXER_DYN_LIB_NAME_ENTRY(MIX_SET_TRACK_GAIN),
		SKA_MIXER_DYN_LIB_NAME_ENTRY(MIX_PLAY_AUDIO),
		SKA_MIXER_DYN_LIB_NAME_ENTRY(MIX_SET_MASTER_GAIN),
		SKA_MIXER_DYN_LIB_NAME_ENTRY(MIX_TRACK_PLAYING),
		SKA_MIXER_DYN_LIB_NAME_ENTRY(MIX_GET_TRACK_PLAYBACK_POSITION),
		SKA_MIXER_DYN_LIB_NAME_ENTRY(MIX_SET_TRACK_PLAYBACK_POSITION),
		SKA_MIXER_DYN_LIB_NAME_ENTRY(MIX_TRACK_MS_TO_FRAMES),
		SKA_MIXER_DYN_LIB_NAME_ENTRY(MIX_TRACK_FRAMES_TO_MS)
	>;

	// The audio of the engine (SDL3_mixer) : a mixer on the default audio device (its gain : the master volume), the tracks
	// of the music (MusicTracks : two to fade one into the other, one for the jingles ; each its own gain, times the volume
	// of the music), tracks for the sounds played at once (their gain : the volume of the sounds). The volumes stay,
	// whatever is played next
	class SDLMixerLibrary : public SDLMixerDynLib {
	#define callMixer(enumIndex) call<SKA_MIXER_DYN_LIB_NAME_ENTRY(enumIndex)>
	public:
		// 0 on success
		inline int openAudio() const {
			if (!callMixer(MIX_INIT)()) {
				return -1;
			}
			m_mixer = callMixer(MIX_CREATE_MIXER_DEVICE)(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
			if (m_mixer == nullptr) {
				return -1;
			}
			for (auto& track : m_musics) {
				track = callMixer(MIX_CREATE_TRACK)(m_mixer);
				if (track == nullptr) {
					return -1;
				}
			}
			for (auto& track : m_sounds) {
				track = callMixer(MIX_CREATE_TRACK)(m_mixer);
			}
			for (auto& track : m_loops) {
				track = callMixer(MIX_CREATE_TRACK)(m_mixer);
			}
			callMixer(MIX_SET_MASTER_GAIN)(m_mixer, m_masterGain);
			for (auto index = std::size_t{ 0 }; index < m_musics.size(); index++) {
				callMixer(MIX_SET_TRACK_GAIN)(m_musics[index], m_musicGain * m_trackGains[index]);
			}
			return 0;
		}

		inline void closeAudio() const {
			for (auto& track : m_loops) {
				if (track != nullptr) {
					callMixer(MIX_DESTROY_TRACK)(track);
					track = nullptr;
				}
			}
			for (auto& track : m_sounds) {
				if (track != nullptr) {
					callMixer(MIX_DESTROY_TRACK)(track);
					track = nullptr;
				}
			}
			for (auto& track : m_musics) {
				if (track != nullptr) {
					callMixer(MIX_DESTROY_TRACK)(track);
					track = nullptr;
				}
			}
			if (m_mixer != nullptr) {
				callMixer(MIX_DESTROY_MIXER)(m_mixer);
				m_mixer = nullptr;
			}
		}

		inline void quit() const {
			callMixer(MIX_QUIT)();
		}

		// A music, read while it is played (nullptr : no audio device, or an error)
		inline MIX_Audio* loadMusic(const std::string& file) const {
			return m_mixer == nullptr ? nullptr : callMixer(MIX_LOAD_AUDIO)(m_mixer, Assets::resolve(file).c_str(), false);
		}

		// A sound, decoded when it is loaded
		inline MIX_Audio* loadSound(const std::string& file) const {
			return m_mixer == nullptr ? nullptr : callMixer(MIX_LOAD_AUDIO)(m_mixer, Assets::resolve(file).c_str(), true);
		}

		inline void freeAudio(MIX_Audio* audio) const {
			if (audio != nullptr) {
				callMixer(MIX_DESTROY_AUDIO)(audio);
			}
		}

		// The tracks of the music : two to fade one into the other, one for the jingles
		static constexpr auto MusicTracks = std::size_t{ 3 };
		static constexpr auto JingleTrack = std::size_t{ 2 };

		// A music on a track of the music, from "startMs", "loops" : -1 for ever. 0 on success
		inline int playMusic(std::size_t track, MIX_Audio* music, int loops, Sint64 startMs = 0) const {
			auto* played = musicTrack(track);
			if (played == nullptr || music == nullptr || !callMixer(MIX_SET_TRACK_AUDIO)(played, music)) {
				return -1;
			}
			callMixer(MIX_SET_TRACK_LOOPS)(played, loops);
			if (!callMixer(MIX_PLAY_TRACK)(played, 0)) {
				return -1;
			}
			if (startMs > 0) {
				callMixer(MIX_SET_TRACK_PLAYBACK_POSITION)(played, callMixer(MIX_TRACK_MS_TO_FRAMES)(played, startMs));
			}
			return 0;
		}

		inline void stopMusic(std::size_t track) const {
			if (auto* played = musicTrack(track)) {
				callMixer(MIX_STOP_TRACK)(played, 0);
			}
		}

		inline bool musicPlaying(std::size_t track) const {
			auto* played = musicTrack(track);
			return played != nullptr && callMixer(MIX_TRACK_PLAYING)(played);
		}

		// Where the music of a track is (ms from its start ; 0 : none)
		inline Sint64 musicPosition(std::size_t track) const {
			auto* played = musicTrack(track);
			if (played == nullptr) {
				return 0;
			}
			const auto frames = callMixer(MIX_GET_TRACK_PLAYBACK_POSITION)(played);
			return frames <= 0 ? 0 : callMixer(MIX_TRACK_FRAMES_TO_MS)(played, frames);
		}

		// The gain of a track of the music (0 .. 1), times the volume of the music
		inline void setMusicTrackGain(std::size_t track, float gain) const {
			if (track >= MusicTracks) {
				return;
			}
			m_trackGains[track] = gain;
			if (auto* played = musicTrack(track)) {
				callMixer(MIX_SET_TRACK_GAIN)(played, m_musicGain * gain);
			}
		}

		// The volumes, from 0 to 1
		inline void setMasterVolume(float volume) const {
			m_masterGain = volume;
			if (m_mixer != nullptr) {
				callMixer(MIX_SET_MASTER_GAIN)(m_mixer, volume);
			}
		}

		inline void setMusicVolume(float volume) const {
			m_musicGain = volume;
			for (auto index = std::size_t{ 0 }; index < m_musics.size(); index++) {
				if (m_musics[index] != nullptr) {
					callMixer(MIX_SET_TRACK_GAIN)(m_musics[index], volume * m_trackGains[index]);
				}
			}
		}

		inline void setSoundVolume(float volume) const {
			m_soundGain = volume;
			for (auto index = std::size_t{ 0 }; index < m_loops.size(); index++) {
				if (m_loops[index] != nullptr) {
					callMixer(MIX_SET_TRACK_GAIN)(m_loops[index], volume * m_loopGains[index]);
				}
			}
		}

		// A sound played once, over the music and the other sounds (a free track of the sounds, else the next one : the
		// oldest sound stops), at "gain" (0 .. 1) times the volume of the sounds. 0 on success
		inline int playSound(MIX_Audio* sound, float gain = 1.F) const {
			if (m_mixer == nullptr || sound == nullptr) {
				return -1;
			}
			auto* track = static_cast<MIX_Track*>(nullptr);
			for (auto* candidate : m_sounds) {
				if (candidate != nullptr && !callMixer(MIX_TRACK_PLAYING)(candidate)) {
					track = candidate;
					break;
				}
			}
			if (track == nullptr) {
				track = m_sounds[m_nextSound];
				m_nextSound = (m_nextSound + 1) % m_sounds.size();
			}
			if (track == nullptr || !callMixer(MIX_SET_TRACK_AUDIO)(track, sound)) {
				return -1;
			}
			callMixer(MIX_SET_TRACK_GAIN)(track, m_soundGain * gain);
			return callMixer(MIX_PLAY_TRACK)(track, 0) ? 0 : -1;
		}

		// The tracks of the loops (the wind, the waves, the rain... : SoundLoop), each its own, played for ever, its gain (0 .. 1)
		// times the volume of the sounds
		static constexpr auto LoopTracks = std::size_t{ 8 };

		// A loop on its track, from its start. 0 on success
		inline int playLoop(std::size_t slot, MIX_Audio* sound, float gain) const {
			auto* track = loopTrack(slot);
			if (track == nullptr || sound == nullptr || !callMixer(MIX_SET_TRACK_AUDIO)(track, sound)) {
				return -1;
			}
			m_loopGains[slot] = gain;
			callMixer(MIX_SET_TRACK_GAIN)(track, m_soundGain * gain);
			callMixer(MIX_SET_TRACK_LOOPS)(track, -1);
			return callMixer(MIX_PLAY_TRACK)(track, 0) ? 0 : -1;
		}

		inline void setLoopGain(std::size_t slot, float gain) const {
			if (slot >= LoopTracks) {
				return;
			}
			m_loopGains[slot] = gain;
			if (auto* track = loopTrack(slot)) {
				callMixer(MIX_SET_TRACK_GAIN)(track, m_soundGain * gain);
			}
		}

		inline void stopLoop(std::size_t slot) const {
			if (auto* track = loopTrack(slot)) {
				callMixer(MIX_STOP_TRACK)(track, 0);
			}
		}

		static const SDLMixerLibrary& get();

	private:
		SDLMixerLibrary() : SDLMixerDynLib("SDL3_mixer") {}
		inline MIX_Track* musicTrack(std::size_t track) const {
			return track < m_musics.size() ? m_musics[track] : nullptr;
		}
		inline MIX_Track* loopTrack(std::size_t slot) const {
			return slot < m_loops.size() ? m_loops[slot] : nullptr;
		}
		mutable std::array<MIX_Track*, LoopTracks> m_loops{};
		mutable std::array<float, LoopTracks> m_loopGains{};
		mutable MIX_Mixer* m_mixer = nullptr;
		mutable std::array<MIX_Track*, MusicTracks> m_musics{};
		mutable std::array<float, MusicTracks> m_trackGains{ 1.F, 1.F, 1.F };
		mutable std::array<MIX_Track*, 12> m_sounds{};
		mutable std::size_t m_nextSound = 0;
		mutable float m_masterGain = 1.F;
		mutable float m_musicGain = 1.F;
		mutable float m_soundGain = 1.F;
	#undef callMixer
	};
}
