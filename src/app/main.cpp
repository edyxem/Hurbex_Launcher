// Point d'entrée de Hurbex.
// 1. Ouvre la fenêtre (backend RmlUi Win32 + Direct3D 11).
// 2. Assemble les modules (Composition.cpp).
// 3. Boucle : attend un événement Windows (0 % CPU au repos), met à jour, dessine.

#include "BackgroundQueue.h"
#include "Splash.h"
#include "Bench.h"
#include "Composition.h"
#include "FrameScheduler.h"
#include "UiDispatcher.h"
#include "UpdateKey.h"
#include "WindowSleep.h"
#include "hurbex/adapters/AppPaths.h"
#include "hurbex/adapters/FilePicker.h"
#include "hurbex/adapters/WinHttpNetwork.h"
#include "hurbex/adapters/EcdsaSignatureCheck.h"
#include "hurbex/update/UpdateService.h"
#include "hurbex/update/WhatsNew.h"
#include "hurbex/metadata/GalleryService.h"
#include "hurbex/metadata/MetadataService.h"
#include "hurbex/adapters/ShareCardRenderer.h"
#include "hurbex/adapters/WicImageDecoder.h"
#include "hurbex/adapters/WicPhotoImages.h"
#include "hurbex/adapters/SoundPlayer.h"
#include "hurbex/adapters/StartupEntries.h"
#include "hurbex/adapters/Sha256.h"
#include "hurbex/adapters/SingleInstance.h"
#include "hurbex/adapters/SdlGamepads.h"
#include "hurbex/core/Events.h"
#include "hurbex/core/Utf8Path.h"
#include "hurbex/export/DataErase.h"
#include "hurbex/export/DataExport.h"
#include "hurbex/gamepad/GamepadService.h"
#include "hurbex/journal/Journal.h"
#include "hurbex/journal/JournalEvents.h"
#include "hurbex/photos/ProfilePhotos.h"
#include "hurbex/library/CoverService.h"
#include "hurbex/ui/Format.h"
#include "hurbex/library/GameSettings.h"
#include "hurbex/saves/AutoSaveCopy.h"
#include "hurbex/ui/HomeView.h"
#include "hurbex/ui/Motion.h"
#include "hurbex/ui/GameSleep.h"
#include "hurbex/ui/GameViewModel.h"
#include "hurbex/ui/GamepadNavigation.h"
#include "hurbex/ui/WhatsNewViewModel.h"
#include "hurbex/ui/InputMode.h"
#include "hurbex/ui/HomeViewModel.h"
#include "hurbex/ui/InterfaceSize.h"
#include "hurbex/ui/NavViewModel.h"
#include "hurbex/notifications/FriendsNotifier.h"
#include "hurbex/ui/NotificationsViewModel.h"
#include "hurbex/adapters/TrayIcon.h"
#include "Alarm.h"
#include "hurbex/core/FriendsRules.h"
#include "hurbex/ui/PaletteViewModel.h"
#include "hurbex/ui/PhotoViewModel.h"
#include "hurbex/ui/ProfileViewModel.h"
#include "hurbex/ui/SessionViewModel.h"
#include "hurbex/ui/StatsViewModel.h"
#include "hurbex/ui/ScreenHost.h"
#include "hurbex/ui/SettingValues.h"
#include "hurbex/ui/SettingsViewModel.h"
#include "hurbex/ui/AccountOffer.h"
#include "hurbex/ui/AccountViewModel.h"
#include "hurbex/ui/FriendsView.h"
#include "hurbex/ui/FriendsViewModel.h"
#ifdef HURBEX_WITH_SOCIAL
#include "hurbex/platforms/DemoPlatform.h"
#include "hurbex/social/DemoFriends.h"
#include "hurbex/adapters/DpapiSecretStore.h"
#include "hurbex/social/AccountService.h"
#include "hurbex/social/OnlineFriends.h"
#endif
#include "hurbex/ui/VisualsViewModel.h"
#include "hurbex/ui/WelcomeViewModel.h"
#include "hurbex/ui/WindowBarViewModel.h"
#include "hurbex/ui/PlatformsViewModel.h"
#include "hurbex/startup/LauncherStartupService.h"
#include "hurbex/ui/TranslatingSystemInterface.h"
#include "hurbex/ui/CoverRetry.h"
#include "hurbex/ui/Translator.h"

#include <RmlUi/Core.h>
#include <RmlUi/Core/Elements/ElementFormControlInput.h>
#include <RmlUi_Backend.h>
#include <windows.h>
#include <objbase.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <map>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <charconv>
#include <chrono>
#include <format>
#include <iterator>
#include <memory>
#include <optional>
#include <random>
#include <string_view>

namespace {

constexpr int kWidth = 1280;
// The player's last choice: full screen ("1", the default) or the simple window ("0").
constexpr std::string_view kFullScreenKey = "window.fullscreen";
constexpr int kHeight = 800;
// Right stick held: pixels per step (about 33 steps a second, GamepadService::kScrollRepeat).
constexpr float kPadScrollStep = 40.0f;

// What the global shortcuts need (onKeyDown is a plain function given to the backend).
struct ShortcutTargets {
    hurbex::HomeViewModel* home = nullptr;
    hurbex::IStorage* storage = nullptr;
    bool showFrameCounter = false; // F9 (debug builds)
    hurbex::PaletteViewModel* palette = nullptr; // Ctrl K
    hurbex::LaunchService* launch = nullptr;     // F7 (debug): end the running games
    hurbex::INavigator* navigator = nullptr;     // Esc on the pages without their own keys
    std::function<void(hurbex::AnimationLevel)> applyAnimations; // F11 (debug)
    std::function<bool()> closeFriendsPanel;     // Esc in the panel of a friend or a group: true if one was open
    bool fromGamepad = false; // the key is made by a controller's button, not typed
    std::function<void()> keyTyped; // a key of the keyboard: the hints show the keys again
};
ShortcutTargets g_shortcuts;

// Raccourcis globaux. Renvoie false si la touche est « consommée ».
bool onKeyDown(Rml::Context* context, Rml::Input::KeyIdentifier key, int modifiers, float /*dpRatio*/,
               bool priority) {
    if (!priority) {
        return true;
    }
    // A key typed on the keyboard: the hints show the keys again.
    if (!g_shortcuts.fromGamepad && g_shortcuts.keyTyped) {
        g_shortcuts.keyTyped();
    }
    // Ctrl K, from any screen: command palette (opens, or closes if already open).
    if (key == Rml::Input::KI_K && (modifiers & Rml::Input::KM_CTRL) != 0 && g_shortcuts.palette != nullptr) {
        if (g_shortcuts.palette->isOpen()) {
            g_shortcuts.palette->close();
        } else {
            g_shortcuts.palette->open();
        }
        return false;
    }
    // Esc on Statistics, Profile and Settings: back to the previous screen, like the game page
    // (which handles its keys itself). Not while the palette is open (Esc closes it) or while
    // the player types in a text box (Esc belongs to the box).
    const Rml::Element* escFrom = context->GetFocusElement();
    const Rml::String document = escFrom != nullptr && escFrom->GetOwnerDocument() != nullptr
                                     ? escFrom->GetOwnerDocument()->GetId() : Rml::String();
    // Not left to the panel: a text box keeps the key for itself, and the chat has one.
    if (key == Rml::Input::KI_ESCAPE && (document == "friend-doc" || document == "group-doc") &&
        g_shortcuts.closeFriendsPanel && g_shortcuts.closeFriendsPanel()) {
        return false;
    }
    // A panel open over the screen closes itself with Esc: the screen stays.
    const bool inPanel = document == "notes-doc" || document == "friend-doc" || document == "group-doc";
    if (key == Rml::Input::KI_ESCAPE && g_shortcuts.navigator != nullptr && !inPanel &&
        (g_shortcuts.palette == nullptr || !g_shortcuts.palette->isOpen())) {
        const hurbex::Screen screen = g_shortcuts.navigator->current();
        const Rml::Element* focus = context->GetFocusElement();
        const bool typing = focus != nullptr && (focus->GetTagName() == "input" || focus->GetTagName() == "textarea");
        if (!typing && (screen == hurbex::Screen::Stats || screen == hurbex::Screen::Friends ||
                        screen == hurbex::Screen::Profile || screen == hurbex::Screen::Settings)) {
            g_shortcuts.navigator->show(hurbex::parentScreen(screen));
            return false;
        }
    }
#ifndef NDEBUG
    // Development keys only: never in the version given to players.
    if (key == Rml::Input::KI_F8) { // F8 : recharger les styles pendant le développement
        for (int i = 0; i < context->GetNumDocuments(); ++i) {
            context->GetDocument(i)->ReloadStyleSheet();
        }
        return false;
    }
    if (key == Rml::Input::KI_F7 && g_shortcuts.launch != nullptr) {
        // F7 (debug): pretend the running games ended (demo games never end on their own).
        for (const auto& id : g_shortcuts.launch->runningGames()) {
            g_shortcuts.launch->onGameExited(id);
        }
        return false;
    }
    if (key == Rml::Input::KI_F9) { // F9: shows / hides the number of frames drawn (render on demand check)
        g_shortcuts.showFrameCounter = !g_shortcuts.showFrameCounter;
        return false;
    }
    // F11 (debug builds only; F10 is a system key on Windows): cycles the "animations" setting Full -> Reduced -> None,
    // saved in the database, until the Settings screen exists (week 7).
    if (key == Rml::Input::KI_F11 && g_shortcuts.home != nullptr && g_shortcuts.storage != nullptr) {
        const auto level = hurbex::nextAnimationLevel(g_shortcuts.home->animationLevel());
        if (g_shortcuts.applyAnimations) {
            g_shortcuts.applyAnimations(level);
        }
        g_shortcuts.storage->setSetting(std::string(hurbex::kAnimationSettingKey), hurbex::toString(level));
        return false;
    }
#endif
    return true;
}

// "Animation effects" switched off in Windows (Accessibility > Visual effects): the player's
// choice for every program, used until Hurbex's own "animations" setting is chosen.
bool windowsAnimationsOff() {
    BOOL on = TRUE;
    return SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &on, 0) != FALSE && on == FALSE;
}

// The changelog shipped with the app, in the player's language, else in English (empty: not found).
std::string shippedChangelog(const std::filesystem::path& exeDir, const std::string& language) {
    for (const std::string& name : {language, std::string("en")}) {
        std::ifstream in(exeDir / "ui" / "changelog" / (name + ".md"), std::ios::binary);
        if (in) {
            return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        }
    }
    return {};
}

std::string defaultLanguage() {
    // Français si Windows est en français, sinon anglais (réglable dans Paramètres).
    return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_FRENCH ? "fr" : "en";
}

// La ligne de commande contient-elle exactement ce mot (ex. "--demo") ?
bool hasArgument(std::string_view commandLine, std::string_view argument) {
    constexpr std::string_view kSpaces = " \t";
    while (!commandLine.empty()) {
        const auto start = commandLine.find_first_not_of(kSpaces);
        if (start == std::string_view::npos) {
            break;
        }
        commandLine.remove_prefix(start);
        const auto end = commandLine.find_first_of(kSpaces);
        if (commandLine.substr(0, end) == argument) {
            return true;
        }
        commandLine.remove_prefix(end == std::string_view::npos ? commandLine.size() : end);
    }
    return false;
}

// Value of an argument written "--name=value" (no spaces in the value), if present.
std::optional<std::string> argumentValue(std::string_view commandLine, std::string_view prefix) {
    const auto start = commandLine.find(prefix);
    if (start == std::string_view::npos) {
        return std::nullopt;
    }
    auto value = commandLine.substr(start + prefix.size());
    value = value.substr(0, value.find_first_of(" 	"));
    if (value.size() >= 2 && value.front() == '"' && value.back() == '"') {
        value = value.substr(1, value.size() - 2);
    }
    return std::string(value);
}

// Total size of the files of a folder (run on the worker thread, never on the UI thread).
std::uint64_t folderSize(const std::filesystem::path& folder) {
    std::uint64_t total = 0;
    std::error_code ec;
    for (auto it = std::filesystem::recursive_directory_iterator(
             folder, std::filesystem::directory_options::skip_permission_denied, ec);
         it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
        if (ec) {
            break;
        }
        if (it->is_regular_file(ec)) {
            total += it->file_size(ec);
        }
    }
    return total;
}

// Moves the library file aside, with its "-wal" and "-shm" companions:
// hurbex.db -> hurbex.db.broken-20261129-153000. Nothing is deleted.
bool moveLibraryAside(const std::filesystem::path& database) {
    SYSTEMTIME now{};
    GetLocalTime(&now); // not std::format on a clock: see the note in SaveService.cpp
    const std::wstring stamp = std::format(L".broken-{:04}{:02}{:02}-{:02}{:02}{:02}", now.wYear, now.wMonth, now.wDay,
                                           now.wHour, now.wMinute, now.wSecond);
    bool moved = true;
    for (const wchar_t* suffix : {L"", L"-wal", L"-shm"}) {
        auto file = database;
        file += suffix;
        std::error_code ec;
        if (!std::filesystem::exists(file, ec)) {
            continue;
        }
        auto target = database;
        target += stamp + suffix;
        std::filesystem::rename(file, target, ec);
        moved = moved && !ec;
    }
    return moved;
}

// Once a day, a safety copy of the library file (years of playtime are in it).
void makeDailyCopy(const std::filesystem::path& database, hurbex::Journal& journal) {
    const auto copy = hurbex::SqliteStorage::safetyCopyOf(database);
    std::error_code ec;
    const auto made = std::filesystem::last_write_time(copy, ec);
    if (!ec && std::filesystem::file_time_type::clock::now() - made < std::chrono::hours(24)) {
        return;
    }
    journal.write(hurbex::SqliteStorage::safetyCopy(database, copy) ? "library.copied" : "library.copy_failed");
}

constexpr std::string_view kStopped = "hurbex.stopped"; // last line of the journal after a clean stop

