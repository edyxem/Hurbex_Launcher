#include "hurbex/adapters/FilePicker.h"

#include "hurbex/core/Utf8Path.h"

#include <windows.h>
#include <shobjidl.h>
#include <wrl/client.h>

using Microsoft::WRL::ComPtr;

namespace hurbex {
namespace {

// The filter of each kind of file: its translated name and its patterns.
COMDLG_FILTERSPEC filterOf(FileKind kind, const FilePickerTexts& texts) {
    switch (kind) {
    case FileKind::Picture: return {texts.pictures.c_str(), L"*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tif;*.tiff;*.webp"};
    case FileKind::Program: return {texts.programs.c_str(), L"*.exe"};
    case FileKind::Export: return {texts.exportFile.c_str(), L"*.json"};
    case FileKind::Png: return {texts.png.c_str(), L"*.png"};
    }
    return {L"", L"*.*"};
}

const wchar_t* extensionOf(FileKind kind) {
    switch (kind) {
    case FileKind::Export: return L"json";
    case FileKind::Png: return L"png";
    default: return L"";
    }
}

// COM, single-threaded apartment (the UI thread), for the time of one window.
class ComScope {
public:
    ComScope() : ok_(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE))) {}
    ~ComScope() {
        if (ok_) {
            CoUninitialize();
        }
    }
    ComScope(const ComScope&) = delete;
    ComScope& operator=(const ComScope&) = delete;

private:
    bool ok_;
};

// Shows the window and returns the chosen file.
std::optional<std::filesystem::path> showAndRead(IFileDialog& dialog, void* owner) {
    ComPtr<IShellItem> result;
    PWSTR path = nullptr;
    if (SUCCEEDED(dialog.Show(static_cast<HWND>(owner))) && SUCCEEDED(dialog.GetResult(&result)) &&
        SUCCEEDED(result->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
        std::filesystem::path chosen(path);
        CoTaskMemFree(path);
        return chosen;
    }
    return std::nullopt;
}

} // namespace

FilePicker::FilePicker(void* owner, FilePickerTexts texts) : owner_(owner), texts_(std::move(texts)) {}

std::optional<std::filesystem::path> FilePicker::pickFile(FileKind kind, const std::filesystem::path& startFolder) {
    const ComScope com;
    ComPtr<IFileOpenDialog> dialog;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog)))) {
        return std::nullopt;
    }
    const COMDLG_FILTERSPEC filter = filterOf(kind, texts_);
    dialog->SetFileTypes(1, &filter);
    DWORD options = 0;
    if (SUCCEEDED(dialog->GetOptions(&options))) {
        dialog->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST | FOS_PATHMUSTEXIST);
    }
    ComPtr<IShellItem> folder;
    if (!startFolder.empty() && SUCCEEDED(SHCreateItemFromParsingName(startFolder.c_str(), nullptr, IID_PPV_ARGS(&folder)))) {
        dialog->SetFolder(folder.Get());
    }
    return showAndRead(*dialog.Get(), owner_);
}

std::optional<std::filesystem::path> FilePicker::pickSaveFile(FileKind kind, const std::string& suggestedName) {
    const ComScope com;
    ComPtr<IFileSaveDialog> dialog;
    if (FAILED(CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog)))) {
        return std::nullopt;
    }
    const COMDLG_FILTERSPEC filter = filterOf(kind, texts_);
    dialog->SetFileTypes(1, &filter);
    dialog->SetDefaultExtension(extensionOf(kind)); // "my-data" becomes "my-data.json"
    dialog->SetFileName(pathFromUtf8(suggestedName).c_str());
    DWORD options = 0;
    if (SUCCEEDED(dialog->GetOptions(&options))) {
        dialog->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_OVERWRITEPROMPT | FOS_PATHMUSTEXIST);
    }
    return showAndRead(*dialog.Get(), owner_);
}

std::vector<std::filesystem::path> FilePicker::pickFolders(const std::filesystem::path& startFolder, bool several) {
    std::vector<std::filesystem::path> chosen;
    const ComScope com;
    ComPtr<IFileOpenDialog> dialog;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog)))) {
        return chosen;
    }
    // The same "Open" window, in folder mode (FOS_PICKFOLDERS); FOS_FORCEFILESYSTEM refuses the
    // places that are not real folders (This PC, Libraries…).
    DWORD options = 0;
    if (SUCCEEDED(dialog->GetOptions(&options))) {
        options |= FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST;
        if (several) {
            options |= FOS_ALLOWMULTISELECT;
        }
        dialog->SetOptions(options);
    }
    ComPtr<IShellItem> folder;
    if (!startFolder.empty() && SUCCEEDED(SHCreateItemFromParsingName(startFolder.c_str(), nullptr, IID_PPV_ARGS(&folder)))) {
        dialog->SetFolder(folder.Get());
    }
    ComPtr<IShellItemArray> results;
    DWORD count = 0;
    if (FAILED(dialog->Show(static_cast<HWND>(owner_))) || FAILED(dialog->GetResults(&results)) ||
        FAILED(results->GetCount(&count))) {
        return chosen; // cancelled
    }
    for (DWORD i = 0; i < count; ++i) {
        ComPtr<IShellItem> item;
        PWSTR path = nullptr;
        if (SUCCEEDED(results->GetItemAt(i, &item)) && SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
            chosen.emplace_back(path);
            CoTaskMemFree(path);
        }
    }
    return chosen;
}

} // namespace hurbex
