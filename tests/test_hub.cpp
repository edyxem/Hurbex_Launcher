#include "hurbex/hub/Captures.h"
#include "hurbex/hub/SteamNews.h"

#include "TempDir.h"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <fstream>

using namespace hurbex;

namespace {

void touch(const std::filesystem::path& file, std::chrono::seconds age) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file) << "x";
    std::filesystem::last_write_time(file, std::filesystem::file_time_type::clock::now() - age);
}

} // namespace

TEST_CASE("Hub: a Steam game id gives its app id, other ids give none") {
    REQUIRE(steamAppId("steam:208650") == "208650");
    REQUIRE_FALSE(steamAppId("epic:Fortnite").has_value());
    REQUIRE_FALSE(steamAppId("steam:").has_value());
    REQUIRE_FALSE(steamAppId("steam:12ab").has_value());
}

TEST_CASE("Hub: a Game Bar capture belongs to the game its name starts with") {
    REQUIRE(gameBarFileMatches("Genshin Impact 2026-11-30 21-05-12.png", "Genshin Impact"));
    REQUIRE(gameBarFileMatches("genshin-impact Screenshot 2026.11.30.png", "Genshin Impact")); // case, punctuation
    REQUIRE_FALSE(gameBarFileMatches("Notepad 2026-11-30.png", "Genshin Impact"));
    REQUIRE_FALSE(gameBarFileMatches("Go fishing.png", "Go")); // too short a name would take every file
}

TEST_CASE("Hub: captures of a Steam game and of the Game Bar, newest first") {
    const test::TempDir dir;
    const auto account = dir.path() / "steam" / "userdata" / "1234";
    const auto steamShots = account / "760" / "remote" / "208650" / "screenshots";
    touch(steamShots / "old.jpg", std::chrono::hours(48));
    touch(steamShots / "thumbnails" / "old.jpg", std::chrono::hours(48)); // Steam's own thumbnails: left out
    touch(account / "760" / "remote" / "570" / "screenshots" / "other-game.jpg", std::chrono::hours(1));
    const auto gameBar = dir.path() / "Videos" / "Captures";
    touch(gameBar / "Batman Arkham Knight 2026-11-30 21-05-12.png", std::chrono::hours(2));
    touch(gameBar / "Batman Arkham Knight clip.mp4", std::chrono::hours(1)); // a video, not a picture
    touch(gameBar / "Notepad 2026-11-30.png", std::chrono::hours(1));

    Game game;
    game.id = "steam:208650";
    game.name = "Batman: Arkham Knight";
    const auto found = findCaptures(game, CaptureFolders{{account}, gameBar});
    REQUIRE(found.size() == 2);
    REQUIRE(found[0].file.filename() == "Batman Arkham Knight 2026-11-30 21-05-12.png"); // the newest
    REQUIRE(found[1].file.filename() == "old.jpg");
    REQUIRE(capturesFolder(found) == gameBar);
    REQUIRE(capturesFolder({}).empty());
}

TEST_CASE("Hub: the Steam news request asks the game's announcements only") {
    const std::string url = steamNewsUrl("208650", 3);
    REQUIRE(url.starts_with("https://api.steampowered.com/ISteamNews/GetNewsForApp/v2/?appid=208650"));
    REQUIRE(url.find("count=3") != std::string::npos);
    REQUIRE(url.find("feeds=steam_community_announcements") != std::string::npos);
}

TEST_CASE("Hub: Steam news keep titled https items only, with their date") {
    const auto items = parseSteamNews(R"({"appnews":{"appid":208650,"newsitems":[
        {"title":"Patch 1.2","url":"https://store.steampowered.com/news/app/208650/view/1","date":1764547200},
        {"title":"Old link","url":"http://example.com/a","date":1764547200},
        {"title":"","url":"https://store.steampowered.com/news/2","date":1764547200},
        {"title":"No date","url":"https://store.steampowered.com/news/3"}]}})");
    REQUIRE(items.size() == 2);
    REQUIRE(items[0].title == "Patch 1.2");
    REQUIRE(items[0].date == std::chrono::system_clock::time_point(std::chrono::seconds(1764547200)));
    REQUIRE(items[1].title == "No date");
    REQUIRE(parseSteamNews("not json").empty());
    REQUIRE(parseSteamNews(R"({"appnews":{}})").empty());
}
