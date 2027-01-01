#include "hurbex/ui/NotificationsViewModel.h"

#include "hurbex/ui/Format.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Event.h>
#include <RmlUi/Core/Input.h>

#include <format>

namespace hurbex {

NotificationsViewModel::NotificationsViewModel(NotificationService& service, LibraryService& library,
                                               INavigator& navigator, const Translator& tr)
    : service_(service), library_(library), navigator_(navigator), tr_(tr) {}

bool NotificationsViewModel::bind(Rml::Context& context) {
    Rml::DataModelConstructor ctor = context.CreateDataModel("notes");
    if (!ctor) {
        return false;
    }
    if (auto n = ctor.RegisterStruct<NoteVM>()) {
        n.RegisterMember("text", &NoteVM::text);
        n.RegisterMember("when", &NoteVM::when);
        n.RegisterMember("action", &NoteVM::action);
        n.RegisterMember("refuse", &NoteVM::refuse);
        n.RegisterMember("icon", &NoteVM::icon);
        n.RegisterMember("kind", &NoteVM::kind);
        n.RegisterMember("unread", &NoteVM::unread);
    }
    ctor.RegisterArray<std::vector<NoteVM>>();
    ctor.Bind("rows", &rows_);
    ctor.Bind("filter", &filter_);
    ctor.Bind("unread", &unread_);
    ctor.Bind("friends", &hasFriends_);
    ctor.BindEventCallback("action", &NotificationsViewModel::onAction, this);
    ctor.BindEventCallback("refuse", &NotificationsViewModel::onRefuse, this);
    ctor.BindEventCallback("set_filter", &NotificationsViewModel::onFilter, this);
    ctor.BindEventCallback("read_all", &NotificationsViewModel::onReadAll, this);
    ctor.BindEventCallback("remove", &NotificationsViewModel::onRemove, this);
    ctor.BindEventCallback("clear_all", &NotificationsViewModel::onClearAll, this);
    ctor.BindEventCallback("close", &NotificationsViewModel::onClose, this);
    ctor.BindEventCallback("key", &NotificationsViewModel::onKey, this);
    model_ = ctor.GetModelHandle();
    refresh();
    return true;
}

std::string NotificationsViewModel::textOf(const Notification& n) const {
    std::string name = library_.nameOf(n.game);
    if (name.empty()) { // never the id, a whole path for a local game
        name = n.detail.empty() ? tr_.tr("game.uninstalled") : n.detail;
    }
    // A whole sentence with {who}, {game}, {count} and {hour}: the order of the words is free.
    const auto sentence = [&](const char* key) {
        std::string text = tr_.tr(key);
        const auto fill = [&text](std::string_view mark, const std::string& value) {
            if (const auto at = text.find(mark); at != std::string::npos) {
                text.replace(at, mark.size(), value);
            }
        };
        fill("{count}", std::to_string(n.count));
        // The minutes left were counted when it was told: the hour stays true later.
        fill("{hour}", formatDateTime(n.createdAt + std::chrono::minutes(n.count), tr_.tr("app.locale")).substr(11));
        fill("{game}", n.game);
        fill("{who}", n.detail); // last: a name is free text
        return text;
    };
    switch (n.kind) {
    case NotificationKind::GameAdded:
        return n.count > 1 ? std::format("{} {}", n.count, tr_.tr("notes.games_added"))
                           : std::format("{} {}", name, tr_.tr("notes.game_added"));
    case NotificationKind::GameRemoved: return std::format("{} {}", name, tr_.tr("notes.game_removed"));
    case NotificationKind::UpdateNeeded: return std::format("{} {}", name, tr_.tr("notes.update_needed"));
    case NotificationKind::BadgeUnlocked:
        return std::format("{} {}", tr_.tr("notes.badge"), tr_.tr("profile.badge_" + n.detail));
    case NotificationKind::GamepadBatteryLow:
        return std::format("{} {} {} %", n.detail, tr_.tr("notes.pad_battery_low"), n.count);
    case NotificationKind::FriendRequest: return sentence("notes.friend_request");
    case NotificationKind::FriendAccepted: return sentence("notes.friend_accepted");
    case NotificationKind::FriendMessage:
        return sentence(n.count > 1 ? "notes.friend_messages" : "notes.friend_message");
    case NotificationKind::GroupMessage: return sentence(n.count > 1 ? "notes.group_messages" : "notes.group_message");
    case NotificationKind::FriendInvite: return sentence("notes.friend_invite");
    case NotificationKind::GroupInvite: return sentence("notes.group_invite");
    case NotificationKind::PlanSoon: return sentence("notes.plan_soon");
    case NotificationKind::InviteAccepted: return sentence("notes.invite_accepted");
    }
    return {};
}

void NotificationsViewModel::refresh() {
    items_ = service_.latest(50);
    // Told before the player hid the game: its name is no longer shown (back if it is shown again).
    std::erase_if(items_, [this](const Notification& n) {
        const bool namesGame = (n.kind == NotificationKind::GameAdded && n.count <= 1) ||
                               n.kind == NotificationKind::GameRemoved || n.kind == NotificationKind::UpdateNeeded;
        return namesGame && library_.isHidden(n.game);
    });
    rows_.clear();
    unread_ = 0;
    const auto now = Clock::now();
    const std::string locale = tr_.tr("app.locale");
    for (const auto& n : items_) {
        NoteVM row;
        row.unread = !n.read;
        unread_ += n.read ? 0 : 1;
        const int days = daysBetween(n.createdAt, now);
        row.when = days == 0 ? tr_.tr("game.today") : days == 1 ? tr_.tr("profile.yesterday")
                                                                 : formatDateTime(n.createdAt, locale).substr(0, 10);
        row.text = textOf(n);
        const auto look = [&](const char* icon, const char* kind, const char* action = nullptr, const char* refuse = nullptr) {
            row.icon = std::format("image(../../assets/icons/{}.tga fill)", icon);
            row.kind = kind;
            row.action = action != nullptr ? tr_.tr(action) : std::string();
            row.refuse = refuse != nullptr ? tr_.tr(refuse) : std::string();
        };
        switch (n.kind) {
        case NotificationKind::GameAdded: look("plus", "games", n.count > 1 ? "notes.see_library" : "notes.see_page"); break;
        case NotificationKind::GameRemoved: look("close", "games"); break;
        case NotificationKind::UpdateNeeded: look("warning", "games", "notes.see_page"); break;
        case NotificationKind::BadgeUnlocked: look("medal", "system", "notes.see_profile"); break;
        case NotificationKind::GamepadBatteryLow: look("gamepad", "system"); break;
        case NotificationKind::FriendRequest: look("user-plus", "friends", "notes.accept", "notes.refuse"); break;
        case NotificationKind::FriendAccepted: look("friends", "friends", "notes.see_friend"); break;
        case NotificationKind::FriendMessage:
        case NotificationKind::GroupMessage: look("mail", "friends", "notes.reply"); break;
        case NotificationKind::FriendInvite:
        case NotificationKind::GroupInvite: look("gamepad", "invites", "notes.join", "notes.later"); break;
        case NotificationKind::InviteAccepted: look("gamepad", "invites", "notes.see"); break;
        case NotificationKind::PlanSoon: look("clock", "invites", "notes.see"); break;
        }
        rows_.push_back(std::move(row));
    }
    if (model_) {
        model_.DirtyAllVariables();
    }
    if (onUnread_) {
        onUnread_(unread_);
    }
}

void NotificationsViewModel::toggle() {
    if (open_) {
        close();
        return;
    }
    open_ = true;
    refresh();
    if (setVisible_) {
        setVisible_(true);
    }
}

void NotificationsViewModel::close() {
    if (!open_) {
        return;
    }
    open_ = false;
    if (setVisible_) {
        setVisible_(false);
    }
}

void NotificationsViewModel::onAction(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const int i = args.empty() ? -1 : args[0].Get<int>(-1);
    if (i < 0 || i >= static_cast<int>(items_.size())) {
        return;
    }
    act(Notification(items_[static_cast<std::size_t>(i)])); // a copy: the list may change under it
}

void NotificationsViewModel::act(const Notification& n) {
    const auto call = [&n](const std::function<void(const std::string&, bool)>& action, bool value) {
        if (action) {
            action(n.source, value);
        }
    };
    if (n.kind == NotificationKind::FriendRequest) {
        call(friendActions_.answerRequest, true); // the panel stays: there may be other ones
        return;
    }
    close();
    switch (n.kind) {
    case NotificationKind::GameAdded:
        if (n.count > 1) {
            navigator_.show(Screen::Home);
        } else {
            navigator_.openGame(n.game);
        }
        break;
    case NotificationKind::UpdateNeeded: navigator_.openGame(n.game); break;
    case NotificationKind::BadgeUnlocked: navigator_.show(Screen::Profile); break;
    case NotificationKind::FriendMessage:
    case NotificationKind::GroupMessage:
    case NotificationKind::InviteAccepted: call(friendActions_.open, true); break;
    case NotificationKind::FriendAccepted:
    case NotificationKind::PlanSoon: call(friendActions_.open, false); break;
    case NotificationKind::FriendInvite:
    case NotificationKind::GroupInvite: call(friendActions_.answerInvite, true); break;
    case NotificationKind::FriendRequest:
    case NotificationKind::GameRemoved:
    case NotificationKind::GamepadBatteryLow: break;
    }
}

// "Decline" a request, "Later" for an invitation: the notification goes away by itself.
void NotificationsViewModel::onRefuse(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    const int i = args.empty() ? -1 : args[0].Get<int>(-1);
    if (i < 0 || i >= static_cast<int>(items_.size())) {
        return;
    }
    const Notification n = items_[static_cast<std::size_t>(i)];
    const auto& answer = n.kind == NotificationKind::FriendRequest ? friendActions_.answerRequest : friendActions_.answerInvite;
    if (answer) {
        answer(n.source, false);
    }
}

void NotificationsViewModel::onFilter(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    filter_ = args.empty() ? Rml::String("all") : args[0].Get<Rml::String>();
    model_.DirtyVariable("filter");
}

void NotificationsViewModel::onReadAll(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    service_.markAllRead(); // its onChanged refreshes this view-model
}

// The cross of a notification: deleted for good (the panel is rebuilt by onChanged).
void NotificationsViewModel::onRemove(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args) {
    event.StopPropagation(); // the click stays on the cross
    const int i = args.empty() ? -1 : args[0].Get<int>(-1);
    if (i < 0 || i >= static_cast<int>(items_.size())) {
        return;
    }
    service_.remove(items_[static_cast<std::size_t>(i)].id);
}

void NotificationsViewModel::onClearAll(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    service_.clear();
}

void NotificationsViewModel::onClose(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { close(); }

void NotificationsViewModel::onKey(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    if (!args.empty() && args[0].Get<int>(0) == Rml::Input::KI_ESCAPE) {
        close();
    }
}

} // namespace hurbex
