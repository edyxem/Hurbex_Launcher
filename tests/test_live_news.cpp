// Tests of the live connection's rules (src/services/social/LiveNews.cpp): when to open it, when to
// try again, what to believe. The connection is a fake, nothing goes on the network.
#include "FakeNetwork.h"
#include "FakeSecretStore.h"
#include "hurbex/social/LiveNews.h"

#include <catch2/catch_test_macros.hpp>

#include <deque>
#include <memory>
#include <string>
#include <vector>

using namespace hurbex;
using namespace std::chrono_literals;

namespace {

std::string session(const std::string& id) {
    return R"({"access_token":"token-)" + id + R"(","refresh_token":"R","expires_at":9000,"user":{"id":")" + id + R"(","email":"a@example.com"}})";
}

struct FakeLive final : ILiveConnection {
    std::vector<std::string> opened; // address + token
    std::vector<LiveListener> listeners;
    int closed = 0;
    void open(const std::string& url, const HttpHeaders& headers, LiveListener listener) override {
        opened.push_back(url + " " + headers.at(0).first + ": " + headers.at(0).second);
        listeners.push_back(std::move(listener));
    }
    void close() override { ++closed; }
};

struct Setup {
    test::FakeNetwork network;
    test::FakeSecretStore store;
    AccountService accounts{network, store, AccountConfig{"https://demo.supabase.co", "anon", [] { return std::int64_t{1000}; }}};
    std::deque<std::function<void()>> ui;
    FakeLive connection;
    std::chrono::seconds wake{0};
    int asked = 0;
    double luck = 0.0;
    Clock::time_point clock{5000s};
    std::unique_ptr<LiveNews> news;

    explicit Setup(const std::string& server = "https://server.example") {
        news = std::make_unique<LiveNews>(connection, accounts,
                                          LiveNewsConfig{.serverUrl = server,
                                                         .onUi = [this](std::function<void()> work) { ui.push_back(std::move(work)); },
                                                         .wakeAfter = [this](std::chrono::seconds s) { wake = s; },
                                                         .changed = [this] { ++asked; },
                                                         .now = [this] { return clock; },
                                                         .chance = [this] { return luck; }});
        signIn("aya");
    }
    void signIn(const std::string& id) {
        store.save(session(id));
        accounts.restore();
    }
    void run() {
        while (!ui.empty()) {
            auto work = std::move(ui.front());
            ui.pop_front();
            work();
        }
    }
    void follow(bool wanted = true) {
        news->follow(wanted);
        run();
    }
    void open() {
        connection.listeners.back().opened();
        run();
    }
    std::chrono::seconds cut(int why = 0) {
        connection.listeners.back().ended(why);
        run();
        return wake;
    }
    void retry() {
        news->retry();
        run();
    }
};

} // namespace

TEST_CASE("Live news: opened once signed in, the token in a header, never in the address") {
    Setup s;
    s.follow(false);
    CHECK(s.connection.opened.empty());
    s.follow();
    s.follow(); // called at each change
    CHECK(s.connection.opened == std::vector<std::string>{"https://server.example/v1/live Authorization: Bearer token-aya"});
    CHECK_FALSE(s.news->connected());
    s.open();
    CHECK(s.news->connected());
    CHECK(s.asked == 1); // what happened before we were listening

    Setup none("");
    none.follow();
    CHECK(none.connection.opened.empty()); // no server: Hurbex works as before
}

TEST_CASE("Live news: 'changed' makes Hurbex ask, anything else is ignored") {
    Setup s;
    s.follow();
    s.open();
    s.asked = 0;
    s.connection.listeners[0].heard(R"({"type":"changed","what":"presence"})");
    s.connection.listeners[0].heard(R"({"type":"changed","what":"something new"})");
    CHECK(s.asked == 0); // on the network thread: nothing yet
    s.run();
    CHECK(s.asked == 2);
    for (const char* odd : {"", "changed", "[]", "null", "{\"type\":5}", "{\"type\":\"other\"}", "{\"type\":\"changed\""}) {
        s.connection.listeners[0].heard(odd);
    }
    s.run();
    CHECK(s.asked == 2);
}

TEST_CASE("Live news: a cut connection is opened again, less and less often, and not all together") {
    Setup s;
    s.follow();
    s.open();
    CHECK(s.cut() == 4s);
    CHECK_FALSE(s.news->connected());
    s.follow(); // a change meanwhile does not hurry it
    CHECK(s.connection.opened.size() == 1);
    s.retry();
    CHECK(s.connection.opened.size() == 2);
    CHECK(s.cut() == 8s);
    s.retry();
    s.luck = 1.0;
    CHECK(s.cut(503) == 24s); // 16 s, and half more
    s.luck = 0.0;
    for (int i = 0; i < 12; ++i) {
        s.retry();
        s.cut();
    }
    CHECK(s.wake == 600s);

    s.retry();
    s.open(); // opens, and breaks at once: not better
    s.clock += 2s;
    CHECK(s.cut() == 600s);
    s.retry();
    s.open();
    s.clock += 2min; // a good one
    CHECK(s.cut() == 4s);
}

TEST_CASE("Live news: refused or replaced, Hurbex does not insist") {
    for (const int why : {401, 429, 404, 1008, 4000}) {
        Setup s;
        s.follow();
        INFO(why);
        CHECK(s.cut(why) == 600s);
    }
}

TEST_CASE("Live news: signing out closes it; another account gets its own") {
    Setup s;
    s.follow();
    s.open();
    s.asked = 0;
    s.follow(false);
    CHECK(s.connection.closed == 1);
    CHECK_FALSE(s.news->connected());
    s.connection.listeners[0].heard(R"({"type":"changed"})"); // was already on its way
    s.connection.listeners[0].ended(0);
    s.run();
    CHECK(s.asked == 0);
    CHECK(s.wake == 0s);
    s.retry(); // the alarm of before
    CHECK(s.connection.opened.size() == 1);

    s.follow();
    s.signIn("bob");
    s.follow();
    CHECK(s.connection.closed == 2);
    CHECK(s.connection.opened.back() == "https://server.example/v1/live Authorization: Bearer token-bob");
}

TEST_CASE("Live news: Hurbex closes while something is on its way") {
    Setup s;
    s.follow();
    s.open();
    const LiveListener late = s.connection.listeners[0];
    late.heard(R"({"type":"changed"})");
    s.news.reset();
    CHECK(s.connection.closed == 1);
    late.ended(0);
    s.run(); // nothing is touched any more
    CHECK(s.asked == 1);
}
