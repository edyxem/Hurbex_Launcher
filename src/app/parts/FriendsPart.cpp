#include "FriendsPart.h"

#include "CoversPart.h"
#include "GamePart.h"
#include "OnlineServices.h"
#include "PhotosPart.h"
#include "WindowSleep.h"
#include "hurbex/core/Events.h"
#include "hurbex/core/FriendsRules.h"
#include "hurbex/ui/ProfileViewModel.h"

#include <chrono>
#include <optional>
#include <utility>
#include <vector>

namespace hurbex {

FriendsPart::FriendsPart(const Shell& shell, OnlineServices& online, CoversPart& covers,
                         const PhotosPart& photos, GamePart& game)
    : shell_(shell), online_(online), infoOf_(covers.infoOf) {
    if (!online.friends) {
        return;
    }
    const auto later = [&homeView = shell.homeView](float seconds, std::function<void()> work) {
        homeView.later(seconds, std::move(work));
    };
    kit_ = std::make_unique<FriendsKit>(*shell.app.library, shell.translator);
    kit_->setCoverLookup(covers.coverOf);
    kit_->setSoftCoverLookup(
        [this, &covers](const GameId& id) { return covers.softCoverOf(id, [this] { page_->refresh(); }); });
    kit_->setPhotoLookup([&photos](const FriendId& id) { return photos.photos.of(id); });
    kit_->setStats([&home = shell.home]() -> const GameStatsById& { return home.stats(); });
    kit_->setModeLookup([this](const GameId& id) { return modeOf(id); });
    groups_ = std::make_unique<GroupsViewModel>(*online.friends, *kit_);
    groups_->setTimer(later);
    page_ = std::make_unique<FriendsViewModel>(*online.friends, *kit_, *shell.app.storage, *groups_);
    page_->setTintLookup(covers.tintOf);
    page_->setTimer(later);
    page_->setPlay([this](const GameId& id) { return play(id); });
    groups_->bind(shell.context);
    page_->bind(shell.context);
    Rml::ElementDocument* screen = shell.load("friends.rml");
    friendDoc_ = shell.load("friend.rml");
    groupDoc_ = shell.load("group.rml");
    if (screen == nullptr || friendDoc_ == nullptr || groupDoc_ == nullptr) {
        return;
    }
    shell.screens.add(Screen::Friends, screen);
    view_ = std::make_unique<FriendsView>(*screen, *friendDoc_, *groupDoc_, *page_, later);
    page_->setView(view_.get());
    groups_->setView(view_.get());
    page_->setPanelVisibility(shell.screens.dialog(friendDoc_, Motion::Entrance::Panel));
    groups_->setPanelVisibility(shell.screens.dialog(groupDoc_, Motion::Entrance::Panel));
    fillHome(game);
    page_->setSignIn([this] {
        if (openAccount_) {
            openAccount_();
            backToFriends_ = true;
        }
    });
    shell.screens.onScreenChanged([this](Screen s) {
        if (s == Screen::Friends) {
            page_->show();
        } else {
            page_->hide();
        }
        if (s == Screen::Home && std::exchange(friendsAfterWelcome_, false)) {
            shell_.dispatcher.post([&screens = shell_.screens] { screens.show(Screen::Friends); });
        }
    });
}

// The friends' column of Home. A click opens that friend's panel on the Friends screen.
void FriendsPart::fillHome(GamePart& game) {
    shell_.home.setFriendActions({
        .open =
            [this](const std::string& id) {
                shell_.screens.show(Screen::Friends);
                page_->openFrom(id, false);
            },
        .all = [this] { shell_.screens.show(Screen::Friends); },
        .add =
            [this] {
                shell_.screens.show(Screen::Friends);
                page_->startAdding();
            },
    });
    shell_.homeView.setOnFriendsRoom([&home = shell_.home](int room) { home.setFriendsRoom(room); });
    page_->setOnFriends([this, &game](const std::vector<FriendVM>& all) {
        std::vector<HomeFriendVM> column;
        for (const auto& f : all) {
            column.push_back({f.id, f.ini, f.tone, f.photo, f.name, f.status, f.art, f.online, f.live});
        }
        const bool known = friendsKnown(online_.friends->state());
        shell_.home.setFriendsKnown(known);
        game.page.setFriendsKnown(known);
        shell_.home.setFriends(std::move(column));
    });
}

// Can it be played with others? What was found online says it.
PlayMode FriendsPart::modeOf(const GameId& id) const {
    const auto game = shell_.app.library->find(id);
    if (!game || game->platform != PlatformId::Demo) {
        return infoOf_(id).mode;
    }
    // Invented games: nothing online about them, the lists of the fake friends say it.
    for (const auto& f : online_.friends->state().friends) {
        for (const auto& known : f.games) {
            if (sameGame(known.name, game->name)) {
                return known.mode;
            }
        }
    }
    return PlayMode::Unknown;
}

// Starts a game from the panel of a friend; what to say to the player, or nothing.
std::string FriendsPart::play(const GameId& id) {
    const auto game = shell_.app.library->find(id);
    if (!game) {
        return {};
    }
    const auto result = shell_.app.launch->play(*game, shell_.gameSettings.launchOptions(id));
    if (!result.ok) {
        shell_.sounds.play("ui/deny.wav");
        return shell_.translator.tr(result.error);
    }
    return result.alreadyRunning ? shell_.translator.tr("home.already_running") : std::string();
}

bool FriendsPart::panelOpen() const {
    return page_ && (page_->panelOpen() || groups_->panelOpen());
}

bool FriendsPart::closePanel() {
    const bool open = panelOpen();
    if (open && !page_->closeMenu()) {
        page_->closePanel();
        groups_->close();
    }
    return open;
}

Rml::ElementDocument* FriendsPart::tabsDocument(Rml::ElementDocument* screen) const {
    if (page_ && page_->panelOpen()) {
        return friendDoc_;
    }
    return groups_ && groups_->panelOpen() ? groupDoc_ : screen;
}

void FriendsPart::openLink(const std::string& link) {
    const std::string code = inviteCodeIn(link);
    if (code.empty() || !page_) {
        return;
    }
    friendsAfterWelcome_ = shell_.screens.current() == Screen::Welcome;
    if (!friendsAfterWelcome_) {
        shell_.screens.show(Screen::Friends);
    }
    page_->openInvitation(code);
}

void FriendsPart::windowShown() {
    if (page_) {
        page_->refresh(); // a chat left open: its new messages are read now
    }
#ifdef HURBEX_WITH_SOCIAL
    if (online_.onlineFriends != nullptr) {
        online_.onlineFriends->sync();
    }
#endif
}

void FriendsPart::afterUpdate() {
    if (view_) {
        view_->afterUpdate();
    }
}

void FriendsPart::detach() {
    if (view_) {
        view_->detach();
    }
}

#ifdef HURBEX_WITH_SOCIAL

void FriendsPart::followOnline(PhotosPart& photosPart, ProfileViewModel& profile, const WindowSleep& window) {
    OnlineFriends* onlineFriends = online_.onlineFriends;
    if (onlineFriends == nullptr || !page_) {
        return;
    }
    App& app = shell_.app;
    UiDispatcher& dispatcher = shell_.dispatcher;
    ProfilePhotos& photos = photosPart.photos;
    onlineFriends->onChanged([&dispatcher] { dispatcher.post([] {}); }); // something to draw
    onlineFriends->onChanged([this, &photos, onlineFriends] {
        const auto who = online_.accounts.account().value_or(Account{});
        photos.update(onlineFriends->state(), who.userId, who.avatarUrl);
    });
    photos.onChanged([this] { // one came: the pages that show it are read again
        page_->refresh();
        shell_.dispatcher.post([] {});
    });
    // The welcome screen offers an account instead of asking for a name: the profile takes the account's.
    onlineFriends->onChanged(
        [&profile, onlineFriends] { profile.nameFromAccount(onlineFriends->state().me); });
    onlineFriends->onChanged([this, onlineFriends] {
        const auto link = onlineFriends->state().link;
        if (backToFriends_ && (link == FriendsLink::Ready || link == FriendsLink::NameNeeded)) {
            backToFriends_ = false;
            shell_.dispatcher.post([&screens = shell_.screens] {
                if (screens.current() == Screen::Settings) {
                    screens.show(Screen::Friends);
                }
            });
        }
    });
    // A chat on screen: almost at once. Minimised, or during a game: just enough to stay "online".
    onlineFriends->setPace([this, &window] {
        return std::chrono::seconds(window.minimised()                            ? 60
                                    : panelOpen()                                 ? 3
                                    : shell_.screens.current() == Screen::Friends ? 8
                                                                                  : 20);
    });
    shell_.screens.onScreenChanged([this, onlineFriends](Screen s) {
        backToFriends_ = backToFriends_ && s == Screen::Settings;
        if (s == Screen::Friends) {
            onlineFriends->sync();
        }
    });
    app.bus.subscribe<events::PartieCommencee>([this](const auto& e) { tellGame(e.game, e.at); });
    app.bus.subscribe<events::PartieTerminee>([this](const auto&) { gameOver(); });
    app.bus.subscribe<events::PartieAbandonnee>([this](const auto&) { gameOver(); });
    app.bus.subscribe<events::JeuMasque>([this](const auto& e) { hiddenOrShown(e.game); });
    app.bus.subscribe<events::JeuCacheAuxAmis>([this](const auto& e) { hiddenOrShown(e.game); });
    // What the friends may see, once the player made it public (F-AM-18). A hidden game stays out
    // of the list (F-BI-14), and so do the platforms taken out of the library.
    const auto figures = std::make_shared<std::optional<FriendFigures>>(); // read again after each session
    app.bus.subscribe<events::PartieTerminee>([figures](const auto&) { figures->reset(); });
    app.bus.subscribe<events::PartieRetrouvee>([figures](const auto&) { figures->reset(); });
    onlineFriends->setMine([&app] { return app.library->namesForFriends(); },
                           [figures, &profile] {
                               if (!*figures) {
                                   *figures = profile.figures();
                               }
                               return **figures;
                           });
    onlineFriends->sync();
}

// The game being played, by its store's name. A hidden game is never told (F-BI-14, F-AM-12).
void FriendsPart::tellGame(const GameId& id, Clock::time_point since) {
    const auto& library = *shell_.app.library;
    online_.onlineFriends->setPlaying(library.toldToFriends(id) ? library.foundName(id) : std::string(),
                                      since);
}

void FriendsPart::gameOver() {
    const auto running = shell_.app.launch->runningGames();
    running.empty() ? online_.onlineFriends->setPlaying({}, {}) : tellGame(running.back(), Clock::now());
}

// Hidden (or shown again) while it is being played: the friends no longer see it, now.
void FriendsPart::hiddenOrShown(const GameId& id) {
    const auto running = shell_.app.launch->runningGames();
    if (!running.empty() && running.back() == id) {
        gameOver();
    }
    online_.onlineFriends->sync(); // sends the library again, without it
}

#else

void FriendsPart::followOnline(PhotosPart&, ProfileViewModel&, const WindowSleep&) {}

#endif

} // namespace hurbex
