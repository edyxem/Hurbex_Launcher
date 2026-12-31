#pragma once
// The library file at start-up: opened (with a question to the player when it cannot be), and
// copied once a day.

#include "Composition.h"

#include <filesystem>
#include <memory>
#include <string>

namespace hurbex {

class Journal;

// French when Windows is in French, else English (the player changes it in Settings).
[[nodiscard]] std::string defaultLanguage();

// The modules, with the library file. When SQLite cannot open it (in use by another program,
// damaged, or made by a newer Hurbex), the player is asked instead of a crash at every start:
// keep the file aside and start with an empty library, or close Hurbex. Empty = close.
[[nodiscard]] std::unique_ptr<App> openApp(UiDispatcher& dispatcher, LibraryMode mode,
                                           const std::filesystem::path& exeDir, Journal& journal);

// Once a day, a safety copy of the library file (years of playtime are in it).
void makeDailyCopy(const std::filesystem::path& database, Journal& journal);

} // namespace hurbex
