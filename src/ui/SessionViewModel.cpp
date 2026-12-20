#include "hurbex/ui/SessionViewModel.h"

#include "hurbex/ui/GameColor.h"
#include "hurbex/ui/Trouble.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/Event.h>
#include <RmlUi/Core/Input.h>

#include <algorithm>
#include <format>

namespace hurbex {
namespace {

// Replaces "{name}" in a translated text (the word order differs between languages).
std::string fill(std::string text, const std::string& name, const std::string& value) {
    const std::string mark = "{" + name + "}";
    if (const auto at = text.find(mark); at != std::string::npos) {
        text.replace(at, mark.size(), value);
    }
    return text;
}

} // namespace

SessionViewModel::SessionViewModel(LibraryService& library, SessionService& sessions, IStorage& storage,
                                   const Translator& tr)
    : library_(library), sessions_(sessions), storage_(storage), tr_(tr) {}

bool SessionViewModel::bind(Rml::Context& context) {
    Rml::DataModelConstructor ctor = context.CreateDataModel("session");
    if (!ctor) {
        return false;
    }
    ctor.Bind("state", &state_);
    ctor.Bind("name", &name_);
    ctor.Bind("art", &art_);
    ctor.Bind("cover", &cover_);
    ctor.Bind("banner", &banner_);
    ctor.Bind("note", &note_);
    ctor.Bind("duration", &duration_);
    ctor.Bind("total", &total_);
    ctor.Bind("session_count", &sessionCount_);
    ctor.Bind("fps", &fps_);
    ctor.Bind("fps_low", &fpsLow_);
    ctor.Bind("extra", &extra_);
    ctor.Bind("quick_exit", &quickExit_);
    ctor.Bind("quick_text", &quickText_);
    ctor.Bind("admin_noted", &adminNoted_);
    ctor.BindEventCallback("skip", &SessionViewModel::onSkip, this);
    ctor.BindEventCallback("close", &SessionViewModel::onClose, this);
    ctor.BindEventCallback("note_changed", &SessionViewModel::onNote, this);
    ctor.BindEventCallback("key", &SessionViewModel::onKey, this);
    ctor.BindEventCallback("run_as_admin", &SessionViewModel::onRunAsAdmin, this);
    ctor.BindEventCallback("open_game", &SessionViewModel::onOpenGame, this);
    model_ = ctor.GetModelHandle();
    return true;
}

Units SessionViewModel::units() const {
    return Units{tr_.tr("units.hour"), tr_.tr("units.minute"), tr_.tr("units.gigabyte"), tr_.tr("units.megabyte")};
}

void SessionViewModel::show(const Rml::String& state) {
    state_ = state;
    visible_ = true;
    if (model_) {
        model_.DirtyAllVariables();
    }
    if (setVisible_) {
        setVisible_(true);
    }
}

void SessionViewModel::close() {
    state_ = "none";
    visible_ = false;
    if (setVisible_) {
        setVisible_(false);
    }
    releaseBanner();
}

void SessionViewModel::releaseBanner() {
    if (bannerFile_.empty()) {
        return;
    }
    banner_.clear();
    if (model_) {
        model_.DirtyVariable("banner");
    }
    Rml::ReleaseTexture(bannerFile_); // the screen is hidden: its picture leaves the memory
    bannerFile_.clear();
}

void SessionViewModel::gameStarted(const GameId& id) {
    gameId_ = id;
    const auto game = library_.find(id);
    name_ = game ? game->name : id;
    // The colour of the cover when it has one (red cover, red background), else the game's own.
    const auto c = colorsFor(id, tintLookup_ ? tintLookup_(id) : std::nullopt);
    const std::string coverFile = coverLookup_ ? coverLookup_(id) : std::string();
    cover_ = coverFile.empty() ? Rml::String() : cardDecorator(id, coverFile);
    // The game's banner over the whole background (else only the colour of its cover).
    releaseBanner();
    std::string bannerFile = bannerLookup_ ? bannerLookup_(id) : std::string();
    std::ranges::replace(bannerFile, '\\', '/'); // RCSS reads forward slashes
    bannerFile_ = bannerFile;
    banner_ = bannerFile.empty() ? Rml::String() : std::format("image(\"{}\" cover)", bannerFile);
    art_ = toHex(c.accent); // plain colour under the pre-drawn vignette (a full-screen gradient is too slow)
    note_ = storage_.note(id);
    extra_.clear();
    show("launching");
}

void SessionViewModel::finishLaunch() {
    if (state_ != "launching") {
        return;
    }
    state_ = "playing";
    visible_ = false;
    if (setVisible_) {
        setVisible_(false);
    }
    if (launchDone_) {
        launchDone_();
    }
}

void SessionViewModel::launchTimeUp() { finishLaunch(); }

void SessionViewModel::gameEnded(const Session& session, bool closedByPlayer) {
    if (session.game != gameId_) {
        gameStarted(session.game); // ended without a launching screen: still show the recap
    }
    const Units u = units();
    duration_ = formatDuration(session.duration(), u);
    total_ = formatDuration(sessions_.totalPlaytime(session.game), u);
    sessionCount_ = std::to_string(storage_.sessionsFor(session.game).size());
    fps_ = session.averageFps ? std::format("{:.0f}", *session.averageFps) : Rml::String();
    fpsLow_ = session.onePercentLowFps ? fill(tr_.tr("session.fps_low"), "fps", std::format("{:.0f}", *session.onePercentLowFps))
                                       : Rml::String();
    // Difficult case: the game stopped after a few seconds (crash at start-up?).
    quickExit_ = !closedByPlayer && closedRightAway(session);
    adminNoted_ = false;
    quickText_ = fill(fill(tr_.tr("trouble.quick_body"), "name", name_), "seconds",
                      std::to_string(session.duration().count()));
    show("recap");
}

void SessionViewModel::setRecapExtra(const Rml::String& text) {
    extra_ = text;
    if (model_) {
        model_.DirtyVariable("extra");
    }
}

void SessionViewModel::onSkip(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { finishLaunch(); }

void SessionViewModel::onClose(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) { close(); }

void SessionViewModel::onNote(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& args) {
    note_ = args.empty() ? Rml::String() : args[0].Get<Rml::String>();
    if (!gameId_.empty()) {
        storage_.setNote(gameId_, note_);
    }
}

void SessionViewModel::onRunAsAdmin(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    if (trouble_.runAsAdministrator && !gameId_.empty()) {
        trouble_.runAsAdministrator(gameId_);
        adminNoted_ = true;
        model_.DirtyVariable("admin_noted");
    }
}

void SessionViewModel::onOpenGame(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
    const GameId id = gameId_;
    close();
    if (trouble_.openGame && !id.empty()) {
        trouble_.openGame(id);
    }
}

void SessionViewModel::onKey(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& args) {
    if (event.GetTargetElement() != nullptr && event.GetTargetElement()->GetTagName() == "textarea") {
        return; // typing the note
    }
    const int key = args.empty() ? Rml::Input::KI_UNKNOWN : args[0].Get<int>(Rml::Input::KI_UNKNOWN);
    if (state_ == "launching" &&
        (key == Rml::Input::KI_SPACE || key == Rml::Input::KI_ESCAPE || key == Rml::Input::KI_RETURN)) {
        finishLaunch();
    } else if (state_ != "launching" && (key == Rml::Input::KI_ESCAPE || key == Rml::Input::KI_RETURN)) {
        close();
    }
}

} // namespace hurbex
