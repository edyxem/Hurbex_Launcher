#include "hurbex/ui/ActuGeekViewModel.h"

#include "hurbex/ui/SettingValues.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Event.h>

#include <algorithm>
#include <array>
#include <format>
#include <optional>
#include <string>
#include <string_view>

namespace hurbex {
namespace {

struct WidgetDefinition {
    const char* key;
    NewsCategory category;
};

constexpr std::array kWidgetDefinitions = {
    WidgetDefinition{"hardware", NewsCategory::Hardware},
    WidgetDefinition{"gaming", NewsCategory::Gaming},
    WidgetDefinition{"comics", NewsCategory::Comics},
    WidgetDefinition{"anime", NewsCategory::AnimeManga},
    WidgetDefinition{"films", NewsCategory::Films},
    WidgetDefinition{"tech", NewsCategory::Tech},
    WidgetDefinition{"geek", NewsCategory::GeekCulture},
    WidgetDefinition{"benchmarks", NewsCategory::BenchmarksGaming},
};
constexpr std::size_t kMaxWidgetStories = 7;

std::string widgetSettingKey(std::string_view key) {
    return "news.widget." + std::string(key);
}

const char* categoryKey(NewsCategory category) {
    switch (category) {
    case NewsCategory::Gaming: return "gaming";
    case NewsCategory::Hardware: return "hardware";
    case NewsCategory::Comics: return "comics";
    case NewsCategory::AnimeManga: return "anime";
    case NewsCategory::Films: return "films";
    case NewsCategory::Tech: return "tech";
    case NewsCategory::GeekCulture: return "geek";
    case NewsCategory::BenchmarksGaming: return "benchmarks";
    }
    return "";
}

std::optional<NewsCategory> categoryFromKey(std::string_view key) {
    for (const auto& widget : kWidgetDefinitions) {
        if (key == widget.key) {
            return widget.category;
        }
    }
    if (key == "geek") {
        return NewsCategory::GeekCulture;
    }
    return std::nullopt;
}

Rml::String imageDecorator(const std::string& path) {
    if (path.empty()) {
        return {};
    }
    std::string normalized = path;
    std::replace(normalized.begin(), normalized.end(), '\\', '/');
    return std::format("image(\"{}\" cover)", normalized);
}

} // namespace

ActuGeekViewModel::ActuGeekViewModel(IStorage& storage, NewsService& newsService, const Translator& translator)
    : storage_(storage), newsService_(newsService), translator_(translator) {
    widgets_.reserve(kWidgetDefinitions.size());
    for (const auto& definition : kWidgetDefinitions) {
        widgets_.push_back({definition.key, translator_.tr("news.category." + std::string(definition.key)), true, {}});
    }
    categories_ = {{"gaming", translator_.tr("news.category.gaming")},
                   {"hardware", translator_.tr("news.category.hardware")},
                   {"comics", translator_.tr("news.category.comics")},
                   {"anime", translator_.tr("news.category.anime")},
                   {"films", translator_.tr("news.category.films")},
                   {"tech", translator_.tr("news.category.tech")},
                   {"geek", translator_.tr("news.category.geek")},
                   {"benchmarks", translator_.tr("news.category.benchmarks")}};
    for (const auto& link : NewsService::youtubeRecommendations()) {
        recommendations_.push_back(
            {link.title, link.url, translator_.tr("news.category.benchmarks"), true});
    }
}

bool ActuGeekViewModel::bind(Rml::Context& context) {
    Rml::DataModelConstructor ctor = context.CreateDataModel("actu_geek");
    if (!ctor) {
        return false;
    }
    if (auto story = ctor.RegisterStruct<ActuGeekStoryVM>()) {
        story.RegisterMember("title", &ActuGeekStoryVM::title);
        story.RegisterMember("source", &ActuGeekStoryVM::source);
        story.RegisterMember("date", &ActuGeekStoryVM::date);
        story.RegisterMember("language", &ActuGeekStoryVM::language);
        story.RegisterMember("url", &ActuGeekStoryVM::url);
        story.RegisterMember("image", &ActuGeekStoryVM::image);
        story.RegisterMember("saved", &ActuGeekStoryVM::saved);
        story.RegisterMember("read", &ActuGeekStoryVM::read);
    }
    ctor.RegisterArray<std::vector<ActuGeekStoryVM>>();
    if (auto widget = ctor.RegisterStruct<ActuGeekWidgetVM>()) {
        widget.RegisterMember("key", &ActuGeekWidgetVM::key);
        widget.RegisterMember("label", &ActuGeekWidgetVM::label);
        widget.RegisterMember("enabled", &ActuGeekWidgetVM::enabled);
        widget.RegisterMember("stories", &ActuGeekWidgetVM::stories);
    }
    ctor.RegisterArray<std::vector<ActuGeekWidgetVM>>();
    if (auto category = ctor.RegisterStruct<ActuGeekCategoryVM>()) {
        category.RegisterMember("key", &ActuGeekCategoryVM::key);
        category.RegisterMember("label", &ActuGeekCategoryVM::label);
    }
    ctor.RegisterArray<std::vector<ActuGeekCategoryVM>>();
    if (auto feed = ctor.RegisterStruct<ActuGeekFeedVM>()) {
        feed.RegisterMember("name", &ActuGeekFeedVM::name);
        feed.RegisterMember("url", &ActuGeekFeedVM::url);
        feed.RegisterMember("category", &ActuGeekFeedVM::category);
    }
    ctor.RegisterArray<std::vector<ActuGeekFeedVM>>();
    if (auto link = ctor.RegisterStruct<ActuGeekLinkVM>()) {
        link.RegisterMember("title", &ActuGeekLinkVM::title);
        link.RegisterMember("url", &ActuGeekLinkVM::url);
        link.RegisterMember("category", &ActuGeekLinkVM::category);
        link.RegisterMember("recommended", &ActuGeekLinkVM::recommended);
    }
    ctor.RegisterArray<std::vector<ActuGeekLinkVM>>();
    ctor.Bind("widgets", &widgets_);
    ctor.Bind("categories", &categories_);
    ctor.Bind("custom_feeds", &customFeeds_);
    ctor.Bind("bookmarks", &bookmarks_);
    ctor.Bind("recommendations", &recommendations_);
    ctor.Bind("enabled_count", &enabledCount_);
    ctor.Bind("loading", &loading_);
    ctor.Bind("saved_only", &savedOnly_);
    ctor.Bind("refresh_available", &refreshAvailable_);
    ctor.Bind("status", &status_);
    ctor.Bind("feed_name", &feedName_);
    ctor.Bind("feed_url", &feedUrl_);
    ctor.Bind("bookmark_name", &bookmarkName_);
    ctor.Bind("bookmark_url", &bookmarkUrl_);
    ctor.Bind("selected_category", &selectedCategory_);
    ctor.Bind("catalog_writable", &catalogWritable_);
    ctor.BindEventCallback("toggle_widget", &ActuGeekViewModel::onToggleWidget, this);
    ctor.BindEventCallback("refresh", &ActuGeekViewModel::onRefresh, this);
    ctor.BindEventCallback("save_story", &ActuGeekViewModel::onSaveStory, this);
    ctor.BindEventCallback("dismiss_story", &ActuGeekViewModel::onDismissStory, this);
    ctor.BindEventCallback("read_story", &ActuGeekViewModel::onReadStory, this);
    ctor.BindEventCallback("select_category", &ActuGeekViewModel::onSelectCategory, this);
    ctor.BindEventCallback("toggle_saved_only", &ActuGeekViewModel::onToggleSavedOnly, this);
    ctor.BindEventCallback("feed_name_changed", &ActuGeekViewModel::onFeedNameChanged, this);
    ctor.BindEventCallback("feed_url_changed", &ActuGeekViewModel::onFeedUrlChanged, this);
    ctor.BindEventCallback("bookmark_name_changed", &ActuGeekViewModel::onBookmarkNameChanged, this);
    ctor.BindEventCallback("bookmark_url_changed", &ActuGeekViewModel::onBookmarkUrlChanged, this);
    ctor.BindEventCallback("add_feed", &ActuGeekViewModel::onAddFeed, this);
    ctor.BindEventCallback("remove_feed", &ActuGeekViewModel::onRemoveFeed, this);
    ctor.BindEventCallback("add_bookmark", &ActuGeekViewModel::onAddBookmark, this);
    ctor.BindEventCallback("remove_bookmark", &ActuGeekViewModel::onRemoveBookmark, this);
    ctor.BindEventCallback("open_bookmark", &ActuGeekViewModel::onOpenBookmark, this);
    model_ = ctor.GetModelHandle();

    for (auto& widget : widgets_) {
        widget.enabled = settings::readSwitch(storage_.setting(widgetSettingKey(widget.key)), true);
    }
    rebuildCatalog();
    rebuildWidgets();
    model_.DirtyAllVariables();
    return true;
}

void ActuGeekViewModel::setNewsActions(std::function<void()> load, std::function<void()> refresh,
                                      std::function<bool(const std::string&)> openLink) {
    loadNews_ = std::move(load);
    refreshNews_ = std::move(refresh);
    openNewsLink_ = std::move(openLink);
    refreshAvailable_ = static_cast<bool>(refreshNews_);
    if (model_) {
        model_.DirtyVariable("refresh_available");
    }
}

void ActuGeekViewModel::onScreenOpened() {
    rebuildCatalog();
    if (!loadedOnce_) {
        loadedOnce_ = true;
        if (loadNews_) {
            setLoading(true);
            loadNews_();
        } else {
            status_ = translator_.tr("news.demo");
            model_.DirtyVariable("status");
        }
    }
    if (refreshNews_) {
        setLoading(true);
        refreshNews_();
    }
}

void ActuGeekViewModel::setNewsItems(std::vector<NewsItem> items, bool loading, bool failed) {
    newsData_ = std::move(items);
    loading_ = loading;
    loadedOnce_ = true;
    status_ = failed ? translator_.tr("news.refresh_failed")
                     : (newsData_.empty() && !loading ? translator_.tr("news.empty") : Rml::String());
    rebuildWidgets();
    if (model_) {
        model_.DirtyAllVariables();
    }
}

void ActuGeekViewModel::setNewsImage(const std::string& url, const std::string& path) {
    const auto item = std::ranges::find(newsData_, url, &NewsItem::url);
    if (item == newsData_.end()) {
        return;
    }
    item->imagePath = path;
    rebuildWidgets();
    if (model_) {
        model_.DirtyVariable("widgets");
    }
}

void ActuGeekViewModel::onToggleWidget(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    if (args.empty()) {
        return;
    }
    const Rml::String key = args[0].Get<Rml::String>();
    const auto widget = std::ranges::find(widgets_, key, &ActuGeekWidgetVM::key);
    if (widget == widgets_.end()) {
        return;
    }
    widget->enabled = !widget->enabled;
    storage_.setSetting(widgetSettingKey(widget->key), settings::writeSwitch(widget->enabled));
    rebuildWidgets();
    model_.DirtyAllVariables();
}

void ActuGeekViewModel::onRefresh(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    if (loading_) {
        return;
    }
    if (refreshNews_) {
        setLoading(true);
        refreshNews_();
    }
}

void ActuGeekViewModel::onSaveStory(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args) {
    event.StopPropagation();
    if (args.empty()) {
        return;
    }
    const std::string url = args[0].Get<Rml::String>();
    if (!newsService_.setArticleAction(url, NewsArticleAction::ToggleSaved)) {
        setStatus("news.action_failed");
        return;
    }
    if (const auto item = std::ranges::find(newsData_, url, &NewsItem::url); item != newsData_.end()) {
        item->saved = !item->saved;
        if (item->saved) {
            item->dismissed = false;
        }
    }
    rebuildWidgets();
    model_.DirtyAllVariables();
}

void ActuGeekViewModel::onDismissStory(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args) {
    event.StopPropagation();
    if (args.empty()) {
        return;
    }
    const std::string url = args[0].Get<Rml::String>();
    if (!newsService_.setArticleAction(url, NewsArticleAction::NotInterested)) {
        setStatus("news.action_failed");
        return;
    }
    if (const auto item = std::ranges::find(newsData_, url, &NewsItem::url); item != newsData_.end()) {
        item->dismissed = true;
        item->saved = false;
    }
    rebuildWidgets();
    model_.DirtyAllVariables();
}

void ActuGeekViewModel::onReadStory(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args) {
    event.StopPropagation();
    if (args.empty()) {
        return;
    }
    const std::string url = args[0].Get<Rml::String>();
    if (!newsService_.setArticleAction(url, NewsArticleAction::MarkRead)) {
        setStatus("news.action_failed");
        return;
    }
    if (const auto item = std::ranges::find(newsData_, url, &NewsItem::url); item != newsData_.end()) {
        item->read = true;
    }
    rebuildWidgets();
    model_.DirtyVariable("widgets");
    if (!openNewsLink_ || !openNewsLink_(url)) {
        setStatus("news.open_failed");
    }
}

void ActuGeekViewModel::onSelectCategory(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    if (args.empty()) {
        return;
    }
    const Rml::String key = args[0].Get<Rml::String>();
    if (!categoryFromKey(key)) {
        return;
    }
    selectedCategory_ = key;
    model_.DirtyVariable("selected_category");
}

void ActuGeekViewModel::onToggleSavedOnly(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    savedOnly_ = !savedOnly_;
    rebuildWidgets();
    model_.DirtyAllVariables();
}

void ActuGeekViewModel::onFeedNameChanged(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    feedName_ = args.empty() ? Rml::String() : args[0].Get<Rml::String>();
}

void ActuGeekViewModel::onFeedUrlChanged(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    feedUrl_ = args.empty() ? Rml::String() : args[0].Get<Rml::String>();
}

void ActuGeekViewModel::onBookmarkNameChanged(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    bookmarkName_ = args.empty() ? Rml::String() : args[0].Get<Rml::String>();
}

void ActuGeekViewModel::onBookmarkUrlChanged(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    bookmarkUrl_ = args.empty() ? Rml::String() : args[0].Get<Rml::String>();
}

void ActuGeekViewModel::onAddFeed(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    const auto category = categoryFromKey(selectedCategory_);
    if (!category || feedName_.empty() || !NewsService::isSafeNewsLink(feedUrl_)) {
        setStatus("news.feed_invalid");
        return;
    }
    const std::string language = translator_.tr("app.locale") == "fr" ? "fr" : "en";
    if (!newsService_.addCustomFeed({feedUrl_, feedName_, {}, language, {*category}, true})) {
        setStatus("news.feed_invalid");
        return;
    }
    feedName_.clear();
    feedUrl_.clear();
    rebuildCatalog();
    if (model_) {
        model_.DirtyVariable("feed_name");
        model_.DirtyVariable("feed_url");
        model_.DirtyVariable("custom_feeds");
    }
    if (refreshNews_) {
        setLoading(true);
        refreshNews_();
    }
    setStatus("news.feed_added");
}

void ActuGeekViewModel::onRemoveFeed(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args) {
    event.StopPropagation();
    if (args.empty() || !newsService_.removeCustomFeed(args[0].Get<Rml::String>())) {
        setStatus("news.catalog_save_failed");
        return;
    }
    rebuildCatalog();
    model_.DirtyVariable("custom_feeds");
    setStatus("news.feed_removed");
}

void ActuGeekViewModel::onAddBookmark(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    const auto category = categoryFromKey(selectedCategory_);
    if (!category || bookmarkName_.empty() || !NewsService::isSafeNewsLink(bookmarkUrl_)) {
        setStatus("news.bookmark_invalid");
        return;
    }
    if (!newsService_.addBookmark({bookmarkName_, bookmarkUrl_, *category})) {
        setStatus("news.bookmark_invalid");
        return;
    }
    bookmarkName_.clear();
    bookmarkUrl_.clear();
    rebuildCatalog();
    model_.DirtyVariable("bookmark_name");
    model_.DirtyVariable("bookmark_url");
    model_.DirtyVariable("bookmarks");
    setStatus("news.bookmark_added");
}

void ActuGeekViewModel::onRemoveBookmark(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args) {
    event.StopPropagation();
    if (args.empty() || !newsService_.removeBookmark(args[0].Get<Rml::String>())) {
        setStatus("news.catalog_save_failed");
        return;
    }
    rebuildCatalog();
    model_.DirtyVariable("bookmarks");
    setStatus("news.bookmark_removed");
}

void ActuGeekViewModel::onOpenBookmark(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args) {
    event.StopPropagation();
    if (args.empty() || !openNewsLink_ || !openNewsLink_(args[0].Get<Rml::String>())) {
        setStatus("news.open_failed");
    }
}

void ActuGeekViewModel::setLoading(bool loading) {
    loading_ = loading;
    if (loading) {
        status_.clear();
    }
    if (model_) {
        model_.DirtyVariable("loading");
        model_.DirtyVariable("status");
    }
}

void ActuGeekViewModel::rebuildWidgets() {
    enabledCount_ = 0;
    for (auto& widget : widgets_) {
        widget.stories.clear();
        if (!widget.enabled) {
            continue;
        }
        ++enabledCount_;
        const auto definition = std::ranges::find(kWidgetDefinitions, std::string_view(widget.key),
                                                   [](const WidgetDefinition& item) { return item.key; });
        if (definition == kWidgetDefinitions.end()) {
            continue;
        }
        for (const auto& item : newsData_) {
            if (item.dismissed || (savedOnly_ && !item.saved) ||
                std::ranges::find(item.categories, definition->category) == item.categories.end()) {
                continue;
            }
            widget.stories.push_back({item.title, item.source, item.published,
                                      item.language == "fr" ? "FR" : "EN", item.url,
                                      imageDecorator(item.imagePath), item.saved, item.read});
            if (widget.stories.size() == kMaxWidgetStories) {
                break;
            }
        }
    }
}

void ActuGeekViewModel::rebuildCatalog() {
    const auto feeds = newsService_.customFeeds();
    const auto links = newsService_.bookmarks();
    if (!feeds || !links) {
        catalogWritable_ = false;
        setStatus("news.catalog_load_failed");
        return;
    }
    customFeeds_.clear();
    for (const auto& feed : *feeds) {
        customFeeds_.push_back({feed.source, feed.url,
                                translator_.tr("news.category." + std::string(categoryKey(feed.categories.front())))});
    }
    bookmarks_.clear();
    for (const auto& link : *links) {
        bookmarks_.push_back({link.title, link.url,
                              translator_.tr("news.category." + std::string(categoryKey(link.category))), false});
    }
    catalogWritable_ = true;
    if (model_) {
        model_.DirtyVariable("custom_feeds");
        model_.DirtyVariable("bookmarks");
        model_.DirtyVariable("catalog_writable");
    }
}

void ActuGeekViewModel::setStatus(std::string key) {
    status_ = translator_.tr(std::move(key));
    if (model_) {
        model_.DirtyVariable("status");
        model_.DirtyVariable("catalog_writable");
    }
}

} // namespace hurbex
