#pragma once
// Les événements échangés entre modules via l'EventBus.
// Un module publie un fait (« une partie est terminée ») ; les autres écoutent
// sans se connaître. Ajouter un événement = ajouter une struct ici.

#include "hurbex/core/Game.h"
#include "hurbex/core/Gamepad.h"
#include "hurbex/core/SaveCopy.h"
#include "hurbex/core/Session.h"

#include <cstdint>
#include <string>

namespace hurbex::events {

struct JeuDetecte {        // un jeu installé vient d'apparaître
    Game game;
};

struct JeuRetire {         // un jeu a été désinstallé
    GameId game;
};

struct JeuMasque {          // the player hid a game, or shows it again: friends must know at once
    GameId game;
    bool hidden = false;
};

struct JeuCacheAuxAmis {    // the same for the friends only: the game stays in the player's library
    GameId game;
    bool hidden = false;
};

struct MiseAJourRequise {  // la plateforme indique qu'une mise à jour est requise
    GameId game;
};

struct PartieCommencee {
    GameId game;
    Clock::time_point at{};
    std::uint32_t processId = 0; // 0 si inconnu (lancement via la plateforme)
    bool outside = false; // started by the player without Hurbex: it only counts the time
};

struct PartieTerminee {
    Session session;
    bool outside = false; // see PartieCommencee
};

struct PartieAbandonnee {  // asked to its store, but the game never came: no session
    GameId game;
};

struct PartieRetrouvee {   // a game that ended while Hurbex was closed, found at start (OpenSessions.h)
    Session session;
};

struct SauvegardeCopiee {
    SaveCopy copy;
};

struct SauvegardeRatee {   // the saves are there, but their copy could not be made (full disk…)
    GameId game;
};

struct LauncherFerme {     // Hurbex a refermé un launcher après la partie
    PlatformId platform = PlatformId::Local;
    std::uint64_t freedRamBytes = 0;
};

struct ConnexionChangee {  // en ligne / hors ligne
    bool online = false;
};

struct ManettesChangees {  // a controller came, went, or its battery changed (header icons)
};

struct ManetteBatterieFaible { // a controller on battery went under GamepadService::kLowBattery
    GamepadInfo gamepad;
};

} // namespace hurbex::events
