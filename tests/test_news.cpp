#include "FakeNetwork.h"
#include "MemoryStorage.h"
#include "hurbex/core/News.h"
#include "hurbex/core/ports/INewsFeedParser.h"
#include "hurbex/news/NewsService.h"

#include <catch2/catch_test_macros.hpp>

#include <sstream>

using namespace hurbex;

namespace {

class FixtureFeedParser final : public INewsFeedParser {
public:
    std::optional<std::vector<NewsFeedEntry>> parse(const std::string& xml) const override {
        if (xml == "invalid") {
            return std::nullopt;
        }
        std::istringstream input(xml);
        std::string title;
        std::string url;
        std::string date;
        std::string imageUrl;
        if (!std::getline(input, title) || !std::getline(input, url) || !std::getline(input, date)) {
            return std::nullopt;
        }
        std::getline(input, imageUrl);
        return std::vector<NewsFeedEntry>{{title, url, date, imageUrl}};
    }
};

std::string fixture(std::string title, std::string url, std::string date, std::string imageUrl = {}) {
    return std::move(title) + "\n" + std::move(url) + "\n" + std::move(date) + "\n" + std::move(imageUrl);
}

} // namespace

TEST_CASE("News: verified feeds cover the requested categories") {
    const auto& feeds = NewsService::feeds();
    CHECK(feeds.size() == 12);
    CHECK(std::ranges::any_of(feeds, [](const NewsFeed& feed) {
        return std::ranges::find(feed.categories, NewsCategory::Gaming) != feed.categories.end();
    }));
    CHECK(std::ranges::any_of(feeds, [](const NewsFeed& feed) {
        return std::ranges::find(feed.categories, NewsCategory::GeekCulture) != feed.categories.end();
    }));
    CHECK(std::ranges::any_of(feeds, [](const NewsFeed& feed) {
        return std::ranges::find(feed.categories, NewsCategory::AnimeManga) != feed.categories.end();
    }));
    CHECK(std::ranges::any_of(feeds, [](const NewsFeed& feed) {
        return std::ranges::find(feed.categories, NewsCategory::Comics) != feed.categories.end();
    }));
    CHECK(std::ranges::any_of(feeds, [](const NewsFeed& feed) {
        return std::ranges::find(feed.categories, NewsCategory::Tech) != feed.categories.end();
    }));
    CHECK(std::ranges::any_of(feeds, [](const NewsFeed& feed) {
        return std::ranges::find(feed.categories, NewsCategory::Hardware) != feed.categories.end();
    }));
    CHECK(std::ranges::any_of(feeds, [](const NewsFeed& feed) {
        return std::ranges::find(feed.categories, NewsCategory::Films) != feed.categories.end();
    }));
    CHECK(std::ranges::any_of(feeds, [](const NewsFeed& feed) {
        return std::ranges::find(feed.categories, NewsCategory::BenchmarksGaming) != feed.categories.end();
    }));
}

TEST_CASE("News: refresh accepts only links on verified HTTPS publisher domains and caches stories") {
    test::FakeNetwork network;
    test::MemoryStorage storage;
    FixtureFeedParser parser;
    NewsService service(network, parser, storage);

    const auto& feeds = NewsService::feeds();
    for (std::size_t i = 0; i < feeds.size(); ++i) {
        const auto& feed = feeds[i];
        network.answers[feed.url] =
            {200, fixture("Story " + std::to_string(i), "https://www." + feed.domain + "/article/" +
                                                              std::to_string(i),
                          "Tue, 03 Jan 2023 12:00:00 +0000", "https://images.example.com/thumb.jpg")};
    }

    NewsRefreshResult result;
    bool called = false;
    service.refresh([&](NewsRefreshResult refreshed) {
        result = std::move(refreshed);
        called = true;
    });

    REQUIRE(called);
    CHECK(result.updated);
    REQUIRE(result.items.size() == feeds.size());
    CHECK(result.items.front().published == "2023-01-03");
    CHECK(result.items.front().language == "en");
    CHECK(result.items.front().imageUrl == "https://images.example.com/thumb.jpg");
    CHECK(network.asked.size() == feeds.size());
    CHECK(network.headersSent.front().front().first == "Accept");
    CHECK(service.cached().size() == feeds.size());
    CHECK(storage.settings.contains(NewsService::cacheKey()));

    CHECK(NewsService::isSafeNewsLink("https://www.gamespot.com/articles/example"));
    CHECK(NewsService::isSafeNewsLink("https://sub.numerama.com/article"));
    CHECK(NewsService::isSafeNewsLink("https://www.tomshardware.com/news/example"));
    CHECK(NewsService::isSafeNewsLink("https://variety.com/2026/film/news/example"));
    CHECK_FALSE(NewsService::isSafeNewsLink("http://www.gamespot.com/article"));
    CHECK_FALSE(NewsService::isSafeNewsLink("https://gamespot.com.evil.example/article", "gamespot.com"));
    CHECK_FALSE(NewsService::isSafeNewsLink("https://gamespot.com@evil.example/article"));
}

