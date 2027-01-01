#include "Composition.h"

#include "hurbex/adapters/AppPaths.h"
#include "hurbex/core/Events.h"
#include "hurbex/platforms/BattleNetPlatform.h"
#include "hurbex/platforms/DemoPlatform.h"
#include "hurbex/platforms/EaPlatform.h"
#include "hurbex/platforms/EpicPlatform.h"
#include "hurbex/platforms/GogPlatform.h"
#include "hurbex/platforms/HoYoPlayPlatform.h"
#include "hurbex/platforms/LocalPlatform.h"
#include "hurbex/platforms/RiotPlatform.h"
#include "hurbex/platforms/RockstarPlatform.h"
#include "hurbex/platforms/ShowcasePlatform.h"
#include "hurbex/platforms/SteamPlatform.h"
#include "hurbex/platforms/UbisoftPlatform.h"
#include "hurbex/platforms/XboxPlatform.h"

namespace hurbex {

App::App(UiDispatcher& d, LibraryMode mode) : dispatcher(d) {
    const auto data = paths::dataDir();
    storage = std::make_unique<SqliteStorage>(databaseFile(mode));
    registerPlatforms(mode);

    library = std::make_unique<LibraryService>(platforms, *storage, bus);
    launch = std::make_unique<LaunchService>(platforms, system, bus);
    sessions = std::make_unique<SessionService>(*storage, bus);
    if (mode == LibraryMode::Real) { // after `sessions`: the session is recorded, then the record goes
        openSessions = std::make_unique<OpenSessions>(*storage, bus);
    }
    saves = std::make_unique<SaveService>(*storage, bus, data / "saves");
    saves->setProtectedFolders(paths::protectedFolders()); // never a whole Documents as a saves folder

    // Quand un jeu lancé directement démarre, on surveille sa fin.
    bus.subscribe<events::PartieCommencee>([this](const events::PartieCommencee& e) {
        if (e.processId == 0) {
            // Started by its platform: find the game's process in its install folder.
            const auto game = library->find(e.game);
            // Started without Hurbex, or before it was opened again: it runs already, its start is known.
            if (!game || !(e.outside ? tracker.follow(*game, Clock::now()) : tracker.track(*game, e.at))) {
                return; // no install folder (demo games): nothing to follow
            }
            if (e.outside && openSessions) {
                openSessions->add(e.game, e.at);
            }
            wakeTracker(); // the others are written down once their process is found (handle(), Started)
            return;
        }
        const bool watching = watcher.watch(e.processId, [this, id = e.game] {
            dispatcher.post([this, id] { launch->onGameExited(id); });
        });
        if (watching && openSessions) {
            openSessions->add(e.game, e.at);
            wakeTracker(); // from now on it writes "still there" every minute
        }
    });
    startTrackerThread();

    // Demo mode: a year of fake sessions (only in demo.db, only once) for the statistics and profile.
    if (mode == LibraryMode::Demo && storage->allSessions().size() < 10) {
        for (const auto& s : DemoPlatform::demoSessions(Clock::now())) {
            storage->addSession(s);
        }
    }
    // Showcase mode: the same, with the real games of the showcase (only in showcase.db, only once).
    if (mode == LibraryMode::Showcase && storage->allSessions().size() < 10) {
        for (const auto& s : ShowcasePlatform::showcaseSessions(Clock::now())) {
            storage->addSession(s);
        }
    }

    library->loadFromStorage(); // instantané : l'écran s'affiche avec les jeux connus

    // Notifications: quiet during the very first scan (empty library: every game would be "new").
    notifications = std::make_unique<NotificationService>(*storage, bus);
    notifications->setQuietFirstScan(storage->loadGames().empty());
}

std::filesystem::path App::databaseFile(LibraryMode mode) {
    // Demo and showcase have their own database: the real library (hurbex.db) is never touched.
    const char* database = mode == LibraryMode::Demo       ? "demo.db"
                           : mode == LibraryMode::Showcase ? "showcase.db"
                                                           : "hurbex.db";
    return paths::dataDir() / database;
}

App::~App() {
    foreground.stop();
    folderWatcher.stop(); // before the library it calls goes away
    if (openSessions) {
        openSessions->saveNow(); // a game still runs: its time until now is kept
    }
}

void App::registerPlatforms(LibraryMode mode) {
    if (mode == LibraryMode::Demo) {
        platforms.add(std::make_unique<DemoPlatform>());
        return; // aucune vraie plateforme en mode démo
    }
    if (mode == LibraryMode::Showcase) {
        // One stand-in per store: each game keeps its real store tag, nothing is read on the PC.
        for (const PlatformId store : ShowcasePlatform::stores()) {
            platforms.add(std::make_unique<ShowcasePlatform>(store));
        }
        return;
    }
    platforms.add(std::make_unique<SteamPlatform>(system));
    platforms.add(std::make_unique<EpicPlatform>(
        system, paths::programData() / "Epic" / "EpicGamesLauncher" / "Data" / "Manifests"));
    platforms.add(std::make_unique<GogPlatform>(system));
    platforms.add(std::make_unique<UbisoftPlatform>(system));
    platforms.add(std::make_unique<EaPlatform>(system));
    platforms.add(std::make_unique<BattleNetPlatform>(system));
    platforms.add(std::make_unique<XboxPlatform>(system, paths::fixedDrives()));
    platforms.add(std::make_unique<RiotPlatform>(system, paths::programData() / "Riot Games"));
    platforms.add(std::make_unique<HoYoPlayPlatform>(system));
    platforms.add(std::make_unique<RockstarPlatform>(system));
    // Local games folders: setting "local.folders" (one folder per line). The first-launch
    // screen that lets the player choose them comes in week 7; until then the setting can be
    // written with DB Browser for SQLite.
    auto local = std::make_unique<LocalPlatform>(
        system, LocalPlatform::parseFolders(storage->setting(std::string(LocalPlatform::kFoldersSetting)).value_or("")));
    local_ = local.get();
    platforms.add(std::move(local));
}

std::vector<std::string> App::installedPlatforms() const {
    std::vector<std::string> keys;
    for (const auto& p : platforms.all()) {
        if (p->id() != PlatformId::Local && p->isInstalled()) {
            keys.emplace_back(toKey(p->id()));
        }
    }
    return keys;
}

void App::setLocalFolders(const std::vector<std::filesystem::path>& folders) {
    if (local_ == nullptr) {
        return;
    }
    local_->setFolders(folders);
    watchLocalFolders(afterLocalScan_);
    refreshLibraryInBackground(afterLocalScan_);
}

void App::watchLocalFolders(std::function<void()> onDone) {
    afterLocalScan_ = onDone;
    if (local_ == nullptr) {
        return;
    }
    // Called on the watcher's thread, once per burst of changes: rescan there (not on the UI thread).
    folderWatcher.watch(local_->folders(), [this, done = std::move(onDone)] {
        if (!refreshLibrary()) {
            return;
        }
        notifications->setQuietFirstScan(false); // from now on, a new game is news
        dispatcher.post(done);
    });
}

void App::setOutsideGames(bool on) {
    if (!on) {
        foreground.stop();
        return;
    }
    foreground.start([this](std::uint32_t processId) {
        {
            std::scoped_lock lock(trackerMutex_);
            cameToFront_.push_back(processId);
        }
        wakeTracker(); // reading the path of a program is not for the UI thread
    });
}

void App::lookForOutsideGames(const std::vector<std::uint32_t>& processIds) {
    std::vector<Game> games = library->games({.showHidden = false});
    for (auto& hidden : library->games({.showHidden = true})) { // hidden from the screens, still played
        games.push_back(std::move(hidden));
    }
    for (const auto pid : processIds) {
        const auto process = system.processInfo(pid);
        const Game* game = process ? GameProcessTracker::gameOf(*process, games) : nullptr;
        if (game != nullptr && !launch->isRunning(game->id) && !tracker.isTracking(game->id)) {
            dispatcher.post([this, found = *game, start = process->started] { launch->adopt(found, start); });
        }
    }
}

void App::recoverOpenSessions() {
    const auto left = openSessions ? openSessions->leftOpen() : std::vector<OpenSession>();
    if (left.empty()) {
        return;
    }
    const auto processes = system.runningProcesses();
    for (const auto& open : left) {
        const auto game = library->find(open.game);
        const auto process = game ? GameProcessTracker::findGameProcess(processes, *game) : std::nullopt;
        // Started after Hurbex last saw the game: the player closed it, then opened it again.
        if (process && process->started <= open.lastSeen) {
            launch->adopt(*game, open.start); // the listener of PartieCommencee follows it and records it
        } else {
            openSessions->recover(open);
        }
    }
}

void App::wakeTracker() {
    {
        std::scoped_lock lock(trackerMutex_);
        trackerWakeRequested_ = true;
    }
    trackerWake_.notify_all();
}

void App::startTrackerThread() {
    trackerThread_ = std::jthread([this](std::stop_token stop) {
        while (!stop.stop_requested()) {
            std::vector<std::uint32_t> front;
            {
                std::unique_lock lock(trackerMutex_);
                // Poll every 2 s while searching; once a minute while a game runs, to write that it is
                // still there; otherwise sleep until a launch or an exit wakes us.
                const bool playing = openSessions && openSessions->any();
                const std::chrono::seconds wait = tracker.needsPolling() ? std::chrono::seconds(2)
                                                  : playing              ? std::chrono::minutes(1)
                                                                         : std::chrono::hours(1);
                trackerWake_.wait_for(lock, stop, wait, [this] { return trackerWakeRequested_; });
                trackerWakeRequested_ = false;
                front.swap(cameToFront_);
            }
            if (!front.empty() && !stop.stop_requested()) {
                lookForOutsideGames(front);
            }
            if (openSessions && !stop.stop_requested()) {
                openSessions->tick();
            }
            if (stop.stop_requested() || !tracker.needsPolling()) {
                continue;
            }
            for (const auto& update : tracker.tick(system.runningProcesses(), Clock::now())) {
                handle(update);
            }
        }
    });
}

void App::handle(const GameProcessTracker::Update& u) {
    using Kind = GameProcessTracker::Update::Kind;
    switch (u.kind) {
    case Kind::Started:
        dispatcher.post([this, id = u.game, at = u.at] {
            launch->setActualStart(id, at);
            if (openSessions && launch->isRunning(id)) {
                openSessions->add(id, at);
                wakeTracker(); // from now on it writes "still there" every minute
            }
        });
        watchTracked(u.game, u.pid);
        break;
    case Kind::Relaunched: watchTracked(u.game, u.pid); break;
    case Kind::Ended: dispatcher.post([this, id = u.game, at = u.at] { launch->onGameExited(id, at); }); break;
    case Kind::GaveUp:
        dispatcher.post([this, id = u.game] { launch->abandon(id); });
        break;
    }
}

void App::watchTracked(const GameId& id, std::uint32_t pid) {
    // Event-driven from here (no polling while the game runs).
    const bool watching = watcher.watch(pid, [this, id, pid] {
        tracker.processExited(id, pid, Clock::now());
        wakeTracker();
    });
    if (!watching) { // already gone (a very short launcher)
        tracker.processExited(id, pid, Clock::now());
        wakeTracker();
    }
}

bool App::refreshLibrary() {
    try {
        library->refresh();
        return true;
    } catch (...) {
        return false; // a database error during the scan: the known games stay, Hurbex goes on
    }
}

void App::refreshLibraryInBackground(std::function<void()> onDone) {
    if (beforeEveryScan) {
        beforeEveryScan(); // e.g. "Scanning your games…" on the home screen
    }
    worker_ = std::jthread([this, done = std::move(onDone)] {
        refreshLibrary();
        dispatcher.post([this, done] {
            if (done) {
                done();
            }
            if (afterEveryScan) {
                afterEveryScan(); // e.g. look for the covers of new games
            }
        });
    });
}

} // namespace hurbex
