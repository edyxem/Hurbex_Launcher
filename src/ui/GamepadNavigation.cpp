#include "hurbex/ui/GamepadNavigation.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/ElementDocument.h>

#include <algorithm>
#include <utility>
#include <vector>

namespace hurbex {
namespace {

using Clock = std::chrono::steady_clock;
constexpr auto kInitialRepeatDelay = std::chrono::milliseconds(320);
constexpr auto kRepeatInterval = std::chrono::milliseconds(125);
constexpr auto kPageRepeatInterval = std::chrono::milliseconds(250);
constexpr float kScrollSpeed = 1400.0f;                       // pixels per second, right stick held
constexpr std::chrono::duration<float> kMaxScrollStep{0.05f}; // a late frame does not jump the page
constexpr float kPageFraction = 0.85f;                        // a page keeps a little of the previous one

bool canScroll(Rml::Element& element) {
    const auto overflow = element.GetComputedValues().overflow_y();
    return (overflow == Rml::Style::Overflow::Auto || overflow == Rml::Style::Overflow::Scroll) &&
           element.GetScrollHeight() > element.GetClientHeight() + 1.0f && element.IsVisible(true);
}

// The biggest scrollable element of a document (the screen's main list or page).
Rml::Element* largestScrollable(Rml::Element& root, Rml::Element* best = nullptr) {
    if (!root.IsVisible(true)) {
        return best;
    }
    if (canScroll(root) && (best == nullptr || root.GetClientHeight() * root.GetClientWidth() >
                                                   best->GetClientHeight() * best->GetClientWidth())) {
        best = &root;
    }
    for (int i = 0; i < root.GetNumChildren(); ++i) {
        if (Rml::Element* child = root.GetChild(i)) {
            best = largestScrollable(*child, best);
        }
    }
    return best;
}

// What the right stick and the triggers scroll: the scrollable box around the focus, else the
// biggest one of the screen.
Rml::Element* scrollTarget(Rml::Element* focused, Rml::ElementDocument* currentScreen) {
    for (Rml::Element* element = focused; element != nullptr; element = element->GetParentNode()) {
        if (canScroll(*element)) {
            return element;
        }
    }
    return currentScreen != nullptr ? largestScrollable(*currentScreen) : nullptr;
}

bool isTextControl(const Rml::Element& element) {
    const Rml::String& tag = element.GetTagName();
    return tag == "input" || tag == "textarea" || tag == "select";
}

bool isCandidate(const Rml::Element& element) {
    const Rml::String& tag = element.GetTagName();
    return element.HasAttribute("data-event-click") || tag == "input" || tag == "textarea" ||
           tag == "select" || tag == "button";
}

struct Candidate {
    Rml::Element* element;
    FocusRect rect;
};

void collectCandidates(Rml::Element& root, std::vector<Candidate>& candidates) {
    if (isCandidate(root) && root.GetId() != "backdrop" && root.IsVisible(true)) {
        const float width = root.GetOffsetWidth();
        const float height = root.GetOffsetHeight();
        if (width > 1.0f && height > 1.0f) {
            if (!root.HasAttribute("tabindex")) {
                root.SetAttribute("tabindex", 0);
            }
            candidates.push_back({&root, {root.GetAbsoluteLeft(), root.GetAbsoluteTop(), width, height}});
        }
    }

    for (int i = 0; i < root.GetNumChildren(); ++i) {
        if (Rml::Element* child = root.GetChild(i)) {
            collectCandidates(*child, candidates);
        }
    }
}

std::vector<Rml::ElementDocument*> activeDocuments(Rml::Context& context, Rml::ElementDocument* header,
                                                   Rml::ElementDocument* currentScreen,
                                                   Rml::ElementDocument*& lastContentDocument) {
    Rml::ElementDocument* modal = nullptr;
    for (int i = 0; i < context.GetNumDocuments(); ++i) {
        Rml::ElementDocument* document = context.GetDocument(i);
        if (document != nullptr && document->IsModal() && document->IsVisible(true)) {
            modal = document;
        }
    }
    if (modal != nullptr) {
        return {modal};
    }

    Rml::Element* focused = context.GetFocusElement();
    Rml::ElementDocument* focusedDocument = focused != nullptr ? focused->GetOwnerDocument() : nullptr;
    if (focusedDocument != nullptr && focusedDocument != header && focusedDocument->IsVisible(true) &&
        !focusedDocument->IsModal()) {
        lastContentDocument = focusedDocument;
    }
    if (lastContentDocument == nullptr || !lastContentDocument->IsVisible(true)) {
        lastContentDocument = currentScreen != nullptr && currentScreen->IsVisible(true) ? currentScreen : nullptr;
    }

    std::vector<Rml::ElementDocument*> documents;
    if (lastContentDocument != nullptr) {
        documents.push_back(lastContentDocument);
    }
    if (header != nullptr && header->IsVisible(true) && header != lastContentDocument) {
        documents.push_back(header);
    }
    return documents;
}

std::optional<std::size_t> focusedCandidate(const Rml::Element* focused, const std::vector<Candidate>& candidates) {
    for (const Rml::Element* element = focused; element != nullptr; element = element->GetParentNode()) {
        for (std::size_t i = 0; i < candidates.size(); ++i) {
            if (candidates[i].element == element) {
                return i;
            }
        }
    }
    return std::nullopt;
}

void focusCandidate(Candidate& candidate) {
    candidate.element->ScrollIntoView();
    candidate.element->Focus(true);
}

void sendDirectionKey(Rml::Context& context, FocusDirection direction) {
    Rml::Input::KeyIdentifier key = Rml::Input::KI_UP;
    switch (direction) {
    case FocusDirection::Up:
        key = Rml::Input::KI_UP;
        break;
    case FocusDirection::Down:
        key = Rml::Input::KI_DOWN;
        break;
    case FocusDirection::Left:
        key = Rml::Input::KI_LEFT;
        break;
    case FocusDirection::Right:
        key = Rml::Input::KI_RIGHT;
        break;
    }
    context.ProcessKeyDown(key, 0);
    context.ProcessKeyUp(key, 0);
}

} // namespace

bool GamepadNavigation::update(Rml::Context& context, const GamepadButtons& buttons, Clock::time_point now,
                               Rml::ElementDocument* header, Rml::ElementDocument* currentScreen,
                               const std::function<void()>& back) {
    bool changed = false;
    if (buttons.back && !previous_.back) {
        Rml::Element* focused = context.GetFocusElement();
        if (focused != nullptr && isTextControl(*focused)) {
            focused->Blur();
        } else if (back) {
            back();
        }
        changed = true;
    } else {
        const std::optional<FocusDirection> nextDirection = direction(buttons);
        if (nextDirection.has_value()) {
            if (heldDirection_ != nextDirection) {
                heldDirection_ = nextDirection;
                nextRepeat_ = now + kInitialRepeatDelay;
                moveFocus(context, *nextDirection, header, currentScreen);
                changed = true;
            } else if (now >= nextRepeat_) {
                nextRepeat_ = now + kRepeatInterval;
                moveFocus(context, *nextDirection, header, currentScreen);
                changed = true;
            }
        } else {
            heldDirection_.reset();
        }

        if (buttons.confirm && !previous_.confirm) {
            activate(context, header, currentScreen);
            changed = true;
        }
        changed = scroll(context, buttons, now, currentScreen) || changed;
        changed = runCommands(buttons) || changed; // last: a command may change the screen
    }

    previous_ = buttons;
    return changed;
}

bool GamepadNavigation::runCommands(const GamepadButtons& buttons) {
    // One action per press (on the press, not while held).
    const std::pair<bool GamepadButtons::*, std::function<void()> GamepadCommands::*> oneShots[] = {
        {&GamepadButtons::menu, &GamepadCommands::menu},
        {&GamepadButtons::share, &GamepadCommands::notifications},
        {&GamepadButtons::options, &GamepadCommands::settings},
        {&GamepadButtons::search, &GamepadCommands::search},
        {&GamepadButtons::prevScreen, &GamepadCommands::prevScreen},
        {&GamepadButtons::nextScreen, &GamepadCommands::nextScreen},
        {&GamepadButtons::home, &GamepadCommands::home},
        {&GamepadButtons::profile, &GamepadCommands::profile},
    };
    for (const auto& [button, command] : oneShots) {
        if (buttons.*button && !(previous_.*button) && commands_.*command) {
            (commands_.*command)();
            return true; // one command per update: the next may target a screen that no longer exists
        }
    }
    return false;
}

bool GamepadNavigation::scroll(Rml::Context& context, const GamepadButtons& buttons, Clock::time_point now,
                               Rml::ElementDocument* currentScreen) {
    // Right stick: smooth scroll, speed in pixels per second (time based: the loop does not tick at a fixed rate).
    // LT / RT: one page per press, repeated while held.
    const int stick = (buttons.scrollDown ? 1 : 0) - (buttons.scrollUp ? 1 : 0);
    const int page = (buttons.pageDown ? 1 : 0) - (buttons.pageUp ? 1 : 0);
    if (stick == 0) {
        lastScroll_.reset();
    }
    if (page == 0) {
        heldPage_.reset();
    }
    if (stick == 0 && page == 0) {
        return false;
    }

    Rml::Element* target = scrollTarget(context.GetFocusElement(), currentScreen);
    if (target == nullptr) {
        return false;
    }

    float delta = 0.0f;
    if (stick != 0) {
        const auto elapsed = lastScroll_.has_value() ? now - *lastScroll_ : std::chrono::milliseconds(16);
        const float seconds =
            std::min(std::chrono::duration<float>(elapsed).count(), kMaxScrollStep.count());
        delta += static_cast<float>(stick) * kScrollSpeed * seconds;
        lastScroll_ = now;
    }
    if (page != 0 && (heldPage_ != page || now >= nextPageRepeat_)) {
        nextPageRepeat_ = now + (heldPage_ != page ? kInitialRepeatDelay : kPageRepeatInterval);
        heldPage_ = page;
        delta += static_cast<float>(page) * target->GetClientHeight() * kPageFraction;
    }
    if (delta == 0.0f) {
        return stick != 0; // keep the frames coming while the stick is held
    }
    target->SetScrollTop(target->GetScrollTop() + delta);
    return true;
}

void GamepadNavigation::moveFocus(Rml::Context& context, FocusDirection direction, Rml::ElementDocument* header,
                                 Rml::ElementDocument* currentScreen) {
    Rml::Element* focused = context.GetFocusElement();
    if (focused != nullptr && isTextControl(*focused)) {
        sendDirectionKey(context, direction);
        return;
    }

    std::vector<Candidate> candidates;
    for (Rml::ElementDocument* document : activeDocuments(context, header, currentScreen, lastContentDocument_)) {
        if (document != nullptr) {
            collectCandidates(*document, candidates);
        }
    }
    if (candidates.empty()) {
        return;
    }

    std::vector<FocusRect> rects;
    rects.reserve(candidates.size());
    for (const Candidate& candidate : candidates) {
        rects.push_back(candidate.rect);
    }
    const auto current = focusedCandidate(context.GetFocusElement(), candidates);
    const auto target = nextFocusTarget(rects, current, direction);
    if (target.has_value()) {
        focusCandidate(candidates[*target]);
    }
}

void GamepadNavigation::activate(Rml::Context& context, Rml::ElementDocument* header,
                                 Rml::ElementDocument* currentScreen) {
    std::vector<Candidate> candidates;
    for (Rml::ElementDocument* document : activeDocuments(context, header, currentScreen, lastContentDocument_)) {
        if (document != nullptr) {
            collectCandidates(*document, candidates);
        }
    }
    if (candidates.empty()) {
        return;
    }

    const auto current = focusedCandidate(context.GetFocusElement(), candidates);
    if (!current.has_value()) {
        std::vector<FocusRect> rects;
        rects.reserve(candidates.size());
        for (const Candidate& candidate : candidates) {
            rects.push_back(candidate.rect);
        }
        const auto target = nextFocusTarget(rects, std::nullopt, FocusDirection::Down);
        if (target.has_value()) {
            focusCandidate(candidates[*target]);
        }
        return;
    }

    Rml::Element* focused = context.GetFocusElement();
    if (focused != nullptr && isTextControl(*focused)) {
        return;
    }
    focused = candidates[*current].element;
    if (focused->HasAttribute("data-event-click") || focused->GetTagName() == "button") {
        focused->Click();
    }
}

std::optional<FocusDirection> GamepadNavigation::direction(const GamepadButtons& buttons) const {
    if (buttons.up) {
        return FocusDirection::Up;
    }
    if (buttons.down) {
        return FocusDirection::Down;
    }
    if (buttons.left) {
        return FocusDirection::Left;
    }
    if (buttons.right) {
        return FocusDirection::Right;
    }
    return std::nullopt;
}

} // namespace hurbex
