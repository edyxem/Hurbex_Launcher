#pragma once
// « Racine de composition » : crée chaque module, branche les interfaces sur leurs
// implémentations, et inscrit les plateformes. C'est ici, et seulement ici, qu'on
// écrit les noms concrets (SqliteStorage, SteamPlatform…).

#include "LibraryMode.h"
#include "UiDispatcher.h"

#include <functional>
#include "hurbex/adapters/FolderWatcher.h"
#include "hurbex/adapters/ForegroundWatcher.h"
#include "hurbex/adapters/ProcessWatcher.h"
#include "hurbex/adapters/SqliteStorage.h"
#include "hurbex/adapters/WindowsSystem.h"
#include "hurbex/core/EventBus.h"
#include "hurbex/core/PlatformRegistry.h"
#include "hurbex/launch/GameProcessTracker.h"
#include "hurbex/launch/LaunchService.h"
#include "hurbex/library/LibraryService.h"
#include "hurbex/notifications/NotificationService.h"
#include "hurbex/saves/SaveService.h"
#include "hurbex/sessions/OpenSessions.h"
#include "hurbex/sessions/SessionService.h"

#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>

namespace hurbex {

struct App {
    // Throws when the library file cannot be opened (SqliteStorage): main.cpp asks the player.
    App(UiDispatcher& dispatcher, LibraryMode mode);
    // The library file of this mode: hurbex.db, demo.db or showcase.db.
    [[nodiscard]] static std::filesystem::path databaseFile(LibraryMode mode);
    ~App();
    App(const App&) = delete;
    App& operator=(const App&) = delete;

    // Analyse les plateformes sur un fil à part ; onDone est appelé sur le fil de l'interface.
    void refreshLibraryInBackground(std::function<void()> onDone);

    // Rescans the library each time the local games folders change (copy, delete, rename).
    // onDone is called on the UI thread after each rescan.
    void watchLocalFolders(std::function<void()> onDone);

    // Games started without Hurbex (from Steam, the desktop…): noticed when their window comes to
    // the front, then their time counts like the others. UI thread.
    void setOutsideGames(bool on);

    // Settings > Library: new list of local games folders (saved by the caller), then a rescan.
    void setLocalFolders(const std::vector<std::filesystem::path>& folders);
    // Keys of the stores installed on this PC ("steam", "epic"…). Reads files: call off the UI thread.
    [[nodiscard]] std::vector<std::string> installedPlatforms() const;
    // The games Hurbex left open when it closed: followed again if they still run, else counted as
    // sessions. Once at start, when everything that listens to PartieRetrouvee is there.
    void recoverOpenSessions();
    // Called on the UI thread before and after every scan of the library (set by main).
    std::function<void()> beforeEveryScan;
    std::function<void()> afterEveryScan;

    UiDispatcher& dispatcher;
    EventBus bus;
    WindowsSystem system;
    std::unique_ptr<SqliteStorage> storage;
    PlatformRegistry platforms;
    std::unique_ptr<LibraryService> library;
    std::unique_ptr<LaunchService> launch;
    std::unique_ptr<SessionService> sessions;
    std::unique_ptr<OpenSessions> openSessions; // the game being played, never lost; null in demo and showcase modes
    std::unique_ptr<SaveService> saves;
    std::unique_ptr<NotificationService> notifications;
    ProcessWatcher watcher;
    FolderWatcher folderWatcher;
    ForegroundWatcher foreground;
    GameProcessTracker tracker; // games started by their platform (no process id known)

private:
    void registerPlatforms(LibraryMode mode);
    bool refreshLibrary(); // library->refresh() on a worker thread; false after a database error
    class LocalPlatform* local_ = nullptr; // owned by `platforms`; null in demo and showcase modes
    std::function<void()> afterLocalScan_; // UI refresh after a local folders rescan

    // Process tracking of platform launches (GameProcessTracker.h). The thread polls every
    // 2 s ONLY while a game is being searched; otherwise it sleeps until woken up.
    void startTrackerThread();
    void wakeTracker();
    void handle(const GameProcessTracker::Update& update);
    void lookForOutsideGames(const std::vector<std::uint32_t>& processIds); // tracker thread
    void watchTracked(const GameId& id, std::uint32_t pid);
    std::mutex trackerMutex_;
    std::condition_variable_any trackerWake_;
    bool trackerWakeRequested_ = false;
    std::vector<std::uint32_t> cameToFront_; // process ids to look at; under trackerMutex_

    std::jthread worker_;
    std::jthread trackerThread_; // last member: stopped and joined first
};

} // namespace hurbex
