#pragma once
// Sauvegardes : copie le dossier de sauvegarde d'un jeu, et le restaure.
// RÈGLE : une sauvegarde n'est JAMAIS écrasée sans copie de sécurité.
// L'emplacement des sauvegardes de chaque jeu viendra du manifeste Ludusavi (semaine 6).
//
// The saves folder is typed by the player: a typo ("C:\Users\Me\Documents" instead of
// "...\Documents\My Games\Game") must never let a restore replace a whole folder of the PC.
// checkSaveFolder() refuses a drive, the player's own folders (profile, Documents, Desktop…,
// given by src/app), the game's own folder and Hurbex's copies; a restore never deletes
// anything before the chosen copy is in place.

#include "hurbex/core/EventBus.h"
#include "hurbex/core/SaveCopy.h"
#include "hurbex/core/ports/IStorage.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

namespace hurbex {

// Why a folder cannot be a game's saves folder (None = it can).
enum class SaveFolderProblem : std::uint8_t {
    None,
    Empty,       // nothing typed
    NotAbsolute, // "saves" instead of "C:\...\saves": Hurbex would not know where it is
    TooBroad,    // a drive, a folder of the player (Documents…), or a folder that contains one
};

// The rule above, without touching the disk. `protectedFolders`: folders that the saves folder
// may be inside of, but never be, nor contain. Windows paths: case and slashes ignored.
[[nodiscard]] SaveFolderProblem checkSaveFolder(const std::filesystem::path& folder,
                                                const std::vector<std::filesystem::path>& protectedFolders);

class SaveService {
public:
    SaveService(IStorage& storage, EventBus& bus, std::filesystem::path backupRoot);

    // The player's own folders (profile, Documents, Desktop…), from src/app (AppPaths).
    void setProtectedFolders(std::vector<std::filesystem::path> folders) { protected_ = std::move(folders); }

    // checkSaveFolder() with those folders, Hurbex's copies and the game's own folder (may be empty).
    [[nodiscard]] SaveFolderProblem check(const std::filesystem::path& saveDir,
                                          const std::filesystem::path& gameFolder = {}) const;

    // Copie saveDir dans <backupRoot>/<jeu>/<date>. Garde au plus keepCount copies.
    // Nothing when check() refuses the folder.
    std::optional<SaveCopy> backup(const GameId& game, const std::filesystem::path& saveDir, bool automatic);

    // Is there something new to copy? False when the folder is refused, missing or has no file, or
    // when its files are those of the game's newest copy (same names, sizes and dates: the
    // contents are not read). When in doubt (unreadable folder): true.
    [[nodiscard]] bool needsCopy(const GameId& game, const std::filesystem::path& saveDir) const;

    // Restaure une copie : fait d'abord une copie de sécurité de l'état actuel.
    // Refused when check(saveDir, gameFolder) refuses the folder. The current saves are moved
    // aside in one step (refused while the game keeps a file open), the copy goes in, and only
    // then the old files are deleted; any failure puts them back.
    bool restore(const SaveCopy& copy, const std::filesystem::path& saveDir, const std::filesystem::path& gameFolder = {});

    void setKeepCount(std::size_t count) { keepCount_ = count; } // 5, 10 ou 20

private:
    void prune(const GameId& game);

    IStorage& storage_;
    EventBus& bus_;
    std::filesystem::path root_;
    std::vector<std::filesystem::path> protected_;
    std::size_t keepCount_ = 10;
};

} // namespace hurbex
