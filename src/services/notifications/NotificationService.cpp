#include "hurbex/notifications/NotificationService.h"

#include "hurbex/core/Events.h"

namespace hurbex {

NotificationService::NotificationService(IStorage& storage, EventBus& bus, Now now)
    : storage_(storage), bus_(bus), now_(std::move(now)) {
    subscriptions_.push_back(bus_.subscribe<events::JeuDetecte>([this](const events::JeuDetecte& e) {
        add({.kind = NotificationKind::GameAdded, .game = e.game.id, .detail = e.game.name});
    }));
    subscriptions_.push_back(bus_.subscribe<events::JeuRetire>(
        [this](const events::JeuRetire& e) { add({.kind = NotificationKind::GameRemoved, .game = e.game}); }));
    subscriptions_.push_back(bus_.subscribe<events::MiseAJourRequise>(
        [this](const events::MiseAJourRequise& e) { add({.kind = NotificationKind::UpdateNeeded, .game = e.game}); }));
}

NotificationService::~NotificationService() {
    for (const auto id : subscriptions_) {
        bus_.unsubscribe(id);
    }
}

void NotificationService::setQuietFirstScan(bool quiet) {
    std::scoped_lock lock(mutex_);
    quiet_ = quiet;
}

void NotificationService::setOnChanged(std::function<void()> callback) {
    std::scoped_lock lock(mutex_);
    onChanged_ = std::move(callback);
}

void NotificationService::changed() {
    std::function<void()> callback;
    {
        std::scoped_lock lock(mutex_);
        callback = onChanged_;
    }
    if (callback) {
        callback();
    }
}

void NotificationService::add(Notification n) {
    {
        std::scoped_lock lock(mutex_);
        if (quiet_ && (n.kind == NotificationKind::GameAdded || n.kind == NotificationKind::UpdateNeeded)) {
            return; // first scan of an empty library: everything is "new", nothing to tell
        }
        n.createdAt = now_();
        if (n.kind == NotificationKind::GameAdded) {
            // Grouped with the previous "game added" if it is recent and not read yet.
            for (auto& previous : storage_.notifications(1)) {
                if (previous.kind == NotificationKind::GameAdded && !previous.read &&
                    n.createdAt - previous.createdAt < kGroupWindow) {
                    previous.count += 1;
                    previous.createdAt = n.createdAt;
                    storage_.updateNotification(previous);
                    n.id = previous.id;
                }
            }
        }
        if (!n.source.empty()) { // friends: one line per person, the newest
            for (const auto& previous : storage_.notifications(200)) {
                if (previous.kind == n.kind && previous.source == n.source) {
                    storage_.deleteNotification(previous.id);
                }
            }
        }
        if (n.id == 0) {
            storage_.addNotification(n);
        }
    }
    changed();
}

std::vector<Notification> NotificationService::latest(std::size_t limit) const {
    std::scoped_lock lock(mutex_);
    return storage_.notifications(limit);
}

int NotificationService::unreadCount() const {
    int unread = 0;
    for (const auto& n : latest(200)) {
        unread += n.read ? 0 : 1;
    }
    return unread;
}

void NotificationService::markAllRead() {
    {
        std::scoped_lock lock(mutex_);
        storage_.markNotificationsRead();
    }
    changed();
}

void NotificationService::remove(std::int64_t id) {
    {
        std::scoped_lock lock(mutex_);
        storage_.deleteNotification(id);
    }
    changed();
}

void NotificationService::clear() {
    {
        std::scoped_lock lock(mutex_);
        storage_.deleteNotifications();
    }
    changed();
}

} // namespace hurbex
