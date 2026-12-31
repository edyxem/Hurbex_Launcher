#include "hurbex/platforms/EpicPlatform.h"

#include "hurbex/core/ReadFile.h"

#include <system_error>
#include <yyjson.h>

namespace fs = std::filesystem;

namespace hurbex {
namespace {

std::string str(yyjson_val* obj, const char* key) {
    const char* v = yyjson_get_str(yyjson_obj_get(obj, key));
    return v != nullptr ? std::string(v) : std::string();
}

} // namespace

EpicPlatform::EpicPlatform(ISystem& system, fs::path manifestsDir)
    : system_(system), manifestsDir_(std::move(manifestsDir)) {}

bool EpicPlatform::isInstalled() const {
    std::error_code ec;
    return fs::is_directory(manifestsDir_, ec);
}

std::optional<Game> EpicPlatform::parseManifest(std::string_view json) {
    yyjson_doc* doc = yyjson_read(json.data(), json.size(), 0);
    if (doc == nullptr) {
        return std::nullopt;
    }
    yyjson_val* root = yyjson_doc_get_root(doc);
    std::optional<Game> result;
    if (yyjson_is_obj(root) && !yyjson_get_bool(yyjson_obj_get(root, "bIsIncompleteInstall"))) {
        const std::string appName = str(root, "AppName");
        const std::string ns = str(root, "CatalogNamespace");
        const std::string item = str(root, "CatalogItemId");
        if (!appName.empty() && !ns.empty() && !item.empty()) {
            Game g;
            g.platform = PlatformId::Epic;
            g.platformGameId = ns + "%3A" + item + "%3A" + appName; // forme attendue par l'URI de lancement
            g.id = makeGameId(PlatformId::Epic, appName);
            g.name = str(root, "DisplayName");
            g.installDir = fs::path(str(root, "InstallLocation"));
            const std::string exe = str(root, "LaunchExecutable");
            if (!exe.empty()) {
                g.executable = g.installDir / exe;
            }
            result = std::move(g);
        }
    }
    yyjson_doc_free(doc);
    return result;
}

std::vector<Game> EpicPlatform::detect() const {
    std::vector<Game> games;
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(manifestsDir_, ec)) {
        if (entry.path().extension() != ".item") {
            continue;
        }
        if (auto g = parseManifest(readFile(entry.path()).value_or(""))) {
            games.push_back(std::move(*g));
        }
    }
    return games;
}

LaunchResult EpicPlatform::launch(const Game& game, const LaunchOptions& options) {
    const std::string base = "com.epicgames.launcher://apps/" + game.platformGameId;
    const std::string uri = options.openPlatformLauncher ? base + "?action=show" : base + "?action=launch&silent=true";
    if (!system_.openUri(uri)) {
        return {.ok = false, .processId = std::nullopt, .error = "error.launch_failed"};
    }
    return {.ok = true, .processId = std::nullopt, .error = {}};
}

bool EpicPlatform::closeLauncher() {
    const auto process = launcherProcess();
    return process && system_.isProcessRunning(*process) && system_.requestClose(*process);
}

} // namespace hurbex
