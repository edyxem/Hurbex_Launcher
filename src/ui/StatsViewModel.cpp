#include "hurbex/ui/StatsViewModel.h"

#include "hurbex/ui/CalendarLabels.h"
#include "hurbex/ui/GameColor.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/DataModelHandle.h>

#include <chrono>
#include <ctime>
#include <format>

namespace hurbex {
namespace {

// Offset of the local time from UTC right now (to count days in local time).
std::chrono::seconds localUtcOffset() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
    std::tm utc{};
#ifdef _WIN32
    localtime_s(&local, &now);
    gmtime_s(&utc, &now);
#else
    localtime_r(&now, &local);
    gmtime_r(&now, &utc);
#endif
    local.tm_isdst = 0;
    utc.tm_isdst = 0;
    return std::chrono::seconds(static_cast<long long>(std::difftime(std::mktime(&local), std::mktime(&utc))));
}

} // namespace

StatsViewModel::StatsViewModel(IStorage& storage, LibraryService& library, const Translator& tr)
    : storage_(storage), library_(library), tr_(tr) {}

bool StatsViewModel::bind(Rml::Context& context) {
    Rml::DataModelConstructor ctor = context.CreateDataModel("stats");
    if (!ctor) {
        return false;
    }
    if (auto day = ctor.RegisterStruct<CalendarDayVM>()) {
        day.RegisterMember("level", &CalendarDayVM::level);
        day.RegisterMember("number", &CalendarDayVM::number);
    }
    ctor.RegisterArray<std::vector<CalendarDayVM>>();
    if (auto week = ctor.RegisterStruct<CalendarWeekVM>()) {
        week.RegisterMember("days", &CalendarWeekVM::days);
        week.RegisterMember("month", &CalendarWeekVM::month);
    }
    ctor.RegisterArray<std::vector<CalendarWeekVM>>();
    if (auto g = ctor.RegisterStruct<TopGameVM>()) {
        g.RegisterMember("name", &TopGameVM::name);
        g.RegisterMember("hours", &TopGameVM::hours);
        g.RegisterMember("width", &TopGameVM::width);
        g.RegisterMember("art", &TopGameVM::art);
    }
    ctor.RegisterArray<std::vector<TopGameVM>>();
    ctor.Bind("period", &periodKey_);
    ctor.Bind("playtime", &playtime_);
    ctor.Bind("session_count", &sessions_);
    ctor.Bind("days", &days_);
    ctor.Bind("favorite_day", &favoriteDay_);
    ctor.Bind("streak", &streak_);
    ctor.Bind("longest", &longest_);
    ctor.Bind("weeks", &weeks_);
    ctor.Bind("top", &top_);
    ctor.Bind("empty", &empty_);
    ctor.BindEventCallback("set_period", &StatsViewModel::onPeriod, this);
    model_ = ctor.GetModelHandle();
    return true;
}

void StatsViewModel::refresh() {
    const auto now = Clock::now();
    const auto stats = computeStats(storage_.allSessions(), period_, now, localUtcOffset(),
                                    [this](const GameId& id) { return library_.isHidden(id); });
    const Units units{tr_.tr("units.hour"), tr_.tr("units.minute"), tr_.tr("units.gigabyte"), tr_.tr("units.megabyte")};

    empty_ = stats.sessions == 0;
    playtime_ = std::format("{} {}", formatHours(stats.playtime), units.hour);
    sessions_ = std::to_string(stats.sessions);
    days_ = std::format("{} / {}", stats.daysPlayed, stats.daysInPeriod);
    favoriteDay_ = stats.favoriteWeekday ? tr_.tr("stats.weekday_" + std::to_string(*stats.favoriteWeekday)) : "-";
    streak_ = std::format("{} {}", stats.currentStreak, tr_.tr(stats.currentStreak == 1 ? "stats.day" : "stats.days"));
    longest_.clear();
    if (stats.longestSession) {
        const auto game = library_.find(stats.longestSession->game);
        longest_ = std::format("{} {} {}", formatDuration(stats.longestSession->duration(), units),
                               tr_.tr("stats.on"), game ? game->name : stats.longestSession->game);
    }

    // Calendar: weeks as columns (Monday at the top) on the year view, as rows with the day
    // numbers on the week and month views (stats.rml). The first week is padded before the period.
    weeks_.clear();
    const int pad = stats.calendarFirstWeekday;
    const int total = pad + static_cast<int>(stats.calendar.size());
    const auto firstDay = std::chrono::floor<std::chrono::days>(now) - std::chrono::days(stats.calendar.size() - 1);
    std::vector<int> weekMonths; // the month of each column, for its name (year view)
    for (int start = 0; start < total; start += 7) {
        CalendarWeekVM week;
        for (int i = start; i < start + 7; ++i) {
            const int index = i - pad;
            const bool inside = index >= 0 && index < static_cast<int>(stats.calendar.size());
            CalendarDayVM day{inside ? stats.calendar[static_cast<std::size_t>(index)] : -1, {}};
            if (inside) {
                const auto date = std::chrono::year_month_day(firstDay + std::chrono::days(index));
                day.number = std::to_string(static_cast<unsigned>(date.day()));
            }
            week.days.push_back(std::move(day));
        }
        const int firstIndex = std::max(0, start - pad);
        const auto date = std::chrono::year_month_day(firstDay + std::chrono::days(firstIndex));
        weekMonths.push_back(static_cast<int>(static_cast<unsigned>(date.month())));
        weeks_.push_back(std::move(week));
    }
    // Month names on the year view, where each month starts, never two overlapping (CalendarLabels.h).
    if (period_ == StatsPeriod::Year) {
        const std::vector<bool> shown = monthLabelColumns(weekMonths);
        for (std::size_t i = 0; i < weeks_.size(); ++i) {
            if (shown[i]) {
                weeks_[i].month = tr_.tr("stats.month_" + std::to_string(weekMonths[i]));
            }
        }
    }

    top_.clear();
    const auto best = stats.topGames.empty() ? std::chrono::seconds{1} : stats.topGames.front().playtime;
    for (const auto& g : stats.topGames) {
        const auto game = library_.find(g.game);
        const double hours = std::chrono::duration<double, std::ratio<3600>>(g.playtime).count();
        std::string text = hours >= 10.0 ? std::format("{:.0f} {}", hours, units.hour)
                                         : std::format("{:.1f} {}", hours, units.hour);
        if (isFrench(tr_.tr("app.locale"))) {
            std::ranges::replace(text, '.', ',');
        }
        top_.push_back({game ? game->name : g.game, text,
                        std::format("{:.0f}%", 100.0 * static_cast<double>(g.playtime.count()) / static_cast<double>(best.count())),
                        cardDecorator(g.game, coverLookup_ ? coverLookup_(g.game) : std::string())});
    }
    if (model_) {
        model_.DirtyAllVariables();
    }
}

void StatsViewModel::onPeriod(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const auto key = args.empty() ? Rml::String() : args[0].Get<Rml::String>();
    period_ = key == "week" ? StatsPeriod::Week : key == "month" ? StatsPeriod::Month : StatsPeriod::Year;
    periodKey_ = key == "week" || key == "month" ? key : "year";
    refresh();
}

} // namespace hurbex
