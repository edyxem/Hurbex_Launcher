#pragma once
// What Hurbex remembers of a game that is no longer there: uninstalled, or on a disk that is
// unplugged. Its line of the table "games" goes away, so the choices of the player are written in
// the settings ("game.<id>.favorite", ".hidden", ".order", ".found_name") and read again when the
// game comes back. The playtime, the note and the collections are in tables of their own.

#include "hurbex/core/Game.h"
#include "hurbex/core/ports/IStorage.h"

#include <string>

namespace hurbex {

struct KeptGame {
    bool favorite = false;
    bool hidden = false;
    int customOrder = -1;  // "My layout"; -1 = never placed
    std::string foundName; // the name its store or its folder gave it; empty = never kept
};

// Before the game leaves the library: everything is written again, so an older choice never stays.
void keepGame(IStorage& storage, const Game& game);
[[nodiscard]] KeptGame keptGame(IStorage& storage, const GameId& id);
// The choice "hidden" alone, written as soon as the player makes it.
void keepHidden(IStorage& storage, const GameId& id, bool hidden);
[[nodiscard]] bool keptHidden(IStorage& storage, const GameId& id);

// The player's own name for a game (empty = none), and where it is written.
[[nodiscard]] std::string chosenNameKey(const GameId& id);
// The name to show for a game that is not installed: the player's, else the one found. Empty when
// nothing is known: never its id, which is a whole path for a local game.
[[nodiscard]] std::string keptName(IStorage& storage, const GameId& id);

} // namespace hurbex
