#include "hurbex/ui/NewsText.h"

#include "hurbex/ui/Format.h"
#include "hurbex/ui/FriendsFormat.h"

namespace hurbex {
namespace {

const char* keyOf(NewsKind kind) {
    switch (kind) {
    case NewsKind::Started: return "news.started";
    case NewsKind::Played: return "news.played";
    case NewsKind::Record: return "news.record";
    case NewsKind::Hours: return "news.hours";
    case NewsKind::Finished: return "news.finished";
    case NewsKind::Badge: return "news.badge";
    }
    return "news.played";
}

} // namespace

std::string newsText(NewsKind kind, const std::string& game, const std::string& badge, std::chrono::seconds time,
                     const std::function<std::string(const std::string&)>& translate) {
    const Units units{translate("units.hour"), translate("units.minute"), {}, {}};
    const std::string length = kind == NewsKind::Hours ? formatHours(time) + " " + units.hour : formatDuration(time, units);
    return fillIn(translate(keyOf(kind)), {{"time", length},
                                           {"badge", badge.empty() ? std::string() : translate("profile.badge_" + badge)},
                                           {"game", game}});
}

} // namespace hurbex
