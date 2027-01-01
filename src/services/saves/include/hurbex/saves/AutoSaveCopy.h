#pragma once
// The automatic copy of a game's saves after each session (requirement F-FI-04).
//
// It listens to "a game ended" (PartieTerminee, or PartieRetrouvee at start) and, on a background thread, asks SaveService
// for a copy when: the player left the setting on, the game has a saves folder, and that folder
// changed since its last copy. The last rule matters for very short sessions (a game that
// crashes at start, ten times): identical copies would push the useful older ones out.
//
// A copy that succeeded is announced by SaveService (event SauvegardeCopiee, `automatic` true,
// published on the background thread); nothing is announced otherwise.
// Not created in demo and showcase modes (src/app/main.cpp).

#include "hurbex/core/EventBus.h"
#include "hurbex/core/Types.h"
#include "hurbex/core/ports/IStorage.h"

#include <filesystem>
#include <functional>
#include <string_view>

namespace hurbex {

class SaveService;

class AutoSaveCopy {
public:
    // Runs a job on another thread, one at a time and in order (src/app: BackgroundQueue). Two
    // sessions that end together are therefore copied one after the other.
    using RunInBackground = std::function<void(std::function<void()> job)>;
    // The saves folder of a game (empty = unknown). Called on the background thread.
    using SaveFolderOf = std::function<std::filesystem::path(const GameId&)>;

    // `storage`, `saves` and what `folderOf` uses must outlive the background thread: a copy may
    // still be running when this object goes away.
    AutoSaveCopy(IStorage& storage, EventBus& bus, SaveService& saves, SaveFolderOf folderOf, RunInBackground run);
    ~AutoSaveCopy();
    AutoSaveCopy(const AutoSaveCopy&) = delete;
    AutoSaveCopy& operator=(const AutoSaveCopy&) = delete;

    static constexpr std::string_view kSettingKey = "saves.auto"; // Settings > Library; on by default

private:
    EventBus& bus_;
    EventBus::SubscriptionId subscription_ = 0;
    EventBus::SubscriptionId foundSubscription_ = 0; // PartieRetrouvee: ended while Hurbex was closed
};

} // namespace hurbex
