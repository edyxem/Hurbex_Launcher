// Tests of the activity lines: which ones (src/services/sessions/RecentNews.cpp), their sentence
// (src/ui/logic/NewsText.cpp) and the "finished" mark (src/core/PlayNews.cpp).
#include "MemoryStorage.h"
#include "hurbex/sessions/RecentNews.h"
#include "hurbex/ui/NewsText.h"

#include <catch2/catch_test_macros.hpp>

using namespace hurbex;
using namespace std::chrono_literals;

namespace {

const Clock::time_point kDay0 = Clock::time_point(std::chrono::sys_days(std::chrono::year(2026) / 11 / 2)) + 18h;

Session session(const GameId& game, int day, std::chrono::minutes length) {
    Session s;
    s.game = game;
    s.start = kDay0 + std::chrono::days(day);
    s.end = s.start + length;
    return s;
}

std::vector<NewsKind> kinds(const std::vector<PlayNews>& news) {
    std::vector<NewsKind> out;
    for (const auto& n : news) {
        out.push_back(n.kind);
    }
    return out;
}

} // namespace

TEST_CASE("News: one line per session, the most interesting one, newest first") {
    using enum NewsKind;
    // Every other day: no streak, so no badge in the list.
    const std::vector<Session> sessions = {
        session("a", 0, 60min),  // first
        session("a", 2, 90min),  // longer, but too early to be a record
        session("a", 4, 20min),
        session("a", 6, 100min), // record
        session("a", 8, 0min),   // closed at once: nothing
        session("a", 10, 230min), // 8 h 20 in all: record again
        session("a", 12, 110min), // 10 h 10: a round number
    };
    const auto news = recentNews(sessions, {}, 20);
    CHECK(kinds(news) == std::vector{Hours, Record, Record, Played, Played, Started});
    CHECK(news[0].time == 10h);
    CHECK(news[1].time == 230min);
    CHECK(recentNews(sessions, {}, 2).size() == 2);
    CHECK(recentNews({}, {}, 5).empty());
}

TEST_CASE("News: a very long session tells the highest number of hours only") {
    const auto news = recentNews({session("a", 0, 30h)}, {}, 20);
    REQUIRE(!news.empty());
    int hoursLines = 0;
    for (const auto& n : news) {
        if (n.kind == NewsKind::Hours) {
            ++hoursLines;
            CHECK(n.time == 25h);
        }
    }
    CHECK(hoursLines == 1);
}

TEST_CASE("News: finished games and badges come at their date, hidden games never") {
    std::vector<Session> sessions = {session("a", 0, 30min), session("a", 2, 250min), session("secret", 4, 30min)};
    const std::map<GameId, Clock::time_point> finished = {{"a", kDay0 + std::chrono::days(3)},
                                                          {"secret", kDay0 + std::chrono::days(5)}};
    const auto news = recentNews(sessions, finished, 20, {}, [](const GameId& id) { return id == "secret"; });
    int badges = 0;
    for (const auto& n : news) {
        CHECK(n.game != "secret");
        if (n.kind == NewsKind::Badge) {
            ++badges;
            CHECK(n.badge == "marathon"); // 4 h in a row
            CHECK(n.at == sessions[1].end);
        }
    }
    CHECK(badges == 1);
    REQUIRE(!news.empty());
    CHECK(news[0].kind == NewsKind::Finished);
    CHECK(news[0].game == "a");

    // 30 sessions later the badge is old news.
    for (int i = 0; i < 30; ++i) {
        sessions.push_back(session("a", 10 + 2 * i, 5min));
    }
    for (const auto& n : recentNews(sessions, {}, 100)) {
        CHECK(n.kind != NewsKind::Badge);
    }
}

TEST_CASE("News: the finished mark is kept, taken away, and a damaged one is ignored") {
    hurbex::test::MemoryStorage storage;
    CHECK(!finishedAt(storage, "a"));
    setFinished(storage, "a", kDay0);
    CHECK(finishedAt(storage, "a") == kDay0);
    CHECK(!finishedAt(storage, "b"));
    setFinished(storage, "a", std::nullopt);
    CHECK(!finishedAt(storage, "a"));
    storage.setSetting("game.a.finished", "12abc");
    CHECK(!finishedAt(storage, "a"));
}

TEST_CASE("News: the sentences") {
    const auto tr = [](const std::string& key) -> std::string {
        if (key == "news.played") return "a joué {time} à {game}";
        if (key == "news.hours") return "a passé {time} sur {game}";
        if (key == "news.badge") return "a débloqué le badge {badge}";
        if (key == "units.hour") return "h";
        if (key == "units.minute") return "min";
        return key;
    };
    CHECK(newsText(NewsKind::Played, "Iron {time}", "", 125min, tr) == "a joué 2 h 05 min à Iron {time}");
    CHECK(newsText(NewsKind::Hours, "Iron Vale", "", 50h, tr) == "a passé 50 h sur Iron Vale");
    CHECK(newsText(NewsKind::Badge, "", "night_owl", 0s, tr) == "a débloqué le badge profile.badge_night_owl");
}
