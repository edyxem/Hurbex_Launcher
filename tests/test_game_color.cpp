// Tests of the per-game colour (src/ui/logic/GameColor.cpp).
#include "hurbex/platforms/DemoPlatform.h"
#include "hurbex/ui/GameColor.h"

#include <catch2/catch_test_macros.hpp>

#include <set>

using namespace hurbex;

TEST_CASE("Colour: the same id always gives the same colour") {
    CHECK(gameColors("steam:570").accent == gameColors("steam:570").accent);
    CHECK(gameColors("steam:570").deep == gameColors("steam:570").deep);
    CHECK(stableHash("steam:570") == stableHash("steam:570"));
    // FNV-1a reference values: the hash must not change between versions of Hurbex.
    CHECK(stableHash("") == 2166136261U);
    CHECK(stableHash("a") == 0xe40c292cU);
}

TEST_CASE("Colour: HSL to RGB matches the CSS formula") {
    CHECK(hslToRgb(0, 1, 0.5) == Rgb{255, 0, 0});
    CHECK(hslToRgb(120, 1, 0.5) == Rgb{0, 255, 0});
    CHECK(hslToRgb(240, 1, 0.5) == Rgb{0, 0, 255});
    CHECK(hslToRgb(0, 0, 1) == Rgb{255, 255, 255});
    CHECK(hslToRgb(360, 1, 0.5) == Rgb{255, 0, 0}); // 360 degrees = 0 degrees
    CHECK(toHex(Rgb{255, 8, 171}) == "#ff08ab");
}

TEST_CASE("Colour: demo games get varied colours, deep is darker than accent") {
    std::set<std::string> accents;
    for (const auto& g : DemoPlatform{}.detect()) {
        const auto colours = gameColors(g.id);
        CHECK(luminance(colours.deep) < luminance(colours.accent));
        CHECK(luminance(colours.accent) < 200.0); // calm colours, never close to white
        accents.insert(toHex(colours.accent));
    }
    CHECK(accents.size() >= 45); // 50 games: almost all different
}

#include "hurbex/ui/AnimationLevel.h"

TEST_CASE("Animations setting: read, write and cycle") {
    CHECK(parseAnimationLevel("full") == AnimationLevel::Full);
    CHECK(parseAnimationLevel("reduced") == AnimationLevel::Reduced);
    CHECK(parseAnimationLevel("none") == AnimationLevel::None);
    CHECK(parseAnimationLevel("") == AnimationLevel::Full);       // new installation
    CHECK(parseAnimationLevel("garbage") == AnimationLevel::Full); // broken value
    for (const auto level : {AnimationLevel::Full, AnimationLevel::Reduced, AnimationLevel::None}) {
        CHECK(parseAnimationLevel(toString(level)) == level); // round-trip through the database
    }
    CHECK(nextAnimationLevel(AnimationLevel::Full) == AnimationLevel::Reduced);
    CHECK(nextAnimationLevel(AnimationLevel::None) == AnimationLevel::Full);
    CHECK(ambientSeconds(AnimationLevel::Full) == 0.6F);
    CHECK(ambientSeconds(AnimationLevel::None) == 0.0F);
}

#include "hurbex/ui/GameSleep.h"

