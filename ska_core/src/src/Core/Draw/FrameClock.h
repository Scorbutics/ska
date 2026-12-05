#pragma once
#include <cmath>

namespace ska {
	/**
	 * \brief Time of the drawing between two logic updates.
	 *
	 * The logic (systems, physics) runs at a fixed rate (GameCore), the drawing as fast as possible : between two logic
	 * updates, the drawing shows the moving things between their last two logic states (FrameClock::alpha, from 0 to 1),
	 * so they move smoothly. It is one logic update late (20 ms at 50 updates per second).
	 */
	class FrameClock {
	public:
		// Number of logic updates done
		static unsigned long tick();
		// Part of the next logic update elapsed when drawing, from 0 to 1
		static float alpha();

		// Called by the game loop
		static void logicUpdated();
		static void drawing(float alpha);

		// How the frames are paced (native : the browser paces them on the web) : by the display (V-sync, set by the
		// renderer), by a wait in the game loop (no V-sync : FallbackFrameTime ms a frame at least), not at all (SKA_VSYNC=0,
		// SKA_FIXED_STEP : as fast as possible)
		enum class Pacing { Display, Wait, None };
		static constexpr unsigned int FallbackFrameTime = 16;
		static void setPacing(Pacing pacing) { m_pacing = pacing; }
		static Pacing pacing() { return m_pacing; }
		// The refresh rate of the display (Hz, set by the renderer ; 0 : unknown)
		static void setRefresh(float hz) { m_refresh = hz; }
		static float refresh() { return m_refresh; }
		// How many refreshes of a display of "refresh" Hz each frame stays on it, for about "aim" frames a second : a whole number
		// (an uneven one, 2 then 3 refreshes, is a frame that lingers : a hitch), at least 90 % of the aim (a 90 Hz display draws
		// 90 frames rather than 45, a 124 Hz one 62, a 144 Hz one 72, a 165 Hz one 55)
		static int refreshesPerFrame(float refresh, double aim) {
			if (refresh <= 0.F || aim <= 0.) {
				return 1;
			}
			const auto n = static_cast<int>(std::floor(refresh / (aim * 0.9)));
			return n < 1 ? 1 : n;
		}
		// A frame was drawn at "now" (ms) : the frames per second are logged every 5 s (Core.log.txt, "Frames : ...")
		static void drawn(unsigned int now);

	private:
		static inline Pacing m_pacing = Pacing::Wait;
		static inline float m_refresh = 0.F;
		static unsigned long m_tick;
		static float m_alpha;
	};

	/**
	 * \brief A value drawn between its last two logic states (FrameClock).
	 *
	 * "sample" is called when drawing, with the current value : the value changes at each logic update, the result moves
	 * from the previous logic value to the current one. A jump longer than "snapDistance" (a teleport) is not smoothed.
	 */
	class Interpolated {
	public:
		struct Value { float x = 0.F; float y = 0.F; float z = 0.F; };

		Value sample(const Value& current, float snapDistance) {
			const auto tick = FrameClock::tick();
			if (!m_initialized) {
				m_previous = current;
				m_current = current;
				m_tick = tick;
				m_initialized = true;
			} else if (tick != m_tick) {
				// Drawn again after logic updates : the state before the last one is the previous one. Several of them since the
				// last drawing (a display a bit slower than the logic, a long frame) : the last drawn state is several steps
				// back, the state one step before is taken on the way to the current one (else that frame barely moves, the next
				// one jumps : a hitch, about once a second at 59.96 Hz)
				const auto steps = static_cast<float>(tick - m_tick);
				m_previous.x = current.x - (current.x - m_current.x) / steps;
				m_previous.y = current.y - (current.y - m_current.y) / steps;
				m_previous.z = current.z - (current.z - m_current.z) / steps;
				m_current = current;
				m_tick = tick;
			} else {
				// Changed outside the logic updates (ex : by a drawing system) : the change is shown right away
				const auto dx = current.x - m_current.x;
				const auto dy = current.y - m_current.y;
				const auto dz = current.z - m_current.z;
				m_previous.x += dx; m_previous.y += dy; m_previous.z += dz;
				m_current = current;
			}

			if (std::abs(m_current.x - m_previous.x) > snapDistance || std::abs(m_current.y - m_previous.y) > snapDistance || std::abs(m_current.z - m_previous.z) > snapDistance) {
				m_previous = m_current;
			}
			const auto alpha = FrameClock::alpha();
			return { m_previous.x + (m_current.x - m_previous.x) * alpha, m_previous.y + (m_current.y - m_previous.y) * alpha, m_previous.z + (m_current.z - m_previous.z) * alpha };
		}

	private:
		bool m_initialized = false;
		unsigned long m_tick = 0;
		Value m_previous;
		Value m_current;
	};
}
