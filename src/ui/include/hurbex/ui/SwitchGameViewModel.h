#pragma once
// View-model of the "close this game and start the other one?" window (ui/screens/switch.rml, data
// model "switch"). The rules are in SwitchGame.h; src/app closes and starts the games.

#include "hurbex/ui/SwitchGame.h"
#include "hurbex/ui/Translator.h"

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include <functional>
#include <string>

namespace Rml {
class Context;
}

namespace hurbex {

class SwitchGameViewModel {
public:
    struct Actions {
        // Closes the running game (politely, or by force when it did not answer), then calls
        // timeUp(attempt) if it is still there after a while.
        std::function<void(const GameId&, bool force, std::uint64_t attempt)> close;
        std::function<void(const SwitchGame::Wanted&)> start;
        std::function<void()> resume; // back to the running game
        std::function<std::string(const GameId&)> nameOf;
        std::function<void(bool)> setVisible;
    };

    explicit SwitchGameViewModel(const Translator& tr) : tr_(tr) {}
    bool bind(Rml::Context& context);
    void setActions(Actions actions) { actions_ = std::move(actions); }

    void ask(const GameId& running, SwitchGame::Wanted wanted);
    void askToQuit(const GameId& running); // "Close the game": nothing starts after it
    void timeUp(std::uint64_t attempt);
    void gameEnded(const GameId& id); // starts the other game when it was waiting for this one
    void cancel();

    [[nodiscard]] bool isClosing(const GameId& id) const { return rules_.isClosing(id); }
    [[nodiscard]] bool closedByPlayer(const GameId& id) const { return rules_.closedByPlayer(id); }
    [[nodiscard]] bool isOpen() const { return rules_.state() != SwitchGame::State::Hidden; }

private:
    void confirm(bool force);
    void show();

    const Translator& tr_;
    Actions actions_;
    SwitchGame rules_;
    Rml::DataModelHandle model_;
    bool replacing_ = false; // another game starts after
    Rml::String state_ = "hidden", title_, body_;
};

} // namespace hurbex
