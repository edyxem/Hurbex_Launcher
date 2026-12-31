#include "hurbex/ui/AccountViewModel.h"

#include "hurbex/core/FriendsRules.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/SystemInterface.h>

#include <algorithm>
#include <string_view>
#include <utility>

namespace hurbex {

AccountViewModel::AccountViewModel(const Translator& tr, AccountActions actions)
    : tr_(tr), actions_(std::move(actions)) {}

bool AccountViewModel::bind(Rml::Context& context, const char* model) {
    // The model of the screen, one per document: every name here starts with "account_".
    Rml::DataModelConstructor ctor = context.GetDataModel(model);
    if (!ctor) {
        return false;
    }
    ctor.Bind("account_step", &step_);
    ctor.Bind("account_email", &email_);
    ctor.Bind("account_password", &password_);
    ctor.Bind("account_code", &code_);
    ctor.Bind("account_error", &error_);
    ctor.Bind("account_notice", &notice_);
    ctor.Bind("account_signed_in_as", &signedInAs_);
    ctor.Bind("account_busy", &busy_);
    ctor.Bind("account_intro", &intro_);
    ctor.Bind("account_sharing", &sharing_);
    ctor.Bind("account_can_share", &canShare_);
    ctor.Bind("account_library_shown", &shown_.library);
    ctor.Bind("account_figures_shown", &shown_.figures);
    ctor.Bind("account_shown_error", &shownError_);
    ctor.BindEventCallback("account_show_library", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
        show({.library = !args.empty() && args[0].Get<bool>(), .figures = shown_.figures});
    });
    ctor.BindEventCallback("account_show_figures", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
        show({.library = shown_.library, .figures = !args.empty() && args[0].Get<bool>()});
    });
    inSettings_ = std::string_view(model) == "settings";
    if (inSettings_) { // not in the welcome screen: nothing to unblock or delete there
        ctor.Bind("account_blocked", &blockedNames_); // std::vector<Rml::String>: declared by SettingsViewModel
        ctor.Bind("account_blocked_error", &blockedError_);
        ctor.Bind("account_hidden_games", &hiddenNames_);
        ctor.Bind("account_page_on", &pageOn_);
        ctor.Bind("account_page_busy", &pageBusy_);
        ctor.Bind("account_page_copied", &pageCopied_);
        ctor.Bind("account_page_error", &pageError_);
        ctor.BindEventCallback("account_toggle_page", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { togglePage(); });
        ctor.BindEventCallback("account_copy_page", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { copyPage(); });
        ctor.BindEventCallback("account_show_game", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
            const int index = args.empty() ? -1 : args[0].Get<int>(-1);
            if (index >= 0 && index < static_cast<int>(hiddenGames_.size()) && actions_.showGame) {
                actions_.showGame(std::string(hiddenGames_[static_cast<std::size_t>(index)].id));
                readHiddenGames();
                changed();
            }
        });
        ctor.Bind("account_delete_asked", &deleteAsked_);
        ctor.Bind("account_deleting", &deleting_);
        ctor.Bind("account_delete_error", &deleteError_);
        ctor.BindEventCallback("account_unblock", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
            unblock(args.empty() ? -1 : args[0].Get<int>(-1));
        });
        ctor.BindEventCallback("account_delete_ask", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
            if (!deleting_) {
                deleteAsked_ = !args.empty() && args[0].Get<bool>();
                deleteError_.clear();
                changed();
            }
        });
        ctor.BindEventCallback("account_delete_now", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { deleteAccount(); });
    }
    discord_ = static_cast<bool>(actions_.discord);
    ctor.Bind("account_discord", &discord_);
    ctor.Bind("account_from_discord", &fromDiscord_);
    ctor.BindEventCallback("account_start_discord", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { startDiscord(); });
    ctor.Bind("account_name_state", &nameState_);
    ctor.Bind("account_name", &name_);
    ctor.Bind("account_name_editing", &nameEditing_);
    ctor.Bind("account_name_error", &nameError_);
    ctor.Bind("account_wanted", &wanted_);
    ctor.Bind("account_wanted_hint", &wantedHint_);
    ctor.Bind("account_wanted_sharing", &wantedSharing_);
    ctor.BindEventCallback("account_name_edit", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
        nameEditing_ = args.empty() || args[0].Get<bool>();
        wanted_ = nameEditing_ ? name_ : Rml::String();
        wantedSharing_ = sharing_;
        nameError_.clear();
        changed();
        if (nameEditing_ && onNameAsked_) {
            onNameAsked_();
        }
    });
    ctor.BindEventCallback("account_name_save", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { saveName(); });
    ctor.BindEventCallback("account_name_typed", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
        if (!args.empty() && args[0].Get<bool>()) {
            saveName();
        }
    });
    ctor.BindEventCallback("account_wanted_toggle_sharing", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        wantedSharing_ = !wantedSharing_;
        model_.DirtyVariable("account_wanted_sharing");
    });
    ctor.BindEventCallback("account_toggle_sharing", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        if (canShare_ && actions_.setSharing) {
            actions_.setSharing(!sharing_);
            refresh();
        }
    });
    ctor.BindEventCallback("account_go_step", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
        if (!args.empty() && !busy_) {
            go(args[0].Get<Rml::String>());
        }
    });
    ctor.BindEventCallback("account_submit", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { submit(); });
    // In a text box: Enter sends the form ("linebreak" of RmlUi's change event).
    ctor.BindEventCallback("account_typed", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
        if (!args.empty() && args[0].Get<bool>()) {
            submit();
        }
    });
    ctor.BindEventCallback("account_resend", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { resend(); });
    ctor.BindEventCallback("account_sign_out", [this](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
        if (actions_.signOut) {
            actions_.signOut();
        }
        refresh();
    });
    model_ = ctor.GetModelHandle();
    refresh();
    return true;
}

