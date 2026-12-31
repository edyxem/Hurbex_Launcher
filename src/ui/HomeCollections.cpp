// HomeViewModel, the part about the collections (the chips above the games) and the right-click menu of
// a game. The class and its data are in HomeViewModel.h; the other parts in HomeViewModel.cpp.
#include "hurbex/ui/HomeViewModel.h"

#include <RmlUi/Core/Event.h>
#include <RmlUi/Core/Input.h>

#include <algorithm>

namespace hurbex {

// ---------- Collections ----------

void HomeViewModel::readCollections() {
    chips_.clear();
    if (storage_ != nullptr) {
        for (const auto& c : storage_->collections()) {
            chips_.push_back(FilterChipVM{toKey(HomeFilter{HomeFilterKind::Collection, c.id}), c.name});
        }
    }
    hiddenCount_ = static_cast<int>(library_.games({.showHidden = true}).size());
    // The chosen collection was deleted, or nothing is hidden any more: back to All.
    const bool gone = (filter_.kind == HomeFilterKind::Collection &&
                       std::ranges::find(chips_, toKey(filter_), &FilterChipVM::key) == chips_.end()) ||
                      (filter_.kind == HomeFilterKind::Hidden && hiddenCount_ == 0);
    if (gone) {
        filter_ = {};
        filterKey_ = "all";
    }
}

void HomeViewModel::onStartNewCollection(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    if (storage_ == nullptr) {
        return;
    }
    addingCollection_ = true;
    model_.DirtyVariable("adding_collection");
    if (view_ != nullptr) {
        view_->focusNewCollection();
    }
}

void HomeViewModel::stopAddingCollection() {
    if (!addingCollection_) {
        return;
    }
    addingCollection_ = false;
    newName_.clear();
    model_.DirtyVariable("adding_collection");
    model_.DirtyVariable("new_name");
}

void HomeViewModel::createCollection() {
    // The box sends a change event at every letter: the collection is created on Enter only.
    Rml::String name = newName_;
    while (!name.empty() && name.back() == ' ') {
        name.pop_back();
    }
    stopAddingCollection();
    if (name.empty() || storage_ == nullptr) {
        return;
    }
    const auto created = storage_->createCollection(name);
    readCollections();
    setFilter(HomeFilter{HomeFilterKind::Collection, created.id});
}

void HomeViewModel::onDeleteCollection(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    // Two clicks: the first one asks "Delete?", the second deletes the list (the games stay).
    const Rml::String key = args.empty() ? Rml::String() : args[0].Get<Rml::String>();
    const HomeFilter filter = parseHomeFilter(key);
    if (filter.kind != HomeFilterKind::Collection || storage_ == nullptr) {
        return;
    }
    if (confirmDelete_ != key) {
        confirmDelete_ = key;
        model_.DirtyVariable("confirm_delete");
        return;
    }
    confirmDelete_.clear();
    storage_->deleteCollection(filter.collection);
    readCollections(); // the filter goes back to All
    setFilter(filter_);
}

void HomeViewModel::onNewCollectionKey(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args) {
    const int key = args.empty() ? Rml::Input::KI_UNKNOWN : args[0].Get<int>(Rml::Input::KI_UNKNOWN);
    if (key == Rml::Input::KI_ESCAPE) {
        stopAddingCollection();
        event.StopPropagation();
    } else if (key == Rml::Input::KI_RETURN || key == Rml::Input::KI_NUMPADENTER) {
        createCollection();
        event.StopPropagation();
    }
}

// ---------- The menu of a game ----------

void HomeViewModel::onCardMouse(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args) {
    // card_mouse(i, ev.button, ev.mouse_x, ev.mouse_y): button 1 is the right button.
    if (args.size() < 4 || args[1].Get<int>(0) != 1) {
        return;
    }
    const int index = args[0].Get<int>(-1);
    if (index < 0 || index >= static_cast<int>(list_.size())) {
        return;
    }
    select(index);
    openMenu(index, args[2].Get<float>(0.0F), args[3].Get<float>(0.0F), false);
    event.StopPropagation(); // the body would close it at once
}

void HomeViewModel::openMenu(int index, float x, float y, bool atSelectedCard) {
    menuGame_ = list_[static_cast<std::size_t>(index)];
    menuName_ = menuGame_.name;
    menuFavorite_ = menuGame_.favorite;
    menuHidden_ = menuGame_.hidden;
    menuFriendsHidden_ = friendsOn_ && library_.isHiddenFromFriends(menuGame_.id);
    menuHasFolder_ = !menuGame_.installDir.empty() && openFolder_ != nullptr;
    menuCollections_.clear();
    menuCollectionIds_.clear();
    if (storage_ != nullptr) {
        for (const auto& c : storage_->collections()) {
            const auto members = storage_->gamesInCollection(c.id);
            menuCollections_.push_back(MenuCollectionVM{static_cast<int>(menuCollections_.size()), c.name,
                                                        std::ranges::find(members, menuGame_.id) != members.end()});
            menuCollectionIds_.push_back(c.id);
        }
    }
    menuOpen_ = true;
    playSound("ui/open.ogg");
    model_.DirtyAllVariables();
    if (view_ != nullptr) {
        view_->placeMenu(x, y, atSelectedCard);
    }
}

void HomeViewModel::closeMenu() {
    if (!menuOpen_) {
        return;
    }
    menuOpen_ = false;
    model_.DirtyVariable("menu_open");
}

void HomeViewModel::onMenuAction(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const Rml::String action = args.empty() ? Rml::String() : args[0].Get<Rml::String>();
    const Game game = menuGame_;
    closeMenu();
    if (action == "play") {
        const auto it = std::ranges::find(list_, game.id, &Game::id);
        if (it != list_.end()) {
            play(static_cast<int>(it - list_.begin()));
        }
    } else if (action == "page") {
        if (navigator_ != nullptr) {
            navigator_->openGame(game.id);
        }
    } else if (action == "favorite") {
        library_.setFavorite(game.id, !game.favorite);
        rebuildList(current_.id);
    } else if (action == "hide") {
        playSound("ui/switch.wav");
        library_.setHidden(game.id, !game.hidden);
        refresh(); // the game leaves (or comes back to) the list, the "Hidden" count changes
    } else if (action == "friends") {
        playSound("ui/switch.wav");
        const bool hide = !library_.isHiddenFromFriends(game.id);
        library_.setHiddenFromFriends(game.id, hide);
        Rml::String said = tr_.tr(hide ? "home.friends_hidden_done" : "home.friends_shown_done");
        said.replace(said.find("{game}"), 6, menuName_);
        showToast(said); // nothing else changes on the player's own screen
    } else if (action == "folder") {
        if (openFolder_ && !game.installDir.empty()) {
            openFolder_(game.installDir);
        }
    }
}

void HomeViewModel::onMenuCollection(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    // The menu stays open: several collections can be ticked in a row.
    const int i = args.empty() ? -1 : args[0].Get<int>(-1);
    if (i < 0 || i >= static_cast<int>(menuCollections_.size()) || storage_ == nullptr) {
        return;
    }
    auto& line = menuCollections_[static_cast<std::size_t>(i)];
    const auto id = menuCollectionIds_[static_cast<std::size_t>(i)];
    if (line.member) {
        storage_->removeFromCollection(id, menuGame_.id);
    } else {
        storage_->addToCollection(id, menuGame_.id);
    }
    line.member = !line.member;
    playSound("ui/switch.wav");
    model_.DirtyVariable("menu_collections");
    if (filter_.kind == HomeFilterKind::Collection) {
        rebuildList(current_.id); // the shown collection changed
    }
}

} // namespace hurbex
