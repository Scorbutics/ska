#pragma once
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <exception>
#include <functional>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#else
#include <condition_variable>
#include <mutex>
#include <thread>
#endif

namespace ska {
	namespace jobs {
		using Bytes = std::vector<std::uint8_t>;

		// How the jobs of a Worker run. Background : away from the game (a thread natively, a web worker on the web). The two
		// others, in the game itself, the same work at the same moments every time (the fixed step runs) : OnPost, each job as it
		// is posted ; OnStep, one job at each call of step
		enum class Run { Background, OnPost, OnStep };

		namespace detail {
			inline std::atomic<bool>& Lockstep() {
				static auto lockstep = std::atomic<bool>{ std::getenv("SKA_JOBS") != nullptr && std::string{ std::getenv("SKA_JOBS") } == "lockstep" };
				return lockstep;
			}
			inline std::atomic<int>& Pending() {
				static auto pending = std::atomic<int>{ 0 };
				return pending;
			}
		}

		// The lockstep mode (SKA_JOBS=lockstep : the tests, never a normal play) : the jobs of the workers in the background are
		// waited for as they are posted, so what a step of the game asks is done within it, whatever the machine and the speed of
		// the game. In the order of their posts (the urgent ones first). Natively only : a web worker cannot be waited for
		inline bool lockstep() { return detail::Lockstep(); }
		inline void setLockstep(bool active) { detail::Lockstep() = active; }
		// The jobs of every worker posted and not done yet
		inline int pending() { return detail::Pending(); }

		// A serial worker : jobs done one after the other, their results taken by the game (poll). A job gives none, one or
		// several results (how far it is, then what it made). Header only, standard C++ : the plain C++ of a game and the modules
		// of its web workers can use it without the engine linked.
		//
		// Natively a job is Work::run, on the thread of the worker. The web has no thread : the job goes as bytes to a web worker
		// (a module of its own, Web::script), whose replies are read back in the page.
		template <class Job, class Result>
		class Worker {
		public:
			using Emit = std::function<void(Result)>;

			// The web worker that does the jobs (unused natively)
			struct Web {
				// The module ("world_worker.js"), its exported function that takes a job
				std::string script;
				std::string function;
				std::function<Bytes(const Job&)> encode;
				// A reply to a job : its result (none : nothing to give). "last" (true) : false when more replies come
				std::function<std::optional<Result>(const Job&, const std::uint8_t*, std::size_t, bool& last)> decode;
				// A first message ("setupFunction", none when empty), answered once the worker is ready : "setupReply" gives why it
				// cannot start ("" : it is ready)
				std::string setupFunction;
				std::function<Bytes()> setup;
				std::function<std::string(const std::uint8_t*, std::size_t)> setupReply;
				// How many jobs are sent to the worker at once (0 : all of them, it queues them) ; else the others wait in the page,
				// where they can still be replaced
				std::size_t atOnce = 0;
			};

			struct Work {
				// "stopping" : set when the worker is destroyed while the job runs on its thread (a long job looks at it) ; null when
				// the job runs in the game
				std::function<void(const Job&, const Emit&, const std::atomic<bool>* stopping)> run;
				Web web;
			};

			Worker(Work work, Run run) : m_state(std::make_shared<State>()), m_run(run) {
				m_state->work = std::move(work);
				if (m_run != Run::Background) {
					return;
				}
#ifdef __EMSCRIPTEN__
				auto& web = m_state->work.web;
				m_state->worker = emscripten_create_worker(web.script.c_str());
				if (!web.setupFunction.empty()) {
					auto message = web.setup ? web.setup() : Bytes{};
					auto* call = new std::shared_ptr<State>{ m_state };
					emscripten_call_worker(m_state->worker, web.setupFunction.c_str(), reinterpret_cast<char*>(message.data()),
						static_cast<int>(message.size()), &Worker::SetUp, call);
				} else {
					m_state->ready = true;
				}
#else
				m_thread = std::thread{ &Worker::Loop, m_state };
#endif
			}

			// The job running stops (when it looks at "stopping"), the others are forgotten
			~Worker() {
				{
					const auto lock = locked();
					detail::Pending() -= static_cast<int>(m_state->queued.size() + m_state->urgent.size());
					m_state->queued.clear();
					m_state->urgent.clear();
				}
#ifdef __EMSCRIPTEN__
				detail::Pending() -= static_cast<int>(m_state->sent);
				m_state->alive = false;
				if (m_state->worker != 0) {
					emscripten_destroy_worker(m_state->worker);
				}
#else
				if (m_thread.joinable()) {
					{
						const auto lock = std::lock_guard<std::mutex>{ m_state->mutex };
						m_state->stop = true;
					}
					m_state->stopping = true;
					m_state->wake.notify_all();
					m_thread.join();
				}
#endif
			}

