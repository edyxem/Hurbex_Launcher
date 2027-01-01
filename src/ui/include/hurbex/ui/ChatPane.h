#pragma once
// What the chat of a friend and the chat of a group do the same way:
//   - follow the conversation: a new message is shown, and counts as read, when the player is at
//     the bottom. When they are reading higher up, nothing moves and "New message" appears;
//   - take a message back: a click on one of one's own shows "Delete" under it, a second one deletes.
// One object per data model (friend.rml, group.rml), held by its view-model.

#include <RmlUi/Core/DataModelHandle.h>

#include <cstdint>
#include <functional>

namespace hurbex {

class ChatPane {
public:
    // Given by the view: is the last message in sight, and "show it" (with the text box ready or not).
    void setView(std::function<bool()> atEnd, std::function<void(bool focusBox)> showLast);
    void bind(Rml::DataModelConstructor& ctor, std::function<void(std::int64_t)> erase, std::function<void()> refresh);

    void open(); // a conversation is opened: at its last message
    void showLast(bool focusBox) const;
    // May the messages received be marked as read now? Ask before the lines are written again.
    [[nodiscard]] bool follows() const { return !atEnd_ || atEnd_(); }
    // The lines were read again; `unread` = those still not marked as read.
    void refreshed(bool follows, int unread);
    // The view sees the last message: if one was waiting below, it is read now.
    void reachedEnd();
    [[nodiscard]] bool picked(std::int64_t message) const { return picked_ != 0 && picked_ == message; }

private:
    std::function<bool()> atEnd_;
    std::function<void(bool)> showLast_;
    std::function<void()> refresh_;
    Rml::DataModelHandle model_;
    bool below_ = false; // a new message, lower than what is on screen
    std::int64_t picked_ = 0;
};

} // namespace hurbex
