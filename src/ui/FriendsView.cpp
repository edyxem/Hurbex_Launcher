#include "hurbex/ui/FriendsView.h"

#include "hurbex/ui/CardDrag.h"
#include "hurbex/ui/FriendsFormat.h"
#include "hurbex/ui/HomeSheet.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/ElementDocument.h>

#include <array>
#include <format>
#include <utility>

namespace hurbex {
namespace {

// The events the page listens to.
constexpr std::array kEvents = {Rml::EventId::Mousemove, Rml::EventId::Mouseout,  Rml::EventId::Dragstart,
                                Rml::EventId::Drag,      Rml::EventId::Dragover,  Rml::EventId::Dragout,
                                Rml::EventId::Dragdrop,  Rml::EventId::Dragend};

// The movable card (.card, friends.rml) that contains this element, if any.
Rml::Element* cardOf(Rml::Element* element) {
    while (element != nullptr && !element->IsClassSet("card")) {
        element = element->GetParentNode();
    }
    return element;
}

Rml::String listOf(const Rml::Element& card) { return card.GetAttribute<Rml::String>("list", ""); }
Rml::String friendOf(const Rml::Element& card) { return card.GetAttribute<Rml::String>("friend", ""); }

Rml::Vector2f mouseOf(const Rml::Event& event) {
    return {event.GetParameter<float>("mouse_x", 0.0F), event.GetParameter<float>("mouse_y", 0.0F)};
}

} // namespace

FriendsView::FriendsView(Rml::ElementDocument& page, Rml::ElementDocument& panel, Rml::ElementDocument& groupPanel, FriendsViewModel& model,
                         std::function<void(float, std::function<void()>)> later)
    : page_(page), chat_{panel}, groupChat_{groupPanel}, model_(model), later_(std::move(later)) {
    for (const auto id : kEvents) {
        page_.AddEventListener(id, this);
    }
}

FriendsView::~FriendsView() { detach(); }

void FriendsView::detach() {
    if (!attached_) {
        return;
    }
    attached_ = false;
    tilted_.reset();
    held_.reset();
    over_.reset();
    for (const auto id : kEvents) {
        page_.RemoveEventListener(id, this);
    }
}

void FriendsView::Chat::ask(bool focusBox) {
    scroll = true;
    focus = focus || focusBox;
}

bool FriendsView::Chat::atEnd() const {
    Rml::Element* chat = scroll || !panel.IsVisible() ? nullptr : panel.GetElementById("chat");
    return chat == nullptr || chatAtEnd(chat->GetScrollTop(), chat->GetClientHeight(), chat->GetScrollHeight());
}

void FriendsView::Chat::afterUpdate() {
    if (!scroll || !panel.IsVisible()) {
        return;
    }
    scroll = false;
    if (Rml::Element* chat = panel.GetElementById("chat")) {
        chat->SetScrollTop(chat->GetScrollHeight());
    }
    if (std::exchange(focus, false)) {
        if (Rml::Element* box = panel.GetElementById("message")) {
            box->Focus();
        }
    }
}

void FriendsView::afterUpdate() {
    if (!attached_ || !page_.IsVisible()) {
        return;
    }
    const float ratio = page_.GetContext()->GetDensityIndependentPixelRatio();
    // As the grid of the mockup: 10 apart, at least 200 wide.
    if (Rml::Element* column = page_.GetElementById("groups-grid")) {
        const float space = column->GetClientWidth() / ratio;
        model_.setCardWidth(gridCardWidth(space, 200.0F, 10.0F));
    }
    if (focusName_) {
        focusName_ = false;
        if (Rml::Element* box = page_.GetElementById("new-name")) {
            box->Focus();
        }
    }
    if (focusGroupName_ && groupChat_.panel.IsVisible()) {
        focusGroupName_ = false;
        if (Rml::Element* box = groupChat_.panel.GetElementById("group-name")) {
            box->Focus();
        }
    }
    for (Chat* chat : {&chat_, &groupChat_}) {
        chat->afterUpdate();
        if (chat->panel.IsVisible() && chat->atEnd()) {
            model_.chatReachedEnd(chat == &groupChat_);
        }
    }
    if (!landedId_.empty()) {
        Rml::ElementList cards;
        page_.QuerySelectorAll(cards, ".card");
        for (Rml::Element* card : cards) {
            if (friendOf(*card) == landedId_) {
                card->SetClass("landing", true);
                later_(0.6F, [card = card->GetObserverPtr()] {
                    if (Rml::Element* e = card.get()) {
                        e->SetClass("landing", false);
                    }
                });
            }
        }
        landedId_.clear();
    }
}

void FriendsView::untilt() {
    if (Rml::Element* card = tilted_.get()) {
        card->RemoveProperty(Rml::PropertyId::Transform);
    }
    tilted_.reset();
}

void FriendsView::lean(Rml::Event& event) {
    // Only with "Full" animations, and not while a card is being moved.
    if (held_ || page_.IsClassSet("anim-reduced") || page_.IsClassSet("anim-none")) {
        untilt();
        return;
    }
    Rml::Element* card = cardOf(page_.GetContext()->GetHoverElement());
    if (card != tilted_.get()) {
        untilt();
    }
    if (card == nullptr || event.GetId() != Rml::EventId::Mousemove) {
        return;
    }
    const Rml::Vector2f origin = card->GetAbsoluteOffset(Rml::BoxArea::Border);
    const Rml::Vector2f space = card->GetBox().GetSize(Rml::BoxArea::Border);
    if (space.x <= 0 || space.y <= 0) {
        return;
    }
    const Rml::Vector2f mouse = mouseOf(event);
    const CardTilt tilt = cardTilt((mouse.x - origin.x) / space.x, (mouse.y - origin.y) / space.y,
                                   space.x / page_.GetContext()->GetDensityIndependentPixelRatio());
    card->SetProperty("transform", std::format("perspective(900dp) rotateX({:.2f}deg) rotateY({:.2f}deg) translateY(-3dp) scale(1.015)",
                                               tilt.rotateX, tilt.rotateY));
    tilted_ = card->GetObserverPtr();
}

void FriendsView::ProcessEvent(Rml::Event& event) {
    switch (event.GetId()) {
    case Rml::EventId::Dragstart:
        if (Rml::Element* card = cardOf(event.GetTargetElement())) {
            untilt();
            held_ = card->GetObserverPtr();
            dragStart_ = mouseOf(event);
            card->SetClass("held", true);
        }
        break;
    case Rml::EventId::Drag:
        if (Rml::Element* card = held_.get()) {
            const Rml::Vector2f move = (mouseOf(event) - dragStart_) / page_.GetContext()->GetDensityIndependentPixelRatio();
            card->SetProperty("transform", tileTransform(move.x, move.y, dragLean(move.x), kHeldScale));
        }
        break;
    case Rml::EventId::Dragover:
    case Rml::EventId::Dragout: {
        // Only a card of the same list can give its place.
        Rml::Element* target = event.GetId() == Rml::EventId::Dragover ? cardOf(event.GetTargetElement()) : nullptr;
        if (Rml::Element* before = over_.get()) {
            before->SetClass("drop", false);
        }
        over_.reset();
        if (const Rml::Element* card = held_.get(); card != nullptr && target != nullptr && target != card && listOf(*target) == listOf(*card)) {
            target->SetClass("drop", true);
            over_ = target->GetObserverPtr();
        }
        break;
    }
    case Rml::EventId::Dragdrop: {
        const Rml::Element* target = cardOf(event.GetTargetElement());
        const Rml::Element* card = held_.get();
        if (card != nullptr && target != nullptr && target != card && listOf(*target) == listOf(*card)) {
            landedId_ = friendOf(*card);
            model_.moveCard(landedId_, friendOf(*target));
        }
        break;
    }
    case Rml::EventId::Dragend:
        if (Rml::Element* card = held_.get()) {
            card->RemoveProperty(Rml::PropertyId::Transform);
            card->SetClass("held", false);
        }
        held_.reset();
        if (Rml::Element* before = over_.get()) {
            before->SetClass("drop", false);
        }
        over_.reset();
        break;
    default: lean(event); break;
    }
}

} // namespace hurbex
