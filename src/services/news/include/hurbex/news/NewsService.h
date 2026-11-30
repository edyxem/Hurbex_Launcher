#pragma once

#include "hurbex/core/News.h"
#include "hurbex/core/ports/INetwork.h"
#include "hurbex/core/ports/INewsFeedParser.h"
#include "hurbex/core/ports/IStorage.h"

#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace hurbex {

struct NewsFeed {
    std::string url;
    std::string source;
    std::string domain;
    std::string language;
    std::vector<NewsCategory> categories;
    bool userAdded = false;
};

struct NewsRefreshResult {
    std::vector<NewsItem> items;
    bool updated = false;
};

class NewsService {
public:
    using RefreshCallback = std::function<void(NewsRefreshResult)>;

    NewsService(INetwork& network, INewsFeedParser& parser, IStorage& storage);

    [[nodiscard]] std::vector<NewsItem> cached();
    void refresh(RefreshCallback done);
    [[nodiscard]] std::optional<std::vector<NewsFeed>> customFeeds() const;
    [[nodiscard]] bool addCustomFeed(NewsFeed feed);
    [[nodiscard]] bool removeCustomFeed(const std::string& url);
    [[nodiscard]] std::optional<std::vector<NewsBookmark>> bookmarks() const;
    [[nodiscard]] bool addBookmark(NewsBookmark bookmark);
    [[nodiscard]] bool removeBookmark(const std::string& url);
    [[nodiscard]] bool setArticleAction(const std::string& url, NewsArticleAction action);

    [[nodiscard]] static const std::vector<NewsFeed>& feeds();
    [[nodiscard]] static const std::vector<NewsBookmark>& youtubeRecommendations();
    [[nodiscard]] static bool isSafeNewsLink(const std::string& url);
    [[nodiscard]] static bool isSafeNewsLink(const std::string& url, const std::string& sourceDomain);
    [[nodiscard]] static std::string cacheKey() { return "news.cache.v1"; }
    [[nodiscard]] static std::string customFeedsKey() { return "news.feeds.custom.v1"; }
    [[nodiscard]] static std::string bookmarksKey() { return "news.bookmarks.v1"; }
    [[nodiscard]] static std::string articleActionsKey() { return "news.actions.v1"; }

private:
    struct Batch;
    void fetchNext(const std::shared_ptr<Batch>& batch, std::size_t index);
    void finish(const std::shared_ptr<Batch>& batch);
    [[nodiscard]] std::vector<NewsFeed> configuredFeeds() const;
    [[nodiscard]] std::vector<NewsItem> applyArticleActions(std::vector<NewsItem> items) const;

    INetwork& network_;
    INewsFeedParser& parser_;
    IStorage& storage_;
    std::mutex mutex_;
    bool refreshing_ = false;
    std::vector<RefreshCallback> waiting_;
};

} // namespace hurbex
