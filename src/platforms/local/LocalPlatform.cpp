#include "hurbex/platforms/LocalPlatform.h"

#include "hurbex/core/Utf8Path.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <string_view>
#include <system_error>

namespace fs = std::filesystem;

namespace hurbex {
namespace {

std::string lower(std::string s) {
    std::ranges::transform(s, s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

// Letters and digits only, small: "Hollow_Knight" and "hollow knight.exe" give the same text.
std::string simple(const std::string& text) {
    std::string out;
    for (const unsigned char c : text) {
        if (std::isalnum(c) != 0) {
            out += static_cast<char>(std::tolower(c));
        }
    }
    return out;
}

bool looksLikeTool(const std::string& filename) {
    static constexpr std::array<std::string_view, 13> kWords = {
        "unins", "setup", "install", "crash", "redist", "vc_redist", "dxsetup", "update", "launcherhelper",
        "quicksfv", "prereq", "dxweb", "dotnet"};
    const auto name = lower(filename);
    return std::ranges::any_of(kWords, [&](std::string_view w) { return name.find(w) != std::string::npos; });
}

// Folders of installers and checksums that come with a game (or with a repack that was not
// installed yet): nothing inside is the game.
bool isToolFolder(const std::string& folderName) {
    static constexpr std::array<std::string_view, 13> kFolders = {
        "_redist", "redist", "_commonredist", "commonredist", "directx", "md5", "prerequisites",
        "prereqs", "_installer", "installer", "installers", "dotnet", "vcredist"};
    const auto name = lower(folderName);
    return std::ranges::find(kFolders, name) != kFolders.end();
}

// Folders that are never a game, when a whole drive ("D:\\") is chosen as games folder: those of
// Windows, and a folder of tools. "$..." covers the recycle bin ("$RECYCLE.BIN", where a deleted
// game would come back) and the folders of Windows updates.
bool isNotAGameFolder(const std::string& folderName) {
    static constexpr std::array<std::string_view, 14> kFolders = {
        "system volume information", "windows", "windows.old", "program files", "program files (x86)",
        "programdata", "users", "recovery", "perflogs", "msocache", "config.msi", "documents and settings",
        "tools", "outils"};
    const auto name = lower(folderName);
    return name.starts_with('$') || std::ranges::find(kFolders, name) != kFolders.end();
}

} // namespace

LocalPlatform::LocalPlatform(ISystem& system, std::vector<fs::path> folders)
    : ExecutablePlatform(system, PlatformId::Local, std::nullopt), folders_(std::move(folders)) {}

std::vector<fs::path> LocalPlatform::parseFolders(std::string_view setting) {
    std::vector<fs::path> folders;
    while (!setting.empty()) {
        const auto end = setting.find('\n');
        auto line = setting.substr(0, end);
        setting.remove_prefix(end == std::string_view::npos ? setting.size() : end + 1);
        // Spaces and the '\r' of Windows line ends around a line are not part of the path.
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) {
            line.remove_suffix(1);
        }
        while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) {
            line.remove_prefix(1);
        }
        if (line.empty()) {
            continue;
        }
        auto folder = pathFromUtf8(line);
        if (std::ranges::find(folders, folder) == folders.end()) { // the same folder twice = once
            folders.push_back(std::move(folder));
        }
    }
    return folders;
}

std::string LocalPlatform::formatFolders(const std::vector<fs::path>& folders) {
    std::string text;
    for (const auto& folder : folders) {
        if (!text.empty()) {
            text += '\n';
        }
        text += pathToUtf8(folder);
    }
    return text;
}

std::string LocalPlatform::cleanFolderName(const std::string& folder) {
    // 1. Text in brackets: [Repack], (2019), {GOG}.
    std::string s;
    int depth = 0;
    for (const char c : folder) {
        if (c == '[' || c == '(' || c == '{') {
            ++depth;
        } else if ((c == ']' || c == ')' || c == '}') && depth > 0) {
            --depth;
            s += ' ';
        } else if (depth == 0) {
            s += c;
        }
    }
    // 2. Words, cut on spaces, dots and underscores; a hyphen inside a word is kept
    //    ("Half-Life") unless the part after it is noise ("pcsx2-v2.7-windows").
    static const std::array<std::string_view, 15> kNoise = {"repack", "portable", "x64", "x86", "win64", "win32",
                                                             "windows", "setup", "gog", "rip", "qt", "multi",
                                                             "multi2", "multi5", "multi10"};
    const auto noisy = [](std::string part) {
        part = lower(part);
        if (part.empty()) {
            return true;
        }
        if (std::ranges::find(kNoise, part) != kNoise.end()) {
            return true;
        }
        // Versions and builds: v1, v1.0.1n, v20240912, build123, 1.2.3, 20240912.
        std::size_t i = (part[0] == 'v' && part.size() > 1 && std::isdigit(static_cast<unsigned char>(part[1])) != 0) ? 1 : 0;
        if (part.starts_with("build") && part.size() > 5) {
            i = 5;
        }
        const bool startsWithDigit = i < part.size() && std::isdigit(static_cast<unsigned char>(part[i])) != 0;
        return startsWithDigit && (i > 0 || part.size() >= 6 || part.find('.') != std::string::npos);
    };
    // Versions keep their dots ("v1.0.1N"): cut on dots only when they separate words.
    std::vector<std::string> words;
    std::string word;
    const auto flush = [&] {
        if (!word.empty()) {
            words.push_back(word);
            word.clear();
        }
    };
    for (std::size_t k = 0; k < s.size(); ++k) {
        const char c = s[k];
        const bool dotInVersion = c == '.' && !word.empty() && k + 1 < s.size() &&
                                  std::isdigit(static_cast<unsigned char>(s[k + 1])) != 0 &&
                                  std::isdigit(static_cast<unsigned char>(word.back())) != 0;
        if (c == ' ' || c == '_' || (c == '.' && !dotInVersion)) {
            flush();
        } else {
            word += c;
        }
    }
    flush();
    std::string out;
    for (const auto& w : words) {
        // Parts joined by hyphens: drop the noisy ones, keep the others joined.
        std::string kept;
        std::size_t start = 0;
        while (start <= w.size()) {
            const auto end = std::min(w.find('-', start), w.size());
            const std::string part = w.substr(start, end - start);
            if (!noisy(part)) {
                kept += (kept.empty() ? "" : "-") + part;
            }
            start = end + 1;
        }
        if (w == "-") {
            kept = "-"; // "MARVEL Tokon - Fighting Souls"
        }
        if (!kept.empty()) {
            out += (out.empty() ? "" : " ") + kept;
        }
    }
    while (out.ends_with(" -") || out.ends_with("-")) {
        out.erase(out.find_last_not_of(" -") + 1);
    }
    if (out.starts_with("- ")) {
        out.erase(0, 2);
    }
    return out.empty() ? folder : out;
}

bool LocalPlatform::isInstalled() const {
    std::scoped_lock lock(mutex_);
    return !folders_.empty();
}

void LocalPlatform::setFolders(std::vector<fs::path> folders) {
    std::scoped_lock lock(mutex_);
    folders_ = std::move(folders);
}

std::vector<fs::path> LocalPlatform::folders() const {
    std::scoped_lock lock(mutex_);
    return folders_;
}

fs::path LocalPlatform::pickExecutable(const fs::path& gameDir) {
    // The game's folder and three levels below (Unreal games: Game/Binaries/Win64/Game.exe).
    // Choice, in this order:
    //   1. an exe with the folder's name ("Celeste/Celeste.exe"), the highest one first;
    //   2. otherwise the biggest exe of the folder or one level below (bin/…);
    //   3. otherwise the biggest exe found deeper.
    // Installers, uninstallers, crash reporters and updaters are never chosen.
    struct Candidate {
        fs::path path;
        std::uintmax_t size = 0;
        int depth = 0;
        bool named = false;
    };
    std::vector<Candidate> found;
    const std::string folderName = simple(pathToUtf8(gameDir.filename()));
    std::error_code ec;
    for (auto it = fs::recursive_directory_iterator(gameDir, fs::directory_options::skip_permission_denied, ec);
         it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (ec) {
            break;
        }
        if (it.depth() >= 3) {
            it.disable_recursion_pending(); // files at depth 3 are read, not their subfolders
        }
        const auto& path = it->path();
        // (pathToUtf8, never .string(): a Japanese or Chinese file name would throw.)
        if (it->is_directory(ec) && isToolFolder(pathToUtf8(path.filename()))) {
            it.disable_recursion_pending(); // _Redist, MD5…: not looked into
            continue;
        }
        if (!it->is_regular_file(ec) || lower(pathToUtf8(path.extension())) != ".exe" ||
            looksLikeTool(pathToUtf8(path.filename()))) {
            continue;
        }
        const auto size = it->file_size(ec);
        if (ec) {
            continue;
        }
        const std::string stem = simple(pathToUtf8(path.stem()));
        const bool named = !folderName.empty() && !stem.empty() &&
                           (stem == folderName || stem.starts_with(folderName) || folderName.starts_with(stem));
        found.push_back(Candidate{path, size, it.depth(), named});
    }
    const auto better = [](const Candidate& a, const Candidate& b) {
        // The highest first, then the biggest.
        return a.depth != b.depth ? a.depth < b.depth : a.size > b.size;
    };
    const Candidate* best = nullptr;
    for (const auto& c : found) { // 1. named after the folder
        if (c.named && (best == nullptr || better(c, *best))) {
            best = &c;
        }
    }
    for (int round = 0; best == nullptr && round < 2; ++round) { // 2. shallow, then 3. deeper
        for (const auto& c : found) {
            const bool shallow = c.depth <= 1;
            if (shallow == (round == 0) && (best == nullptr || c.size > best->size)) {
                best = &c;
            }
        }
    }
    return best != nullptr ? best->path : fs::path();
}

std::vector<Game> LocalPlatform::detect() const {
    std::vector<Game> games;
    std::error_code ec;
    for (const auto& folder : folders()) {
        for (const auto& entry : fs::directory_iterator(folder, ec)) {
            if (!entry.is_directory(ec) || isNotAGameFolder(pathToUtf8(entry.path().filename()))) {
                continue;
            }
            const auto exe = pickExecutable(entry.path());
            if (exe.empty()) {
                continue;
            }
            Game g;
            g.platform = PlatformId::Local;
            g.platformGameId = pathToGenericUtf8(exe);
            g.id = makeGameId(PlatformId::Local, g.platformGameId);
            g.name = cleanFolderName(pathToUtf8(entry.path().filename()));
            g.installDir = entry.path();
            g.executable = exe;
            games.push_back(std::move(g));
        }
    }
    return games;
}

} // namespace hurbex
