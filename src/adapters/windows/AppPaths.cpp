#include "hurbex/adapters/AppPaths.h"

#include <windows.h>
#include <knownfolders.h>
#include <shlobj.h>

#include <string>
#include <system_error>
#include <utility>

namespace hurbex::paths {
namespace {

std::filesystem::path knownFolder(REFKNOWNFOLDERID id) {
    PWSTR raw = nullptr;
    std::filesystem::path out;
    if (SUCCEEDED(SHGetKnownFolderPath(id, KF_FLAG_CREATE, nullptr, &raw))) {
        out = raw;
    }
    CoTaskMemFree(raw);
    return out;
}

std::filesystem::path g_dataDir; // empty = the usual one

} // namespace

void useDataDir(std::filesystem::path folder) { g_dataDir = std::move(folder); }

std::filesystem::path dataDir() {
    auto dir = g_dataDir.empty() ? knownFolder(FOLDERID_LocalAppData) / L"Hurbex" : g_dataDir;
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    return dir;
}

std::filesystem::path programData() { return knownFolder(FOLDERID_ProgramData); }
std::filesystem::path symbolFont() { return knownFolder(FOLDERID_Fonts) / L"seguisym.ttf"; }

std::vector<std::filesystem::path> fixedDrives() {
    std::vector<std::filesystem::path> drives;
    const DWORD mask = GetLogicalDrives();
    for (int i = 0; i < 26; ++i) {
        if ((mask & (1U << i)) == 0) {
            continue;
        }
        const std::wstring root{static_cast<wchar_t>(L'A' + i), L':', L'\\'};
        // Fixed disks only: never wake up a DVD drive or a network share at start-up.
        if (GetDriveTypeW(root.c_str()) == DRIVE_FIXED) {
            drives.emplace_back(root);
        }
    }
    return drives;
}

std::vector<std::filesystem::path> protectedFolders() {
    // KF_FLAG_DEFAULT (no KF_FLAG_CREATE): never create a folder only to protect it.
    const auto known = [](REFKNOWNFOLDERID id) {
        PWSTR raw = nullptr;
        std::filesystem::path out;
        if (SUCCEEDED(SHGetKnownFolderPath(id, KF_FLAG_DEFAULT, nullptr, &raw))) {
            out = raw;
        }
        CoTaskMemFree(raw);
        return out;
    };
    std::vector<std::filesystem::path> folders;
    for (const KNOWNFOLDERID& id : {FOLDERID_Profile, FOLDERID_UserProfiles, FOLDERID_Public, FOLDERID_Documents,
                                    FOLDERID_Desktop, FOLDERID_Downloads, FOLDERID_Pictures, FOLDERID_Videos,
                                    FOLDERID_Music, FOLDERID_SavedGames, FOLDERID_LocalAppData,
                                    FOLDERID_RoamingAppData, FOLDERID_LocalAppDataLow, FOLDERID_ProgramData,
                                    FOLDERID_ProgramFiles, FOLDERID_ProgramFilesX86, FOLDERID_Windows,
                                    FOLDERID_UserProgramFiles}) {
        if (auto folder = known(id); !folder.empty()) {
            folders.push_back(std::move(folder));
        }
    }
    return folders;
}

std::filesystem::path executableDir() {
    std::wstring buffer(MAX_PATH, L'\0');
    DWORD n = 0;
    while ((n = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()))) == buffer.size()) {
        buffer.resize(buffer.size() * 2);
    }
    buffer.resize(n);
    return std::filesystem::path(buffer).parent_path();
}

} // namespace hurbex::paths
