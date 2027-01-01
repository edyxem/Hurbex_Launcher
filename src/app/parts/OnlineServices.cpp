#include "OnlineServices.h"

#include "hurbex/adapters/AppPaths.h"
#include "hurbex/adapters/Sha256.h"
#include "hurbex/core/FriendsRules.h"
#include "hurbex/journal/Journal.h"
#include "hurbex/ui/ProfileViewModel.h"
#include "hurbex/ui/Translator.h"
#ifdef HURBEX_WITH_SOCIAL
#include "hurbex/platforms/DemoPlatform.h"
#include "hurbex/social/DemoFriends.h"
#endif

#include <RmlUi/Core/Core.h>
#include <chrono>
#include <fstream>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace hurbex {
namespace {

OnlineConfig configOf(const StartOptions& options, const std::filesystem::path& exeDir) {
    if (options.trialServer.empty()) {
        return readOnlineConfig(exeDir / "assets" / "online.json");
    }
    OnlineConfig trial;
    trial.baseUrl = options.trialServer;
    trial.anonKey = "trial";
    trial.serverUrl = options.trialLive;
    trial.discord = true;
    return trial;
}

#ifdef HURBEX_WITH_SOCIAL
// Not in the demo, the showcase or the benchmark.
bool withAccount(const StartOptions& options) {
    return !options.bench && (options.mode == LibraryMode::Real || !options.trialServer.empty());
}

// How a request about the account ended goes in the journal, then to who asked. Never what was
// typed or received (an e-mail, a name, a code): only what was asked and the key of the error.
AccountActions::Done noted(Journal& journal, const char* what, AccountActions::Done done) {
    return [&journal, what, done = std::move(done)](const std::string& error) {
        journal.write(std::string("account.") + what,
                      "result=" + (error.empty() ? std::string("ok") : error));
        done(error);
    };
}

// The account as Settings > Account sees it: the answers come from the network thread, the
// dispatcher brings them back to the UI thread.
// `friends` (may be null) is told each time the player signs in or out.
// `openPage` opens the page of Discord in the browser (empty: that login is not offered).
AccountActions makeAccountActions(AccountService& accounts, UiDispatcher& dispatcher, Journal& journal,
                                  OnlineFriends* friends, std::function<void(const std::string&)> openPage) {
    using Done = AccountActions::Done;
    const auto onUi = [&dispatcher, &journal, friends](const char* what, Done done) {
        return [&dispatcher, &journal, friends, what, done = std::move(done)](AccountError error) {
            // Never the e-mail: only what was asked and how it ended.
            const auto result = error == AccountError::None ? std::string("ok") : std::string(toKey(error));
            journal.write(std::string("account.") + what, "result=" + result);
            dispatcher.post([friends, done, key = std::string(toKey(error))] {
                done(key);
                if (friends != nullptr && key.empty()) {
                    friends->sync(); // perhaps signed in now
                }
            });
        };
    };
    using Text = const std::string&;
    AccountActions actions;
    actions.offered = true;
    actions.email = [&accounts] {
        const auto who = accounts.account();
        return !who ? std::string() : who->email.empty() ? std::string("Discord") : who->email;
    };
    actions.signUp = [&accounts, onUi](Text email, Text password, Done d) {
        accounts.signUp(email, password, onUi("sign_up", std::move(d)));
    };
    actions.confirm = [&accounts, onUi](Text email, Text code, Done d) {
        accounts.confirm(email, code, onUi("confirm", std::move(d)));
    };
    actions.resendCode = [&accounts, onUi](Text email, Done d) {
        accounts.resendCode(email, onUi("resend_code", std::move(d)));
    };
    actions.signIn = [&accounts, onUi](Text email, Text password, Done d) {
        accounts.signIn(email, password, onUi("sign_in", std::move(d)));
    };
    if (openPage) {
        actions.discord = [&accounts, onUi, openPage](Done d) {
            if (const auto page = accounts.startDiscord(onUi("discord", std::move(d))); !page.empty()) {
                openPage(page);
            }
        };
    }
    actions.askReset = [&accounts, onUi](Text email, Done d) {
        accounts.askReset(email, onUi("ask_reset", std::move(d)));
    };
    actions.resetPassword = [&accounts, onUi](Text email, Text code, Text password, Done d) {
        accounts.resetPassword(email, code, password, onUi("reset_password", std::move(d)));
    };
    actions.signOut = [&accounts, friends] {
        accounts.signOut();
        if (friends != nullptr) {
            friends->sync();
        }
    };
    if (friends != nullptr) {
        actions.sharing = [friends] {
            return friendsKnown(friends->state()) ? std::optional<bool>(friends->state().sharing)
                                                  : std::nullopt;
        };
        actions.setSharing = [friends](bool on) { friends->setSharing(on); };
        actions.shown = [friends] { return friends->state().shown; };
        actions.setShown = [friends](ShownToFriends shown, Done done) {
            friends->setShown(shown, std::move(done));
        };
        actions.page = [friends] { return friends->state().page; };
        actions.setPage = [friends, &journal](bool on, Done done) {
            friends->setPage(on, noted(journal, on ? "page_on" : "page_off", std::move(done)));
        };
        actions.blocked = [friends] { return friends->state().blocked; };
        actions.unblock = [friends](const FriendId& who, Done done) {
            friends->unblock(who, std::move(done));
        };
        actions.deleteAccount = [friends, &journal](Done done) {
            friends->deleteAccount(noted(journal, "delete", std::move(done)));
        };
        actions.identity = [friends, &accounts] {
            using State = AccountIdentity::State;
            const auto& s = friends->state();
            return AccountIdentity{!s.me.empty()                       ? State::Chosen
                                   : s.link == FriendsLink::NameNeeded ? State::Needed
                                   : s.link == FriendsLink::Offline || s.link == FriendsLink::Unavailable
                                       ? State::Offline
                                       : State::Connecting,
                                   s.me, accounts.account().value_or(Account{}).discord};
        };
        actions.chooseName = [friends, &journal](Text name, bool sharing, Done done) {
            friends->chooseName(name, sharing, noted(journal, "choose_name", std::move(done)));
        };
    }
    return actions;
}
#endif

} // namespace