// The modules, with the library file. When SQLite cannot open it (in use by another program,
// damaged, or made by a newer Hurbex), the player is asked instead of a crash at every start:
// keep the file aside and start with an empty library, or close Hurbex. Empty = close.
std::unique_ptr<hurbex::App> openApp(hurbex::UiDispatcher& dispatcher, hurbex::LibraryMode mode,
                                    const std::filesystem::path& exeDir, hurbex::Journal& journal) {
    try {
        return std::make_unique<hurbex::App>(dispatcher, mode);
    } catch (const std::exception&) {
        journal.write("library.not_opened");
    }
    hurbex::Translator tr; // the language setting is in the file that cannot be read: Windows' language
    tr.load(exeDir / "ui" / "i18n" / (defaultLanguage() + ".json"));
    const auto wide = [&tr](const char* key) { return hurbex::pathFromUtf8(tr.tr(key)).wstring(); };
    const auto database = hurbex::App::databaseFile(mode);
    const std::wstring question = wide("startup.library_broken") + std::wstring(2, L'\n') + database.wstring();
    if (MessageBoxW(nullptr, question.c_str(), wide("app.title").c_str(), MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) {
        return nullptr;
    }
    if (moveLibraryAside(database)) {
        // First the safety copy of the day (makeDailyCopy), then an empty library.
        std::error_code ec;
        if (std::filesystem::copy_file(hurbex::SqliteStorage::safetyCopyOf(database), database, ec)) {
            try {
                auto app = std::make_unique<hurbex::App>(dispatcher, mode);
                journal.write("library.restored", "from=safety_copy");
                return app;
            } catch (const std::exception&) {
                for (const wchar_t* suffix : {L"", L"-wal", L"-shm"}) { // only the copy just made
                    auto file = database;
                    std::filesystem::remove(file += suffix, ec);
                }
            }
        }
        journal.write("library.restarted_empty");
        try {
            return std::make_unique<hurbex::App>(dispatcher, mode);
        } catch (const std::exception&) {
        }
    }
    MessageBoxW(nullptr, wide("startup.library_failed").c_str(), wide("app.title").c_str(), MB_OK | MB_ICONERROR);
    return nullptr;
}

#ifdef HURBEX_WITH_SOCIAL
// The account as Settings > Account sees it: the answers come from the network thread, the
// dispatcher brings them back to the UI thread.
// `friends` (may be null) is told each time the player signs in or out.
// `openPage` opens the page of Discord in the browser (empty: that login is not offered).
hurbex::AccountActions makeAccountActions(hurbex::AccountService& accounts, hurbex::UiDispatcher& dispatcher,
                                          hurbex::Journal& journal, hurbex::OnlineFriends* friends,
                                          std::function<void(const std::string&)> openPage) {
    using Done = hurbex::AccountActions::Done;
    const auto onUi = [&dispatcher, &journal, friends](const char* what, Done done) {
        return [&dispatcher, &journal, friends, what, done = std::move(done)](hurbex::AccountError error) {
            // Never the e-mail: only what was asked and how it ended.
            const auto result = error == hurbex::AccountError::None ? std::string("ok") : std::string(hurbex::toKey(error));
            journal.write(std::string("account.") + what, "result=" + result);
            dispatcher.post([friends, done, key = std::string(hurbex::toKey(error))] {
                done(key);
                if (friends != nullptr && key.empty()) {
                    friends->sync(); // perhaps signed in now
                }
            });
        };
    };
    using Text = const std::string&;
    hurbex::AccountActions actions;
    actions.offered = true;
    actions.email = [&accounts] {
        const auto who = accounts.account();
        return !who ? std::string() : who->email.empty() ? std::string("Discord") : who->email;
    };
    actions.signUp = [&accounts, onUi](Text email, Text password, Done d) { accounts.signUp(email, password, onUi("sign_up", std::move(d))); };
    actions.confirm = [&accounts, onUi](Text email, Text code, Done d) { accounts.confirm(email, code, onUi("confirm", std::move(d))); };
    actions.resendCode = [&accounts, onUi](Text email, Done d) { accounts.resendCode(email, onUi("resend_code", std::move(d))); };
    actions.signIn = [&accounts, onUi](Text email, Text password, Done d) { accounts.signIn(email, password, onUi("sign_in", std::move(d))); };
    if (openPage) {
        actions.discord = [&accounts, onUi, openPage](Done d) {
            if (const auto page = accounts.startDiscord(onUi("discord", std::move(d))); !page.empty()) {
                openPage(page);
            }
        };
    }
    actions.askReset = [&accounts, onUi](Text email, Done d) { accounts.askReset(email, onUi("ask_reset", std::move(d))); };
    actions.resetPassword = [&accounts, onUi](Text email, Text code, Text password, Done d) {
        accounts.resetPassword(email, code, password, onUi("reset_password", std::move(d)));
    };
    actions.signOut = [&accounts, friends] {
        accounts.signOut();
        if (friends != nullptr) {
            friends->sync();
        }
    };
    if (friends != nullptr) {
        actions.sharing = [friends] {
            return hurbex::friendsKnown(friends->state()) ? std::optional<bool>(friends->state().sharing) : std::nullopt;
        };
        actions.setSharing = [friends](bool on) { friends->setSharing(on); };
        actions.shown = [friends] { return friends->state().shown; };
        actions.setShown = [friends](hurbex::ShownToFriends shown, Done done) { friends->setShown(shown, std::move(done)); };
        actions.page = [friends] { return friends->state().page; };
        actions.setPage = [friends, &journal](bool on, Done done) {
            friends->setPage(on, [&journal, on, done = std::move(done)](const std::string& error) {
                journal.write(on ? "account.page_on" : "account.page_off", "result=" + (error.empty() ? std::string("ok") : error)); // never its code
                done(error);
            });
        };
        actions.blocked = [friends] { return friends->state().blocked; };
        actions.unblock = [friends](const hurbex::FriendId& who, Done done) { friends->unblock(who, std::move(done)); };
        actions.deleteAccount = [friends, &journal](Done done) {
            friends->deleteAccount([&journal, done = std::move(done)](const std::string& error) {
                journal.write("account.delete", "result=" + (error.empty() ? std::string("ok") : error));
                done(error);
            });
        };
        actions.identity = [friends, &accounts] {
            using State = hurbex::AccountIdentity::State;
            const auto& s = friends->state();
            return hurbex::AccountIdentity{!s.me.empty()                                      ? State::Chosen
                                           : s.link == hurbex::FriendsLink::NameNeeded        ? State::Needed
                                           : s.link == hurbex::FriendsLink::Offline ||
                                                   s.link == hurbex::FriendsLink::Unavailable ? State::Offline
                                                                                              : State::Connecting,
                                           s.me, accounts.account().value_or(hurbex::Account{}).discord};
        };
        actions.chooseName = [friends, &journal](Text name, bool sharing, Done done) {
            friends->chooseName(name, sharing, [&journal, done = std::move(done)](const std::string& error) {
                journal.write("account.choose_name", "result=" + (error.empty() ? std::string("ok") : error)); // never the name
                done(error);
            });
        };
    }
    return actions;
}
#endif

} // namespace

