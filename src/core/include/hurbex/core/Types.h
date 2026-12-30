#pragma once
// Types de base partagés par tout Hurbex.

#include <cstdint>
#include <string>
#include <string_view>

namespace hurbex {

// Identifiant stable d'un jeu dans Hurbex : "<plateforme>:<id plateforme>",
// par exemple "steam:570" ou "local:C:/Jeux/Celeste/Celeste.exe".
using GameId = std::string;

// Les plateformes prises en charge en v1 (docs/product.md, F-LA-01).
enum class PlatformId : std::uint8_t {
    Steam,
    Epic,
    Gog,
    Ubisoft,
    Ea,
    BattleNet,
    Xbox,
    Riot,
    HoYoPlay,
    Rockstar,
    Local,
    Demo, // jeux fictifs du mode démo (hurbex.exe --demo) ; toujours en dernier
};

// Is a game played alone or with others? Unknown: nobody told us, so an invitation stays possible.
enum class PlayMode : std::uint8_t { Unknown, Solo, Multiplayer };

// Nom technique court ("steam", "epic"…), utilisé dans les GameId et la base.
std::string_view toKey(PlatformId id);

// Construit le GameId d'un jeu.
GameId makeGameId(PlatformId platform, std::string_view platformGameId);

} // namespace hurbex
