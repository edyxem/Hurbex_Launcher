#pragma once
// Export of the player's data (F-ST-06): everything Hurbex keeps on the PC, in two files the
// player owns and can open elsewhere:
//   - <name>.json: library, playtime, sessions, notes and collections (format "hurbex-export" 1);
//   - <name>.csv: one line per session, for a spreadsheet.
// Nothing is sent anywhere. Building the texts is pure (tested); collect() and write() touch
// the disk: call them on a worker thread.

#include "hurbex/core/Collection.h"
#include "hurbex/core/Game.h"
#include "hurbex/core/Session.h"
#include "hurbex/core/ports/IStorage.h"

#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace hurbex {

struct ExportCollection {
    std::string name;
    std::vector<GameId> games;
};

// Everything that goes into an export, read from the local database.
struct ExportData {
    std::vector<Game> games;       // installed now
    std::vector<Game> uninstalled; // no longer there, but with playtime, a note or a collection
    std::vector<Session> sessions;
    std::map<GameId, std::string> notes;
    std::map<GameId, Clock::time_point> finished; // "I finished this game"
    std::vector<ExportCollection> collections;
    Clock::time_point exportedAt{};
};

// The JSON text (UTF-8, indented). Times are written in UTC, ISO 8601 ("2026-11-20T18:04:00Z").
[[nodiscard]] std::string exportJson(const ExportData& data);

// The CSV text of the sessions, starting with a header line. `separator` is ';' for French
// spreadsheets (the comma is their decimal mark) and ',' otherwise. Starts with a UTF-8 BOM so
// that spreadsheets read the accents.
[[nodiscard]] std::string exportSessionsCsv(const ExportData& data, char separator);

class DataExport {
public:
    explicit DataExport(IStorage& storage) : storage_(storage) {}

    // Reads everything from the database (worker thread).
    [[nodiscard]] ExportData collect();

    // Writes `jsonFile` and the CSV next to it (same name, .csv). False if a file cannot be written.
    static bool write(const ExportData& data, const std::filesystem::path& jsonFile, char csvSeparator);

private:
    IStorage& storage_;
};

} // namespace hurbex
