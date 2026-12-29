#pragma once
// Port "secret store": keeps ONE small secret text on this PC (the login session), encrypted for
// the Windows user. Implemented by src/adapters/windows/DpapiSecretStore; the tests use a fake.

#include <optional>
#include <string>

namespace hurbex {

class ISecretStore {
public:
    virtual ~ISecretStore() = default;

    // False when it could not be written.
    virtual bool save(const std::string& secret) = 0;
    // Nothing when there is none, or when it cannot be read (another Windows user, a damaged file).
    [[nodiscard]] virtual std::optional<std::string> load() = 0;
    virtual void clear() = 0;
};

} // namespace hurbex