			Worker(const Worker&) = delete;
			Worker& operator=(const Worker&) = delete;

			Run mode() const { return m_run; }

			void post(Job job) {
				if (m_run == Run::OnPost) {
					runHere(job);
					return;
				}
				{
					const auto lock = locked();
					m_state->queued.push_back(std::move(job));
					detail::Pending()++;
				}
				posted();
			}

			// Before every job waiting (the latest first)
			void urgent(Job job) {
				if (m_run == Run::OnPost) {
					runHere(job);
					return;
				}
				{
					const auto lock = locked();
					m_state->urgent.push_front(std::move(job));
					detail::Pending()++;
				}
				posted();
			}

			// The jobs waiting (not the urgent ones, nor the one running) are replaced by these
			void replace(std::vector<Job> jobs) {
				if (m_run == Run::OnPost) {
					for (const auto& job : jobs) {
						runHere(job);
					}
					return;
				}
				{
					const auto lock = locked();
					detail::Pending() += static_cast<int>(jobs.size()) - static_cast<int>(m_state->queued.size());
					m_state->queued.assign(std::make_move_iterator(jobs.begin()), std::make_move_iterator(jobs.end()));
				}
#ifndef __EMSCRIPTEN__
				m_state->wake.notify_all();
				keepStep();
#endif
			}

			// A step of the game : OnStep, the first job waiting is done ; the web, the jobs the worker can take are sent
			void step() {
				if (m_run == Run::OnStep) {
					if (auto job = m_state->next()) {
						runQueued(*job);
					}
					return;
				}
#ifdef __EMSCRIPTEN__
				if (m_run == Run::Background) {
					send();
				}
#endif
			}

			// A result, the oldest first ; none : no new one
			std::optional<std::pair<Job, Result>> poll() {
				const auto lock = locked();
				if (m_state->done.empty()) {
					return std::nullopt;
				}
				auto result = std::move(m_state->done.front());
				m_state->done.pop_front();
				return result;
			}

			// The game can wait for the jobs (not for a web worker : its replies come once the page has the hand back)
			bool canWait() const {
#ifdef __EMSCRIPTEN__
				return m_run != Run::Background;
#else
				return true;
#endif
			}

			// Waits for a result (true : poll gives one) ; false : none will come (nothing left to do), or the game cannot wait
			bool wait() {
#ifndef __EMSCRIPTEN__
				if (m_run == Run::Background) {
					auto lock = std::unique_lock<std::mutex>{ m_state->mutex };
					m_state->changed.wait(lock, [this] { return !m_state->done.empty() || m_state->idle(); });
					return !m_state->done.empty();
				}
#endif
				while (canWait() && m_state->done.empty()) {
					auto job = m_state->next();
					if (!job) {
						break;
					}
					runQueued(*job);
				}
				return !m_state->done.empty();
			}

			// Every job posted is done when it returns (their results kept for poll) : what the game asked in a step done within it,
			// whatever its speed. Not a web worker in the background (canWait)
			void finish() {
#ifndef __EMSCRIPTEN__
				if (m_run == Run::Background) {
					auto lock = std::unique_lock<std::mutex>{ m_state->mutex };
					m_state->changed.wait(lock, [this] { return m_state->idle(); });
					return;
				}
#endif
				while (canWait()) {
					auto job = m_state->next();
					if (!job) {
						return;
					}
					runQueued(*job);
				}
			}

			// A web worker : it answered its first message (true elsewhere)
			bool ready() const {
#ifdef __EMSCRIPTEN__
				return m_run != Run::Background || m_state->ready;
#else
				return true;
#endif
			}

			// A web worker : since when it works at what it was sent last ; none : it does nothing, or no web worker
			std::optional<std::chrono::steady_clock::time_point> busySince() const {
#ifdef __EMSCRIPTEN__
				if (m_state->sent > 0) {
					return m_state->since;
				}
#endif
				return std::nullopt;
			}

		private:
			struct State {
				Work work;
				std::deque<Job> queued;
				std::deque<Job> urgent;
				std::deque<std::pair<Job, Result>> done;

				std::optional<Job> take() {
					auto& from = urgent.empty() ? queued : urgent;
					if (from.empty()) {
						return std::nullopt;
					}
					auto job = std::move(from.front());
					from.pop_front();
					return job;
				}
#ifdef __EMSCRIPTEN__
				worker_handle worker = 0;
				bool ready = false;
				bool alive = true;
				std::size_t sent = 0;
				std::chrono::steady_clock::time_point since;

				std::optional<Job> next() { return take(); }
#else
				std::mutex mutex;
				std::condition_variable wake;
				std::condition_variable changed;
				bool running = false;
				bool stop = false;
				std::atomic<bool> stopping{ false };

