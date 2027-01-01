#pragma once
// The online side: the address of the project, the player's account and their friends.
// Everything here also works without it: no address, a build without the social module
// (HURBEX_WITH_SOCIAL) or the benchmark give an empty account and no friends.

#include "Alarm.h"
#include "Composition.h"
#include "StartOptions.h"
#include "hurbex/adapters/WinHttpNetwork.h"
#include "hurbex/core/ports/IFriends.h"
#include "hurbex/metadata/MetadataService.h"
#include "hurbex/ui/AccountViewModel.h"
#ifdef HURBEX_WITH_SOCIAL
#include "hurbex/adapters/DpapiSecretStore.h"
#include "hurbex/adapters/WinHttpLive.h"
#include "hurbex/social/AccountService.h"
#include "hurbex/social/LiveNews.h"
#include "hurbex/social/OnlineFriends.h"
#endif

#include <filesystem>
#include <functional>
#include <memory>

namespace hurbex {

class Journal;
class Translator;

class OnlineServices {
  public:
    OnlineServices(App& app, UiDispatcher& dispatcher, Journal& journal, const Translator& translator,
                   const StartOptions& options, const std::filesystem::path& exeDir);
    OnlineServices(const OnlineServices&) = delete;
    OnlineServices& operator=(const OnlineServices&) = delete;

    // Address of the online project (assets/online.json; empty = Hurbex stays offline).
    OnlineConfig config;
    // What the account forms can ask (Settings > Account, the welcome screen).
    AccountActions accountActions;

#ifdef HURBEX_WITH_SOCIAL
    // Its own network thread: signing in never waits behind the covers. The session waits on the
    // disk, encrypted by Windows ("account.dat", erased with the rest by "Delete all my data").
    DpapiSecretStore accountStore;
    WinHttpNetwork accountNetwork;
    AccountService accounts;
    std::unique_ptr<Alarm> syncAlarm;
    OnlineFriends* onlineFriends = nullptr; // `friends` below, when they are not the fake ones
#endif
    // Friends (v1.1): the ones of the online service, or the fake ones of the demo. Null: no
    // friends to show, no Friends tab.
    std::unique_ptr<IFriends> friends;
    std::function<void()> fakeNews; // --demo: something a friend does, a moment after the start
#ifdef HURBEX_WITH_SOCIAL
    // The live connection: the server says when something changed (config.serverUrl empty: never).
    // After `friends`, which it wakes: gone before them.
    WinHttpLive liveConnection;
    std::unique_ptr<LiveNews> liveNews;
    std::unique_ptr<Alarm> liveAlarm;
#endif

  private:
#ifdef HURBEX_WITH_SOCIAL
    void makeFriends(App& app, UiDispatcher& dispatcher, const Translator& translator, const StartOptions& options);
    void listenToServer(UiDispatcher& dispatcher);
#endif
};

} // namespace hurbex
