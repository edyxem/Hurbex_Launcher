#include "hurbex/news/NewsService.h"

#include <yyjson.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <map>
#include <set>
#include <string_view>
#include <utility>

namespace hurbex {
namespace {

constexpr std::size_t kMaxCacheItems = 400;
constexpr std::size_t kMaxItemsPerFeed = 50;
constexpr std::size_t kMaxTitleLength = 320;
constexpr std::size_t kMaxCustomFeeds = 32;
constexpr std::size_t kMaxBookmarks = 100;
constexpr std::size_t kMaxArticleActions = 1000;

struct CategoryName {
    NewsCategory category;
    const char* key;
};

constexpr std::array kCategories = {
    CategoryName{NewsCategory::Gaming, "gaming"},
    CategoryName{NewsCategory::Hardware, "hardware"},
    CategoryName{NewsCategory::Comics, "comics"},
    CategoryName{NewsCategory::AnimeManga, "anime"},
    CategoryName{NewsCategory::Films, "films"},
    CategoryName{NewsCategory::Tech, "tech"},
    CategoryName{NewsCategory::GeekCulture, "geek"},
    CategoryName{NewsCategory::BenchmarksGaming, "benchmarks"},
};

struct ArticleActionState {
    bool saved = false;
    bool read = false;
    bool dismissed = false;
};

const char* categoryKey(NewsCategory category) {
    const auto it = std::ranges::find(kCategories, category, &CategoryName::category);
    return it == kCategories.end() ? "" : it->key;
}

std::optional<NewsCategory> categoryFromKey(const char* key) {
    if (key == nullptr) {
        return std::nullopt;
    }
    const auto it = std::ranges::find(kCategories, std::string_view(key), [](const CategoryName& item) {
        return std::string_view(item.key);
    });
    return it == kCategories.end() ? std::nullopt : std::optional<NewsCategory>(it->category);
}

std::string urlHost(const std::string& url) {
    constexpr std::string_view prefix = "https://";
    if (!url.starts_with(prefix)) {
        return {};
    }
    const std::size_t start = prefix.size();
    const std::size_t end = url.find_first_of("/?#", start);
    std::string host = url.substr(start, end == std::string::npos ? std::string::npos : end - start);
    std::ranges::transform(host, host.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return host;
}

bool privateIpv4(std::string_view host) {
    std::array<unsigned, 4> octets{};
    std::size_t start = 0;
    for (std::size_t i = 0; i < octets.size(); ++i) {
        const auto end = host.find('.', start);
        if ((i < 3 && end == std::string_view::npos) || (i == 3 && end != std::string_view::npos)) {
            return false;
        }
        const auto part = host.substr(start, end == std::string_view::npos ? std::string_view::npos : end - start);
        const auto parsed = std::from_chars(part.data(), part.data() + part.size(), octets[i]);
        if (part.empty() || parsed.ec != std::errc{} || parsed.ptr != part.data() + part.size() || octets[i] > 255) {
            return false;
        }
        start = end == std::string_view::npos ? host.size() : end + 1;
    }
    return octets[0] == 0 || octets[0] == 10 || octets[0] == 127 || octets[0] >= 224 ||
           (octets[0] == 169 && octets[1] == 254) ||
           (octets[0] == 172 && octets[1] >= 16 && octets[1] <= 31) ||
           (octets[0] == 192 && octets[1] == 168);
}

bool validHttpsUrl(const std::string& url) {
    constexpr std::string_view prefix = "https://";
    if (url.size() > 2048 || !url.starts_with(prefix) ||
        std::ranges::any_of(url, [](unsigned char ch) { return ch <= 0x20 || ch == 0x7f || ch == '\\'; })) {
        return false;
    }
    const std::string host = urlHost(url);
    if (host.empty() || host.find_first_of("@:") != std::string::npos ||
        host.front() == '.' || host.back() == '.' || host.find("..") != std::string::npos ||
        host == "localhost" || host.ends_with(".localhost") || host.ends_with(".local") ||
        host.ends_with(".internal") || privateIpv4(host)) {
        return false;
    }
    return std::ranges::all_of(host, [](unsigned char ch) {
        return (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '-' || ch == '.';
    });
}

bool hostMatches(std::string_view host, std::string_view domain) {
    return !domain.empty() &&
           (host == domain ||
            (host.size() > domain.size() && host.ends_with(std::string(".") + std::string(domain))));
}

std::string cleanTitle(std::string title) {
    std::string clean;
    clean.reserve(std::min(title.size(), kMaxTitleLength));
    bool pendingSpace = false;
    for (const unsigned char ch : title) {
        if (ch < 0x20 || ch == 0x7f) {
            pendingSpace = !clean.empty();
            continue;
        }
        if (ch == ' ' || ch == '\t') {
            pendingSpace = !clean.empty();
            continue;
        }
        if (pendingSpace && clean.size() < kMaxTitleLength) {
            clean.push_back(' ');
        }
        pendingSpace = false;
        if (clean.size() == kMaxTitleLength) {
            break;
        }
        clean.push_back(static_cast<char>(ch));
    }
    return clean;
}

std::string normalizeDate(std::string_view value) {
    if (value.size() >= 10 && value[4] == '-' && value[7] == '-' &&
        std::ranges::all_of(value.substr(0, 4), [](unsigned char ch) { return std::isdigit(ch) != 0; }) &&
        std::ranges::all_of(value.substr(5, 2), [](unsigned char ch) { return std::isdigit(ch) != 0; }) &&
        std::ranges::all_of(value.substr(8, 2), [](unsigned char ch) { return std::isdigit(ch) != 0; })) {
        return std::string(value.substr(0, 10));
    }

    const auto comma = value.find(',');
    std::size_t start = comma == std::string_view::npos ? 0 : comma + 1;
    while (start < value.size() && value[start] == ' ') {
        ++start;
    }
    const auto firstSpace = value.find(' ', start);
    if (firstSpace == std::string_view::npos) {
        return {};
    }
    int day = 0;
    const auto dayResult = std::from_chars(value.data() + start, value.data() + firstSpace, day);
    if (dayResult.ec != std::errc{}) {
        return {};
    }
    const std::size_t monthStart = firstSpace + 1;
    if (monthStart + 3 >= value.size()) {
        return {};
    }
    constexpr std::array<std::string_view, 12> months = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                                          "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    const auto month = std::ranges::find(months, value.substr(monthStart, 3));
    if (month == months.end()) {
        return {};
    }
    const std::size_t yearStart = monthStart + 4;
    const auto yearEnd = value.find(' ', yearStart);
    if (yearEnd == std::string_view::npos) {
        return {};
    }
    int year = 0;
    const auto yearResult = std::from_chars(value.data() + yearStart, value.data() + yearEnd, year);
    if (yearResult.ec != std::errc{} || day < 1 || day > 31) {
        return {};
    }
    const int monthNumber = static_cast<int>(std::distance(months.begin(), month)) + 1;
    std::array<char, 11> date{};
    const int length = std::snprintf(date.data(), date.size(), "%04d-%02d-%02d", year, monthNumber, day);
    return length == 10 ? std::string(date.data(), 10) : std::string();
}

const char* jsonString(yyjson_val* object, const char* key) {
    return yyjson_get_str(yyjson_obj_get(object, key));
}

bool knownPublisherHost(std::string_view host) {
    constexpr std::array<std::string_view, 10> domains = {
        "gamespot.com", "jeuxvideo.com", "animenewsnetwork.com", "comicbook.com", "theverge.com",
        "techcrunch.com", "numerama.com", "tomshardware.com", "variety.com", "youtube.com"};
    return std::ranges::any_of(domains, [host](std::string_view domain) { return hostMatches(host, domain); });
}

std::optional<std::vector<NewsItem>> parseCache(const std::string& json) {
    if (json.size() > 2 * 1024 * 1024) {
        return std::nullopt;
    }
    yyjson_doc* doc = yyjson_read(json.c_str(), json.size(), 0);
    if (doc == nullptr) {
        return std::nullopt;
    }
    std::vector<NewsItem> result;
    yyjson_val* root = yyjson_doc_get_root(doc);
    yyjson_val* items = yyjson_obj_get(root, "items");
    if (!yyjson_is_obj(root) || !yyjson_is_arr(items)) {
        yyjson_doc_free(doc);
        return std::nullopt;
    }
    std::size_t index = 0;
    std::size_t count = 0;
    yyjson_val* value = nullptr;
    yyjson_arr_foreach(items, index, count, value) {
        if (result.size() == kMaxCacheItems) {
            break;
        }
        if (!yyjson_is_obj(value)) {
            continue;
        }
        const char* title = jsonString(value, "title");
        const char* url = jsonString(value, "url");
        const char* domainValue = jsonString(value, "domain");
        const char* source = jsonString(value, "source");
        const char* date = jsonString(value, "published");
        const char* language = jsonString(value, "language");
        const char* imageUrl = jsonString(value, "image_url");
        if (!yyjson_is_obj(value) || title == nullptr || url == nullptr || source == nullptr ||
            date == nullptr || language == nullptr || !validHttpsUrl(url)) {
            continue;
        }
        const std::string domain = domainValue != nullptr ? domainValue : urlHost(url);
        if (!hostMatches(urlHost(url), domain) ||
            (domainValue == nullptr && !knownPublisherHost(urlHost(url)))) {
            continue;
        }
        NewsItem item;
        item.title = cleanTitle(title);
        item.url = url;
        item.sourceDomain = domain;
        item.source = source;
        item.published = date;
        item.language = language;
        if (imageUrl != nullptr && validHttpsUrl(imageUrl)) {
            item.imageUrl = imageUrl;
        }
        yyjson_val* categories = yyjson_obj_get(value, "categories");
        std::size_t categoryIndex = 0;
        std::size_t categoryCount = 0;
        yyjson_val* category = nullptr;
        yyjson_arr_foreach(categories, categoryIndex, categoryCount, category) {
            if (const auto parsed = categoryFromKey(yyjson_get_str(category))) {
                item.categories.push_back(*parsed);
            }
        }
        if (!item.title.empty() && !item.categories.empty() &&
            std::ranges::find(result, item.url, &NewsItem::url) == result.end()) {
            result.push_back(std::move(item));
        }
    }
    yyjson_doc_free(doc);
    return result;
}

std::optional<std::string> serializeCache(const std::vector<NewsItem>& items) {
    yyjson_mut_doc* doc = yyjson_mut_doc_new(nullptr);
    if (doc == nullptr) {
        return std::nullopt;
    }
    yyjson_mut_val* root = yyjson_mut_obj(doc);
    if (root == nullptr) {
        yyjson_mut_doc_free(doc);
        return std::nullopt;
    }
    yyjson_mut_doc_set_root(doc, root);
    yyjson_mut_obj_add_int(doc, root, "version", 1);
    yyjson_mut_val* array = yyjson_mut_obj_add_arr(doc, root, "items");
    if (root == nullptr || array == nullptr) {
        yyjson_mut_doc_free(doc);
        return std::nullopt;
    }
    for (std::size_t i = 0; i < items.size() && i < kMaxCacheItems; ++i) {
        const auto& item = items[i];
        yyjson_mut_val* object = yyjson_mut_arr_add_obj(doc, array);
        if (object == nullptr ||
            !yyjson_mut_obj_add_strcpy(doc, object, "title", item.title.c_str()) ||
            !yyjson_mut_obj_add_strcpy(doc, object, "url", item.url.c_str()) ||
            !yyjson_mut_obj_add_strcpy(doc, object, "domain", item.sourceDomain.c_str()) ||
            !yyjson_mut_obj_add_strcpy(doc, object, "source", item.source.c_str()) ||
            !yyjson_mut_obj_add_strcpy(doc, object, "published", item.published.c_str()) ||
            !yyjson_mut_obj_add_strcpy(doc, object, "language", item.language.c_str()) ||
            !yyjson_mut_obj_add_strcpy(doc, object, "image_url", item.imageUrl.c_str())) {
            yyjson_mut_doc_free(doc);
            return std::nullopt;
        }
        yyjson_mut_val* categories = yyjson_mut_obj_add_arr(doc, object, "categories");
        if (categories == nullptr) {
            yyjson_mut_doc_free(doc);
            return std::nullopt;
        }
        for (const auto category : item.categories) {
            if (!yyjson_mut_arr_add_str(doc, categories, categoryKey(category))) {
                yyjson_mut_doc_free(doc);
                return std::nullopt;
            }
        }
    }
    std::size_t length = 0;
    char* output = yyjson_mut_write(doc, 0, &length);
    if (output == nullptr) {
        yyjson_mut_doc_free(doc);
        return std::nullopt;
    }
    std::string result(output, length);
    std::free(output);
    yyjson_mut_doc_free(doc);
    return result;
}

std::optional<std::vector<NewsFeed>> parseCustomFeeds(const std::string& json) {
    if (json.empty()) {
        return std::vector<NewsFeed>{};
    }
    if (json.size() > 64 * 1024) {
        return std::nullopt;
    }
    yyjson_doc* doc = yyjson_read(json.c_str(), json.size(), 0);
    if (doc == nullptr) {
        return std::nullopt;
    }
    std::vector<NewsFeed> result;
    yyjson_val* root = yyjson_doc_get_root(doc);
    yyjson_val* feeds = yyjson_obj_get(root, "feeds");
    if (!yyjson_is_obj(root) || !yyjson_is_arr(feeds)) {
        yyjson_doc_free(doc);
        return std::nullopt;
    }
    std::size_t index = 0;
    std::size_t count = 0;
    yyjson_val* value = nullptr;
    yyjson_arr_foreach(feeds, index, count, value) {
        const char* url = jsonString(value, "url");
        const char* source = jsonString(value, "source");
        const char* language = jsonString(value, "language");
        const auto category = categoryFromKey(jsonString(value, "category"));
        if (!yyjson_is_obj(value) || url == nullptr || source == nullptr || language == nullptr || !category ||
            !validHttpsUrl(url) || std::string_view(source).empty() || std::string_view(source).size() > 80 ||
            std::string_view(language).size() > 8 || result.size() == kMaxCustomFeeds) {
            yyjson_doc_free(doc);
            return std::nullopt;
        }
        result.push_back({url, source, urlHost(url), language, {*category}, true});
    }
    yyjson_doc_free(doc);
    return result;
}

std::optional<std::string> serializeCustomFeeds(const std::vector<NewsFeed>& feeds) {
    yyjson_mut_doc* doc = yyjson_mut_doc_new(nullptr);
    if (doc == nullptr) {
        return std::nullopt;
    }
    yyjson_mut_val* root = yyjson_mut_obj(doc);
    if (root == nullptr) {
        yyjson_mut_doc_free(doc);
        return std::nullopt;
    }
    yyjson_mut_doc_set_root(doc, root);
    yyjson_mut_val* array = yyjson_mut_obj_add_arr(doc, root, "feeds");
    if (array == nullptr) {
        yyjson_mut_doc_free(doc);
        return std::nullopt;
    }
    for (const auto& feed : feeds) {
        if (feed.categories.size() != 1) {
            yyjson_mut_doc_free(doc);
            return std::nullopt;
        }
        yyjson_mut_val* value = yyjson_mut_arr_add_obj(doc, array);
        if (value == nullptr || !yyjson_mut_obj_add_strcpy(doc, value, "url", feed.url.c_str()) ||
            !yyjson_mut_obj_add_strcpy(doc, value, "source", feed.source.c_str()) ||
            !yyjson_mut_obj_add_strcpy(doc, value, "language", feed.language.c_str()) ||
            !yyjson_mut_obj_add_strcpy(doc, value, "category", categoryKey(feed.categories.front()))) {
            yyjson_mut_doc_free(doc);
            return std::nullopt;
        }
    }
    std::size_t length = 0;
    char* output = yyjson_mut_write(doc, 0, &length);
    if (output == nullptr) {
        yyjson_mut_doc_free(doc);
        return std::nullopt;
    }
    std::string result(output, length);
    std::free(output);
    yyjson_mut_doc_free(doc);
    return result;
}

std::optional<std::vector<NewsBookmark>> parseBookmarks(const std::string& json) {
    if (json.empty()) {
        return std::vector<NewsBookmark>{};
    }
    if (json.size() > 64 * 1024) {
        return std::nullopt;
    }
    yyjson_doc* doc = yyjson_read(json.c_str(), json.size(), 0);
    if (doc == nullptr) {
        return std::nullopt;
    }
    std::vector<NewsBookmark> result;
    yyjson_val* root = yyjson_doc_get_root(doc);
    yyjson_val* links = yyjson_obj_get(root, "links");
    if (!yyjson_is_obj(root) || !yyjson_is_arr(links)) {
        yyjson_doc_free(doc);
        return std::nullopt;
    }
    std::size_t index = 0;
    std::size_t count = 0;
    yyjson_val* value = nullptr;
    yyjson_arr_foreach(links, index, count, value) {
        const char* title = jsonString(value, "title");
        const char* url = jsonString(value, "url");
        const auto category = categoryFromKey(jsonString(value, "category"));
        if (!yyjson_is_obj(value) || title == nullptr || url == nullptr || !category ||
            std::string_view(title).empty() || std::string_view(title).size() > 80 ||
            !validHttpsUrl(url) || result.size() == kMaxBookmarks) {
            yyjson_doc_free(doc);
            return std::nullopt;
        }
        result.push_back({title, url, *category});
    }
    yyjson_doc_free(doc);
    return result;
}

std::optional<std::string> serializeBookmarks(const std::vector<NewsBookmark>& bookmarks) {
    yyjson_mut_doc* doc = yyjson_mut_doc_new(nullptr);
    if (doc == nullptr) {
        return std::nullopt;
    }
    yyjson_mut_val* root = yyjson_mut_obj(doc);
    if (root == nullptr) {
        yyjson_mut_doc_free(doc);
        return std::nullopt;
    }
    yyjson_mut_doc_set_root(doc, root);
    yyjson_mut_val* array = yyjson_mut_obj_add_arr(doc, root, "links");
    if (array == nullptr) {
        yyjson_mut_doc_free(doc);
        return std::nullopt;
    }
    for (const auto& bookmark : bookmarks) {
        yyjson_mut_val* value = yyjson_mut_arr_add_obj(doc, array);
        if (value == nullptr || !yyjson_mut_obj_add_strcpy(doc, value, "title", bookmark.title.c_str()) ||
            !yyjson_mut_obj_add_strcpy(doc, value, "url", bookmark.url.c_str()) ||
            !yyjson_mut_obj_add_strcpy(doc, value, "category", categoryKey(bookmark.category))) {
            yyjson_mut_doc_free(doc);
            return std::nullopt;
        }
    }
    std::size_t length = 0;
    char* output = yyjson_mut_write(doc, 0, &length);
    if (output == nullptr) {
        yyjson_mut_doc_free(doc);
        return std::nullopt;
    }
    std::string result(output, length);
    std::free(output);
    yyjson_mut_doc_free(doc);
    return result;
}

std::optional<std::map<std::string, ArticleActionState>> parseArticleActions(const std::string& json) {
    if (json.empty()) {
        return std::map<std::string, ArticleActionState>{};
    }
    if (json.size() > 256 * 1024) {
        return std::nullopt;
    }
    yyjson_doc* doc = yyjson_read(json.c_str(), json.size(), 0);
    if (doc == nullptr) {
        return std::nullopt;
    }
    std::map<std::string, ArticleActionState> result;
    yyjson_val* root = yyjson_doc_get_root(doc);
    yyjson_val* items = yyjson_obj_get(root, "items");
    if (!yyjson_is_obj(root) || !yyjson_is_arr(items)) {
        yyjson_doc_free(doc);
        return std::nullopt;
    }
    std::size_t index = 0;
    std::size_t count = 0;
    yyjson_val* value = nullptr;
    yyjson_arr_foreach(items, index, count, value) {
        const char* url = jsonString(value, "url");
        if (!yyjson_is_obj(value) || url == nullptr || !validHttpsUrl(url)) {
            yyjson_doc_free(doc);
            return std::nullopt;
        }
        result.emplace(url, ArticleActionState{
                                yyjson_get_bool(yyjson_obj_get(value, "saved")),
                                yyjson_get_bool(yyjson_obj_get(value, "read")),
                                yyjson_get_bool(yyjson_obj_get(value, "dismissed"))});
        if (result.size() > kMaxArticleActions) {
            yyjson_doc_free(doc);
            return std::nullopt;
        }
    }
    yyjson_doc_free(doc);
    return result;
}

std::optional<std::string> serializeArticleActions(const std::map<std::string, ArticleActionState>& actions) {
    yyjson_mut_doc* doc = yyjson_mut_doc_new(nullptr);
    if (doc == nullptr) {
        return std::nullopt;
    }
    yyjson_mut_val* root = yyjson_mut_obj(doc);
    if (root == nullptr) {
        yyjson_mut_doc_free(doc);
        return std::nullopt;
    }
    yyjson_mut_doc_set_root(doc, root);
    yyjson_mut_val* array = yyjson_mut_obj_add_arr(doc, root, "items");
    if (array == nullptr) {
        yyjson_mut_doc_free(doc);
        return std::nullopt;
    }
    std::size_t count = 0;
    for (const auto& [url, state] : actions) {
        if (++count > kMaxArticleActions) {
            break;
        }
        yyjson_mut_val* value = yyjson_mut_arr_add_obj(doc, array);
        if (value == nullptr || !yyjson_mut_obj_add_strcpy(doc, value, "url", url.c_str()) ||
            !yyjson_mut_obj_add_bool(doc, value, "saved", state.saved) ||
            !yyjson_mut_obj_add_bool(doc, value, "read", state.read) ||
            !yyjson_mut_obj_add_bool(doc, value, "dismissed", state.dismissed)) {
            yyjson_mut_doc_free(doc);
            return std::nullopt;
        }
    }
    std::size_t length = 0;
    char* output = yyjson_mut_write(doc, 0, &length);
    if (output == nullptr) {
        yyjson_mut_doc_free(doc);
        return std::nullopt;
    }
    std::string result(output, length);
    std::free(output);
    yyjson_mut_doc_free(doc);
    return result;
}

std::vector<NewsItem> mergeItems(const std::vector<NewsItem>& fresh, const std::vector<NewsItem>& previous) {
    std::vector<NewsItem> merged;
    merged.reserve(std::min(kMaxCacheItems, fresh.size() + previous.size()));
    const auto add = [&merged](const std::vector<NewsItem>& items) {
        for (const auto& item : items) {
            if (merged.size() == kMaxCacheItems) {
                return;
            }
            if (std::ranges::find(merged, item.url, &NewsItem::url) == merged.end()) {
                merged.push_back(item);
            }
        }
    };
    add(fresh);
    add(previous);
    std::ranges::stable_sort(merged, [](const NewsItem& left, const NewsItem& right) {
        if (left.published.empty() != right.published.empty()) {
            return !left.published.empty();
        }
        return left.published > right.published;
    });
    if (merged.size() > kMaxCacheItems) {
        merged.resize(kMaxCacheItems);
    }
    return merged;
}

} // namespace

struct NewsService::Batch {
    std::vector<NewsFeed> feeds;
    std::vector<NewsItem> items;
    std::size_t successfulFeeds = 0;
};

NewsService::NewsService(INetwork& network, INewsFeedParser& parser, IStorage& storage)
    : network_(network), parser_(parser), storage_(storage) {}

const std::vector<NewsFeed>& NewsService::feeds() {
    static const std::vector<NewsFeed> configured = {
        {"https://www.gamespot.com/feeds/news/", "GameSpot", "gamespot.com", "en", {NewsCategory::Gaming}},
        {"https://www.jeuxvideo.com/rss/rss.xml", "JeuxVideo.com", "jeuxvideo.com", "fr", {NewsCategory::Gaming}},
        {"https://www.animenewsnetwork.com/all/rss.xml?ann-edition=us", "Anime News Network",
         "animenewsnetwork.com", "en", {NewsCategory::AnimeManga, NewsCategory::GeekCulture}},
        {"https://comicbook.com/feed/", "ComicBook.com", "comicbook.com", "en",
         {NewsCategory::Comics, NewsCategory::GeekCulture, NewsCategory::Films}},
        {"https://www.theverge.com/rss/index.xml", "The Verge", "theverge.com", "en",
         {NewsCategory::Tech, NewsCategory::Hardware}},
        {"https://techcrunch.com/feed/", "TechCrunch", "techcrunch.com", "en",
         {NewsCategory::Tech, NewsCategory::Hardware}},
        {"https://www.numerama.com/feed/", "Numerama", "numerama.com", "fr",
         {NewsCategory::Tech, NewsCategory::GeekCulture, NewsCategory::Hardware}},
        {"https://www.tomshardware.com/feeds.xml", "Tom's Hardware", "tomshardware.com", "en",
         {NewsCategory::Hardware, NewsCategory::Tech}},
        {"https://variety.com/feed/", "Variety", "variety.com", "en", {NewsCategory::Films}},
        {"https://www.youtube.com/feeds/videos.xml?user=GamersNexus", "Gamers Nexus", "youtube.com", "en",
         {NewsCategory::BenchmarksGaming}},
        {"https://www.youtube.com/feeds/videos.xml?user=DigitalFoundry", "Digital Foundry", "youtube.com", "en",
         {NewsCategory::BenchmarksGaming}},
        {"https://www.youtube.com/feeds/videos.xml?user=HardwareCanucks", "Hardware Canucks", "youtube.com", "en",
         {NewsCategory::BenchmarksGaming}},
    };
    return configured;
}

const std::vector<NewsBookmark>& NewsService::youtubeRecommendations() {
    static const std::vector<NewsBookmark> recommendations = {
        {"Gamers Nexus", "https://www.youtube.com/@GamersNexus", NewsCategory::BenchmarksGaming},
        {"Digital Foundry", "https://www.youtube.com/@digitalfoundry", NewsCategory::BenchmarksGaming},
        {"Hardware Canucks", "https://www.youtube.com/@HardwareCanucks", NewsCategory::BenchmarksGaming},
    };
    return recommendations;
}

bool NewsService::isSafeNewsLink(const std::string& url) { return validHttpsUrl(url); }

bool NewsService::isSafeNewsLink(const std::string& url, const std::string& sourceDomain) {
    return validHttpsUrl(url) && hostMatches(urlHost(url), sourceDomain);
}

std::vector<NewsItem> NewsService::cached() {
    const auto value = storage_.setting(cacheKey());
    if (!value) {
        return {};
    }
    return applyArticleActions(parseCache(*value).value_or(std::vector<NewsItem>{}));
}

std::optional<std::vector<NewsFeed>> NewsService::customFeeds() const {
    const auto value = storage_.setting(customFeedsKey());
    if (!value) {
        return std::vector<NewsFeed>{};
    }
    return parseCustomFeeds(*value);
}

bool NewsService::addCustomFeed(NewsFeed feed) {
    feed.source = cleanTitle(std::move(feed.source));
    if (feed.source.empty() || feed.source.size() > 80 || !validHttpsUrl(feed.url) ||
        feed.categories.size() != 1 || categoryKey(feed.categories.front())[0] == '\0') {
        return false;
    }
    const auto saved = storage_.setting(customFeedsKey());
    auto current = parseCustomFeeds(saved.value_or(""));
    if (!current || current->size() >= kMaxCustomFeeds ||
        std::ranges::any_of(feeds(), [&feed](const NewsFeed& existing) { return existing.url == feed.url; }) ||
        std::ranges::any_of(*current, [&feed](const NewsFeed& existing) { return existing.url == feed.url; })) {
        return false;
    }
    feed.domain = urlHost(feed.url);
    feed.userAdded = true;
    if (feed.language.empty()) {
        feed.language = "en";
    }
    current->push_back(std::move(feed));
    const auto json = serializeCustomFeeds(*current);
    if (!json) {
        return false;
    }
    storage_.setSetting(customFeedsKey(), *json);
    return true;
}

bool NewsService::removeCustomFeed(const std::string& url) {
    const auto saved = storage_.setting(customFeedsKey());
    auto current = parseCustomFeeds(saved.value_or(""));
    if (!current) {
        return false;
    }
    const auto feed = std::ranges::find(*current, url, &NewsFeed::url);
    if (feed == current->end()) {
        return false;
    }
    current->erase(feed);
    const auto json = serializeCustomFeeds(*current);
    if (!json) {
        return false;
    }
    storage_.setSetting(customFeedsKey(), *json);
    return true;
}

std::optional<std::vector<NewsBookmark>> NewsService::bookmarks() const {
    const auto value = storage_.setting(bookmarksKey());
    if (!value) {
        return std::vector<NewsBookmark>{};
    }
    return parseBookmarks(*value);
}

bool NewsService::addBookmark(NewsBookmark bookmark) {
    bookmark.title = cleanTitle(std::move(bookmark.title));
    if (bookmark.title.empty() || bookmark.title.size() > 80 || !validHttpsUrl(bookmark.url) ||
        categoryKey(bookmark.category)[0] == '\0') {
        return false;
    }
    const auto saved = storage_.setting(bookmarksKey());
    auto current = parseBookmarks(saved.value_or(""));
    if (!current || current->size() >= kMaxBookmarks ||
        std::ranges::any_of(*current, [&bookmark](const NewsBookmark& existing) { return existing.url == bookmark.url; })) {
        return false;
    }
    current->push_back(std::move(bookmark));
    const auto json = serializeBookmarks(*current);
    if (!json) {
        return false;
    }
    storage_.setSetting(bookmarksKey(), *json);
    return true;
}

bool NewsService::removeBookmark(const std::string& url) {
    const auto saved = storage_.setting(bookmarksKey());
    auto current = parseBookmarks(saved.value_or(""));
    if (!current) {
        return false;
    }
    const auto bookmark = std::ranges::find(*current, url, &NewsBookmark::url);
    if (bookmark == current->end()) {
        return false;
    }
    current->erase(bookmark);
    const auto json = serializeBookmarks(*current);
    if (!json) {
        return false;
    }
    storage_.setSetting(bookmarksKey(), *json);
    return true;
}

bool NewsService::setArticleAction(const std::string& url, NewsArticleAction action) {
    if (!validHttpsUrl(url)) {
        return false;
    }
    const auto saved = storage_.setting(articleActionsKey());
    auto actions = parseArticleActions(saved.value_or(""));
    if (!actions) {
        return false;
    }
    auto& state = (*actions)[url];
    switch (action) {
    case NewsArticleAction::ToggleSaved:
        state.saved = !state.saved;
        if (state.saved) {
            state.dismissed = false;
        }
        break;
    case NewsArticleAction::MarkRead: state.read = true; break;
    case NewsArticleAction::NotInterested:
        state.dismissed = true;
        state.saved = false;
        break;
    }
    const auto json = serializeArticleActions(*actions);
    if (!json) {
        return false;
    }
    storage_.setSetting(articleActionsKey(), *json);
    return true;
}

std::vector<NewsItem> NewsService::applyArticleActions(std::vector<NewsItem> items) const {
    const auto value = storage_.setting(articleActionsKey());
    if (!value) {
        return items;
    }
    const auto actions = parseArticleActions(*value);
    if (!actions) {
        return items;
    }
    for (auto& item : items) {
        if (const auto action = actions->find(item.url); action != actions->end()) {
            item.saved = action->second.saved;
            item.read = action->second.read;
            item.dismissed = action->second.dismissed;
        }
    }
    return items;
}

std::vector<NewsFeed> NewsService::configuredFeeds() const {
    auto result = feeds();
    auto custom = customFeeds();
    if (custom) {
        result.insert(result.end(), std::make_move_iterator(custom->begin()), std::make_move_iterator(custom->end()));
    }
    return result;
}

void NewsService::refresh(RefreshCallback done) {
    {
        std::scoped_lock lock(mutex_);
        waiting_.push_back(std::move(done));
        if (refreshing_) {
            return;
        }
        refreshing_ = true;
    }
    auto batch = std::make_shared<Batch>();
    batch->feeds = configuredFeeds();
    fetchNext(batch, 0);
}

void NewsService::fetchNext(const std::shared_ptr<Batch>& batch, std::size_t index) {
    if (index >= batch->feeds.size()) {
        finish(batch);
        return;
    }
    const NewsFeed feed = batch->feeds[index];
    network_.get(feed.url, {{"Accept", "application/rss+xml, application/atom+xml, application/xml, text/xml"}},
                 [this, batch, index, feed](HttpResponse response) {
                     if (response.status == 200) {
                         if (const auto entries = parser_.parse(response.body)) {
                             ++batch->successfulFeeds;
                             for (std::size_t i = 0; i < entries->size() && i < kMaxItemsPerFeed; ++i) {
                                 const auto& entry = (*entries)[i];
                                 const std::string title = cleanTitle(entry.title);
                                 if (title.empty() || !isSafeNewsLink(entry.url, feed.domain)) {
                                     continue;
                                 }
                                 NewsItem item;
                                 item.title = title;
                                 item.url = entry.url;
                                 item.sourceDomain = feed.domain;
                                 item.source = feed.source;
                                 item.published = normalizeDate(entry.published);
                                 item.language = feed.language;
                                 if (validHttpsUrl(entry.imageUrl)) {
                                     item.imageUrl = entry.imageUrl;
                                 }
                                 item.categories = feed.categories;
                                 batch->items.push_back(std::move(item));
                             }
                         }
                     }
                     fetchNext(batch, index + 1);
                 });
}

void NewsService::finish(const std::shared_ptr<Batch>& batch) {
    const auto previous = parseCache(storage_.setting(cacheKey()).value_or("")).value_or(std::vector<NewsItem>{});
    auto items = previous;
    bool updated = false;
    if (batch->successfulFeeds > 0) {
        items = mergeItems(batch->items, previous);
        if (const auto json = serializeCache(items)) {
            storage_.setSetting(cacheKey(), *json);
            updated = true;
        }
    }

    std::vector<RefreshCallback> callbacks;
    {
        std::scoped_lock lock(mutex_);
        refreshing_ = false;
        callbacks.swap(waiting_);
    }
    NewsRefreshResult result{applyArticleActions(std::move(items)), updated};
    for (auto& callback : callbacks) {
        if (callback) {
            callback(result);
        }
    }
}

} // namespace hurbex
