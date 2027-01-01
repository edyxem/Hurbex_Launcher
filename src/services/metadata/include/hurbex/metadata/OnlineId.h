#pragma once
// What may be told online to find the page and the pictures of a game: the id its store gives it
// ("570"). A local game has no store: its id is the path of its program, which holds folder names
// of this PC and often the Windows user name. It never leaves the PC; the name is enough.

#include "hurbex/core/Game.h"

#include <string>

namespace hurbex {

[[nodiscard]] inline std::string onlineId(const Game& game) {
    return game.platform == PlatformId::Local ? std::string() : game.platformGameId;
}

} // namespace hurbex
