#pragma once

#include "hurbex/core/News.h"

#include <optional>
#include <string>
#include <vector>

namespace hurbex {

class INewsFeedParser {
public:
    virtual ~INewsFeedParser() = default;
    [[nodiscard]] virtual std::optional<std::vector<NewsFeedEntry>> parse(const std::string& xml) const = 0;
};

} // namespace hurbex
