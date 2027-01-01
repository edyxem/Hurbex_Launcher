#pragma once
// The name of a game on a screen about the past (statistics, profile): also of a game that is no
// longer installed, and never its id, which is a whole path for a local game.

#include "hurbex/library/LibraryService.h"
#include "hurbex/ui/Translator.h"

#include <string>

namespace hurbex {

[[nodiscard]] inline std::string gameName(const LibraryService& library, const Translator& tr, const GameId& id) {
    std::string name = library.nameOf(id);
    return name.empty() ? std::string(tr.tr("game.uninstalled")) : name;
}

} // namespace hurbex
