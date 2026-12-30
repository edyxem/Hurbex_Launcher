#include "hurbex/social/AccountService.h"

#include <yyjson.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <initializer_list>
#include <mutex>
#include <random>
#include <utility>
#include <vector>

namespace hurbex {
namespace {

constexpr std::size_t kMinPassword = 8;  // characters
constexpr std::size_t kMaxPassword = 72; // bytes
constexpr std::int64_t kRenewBefore = 60; // seconds before the end of an access token
constexpr std::int64_t kDiscordTime = 600; // seconds to sign in on the page of Discord
constexpr std::string_view kDiscordAnswer = "hurbex://auth-callback"; // supabase/config.toml

struct Session {
    std::string access, refresh;
    std::int64_t expiresAt = 0;
    Account who;
};

std::string textOf(yyjson_val* object, const char* key) {
    const char* text = yyjson_get_str(yyjson_obj_get(object, key));
    return text != nullptr ? text : "";
}

// {"email": "...", ...}: yyjson writes the text, so a quote in a password cannot break it.
std::string jsonOf(std::initializer_list<std::pair<const char*, std::string>> fields) {
    yyjson_mut_doc* doc = yyjson_mut_doc_new(nullptr);
    yyjson_mut_val* root = yyjson_mut_obj(doc);
    yyjson_mut_doc_set_root(doc, root);
    for (const auto& [key, value] : fields) {
        yyjson_mut_obj_add_strncpy(doc, root, key, value.data(), value.size());
    }
    char* text = yyjson_mut_write(doc, 0, nullptr);
    std::string out = text != nullptr ? text : "";
    std::free(text);
    yyjson_mut_doc_free(doc);
    return out;
}

// The session in an answer of Supabase Auth, or in the text kept on the PC (the same fields).
std::optional<Session> readSession(const std::string& json, std::int64_t now) {
    yyjson_doc* doc = yyjson_read(json.data(), json.size(), 0);
    if (doc == nullptr) {
        return std::nullopt;
    }
    yyjson_val* root = yyjson_doc_get_root(doc);
    Session s;
    s.access = textOf(root, "access_token");
    s.refresh = textOf(root, "refresh_token");
    s.expiresAt = yyjson_get_sint(yyjson_obj_get(root, "expires_at"));
    if (s.expiresAt == 0) {
        s.expiresAt = now + yyjson_get_sint(yyjson_obj_get(root, "expires_in"));
    }
    yyjson_val* user = yyjson_obj_get(root, "user");
    s.who = {.userId = textOf(user, "id"), .email = textOf(user, "email")};
    yyjson_val* providers = yyjson_obj_get(yyjson_obj_get(user, "app_metadata"), "providers");
    std::size_t i = 0, n = 0;
    yyjson_val* provider = nullptr;
    yyjson_arr_foreach(providers, i, n, provider) {
        s.who.discord = s.who.discord || yyjson_equals_str(provider, "discord");
    }
    if (s.who.discord) {
        s.who.avatarUrl = textOf(yyjson_obj_get(user, "user_metadata"), "avatar_url");
    }
    yyjson_doc_free(doc);
    if (s.access.empty() || s.refresh.empty() || s.who.userId.empty()) {
        return std::nullopt;
    }
    return s;
}

std::string writeSession(const Session& s) {
    yyjson_mut_doc* doc = yyjson_mut_doc_new(nullptr);
    yyjson_mut_val* root = yyjson_mut_obj(doc);
    yyjson_mut_doc_set_root(doc, root);
    yyjson_mut_obj_add_strcpy(doc, root, "access_token", s.access.c_str());
    yyjson_mut_obj_add_strcpy(doc, root, "refresh_token", s.refresh.c_str());
    yyjson_mut_obj_add_int(doc, root, "expires_at", s.expiresAt);
    yyjson_mut_val* user = yyjson_mut_obj_add_obj(doc, root, "user");
    yyjson_mut_obj_add_strcpy(doc, user, "id", s.who.userId.c_str());
    yyjson_mut_obj_add_strcpy(doc, user, "email", s.who.email.c_str());
    if (s.who.discord) { // the same fields as Supabase's answer
        yyjson_mut_val* providers = yyjson_mut_obj_add_arr(doc, yyjson_mut_obj_add_obj(doc, user, "app_metadata"), "providers");
        yyjson_mut_arr_add_str(doc, providers, "discord");
        yyjson_mut_obj_add_strcpy(doc, yyjson_mut_obj_add_obj(doc, user, "user_metadata"), "avatar_url", s.who.avatarUrl.c_str());
    }
    char* text = yyjson_mut_write(doc, 0, nullptr);
    std::string out = text != nullptr ? text : "";
    std::free(text);
    yyjson_mut_doc_free(doc);
    return out;
}

bool good(const HttpResponse& r) { return r.status >= 200 && r.status < 300; }

std::string trimmed(std::string_view text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string_view::npos) {
        return {};
    }
    return std::string(text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1));
}

