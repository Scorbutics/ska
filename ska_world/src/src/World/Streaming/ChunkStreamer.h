#pragma once
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <utility>
#include <vector>
#include "ChunkGeneration.h"
#include "ChunkGrid.h"

namespace ska {
	namespace streaming {
		// In blocks (the largest of the two axes) : a chunk is loaded within "load" of the player and leaves past "unload" (no
		// coming and going on a border) ; under "visible", the game would see it missing ; the chunks to write are wished within
		// "generate" (written in the background). "pending" : the chunks prepared at once
		struct Radii {
			int load = 20;
			int unload = 28;
			int visible = 12;
			int generate = 20;
			std::size_t pending = 2;
		};

		// A chunk being put on the map, a part at a time (a long staging in one step freezes a slow machine)
		class ChunkStaging {
		public:
			virtual ~ChunkStaging() = default;
			// The next part ; true : ready to be put on the map
			virtual bool advance() = 0;
			// Put on the map
			virtual void commit() = 0;
		};

		// What the game does with its chunks. "Data" : a chunk as prepared away from the game (its files decoded)
		template <class Data>
		class ChunkHost {
		public:
			virtual ~ChunkHost() = default;
			// Prepared away from the game, its result taken by prepared (with its request)
			virtual void request(std::uint64_t id, Coordinates c) = 0;
			virtual std::optional<std::pair<std::uint64_t, Data>> prepared() = 0;
			// Read at once
			virtual Data read(Coordinates c) = 0;
			virtual std::unique_ptr<ChunkStaging> stage(Coordinates c, Data data) = 0;
			// A chunk on the map leaves it
			virtual void unload(Coordinates c) = 0;
			// The chunks of the world, written as they are needed ; null : they are all there
			virtual ChunkGeneration* generation() { return nullptr; }
			// The order the chunks to write are wished in (given the nearest first)
			virtual void order(typename std::vector<Coordinates>::iterator, typename std::vector<Coordinates>::iterator) {}
			// A chunk wanted at once had to be written then
			virtual void writtenAtOnce(Coordinates, std::chrono::milliseconds) {}
		};

		// The chunks loaded around the player : prepared away from the game, then staged a part a step, one chunk at a time ; the
		// chunk the player stands in is loaded at once. The chunks far from the player leave.
		template <class Data>
		class ChunkStreamer {
		public:
			// "grid" : of the world entered (kept by the game, changed between leave and loadAround)
			ChunkStreamer(ChunkHost<Data>& host, const Grid& grid, Radii radii) : m_host(host), m_grid(grid), m_radii(radii) {}

			const std::set<Coordinates>& loaded() const { return m_loaded; }

			// The chunks around a block, loaded at once (a map entered)
			void loadAround(int x, int y) {
				for (const auto& c : m_grid.around(x, y, m_radii.load)) {
					loadNow(c);
				}
			}

			// Before entering a world at a block of it ("grid" : its own) : its chunks there are written (true). Else they are
			// wished, ahead of the others : asked again at each step until they are, the game going on
			bool await(ChunkGeneration* generation, const Grid& grid, int x, int y) {
				m_awaited.clear();
				if (generation == nullptr || !generation->awaitable()) {
					return true;
				}
				for (const auto& c : grid.around(x, y, m_radii.load)) {
					if (!generation->written(c)) {
						m_awaited.push_back(c);
					}
				}
				if (m_awaited.empty()) {
					return true;
				}
				m_host.order(m_awaited.begin(), m_awaited.end());
				generation->wish(m_awaited);
				generation->step();
				return false;
			}

			// All the chunks leave
			void leave() {
				while (!m_loaded.empty()) {
					unload(*m_loaded.begin());
				}
				// What is being prepared is for this world : thrown away when it comes
				m_pending.clear();
				m_awaited.clear();
				m_ready.clear();
				m_staging.reset();
			}