void AccountViewModel::changed() {
    if (!model_) {
        return;
    }
    for (const char* name : {"account_step", "account_email", "account_password", "account_code",
                             "account_error", "account_notice", "account_signed_in_as", "account_busy", "account_sharing", "account_can_share", "account_intro",
                             "account_name_state", "account_name", "account_name_editing", "account_name_error", "account_wanted",
                             "account_wanted_hint", "account_wanted_sharing", "account_from_discord",
                             "account_library_shown", "account_figures_shown", "account_shown_error"}) {
        model_.DirtyVariable(name);
    }
    if (inSettings_) {
        for (const char* name : {"account_hidden_games", "account_page_on", "account_page_busy", "account_page_copied", "account_page_error", "account_blocked", "account_blocked_error", "account_delete_asked", "account_deleting", "account_delete_error"}) {
            model_.DirtyVariable(name);
        }
    }
}

void AccountViewModel::refresh() {
    signedInAs_ = actions_.email ? actions_.email() : std::string();
    intro_ = intro();
    password_.clear();
    const bool justSignedIn = !signedInAs_.empty() && step_ != "in";
    if (!signedInAs_.empty()) {
        step_ = "in";
        email_.clear();
        code_.clear();
        error_.clear();
        notice_.clear();
    } else if (step_ == "in") {
        step_ = "signin";
    }
    nameEditing_ = false;
    wanted_.clear();
    nameError_.clear();
    shownError_.clear();
    pageError_.clear();
    pageCopied_ = false;
    blockedError_.clear();
    deleteAsked_ = deleteAsked_ && deleting_; // left and opened again: asked again
    deleteError_.clear();
    wantedSharing_ = true;
    readHiddenGames();
    refreshIdentity();
    changed();
    if (justSignedIn && onSignedIn_) {
        onSignedIn_();
    }
}

void AccountViewModel::readHiddenGames() {
    hiddenGames_ = inSettings_ && actions_.hiddenGames ? actions_.hiddenGames() : std::vector<HiddenGame>{};
    hiddenNames_.clear();
    for (const auto& game : hiddenGames_) {
        hiddenNames_.push_back(game.name);
    }
}

