#include "hurbex/hub/Captures.h"

#include <algorithm>
#include <cctype>
#include <system_error>

namespace hurbex {
namespace {

std::string lettersAndDigits(std::string_view text) {
    std::string out;
    for (const char ch : text) {
        const auto c = static_cast<unsigned char>(ch);
        if (std::isalnum(c) != 0) {
            out.push_back(static_cast<char>(std::tolower(c)));
        }
    }
    return out;
}

bool isPicture(const std::filesystem::path& file) {
    std::string extension = file.extension().string();
    std::ranges::transform(extension, extension.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return extension == ".jpg" || extension == ".jpeg" || extension == ".png";
}

// The pictures directly inside `folder` (not its sub-folders: Steam keeps its thumbnails there).
void addPictures(const std::filesystem::path& folder, std::vector<CaptureFile>& out,
                 bool (*keep)(const std::filesystem::path&, std::string_view), std::string_view gameName) {
    std::error_code error;
    if (folder.empty() || !std::filesystem::is_directory(folder, error)) {
        return;
    }
    for (const auto& entry : std::filesystem::directory_iterator(folder, error)) {
        std::error_code entryError;
        if (!entry.is_regular_file(entryError) || !isPicture(entry.path())) {
            continue;
        }
        if (keep != nullptr && !keep(entry.path(), gameName)) {
            continue;
        }
        out.push_back({entry.path(), entry.last_write_time(entryError)});
    }
}

// The file name as UTF-8 bytes (path::string() may throw on letters outside the system code page).
std::string utf8Name(const std::filesystem::path& file) {
    const std::u8string name = file.filename().u8string();
    return {name.begin(), name.end()};
}

bool gameBarKeep(const std::filesystem::path& file, std::string_view gameName) {
    return gameBarFileMatches(utf8Name(file), gameName);
}

} // namespace

CaptureFolders captureFolders(const ISystem& system) {
    CaptureFolders folders;
    std::error_code error;
    if (const auto steam = system.registryString(RegistryRoot::CurrentUser, "Software\\Valve\\Steam", "SteamPath")) {
        const std::filesystem::path userdata = std::filesystem::path(*steam) / "userdata";
        if (std::filesystem::is_directory(userdata, error)) {
            for (const auto& account : std::filesystem::directory_iterator(userdata, error)) {
                std::error_code accountError;
                if (account.is_directory(accountError)) {
                    folders.steamUserdata.push_back(account.path());
                }
            }
        }
    }
    // The Videos folder, wherever the player moved it (OneDrive…): "Shell Folders" has it expanded.
    if (const auto videos = system.registryString(
            RegistryRoot::CurrentUser, "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Shell Folders", "My Video")) {
        folders.gameBar = std::filesystem::path(*videos) / "Captures";
    }
    return folders;
}

std::optional<std::string> steamAppId(const GameId& id) {
    constexpr std::string_view prefix = "steam:";
    if (!id.starts_with(prefix) || id.size() == prefix.size()) {
        return std::nullopt;
    }
    std::string number = id.substr(prefix.size());
    if (!std::ranges::all_of(number, [](unsigned char c) { return std::isdigit(c) != 0; })) {
        return std::nullopt;
    }
    return number;
}

bool gameBarFileMatches(std::string_view fileName, std::string_view gameName) {
    const std::string game = lettersAndDigits(gameName);
    return game.size() >= 3 && lettersAndDigits(fileName).starts_with(game);
}

std::vector<CaptureFile> findCaptures(const Game& game, const CaptureFolders& folders) {
    std::vector<CaptureFile> found;
    if (const auto appId = steamAppId(game.id)) {
        for (const auto& account : folders.steamUserdata) {
            addPictures(account / "760" / "remote" / *appId / "screenshots", found, nullptr, {});
        }
    }
    addPictures(folders.gameBar, found, &gameBarKeep, game.name);
    std::ranges::sort(found, [](const CaptureFile& a, const CaptureFile& b) { return a.taken > b.taken; });
    return found;
}

std::filesystem::path capturesFolder(const std::vector<CaptureFile>& found) {
    // The folder of the newest capture: Steam's folder for this game, or the Game Bar folder.
    return found.empty() ? std::filesystem::path() : found.front().file.parent_path();
}

} // namespace hurbex
