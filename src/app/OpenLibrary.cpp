#include "OpenLibrary.h"

#include "hurbex/core/Utf8Path.h"
#include "hurbex/journal/Journal.h"
#include "hurbex/ui/Translator.h"

#include <chrono>
#include <format>
#include <windows.h>

namespace hurbex {
namespace {

// Moves the library file aside, with its "-wal" and "-shm" companions:
// hurbex.db -> hurbex.db.broken-20261129-153000. Nothing is deleted.
bool moveLibraryAside(const std::filesystem::path& database) {
    SYSTEMTIME now{};
    GetLocalTime(&now); // not std::format on a clock: see the note in SaveService.cpp
    const std::wstring stamp = std::format(L".broken-{:04}{:02}{:02}-{:02}{:02}{:02}", now.wYear, now.wMonth,
                                           now.wDay, now.wHour, now.wMinute, now.wSecond);
    bool moved = true;
    for (const wchar_t* suffix : {L"", L"-wal", L"-shm"}) {
        auto file = database;
        file += suffix;
        std::error_code ec;
        if (!std::filesystem::exists(file, ec)) {
            continue;
        }
        auto target = database;
        target += stamp + suffix;
        std::filesystem::rename(file, target, ec);
        moved = moved && !ec;
    }
    return moved;
}

} // namespace

std::string defaultLanguage() {
    return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_FRENCH ? "fr" : "en";
}

void makeDailyCopy(const std::filesystem::path& database, Journal& journal) {
    const auto copy = SqliteStorage::safetyCopyOf(database);
    std::error_code ec;
    const auto made = std::filesystem::last_write_time(copy, ec);
    if (!ec && std::filesystem::file_time_type::clock::now() - made < std::chrono::hours(24)) {
        return;
    }
    journal.write(SqliteStorage::safetyCopy(database, copy) ? "library.copied" : "library.copy_failed");
}

std::unique_ptr<App> openApp(UiDispatcher& dispatcher, LibraryMode mode, const std::filesystem::path& exeDir,
                             Journal& journal) {
    try {
        return std::make_unique<App>(dispatcher, mode);
    } catch (const std::exception&) {
        journal.write("library.not_opened");
    }
    Translator tr; // the language setting is in the file that cannot be read: Windows' language
    tr.load(exeDir / "ui" / "i18n" / (defaultLanguage() + ".json"));
    const auto wide = [&tr](const char* key) { return pathFromUtf8(tr.tr(key)).wstring(); };
    const auto database = App::databaseFile(mode);
    const std::wstring question =
        wide("startup.library_broken") + std::wstring(2, L'\n') + database.wstring();
    if (MessageBoxW(nullptr, question.c_str(), wide("app.title").c_str(),
                    MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) {
        return nullptr;
    }
    if (moveLibraryAside(database)) {
        // First the safety copy of the day (makeDailyCopy), then an empty library.
        std::error_code ec;
        if (std::filesystem::copy_file(SqliteStorage::safetyCopyOf(database), database, ec)) {
            try {
                auto app = std::make_unique<App>(dispatcher, mode);
                journal.write("library.restored", "from=safety_copy");
                return app;
            } catch (const std::exception&) {
                for (const wchar_t* suffix : {L"", L"-wal", L"-shm"}) { // only the copy just made
                    auto file = database;
                    std::filesystem::remove(file += suffix, ec);
                }
            }
        }
        journal.write("library.restarted_empty");
        try {
            return std::make_unique<App>(dispatcher, mode);
        } catch (const std::exception&) {
        }
    }
    MessageBoxW(nullptr, wide("startup.library_failed").c_str(), wide("app.title").c_str(),
                MB_OK | MB_ICONERROR);
    return nullptr;
}

} // namespace hurbex
