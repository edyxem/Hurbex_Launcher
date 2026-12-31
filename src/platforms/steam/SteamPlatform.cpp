#include "hurbex/platforms/SteamPlatform.h"

#include "hurbex/core/ReadFile.h"
#include "hurbex/core/Utf8Path.h"
#include "hurbex/platforms/Vdf.h"

#include <charconv>
#include <cstdint>
#include <set>
#include <system_error>

namespace fs = std::filesystem;

namespace hurbex {
namespace {

// Bits de StateFlags dans les appmanifest (EAppState of the Steamworks SDK).
constexpr unsigned kUpdateRequired = 2;
constexpr unsigned kFullyInstalled = 4;
constexpr unsigned kUpdateRunning = 256;
constexpr unsigned kUpdatePaused = 512;
constexpr unsigned kUpdateStarted = 1024;
// Any of these means "the game has to be updated before it can be played".
constexpr unsigned kAnyUpdate = kUpdateRequired | kUpdateRunning | kUpdatePaused | kUpdateStarted;

std::uint64_t number(const std::optional<std::string>& text) {
    std::uint64_t value = 0;
    if (text) {
        std::from_chars(text->data(), text->data() + text->size(), value); // invalid text = 0
    }
    return value;
}

// Entrées Steam qui ne sont pas des jeux.
const std::set<std::string> kNotGames = {"228980" /* Steamworks Common Redistributables */};

std::optional<std::string> readSmallFile(const fs::path& path) {
    // Steam's files are a few kilobytes: a far bigger one is not Steam's (never read into memory).
    constexpr std::uintmax_t kMaxSize = 4U * 1024U * 1024U;
    std::error_code ec;
    if (const auto size = fs::file_size(path, ec); ec || size > kMaxSize) {
        return std::nullopt;
    }
    return readFile(path);
}

} // namespace

SteamPlatform::SteamPlatform(ISystem& system, fs::path steamRoot) : system_(system), steamRoot_(std::move(steamRoot)) {}

fs::path SteamPlatform::root() const {
    if (!steamRoot_.empty()) {
        return steamRoot_;
    }
    if (auto path = system_.registryString(RegistryRoot::CurrentUser, "Software\\Valve\\Steam", "SteamPath")) {
        return fs::path(*path);
    }
    return {};
}

bool SteamPlatform::isInstalled() const {
    std::error_code ec;
    const auto r = root();
    return !r.empty() && fs::is_directory(r / "steamapps", ec);
}

std::optional<Game> SteamPlatform::parseAppManifest(std::string_view text, const fs::path& libraryDir) {
    const auto rootNode = vdf::parse(text);
    if (!rootNode) {
        return std::nullopt;
    }
    const vdf::Node* app = rootNode->child("appstate");
    if (app == nullptr) {
        return std::nullopt;
    }
    const auto appId = app->value("appid");
    const auto name = app->value("name");
    const auto installDir = app->value("installdir");
    if (!appId || !name || !installDir || kNotGames.contains(*appId)) {
        return std::nullopt;
    }
    unsigned flags = 0;
    if (const auto f = app->value("stateflags")) {
        std::from_chars(f->data(), f->data() + f->size(), flags); // valeur invalide = 0
    }
    // An update is also waiting when Steam still has bytes to download for an installed game
    // (queued or scheduled update): BytesToDownload > BytesDownloaded.
    const auto toDownload = number(app->value("bytestodownload"));
    const auto downloaded = number(app->value("bytesdownloaded"));
    const bool updateRequired = (flags & kAnyUpdate) != 0 || (toDownload > 0 && downloaded < toDownload);
    const fs::path gameDir = libraryDir / "steamapps" / "common" / *installDir;
    std::error_code ec;
    // Installé = drapeau « complet », ou mise à jour en attente d'un jeu déjà présent sur le disque.
    // Un premier téléchargement (dossier absent) n'est pas un jeu installé.
    if ((flags & kFullyInstalled) == 0 && !(updateRequired && fs::is_directory(gameDir, ec))) {
        return std::nullopt;
    }

    Game g;
    g.platform = PlatformId::Steam;
    g.platformGameId = *appId;
    g.id = makeGameId(PlatformId::Steam, *appId);
    g.name = *name;
    g.installDir = gameDir;
    g.needsUpdate = updateRequired;
    return g;
}

std::vector<Game> SteamPlatform::detect() const {
    std::vector<Game> games;
    const fs::path steamRoot = root();
    if (steamRoot.empty()) {
        return games;
    }

    // 1. Les bibliothèques Steam (il peut y en avoir sur plusieurs disques).
    std::vector<fs::path> libraries{steamRoot};
    if (const auto text = readSmallFile(steamRoot / "steamapps" / "libraryfolders.vdf")) {
        if (const auto node = vdf::parse(*text)) {
            if (const vdf::Node* folders = node->child("libraryfolders")) {
                for (const auto& [key, lib] : folders->children) {
                    if (const auto path = lib.value("path")) {
                        const fs::path p(*path);
                        if (p != steamRoot) {
                            libraries.push_back(p);
                        }
                    }
                }
            }
        }
    }

    // 2. Un appmanifest par jeu installé.
    std::set<std::string> seen;
    std::error_code ec;
    for (const auto& lib : libraries) {
        for (const auto& entry : fs::directory_iterator(lib / "steamapps", ec)) {
            const auto file = pathToUtf8(entry.path().filename()); // .string() throws on a Japanese name
            if (!file.starts_with("appmanifest_") || entry.path().extension() != ".acf") {
                continue;
            }
            if (const auto text = readSmallFile(entry.path())) {
                if (auto game = parseAppManifest(*text, lib); game && seen.insert(game->id).second) {
                    games.push_back(std::move(*game));
                }
            }
        }
    }
    return games;
}

LaunchResult SteamPlatform::launch(const Game& game, const LaunchOptions& options) {
    std::string uri;
    if (options.openPlatformLauncher || game.needsUpdate) {
        uri = "steam://nav/games/details/" + game.platformGameId; // « Mettre à jour » : la bonne page
    } else if (options.extraArguments.empty()) {
        uri = "steam://rungameid/" + game.platformGameId;
    } else {
        uri = "steam://run/" + game.platformGameId + "//" + options.extraArguments + "/";
    }
    if (!system_.openUri(uri)) {
        return {.ok = false, .processId = std::nullopt, .error = "error.launch_failed"};
    }
    return {.ok = true, .processId = std::nullopt, .error = {}};
}

bool SteamPlatform::closeLauncher() {
    // Commande officielle : Steam se ferme proprement (synchro cloud comprise).
    return system_.isProcessRunning("steam.exe") && system_.openUri("steam://exit");
}

} // namespace hurbex
