// Tests of the covers from SteamGridDB through the Supabase function
// (src/services/metadata/MetadataService.cpp), with a fake network.
#include "FakeNetwork.h"
#include "MemoryStorage.h"
#include "TempDir.h"
#include "hurbex/library/CoverService.h"
#include "hurbex/metadata/MetadataService.h"

#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <map>
#include <set>

using namespace hurbex;

namespace {

const std::string kEndpoint = "https://demo.supabase.co/functions/v1/metadata";

Game portal() {
    Game g;
    g.id = "steam:620";
    g.platform = PlatformId::Steam;
    g.platformGameId = "620";
    g.name = "Portal 2";
    return g;
}

std::string askUrl(const Game& g) {
    return kEndpoint + "?name=" + urlEncode(g.name) + "&platform=steam&id=" + g.platformGameId + "&lang=en";
}

struct Setup {
    test::TempDir dir;
    test::FakeNetwork network;
    test::MemoryStorage storage;
    std::set<GameId> covers;              // games that have a cover
    std::map<GameId, std::string> saved;  // picture content given to saveCover
    std::set<GameId> banners;             // games that have a banner
    std::map<GameId, std::string> savedBanners;
    MetadataService service{network, storage,
                            MetadataLinks{kEndpoint, "anon-key",
                                          [this](const GameId& id) { return covers.contains(id); },
                                          [this](const GameId& id, const std::filesystem::path& picture) {
                                              std::ifstream in(picture, std::ios::binary);
                                              saved[id] = std::string(std::istreambuf_iterator<char>(in), {});
                                              covers.insert(id);
                                              return true;
                                          },
                                          [this](const GameId& id) { return banners.contains(id); },
                                          [this](const GameId& id, const std::filesystem::path& picture) {
                                              std::ifstream in(picture, std::ios::binary);
                                              savedBanners[id] = std::string(std::istreambuf_iterator<char>(in), {});
                                              banners.insert(id);
                                              return true;
                                          }},
                            dir.path() / "tmp"};
};

} // namespace