TEST_CASE("News: custom feeds and website bookmarks default to empty and persist") {
    test::FakeNetwork network;
    test::MemoryStorage storage;
    FixtureFeedParser parser;
    NewsService service(network, parser, storage);

    const auto feeds = service.customFeeds();
    REQUIRE(feeds.has_value());
    CHECK(feeds->empty());
    const auto bookmarks = service.bookmarks();
    REQUIRE(bookmarks.has_value());
    CHECK(bookmarks->empty());

    CHECK(service.addCustomFeed({"https://custom.example/rss.xml", "Custom", {}, "en", {NewsCategory::Gaming}, true}));
    CHECK_FALSE(service.addCustomFeed({"https://custom.example/rss.xml", "Duplicate", {}, "en",
                                       {NewsCategory::Gaming}, true}));
    const auto savedFeeds = service.customFeeds();
    REQUIRE(savedFeeds.has_value());
    REQUIRE(savedFeeds->size() == 1);
    CHECK(savedFeeds->front().domain == "custom.example");

    CHECK(service.addBookmark({"My site", "https://custom.example/", NewsCategory::Gaming}));
    const auto savedBookmarks = service.bookmarks();
    REQUIRE(savedBookmarks.has_value());
    REQUIRE(savedBookmarks->size() == 1);
    CHECK(savedBookmarks->front().title == "My site");
    CHECK(service.removeBookmark("https://custom.example/"));
    CHECK(service.removeCustomFeed("https://custom.example/rss.xml"));
}

TEST_CASE("News: article actions persist and apply to cached stories") {
    test::FakeNetwork network;
    test::MemoryStorage storage;
    FixtureFeedParser parser;
    NewsService service(network, parser, storage);

    const auto& feed = NewsService::feeds().front();
    const std::string url = "https://www." + feed.domain + "/article/saved";
    network.answers[feed.url] = {200, fixture("A story", url, "2024-01-02")};
    service.refresh([](NewsRefreshResult result) { CHECK(result.updated); });

    CHECK(service.setArticleAction(url, NewsArticleAction::ToggleSaved));
    auto items = service.cached();
    REQUIRE(items.size() == 1);
    CHECK(items.front().saved);
    CHECK(service.setArticleAction(url, NewsArticleAction::MarkRead));
    CHECK(service.cached().front().read);
    CHECK(service.setArticleAction(url, NewsArticleAction::NotInterested));
    items = service.cached();
    CHECK(items.front().dismissed);
    CHECK_FALSE(items.front().saved);
}

TEST_CASE("News: network or parsing failures preserve the offline cache") {
    test::FakeNetwork network;
    test::MemoryStorage storage;
    FixtureFeedParser parser;
    NewsService service(network, parser, storage);

    const auto& first = NewsService::feeds().front();
    network.answers[first.url] = {200, fixture("Cached story", "https://www.gamespot.com/cached", "2024-01-02")};
    service.refresh([](NewsRefreshResult result) { CHECK(result.updated); });
    const auto kept = service.cached();
    REQUIRE(kept.size() == 1);

    network.answers.clear();
    network.answers[first.url] = {200, "invalid"};
    NewsRefreshResult failed;
    service.refresh([&](NewsRefreshResult result) { failed = std::move(result); });
    CHECK_FALSE(failed.updated);
    REQUIRE(failed.items.size() == kept.size());
    CHECK(failed.items.front().url == kept.front().url);
    CHECK(service.cached().front().title == "Cached story");
}

TEST_CASE("News: cached data rejects untrusted links and invalid JSON") {
    test::FakeNetwork network;
    test::MemoryStorage storage;
    FixtureFeedParser parser;
    NewsService service(network, parser, storage);
    storage.settings[NewsService::cacheKey()] =
        R"({"version":1,"items":[{"title":"Unsafe","url":"https://evil.example/x","source":"feed","published":"","language":"en","categories":["gaming"]}]})";
    CHECK(service.cached().empty());
    storage.settings[NewsService::cacheKey()] = "not json";
    CHECK(service.cached().empty());
}