int APIENTRY WinMain(HINSTANCE, HINSTANCE, char* commandLine, int) {
    std::string_view arguments = commandLine != nullptr ? commandLine : "";
    // A click on a hurbex:// link starts: hurbex.exe --link "<the link>" (installer/hurbex.iss).
    // Any website can write that link: what follows "--link" is a text to check, never options.
    std::string openedLink;
    if (const auto at = arguments.find("--link "); at != std::string_view::npos) {
        openedLink = arguments.substr(at + 7, 500);
        arguments = arguments.substr(0, at);
    }
    // Trials of the online part, in debug builds only (docs/development.md): several Hurbex on one
    // PC, each with its own data (--try-folder=aya), talking through a server of this PC
    // (--try-online=http://127.0.0.1:54400).
    std::string trialFolder, trialServer;
#ifndef NDEBUG
    trialFolder = argumentValue(arguments, "--try-folder=").value_or("");
    trialServer = argumentValue(arguments, "--try-online=").value_or("");
#endif
    hurbex::SingleInstance instance(hurbex::pathFromUtf8(trialFolder).wstring());
    if (!instance.isFirst()) {
        instance.callFirst(openedLink); // Hurbex is already open: it comes to the front
        return 0;
    }
    if (!trialFolder.empty()) {
        hurbex::paths::useDataDir(hurbex::paths::dataDir() / "trials" / hurbex::pathFromUtf8(trialFolder));
    }

    const auto startTime = std::chrono::steady_clock::now(); // for the "first frame < 1 s" budget
    // --bench never touches the real library: the demo games, or with --showcase the games of the
    // showcase (they have real pictures: the background behind Home is measured too).
    // --showcase: well-known real games for the website screenshots (docs/website-screenshots.md).
    const bool bench = hasArgument(arguments, "--bench");
    const bool showcase = hasArgument(arguments, "--showcase");
    const auto mode = bench && showcase                           ? hurbex::LibraryMode::Showcase
                      : (bench || hasArgument(arguments, "--demo")) ? hurbex::LibraryMode::Demo
                      : showcase                                  ? hurbex::LibraryMode::Showcase
                                                                  : hurbex::LibraryMode::Real;
    const auto exeDir = hurbex::paths::executableDir();
    // "Delete all my data" was asked last time: done now, before the database opens (DataErase.h).
    hurbex::eraseIfAsked(hurbex::paths::dataDir());
    hurbex::UiDispatcher dispatcher;
    // The technical journal (services/journal): hurbex.log, demo.log… beside the database.
    const auto databaseFile = hurbex::App::databaseFile(mode);
    auto journalFile = databaseFile;
    journalFile.replace_extension(".log");
    const auto lastThing = hurbex::Journal::lastThing(journalFile);
    hurbex::Journal journal(journalFile);
    if (!lastThing.empty() && lastThing != kStopped) {
        journal.write("hurbex.previous_stop", "clean=no"); // a crash, killed, or the PC turned off
    }
    journal.write("hurbex.started", "version=" HURBEX_VERSION);
    const auto appHolder = openApp(dispatcher, mode, exeDir, journal);
    if (!appHolder) {
        return 1;
    }
    hurbex::App& app = *appHolder;
    const hurbex::JournalEvents journalEvents(journal, app.bus);

    hurbex::Translator translator;
    const std::string lang = app.storage->setting("language").value_or(defaultLanguage());
    translator.load(exeDir / "ui" / "i18n" / (lang + ".json"));

    // COM on the UI thread (single-threaded apartment): the Windows shell needs it to open links
    // and folders reliably, and the "Open" windows use it too.
    const HRESULT comReady = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (!Backend::Initialize("Hurbex", kWidth, kHeight, true)) {
        return 1;
    }
    // Full screen, without the Windows title bar (Hurbex's own comes down from the top,
    // windowbar.rml), or the simple window if the player chose it last time ("window.fullscreen").
    // --windowed: a normal window of 1280 x 800 whatever the setting (benchmark comparisons).
    const bool windowed = hasArgument(arguments, "--windowed");
    if (windowed) {
        ShowWindow(GetActiveWindow(), SW_RESTORE);
    } else {
        Backend::SetFullScreen(app.storage->setting(std::string(kFullScreenKey)).value_or("1") != "0");
    }
    hurbex::TranslatingSystemInterface systemInterface(*Backend::GetSystemInterface(), translator);
    Rml::SetSystemInterface(&systemInterface);
    Rml::SetRenderInterface(Backend::GetRenderInterface());
    Rml::Initialise();

    Rml::Context* context = Rml::CreateContext("main", Rml::Vector2i(kWidth, kHeight));
    if (context == nullptr) {
        Rml::Shutdown();
        Backend::Shutdown();
        return 1;
    }
    // Interface size (Settings > Appearance): Windows' scale, times this factor. The benchmark
    // always measures 100 % (comparisons between runs).
    const auto applyInterfaceSize = [context](hurbex::InterfaceSize size) {
        Backend::SetInterfaceScale(context, [size](float widthDp, float heightDp) {
            return hurbex::interfaceScale(size, widthDp, heightDp);
        });
    };
    applyInterfaceSize(bench ? hurbex::InterfaceSize::Normal
                             : hurbex::parseInterfaceSize(
                                   app.storage->setting(std::string(hurbex::kInterfaceSizeSettingKey)).value_or("")));

    // Start-up screen (Splash.h): the logo on black right away, while the rest loads. It needs
    // no font, so it comes before them. Not in the benchmark (its first frame is the home screen).
    const auto savedAnimations = hurbex::parseAnimationLevel(
        app.storage->setting(std::string(hurbex::kAnimationSettingKey)).value_or(windowsAnimationsOff() ? "none" : "full"));
    hurbex::Splash splash;
    if (!bench) {
        splash.show(*context, (exeDir / "ui" / "screens" / "splash.rml").string(), savedAnimations);
    }

    // Polices (assets/fonts, licence OFL).
    constexpr std::array kFonts = {"Anybody-Expanded-ExtraBold.ttf", "Anybody-Expanded-SemiBold.ttf",
                                   "Rubik-Regular.ttf",              "Rubik-Medium.ttf",
                                   "Rubik-SemiBold.ttf",             "Oxanium-Medium.ttf",
                                   "Oxanium-Bold.ttf"};
    for (const char* font : kFonts) {
        Rml::LoadFontFace((exeDir / "assets" / "fonts" / font).string(), std::string_view(font) == "Rubik-Regular.ttf");
    }


    // MVVM : le modèle de vue est créé AVANT de charger l'écran qui l'utilise.
    // Platforms the player left out of the library (Platforms screen), before the first list.
    hurbex::PlatformsViewModel::applyExcluded(*app.library, *app.storage);
    hurbex::HomeViewModel home(*app.library, *app.launch, *app.sessions, translator);
    home.setAnimationLevel(savedAnimations);
    if (bench) {
        home.setAnimationLevel(hurbex::AnimationLevel::Full); // always measure the full effects (not saved)
    }
    // Entrances of screens and panels, cascades (mockup screen Animations).
    hurbex::Motion motion;
    motion.setLevel(home.animationLevel());
    home.bind(*context);
    g_shortcuts = {&home, app.storage.get(), false};
    // One place applies the "animations" setting everywhere (Settings, welcome, F11).
    const auto applyAnimations = [&home, &motion, context](hurbex::AnimationLevel level) {
        home.setAnimationLevel(level);
        motion.setLevel(level);
        motion.applyClasses(*context);
    };
    g_shortcuts.applyAnimations = applyAnimations;
    app.bus.subscribe<hurbex::events::PartieTerminee>(
        [&](const hurbex::events::PartieTerminee&) { home.gameEnded(); });

    const auto screenFile = [&](const char* name) { return (exeDir / "ui" / "screens" / name).string(); };
    Rml::ElementDocument* doc = context->LoadDocument(screenFile("home.rml"));
    if (doc == nullptr) {
        Rml::Shutdown();
        Backend::Shutdown();
        return 1;
    }
    hurbex::HomeView homeView(*doc);
    home.setView(&homeView);

    // UI sounds (assets/sfx, Kenney CC0). Setting "ui.sounds" (on/off) and "ui.volume" (0-100).
    hurbex::SoundPlayer sounds(exeDir / "assets" / "sfx", exeDir / "assets" / "music");
    namespace keys = hurbex::settings;
    const auto settingOf = [&app](std::string_view key) { return app.storage->setting(std::string(key)); };
    sounds.setEnabled(!bench && keys::readSwitch(settingOf(keys::kSounds), true));
    sounds.setVolume(static_cast<float>(keys::readVolume(settingOf(keys::kVolume))) / 100.0F);
    // Menu background music (assets/music/menu.ogg, streamed, looped). Setting "ui.music". Never in
    // the benchmark; the track stops while a game runs and comes back after the last one.
    constexpr const char* kMenuMusic = "menu.ogg";
    sounds.setMusicEnabled(keys::kMenuMusicOffered && !bench &&
                           keys::readSwitch(settingOf(keys::kMusic), keys::kMusicOnByDefault));
    sounds.playMusic(kMenuMusic);
    app.launch->setSettings({.closeLauncherAfterGame = keys::readSwitch(settingOf(keys::kCloseLauncher), true)});
    const auto playSound = [&sounds](const char* name) { sounds.play(name); };
    home.setSound(playSound);

    // Navigation: the header is its own document, every screen another one (ScreenHost.h).
    hurbex::ScreenHost screens(nullptr);
    screens.setMotion(&motion);
    hurbex::NavViewModel nav(screens, translator);
    // Address of the online project (assets/online.json; empty = Hurbex stays offline).
    auto online = hurbex::readOnlineConfig(exeDir / "assets" / "online.json");
    if (!trialServer.empty()) {
        online = {};
        online.baseUrl = trialServer;
        online.anonKey = "trial";
        online.discord = true;
    }
    // Account (Settings > Account). Its own network thread: signing in never waits behind the covers.
    // The session waits on the disk, encrypted by Windows ("account.dat", erased with the rest by
    // "Delete all my data"). Not in the demo, the showcase or the benchmark.
    hurbex::AccountActions accountActions;
#ifdef HURBEX_WITH_SOCIAL
    hurbex::DpapiSecretStore accountStore(hurbex::paths::dataDir() / "account.dat");
    hurbex::WinHttpNetwork accountNetwork;
    const bool withAccount = !bench && (mode == hurbex::LibraryMode::Real || !trialServer.empty());
    hurbex::AccountService accounts(
        accountNetwork, accountStore,
        hurbex::AccountConfig{withAccount ? online.baseUrl : std::string(), online.anonKey, {}, hurbex::sha256});
    if (withAccount) {
        accounts.restore();
    }
    std::unique_ptr<hurbex::Alarm> syncAlarm;
    hurbex::OnlineFriends* onlineFriends = nullptr; // `friends` below, when they are not the fake ones
#endif
    // Friends (v1.1): the ones of the online service, or the fake ones of the demo. Without friends
    // to show, no Friends tab.
    std::unique_ptr<hurbex::IFriends> friends;
    std::function<void()> fakeNews; // --demo: something a friend does, a moment after the start
#ifdef HURBEX_WITH_SOCIAL
    if (withAccount && !online.baseUrl.empty()) {
        auto service = std::make_unique<hurbex::OnlineFriends>(
            accountNetwork, accounts,
            hurbex::OnlineFriendsConfig{.baseUrl = online.baseUrl,
                                        .anonKey = online.anonKey,
                                        .onUi = [&dispatcher](std::function<void()> work, bool quietly) {
                                            quietly ? dispatcher.postQuiet(std::move(work)) : dispatcher.post(std::move(work));
                                        },
                                        .wakeAfter = [&syncAlarm](std::chrono::seconds s) { syncAlarm->set(hurbex::Clock::now() + s); }});
        onlineFriends = service.get();
        // Friends write with emojis, which our fonts do not have (2.4 MB, so only with an account service).
        Rml::LoadFontFace(hurbex::paths::symbolFont().string(), true);
        syncAlarm = std::make_unique<hurbex::Alarm>(dispatcher, [onlineFriends] { onlineFriends->sync(); }, true);
        friends = std::move(service);
    } else if (mode == hurbex::LibraryMode::Demo) {
        std::vector<std::string> names;
        for (const auto& game : hurbex::DemoPlatform{}.detect()) {
            names.push_back(game.name);
        }
        auto demo = std::make_unique<hurbex::DemoFriends>(names, [&translator](const std::string& key) { return translator.tr(key); });
        if (const auto count = argumentValue(arguments, "--friends=")) { // many friends, to try the screens
            std::size_t total = 0;
            std::from_chars(count->data(), count->data() + count->size(), total);
            demo->fillUpTo(std::min<std::size_t>(total, 1000));
        }
        if (!bench) { // the benchmark measures Home with its friends, at rest: nothing must arrive
            fakeNews = [&translator, fake = demo.get()] { fake->receive("aya", translator.tr("friends.demo_aya_3")); };
        }
        friends = std::move(demo);
    }
    std::function<void(const std::string&)> openDiscord;
    if (!trialServer.empty()) { // no browser in a trial: the address waits in a file (docs/development.md)
        openDiscord = [](const std::string& page) { std::ofstream(hurbex::paths::dataDir() / "discord.txt") << page; };
    } else if (online.discord || mode == hurbex::LibraryMode::Demo) {
        openDiscord = [&app](const std::string& page) { app.system.openUri(page); };
    }
    accountActions = makeAccountActions(accounts, dispatcher, journal, onlineFriends, openDiscord);
    accountActions.suggestName = [&app, &translator](bool another) {
        const auto local = app.storage->setting(hurbex::ProfileViewModel::kNameSetting).value_or("");
        const bool any = another || local.empty();
        return hurbex::suggestedPlayerName(local, translator.tr("account.name_fallback"),
                                           any ? 1000 + std::random_device{}() % 9000 : 0);
    };
#endif
    // The Windows "Open" and "Save as" windows, owned by the Hurbex window (the active window
    // of this thread), with translated file filters.
    const auto makePicker = [&translator] {
        const auto wide = [&translator](const char* key) { return hurbex::pathFromUtf8(translator.tr(key)).wstring(); };
        return hurbex::FilePicker(GetActiveWindow(), {.pictures = wide("files.pictures"),
                                                      .programs = wide("files.programs"),
                                                      .exportFile = wide("files.export"),
                                                      .png = wide("files.png")});
    };
    // The round photos (F-PL-10): the player's, and the ones of their friends. Declared before the
    // queue that works for them: it stops first.
    static hurbex::WicPhotoImages photoImages;
    std::unique_ptr<hurbex::ProfilePhotos> photos;
    hurbex::BackgroundQueue background(dispatcher);
    hurbex::PhotoLinks photoLinks;
    photoLinks.run = [&background](std::function<void()> work, std::function<void()> done) { background.run(std::move(work), std::move(done)); };
    photoLinks.sha256 = hurbex::sha256;
#ifdef HURBEX_WITH_SOCIAL
    if (onlineFriends != nullptr) {
        photoLinks.send = [onlineFriends](const std::string& jpeg, std::function<void(std::string)> done) { onlineFriends->sendPhoto(jpeg, std::move(done)); };
        photoLinks.ask = [onlineFriends](const std::vector<hurbex::FriendId>& who, auto done) { onlineFriends->askPhotos(who, std::move(done)); };
        photoLinks.discordPhotos = trialServer.empty() ? "https://cdn.discordapp.com/avatars/" : trialServer + "/avatars/";
        photoLinks.download = [&accountNetwork, &dispatcher](const std::string& url, std::function<void(std::string)> done) {
            accountNetwork.get(url, {}, [&dispatcher, done = std::move(done)](hurbex::HttpResponse r) {
                const bool good = r.status == 200 && r.body.size() < 8'000'000;
                dispatcher.post([done, bytes = good ? std::move(r.body) : std::string()] { done(bytes); });
            });
        };
    }
#endif
    photos = std::make_unique<hurbex::ProfilePhotos>(photoImages, *app.storage, hurbex::paths::dataDir() / (mode == hurbex::LibraryMode::Real ? "photos" : "demo-photos"), std::move(photoLinks));
    hurbex::PhotoViewModel myPhoto(translator, {
        .current = [&photos] { return photos->mine(); },
        .choose =
            [&dispatcher, &photos, makePicker](std::function<void(bool, bool)> done) {
                // After the click (see pickProgram below): the "Open" window runs its own loop.
                dispatcher.post([&photos, makePicker, done] {
                    const auto picture = makePicker().pickFile(hurbex::FileKind::Picture, {});
                    if (!picture) {
                        done(false, false);
                        return;
                    }
                    photos->choose(*picture, [done](bool ok) { done(true, ok); });
                });
            },
        .remove = [&photos] { photos->remove(); },
    });
    photos->onChanged([&myPhoto] { myPhoto.refresh(); });
    if (accountActions.deleteAccount) {
        accountActions.deleteAccount = [&photos, erase = accountActions.deleteAccount](hurbex::AccountActions::Done done) {
            erase([&photos, done = std::move(done)](const std::string& error) {
                if (error.empty() && photos) {
                    photos->accountDeleted(); // what is on this PC does not change
                }
                done(error);
            });
        };
    }
    nav.setFriendsOffered(friends != nullptr);
    nav.bind(*context);
    myPhoto.bind(*context, "nav");
    screens.setHeader(context->LoadDocument(screenFile("header.rml")));
    screens.add(hurbex::Screen::Home, doc);
    screens.onScreenChanged([&sounds](hurbex::Screen) { sounds.play("ui/enter.wav"); });

    // Game page. Disk work (folder size, save copies) runs on the background queue.
    if (mode == hurbex::LibraryMode::Real) {
        background.run([databaseFile, &journal] { makeDailyCopy(databaseFile, journal); }, [] {});
    }
    hurbex::GameSettings gameSettings(*app.storage);
    home.setNavigator(&screens);
    home.setGameSettings(&gameSettings);
    home.setStorage(app.storage.get());
    home.setOpenFolder([&app](const std::filesystem::path& folder) { app.system.openFolder(folder); });

    // Covers chosen by the player: made in Hurbex's own folder ("covers"), drawn instead of the
    // colour gradient on the cards and the game page.
    hurbex::WicCoverImages coverImages;
    hurbex::CoverService covers(*app.storage, coverImages, hurbex::paths::dataDir() / "covers");
    homeView.setPicturesFolder(hurbex::pathToUtf8(hurbex::paths::dataDir() / "covers"));
    homeView.setOnPicturesFreed([] { Backend::TrimGraphicsMemory(); });
    // A cover the screen could not read (file busy for a moment) is asked for again a little
    // later, under a slightly different name (CoverRetry.h): otherwise its card stays empty.
    hurbex::CoverRetry coverRetry;
    const auto coverOf = [&covers, &coverRetry](const hurbex::GameId& id) {
        const auto file = covers.cover(id);
        return file ? coverRetry.pathFor(hurbex::pathToUtf8(*file)) : std::string();
    };
    home.setCoverLookup(coverOf);
    home.setReflectionLookup([&covers](const hurbex::GameId& id) {
        const auto file = covers.reflection(id);
        return file ? hurbex::pathToUtf8(*file) : std::string();
    });
    // The tint of each cover (CoverTint.h): the colour of the backgrounds for that game.
    const auto tintOf = [&covers](const hurbex::GameId& id) -> std::optional<hurbex::Rgb> {
        const auto tint = covers.tint(id);
        return tint ? std::optional<hurbex::Rgb>(hurbex::Rgb{tint->r, tint->g, tint->b}) : std::nullopt;
    };
    home.setTintLookup(tintOf);
    // The picture behind Home, as chosen for each game in "Edit the visuals" (the banner by
    // default), unless the player turned it off for every game (Settings > Look).
    home.setBannerLookup([&covers](const hurbex::GameId& id) {
        const auto file = covers.backdrop(id);
        return file ? hurbex::pathToUtf8(*file) : std::string();
    });
    home.setBackdropEnabled(keys::readSwitch(settingOf(keys::kHomeBackdrop), true));
    // The view the player chose last (V): carousel, grid or shelf.
    // The benchmark: always the carousel, or the view asked with --view=.
    home.setHomeView((bench ? argumentValue(arguments, "--view=") : settingOf(keys::kHomeView)).value_or(""));
    home.setHomeViewSaver([&app](const std::string& key) { app.storage->setSetting(std::string(keys::kHomeView), key); });
    homeView.setOnShelfRoom([&home](int room) { home.setShelfRoom(room); });
    // The info panel on the left: shown unless the player hid it last time (I, L3).
    home.setSheetShown(keys::readSwitch(settingOf(keys::kHomeSheet), true));
    home.setSheetSaver([&app](bool shown) {
        app.storage->setSetting(std::string(keys::kHomeSheet), keys::writeSwitch(shown));
    });
    bool coverRetryPending = false;

    // Covers from SteamGridDB, through the Supabase function that keeps the API key
    // (assets/online.json; empty = offline). Only for games without a cover, asked once each,
    // when "Get covers and information online" is on. The network has its own thread.
    hurbex::WinHttpNetwork network;
    hurbex::MetadataService metadata(
        network, *app.storage,
        hurbex::MetadataLinks{
            .endpoint = online.metadataEndpoint,
            .anonKey = online.anonKey,
            .hasCover = [&covers](const hurbex::GameId& id) { return covers.hasOnlineCover(id); },
            .saveCover = [&covers](const hurbex::GameId& id,
                                   const std::filesystem::path& picture) { return covers.importOnlineCover(id, picture); },
            // Online banner only: a banner chosen by the player never stops the automatic one
            // from being downloaded ("Original banner" then works without the network).
            // A banner downloaded before the sharp copy behind Home existed is downloaded again once.
            .hasBanner =
                [&covers](const hurbex::GameId& id) {
                    return covers.hasOnlineBanner(id) && covers.hasOnlineBannerBackdrop(id);
                },
            .saveBanner = [&covers](const hurbex::GameId& id,
                                    const std::filesystem::path& picture) { return covers.importBanner(id, picture); },
            .language = hurbex::isFrench(translator.tr("app.locale")) ? "fr" : "en"},
        hurbex::paths::dataDir() / "covers" / "downloads");
    // The other covers and banners of the "Edit the visuals" window (GalleryService.h), through the
    // server function "visuals" (the SteamGridDB key stays there). Its small pictures live in
    // covers/gallery, only while the window is open; a choice becomes the player's picture.
    hurbex::GalleryService gallery(
        network,
        hurbex::GalleryLinks{
            .endpoint = online.visualsEndpoint,
            .anonKey = online.anonKey,
            .language = hurbex::isFrench(translator.tr("app.locale")) ? "fr" : "en",
            .makeThumbnail =
                [](const std::filesystem::path& picture, const std::filesystem::path& target, hurbex::VisualKind kind) {
                    return kind == hurbex::VisualKind::Cover
                               ? hurbex::WicCoverImages::makeThumbnail(picture, target, 150, 210)  // 5:7
                               : hurbex::WicCoverImages::makeThumbnail(picture, target, 310, 100); // 31:10
                },
            .saveChoice =
                [&covers](const hurbex::GameId& id, hurbex::VisualKind kind, const std::filesystem::path& picture) {
                    return kind == hurbex::VisualKind::Cover    ? covers.importCover(id, picture)
                           : kind == hurbex::VisualKind::Banner ? covers.importChosenBanner(id, picture)
                                                                : covers.importBackdrop(id, picture);
                }},
        hurbex::paths::dataDir() / "covers" / "gallery");
    // What was found online, kept in memory (the database is read once per game); emptied when
    // a new answer arrives.
    auto infoCache = std::make_shared<std::map<hurbex::GameId, hurbex::GameInfo>>();
    const bool playerReadsFrench = hurbex::isFrench(translator.tr("app.locale"));
    const auto infoOf = [&metadata, &translator, infoCache, playerReadsFrench](const hurbex::GameId& id) {
        if (const auto it = infoCache->find(id); it != infoCache->end()) {
            return it->second;
        }
        hurbex::GameInfo info;
        if (const auto page = metadata.cached(id)) {
            info.name = page->name;
            info.description = page->description;
            info.english = playerReadsFrench && page->descriptionLang != "fr" && !page->description.empty();
            info.mode = page->mode;
            info.translated = !page->translatedFrom.empty() && !page->description.empty();
            // IGDB gives its genres in English: shown in the player's language ("genre" in the
            // translation files). Steam's genres are already translated: shown as they are.
            for (const auto& genre : page->genres) {
                const std::string key = "genre." + genre;
                info.genres.push_back(translator.has(key) ? translator.tr(key) : genre);
            }
        }
        infoCache->emplace(id, info);
        return info;
    };
    home.setInfoLookup(infoOf);
    auto coversRefreshPending = std::make_shared<std::atomic<bool>>(false);
    auto fetchesLeft = std::make_shared<std::atomic<int>>(0);
    const auto fetchCovers = [&app, &metadata, &dispatcher, &home, &translator, coversRefreshPending, fetchesLeft,
                              infoCache, settingOf] {
        if (!hurbex::settings::readSwitch(settingOf(hurbex::settings::kMetadataOnline), true)) {
            home.setActivity({});
            return;
        }
        // The toolbar says how many games are still waiting for their cover and details.
        const auto showLeft = [&home, &translator](int left) {
            home.setActivity(left > 0 ? translator.tr("home.fetching_before") + std::to_string(left) +
                                            translator.tr("home.fetching_after")
                                      : std::string());
        };
        for (const auto& game : app.library->games({})) {
            if (game.platform == hurbex::PlatformId::Demo) {
                continue; // invented names: nothing to find
            }
            ++*fetchesLeft;
            metadata.fetch(game, [&dispatcher, &home, coversRefreshPending, fetchesLeft, infoCache, showLeft](bool changed) {
                const int left = --*fetchesLeft;
                if (!changed && left > 0) {
                    return; // already known: nothing to show
                }
                // Network thread: one refresh of the screen for a burst of new covers and pages.
                const bool refresh = changed && !coversRefreshPending->exchange(true);
                dispatcher.post([&home, coversRefreshPending, infoCache, showLeft, left, refresh] {
                    showLeft(left);
                    if (refresh) {
                        coversRefreshPending->store(false);
                        infoCache->clear();
                        home.refresh();
                    }
                });
            });
        }
        if (fetchesLeft->load() == 0) {
            home.setActivity({});
        }
    };
    app.beforeEveryScan = [&home, &translator] { home.setActivity(translator.tr("home.scanning")); };
    app.afterEveryScan = fetchCovers;
    fetchCovers();
    // Covers made before their corners were rounded: rounded once, on a worker thread.
    if (settingOf("covers.rounded").value_or("") != "1") {
        background.run(
            [] {
                std::error_code ec;
                for (const auto& entry : std::filesystem::directory_iterator(hurbex::paths::dataDir() / "covers", ec)) {
                    if (entry.path().extension() == ".tga") {
                        hurbex::roundTgaCorners(entry.path(), hurbex::WicCoverImages::kCornerRadius);
                    }
                }
            },
            [&app, &home] {
                app.storage->setSetting("covers.rounded", "1");
                home.refresh();
            });
    }
    // Covers made before tints and reflections existed: both are made once, on the worker thread.
    {
        auto ids = std::make_shared<std::vector<hurbex::GameId>>();
        for (const auto& game : app.library->games()) {
            ids->push_back(game.id);
        }
        auto computed = std::make_shared<bool>(false);
        background.run(
            [&covers, ids, computed] {
                for (const auto& id : *ids) {
                    *computed = covers.computeMissingTint(id) || *computed;
                    *computed = covers.computeMissingReflection(id) || *computed;
                }
            },
            [&home, computed] {
                if (*computed) {
                    home.refresh();
                }
            });
    }
    home.refresh(); // the cards were built before the covers and the storage were known
    home.refresh(); // with the collections
    hurbex::GameActions gameActions;
    hurbex::VisualsViewModel* visualsWindow = nullptr; // made after the game page (below)
    gameActions.openFolder = [&app](const std::filesystem::path& folder) { app.system.openFolder(folder); };
    gameActions.folderSize = [&background](const std::filesystem::path& folder,
                                           std::function<void(std::uint64_t)> done) {
        auto bytes = std::make_shared<std::uint64_t>(0);
        background.run([folder, bytes] { *bytes = folderSize(folder); }, [bytes, done] { done(*bytes); });
    };
    gameActions.backup = [&app, &background](const hurbex::GameId& id, const std::filesystem::path& folder,
                                             std::function<void(bool)> done) {
        auto ok = std::make_shared<bool>(false);
        background.run([&app, id, folder, ok] { *ok = app.saves->backup(id, folder, false).has_value(); },
                       [ok, done] { done(*ok); });
    };
    gameActions.restore = [&app, &background, &journal](const hurbex::SaveCopy& copy, const std::filesystem::path& folder,
                                              std::function<void(bool)> done) {
        // The game's own folder is never a saves folder (a restore would replace the game).
        const auto game = app.library->find(copy.game);
        const auto gameFolder = game ? game->installDir : std::filesystem::path();
        auto ok = std::make_shared<bool>(false);
        background.run([&app, copy, folder, gameFolder, ok, &journal] {
            *ok = app.saves->restore(copy, folder, gameFolder);
            journal.write(*ok ? "saves.restored" : "saves.restore_failed");
        },
                       [ok, done] { done(*ok); });
    };
    gameActions.saveFolderAllowed = [&app](const std::filesystem::path& folder, const std::filesystem::path& gameFolder) {
        return app.saves->check(folder, gameFolder) == hurbex::SaveFolderProblem::None;
    };
    gameActions.pathExists = [&background](const std::filesystem::path& path, std::function<void(bool)> done) {
        auto exists = std::make_shared<bool>(true);
        background.run(
            [path, exists] {
                std::error_code error;
                // An access error is not "missing": no false alarm.
                *exists = std::filesystem::exists(path, error) || static_cast<bool>(error);
            },
            [exists, done] { done(*exists); });
    };
    gameActions.rescan = [&app, &home](std::function<void()> done) {
        app.refreshLibraryInBackground([&home, done] {
            home.refresh();
            done();
        });
    };
    gameActions.cover = coverOf;
    gameActions.info = infoOf;
    // The Windows "Open" / "Save as" windows run their own message loop: never open one inside
    // an RmlUi event (a click), RmlUi would get new events while still handling the click and
    // crash. They open right after the click, from the UI dispatcher.
    gameActions.pickProgram = [makePicker, &dispatcher](const std::filesystem::path& folder,
                                                        std::function<void(std::optional<std::filesystem::path>)> done) {
        dispatcher.post([makePicker, folder, done] { done(makePicker().pickFile(hurbex::FileKind::Program, folder)); });
    };
    gameActions.pickFolder = [makePicker, &dispatcher](const std::filesystem::path& folder,
                                                       std::function<void(std::optional<std::filesystem::path>)> done) {
        dispatcher.post([makePicker, folder, done] {
            const auto chosen = makePicker().pickFolders(folder, false);
            done(chosen.empty() ? std::nullopt : std::optional<std::filesystem::path>(chosen.front()));
        });
    };
    gameActions.editVisuals = [&visualsWindow](const hurbex::GameId& id) {
        if (visualsWindow != nullptr) {
            visualsWindow->open(id);
        }
    };
    gameActions.banner = [&covers](const hurbex::GameId& id) {
        const auto file = covers.banner(id);
        return file ? hurbex::pathToUtf8(*file) : std::string();
    };
    gameActions.tint = tintOf;
    hurbex::GameViewModel gamePage(*app.library, *app.launch, *app.sessions, *app.storage, gameSettings, screens,
                                   translator, gameActions);
    gamePage.bind(*context);
    gamePage.setSound(playSound);
    screens.add(hurbex::Screen::Game, context->LoadDocument(screenFile("game.rml")));
    screens.setGameOpener([&gamePage](const hurbex::GameId& id) { gamePage.open(id); });
    app.bus.subscribe<hurbex::events::PartieTerminee>(
        [&gamePage](const hurbex::events::PartieTerminee&) { gamePage.gameEnded(); });
    // After each session, the saves are copied on the background queue (AutoSaveCopy.h). Never in
    // demo and showcase modes. The job uses `app` only: it outlives the queue.
    std::optional<hurbex::AutoSaveCopy> autoSaveCopy;
    if (mode == hurbex::LibraryMode::Real) {
        autoSaveCopy.emplace(
            *app.storage, app.bus, *app.saves,
            [&app](const hurbex::GameId& id) { return hurbex::GameSettings(*app.storage).load(id).saveFolder; },
            [&background](std::function<void()> job) { background.run(std::move(job)); });
    }
    app.bus.subscribe<hurbex::events::SauvegardeCopiee>([&](const hurbex::events::SauvegardeCopiee& e) {
        if (e.copy.automatic) { // published on the queue's thread; "Copy now" refreshes the page itself
            dispatcher.post([&gamePage, id = e.copy.game] { gamePage.savesCopied(id); });
        }
    });

    // RmlUi could not read a cover: the cards and the game page ask for it again in a moment.
    // The wait has its own small thread (the worker queue must not be blocked for 15 s); the
    // screens are rebuilt on the UI thread. Stopped at once when Hurbex closes.
    std::jthread coverRetryTimer;
    systemInterface.setOnTextureFailed([&](const std::string& file) {
        if (!coverRetry.failed(file) || coverRetryPending) {
            return;
        }
        coverRetryPending = true;
        const auto wait = std::chrono::milliseconds(coverRetry.waitMilliseconds(file));
        coverRetryTimer = std::jthread([&dispatcher, &home, &gamePage, &coverRetryPending, wait](std::stop_token stop) {
            std::mutex mutex;
            std::condition_variable_any wake;
            std::unique_lock lock(mutex);
            wake.wait_for(lock, stop, wait, [] { return false; }); // returns early only when stopped
            if (stop.stop_requested()) {
                return;
            }
            dispatcher.post([&home, &gamePage, &coverRetryPending] {
                coverRetryPending = false;
                home.refresh();
                gamePage.refresh();
            });
        });
    });

    // "Edit the visuals" window (VisualsViewModel.h): name, cover, banner and Home background of a game, above the
    // game page. Every change refreshes the cards and the page.
    const auto pathOf = [](const std::optional<std::filesystem::path>& file) {
        return file ? hurbex::pathToUtf8(*file) : std::string();
    };
    hurbex::VisualsViewModel visualsPage(
        *app.library, gallery, translator,
        hurbex::VisualsActions{
            .post = [&dispatcher](std::function<void()> work) { dispatcher.post(std::move(work)); },
            .background = [&background](std::function<void()> work,
                                        std::function<void()> done) { background.run(std::move(work), std::move(done)); },
            .cover = [&covers, pathOf](const hurbex::GameId& id) { return pathOf(covers.cover(id)); },
            .banner = [&covers, pathOf](const hurbex::GameId& id) { return pathOf(covers.banner(id)); },
            .hasChosen =
                [&covers](const hurbex::GameId& id, hurbex::VisualKind kind) {
                    return kind == hurbex::VisualKind::Cover    ? covers.hasChosenCover(id)
                           : kind == hurbex::VisualKind::Banner ? covers.hasChosenBanner(id)
                                                                : covers.hasBackdropPicture(id);
                },
            .pickPicture =
                [makePicker, &dispatcher](std::function<void(std::optional<std::filesystem::path>)> done) {
                    // After the click (see pickProgram above): the "Open" window runs its own loop.
                    dispatcher.post([makePicker, done] { done(makePicker().pickFile(hurbex::FileKind::Picture, {})); });
                },
            .importPicture =
                [&covers](const hurbex::GameId& id, hurbex::VisualKind kind, const std::filesystem::path& picture) {
                    return kind == hurbex::VisualKind::Cover    ? covers.importCover(id, picture)
                           : kind == hurbex::VisualKind::Banner ? covers.importChosenBanner(id, picture)
                                                                : covers.importBackdrop(id, picture);
                },
            .reset =
                [&covers](const hurbex::GameId& id, hurbex::VisualKind kind) {
                    if (kind == hurbex::VisualKind::Cover) {
                        covers.resetCover(id);
                    } else if (kind == hurbex::VisualKind::Banner) {
                        covers.resetBanner(id);
                    }
                },
            .backdrop = [&covers, pathOf](const hurbex::GameId& id) { return pathOf(covers.backdrop(id)); },
            .backdropSource =
                [&covers](const hurbex::GameId& id) { return hurbex::backdropSourceText(covers.backdropSource(id)); },
            .setBackdropSource =
                [&covers](const hurbex::GameId& id, const std::string& source) {
                    (void)covers.setBackdropSource(id, hurbex::backdropSourceFrom(source));
                },
            .changed =
                [&home, &gamePage](const hurbex::GameId&) {
                    home.refresh();
                    gamePage.refresh();
                }});
    visualsPage.bind(*context);
    Rml::ElementDocument* visualsDoc = context->LoadDocument(screenFile("visuals.rml"));
    if (visualsDoc != nullptr) {
        visualsDoc->Hide();
    }
    visualsPage.setVisibility([&screens, &motion, visualsDoc](bool visible) {
        if (visualsDoc == nullptr) {
            return;
        }
        if (visible) {
            visualsDoc->Show(Rml::ModalFlag::Modal, Rml::FocusFlag::Document);
            motion.enter(*visualsDoc, hurbex::Motion::Entrance::Pop);
        } else {
            visualsDoc->Hide();
            if (Rml::ElementDocument* current = screens.document(screens.current())) {
                current->Focus();
            }
        }
    });
    visualsWindow = &visualsPage;
    // Small pictures left by a Hurbex closed with the window open: deleted at start.
    background.run([&gallery] { gallery.clearThumbnails(); }, [] {});

    // Statistics screen: recomputed each time it is shown (sessions may have changed).
    hurbex::StatsViewModel statsPage(*app.storage, *app.library, translator);
    statsPage.setCoverLookup(coverOf);
    statsPage.bind(*context);
    screens.add(hurbex::Screen::Stats, context->LoadDocument(screenFile("stats.rml")));
    screens.onScreenChanged([&statsPage](hurbex::Screen s) {
        if (s == hurbex::Screen::Stats) {
            statsPage.refresh();
        }
    });

    // Friends screen, and over it the panel of one friend (same view-model) or of a group.
    std::function<void()> openAccount; // Settings > Account, once that screen exists (below)
    bool backToFriends = false;        // it was opened from Friends: back there once signed in
    std::unique_ptr<hurbex::FriendsKit> friendsKit;
    std::unique_ptr<hurbex::GroupsViewModel> groupsPanel;
    std::unique_ptr<hurbex::FriendsViewModel> friendsPage;
    std::unique_ptr<hurbex::FriendsView> friendsView;
    Rml::ElementDocument* friendDoc = nullptr;
    Rml::ElementDocument* groupDoc = nullptr;
    if (friends) {
        const auto later = [&homeView](float seconds, std::function<void()> work) { homeView.later(seconds, std::move(work)); };
        friendsKit = std::make_unique<hurbex::FriendsKit>(*app.library, translator);
        friendsKit->setCoverLookup(coverOf);
        friendsKit->setPhotoLookup([&photos](const hurbex::FriendId& id) { return photos->of(id); });
        friendsKit->setStats([&home]() -> const hurbex::GameStatsById& { return home.stats(); });
        friendsKit->setModeLookup([&app, &friends, infoOf](const hurbex::GameId& id) {
            const auto game = app.library->find(id);
            if (!game || game->platform != hurbex::PlatformId::Demo) {
                return infoOf(id).mode;
            }
            // Invented games: nothing online about them, the lists of the fake friends say it.
            for (const auto& f : friends->state().friends) {
                for (const auto& known : f.games) {
                    if (hurbex::sameGame(known.name, game->name)) {
                        return known.mode;
                    }
                }
            }
            return hurbex::PlayMode::Unknown;
        });
        groupsPanel = std::make_unique<hurbex::GroupsViewModel>(*friends, *friendsKit);
        groupsPanel->setTimer(later);
        friendsPage = std::make_unique<hurbex::FriendsViewModel>(*friends, *friendsKit, *app.storage, *groupsPanel);
        friendsPage->setTintLookup(tintOf);
        friendsPage->setTimer(later);
        friendsPage->setPlay([&app, &gameSettings, &translator, &sounds](const hurbex::GameId& id) -> std::string {
            const auto game = app.library->find(id);
            if (!game) {
                return {};
            }
            const auto result = app.launch->play(*game, gameSettings.launchOptions(id));
            if (!result.ok) {
                sounds.play("ui/deny.wav");
                return translator.tr(result.error);
            }
            return result.alreadyRunning ? translator.tr("home.already_running") : std::string();
        });
        groupsPanel->bind(*context);
        friendsPage->bind(*context);
        Rml::ElementDocument* page = context->LoadDocument(screenFile("friends.rml"));
        friendDoc = context->LoadDocument(screenFile("friend.rml"));
        groupDoc = context->LoadDocument(screenFile("group.rml"));
        if (page != nullptr && friendDoc != nullptr && groupDoc != nullptr) {
            friendDoc->Hide();
            groupDoc->Hide();
            screens.add(hurbex::Screen::Friends, page);
            friendsView = std::make_unique<hurbex::FriendsView>(*page, *friendDoc, *groupDoc, *friendsPage, later);
            friendsPage->setView(friendsView.get());
            groupsPanel->setView(friendsView.get());
            const auto panelVisibility = [&screens, &motion](Rml::ElementDocument* panel) {
                return [&screens, &motion, panel](bool visible) {
                    if (visible) {
                        panel->Show(Rml::ModalFlag::Modal, Rml::FocusFlag::Document);
                        motion.enter(*panel, hurbex::Motion::Entrance::Panel);
                    } else {
                        panel->Hide();
                        if (Rml::ElementDocument* current = screens.document(screens.current())) {
                            current->Focus();
                        }
                    }
                };
            };
            friendsPage->setPanelVisibility(panelVisibility(friendDoc));
            groupsPanel->setPanelVisibility(panelVisibility(groupDoc));
            // The friends' column of Home. A click opens that friend's panel on the Friends screen.
            home.setFriendActions({
                .open =
                    [&screens, &friendsPage](const std::string& id) {
                        screens.show(hurbex::Screen::Friends);
                        friendsPage->openFrom(id, false);
                    },
                .all = [&screens] { screens.show(hurbex::Screen::Friends); },
                .add =
                    [&screens, &friendsPage] {
                        screens.show(hurbex::Screen::Friends);
                        friendsPage->startAdding();
                    },
            });
            homeView.setOnFriendsRoom([&home](int room) { home.setFriendsRoom(room); });
            friendsPage->setSignIn([&openAccount, &backToFriends] {
                if (openAccount) {
                    openAccount();
                    backToFriends = true;
                }
            });
            friendsPage->setOnFriends([&home, &gamePage, &friends](const std::vector<hurbex::FriendVM>& all) {
                std::vector<hurbex::HomeFriendVM> column;
                for (const auto& f : all) {
                    column.push_back({f.id, f.ini, f.tone, f.photo, f.name, f.status, f.art, f.online, f.live});
                }
                home.setFriendsKnown(hurbex::friendsKnown(friends->state()));
                gamePage.setFriendsKnown(hurbex::friendsKnown(friends->state()));
                home.setFriends(std::move(column));
            });
            screens.onScreenChanged([&friendsPage](hurbex::Screen s) {
                if (s == hurbex::Screen::Friends) {
                    friendsPage->show();
                } else {
                    friendsPage->hide();
                }
            });
        }
    }

    g_shortcuts.closeFriendsPanel = [&friendsPage, &groupsPanel] {
        const bool open = (friendsPage && friendsPage->panelOpen()) || (groupsPanel && groupsPanel->panelOpen());
        if (open && !friendsPage->closeMenu()) {
            friendsPage->closePanel();
            groupsPanel->close();
        }
        return open;
    };
    // The document whose tabs LB and RB change: the panel open over the Friends screen, if any.
    const auto tabsDocument = [&](Rml::ElementDocument* screenDocument) {
        if (friendsPage && friendsPage->panelOpen()) {
            return friendDoc;
        }
        return groupsPanel && groupsPanel->panelOpen() ? groupDoc : screenDocument;
    };

    // Local profile: level, XP, badges. The header shows its initials.
    hurbex::ProfileViewModel profilePage(*app.storage, *app.library, screens, translator);
    profilePage.bind(*context);
    myPhoto.bind(*context, "profile");
    profilePage.setPhotoLookup([&photos] { return photos->mine(); });
    screens.add(hurbex::Screen::Profile, context->LoadDocument(screenFile("profile.rml")));
    const auto showInitials = [&nav, &myPhoto](const Rml::String& initials) {
        nav.setProfileInitials(initials);
        myPhoto.setInitials(initials);
    };
    profilePage.setOnInitials(showInitials);
    profilePage.setCoverLookup(coverOf);
    profilePage.setTintLookup(tintOf);
    profilePage.setBannerLookup([&covers](const hurbex::GameId& id) {
        const auto file = covers.banner(id);
        return file ? hurbex::pathToUtf8(*file) : std::string();
    });
    profilePage.setCoverFileLookup([&covers](const hurbex::GameId& id) {
        return covers.cover(id).value_or(std::filesystem::path());
    });
    // Share card: drawn with Hurbex's fonts; saved on a worker thread, copied on this thread.
    static hurbex::ShareCardRenderer shareCards;
    profilePage.setFontsFolder(exeDir / "assets" / "fonts");
    profilePage.setShare(
        [&background, &translator, &dispatcher, makePicker](const hurbex::ShareCard& card, std::function<void(bool, bool)> done) {
            dispatcher.post([&background, &translator, makePicker, card, done] { // after the click
            const auto file = makePicker().pickSaveFile(hurbex::FileKind::Png, translator.tr("profile.share_file"));
            if (!file) {
                done(false, false);
                return;
            }
            auto ok = std::make_shared<bool>(false);
            background.run([card, file, ok] { *ok = shareCards.savePng(card, *file); }, [ok, done] { done(true, *ok); });
            });
        },
        [](const hurbex::ShareCard& card) { return shareCards.copyToClipboard(card); });
    showInitials(profilePage.initials());
    screens.onScreenChanged([&profilePage](hurbex::Screen s) {
        if (s == hurbex::Screen::Profile) {
            profilePage.refresh();
        }
    });

    // Notifications panel (header's bell). The service may change on the scan thread:
    // the panel is refreshed on the UI thread, with a sound when something new arrives.
    hurbex::NotificationsViewModel notesPanel(*app.notifications, *app.library, screens, translator);
    if (friends) { // the buttons of their notifications
        notesPanel.setFriendActions({
            .answerRequest = [&friends](const std::string& id, bool yes) { yes ? friends->accept(id) : friends->decline(id); },
            .answerInvite =
                [&screens, &friendsPage](const std::string& id, bool yes) {
                    if (yes) {
                        screens.show(hurbex::Screen::Friends); // it says so there when the game is not installed
                    }
                    friendsPage->answerInviteOf(id, yes);
                },
            .open =
                [&screens, &friendsPage](const std::string& id, bool chat) {
                    screens.show(hurbex::Screen::Friends);
                    friendsPage->openFrom(id, chat);
                },
        });
    }
    notesPanel.bind(*context);
    Rml::ElementDocument* notesDoc = context->LoadDocument(screenFile("notifications.rml"));
    if (notesDoc != nullptr) {
        notesDoc->Hide();
    }
    notesPanel.setVisibility([&screens, &motion, notesDoc](bool visible) {
        if (notesDoc == nullptr) {
            return;
        }
        if (visible) {
            notesDoc->Show(Rml::ModalFlag::None, Rml::FocusFlag::Document);
            motion.enter(*notesDoc, hurbex::Motion::Entrance::Panel);
        } else {
            notesDoc->Hide();
            if (Rml::ElementDocument* current = screens.document(screens.current())) {
                current->Focus();
            }
        }
    });
    int lastUnread = app.notifications->unreadCount();
    notesPanel.setOnUnread([&nav, &sounds, &app, &lastUnread](int unread) {
        if (unread > lastUnread && app.launch->runningGames().empty()) { // nothing rings over a game
            sounds.play("notify/ping.wav");
        }
        lastUnread = unread;
        nav.setUnreadCount(unread);
    });
    nav.setUnreadCount(lastUnread);
    app.notifications->setOnChanged([&dispatcher, &notesPanel] { dispatcher.post([&notesPanel] { notesPanel.refresh(); }); });
    nav.setNotificationsToggle([&notesPanel] { notesPanel.toggle(); });

    // Sleep during a game (GameSleep.h); switched on/off in Settings > Game.
    hurbex::GameSleepPolicy sleepPolicy(!bench && keys::readSwitch(settingOf(keys::kSleep), true));

    // Settings. Launchers at Windows start-up: read here, changed only when the player clicks.
    hurbex::StartupEntries startupEntries;
    hurbex::LauncherStartupService startupLaunchers(startupEntries, *app.storage);
    hurbex::SettingsActions settingsActions;
    bool closeAfterErase = false; // set by "Delete all my data"; the main loop ends on it
    settingsActions.openJournal = [&app, journalFile] {
        if (!app.system.openUri(hurbex::pathToUtf8(journalFile))) { // no program for .log files on this PC
            app.system.openFolder(journalFile.parent_path());
        }
    };
    settingsActions.eraseAllData = [&closeAfterErase](bool withSaveCopies) {
        if (!hurbex::askErase(hurbex::paths::dataDir(), withSaveCopies)) {
            return false;
        }
        closeAfterErase = true;
        return true;
    };
    settingsActions.applyAnimations = [&applyAnimations, &homeView](hurbex::AnimationLevel level) {
        applyAnimations(level);
        (void)homeView;
    };
    settingsActions.applyInterfaceSize = applyInterfaceSize;
    settingsActions.applySounds = [&sounds](bool on, int volume) {
        sounds.setEnabled(on);
        sounds.setVolume(static_cast<float>(volume) / 100.0F);
        sounds.play("ui/switch.wav");
    };
    settingsActions.applyMusic = [&sounds, &sleepPolicy](bool on) {
        sounds.setMusicEnabled(on);
        if (on && sleepPolicy.runningGames() == 0) {
            sounds.playMusic(kMenuMusic);
        }
    };
    settingsActions.applyHomeBackdrop = [&home](bool on) { home.setBackdropEnabled(on); };
    settingsActions.applyOutsideGames = [&app](bool on) { app.setOutsideGames(on); };
    settingsActions.applySleep = [&sleepPolicy](bool on) { sleepPolicy.setEnabled(on); };
    settingsActions.applyCloseLauncher = [&app](bool on) { app.launch->setSettings({.closeLauncherAfterGame = on}); };
    settingsActions.applyFolders = [&app](const std::vector<std::string>& folders) {
        std::vector<std::filesystem::path> paths;
        for (const auto& f : folders) {
            paths.push_back(hurbex::pathFromUtf8(f));
        }
        app.setLocalFolders(paths);
    };
    settingsActions.rescan = [&app, &home] { app.refreshLibraryInBackground([&home] { home.refresh(); }); };
    // "Add a folder" (Settings, welcome screen): the Windows "Choose a folder" window, right after
    // the click (see pickProgram above).
    settingsActions.pickFolders = [makePicker, &dispatcher](bool several,
                                                            std::function<void(std::vector<std::string>)> done) {
        dispatcher.post([makePicker, several, done] {
            std::vector<std::string> folders;
            for (const auto& folder : makePicker().pickFolders({}, several)) {
                folders.push_back(hurbex::pathToUtf8(folder));
            }
            done(std::move(folders));
        });
    };
    settingsActions.detectPlatforms = [&app, &background](std::function<void(std::vector<std::string>, int)> done) {
        auto names = std::make_shared<std::vector<std::string>>();
        background.run([&app, names] { *names = app.installedPlatforms(); },
                       [&app, names, done] { done(*names, static_cast<int>(app.library->games({}).size())); });
    };
    settingsActions.gamesInFolder = [&app](const std::string& folder) {
        const auto root = hurbex::pathFromUtf8(folder);
        int count = 0;
        for (const bool hidden : {false, true}) {
            for (const auto& g : app.library->games({.showHidden = hidden})) {
                count += g.platform == hurbex::PlatformId::Local && g.installDir.parent_path() == root ? 1 : 0;
            }
        }
        return count;
    };
    // Export of the player's data (Settings > Library): "Save as", then the files are written on
    // a worker thread (JSON + CSV with the separator of the player's spreadsheets).
    settingsActions.exportData = [&app, &background, &translator, &dispatcher, makePicker](
                                     std::function<void(bool picked, bool ok, std::string file)> done) {
        dispatcher.post([&app, &background, &translator, makePicker, done] { // after the click
        const auto today = std::format("{:%Y-%m-%d}", std::chrono::floor<std::chrono::days>(std::chrono::system_clock::now()));
        const auto file = makePicker().pickSaveFile(hurbex::FileKind::Export, "hurbex-export-" + today);
        if (!file) {
            done(false, false, {});
            return;
        }
        const char separator = hurbex::isFrench(translator.tr("app.locale")) ? ';' : ',';
        auto ok = std::make_shared<bool>(false);
        background.run(
            [&app, file, separator, ok] {
                hurbex::DataExport exporter(*app.storage);
                *ok = hurbex::DataExport::write(exporter.collect(), *file, separator);
            },
            [ok, file, done] { done(true, *ok, hurbex::pathToUtf8(*file)); });
        });
    };
    settingsActions.hiddenGames = [&app] { return static_cast<int>(app.library->games({.showHidden = true}).size()); };
    settingsActions.showHiddenGames = [&home, &screens] {
        home.showFilter("hidden");
        screens.show(hurbex::Screen::Home);
    };
    hurbex::SettingsViewModel settingsPage(*app.storage, bench ? nullptr : &startupLaunchers, screens, translator,
                                           settingsActions);
    settingsPage.setAccountOffered(accountActions.offered);
    settingsPage.setFriendsOffered(friends != nullptr);
    accountActions.hiddenGames = [&app] {
        std::vector<hurbex::HiddenGame> found;
        for (const auto& game : app.library->games()) {
            if (app.library->isHiddenFromFriends(game.id)) {
                found.push_back({game.id, game.name});
            }
        }
        return found;
    };
    accountActions.showGame = [&app](const std::string& id) { app.library->setHiddenFromFriends(id, false); };
    hurbex::AccountViewModel accountPage(translator, accountActions);
    settingsPage.bind(*context);
    accountPage.bind(*context, "settings"); // in the model of the Settings screen: after it
    myPhoto.bind(*context, "settings");
    screens.add(hurbex::Screen::Settings, context->LoadDocument(screenFile("settings.rml")));
    openAccount = [&settingsPage, &screens] {
        settingsPage.showSection("account");
        screens.show(hurbex::Screen::Settings);
    };
    screens.onScreenChanged([&settingsPage, &accountPage](hurbex::Screen s) {
        if (s == hurbex::Screen::Settings) {
            settingsPage.refresh();
            accountPage.refresh();
        }
    });
    home.setOpenShortcuts([&settingsPage, &screens] { // "All shortcuts" under the carousel
        settingsPage.showSection("keys");
        screens.show(hurbex::Screen::Settings);
    });

    // Platforms screen (Settings > Platforms, or the empty library).
    hurbex::PlatformsActions platformsActions;
    platformsActions.installed = [&app, &background](std::function<void(std::vector<hurbex::PlatformId>)> done) {
        auto ids = std::make_shared<std::vector<hurbex::PlatformId>>();
        background.run(
            [&app, ids] {
                for (const auto& p : app.platforms.all()) {
                    if (p->isInstalled()) {
                        ids->push_back(p->id());
                    }
                }
            },
            [ids, done] { done(*ids); });
    };
    platformsActions.rescan = [&app, &home](std::function<void()> done) {
        app.refreshLibraryInBackground([&home, done] {
            home.refresh();
            done();
        });
    };
    platformsActions.libraryChanged = [&home] { home.refresh(); };
    hurbex::PlatformsViewModel platformsPage(*app.library, *app.storage, screens, translator, platformsActions);
    platformsPage.bind(*context);
    screens.add(hurbex::Screen::Platforms, context->LoadDocument(screenFile("platforms.rml")));
    screens.onScreenChanged([&platformsPage](hurbex::Screen s) {
        if (s == hurbex::Screen::Platforms) {
            platformsPage.refresh();
        }
    });

    // Welcome screen: first launch (an account, or later), or "See the welcome screen again".
    hurbex::WelcomeViewModel welcome(*app.storage, screens, translator, settingsActions);
    hurbex::AccountViewModel welcomeAccount(translator, accountActions); // the same form as in Settings
    // The demo shows the choice too, to look at it: no server answers there.
    if (accountActions.offered && (mode == hurbex::LibraryMode::Demo || !online.baseUrl.empty())) {
        welcome.offerAccount([&accountActions] { return accountActions.email && !accountActions.email().empty(); },
                             [&welcomeAccount] { return welcomeAccount.settled(); });
    }
    welcome.bind(*context);
    welcomeAccount.bind(*context, "welcome");
    myPhoto.bind(*context, "welcome");
    // The keyboard leaves the box just used, now hidden: Enter continues, Esc goes back.
    const auto leaveBox = [&screens] {
        if (Rml::ElementDocument* page = screens.document(screens.current())) {
            page->Focus();
        }
    };
    welcomeAccount.setOnSignedIn(leaveBox);
    accountPage.setOnNamed(leaveBox);
    // The keyboard goes to the box of the Hurbex name, only when it is on screen: Enter in a box
    // nobody sees would choose a name.
    const auto focusName = [&homeView, &screens, &welcome, &welcomeAccount, &accountPage](hurbex::Screen screen) {
        return [&homeView, &screens, &welcome, &welcomeAccount, &accountPage, screen] {
            homeView.later(0.05F, [&screens, &welcome, &welcomeAccount, &accountPage, screen] { // once it is filled
                const bool shown = screens.current() == screen && (screen == hurbex::Screen::Welcome
                                                                       ? welcome.accountShown() && welcomeAccount.nameAsked()
                                                                       : accountPage.nameAsked());
                Rml::ElementDocument* page = shown ? screens.document(screen) : nullptr;
                if (auto* box = page != nullptr ? rmlui_dynamic_cast<Rml::ElementFormControlInput*>(page->GetElementById("wanted-name")) : nullptr) {
                    box->Focus();
                    const auto end = static_cast<int>(box->GetValue().size());
                    box->SetSelectionRange(end, end);
                }
            });
        };
    };
    welcomeAccount.setOnNameAsked(focusName(hurbex::Screen::Welcome));
    welcome.setOnAccountShown(focusName(hurbex::Screen::Welcome));
    accountPage.setOnNameAsked(focusName(hurbex::Screen::Settings));
    welcomeAccount.setOnNamed([&welcome, leaveBox] {
        leaveBox();
        welcome.accountDone();
    });
#ifdef HURBEX_WITH_SOCIAL
    if (onlineFriends != nullptr) {
        onlineFriends->onChanged([&welcomeAccount, &accountPage] { // the Hurbex name came, or the connection
            welcomeAccount.refreshIdentity();
            accountPage.refreshIdentity();
        });
    }
#endif
    screens.add(hurbex::Screen::Welcome, context->LoadDocument(screenFile("welcome.rml")));
    welcome.setOnName([showInitials, &profilePage] { showInitials(profilePage.initials()); });
    screens.onScreenChanged([&welcome, &welcomeAccount](hurbex::Screen s) {
        if (s == hurbex::Screen::Welcome) {
            welcomeAccount.refresh();
            welcome.start();
        }
    });

    // Command palette (Ctrl K or the header's Search button), a document above every screen.
    hurbex::PaletteViewModel palette(*app.library, *app.launch, *app.sessions, gameSettings, screens, translator);
    palette.setCoverLookup(coverOf);
    palette.setFriendsOffered(friends != nullptr);
    palette.bind(*context);
    Rml::ElementDocument* paletteDoc = context->LoadDocument(screenFile("palette.rml"));
    palette.setVisibility([&screens, &sounds, &motion, paletteDoc](bool visible) {
        if (paletteDoc == nullptr) {
            return;
        }
        if (visible) {
            sounds.play("ui/open.ogg");
            paletteDoc->Show(Rml::ModalFlag::Modal, Rml::FocusFlag::None);
            motion.enter(*paletteDoc, hurbex::Motion::Entrance::Pop);
            if (Rml::Element* input = paletteDoc->GetElementById("palette-input")) {
                input->Focus();
            }
        } else {
            sounds.play("ui/close.ogg");
            paletteDoc->Hide();
            if (Rml::ElementDocument* current = screens.document(screens.current())) {
                current->Focus(); // keyboard back to the screen below
            }
        }
    });
    if (paletteDoc != nullptr) {
        paletteDoc->Hide();
    }
    nav.setPaletteOpener([&palette] { palette.open(); });
    g_shortcuts.palette = &palette;
    g_shortcuts.navigator = &screens;
    g_shortcuts.launch = app.launch.get();

    // Hurbex's own title bar (full screen only): minimise, simple window, close. They run after
    // the click is handled (dispatcher), never while RmlUi is still busy with it; the mouse
    // "leaves" first, so the bar is not still down when the window comes back.
    hurbex::WindowBarViewModel windowBar({
        .minimize = [&dispatcher, context] {
            dispatcher.post([context] {
                context->ProcessMouseLeave();
                Backend::Minimize();
            });
        },
        .windowed = [&dispatcher, context] {
            dispatcher.post([context] {
                context->ProcessMouseLeave();
                Backend::SetFullScreen(false);
            });
        },
        .close = [&dispatcher] { dispatcher.post([] { Backend::Close(); }); },
    });
    if (!windowed) {
        windowBar.bind(*context);
        Rml::ElementDocument* windowBarDoc = context->LoadDocument(screenFile("windowbar.rml"));
        const auto showWindowBar = [windowBarDoc](bool fullScreen) {
            if (windowBarDoc == nullptr) {
                return;
            }
            if (fullScreen) {
                windowBarDoc->Show(Rml::ModalFlag::None, Rml::FocusFlag::None);
            } else {
                windowBarDoc->Hide(); // the Windows title bar is back
            }
        };
        showWindowBar(Backend::IsFullScreen());
        // Each change of mode (the bar's button, or "maximize" of the simple window): the bar,
        // and the choice kept for the next start. Applied after the Windows message is handled.
        Backend::SetOnFullScreenChanged([&dispatcher, &app, showWindowBar](bool fullScreen) {
            dispatcher.post([&app, showWindowBar, fullScreen] {
                showWindowBar(fullScreen);
                app.storage->setSetting(std::string(kFullScreenKey), fullScreen ? "1" : "0");
            });
        });
    }

    if (!bench && hurbex::WelcomeViewModel::shouldShow(*app.storage)) {
        screens.show(hurbex::Screen::Welcome);
        welcome.start(); // shown before any listener could react to a change of screen
    } else {
        screens.show(hurbex::Screen::Home);
    }

    // After every scan, whoever asked for it: the covers of new games, and the counts of the
    // Settings screen (it may be open while its "Scan" button works).
    app.afterEveryScan = [fetchCovers, &settingsPage] {
        fetchCovers();
        settingsPage.libraryChanged();
    };

    // Analyse des plateformes en arrière-plan : l'écran ne l'attend pas.
    if (keys::readSwitch(settingOf(keys::kScanOnStart), true)) {
        app.refreshLibraryInBackground([&home] { home.refresh(); });
    }
    app.watchLocalFolders([&home, &settingsPage] {
        home.refresh();
        settingsPage.libraryChanged();
    });

    // Render on demand (FrameScheduler.h): no frame is drawn while nothing moves.
    hurbex::FrameScheduler frames;
    Rml::Element* frameCounter = doc->GetElementById("frame-counter");
    const std::string framesLabel = translator.tr("debug.frames");
    bool running = true;

    // Updates of Hurbex (UpdateService.h): GitHub is asked once at start; a new version is offered
    // in the header and installed only when the player says so and no game runs. The installer
    // must carry the project's signature (UpdateKey.h). Not in the benchmark, demo or showcase.
    const hurbex::EcdsaSignatureCheck updateSignatures(
        std::string(reinterpret_cast<const char*>(hurbex::kUpdatePublicKey), sizeof(hurbex::kUpdatePublicKey)));
    hurbex::UpdateService updates(network, *app.storage, updateSignatures,
                                  hurbex::parseVersion(HURBEX_VERSION).value_or(hurbex::Version{}),
                                  "https://api.github.com/repos/edyxem/Hurbex_Launcher/releases/latest",
                                  hurbex::paths::dataDir() / "updates");
    settingsPage.setVersion(HURBEX_VERSION);
    auto offeredUpdate = std::make_shared<std::optional<hurbex::Release>>();
    // The same state in the header and in Settings > About.
    const auto showUpdateState = [&nav, &settingsPage, offeredUpdate](const char* state) {
        if (offeredUpdate->has_value()) {
            nav.setUpdateState(state);
            settingsPage.setUpdate(hurbex::toString((*offeredUpdate)->version), state);
        }
    };
    const auto installUpdate =
        [&app, &updates, &dispatcher, &running, &journal, offeredUpdate, showUpdateState] {
            if (!offeredUpdate->has_value()) {
                return;
            }
            if (!app.launch->runningGames().empty()) {
                showUpdateState("in_game"); // never while a game runs: "Try again" after it
                return;
            }
            showUpdateState("downloading");
            updates.download(**offeredUpdate, [&app, &dispatcher, &running, &journal, showUpdateState](std::optional<std::filesystem::path> installer) {
                // Refused: not downloaded whole, or not signed by the project (UpdateService).
                journal.write(installer ? "update.verified" : "update.refused");
                dispatcher.post([&app, &running, showUpdateState, installer] {
                    // /SILENT: no questions, only a progress window; the installer opens the new
                    // version when it is done (installer/hurbex.iss). Hurbex closes to be replaced.
                    if (installer &&
                        app.system.startProcess(*installer, "/SILENT /SUPPRESSMSGBOXES /NORESTART /CLOSEAPPLICATIONS", installer->parent_path(), false)) {
                        running = false;
                    } else {
                        showUpdateState("failed");
                    }
                });
            });
        };
    nav.setUpdateActions(installUpdate, [] {}); // "Later": hidden in the header until the next start
    settingsPage.setUpdateInstall(installUpdate); // still offered in Settings > About
    const auto offerUpdate = [&nav, &journal, offeredUpdate, showUpdateState](const std::optional<hurbex::Release>& release) {
        *offeredUpdate = release;
        if (release) {
            journal.write("update.available", "version=" + hurbex::toString(release->version));
            nav.showUpdate(hurbex::toString(release->version));
            showUpdateState("available");
        }
    };
    if (mode == hurbex::LibraryMode::Real) {
        updates.check([&dispatcher, offerUpdate](std::optional<hurbex::Release> release) {
            dispatcher.post([offerUpdate, release] { offerUpdate(release); }); // network thread -> UI thread
        });
    }

    // "What's new" window: once, at the first start after an update (services/update/WhatsNew.h).
    // --preview-update (with --demo): the window and an offer of a version that does not exist, to
    // look at both screens without an update (the account page shows its Discord button there).
    const bool previewUpdate = mode == hurbex::LibraryMode::Demo && !bench && hasArgument(arguments, "--preview-update");
    hurbex::WhatsNewViewModel whatsNew;
    // Its second page offers an account, once, to those who already used Hurbex (AccountOffer.h).
    const auto createAccount = [&settingsPage, &accountPage, &screens] {
        settingsPage.showSection("account");
        screens.show(hurbex::Screen::Settings);
        accountPage.showSignUp();
    };
    hurbex::AccountOfferActions offer{.shown = {}, .email = createAccount, .discord = {}};
    if (accountActions.discord) {
        offer.discord = [&settingsPage, &accountPage, &screens] {
            settingsPage.showSection("account");
            screens.show(hurbex::Screen::Settings);
            accountPage.startDiscord();
        };
    }
    bool offerAccount = previewUpdate && accountActions.offered;
    bool newVersion = previewUpdate;
    if (previewUpdate) {
        offerUpdate(hurbex::Release{.version = {9, 9, 9}, .installerUrl = {}, .signatureUrl = {}, .page = {}});
    } else if (mode == hurbex::LibraryMode::Real) {
        const std::string lastSeenKey(hurbex::kLastSeenSettingKey);
        const bool knownPlayer = !hurbex::WelcomeViewModel::shouldShow(*app.storage);
        newVersion = hurbex::isNewVersion(app.storage->setting(lastSeenKey), updates.current(), knownPlayer);
        app.storage->setSetting(lastSeenKey, hurbex::toString(updates.current()));

        const auto neverAgain = [&app] {
            app.storage->setSetting(std::string(hurbex::kAccountOfferedSettingKey), "1");
        };
        const auto decision = hurbex::accountOffer(
            {.available = accountActions.offered && !online.baseUrl.empty(),
             .alreadyOffered = app.storage->setting(std::string(hurbex::kAccountOfferedSettingKey)).has_value(),
             .knownPlayer = knownPlayer,
             .signedIn = accountActions.email && !accountActions.email().empty()});
        offerAccount = decision == hurbex::AccountOffer::Show;
        offer.shown = neverAgain; // when the page is on screen, not before: Hurbex may close on the notes
        if (decision == hurbex::AccountOffer::NotNeeded) {
            neverAgain();
        }
    }
    const auto notes = newVersion ? hurbex::notesOf(shippedChangelog(exeDir, lang), updates.current())
                                  : std::vector<hurbex::NoteLine>{};
    if (offerAccount) {
        whatsNew.setAccountOffer(offer);
    }
    if (!notes.empty() || offerAccount) { // the window is loaded only when it has something to show
        whatsNew.bind(*context);
        if (Rml::ElementDocument* whatsNewDoc = context->LoadDocument(screenFile("whatsnew.rml"))) {
            whatsNew.setVisibility([&screens, &motion, whatsNewDoc](bool visible) {
                if (visible) {
                    whatsNewDoc->Show(Rml::ModalFlag::Modal, Rml::FocusFlag::Document);
                    motion.enter(*whatsNewDoc, hurbex::Motion::Entrance::Pop);
                } else {
                    whatsNewDoc->Hide();
                    if (Rml::ElementDocument* current = screens.document(screens.current())) {
                        current->Focus();
                    }
                }
            });
            whatsNew.open(hurbex::toString(updates.current()), notes);
        }
    }

    // Sleep during a game (GameSleep.h): minimised and memory freed, back when the game ends.
    hurbex::WindowSleep windowSleep(frames.window());

    // Friends: what they do becomes notifications (FriendsNotifier.h). Hurbex minimised: also a
    // Windows notification, with names only, never the text of a message; nothing during a game.
    std::vector<hurbex::Notification> lastNews; // what the Windows notification on screen says
    hurbex::TrayIcon trayIcon([&dispatcher, &windowSleep, &notesPanel, &lastNews] {
        dispatcher.post([&windowSleep, &notesPanel, &lastNews] {
            windowSleep.wake();
            // A request or an invitation is answered by its own button only, never by this click.
            using Kind = hurbex::NotificationKind;
            const bool toOpen = lastNews.size() == 1 && lastNews[0].kind != Kind::FriendRequest &&
                                lastNews[0].kind != Kind::FriendInvite && lastNews[0].kind != Kind::GroupInvite;
            if (toOpen) {
                notesPanel.act(hurbex::Notification(lastNews[0]));
            } else if (!notesPanel.isOpen()) {
                notesPanel.toggle();
            }
        });
    });
    std::unique_ptr<hurbex::FriendsNotifier> friendsNotifier;
    std::unique_ptr<hurbex::Alarm> planAlarm, demoAlarm;
    if (friends && friendsPage) {
        friendsPage->setLooking([&windowSleep] { return !windowSleep.minimised(); });
        friendsNotifier = std::make_unique<hurbex::FriendsNotifier>(*friends, *app.notifications, *app.storage);
        planAlarm = std::make_unique<hurbex::Alarm>(dispatcher, [&friendsNotifier] { friendsNotifier->check(); });
        friendsNotifier->setWakeAt([&planAlarm](std::optional<hurbex::Clock::time_point> at) { planAlarm->set(at); });
        friendsNotifier->setOnNews([&](const std::vector<hurbex::Notification>& news) {
            if (!windowSleep.minimised() || !app.launch->runningGames().empty() ||
                !hurbex::settings::readSwitch(settingOf(hurbex::settings::kNotifyWindows), true)) {
                return; // the panel and its bell are enough
            }
            lastNews = news;
            std::string text = notesPanel.textOf(news[0]);
            if (news.size() > 1) {
                text = translator.tr("notes.several");
                text.replace(text.find("{count}"), 7, std::to_string(news.size()));
            }
            trayIcon.notify("Hurbex", text);
        });
        friends->onChanged([&friendsNotifier] { friendsNotifier->check(); }); // after the page: a chat on screen is read first
        friendsNotifier->check();
        if (fakeNews) {
            demoAlarm = std::make_unique<hurbex::Alarm>(dispatcher, fakeNews);
            demoAlarm->set(hurbex::Clock::now() + std::chrono::seconds(20));
        }
    }
#ifdef HURBEX_WITH_SOCIAL
    if (onlineFriends != nullptr && friendsPage) {
        onlineFriends->onChanged([&dispatcher] { dispatcher.post([] {}); }); // something to draw
        const auto showPhotos = [&photos, &accounts, onlineFriends] {
            const auto who = accounts.account().value_or(hurbex::Account{});
            photos->update(onlineFriends->state(), who.userId, who.avatarUrl);
        };
        onlineFriends->onChanged(showPhotos);
        photos->onChanged([&friendsPage, &dispatcher] { // one came: the pages that show it are read again
            if (friendsPage) {
                friendsPage->refresh();
            }
            dispatcher.post([] {});
        });
        // The welcome screen offers an account instead of asking for a name: the profile takes the account's.
        onlineFriends->onChanged([&profilePage, onlineFriends] { profilePage.nameFromAccount(onlineFriends->state().me); });
        onlineFriends->onChanged([&dispatcher, &screens, &backToFriends, onlineFriends] {
            const auto link = onlineFriends->state().link;
            if (backToFriends && (link == hurbex::FriendsLink::Ready || link == hurbex::FriendsLink::NameNeeded)) {
                backToFriends = false;
                dispatcher.post([&screens] {
                    if (screens.current() == hurbex::Screen::Settings) {
                        screens.show(hurbex::Screen::Friends);
                    }
                });
            }
        });
        // A chat on screen: almost at once. Minimised, or during a game: just enough to stay "online".
        onlineFriends->setPace([&windowSleep, &friendsPage, &groupsPanel, &screens] {
            const bool panel = friendsPage->panelOpen() || groupsPanel->panelOpen();
            return std::chrono::seconds(windowSleep.minimised() ? 60 : panel ? 3 : screens.current() == hurbex::Screen::Friends ? 8 : 20);
        });
        screens.onScreenChanged([onlineFriends, &backToFriends](hurbex::Screen s) {
            backToFriends = backToFriends && s == hurbex::Screen::Settings;
            if (s == hurbex::Screen::Friends) {
                onlineFriends->sync();
            }
        });
        // The game being played, by its store's name. A hidden game is never told (F-BI-14, F-AM-12).
        const auto tellGame = [&app, onlineFriends](const hurbex::GameId& id, hurbex::Clock::time_point since) {
            onlineFriends->setPlaying(app.library->toldToFriends(id) ? app.library->foundName(id) : std::string(), since);
        };
        const auto gameOver = [&app, onlineFriends, tellGame] {
            const auto running = app.launch->runningGames();
            running.empty() ? onlineFriends->setPlaying({}, {}) : tellGame(running.back(), hurbex::Clock::now());
        };
        app.bus.subscribe<hurbex::events::PartieCommencee>([tellGame](const auto& e) { tellGame(e.game, e.at); });
        app.bus.subscribe<hurbex::events::PartieTerminee>([gameOver](const auto&) { gameOver(); });
        app.bus.subscribe<hurbex::events::PartieAbandonnee>([gameOver](const auto&) { gameOver(); });
        // Hidden (or shown again) while it is being played: the friends no longer see it, now.
        const auto hiddenOrShown = [&app, onlineFriends, gameOver](const hurbex::GameId& id) {
            const auto running = app.launch->runningGames();
            if (!running.empty() && running.back() == id) {
                gameOver();
            }
            onlineFriends->sync(); // sends the library again, without it
        };
        app.bus.subscribe<hurbex::events::JeuMasque>([hiddenOrShown](const auto& e) { hiddenOrShown(e.game); });
        app.bus.subscribe<hurbex::events::JeuCacheAuxAmis>([hiddenOrShown](const auto& e) { hiddenOrShown(e.game); });
        // What the friends may see, once the player made it public (F-AM-18). A hidden game stays out
        // of the list (F-BI-14), and so do the platforms taken out of the library.
        const auto figures = std::make_shared<std::optional<hurbex::FriendFigures>>(); // read again after each session
        app.bus.subscribe<hurbex::events::PartieTerminee>([figures](const auto&) { figures->reset(); });
        onlineFriends->setMine(
            [&app] { return app.library->namesForFriends(); },
            [figures, &profilePage] {
                if (!*figures) {
                    *figures = profilePage.figures();
                }
                return **figures;
            });
        onlineFriends->sync();
    }
#endif

    // Controllers (services/gamepad + adapters/gamepad_sdl). The buttons become the keys Hurbex
    // already knows (arrows, Enter, Esc, the menu key), so every screen that works with the
    // keyboard works with a controller. The adapter stops while Hurbex sleeps during a game: the
    // game has the controllers alone.
    void* const mainWindow = frames.window();
    hurbex::GamepadService gamepads(app.bus, [mainWindow] { return hurbex::isInFront(mainWindow); });
    const auto pressKey = [context](Rml::Input::KeyIdentifier key, int modifiers = 0) {
        // Same order as a key of the keyboard (RmlUi_Backend_Win32_DX11.cpp): global shortcuts first.
        g_shortcuts.fromGamepad = true;
        if (onKeyDown(context, key, modifiers, 1.0f, true)) {
            context->ProcessKeyDown(key, modifiers);
            onKeyDown(context, key, modifiers, 1.0f, false);
        }
        context->ProcessKeyUp(key, modifiers);
        g_shortcuts.fromGamepad = false;
    };
    // Hints of every screen: the keys, or the buttons of the controller (from the first frame
    // when one is already plugged in), PlayStation symbols or letters (InputMode.h).
    hurbex::InputMode inputMode;
    const auto showButtons = [context, &inputMode, &gamepads] {
        hurbex::GamepadNavigation::showButtons(
            *context, inputMode.gamepad(), hurbex::showsPlayStationSymbols(gamepads.controllers(), gamepads.active()));
    };
    g_shortcuts.keyTyped = [&inputMode, showButtons] {
        if (inputMode.keyTyped()) {
            showButtons();
        }
    };
    // Header icons: the controllers, their battery, the one used last (GamepadBadges.h).
    const auto showPadBadges = [&nav, &gamepads] {
        nav.setGamepads(hurbex::gamepadBadges(gamepads.controllers(), gamepads.active(), nav.gamepadTexts()));
    };
    app.bus.subscribe<hurbex::events::ManettesChangees>(
        [&dispatcher, &gamepads, &inputMode, showPadBadges, showButtons](const auto&) {
            dispatcher.post([&gamepads, &inputMode, showPadBadges, showButtons] { // adapter thread -> UI thread
                showPadBadges();
                inputMode.controllersChanged(gamepads.controllers().size());
                showButtons(); // also when the family of the controller used last changed
            });
        });
    // Low battery (under 15 %): a notification and its sound, once per discharge.
    app.bus.subscribe<hurbex::events::ManetteBatterieFaible>([&dispatcher, &app, &sounds](const auto& e) {
        dispatcher.post([&app, &sounds, pad = e.gamepad] {
            sounds.play("notify/ping.wav");
            app.notifications->add({.kind = hurbex::NotificationKind::GamepadBatteryLow,
                                    .detail = pad.name,
                                    .count = pad.batteryPercent});
        });
    });
    hurbex::GamepadNavigation padNavigation; // screens without arrow keys of their own
    const auto gamepadAction = [&, context, mainWindow, pressKey, showButtons](hurbex::GamepadAction action) {
        using Action = hurbex::GamepadAction;
        if (action != Action::ShowHurbex) {
            inputMode.padUsed();
            showButtons();
            showPadBadges(); // the controller used last stands out
        }
        const hurbex::Screen current = screens.current();
        Rml::ElementDocument* screenDoc = screens.document(current);
        // The arrows go as keys where the screen has its own (Home's games, the search palette);
        // elsewhere (Settings, Statistics, a dialog, a panel…) they move the focus from control to control.
        const Rml::Element* focus = context->GetFocusElement();
        const bool focusOnScreen = focus == nullptr || focus->GetOwnerDocument() == screenDoc;
        const bool focusInHeader = focus != nullptr && focus->GetOwnerDocument() == screens.header();
        const bool onHome = current == hurbex::Screen::Home && focusOnScreen && !palette.isOpen() &&
                            !hurbex::GamepadNavigation::dialogOpen(*context) && screenDoc != nullptr;
        // Home: the game menu (Square / X) takes the arrows while it is open; the toolbar is
        // reached with Up from the games and left with Down (or Circle / B).
        Rml::Element* homeMenu = onHome && home.menuOpen() ? screenDoc->GetElementById("card-menu") : nullptr;
        Rml::Element* homeToolbar = onHome ? screenDoc->GetElementById("toolbar") : nullptr;
        const bool inToolbar = homeMenu == nullptr && hurbex::GamepadNavigation::inside(focus, homeToolbar);
        const bool keys = palette.isOpen() || (onHome && homeMenu == nullptr && !inToolbar);
        const auto direction = [&](Rml::Input::KeyIdentifier key, hurbex::FocusDirection to) {
            if (homeMenu != nullptr) {
                padNavigation.move(*context, to, nullptr, screenDoc, homeMenu);
            } else if (inToolbar) {
                if (to == hurbex::FocusDirection::Up) {
                    padNavigation.move(*context, to, screens.header(), screenDoc); // up to the header
                } else if (!padNavigation.move(*context, to, nullptr, screenDoc, homeToolbar) &&
                           to == hurbex::FocusDirection::Down) {
                    screenDoc->Focus(); // nothing below in the toolbar: back to the games
                }
            } else if (keys && onHome && to == hurbex::FocusDirection::Up && home.atTopRow() && homeToolbar != nullptr) {
                padNavigation.move(*context, to, nullptr, screenDoc, homeToolbar); // from the games to the toolbar
            } else if (keys) {
                pressKey(key);
            } else {
                padNavigation.move(*context, to, screens.header(), screenDoc);
            }
        };
        const bool welcome = current == hurbex::Screen::Welcome; // no jumping away from the first start
        const auto go = [&](hurbex::Screen screen) {
            if (welcome) {
                return;
            }
            if (palette.isOpen()) {
                palette.close();
            }
            screens.show(screen);
        };
        switch (action) {
        case Action::Up: direction(Rml::Input::KI_UP, hurbex::FocusDirection::Up); break;
        case Action::Down: direction(Rml::Input::KI_DOWN, hurbex::FocusDirection::Down); break;
        case Action::Left: direction(Rml::Input::KI_LEFT, hurbex::FocusDirection::Left); break;
        case Action::Right: direction(Rml::Input::KI_RIGHT, hurbex::FocusDirection::Right); break;
        case Action::Confirm:
            if (homeMenu != nullptr) {
                // A choice of the menu, or Play (the first one) when none is chosen yet.
                if (!(hurbex::GamepadNavigation::inside(focus, homeMenu) && padNavigation.press(*context))) {
                    hurbex::GamepadNavigation::pressFirst(*homeMenu);
                }
            } else if (keys || !padNavigation.press(*context)) {
                pressKey(Rml::Input::KI_RETURN); // nothing focused: the screen's own Enter
            }
            break;
        case Action::Back:
            if (focusInHeader && screenDoc != nullptr) {
                screenDoc->Focus(); // from the header back to the screen
            } else if (inToolbar) {
                pressKey(Rml::Input::KI_ESCAPE); // closes the sort menu or the search
                screenDoc->Focus();              // and back to the games
            } else {
                pressKey(Rml::Input::KI_ESCAPE);
            }
            break;
        case Action::GameMenu: pressKey(Rml::Input::KI_APPS); break;
        case Action::Search:
            if (!welcome && !palette.isOpen()) {
                palette.open();
            }
            break;
        case Action::PrevScreen:
        case Action::NextScreen:
            if (palette.isOpen()) {
                pressKey(Rml::Input::KI_TAB); // the search: from the games to the actions and back
                break;
            }
            // The tabs of the screen (a game page, the settings, a friend), else the ones of the header.
            if (hurbex::GamepadNavigation::cycleTabs(tabsDocument(screenDoc), action == Action::NextScreen ? 1 : -1)) {
                break;
            }
            if (const auto tab = hurbex::nextTab(current, action == Action::NextScreen ? 1 : -1, friends != nullptr)) {
                go(*tab);
            }
            break;
        case Action::Settings: go(hurbex::Screen::Settings); break;
        case Action::Home:
            if (current == hurbex::Screen::Home && !palette.isOpen()) {
                home.toggleSheet(); // already there: L3 hides or shows the info panel
            } else {
                go(hurbex::Screen::Home);
            }
            break;
        case Action::Profile: go(hurbex::Screen::Profile); break;
        case Action::Notifications:
            if (!welcome) {
                notesPanel.toggle();
            }
            break;
        case Action::ShowHurbex: hurbex::bringToFront(mainWindow); break;
        case Action::PageUp: padNavigation.scroll(*context, screenDoc, 0.0f, -1); break;
        case Action::PageDown: padNavigation.scroll(*context, screenDoc, 0.0f, 1); break;
        case Action::ScrollUp: padNavigation.scroll(*context, screenDoc, -kPadScrollStep, 0); break;
        case Action::ScrollDown: padNavigation.scroll(*context, screenDoc, kPadScrollStep, 0); break;
        case Action::Count: break;
        }
    };
    gamepads.setOnAction([&dispatcher, gamepadAction](hurbex::GamepadAction action) {
        dispatcher.post([gamepadAction, action] { gamepadAction(action); }); // SDL thread -> UI thread
    });
    hurbex::SdlGamepads gamepadReader; // after `gamepads`: stopped before it goes
    const auto startGamepads = [&gamepadReader, &gamepads, bench] {
        if (bench) {
            return; // the benchmark measures Hurbex alone
        }
        gamepadReader.start({
            .connected = [&gamepads](const hurbex::GamepadInfo& info) { gamepads.connected(info); },
            .disconnected = [&gamepads](hurbex::GamepadId id) { gamepads.disconnected(id); },
            .powerChanged = [&gamepads](hurbex::GamepadId id, hurbex::GamepadPower power,
                                        int percent) { gamepads.powerChanged(id, power, percent); },
            .buttons = [&gamepads](hurbex::GamepadId id, hurbex::GamepadButtonMask held) { gamepads.buttons(id, held); },
        });
    };
    const auto stopGamepads = [&gamepadReader, &gamepads] {
        gamepadReader.stop();
        gamepads.reset();
    };
    startGamepads();
    // Session screen (session.rml): "launching" for a moment, then sleep; recap at the end.
    hurbex::SessionViewModel sessionScreen(*app.library, *app.sessions, *app.storage, translator);
    sessionScreen.setCoverLookup(coverOf);
    sessionScreen.setTintLookup(tintOf);
    sessionScreen.bind(*context);
    Rml::ElementDocument* sessionDoc = context->LoadDocument(screenFile("session.rml"));
    if (sessionDoc != nullptr) {
        sessionDoc->Hide();
    }
    sessionScreen.setVisibility([&screens, &motion, sessionDoc](bool visible) {
        if (sessionDoc == nullptr) {
            return;
        }
        if (visible) {
            sessionDoc->Show(Rml::ModalFlag::None, Rml::FocusFlag::Document);
            motion.enter(*sessionDoc, hurbex::Motion::Entrance::Page);
        } else {
            sessionDoc->Hide();
            if (Rml::ElementDocument* current = screens.document(screens.current())) {
                current->Focus();
            }
        }
    });
    sessionScreen.setTroubleActions({
        .runAsAdministrator =
            [&gameSettings, &gamePage](const hurbex::GameId& id) {
                auto properties = gameSettings.load(id);
                properties.runAsAdministrator = true;
                gameSettings.save(id, properties);
                gamePage.refresh();
            },
        .openGame = [&screens](const hurbex::GameId& id) { screens.openGame(id); },
    });
    hurbex::Alarm settleAlarm(dispatcher, [&windowSleep] { windowSleep.settle(); }, true);
    const auto fallAsleep = [&windowSleep, &settleAlarm, stopGamepads] {
        stopGamepads(); // the game has the controllers alone
        windowSleep.sleep();
        settleAlarm.set(hurbex::Clock::now() + std::chrono::seconds(10));
    };
    sessionScreen.setOnLaunchDone([&sounds, fallAsleep] {
        sounds.play("launch/sleep.ogg");
        fallAsleep();
    });
    std::jthread launchTimer; // ends the launching screen; replaced (stopped) at each launch

    // Both events are published on the UI thread (play() from a click, the end through UiDispatcher).
    if (!bench) {
        app.bus.subscribe<hurbex::events::PartieCommencee>([&](const hurbex::events::PartieCommencee& e) {
            if (e.outside) {
                return; // started without Hurbex: it only counts the time, its window does not move
            }
            sounds.stopMusic(); // no menu music over a game, even when "sleep during a game" is off
            if (sleepPolicy.gameStarted() != hurbex::GameSleepPolicy::Action::Sleep) {
                return; // a second game at the same time: already asleep
            }
            // How long the launching screen stays at most, from the animations setting; none when
            // the player switched it off. It also ends as soon as the game's window is in front.
            const auto level = home.animationLevel();
            const bool screenOn = hurbex::settings::readSwitch(settingOf(hurbex::settings::kLaunchScreen), true);
            const auto shown = !screenOn                                  ? std::chrono::milliseconds(0)
                               : level == hurbex::AnimationLevel::Full    ? std::chrono::milliseconds(1500)
                               : level == hurbex::AnimationLevel::Reduced ? std::chrono::milliseconds(600)
                                                                          : std::chrono::milliseconds(0);
            sounds.play("launch/chime.wav");
            sessionScreen.gameStarted(e.game, e.at);
            if (shown.count() == 0) {
                sessionScreen.launchTimeUp();
                return;
            }
            const HWND self = GetActiveWindow(); // this thread's window: Hurbex
            launchTimer = std::jthread([&dispatcher, &sessionScreen, shown, self](std::stop_token stop) {
                std::mutex m;
                std::condition_variable_any cv;
                std::unique_lock lock(m);
                const auto end = std::chrono::steady_clock::now() + shown;
                // Every 100 ms: another window in front (the game's) ends the screen at once.
                while (!stop.stop_requested() && std::chrono::steady_clock::now() < end) {
                    cv.wait_for(lock, stop, std::chrono::milliseconds(100), [] { return false; });
                    const HWND front = GetForegroundWindow();
                    if (front != nullptr && self != nullptr && front != self) {
                        break;
                    }
                }
                if (!stop.stop_requested()) {
                    dispatcher.post([&sessionScreen] { sessionScreen.launchTimeUp(); });
                }
            });
        });
        app.bus.subscribe<hurbex::events::PartieTerminee>([&](const hurbex::events::PartieTerminee& e) {
            const auto newBadges = [&] {
                for (const auto& badge : profilePage.lastSessionNewBadges()) {
                    sounds.play("notify/badge.wav");
                    app.notifications->add({.kind = hurbex::NotificationKind::BadgeUnlocked, .detail = badge});
                }
            };
            if (e.outside) {
                newBadges(); // no recap in front of a player who did not come from Hurbex
                return;
            }
            if (sleepPolicy.gameEnded() == hurbex::GameSleepPolicy::Action::Wake) {
                startGamepads();
                windowSleep.wake();
                if (!windowed && Backend::IsFullScreen()) {
                    Backend::SetFullScreen(true); // the whole screen again, even if the game changed its resolution
                }
                sounds.play("launch/wake.ogg");
            }
            if (sleepPolicy.runningGames() == 0) {
                sounds.playMusic(kMenuMusic); // the last game ended: the menu music comes back
            }
            sessionScreen.gameEnded(e.session);
            const auto xp = profilePage.lastSessionXpText();
            sessionScreen.setRecapExtra(xp);
            newBadges();
        });
        app.bus.subscribe<hurbex::events::PartieAbandonnee>(
            [&sleepPolicy](const hurbex::events::PartieAbandonnee&) { sleepPolicy.launchAbandoned(); });
        if (mode == hurbex::LibraryMode::Real) { // after the subscriptions: a game may run already
            app.setOutsideGames(hurbex::settings::readSwitch(settingOf(hurbex::settings::kOutsideGames), true));
        }
        // The automatic copy ends after the recap is shown: its line is added then (never if it failed).
        app.bus.subscribe<hurbex::events::SauvegardeCopiee>([&](const hurbex::events::SauvegardeCopiee& e) {
            if (e.copy.automatic) { // published on the queue's thread
                dispatcher.post([&sessionScreen, id = e.copy.game] { sessionScreen.savesCopied(id); });
            }
        });
    }

    // Benchmark (Bench.h): the carousel goes right to the last game, then back to the first, etc.
    std::unique_ptr<hurbex::Bench> benchmark;
    if (bench) {
        hurbex::Bench::Options options;
        options.outputDir = argumentValue(arguments, "--bench-out=").value_or((hurbex::paths::dataDir() / "bench").string());
        if (hasArgument(arguments, "--bench-short")) { // to compare the memory of two versions quickly
            options.moving = std::chrono::seconds(5);
            options.idle = std::chrono::seconds(4);
            options.asleep = std::chrono::seconds(8);
        }
        if (const auto seconds = argumentValue(arguments, "--bench-asleep=")) { // does it stay low in a long game?
            options.asleep = std::chrono::seconds(std::atoi(seconds->c_str()));
        }
        int direction = 1;
        hurbex::Bench::Actions actions;
        actions.step = [&home, direction]() mutable {
            const int next = home.selectedIndex() + direction;
            if (next < 0 || next >= home.gameCount()) {
                direction = -direction;
            }
            home.moveSelection(direction);
        };
        actions.sleep = [&windowSleep] { windowSleep.sleep(); };
        actions.wake = [&windowSleep] { windowSleep.wake(); };
        actions.quit = [&running] { running = false; };
        benchmark = std::make_unique<hurbex::Bench>(dispatcher, options, std::move(actions));
        benchmark->start();
    }

    // An invitation link (F-AM-17), clicked before Hurbex started or while it is open. During the
    // welcome screen it waits: the Friends page comes right after it.
    bool friendsAfterWelcome = false;
    screens.onScreenChanged([&dispatcher, &screens, &friendsAfterWelcome](hurbex::Screen s) {
        if (s == hurbex::Screen::Home && std::exchange(friendsAfterWelcome, false)) {
            dispatcher.post([&screens] { screens.show(hurbex::Screen::Friends); });
        }
    });
    const auto openLink = [&friendsPage, &screens, &friendsAfterWelcome](const std::string& link) {
        const std::string code = hurbex::inviteCodeIn(link);
        if (code.empty() || !friendsPage) {
            return;
        }
        friendsAfterWelcome = screens.current() == hurbex::Screen::Welcome;
        if (!friendsAfterWelcome) {
            screens.show(hurbex::Screen::Friends);
        }
        friendsPage->openInvitation(code);
    };
    if (!bench) {
        openLink(openedLink);
        instance.onCalled([&](const std::string& link) {
            dispatcher.post([&, link] {
                windowSleep.wake();
#ifdef HURBEX_WITH_SOCIAL
                accounts.answerDiscord(link); // back from the page of Discord; nothing for any other link
#endif
                openLink(link);
            });
        });
    }

    motion.applyClasses(*context); // every document is loaded now
    splash.finish(); // Hurbex is ready: the logo fades out above the first screen
    bool wasMinimised = false;
    int graphicsRefused = 0;
    while (running) {
        // power_save = true : la boucle dort tant qu'il ne se passe rien (0 % CPU).
        running = Backend::ProcessEvents(context, &onKeyDown, true);
        const bool uiWork = dispatcher.drain(); // may set running = false (end of the benchmark)
        if (closeAfterErase) {
            break; // the data is deleted at the next start, once the database is closed
        }
        if (!frames.needsFrame(uiWork, *context)) {
            continue; // woke up for nothing (backend timer): nothing to draw
        }
        if (windowSleep.minimised()) {
            // Minimised: keep the data and the animations up to date, but draw nothing
            // (no GPU work). The window shown again sends messages: a frame is drawn then.
            if (!wasMinimised && sleepPolicy.minimisedByPlayer() == hurbex::GameSleepPolicy::Action::Sleep) {
                fallAsleep(); // opened by the player during the game, then minimised again
            }
            wasMinimised = true;
            context->Update();
            frames.frameSkipped(*context);
            // An animation under way (a waiting wheel) asks for the next step at once, and no screen
            // refresh slows it down here: 4 steps per second are enough for what nobody sees.
            if (context->GetNextUpdateDelay() < 0.25) {
                MsgWaitForMultipleObjects(0, nullptr, FALSE, 250, QS_ALLINPUT);
            }
            continue;
        }
        if (!Backend::OpenGraphics()) { // closed during a game (WindowSleep); already open the rest of the time
            // Refused for a moment (screen mode or driver changing): try again, for 10 s at most.
            constexpr int kTries = 40;
            running = running && ++graphicsRefused < kTries;
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            PostMessageW(static_cast<HWND>(frames.window()), WM_USER, 0, 0); // comes back here
            continue;
        }
        graphicsRefused = 0;
        if (wasMinimised) {
            wasMinimised = false;
            trayIcon.hide();
            if (friendsPage) {
                friendsPage->refresh(); // a chat left open: its new messages are read now
            }
#ifdef HURBEX_WITH_SOCIAL
            if (onlineFriends != nullptr) {
                onlineFriends->sync();
            }
#endif
        }
        if (sleepPolicy.sleeping()) {
            sleepPolicy.wokenByPlayer(); // shown again by the player during the game
            startGamepads();
            sessionScreen.windowShownDuringGame();
        }
        if (frameCounter != nullptr) {
            frameCounter->SetClass("visible", g_shortcuts.showFrameCounter);
            if (g_shortcuts.showFrameCounter) {
                frameCounter->SetInnerRML(framesLabel + " " + std::to_string(frames.framesDrawn() + 1));
            }
        }
        context->Update();
        homeView.afterUpdate();
        if (friendsView) {
            friendsView->afterUpdate();
        }
        motion.afterUpdate(*context);
        splash.afterUpdate();
        homeView.requestTimedFrame();
        Backend::BeginFrame();
        context->Render();
        Backend::PresentFrame();
        const bool continuing = frames.animating();
        frames.frameDrawn(*context);
        if (benchmark) {
            if (frames.framesDrawn() == 1) {
                benchmark->setFirstFrame(std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now() - startTime));
            }
            benchmark->onFrame(continuing);
        }
    }
    benchmark.reset(); // stops its timer thread before the view-model goes away

    home.setView(nullptr);
    homeView.detach(); // before Rml::Shutdown() destroys its document
    if (friendsView) {
        friendsView->detach();
    }
    systemInterface.setOnTextureFailed({}); // no retry scheduled while RmlUi shuts down
    app.notifications->setOnChanged({});
    g_shortcuts = {};
    if (!windowed) {
        Backend::SetOnFullScreenChanged({}); // nothing posted about a document RmlUi is about to destroy
    }
    Rml::Shutdown();
    Backend::Shutdown();
    // The window is gone; everything else is still there. The threads that work for the services
    // stop now: what is declared after them is destroyed first, and they would use it once gone.
    background.stop();
    network.stop();
    if (SUCCEEDED(comReady)) {
        CoUninitialize();
    }
    journal.write(kStopped);
    return 0;
}
