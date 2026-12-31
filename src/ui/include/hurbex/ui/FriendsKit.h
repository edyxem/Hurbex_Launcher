#pragma once
// What the friends and the groups of the Friends screen both need: their texts, the dates in
// words, the player's own games and their covers.

#include "hurbex/core/Friends.h"
#include "hurbex/library/LibraryService.h"
#include "hurbex/ui/FriendsFormat.h"
#include "hurbex/ui/Translator.h"

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace Rml {
class DataModelConstructor;
}

namespace hurbex {

class FriendsKit {
public:
    FriendsKit(LibraryService& library, const Translator& tr);

    void setCoverLookup(std::function<std::string(const GameId&)> lookup) { coverOf_ = std::move(lookup); }
    // The same cover, softened (CoverService::soft): empty when there is none, or not yet.
    void setSoftCoverLookup(std::function<std::string(const GameId&)> lookup) { softOf_ = std::move(lookup); }
    // The round photo of a friend or of a member of a group (ProfilePhotos), empty = none.
    void setPhotoLookup(std::function<std::filesystem::path(const FriendId&)> lookup) { photoOf_ = std::move(lookup); }
    // Solo or multiplayer, as the store or IGDB says (MetadataService).
    void setModeLookup(std::function<PlayMode(const GameId&)> lookup) { modeOf_ = std::move(lookup); }
    // When each game was last played: the games to invite to start with the latest ones.
    void setStats(std::function<const GameStatsById&()> stats) { stats_ = std::move(stats); }

    // The types of PlayTogether.h, for the two data models that show them. RmlUi keeps one list of
    // types for all of them and refuses the same type twice: only the first call does something.
    void registerPlayTypes(Rml::DataModelConstructor& ctor);

    [[nodiscard]] const FriendWords& words() const { return words_; }
    // A text of the "friends" block of the translations, with its {values} filled in.
    [[nodiscard]] std::string text(const char* key, const std::vector<std::pair<std::string, std::string>>& values = {}) const;

    // The sentence of a line of activity, without the friend's name (NewsText.h).
    [[nodiscard]] std::string newsText(NewsKind kind, const std::string& game, const std::string& badge, std::chrono::seconds time) const;

    void readLibrary(); // the visible games: the ones the player hid stay out
    [[nodiscard]] std::optional<Game> myGame(std::string_view name) const;
    // Unknown when the game is not on this PC, or when nobody says.
    [[nodiscard]] PlayMode myMode(std::string_view name) const;

    // The player's games to invite somebody to: installed, not hidden, not known to be solo, the
    // last played first. `except`: the ones already on screen. At most `max`; `more` = a search
    // would find other ones.
    struct GamesToPlay {
        std::vector<std::string> names;
        bool more = false;
    };
    [[nodiscard]] GamesToPlay gamesToPlay(std::string_view typed, std::size_t max,
                                          const std::function<bool(const std::string&)>& except) const;
    [[nodiscard]] std::string artOf(const std::string& game) const; // a decorator
    [[nodiscard]] std::string softCoverOf(const GameId& id) const { return softOf_ ? softOf_(id) : std::string(); }

    // The round picture of somebody: their photo, or their initials on a grey.
    struct Round {
        std::string ini, tone, photo; // `photo`: a decorator, "none" without a photo
    };
    [[nodiscard]] Round roundOf(const FriendId& id, const std::string& name, bool bright) const;

private:
    bool playTypesKnown_ = false;
    LibraryService& library_;
    const Translator& tr_;
    std::function<std::string(const GameId&)> coverOf_, softOf_;
    std::function<PlayMode(const GameId&)> modeOf_;
    std::function<std::filesystem::path(const FriendId&)> photoOf_;
    std::function<const GameStatsById&()> stats_;
    FriendWords words_;
    std::vector<Game> myGames_;
    std::unordered_map<std::string, std::size_t> places_; // gameKey -> its place: a friend's library asks for hundreds
};

} // namespace hurbex
