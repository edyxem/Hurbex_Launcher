#pragma once
// Lancement : demande à la bonne plateforme de lancer le jeu, retient l'heure
// de début, puis à la fin de la partie publie PartieTerminee et referme le
// launcher que Hurbex a ouvert (jamais un launcher ouvert par le joueur).

#include "hurbex/core/EventBus.h"
#include "hurbex/core/Game.h"
#include "hurbex/core/PlatformRegistry.h"
#include "hurbex/core/Session.h"
#include "hurbex/core/ports/IPlatform.h"
#include "hurbex/core/ports/ISystem.h"

#include <functional>
#include <mutex>
#include <optional>
#include <unordered_map>
#include <vector>

namespace hurbex {

struct LaunchSettings {
    bool closeLauncherAfterGame = true; // Paramètres > Jeu
};

class LaunchService {
public:
    using Now = std::function<Clock::time_point()>;

    LaunchService(PlatformRegistry& platforms, ISystem& system, EventBus& bus, Now now = Clock::now);

    LaunchResult play(const Game& game, const LaunchOptions& options = {});

    // Asked before a game starts (not for one that already runs): false = not now, and
    // LaunchResult::heldBack. src/app uses it to ask the player when another game runs.
    using Gate = std::function<bool(const Game&, const LaunchOptions&)>;
    void setGate(Gate gate) { gate_ = std::move(gate); }

    // Shows the window of this running game again and publishes PartieReprise. False when it is
    // not running or has no window (yet).
    bool resume(const GameId& id);
    // Does a process of this running game exist? (lists every process: worker thread)
    [[nodiscard]] bool hasProcess(const GameId& id) const;
    // Asks the running game to close, as a click on its cross; then, if it did not, ends it. False
    // when there is nothing to close or Windows refused (a game started as administrator).
    bool askToClose(const GameId& id);
    bool forceClose(const GameId& id);

    // Appelé par le surveillant de processus quand le jeu se ferme.
    // `end`: when the game really ended (known by the process tracker); default = now.
    void onGameExited(const GameId& id, std::optional<Clock::time_point> end = std::nullopt);

    // The platform started the game later than the click (update, login…): the session
    // starts when the game process really started (playtime exact to the minute).
    void setActualStart(const GameId& id, Clock::time_point start);

    // The game process was never found (launch cancelled in the store): no session recorded.
    void abandon(const GameId& id);

    void setSettings(const LaunchSettings& settings) { settings_ = settings; }
    [[nodiscard]] bool isRunning(const GameId& id) const;
    [[nodiscard]] std::vector<GameId> runningGames() const;

private:
    // The process id of this very program (full path) when it runs now, started by anyone.
    [[nodiscard]] std::optional<std::uint32_t> runningCopy(const std::filesystem::path& exe) const;

    // The processes of this game, when Hurbex follows it; the game itself first.
    [[nodiscard]] std::vector<std::uint32_t> processesOf(const GameId& id) const;

    struct Running {
        Game game;
        Clock::time_point start;
        bool launcherWasOpenBefore = false;
    };

    PlatformRegistry& platforms_;
    ISystem& system_;
    EventBus& bus_;
    Now now_;
    Gate gate_;
    LaunchSettings settings_;
    mutable std::mutex mutex_;
    std::unordered_map<GameId, Running> running_;
};

} // namespace hurbex
