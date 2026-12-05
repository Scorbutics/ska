#include <doctest.h>
#include <deque>
#include <set>
#include <string>
#include <vector>
#include "World/Streaming/ChunkStreamer.h"

namespace {
	using ska::streaming::Coordinates;

	// A game of chunks : its data the name of the chunk, prepared at the next step, staged in two parts
	struct Game : ska::streaming::ChunkHost<std::string> {
		ska::streaming::Grid grid{ 100, 100, 10, 10, {} };
		std::set<std::string> onMap;
		std::vector<std::string> log;
		std::deque<std::pair<std::uint64_t, std::string>> done;
		ska::streaming::ChunkStreamer<std::string> streaming{ *this, grid, { 4, 8, 2, 4, 2 } };

		struct Parts : ska::streaming::ChunkStaging {
			Game& game;
			std::string name;
			int part = 0;
			Parts(Game& game, std::string name) : game(game), name(std::move(name)) {}
			bool advance() override { return ++part == 2; }
			void commit() override { game.onMap.insert(name); }
		};

		void request(std::uint64_t id, Coordinates c) override { done.emplace_back(id, grid.name(c)); }
		std::optional<std::pair<std::uint64_t, std::string>> prepared() override {
			if (done.empty()) {
				return std::nullopt;
			}
			auto result = done.front();
			done.pop_front();
			return result;
		}
		std::string read(Coordinates c) override {
			log.push_back("read " + grid.name(c));
			return grid.name(c);
		}
		std::unique_ptr<ska::streaming::ChunkStaging> stage(Coordinates, std::string name) override {
			return std::make_unique<Parts>(*this, std::move(name));
		}
		void unload(Coordinates c) override { onMap.erase(grid.name(c)); }
	};
}

TEST_CASE("[ChunkStreamer] a world entered : the chunks around are loaded at once") {
	auto game = Game{};
	game.streaming.loadAround(55, 55);
	CHECK(game.onMap == std::set<std::string>{ "w_5_5" });
	CHECK(game.log == std::vector<std::string>{ "read w_5_5" });
}

TEST_CASE("[ChunkStreamer] a chunk coming is prepared away, then staged a part a step") {
	auto game = Game{};
	game.streaming.loadAround(55, 55);
	// 4 blocks of the chunk on the east : to load, not yet in sight
	game.streaming.update(56, 55);
	CHECK(game.onMap.count("w_6_5") == 0);
	auto steps = 1;
	while (game.onMap.count("w_6_5") == 0 && steps < 10) {
		game.streaming.update(56, 55);
		steps++;
	}
	// Asked, its two parts, put on the map
	CHECK(steps == 5);
	CHECK(game.log.size() == 1);
}

TEST_CASE("[ChunkStreamer] the chunk the player stands in is loaded at once, the far ones leave") {
	auto game = Game{};
	game.streaming.loadAround(55, 55);
	game.streaming.update(75, 55);
	CHECK(game.onMap.count("w_7_5") == 1);
	CHECK(game.onMap.count("w_5_5") == 0);
	game.streaming.leave();
	CHECK(game.onMap.empty());
	CHECK(game.streaming.loaded().empty());
}

TEST_CASE("[ChunkGeneration] synchronous : a chunk wished is written a step, one wanted now at once") {
	auto files = std::set<Coordinates>{};
	auto source = ska::streaming::ChunkGeneration::Source{};
	source.written = [&files](Coordinates c) { return files.count(c) != 0; };
	source.write = [&files](Coordinates c, const std::atomic<bool>*) { files.insert(c); return true; };
	auto generation = ska::streaming::ChunkGeneration{ source, true };
	generation.wish({ { 1, 0 }, { 2, 0 } });
	generation.step();
	CHECK(generation.written({ 1, 0 }));
	CHECK_FALSE(generation.written({ 2, 0 }));
	generation.now({ 3, 0 });
	CHECK(generation.written({ 3, 0 }));
}

TEST_CASE("[ChunkGeneration] in the background : one wanted now is waited for") {
	auto files = std::set<Coordinates>{};
	auto source = ska::streaming::ChunkGeneration::Source{};
	// (Looked at from the game only before it is written, here)
	auto writes = std::vector<Coordinates>{};
	source.written = [](Coordinates) { return false; };
	source.write = [&writes](Coordinates c, const std::atomic<bool>*) { writes.push_back(c); return true; };
	auto generation = ska::streaming::ChunkGeneration{ source, false };
	generation.wish({ { 1, 0 }, { 2, 0 } });
	generation.now({ 3, 0 });
	CHECK(generation.written({ 3, 0 }));
	generation.finish();
	CHECK(generation.written({ 2, 0 }));
	CHECK(writes.size() == 3);
}
