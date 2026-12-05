#include <doctest.h>
#include <functional>
#include <map>
#include <string>
#include <vector>
#include "Scripting/Values.h"

namespace {
	using ska::NodeValue;
	using namespace ska::scripting;

	// What Bind needs of a builder
	struct Builder {
		std::map<std::string, std::function<NodeValue(std::vector<NodeValue>)>> bound;
		void bindField(std::string name, std::function<NodeValue(std::vector<NodeValue>)> binding) { bound[name] = std::move(binding); }
	};
}

TEST_CASE("[Values] C++ values given to the scripts and read back") {
	CHECK(ToInt(Value(12)) == 12);
	CHECK(ToInt(Value(std::size_t{ 3 })) == 3);
	CHECK(ToString(Value("a")) == "a");
	CHECK(Value(true).nodeval<bool>());
}

TEST_CASE("[Values] a function bound with typed arguments") {
	auto builder = Builder{};
	auto seen = std::string{};
	Bind(builder, "say", [&seen](const std::string& who, int times, bool loud) { seen = who + " " + std::to_string(times) + (loud ? "!" : ""); });
	Bind(builder, "twice", [](int value) { return value * 2; });
	Bind(builder, "same", [](const NodeValue& value) { return value; });
	builder.bound["say"]({ Value("a"), Value(2), Value(true) });
	CHECK(seen == "a 2!");
	CHECK(ToInt(builder.bound["twice"]({ Value(21) })) == 42);
	CHECK(ToString(builder.bound["same"]({ Value("x") })) == "x");
	CHECK_THROWS(builder.bound["twice"]({}));
}
