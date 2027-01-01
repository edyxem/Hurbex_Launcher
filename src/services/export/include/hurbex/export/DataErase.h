#pragma once
// "Delete all my data" (Settings › Library): everything Hurbex keeps in its folder
// (%LOCALAPPDATA%\Hurbex) is deleted: library, play time, sessions, notes, collections, badges,
// settings, covers, notifications. The games and their real saves are never touched.
//
// The database is open while Hurbex runs, so the erase is done in two steps:
//   1. askErase() writes a small file "erase-requested" in the folder; Hurbex then closes;
//   2. at the next start, eraseIfAsked() runs BEFORE the database is opened: it deletes the
//      files, then the request itself. Hurbex starts as on a new PC (welcome screen).
// The copies of game saves (folder "saves") are kept unless the player asked for them too:
// they are the only safety if a real save gets broken.

#include <filesystem>
#include <string>

namespace hurbex {

inline constexpr const char* kEraseRequestFile = "erase-requested";
inline constexpr const char* kSaveCopiesFolder = "saves";

// Asks for the erase at the next start. False if the request could not be written.
bool askErase(const std::filesystem::path& dataDir, bool withSaveCopies);

// Done at start, before the database opens. True when an erase was asked (and done).
bool eraseIfAsked(const std::filesystem::path& dataDir);

// The same button in the demo (--demo, --showcase): the demo has its own database in the same
// folder, and only this one goes. The request is another file on purpose: an older Hurbex knows
// only kEraseRequestFile, and would delete the real library.
inline constexpr const char* kDemoEraseRequestFile = "erase-demo-requested";
bool askDemoErase(const std::filesystem::path& dataDir, const std::string& database); // "demo.db"
bool eraseDemoIfAsked(const std::filesystem::path& dataDir);

} // namespace hurbex
