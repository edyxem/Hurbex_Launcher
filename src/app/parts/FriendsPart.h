#pragma once
// The Friends screen (F-AM), and over it the panel of one friend or of a group. Without friends to
// show (no account service), everything here is empty and does nothing.

#include "Shell.h"
#include "hurbex/ui/FriendsKit.h"
#include "hurbex/ui/FriendsView.h"
#include "hurbex/ui/FriendsViewModel.h"
#include "hurbex/ui/GroupsViewModel.h"

#include <memory>

namespace hurbex {

class CoversPart;
class GamePart;
class OnlineServices;
class PhotosPart;
class ProfileViewModel;
class WindowSleep;

class FriendsPart {
  public:
    FriendsPart(const Shell& shell, OnlineServices& online, const CoversPart& covers,
                const PhotosPart& photos, GamePart& game);
    FriendsPart(const FriendsPart&) = delete;
    FriendsPart& operator=(const FriendsPart&) = delete;

    [[nodiscard]] FriendsViewModel* page() const { return page_.get(); } // null without friends
    // Settings > Account, for "Sign in" on this screen: back here once signed in.
    void setOpenAccount(std::function<void()> open) { openAccount_ = std::move(open); }

    [[nodiscard]] bool panelOpen() const;
    // Esc in the panel of a friend or a group: its menu closes, else the panel. False: none was open.
    bool closePanel();
    // The document whose tabs LB and RB change: the panel open over the screen, if any.
    [[nodiscard]] Rml::ElementDocument* tabsDocument(Rml::ElementDocument* screen) const;

    // An invitation link (F-AM-17), clicked before Hurbex started or while it is open. During the
    // welcome screen it waits: the Friends page comes right after it.
    void openLink(const std::string& link);

    // The friends of the online service only: what Hurbex tells them, and when it asks for news.
    void followOnline(PhotosPart& photos, ProfileViewModel& profile, const WindowSleep& window);

    void windowShown(); // after being minimised
    void afterUpdate(); // every frame
    void detach();      // before RmlUi destroys its documents

  private:
    [[nodiscard]] PlayMode modeOf(const GameId& id) const;
    std::string play(const GameId& id);
    void fillHome(GamePart& game);
    void tellGame(const GameId& id, Clock::time_point since);
    void gameOver();
    void hiddenOrShown(const GameId& id);

    const Shell& shell_;
    OnlineServices& online_;
    std::function<GameInfo(const GameId&)> infoOf_;
    std::function<void()> openAccount_;
    bool backToFriends_ = false;       // the account was opened from here: back once signed in
    bool friendsAfterWelcome_ = false; // an invitation link waits for the end of the welcome screen
    std::unique_ptr<FriendsKit> kit_;
    std::unique_ptr<GroupsViewModel> groups_;
    std::unique_ptr<FriendsViewModel> page_;
    std::unique_ptr<FriendsView> view_;
    Rml::ElementDocument* friendDoc_ = nullptr;
    Rml::ElementDocument* groupDoc_ = nullptr;
};

} // namespace hurbex
