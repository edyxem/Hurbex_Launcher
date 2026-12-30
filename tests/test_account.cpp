// Tests of the online account (src/services/social/AccountService.cpp): a fake Supabase Auth
// answers, nothing goes on the network and no real account is used.
#include "FakeNetwork.h"
#include "FakeSecretStore.h"
#include "hurbex/social/AccountService.h"

#include <catch2/catch_test_macros.hpp>

#include <format>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace hurbex;

namespace {

const std::string kBase = "https://demo.supabase.co";
const std::string kAuth = kBase + "/auth/v1/";
const std::string kMail = "aya@example.com";
const std::string kPassword = "correct horse";

std::string sessionJson(const std::string& access, const std::string& refresh, std::int64_t expiresAt) {
    return std::format(
        R"({{"access_token":"{}","refresh_token":"{}","expires_at":{},"user":{{"id":"u1","email":"aya@example.com"}}}})",
        access, refresh, expiresAt);
}
HttpResponse refused(int status, const std::string& code) {
    return {status, std::format(R"({{"code":{},"error_code":"{}","msg":"x"}})", status, code)};
}

struct Setup {
    test::FakeNetwork network;
    test::FakeSecretStore store;
    std::int64_t clock = 1000;
    AccountService service{network, store, AccountConfig{kBase, "anon-key", [this] { return clock; }}};
    AccountError last = AccountError::Server;
    AccountService::Done done = [this](AccountError e) { last = e; };

    void signedIn(std::int64_t expiresAt = 5000) {
        network.answers[kAuth + "token?grant_type=password"] = {200, sessionJson("A1", "R1", expiresAt)};
        service.signIn(kMail, kPassword, done);
        REQUIRE(last == AccountError::None);
    }
};

} // namespace

TEST_CASE("Account: addresses, passwords and codes are checked before anything is sent") {
    CHECK(checkEmail(" aya@example.com ") == AccountError::None);
    for (const char* bad : {"", "aya", "aya@", "@example.com", "aya@example", "a b@example.com", "a@b@c.com", "aya@example."}) {
        INFO(bad);
        CHECK(checkEmail(bad) == AccountError::BadEmail);
    }
    CHECK(checkPassword("1234567") == AccountError::ShortPassword);
    CHECK(checkPassword("12345678") == AccountError::None);
    CHECK(checkPassword("\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9") == AccountError::ShortPassword); // 4 accents, 8 bytes
    CHECK(checkPassword(std::string(73, 'a')) == AccountError::LongPassword);
    CHECK(cleanCode(" 123 456 ") == "123456");
    CHECK(cleanCode("12345").empty());
    CHECK(cleanCode("12a456").empty());

    Setup s;
    s.service.signUp("aya", kPassword, s.done);
    CHECK(s.last == AccountError::BadEmail);
    s.service.signUp(kMail, "short", s.done);
    CHECK(s.last == AccountError::ShortPassword);
    s.service.confirm(kMail, "abc", s.done);
    CHECK(s.last == AccountError::WrongCode);
    CHECK(s.network.asked.empty());
}

TEST_CASE("Account: sign up, then the code of the e-mail signs in") {
    Setup s;
    s.network.answers[kAuth + "signup"] = {200, R"({"id":"u1","email":"aya@example.com"})"};
    s.service.signUp(" aya@example.com ", R"(quote" and \slash)", s.done);
    CHECK(s.last == AccountError::None);
    CHECK_FALSE(s.service.account().has_value()); // not before the code
    // (Outside of CHECK: MSVC does not accept a backslash of a raw string inside a macro.)
    const std::string expected = R"({"email":"aya@example.com","password":"quote\" and \\slash"})";
    CHECK(s.network.bodies.back() == expected);

    s.network.answers[kAuth + "verify"] = refused(403, "otp_expired");
    s.service.confirm(kMail, "000000", s.done);
    CHECK(s.last == AccountError::WrongCode);
    CHECK_FALSE(s.service.account().has_value());

    s.network.answers[kAuth + "verify"] = {200, sessionJson("A1", "R1", 5000)};
    s.service.confirm(kMail, "123 456", s.done);
    CHECK(s.last == AccountError::None);
    CHECK(s.network.bodies.back() == R"({"type":"signup","email":"aya@example.com","token":"123456"})");
    REQUIRE(s.service.account().has_value());
    CHECK(s.service.account()->email == kMail);
}

