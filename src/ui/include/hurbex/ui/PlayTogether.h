#pragma once
// The two parts that the panel of a friend and the panel of a group have in common: the list of the
// player's games to invite to, with its search, and the hours to plan a game. Each panel owns its
// own InviteList and PlanPicker; what makes a friend and a group different stays in the panels.

#include "hurbex/core/Friends.h"
#include "hurbex/ui/FriendsKit.h"

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace hurbex {

struct PlayGameVM {
    Rml::String name, sub, art;
    bool together = true; // false: a solo game, no "Invite"
};
struct PlanSlotVM {
    Rml::String label;
    bool active = false;
};

// The player's own multiplayer games: the latest ones, the search finds the others.
class InviteList {
public:
    explicit InviteList(FriendsKit& kit) : kit_(kit) {}

    void bind(Rml::DataModelConstructor& ctor);
    // `except`: the games left out (already in another list, or solo).
    void refresh(const std::function<bool(const std::string&)>& except);
    void clearSearch() { search_.clear(); }
    [[nodiscard]] bool searching() const;
    [[nodiscard]] std::vector<PlayGameVM>& games() { return games_; }

private:
    FriendsKit& kit_;
    std::vector<PlayGameVM> games_;
    Rml::String search_, placeholder_, note_;
    bool canSearch_ = false; // more games than the list shows
};

// "Plan a game": a few hours to choose from, and the game already planned.
class PlanPicker {
public:
    explicit PlanPicker(FriendsKit& kit) : kit_(kit) {}

    void bind(Rml::DataModelConstructor& ctor);
    // `with`: the friend or the group. `plannedText`: the key of "Planned tomorrow at 9 pm…".
    // `games`: something can be planned if one of them can be played together.
    void refresh(const std::vector<PlannedGame>& plans, const std::string& with, const char* plannedText,
                 const std::vector<PlayGameVM>& games, TimePoint now);
    // The hour of this button; nothing if there is none, or if it is the one already planned.
    [[nodiscard]] std::optional<TimePoint> timeOf(int slot) const;
    [[nodiscard]] std::string when(TimePoint at, TimePoint now) const; // "demain 21 h"

private:
    FriendsKit& kit_;
    std::vector<PlanSlotVM> slots_;
    std::vector<TimePoint> times_;
    Rml::String planned_;
    bool canPlan_ = false;
};

// The game planned with this friend or group; empty: none.
[[nodiscard]] std::string gamePlannedWith(const std::vector<PlannedGame>& plans, const std::string& with);

} // namespace hurbex
