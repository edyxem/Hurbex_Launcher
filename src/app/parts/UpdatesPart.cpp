#include "UpdatesPart.h"

#include "OnlineServices.h"
#include "SettingsPart.h"
#include "UpdateKey.h"
#include "hurbex/adapters/AppPaths.h"
#include "hurbex/core/ReadFile.h"
#include "hurbex/ui/WelcomeViewModel.h"

#include <utility>
#include <vector>

namespace hurbex {
namespace {

// The changelog shipped with the app, in the player's language, else in English (empty: not found).
std::string shippedChangelog(const std::filesystem::path& exeDir, const std::string& language) {
    for (const std::string& name : {language, std::string("en")}) {
        if (auto text = readFile(exeDir / "ui" / "changelog" / (name + ".md"))) {
            return std::move(*text);
        }
    }
    return {};
}

} // namespace

// GitHub is asked once at start; a new version is offered in the header and installed only when
// the player says so and no game runs. The installer must carry the project's signature
// (UpdateKey.h). Not in the benchmark, demo or showcase.
UpdatesPart::UpdatesPart(const Shell& shell, INetwork& network, OnlineServices& online,
                         SettingsPart& settings, const std::string& language, std::function<void()> quit)
    : shell_(shell), online_(online), settings_(settings), quit_(std::move(quit)),
      signatures_(std::string(reinterpret_cast<const char*>(kUpdatePublicKey), sizeof(kUpdatePublicKey))),
      updates_(network, *shell.app.storage, signatures_, parseVersion(HURBEX_VERSION).value_or(Version{}),
               "https://api.github.com/repos/edyxem/Hurbex_Launcher/releases/latest",
               paths::dataDir() / "updates") {
    settings.page.setVersion(HURBEX_VERSION);
    shell.nav.setUpdateActions([this] { install(); },
                               [] {}); // "Later": hidden in the header until the next start
    settings.page.setUpdateInstall([this] { install(); }); // still offered in Settings > About
    if (shell.options.mode == LibraryMode::Real) {
        updates_.check([this](std::optional<Release> release) {
            shell_.dispatcher.post([this, release] { offer(release); }); // network thread -> UI thread
        });
    }
    showWhatsNew(language);
}

// The same state in the header and in Settings > About.
void UpdatesPart::showState(const char* state) {
    if (offered_) {
        shell_.nav.setUpdateState(state);
        settings_.page.setUpdate(toString(offered_->version), state);
    }
}

void UpdatesPart::offer(const std::optional<Release>& release) {
    offered_ = release;
    if (release) {
        shell_.journal.write("update.available", "version=" + toString(release->version));
        shell_.nav.showUpdate(toString(release->version));
        showState("available");
    }
}

void UpdatesPart::install() {
    if (!offered_) {
        return;
    }
    if (!shell_.app.launch->runningGames().empty()) {
        showState("in_game"); // never while a game runs: "Try again" after it
        return;
    }
    showState("downloading");
    updates_.download(*offered_, [this](std::optional<std::filesystem::path> installer) {
        // Refused: not downloaded whole, or not signed by the project (UpdateService).
        shell_.journal.write(installer ? "update.verified" : "update.refused");
        shell_.dispatcher.post([this, installer] { installerReady(installer); });
    });
}

void UpdatesPart::installerReady(const std::optional<std::filesystem::path>& installer) {
    // /SILENT: no questions, only a progress window; the installer opens the new version when it
    // is done (installer/hurbex.iss). Hurbex closes to be replaced.
    constexpr const char* kArguments = "/SILENT /SUPPRESSMSGBOXES /NORESTART /CLOSEAPPLICATIONS";
    if (installer &&
        shell_.app.system.startProcess(*installer, kArguments, installer->parent_path(), false)) {
        quit_();
    } else {
        showState("failed");
    }
}

// Once, at the first start after an update (services/update/WhatsNew.h). Its second page offers an
// account, once, to those who already used Hurbex (AccountOffer.h).
void UpdatesPart::showWhatsNew(const std::string& language) {
    const bool preview = shell_.options.previewUpdate;
    bool offerAccount = preview && online_.accountActions.offered;
    bool newVersion = preview;
    if (preview) {
        offer(Release{.version = {9, 9, 9}, .installerUrl = {}, .signatureUrl = {}, .page = {}});
    } else if (shell_.options.mode == LibraryMode::Real) {
        IStorage& storage = *shell_.app.storage;
        const std::string lastSeenKey(kLastSeenSettingKey);
        const bool knownPlayer = !WelcomeViewModel::shouldShow(storage);
        newVersion = isNewVersion(storage.setting(lastSeenKey), updates_.current(), knownPlayer);
        storage.setSetting(lastSeenKey, toString(updates_.current()));
        offerAccount = offersAccount(knownPlayer);
    }
    const auto notes = newVersion ? notesOf(shippedChangelog(shell_.exeDir, language), updates_.current())
                                  : std::vector<NoteLine>{};
    if (offerAccount) {
        whatsNew_.setAccountOffer(accountOfferActions());
    }
    if (notes.empty() && !offerAccount) {
        return; // the window is loaded only when it has something to show
    }
    whatsNew_.bind(shell_.context);
    if (Rml::ElementDocument* document = shell_.load("whatsnew.rml")) {
        whatsNew_.setVisibility(shell_.screens.dialog(document, Motion::Entrance::Pop));
        whatsNew_.open(toString(updates_.current()), notes);
    }
}

bool UpdatesPart::offersAccount(bool knownPlayer) {
    const AccountActions& account = online_.accountActions;
    IStorage& storage = *shell_.app.storage;
    const std::string offeredKey(kAccountOfferedSettingKey);
    const auto decision = accountOffer({.available = account.offered && !online_.config.baseUrl.empty(),
                                        .alreadyOffered = storage.setting(offeredKey).has_value(),
                                        .knownPlayer = knownPlayer,
                                        .signedIn = account.email && !account.email().empty()});
    if (decision == AccountOffer::NotNeeded) {
        storage.setSetting(offeredKey, "1"); // never again
    }
    return decision == AccountOffer::Show;
}

AccountOfferActions UpdatesPart::accountOfferActions() {
    AccountOfferActions actions;
    if (!shell_.options.previewUpdate) {
        // Never again: once the page is on screen, not before (Hurbex may close on the notes).
        actions.shown = [this] {
            shell_.app.storage->setSetting(std::string(kAccountOfferedSettingKey), "1");
        };
    }
    actions.email = [this] {
        settings_.openSection("account");
        settings_.account.showSignUp();
    };
    if (online_.accountActions.discord) {
        actions.discord = [this] {
            settings_.openSection("account");
            settings_.account.startDiscord();
        };
    }
    return actions;
}

} // namespace hurbex
