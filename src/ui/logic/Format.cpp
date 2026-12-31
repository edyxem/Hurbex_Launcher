#include "hurbex/ui/Format.h"

#include <ctime>
#include <format>

namespace hurbex {

bool isFrench(std::string_view locale) { return locale.starts_with("fr"); }

std::string formatDuration(std::chrono::seconds duration, const Units& units) {
    const auto totalMinutes = std::chrono::duration_cast<std::chrono::minutes>(duration).count();
    const auto hours = totalMinutes / 60;
    const auto minutes = totalMinutes % 60;
    if (hours == 0) {
        return std::format("{} {}", minutes, units.minute);
    }
    return std::format("{} {} {:02} {}", hours, units.hour, minutes, units.minute);
}

std::string formatHours(std::chrono::seconds duration) {
    return std::to_string(std::chrono::duration_cast<std::chrono::hours>(duration).count());
}

std::string grouped(long long value, bool french) {
    std::string digits = std::to_string(value);
    std::string out;
    for (std::size_t i = 0; i < digits.size(); ++i) {
        if (i > 0 && (digits.size() - i) % 3 == 0) {
            out += french ? ' ' : ',';
        }
        out += digits[i];
    }
    return out;
}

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

std::string formatDateTime(std::chrono::system_clock::time_point when, std::string_view locale) {
    const std::time_t t = std::chrono::system_clock::to_time_t(when);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &t);
#else
    localtime_r(&t, &local);
#endif
    if (isFrench(locale)) {
        return std::format("{:02}/{:02}/{:04} {:02}:{:02}", local.tm_mday, local.tm_mon + 1, local.tm_year + 1900,
                           local.tm_hour, local.tm_min);
    }
    return std::format("{:04}-{:02}-{:02} {:02}:{:02}", local.tm_year + 1900, local.tm_mon + 1, local.tm_mday,
                       local.tm_hour, local.tm_min);
}

std::string formatSize(std::uint64_t bytes, std::string_view locale, const Units& units) {
    constexpr double kMB = 1024.0 * 1024.0;
    constexpr double kGB = kMB * 1024.0;
    const double value = static_cast<double>(bytes);
    std::string text;
    if (value >= kGB) {
        text = std::format("{:.1f} {}", value / kGB, units.gigabyte);
    } else {
        text = std::format("{:.0f} {}", value / kMB, units.megabyte);
    }
    if (isFrench(locale)) {
        if (const auto dot = text.find('.'); dot != std::string::npos) {
            text[dot] = ',';
        }
    }
    return text;
}

int daysBetween(std::chrono::system_clock::time_point from, std::chrono::system_clock::time_point to) {
    if (to <= from) {
        return 0;
    }
    return static_cast<int>(std::chrono::duration_cast<std::chrono::hours>(to - from).count() / 24);
}

std::string upperTag(std::string text) {
    for (std::size_t i = 0; i < text.size(); ++i) {
        const auto c = static_cast<unsigned char>(text[i]);
        if (c >= 'a' && c <= 'z') {
            text[i] = static_cast<char>(c - 'a' + 'A');
        } else if (c == 0xC3 && i + 1 < text.size()) {
            // UTF-8 "à" (C3 A0) to "þ" (C3 BE), except "÷" (C3 B7): the capital is 0x20 lower.
            const auto next = static_cast<unsigned char>(text[i + 1]);
            if (next >= 0xA0 && next <= 0xBE && next != 0xB7) {
                text[i + 1] = static_cast<char>(next - 0x20);
            }
            ++i;
        }
    }
    return text;
}

} // namespace hurbex
