#include "hurbex/ui/FriendsKit.h"

#include "hurbex/ui/PlayTogether.h"

#include "hurbex/core/FriendsRules.h"
#include "hurbex/core/Utf8Path.h"
#include "hurbex/ui/Format.h"
#include "hurbex/ui/NewsText.h"

#include <RmlUi/Core/DataModelHandle.h>

#include <algorithm>
#include <utility>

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

void FriendsKit::readLibrary() {
    myGames_ = library_.games({.sort = LibrarySort::LastPlayed, .stats = stats_ ? &stats_() : nullptr, .allPlatforms = true});
    // Known to the friends by its store's name: they do not know the name the player gave it.
    for (Game& g : myGames_) {
        if (g.nameChosen) {
            g.name = library_.foundName(g.id);
        }
    }
    places_.clear();
    for (std::size_t i = 0; i < myGames_.size(); ++i) {
        places_.try_emplace(gameKey(myGames_[i].name), i);
    }
}

std::optional<Game> FriendsKit::myGame(std::string_view name) const {
    const auto it = name.empty() ? places_.end() : places_.find(gameKey(name));
    return it == places_.end() ? std::nullopt : std::optional(myGames_[it->second]);
}

PlayMode FriendsKit::myMode(std::string_view name) const {
    const auto mine = myGame(name);
    return mine && modeOf_ ? modeOf_(mine->id) : PlayMode::Unknown;
}

FriendsKit::GamesToPlay FriendsKit::gamesToPlay(std::string_view typed, std::size_t max,
                                                const std::function<bool(const std::string&)>& except) const {
    std::vector<std::string> names;
    names.reserve(myGames_.size());
    for (const Game& g : myGames_) {
        names.push_back(g.name);
    }
    const FoundGames found = findGames(names, typed, max, [&](std::size_t i) {
        return !except(names[i]) && !(modeOf_ && modeOf_(myGames_[i].id) == PlayMode::Solo);
    });
    GamesToPlay games{.more = found.more};
    for (const std::size_t i : found.shown) {
        games.names.push_back(names[i]);
    }
    return games;
}

FriendsKit::Round FriendsKit::roundOf(const FriendId& id, const std::string& name, bool bright) const {
    const auto photo = photoOf_ ? photoOf_(id) : std::filesystem::path();
    if (!photo.empty()) {
        return {"", "transparent", pictureDecorator(pathToUtf8(photo))};
    }
    return {friendInitials(name), toHex(friendTone(name, bright)), "none"};
}

std::string FriendsKit::artOf(const std::string& game) const {
    const auto mine = myGame(game);
    return cardDecorator(mine ? mine->id : game, mine && coverOf_ ? coverOf_(mine->id) : std::string());
}

void FriendsKit::registerPlayTypes(Rml::DataModelConstructor& ctor) {
    if (std::exchange(playTypesKnown_, true)) {
        return;
    }
    if (auto s = ctor.RegisterStruct<PlayGameVM>()) {
        s.RegisterMember("name", &PlayGameVM::name);
        s.RegisterMember("sub", &PlayGameVM::sub);
        s.RegisterMember("art", &PlayGameVM::art);
        s.RegisterMember("together", &PlayGameVM::together);
    }
    if (auto s = ctor.RegisterStruct<PlanSlotVM>()) {
        s.RegisterMember("label", &PlanSlotVM::label);
        s.RegisterMember("active", &PlanSlotVM::active);
    }
    ctor.RegisterArray<std::vector<PlayGameVM>>();
    ctor.RegisterArray<std::vector<PlanSlotVM>>();
}

} // namespace hurbex
