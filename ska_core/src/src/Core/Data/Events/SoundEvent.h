#pragma once

namespace ska {
	class Music;
	// PLAY_MUSIC : the music now (faded into the one played) ; PUSH_MUSIC : a music over the one played (a battle), POP_MUSIC
	// (no music given) : back to the one under it, where it was ; PLAY_JINGLE : a short music once, the music lowered meanwhile
	enum class SoundEventType {
		PLAY_MUSIC,
		PLAY_SOUND,
		STOP_MUSIC,
		STOP_SOUND,
		PUSH_MUSIC,
		POP_MUSIC,
		PLAY_JINGLE
	};

	/**
	* \brief Declares an event struct that is sent to observers when playing / stopping a sound or a music is necessary
	*/
	class SoundEvent {
	public:
		SoundEvent(Music* music, SoundEventType set);
		virtual ~SoundEvent() = default;
		Music* getMusic();
		const SoundEventType& getEventType() const;

	private:
		Music* m_music;
		const SoundEventType m_eventType;

	};
}
