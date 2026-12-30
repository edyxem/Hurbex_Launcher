#pragma once
// The player's online account (F-PL-06, F-PL-07): sign up with an e-mail and a password, confirm
// the address, sign in, choose a new password, sign out. Everything goes through Supabase Auth
// (https://supabase.com/docs/reference/self-hosting-auth/introduction).
//
// - The password only travels to Supabase, over HTTPS: never written on the PC, never kept here.
// - The confirmation and "forgot password" e-mails carry a CODE of a few digits, typed in Hurbex:
//   it works even when the e-mail is read on a phone, where a link could not open Hurbex.
// - What stays on the PC is the SESSION: a short-lived access token (about an hour) and the
//   refresh token that gets the next one, kept in an ISecretStore (encrypted by Windows).
// - Offline, the player stays signed in: only a clear refusal of the server signs out.
//
// With Discord (F-PL-05): the player signs in on Discord's own page, in their browser. The browser
// then opens hurbex://auth-callback?code=…, and that code is exchanged for a session. Any website
// can open such a link, so a code is worth nothing without the secret made here when the login
// started (PKCE, https://datatracker.ietf.org/doc/html/rfc7636): it never leaves this program
// before the exchange.
//
// Threads: every method may be called from any thread. `done` is called exactly once, on the
// network thread (or at once when the request is refused before leaving).

#include "hurbex/core/ports/INetwork.h"
#include "hurbex/core/ports/ISecretStore.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace hurbex {

enum class AccountError {
    None,
    Offline,           // no network, or the server is down
    BadEmail,          // not an e-mail address
    ShortPassword,     // under 8 characters
    LongPassword,      // over 72 bytes, the limit of Supabase
    WeakPassword,      // refused by the server
    SamePassword,      // the new password is the current one
    WrongCredentials,  // e-mail or password
    NotConfirmed,      // the address was never confirmed: a code is needed
    WrongCode,         // wrong or too old
    TooManyRequests,
    EmailNotSent,      // the project's e-mail service refused this address
    Cancelled,         // Discord: refused on its page
    Unavailable,       // no online project, or accounts are closed
    Server,            // anything else
};

// "wrong_credentials"...: the end of the text's key ("account.error_wrong_credentials"). "" for None.
[[nodiscard]] std::string_view toKey(AccountError error);

// The checks done before anything is sent.
[[nodiscard]] AccountError checkEmail(std::string_view email);
[[nodiscard]] AccountError checkPassword(std::string_view password);
// The digits of a typed or pasted code ("123 456" -> "123456"); empty when it is not a code.
[[nodiscard]] std::string cleanCode(std::string_view typed);
// Reads an error answer of Supabase Auth.
[[nodiscard]] AccountError accountErrorOf(const HttpResponse& response);

struct Account {
    std::string userId;
    std::string email;
    bool discord = false;  // signed in with Discord at least once
    std::string avatarUrl; // the Discord photo, when there is one
};

struct AccountConfig {
    std::string baseUrl; // https://<project>.supabase.co; empty = no account
    std::string anonKey; // public key of the project
    std::function<std::int64_t()> now; // seconds since 1970; empty = the clock of the PC
    std::function<std::string(std::string_view)> sha256 = {}; // 32 bytes; needed by the Discord login only
};

// Is this text the end of a Discord login (hurbex://auth-callback…)?
[[nodiscard]] bool isDiscordAnswer(std::string_view link);

class AccountService {
public:
    using Done = std::function<void(AccountError)>;

    // `network` and `store` must live until the last answer (longer than this object is enough
    // when the network is destroyed before the store).
    AccountService(INetwork& network, ISecretStore& store, AccountConfig config);

    // Reads the session kept on the PC (disk: not on the UI thread's hot path; once, at start).
    void restore();
    [[nodiscard]] std::optional<Account> account() const;

    // Creates the account; None = a code was sent by e-mail (or, if the project confirms nobody,
    // the player is already signed in: see account()). An address that already has an account
    // gives None too: Supabase does not tell strangers who has an account.
    void signUp(const std::string& email, const std::string& password, Done done);
    void confirm(const std::string& email, const std::string& code, Done done); // then signed in
    void resendCode(const std::string& email, Done done);
    void signIn(const std::string& email, const std::string& password, Done done);
    // "Forgot password": a code by e-mail, then the new password with that code (then signed in).
    void askReset(const std::string& email, Done done);
    void resetPassword(const std::string& email, const std::string& code, const std::string& password, Done done);
    // Discord: gives the address of the page to open in the browser (empty: not available, and
    // `done` was told so). `done` comes once answerDiscord() received the answer of that page,
    // within ten minutes; never if the player closes it, or starts again.
    [[nodiscard]] std::string startDiscord(Done done);
    // The link the browser opened. Ignored when no login was started here.
    void answerDiscord(const std::string& link);
    // Forgets the session on the PC at once; the server is told when it can be.
    void signOut();

    // A valid access token for a request to the server, renewed first when it is about to expire.
    // Empty: signed out (WrongCredentials) or not reachable now (Offline...).
    void withToken(std::function<void(std::string token, AccountError)> use);

private:
    struct State; // shared with the requests on their way: they may outlive this object
    std::shared_ptr<State> state_;
};

} // namespace hurbex