void AccountViewModel::refreshIdentity() {
    const auto sharing = actions_.sharing ? actions_.sharing() : std::nullopt;
    const bool canShare = sharing.has_value();
    const bool isSharing = sharing.value_or(true);
    const ShownToFriends shown = canShare && actions_.shown ? actions_.shown() : ShownToFriends{};
    const std::string page = canShare && actions_.page ? actions_.page() : std::string();
    const auto blocked = canShare && actions_.blocked ? actions_.blocked() : std::vector<BlockedPlayer>{};
    const bool sameBlocked = std::ranges::equal(blocked, blocked_, {}, &BlockedPlayer::id, &BlockedPlayer::id);
    const auto who = step_ == "in" && actions_.identity ? actions_.identity() : AccountIdentity{};
    const char* state = "";
    if (step_ == "in") {
        switch (who.state) {
        case AccountIdentity::State::Connecting: state = "connecting"; break;
        case AccountIdentity::State::Offline: state = "offline"; break;
        case AccountIdentity::State::Needed: state = "needed"; break;
        case AccountIdentity::State::Chosen: state = "chosen"; break;
        }
    }
    if (state == nameState_ && who.name == name_ && canShare == canShare_ && isSharing == sharing_ && shown == shown_ && page == page_ && sameBlocked) {
        return; // asked every few seconds: nothing is drawn again for the same answer
    }
    const bool asked = state == std::string_view("needed") && nameState_ != "needed";
    if (asked) {
        wantedHint_ = actions_.suggestName ? actions_.suggestName(false) : std::string();
    }
    nameState_ = state;
    name_ = who.name;
    fromDiscord_ = who.fromDiscord;
    canShare_ = canShare;
    sharing_ = isSharing;
    shown_ = shown;
    pageCopied_ = pageCopied_ && page == page_;
    page_ = page;
    pageOn_ = !page_.empty();
    blocked_ = blocked;
    blockedNames_.clear();
    for (const auto& player : blocked_) {
        blockedNames_.push_back(player.name);
    }
    changed();
    if (asked && onNameAsked_) {
        onNameAsked_();
    }
}

void AccountViewModel::togglePage() {
    if (!canShare_ || !actions_.setPage || pageBusy_) {
        return;
    }
    pageError_.clear();
    pageBusy_ = true; // nothing changes before the server's answer: only it knows the link
    actions_.setPage(!pageOn_, [this](const std::string& error) {
        pageBusy_ = false;
        pageError_ = onlineError(error);
        refreshIdentity();
        changed();
    });
    changed();
}

void AccountViewModel::copyPage() {
    if (pageOn_) {
        Rml::GetSystemInterface()->SetClipboardText(pageLink(page_));
        pageCopied_ = true;
        changed();
    }
}

void AccountViewModel::show(ShownToFriends wanted) {
    if (!canShare_ || !actions_.setShown || wanted == shown_) {
        return;
    }
    shownError_.clear();
    actions_.setShown(wanted, [this](const std::string& error) {
        shownError_ = onlineError(error);
        refreshIdentity();
        changed();
    });
    refreshIdentity(); // at once; it comes back if the server refuses
    changed();
}

std::string AccountViewModel::onlineError(const std::string& error) const {
    return error.empty() ? std::string() : tr_.tr(error == "offline" ? "account.error_offline" : "friends." + error);
}

void AccountViewModel::unblock(int index) {
    if (index < 0 || index >= static_cast<int>(blocked_.size()) || !actions_.unblock) {
        return;
    }
    blockedError_.clear();
    const FriendId who = blocked_[static_cast<std::size_t>(index)].id; // a copy: the list changes under it
    actions_.unblock(who, [this](const std::string& error) {
        blockedError_ = onlineError(error);
        refreshIdentity();
        changed();
    });
}

void AccountViewModel::deleteAccount() {
    if (!deleteAsked_ || deleting_ || !actions_.deleteAccount) {
        return;
    }
    deleting_ = true;
    deleteError_.clear();
    changed();
    actions_.deleteAccount([this](const std::string& error) {
        deleting_ = false;
        if (error.empty()) {
            deleteAsked_ = false;
            refresh(); // signed out
            notice_ = tr_.tr("account.deleted");
        } else {
            deleteError_ = onlineError(error);
        }
        changed();
    });
}

// Nothing typed: the suggested name is taken, with other digits as long as somebody has it.
void AccountViewModel::saveName() {
    const std::string typed = cleanPlayerName(wanted_);
    if (busy_ || !actions_.chooseName) {
        return;
    }
    if (nameEditing_ && (typed.empty() || typed == name_)) { // nothing to change
        nameEditing_ = false;
        nameError_.clear();
        changed();
        return;
    }
    const std::string name = typed.empty() ? std::string(wantedHint_) : typed;
    if (!validPlayerName(name)) {
        nameError_ = tr_.tr("friends.name_bad");
        changed();
        return;
    }
    busy_ = true;
    nameError_.clear();
    changed();
    sendName(name, typed.empty(), 4);
}

