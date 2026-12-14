#include <doctest.h>
#include <string>
#include <vector>
#include "LoggerConfig.h"
#include "Core/Dev/DevConsole.h"
#include "Core/State/StateHolder.h"

// The console's other transports (the web page : ska.console, the relay) : a request given, run at the next frame, its answer
// to its sender
TEST_CASE("[DevConsole] a request of another transport, answered through its sender") {
	ska::GameEventDispatcher ged;
	ska::StateHolder states(ged);
	auto& console = ska::DevConsole::get();
	auto answers = std::vector<std::string>{};

	console.request("ping", [&answers](const std::string& json) { answers.push_back(json); });
	console.request("speed\t3", [&answers](const std::string& json) { answers.push_back(json); });
	console.request("nothing", [&answers](const std::string& json) { answers.push_back(json); });
	CHECK(answers.empty());

	console.frame(states);
	REQUIRE(answers.size() == 3);
	CHECK(answers[0].find("\"ok\":true") != std::string::npos);
	CHECK(answers[0].find("\"step\":") != std::string::npos);
	CHECK(answers[1].find("\"value\":\"speed 3\"") != std::string::npos);
	CHECK(answers[2].find("\"ok\":false") != std::string::npos);
	CHECK(answers[2].find("unknown command") != std::string::npos);
	// (One line each, without its new line : the sender frames it)
	CHECK(answers[0].find('\n') == std::string::npos);
	CHECK(!console.busy());
	console.setSpeed(1);

	// Answered later : a step waited for, the request still busy until then
	console.pause();
	console.request("step\t2", [&answers](const std::string& json) { answers.push_back(json); });
	console.frame(states);
	CHECK(answers.size() == 3);
	CHECK(console.busy());
	console.logicStepped();
	console.logicStepped();
	REQUIRE(answers.size() == 4);
	CHECK(answers[3].find("\"value\":\"step ") != std::string::npos);
	console.frame(states);
	CHECK(!console.busy());
	console.resume();
}
