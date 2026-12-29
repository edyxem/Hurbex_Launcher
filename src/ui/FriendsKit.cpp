#include "hurbex/ui/FriendsKit.h"

#include "hurbex/core/FriendsRules.h"
#include "hurbex/ui/Format.h"
#include "hurbex/ui/NewsText.h"

#include <algorithm>

namespace hurbex {

FriendsKit::FriendsKit(LibraryService& library, const Translator& tr) : library_(library), tr_(tr) {
    words_.french = isFrench(tr_.tr("app.locale"));
    words_.hour = tr_.tr("units.hour");
    words_.minute = tr_.tr("units.minute");
    words_.now = text("now");
    words_.today = text("today");
    words_.tonight = text("tonight");
    words_.tomorrow = text("tomorrow");
    words_.yesterday = text("yesterday");
    words_.minutesAgo = text("minutes_ago");
    words_.hoursAgo = text("hours_ago");
    words_.daysAgo = text("days_ago");
    for (std::size_t i = 0; i < words_.weekdays.size(); ++i) {
        words_.weekdays[i] = tr_.tr("stats.weekday_" + std::to_string(i));
    }
    for (std::size_t i = 0; i < words_.months.size(); ++i) {
        words_.months[i] = tr_.tr("friends.month_" + std::to_string(i + 1));
    }
}

std::string FriendsKit::text(const char* key, const std::vector<std::pair<std::string, std::string>>& values) const {
    return fillIn(tr_.tr(std::string("friends.") + key), values);
}

std::string FriendsKit::newsText(NewsKind kind, const std::string& game, const std::string& badge, std::chrono::seconds time) const {
    return hurbex::newsText(kind, game, badge, time, [this](const std::string& key) { return tr_.tr(key); });
}

void FriendsKit::readLibrary() { myGames_ = library_.games({.allPlatforms = true}); }

std::optional<Game> FriendsKit::myGame(std::string_view name) const {
    const auto it = std::ranges::find_if(myGames_, [&](const Game& g) { return sameGame(g.name, name); });
    return it == myGames_.end() ? std::nullopt : std::optional(*it);
}

std::string FriendsKit::artOf(const std::string& game) const {
    const auto mine = myGame(game);
    return cardDecorator(mine ? mine->id : game, mine && coverOf_ ? coverOf_(mine->id) : std::string());
}

} // namespace hurbex
