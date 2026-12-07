#pragma once
#include <string>
#include "Core/Data/Events/GameEventDispatcher.h"
#include "Core/SDLLibrary.h"
#include "Audio/SDLMixerLibrary.h"

namespace ska {

    template <class SoundManager>
	class SoundModule {

	public:
		template <class SM>
		explicit SoundModule(const std::string& moduleName, SM&& ged) :
            m_soundManager(std::forward<SM>(ged)) {
            if (SDLMixerLibrary::get().openAudio() != 0) {
                SLOG(ska::LogLevel::Error) << "Impossible d'initialiser SDL_mixer : " << ska::SDLLibrary::get().getError();
            }
        }

		// The fades of the music, the end of a jingle
		void eventUpdate(unsigned int ellapsedTime){
			m_soundManager.refresh(ellapsedTime);
		}

		virtual ~SoundModule() {
			SDLMixerLibrary::get().closeAudio();
            SDLMixerLibrary::get().quit();
        }

    private:
        SoundManager m_soundManager;
	};
}