TEST_CASE("Account: the session is kept for the next start, the password never") {
    Setup s;
    s.signedIn();
    REQUIRE(s.store.secret.has_value());
    CHECK(s.store.secret->find(kPassword) == std::string::npos);

    AccountService next(s.network, s.store, AccountConfig{kBase, "anon-key", [] { return std::int64_t{1000}; }});
    CHECK_FALSE(next.account().has_value());
    next.restore();
    REQUIRE(next.account().has_value());
    CHECK(next.account()->userId == "u1");

    s.store.secret = "damaged";
    next.restore();
    CHECK_FALSE(next.account().has_value());
}

TEST_CASE("Account: the refusals of the server are told apart") {
    Setup s;
    const std::string url = kAuth + "token?grant_type=password";
    const auto trial = [&](HttpResponse answer) {
        s.network.answers[url] = std::move(answer);
        s.service.signIn(kMail, kPassword, s.done);
        return s.last;
    };
    CHECK(trial(refused(400, "invalid_credentials")) == AccountError::WrongCredentials);
    CHECK(trial(refused(400, "email_not_confirmed")) == AccountError::NotConfirmed);
    CHECK(trial(refused(429, "over_request_rate_limit")) == AccountError::TooManyRequests);
    CHECK(trial({0, ""}) == AccountError::Offline);
    CHECK(trial({503, "<html>"}) == AccountError::Offline);
    CHECK(trial({418, "not json"}) == AccountError::Server);
    CHECK(trial({200, "{}"}) == AccountError::Server);
    CHECK(accountErrorOf({400, R"({"code":"weak_password","message":"x"})"}) == AccountError::WeakPassword); // newer form
    CHECK_FALSE(s.service.account().has_value());
    CHECK_FALSE(s.store.secret.has_value());
}

TEST_CASE("Account: a token about to expire is renewed once for everybody who waits") {
    Setup s;
    s.signedIn(5000);
    std::vector<std::string> got;
    const auto use = [&](std::string token, AccountError) { got.push_back(std::move(token)); };
    s.service.withToken(use);
    CHECK(got == std::vector<std::string>{"A1"}); // still good: nothing asked

    s.clock = 4990;
    const std::string renew = kAuth + "token?grant_type=refresh_token";
    s.network.answers[renew] = {200, sessionJson("A2", "R2", 9000)};
    s.network.hold = true;
    s.service.withToken(use);
    s.service.withToken(use);
    REQUIRE(s.network.waiting.size() == 1);
    CHECK(s.network.bodies.back() == R"({"refresh_token":"R1"})");
    s.network.answerNext();
    CHECK(got == std::vector<std::string>{"A1", "A2", "A2"});
    CHECK(s.store.secret->find("R2") != std::string::npos);
}

TEST_CASE("Account: offline stays signed in, a session ended by the server signs out") {
    Setup s;
    s.signedIn(5000);
    s.clock = 6000;
    AccountError error = AccountError::None;
    const auto use = [&](std::string token, AccountError e) {
        CHECK(token.empty());
        error = e;
    };
    s.service.withToken(use); // no answer
    CHECK(error == AccountError::Offline);
    CHECK(s.service.account().has_value());
    s.network.answers[kAuth + "token?grant_type=refresh_token"] = refused(429, "over_request_rate_limit");
    s.service.withToken(use);
    CHECK(error == AccountError::TooManyRequests);
    CHECK(s.service.account().has_value());

    s.network.answers[kAuth + "token?grant_type=refresh_token"] = refused(400, "refresh_token_not_found");
    s.service.withToken(use);
    CHECK(error == AccountError::WrongCredentials);
    CHECK_FALSE(s.service.account().has_value());
    CHECK_FALSE(s.store.secret.has_value());
}

TEST_CASE("Account: signing out forgets the session at once, also offline or during a renewal") {
    Setup s;
    s.signedIn(5000);
    s.clock = 6000;
    s.network.answers[kAuth + "token?grant_type=refresh_token"] = {200, sessionJson("A2", "R2", 9000)};
    s.network.hold = true;
    std::string token = "?";
    s.service.withToken([&](std::string t, AccountError) { token = std::move(t); });
    s.service.signOut();
    CHECK_FALSE(s.service.account().has_value());
    while (s.network.answerNext()) {
    }
    CHECK(token.empty()); // the late answer does not sign in again
    CHECK_FALSE(s.service.account().has_value());
    CHECK_FALSE(s.store.secret.has_value());
    CHECK(s.network.asked.back() == kAuth + "logout?scope=local");
}

