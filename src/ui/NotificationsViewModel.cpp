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
        n.RegisterMember("icon", &NoteVM::icon);
        n.RegisterMember("kind", &NoteVM::kind);
        n.RegisterMember("unread", &NoteVM::unread);
    }
    ctor.RegisterArray<std::vector<NoteVM>>();
    ctor.Bind("rows", &rows_);
    ctor.Bind("filter", &filter_);
    ctor.Bind("unread", &unread_);
    ctor.BindEventCallback("action", &NotificationsViewModel::onAction, this);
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

void NotificationsViewModel::refresh() {
    items_ = service_.latest(50);
    rows_.clear();
    unread_ = 0;
    const auto now = Clock::now();
    const std::string locale = tr_.tr("app.locale");
    for (const auto& n : items_) {
        std::string name = library_.nameOf(n.game);
        if (name.empty()) {
            name = n.detail.empty() ? tr_.tr("game.uninstalled") : n.detail;
        }
        NoteVM row;
        row.unread = !n.read;
        unread_ += n.read ? 0 : 1;
        const int days = daysBetween(n.createdAt, now);
        row.when = days == 0 ? tr_.tr("game.today") : days == 1 ? tr_.tr("profile.yesterday")
                                                                 : formatDateTime(n.createdAt, locale).substr(0, 10);
        const auto icon = [](const char* file) { return std::format("image(../../assets/icons/{}.tga fill)", file); };
        switch (n.kind) {
        case NotificationKind::GameAdded:
            row.text = n.count > 1 ? std::format("{} {}", n.count, tr_.tr("notes.games_added"))
                                   : std::format("{} {}", name, tr_.tr("notes.game_added"));
            row.action = tr_.tr(n.count > 1 ? "notes.see_library" : "notes.see_page");
            row.icon = icon("plus");
            row.kind = "games";
            break;
        case NotificationKind::GameRemoved:
            row.text = std::format("{} {}", name, tr_.tr("notes.game_removed"));
            row.icon = icon("close");
            row.kind = "games";
            break;
        case NotificationKind::UpdateNeeded:
            row.text = std::format("{} {}", name, tr_.tr("notes.update_needed"));
            row.action = tr_.tr("notes.see_page");
            row.icon = icon("warning");
            row.kind = "games";
            break;
        case NotificationKind::BadgeUnlocked:
            row.text = std::format("{} {}", tr_.tr("notes.badge"), tr_.tr("profile.badge_" + n.detail));
            row.action = tr_.tr("notes.see_profile");
            row.icon = icon("medal");
            row.kind = "system";
            break;
        case NotificationKind::GamepadBatteryLow:
            row.text = std::format("{} {} {} %", n.detail, tr_.tr("notes.pad_battery_low"), n.count);
            row.icon = icon("gamepad");
            row.kind = "system";
            break;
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
    const Notification n = items_[static_cast<std::size_t>(i)];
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
    case NotificationKind::GameRemoved:
    case NotificationKind::GamepadBatteryLow: break;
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
