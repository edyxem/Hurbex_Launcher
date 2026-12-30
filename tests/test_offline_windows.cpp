// Offline: what Hurbex found online (covers, game pages) is kept on the player's PC and stays
// there when the network is gone. Real pieces: the SQLite database in a file, the cover files
// made by WIC in a folder, the metadata service; only the network is a fake.
#include "FakeNetwork.h"
#include "TempDir.h"
#include "TestImages.h"
#include "hurbex/adapters/SqliteStorage.h"
#include "hurbex/adapters/WicImageDecoder.h"
#include "hurbex/library/CoverService.h"
#include "hurbex/metadata/MetadataService.h"

#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <iterator>

using namespace hurbex;

namespace {

const std::string kEndpoint = "https://demo.supabase.co/functions/v1/metadata";
const std::string kPicture = "https://cdn2.steamgriddb.com/grid/p2.bmp";

Game portal() {
    Game g;
    g.id = "steam:620";
    g.platform = PlatformId::Steam;
    g.platformGameId = "620";
    g.name = "Portal 2";
    return g;
}

std::string readFile(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

// One run of Hurbex: the database, the covers and the metadata service, wired like src/app.
struct Run {
    Run(const std::filesystem::path& dataDir, INetwork& network, std::string endpoint = kEndpoint)
        : storage(dataDir / "hurbex.db"), covers(storage, images, dataDir / "covers"),
          metadata(network, storage,
                   MetadataLinks{.endpoint = std::move(endpoint),
                                 .anonKey = "anon-key",
                                 .hasCover = [this](const GameId& id) { return covers.hasOnlineCover(id); },
                                 .saveCover = [this](const GameId& id, const std::filesystem::path& picture) {
                                     return covers.importOnlineCover(id, picture);
                                 },
                                 .language = "fr"},
                   dataDir / "covers" / "downloads") {}

    SqliteStorage storage;
    WicCoverImages images;
    CoverService covers;
    MetadataService metadata;
};

} // namespace

TEST_CASE("Offline: covers and game pages found online are still there after a restart without network") {
    test::TempDir dir;
    test::writeRedBmp(dir.path() / "picture.bmp", 60, 90);
    const auto game = portal();
    std::filesystem::path coverFile;

    // 1. Online: the page and the cover arrive, are kept in the database and in "covers".
    {
        test::FakeNetwork online;
        online.answers[kEndpoint + "?name=Portal%202&platform=steam&id=620&lang=fr"] = {
            200, R"({"name":"Portal 2","descriptionLang":"fr","cover":")" + kPicture +
                     R"(","description":"Des puzzles avec des portails.","genres":["Puzzle"],"mode":"multiplayer"})"};
        online.answers[kPicture] = {200, readFile(dir.path() / "picture.bmp")};
        Run run(dir.path(), online);
        bool changed = false;
        run.metadata.fetch(game, [&](bool ok) { changed = ok; });
        CHECK(changed);
        const auto cover = run.covers.cover(game.id);
        REQUIRE(cover.has_value());
        coverFile = *cover;
    }

    // 2. Hurbex restarted with no network at all: nothing is asked, nothing is lost.
    {
        test::FakeNetwork offline; // no answers: every request fails like a cut cable
        Run run(dir.path(), offline);
        run.metadata.fetch(game, [](bool changed) { CHECK_FALSE(changed); });
        CHECK(offline.asked.empty()); // already known: the network is not even tried

        const auto cover = run.covers.cover(game.id);
        REQUIRE(cover.has_value());
        CHECK(*cover == coverFile);
        CHECK(std::filesystem::file_size(*cover) > 0);
        // A real 400 x 560 TGA picture the screens can draw (width and height at bytes 12-15).
        const std::string tga = readFile(*cover);
        REQUIRE(tga.size() > 18);
        const auto word = [&](std::size_t at) {
            return static_cast<int>(static_cast<unsigned char>(tga[at])) |
                   (static_cast<int>(static_cast<unsigned char>(tga[at + 1])) << 8);
        };
        CHECK(word(12) == WicCoverImages::kWidth);
        CHECK(word(14) == WicCoverImages::kHeight);

        const auto page = run.metadata.cached(game.id);
        REQUIRE(page.has_value());
        CHECK(page->description == "Des puzzles avec des portails.");
        CHECK(page->genres == std::vector<std::string>{"Puzzle"});
        CHECK(page->mode == PlayMode::Multiplayer);
    }

    // 3. "Get covers and information online" switched off (no address): still all there.
    {
        test::FakeNetwork unused;
        Run run(dir.path(), unused, "");
        CHECK(run.covers.cover(game.id) == coverFile);
        CHECK(run.metadata.cached(game.id).has_value());
        CHECK(unused.asked.empty());
    }
}
