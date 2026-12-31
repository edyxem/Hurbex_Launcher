#include "hurbex/ui/HomeView.h"

#include "hurbex/ui/CardDrag.h"
#include "hurbex/ui/HomeSheet.h"
#include "hurbex/ui/MenuPlacement.h"
#include "hurbex/ui/PictureMemory.h"
#include "hurbex/ui/Shelf.h"

#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/SystemInterface.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Event.h>
#include <RmlUi/Core/Property.h>
#include <RmlUi/Core/ScrollTypes.h>
#include <RmlUi/Core/Tween.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <format>

namespace hurbex {
namespace {

// Opacity of the ambient glow (0-255). The shade on top of it (home.rcss) keeps
// the edges black, so the screen stays mostly black and white.
constexpr Rml::byte kAmbientAlpha = 150;
// Home is still after this long, in seconds: the fades are over (1 s at most). The pictures no longer
// used leave the memory then, never while the player keeps moving: reading one again takes a frame.
constexpr double kRest = 1.5;
// Show (`visible`) or hide an element of Home's background. Hidden, RmlUi does not draw it: at
// opacity 0 it still would, and each of those full-screen layers costs about 2 ms per frame on a
// modest graphics chip (bench/README.md).
void setShown(Rml::Element* element, bool visible) {
    if (element != nullptr) {
        element->SetProperty("visibility", visible ? "visible" : "hidden");
    }
}

void fadeTo(Rml::Element& layer, float opacity, float seconds) {
    const Rml::Property target(opacity, Rml::Unit::NUMBER);
    if (seconds <= 0.0F) {
        layer.SetProperty(Rml::PropertyId::Opacity, target);
        return;
    }
    // Starts from the current opacity, even in the middle of another fade.
    layer.Animate("opacity", target, seconds, Rml::Tween{Rml::Tween::Cubic, Rml::Tween::Out});
}

// Transform of a card's face (.in in the carousel, .cover in the grid). Always the same list of
// transforms as in home.rcss, so that RmlUi can interpolate between them.
std::string faceTransform(bool carousel, float rotateX, float rotateY) {
    return carousel ? std::format("rotateX({:.2f}deg) rotateY({:.2f}deg) translateY(-8dp)", rotateX, rotateY)
                    : std::format("rotateX({:.2f}deg) rotateY({:.2f}deg) translateY(-6dp) rotate(-1deg)",
                                  rotateX, rotateY);
}

// The card (.cv or .tile) that contains this element, if any.
Rml::Element* cardOf(Rml::Element* element) {
    for (; element != nullptr; element = element->GetParentNode()) {
        if (element->IsClassSet("cv") || element->IsClassSet("tile")) {
            return element;
        }
    }
    return nullptr;
}

} // namespace

HomeView::HomeView(Rml::ElementDocument& document) : document_(document) {
    document_.AddEventListener(Rml::EventId::Mousemove, this);
    document_.AddEventListener(Rml::EventId::Mouseout, this);
    document_.AddEventListener(Rml::EventId::Dragstart, this);
    document_.AddEventListener(Rml::EventId::Drag, this);
}

HomeView::~HomeView() { detach(); }

void HomeView::detach() {
    if (!attached_) {
        return;
    }
    attached_ = false;
    tilted_.reset();
    held_.reset();
    document_.RemoveEventListener(Rml::EventId::Mousemove, this);
    document_.RemoveEventListener(Rml::EventId::Mouseout, this);
    document_.RemoveEventListener(Rml::EventId::Dragstart, this);
    document_.RemoveEventListener(Rml::EventId::Drag, this);
}

void HomeView::untilt() {
    if (Rml::Element* card = tilted_.get()) {
        // The face (.in, .cover) only loses the tilt. Its decorator is the cover itself, given
        // by the data binding: removing it emptied the card (the cover "disappeared").
        for (const char* part : {".in", ".cover"}) {
            if (Rml::Element* face = card->QuerySelector(part)) {
                face->RemoveProperty(Rml::PropertyId::Transform);
            }
        }
        // The light spot is drawn only while the card leans.
        if (Rml::Element* spot = card->QuerySelector(".spot")) {
            spot->RemoveProperty(Rml::PropertyId::Decorator);
        }
    }
    tilted_.reset();
}

void HomeView::ProcessEvent(Rml::Event& event) {
    if (event.GetId() == Rml::EventId::Dragstart) {
        pickUp(event);
        return;
    }
    if (event.GetId() == Rml::EventId::Drag) {
        follow(event);
        return;
    }
    Rml::Context* context = document_.GetContext();
    // Only with "Full" animations, and not while a card is being dragged.
    if (context == nullptr || document_.IsClassSet("anim-reduced") || document_.IsClassSet("anim-none") ||
        document_.IsClassSet("settling")) {
        untilt();
        return;
    }
    Rml::Element* card = cardOf(context->GetHoverElement());
    if (card != tilted_.get()) {
        untilt();
    }
    if (card == nullptr || event.GetId() != Rml::EventId::Mousemove) {
        return;
    }
    const bool carousel = card->IsClassSet("cv");
    Rml::Element* face = card->QuerySelector(carousel ? ".in" : ".cover");
    if (face == nullptr) {
        return;
    }
    // The mouse on the card's own plane (the cards of the carousel are turned in 3D).
    Rml::Vector2f point(event.GetParameter<float>("mouse_x", 0.0F), event.GetParameter<float>("mouse_y", 0.0F));
    if (!face->Project(point)) {
        return;
    }
    const Rml::Vector2f origin = face->GetAbsoluteOffset(Rml::BoxArea::Border);
    const Rml::Vector2f size = face->GetBox().GetSize(Rml::BoxArea::Border);
    if (size.x <= 0 || size.y <= 0) {
        return;
    }
    const float ratio = context->GetDensityIndependentPixelRatio();
    const CardTilt tilt = cardTilt((point.x - origin.x) / size.x, (point.y - origin.y) / size.y, size.x / ratio);
    face->SetProperty("transform", faceTransform(carousel, tilt.rotateX, tilt.rotateY));
    if (Rml::Element* spot = face->QuerySelector(".spot")) {
        spot->SetProperty("decorator", std::format("radial-gradient(circle at {:.0f}% {:.0f}%, #ffffff38 0%, #ffffff00 45%)",
                                                   tilt.spotX, tilt.spotY));
    }
    tilted_ = card->GetObserverPtr();
}

void HomeView::pickUp(Rml::Event& event) {
    Rml::Element* card = cardOf(event.GetTargetElement());
    if (card == nullptr || !card->IsClassSet("draggable")) {
        return; // cards can be moved only in "My layout"
    }
    untilt();
    held_ = card->GetObserverPtr();
    heldInCarousel_ = card->IsClassSet("cv");
    heldPos_ = card->GetAttribute<int>("pos", 0);
    heldGame_ = card->GetAttribute<Rml::String>("game", "");
    dragStart_ = Rml::Vector2f(event.GetParameter<float>("mouse_x", 0.0F), event.GetParameter<float>("mouse_y", 0.0F));
    dragMove_ = Rml::Vector2f(0.0F, 0.0F);
    card->SetClass("held", true);
}

void HomeView::follow(Rml::Event& event) {
    Rml::Element* card = held_.get();
    if (card == nullptr) {
        return;
    }
    // The mouse move in dp; the carousel is also scaled down in narrow windows (fitCarousel).
    const Rml::Vector2f mouse(event.GetParameter<float>("mouse_x", 0.0F), event.GetParameter<float>("mouse_y", 0.0F));
    float divide = document_.GetContext()->GetDensityIndependentPixelRatio();
    if (heldInCarousel_ && cardsScale_ > 0) {
        divide *= cardsScale_;
    }
    dragMove_ = (mouse - dragStart_) / divide;
    card->SetProperty("transform", heldInCarousel_ ? heldTransform(heldCard(heldPos_, dragMove_.x, dragMove_.y))
                                                   : tileTransform(dragMove_.x, dragMove_.y, dragLean(dragMove_.x), kHeldScale));
}

void HomeView::glideAfterDrop(std::function<void()> reorder, std::function<void()> settled) {
    reorder_ = std::move(reorder);
    settled_ = std::move(settled);
    glidePending_ = true; // done in afterUpdate: never while RmlUi is still finishing the drag
}

void HomeView::glide() {
    glidePending_ = false;
    Rml::Context* context = document_.GetContext();
    const float ratio = context->GetDensityIndependentPixelRatio();

    // 1. Where each game's card is before the new order: its place in the carousel, or its
    //    position in the grid (each card says which game it shows: attribute "game").
    std::map<Rml::String, int> oldPlace;
    std::map<Rml::String, Rml::Vector2f> oldTile;
    Rml::ElementList cards;
    document_.QuerySelectorAll(cards, ".cv");
    for (Rml::Element* e : cards) {
        oldPlace[e->GetAttribute<Rml::String>("game", "")] = e->GetAttribute<int>("pos", 0);
    }
    Rml::ElementList tiles;
    document_.QuerySelectorAll(tiles, "#grid .tile");
    for (Rml::Element* e : tiles) {
        oldTile[e->GetAttribute<Rml::String>("game", "")] = e->GetAbsoluteOffset(Rml::BoxArea::Border);
    }
    const Rml::String held = heldGame_;
    const Rml::Vector2f move = dragMove_;
    const int heldPos = heldPos_;
    if (Rml::Element* card = held_.get()) {
        card->RemoveProperty(Rml::PropertyId::Transform); // after the new order it may show another game
        card->SetClass("held", false);
    }
    held_.reset();
    heldGame_.clear();

    // 2. The new order. Card transitions are still off: every card jumps to its new place.
    if (reorder_) {
        reorder_();
        reorder_ = nullptr;
    }
    context->Update();

    // 3. Each card is put back where its game was: the moved one under the mouse.
    std::vector<Rml::ObserverPtr<Rml::Element>> moving;
    Rml::Element* landing = nullptr;
    cards.clear();
    document_.QuerySelectorAll(cards, ".cv");
    for (Rml::Element* e : cards) {
        const auto game = e->GetAttribute<Rml::String>("game", "");
        const int pos = e->GetAttribute<int>("pos", 0);
        std::string start;
        if (!held.empty() && game == held) {
            start = heldTransform(heldCard(heldPos, move.x, move.y));
            landing = e;
        } else if (const auto it = oldPlace.find(game); it != oldPlace.end() && it->second != pos) {
            start = slotTransform(it->second);
        } else {
            continue;
        }
        e->SetProperty("transform", start);
        moving.push_back(e->GetObserverPtr());
    }
    tiles.clear();
    document_.QuerySelectorAll(tiles, "#grid .tile");
    for (Rml::Element* e : tiles) {
        const auto game = e->GetAttribute<Rml::String>("game", "");
        const auto it = oldTile.find(game);
        if (it == oldTile.end()) {
            continue;
        }
        Rml::Vector2f from = (it->second - e->GetAbsoluteOffset(Rml::BoxArea::Border)) / ratio;
        const bool isHeld = !held.empty() && game == held;
        if (isHeld) {
            from += move;
            landing = e;
        } else if (std::abs(from.x) < 0.5F && std::abs(from.y) < 0.5F) {
            continue;
        }
        e->SetProperty("transform", tileTransform(from.x, from.y, isHeld ? dragLean(move.x) : 0.0F,
                                                  isHeld ? kHeldScale : 1.0F));
        moving.push_back(e->GetObserverPtr());
    }
    context->Update();

    // 4. Transitions back on (an update of its own: otherwise step 3 would be animated too),
    //    then the cards leave those places: they glide to their new ones.
    if (settled_) {
        settled_();
        settled_ = nullptr;
    }
    context->Update();
    for (auto& card : moving) {
        if (Rml::Element* e = card.get()) {
            e->RemoveProperty(Rml::PropertyId::Transform);
        }
    }
    if (landing != nullptr) {
        landing->SetClass("landing", true); // outlined for a moment, as in the mockup
        later(0.6F, [card = landing->GetObserverPtr()] {
            if (Rml::Element* e = card.get()) {
                e->SetClass("landing", false);
            }
        });
    }
    context->Update();
}

void HomeView::showAmbient(Rgb colour, float seconds) {
    freePicturesAtRest(); // another game is selected
    Rml::Element* ambient = document_.GetElementById("ambient-colour");
    if (ambient == nullptr) {
        return;
    }
    const Rml::Property target(Rml::Colourb(colour.r, colour.g, colour.b, kAmbientAlpha), Rml::Unit::COLOUR);
    if (seconds <= 0.0F) {
        ambient->SetProperty(Rml::PropertyId::BackgroundColor, target);
        return;
    }
    // Starts from the current colour, even in the middle of another animation.
    ambient->Animate("background-color", target, seconds, Rml::Tween{Rml::Tween::Cubic, Rml::Tween::Out});
}

void HomeView::showBackdrop(const std::string& bannerUtf8, float seconds) {
    const bool bannerBefore = backdrop_.front() >= 0;
    const std::string fileBefore[2] = {backdrop_.file(0), backdrop_.file(1)};
    // RmlUi names a picture by the path written in the decorator (forward slashes): the same name
    // frees it later (settleBackdrop).
    const BackdropChange change = backdrop_.show(bannerUtf8.empty() ? std::string() : rcssPicturePath(bannerUtf8));
    if (change.show >= 0) {
        if (Rml::Element* layer = document_.GetElementById(std::format("backdrop-{}", change.show))) {
            if (fileBefore[change.show] != change.file) {
                // A new picture on this layer: it fades in from nothing (a layer coming back keeps
                // its picture and goes on from where its fade stopped).
                layer->SetProperty(Rml::PropertyId::Opacity, Rml::Property(0.0F, Rml::Unit::NUMBER));
                layer->SetProperty("decorator", backdropDecorator(change.file));
                layer->SetClass("contain", backdropFillsWidth(change.file));
            }
            layer->SetClass("front", true);
            setShown(layer, true);
            // Opaque: the shade over it (#backdrop-shade) dims it.
            fadeTo(*layer, 1.0F, seconds);
        }
    }
    if (change.hide >= 0) {
        if (Rml::Element* layer = document_.GetElementById(std::format("backdrop-{}", change.hide))) {
            layer->SetClass("front", false);
            if (change.show < 0) {
                fadeTo(*layer, 0.0F, seconds); // no banner any more: the colour shows again
            } // else: it stays as it is, under the new banner fading in over it
            // Near the end of the fade (cubic: almost done by then), so that it runs on one of the
            // fade's own frames: no frame is drawn once nothing moves.
            later(seconds * 0.9F, [this, hidden = change.hide] { settleBackdrop(hidden); });
        }
    }
    const bool bannerAfter = backdrop_.front() >= 0;
    if (bannerAfter != bannerBefore) {
        showBehindBanner(bannerAfter, seconds);
    }
}

void HomeView::freePicturesAtRest() {
    lastMove_ = Rml::GetSystemInterface()->GetElapsedTime();
    if (!restPending_ && !picturesFolder_.empty()) {
        restPending_ = true;
        waitForRest(kRest);
    }
}

void HomeView::waitForRest(double seconds) {
    later(static_cast<float>(seconds), [this] {
        const double left = lastMove_ + kRest - Rml::GetSystemInterface()->GetElapsedTime();
        if (left > 0.01) {
            waitForRest(left); // moved meanwhile
            return;
        }
        restPending_ = false;
        freePictures();
        // The pictures leave with the next frame, asked here since nothing else would draw one.
        later(0.1F, [this] {
            if (picturesFreed_) {
                picturesFreed_();
            }
        });
    });
}

void HomeView::freePictures() {
    std::vector<std::string> used;
    const auto uses = [&used](Rml::Element* element) {
        if (const Rml::Property* decorator = element->GetLocalProperty(Rml::PropertyId::Decorator)) {
            used.push_back(decorator->ToString());
        }
    };
    // Everything on the screen, in every document (the friends' column, a game's page…)…
    Rml::Context* context = document_.GetContext();
    for (int d = 0; d < context->GetNumDocuments(); ++d) {
        Rml::ElementDocument* document = context->GetDocument(d);
        if (!document->IsVisible()) {
            continue;
        }
        Rml::ElementList elements;
        document->QuerySelectorAll(elements, "*");
        for (Rml::Element* element : elements) {
            if (element->GetLocalProperty(Rml::PropertyId::Decorator) != nullptr && element->IsVisible(true)) {
                uses(element);
            }
        }
    }
    // …and the cards next to those of the carousel, hidden but ready.
    Rml::ElementList cards;
    document_.QuerySelectorAll(cards, ".cv");
    for (Rml::Element* card : cards) {
        if (std::abs(card->GetAttribute<int>("pos", 0)) <= kCardsKept) {
            for (const char* part : {".in", ".reflect"}) {
                if (Rml::Element* face = card->QuerySelector(part)) {
                    uses(face);
                }
            }
        }
    }
    for (const std::string& file : picturesToFree(Rml::GetTextureSourceList(), picturesFolder_, used)) {
        Rml::ReleaseTexture(file);
    }
}

void HomeView::showBehindBanner(bool banner, float seconds) {
    // With a banner: its shade fades in while the vignette fades out, then the colour and the
    // vignette, hidden behind the banner, are no longer drawn. Without one: the other way round.
    Rml::Element* colour = document_.GetElementById("ambient-colour");
    Rml::Element* vignette = document_.GetElementById("ambient-shade");
    Rml::Element* shade = document_.GetElementById("backdrop-shade");
    if (vignette == nullptr || shade == nullptr) {
        return;
    }
    const std::uint64_t change = ++behindChanges_;
    setShown(colour, true);
    setShown(vignette, true);
    setShown(shade, true);
    fadeTo(*shade, banner ? 1.0F : 0.0F, seconds);
    fadeTo(*vignette, banner ? 0.0F : 1.0F, seconds);
    const auto settle = [this, banner, change, colour, vignette, shade] {
        if (change != behindChanges_) {
            return; // changed again meanwhile
        }
        setShown(colour, !banner);
        setShown(vignette, !banner);
        setShown(shade, banner);
    };
    if (seconds <= 0.0F) {
        settle();
    } else {
        later(seconds * 0.9F, settle);
    }
}

void HomeView::settleBackdrop(int layer) {
    const std::optional<std::string> freed = backdrop_.settle(layer);
    if (!freed) {
        return; // the layer came back in front meanwhile
    }
    if (Rml::Element* element = document_.GetElementById(std::format("backdrop-{}", layer))) {
        element->SetProperty(Rml::PropertyId::Opacity, Rml::Property(0.0F, Rml::Unit::NUMBER));
        element->RemoveProperty(Rml::PropertyId::Decorator);
        element->SetClass("contain", false);
        setShown(element, false); // RmlUi would still draw it, at opacity 0, every frame
    }
    if (!freed->empty()) {
        Rml::ReleaseTexture(*freed); // a banner is about 2 MB of graphics memory: never keep them all
    }
}

void HomeView::revealSelected() { revealPending_ = true; }

void HomeView::focusNewCollection() { focusCollectionPending_ = true; }

void HomeView::placeMenu(float x, float y, bool atSelectedCard) {
    menuPending_ = true;
    menuX_ = x;
    menuY_ = y;
    menuAtSelected_ = atSelectedCard;
}

void HomeView::later(float seconds, std::function<void()> work) {
    const double at = Rml::GetSystemInterface()->GetElapsedTime() + seconds;
    const auto place = std::ranges::upper_bound(timed_, at, {}, &Timed::at);
    timed_.insert(place, Timed{at, std::move(work)});
}

void HomeView::fitCarousel() {
    // The cards keep the mockup's places; the whole carousel is scaled to the stage: down in a
    // small window (the side cards stay inside it), up on a big screen (CardDrag.h).
    Rml::Element* stage = document_.GetElementById("stage");
    Rml::Element* cards = document_.GetElementById("cards");
    if (stage == nullptr || cards == nullptr) {
        cardsScale_ = 0;
        return;
    }
    const float ratio = document_.GetContext()->GetDensityIndependentPixelRatio();
    float width = stage->GetClientWidth() / ratio;
    if (const Rml::Element* friends = document_.GetElementById("friends-rail"); friends != nullptr && friends->IsVisible()) {
        // The furthest cards go past the stage (1056 dp from end to end): 3 dp on each side at
        // most, so that they stay clear of the white rings of the friends (11 dp away).
        width = std::min(width, (width + 6.0F) * kCarouselWidth / 1056.0F);
    }
    const float scale = carouselScale(width, stage->GetClientHeight() / ratio);
    if (std::abs(scale - cardsScale_) < 0.005F) {
        return;
    }
    cardsScale_ = scale;
    cards->SetProperty("transform", std::format("scale({:.3f})", scale)); // std::format: always a dot
    document_.GetContext()->Update();
}

void HomeView::fitShelf() {
    Rml::Element* shelf = document_.GetElementById("shelf");
    Rml::Element* books = document_.GetElementById("books");
    if (shelf == nullptr || books == nullptr || !shelf->IsVisible() || shelf->GetClientWidth() <= 0) {
        shelfScale_ = 0;
        return;
    }
    const float ratio = document_.GetContext()->GetDensityIndependentPixelRatio();
    const ShelfFit fit = shelfFit(shelf->GetClientWidth() / ratio, shelf->GetClientHeight() / ratio);
    const bool resized = std::abs(fit.scale - shelfScale_) >= 0.005F;
    const bool refilled = fit.room != shelfRoom_ && shelfRoomTold_;
    if (resized) {
        shelfScale_ = fit.scale;
        books->SetProperty("transform", std::format("scale({:.3f})", fit.scale));
    }
    if (refilled) {
        shelfRoom_ = fit.room;
        shelfRoomTold_(fit.room);
    }
    if (resized || refilled) {
        document_.GetContext()->Update(); // in this very frame: no other one may come after it
    }
}

void HomeView::fitFriends() {
    Rml::Element* layout = document_.GetElementById("layout");
    Rml::Element* column = document_.GetElementById("friends-rail");
    if (layout == nullptr || column == nullptr || !friendsRoomTold_) {
        return;
    }
    // Sizes of home.rcss, in dp: the label, then each picture and the "+" at the end.
    constexpr float kLabel = 36, kPicture = 62, kNarrow = 1056; // the mockup hides it under 1100 wide
    const float ratio = document_.GetContext()->GetDensityIndependentPixelRatio();
    column->SetClass("gone", layout->GetClientWidth() / ratio < kNarrow);
    const int room = std::max(static_cast<int>((layout->GetClientHeight() / ratio - kLabel) / kPicture) - 1, 1);
    if (room != friendsRoom_) {
        friendsRoom_ = room;
        friendsRoomTold_(room);
        document_.GetContext()->Update();
    }
}

bool HomeView::fitToolbar() {
    // When the toolbar would take two lines (many collections, a box open, a narrow window),
    // the dice keeps only its icon and the counter steps aside (class "tight", home.rcss).
    Rml::Element* bar = document_.GetElementById("toolbar");
    if (bar == nullptr || bar->GetNumChildren() == 0) {
        return false;
    }
    const float width = bar->GetClientWidth();
    float content = 0; // width of what comes and goes on the left: chips, collection box, search
    bool wrapped = false;
    float firstBottom = -1; // a child starting below the first one's bottom is on a second line
    for (int i = 0; i < bar->GetNumChildren(); ++i) {
        Rml::Element* child = bar->GetChild(i);
        if (!child->IsVisible() || child->GetOffsetWidth() <= 0) {
            continue;
        }
        if (child->IsClassSet("seg") || child->IsClassSet("find") || child->IsClassSet("field") || child->IsClassSet("activity")) {
            content += child->GetOffsetWidth();
        }
        const float top = child->GetAbsoluteTop();
        if (firstBottom < 0) {
            firstBottom = top + child->GetOffsetHeight();
        } else if (top >= firstBottom) {
            wrapped = true;
        }
    }
    if (!tight_ && wrapped) {
        tight_ = true;
        tightWidth_ = width;
        tightContent_ = content;
        bar->SetClass("tight", true);
        return true;
    }
    if (tight_ && (width > tightWidth_ + 1.0F || content < tightContent_ - 1.0F)) {
        tight_ = false; // more room now: try the full toolbar again (tightened back if needed)
        bar->SetClass("tight", false);
        return true;
    }
    return false;
}

void HomeView::requestTimedFrame() {
    if (!timed_.empty()) {
        const double wait = timed_.front().at - Rml::GetSystemInterface()->GetElapsedTime();
        document_.GetContext()->RequestNextUpdate(std::max(wait, 0.0));
    }
}

void HomeView::afterUpdate() {
    fitFriends(); // first: it takes room from the carousel and the toolbar
    fitCarousel();
    fitShelf();
    // A change is laid out at once (this frame), then checked again: un-tightened but still
    // too long, it is tightened back before anything is drawn.
    for (int pass = 0; pass < 2 && fitToolbar(); ++pass) {
        document_.UpdateDocument();
    }
    if (glidePending_) {
        glide();
    }
    // Timed work that is due (several at once when a frame came late), oldest first.
    const double now = Rml::GetSystemInterface()->GetElapsedTime();
    const auto due = std::ranges::upper_bound(timed_, now, {}, &Timed::at);
    if (due != timed_.begin()) {
        std::vector<Timed> work(std::make_move_iterator(timed_.begin()), std::make_move_iterator(due));
        timed_.erase(timed_.begin(), due);
        for (auto& w : work) {
            later_.push_back(std::move(w.work));
        }
    }
    if (!later_.empty()) {
        auto work = std::move(later_);
        later_.clear();
        for (auto& w : work) {
            w();
        }
        document_.GetContext()->Update(); // shows the result in this very frame
    }
    if (menuPending_) {
        // The menu exists and has its size only after the update: place it now, then update
        // again so that this very frame shows it at the right place.
        menuPending_ = false;
        Rml::Element* menu = document_.GetElementById("card-menu");
        if (menu != nullptr) {
            if (menuAtSelected_) {
                // The three views always exist, two of them hidden: only the one on the screen counts.
                for (const char* selector : {"#stage .cv.selected", "#grid .tile.selected", "#shelf .bk.selected"}) {
                    Rml::Element* card = document_.QuerySelector(selector);
                    if (card == nullptr || !card->IsVisible(true)) {
                        continue;
                    }
                    const auto at = card->GetAbsoluteOffset(Rml::BoxArea::Border);
                    const auto cardSize = card->GetBox().GetSize(Rml::BoxArea::Border);
                    menuX_ = at.x + cardSize.x * 0.5F;
                    menuY_ = at.y + cardSize.y * 0.3F;
                    if (card->IsClassSet("bk")) { // moved along the shelf by a transform, which the offset ignores
                        const float place = card->GetAttribute<int>("at", 0) * kBookStep;
                        const float half = card->GetParentNode()->GetBox().GetSize().x * 0.5F;
                        const float ratio = document_.GetContext()->GetDensityIndependentPixelRatio();
                        menuX_ = at.x + half + (place * ratio + cardSize.x * 0.5F - half) * shelfScale_;
                    }
                }
            }
            const auto size = menu->GetBox().GetSize(Rml::BoxArea::Border);
            const auto window = document_.GetContext()->GetDimensions();
            const MenuBox placed = hurbex::placeMenu({menuX_, menuY_, size.x, size.y},
                                                     {0, 0, static_cast<float>(window.x), static_cast<float>(window.y)},
                                                     8.0F * document_.GetContext()->GetDensityIndependentPixelRatio());
            menu->SetProperty(Rml::PropertyId::Left, Rml::Property(placed.x, Rml::Unit::PX));
            menu->SetProperty(Rml::PropertyId::Top, Rml::Property(placed.y, Rml::Unit::PX));
            document_.GetContext()->Update();
        }
    }
    if (focusSearchPending_) {
        focusSearchPending_ = false; // the box exists only once the search is open (data-if)
        if (Rml::Element* input = document_.GetElementById("search-input")) {
            input->Focus();
        }
    }
    if (focusCollectionPending_) {
        focusCollectionPending_ = false;
        if (Rml::Element* input = document_.GetElementById("new-collection")) {
            input->Focus();
        }
    }
    if (!revealPending_) {
        return;
    }
    revealPending_ = false;
    if (Rml::Element* card = document_.QuerySelector("#grid .tile.selected")) {
        card->ScrollIntoView(Rml::ScrollIntoViewOptions(Rml::ScrollAlignment::Nearest, Rml::ScrollAlignment::Nearest));
    }
}

int HomeView::gridColumns() const {
    // The cards of the first row share the same top: count them.
    Rml::Element* grid = document_.GetElementById("grid");
    if (grid == nullptr) {
        return 1;
    }
    int columns = 0;
    float firstTop = 0;
    for (int i = 0; i < grid->GetNumChildren(); ++i) {
        Rml::Element* tile = grid->GetChild(i);
        if (!tile->IsClassSet("tile")) {
            continue;
        }
        const float top = tile->GetAbsoluteTop();
        if (columns == 0) {
            firstTop = top;
        } else if (top > firstTop + 1.0F) {
            break;
        }
        ++columns;
    }
    return std::max(columns, 1);
}

void HomeView::focusSearch(bool focus) {
    focusSearchPending_ = focus;
    if (focus) {
        return; // after the next update (afterUpdate), when the box exists
    }
    if (Rml::Element* input = document_.GetElementById("search-input")) {
        input->Blur();
    }
    document_.Focus(); // the keyboard goes back to the screen (arrows, letters…)
}

} // namespace hurbex
