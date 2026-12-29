#include "hurbex/sessions/RecentNews.h"

#include "hurbex/sessions/Progress.h"

#include <algorithm>
#include <array>

namespace hurbex {
namespace {

using std::chrono::hours;
using std::chrono::seconds;

constexpr std::array kRoundHours{10, 25, 50, 100, 250, 500, 1000, 2000, 5000};
constexpr int kSessionsBeforeRecord = 3; // the second session of a game is not a "record" yet
constexpr seconds kShortestRecord = hours(1);
constexpr std::size_t kBadgeLookBack = 30; // older badges are old news

// The highest round number of hours passed between two playtimes (0 = none).
int roundHoursPassed(seconds before, seconds after) {
    int passed = 0;
    for (const int h : kRoundHours) {
        if (before < hours(h) && after >= hours(h)) {
            passed = h;
        }
    }
    return passed;
}

struct Seen {
    seconds total{0};
    seconds longest{0};
    int count = 0;
};

// The badges unlocked by the last sessions, each at the end of the session that gave it.
// "collector" depends on the library, not on the sessions: it has no date.
void addBadges(std::vector<PlayNews>& news, const std::vector<Session>& sessions, seconds utcOffset) {
    const auto unlocked = [&](std::size_t count) {
        const std::vector<Session> first(sessions.begin(), sessions.begin() + static_cast<std::ptrdiff_t>(count));
        return computeProgress(first, 0, utcOffset).badges;
    };
    const std::size_t oldest = sessions.size() > kBadgeLookBack ? sessions.size() - kBadgeLookBack : 0;
    const auto before = unlocked(oldest);
    const auto after = unlocked(sessions.size());
    for (std::size_t b = 0; b < after.size(); ++b) {
        if (!after[b].unlocked || before[b].unlocked) {
            continue;
        }
        // Once unlocked it stays so: cut the interval in two until one session is left.
        std::size_t low = oldest;            // not unlocked yet
        std::size_t high = sessions.size();  // unlocked
        while (high - low > 1) {
            const std::size_t middle = low + (high - low) / 2;
            (unlocked(middle)[b].unlocked ? high : low) = middle;
        }
        news.push_back({.kind = NewsKind::Badge, .badge = after[b].id, .at = sessions[high - 1].end});
    }
}

} // namespace

std::vector<PlayNews> recentNews(const std::vector<Session>& sessions, const std::map<GameId, Clock::time_point>& finished,
                                 std::size_t limit, seconds utcOffset, const std::function<bool(const GameId&)>& isHidden) {
    std::vector<PlayNews> news;
    std::map<GameId, Seen> seen;
    for (const auto& s : sessions) {
        const auto length = s.duration();
        if (length < std::chrono::minutes(1)) {
            continue;
        }
        Seen& game = seen[s.game];
        PlayNews line{.game = s.game, .time = length, .at = s.end};
        if (const int round = roundHoursPassed(game.total, game.total + length); round > 0) {
            line.kind = NewsKind::Hours;
            line.time = hours(round);
        } else if (game.count == 0) {
            line.kind = NewsKind::Started;
        } else if (game.count >= kSessionsBeforeRecord && length >= kShortestRecord && length > game.longest) {
            line.kind = NewsKind::Record;
        }
        news.push_back(std::move(line));
        game.total += length;
        game.longest = std::max(game.longest, length);
        ++game.count;
    }
    for (const auto& [game, at] : finished) {
        news.push_back({.kind = NewsKind::Finished, .game = game, .at = at});
    }
    addBadges(news, sessions, utcOffset);

    std::ranges::stable_sort(news, [](const PlayNews& a, const PlayNews& b) { return a.at > b.at; });
    // Asked for the newest lines only: each question may read the database.
    std::vector<PlayNews> out;
    std::map<GameId, bool> hidden;
    for (auto& line : news) {
        if (out.size() >= limit) {
            break;
        }
        if (isHidden && !line.game.empty()) {
            const auto [it, isNew] = hidden.try_emplace(line.game, false);
            if (isNew) {
                it->second = isHidden(line.game);
            }
            if (it->second) {
                continue;
            }
        }
        out.push_back(std::move(line));
    }
    return out;
}

} // namespace hurbex
