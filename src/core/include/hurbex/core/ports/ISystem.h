#pragma once
// Port « système » : ce dont les plateformes ont besoin de Windows.
// Implémenté par src/adapters/windows ; remplacé par un faux dans les tests.

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace hurbex {

enum class RegistryRoot : std::uint8_t { CurrentUser, LocalMachine };

// A program running on the PC (used to find a game started by its platform).
struct ProcessInfo {
    std::uint32_t pid = 0;
    std::filesystem::path exe;                    // full path of the executable
    std::chrono::system_clock::time_point started; // when Windows started it
};

struct BatteryStatus {
    std::uint8_t percent = 0;
    bool charging = false;
};

class ISystem {
public:
    virtual ~ISystem() = default;

    [[nodiscard]] virtual std::optional<BatteryStatus> batteryStatus() const = 0;

    // Ouvre une adresse (steam://rungameid/570, com.epicgames.launcher://…).
    virtual bool openUri(const std::string& uri) = 0;
    // Shows this folder in the Windows Explorer.
    virtual bool openFolder(const std::filesystem::path& folder) = 0;
    // Brings the main window of this running process to the front.
    virtual bool bringToFront(std::uint32_t pid) = 0;

    // Démarre un exécutable ; renvoie l'identifiant du processus. A program that requires
    // administrator rights in its own .exe is started elevated even when elevated is false.
    virtual std::optional<std::uint32_t> startProcess(const std::filesystem::path& exe,
                                                      const std::string& arguments,
                                                      const std::filesystem::path& workingDir,
                                                      bool elevated) = 0;

    [[nodiscard]] virtual bool isProcessRunning(const std::string& exeName) const = 0;

    // Publisher of the valid Authenticode signature of this file ("Riot Games, Inc."), checked by
    // Windows. Empty when the file is not signed, was changed after signing, or is not trusted.
    [[nodiscard]] virtual std::optional<std::string> signerOf(const std::filesystem::path& file) const = 0;

    // Every process Hurbex is allowed to look at (read only: name, path, start time).
    [[nodiscard]] virtual std::vector<ProcessInfo> runningProcesses() const = 0;

    // Demande poliment à un programme de se fermer (WM_CLOSE), sans le tuer.
    virtual bool requestClose(const std::string& exeName) = 0;
    // The same for the windows shown by this process. False: it has none, or Windows refused
    // (a program started as administrator).
    virtual bool requestCloseProcess(std::uint32_t pid) = 0;
    // Ends this process at once, without asking it: only after a clear "yes" of the player.
    virtual bool endProcess(std::uint32_t pid) = 0;

    [[nodiscard]] virtual std::optional<std::string> registryString(RegistryRoot root, const std::string& key,
                                                                    const std::string& value) const = 0;

    // Names of the sub-keys of a registry key (GOG.com\Games\<id>…). Empty if the key does not exist.
    [[nodiscard]] virtual std::vector<std::string> registrySubkeys(RegistryRoot root, const std::string& key) const = 0;
};

} // namespace hurbex
