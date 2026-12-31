#include "hurbex/platforms/EaPlatform.h"

#include "hurbex/core/ReadFile.h"
#include "hurbex/core/Utf8Path.h"
#include "hurbex/platforms/UninstallRegistry.h"

#include <algorithm>
#include <system_error>

namespace hurbex {
namespace {

// Texts between <tag> and </tag>, in order (installerdata.xml is simple: no attributes on these tags).
std::vector<std::string> tagValues(std::string_view xml, std::string_view tag) {
    std::vector<std::string> values;
    const std::string open = "<" + std::string(tag) + ">";
    const std::string close = "</" + std::string(tag) + ">";
    std::size_t pos = 0;
    while ((pos = xml.find(open, pos)) != std::string_view::npos) {
        const auto start = pos + open.size();
        const auto end = xml.find(close, start);
        if (end == std::string_view::npos) {
            break;
        }
        values.emplace_back(xml.substr(start, end - start));
        pos = end + close.size();
    }
    return values;
}

std::string trim(std::string text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    const auto last = text.find_last_not_of(" \t\r\n");
    return first == std::string::npos ? std::string() : text.substr(first, last - first + 1);
}

} // namespace

EaPlatform::EaPlatform(ISystem& system) : ExecutablePlatform(system, PlatformId::Ea, "EADesktop.exe") {}

EaPlatform::InstallerData EaPlatform::parseInstallerData(std::string_view xml) {
    InstallerData data;
    for (auto& id : tagValues(xml, "contentID")) {
        data.contentIds.push_back(trim(id));
    }
    // <runtime><launcher><filePath>[HKEY_LOCAL_MACHINE\...\Install Dir]Game\Game.exe</filePath>:
    // the part in brackets is "the game folder".
    for (const auto& launcher : tagValues(xml, "launcher")) {
        const auto paths = tagValues(launcher, "filePath");
        if (paths.empty()) {
            continue;
        }
        std::string path = trim(paths.front());
        if (path.starts_with('[')) {
            const auto close = path.find(']');
            path = close == std::string::npos ? std::string() : path.substr(close + 1);
        }
        if (!path.empty()) {
            data.launcherPath = path;
            break; // the first launcher is the main one (others: 32-bit, tools…)
        }
    }
    return data;
}

bool EaPlatform::isInstalled() const {
    for (const auto& e : readUninstallEntries(system_)) {
        if (e.displayName == "EA app" || e.displayName == "EA") {
            return true;
        }
    }
    return false;
}

std::vector<Game> EaPlatform::detect() const {
    std::vector<Game> games;
    for (const auto& e : readUninstallEntries(system_)) {
        if (e.publisher.find("Electronic Arts") == std::string::npos || e.installLocation.empty()) {
            continue;
        }
        std::error_code ec;
        const auto folder = pathFromUtf8(e.installLocation);
        const auto xmlFile = folder / "__Installer" / "installerdata.xml";
        if (!std::filesystem::is_regular_file(xmlFile, ec)) {
            continue; // not a game installed by the EA app (the EA app itself, or a deleted game)
        }
        const auto data = parseInstallerData(readFile(xmlFile).value_or(""));
        std::filesystem::path exe = data.launcherPath.empty() ? pathFromUtf8(iconPath(e.displayIcon))
                                                              : folder / pathFromUtf8(data.launcherPath);
        if (exe.empty() || !std::filesystem::is_regular_file(exe, ec)) {
            continue;
        }
        Game g;
        g.platform = PlatformId::Ea;
        g.platformGameId = data.contentIds.empty() ? e.name : data.contentIds.front();
        g.id = makeGameId(g.platform, g.platformGameId);
        if (std::ranges::any_of(games, [&](const Game& other) { return other.id == g.id; })) {
            continue; // listed twice (for all users and for this user)
        }
        g.name = e.displayName.empty() ? e.name : e.displayName;
        g.installDir = folder;
        g.executable = exe.lexically_normal();
        games.push_back(std::move(g));
    }
    return games;
}

LaunchResult EaPlatform::launch(const Game& game, const LaunchOptions& options) {
    if (options.openPlatformLauncher) {
        if (system_.openUri("origin2://library/open")) {
            return {.ok = true, .processId = std::nullopt, .error = {}};
        }
        return {.ok = false, .processId = std::nullopt, .error = "error.launch_failed"};
    }
    return ExecutablePlatform::launch(game, options); // the game opens the EA app itself when it needs it
}

} // namespace hurbex
