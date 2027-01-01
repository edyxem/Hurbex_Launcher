#include "FakePlatform.h"
#include "MemoryStorage.h"
#include "hurbex/core/Events.h"
#include "hurbex/library/LibraryService.h"

#include <catch2/catch_test_macros.hpp>

using namespace hurbex;

namespace {
struct Fixture {
    PlatformRegistry reg;
    test::MemoryStorage storage;
    EventBus bus;
    test::FakePlatform* steam = nullptr;
    LibraryService library{reg, storage, bus};

    Fixture() {
        auto p = std::make_unique<test::FakePlatform>(PlatformId::Steam);
        steam = p.get();
        reg.add(std::move(p));
    }
};
} // namespace

TEST_CASE("Library: new games, removed games, player choices kept") {
    Fixture f;
    int detected = 0;
    int removed = 0;
    f.bus.subscribe<events::JeuDetecte>([&](const auto&) { ++detected; });
    f.bus.subscribe<events::JeuRetire>([&](const auto&) { ++removed; });

    f.steam->games = {test::FakePlatform::game(PlatformId::Steam, "1", "Zeta"),
                      test::FakePlatform::game(PlatformId::Steam, "2", "Alpha")};
    f.library.refresh();
    CHECK(detected == 2);
    CHECK(f.library.games().front().name == "Alpha");

    f.library.setFavorite("steam:1", true);
    f.steam->games.pop_back(); // Alpha désinstallé
    f.library.refresh();
    CHECK(removed == 1);
    REQUIRE(f.library.games().size() == 1);
    CHECK(f.library.games().front().favorite); // le favori a survécu à l'analyse
    CHECK(f.storage.games.size() == 1);
}

TEST_CASE("Library: hide and custom layout") {
    Fixture f;
    f.steam->games = {test::FakePlatform::game(PlatformId::Steam, "1", "A"),
                      test::FakePlatform::game(PlatformId::Steam, "2", "B"),
                      test::FakePlatform::game(PlatformId::Steam, "3", "C")};
    f.library.refresh();

    f.library.moveTo("steam:3", 0);
    const auto layout = f.library.games({.favoritesOnly = false, .showHidden = false, .sort = LibrarySort::MyLayout});
    REQUIRE(layout.size() == 3);
    CHECK(layout[0].name == "C");
    CHECK(layout[1].name == "A");

    // Drag and drop: a card dropped on another takes its place, forwards and backwards.
    f.library.moveToPlaceOf("steam:3", "steam:2"); // C A B -> A B C
    auto names = [&f] {
        std::string s;
        for (const auto& g : f.library.games({.sort = LibrarySort::MyLayout})) {
            s += g.name;
        }
        return s;
    };
    CHECK(names() == "ABC");
    f.library.moveToPlaceOf("steam:3", "steam:1"); // C back in front
    CHECK(names() == "CAB");
    f.library.moveToPlaceOf("steam:3", "steam:3"); // on itself: nothing moves
    f.library.moveToPlaceOf("steam:3", "unknown:9");
    CHECK(names() == "CAB");

    f.library.setHidden("steam:2", true);
    CHECK(f.library.games().size() == 2);
    CHECK(f.library.hiddenCount() == 1);
    CHECK(f.library.games({.favoritesOnly = false, .showHidden = true, .sort = LibrarySort::AToZ}).size() == 1);
}

TEST_CASE("Library: a game needing an update is reported") {
    Fixture f;
    int updates = 0;
    f.bus.subscribe<events::MiseAJourRequise>([&](const auto&) { ++updates; });
    auto g = test::FakePlatform::game(PlatformId::Steam, "1", "A");
    f.steam->games = {g};
    f.library.refresh();
    CHECK(updates == 0);
    f.steam->games[0].needsUpdate = true;
    f.library.refresh();
    CHECK(updates == 1);
}

