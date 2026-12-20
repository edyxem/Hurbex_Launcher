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
std::string decorator(const std::string& file) { return pictureDecorator(file); }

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
    if (auto l = ctor.RegisterStruct<VisualLookVM>()) {
        l.RegisterMember("cover", &VisualLookVM::cover);
        l.RegisterMember("backdrop", &VisualLookVM::backdrop);
    }
    ctor.RegisterArray<std::vector<VisualLookVM>>();
    ctor.Bind("looks", &looks_);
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
    ctor.Bind("backdrop", &backdrop_);
    ctor.Bind("backdrop_source", &backdropSource_);
    ctor.Bind("backdrops", &backdrops_.rows);
    ctor.Bind("backdrops_view", &backdrops_.view);
    ctor.Bind("backdrops_more", &backdrops_.more);
    ctor.Bind("backdrops_more_failed", &backdrops_.moreFailed);
    ctor.BindEventCallback("close", &VisualsViewModel::onClose, this);
    ctor.BindEventCallback("key", &VisualsViewModel::onKey, this);
    ctor.BindEventCallback("name_changed", &VisualsViewModel::onName, this);
    ctor.BindEventCallback("name_reset", &VisualsViewModel::onNameReset, this);
    ctor.BindEventCallback("pick", &VisualsViewModel::onPick, this);
    ctor.BindEventCallback("reset", &VisualsViewModel::onReset, this);
    ctor.BindEventCallback("choose", &VisualsViewModel::onChoose, this);
    ctor.BindEventCallback("more", &VisualsViewModel::onMore, this);
    ctor.BindEventCallback("apply_look", &VisualsViewModel::onApplyLook, this);
    ctor.BindEventCallback("forget_look", &VisualsViewModel::onForgetLook, this);
    ctor.BindEventCallback("set_backdrop", &VisualsViewModel::onBackdrop, this);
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
    if (text == "backdrop") {
        return VisualKind::Backdrop;
    }
    return std::nullopt;
}

const char* VisualsViewModel::listName(VisualKind kind) {
    switch (kind) {
    case VisualKind::Cover: return "covers";
    case VisualKind::Banner: return "banners";
    case VisualKind::Backdrop: return "backdrops";
    }
    return "covers";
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
    backdrops_.rules.reset();
    showCurrent();
    showList(VisualKind::Cover);
    showList(VisualKind::Banner);
    showList(VisualKind::Backdrop);
    if (setVisible_) {
        setVisible_(true);
    }
    askPage(VisualKind::Cover); // the banners are asked once the first covers have arrived
    askLooks();
}

