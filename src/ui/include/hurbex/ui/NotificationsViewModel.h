#pragma once
// View-model of the notifications panel (ui/screens/notifications.rml, data model "notes"),
// a panel on the right, opened by the header's bell.

#include "hurbex/library/LibraryService.h"
#include "hurbex/notifications/NotificationService.h"
#include "hurbex/ui/Navigator.h"
#include "hurbex/ui/Translator.h"

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include <functional>
#include <vector>

namespace Rml {
class Context;
}

namespace hurbex {

struct NoteVM {
    Rml::String text, when, action, icon; // action: translated button text (empty: no button)
    Rml::String kind;                     // "games" or "system" (filter tabs)
    bool unread = false;
};

class NotificationsViewModel {
public:
    NotificationsViewModel(NotificationService& service, LibraryService& library, INavigator& navigator,
                           const Translator& tr);

    bool bind(Rml::Context& context);
    void setVisibility(std::function<void(bool)> setVisible) { setVisible_ = std::move(setVisible); }
    // Called with the unread count each time it changes (the header's bell).
    void setOnUnread(std::function<void(int)> onUnread) { onUnread_ = std::move(onUnread); }

    void toggle();
    void close();
    void refresh(); // UI thread
    [[nodiscard]] bool isOpen() const { return open_; }

private:
    void onAction(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onFilter(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onReadAll(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onRemove(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onClearAll(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onClose(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onKey(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);

    NotificationService& service_;
    LibraryService& library_;
    INavigator& navigator_;
    const Translator& tr_;
    std::function<void(bool)> setVisible_;
    std::function<void(int)> onUnread_;
    Rml::DataModelHandle model_;
    bool open_ = false;

    std::vector<Notification> items_;
    std::vector<NoteVM> rows_;
    Rml::String filter_ = "all";
    int unread_ = 0;
};

} // namespace hurbex
