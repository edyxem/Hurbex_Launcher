// Closing Hurbex: the background queue and the network are stopped before anything they use goes
// away. Once stop() has returned, no job runs any more, and what is asked too late is dropped.
#include "BackgroundQueue.h"
#include "UiDispatcher.h"
#include "hurbex/adapters/WinHttpNetwork.h"

#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <chrono>
#include <stdexcept>
#include <thread>
#include <vector>

using namespace hurbex;

TEST_CASE("Background queue: a job runs, and its end comes back through the dispatcher") {
    UiDispatcher dispatcher;
    BackgroundQueue queue(dispatcher);
    std::atomic<bool> worked = false;
    bool done = false;
    queue.run([&worked] { worked = true; }, [&done] { done = true; });
    for (int i = 0; i < 500 && !done; ++i) {
        dispatcher.drain();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    CHECK(worked);
    CHECK(done);
}

TEST_CASE("Background queue: a job gives its answer, or the one planned when it fails") {
    UiDispatcher dispatcher;
    BackgroundQueue queue(dispatcher);
    std::vector<int> answers;
    queue.ask<int>([] { return 42; }, [&answers](int n) { answers.push_back(n); });
    queue.ask<int>([]() -> int { throw std::runtime_error("disk"); }, [&answers](int n) { answers.push_back(n); }, -1);
    for (int i = 0; i < 500 && answers.size() < 2; ++i) {
        dispatcher.drain();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    CHECK(answers == std::vector<int>{42, -1});
}

TEST_CASE("Background queue: stop waits for the job in progress and drops the others") {
    UiDispatcher dispatcher;
    BackgroundQueue queue(dispatcher);
    std::atomic<bool> started = false;
    std::atomic<bool> finished = false;
    std::atomic<int> others = 0;
    queue.run([&started, &finished] {
        started = true;
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        finished = true;
    });
    queue.run([&others] { ++others; });
    while (!started) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    queue.stop();
    CHECK(finished); // never cut in the middle: a save copy is whole, or not begun
    queue.run([&others] { ++others; }); // asked too late
    queue.stop();                       // a second time: nothing to do
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    CHECK(others == 0);
}

TEST_CASE("Network: once stopped, a request is dropped and nobody is called") {
    WinHttpNetwork network;
    network.stop();
    std::atomic<bool> answered = false;
    network.get("https://127.0.0.1:1/", {}, [&answered](HttpResponse) { answered = true; });
    network.stop();
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    CHECK_FALSE(answered);
}
