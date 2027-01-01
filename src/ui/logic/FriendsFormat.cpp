#include "hurbex/ui/FriendsFormat.h"

#include "hurbex/core/FriendsRules.h"
#include "hurbex/library/LibraryQuery.h" // foldForSearch
#include "hurbex/ui/Format.h"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <format>

namespace hurbex {
namespace {

using std::chrono::system_clock;

std::tm localTime(TimePoint at) {
    const std::time_t t = system_clock::to_time_t(at);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &t);
#else
    localtime_r(&t, &local);
#endif
    return local;
}

// Days from the calendar day of `from` to the one of `to` (0 = same day, 1 = the next day).
int calendarDays(TimePoint from, TimePoint to) {
    const auto day = [](TimePoint at) {
        const std::tm t = localTime(at);
        return std::chrono::sys_days(std::chrono::year_month_day(std::chrono::year(t.tm_year + 1900),
                                                                 std::chrono::month(static_cast<unsigned>(t.tm_mon + 1)),
                                                                 std::chrono::day(static_cast<unsigned>(t.tm_mday))));
    };
    return static_cast<int>((day(to) - day(from)).count());
}

TimePoint atHour(TimePoint now, int addDays, int hour) {
    std::tm t = localTime(now);
    t.tm_mday += addDays; // mktime puts a day past the end of the month in the next one
    t.tm_hour = hour;
    t.tm_min = 0;
    t.tm_sec = 0;
    t.tm_isdst = -1; // summer or winter time: let the system find out
    return system_clock::from_time_t(std::mktime(&t));
}

std::string dateText(TimePoint at, const FriendWords& words) {
    const std::tm t = localTime(at);
    const std::string& month = words.months[static_cast<std::size_t>(t.tm_mon)];
    return words.french ? std::format("{} {}", t.tm_mday, month) : std::format("{} {}", month, t.tm_mday);
}

std::string weekdayText(TimePoint at, const FriendWords& words) {
    return words.weekdays[static_cast<std::size_t>((localTime(at).tm_wday + 6) % 7)];
}

// Length in bytes of the UTF-8 character starting at `i`.
std::size_t characterLength(std::string_view text, std::size_t i) {
    std::size_t n = 1;
    while (i + n < text.size() && (static_cast<unsigned char>(text[i + n]) & 0xC0U) == 0x80U) {
        ++n;
    }
    return n;
}

Rgb darker(Rgb colour, double factor) {
    const auto scale = [factor](std::uint8_t v) { return static_cast<std::uint8_t>(std::lround(v * factor)); };
    return {scale(colour.r), scale(colour.g), scale(colour.b)};
}

} // namespace

std::string fillIn(std::string text, const std::vector<std::pair<std::string, std::string>>& values) {
    for (const auto& [key, value] : values) {
        const std::string token = "{" + key + "}";
        for (auto at = text.find(token); at != std::string::npos; at = text.find(token, at + value.size())) {
            text.replace(at, token.size(), value);
        }
    }
    return text;
}

std::string capital(std::string text) {
    const std::size_t first = text.empty() ? 0 : characterLength(text, 0);
    return upperTag(text.substr(0, first)) + text.substr(first);
}

std::string friendInitials(std::string_view name) {
    std::size_t end = 0;
    for (int letters = 0; letters < 2 && end < name.size(); ++letters) {
        end += characterLength(name, end);
    }
    return capital(std::string(name.substr(0, end)));
}

std::string firstName(std::string_view name) { return std::string(name.substr(0, name.find(' '))); }

Rgb friendTone(std::string_view name, bool online) {
    const auto grey = static_cast<std::uint8_t>(0xB0U + stableHash(name) % 0x39U); // #b0 to #e8
    const Rgb tone{grey, grey, grey};
    return online ? tone : darker(tone, 0.55);
}

std::string softCoverDecorator(const GameColors& colours, const std::string& soft) {
    const std::string back = !soft.empty() ? std::format("rounded-picture(\"{}\")", rcssPicturePath(soft))
                                           : std::format("linear-gradient(90deg, {} 0%, {} 100%)", toHex(colours.deep), toHex(colours.accent));
    // Less than half of the light is left: the text must stay easy to read.
    return "linear-gradient(180deg, #0000008c 0%, #0000008c 100%), " + back;
}

std::string elapsedText(std::chrono::seconds elapsed, const FriendWords& words) {
    const auto minutes = std::max<long long>(0, std::chrono::duration_cast<std::chrono::minutes>(elapsed).count());
    if (minutes < 60) {
        return std::format("{} {}", minutes, words.minute);
    }
    if (minutes % 60 == 0) {
        return std::format("{} {}", minutes / 60, words.hour);
    }
    return std::format("{} {} {:02}", minutes / 60, words.hour, minutes % 60);
}

std::string agoText(TimePoint at, TimePoint now, const FriendWords& words) {
    const auto minutes = std::chrono::duration_cast<std::chrono::minutes>(now - at).count();
    if (minutes < 1) {
        return words.now;
    }
    if (minutes < 60) {
        return fillIn(words.minutesAgo, {{"n", std::to_string(minutes)}});
    }
    const int days = calendarDays(at, now);
    if (days == 0) {
        return fillIn(words.hoursAgo, {{"n", std::to_string(minutes / 60)}});
    }
    if (days == 1) {
        return words.yesterday;
    }
    return days < 7 ? fillIn(words.daysAgo, {{"n", std::to_string(days)}}) : dateText(at, words);
}

