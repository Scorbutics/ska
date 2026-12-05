#include <doctest.h>
#include <chrono>
#include <thread>
#include <vector>
#include "Core/Jobs/FileBundle.h"
#include "Core/Jobs/Worker.h"

namespace {
	using Doubling = ska::jobs::Worker<int, int>;

	// Twice the job ; "slow" : as long as asked
	Doubling::Work Twice(std::vector<int>& order, int slow = 0) {
		auto work = Doubling::Work{};
		work.run = [&order, slow](const int& job, const Doubling::Emit& emit, const std::atomic<bool>*) {
			std::this_thread::sleep_for(std::chrono::milliseconds{ slow });
			order.push_back(job);
			emit(job * 2);
		};
		return work;
	}

	std::vector<int> Results(Doubling& worker) {
		auto results = std::vector<int>{};
		while (const auto done = worker.poll()) {
			results.push_back(done->second);
		}
		return results;
	}
}

TEST_CASE("[Worker] in the background, the jobs are done in their order, the urgent ones first") {
	auto order = std::vector<int>{};
	auto worker = Doubling{ Twice(order, 20), ska::jobs::Run::Background };
	worker.post(1);
	// (The first one taken before the others come)
	std::this_thread::sleep_for(std::chrono::milliseconds{ 5 });
	worker.post(2);
	worker.urgent(3);
	worker.finish();
	CHECK(Results(worker) == std::vector<int>{ 2, 6, 4 });
	CHECK(ska::jobs::pending() == 0);
}

TEST_CASE("[Worker] a result waited for ; none once nothing is left") {
	auto order = std::vector<int>{};
	auto worker = Doubling{ Twice(order, 5), ska::jobs::Run::Background };
	CHECK_FALSE(worker.wait());
	worker.post(4);
	CHECK(worker.wait());
	CHECK(Results(worker) == std::vector<int>{ 8 });
}

TEST_CASE("[Worker] the jobs waiting are replaced") {
	auto order = std::vector<int>{};
	auto worker = Doubling{ Twice(order), ska::jobs::Run::OnStep };
	worker.replace({ 1, 2 });
	worker.replace({ 3, 4 });
	CHECK(ska::jobs::pending() == 2);
	CHECK(Results(worker).empty());
	worker.step();
	CHECK(Results(worker) == std::vector<int>{ 6 });
	worker.finish();
	CHECK(Results(worker) == std::vector<int>{ 8 });
	CHECK(ska::jobs::pending() == 0);
}

TEST_CASE("[Worker] on post, done at once") {
	auto order = std::vector<int>{};
	auto worker = Doubling{ Twice(order), ska::jobs::Run::OnPost };
	worker.post(5);
	CHECK(Results(worker) == std::vector<int>{ 10 });
}

TEST_CASE("[Worker] lockstep : what is posted is done when post returns") {
	auto order = std::vector<int>{};
	ska::jobs::setLockstep(true);
	{
		auto worker = Doubling{ Twice(order, 5), ska::jobs::Run::Background };
		worker.post(1);
		CHECK(order == std::vector<int>{ 1 });
		worker.replace({ 2, 3 });
		CHECK(order == std::vector<int>{ 1, 2, 3 });
		CHECK(ska::jobs::pending() == 0);
	}
	ska::jobs::setLockstep(false);
}

TEST_CASE("[Worker] destroyed with jobs waiting : they are forgotten") {
	auto order = std::vector<int>{};
	{
		auto worker = Doubling{ Twice(order, 20), ska::jobs::Run::Background };
		for (auto k = 0; k < 50; k++) {
			worker.post(k);
		}
	}
	CHECK(order.size() < 50);
	CHECK(ska::jobs::pending() == 0);
}

TEST_CASE("[FileBundle] packed and read back") {
	const auto files = ska::jobs::FileBundle{ { "a/b", { 1, 2, 3 } }, { "c", {} } };
	const auto bytes = ska::jobs::PackBundle(files);
	CHECK(ska::jobs::UnpackBundle(bytes.data(), bytes.size()) == files);
	CHECK_THROWS(ska::jobs::UnpackBundle(bytes.data(), bytes.size() - 1));
}
