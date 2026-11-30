#pragma once

#include <string>
#include <vector>

namespace hurbex {

enum class NewsCategory { Gaming, Hardware, Comics, AnimeManga, Films, Tech, GeekCulture, BenchmarksGaming };
enum class NewsArticleAction { ToggleSaved, MarkRead, NotInterested };

struct NewsFeedEntry {
    std::string title;
    std::string url;
    std::string published;
    std::string imageUrl;
};

struct NewsItem {
    std::string title;
    std::string url;
    std::string sourceDomain;
    std::string source;
    std::string published;
    std::string language;
    std::string imageUrl;
    std::string imagePath;
    std::vector<NewsCategory> categories;
    bool saved = false;
    bool read = false;
    bool dismissed = false;
};

struct NewsBookmark {
    std::string title;
    std::string url;
    NewsCategory category = NewsCategory::Gaming;
};

} // namespace hurbex
