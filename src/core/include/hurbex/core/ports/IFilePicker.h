#pragma once
// Port: the Windows "Open" and "Save as" windows, to let the player choose a file on the PC
// (a picture for a cover, the program of a game, where to save an export or a share card,
// a games folder or a saves folder).
// Implemented by src/adapters/windows (IFileOpenDialog, IFileSaveDialog).

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace hurbex {

enum class FileKind {
    Picture, // PNG, JPEG, BMP, GIF, TIFF (open)
    Program, // .exe (open)
    Export,  // .json, the data export (save; the .csv is written next to it)
    Png,     // .png, the share card (save)
};

class IFilePicker {
public:
    virtual ~IFilePicker() = default;

    // Opens the "Open" window (it waits for the player, like every Windows "Open" window) and
    // returns the chosen file, or nothing when the player cancels. `startFolder` may be empty.
    virtual std::optional<std::filesystem::path> pickFile(FileKind kind, const std::filesystem::path& startFolder) = 0;

    // Opens the "Save as" window with this file name already typed (UTF-8, without folder).
    virtual std::optional<std::filesystem::path> pickSaveFile(FileKind kind, const std::string& suggestedName) = 0;

    // Opens the "Choose a folder" window and returns the chosen folders (several when `several`
    // is true: Ctrl+click in the window), or nothing when the player cancels.
    virtual std::vector<std::filesystem::path> pickFolders(const std::filesystem::path& startFolder, bool several) = 0;
};

} // namespace hurbex