TEST_CASE("Account: a forgotten password: code, new password, signed in") {
    Setup s;
    s.network.answers[kAuth + "recover"] = {200, "{}"};
    s.service.askReset(kMail, s.done);
    CHECK(s.last == AccountError::None);

    // Too short: refused here, the code is not spent.
    const auto before = s.network.asked.size();
    s.service.resetPassword(kMail, "123456", "short", s.done);
    CHECK(s.last == AccountError::ShortPassword);
    CHECK(s.network.asked.size() == before);

    // The server refuses the password after it took the code: the next try goes without the code.
    s.network.answers[kAuth + "verify"] = {200, sessionJson("A1", "R1", 5000)};
    s.network.answers[kAuth + "user"] = refused(422, "same_password");
    s.service.resetPassword(kMail, "123456", kPassword, s.done);
    CHECK(s.last == AccountError::SamePassword);
    CHECK_FALSE(s.service.account().has_value());
    s.network.answers[kAuth + "verify"] = refused(403, "otp_expired");
    s.network.answers[kAuth + "user"] = {200, "{}"};
    s.service.resetPassword(kMail, "123456", "another password", s.done);
    CHECK(s.last == AccountError::None);
    CHECK(s.service.account().has_value());
    CHECK(s.network.asked.back() == kAuth + "logout?scope=others");
}

TEST_CASE("Account: without an online project, nothing is asked") {
    test::FakeNetwork network;
    test::FakeSecretStore store;
    AccountService service(network, store, AccountConfig{});
    AccountError last = AccountError::None;
    service.signIn(kMail, kPassword, [&](AccountError e) { last = e; });
    CHECK(last == AccountError::Unavailable);
    CHECK(network.asked.empty());
}

#ifdef HURBEX_SOURCE_DIR
TEST_CASE("Account: every error has its text in every language") {
    for (const char* language : {"en", "fr"}) {
        std::ifstream in(std::string(HURBEX_SOURCE_DIR) + "/ui/i18n/" + language + ".json", std::ios::binary);
        const std::string texts((std::istreambuf_iterator<char>(in)), {});
        for (int i = 1; i <= static_cast<int>(AccountError::Server); ++i) {
            const std::string key = "\"error_" + std::string(toKey(static_cast<AccountError>(i))) + "\"";
            INFO(language << " " << key);
            CHECK(texts.find(key) != std::string::npos);
        }
    }
}
#endif

TEST_CASE("Account: with Discord, only the login started here gets a session") {
    test::FakeNetwork network;
    test::FakeSecretStore store;
    std::int64_t clock = 1000;
    AccountService service(network, store, AccountConfig{kBase, "anon-key", [&] { return clock; }, [](std::string_view) { return std::string("\x00\xFF\xFE", 3); }});
    std::vector<AccountError> ends;
    const auto done = [&](AccountError e) { ends.push_back(e); };
    const std::string token = kAuth + "token?grant_type=pkce";
    network.answers[token] = {200, R"({"access_token":"A","refresh_token":"R","expires_in":3600,"user":{"id":"u9","email":"d@example.com",
        "app_metadata":{"provider":"email","providers":["email","discord"]},"user_metadata":{"avatar_url":"https://cdn.discordapp.com/a.png"}}})"};

    // A link that came from anywhere: nothing was started, nothing is asked.
    service.answerDiscord("hurbex://auth-callback?code=abc");
    CHECK(network.asked.empty());

    const std::string page = service.startDiscord(done);
    CHECK(page == kAuth + "authorize?provider=discord&redirect_to=hurbex%3A%2F%2Fauth-callback&code_challenge=AP_-&code_challenge_method=s256");
    for (const char* other : {"hurbex://invite/0123456789abcdef", "hurbex://auth-callback", "hurbex://auth-callback?code=a%22b", "hurbex://auth-callback?xcode=abc"}) {
        INFO(other);
        service.answerDiscord(other);
        CHECK(network.asked.empty());
    }
    service.answerDiscord("hurbex://auth-callback/?code=abc-1");
    REQUIRE(ends == std::vector{AccountError::None});
    CHECK(network.asked.back() == token);
    CHECK(network.bodies.back().starts_with(R"({"auth_code":"abc-1","code_verifier":")"));
    CHECK(service.account()->discord);
    CHECK(service.account()->avatarUrl == "https://cdn.discordapp.com/a.png");
    service.restore(); // the same after Hurbex was closed
    CHECK(service.account()->discord);
    CHECK(service.account()->avatarUrl == "https://cdn.discordapp.com/a.png");

    // Refused on the page of Discord; then an answer that comes too late.
    service.signOut();
    ends.clear();
    (void)service.startDiscord(done);
    service.answerDiscord("hurbex://auth-callback?error=access_denied&error_description=The+user+said+no#error=access_denied");
    CHECK(ends == std::vector{AccountError::Cancelled});
    (void)service.startDiscord(done);
    clock += 601;
    const auto before = network.asked.size();
    service.answerDiscord("hurbex://auth-callback?code=abc");
    CHECK(network.asked.size() == before);
    CHECK_FALSE(service.account().has_value());
}
