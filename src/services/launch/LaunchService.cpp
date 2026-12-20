#include "hurbex/launch/LaunchService.h"

#include "hurbex/core/Utf8Path.h"

#include "hurbex/core/Events.h"
#include "hurbex/launch/GameProcessTracker.h"

#include <algorithm>
#include <cctype>
#include <utility>

namespace hurbex {

LaunchService::LaunchService(PlatformRegistry& platforms, ISystem& system, EventBus& bus, Now now)
    : platforms_(platforms), system_(system), bus_(bus), now_(std::move(now)) {}

namespace {

// Windows paths ignore case and accept both slashes: compared in one form.
std::string comparable(const std::filesystem::path& path) {
    auto text = pathToUtf8(path.lexically_normal().generic_u8string());
    std::ranges::transform(text, text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

} // namespace

std::optional<std::uint32_t> LaunchService::runningCopy(const std::filesystem::path& exe) const {
    if (exe.empty() || !system_.isProcessRunning(pathToUtf8(exe.filename()))) {
        return std::nullopt; // the quick check first: listing every process with its path is slower
    }
    const auto wanted = comparable(exe);
    for (const auto& process : system_.runningProcesses()) {
        if (comparable(process.exe) == wanted) {
            return process.pid;
        }
    }
    return std::nullopt;
}

LaunchResult LaunchService::play(const Game& detected, const LaunchOptions& options) {
    Game game = detected;
    if (!options.executable.empty()) {
        game.executable = options.executable; // the player's choice wins (launch and tracking)
    }
    IPlatform* platform = platforms_.find(game.platform);
    if (platform == nullptr) {
        return {.ok = false, .processId = std::nullopt, .error = "error.platform_missing"};
    }

    // Already running (started by Hurbex, or by the player outside Hurbex): never a second copy,
    // its window comes to the front instead. Found by its full path: many games share a name
    // ("Game.exe" of every RPG Maker game, "Launcher.exe"…), which must not block each other.
    const auto copy = runningCopy(game.executable);
    if (isRunning(game.id) || copy) {
        // The copy: started outside Hurbex.
        const bool shown = resume(game.id) || (copy && system_.bringToFront(*copy));
        LaunchResult running;
        running.ok = true;
        running.alreadyRunning = true;
        running.noWindow = !shown;
        return running;
    }

    if (gate_ && !gate_(detected, options)) {
        LaunchResult later;
        later.ok = true;
        later.heldBack = true;
        return later;
    }

    // On note si le joueur avait déjà ouvert le launcher : dans ce cas on n'y touchera pas.
    bool launcherOpen = false;
    if (const auto process = platform->launcherProcess()) {
        launcherOpen = system_.isProcessRunning(*process);
    }

    LaunchResult result = platform->launch(game, options);
    if (!result.ok && !options.openPlatformLauncher && platform->launcherProcess()) {
        // Fallback: the direct launch failed (missing file, changed command…): open the
        // store's launcher so that the player can start the game from there.
        LaunchOptions fallback = options;
        fallback.openPlatformLauncher = true;
        LaunchResult opened = platform->launch(game, fallback);
        if (opened.ok) {
            opened.openedLauncher = true;
            result = opened;
        }
    }
    if (!result.ok) {
        return result;
    }

    const auto start = now_();
    {
        std::scoped_lock lock(mutex_);
        running_[game.id] = Running{game, start, launcherOpen};
    }
    bus_.publish(events::PartieCommencee{game.id, start, result.processId.value_or(0)});
    return result;
}

void LaunchService::setActualStart(const GameId& id, Clock::time_point start) {
    std::scoped_lock lock(mutex_);
    if (const auto it = running_.find(id); it != running_.end()) {
        it->second.start = start;
    }
}

void LaunchService::abandon(const GameId& id) {
    {
        std::scoped_lock lock(mutex_);
        if (running_.erase(id) == 0) {
            return;
        }
    }
    bus_.publish(events::LancementAbandonne{id});
}

std::vector<std::uint32_t> LaunchService::processesOf(const GameId& id) const {
    Game game;
    {
        std::scoped_lock lock(mutex_);
        const auto it = running_.find(id);
        if (it == running_.end()) {
            return {};
        }
        game = it->second.game;
    }
    std::vector<std::uint32_t> pids;
    for (const auto& process : GameProcessTracker::gameProcesses(system_.runningProcesses(), game)) {
        pids.push_back(process.pid);
    }
    return pids;
}

bool LaunchService::resume(const GameId& id) {
    for (const auto pid : processesOf(id)) {
        if (system_.bringToFront(pid)) {
            bus_.publish(events::PartieReprise{id});
            return true;
        }
    }
    return false;
}

bool LaunchService::hasProcess(const GameId& id) const { return !processesOf(id).empty(); }

bool LaunchService::askToClose(const GameId& id) {
    bool asked = false;
    for (const auto pid : processesOf(id)) {
        asked = system_.requestCloseProcess(pid) || asked;
    }
    return asked;
}

bool LaunchService::forceClose(const GameId& id) {
    bool ended = false;
    for (const auto pid : processesOf(id)) {
        ended = system_.endProcess(pid) || ended;
    }
    return ended;
}

void LaunchService::onGameExited(const GameId& id, std::optional<Clock::time_point> end) {
    Running run;
    bool sameStoreStillPlaying = false;
    {
        std::scoped_lock lock(mutex_);
        const auto it = running_.find(id);
        if (it == running_.end()) {
            return;
        }
        run = std::move(it->second);
        running_.erase(it);
        // Never close a launcher during a game: another game of the same store may still run.
        sameStoreStillPlaying = std::ranges::any_of(
            running_, [&](const auto& entry) { return entry.second.game.platform == run.game.platform; });
    }

    Session session;
    session.game = id;
    session.start = run.start;
    session.end = end.value_or(now_());

    // Refermer le launcher que Hurbex a ouvert. TODO (semaine 4) : attendre le
    // signal « synchro cloud terminée » de chaque plateforme avant de fermer.
    if (settings_.closeLauncherAfterGame && !run.launcherWasOpenBefore && !sameStoreStillPlaying) {
        if (IPlatform* platform = platforms_.find(run.game.platform)) {
            if (platform->launcherProcess() && platform->closeLauncher()) {
                bus_.publish(events::LauncherFerme{run.game.platform, 0});
            }
        }
    }

    bus_.publish(events::PartieTerminee{session});
}

std::vector<GameId> LaunchService::runningGames() const {
    std::scoped_lock lock(mutex_);
    std::vector<GameId> ids;
    for (const auto& [id, run] : running_) {
        ids.push_back(id);
    }
    return ids;
}

bool LaunchService::isRunning(const GameId& id) const {
    std::scoped_lock lock(mutex_);
    return running_.contains(id);
}

} // namespace hurbex
