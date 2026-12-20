#pragma once
// View-model of the session screen (ui/screens/session.rml, data model "session"),
// shown above everything: "launching" (before Hurbex goes to sleep) and "recap" (when the game
// ends). During the game Home says which one runs (HomeViewModel::setRunningGame).

#include "hurbex/core/Game.h"
#include "hurbex/core/Session.h"
#include "hurbex/core/ports/IStorage.h"
#include "hurbex/library/LibraryService.h"
#include "hurbex/sessions/SessionService.h"
#include "hurbex/ui/Format.h"
#include "hurbex/ui/GameColor.h"
#include "hurbex/ui/Translator.h"

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include <functional>
#include <optional>
#include <string>

namespace Rml {
class Context;
}

namespace hurbex {

class SessionViewModel {
public:
    SessionViewModel(LibraryService& library, SessionService& sessions, IStorage& storage, const Translator& tr);

    bool bind(Rml::Context& context);

    // View (set by src/app): shows / hides the session document.
    void setVisibility(std::function<void(bool)> setVisible) { setVisible_ = std::move(setVisible); }
    // Called when the launching screen is over (timer or skipped): src/app puts Hurbex to sleep.
    void setOnLaunchDone(std::function<void()> done) { launchDone_ = std::move(done); }
    // The cover file of a game (UTF-8 path, empty = none), shown above its name.
    void setCoverLookup(std::function<std::string(const GameId&)> lookup) { coverLookup_ = std::move(lookup); }
    // The tint of a game's cover (CoverTint.h): the colour of the background.
    void setTintLookup(std::function<std::optional<Rgb>(const GameId&)> lookup) { tintLookup_ = std::move(lookup); }
    // The banner file of a game (UTF-8 path, empty = none): the picture over the whole background.
    void setBannerLookup(std::function<std::string(const GameId&)> lookup) { bannerLookup_ = std::move(lookup); }

    void gameStarted(const GameId& id);
    void launchTimeUp();            // the launching screen has been shown long enough
    // closedByPlayer: with "Close the game", so a short session is no sign of trouble.
    void gameEnded(const Session& session, bool closedByPlayer = false);
    void close();

    [[nodiscard]] bool isVisible() const { return visible_; }
    [[nodiscard]] Rml::String state() const { return state_; }

    // Extra lines of the recap (XP, badges…) added by other view-models (Profile, F6).
    void setRecapExtra(const Rml::String& text);

    // Actions of the "closed right away" card (set by src/app).
    struct TroubleActions {
        std::function<void(const GameId&)> runAsAdministrator; // remembered for the next launch
        std::function<void(const GameId&)> openGame;           // the game page (launch arguments…)
    };
    void setTroubleActions(TroubleActions actions) { trouble_ = std::move(actions); }

private:
    void onSkip(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onClose(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onNote(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args);
    void onKey(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args);
    void onRunAsAdmin(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void onOpenGame(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&);
    void show(const Rml::String& state);
    void finishLaunch();
    void releaseBanner();
    [[nodiscard]] Units units() const;

    LibraryService& library_;
    SessionService& sessions_;
    IStorage& storage_;
    const Translator& tr_;
    std::function<void(bool)> setVisible_;
    std::function<void()> launchDone_;
    std::function<std::string(const GameId&)> coverLookup_;
    std::function<std::optional<Rgb>(const GameId&)> tintLookup_;
    std::function<std::string(const GameId&)> bannerLookup_;
    TroubleActions trouble_;
    Rml::DataModelHandle model_;
    bool visible_ = false;

    GameId gameId_;
    Rml::String state_ = "none", name_, art_, cover_, banner_, note_;
    std::string bannerFile_; // released from memory when the screen closes (a banner is heavy)
    Rml::String duration_, total_, sessionCount_, fps_, fpsLow_, extra_, quickText_;
    bool quickExit_ = false, adminNoted_ = false;
};

} // namespace hurbex
