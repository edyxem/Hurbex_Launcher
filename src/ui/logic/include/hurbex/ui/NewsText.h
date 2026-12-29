#pragma once
// The sentence of a line of activity: "a joué 2 h 05 min à Iron Vale". No name in front of it: the
// Friends screen writes the friend's, the Profile screen starts with a capital letter.
// Pure logic, no RmlUi: tested in tests/test_recent_news.cpp.

#include "hurbex/core/PlayNews.h"

#include <functional>
#include <string>

namespace hurbex {

// `game` = the name to show; `translate` reads a key of ui/i18n ("news.played").
[[nodiscard]] std::string newsText(NewsKind kind, const std::string& game, const std::string& badge,
                                   std::chrono::seconds time,
                                   const std::function<std::string(const std::string&)>& translate);

} // namespace hurbex
