// HomeViewModel, the part about the "Random" dice: it moves the selection like a wheel, then the chosen
// card glows. The class and its data are in HomeViewModel.h; the rules of the roll in ui/logic.
#include "hurbex/ui/HomeViewModel.h"

namespace hurbex {

void HomeViewModel::onRoll(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { rollDice(); }

void HomeViewModel::rollDice() {
    const int count = static_cast<int>(games_.size());
    const int moves = diceMoves(count, static_cast<unsigned>(random_()));
    if (rolling_ || moves == 0) {
        return;
    }
    closeMenu();
    closeSortMenu();
    picked_ = false;
    playSound("ui/dice.wav");
    model_.DirtyVariable("picked");
    const int ticket = ++rollTicket_;
    if (view_ == nullptr || animationLevel_ == AnimationLevel::None) {
        // Nothing moves on screen: the dice gives its answer at once, without glow nor message
        // (no frame would come to take them away).
        select((selected_ + moves) % count);
        return;
    }
    // The dice icon spins during the whole roll (home.rcss): frames keep coming, so each
    // move happens on time.
    rolling_ = true;
    model_.DirtyVariable("rolling");
    for (int move = 1; move <= moves; ++move) {
        view_->later(static_cast<float>(diceMoveTime(move, moves)), [this, ticket, move, moves] {
            if (ticket != rollTicket_ || games_.empty()) {
                return; // a newer roll, or the list changed meanwhile
            }
            select((selected_ + 1) % static_cast<int>(games_.size()));
            if (move == moves) {
                diceDone();
            }
        });
    }
}

void HomeViewModel::diceDone() {
    // The chosen card glows twice (home.rcss) and a message says which game it is.
    rolling_ = false;
    picked_ = true;
    model_.DirtyVariable("rolling");
    model_.DirtyVariable("picked");
    playSound("ui/enter.wav");
    showToast(tr_.tr("home.dice_chose") + " " + current_.name + tr_.tr("home.dice_enjoy"));
    const int ticket = rollTicket_;
    if (view_ != nullptr) {
        view_->later(2.2F, [this, ticket] {
            if (ticket == rollTicket_ && picked_) {
                picked_ = false;
                model_.DirtyVariable("picked");
            }
        });
    }
}

} // namespace hurbex
