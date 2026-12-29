#pragma once
// Turns the recorded sessions into the lines of an activity list (core/PlayNews.h).
// Pure function (no database, no clock): tested in tests/test_recent_news.cpp.

#include "hurbex/core/PlayNews.h"

#include <chrono>
#include <cstddef>
#include <functional>
#include <map>
#include <vector>

namespace hurbex {

// The `limit` newest lines, newest first. A session gives one line, the most interesting one:
// round number of hours, then first session, then record, then plain "played". Sessions under one
// minute (a game that failed to start) give none, nor do the games that `isHidden` tells.
// `sessions` is sorted by start, as IStorage::allSessions gives it.
[[nodiscard]] std::vector<PlayNews> recentNews(const std::vector<Session>& sessions,
                                               const std::map<GameId, Clock::time_point>& finished, std::size_t limit,
                                               std::chrono::seconds utcOffset = {},
                                               const std::function<bool(const GameId&)>& isHidden = {});

} // namespace hurbex
