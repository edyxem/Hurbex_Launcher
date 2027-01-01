#pragma once
// What data bindings cannot do on the Friends screen: the width of the cards (as many per line
// as fit), the cards leaning toward the mouse and moved with it, the last message in sight.
// Still the View (MVVM): it touches RmlUi elements and tells FriendsViewModel what was dropped.

#include "hurbex/ui/FriendsViewModel.h"

#include <RmlUi/Core/EventListener.h>
#include <RmlUi/Core/Types.h>

#include <functional>
#include <string>

namespace Rml {
class ElementDocument;
}

namespace hurbex {

class FriendsView final : public IFriendsView, public IGroupsView, private Rml::EventListener {
public:
    // `page`: friends.rml; `panel`: friend.rml; `groupPanel`: group.rml.
    FriendsView(Rml::ElementDocument& page, Rml::ElementDocument& panel, Rml::ElementDocument& groupPanel, FriendsViewModel& model,
                std::function<void(float, std::function<void()>)> later);
    ~FriendsView() override;
    FriendsView(const FriendsView&) = delete;
    FriendsView& operator=(const FriendsView&) = delete;

    void focusNewName() override { focusName_ = true; }
    void showLastMessage(bool focusBox) override { chat_.ask(focusBox); }
    void showLastGroupMessage(bool focusBox) override { groupChat_.ask(focusBox); }
    [[nodiscard]] bool atLastMessage() const override { return chat_.atEnd(); }
    [[nodiscard]] bool atLastGroupMessage() const override { return groupChat_.atEnd(); }
    void focusGroupName() override { focusGroupName_ = true; }

    // To call after Rml::Context::Update(): what the data bindings created exists from then on.
    void afterUpdate();
    // Stops listening. To call before Rml::Shutdown(), which destroys the documents.
    void detach();

private:
    void ProcessEvent(Rml::Event& event) override;
    void lean(Rml::Event& event);
    void untilt();

    // The chat of a panel: scrolled to its last message at the next frame, with the text box
    // ready to write.
    struct Chat {
        Rml::ElementDocument& panel;
        bool scroll = false, focus = false;
        void ask(bool focusBox);
        [[nodiscard]] bool atEnd() const; // the last message is in sight, or about to be
        void afterUpdate();
    };

    Rml::ElementDocument& page_;
    Chat chat_, groupChat_;
    FriendsViewModel& model_;
    std::function<void(float, std::function<void()>)> later_;
    bool attached_ = true;
    bool focusName_ = false, focusGroupName_ = false;

    Rml::ObserverPtr<Rml::Element> tilted_, held_, over_;
    Rml::Vector2f dragStart_;
    std::string landedId_; // the friend just dropped, outlined for a moment
};

} // namespace hurbex
