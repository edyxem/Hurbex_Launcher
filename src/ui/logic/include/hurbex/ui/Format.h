#pragma once
// Numbers, dates and durations written for the screens, in French or in English.
// The words themselves (units) come from the translation files: the caller passes them.

#include <chrono>
#include <cstdint>
#include <string>
#include <string_view>

namespace hurbex {

// Units read from ui/i18n (e.g. fr: "h", "min", "Go", "Mo"; en: "h", "min", "GB", "MB").
struct Units {
    std::string hour = "h";
    std::string minute = "min";
    std::string gigabyte = "GB";
    std::string megabyte = "MB";
};

// "fr" uses a comma for decimals and day/month/year; anything else: dot and year-month-day.
[[nodiscard]] bool isFrench(std::string_view locale);

// 2 h 05 min, 45 min, 0 min.
[[nodiscard]] std::string formatDuration(std::chrono::seconds duration, const Units& units);
// Whole hours played: "78".
[[nodiscard]] std::string formatHours(std::chrono::seconds duration);
// Thousands separated like the mockup: "1 440" (fr) / "1,440" (en). Not for negative numbers.
[[nodiscard]] std::string grouped(long long value, bool french);
// Offset of the local time from UTC right now (to count days in local time).
[[nodiscard]] std::chrono::seconds localUtcOffset();
// 19/11/2026 21:05 (fr) or 2026-11-19 21:05 (en), in local time.
[[nodiscard]] std::string formatDateTime(std::chrono::system_clock::time_point when, std::string_view locale);
// 38,4 Go (fr) / 38.4 GB (en); 820 Mo / 820 MB below one gigabyte.
[[nodiscard]] std::string formatSize(std::uint64_t bytes, std::string_view locale, const Units& units);
// Whole days between two moments (never negative).
[[nodiscard]] int daysBetween(std::chrono::system_clock::time_point from, std::chrono::system_clock::time_point to);
// Capital letters for the small tags ("Démo" -> "DÉMO"): ASCII letters and the accented
// letters of French (UTF-8 à to þ). RCSS text-transform leaves accented letters small.
[[nodiscard]] std::string upperTag(std::string text);

} // namespace hurbex
