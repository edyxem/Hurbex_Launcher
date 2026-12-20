#pragma once
// Implémentation Windows du port ISystem (ShellExecute, CreateProcess, registre, processus).

#include "hurbex/core/ports/ISystem.h"

#include <string>
#include <string_view>

namespace hurbex {

std::wstring toWide(std::string_view utf8);
std::string toUtf8(std::wstring_view wide);

// Was this file downloaded from the Internet ("Mark of the Web", Zone.Identifier with ZoneId 3 or 4)?
// Such a program is started like a double click in the Explorer: Windows warns the player first.
[[nodiscard]] bool hasMarkOfTheWeb(const std::filesystem::path& file);

class WindowsSystem final : public ISystem {
public:
    [[nodiscard]] std::optional<BatteryStatus> batteryStatus() const override;
    bool openUri(const std::string& uri) override;
    bool openFolder(const std::filesystem::path& folder) override;
    bool bringToFront(std::uint32_t pid) override;
    bool requestCloseProcess(std::uint32_t pid) override;
    bool endProcess(std::uint32_t pid) override;
    std::optional<std::uint32_t> startProcess(const std::filesystem::path& exe, const std::string& arguments,
                                              const std::filesystem::path& workingDir, bool elevated) override;
    [[nodiscard]] bool isProcessRunning(const std::string& exeName) const override;
    [[nodiscard]] std::optional<std::string> signerOf(const std::filesystem::path& file) const override;
    [[nodiscard]] std::vector<ProcessInfo> runningProcesses() const override;
    bool requestClose(const std::string& exeName) override;
    [[nodiscard]] std::optional<std::string> registryString(RegistryRoot root, const std::string& key,
                                                            const std::string& value) const override;
    [[nodiscard]] std::vector<std::string> registrySubkeys(RegistryRoot root, const std::string& key) const override;
};

} // namespace hurbex
