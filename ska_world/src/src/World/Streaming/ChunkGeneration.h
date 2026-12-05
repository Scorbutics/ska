#pragma once
#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <set>
#include <utility>
#include <vector>
#include "Core/Jobs/Worker.h"
#include "ChunkGrid.h"

namespace ska {
	namespace streaming {
		// The chunks of a world written as the player comes near them : in the background (a thread natively, a web worker : its
		// replies are waited for by who streams, a chunk wanted at once all the same is written in the page), else in the steps of
		// the game, one a step (the fixed step runs : the same chunks at the same steps every time). The game gives the writer.
		class ChunkGeneration {
		public:
			using Writing = jobs::Worker<Coordinates, bool>;

			struct Source {
				// The files of a chunk are there (looked at from the game, and by the writer in the background)
				std::function<bool(Coordinates)> written;
				// Writes a chunk (nothing when it is written) ; "stopping" : as Worker::Work::run. An error : told, the chunk counted as
				// written (its map is then missing). False : stopped before it was written
				std::function<bool(Coordinates, const std::atomic<bool>* stopping)> write;
				// The web worker that writes the chunks : its replies leave their files where "written" finds them
				Writing::Web web;
			};

			ChunkGeneration(Source source, bool synchronous) :
				m_source(std::move(source)), m_synchronous(synchronous),
				m_worker(Work(m_source), synchronous ? jobs::Run::OnStep : jobs::Run::Background) {
			}

			bool synchronous() const { return m_synchronous; }

			// The files of a chunk are there
			bool written(Coordinates c) {
				drain();
				if (m_written.count(c) != 0) {
					return true;
				}
				if (m_absent.count(c) != 0) {
					return false;
				}
				// Written before (by an earlier game)
				if (m_source.written(c)) {
					m_written.insert(c);
					return true;
				}
				m_absent.insert(c);
				return false;
			}

			// A chunk not there yet can be waited for : it comes while the game goes on (the web : its worker is up). Else it is
			// written at once (now)
			bool awaitable() const {
				// (A worker that no longer answers : not waited for ever)
				constexpr auto Patience = std::chrono::seconds{ 120 };
				if (m_worker.canWait() || !m_worker.ready()) {
					return false;
				}
				const auto since = m_worker.busySince();
				return !since || std::chrono::steady_clock::now() - *since < Patience;
			}

			// The chunks to write, the most urgent first (replaces the wishes before)
			void wish(const std::vector<Coordinates>& chunks) {
				auto missing = std::vector<Coordinates>{};
				for (const auto& c : chunks) {
					if (!written(c)) {
						missing.push_back(c);
					}
				}
				m_worker.replace(std::move(missing));
			}

			// A chunk to write again (its files broken : its marker removed) : not known as written any more
			void forget(Coordinates c) {
				drain();
				m_written.erase(c);
				m_absent.erase(c);
			}

			// A chunk written now (waits for the writer in the background ; a web worker cannot be waited for : written here)
			void now(Coordinates c) {
				if (written(c)) {
					return;
				}
				if (!m_synchronous && m_worker.canWait()) {
					m_worker.urgent(c);
					while (!written(c) && m_worker.wait()) {}
					return;
				}
				m_source.write(c, nullptr);
				m_written.insert(c);
			}

			// A step of the game : synchronous, the first chunk wished written ; the web, the next one sent to the worker
			void step() {
				drain();
				m_worker.step();
				drain();
			}

			// Every chunk wished is written when it returns (Worker::finish)
			void finish() {
				m_worker.finish();
				drain();
			}

		private:
			static Writing::Work Work(const Source& source) {
				auto work = Writing::Work{};
				work.run = [write = source.write](const Coordinates& c, const Writing::Emit& emit, const std::atomic<bool>* stopping) {
					if (write(c, stopping)) {
						emit(true);
					}
				};
				work.web = source.web;
				work.web.atOnce = 1;
				return work;
			}

			void drain() {
				while (const auto done = m_worker.poll()) {
					m_written.insert(done->first);
				}
			}

			Source m_source;
			bool m_synchronous;
			std::set<Coordinates> m_written;
			// Looked for and not there : only this writer writes it from now on (a look at the files costs the web tens of
			// microseconds, and was made for each chunk to come, at each step)
			std::set<Coordinates> m_absent;
			Writing m_worker;
		};
	}
}
