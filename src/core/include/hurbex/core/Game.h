#pragma once
// Un jeu installé, tel que Hurbex le connaît.

#include "hurbex/core/Types.h"

#include <filesystem>
#include <string>

namespace hurbex {

struct Game {
    GameId id;                       // "steam:570"
    PlatformId platform = PlatformId::Local;
    std::string platformGameId;      // identifiant chez la plateforme ("570")
    std::string name;                // nom affiché (the player's own name when nameChosen)
    std::filesystem::path installDir;
    std::filesystem::path executable; // vide si la plateforme lance elle-même le jeu
    bool needsUpdate = false;         // badge « MISE À JOUR » (plateformes reconnues seulement)

    // Choix du joueur, gardés dans la base locale.
    bool favorite = false;
    bool hidden = false;
    int customOrder = -1; // ordre « Ma disposition » ; -1 = pas encore placé
    // `name` is the one the player typed ("Edit the visuals" window), shown everywhere instead of
    // the name found by the store or online (LibraryService::setDisplayName).
    bool nameChosen = false;
};

} // namespace hurbex
