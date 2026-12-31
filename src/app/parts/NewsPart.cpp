#include "NewsPart.h"

#include "FriendsPart.h"
#include "OnlineServices.h"
#include "WindowSleep.h"
#include "hurbex/ui/SettingValues.h"

#include <chrono>

namespace hurbex {

NewsPart::NewsPart(const Shell& shell, OnlineServices& online, FriendsPart& friends)
    : panel(*shell.app.notifications, *shell.app.library, shell.screens, shell.translator), shell_(shell),
      online_(online), friends_(friends) {
    if (online.friends) { // the buttons of their notifications
        panel.setFriendActions({
            .answerRequest =
                [this](const std::string& id, bool yes) {
                    yes ? online_.friends->accept(id) : online_.friends->decline(id);
                },
            .answerInvite =
                [this](const std::string& id, bool yes) {
                    if (yes) {
                        shell_.screens.show(
                            Screen::Friends); // it says so there when the game is not installed
                    }
                    friends_.page()->answerInviteOf(id, yes);
                },
            .open =
                [this](const std::string& id, bool chat) {
                    shell_.screens.show(Screen::Friends);
                    friends_.page()->openFrom(id, chat);
                },
        });
    }
    panel.bind(shell.context);
    panel.setVisibility(shell.screens.dialog(shell.load("notifications.rml"), Motion::Entrance::Panel,
                                             ScreenHost::Over::Beside));
    lastUnread_ = shell.app.notifications->unreadCount();
    panel.setOnUnread([this](int unread) {
        if (unread > lastUnread_ && shell_.app.launch->runningGames().empty()) { // nothing rings over a game
            shell_.sounds.play("notify/ping.wav");
        }
        lastUnread_ = unread;
        shell_.nav.setUnreadCount(unread);
    });
    shell.nav.setUnreadCount(lastUnread_);
    // The service may change on the scan thread: the panel is refreshed on the UI thread, with a
    // sound when something new arrives.
    shell.app.notifications->setOnChanged([this] { shell_.dispatcher.post([this] { panel.refresh(); }); });
    shell.nav.setNotificationsToggle([this] { panel.toggle(); });
}

void NewsPart::followFriends(WindowSleep& window) {
    window_ = &window;
    trayIcon_.emplace([this] { shell_.dispatcher.post([this] { trayClicked(); }); });
    if (!online_.friends) {
        return;
    }
    friends_.page()->setLooking([&window] { return !window.minimised(); });
    notifier_ =
        std::make_unique<FriendsNotifier>(*online_.friends, *shell_.app.notifications, *shell_.app.storage);
    planAlarm_ = std::make_unique<Alarm>(shell_.dispatcher, [this] { notifier_->check(); });
    notifier_->setWakeAt([this](std::optional<Clock::time_point> at) { planAlarm_->set(at); });
    notifier_->setOnNews([this](const std::vector<Notification>& news) { friendsNews(news); });
    online_.friends->onChanged(
        [this] { notifier_->check(); }); // after the page: a chat on screen is read first
    notifier_->check();
    if (online_.fakeNews) {
        demoAlarm_ = std::make_unique<Alarm>(shell_.dispatcher, online_.fakeNews);
        demoAlarm_->set(Clock::now() + std::chrono::seconds(20));
    }
}

void NewsPart::trayClicked() {
    window_->wake();
    // A request or an invitation is answered by its own button only, never by this click.
    using Kind = NotificationKind;
    const bool toOpen = lastNews_.size() == 1 && lastNews_[0].kind != Kind::FriendRequest &&
                        lastNews_[0].kind != Kind::FriendInvite && lastNews_[0].kind != Kind::GroupInvite;
    if (toOpen) {
        panel.act(Notification(lastNews_[0]));
    } else if (!panel.isOpen()) {
        panel.toggle();
    }
}

// Hurbex minimised: also a Windows notification, with names only, never the text of a message;
// nothing during a game.
void NewsPart::friendsNews(const std::vector<Notification>& news) {
    if (!window_->minimised() || !shell_.app.launch->runningGames().empty() ||
        !shell_.isOn(settings::kNotifyWindows, true)) {
        return; // the panel and its bell are enough
    }
    lastNews_ = news;
    std::string text = panel.textOf(news[0]);
    if (news.size() > 1) {
        text = shell_.translator.tr("notes.several");
        text.replace(text.find("{count}"), 7, std::to_string(news.size()));
    }
    trayIcon_->notify("Hurbex", text);
}

void NewsPart::windowShown() {
    if (trayIcon_) {
        trayIcon_->hide();
    }
}

void NewsPart::detach() {
    shell_.app.notifications->setOnChanged({});
}

} // namespace hurbex
