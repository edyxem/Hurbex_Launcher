#pragma once

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace hurbex {

struct StoreLink {
    std::string name;
    std::string url;
};

[[nodiscard]] std::optional<std::string> normalizeStoreLinkName(std::string_view name);
[[nodiscard]] std::optional<std::string> normalizeHttpsUrl(std::string_view url);
[[nodiscard]] std::optional<std::vector<StoreLink>> parseStoreLinks(std::string_view json);
[[nodiscard]] std::optional<std::string> serializeStoreLinks(std::span<const StoreLink> links);

} // namespace hurbex
