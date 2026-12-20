#pragma once
// The news of a Steam game (announcements, patch notes), from Steam's official public API
// ISteamNews/GetNewsForApp (no key, no account): shown in the hub of Home's Row view. Only the
// game's announcements feed, titles and links: the articles open on Steam in the browser.

#include <chrono>
#include <string>
#include <string_view>
#include <vector>

namespace hurbex {

struct GameNewsItem {
    std::string title;
    std::string url;                               // https only
    std::chrono::system_clock::time_point date{};
};

// The request for the `count` latest announcements of the Steam app `appId` ("208650").
[[nodiscard]] std::string steamNewsUrl(std::string_view appId, int count);

// Reads the API's answer. Items without a title or without an https link are left out; a text
// that is not the expected JSON gives no item.
[[nodiscard]] std::vector<GameNewsItem> parseSteamNews(std::string_view json);

} // namespace hurbex
