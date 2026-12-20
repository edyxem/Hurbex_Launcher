#include "hurbex/ui/GamepadNavigation.h"

#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Input.h>

#include <utility>
#include <vector>

namespace hurbex {

namespace {

constexpr float kPageFraction = 0.85f; // a page keeps a little of the previous one in sight

bool isTextBox(const Rml::Element& element) {
    const Rml::String& tag = element.GetTagName();
    return tag == "input" || tag == "textarea" || tag == "select";
}

bool isSlider(const Rml::Element& element) {
    return element.GetTagName() == "input" && element.GetAttribute<Rml::String>("type", "") == "range";
}

bool isControl(const Rml::Element& element) {
    return element.HasAttribute("data-event-click") || isTextBox(element) || element.GetTagName() == "button";
}

struct Control {
    Rml::Element* element;
    FocusRect rect;
};

void collect(Rml::Element& element, std::vector<Control>& controls) {
    if (!element.IsVisible(true)) {
        return;
    }
    if (isControl(element) && element.GetId() != "backdrop") {
        const float width = element.GetOffsetWidth();
        const float height = element.GetOffsetHeight();
        if (width > 1.0f && height > 1.0f) {
            controls.push_back({&element, {element.GetAbsoluteLeft(), element.GetAbsoluteTop(), width, height}});
        }
    }
    for (int i = 0; i < element.GetNumChildren(); ++i) {
        if (Rml::Element* child = element.GetChild(i)) {
            collect(*child, controls);
        }
    }
}

Rml::ElementDocument* openDialog(Rml::Context& context) {
    Rml::ElementDocument* dialog = nullptr;
    for (int i = 0; i < context.GetNumDocuments(); ++i) {
        Rml::ElementDocument* document = context.GetDocument(i);
        if (document != nullptr && document->IsModal() && document->IsVisible(true)) {
            dialog = document; // the last one is in front
        }
    }
    return dialog;
}

// The control holding the focus (or holding the focused element inside it), if any.
std::optional<std::size_t> focusedControl(const Rml::Element* focused, const std::vector<Control>& controls) {
    for (const Rml::Element* element = focused; element != nullptr; element = element->GetParentNode()) {
        for (std::size_t i = 0; i < controls.size(); ++i) {
            if (controls[i].element == element) {
                return i;
            }
        }
    }
    return std::nullopt;
}

bool canScroll(Rml::Element& element) {
    const auto overflow = element.GetComputedValues().overflow_y();
    return (overflow == Rml::Style::Overflow::Auto || overflow == Rml::Style::Overflow::Scroll) &&
           element.GetScrollHeight() > element.GetClientHeight() + 1.0f && element.IsVisible(true);
}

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

} // namespace

bool GamepadNavigation::dialogOpen(Rml::Context& context) { return openDialog(context) != nullptr; }

void GamepadNavigation::showButtons(Rml::Context& context, bool gamepad, bool playstation) {
    for (int i = 0; i < context.GetNumDocuments(); ++i) {
        if (Rml::ElementDocument* document = context.GetDocument(i)) {
            document->SetClass("pad", gamepad);
            document->SetClass("ps", gamepad && playstation);
        }
    }
}

bool GamepadNavigation::inside(const Rml::Element* element, const Rml::Element* container) {
    for (; element != nullptr && container != nullptr; element = element->GetParentNode()) {
        if (element == container) {
            return true;
        }
    }
    return false;
}

bool GamepadNavigation::pressFirst(Rml::Element& scope) {
    std::vector<Control> controls;
    collect(scope, controls);
    std::vector<FocusRect> rects;
    for (const Control& control : controls) {
        rects.push_back(control.rect);
    }
    if (const auto first = nextFocusTarget(rects, std::nullopt, FocusDirection::Down)) {
        controls[*first].element->Click();
        return true;
    }
    return false;
}

bool GamepadNavigation::cycleTabs(Rml::ElementDocument* screen, int step) {
    if (screen == nullptr) {
        return false;
    }
    Rml::ElementList groups;
    screen->GetElementsByClassName(groups, "pad-tabs");
    for (Rml::Element* group : groups) {
        if (!group->IsVisible(true)) {
            continue;
        }
        std::vector<Rml::Element*> tabs;
        int shown = -1;
        for (int i = 0; i < group->GetNumChildren(); ++i) {
            Rml::Element* child = group->GetChild(i);
            if (child != nullptr && child->HasAttribute("data-event-click") && child->IsVisible(true)) {
                if (child->IsClassSet("active")) {
                    shown = static_cast<int>(tabs.size());
                }
                tabs.push_back(child);
            }
        }
        const int count = static_cast<int>(tabs.size());
        if (count < 2) {
            continue;
        }
        const int next = shown < 0 ? 0 : ((shown + step) % count + count) % count;
        tabs[static_cast<std::size_t>(next)]->Click();
        return true;
    }
    return false;
}

bool GamepadNavigation::move(Rml::Context& context, FocusDirection direction, Rml::ElementDocument* header,
                             Rml::ElementDocument* screen, Rml::Element* scope) {
    Rml::Element* focused = context.GetFocusElement();
    if (focused != nullptr && isSlider(*focused) &&
        (direction == FocusDirection::Left || direction == FocusDirection::Right)) {
        // A slider (the volume): left and right move it; up and down leave it.
        const auto key = direction == FocusDirection::Left ? Rml::Input::KI_LEFT : Rml::Input::KI_RIGHT;
        context.ProcessKeyDown(key, 0);
        context.ProcessKeyUp(key, 0);
        return true;
    }
    // A text box keeps no arrow: a controller cannot type, so the arrows go to the next control.

    // Which documents: an open dialog alone; else the one holding the focus (a panel over the
    // screen) or the screen, and the header.
    std::vector<Rml::ElementDocument*> documents;
    if (scope != nullptr) {
        // only the controls of the scope (collected below)
    } else if (Rml::ElementDocument* dialog = openDialog(context)) {
        documents.push_back(dialog);
    } else {
        Rml::ElementDocument* owner = focused != nullptr ? focused->GetOwnerDocument() : nullptr;
        if (owner != nullptr && owner != header && owner->IsVisible(true)) {
            lastDocument_ = owner;
        }
        if (lastDocument_ == nullptr || !lastDocument_->IsVisible(true)) {
            lastDocument_ = screen;
        }
        if (lastDocument_ != nullptr) {
            documents.push_back(lastDocument_);
        }
        // A document that covers the others (session recap, notifications: data-gamepad-exclusive)
        // keeps the controller: the header behind it cannot be reached.
        const bool alone = lastDocument_ != nullptr && lastDocument_->HasAttribute("data-gamepad-exclusive");
        if (!alone && header != nullptr && header != lastDocument_ && header->IsVisible(true)) {
            documents.push_back(header);
        }
    }

    std::vector<Control> controls;
    if (scope != nullptr) {
        collect(*scope, controls);
    }
    for (Rml::ElementDocument* document : documents) {
        collect(*document, controls);
    }
    if (controls.empty()) {
        return false;
    }
    std::vector<FocusRect> rects;
    rects.reserve(controls.size());
    for (const Control& control : controls) {
        rects.push_back(control.rect);
    }
    const auto from = focusedControl(focused, controls);
    if (!from) {
        // Nothing chosen yet on this screen: start in its own content. The header is above it, so
        // the first control found would be the logo, which goes back Home.
        std::vector<Control> own;
        std::vector<FocusRect> ownRects;
        for (const Control& control : controls) {
            if (control.element->GetOwnerDocument() != header) {
                own.push_back(control);
                ownRects.push_back(control.rect);
            }
        }
        if (!own.empty()) {
            controls = std::move(own);
            rects = std::move(ownRects);
        }
    }
    if (const auto target = nextFocusTarget(rects, from, direction)) {
        choose(*controls[*target].element);
        return true;
    }
    return false;
}

void GamepadNavigation::choose(Rml::Element& element) {
    element.ScrollIntoView(Rml::ScrollIntoViewOptions(Rml::ScrollAlignment::Nearest));
    if (Rml::Element* previous = ringed_.get()) {
        previous->SetClass("pad-focus", false);
    }
    element.SetClass("pad-focus", true); // the glass edge, only while it has the focus (base.rcss)
    ringed_ = element.GetObserverPtr();
    element.Focus();
}

bool GamepadNavigation::press(Rml::Context& context) {
    Rml::Element* focused = context.GetFocusElement();
    if (focused == nullptr || focused->GetOwnerDocument() == focused) {
        return false; // nothing focused but the screen itself
    }
    if (isTextBox(*focused)) {
        return false; // Enter belongs to the box
    }
    for (Rml::Element* element = focused; element != nullptr; element = element->GetParentNode()) {
        if (element->HasAttribute("data-event-click") || element->GetTagName() == "button") {
            element->Click();
            return true;
        }
    }
    return false;
}

bool GamepadNavigation::scroll(Rml::Context& context, Rml::ElementDocument* screen, float pixels, int pages) {
    Rml::Element* target = nullptr;
    for (Rml::Element* element = context.GetFocusElement(); element != nullptr; element = element->GetParentNode()) {
        if (canScroll(*element)) {
            target = element;
            break;
        }
    }
    if (target == nullptr) {
        Rml::Element* root = openDialog(context);
        if (root == nullptr) {
            root = screen;
        }
        target = root != nullptr ? largestScrollable(*root) : nullptr;
    }
    if (target == nullptr) {
        return false;
    }
    const float delta = pixels + static_cast<float>(pages) * target->GetClientHeight() * kPageFraction;
    target->SetScrollTop(target->GetScrollTop() + delta);
    return true;
}

} // namespace hurbex
