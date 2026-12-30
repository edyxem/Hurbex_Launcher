#pragma once
// The SHA-256 fingerprint of some bytes, made by Windows (CNG): 32 bytes, empty when it failed.

#include <string>
#include <string_view>

namespace hurbex {

[[nodiscard]] std::string sha256(std::string_view data);

} // namespace hurbex