// 64 characters nobody can guess (random_device: the generator of Windows for secrets).
std::string randomSecret() {
    std::random_device random;
    std::string secret;
    for (int i = 0; i < 64; ++i) {
        secret += "0123456789abcdef"[random() % 16];
    }
    return secret;
}

// Base64 for addresses: "-" and "_" instead of "+" and "/", no "=" at the end.
std::string base64Url(std::string_view bytes) {
    constexpr std::string_view kLetters = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string out;
    unsigned held = 0;
    int bits = 0;
    for (const char c : bytes) {
        held = (held << 8U) | static_cast<unsigned char>(c);
        for (bits += 8; bits >= 6; bits -= 6) {
            out += kLetters[(held >> static_cast<unsigned>(bits - 6)) & 63U];
        }
    }
    if (bits > 0) {
        out += kLetters[(held << static_cast<unsigned>(6 - bits)) & 63U];
    }
    return out;
}

// The value of "name=" in a link; empty when it is missing, or has anything but letters, digits,
// "-", "_" and "." (a code never does).
std::string plainValue(std::string_view link, std::string_view name) {
    for (std::size_t at = link.find_first_of("?&#"); at != std::string_view::npos; at = link.find_first_of("?&#", at + 1)) {
        const auto part = link.substr(at + 1, link.find_first_of("&#", at + 1) - at - 1);
        if (part.starts_with(name) && part.substr(name.size()).starts_with('=')) {
            const auto value = part.substr(name.size() + 1);
            const bool plain = value.size() <= 200 && std::ranges::all_of(value, [](char c) {
                return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.';
            });
            return plain ? std::string(value) : std::string();
        }
    }
    return {};
}

} // namespace

bool isDiscordAnswer(std::string_view link) { return link.starts_with(kDiscordAnswer); }

std::string_view toKey(AccountError error) {
    switch (error) {
    case AccountError::None: return "";
    case AccountError::Offline: return "offline";
    case AccountError::BadEmail: return "bad_email";
    case AccountError::ShortPassword: return "short_password";
    case AccountError::LongPassword: return "long_password";
    case AccountError::WeakPassword: return "weak_password";
    case AccountError::SamePassword: return "same_password";
    case AccountError::WrongCredentials: return "wrong_credentials";
    case AccountError::NotConfirmed: return "not_confirmed";
    case AccountError::WrongCode: return "wrong_code";
    case AccountError::TooManyRequests: return "too_many_requests";
    case AccountError::EmailNotSent: return "email_not_sent";
    case AccountError::Cancelled: return "cancelled";
    case AccountError::Unavailable: return "unavailable";
    case AccountError::Server: return "server";
    }
    return "server";
}

AccountError checkEmail(std::string_view typed) {
    const std::string email = trimmed(typed);
    const auto at = email.find('@');
    const auto dot = email.rfind('.');
    const bool fine = email.size() <= 254 && at != std::string::npos && at > 0 && email.find('@', at + 1) == std::string::npos &&
                      dot != std::string::npos && dot > at + 1 && dot + 1 < email.size() &&
                      email.find_first_of(" \t\r\n") == std::string::npos;
    return fine ? AccountError::None : AccountError::BadEmail;
}

AccountError checkPassword(std::string_view password) {
    // Characters, not bytes: in UTF-8 every byte but the first of a character is 10xxxxxx.
    const auto characters = std::ranges::count_if(
        password, [](char c) { return (static_cast<unsigned char>(c) & 0xC0U) != 0x80U; });
    if (static_cast<std::size_t>(characters) < kMinPassword) {
        return AccountError::ShortPassword;
    }
    return password.size() > kMaxPassword ? AccountError::LongPassword : AccountError::None;
}

std::string cleanCode(std::string_view typed) {
    std::string digits;
    for (const char c : typed) {
        if (c >= '0' && c <= '9') {
            digits += c;
        } else if (c != ' ' && c != '-' && c != '\t' && c != '\r' && c != '\n') {
            return {};
        }
    }
    return digits.size() >= 6 && digits.size() <= 10 ? digits : std::string(); // the lengths Supabase allows
}

