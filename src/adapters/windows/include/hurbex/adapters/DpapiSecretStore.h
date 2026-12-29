#pragma once
// ISecretStore with Windows' DPAPI: the file is encrypted with a key that belongs to the Windows
// account. Copied to another PC, or read by another user of this one, it is useless.

#include "hurbex/core/ports/ISecretStore.h"

#include <filesystem>

namespace hurbex {

class DpapiSecretStore final : public ISecretStore {
public:
    explicit DpapiSecretStore(std::filesystem::path file) : file_(std::move(file)) {}

    bool save(const std::string& secret) override;
    [[nodiscard]] std::optional<std::string> load() override;
    void clear() override;

private:
    std::filesystem::path file_;
};

} // namespace hurbex
