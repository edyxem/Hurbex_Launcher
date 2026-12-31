#pragma once
// View-model of the account form (ui/screens/account_form.rml), shown by Settings > Account and by the
// welcome screen: one AccountViewModel for each, in the data model of that screen. Sign up with
// an e-mail and a password, type the code received, sign in, choose a new password, sign out.
// It knows nothing of the server: src/app plugs the actions on social/AccountService. Without the
// social module (HURBEX_WITH_SOCIAL=OFF) `offered` is false and the section does not exist.

#include "hurbex/core/Friends.h"
#include "hurbex/ui/Translator.h"

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace Rml {
class Context;
}

namespace hurbex {

// The Hurbex name of the signed-in player: what their friends know them by.
struct AccountIdentity {
    enum class State { Connecting, Offline, Needed, Chosen };
    State state = State::Connecting;
    std::string name; // Chosen only
    bool fromDiscord = false; // signed in with Discord: the name was taken from there
};

struct HiddenGame {
    std::string id, name;
};

struct AccountActions {
    // Called on the UI thread, once: "" = done, otherwise the end of a text's key
    // ("wrong_credentials" -> "account.error_wrong_credentials").
    using Done = std::function<void(std::string error)>;

    bool offered = false;
    std::function<std::string()> email; // of the signed-in player, "" when signed out
    std::function<void(const std::string& email, const std::string& password, Done)> signUp;
    std::function<void(const std::string& email, const std::string& code, Done)> confirm;
    std::function<void(const std::string& email, Done)> resendCode;
    std::function<void(const std::string& email, const std::string& password, Done)> signIn;
    // Opens the page of Discord in the browser; `Done` comes when the player is back from it
    // (never, if they close it). Empty: this login is not offered.
    std::function<void(Done)> discord;
    std::function<void(const std::string& email, Done)> askReset;
    std::function<void(const std::string& email, const std::string& code, const std::string& password, Done)> resetPassword;
    std::function<void()> signOut;
    std::function<AccountIdentity()> identity;
    // `error`: "", "name_bad", "name_taken" ("friends.name_taken") or "offline".
    std::function<void(const std::string& name, bool sharing, Done)> chooseName;
    // A name to start from (the one of the local profile, or an invented one), with digits at the
    // end when `another` is true: the first one was taken.
    std::function<std::string(bool another)> suggestName;
    // "Show my friends what I play": nothing while the server did not say (no name chosen yet…).
    std::function<std::optional<bool>()> sharing;
    std::function<void(bool)> setSharing;
    // "What your friends see": the library and the figures, public (friends only) or private. Known
    // at the same time as `sharing`. `error`: "", "offline" or "action_failed" (nothing changed).
    std::function<ShownToFriends()> shown;
    std::function<void(ShownToFriends, Done)> setShown;
    // The public page (F-ST-08): its code, empty while it is off.
    std::function<std::string()> page;
    std::function<void(bool on, Done)> setPage;
    // The games of this PC hidden from the friends only (F-AM-12), and to show one again.
    std::function<std::vector<HiddenGame>()> hiddenGames;
    std::function<void(const std::string& id)> showGame;
    // The players blocked (F-AM-10), to be able to change one's mind.
    std::function<std::vector<BlockedPlayer>()> blocked;
    std::function<void(const FriendId&, Done)> unblock;
    // Deletes the account and everything the server keeps, for good, then signs out. `error`: "",
    // "offline" or "action_failed" (nothing was deleted).
    std::function<void(Done)> deleteAccount;
    // Where friends already on Hurbex can be found ("Steam", "Epic Games", F-AM-03): named in the
    // introduction of the form. Only the ones that work: nothing is promised otherwise.
    std::vector<std::string> friendsFrom;
};

class AccountViewModel {
public:
    AccountViewModel(const Translator& tr, AccountActions actions);

    // `model`: "settings" or "welcome", which must exist already (one data model per document).
    bool bind(Rml::Context& context, const char* model);
    // When the screen opens, or the session changed: signed in or not. A code being waited for stays
    // asked (the player went to read the e-mail); a password typed before is forgotten.
    void refresh();
    // Opens the form "Create an account" (the offer after an update); it leads to "I already have
    // an account" too. Nothing changes when the player is signed in.
    void showSignUp();
    void startDiscord();
    // Called when the player has just signed in with this form.
    void setOnSignedIn(std::function<void()> signedIn) { onSignedIn_ = std::move(signedIn); }
    // Called when the player has just chosen or changed their Hurbex name here.
    void setOnNamed(std::function<void()> named) { onNamed_ = std::move(named); }
    // Called when the box of the Hurbex name appears: the keyboard goes there.
    void setOnNameAsked(std::function<void()> asked) { onNameAsked_ = std::move(asked); }
    // Something moved online (the name came, the connection is back): only that part is read again.
    void refreshIdentity();
    [[nodiscard]] bool nameAsked() const { return nameState_ == "needed" || nameEditing_; }
    // Signed in, and nothing is being asked: the name is known, or cannot be asked now.
    [[nodiscard]] bool settled() const { return step_ == "in" && !nameEditing_ && (nameState_ == "chosen" || nameState_ == "offline"); }

private:
    void go(const Rml::String& step);
    void submit();
    void resend();
    // Runs one request: the buttons wait for its answer, an answer that comes after the player
    // left that step is ignored.
    void run(std::function<void(AccountActions::Done)> request, std::function<void()> onSuccess);
    void saveName();
    void show(ShownToFriends wanted);
    void togglePage();
    void copyPage();
    void readHiddenGames();
    void unblock(int index);
    void deleteAccount();
    [[nodiscard]] std::string onlineError(const std::string& error) const; // "offline", or a "friends." text
    void sendName(const std::string& name, bool suggested, int triesLeft);
    void changed();
    [[nodiscard]] std::string intro() const;

    const Translator& tr_;
    AccountActions actions_;
    std::function<void()> onSignedIn_, onNamed_, onNameAsked_;
    Rml::DataModelHandle model_;

    // "signin", "signup", "code" (after signup), "forgot", "reset" (code + new password),
    // "discord" (its page is open in the browser), "in".
    Rml::String step_ = "signin";
    Rml::String email_, password_, code_, error_, notice_, signedInAs_, intro_;
    bool busy_ = false;
    bool sharing_ = true, canShare_ = false;
    ShownToFriends shown_;
    bool inSettings_ = false; // what follows is shown there only
    std::string page_;        // the code of the public page
    bool pageOn_ = false, pageBusy_ = false, pageCopied_ = false;
    Rml::String pageError_;
    std::vector<HiddenGame> hiddenGames_;
    std::vector<Rml::String> hiddenNames_;
    std::vector<BlockedPlayer> blocked_;
    std::vector<Rml::String> blockedNames_;
    Rml::String blockedError_;
    bool deleteAsked_ = false, deleting_ = false; // the confirmation is open; the request is on its way
    Rml::String deleteError_;
    Rml::String shownError_; // why the last change of `shown_` did not happen
    // The Hurbex name: "connecting", "offline", "needed" or "chosen"; nothing when signed out.
    Rml::String nameState_, name_, wanted_, wantedHint_, nameError_;
    bool nameEditing_ = false, wantedSharing_ = true;
    bool discord_ = false, fromDiscord_ = false; // this login is offered; it was used
    int request_ = 0; // the number of the request waited for
};

} // namespace hurbex