void VisualsViewModel::close() {
    if (!open_) {
        return;
    }
    open_ = false;
    ++looksAsked_; // an answer still on its way is ignored
    looks_.clear();
    if (model_) {
        model_.DirtyVariable("looks");
    }
    gallery_.stopThumbnails();
    covers_.rules.reset(); // every answer still on its way is now ignored
    banners_.rules.reset();
    backdrops_.rules.reset();
    showList(VisualKind::Cover);
    showList(VisualKind::Banner);
    showList(VisualKind::Backdrop);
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

void VisualsViewModel::askLooks() {
    // A look may have brought "a picture" back as the background: its list is then on screen.
    if (backdropSource_ == "picture" && backdrops_.rules.view() == GalleryView::Loading && !backdrops_.rules.loading()) {
        askPage(VisualKind::Backdrop);
    }
    if (!actions_.looks || !actions_.background) {
        return;
    }
    const std::uint64_t asked = ++looksAsked_;
    auto found = std::make_shared<std::vector<VisualLook>>();
    actions_.background([this, id = game_, found] { *found = actions_.looks(id); },
                        [this, asked, found] {
                            if (asked != looksAsked_) {
                                return; // closed, another game, or asked again since
                            }
                            looks_.clear();
                            for (const auto& look : *found) {
                                loadedImages_.push_back(look.cover);
                                if (!look.backdrop.empty()) {
                                    loadedImages_.push_back(look.backdrop);
                                }
                                looks_.push_back({look.key, decorator(look.cover),
                                                  look.backdrop.empty() ? Rml::String() : decorator(look.backdrop)});
                            }
                            if (model_) {
                                model_.DirtyVariable("looks");
                            }
                        });
}

void VisualsViewModel::change(std::function<bool()> work, const std::string& failed) {
    const GameId id = game_;
    auto ok = std::make_shared<bool>(false);
    setStatus("visuals.working");
    actions_.background([work = std::move(work), ok] { *ok = work(); },
                        [this, id, ok, failed] {
                            if (actions_.changed) {
                                actions_.changed(id);
                            }
                            if (open_ && id == game_) {
                                showCurrent();
                                askLooks();
                                setStatus(*ok ? std::string() : failed);
                            }
                        });
}

void VisualsViewModel::onApplyLook(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const int index = args.empty() ? -1 : args[0].Get<int>(-1);
    if (!open_ || index < 0 || static_cast<std::size_t>(index) >= looks_.size() || !actions_.applyLook ||
        !actions_.background) {
        return;
    }
    covers_.rules.forgetChosen(); // the check marks of the lists are about the look left
    backdrops_.rules.forgetChosen();
    showList(VisualKind::Cover);
    showList(VisualKind::Backdrop);
    change([this, id = game_, key = looks_[static_cast<std::size_t>(index)].key] { return actions_.applyLook(id, key); },
           "visuals.look_gone");
}

void VisualsViewModel::onForgetLook(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args) {
    event.StopPropagation(); // not a click on the look itself
    const int index = args.empty() ? -1 : args[0].Get<int>(-1);
    if (!open_ || index < 0 || static_cast<std::size_t>(index) >= looks_.size() || !actions_.forgetLook ||
        !actions_.background) {
        return;
    }
    actions_.background(
        [this, id = game_, key = looks_[static_cast<std::size_t>(index)].key] { actions_.forgetLook(id, key); },
        [this] {
            if (open_) {
                askLooks();
            }
        });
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
    const std::string backdrop = actions_.backdrop ? actions_.backdrop(game_) : std::string();
    backdrop_ = backdrop.empty() ? Rml::String() : decorator(backdrop);
    backdropSource_ = actions_.backdropSource ? actions_.backdropSource(game_) : std::string("banner");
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
        const std::string prefix = listName(kind);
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
                                    askLooks();
                                    setStatus(*ok ? std::string() : "visuals.unreadable");
                                }
                            });
    });
}

void VisualsViewModel::onReset(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const auto kind = kindOf(args);
    if (!open_ || !kind || !actions_.reset || !actions_.background) {
        return;
    }
    list(*kind).rules.forgetChosen();
    showList(*kind);
    change(
        [this, id = game_, kind = *kind] {
            actions_.reset(id, kind);
            return true;
        },
        {});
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
            askLooks();
            if (stillLast) {
                setStatus(ok ? std::string() : "visuals.download_failed");
            }
        });
    });
}

void VisualsViewModel::onBackdrop(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const std::string source = argText(args);
    if (!open_ || source == backdropSource_ || !actions_.setBackdropSource || !actions_.background) {
        return;
    }
    backdropSource_ = source; // the choice shows at once; the picture follows
    if (model_) {
        model_.DirtyVariable("backdrop_source");
    }
    if (source == "picture" && backdrops_.rules.tiles().empty() && !backdrops_.rules.loading()) {
        askPage(VisualKind::Backdrop);
    }
    const GameId id = game_;
    // "Cover" makes a small file from the cover: never on the UI thread.
    actions_.background([this, id, source] { actions_.setBackdropSource(id, source); },
                        [this, id] {
                            if (actions_.changed) {
                                actions_.changed(id);
                            }
                            if (open_ && id == game_) {
                                showCurrent();
                            }
                        });
}

void VisualsViewModel::onMore(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    if (const auto kind = kindOf(args); open_ && kind) {
        askPage(*kind);
    }
}

} // namespace hurbex