AccountError accountErrorOf(const HttpResponse& response) {
    if (good(response)) {
        return AccountError::None;
    }
    if (response.status == 0 || response.status >= 500) {
        return AccountError::Offline;
    }
    std::string code;
    if (yyjson_doc* doc = yyjson_read(response.body.data(), response.body.size(), 0)) {
        yyjson_val* root = yyjson_doc_get_root(doc);
        code = textOf(root, "error_code");
        if (code.empty()) {
            code = textOf(root, "code"); // the newer form of the same answer
        }
        yyjson_doc_free(doc);
    }
    static constexpr std::pair<std::string_view, AccountError> kCodes[] = {
        {"invalid_credentials", AccountError::WrongCredentials},
        {"email_not_confirmed", AccountError::NotConfirmed},
        {"otp_expired", AccountError::WrongCode},
        {"weak_password", AccountError::WeakPassword},
        {"same_password", AccountError::SamePassword},
        {"email_address_invalid", AccountError::BadEmail},
        {"email_address_not_authorized", AccountError::EmailNotSent},
        {"over_email_send_rate_limit", AccountError::TooManyRequests},
        {"over_request_rate_limit", AccountError::TooManyRequests},
        {"flow_state_expired", AccountError::Cancelled},
        {"flow_state_not_found", AccountError::Cancelled},
        {"signup_disabled", AccountError::Unavailable},
        {"email_provider_disabled", AccountError::Unavailable},
    };
    for (const auto& [name, error] : kCodes) {
        if (code == name) {
            return error;
        }
    }
    return response.status == 429 ? AccountError::TooManyRequests : AccountError::Server;
}

struct AccountService::State : std::enable_shared_from_this<AccountService::State> {
    State(INetwork& n, ISecretStore& s, AccountConfig c) : network(n), store(s), config(std::move(c)) {}

    INetwork& network;
    ISecretStore& store;
    const AccountConfig config;

    std::mutex mutex; // protects what follows; never held while calling the network or a callback
    std::optional<Session> session;
    // After the code of "forgot password" was accepted: it works once only, so when the new
    // password is then refused, the next try must not need it again.
    std::optional<Session> recovery;
    // A login with Discord started in the browser, not finished yet.
    struct Discord {
        std::string secret;
        std::int64_t until = 0;
        Done done;
    };
    std::optional<Discord> discord;
    bool renewing = false;
    std::vector<std::function<void(std::string, AccountError)>> waiting; // for the renewed token

    [[nodiscard]] std::int64_t now() const {
        return config.now ? config.now()
                          : std::chrono::duration_cast<std::chrono::seconds>(
                                std::chrono::system_clock::now().time_since_epoch())
                                .count();
    }
    [[nodiscard]] std::string url(const std::string& path) const { return config.baseUrl + "/auth/v1/" + path; }
    [[nodiscard]] HttpHeaders headers(const std::string& token = {}) const {
        return {{"apikey", config.anonKey},
                {"Authorization", "Bearer " + (token.empty() ? config.anonKey : token)},
                {"Content-Type", "application/json"}};
    }

    void keep(const Session& s) {
        std::scoped_lock lock(mutex);
        session = s;
        recovery.reset();
        store.save(writeSession(s)); // not written: signed in until Hurbex closes, no worse
    }
    void forget() {
        std::scoped_lock lock(mutex);
        session.reset();
        recovery.reset();
        store.clear();
    }

    void send(const std::string& path, const std::string& body, std::function<void(HttpResponse)> then) {
        network.post(url(path), headers(), body, std::move(then));
    }
    // A request whose good answer is a session: kept, then done(None).
    void sendForSession(const std::string& path, const std::string& body, Done done) {
        send(path, body, [self = shared_from_this(), done = std::move(done)](HttpResponse r) {
            if (const auto error = accountErrorOf(r); error != AccountError::None) {
                done(error);
                return;
            }
            const auto s = readSession(r.body, self->now());
            if (!s) {
                done(AccountError::Server);
                return;
            }
            self->keep(*s);
            done(AccountError::None);
        });
    }

    void setPassword(const Session& with, const std::string& password, Done done) {
        network.put(url("user"), headers(with.access), jsonOf({{"password", password}}),
                    [self = shared_from_this(), with, done = std::move(done)](HttpResponse r) {
                        if (const auto error = accountErrorOf(r); error != AccountError::None) {
                            done(error);
                            return;
                        }
                        self->keep(with);
                        // Whoever knew the old password is signed out of the other PCs.
                        self->network.post(self->url("logout?scope=others"), self->headers(with.access), "{}",
                                           [](HttpResponse) {});
                        done(AccountError::None);
                    });
    }

