#include "hurbex/hub/SteamNews.h"

#include <yyjson.h>

#include <memory>

namespace hurbex {

std::string steamNewsUrl(std::string_view appId, int count) {
    // maxlength=1: the articles' text is not needed (titles and links only).
    return "https://api.steampowered.com/ISteamNews/GetNewsForApp/v2/?appid=" + std::string(appId) +
           "&count=" + std::to_string(count) + "&maxlength=1&feeds=steam_community_announcements&format=json";
}

std::vector<GameNewsItem> parseSteamNews(std::string_view json) {
    std::vector<GameNewsItem> items;
    const std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> doc(
        yyjson_read(json.data(), json.size(), 0), &yyjson_doc_free);
    if (!doc) {
        return items;
    }
    yyjson_val* list = yyjson_obj_get(yyjson_obj_get(yyjson_doc_get_root(doc.get()), "appnews"), "newsitems");
    if (!yyjson_is_arr(list)) {
        return items;
    }
    std::size_t index = 0;
    std::size_t count = 0;
    yyjson_val* item = nullptr;
    yyjson_arr_foreach(list, index, count, item) {
        const char* title = yyjson_get_str(yyjson_obj_get(item, "title"));
        const char* url = yyjson_get_str(yyjson_obj_get(item, "url"));
        if (title == nullptr || url == nullptr || *title == '\0' || !std::string_view(url).starts_with("https://")) {
            continue;
        }
        GameNewsItem news{title, url, {}};
        if (yyjson_val* date = yyjson_obj_get(item, "date"); yyjson_is_int(date)) {
            news.date = std::chrono::system_clock::time_point(std::chrono::seconds(yyjson_get_sint(date)));
        }
        items.push_back(std::move(news));
    }
    return items;
}

} // namespace hurbex