TEST_CASE("Metadata: the function's answer is read, only https covers are kept") {
    const auto m = parseMetadata(R"({"name":"Portal 2","descriptionLang":"fr","cover":"https://cdn2.steamgriddb.com/grid/a.png","description":"Puzzles","genres":["Puzzle","Shooter"]})");
    REQUIRE(m.has_value());
    CHECK(m->name == "Portal 2");
    CHECK(m->descriptionLang == "fr");
    CHECK(m->coverUrl == "https://cdn2.steamgriddb.com/grid/a.png");
    CHECK(m->description == "Puzzles");
    CHECK(m->genres.size() == 2);
    CHECK(parseMetadata(R"({"cover":"file:///C:/x.png"})")->coverUrl.empty());
    CHECK(parseMetadata(R"({"cover":null})")->coverUrl.empty());
    CHECK_FALSE(parseMetadata("not json").has_value());
}

TEST_CASE("Metadata: English text announced as French is marked English") {
    // The Steam store answers in English when a game has no French description.
    CHECK(looksEnglish("You've inherited your grandfather's old farm plot in Stardew Valley. Armed with tools and a few coins."));
    CHECK_FALSE(looksEnglish("Vous héritez de la vieille ferme de votre grand-père dans la vallée de Stardew."));
    CHECK_FALSE(looksEnglish("Puzzles"));
    CHECK_FALSE(looksEnglish(""));
    const auto m = parseMetadata(R"({"descriptionLang":"fr","description":"Explore the ruins and fight with your friends in the dark."})");
    REQUIRE(m.has_value());
    CHECK(m->descriptionLang == "en");
    const auto f = parseMetadata(R"({"descriptionLang":"fr","description":"Explorez les ruines et combattez avec vos amis dans le noir."})");
    CHECK(f->descriptionLang == "fr");
}

TEST_CASE("Metadata: the cover is asked with the anon key, downloaded and saved once", "[cover]") {
    Setup s;
    const auto game = portal();
    s.network.answers[askUrl(game)] = {200, R"({"cover":"https://cdn2.steamgriddb.com/grid/p2.png"})"};
    s.network.answers["https://cdn2.steamgriddb.com/grid/p2.png"] = {200, "PNGDATA"};

    bool added = false;
    s.service.fetch(game, [&](bool ok) { added = ok; });
    CHECK(added);
    CHECK(s.saved.at("steam:620") == "PNGDATA");
    REQUIRE(s.network.headersSent.size() == 2);
    CHECK(s.network.headersSent[0][0].second == "Bearer anon-key");
    CHECK(s.network.headersSent[1].empty()); // the picture itself: no key sent to the image server
    CHECK(std::filesystem::is_empty(s.dir.path() / "tmp")); // the downloaded file was removed

    // Asked once: the second time nothing is asked.
    s.covers.clear();
    s.service.fetch(game, [](bool) {});
    CHECK(s.network.asked.size() == 2);
}

TEST_CASE("Metadata: a game with a cover gets its page, never a new picture; offline is asked again") {
    Setup s;
    const auto game = portal();
    s.covers.insert(game.id);
    s.network.answers[askUrl(game)] = {200, R"({"cover":"https://cdn2.steamgriddb.com/grid/p2.png","description":"Puzzles","genres":["Puzzle"]})"};
    bool changed = false;
    s.service.fetch(game, [&](bool ok) { changed = ok; });
    CHECK(changed);
    CHECK(s.network.asked.size() == 1); // the page only: the player's cover stays
    CHECK(s.saved.empty());
    const auto page = s.service.cached(game.id);
    REQUIRE(page.has_value());
    CHECK(page->description == "Puzzles");
    s.network.answers.clear();
    s.storage.settings.erase(MetadataService::cacheKey(game.id));

    s.covers.clear();
    s.service.fetch(game, [](bool ok) { CHECK_FALSE(ok); }); // no answer = no network
    CHECK_FALSE(s.storage.settings.contains(MetadataService::cacheKey(game.id))); // asked again later

    s.network.answers[askUrl(game)] = {200, R"({"cover":null})"};
    s.service.fetch(game, [](bool) {});
    CHECK(s.storage.settings.contains(MetadataService::cacheKey(game.id))); // nothing found: not asked again
}

TEST_CASE("Metadata: without a configured project, Hurbex stays offline") {
    test::FakeNetwork network;
    test::MemoryStorage storage;
    MetadataService service(network, storage, MetadataLinks{}, "unused");
    bool called = false;
    service.fetch(portal(), [&](bool ok) { called = true; CHECK_FALSE(ok); });
    CHECK(called);
    CHECK(network.asked.empty());
}

TEST_CASE("Metadata: the online config gives the function's address, empty means offline") {
    test::TempDir dir;
    dir.write("online.json", R"({"supabaseUrl":"https://abc.supabase.co/","anonKey":"public"})");
    const auto config = readOnlineConfig(dir.path() / "online.json");
    CHECK(config.metadataEndpoint == "https://abc.supabase.co/functions/v1/metadata");
    CHECK(config.anonKey == "public");
    dir.write("empty.json", R"({"supabaseUrl":"","anonKey":""})");
    CHECK(readOnlineConfig(dir.path() / "empty.json").metadataEndpoint.empty());
    CHECK(readOnlineConfig(dir.path() / "missing.json").metadataEndpoint.empty());
}

TEST_CASE("Metadata: a picture lost with the connection is asked again alone; a dead link is not", "[cover]") {
    Setup s;
    const auto game = portal();
    s.network.answers[askUrl(game)] = {200, R"({"cover":"https://cdn2.steamgriddb.com/grid/p2.png","description":"Puzzles"})"};
    // The page arrives, then the connection drops before the picture (no answer = status 0).
    s.service.fetch(game, [](bool changed) { CHECK(changed); }); // the page is new
    CHECK(s.saved.empty());
    CHECK(s.service.cached(game.id).has_value());

    // Next scan, network back: only the picture is asked, the page is not asked again.
    s.network.asked.clear();
    s.network.answers["https://cdn2.steamgriddb.com/grid/p2.png"] = {200, "PNGDATA"};
    bool changed = false;
    s.service.fetch(game, [&](bool ok) { changed = ok; });
    CHECK(changed);
    CHECK(s.network.asked == std::vector<std::string>{"https://cdn2.steamgriddb.com/grid/p2.png"});
    CHECK(s.saved.at("steam:620") == "PNGDATA");

    // Saved: never asked again, even if the cover goes away (the player reset it).
    s.covers.clear();
    s.network.asked.clear();
    s.service.fetch(game, [](bool) {});
    CHECK(s.network.asked.empty());

    // A picture that no longer exists (404) is not asked again either.
    Game other = portal();
    other.id = "steam:400";
    other.platformGameId = "400";
    s.network.answers[askUrl(other)] = {200, R"({"cover":"https://cdn2.steamgriddb.com/grid/gone.png"})"};
    s.network.answers["https://cdn2.steamgriddb.com/grid/gone.png"] = {404, ""};
    s.service.fetch(other, [](bool) {});
    s.network.asked.clear();
    s.service.fetch(other, [](bool) {});
    CHECK(s.network.asked.empty());
}


TEST_CASE("Metadata: the banner is read from the answer, only over https") {
    const auto page = parseMetadata(R"({"banner":"https://cdn2.steamgriddb.com/hero/p2.png"})");
    REQUIRE(page.has_value());
    CHECK(page->bannerUrl == "https://cdn2.steamgriddb.com/hero/p2.png");
    CHECK(parseMetadata(R"({"banner":"http://example.com/p2.png"})")->bannerUrl.empty());
    CHECK(parseMetadata(R"({"banner":null})")->bannerUrl.empty()); // an older function: no banner
}

TEST_CASE("Metadata: the banner comes after the cover, each saved once", "[banner]") {
    Setup s;
    const auto game = portal();
    s.network.answers[askUrl(game)] = {
        200, R"({"cover":"https://cdn2.steamgriddb.com/grid/p2.png","banner":"https://cdn2.steamgriddb.com/hero/p2.png"})"};
    s.network.answers["https://cdn2.steamgriddb.com/grid/p2.png"] = {200, "COVER"};
    s.network.answers["https://cdn2.steamgriddb.com/hero/p2.png"] = {200, "BANNER"};

    bool changed = false;
    s.service.fetch(game, [&](bool ok) { changed = ok; });
    CHECK(changed);
    CHECK(s.saved.at(game.id) == "COVER");
    CHECK(s.savedBanners.at(game.id) == "BANNER");
    CHECK(s.network.asked.size() == 3); // the page, the cover, the banner

    // A game that already has a banner: not downloaded again.
    Setup other;
    other.banners.insert(game.id);
    other.network.answers = s.network.answers;
    other.service.fetch(game, [](bool) {});
    CHECK(other.savedBanners.empty());
    CHECK(other.network.asked.size() == 2);
}

TEST_CASE("Metadata: a banner lost with the connection is asked again alone", "[banner]") {
    Setup s;
    const auto game = portal();
    s.covers.insert(game.id);
    s.network.answers[askUrl(game)] = {200, R"({"banner":"https://cdn2.steamgriddb.com/hero/p2.png"})"};
    s.service.fetch(game, [](bool) {}); // the picture has no answer: no network
    CHECK(s.savedBanners.empty());
    CHECK(s.storage.settings.at(MetadataService::bannerRetryKey(game.id)) == "https://cdn2.steamgriddb.com/hero/p2.png");

    s.network.asked.clear();
    s.network.answers["https://cdn2.steamgriddb.com/hero/p2.png"] = {200, "BANNER"};
    bool changed = false;
    s.service.fetch(game, [&](bool ok) { changed = ok; });
    CHECK(changed);
    CHECK(s.savedBanners.at(game.id) == "BANNER");
    REQUIRE(s.network.asked.size() == 1); // the picture alone, not the page
    CHECK(s.storage.settings.at(MetadataService::bannerRetryKey(game.id)).empty());
}

TEST_CASE("Metadata: a page asked by an older version stays readable and is asked once more") {
    Setup s;
    const auto game = portal();
    s.covers.insert(game.id);
    s.storage.settings[MetadataService::previousCacheKeys(game.id)[1]] = R"({"description":"Old"})";
    s.storage.settings[MetadataService::previousCacheKeys(game.id)[0]] = R"({"description":"Puzzles"})";
    const auto old = s.service.cached(game.id);
    REQUIRE(old.has_value());
    CHECK(old->description == "Puzzles"); // shown meanwhile, offline too

    s.network.answers[askUrl(game)] = {200, R"({"description":"Puzzles","banner":"https://cdn2.steamgriddb.com/hero/p2.png"})"};
    s.network.answers["https://cdn2.steamgriddb.com/hero/p2.png"] = {200, "BANNER"};
    s.service.fetch(game, [](bool) {});
    CHECK(s.savedBanners.at(game.id) == "BANNER");
    CHECK(s.storage.settings.contains(MetadataService::cacheKey(game.id)));
}

TEST_CASE("Metadata: a description translated by the function is marked, not taken for English") {
    const auto page = parseMetadata(
        R"({"description":"Un jeu de puzzles.","descriptionLang":"fr","translatedFrom":"en","translationPending":false})");
    REQUIRE(page.has_value());
    CHECK(page->translatedFrom == "en");
    CHECK(page->descriptionLang == "fr");
    CHECK_FALSE(page->translationPending);
    // An older function says nothing about translations.
    const auto old = parseMetadata(R"({"description":"Puzzles"})");
    CHECK(old->translatedFrom.empty());
    CHECK_FALSE(old->translationPending);
}

TEST_CASE("Metadata: a translation that failed (quota) is asked again at the next scan") {
    Setup s;
    const auto game = portal();
    s.covers.insert(game.id);
    s.network.answers[askUrl(game)] = {200, R"({"description":"Puzzles","descriptionLang":"en","translationPending":true})"};
    s.service.fetch(game, [](bool) {});
    REQUIRE(s.service.cached(game.id).has_value());
    CHECK(s.service.cached(game.id)->description == "Puzzles"); // the original is shown meanwhile

    s.network.answers[askUrl(game)] = {
        200, R"({"description":"Des puzzles","descriptionLang":"fr","translatedFrom":"en","translationPending":false})"};
    s.service.fetch(game, [](bool) {});
    CHECK(s.network.asked.size() == 2); // asked again
    CHECK(s.service.cached(game.id)->description == "Des puzzles");

    s.service.fetch(game, [](bool) {});
    CHECK(s.network.asked.size() == 2); // translated: not asked again
}

TEST_CASE("Metadata: a cover the PC lost is downloaded again once from the kept page", "[cover]") {
    Setup s;
    const auto game = portal();
    // A page kept by an older version, whose cover was then lost (old "Original cover").
    s.storage.settings[MetadataService::cacheKey(game.id)] = R"({"cover":"https://cdn2.steamgriddb.com/grid/p2.png"})";
    s.network.answers["https://cdn2.steamgriddb.com/grid/p2.png"] = {200, "PNGDATA"};

    bool changed = false;
    s.service.fetch(game, [&](bool ok) { changed = ok; });
    CHECK(changed);
    CHECK(s.saved.at(game.id) == "PNGDATA");
    REQUIRE(s.network.asked.size() == 1); // the picture alone, not the page

    // Once only: lost again, it is not downloaded at every scan.
    s.covers.clear();
    s.service.fetch(game, [](bool) {});
    CHECK(s.network.asked.size() == 1);
}

// ---- Behaviour fixed before the "Edit the visuals" window (F-FI-05): must stay the same. ----
namespace {

// A downloaded picture becomes a "cover" file holding the same bytes; "CORRUPT" cannot be read.
class CopyingCoverImages final : public ICoverImages {
public:
    bool makeCover(const std::filesystem::path& picture, const std::filesystem::path& target) override {
        std::ifstream in(picture, std::ios::binary);
        const std::string bytes((std::istreambuf_iterator<char>(in)), {});
        if (bytes == "CORRUPT") {
            return false;
        }
        std::ofstream(target, std::ios::binary) << bytes;
        return true;
    }
    bool makeBanner(const std::filesystem::path& picture, const std::filesystem::path& target) override {
        return makeCover(picture, target);
    }
};

std::string content(const std::optional<std::filesystem::path>& file) {
    if (!file) {
        return {};
    }
    std::ifstream in(*file, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), {});
}

// The real CoverService, linked to the metadata exactly as src/app/main.cpp links them.
struct Wired {
    test::TempDir dir;
    test::FakeNetwork network;
    test::MemoryStorage storage;
    CopyingCoverImages images;
    CoverService covers{storage, images, dir.path() / "covers"};
    MetadataService service{
        network, storage,
        MetadataLinks{.endpoint = kEndpoint,
                      .anonKey = "anon-key",
                      .hasCover = [this](const GameId& id) { return covers.hasOnlineCover(id); },
                      .saveCover = [this](const GameId& id,
                                          const std::filesystem::path& picture) { return covers.importOnlineCover(id, picture); },
                      .hasBanner = [this](const GameId& id) { return covers.hasOnlineBanner(id); },
                      .saveBanner = [this](const GameId& id,
                                           const std::filesystem::path& picture) { return covers.importBanner(id, picture); },
                      .language = "en"},
        dir.path() / "covers" / "downloads"};
};

} // namespace

TEST_CASE("Visuals today: the automatic cover and banner, then the player's cover on top", "[cover][banner]") {
    Wired w;
    const auto game = portal();
    w.network.answers[askUrl(game)] = {
        200, R"({"cover":"https://cdn2.steamgriddb.com/grid/p2.png","banner":"https://cdn2.steamgriddb.com/hero/p2.png"})"};
    w.network.answers["https://cdn2.steamgriddb.com/grid/p2.png"] = {200, "GRID"};
    w.network.answers["https://cdn2.steamgriddb.com/hero/p2.png"] = {200, "HERO"};

    bool changed = false;
    w.service.fetch(game, [&](bool ok) { changed = ok; });
    CHECK(changed);
    CHECK(content(w.covers.cover(game.id)) == "GRID");
    CHECK(content(w.covers.banner(game.id)) == "HERO");
    CHECK_FALSE(w.covers.hasChosenCover(game.id));

    // The player's own cover wins on screen; a later scan asks nothing more.
    w.dir.write("mine.png", "MINE");
    REQUIRE(w.covers.importCover(game.id, w.dir.path() / "mine.png"));
    const auto asked = w.network.asked.size();
    w.service.fetch(game, [](bool) {});
    CHECK(w.network.asked.size() == asked);
    CHECK(content(w.covers.cover(game.id)) == "MINE");

    // Back to the original: the downloaded cover, still on the PC (no network needed).
    w.covers.resetCover(game.id);
    CHECK(content(w.covers.cover(game.id)) == "GRID");
    CHECK(content(w.covers.banner(game.id)) == "HERO");
}

TEST_CASE("Visuals today: a cover chosen before the first scan; the downloaded one is still kept apart", "[cover]") {
    Wired w;
    const auto game = portal();
    w.dir.write("mine.png", "MINE");
    REQUIRE(w.covers.importCover(game.id, w.dir.path() / "mine.png"));
    w.network.answers[askUrl(game)] = {200, R"({"cover":"https://cdn2.steamgriddb.com/grid/p2.png"})"};
    w.network.answers["https://cdn2.steamgriddb.com/grid/p2.png"] = {200, "GRID"};
    w.service.fetch(game, [](bool) {});
    CHECK(content(w.covers.cover(game.id)) == "MINE"); // the player's choice stays on screen
    CHECK(w.covers.hasOnlineCover(game.id));          // the automatic one is ready behind it
    w.covers.resetCover(game.id);
    CHECK(content(w.covers.cover(game.id)) == "GRID");
}

TEST_CASE("Visuals today: offline, or a corrupt download, never leaves the game without its cover", "[cover]") {
    Wired w;
    const auto game = portal();
    w.dir.write("mine.png", "MINE");
    REQUIRE(w.covers.importCover(game.id, w.dir.path() / "mine.png"));

    w.service.fetch(game, [](bool ok) { CHECK_FALSE(ok); }); // offline: nothing answers
    CHECK(content(w.covers.cover(game.id)) == "MINE");

    w.network.answers[askUrl(game)] = {200, R"({"cover":"https://cdn2.steamgriddb.com/grid/bad.png"})"};
    w.network.answers["https://cdn2.steamgriddb.com/grid/bad.png"] = {200, "CORRUPT"};
    w.service.fetch(game, [](bool) {});
    CHECK(content(w.covers.cover(game.id)) == "MINE");
    CHECK_FALSE(w.covers.hasOnlineCover(game.id)); // the corrupt picture was not kept
    w.covers.resetCover(game.id);
    CHECK_FALSE(w.covers.cover(game.id).has_value()); // no automatic cover yet: the colour gradient
}

TEST_CASE("Visuals today: a local game without a Steam id is asked by its name", "[cover]") {
    Wired w;
    Game game;
    game.id = "local:D:/Jeux/Celeste/Celeste.exe";
    game.platform = PlatformId::Local;
    game.platformGameId = "D:/Jeux/Celeste/Celeste.exe";
    game.name = "Celeste";
    const std::string url = kEndpoint + "?name=Celeste&platform=local&id=" + urlEncode(game.platformGameId) + "&lang=en";
    w.network.answers[url] = {200, R"({"cover":"https://cdn2.steamgriddb.com/grid/c.png"})"};
    w.network.answers["https://cdn2.steamgriddb.com/grid/c.png"] = {200, "CELESTE"};
    w.service.fetch(game, [](bool) {});
    CHECK(content(w.covers.cover(game.id)) == "CELESTE");
}

TEST_CASE("Visuals: a banner chosen before the first scan; the automatic one is still downloaded behind it", "[banner]") {
    Wired w;
    const auto game = portal();
    w.dir.write("wide.png", "MYBANNER");
    REQUIRE(w.covers.importChosenBanner(game.id, w.dir.path() / "wide.png"));
    w.network.answers[askUrl(game)] = {200, R"({"banner":"https://cdn2.steamgriddb.com/hero/p2.png"})"};
    w.network.answers["https://cdn2.steamgriddb.com/hero/p2.png"] = {200, "HERO"};
    w.service.fetch(game, [](bool) {});
    CHECK(content(w.covers.banner(game.id)) == "MYBANNER"); // the player's choice stays on screen
    CHECK(w.covers.hasOnlineBanner(game.id));              // the automatic one is ready behind it
    w.covers.resetBanner(game.id);                         // "Original banner", without the network
    CHECK(content(w.covers.banner(game.id)) == "HERO");
}
