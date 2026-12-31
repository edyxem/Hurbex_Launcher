#pragma once
// The notifications: the panel of the header's bell, what the friends do (FriendsNotifier.h), and
// the Windows notification when Hurbex is minimised.

#include "Alarm.h"
#include "Shell.h"
#include "hurbex/adapters/TrayIcon.h"
#include "hurbex/notifications/FriendsNotifier.h"
#include "hurbex/ui/NotificationsViewModel.h"

#include <memory>
#include <optional>
#include <vector>

namespace hurbex {

class FriendsPart;
class OnlineServices;
class WindowSleep;

class NewsPart {
  public:
    NewsPart(const Shell& shell, OnlineServices& online, FriendsPart& friends);
    NewsPart(const NewsPart&) = delete;
    NewsPart& operator=(const NewsPart&) = delete;

    NotificationsViewModel panel;

    // Once the window can be minimised: what the friends do becomes notifications.
    void followFriends(WindowSleep& window);
    void windowShown(); // the Windows notification has nothing left to say
    void detach();      // before RmlUi destroys its documents

  private:
    void trayClicked();
    void friendsNews(const std::vector<Notification>& news);

    const Shell& shell_;
    OnlineServices& online_;
    FriendsPart& friends_;
    WindowSleep* window_ = nullptr;
    int lastUnread_ = 0;
    std::vector<Notification> lastNews_; // what the Windows notification on screen says
    std::optional<TrayIcon> trayIcon_;
    std::unique_ptr<FriendsNotifier> notifier_;
    std::unique_ptr<Alarm> planAlarm_, demoAlarm_;
};

} // namespace hurbex
