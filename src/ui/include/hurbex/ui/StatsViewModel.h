#pragma once
// View-model of the Statistics screen (ui/screens/stats.rml, data model "stats").
// The numbers come from computeStats (sessions service); this class only formats them.
// Four blocks of figures, a calendar, then one card per game: a big one for the most played.

#include "hurbex/core/ports/IStorage.h"
#include "hurbex/library/LibraryService.h"
#include "hurbex/sessions/PlayStats.h"
#include "hurbex/ui/FriendsFormat.h"
#include "hurbex/ui/GameColor.h"
#include "hurbex/ui/Navigator.h"
#include "hurbex/ui/Translator.h"

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include <chrono>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace Rml {
class Context;
}

namespace hurbex {

struct CalendarDayVM {
    int level = 0;      // 0 = not played … 4 = a lot; -1 = outside the period (padding)
    Rml::String number; // day of the month ("14"), shown in the week and month views
    Rml::String time;   // playtime of that day ("1 h 10"), in these same views
};
struct CalendarWeekVM {
    std::vector<CalendarDayVM> days; // 7 days, Monday first
    Rml::String month;               // month name on the first week of a month, else empty
};
// One bar of the small chart of a game.
struct GameBarVM {
    Rml::String height; // "73%" of the tallest one
    bool best = false;  // the tallest one, in white
};
// The card of one game.
struct GameFiguresVM {
    Rml::String id, name, art, back; // the cover, and the same one blurred behind
    Rml::String hours, share;        // "98 h", "16 % de ton temps"
    Rml::String sessions, sessionsWord, average, longest, fps, last;
    std::vector<GameBarVM> bars;
    bool installed = true; // its page can be opened
};

class StatsViewModel {
public:
    StatsViewModel(IStorage& storage, LibraryService& library, const Translator& tr);

    bool bind(Rml::Context& context);
    void refresh(); // reads the sessions again (when the screen is shown, after a session)
    void setNavigator(INavigator* navigator) { navigator_ = navigator; }

    // What the cards ask about a game. Any of them may be missing: the card does without.
    struct Lookups {
        std::function<std::string(const GameId&)> cover;          // its cover file (empty: none)
        std::function<std::string(const GameId&)> softCover;      // the same, blurred
        std::function<std::optional<Rgb>(const GameId&)> tint;    // the colour of its cover
        std::function<std::string(const GameId&)> name;           // of a game no longer installed
    };
    void setLookups(Lookups lookups) { lookups_ = std::move(lookups); }
    void showGames(); // draws the cards again (a blurred cover is ready)

private:
    void onPeriod(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onMore(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onOpen(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);

    void writeFigures(); // the four blocks at the top
    void writeCalendar(TimePoint now);
    [[nodiscard]] GameFiguresVM card(const GameFigures& figures, TimePoint now) const;
    [[nodiscard]] Rml::String nameOf(const GameId& id) const;
    [[nodiscard]] Rml::String text(const char* key, const std::vector<std::pair<std::string, std::string>>& values = {}) const;
    [[nodiscard]] Rml::String length(std::chrono::seconds time) const; // "1 h 10", "98 h" from ten hours
    [[nodiscard]] Rml::String dayCount(int days) const;                 // "1 jour", "4 jours"
    [[nodiscard]] Rml::String barLabel(std::size_t bar) const;

    IStorage& storage_;
    LibraryService& library_;
    const Translator& tr_;
    INavigator* navigator_ = nullptr;
    Lookups lookups_;
    Rml::DataModelHandle model_;
    StatsPeriod period_ = StatsPeriod::Year;
    PlayStats stats_;
    std::size_t shown_; // how many games are listed, the first one apart

    Rml::String periodKey_ = "year", playtime_, playtimeNote_, sessions_, sessionsNote_, days_, daysNote_, streak_,
                streakNote_, longest_, more_, barsFrom_, barsTo_;
    std::vector<CalendarWeekVM> weeks_, rows_; // the calendar of a year; the one of a week or a month
    GameFiguresVM first_;
    std::vector<GameFiguresVM> games_;
    bool empty_ = true, hasFirst_ = false;
};

} // namespace hurbex
