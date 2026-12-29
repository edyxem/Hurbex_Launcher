#pragma once
// What the friends and the groups of the Friends screen both need: their texts, the dates in
// words, the player's own games and their covers.

#include "hurbex/core/PlayNews.h"
#include "hurbex/library/LibraryService.h"
#include "hurbex/ui/FriendsFormat.h"
#include "hurbex/ui/Translator.h"

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace hurbex {

class FriendsKit {
public:
    FriendsKit(LibraryService& library, const Translator& tr);

    void setCoverLookup(std::function<std::string(const GameId&)> lookup) { coverOf_ = std::move(lookup); }

    [[nodiscard]] const FriendWords& words() const { return words_; }
    // A text of the "friends" block of the translations, with its {values} filled in.
    [[nodiscard]] std::string text(const char* key, const std::vector<std::pair<std::string, std::string>>& values = {}) const;

    // The sentence of a line of activity, without the friend's name (NewsText.h).
    [[nodiscard]] std::string newsText(NewsKind kind, const std::string& game, const std::string& badge, std::chrono::seconds time) const;

    void readLibrary(); // the visible games: the ones the player hid stay out
    [[nodiscard]] std::optional<Game> myGame(std::string_view name) const;
    [[nodiscard]] std::string artOf(const std::string& game) const; // a decorator

private:
    LibraryService& library_;
    const Translator& tr_;
    std::function<std::string(const GameId&)> coverOf_;
    FriendWords words_;
    std::vector<Game> myGames_;
};

} // namespace hurbex
