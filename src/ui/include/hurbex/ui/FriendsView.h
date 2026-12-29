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

class FriendsView final : public IFriendsView, private Rml::EventListener {
public:
    // `page`: friends.rml; `panel`: friend.rml.
    FriendsView(Rml::ElementDocument& page, Rml::ElementDocument& panel, FriendsViewModel& model,
                std::function<void(float, std::function<void()>)> later);
    ~FriendsView() override;
    FriendsView(const FriendsView&) = delete;
    FriendsView& operator=(const FriendsView&) = delete;

    void focusNewName() override { focusName_ = true; }
    void showLastMessage(bool focusBox) override;

    // To call after Rml::Context::Update(): what the data bindings created exists from then on.
    void afterUpdate();
    // Stops listening. To call before Rml::Shutdown(), which destroys the documents.
    void detach();

private:
    void ProcessEvent(Rml::Event& event) override;
    void lean(Rml::Event& event);
    void untilt();

    Rml::ElementDocument& page_;
    Rml::ElementDocument& panel_;
    FriendsViewModel& model_;
    std::function<void(float, std::function<void()>)> later_;
    bool attached_ = true;
    bool focusName_ = false, scrollChat_ = false, focusChat_ = false;

    Rml::ObserverPtr<Rml::Element> tilted_, held_, over_;
    Rml::Vector2f dragStart_;
    std::string landedList_, landedId_; // the card just dropped, outlined for a moment
};

} // namespace hurbex
