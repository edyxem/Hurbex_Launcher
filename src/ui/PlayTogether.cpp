#include "hurbex/ui/PlayTogether.h"

#include "hurbex/ui/Format.h"

#include <algorithm>

namespace hurbex {
namespace {

constexpr std::size_t kGamesListed = 5; // the search finds the others

} // namespace

void InviteList::bind(Rml::DataModelConstructor& ctor) {
    ctor.Bind("my_games", &games_);
    ctor.Bind("game_search", &search_);
    placeholder_ = kit_.text("game_search");
    ctor.Bind("game_search_placeholder", &placeholder_);
    ctor.Bind("games_note", &note_);
    ctor.Bind("can_search_game", &canSearch_);
}

bool InviteList::searching() const { return !trimmed(search_).empty(); }

void InviteList::refresh(const std::function<bool(const std::string&)>& except) {
    const auto found = kit_.gamesToPlay(search_, kGamesListed, except);
    canSearch_ = found.more || searching();
    games_.clear();
    for (const auto& name : found.names) {
        games_.push_back({name, kit_.text("on_my_pc"), kit_.artOf(name), true});
    }
    note_ = found.more ? kit_.text("game_search_more")
            : found.names.empty() ? kit_.text(canSearch_ ? "game_search_none" : "no_game_to_play")
                                  : std::string();
}

void PlanPicker::bind(Rml::DataModelConstructor& ctor) {
    ctor.Bind("slots", &slots_);
    ctor.Bind("planned", &planned_);
    ctor.Bind("can_plan", &canPlan_);
}

void PlanPicker::refresh(const std::vector<PlannedGame>& plans, const std::string& with, const char* plannedText,
                         const std::vector<PlayGameVM>& games, TimePoint now) {
    const auto plan = std::ranges::find_if(plans, [&](const PlannedGame& p) { return p.with == with && p.at >= now; });
    const bool hasPlan = plan != plans.end();
    canPlan_ = hasPlan || std::ranges::any_of(games, &PlayGameVM::together);
    times_ = planSlots(now);
    slots_.clear();
    for (const auto at : times_) {
        const auto [day, hour] = planText(at, now, kit_.words());
        slots_.push_back({capital(day) + " " + hour, hasPlan && plan->at == at});
    }
    planned_ = hasPlan ? kit_.text(plannedText, {{"when", when(plan->at, now)}, {"game", plan->game}}) : std::string();
}

std::optional<TimePoint> PlanPicker::timeOf(int slot) const {
    if (slot < 0 || slot >= static_cast<int>(times_.size()) || slots_[static_cast<std::size_t>(slot)].active) {
        return std::nullopt;
    }
    return times_[static_cast<std::size_t>(slot)];
}

std::string PlanPicker::when(TimePoint at, TimePoint now) const {
    const auto [day, hour] = planText(at, now, kit_.words());
    return day + " " + hour;
}

std::string gamePlannedWith(const std::vector<PlannedGame>& plans, const std::string& with) {
    std::string game;
    for (const auto& p : plans) {
        if (p.with == with) {
            game = p.game;
        }
    }
    return game;
}

} // namespace hurbex