    void renewed(const std::string& token, AccountError error) {
        std::vector<std::function<void(std::string, AccountError)>> all;
        {
            std::scoped_lock lock(mutex);
            renewing = false;
            all.swap(waiting);
        }
        for (const auto& use : all) {
            use(token, error);
        }
    }
};

AccountService::AccountService(INetwork& network, ISecretStore& store, AccountConfig config)
    : state_(std::make_shared<State>(network, store, std::move(config))) {}

void AccountService::restore() {
    const auto text = state_->store.load();
    std::scoped_lock lock(state_->mutex);
    state_->session = text ? readSession(*text, 0) : std::nullopt;
}

std::optional<Account> AccountService::account() const {
    std::scoped_lock lock(state_->mutex);
    return state_->session ? std::optional<Account>(state_->session->who) : std::nullopt;
}

void AccountService::signUp(const std::string& typed, const std::string& password, Done done) {
    if (state_->config.baseUrl.empty()) {
        done(AccountError::Unavailable);
        return;
    }
    if (const auto error = checkEmail(typed); error != AccountError::None) {
        done(error);
        return;
    }
    if (const auto error = checkPassword(password); error != AccountError::None) {
        done(error);
        return;
    }
    state_->send("signup", jsonOf({{"email", trimmed(typed)}, {"password", password}}),
                 [state = state_, done = std::move(done)](HttpResponse r) {
                     const auto error = accountErrorOf(r);
                     if (error == AccountError::None) {
                         if (const auto s = readSession(r.body, state->now())) {
                             state->keep(*s); // the project asks for no confirmation
                         }
                     }
                     done(error);
                 });
}

void AccountService::confirm(const std::string& email, const std::string& typedCode, Done done) {
    const auto code = cleanCode(typedCode);
    if (code.empty()) {
        done(AccountError::WrongCode);
        return;
    }
    state_->sendForSession("verify", jsonOf({{"type", "signup"}, {"email", trimmed(email)}, {"token", code}}),
                           std::move(done));
}

void AccountService::resendCode(const std::string& email, Done done) {
    state_->send("resend", jsonOf({{"type", "signup"}, {"email", trimmed(email)}}),
                 [done = std::move(done)](HttpResponse r) { done(accountErrorOf(r)); });
}

void AccountService::signIn(const std::string& typed, const std::string& password, Done done) {
    if (state_->config.baseUrl.empty()) {
        done(AccountError::Unavailable);
        return;
    }
    if (const auto error = checkEmail(typed); error != AccountError::None) {
        done(error);
        return;
    }
    if (password.empty()) {
        done(AccountError::WrongCredentials);
        return;
    }
    state_->sendForSession("token?grant_type=password", jsonOf({{"email", trimmed(typed)}, {"password", password}}),
                           std::move(done));
}

void AccountService::askReset(const std::string& typed, Done done) {
    if (state_->config.baseUrl.empty()) {
        done(AccountError::Unavailable);
        return;
    }
    if (const auto error = checkEmail(typed); error != AccountError::None) {
        done(error);
        return;
    }
    {
        std::scoped_lock lock(state_->mutex);
        state_->recovery.reset();
    }
    state_->send("recover", jsonOf({{"email", trimmed(typed)}}),
                 [done = std::move(done)](HttpResponse r) { done(accountErrorOf(r)); });
}

void AccountService::resetPassword(const std::string& typed, const std::string& typedCode, const std::string& password,
                                   Done done) {
    // The password first: a code works once, it must not be spent for a password that is too short.
    if (const auto error = checkPassword(password); error != AccountError::None) {
        done(error);
        return;
    }
    std::optional<Session> accepted;
    {
        std::scoped_lock lock(state_->mutex);
        accepted = state_->recovery;
    }
    if (accepted) {
        state_->setPassword(*accepted, password, std::move(done));
        return;
    }
    const auto code = cleanCode(typedCode);
    if (code.empty()) {
        done(AccountError::WrongCode);
        return;
    }
    state_->send("verify", jsonOf({{"type", "recovery"}, {"email", trimmed(typed)}, {"token", code}}),
                 [state = state_, password, done = std::move(done)](HttpResponse r) mutable {
                     if (const auto error = accountErrorOf(r); error != AccountError::None) {
                         done(error);
                         return;
                     }
                     const auto s = readSession(r.body, state->now());
                     if (!s) {
                         done(AccountError::Server);
                         return;
                     }
                     {
                         std::scoped_lock lock(state->mutex);
                         state->recovery = s;
                     }
                     state->setPassword(*s, password, std::move(done));
                 });
}

