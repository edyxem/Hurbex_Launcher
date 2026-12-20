#pragma once
// Port « plateforme de jeux » : ce que chaque boutique (Steam, Epic…) doit savoir faire.
// Une plateforme = un dossier dans src/platforms qui implémente cette interface.

#include "hurbex/core/Game.h"
#include "hurbex/core/Types.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace hurbex {

struct LaunchOptions {
    std::string extraArguments;   // Propriétés > Arguments
    bool openPlatformLauncher = false; // repli « Ouvrir le launcher de la plateforme »
    bool runAsAdministrator = false;
    // Program chosen by the player (game page > Properties); empty = the one Hurbex detected.
    // Launched instead of the detected one, and followed to count the playtime.
    std::filesystem::path executable;
};

struct LaunchResult {
    bool ok = false;
    std::optional<std::uint32_t> processId; // connu si Hurbex a lancé l'exécutable lui-même
    std::string error;                      // clé de traduction si !ok
    bool openedLauncher = false; // the direct launch failed: the store's launcher was opened instead
    bool alreadyRunning = false; // the game was already running: its window was shown instead
    bool noWindow = false;       // with alreadyRunning: that window was not found
    bool heldBack = false;       // another game runs: the player is asked first (LaunchService::setGate)
};

class IPlatform {
public:
    virtual ~IPlatform() = default;

    [[nodiscard]] virtual PlatformId id() const = 0;

    // La plateforme est-elle installée sur ce PC ?
    [[nodiscard]] virtual bool isInstalled() const = 0;

    // Liste les jeux INSTALLÉS (jamais les jeux seulement possédés).
    [[nodiscard]] virtual std::vector<Game> detect() const = 0;

    // Lance le jeu sans afficher le launcher quand c'est possible.
    // Jamais de contournement de connexion, d'anti-triche ou de protection.
    virtual LaunchResult launch(const Game& game, const LaunchOptions& options) = 0;

    // La plateforme indique-t-elle qu'une mise à jour est requise ?
    [[nodiscard]] virtual bool needsUpdate(const Game& game) const = 0;

    // Nom du processus du launcher ("steam.exe"), s'il y en a un.
    [[nodiscard]] virtual std::optional<std::string> launcherProcess() const = 0;

    // Ferme proprement le launcher (après la synchro cloud). Jamais pendant un jeu.
    virtual bool closeLauncher() = 0;
};

} // namespace hurbex
