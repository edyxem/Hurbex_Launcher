#include "hurbex/ui/StatsViewModel.h"

#include "hurbex/ui/CalendarLabels.h"
#include "hurbex/ui/Format.h"
#include "hurbex/ui/GameName.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/DataModelHandle.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>

namespace hurbex {
namespace {

// Rows of three cards: two rows at first, four more rows at each "See more".
constexpr std::size_t kGamesShown = 6;
constexpr std::size_t kGamesMore = 12;

const char* periodKey(StatsPeriod period) {
    return period == StatsPeriod::Week ? "week" : period == StatsPeriod::Month ? "month" : "year";
}

std::chrono::sys_days localDay(TimePoint at) { return std::chrono::floor<std::chrono::days>(at + localUtcOffset()); }

} // namespace

StatsViewModel::StatsViewModel(IStorage& storage, LibraryService& library, const Translator& tr)
    : storage_(storage), library_(library), tr_(tr), shown_(kGamesShown) {}

bool StatsViewModel::bind(Rml::Context& context) {
    Rml::DataModelConstructor ctor = context.CreateDataModel("stats");
    if (!ctor) {
        return false;
    }
    if (auto day = ctor.RegisterStruct<CalendarDayVM>()) {
        day.RegisterMember("level", &CalendarDayVM::level);
        day.RegisterMember("number", &CalendarDayVM::number);
        day.RegisterMember("time", &CalendarDayVM::time);
    }
    ctor.RegisterArray<std::vector<CalendarDayVM>>();
    if (auto week = ctor.RegisterStruct<CalendarWeekVM>()) {
        week.RegisterMember("days", &CalendarWeekVM::days);
        week.RegisterMember("month", &CalendarWeekVM::month);
    }
    ctor.RegisterArray<std::vector<CalendarWeekVM>>();
    if (auto bar = ctor.RegisterStruct<GameBarVM>()) {
        bar.RegisterMember("height", &GameBarVM::height);
        bar.RegisterMember("best", &GameBarVM::best);
    }
    ctor.RegisterArray<std::vector<GameBarVM>>();
    if (auto g = ctor.RegisterStruct<GameFiguresVM>()) {
        g.RegisterMember("id", &GameFiguresVM::id);
        g.RegisterMember("name", &GameFiguresVM::name);
        g.RegisterMember("art", &GameFiguresVM::art);
        g.RegisterMember("back", &GameFiguresVM::back);
        g.RegisterMember("hours", &GameFiguresVM::hours);
        g.RegisterMember("share", &GameFiguresVM::share);
        g.RegisterMember("sessions", &GameFiguresVM::sessions);
        g.RegisterMember("sessions_word", &GameFiguresVM::sessionsWord);
        g.RegisterMember("average", &GameFiguresVM::average);
        g.RegisterMember("longest", &GameFiguresVM::longest);
        g.RegisterMember("fps", &GameFiguresVM::fps);
        g.RegisterMember("last", &GameFiguresVM::last);
        g.RegisterMember("bars", &GameFiguresVM::bars);
        g.RegisterMember("installed", &GameFiguresVM::installed);
    }
    ctor.RegisterArray<std::vector<GameFiguresVM>>();
    ctor.Bind("period", &periodKey_);
    ctor.Bind("playtime", &playtime_);
    ctor.Bind("playtime_note", &playtimeNote_);
    ctor.Bind("session_count", &sessions_);
    ctor.Bind("sessions_note", &sessionsNote_);
    ctor.Bind("days", &days_);
    ctor.Bind("days_note", &daysNote_);
    ctor.Bind("streak", &streak_);
    ctor.Bind("streak_note", &streakNote_);
    ctor.Bind("longest", &longest_);
    ctor.Bind("weeks", &weeks_);
    ctor.Bind("rows", &rows_);
    ctor.Bind("first", &first_);
    ctor.Bind("has_first", &hasFirst_);
    ctor.Bind("games", &games_);
    ctor.Bind("more", &more_);
    ctor.Bind("bars_from", &barsFrom_);
    ctor.Bind("bars_to", &barsTo_);
    ctor.Bind("empty", &empty_);
    ctor.BindEventCallback("set_period", &StatsViewModel::onPeriod, this);
    ctor.BindEventCallback("see_more", &StatsViewModel::onMore, this);
    ctor.BindEventCallback("open", &StatsViewModel::onOpen, this);
    model_ = ctor.GetModelHandle();
    return true;
}

void StatsViewModel::refresh() {
    const auto now = Clock::now();
    stats_ = computeStats(storage_.allSessions(), period_, now, localUtcOffset(),
                          [this](const GameId& id) { return library_.isHidden(id); });
    empty_ = stats_.sessions == 0;
    writeFigures();
    writeCalendar(now);
    showGames();
    if (model_) {
        model_.DirtyAllVariables();
    }
}

void StatsViewModel::writeFigures() {
    playtime_ = length(stats_.playtime);
    const Rml::String before = text(("before_" + std::string(periodKey(period_))).c_str());
    const auto difference = stats_.playtime - stats_.playtimeBefore;
    if (stats_.playtimeBefore.count() == 0) { // nothing to compare with: how many games instead
        const std::size_t count = stats_.games.size();
        playtimeNote_ = count == 1 ? text("one_game") : text("many_games", {{"n", std::to_string(count)}});
    } else if (std::chrono::abs(difference) < std::chrono::minutes(1)) {
        playtimeNote_ = text("vs_same", {{"before", before}});
    } else {
        playtimeNote_ = text(difference.count() > 0 ? "vs_more" : "vs_less",
                             {{"time", length(std::chrono::abs(difference))}, {"before", before}});
    }
    sessions_ = std::to_string(stats_.sessions);
    sessionsNote_ = text("average", {{"time", length(stats_.playtime / std::max(1, stats_.sessions))}});
    days_ = std::format("{} / {}", stats_.daysPlayed, stats_.daysInPeriod);
    daysNote_ = stats_.favoriteWeekday && stats_.favoriteHour
                    ? text("mostly", {{"day", text(("weekday_" + std::to_string(*stats_.favoriteWeekday)).c_str())},
                                      {"hour", std::to_string(*stats_.favoriteHour)}})
                    : Rml::String();
    streak_ = dayCount(stats_.currentStreak);
    streakNote_ = text("best_streak", {{"days", dayCount(stats_.bestStreak)}});
    longest_.clear();
    if (stats_.longestSession) {
        longest_ = text("longest", {{"time", length(stats_.longestSession->duration())}, {"game", nameOf(stats_.longestSession->game)}});
    }
}

// Weeks as columns (Monday at the top) on the year view, as rows with the day numbers on the week
// and month views (stats.rml). The first week is padded before the period.
void StatsViewModel::writeCalendar(TimePoint now) {
    weeks_.clear();
    rows_.clear();
    // Only the calendar on the screen has something in it: these are hundreds of small boxes.
    auto& weeks = period_ == StatsPeriod::Year ? weeks_ : rows_;
    const int pad = stats_.calendarFirstWeekday;
    const int count = static_cast<int>(stats_.calendar.size());
    const auto firstDay = localDay(now) - std::chrono::days(count - 1);
    std::vector<int> weekMonths; // the month of each column, for its name (year view)
    for (int start = 0; start < pad + count; start += 7) {
        CalendarWeekVM week;
        for (int index = start - pad; index < start - pad + 7; ++index) {
            CalendarDayVM day{-1, {}, {}};
            if (index >= 0 && index < count) {
                const auto place = static_cast<std::size_t>(index);
                const auto date = std::chrono::year_month_day(firstDay + std::chrono::days(index));
                day.level = stats_.calendar[place];
                day.number = std::to_string(static_cast<unsigned>(date.day()));
                if (period_ != StatsPeriod::Year && stats_.perDay[place].count() > 0) {
                    day.time = length(stats_.perDay[place]);
                }
            }
            week.days.push_back(std::move(day));
        }
        const auto date = std::chrono::year_month_day(firstDay + std::chrono::days(std::max(0, start - pad)));
        weekMonths.push_back(static_cast<int>(static_cast<unsigned>(date.month())));
        weeks.push_back(std::move(week));
    }
    // Month names on the year view, where each month starts, never two overlapping (CalendarLabels.h).
    if (period_ == StatsPeriod::Year) {
        const std::vector<bool> shown = monthLabelColumns(weekMonths);
        for (std::size_t i = 0; i < weeks_.size(); ++i) {
            if (shown[i]) {
                weeks_[i].month = text(("month_" + std::to_string(weekMonths[i])).c_str());
            }
        }
    }
}

void StatsViewModel::showGames() {
    const auto now = Clock::now();
    hasFirst_ = !stats_.games.empty();
    first_ = hasFirst_ ? card(stats_.games.front(), now) : GameFiguresVM{};
    games_.clear();
    const std::size_t end = std::min(stats_.games.size(), shown_ + 1);
    for (std::size_t i = 1; i < end; ++i) {
        games_.push_back(card(stats_.games[i], now));
    }
    const std::size_t left = stats_.games.size() - std::max(end, std::min<std::size_t>(1, stats_.games.size()));
    more_ = left > 0 ? text("see_more", {{"n", std::to_string(left)}}) : Rml::String();
    barsFrom_ = stats_.barDays.empty() ? Rml::String() : barLabel(0);
    barsTo_ = stats_.barDays.empty() ? Rml::String() : barLabel(stats_.barDays.size() - 1);
    if (model_) {
        for (const char* name : {"first", "has_first", "games", "more", "bars_from", "bars_to"}) {
            model_.DirtyVariable(name);
        }
    }
}

GameFiguresVM StatsViewModel::card(const GameFigures& figures, TimePoint now) const {
    GameFiguresVM vm;
    const GameId& id = figures.game;
    const std::string cover = lookups_.cover ? lookups_.cover(id) : std::string();
    vm.id = id;
    vm.name = nameOf(id);
    vm.installed = library_.find(id).has_value();
    vm.art = cardDecorator(id, cover);
    vm.back = softCoverDecorator(colorsFor(id, lookups_.tint ? lookups_.tint(id) : std::nullopt),
                                 lookups_.softCover ? lookups_.softCover(id) : std::string());
    vm.hours = length(figures.playtime);
    const double share = 100.0 * static_cast<double>(figures.playtime.count()) /
                         static_cast<double>(std::max<long long>(1, stats_.playtime.count()));
    vm.share = share < 1.0 ? text("share_small") : text("share", {{"n", std::format("{:.0f}", share)}});
    vm.sessions = std::to_string(figures.sessions);
    vm.sessionsWord = text(figures.sessions == 1 ? "fig_session" : "fig_sessions");
    vm.average = length(figures.playtime / std::max(1, figures.sessions));
    vm.longest = length(figures.longest);
    vm.fps = figures.averageFps ? std::format("{:.0f}", *figures.averageFps) : Rml::String();
    const auto ago = (localDay(now) - localDay(figures.lastPlayed)).count();
    vm.last = ago <= 0 ? text("today") : ago == 1 ? text("yesterday") : text("days_ago", {{"n", std::to_string(ago)}});

    const auto best = std::ranges::max_element(figures.bars);
    for (auto bar = figures.bars.begin(); bar != figures.bars.end(); ++bar) {
        const double height = best->count() > 0 ? 100.0 * static_cast<double>(bar->count()) / static_cast<double>(best->count()) : 0.0;
        vm.bars.push_back({std::format("{:.0f}%", bar->count() > 0 ? std::max(8.0, height) : 0.0), bar == best && bar->count() > 0});
    }
    return vm;
}

Rml::String StatsViewModel::nameOf(const GameId& id) const {
    std::string known = library_.nameOf(id);
    if (known.empty() && lookups_.name) {
        known = lookups_.name(id); // gone before its name was kept: the one found online
    }
    return known.empty() ? gameName(library_, tr_, id) : known;
}

Rml::String StatsViewModel::text(const char* key, const std::vector<std::pair<std::string, std::string>>& values) const {
    return fillIn(tr_.tr("stats." + std::string(key)), values);
}

Rml::String StatsViewModel::length(std::chrono::seconds time) const {
    if (time >= std::chrono::hours(10)) { // the minutes no longer say anything
        const auto hours = std::chrono::round<std::chrono::hours>(time).count();
        return grouped(hours, isFrench(tr_.tr("app.locale"))) + " " + tr_.tr("units.hour");
    }
    FriendWords words;
    words.hour = tr_.tr("units.hour");
    words.minute = tr_.tr("units.minute");
    return elapsedText(time, words);
}

Rml::String StatsViewModel::dayCount(int days) const {
    const bool one = days == 1 || (days == 0 && isFrench(tr_.tr("app.locale"))); // "0 jour", "0 days"
    return std::to_string(days) + " " + text(one ? "day" : "days");
}

Rml::String StatsViewModel::barLabel(std::size_t bar) const {
    const auto date = std::chrono::year_month_day(stats_.barDays[bar]);
    const Rml::String month = text(("month_" + std::to_string(static_cast<unsigned>(date.month()))).c_str());
    return period_ == StatsPeriod::Year ? month : std::to_string(static_cast<unsigned>(date.day())) + " " + month;
}

void StatsViewModel::onPeriod(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const auto key = args.empty() ? Rml::String() : args[0].Get<Rml::String>();
    period_ = key == "week" ? StatsPeriod::Week : key == "month" ? StatsPeriod::Month : StatsPeriod::Year;
    periodKey_ = periodKey(period_);
    shown_ = kGamesShown;
    refresh();
}

void StatsViewModel::onMore(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    shown_ += kGamesMore;
    showGames();
}

void StatsViewModel::onOpen(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const GameId id = args.empty() ? GameId() : args[0].Get<Rml::String>();
    if (navigator_ != nullptr && library_.find(id)) {
        navigator_->openGame(id);
    }
}

} // namespace hurbex
