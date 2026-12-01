#include "hurbex/ui/VisualsViewModel.h"

#include "hurbex/core/Utf8Path.h"
#include "hurbex/ui/GameColor.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Input.h>

#include <algorithm>
#include <format>
#include <memory>

namespace hurbex {
namespace {

Rml::String argText(const Rml::VariantList& args, std::size_t i = 0) {
    return args.size() > i ? args[i].Get<Rml::String>() : Rml::String();
}

// A picture file as an RCSS decorator, the way the cards draw covers ("/" in the path).
std::string decorator(std::string file) {
    std::ranges::replace(file, '\\', '/');
    return std::format("image(\"{}\" cover)", file);
}

const char* viewName(GalleryView view) {
    switch (view) {
    case GalleryView::Loading: return "loading";
    case GalleryView::Pictures: return "pictures";
    case GalleryView::Empty: return "empty";
    case GalleryView::Offline: return "offline";
    case GalleryView::Failed: return "failed";
    }
    return "loading";
}

} // namespace

VisualsViewModel::VisualsViewModel(LibraryService& library, GalleryService& gallery, const Translator& tr,
                                   VisualsActions actions)
    : library_(library), gallery_(gallery), tr_(tr), actions_(std::move(actions)) {}

bool VisualsViewModel::bind(Rml::Context& context) {
    Rml::DataModelConstructor ctor = context.CreateDataModel("visuals");
    if (!ctor) {
        return false;
    }
    if (auto t = ctor.RegisterStruct<VisualTileVM>()) {
        t.RegisterMember("art", &VisualTileVM::art);
        t.RegisterMember("broken", &VisualTileVM::broken);
        t.RegisterMember("pending", &VisualTileVM::pending);
        t.RegisterMember("chosen", &VisualTileVM::chosen);
    }
    ctor.RegisterArray<std::vector<VisualTileVM>>();
    ctor.Bind("name", &name_);
    ctor.Bind("found_name", &foundName_);
    ctor.Bind("name_chosen", &nameChosen_);
    ctor.Bind("cover", &cover_);
    ctor.Bind("banner", &banner_);
    ctor.Bind("cover_chosen", &coverChosen_);
    ctor.Bind("banner_chosen", &bannerChosen_);
    ctor.Bind("status", &status_);
    ctor.Bind("covers", &covers_.rows);
    ctor.Bind("covers_view", &covers_.view);
    ctor.Bind("covers_more", &covers_.more);
    ctor.Bind("covers_more_failed", &covers_.moreFailed);
    ctor.Bind("banners", &banners_.rows);
    ctor.Bind("banners_view", &banners_.view);
    ctor.Bind("banners_more", &banners_.more);
    ctor.Bind("banners_more_failed", &banners_.moreFailed);
    ctor.BindEventCallback("close", &VisualsViewModel::onClose, this);
    ctor.BindEventCallback("key", &VisualsViewModel::onKey, this);
    ctor.BindEventCallback("name_changed", &VisualsViewModel::onName, this);
    ctor.BindEventCallback("name_reset", &VisualsViewModel::onNameReset, this);
    ctor.BindEventCallback("pick", &VisualsViewModel::onPick, this);
    ctor.BindEventCallback("reset", &VisualsViewModel::onReset, this);
    ctor.BindEventCallback("choose", &VisualsViewModel::onChoose, this);
    ctor.BindEventCallback("more", &VisualsViewModel::onMore, this);
    model_ = ctor.GetModelHandle();
    return true;
}

std::optional<VisualKind> VisualsViewModel::kindOf(const Rml::VariantList& args) {
    const auto text = argText(args);
    if (text == "cover") {
        return VisualKind::Cover;
    }
    if (text == "banner") {
        return VisualKind::Banner;
    }
    return std::nullopt;
}

void VisualsViewModel::open(const GameId& id) {
    if (!library_.find(id)) {
        return;
    }
    if (open_) {
        close(); // another game: the first window's pictures go first
    }
    open_ = true;
    game_ = id;
    status_.clear();
    gallery_.stopThumbnails(); // small pictures of an earlier window, still downloading
    covers_.rules.reset();
    banners_.rules.reset();
    showCurrent();
    showList(VisualKind::Cover);
    showList(VisualKind::Banner);
    if (setVisible_) {
        setVisible_(true);
    }
    askPage(VisualKind::Cover); // the banners are asked once the first covers have arrived
}

void VisualsViewModel::close() {
    if (!open_) {
        return;
    }
    open_ = false;
    gallery_.stopThumbnails();
    covers_.rules.reset(); // every answer still on its way is now ignored
    banners_.rules.reset();
    showList(VisualKind::Cover);
    showList(VisualKind::Banner);
    if (setVisible_) {
        setVisible_(false);
    }
    releaseImages();
    // A picture the player clicked keeps downloading and still applies (GalleryService::choose).
    if (actions_.background) {
        actions_.background([&gallery = gallery_] { gallery.clearThumbnails(); }, [] {});
    }
}

void VisualsViewModel::releaseImages() {
    for (const auto& file : loadedImages_) {
        Rml::ReleaseTexture(file); // a no-op when the screen never loaded it
    }
    loadedImages_.clear();
}

void VisualsViewModel::showCurrent() {
    const auto game = library_.find(game_);
    name_ = game ? game->name : Rml::String();
    nameChosen_ = game && game->nameChosen;
    foundName_ = library_.foundName(game_);
    const std::string cover = actions_.cover ? actions_.cover(game_) : std::string();
    const std::string banner = actions_.banner ? actions_.banner(game_) : std::string();
    cover_ = cardDecorator(game_, cover); // the colour gradient when there is no cover
    banner_ = banner.empty() ? Rml::String() : decorator(banner);
    coverChosen_ = actions_.hasChosen && actions_.hasChosen(game_, VisualKind::Cover);
    bannerChosen_ = actions_.hasChosen && actions_.hasChosen(game_, VisualKind::Banner);
    if (model_) {
        model_.DirtyAllVariables();
    }
}

void VisualsViewModel::setStatus(const std::string& key) {
    status_ = key.empty() ? Rml::String() : tr_.tr(key);
    if (model_) {
        model_.DirtyVariable("status");
    }
}

void VisualsViewModel::showList(VisualKind kind) {
    List& l = list(kind);
    l.rows.clear();
    const auto& tiles = l.rules.tiles();
    for (std::size_t i = 0; i < tiles.size(); ++i) {
        VisualTileVM row;
        row.art = tiles[i].file.empty() ? Rml::String() : decorator(tiles[i].file);
        row.broken = tiles[i].broken;
        row.pending = l.rules.pending() == i;
        row.chosen = l.rules.chosen() == i;
        l.rows.push_back(std::move(row));
    }
    l.view = viewName(l.rules.view());
    l.more = l.rules.canLoadMore() && l.rules.view() == GalleryView::Pictures;
    l.moreFailed = l.rules.moreFailed();
    if (model_) {
        const std::string prefix = kind == VisualKind::Cover ? "covers" : "banners";
        model_.DirtyVariable(prefix);
        model_.DirtyVariable(prefix + "_view");
        model_.DirtyVariable(prefix + "_more");
        model_.DirtyVariable(prefix + "_more_failed");
    }
}

void VisualsViewModel::askPage(VisualKind kind) {
    List& l = list(kind);
    const auto ask = l.rules.nextPage();
    if (!ask) {
        return;
    }
    showList(kind);
    const auto game = library_.find(game_);
    if (!game) {
        return;
    }
    // SteamGridDB is searched with the name the store or the folder gives, not the player's own.
    std::string search = library_.foundName(game_);
    if (search.empty()) {
        search = game->name;
    }
    // The answer comes on the network thread: only a copy of `post` goes there, the window is
    // touched back on the UI thread (it may be closed by then: the token says so).
    auto post = actions_.post;
    const std::uint64_t token = ask->token;
    gallery_.page(*game, search, kind, ask->page, [this, post, kind, token](GalleryStatus status, GalleryPage page) {
        if (post) {
            post([this, kind, token, status, page = std::move(page)]() mutable {
                pageArrived(kind, token, status, std::move(page));
            });
        }
    });
}

void VisualsViewModel::pageArrived(VisualKind kind, std::uint64_t token, GalleryStatus status, GalleryPage page) {
    List& l = list(kind);
    std::vector<std::pair<std::string, std::string>> pictures;
    for (const auto& p : page.pictures) {
        pictures.emplace_back(p.thumbUrl, p.url);
    }
    const PageResult result = status == GalleryStatus::Ok        ? PageResult::Ok
                              : status == GalleryStatus::Offline ? PageResult::Offline
                                                                 : PageResult::Failed;
    if (!l.rules.pageArrived(token, result, pictures, page.hasMore)) {
        return; // a closed window, or another game
    }
    showList(kind);
    if (kind == VisualKind::Cover && banners_.rules.tiles().empty() && !banners_.rules.loading() &&
        banners_.rules.view() == GalleryView::Loading) {
        askPage(VisualKind::Banner); // now the banners
    }
    if (result != PageResult::Ok || page.pictures.empty()) {
        return;
    }
    // Their small pictures, one after the other, each shown as soon as it is there.
    const std::size_t first = l.rules.firstIndex();
    const std::uint64_t session = l.rules.session();
    auto post = actions_.post;
    gallery_.thumbnails(std::move(page.pictures), kind,
                        [this, post, kind, first, session](std::size_t i, std::optional<std::filesystem::path> file) {
                            if (!post) {
                                return;
                            }
                            post([this, kind, first, session, i, file = std::move(file)] {
                                const std::string utf8 = file ? pathToUtf8(*file) : std::string();
                                if (list(kind).rules.thumbnailArrived(session, first + i, utf8)) {
                                    if (!utf8.empty()) {
                                        loadedImages_.push_back(utf8);
                                    }
                                    showList(kind);
                                }
                            });
                        });
}

void VisualsViewModel::onClose(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { close(); }

void VisualsViewModel::onKey(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args) {
    if (!args.empty() && args[0].Get<int>(0) == Rml::Input::KI_ESCAPE) {
        close();
        event.StopPropagation();
    }
}

void VisualsViewModel::onName(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    if (!open_) {
        return;
    }
    library_.setDisplayName(game_, argText(args));
    showCurrent();
    if (actions_.changed) {
        actions_.changed(game_);
    }
}

void VisualsViewModel::onNameReset(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    if (!open_) {
        return;
    }
    library_.setDisplayName(game_, "");
    showCurrent();
    if (actions_.changed) {
        actions_.changed(game_);
    }
}

void VisualsViewModel::onPick(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const auto kind = kindOf(args);
    if (!open_ || !kind || !actions_.pickPicture || !actions_.importPicture || !actions_.background) {
        return;
    }
    const GameId id = game_;
    actions_.pickPicture([this, id, kind = *kind](std::optional<std::filesystem::path> picture) {
        if (!picture) {
            return; // cancelled
        }
        setStatus("visuals.working");
        auto ok = std::make_shared<bool>(false);
        actions_.background([this, id, kind, picture = *picture, ok] { *ok = actions_.importPicture(id, kind, picture); },
                            [this, id, ok] {
                                if (actions_.changed) {
                                    actions_.changed(id);
                                }
                                if (open_ && id == game_) {
                                    showCurrent();
                                    setStatus(*ok ? std::string() : "visuals.unreadable");
                                }
                            });
    });
}

void VisualsViewModel::onReset(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const auto kind = kindOf(args);
    if (!open_ || !kind || !actions_.reset) {
        return;
    }
    actions_.reset(game_, *kind);
    list(*kind).rules.forgetChosen();
    showCurrent();
    showList(*kind);
    if (actions_.changed) {
        actions_.changed(game_);
    }
}

void VisualsViewModel::onChoose(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const auto kind = kindOf(args);
    if (!open_ || !kind || args.size() < 2) {
        return;
    }
    const int index = args[1].Get<int>(-1);
    List& l = list(*kind);
    if (index < 0 || static_cast<std::size_t>(index) >= l.rules.tiles().size()) {
        return;
    }
    const auto i = static_cast<std::size_t>(index);
    const auto url = l.rules.choose(i);
    if (!url) {
        return;
    }
    setStatus("visuals.working");
    showList(*kind);
    const GalleryPicture picture{l.rules.tiles()[i].thumbUrl, *url, 0, 0};
    const GameId id = game_;
    const std::uint64_t session = l.rules.session();
    auto post = actions_.post;
    gallery_.choose(id, *kind, picture, [this, post, id, kind = *kind, session, i](bool ok) {
        if (!post) {
            return;
        }
        post([this, id, kind, session, i, ok] {
            if (ok && actions_.changed) {
                actions_.changed(id); // even when the window was closed meanwhile
            }
            if (!open_ || id != game_) {
                return;
            }
            List& l = list(kind);
            const bool stillLast = l.rules.pending() == i && session == l.rules.session();
            l.rules.choiceDone(session, i, ok);
            showList(kind);
            showCurrent();
            if (stillLast) {
                setStatus(ok ? std::string() : "visuals.download_failed");
            }
        });
    });
}

void VisualsViewModel::onMore(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    if (const auto kind = kindOf(args); open_ && kind) {
        askPage(*kind);
    }
}

} // namespace hurbex
