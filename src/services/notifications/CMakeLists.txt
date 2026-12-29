# Notifications panel: what Hurbex noticed (new games, updates, badges) and what the friends do,
# kept in the database.
hurbex_module(hurbex_notifications SOURCES NotificationService.cpp FriendsNotifier.cpp DEPS hurbex_core)