TEST_CASE("Library: the player's own name is shown everywhere, the found name stays in the database") {
    Fixture f;
    f.steam->games = {test::FakePlatform::game(PlatformId::Steam, "1", "Zeta"),
                      test::FakePlatform::game(PlatformId::Steam, "2", "Alpha")};
    f.library.refresh();
    CHECK_FALSE(f.library.find("steam:1")->nameChosen);

    f.library.setDisplayName("steam:1", "  Aaa my game  ");
    const auto shown = f.library.find("steam:1");
    REQUIRE(shown.has_value());
    CHECK(shown->name == "Aaa my game"); // trimmed
    CHECK(shown->nameChosen);
    CHECK(f.library.games().front().id == "steam:1"); // sorted by the shown name
    CHECK(f.library.games({.search = "aaa"}).size() == 1); // found by the shown name
    CHECK(f.library.foundName("steam:1") == "Zeta");
    CHECK(f.storage.settings["game.steam:1.name"] == "Aaa my game");
    CHECK(f.storage.games.at("steam:1").name == "Zeta"); // the database keeps the found name

    f.library.refresh(); // a new scan keeps the choice
    CHECK(f.library.find("steam:1")->name == "Aaa my game");

    // Uninstalled, then installed again: the name comes back (kept by game id).
    const auto all = f.steam->games;
    f.steam->games = {all[1]};
    f.library.refresh();
    f.steam->games = all;
    f.library.refresh();
    CHECK(f.library.find("steam:1")->name == "Aaa my game");

    // Hurbex restarted: read again from the settings.
    LibraryService again(f.reg, f.storage, f.bus);
    again.loadFromStorage();
    CHECK(again.find("steam:1")->name == "Aaa my game");
    CHECK(again.find("steam:1")->nameChosen);

    // Back to the found name: an empty name, or the found name itself.
    f.library.setDisplayName("steam:1", "   ");
    CHECK(f.library.find("steam:1")->name == "Zeta");
    CHECK_FALSE(f.library.find("steam:1")->nameChosen);
    f.library.setDisplayName("steam:1", "Zeta");
    CHECK_FALSE(f.library.find("steam:1")->nameChosen);
    CHECK(f.storage.settings["game.steam:1.name"].empty());
}

TEST_CASE("Library: a name typed far too long is cut, never in the middle of a letter") {
    Fixture f;
    f.steam->games = {test::FakePlatform::game(PlatformId::Steam, "1", "Zeta")};
    f.library.refresh();
    std::string longName(LibraryService::kMaxNameLength - 1, 'a');
    longName += "\xC3\xA9\xC3\xA9"; // "éé": the first é crosses the limit
    f.library.setDisplayName("steam:1", longName);
    const auto name = f.library.find("steam:1")->name;
    CHECK(name.size() == LibraryService::kMaxNameLength - 1); // the é that did not fit is left out whole
    CHECK(name == std::string(LibraryService::kMaxNameLength - 1, 'a'));
}

TEST_CASE("Library: a hidden game stays hidden, also after it was uninstalled, and nothing is told about it") {
    Fixture f;
    auto secret = test::FakePlatform::game(PlatformId::Steam, "1", "Secret");
    const auto other = test::FakePlatform::game(PlatformId::Steam, "2", "Other");
    f.steam->games = {secret, other};
    f.library.refresh();
    f.library.setHidden("steam:1", true);

    int told = 0;
    f.bus.subscribe<events::JeuDetecte>([&](const auto&) { ++told; });
    f.bus.subscribe<events::JeuRetire>([&](const auto&) { ++told; });
    f.bus.subscribe<events::MiseAJourRequise>([&](const auto&) { ++told; });

    f.steam->games = {other}; // uninstalled, or its disk unplugged
    f.library.refresh();
    CHECK(f.library.isHidden("steam:1"));
    CHECK_FALSE(f.library.isHidden("steam:2"));

    secret.needsUpdate = true;
    f.steam->games = {secret, other}; // back
    f.library.refresh();
    CHECK(f.library.hiddenCount() == 1);
    REQUIRE(f.library.games().size() == 1);
    CHECK(f.library.games().front().name == "Other");
    CHECK(told == 0);

    f.library.setHidden("steam:1", false); // the player's choice: shown again, for good
    f.steam->games = {other};
    f.library.refresh();
    f.steam->games = {secret, other};
    f.library.refresh();
    CHECK(f.library.hiddenCount() == 0);
}

TEST_CASE("Library: hiding a game is told to the rest of Hurbex, showing it again too") {
    Fixture f;
    f.steam->games = {test::FakePlatform::game(PlatformId::Steam, "1", "A")};
    f.library.refresh();
    std::vector<std::string> told;
    f.bus.subscribe<events::JeuMasque>([&](const events::JeuMasque& e) { told.push_back(e.game + (e.hidden ? " hidden" : " shown")); });
    f.library.setHidden("steam:1", true);
    f.library.setHidden("steam:1", false);
    f.library.setHidden("nobody:9", true); // an unknown game: nothing happened
    CHECK(told == std::vector<std::string>{"steam:1 hidden", "steam:1 shown"});
}

