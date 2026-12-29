#pragma once
// Fake secret store for the tests: the secret stays in memory, readable by the test.

#include "hurbex/core/ports/ISecretStore.h"

namespace hurbex::test {

class FakeSecretStore final : public ISecretStore {
public:
    std::optional<std::string> secret;

    bool save(const std::string& s) override {
        secret = s;
        return true;
    }
    [[nodiscard]] std::optional<std::string> load() override { return secret; }
    void clear() override { secret.reset(); }
};

} // namespace hurbex::test
