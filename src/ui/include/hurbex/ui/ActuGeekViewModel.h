#pragma once

#include "hurbex/core/News.h"
#include "hurbex/core/ports/IStorage.h"
#include "hurbex/news/NewsService.h"
#include "hurbex/ui/Translator.h"

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include <functional>
#include <vector>

namespace Rml {
class Context;
}

namespace hurbex {

struct ActuGeekStoryVM {
    Rml::String title;
    Rml::String source;
    Rml::String date;
    Rml::String language;
    Rml::String url;
    Rml::String image;
    bool saved = false;
    bool read = false;
};

struct ActuGeekWidgetVM {
    Rml::String key;
    Rml::String label;
    bool enabled = true;
    std::vector<ActuGeekStoryVM> stories;
};

struct ActuGeekCategoryVM {
    Rml::String key;
    Rml::String label;
};

struct ActuGeekFeedVM {
    Rml::String name;
    Rml::String url;
    Rml::String category;
};

struct ActuGeekLinkVM {
    Rml::String title;
    Rml::String url;
    Rml::String category;
    bool recommended = false;
};

class ActuGeekViewModel {
public:
    ActuGeekViewModel(IStorage& storage, NewsService& newsService, const Translator& translator);

    bool bind(Rml::Context& context);
    void setNewsActions(std::function<void()> load, std::function<void()> refresh,
                        std::function<bool(const std::string&)> openLink);
    void onScreenOpened();
    void setNewsItems(std::vector<NewsItem> items, bool loading, bool failed);
    void setNewsImage(const std::string& url, const std::string& path);

private:
    void onToggleWidget(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onRefresh(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onOpenStory(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onSaveStory(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onDismissStory(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onReadStory(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onSelectCategory(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onToggleSavedOnly(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onFeedNameChanged(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onFeedUrlChanged(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onBookmarkNameChanged(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onBookmarkUrlChanged(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onAddFeed(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onRemoveFeed(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onAddBookmark(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onRemoveBookmark(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onOpenBookmark(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void setLoading(bool loading);
    void rebuildWidgets();
    void rebuildCatalog();
    void setStatus(std::string key);

    IStorage& storage_;
    NewsService& newsService_;
    const Translator& translator_;
    Rml::DataModelHandle model_;
    std::vector<ActuGeekWidgetVM> widgets_;
    std::vector<ActuGeekCategoryVM> categories_;
    std::vector<ActuGeekFeedVM> customFeeds_;
    std::vector<ActuGeekLinkVM> bookmarks_;
    std::vector<ActuGeekLinkVM> recommendations_;
    std::vector<NewsItem> newsData_;
    std::function<void()> loadNews_;
    std::function<void()> refreshNews_;
    std::function<bool(const std::string&)> openNewsLink_;
    Rml::String status_;
    Rml::String feedName_;
    Rml::String feedUrl_;
    Rml::String bookmarkName_;
    Rml::String bookmarkUrl_;
    Rml::String selectedCategory_ = "gaming";
    int enabledCount_ = 0;
    bool savedOnly_ = false;
    bool catalogWritable_ = true;
    bool loading_ = false;
    bool refreshAvailable_ = false;
    bool loadedOnce_ = false;
};

} // namespace hurbex
