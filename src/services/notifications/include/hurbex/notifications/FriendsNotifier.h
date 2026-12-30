#pragma once
// Turns what happens with the friends (IFriends) into notifications: a request, an accepted
// request, a message, an invitation to play, a planned game that starts soon.
//
// The rule is "told once": what was already told is kept in the settings, so nothing comes back
// after a restart, or after the player deleted the notification. And a notification goes away by
// itself once it is dealt with (message read, invitation answered), wherever that was done.
//
// A notification holds names only, never the text of a message: it can end up on the lock screen
// of Windows, and it is written in the local database.

#include "hurbex/core/ports/IFriends.h"
#include "hurbex/core/ports/IStorage.h"
#include "hurbex/notifications/NotificationService.h"

#include <functional>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace hurbex {

class FriendsNotifier {
public:
    using Now = std::function<Clock::time_point()>;

    FriendsNotifier(IFriends& friends, NotificationService& notifications, IStorage& storage, Now now = Clock::now);

    // Called with what is new, once per check (a Windows notification when Hurbex is minimised).
    void setOnNews(std::function<void(const std::vector<Notification>&)> listener) { onNews_ = std::move(listener); }
    // Asks for check() to be called again at this time (nothing: no need). Replaces the last one.
    void setWakeAt(std::function<void(std::optional<Clock::time_point>)> wakeAt) { wakeAt_ = std::move(wakeAt); }

    // Compares the friends with what was already told. UI thread; call it once the friends are
    // really known (an empty list would mean "everything was dealt with"), then at each change.
    void check();

    // A planned game is told this long before it starts.
    static constexpr std::chrono::minutes kReminder{15};

private:
    void saveTold();
    void signedOut(); // nothing left to answer: requests, messages, invitations and plans go away

    IFriends& friends_;
    NotificationService& notifications_;
    IStorage& storage_;
    Now now_;
    std::function<void(const std::vector<Notification>&)> onNews_;
    std::function<void(std::optional<Clock::time_point>)> wakeAt_;
    std::set<std::string> told_;
};

} // namespace hurbex