std::string AccountService::startDiscord(Done done) {
    const auto& config = state_->config;
    const std::string secret = randomSecret();
    const std::string digest = config.sha256 ? config.sha256(secret) : std::string();
    if (config.baseUrl.empty() || digest.empty()) {
        done(AccountError::Unavailable);
        return {};
    }
    {
        std::scoped_lock lock(state_->mutex);
        state_->discord = State::Discord{.secret = secret, .until = state_->now() + kDiscordTime, .done = std::move(done)};
    }
    return state_->url("authorize?provider=discord&redirect_to=hurbex%3A%2F%2Fauth-callback&code_challenge=" + base64Url(digest) +
                       "&code_challenge_method=s256");
}

void AccountService::answerDiscord(const std::string& link) {
    if (!isDiscordAnswer(link)) {
        return;
    }
    std::optional<State::Discord> started;
    {
        std::scoped_lock lock(state_->mutex);
        if (state_->discord && state_->discord->until < state_->now()) {
            state_->discord.reset();
        }
        started = state_->discord;
    }
    if (!started) {
        return; // nobody here asked for it
    }
    const std::string code = plainValue(link, "code");
    if (code.empty()) { // "error=access_denied&…"
        const std::string error = plainValue(link, "error");
        if (!error.empty()) {
            {
                std::scoped_lock lock(state_->mutex);
                state_->discord.reset();
            }
            started->done(error == "access_denied" ? AccountError::Cancelled : AccountError::Server);
        }
        return;
    }
    // Kept until a good answer: a link made up by another program must not end the real login.
    state_->sendForSession("token?grant_type=pkce", jsonOf({{"auth_code", code}, {"code_verifier", started->secret}}),
                           [state = state_, started](AccountError error) {
                               bool mine = false;
                               {
                                   std::scoped_lock lock(state->mutex);
                                   mine = state->discord && state->discord->secret == started->secret;
                                   if (mine && error == AccountError::None) {
                                       state->discord.reset();
                                   }
                               }
                               if (mine) {
                                   started->done(error);
                               }
                           });
}

void AccountService::signOut() {
    std::string token;
    {
        std::scoped_lock lock(state_->mutex);
        if (state_->session) {
            token = state_->session->access;
        }
    }
    state_->forget();
    if (!token.empty()) {
        // This PC only ("local"): the player's other PCs stay signed in.
        state_->network.post(state_->url("logout?scope=local"), state_->headers(token), "{}", [](HttpResponse) {});
    }
}

void AccountService::withToken(std::function<void(std::string, AccountError)> use) {
    std::string token;
    std::string refresh;
    {
        std::scoped_lock lock(state_->mutex);
        if (state_->session) {
            if (state_->session->expiresAt - kRenewBefore > state_->now()) {
                token = state_->session->access;
            } else {
                refresh = state_->session->refresh;
                state_->waiting.push_back(use);
                if (std::exchange(state_->renewing, true)) {
                    return; // one renewal at a time: a refresh token works once
                }
            }
        }
    }
    if (refresh.empty()) {
        const auto error = token.empty() ? AccountError::WrongCredentials : AccountError::None;
        use(std::move(token), error);
        return;
    }
    state_->send("token?grant_type=refresh_token", jsonOf({{"refresh_token", refresh}}),
                 [state = state_, refresh](HttpResponse r) {
                     bool same = false; // signed out, or signed in again, while the answer was coming
                     {
                         std::scoped_lock lock(state->mutex);
                         same = state->session && state->session->refresh == refresh;
                     }
                     if (!same) {
                         state->renewed({}, AccountError::WrongCredentials);
                         return;
                     }
                     if (const auto s = good(r) ? readSession(r.body, state->now()) : std::nullopt) {
                         state->keep(*s);
                         state->renewed(s->access, AccountError::None);
                         return;
                     }
                     // Refused for good (session ended, account deleted): signed out. Offline, a
                     // server problem or too many requests: still signed in, tried again later.
                     if (r.status >= 400 && r.status < 500 && r.status != 408 && r.status != 429) {
                         state->forget();
                         state->renewed({}, AccountError::WrongCredentials);
                     } else {
                         state->renewed({}, good(r) ? AccountError::Server : accountErrorOf(r));
                     }
                 });
}

} // namespace hurbex
