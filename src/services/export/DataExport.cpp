#include "hurbex/export/DataExport.h"

#include "hurbex/core/PlayNews.h"
#include "hurbex/core/Utf8Path.h"

#include <yyjson.h>

#include <chrono>
#include <format>
#include <fstream>

namespace hurbex {
namespace {

std::string isoTime(Clock::time_point t) {
    return std::format("{:%Y-%m-%dT%H:%M:%SZ}", std::chrono::floor<std::chrono::seconds>(t));
}

std::string platformKey(PlatformId id) { return std::string(toKey(id)); }

// A CSV field: in quotes when it contains the separator, a quote or a line break.
std::string csvField(const std::string& text, char separator) {
    if (text.find_first_of(std::string{separator, '"', '\n', '\r'}) == std::string::npos) {
        return text;
    }
    std::string out = "\"";
    for (const char c : text) {
        out += c;
        if (c == '"') {
            out += '"'; // a quote is written twice
        }
    }
    return out + "\"";
}

} // namespace

std::string exportJson(const ExportData& data) {
    yyjson_mut_doc* doc = yyjson_mut_doc_new(nullptr);
    yyjson_mut_val* root = yyjson_mut_obj(doc);
    yyjson_mut_doc_set_root(doc, root);
    yyjson_mut_obj_add_str(doc, root, "format", "hurbex-export");
    yyjson_mut_obj_add_int(doc, root, "version", 1);
    yyjson_mut_obj_add_strcpy(doc, root, "exportedAt", isoTime(data.exportedAt).c_str());

    // Playtime, number of sessions and last session of every game.
    std::map<GameId, std::chrono::seconds> playtime;
    std::map<GameId, int> count;
    std::map<GameId, Clock::time_point> last;
    for (const auto& s : data.sessions) {
        playtime[s.game] += s.duration();
        ++count[s.game];
        if (s.end > last[s.game]) {
            last[s.game] = s.end;
        }
    }

    yyjson_mut_val* games = yyjson_mut_obj_add_arr(doc, root, "games");
    for (const auto& g : data.games) {
        yyjson_mut_val* o = yyjson_mut_arr_add_obj(doc, games);
        yyjson_mut_obj_add_strcpy(doc, o, "id", g.id.c_str());
        yyjson_mut_obj_add_strcpy(doc, o, "name", g.name.c_str());
        yyjson_mut_obj_add_strcpy(doc, o, "platform", platformKey(g.platform).c_str());
        yyjson_mut_obj_add_strcpy(doc, o, "installDir", pathToUtf8(g.installDir).c_str());
        yyjson_mut_obj_add_strcpy(doc, o, "executable", pathToUtf8(g.executable).c_str());
        yyjson_mut_obj_add_bool(doc, o, "favorite", g.favorite);
        yyjson_mut_obj_add_bool(doc, o, "hidden", g.hidden);
        yyjson_mut_obj_add_int(doc, o, "playtimeSeconds", playtime[g.id].count());
        yyjson_mut_obj_add_int(doc, o, "sessions", count[g.id]);
        if (const auto it = last.find(g.id); it != last.end()) {
            yyjson_mut_obj_add_strcpy(doc, o, "lastPlayed", isoTime(it->second).c_str());
        } else {
            yyjson_mut_obj_add_null(doc, o, "lastPlayed");
        }
        if (const auto it = data.finished.find(g.id); it != data.finished.end()) {
            yyjson_mut_obj_add_strcpy(doc, o, "finishedAt", isoTime(it->second).c_str());
        }
        const auto note = data.notes.find(g.id);
        yyjson_mut_obj_add_strcpy(doc, o, "note", note != data.notes.end() ? note->second.c_str() : "");
    }

    yyjson_mut_val* sessions = yyjson_mut_obj_add_arr(doc, root, "sessions");
    for (const auto& s : data.sessions) {
        yyjson_mut_val* o = yyjson_mut_arr_add_obj(doc, sessions);
        yyjson_mut_obj_add_strcpy(doc, o, "game", s.game.c_str());
        yyjson_mut_obj_add_strcpy(doc, o, "start", isoTime(s.start).c_str());
        yyjson_mut_obj_add_strcpy(doc, o, "end", isoTime(s.end).c_str());
        yyjson_mut_obj_add_int(doc, o, "durationSeconds", s.duration().count());
        if (s.averageFps) {
            yyjson_mut_obj_add_real(doc, o, "averageFps", *s.averageFps);
        }
        if (s.onePercentLowFps) {
            yyjson_mut_obj_add_real(doc, o, "onePercentLowFps", *s.onePercentLowFps);
        }
    }

    yyjson_mut_val* collections = yyjson_mut_obj_add_arr(doc, root, "collections");
    for (const auto& c : data.collections) {
        yyjson_mut_val* o = yyjson_mut_arr_add_obj(doc, collections);
        yyjson_mut_obj_add_strcpy(doc, o, "name", c.name.c_str());
        yyjson_mut_val* ids = yyjson_mut_obj_add_arr(doc, o, "games");
        for (const auto& id : c.games) {
            yyjson_mut_arr_add_strcpy(doc, ids, id.c_str());
        }
    }

    std::string text;
    if (char* json = yyjson_mut_write(doc, YYJSON_WRITE_PRETTY_TWO_SPACES, nullptr)) {
        text = json;
        free(json); // NOLINT: memory given by yyjson's default allocator (malloc)
    }
    yyjson_mut_doc_free(doc);
    return text + "\n";
}

std::string exportSessionsCsv(const ExportData& data, char separator) {
    std::map<GameId, std::string> names;
    for (const auto& g : data.games) {
        names[g.id] = g.name;
    }
    const std::string sep(1, separator);
    std::string out = "\xEF\xBB\xBF"; // UTF-8 BOM
    out += "game_id" + sep + "game" + sep + "start_utc" + sep + "end_utc" + sep + "minutes" + sep + "average_fps\r\n";
    for (const auto& s : data.sessions) {
        const auto name = names.find(s.game);
        const double minutes = static_cast<double>(s.duration().count()) / 60.0;
        std::string fps = s.averageFps ? std::format("{:.0f}", *s.averageFps) : std::string();
        std::string mins = std::format("{:.1f}", minutes);
        if (separator == ';') {
            std::ranges::replace(mins, '.', ','); // French spreadsheets read "12,5"
        }
        out += csvField(s.game, separator) + sep + csvField(name != names.end() ? name->second : std::string(), separator) +
               sep + isoTime(s.start) + sep + isoTime(s.end) + sep + mins + sep + fps + "\r\n";
    }
    return out;
}

ExportData DataExport::collect() {
    ExportData data;
    data.exportedAt = Clock::now();
    data.games = storage_.loadGames();
    data.sessions = storage_.allSessions();
    for (const auto& g : data.games) {
        auto note = storage_.note(g.id);
        if (!note.empty()) {
            data.notes.emplace(g.id, std::move(note));
        }
        if (const auto when = finishedAt(storage_, g.id)) {
            data.finished.emplace(g.id, *when);
        }
    }
    for (const auto& c : storage_.collections()) {
        data.collections.push_back(ExportCollection{c.name, storage_.gamesInCollection(c.id)});
    }
    return data;
}

bool DataExport::write(const ExportData& data, const std::filesystem::path& jsonFile, char csvSeparator) {
    const auto save = [](const std::filesystem::path& file, const std::string& text) {
        std::ofstream out(file, std::ios::binary | std::ios::trunc);
        out.write(text.data(), static_cast<std::streamsize>(text.size()));
        return static_cast<bool>(out);
    };
    auto csvFile = jsonFile;
    csvFile.replace_extension(".csv");
    return save(jsonFile, exportJson(data)) && save(csvFile, exportSessionsCsv(data, csvSeparator));
}

} // namespace hurbex
