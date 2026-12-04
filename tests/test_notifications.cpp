// Tests of the notifications (service with a fake database, and the SQLite table).
#include "FakePlatform.h"
#include "MemoryStorage.h"
#include "hurbex/adapters/SqliteStorage.h"
#include "hurbex/core/Events.h"
#include "hurbex/notifications/NotificationService.h"

#include <catch2/catch_test_macros.hpp>

using namespace hurbex;
using namespace std::chrono_literals;

TEST_CASE("Notifications: library events, grouping, unread count") {
    test::MemoryStorage storage;
    EventBus bus;
    Clock::time_point now(1000h);
    NotificationService service(storage, bus, [&] { return now; });
    int changes = 0;
    service.setOnChanged([&] { ++changes; });

    bus.publish(events::JeuDetecte{test::FakePlatform::game(PlatformId::Steam, "1", "A")});
    now += 1s;
    bus.publish(events::JeuDetecte{test::FakePlatform::game(PlatformId::Steam, "2", "B")});
    now += 1s;
    bus.publish(events::JeuDetecte{test::FakePlatform::game(PlatformId::Steam, "3", "C")});
    auto list = service.latest();
    REQUIRE(list.size() == 1); // three games found together: one notification
    CHECK(list[0].count == 3);
    CHECK(list[0].game == "steam:1");

    now += 1min; // later: a new notification
    bus.publish(events::JeuDetecte{test::FakePlatform::game(PlatformId::Steam, "4", "D")});
    bus.publish(events::MiseAJourRequise{"steam:2"});
    bus.publish(events::JeuRetire{"steam:3"});
    list = service.latest();
    REQUIRE(list.size() == 4);
    CHECK(list[0].kind == NotificationKind::GameRemoved); // newest first
    CHECK(service.unreadCount() == 4);
    CHECK(changes == 6);

    service.markAllRead();
    CHECK(service.unreadCount() == 0);
    now += 1s;
    bus.publish(events::JeuDetecte{test::FakePlatform::game(PlatformId::Steam, "5", "E")});
    CHECK(service.latest().size() == 5); // a read notification is never grouped with a new one
}

TEST_CASE("Notifications: the first scan of an empty library is quiet") {
    test::MemoryStorage storage;
    EventBus bus;
    NotificationService service(storage, bus);
    service.setQuietFirstScan(true);
    bus.publish(events::JeuDetecte{test::FakePlatform::game(PlatformId::Steam, "1", "A")});
    bus.publish(events::MiseAJourRequise{"steam:1"});
    CHECK(service.latest().empty());
    service.add({.kind = NotificationKind::BadgeUnlocked, .detail = "marathon"}); // badges are always told
    CHECK(service.latest().size() == 1);
    service.setQuietFirstScan(false);
    bus.publish(events::JeuDetecte{test::FakePlatform::game(PlatformId::Steam, "2", "B")});
    CHECK(service.latest().size() == 2);
}

TEST_CASE("SQLite: notifications table round-trip") {
    SqliteStorage db(":memory:");
    Notification n;
    n.kind = NotificationKind::BadgeUnlocked;
    n.detail = "streak";
    n.createdAt = Clock::time_point(1000h);
    n.id = db.addNotification(n);
    n.kind = NotificationKind::GameAdded;
    n.game = "demo:001";
    n.count = 2;
    n.createdAt = Clock::time_point(1001h);
    const auto second = db.addNotification(n);
    n.id = second;
    n.count = 3;
    db.updateNotification(n);
    const auto list = db.notifications(10);
    REQUIRE(list.size() == 2);
    CHECK(list[0].id == second);
    CHECK(list[0].count == 3);
    CHECK(list[1].detail == "streak");
    CHECK_FALSE(list[1].read);
    db.markNotificationsRead();
    CHECK(db.notifications(1)[0].read);
    CHECK(db.notifications(1).size() == 1);
}

TEST_CASE("Notifications: one is deleted, then all of them") {
    test::MemoryStorage storage;
    EventBus bus;
    Clock::time_point now(1000h);
    NotificationService service(storage, bus, [&] { return now; });
    int changes = 0;
    service.setOnChanged([&] { ++changes; });
    bus.publish(events::MiseAJourRequise{"steam:1"});
    bus.publish(events::JeuRetire{"steam:2"});
    service.add({.kind = NotificationKind::BadgeUnlocked, .detail = "marathon"});
    auto list = service.latest();
    REQUIRE(list.size() == 3);
    changes = 0;

    service.remove(list[1].id); // the one in the middle
    list = service.latest();
    REQUIRE(list.size() == 2);
    CHECK(list[0].kind == NotificationKind::BadgeUnlocked);
    CHECK(list[1].kind == NotificationKind::UpdateNeeded);
    CHECK(service.unreadCount() == 2);

    service.clear();
    CHECK(service.latest().empty());
    CHECK(service.unreadCount() == 0);
    CHECK(changes == 2); // the panel and the bell are told each time
}

TEST_CASE("SQLite: a notification is deleted, then all of them") {
    SqliteStorage db(":memory:");
    Notification n;
    n.kind = NotificationKind::GameRemoved;
    n.createdAt = Clock::time_point(1000h);
    const auto first = db.addNotification(n);
    n.createdAt = Clock::time_point(1001h);
    const auto second = db.addNotification(n);
    db.deleteNotification(first);
    auto list = db.notifications(10);
    REQUIRE(list.size() == 1);
    CHECK(list[0].id == second);
    db.deleteNotification(12345); // unknown id: nothing happens
    CHECK(db.notifications(10).size() == 1);
    db.addNotification(n);
    db.deleteNotifications();
    CHECK(db.notifications(10).empty());
}
