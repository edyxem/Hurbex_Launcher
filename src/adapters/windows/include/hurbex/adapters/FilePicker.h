#pragma once
// The Windows "Open" and "Save as" windows (IFileOpenDialog, IFileSaveDialog, part of Windows),
// for the core port IFilePicker. They must be used on the UI thread: the window belongs to
// Hurbex's window and waits for the player like every Windows "Open" window.

#include "hurbex/core/ports/IFilePicker.h"

#include <string>

namespace hurbex {

// Translated names of the file filters ("Pictures", "Programs"…), UTF-16 for Windows.
struct FilePickerTexts {
    std::wstring pictures;
    std::wstring programs;
    std::wstring exportFile;
    std::wstring png;
};

class FilePicker final : public IFilePicker {
public:
    // `owner`: the HWND of the Hurbex window (the window stays in front of it).
    FilePicker(void* owner, FilePickerTexts texts);

    std::optional<std::filesystem::path> pickFile(FileKind kind, const std::filesystem::path& startFolder) override;
    std::optional<std::filesystem::path> pickSaveFile(FileKind kind, const std::string& suggestedName) override;
    std::vector<std::filesystem::path> pickFolders(const std::filesystem::path& startFolder, bool several) override;

private:
    void* owner_;
    FilePickerTexts texts_;
};

} // namespace hurbex
