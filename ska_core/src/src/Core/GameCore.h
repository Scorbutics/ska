#pragma once
#include <algorithm>
#include <cstdlib>
#include <cmath>
#include <chrono>
#include <memory>
#include <thread>
#include <vector>

#include "State/StateHolder.h"
#include "Core/Utils/TimeUtils.h"
#include "Core/Draw/FrameClock.h"
#include "GameApp.h"
#include "Core/Exceptions/TerminateProcessException.h"
#include "Core/Dev/DevConsole.h"
#include "Core/Dev/Profiler.h"
#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif

namespace ska {
	/**
     * \brief Main class of the engine that holds the game engine loop and instantiate every core systems.
     * \tparam EventDispatcher The event dispatcher to use
     *
     * This class holds an instance of each type template-specified and transmits its to every new game state.
     * It's often a good idea to subclass it if you need accesses to the game window / event dispatcher outside of any state.
     */
    template <class EventDispatcher, class ... Modules>
    class GameCore :
		public GameApp {

    protected:
        using GameConf = ska::GameConfiguration<EventDispatcher, Modules...>;
		using GameConfPtr = std::unique_ptr<GameConf>;
    public:

        /**
         * \brief Constructor that builds a basic context from a file.
         */
	    explicit GameCore(GameConfPtr&& gc) :
			m_gameConfig(std::forward<GameConfPtr>(gc)),
    		m_eventDispatcher(m_gameConfig->getEventDispatcher()),
    		m_stateHolder(m_eventDispatcher){
        }

		~GameCore() override = default;

        /**
         * \brief Loop on an internal refresh to know if we need to continue to run the application or not.
         */
        void run() override {
#if defined(__EMSCRIPTEN__)
			// The browser calls a frame at each refresh of the display : the loop cannot block it. run does not return
			// (the C++ stack is unwound : the game is not on it)
			emscripten_set_main_loop_arg([](void* core) {
				auto& self = *static_cast<GameCore*>(core);
				// About 60 frames a second whatever the display : a refresh of it is drawn once 1/60 s has passed since the frame due
				// last (its deadlines 1/60 s apart : 60 on average on any display ; a long frame : again from there). A display of 120,
				// 180 Hz drew 120, 180 frames for the same game (its logic runs by fixed steps) : the CPU, the battery of a phone spent for
				// nothing. SKA_FPS : another aim (the page : ?SKA_FPS=30) ; 0 : every refresh
				static const auto aim = [] {
					const auto* asked = std::getenv("SKA_FPS");
					return asked != nullptr ? std::atof(asked) : 60.;
				}();
				if (aim > 0.) {
					static auto due = 0.;
					const auto period = 1000. / aim;
					const auto now = emscripten_get_now();
					// (A millisecond early still counts : the refreshes jitter)
					if (now < due - 1.) {
						return;
					}
					due = now - due > period ? now + period : due + period;
				}
				try {
					const auto profiled = std::chrono::steady_clock::now();
					self.frame();
					const auto spent = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - profiled).count();
					Profiler::frame(spent);
					// The frames drawn, for the tools driving the page (tools/web/sad-web : the game is ready) ; their times, when a tool asks
					// for them (Module.skaFrameTimes : [its start, its duration, ms])
					EM_ASM({
						Module.skaFrames = (Module.skaFrames || 0) + 1;
						const times = Module.skaFrameTimes;
						if (times) {
							times.push([performance.now() - $0, $0]);
							if (times.length > 100000) times.splice(0, 50000);
						}
					}, static_cast<double>(spent) / 1000.);
				} catch (TerminateProcessException& tpe) {
					emscripten_cancel_main_loop();
					self.onTerminate(tpe);
				} catch (GenericException& e) {
					emscripten_cancel_main_loop();
					self.onException(e);
				}
			}, this, 0, true);
#else
			// V-sync : about 60 frames a second whatever the display, as on the web (a display of 144, 180 Hz drew 144, 180 frames for the
			// same game, its logic runs by fixed steps) : each frame a whole number of refreshes when the rate of the display is known (72
			// at 144 Hz), else a frame drawn once 1/60 s has passed since the frame due last. SKA_FPS : another aim ; 0 : every refresh
			const auto* asked = std::getenv("SKA_FPS");
			const auto aim = asked != nullptr ? std::atof(asked) : 60.;
			auto due = 0.;
			// The rate of the display known : each frame stays a whole number of its refreshes (FrameClock::refreshesPerFrame : 2 on a
			// display of 124 Hz, 62 frames). A frame is begun just after the refresh before the one it is shown at (a whole refresh to
			// be drawn in), counted from the frame shown last (when its present returned) : it never drifts from the refreshes, whatever
			// the rate (a timetable of 1/60 s does on a display that is not a multiple of it : 2 refreshes then 3, a frame that lingers)
			auto shown = std::chrono::steady_clock::time_point{};
			for (;;) {
				const auto refresh = FrameClock::refresh();
				if (FrameClock::pacing() == FrameClock::Pacing::Display && aim > 0. && !TimeUtils::frozen() && refresh > 0.F) {
					const auto n = FrameClock::refreshesPerFrame(refresh, aim);
					if (n > 1 && shown != std::chrono::steady_clock::time_point{}) {
						// (Half a millisecond after that refresh : begun before it, a quick frame would be shown at it, a refresh early.
						// The sleep in whole milliseconds, the rest of the way without sleeping)
						const auto begin = shown + std::chrono::microseconds{ static_cast<long long>((n - 1) * 1000000. / refresh) + 500 };
						const auto now = std::chrono::steady_clock::now();
						if (now < begin) {
							TimeUtils::wait(static_cast<unsigned int>(std::chrono::duration_cast<std::chrono::milliseconds>(begin - now).count()));
						}
						while (std::chrono::steady_clock::now() < begin) {
							std::this_thread::yield();
						}
					}
				} else if (FrameClock::pacing() == FrameClock::Pacing::Display && aim > 0. && !TimeUtils::frozen()) {
					const auto period = 1000. / aim;
					const auto now = static_cast<double>(TimeUtils::getTicks());
					// (A millisecond early still counts : the display paces the rest)
					if (now < due - 1.) {
						TimeUtils::wait(static_cast<unsigned int>(due - 1. - now));
					}
					const auto at = static_cast<double>(TimeUtils::getTicks());
					due = at - due > period ? at + period : due + period;
				}
				const auto start = TimeUtils::getTicks();
				const auto profiled = std::chrono::steady_clock::now();
				frame();
				Profiler::frame(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - profiled).count());
				FrameClock::drawn(TimeUtils::getTicks());
				shown = std::chrono::steady_clock::now();
				// Without V-sync, the frames are not drawn faster than the display shows them (a core, the GPU, the battery)
				if (FrameClock::pacing() == FrameClock::Pacing::Wait && !TimeUtils::frozen()) {
					const auto spent = TimeUtils::getTicks() - start;
					if (spent < FrameClock::FallbackFrameTime) {
						TimeUtils::wait(FrameClock::FallbackFrameTime - spent);
					}
				}
			}
#endif
        }

        /**
		 * \brief Creates a state and navigates to it.
         * \tparam StateT state type
         * \tparam Args additional parameters to the state constructor
         * \param args Args&&... additional parameters to the state constructor
         * \return StateT& The resulting state reference
         */
		template<class StateT, class ... Args>
		StateT& navigateToState(Args&&... args) {
			auto sc = std::make_unique<StateT>(std::forward<Args>(args)...);
			auto result = sc.get();
			m_stateHolder.nextState(std::move(sc));
			return *result;
		}

    private:
		static constexpr float MaxCatchUpSteps = 6.F;

		bool reduceAccumulatorAndEventUpdate(float& accumulator, float ti) {
			while (accumulator >= ti) {
				const auto stateChange = eventUpdate(static_cast<unsigned int>(ti));
				FrameClock::logicUpdated();
				if(stateChange || m_accumulatorReset) { m_accumulatorReset = false; return true; }
				accumulator -= ti;
			}
			return false;
		}

		// One frame : the requests of the development console, the logic updates due since the last frame (fixed time
		// steps), then the drawing
		void frame() {
			const auto ti = ticksWanted();
			auto& console = DevConsole::get();
			console.frame(m_stateHolder);

			// Driven by the console (DevConsole::drive) : the steps its requests wait for, no drawing but the shots
			if (console.driven() && !console.paused()) {
				if (!console.busy()) {
					console.idle();
					m_frameStarted = false;
					return;
				}
				for (auto k = 0U; k < 200U && console.busy() && !console.shotRequested(); k++) {
					TimeUtils::advance(static_cast<unsigned int>(ti));
					eventUpdate(static_cast<unsigned int>(ti));
					FrameClock::logicUpdated();
					// (A request answered during the step : its connection is gone at the next reading)
				}
				if (console.shotRequested()) {
					FrameClock::drawing(1.F);
					graphicUpdate(static_cast<unsigned int>(ti));
				}
				m_accumulatorReset = false;
				m_frameStarted = false;
				return;
			}

			// Paused by the console, or SKA_FIXED_STEP : the time moves only by logic steps (one per frame, or the steps
			// asked when paused). Same steps, same seed (SKA_SEED) : same game.
			if (console.paused() || TimeUtils::fixedStep() || console.speed() > 1) {
				auto stepNow = false;
				// (Fast forward : several steps for a frame drawn ; a new state is drawn first)
				for (auto k = 0U; k < console.speed(); k++) {
					if (console.paused() && !console.takeStep()) {
						break;
					}
					stepNow = true;
					TimeUtils::advance(static_cast<unsigned int>(ti));
					const auto changed = eventUpdate(static_cast<unsigned int>(ti));
					FrameClock::logicUpdated();
					if (changed) {
						break;
					}
				}
				FrameClock::drawing(1.F);
				graphicUpdate(stepNow ? static_cast<unsigned int>(ti) : 0u);
				m_accumulatorReset = false;
				// The real time starts again on resume
				m_frameStarted = false;
				return;
			}

			if (!m_frameStarted) {
				// The start, or a new state : the time starts again
				m_frameTime = TimeUtils::getTicks();
				m_accumulator = ti;
				m_frameStarted = true;
			}
			const unsigned long t = TimeUtils::getTicks();
			const auto ellapsedTime = t - m_frameTime;
			m_frameTime = t;

			// A long frame (a load, a slow device) is not caught up whole : more steps than that make the next frame longer
			// still, and the next one (a spiral). The game slows down instead
			m_accumulator = std::min(m_accumulator + static_cast<float>(ellapsedTime), ti * MaxCatchUpSteps);
			if (reduceAccumulatorAndEventUpdate(m_accumulator, ti)) {
				FrameClock::drawing(1.F);
				graphicUpdate(ellapsedTime);
				m_frameStarted = false;
				return;
			}

			// The moving things are drawn between their last two logic states (FrameClock)
			FrameClock::drawing(m_accumulator / ti);
			graphicUpdate(ellapsedTime);
		}

        void graphicUpdate(unsigned int ellapsedTime) {
			m_gameConfig->graphicUpdate(ellapsedTime, m_stateHolder);
        }

        bool eventUpdate(unsigned int ellapsedTime) {
			const auto stateChange = m_stateHolder.update();
			m_stateHolder.eventUpdate(ellapsedTime);
			m_gameConfig->eventUpdate(ellapsedTime);
			Profiler::logicStep();
			DevConsole::get().logicStepped();
			return stateChange;
        }

		GameConfPtr m_gameConfig;
		bool m_accumulatorReset = false;
		bool m_frameStarted = false;
		unsigned long m_frameTime = 0;
		float m_accumulator = 0.F;
    protected:
        EventDispatcher& m_eventDispatcher;
		void resetAccumulator() {
			m_accumulatorReset = true;
		}

	private:
        StateHolder m_stateHolder;
		
    };
}
