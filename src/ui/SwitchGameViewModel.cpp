#include "hurbex/ui/SwitchGameViewModel.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Event.h>
#include <RmlUi/Core/Input.h>

#include <utility>

namespace hurbex {
namespace {

std::string fill(std::string text, const std::string& mark, const std::string& value) {
    if (const auto at = text.find(mark); at != std::string::npos) {
        text.replace(at, mark.size(), value);
    }
    return text;
}

} // namespace

bool SwitchGameViewModel::bind(Rml::Context& context) {
    Rml::DataModelConstructor ctor = context.CreateDataModel("switch");
    if (!ctor) {
        return false;
    }
    ctor.Bind("state", &state_);
    ctor.Bind("replacing", &replacing_);
    ctor.Bind("title", &title_);
    ctor.Bind("body", &body_);
    using Args = const Rml::VariantList&;
    ctor.BindEventCallback("confirm", [this](Rml::DataModelHandle, Rml::Event&, Args) { confirm(false); });
    ctor.BindEventCallback("force", [this](Rml::DataModelHandle, Rml::Event&, Args) { confirm(true); });
    ctor.BindEventCallback("cancel", [this](Rml::DataModelHandle, Rml::Event&, Args) { cancel(); });
    ctor.BindEventCallback("resume", [this](Rml::DataModelHandle, Rml::Event&, Args) {
        cancel();
        if (actions_.resume) {
            actions_.resume();
        }
    });
    // Esc or Circle / B gives up. Enter presses the chosen button (switch.rcss), "Cancel" at first.
    ctor.BindEventCallback("key", [this](Rml::DataModelHandle, Rml::Event& event, Args args) {
        if (!args.empty() && args[0].Get<int>(0) == Rml::Input::KI_ESCAPE) {
            cancel();
            event.StopPropagation();
        }
    });
    model_ = ctor.GetModelHandle();
    return true;
}

void SwitchGameViewModel::show() {
    using State = SwitchGame::State;
    const bool visible = isOpen();
    if (visible) {
        const std::string running = actions_.nameOf ? actions_.nameOf(rules_.running()) : rules_.running();
        const auto text = [&](const char* key) {
            const auto& wanted = rules_.wanted();
            return fill(fill(tr_.tr(key), "{running}", running), "{wanted}", wanted ? wanted->game.name : std::string());
        };
        replacing_ = rules_.wanted().has_value();
        switch (rules_.state()) {
        case State::Ask:
            state_ = "ask";
            title_ = text(replacing_ ? "switch.ask_title" : "switch.quit_title");
            body_ = text(replacing_ ? "switch.ask_body" : "switch.quit_body");
            break;
        case State::Closing:
            state_ = "closing";
            title_ = text("switch.closing_title");
            body_ = text(replacing_ ? "switch.closing_body" : "switch.quit_closing_body");
            break;
        case State::Stuck:
            state_ = "stuck";
            title_ = text("switch.stuck_title");
            body_ = text("switch.stuck_body");
            break;
        case State::Hidden: break;
        }
    } else {
        state_ = "hidden";
    }
    if (model_) {
        model_.DirtyAllVariables();
    }
    if (actions_.setVisible) {
        actions_.setVisible(visible);
    }
}

void SwitchGameViewModel::ask(const GameId& running, SwitchGame::Wanted wanted) {
    rules_.ask(running, std::move(wanted));
    show();
}

void SwitchGameViewModel::askToQuit(const GameId& running) {
    rules_.askToQuit(running);
    show();
}

void SwitchGameViewModel::confirm(bool force) {
    const GameId running = rules_.running();
    if (const auto attempt = rules_.confirm()) {
        show();
        if (actions_.close) {
            actions_.close(running, force, *attempt);
        }
    }
}

void SwitchGameViewModel::timeUp(std::uint64_t attempt) {
    const auto before = rules_.state();
    rules_.timeUp(attempt);
    if (rules_.state() != before) {
        show();
    }
}

void SwitchGameViewModel::gameEnded(const GameId& id) {
    if (!isOpen() || id != rules_.running()) {
        return;
    }
    const auto wanted = rules_.ended(id);
    show(); // the window closes first
    if (wanted && actions_.start) {
        actions_.start(*wanted);
    }
}

void SwitchGameViewModel::cancel() {
    if (isOpen()) {
        rules_.cancel();
        show();
    }
}

} // namespace hurbex
