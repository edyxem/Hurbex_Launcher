// HomeViewModel, the part about moving a card with the mouse to change the order of the games ("My
// layout"). The class and its data are in HomeViewModel.h; the movement itself in HomeView.cpp.
#include "hurbex/ui/HomeViewModel.h"

#include <functional>
#include <utility>

namespace hurbex {
namespace {

int argIndex(const Rml::VariantList& args) { return args.empty() ? -1 : args[0].Get<int>(-1); }

} // namespace

void HomeViewModel::onDragStart(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    closeMenu();
    dragFrom_ = canDrag_ ? argIndex(args) : -1;
    if (dragFrom_ >= 0 && !settling_) {
        settling_ = true; // no card transition from now until the cards are back in place
        model_.DirtyVariable("settling");
    }
}

void HomeViewModel::onDragOver(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    // The card under the mouse is outlined (drag_over(-1) when the mouse leaves a card).
    const int target = dragFrom_ < 0 ? -1 : argIndex(args);
    if (target != dropTarget_) {
        dropTarget_ = target == dragFrom_ ? -1 : target;
        model_.DirtyVariable("drop_target");
    }
}

void HomeViewModel::onDragDrop(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const int target = argIndex(args);
    const int from = dragFrom_;
    dragFrom_ = -1;
    dropTarget_ = -1;
    model_.DirtyVariable("drop_target");
    if (from < 0 || target < 0 || from == target || from >= static_cast<int>(list_.size()) ||
        target >= static_cast<int>(list_.size())) {
        return;
    }
    // Applied at the end of the drag (onDragEnd), which comes right after the drop.
    pendingMove_ = std::make_pair(list_[static_cast<std::size_t>(from)].id, list_[static_cast<std::size_t>(target)].id);
}

void HomeViewModel::onDragEnd(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    dragFrom_ = -1;
    if (dropTarget_ != -1) {
        dropTarget_ = -1;
        model_.DirtyVariable("drop_target");
    }
    // The new order (when the card was dropped on another one), then the card transitions back
    // on. The view runs both after the next update and makes every card glide to its place.
    std::function<void()> reorder;
    if (pendingMove_) {
        reorder = [this, move = *pendingMove_] {
            library_.moveToPlaceOf(move.first, move.second);
            playSound("ui/arrange.wav");
            rebuildList(move.first); // the moved game stays selected, at its new place
        };
        pendingMove_.reset();
    }
    const auto settled = [this] {
        if (settling_) {
            settling_ = false;
            model_.DirtyVariable("settling");
        }
    };
    if (view_ != nullptr) {
        view_->glideAfterDrop(std::move(reorder), settled);
    } else {
        if (reorder) {
            reorder();
        }
        settled();
    }
}

} // namespace hurbex