TEST_CASE("Library: a game hidden from the friends only stays in the player's library") {
    Fixture f;
    auto secret = test::FakePlatform::game(PlatformId::Steam, "1", "Secret");
    const auto other = test::FakePlatform::game(PlatformId::Steam, "2", "Other");
    f.steam->games = {secret, other, test::FakePlatform::game(PlatformId::Steam, "3", "Hidden")};
    f.library.refresh();
    f.library.setHidden("steam:3", true);
    std::vector<std::string> told;
    f.bus.subscribe<events::JeuCacheAuxAmis>([&](const auto& e) { told.push_back(e.game + (e.hidden ? " hidden" : " shown")); });

    f.library.setHiddenFromFriends("steam:1", true);
    f.library.setHiddenFromFriends("steam:1", true);  // already: nothing new to say
    f.library.setHiddenFromFriends("nobody:9", true); // an unknown game: nothing happened
    CHECK(told == std::vector<std::string>{"steam:1 hidden"});
    CHECK(f.library.games().size() == 2); // the player still sees it
    CHECK_FALSE(f.library.isHidden("steam:1"));
    CHECK_FALSE(f.library.toldToFriends("steam:1"));
    CHECK(f.library.toldToFriends("steam:2"));
    CHECK_FALSE(f.library.toldToFriends("steam:3")); // hidden everywhere
    CHECK(f.library.namesForFriends() == std::vector<std::string>{"Other"});

    f.steam->games = {other}; // uninstalled, then installed again: still a secret
    f.library.refresh();
    CHECK_FALSE(f.library.toldToFriends("steam:1"));
    f.steam->games = {secret, other};
    f.library.refresh();
    CHECK(f.library.namesForFriends() == std::vector<std::string>{"Other"});

    f.library.setDisplayName("steam:1", "My own name for it");
    f.library.setHiddenFromFriends("steam:1", false);
    CHECK(f.library.namesForFriends() == std::vector<std::string>{"Secret", "Other"}); // never the player's own name
    CHECK(told.back() == "steam:1 shown");
}

TEST_CASE("Library: a game away for a while finds its choices again", "[kept]") {
    Fixture f;
    const auto all = std::vector{test::FakePlatform::game(PlatformId::Steam, "1", "A"),
                                 test::FakePlatform::game(PlatformId::Steam, "2", "B"),
                                 test::FakePlatform::game(PlatformId::Steam, "3", "C")};
    const auto layout = [&f](bool hidden) {
        std::string names;
        for (const auto& g : f.library.games({.showHidden = hidden, .sort = LibrarySort::MyLayout})) {
            names += g.name;
        }
        return names;
    };
    int told = 0;
    f.steam->games = all;
    f.library.refresh();
    f.library.moveTo("steam:3", 0); // C A B
    f.library.setFavorite("steam:3", true);
    f.library.setHidden("steam:2", true);
    f.bus.subscribe<events::JeuDetecte>([&](const auto&) { ++told; });
    f.bus.subscribe<events::JeuRetire>([&](const auto&) { ++told; });

    SECTION("one game uninstalled, then installed again") {
        f.steam->games = {all[0], all[1]};
        f.library.refresh();
        CHECK_FALSE(f.library.find("steam:3"));
        f.steam->games = all;
        f.library.refresh();
        CHECK(f.library.find("steam:3")->favorite);
        CHECK(layout(false) == "CA");
        CHECK(told == 2); // C left, C came back
    }
    SECTION("the whole store away (disk unplugged), Hurbex closed in between") {
        f.steam->games.clear();
        f.library.refresh();
        CHECK(f.storage.games.empty());
        f.steam->games = all;
        LibraryService next(f.reg, f.storage, f.bus);
        next.loadFromStorage();
        next.refresh();
        CHECK(next.find("steam:3")->favorite);
        CHECK(next.find("steam:3")->customOrder == 0);
        CHECK(next.find("steam:1")->customOrder == 1);
        CHECK(next.find("steam:2")->hidden);
        CHECK(told == 4); // A and C left and came back: nothing is told about B, which is hidden
    }
    SECTION("a choice taken back after the return does not come back later") {
        f.steam->games.clear();
        f.library.refresh();
        f.steam->games = all;
        f.library.refresh();
        f.library.setFavorite("steam:3", false);
        f.library.setHidden("steam:2", false);
        f.steam->games.clear();
        f.library.refresh();
        f.steam->games = all;
        f.library.refresh();
        CHECK_FALSE(f.library.find("steam:3")->favorite);
        CHECK_FALSE(f.library.find("steam:2")->hidden);
    }
}

TEST_CASE("Library: a game no longer installed keeps its name, never shown by its path", "[kept]") {
    Fixture f;
    auto game = test::FakePlatform::game(PlatformId::Steam, "1", "Celeste");
    game.id = "local:D:/Jeux/Celeste/Celeste.exe";
    f.steam->games = {game};
    f.library.refresh();
    CHECK(f.library.nameOf(game.id) == "Celeste");
    f.steam->games.clear();
    f.library.refresh();
    CHECK(f.library.nameOf(game.id) == "Celeste");
    f.library.setDisplayName(game.id, "My Celeste");
    CHECK(f.library.nameOf(game.id) == "My Celeste");
    CHECK(f.library.nameOf("local:C:/Users/Someone/Old.exe").empty()); // gone before 1.0.4: nothing known
}