std::string chatTimeText(TimePoint at, TimePoint now, const FriendWords& words) {
    if (now - at < std::chrono::minutes(1)) {
        return capital(words.now);
    }
    const int days = calendarDays(at, now);
    if (days <= 0) {
        const std::tm t = localTime(at);
        return std::format("{:02}:{:02}", t.tm_hour, t.tm_min);
    }
    return days == 1 ? capital(words.yesterday) : days < 7 ? capital(weekdayText(at, words)) : dateText(at, words);
}

bool chatAtEnd(float top, float visible, float whole) { return whole - visible - top <= 24.0F; }

const char* inviteResultKey(bool mine, FriendMessage::Answer answer, bool over) {
    using Answer = FriendMessage::Answer;
    switch (answer) {
    case Answer::Accepted: return mine ? "invite_accepted" : "you_joined";
    case Answer::Declined: return "invite_declined";
    case Answer::Later: return mine ? "invite_later" : over ? "invite_over" : "you_later";
    case Answer::Waiting: break;
    }
    return over ? "invite_over" : mine ? "invite_waiting" : "";
}

bool chatTimeShown(TimePoint before, TimePoint at) {
    return calendarDays(before, at) != 0 || at - before >= std::chrono::minutes(2);
}

std::pair<std::string, std::string> planText(TimePoint at, TimePoint now, const FriendWords& words) {
    const std::tm t = localTime(at);
    const int days = calendarDays(now, at);
    std::string day;
    if (days == 0) {
        day = t.tm_hour >= 18 ? words.tonight : words.today;
    } else if (days == 1) {
        day = words.tomorrow;
    } else {
        day = days > 1 && days <= 7 ? weekdayText(at, words) : dateText(at, words);
    }
    std::string hour;
    if (!words.french) {
        hour = std::format("{:02}:{:02}", t.tm_hour, t.tm_min);
    } else {
        hour = t.tm_min == 0 ? std::format("{} {}", t.tm_hour, words.hour)
                             : std::format("{} {} {:02}", t.tm_hour, words.hour, t.tm_min);
    }
    return {day, hour};
}

std::vector<TimePoint> planSlots(TimePoint now) {
    std::vector<TimePoint> slots;
    if (const TimePoint tonight = atHour(now, 0, 21); tonight > now) {
        slots.push_back(tonight);
    }
    slots.push_back(atHour(now, 1, 20));
    int toSaturday = (6 - localTime(now).tm_wday + 7) % 7;
    if (toSaturday == 0 && atHour(now, 0, 15) <= now) {
        toSaturday = 7;
    }
    slots.push_back(atHour(now, toSaturday, 15));
    return slots;
}

std::vector<std::string> orderedIds(const std::vector<std::string>& ids, const std::vector<std::string>& order) {
    std::vector<std::string> result;
    for (const auto& id : order) {
        if (std::ranges::find(ids, id) != ids.end() && std::ranges::find(result, id) == result.end()) {
            result.push_back(id);
        }
    }
    for (const auto& id : ids) {
        if (std::ranges::find(result, id) == result.end()) {
            result.push_back(id);
        }
    }
    return result;
}

std::vector<std::string> movedTo(std::vector<std::string> ids, const std::string& id, const std::string& over) {
    const auto from = std::ranges::find(ids, id);
    const auto to = std::ranges::find(ids, over);
    if (from == ids.end() || to == ids.end() || from == to) {
        return ids;
    }
    if (from < to) {
        std::rotate(from, from + 1, to + 1);
    } else {
        std::rotate(to, from, from + 1);
    }
    return ids;
}

int friendRank(bool online, bool playing) { return !online ? 2 : playing ? 0 : 1; }

FriendSpots friendSpots(int friends, int room) {
    room = std::max(room, 1);
    if (friends <= room) {
        return {friends, 0};
    }
    return {room - 1, friends - (room - 1)};
}

FoundFriends findFriends(const std::vector<std::string>& names, std::string_view typed, std::size_t max) {
    const std::string wanted = foldForSearch(trimmed(std::string(typed)));
    FoundFriends found;
    for (std::size_t i = 0; i < names.size(); ++i) {
        if (!wanted.empty() && foldForSearch(names[i]).find(wanted) == std::string::npos) {
            continue;
        }
        if (found.shown.size() < max) {
            found.shown.push_back(i);
        } else {
            ++found.more;
        }
    }
    return found;
}

FoundGames findGames(const std::vector<std::string>& names, std::string_view typed, std::size_t max,
                     const std::function<bool(std::size_t)>& allowed) {
    const std::string wanted = foldForSearch(trimmed(std::string(typed)));
    FoundGames found;
    for (std::size_t i = 0; i < names.size(); ++i) {
        const bool twice = std::ranges::any_of(found.shown, [&](std::size_t place) { return sameGame(names[place], names[i]); });
        if (twice || (!wanted.empty() && foldForSearch(names[i]).find(wanted) == std::string::npos) || !allowed(i)) {
            continue;
        }
        if (found.shown.size() == max) {
            found.more = true;
            break;
        }
        found.shown.push_back(i);
    }
    return found;
}

float gridCardWidth(float space, float minWidth, float gap) {
    if (space <= 0) {
        return 0;
    }
    const float columns = std::max(1.0F, std::floor((space + gap) / (minWidth + gap)));
    // Rounded down: a hair too wide and the last card would go to the next line.
    return std::floor((space - gap * (columns - 1)) / columns);
}

std::string trimmed(const std::string& text) {
    const auto from = text.find_first_not_of(" \t\r\n");
    return from == std::string::npos ? std::string() : text.substr(from, text.find_last_not_of(" \t\r\n") - from + 1);
}

} // namespace hurbex
