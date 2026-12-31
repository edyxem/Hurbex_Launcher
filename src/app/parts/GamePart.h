#pragma once
// The page of a game, and the "Edit the visuals" window above it.

#include "Shell.h"
#include "hurbex/saves/AutoSaveCopy.h"
#include "hurbex/ui/GameViewModel.h"
#include "hurbex/ui/VisualsViewModel.h"

#include <optional>

namespace hurbex {

class CoversPart;

class GamePart {
    const Shell& shell_; // first: the pages below use it

  public:
    GamePart(const Shell& shell, CoversPart& covers);
    GamePart(const GamePart&) = delete;
    GamePart& operator=(const GamePart&) = delete;

    GameViewModel page;

  private:
    [[nodiscard]] GameActions gameActions(CoversPart& covers);
    [[nodiscard]] VisualsActions visualsActions(CoversPart& covers);

    VisualsViewModel visuals_;
    std::optional<AutoSaveCopy> autoSaveCopy_;
};

} // namespace hurbex
