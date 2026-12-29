#include "hurbex/saves/SaveService.h"

#include "hurbex/core/Events.h"

#include <algorithm>
#include <chrono>
#include <ctime>
#include <cwctype>
#include <format>
#include <map>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

namespace hurbex {
namespace {

// "steam:570" -> "steam_570" : utilisable comme nom de dossier.
std::string folderName(const GameId& id) {
    std::string out = id;
    std::ranges::replace_if(out, [](char c) { return c == ':' || c == '/' || c == '\\' || c == '*' || c == '?' ||
                                                     c == '"' || c == '<' || c == '>' || c == '|'; }, '_');
    return out;
}

// "20261120-001502": folder name of a copy, in local time. Written by hand on purpose:
// std::format("{:%Y%m%d-%H%M%S}") on a system_clock time also looks up the time-zone
// database of the C++ library, and that failed ("string too long") for a few minutes
// after midnight on the development PC (2026-11-20, test "Saves: backup…").
std::string folderStamp(std::chrono::system_clock::time_point when) {
    const std::time_t t = std::chrono::system_clock::to_time_t(when);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &t);
#else
    localtime_r(&t, &local);
#endif
    return std::format("{:04}{:02}{:02}-{:02}{:02}{:02}", local.tm_year + 1900, local.tm_mon + 1, local.tm_mday,
                       local.tm_hour, local.tm_min, local.tm_sec);
}

// Do the two folders hold the same files (names and sizes)? False when one cannot be read.
bool sameFiles(const fs::path& a, const fs::path& b);

std::uint64_t folderSize(const fs::path& dir) {
    std::uint64_t total = 0;
    std::error_code ec;
    for (const auto& entry : fs::recursive_directory_iterator(dir, ec)) {
        if (entry.is_regular_file(ec)) {
            total += entry.file_size(ec);
        }
    }
    return total;
}

// The files of a folder (path inside it -> size and date); nothing if it cannot be read.
// Windows keeps the date of a file it copies: an untouched save has the same one in its copy.
using FileList = std::map<fs::path, std::pair<std::uintmax_t, fs::file_time_type>>;
std::optional<FileList> listFiles(const fs::path& dir) {
    FileList files;
    std::error_code ec;
    for (fs::recursive_directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        if (!it->is_regular_file(ec) || ec) {
            continue;
        }
        const auto size = it->file_size(ec);
        const auto date = ec ? fs::file_time_type{} : it->last_write_time(ec);
        if (ec) {
            break;
        }
        files.emplace(it->path().lexically_relative(dir), std::pair{size, date});
    }
    if (ec) {
        return std::nullopt;
    }
    return files;
}

bool sameFiles(const fs::path& a, const fs::path& b) {
    const auto left = listFiles(a);
    const auto right = listFiles(b);
    return left && right && std::ranges::equal(*left, *right, [](const auto& x, const auto& y) {
               return x.first == y.first && x.second.first == y.second.first; // the dates may differ (network drives)
           });
}

// One spelling per folder: "C:\Games\X\\" and "c:/games/x" are the same folder on Windows.
std::wstring comparable(const fs::path& folder) {
    std::wstring text = folder.lexically_normal().generic_wstring();
    std::ranges::transform(text, text.begin(), [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
    while (text.size() > 1 && text.back() == L'/' && !(text.size() == 3 && text[1] == L':')) {
        text.pop_back(); // "c:/games/" -> "c:/games", but "c:/" stays a drive
    }
    return text;
}

// Is `inner` the folder `outer` itself, or somewhere inside it?
bool sameOrInside(const std::wstring& inner, const std::wstring& outer) {
    if (outer.empty() || !inner.starts_with(outer)) {
        return false;
    }
    return inner.size() == outer.size() || outer.back() == L'/' || inner[outer.size()] == L'/';
}

} // namespace

SaveFolderProblem checkSaveFolder(const fs::path& folder, const std::vector<fs::path>& protectedFolders) {
    if (folder.empty()) {
        return SaveFolderProblem::Empty;
    }
    if (!folder.is_absolute()) {
        return SaveFolderProblem::NotAbsolute;
    }
    if (!folder.lexically_normal().has_relative_path()) {
        return SaveFolderProblem::TooBroad; // "C:\\", "\\server\share": a whole drive
    }
    const auto self = comparable(folder);
    for (const auto& kept : protectedFolders) {
        if (!kept.empty() && sameOrInside(comparable(kept), self)) {
            return SaveFolderProblem::TooBroad; // Documents itself, or C:\Users that contains it
        }
    }
    return SaveFolderProblem::None;
}

SaveService::SaveService(IStorage& storage, EventBus& bus, fs::path backupRoot)
    : storage_(storage), bus_(bus), root_(std::move(backupRoot)) {}

SaveFolderProblem SaveService::check(const fs::path& saveDir, const fs::path& gameFolder) const {
    auto kept = protected_;
    kept.push_back(gameFolder); // the game's folder itself: a restore would replace the game
    const auto problem = checkSaveFolder(saveDir, kept);
    if (problem != SaveFolderProblem::None) {
        return problem;
    }
    // Inside Hurbex's own copies: a restore would mix the copies up.
    if (!root_.empty() && (sameOrInside(comparable(saveDir), comparable(root_)) ||
                           sameOrInside(comparable(root_), comparable(saveDir)))) {
        return SaveFolderProblem::TooBroad;
    }
    return SaveFolderProblem::None;
}

std::optional<SaveCopy> SaveService::backup(const GameId& game, const fs::path& saveDir, bool automatic) {
    std::error_code ec;
    if (check(saveDir) != SaveFolderProblem::None || !fs::is_directory(saveDir, ec)) {
        return std::nullopt;
    }
    const auto now = std::chrono::system_clock::now();
    const auto stamp = folderStamp(now);
    fs::path target = root_ / folderName(game) / stamp;
    for (int n = 2; fs::exists(target, ec); ++n) {
        target = root_ / folderName(game) / std::format("{}-{}", stamp, n);
    }
    fs::create_directories(target, ec);
    if (ec) {
        bus_.publish(events::SauvegardeRatee{game});
        return std::nullopt;
    }
    fs::copy(saveDir, target, fs::copy_options::recursive, ec);
    if (ec) {
        fs::remove_all(target, ec);
        bus_.publish(events::SauvegardeRatee{game});
        return std::nullopt;
    }

    SaveCopy copy{game, now, target, folderSize(target), automatic};
    storage_.addSaveCopy(copy);
    bus_.publish(events::SauvegardeCopiee{copy});
    prune(game);
    return copy;
}

bool SaveService::needsCopy(const GameId& game, const fs::path& saveDir) const {
    std::error_code ec;
    if (check(saveDir) != SaveFolderProblem::None || !fs::is_directory(saveDir, ec)) {
        return false;
    }
    const auto current = listFiles(saveDir);
    if (!current) {
        return true;
    }
    if (current->empty()) {
        return false;
    }
    const auto copies = storage_.saveCopiesFor(game);
    const auto newest = std::ranges::max_element(copies, {}, &SaveCopy::createdAt);
    return newest == copies.end() || listFiles(newest->location) != current;
}

bool SaveService::restore(const SaveCopy& copy, const fs::path& saveDir, const fs::path& gameFolder) {
    std::error_code ec;
    if (check(saveDir, gameFolder) != SaveFolderProblem::None || !fs::is_directory(copy.location, ec)) {
        return false;
    }
    // 0. A copy that lost files since it was made (deleted by hand, damaged disk) is not put back.
    if (folderSize(copy.location) != copy.sizeBytes) {
        return false;
    }
    // 1. Copie de sécurité de l'état actuel (obligatoire).
    fs::path safety;
    if (fs::exists(saveDir, ec) && !fs::is_empty(saveDir, ec)) {
        const auto made = backup(copy.game, saveDir, /*automatic=*/false);
        if (!made) {
            return false; // pas de copie de sécurité = pas de restauration
        }
        safety = made->location;
    }
    // 2. The current saves are moved aside in one step: nothing is deleted yet. Windows refuses
    //    it while a file inside is open (the game is running): then nothing changed at all.
    fs::path aside;
    if (fs::exists(saveDir, ec)) {
        aside = saveDir;
        aside += L".hurbex-old";
        for (int n = 2; fs::exists(aside, ec); ++n) {
            aside = saveDir;
            aside += std::format(L".hurbex-old-{}", n);
        }
        fs::rename(saveDir, aside, ec);
        if (ec) {
            return false;
        }
    }
    // 3. The chosen copy goes in. On failure: the half-made folder (Hurbex's own) goes, the old saves come back.
    fs::create_directories(saveDir, ec);
    if (!ec) {
        fs::copy(copy.location, saveDir, fs::copy_options::recursive, ec);
    }
    if (ec || !sameFiles(copy.location, saveDir)) {
        std::error_code ignored;
        fs::remove_all(saveDir, ignored);
        if (!aside.empty()) {
            fs::rename(aside, saveDir, ignored);
        }
        return false;
    }
    // 4. Only now the old saves are deleted: they are in the safety copy of step 1. If it does not
    //    hold every file, they stay beside ("….hurbex-old"): too much is better than a lost save.
    if (!aside.empty() && (safety.empty() || sameFiles(aside, safety))) {
        fs::remove_all(aside, ec);
    }
    return true;
}

void SaveService::prune(const GameId& game) {
    auto copies = storage_.saveCopiesFor(game);
    std::vector<SaveCopy> automatic;
    for (auto& c : copies) {
        if (c.automatic) {
            automatic.push_back(std::move(c));
        }
    }
    if (automatic.size() <= keepCount_) {
        return;
    }
    std::ranges::sort(automatic, [](const SaveCopy& a, const SaveCopy& b) { return a.createdAt > b.createdAt; });
    std::error_code ec;
    for (std::size_t i = keepCount_; i < automatic.size(); ++i) {
        // Les copies manuelles et les copies de sécurité ne sont jamais supprimées ici.
        fs::remove_all(automatic[i].location, ec);
        if (!ec) {
            storage_.removeSaveCopy(automatic[i]); // otherwise the game page would list a copy that is gone
        }
    }
}

} // namespace hurbex
