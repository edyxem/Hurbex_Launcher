#include "hurbex/platforms/RiotPlatform.h"

#include "hurbex/core/ReadFile.h"
#include "hurbex/core/Utf8Path.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <system_error>
#include <utility>
#include <yyjson.h>

namespace fs = std::filesystem;

namespace hurbex {
namespace {

// Display names of the Riot products (the folder only gives a technical id).
constexpr std::array<std::pair<std::string_view, std::string_view>, 4> kNames = {{
    {"valorant", "VALORANT"},
    {"league_of_legends", "League of Legends"},
    {"bacon", "Legends of Runeterra"},
    {"lion", "2XKO"},
}};

std::string displayName(std::string_view product) {
    for (const auto& [id, name] : kNames) {
        if (id == product) {
            return std::string(name);
        }
    }
    return std::string(product);
}

constexpr std::string_view kPatchline = ".live";
constexpr std::string_view kClientExe = "RiotClientServices.exe";
constexpr std::string_view kPublisher = "Riot Games"; // "Riot Games, Inc." in the signature

bool equalsIgnoringCase(std::string_view a, std::string_view b) {
    return a.size() == b.size() && std::ranges::equal(a, b, [](char x, char y) {
               return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
           });
}

} // namespace

RiotPlatform::RiotPlatform(ISystem& system, fs::path riotData)
    : ExecutablePlatform(system, PlatformId::Riot, "RiotClientServices.exe"), riotData_(std::move(riotData)) {}

std::optional<std::string> RiotPlatform::installPath(std::string_view yaml) {
    constexpr std::string_view kKey = "product_install_full_path:";
    const auto start = yaml.find(kKey);
    if (start == std::string_view::npos) {
        return std::nullopt;
    }
    auto value = yaml.substr(start + kKey.size());
    value = value.substr(0, value.find_first_of("\r\n"));
    const auto first = value.find_first_not_of(" \t\"'");
    const auto last = value.find_last_not_of(" \t\"'");
    if (first == std::string_view::npos) {
        return std::nullopt;
    }
    return std::string(value.substr(first, last - first + 1));
}

std::optional<std::string> RiotPlatform::clientPath(std::string_view json) {
    yyjson_doc* doc = yyjson_read(json.data(), json.size(), 0);
    if (doc == nullptr) {
        return std::nullopt;
    }
    std::optional<std::string> path;
    if (const char* v = yyjson_get_str(yyjson_obj_get(yyjson_doc_get_root(doc), "rc_default"))) {
        path = v;
    }
    yyjson_doc_free(doc);
    return path;
}

std::optional<fs::path> RiotPlatform::clientExe() const {
    const auto path = clientPath(readFile(riotData_ / "RiotClientInstalls.json").value_or(""));
    if (!path) {
        return std::nullopt;
    }
    // Only the Riot Client itself (the file is in C:\ProgramData: see isTrustedClient).
    auto exe = pathFromUtf8(*path);
    if (!equalsIgnoringCase(pathToUtf8(exe.filename()), kClientExe)) {
        return std::nullopt;
    }
    return exe;
}

bool RiotPlatform::isTrustedClient(const fs::path& exe) const {
    const auto signer = system_.signerOf(exe);
    return signer && signer->starts_with(kPublisher);
}

bool RiotPlatform::isProductId(std::string_view product) {
    return !product.empty() && product.size() <= 64 && std::ranges::all_of(product, [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
    });
}

bool RiotPlatform::isInstalled() const { return clientExe().has_value(); }

std::vector<Game> RiotPlatform::detect() const {
    std::vector<Game> games;
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(riotData_ / "Metadata", ec)) {
        const std::string folder = pathToUtf8(entry.path().filename());
        if (!entry.is_directory(ec) || !folder.ends_with(kPatchline) || folder == "Riot Client.live") {
            continue; // other patchlines (PBE) and the Riot Client itself are not games
        }
        const std::string product = folder.substr(0, folder.size() - kPatchline.size());
        if (!isProductId(product)) {
            continue; // "valorant", "league_of_legends": never text that would end up in the command line
        }
        const auto path =
            installPath(readFile(entry.path() / (folder + ".product_settings.yaml")).value_or(""));
        if (!path || !fs::is_directory(pathFromUtf8(*path), ec)) {
            continue; // uninstalled
        }
        Game g;
        g.platform = PlatformId::Riot;
        g.platformGameId = product;
        g.id = makeGameId(g.platform, product);
        g.name = displayName(product);
        g.installDir = pathFromUtf8(*path);
        games.push_back(std::move(g)); // the game process is found by the tracker in installDir
    }
    return games;
}

LaunchResult RiotPlatform::launch(const Game& game, const LaunchOptions& options) {
    const auto exe = clientExe();
    if (!exe) {
        return {.ok = false, .processId = std::nullopt, .error = "error.platform_missing"};
    }
    if (!isTrustedClient(*exe) || (!options.openPlatformLauncher && !isProductId(game.platformGameId))) {
        return {.ok = false, .processId = std::nullopt, .error = "error.not_signed"};
    }
    const std::string arguments = options.openPlatformLauncher
                                      ? std::string()
                                      : "--launch-product=" + game.platformGameId + " --launch-patchline=live";
    if (!system_.startProcess(*exe, arguments, exe->parent_path(), false)) {
        return {.ok = false, .processId = std::nullopt, .error = "error.launch_failed"};
    }
    return {.ok = true, .processId = std::nullopt, .error = {}};
}

} // namespace hurbex
