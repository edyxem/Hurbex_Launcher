// Tests of the data export (src/services/export/DataExport.cpp).
#include "MemoryStorage.h"
#include "TempDir.h"
#include "hurbex/export/DataExport.h"

#include <catch2/catch_test_macros.hpp>
#include <yyjson.h>

#include <fstream>
#include <sstream>

using namespace hurbex;
using namespace std::chrono_literals;

namespace {

ExportData sample() {
    ExportData d;
    d.exportedAt = Clock::time_point{} + 24h * 20000; // 2024-10-04
    Game g;
    g.id = "steam:620";
    g.platform = PlatformId::Steam;
    g.name = "Portal 2; \"co-op\"";
    g.favorite = true;
    d.games.push_back(g);
    Session s;
    s.game = "steam:620";
    s.start = d.exportedAt - 2h;
    s.end = d.exportedAt - 30min;
    s.averageFps = 72.4;
    d.sessions.push_back(s);
    d.notes["steam:620"] = "Chapitre 4, salle 12";
    d.finished["steam:620"] = d.exportedAt;
    d.collections.push_back({"Coop", {"steam:620"}});
    return d;
}

} // namespace

TEST_CASE("Export: the JSON has the library, playtime, sessions, notes and collections") {
    const auto text = exportJson(sample());
    yyjson_doc* doc = yyjson_read(text.c_str(), text.size(), 0);
    REQUIRE(doc != nullptr);
    yyjson_val* root = yyjson_doc_get_root(doc);
    CHECK(std::string(yyjson_get_str(yyjson_obj_get(root, "format"))) == "hurbex-export");
    CHECK(yyjson_get_int(yyjson_obj_get(root, "version")) == 1);
    CHECK(std::string(yyjson_get_str(yyjson_obj_get(root, "exportedAt"))) == "2024-10-04T00:00:00Z");
    yyjson_val* game = yyjson_arr_get(yyjson_obj_get(root, "games"), 0);
    CHECK(std::string(yyjson_get_str(yyjson_obj_get(game, "name"))) == "Portal 2; \"co-op\"");
    CHECK(std::string(yyjson_get_str(yyjson_obj_get(game, "platform"))) == "steam");
    CHECK(yyjson_get_int(yyjson_obj_get(game, "playtimeSeconds")) == 5400);
    CHECK(yyjson_get_int(yyjson_obj_get(game, "sessions")) == 1);
    CHECK(std::string(yyjson_get_str(yyjson_obj_get(game, "note"))) == "Chapitre 4, salle 12");
    CHECK(yyjson_get_bool(yyjson_obj_get(game, "favorite")));
    CHECK(std::string(yyjson_get_str(yyjson_obj_get(game, "finishedAt"))) == "2024-10-04T00:00:00Z");
    yyjson_val* session = yyjson_arr_get(yyjson_obj_get(root, "sessions"), 0);
    CHECK(yyjson_get_int(yyjson_obj_get(session, "durationSeconds")) == 5400);
    yyjson_val* coll = yyjson_arr_get(yyjson_obj_get(root, "collections"), 0);
    CHECK(std::string(yyjson_get_str(yyjson_obj_get(coll, "name"))) == "Coop");
    yyjson_doc_free(doc);
}

TEST_CASE("Export: the CSV has one line per session, quotes and the French decimal comma") {
    const auto fr = exportSessionsCsv(sample(), ';');
    CHECK(fr.starts_with("\xEF\xBB\xBF" "game_id;game;start_utc;end_utc;minutes;average_fps\r\n"));
    CHECK(fr.find("steam:620;\"Portal 2; \"\"co-op\"\"\";2024-10-03T22:00:00Z;2024-10-03T23:30:00Z;90,0;72\r\n") !=
          std::string::npos);
    const auto en = exportSessionsCsv(sample(), ',');
    CHECK(en.find(",90.0,72\r\n") != std::string::npos);
}

TEST_CASE("Export: collected from the database and written as two files") {
    test::MemoryStorage storage;
    const auto d = sample();
    storage.upsertGame(d.games[0]);
    storage.addSession(d.sessions[0]);
    storage.setNote("steam:620", "Chapitre 4");
    const auto coop = storage.createCollection("Coop");
    storage.addToCollection(coop.id, "steam:620");

    DataExport exporter(storage);
    const auto data = exporter.collect();
    CHECK(data.games.size() == 1);
    CHECK(data.sessions.size() == 1);
    CHECK(data.notes.at("steam:620") == "Chapitre 4");
    REQUIRE(data.collections.size() == 1);
    CHECK(data.collections[0].games.size() == 1);

    test::TempDir dir;
    REQUIRE(DataExport::write(data, dir.path() / "hurbex-export.json", ','));
    CHECK(std::filesystem::exists(dir.path() / "hurbex-export.json"));
    CHECK(std::filesystem::exists(dir.path() / "hurbex-export.csv"));
}