TEST_CASE("Sleep during a game: sleep on the first game, wake after the last") {
    GameSleepPolicy policy;
    using Action = GameSleepPolicy::Action;
    CHECK(policy.gameStarted() == Action::Sleep);
    CHECK(policy.sleeping());
    CHECK(policy.gameStarted() == Action::None); // a second game at the same time
    CHECK(policy.gameEnded() == Action::None);   // one game still running
    CHECK(policy.sleeping());
    CHECK(policy.gameEnded() == Action::Wake);
    CHECK_FALSE(policy.sleeping());
    CHECK(policy.gameEnded() == Action::Wake); // an extra end (never started): harmless
    CHECK(policy.runningGames() == 0);

    CHECK(policy.gameStarted() == Action::Sleep);
    policy.wokenByPlayer(); // opened from the taskbar during the game
    CHECK_FALSE(policy.sleeping());
    CHECK(policy.gameEnded() == Action::Wake); // still brought back at the end

    // Opened during the game, then minimised again: asleep again, once.
    CHECK(policy.minimisedByPlayer() == Action::None); // no game runs: only minimised
    CHECK(policy.gameStarted() == Action::Sleep);
    CHECK(policy.minimisedByPlayer() == Action::None); // asleep already
    policy.wokenByPlayer();
    CHECK(policy.minimisedByPlayer() == Action::Sleep);
    CHECK(policy.sleeping());
    CHECK(policy.gameEnded() == Action::Wake);

    // A launch cancelled in the store does not count: the next game puts Hurbex to sleep again.
    GameSleepPolicy cancelled;
    CHECK(cancelled.gameStarted() == Action::Sleep);
    cancelled.wokenByPlayer();
    cancelled.launchAbandoned();
    CHECK(cancelled.runningGames() == 0);
    CHECK(cancelled.gameStarted() == Action::Sleep);

    GameSleepPolicy off(false);
    CHECK(off.gameStarted() == Action::None);
    CHECK(off.minimisedByPlayer() == Action::None);
    CHECK(off.gameEnded() == Action::None);
}

TEST_CASE("Sleep during a game: opened again to start a second game, asleep again") {
    GameSleepPolicy policy;
    using Action = GameSleepPolicy::Action;
    CHECK(policy.gameStarted() == Action::Sleep);
    policy.wokenByPlayer(); // the player comes back to Hurbex, the first game still runs
    CHECK(policy.gameStarted() == Action::Sleep);
    CHECK(policy.sleeping());
    CHECK(policy.runningGames() == 2);
    CHECK(policy.gameEnded() == Action::None); // either game: the other one still runs
    CHECK(policy.sleeping());
    CHECK(policy.gameEnded() == Action::Wake);
}

#include "hurbex/ui/Screen.h"

TEST_CASE("Screens: names round-trip, Back goes to the right parent") {
    for (const Screen s : kAllScreens) {
        CHECK(screenFromKey(screenKey(s)) == s);
    }
    CHECK_FALSE(screenFromKey("wishlist")); // comes in v1.2, not a screen yet
    CHECK(parentScreen(Screen::Game) == Screen::Home);
    CHECK(parentScreen(Screen::Platforms) == Screen::Settings);
    CHECK(showsHeader(Screen::Home));
    CHECK(showsHeader(Screen::Stats));
    CHECK(showsHeader(Screen::Friends));
    CHECK_FALSE(showsHeader(Screen::Game));
    CHECK_FALSE(showsHeader(Screen::Settings));
    CHECK_FALSE(showsHeader(Screen::Welcome));
}

#include "hurbex/ui/Format.h"

TEST_CASE("Card decorator: gradient without cover, the cover file with forward slashes") {
    CHECK(cardDecorator("steam:620", "").starts_with("linear-gradient(160deg, #"));
    CHECK(cardDecorator("steam:620", "C:\\Users\\Jean Dupont\\covers\\a.tga") ==
          "rounded-picture(\"C:/Users/Jean Dupont/covers/a.tga\")");
}

TEST_CASE("Card reflection: the cover's reflection file, else the game's dark colour fading out") {
    const GameColors colours = gameColors("steam:620");
    // With a cover: its reflection drawn in advance fills the reflection.
    CHECK(cardReflection(true, "C:\\covers\\r.tga", colours) == "image(\"C:/covers/r.tga\" fill)");
    // Its reflection is not made yet: nothing (never the dark colour under a real cover).
    CHECK(cardReflection(true, "", colours) == "none");
    // Without a cover: the old gradient, nothing to mirror.
    const std::string deep = toHex(colours.deep);
    CHECK(cardReflection(false, "", colours) == "vertical-gradient(" + deep + "59 " + deep + "00)");
}

