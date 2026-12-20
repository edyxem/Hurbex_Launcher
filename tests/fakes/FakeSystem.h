#pragma once
// Faux « système » pour les tests : retient ce qu'on lui demande au lieu de le faire.

#include "hurbex/core/ports/ISystem.h"

#include <map>
#include <set>
#include <string>
#include <vector>

namespace hurbex::test {

class FakeSystem final : public ISystem {
public:
    std::optional<BatteryStatus> battery;
    std::vector<std::string> openedUris;
    std::vector<std::filesystem::path> startedExes;
    std::vector<std::string> startedArguments;
    std::vector<std::filesystem::path> startedFolders;
    std::set<std::string> running;
    std::vector<std::string> closeRequests;
    std::map<std::string, std::string> registry;
    std::vector<ProcessInfo> processes;

    [[nodiscard]] std::optional<BatteryStatus> batteryStatus() const override { return battery; }

    bool openUri(const std::string& uri) override {
        openedUris.push_back(uri);
        return true;
    }
    std::vector<std::filesystem::path> openedFolders;
    std::vector<std::uint32_t> broughtToFront;
    bool openFolder(const std::filesystem::path& folder) override {
        openedFolders.push_back(folder);
        return true;
    }
    bool bringToFront(std::uint32_t pid) override {
        broughtToFront.push_back(pid);
        return true;
    }
    std::optional<std::uint32_t> startProcess(const std::filesystem::path& exe, const std::string& arguments,
                                              const std::filesystem::path& folder, bool) override {
        startedExes.push_back(exe);
        startedArguments.push_back(arguments);
        startedFolders.push_back(folder);
        return 4242;
    }
    [[nodiscard]] bool isProcessRunning(const std::string& exe) const override { return running.contains(exe); }
    std::map<std::filesystem::path, std::string> signers; // file -> publisher of its signature; absent = unsigned
    [[nodiscard]] std::optional<std::string> signerOf(const std::filesystem::path& file) const override {
        const auto it = signers.find(file);
        return it == signers.end() ? std::nullopt : std::optional<std::string>(it->second);
    }
    [[nodiscard]] std::vector<ProcessInfo> runningProcesses() const override { return processes; }
    std::vector<std::uint32_t> closedPids;
    std::vector<std::uint32_t> endedPids;
    bool requestCloseProcess(std::uint32_t pid) override {
        closedPids.push_back(pid);
        return true;
    }
    bool endProcess(std::uint32_t pid) override {
        endedPids.push_back(pid);
        return true;
    }
    bool requestClose(const std::string& exe) override {
        closeRequests.push_back(exe);
        return running.erase(exe) > 0;
    }
    [[nodiscard]] std::optional<std::string> registryString(RegistryRoot, const std::string& key,
                                                            const std::string& value) const override {
        const auto it = registry.find(key + "|" + value);
        return it == registry.end() ? std::nullopt : std::optional<std::string>(it->second);
    }
    // Sub-keys are deduced from the values: "A\\B\\C|name" makes C a sub-key of A\\B.
    [[nodiscard]] std::vector<std::string> registrySubkeys(RegistryRoot, const std::string& key) const override {
        std::set<std::string> names;
        const std::string prefix = key + "\\";
        for (const auto& [path, data] : registry) {
            if (path.starts_with(prefix)) {
                const auto rest = path.substr(prefix.size());
                names.insert(rest.substr(0, rest.find_first_of("\\|")));
            }
        }
        return {names.begin(), names.end()};
    }
};

} // namespace hurbex::test
