#pragma once
// Notifications of the panel: listens to the library events (game found, removed, update
// needed) and keeps the list in the local database. Thread-safe: the library scan publishes
// its events on a worker thread. The screen is told through onChanged (src/app brings it back
// to the UI thread).
//
// Several games found at the same time (a scan, a folder copied) make ONE notification
// "N new games", not N of them. During the very first scan of a library nothing is
// notified (every game is "new" then).

#include "hurbex/core/EventBus.h"
#include "hurbex/core/Notification.h"
#include "hurbex/core/ports/IStorage.h"

#include <chrono>
#include <functional>
#include <mutex>
#include <vector>

namespace hurbex {

class NotificationService {
public:
    using Now = std::function<Clock::time_point()>;

    NotificationService(IStorage& storage, EventBus& bus, Now now = Clock::now);
    ~NotificationService();
    NotificationService(const NotificationService&) = delete;
    NotificationService& operator=(const NotificationService&) = delete;

    // The first library scan is about to run on an empty library: do not notify it.
    void setQuietFirstScan(bool quiet);

    void add(Notification notification);
    [[nodiscard]] std::vector<Notification> latest(std::size_t limit = 50) const;
    [[nodiscard]] int unreadCount() const;
    void markAllRead();
    // Deletes one notification (the cross of the panel), or all of them ("Clear all").
    void remove(std::int64_t id);
    void clear();

    // Called after every change, on the thread that made it.
    void setOnChanged(std::function<void()> callback);

    // Games found less than this apart are grouped in one notification.
    static constexpr std::chrono::seconds kGroupWindow{5};

private:
    void changed();

    IStorage& storage_;
    EventBus& bus_;
    Now now_;
    mutable std::mutex mutex_;
    std::function<void()> onChanged_;
    bool quiet_ = false;
    std::vector<EventBus::SubscriptionId> subscriptions_;
};

} // namespace hurbex
