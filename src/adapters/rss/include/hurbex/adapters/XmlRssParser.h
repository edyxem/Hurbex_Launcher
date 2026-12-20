#pragma once

#include "hurbex/core/ports/INewsFeedParser.h"

namespace hurbex {

class XmlRssParser final : public INewsFeedParser {
public:
    [[nodiscard]] std::optional<std::vector<NewsFeedEntry>> parse(const std::string& xml) const override;
};

} // namespace hurbex
