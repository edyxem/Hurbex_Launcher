#pragma once
// Dossiers de Hurbex sur le PC.

#include <filesystem>
#include <vector>

namespace hurbex::paths {

// Trials (debug builds, --try-folder=): another data folder for this run. To call first.
void useDataDir(std::filesystem::path folder);
std::filesystem::path dataDir();        // %LOCALAPPDATA%\Hurbex (créé si besoin)
std::filesystem::path programData();
// The font of Windows that has the emojis and the symbols, in one colour (Segoe UI Symbol).
std::filesystem::path symbolFont();    // C:\ProgramData
std::filesystem::path executableDir();  // dossier de hurbex.exe (ui/ et assets/ y sont copiés)
std::vector<std::filesystem::path> fixedDrives(); // "C:\\", "D:\\"… (internal disks only, for the Xbox games)
// Folders of Windows and of the player that a game's saves folder may be inside of, but never be
// nor contain (SaveService): the profile, Documents, Desktop, Downloads, AppData, Program Files…
std::vector<std::filesystem::path> protectedFolders();

} // namespace hurbex::paths
