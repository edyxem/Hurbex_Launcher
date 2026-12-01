#pragma once
// Showcase platform (hurbex.exe --showcase): about thirty well-known REAL games, used only to
// take the screenshots of the website (docs/website-screenshots.md).
// One instance stands in for one store (Steam, Epic, Riot…): each game keeps its real store and
// its real id, so the normal metadata path brings its real cover, name and description.
// Launch: starts nothing, like the demo. Nothing is installed or read on the PC.

#include "hurbex/core/Session.h"
#include "hurbex/core/ports/IPlatform.h"

#include <vector>

namespace hurbex {

class ShowcasePlatform final : public IPlatform {
public:
    explicit ShowcasePlatform(PlatformId store) : store_(store) {}

    // Every showcase game, all stores together, always in the same order.
    [[nodiscard]] static std::vector<Game> allGames();
    // The stores used by the showcase games (one ShowcasePlatform is registered per store).
    [[nodiscard]] static std::vector<PlatformId> stores();
    // The game in the middle of the carousel: the most played and the last one played.
    [[nodiscard]] static GameId heroGame();
    // About a year of believable sessions (always the same for the same `now`), so that the
    // statistics, the calendar, the top games and the badges are full on the screenshots.
    [[nodiscard]] static std::vector<Session> showcaseSessions(Clock::time_point now);

    [[nodiscard]] PlatformId id() const override { return store_; }
    [[nodiscard]] bool isInstalled() const override { return true; }
    [[nodiscard]] std::vector<Game> detect() const override; // the games of this store only
    LaunchResult launch(const Game& game, const LaunchOptions& options) override;
    [[nodiscard]] bool needsUpdate(const Game& game) const override { return game.needsUpdate; }
    [[nodiscard]] std::optional<std::string> launcherProcess() const override { return std::nullopt; }
    bool closeLauncher() override { return true; }

private:
    PlatformId store_;
};

} // namespace hurbex
