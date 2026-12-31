#include "hurbex/ui/ScreenHost.h"

#include <RmlUi/Core/ElementDocument.h>

namespace hurbex {

ScreenHost::ScreenHost(Rml::ElementDocument* header) : header_(header) {}

void ScreenHost::add(Screen screen, Rml::ElementDocument* document) {
    documents_[static_cast<std::size_t>(screen)] = document;
    if (document != nullptr && screen != current_) {
        document->Hide();
    }
}

Rml::ElementDocument* ScreenHost::document(Screen screen) const { return documents_[static_cast<std::size_t>(screen)]; }

void ScreenHost::focusCurrent() const {
    if (Rml::ElementDocument* screen = document(current_)) {
        screen->Focus();
    }
}

std::function<void(bool)> ScreenHost::dialog(Rml::ElementDocument* document, Motion::Entrance entrance, Over over) {
    if (document == nullptr) {
        return [](bool) {};
    }
    document->Hide();
    return [this, document, entrance, over](bool visible) {
        if (visible) {
            document->Show(over == Over::Modal ? Rml::ModalFlag::Modal : Rml::ModalFlag::None, Rml::FocusFlag::Document);
            if (motion_ != nullptr) {
                motion_->enter(*document, entrance);
            }
        } else {
            document->Hide();
            focusCurrent();
        }
    };
}

void ScreenHost::show(Screen screen) {
    Rml::ElementDocument* next = document(screen);
    if (next == nullptr) {
        return; // screen not built: stay where we are
    }
    for (std::size_t i = 0; i < documents_.size(); ++i) {
        if (documents_[i] != nullptr && documents_[i] != next) {
            documents_[i]->Hide();
        }
    }
    next->Show(Rml::ModalFlag::None, Rml::FocusFlag::Document);
    // The header is shown above the tab screens only (Home, Stats); the other pages have
    // their own "Back" pill (Screen.h).
    if (header_ != nullptr) {
        if (!showsHeader(screen)) {
            header_->Hide();
        } else {
            header_->Show(Rml::ModalFlag::None, Rml::FocusFlag::None);
            header_->PullToFront();
        }
    }
    next->Focus();
    const bool changed = screen != current_;
    current_ = screen;
    if (changed && motion_ != nullptr) {
        motion_->enter(*next, Motion::Entrance::Page);
    }
    if (changed) {
        for (const auto& listener : listeners_) {
            listener(screen);
        }
    }
}

void ScreenHost::openGame(const GameId& id) {
    if (gameOpener_) {
        gameOpener_(id);
    }
    show(Screen::Game);
}

void ScreenHost::onScreenChanged(std::function<void(Screen)> listener) { listeners_.push_back(std::move(listener)); }

} // namespace hurbex