			// A step : the chunks to come around the player (its block), the ones to leave
			void update(int x, int y) {
				while (auto prepared = m_host.prepared()) {
					const auto found = m_pending.find(prepared->first);
					if (found != m_pending.end()) {
						m_ready.emplace(found->second, std::move(prepared->second));
						m_pending.erase(found);
					}
				}

				// Gone too far
				auto leaving = std::vector<Coordinates>{};
				for (const auto& c : m_loaded) {
					if (m_grid.distance(c, x, y) > m_radii.unload) {
						leaving.push_back(c);
					}
				}
				for (const auto& c : leaving) {
					unload(c);
				}
				for (auto it = m_ready.begin(); it != m_ready.end();) {
					it = m_grid.distance(it->first, x, y) > m_radii.unload ? m_ready.erase(it) : std::next(it);
				}

				// The chunk begun at the steps before goes on, a part a step, then it is put on the map
				auto busy = false;
				if (m_staging && !m_staging->complete) {
					busy = true;
					if (m_grid.distance(m_staging->at, x, y) > m_radii.unload) {
						m_staging.reset();
					} else {
						m_staging->complete = m_staging->parts->advance();
					}
				} else if (m_staging) {
					auto staged = std::move(*m_staging);
					m_staging.reset();
					if (m_grid.distance(staged.at, x, y) <= m_radii.unload) {
						commit(staged.at, *staged.parts);
						busy = true;
					}
				}

				// The chunks to write, the nearest first (those of a world about to be entered first of all : await)
				auto* generation = m_host.generation();
				if (generation != nullptr && m_awaited.empty()) {
					auto wishes = std::vector<Coordinates>{};
					const auto radius = generation->synchronous() ? m_radii.load : m_radii.generate;
					for (const auto& c : m_grid.around(x, y, radius)) {
						if (m_loaded.count(c) == 0 && !generation->written(c)) {
							wishes.push_back(c);
						}
					}
					// (Out of those to load, the game orders them)
					m_host.order(std::find_if(wishes.begin(), wishes.end(), [&](const auto& c) { return m_grid.distance(c, x, y) > m_radii.load; }), wishes.end());
					generation->wish(wishes);
					generation->step();
				}

				// To come, the nearest first
				for (const auto& c : m_grid.around(x, y, m_radii.load)) {
					if (m_loaded.count(c) != 0) {
						continue;
					}
					const auto visible = m_grid.distance(c, x, y) <= m_radii.visible;
					const auto here = m_grid.at(x, y) == c;
					// (A world written as it goes : a chunk once written. Not yet : the writer has it, the nearest first ; asked for now, its
					// files would be read before they are there. The one the player stands in is written at once, unless it is on its way
					// (awaitable : writing it here would freeze the game for seconds, the game goes on))
					if (generation != nullptr && !generation->written(c) && (!here || generation->awaitable())) {
						continue;
					}
					// The chunk the player stands in : now. The others in sight : prepared away from the game as the rest, loaded here at
					// once they would freeze a slow machine
					if (here) {
						loadNow(c);
						busy = true;
						continue;
					}
					const auto ready = m_ready.find(c);
					if (ready != m_ready.end()) {
						// One part of one chunk a step
						if (!busy && !m_staging) {
							auto data = std::move(ready->second);
							m_ready.erase(ready);
							m_staging = Staging{ c, m_host.stage(c, std::move(data)), false };
							busy = true;
						}
						continue;
					}
					const auto pending = std::any_of(m_pending.begin(), m_pending.end(), [&c](const auto& p) { return p.second == c; });
					if (!pending && !(m_staging && m_staging->at == c) && m_pending.size() < m_radii.pending) {
						const auto id = ++m_lastRequest;
						m_pending.emplace(id, c);
						m_host.request(id, c);
					}
				}
			}

			// A chunk not loaded, loaded at once, from where it is (being staged, prepared, or not yet)
			void loadNow(Coordinates c) {
				auto* generation = m_host.generation();
				if (generation != nullptr && !generation->written(c)) {
					const auto begin = std::chrono::steady_clock::now();
					generation->now(c);
					m_host.writtenAtOnce(c, std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - begin));
				}
				if (m_staging && m_staging->at == c) {
					auto staging = std::move(*m_staging);
					m_staging.reset();
					while (!staging.complete) {
						staging.complete = staging.parts->advance();
					}
					commit(c, *staging.parts);
					return;
				}
				for (auto it = m_pending.begin(); it != m_pending.end();) {
					it = it->second == c ? m_pending.erase(it) : std::next(it);
				}
				auto data = std::optional<Data>{};
				const auto ready = m_ready.find(c);
				if (ready != m_ready.end()) {
					data = std::move(ready->second);
					m_ready.erase(ready);
				} else {
					data = m_host.read(c);
				}
				const auto parts = m_host.stage(c, std::move(*data));
				while (!parts->advance()) {}
				commit(c, *parts);
			}

		private:
			struct Staging {
				Coordinates at;
				std::unique_ptr<ChunkStaging> parts;
				bool complete = false;
			};

			void commit(Coordinates c, ChunkStaging& parts) {
				parts.commit();
				m_loaded.insert(c);
			}

			void unload(Coordinates c) {
				if (m_loaded.erase(c) != 0) {
					m_host.unload(c);
				}
			}

			ChunkHost<Data>& m_host;
			const Grid& m_grid;
			Radii m_radii;
			std::set<Coordinates> m_loaded;
			// Asked for (by request id), prepared and not staged yet, being staged
			std::map<std::uint64_t, Coordinates> m_pending;
			std::map<Coordinates, Data> m_ready;
			std::optional<Staging> m_staging;
			// A world about to be entered : its chunks not written yet (await)
			std::vector<Coordinates> m_awaited;
			std::uint64_t m_lastRequest = 0;
		};
	}
}
