#pragma once
// What Hurbex learned about a game online (IGDB, through the Supabase function): its
// description, its genres, solo or multiplayer. Empty when nothing is known yet (offline, or not asked yet).
// The screens get it through a lookup function wired by src/app (MetadataService::cached).

#include "hurbex/core/Types.h" // PlayMode

#include <string>
#include <vector>

namespace hurbex {

struct GameInfo {
    std::string name;        // proper name (Steam store or IGDB); used for local folders' games
    std::string description; // in the player's language when the Steam store has it
    bool english = false;    // the description is the English one (IGDB) while the player reads French
    bool translated = false; // the description was translated automatically (MyMemory)
    std::vector<std::string> genres; // "Plateforme", "Aventure"
    PlayMode mode = PlayMode::Unknown; // played alone or with others
};

} // namespace hurbex