void AccountViewModel::sendName(const std::string& name, bool suggested, int triesLeft) {
    actions_.chooseName(name, wantedSharing_, [this, suggested, triesLeft, number = ++request_](const std::string& error) {
        if (number != request_) {
            return;
        }
        if (error == "name_taken" && suggested && triesLeft > 0 && actions_.suggestName) {
            sendName(actions_.suggestName(true), true, triesLeft - 1);
            return;
        }
        busy_ = false;
        if (error.empty()) {
            nameEditing_ = false;
            wanted_.clear();
        } else {
            nameError_ = tr_.tr(error == "offline" ? "account.error_offline" : "friends." + error);
        }
        refreshIdentity();
        changed();
        if (error.empty() && onNamed_) {
            onNamed_();
        }
    });
}

std::string AccountViewModel::intro() const {
    const auto& from = actions_.friendsFrom;
    if (from.empty()) {
        return tr_.tr("account.intro");
    }
    std::string names; // "Discord, Steam and Epic Games"
    for (std::size_t i = 0; i < from.size(); ++i) {
        names += (i == 0 ? "" : i + 1 == from.size() ? " " + tr_.tr("account.and") + " " : ", ") + from[i];
    }
    std::string text = tr_.tr("account.intro_friends");
    if (const auto at = text.find("{stores}"); at != std::string::npos) {
        text.replace(at, 8, names);
    }
    return text;
}

void AccountViewModel::showSignUp() {
    if (step_ != "in" && !busy_) {
        go("signup");
    }
}

void AccountViewModel::startDiscord() {
    if (busy_ || step_ == "in" || !actions_.discord) {
        return;
    }
    go("discord");
    actions_.discord([this, number = request_](const std::string& error) {
        if (error.empty()) {
            refresh(); // signed in, even when this page was left meanwhile
        } else if (number == request_ && step_ == "discord") {
            go("signin");
            error_ = tr_.tr("account.error_" + error);
            changed();
        }
    });
}

void AccountViewModel::go(const Rml::String& step) {
    ++request_; // an answer still on its way was for the page that is left
    step_ = step;
    password_.clear();
    code_.clear();
    error_.clear();
    notice_.clear();
    changed();
}

void AccountViewModel::run(std::function<void(AccountActions::Done)> request, std::function<void()> onSuccess) {
    busy_ = true;
    error_.clear();
    notice_.clear();
    changed();
    request([this, number = ++request_, onSuccess = std::move(onSuccess)](const std::string& error) {
        if (number != request_) {
            return;
        }
        busy_ = false;
        if (error.empty()) {
            onSuccess();
        } else {
            error_ = tr_.tr("account.error_" + error);
        }
        changed();
    });
}

void AccountViewModel::submit() {
    if (busy_ || !actions_.offered) {
        return;
    }
    const std::string email = email_;
    const std::string password = password_;
    const std::string code = code_;
    const auto signedIn = [this] { refresh(); };
    if (step_ == "signin") {
        run([&](AccountActions::Done done) {
                // An address never confirmed: straight to the code, with a new one sent.
                actions_.signIn(email, password, [this, done = std::move(done)](const std::string& error) {
                    done(error);
                    if (error == "not_confirmed") {
                        go("code");
                        resend();
                    }
                });
            },
            signedIn);
    } else if (step_ == "signup") {
        run([&](AccountActions::Done done) { actions_.signUp(email, password, std::move(done)); },
            [this] {
                refresh();
                if (step_ != "in") { // the usual case: a code was sent
                    go("code");
                }
            });
    } else if (step_ == "code") {
        run([&](AccountActions::Done done) { actions_.confirm(email, code, std::move(done)); }, signedIn);
    } else if (step_ == "forgot") {
        run([&](AccountActions::Done done) { actions_.askReset(email, std::move(done)); }, [this] { go("reset"); });
    } else if (step_ == "reset") {
        run([&](AccountActions::Done done) { actions_.resetPassword(email, code, password, std::move(done)); }, signedIn);
    }
}

void AccountViewModel::resend() {
    if (busy_ || !actions_.offered) {
        return;
    }
    const std::string email = email_;
    const auto sent = [this] { notice_ = tr_.tr("account.code_sent_again"); };
    if (step_ == "reset") {
        run([&](AccountActions::Done done) { actions_.askReset(email, std::move(done)); }, sent);
    } else {
        run([&](AccountActions::Done done) { actions_.resendCode(email, std::move(done)); }, sent);
    }
}

} // namespace hurbex
