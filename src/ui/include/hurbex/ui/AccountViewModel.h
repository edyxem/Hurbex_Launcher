#pragma once
// View-model of the account form (ui/screens/account_form.rml), shown by Settings > Account and by the
// welcome screen: one AccountViewModel for each, in the data model of that screen. Sign up with
// an e-mail and a password, type the code received, sign in, choose a new password, sign out.
// It knows nothing of the server: src/app plugs the actions on social/AccountService. Without the
// social module (HURBEX_WITH_SOCIAL=OFF) `offered` is false and the section does not exist.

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
    std::function<void(const std::string& email, Done)> askReset;
    std::function<void(const std::string& email, const std::string& code, const std::string& password, Done)> resetPassword;
    std::function<void()> signOut;
    // "Show my friends what I play": nothing while the server did not say (no name chosen yet…).
    std::function<std::optional<bool>()> sharing;
    std::function<void(bool)> setSharing;
    // Where friends already on Hurbex can be found ("Discord", "Steam"…, F-AM-03): named in the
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
    // Called when the player has just signed in with this form.
    void setOnSignedIn(std::function<void()> signedIn) { onSignedIn_ = std::move(signedIn); }

private:
    void go(const Rml::String& step);
    void submit();
    void resend();
    // Runs one request: the buttons wait for its answer, an answer that comes after the player
    // left that step is ignored.
    void run(std::function<void(AccountActions::Done)> request, std::function<void()> onSuccess);
    void changed();
    [[nodiscard]] std::string intro() const;

    const Translator& tr_;
    AccountActions actions_;
    std::function<void()> onSignedIn_;
    Rml::DataModelHandle model_;

    // "signin", "signup", "code" (after signup), "forgot", "reset" (code + new password), "in".
    Rml::String step_ = "signin";
    Rml::String email_, password_, code_, error_, notice_, signedInAs_, intro_;
    bool busy_ = false;
    bool sharing_ = true, canShare_ = false;
    int request_ = 0; // the number of the request waited for
};

} // namespace hurbex
