#pragma once
// A whole file read into memory, byte for byte. For small files only (settings, manifests, photos).

#include <filesystem>
#include <optional>
#include <string>

namespace hurbex {

// Nothing when the file cannot be opened; an empty file gives an empty text.
[[nodiscard]] std::optional<std::string> readFile(const std::filesystem::path& file);

} // namespace hurbex
