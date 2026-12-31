#pragma once
// The command palette (Ctrl K or the header's Search button), a document above every screen.

#include "Shell.h"
#include "hurbex/ui/PaletteViewModel.h"

namespace hurbex {

class CoversPart;

class PalettePart {
  public:
    PalettePart(const Shell& shell, const CoversPart& covers, bool friendsOffered);
    PalettePart(const PalettePart&) = delete;
    PalettePart& operator=(const PalettePart&) = delete;

    PaletteViewModel model;
};

} // namespace hurbex