				bool idle() const { return !running && queued.empty() && urgent.empty(); }
				// (Run in the game : no thread takes them)
				std::optional<Job> next() { return take(); }
#endif
			};

			static void Perform(State& state, const Job& job, const Emit& emit, const std::atomic<bool>* stopping) {
				try {
					state.work.run(job, emit, stopping);
				} catch (const std::exception& e) {
					std::cerr << "Worker : a job failed : " << e.what() << std::endl;
				}
			}

			void runQueued(const Job& job) {
				runHere(job);
				detail::Pending()--;
			}

			void runHere(const Job& job) {
				Perform(*m_state, job, [this, &job](Result result) { m_state->done.emplace_back(job, std::move(result)); }, nullptr);
			}

#ifdef __EMSCRIPTEN__
			struct Locked {};
			Locked locked() { return {}; }

			void posted() {
				if (m_state->work.web.atOnce == 0) {
					send();
				}
			}

			struct Call {
				std::shared_ptr<State> state;
				Job job;
			};

			static void Send(const std::shared_ptr<State>& state) {
				auto& web = state->work.web;
				while (state->ready && (web.atOnce == 0 || state->sent < web.atOnce)) {
					auto job = state->take();
					if (!job) {
						return;
					}
					auto message = web.encode(*job);
					state->sent++;
					state->since = std::chrono::steady_clock::now();
					// Released by the last reply
					auto* call = new Call{ state, std::move(*job) };
					emscripten_call_worker(state->worker, web.function.c_str(), reinterpret_cast<char*>(message.data()),
						static_cast<int>(message.size()), &Worker::Reply, call);
				}
			}

			void send() { Send(m_state); }

			static void SetUp(char* data, int size, void* argument) {
				const auto state = std::unique_ptr<std::shared_ptr<State>>{ static_cast<std::shared_ptr<State>*>(argument) };
				if (!(*state)->alive) {
					return;
				}
				auto& web = (*state)->work.web;
				const auto error = web.setupReply ? web.setupReply(reinterpret_cast<const std::uint8_t*>(data), static_cast<std::size_t>(size)) : std::string{};
				if (!error.empty()) {
					std::cerr << "Worker : " << web.script << " cannot start : " << error << std::endl;
					return;
				}
				(*state)->ready = true;
				if (web.atOnce == 0) {
					Send(*state);
				}
			}

			static void Reply(char* data, int size, void* argument) {
				auto* call = static_cast<Call*>(argument);
				auto& state = *call->state;
				if (!state.alive) {
					return;
				}
				auto last = true;
				try {
					if (auto result = state.work.web.decode(call->job, reinterpret_cast<const std::uint8_t*>(data), static_cast<std::size_t>(size), last)) {
						state.done.emplace_back(call->job, std::move(*result));
					}
				} catch (const std::exception& e) {
					std::cerr << "Worker : a reply of " << state.work.web.script << " : " << e.what() << std::endl;
				}
				if (last) {
					state.sent--;
					detail::Pending()--;
					delete call;
				}
			}
#else
			std::unique_lock<std::mutex> locked() {
				return std::unique_lock<std::mutex>{ m_state->mutex };
			}

			void posted() {
				m_state->wake.notify_all();
				keepStep();
			}

			// Lockstep : what was posted is done before going on
			void keepStep() {
				if (m_run != Run::Background || !lockstep()) {
					return;
				}
				auto lock = std::unique_lock<std::mutex>{ m_state->mutex };
				const auto jobs = m_state->queued.size() + m_state->urgent.size() + (m_state->running ? 1 : 0);
				if (jobs == 0) {
					return;
				}
				const auto begin = std::chrono::steady_clock::now();
				m_state->changed.wait(lock, [this] { return m_state->idle(); });
				std::cout << "Worker : lockstep, " << jobs << " job(s) waited for " << std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - begin).count() << " ms" << std::endl;
			}

			static void Loop(std::shared_ptr<State> state) {
				while (true) {
					auto job = std::optional<Job>{};
					{
						auto lock = std::unique_lock<std::mutex>{ state->mutex };
						state->wake.wait(lock, [&state] { return state->stop || !state->queued.empty() || !state->urgent.empty(); });
						if (state->stop) {
							return;
						}
						job = state->take();
						state->running = true;
					}
					Perform(*state, *job, [&state, &job](Result result) {
						{
							const auto lock = std::lock_guard<std::mutex>{ state->mutex };
							state->done.emplace_back(*job, std::move(result));
						}
						state->changed.notify_all();
					}, &state->stopping);
					{
						const auto lock = std::lock_guard<std::mutex>{ state->mutex };
						state->running = false;
						detail::Pending()--;
					}
					state->changed.notify_all();
				}
			}

			std::thread m_thread;
#endif

			std::shared_ptr<State> m_state;
			Run m_run;
		};
	}
}
