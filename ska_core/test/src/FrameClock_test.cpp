#include <doctest.h>
#include "Core/__internalConfig/LoggerConfig.h"
#include "Core/Draw/FrameClock.h"

TEST_CASE("[FrameClock] a value is drawn between its last two logic states") {
	auto value = ska::Interpolated{};
	ska::FrameClock::drawing(0.5F);
	// First drawing : no previous state
	CHECK(value.sample({ 10.F, 0.F, 0.F }, 96.F).x == doctest::Approx(10.F));

	ska::FrameClock::logicUpdated();
	ska::FrameClock::drawing(0.F);
	CHECK(value.sample({ 20.F, 0.F, 0.F }, 96.F).x == doctest::Approx(10.F));
	ska::FrameClock::drawing(0.5F);
	CHECK(value.sample({ 20.F, 0.F, 0.F }, 96.F).x == doctest::Approx(15.F));
	ska::FrameClock::drawing(1.F);
	CHECK(value.sample({ 20.F, 0.F, 0.F }, 96.F).x == doctest::Approx(20.F));

	SUBCASE("A jump is not smoothed") {
		ska::FrameClock::logicUpdated();
		ska::FrameClock::drawing(0.5F);
		CHECK(value.sample({ 500.F, 0.F, 0.F }, 96.F).x == doctest::Approx(500.F));
	}

	SUBCASE("Two logic updates since the last drawing : drawn between the last two, not from the last drawing") {
		// (10 px a step : 20 then 30 then 40 ; drawn at 20, then two steps before the next drawing)
		ska::FrameClock::logicUpdated();
		ska::FrameClock::logicUpdated();
		ska::FrameClock::drawing(0.1F);
		CHECK(value.sample({ 40.F, 0.F, 0.F }, 96.F).x == doctest::Approx(31.F));
		// (Then one step : on from there, no jump)
		ska::FrameClock::logicUpdated();
		ska::FrameClock::drawing(0.1F);
		CHECK(value.sample({ 50.F, 0.F, 0.F }, 96.F).x == doctest::Approx(41.F));
	}

	SUBCASE("A long jump over several logic updates is not smoothed either") {
		ska::FrameClock::logicUpdated();
		ska::FrameClock::logicUpdated();
		ska::FrameClock::drawing(0.5F);
		CHECK(value.sample({ 500.F, 0.F, 0.F }, 96.F).x == doctest::Approx(500.F));
	}

	SUBCASE("A change between two logic updates is shown right away") {
		ska::FrameClock::logicUpdated();
		ska::FrameClock::drawing(0.5F);
		CHECK(value.sample({ 30.F, 0.F, 0.F }, 96.F).x == doctest::Approx(25.F));
		CHECK(value.sample({ 40.F, 0.F, 0.F }, 96.F).x == doctest::Approx(35.F));
	}
	ska::FrameClock::drawing(1.F);
}

TEST_CASE("[FrameClock] each frame stays a whole number of refreshes of the display") {
	// (About 60 frames a second : never 2 refreshes then 3)
	CHECK(ska::FrameClock::refreshesPerFrame(59.96F, 60.) == 1);
	CHECK(ska::FrameClock::refreshesPerFrame(120.F, 60.) == 2);
	CHECK(ska::FrameClock::refreshesPerFrame(124.F, 60.) == 2);
	CHECK(ska::FrameClock::refreshesPerFrame(144.F, 60.) == 2);
	CHECK(ska::FrameClock::refreshesPerFrame(165.F, 60.) == 3);
	// (A 90 Hz display : 90 frames rather than 45)
	CHECK(ska::FrameClock::refreshesPerFrame(90.F, 60.) == 1);
	CHECK(ska::FrameClock::refreshesPerFrame(30.F, 60.) == 1);
	// (Unknown rate, or every refresh asked : 1)
	CHECK(ska::FrameClock::refreshesPerFrame(0.F, 60.) == 1);
	CHECK(ska::FrameClock::refreshesPerFrame(144.F, 0.) == 1);
}