TEST_CASE("Home background: a sharp copy at the top across the width, anything else fills") {
    CHECK(backdropDecorator("C:\\covers\\backdrop-a.jpg") == "image(\"C:/covers/backdrop-a.jpg\" contain center top)");
    CHECK(backdropDecorator("C:\\covers\\soft-a.tga") == "image(\"C:/covers/soft-a.tga\" cover)");
    // Only the sharp copy leaves the rest of the window black (home.rcss, .backdrop.contain).
    CHECK(backdropFillsWidth("C:/covers/backdrop-a.jpg"));
    CHECK(backdropFillsWidth("C:/covers/backdrop-a.JPG"));
    CHECK_FALSE(backdropFillsWidth("C:/covers/soft-a.tga"));
    CHECK_FALSE(backdropFillsWidth(".jpg"));
}

TEST_CASE("Format: capital tags keep the accents") {
    CHECK(upperTag("Démo") == "DÉMO");
    CHECK(upperTag("à finir · ça") == "À FINIR · ÇA");
    CHECK(upperTag("Steam") == "STEAM");
    CHECK(upperTag("") == "");
}

TEST_CASE("Format: durations, sizes and days, in French and English") {
    using namespace std::chrono_literals;
    const Units fr{"h", "min", "Go", "Mo"};
    const Units en{"h", "min", "GB", "MB"};
    CHECK(formatDuration(45min, fr) == "45 min");
    CHECK(formatDuration(2h + 5min + 40s, fr) == "2 h 05 min");
    CHECK(formatDuration(0s, en) == "0 min");
    CHECK(formatHours(78h + 59min) == "78");
    CHECK(formatSize(41'231'686'042ULL, "fr", fr) == "38,4 Go");
    CHECK(formatSize(41'231'686'042ULL, "en", en) == "38.4 GB");
    CHECK(formatSize(820ULL * 1024 * 1024, "fr", fr) == "820 Mo");
    const auto t0 = std::chrono::system_clock::time_point(1000h);
    CHECK(daysBetween(t0, t0 + 73h) == 3);
    CHECK(daysBetween(t0 + 5h, t0) == 0);
    CHECK(isFrench("fr"));
    CHECK_FALSE(isFrench("en"));
    CHECK(formatDateTime(t0, "fr").size() == 16); // dd/mm/yyyy hh:mm
    CHECK(formatDateTime(t0, "en")[4] == '-');    // yyyy-mm-dd hh:mm
}

#include "hurbex/ui/SettingValues.h"

TEST_CASE("Settings values: switches, volume, language") {
    using namespace hurbex::settings;
    CHECK(readSwitch(std::string("on"), false));
    CHECK_FALSE(readSwitch(std::string("off"), true));
    CHECK(readSwitch(std::string("1"), false));
    CHECK(readSwitch(std::nullopt, true));            // never set: default
    CHECK_FALSE(readSwitch(std::string("maybe"), false)); // broken value: default
    CHECK(writeSwitch(true) == "on");
    CHECK(readVolume(std::string("80")) == 80);
    CHECK(readVolume(std::string("140")) == 100);
    CHECK(readVolume(std::string("-5")) == 0);
    CHECK(readVolume(std::string("loud")) == 50);
    CHECK(readVolume(std::nullopt) == 50);
    CHECK(readLanguage(std::string("en"), "fr") == "en");
    CHECK(readLanguage(std::string("de"), "fr") == "fr");
    CHECK(readLanguage(std::nullopt, "en") == "en");
}

#include "hurbex/ui/SettingValues.h"

TEST_CASE("Menu music: off until the player turns it on") {
    using namespace settings;
    CHECK_FALSE(kMusicOnByDefault);
    CHECK_FALSE(readSwitch(std::nullopt, kMusicOnByDefault)); // never set: no music
    CHECK(readSwitch(std::string("on"), kMusicOnByDefault));  // turned on in Settings
    CHECK_FALSE(readSwitch(std::string("off"), kMusicOnByDefault));
}

TEST_CASE("Spine of a book: its two colours, and the middle of its cover when it has one") {
    const GameColors colours{.accent = {200, 40, 30}, .deep = {40, 10, 8}};
    CHECK(spineDecorator("", colours) == "linear-gradient(180deg, #c8281e 0%, #280a08 55%, #c8281e 100%)");
    CHECK(spineDecorator("C:\\covers\\a.jpg", colours).ends_with(", rounded-picture(\"C:/covers/a.jpg\")"));
}