#ifdef HURBEX_WITH_SOCIAL

OnlineServices::OnlineServices(App& app, UiDispatcher& dispatcher, Journal& journal,
                               const Translator& translator, const StartOptions& options,
                               const std::filesystem::path& exeDir)
    : config(configOf(options, exeDir)), accountStore(paths::dataDir() / "account.dat"),
      accounts(
          accountNetwork, accountStore,
          AccountConfig{withAccount(options) ? config.baseUrl : std::string(), config.anonKey, {}, sha256}) {
    if (withAccount(options)) {
        accounts.restore();
    }
    makeFriends(app, dispatcher, translator, options);
    std::function<void(const std::string&)> openDiscord;
    if (!options.trialServer
             .empty()) { // no browser in a trial: the address waits in a file (docs/development.md)
        openDiscord = [](const std::string& page) {
            std::ofstream(paths::dataDir() / "discord.txt") << page;
        };
    } else if (config.discord || options.mode == LibraryMode::Demo) {
        openDiscord = [&app](const std::string& page) { app.system.openUri(page); };
    }
    accountActions = makeAccountActions(accounts, dispatcher, journal, onlineFriends, openDiscord);
    accountActions.suggestName = [&app, &translator](bool another) {
        const auto local = app.storage->setting(ProfileViewModel::kNameSetting).value_or("");
        const bool any = another || local.empty();
        return suggestedPlayerName(local, translator.tr("account.name_fallback"),
                                   any ? 1000 + std::random_device{}() % 9000 : 0);
    };
}

void OnlineServices::makeFriends(App& app, UiDispatcher& dispatcher, const Translator& translator,
                                 const StartOptions& options) {
    if (withAccount(options) && !config.baseUrl.empty()) {
        auto service = std::make_unique<OnlineFriends>(
            accountNetwork, accounts,
            OnlineFriendsConfig{
                .baseUrl = config.baseUrl,
                .anonKey = config.anonKey,
                .serverUrl = config.serverUrl,
                .onUi =
                    [&dispatcher](std::function<void()> work, bool quietly) {
                        quietly ? dispatcher.postQuiet(std::move(work)) : dispatcher.post(std::move(work));
                    },
                .wakeAfter = [this](std::chrono::seconds s) { syncAlarm->set(Clock::now() + s); },
                .storage = app.storage.get()});
        onlineFriends = service.get();
        // Friends write with emojis, which our fonts do not have (2.4 MB, so only with an account service).
        Rml::LoadFontFace(paths::symbolFont().string(), true);
        syncAlarm = std::make_unique<Alarm>(dispatcher, [this] { onlineFriends->sync(); }, true);
        friends = std::move(service);
        listenToServer(dispatcher);
    } else if (options.mode == LibraryMode::Demo) {
        std::vector<std::string> names;
        for (const auto& game : DemoPlatform{}.detect()) {
            names.push_back(game.name);
        }
        auto demo = std::make_unique<DemoFriends>(
            names, [&translator](const std::string& key) { return translator.tr(key); });
        if (options.demoFriends) {
            demo->fillUpTo(*options.demoFriends);
        }
        if (!options.bench) { // the benchmark measures Home with its friends, at rest: nothing must arrive
            fakeNews = [&translator, fake = demo.get()] {
                fake->receive("aya", translator.tr("friends.demo_aya_3"));
            };
        }
        friends = std::move(demo);
    }
}

void OnlineServices::listenToServer(UiDispatcher& dispatcher) {
    if (config.serverUrl.empty()) {
        return;
    }
    liveNews = std::make_unique<LiveNews>(
        liveConnection, accounts,
        LiveNewsConfig{.serverUrl = config.serverUrl,
                       .onUi = [&dispatcher](std::function<void()> work) { dispatcher.postQuiet(std::move(work)); },
                       .wakeAfter = [this](std::chrono::seconds s) { liveAlarm->set(Clock::now() + s); },
                       .changed = [this] { onlineFriends->sync(); }});
    liveAlarm = std::make_unique<Alarm>(dispatcher, [this] { liveNews->retry(); }, true);
    onlineFriends->onChanged([this] {
        const auto link = onlineFriends->state().link;
        if (link == FriendsLink::Ready) {
            liveNews->follow(true);
        } else if (link == FriendsLink::SignedOut || link == FriendsLink::NameNeeded || link == FriendsLink::Unavailable) {
            liveNews->follow(false);
        } // Connecting, Offline: it goes on as it is
    });
}

#else

OnlineServices::OnlineServices(App&, UiDispatcher&, Journal&, const Translator&, const StartOptions& options,
                               const std::filesystem::path& exeDir)
    : config(configOf(options, exeDir)) {}

#endif

} // namespace hurbex
