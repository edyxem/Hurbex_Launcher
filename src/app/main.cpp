// Point d'entrée de Hurbex.
// 1. Ouvre la fenêtre (backend RmlUi Win32 + Direct3D 11).
// 2. Assemble les modules (Composition.cpp).
// 3. Boucle : attend un événement Windows (0 % CPU au repos), met à jour, dessine.

#include "BackgroundQueue.h"
#include "Intro.h"
#include "hurbex/adapters/MfVideoPlayer.h"
#include "hurbex/ui/ElementFadedPicture.h"
#include "hurbex/ui/ElementVideo.h"
#include "hurbex/hub/Captures.h"
#include "hurbex/hub/SteamNews.h"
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
#include "hurbex/adapters/XmlRssParser.h"
#include "hurbex/adapters/EcdsaSignatureCheck.h"
#include "hurbex/update/UpdateService.h"
#include "hurbex/metadata/GalleryService.h"
#include "hurbex/metadata/MetadataService.h"
#include "hurbex/news/NewsService.h"
#include "hurbex/adapters/ShareCardRenderer.h"
#include "hurbex/adapters/WicImageDecoder.h"
#include "hurbex/adapters/SoundPlayer.h"
#include "hurbex/adapters/StartupEntries.h"
#include "hurbex/adapters/SingleInstance.h"
#include "hurbex/adapters/SdlGamepads.h"
#include "hurbex/core/Events.h"
#include "hurbex/core/Utf8Path.h"
#include "hurbex/export/DataErase.h"
#include "hurbex/export/DataExport.h"
#include "hurbex/gamepad/GamepadService.h"
#include "hurbex/library/CoverService.h"
#include "hurbex/ui/Format.h"
#include "hurbex/library/GameSettings.h"
#include "hurbex/ui/HomeView.h"
#include "hurbex/ui/Motion.h"
#include "hurbex/ui/GameSleep.h"
#include "hurbex/ui/GameViewModel.h"
#include "hurbex/ui/GamepadNavigation.h"
#include "hurbex/ui/SwitchGameViewModel.h"
#include "hurbex/ui/InputMode.h"
#include "hurbex/ui/HomeViewModel.h"
#include "hurbex/ui/ActuGeekViewModel.h"
#include "hurbex/ui/InterfaceSize.h"
#include "hurbex/ui/NavViewModel.h"
#include "hurbex/ui/NotificationsViewModel.h"
#include "hurbex/ui/PaletteViewModel.h"
#include "hurbex/ui/ProfileViewModel.h"
#include "hurbex/ui/SessionViewModel.h"
#include "hurbex/ui/StatsViewModel.h"
#include "hurbex/ui/ScreenHost.h"
#include "hurbex/ui/SettingValues.h"
#include "hurbex/ui/SettingsViewModel.h"
#include "hurbex/ui/StoreViewModel.h"
#include "hurbex/ui/VisualsViewModel.h"
#include "hurbex/ui/WelcomeViewModel.h"
#include "hurbex/ui/WindowBarViewModel.h"
#include "hurbex/ui/PlatformsViewModel.h"
#include "hurbex/startup/LauncherStartupService.h"
#include "hurbex/ui/TranslatingSystemInterface.h"
#include "hurbex/ui/CoverRetry.h"
#include "hurbex/ui/Translator.h"

#include <RmlUi/Core.h>
#include <RmlUi_Backend.h>
#include <windows.h>
#include <objbase.h>

#include <array>
#include <atomic>
#include <map>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <chrono>
#include <format>
#include <fstream>
#include <memory>
#include <optional>
#include <string_view>
#include <unordered_set>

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
    // Esc on Statistics, Store, Profile and Settings: back to the previous screen, like the game page
    // (which handles its keys itself). Not while the palette is open (Esc closes it) or while
    // the player types in a text box (Esc belongs to the box).
    if (key == Rml::Input::KI_ESCAPE && g_shortcuts.navigator != nullptr &&
        (g_shortcuts.palette == nullptr || !g_shortcuts.palette->isOpen())) {
        const hurbex::Screen screen = g_shortcuts.navigator->current();
        const Rml::Element* focus = context->GetFocusElement();
        const bool typing = focus != nullptr && (focus->GetTagName() == "input" || focus->GetTagName() == "textarea");
        if (!typing && (screen == hurbex::Screen::Stats || screen == hurbex::Screen::Store ||
                        screen == hurbex::Screen::ActuGeek ||
                        screen == hurbex::Screen::Profile ||
                        screen == hurbex::Screen::Settings)) {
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

// The modules, with the library file. When SQLite cannot open it (in use by another program,
// damaged, or made by a newer Hurbex), the player is asked instead of a crash at every start:
// keep the file aside and start with an empty library, or close Hurbex. Empty = close.
std::unique_ptr<hurbex::App> openApp(hurbex::UiDispatcher& dispatcher, hurbex::LibraryMode mode,
                                    const std::filesystem::path& exeDir) {
    try {
        return std::make_unique<hurbex::App>(dispatcher, mode);
    } catch (const std::exception&) {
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
        try {
            return std::make_unique<hurbex::App>(dispatcher, mode);
        } catch (const std::exception&) {
        }
    }
    MessageBoxW(nullptr, wide("startup.library_failed").c_str(), wide("app.title").c_str(), MB_OK | MB_ICONERROR);
    return nullptr;
}

} // namespace

int APIENTRY WinMain(HINSTANCE, HINSTANCE, char* commandLine, int) {
    hurbex::SingleInstance instance;
    if (!instance.isFirst()) {
        return 0; // Hurbex est déjà ouvert
    }

    const auto startTime = std::chrono::steady_clock::now(); // for the "first frame < 1 s" budget
    const std::string_view arguments = commandLine != nullptr ? commandLine : "";
    // --bench never touches the real library: the demo games, or with --showcase the games of the
    // showcase (they have real pictures: the background behind Home is measured too).
    // --showcase: well-known real games for the website screenshots (docs/website-screenshots.md).
    const bool bench = hasArgument(arguments, "--bench");
    const bool demo = hasArgument(arguments, "--demo");
    const bool showcase = hasArgument(arguments, "--showcase");
    const auto mode = bench && showcase                           ? hurbex::LibraryMode::Showcase
                      : (bench || demo) ? hurbex::LibraryMode::Demo
                      : showcase                                  ? hurbex::LibraryMode::Showcase
                                                                  : hurbex::LibraryMode::Real;
    const auto exeDir = hurbex::paths::executableDir();
    // "Delete all my data" was asked last time: done now, before the database opens (DataErase.h).
    hurbex::eraseIfAsked(hurbex::paths::dataDir());
    hurbex::UiDispatcher dispatcher;
    const auto appHolder = openApp(dispatcher, mode, exeDir);
    if (!appHolder) {
        return 1;
    }
    hurbex::App& app = *appHolder;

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
    hurbex::registerFadedPictureElement(); // <faded-picture> of home.rml
    // Intro video (Intro.h), before the logo: at every start, skipped by any press, turned off in
    // Settings; its sound follows "Interface sounds". Never in the benchmark.
    if (!bench && hurbex::settings::readSwitch(app.storage->setting(std::string(hurbex::settings::kIntro)), true)) {
        hurbex::registerVideoElement();
        hurbex::MfVideoPlayer introPlayer;
        const bool introSound = hurbex::settings::readSwitch(app.storage->setting(std::string(hurbex::settings::kSounds)), true);
        if (!hurbex::app::playIntro(*context, (exeDir / "ui" / "screens" / "intro.rml").string(),
                                    exeDir / "assets" / "video" / "intro.mp4", introSound, introPlayer)) {
            Rml::Shutdown(); // the window was closed during the intro
            Backend::Shutdown();
            return 0;
        }
    }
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
    const auto wallpaperDir = hurbex::paths::dataDir() / "wallpapers";
    const auto wallpaperFile = [&wallpaperDir](std::string_view id) {
        return hurbex::settings::validWallpaperId(id)
                   ? wallpaperDir / ("home-" + std::string(id) + ".tga")
                   : std::filesystem::path{};
    };
    const std::string savedWallpaper = settingOf(keys::kHomeWallpaper).value_or("");
    const auto savedWallpaperFile = wallpaperFile(savedWallpaper);
    if (!savedWallpaperFile.empty()) {
        std::error_code ec;
        if (std::filesystem::is_regular_file(savedWallpaperFile, ec)) {
            homeView.setWallpaper(hurbex::pathToUtf8(savedWallpaperFile));
        } else if (!ec) {
            app.storage->setSetting(std::string(keys::kHomeWallpaper), "");
        }
    } else if (!savedWallpaper.empty()) {
        app.storage->setSetting(std::string(keys::kHomeWallpaper), "");
    }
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
    nav.bind(*context);
    const auto updateSystemStatus = [&nav, &app, &translator] {
        const auto now = std::chrono::system_clock::now();
        const auto formatted = hurbex::formatDateTime(now, translator.tr("app.locale"));
        const auto battery = app.system.batteryStatus();
        std::string batteryText;
        if (battery) {
            batteryText = translator.tr("status.battery") + " " + std::to_string(battery->percent) +
                          (hurbex::isFrench(translator.tr("app.locale")) ? " %" : "%");
        }
        nav.setSystemStatus(formatted.substr(11), formatted.substr(0, 10), batteryText, battery.has_value(),
                            battery.has_value() && battery->charging);
    };
    updateSystemStatus();
    auto lastStatusMinute = std::chrono::floor<std::chrono::minutes>(std::chrono::system_clock::now());
    Rml::ElementDocument* headerDoc = context->LoadDocument(screenFile("header.rml"));
    screens.setHeader(headerDoc);
    screens.add(hurbex::Screen::Home, doc);
    screens.onScreenChanged([&sounds](hurbex::Screen) { sounds.play("ui/enter.wav"); });

    hurbex::StoreActions storeActions;
    storeActions.rescan = [&app, &home](std::function<void()> done) {
        app.refreshLibraryInBackground([&home, done] {
            home.refresh();
            done();
        });
    };
    hurbex::StoreViewModel storePage(*app.storage, app.system, translator, std::move(storeActions));
    storePage.bind(*context);
    storePage.refresh();
    screens.add(hurbex::Screen::Store, context->LoadDocument(screenFile("store.rml")));

    hurbex::XmlRssParser newsParser;
    std::unique_ptr<hurbex::NewsService> news;
    hurbex::BackgroundQueue background(dispatcher);
    std::optional<hurbex::ActuGeekViewModel> actuGeekPage;
    hurbex::WinHttpNetwork network;
    news = std::make_unique<hurbex::NewsService>(network, newsParser, *app.storage);
    actuGeekPage.emplace(*app.storage, *news, translator);
    actuGeekPage->bind(*context);
    screens.add(hurbex::Screen::ActuGeek, context->LoadDocument(screenFile("actu-geek.rml")));
    screens.onScreenChanged([&actuGeekPage](hurbex::Screen s) {
        if (s == hurbex::Screen::ActuGeek && actuGeekPage) {
            actuGeekPage->onScreenOpened();
        }
    });

    // Game page. Disk work (folder size, save copies) runs on the background queue.
    hurbex::GameSettings gameSettings(*app.storage);
    home.setNavigator(&screens);
    home.setGameSettings(&gameSettings);
    home.setStorage(app.storage.get());
    home.setOpenFolder([&app](const std::filesystem::path& folder) { app.system.openFolder(folder); });

    // Covers chosen by the player: made in Hurbex's own folder ("covers"), drawn instead of the
    // colour gradient on the cards and the game page.
    hurbex::WicCoverImages coverImages;
    hurbex::CoverService covers(*app.storage, coverImages, hurbex::paths::dataDir() / "covers");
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
    // The Row view's hub: the player's captures (read and turned into small TGA thumbnails on the worker
    // thread, kept in <data>\captures) and the game's Steam news (only with "Get covers and
    // information online", Steam games only). Answers come back on the UI thread.
    {
        auto folders = std::make_shared<std::optional<hurbex::CaptureFolders>>(); // found once, worker thread only
        const auto thumbnailDir = hurbex::paths::dataDir() / "captures";
        home.setHubRequest([&background, &home, &app, &coverImages, &network, &dispatcher, settingOf, folders,
                            thumbnailDir](const hurbex::Game& game) {
            auto thumbnails = std::make_shared<std::vector<std::string>>();
            auto total = std::make_shared<std::size_t>(0);
            auto folder = std::make_shared<std::filesystem::path>();
            background.run(
                [&app, &coverImages, folders, thumbnailDir, game, thumbnails, total, folder] {
                    if (!folders->has_value()) {
                        *folders = hurbex::captureFolders(app.system);
                    }
                    const auto found = hurbex::findCaptures(game, **folders);
                    *total = found.size();
                    *folder = hurbex::capturesFolder(found);
                    std::error_code error;
                    std::filesystem::create_directories(thumbnailDir, error);
                    for (std::size_t i = 0; i < found.size() && thumbnails->size() < 3; ++i) {
                        // One thumbnail per file and version (its time): made once, then reused.
                        const std::string key = hurbex::pathToUtf8(found[i].file) +
                                                std::to_string(found[i].taken.time_since_epoch().count());
                        const auto thumbnail = thumbnailDir / (std::to_string(std::hash<std::string>{}(key)) + ".tga");
                        if (std::filesystem::exists(thumbnail, error) || coverImages.makeThumbnail(found[i].file, thumbnail)) {
                            thumbnails->push_back(hurbex::pathToUtf8(thumbnail));
                        }
                    }
                },
                [&home, id = game.id, thumbnails, total, folder] {
                    home.setHubCaptures(id, std::move(*thumbnails), *total, *folder);
                });
            const auto appId = hurbex::steamAppId(game.id);
            if (!appId || !hurbex::settings::readSwitch(settingOf(hurbex::settings::kMetadataOnline), true)) {
                return;
            }
            network.get(hurbex::steamNewsUrl(*appId, 2), {}, [&dispatcher, &home, id = game.id](hurbex::HttpResponse response) {
                if (response.status != 200) {
                    return; // offline or refused: the card stays hidden
                }
                std::vector<hurbex::HubNewsLine> lines;
                for (auto& item : hurbex::parseSteamNews(response.body)) {
                    lines.push_back({std::move(item.title), std::move(item.url), item.date});
                }
                dispatcher.post([&home, id, lines = std::move(lines)]() mutable { home.setHubNews(id, std::move(lines)); });
            });
        });
    }
    // The picture behind Home, as chosen for each game in "Edit the visuals" (the banner by
    // default), unless the player turned it off for every game (Settings > Look).
    home.setBannerLookup([&covers](const hurbex::GameId& id) {
        const auto file = covers.backdrop(id);
        return file ? hurbex::pathToUtf8(*file) : std::string();
    });
    // Off by default when the player chose their own wallpaper: it stays in sight.
    home.setBackdropEnabled(keys::readSwitch(settingOf(keys::kHomeBackdrop),
                                             !keys::validWallpaperId(settingOf(keys::kHomeWallpaper).value_or(""))));
    // The Row view's zone: the same picture, else the cover; nothing when the player chose "none".
    home.setZoneLookup([&covers, coverOf](const hurbex::GameId& id) {
        if (covers.backdropSource(id) == hurbex::BackdropSource::None) {
            return std::string();
        }
        const auto file = covers.backdrop(id);
        return hurbex::backdropPicture(file ? hurbex::pathToUtf8(*file) : std::string(), coverOf(id));
    });
    // The info panel on the left: shown unless the player hid it last time (I, L3).
    home.setSheetShown(keys::readSwitch(settingOf(keys::kHomeSheet), true));
    home.setSheetSaver([&app](bool shown) {
        app.storage->setSetting(std::string(keys::kHomeSheet), keys::writeSwitch(shown));
    });
    bool coverRetryPending = false;

    // Covers from SteamGridDB, through the Supabase function that keeps the API key
    // (assets/online.json; empty = offline). Only for games without a cover, asked once each,
    // when "Get covers and information online" is on. The network has its own thread.
    if (!demo && !bench) {
        const auto imageDirectory = hurbex::paths::dataDir() / "news" / "images";
        const auto imagePathFor = [imageDirectory](const std::string& url) {
            std::uint64_t hash = 14695981039346656037ULL;
            for (const char character : url) {
                hash ^= static_cast<unsigned char>(character);
                hash *= 1099511628211ULL;
            }
            return imageDirectory / std::format("{:016x}.tga", hash);
        };
        const auto pendingImages = std::make_shared<std::unordered_set<std::string>>();
        const auto downloadNewsImage = [&network, &background, &dispatcher, &home, &actuGeekPage, imagePathFor,
                                        pendingImages](const std::string& url) {
            if (!hurbex::NewsService::isSafeNewsLink(url) || !pendingImages->insert(url).second) {
                return;
            }
            const auto target = imagePathFor(url);
            network.get(url, {}, [&background, &dispatcher, &home, &actuGeekPage, pendingImages, url, target](
                                     hurbex::HttpResponse response) {
                if (response.status != 200 || response.body.empty() || response.body.size() > 5U * 1024U * 1024U) {
                    dispatcher.post([pendingImages, url] { pendingImages->erase(url); });
                    return;
                }
                auto body = std::make_shared<std::string>(std::move(response.body));
                auto saved = std::make_shared<bool>(false);
                auto source = target;
                source += L".download";
                background.run(
                    [body, source, target, saved] {
                        std::error_code ec;
                        std::filesystem::create_directories(target.parent_path(), ec);
                        if (ec) {
                            return;
                        }
                        {
                            std::ofstream output(source, std::ios::binary | std::ios::trunc);
                            output.write(body->data(), static_cast<std::streamsize>(body->size()));
                            output.close();
                            if (!output) {
                                std::filesystem::remove(source, ec);
                                return;
                            }
                        }
                        hurbex::WicImageDecoder decoder;
                        const auto image = decoder.decodeCropped(source, 320, 180);
                        if (image) {
                            const auto bytes = hurbex::encodeTga(*image);
                            auto temporary = target;
                            temporary += L".tmp";
                            {
                                std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
                                output.write(reinterpret_cast<const char*>(bytes.data()),
                                             static_cast<std::streamsize>(bytes.size()));
                                output.close();
                                if (output) {
                                    ec.clear();
                                    std::filesystem::rename(temporary, target, ec);
                                    *saved = !ec;
                                }
                            }
                            if (!*saved) {
                                std::filesystem::remove(temporary, ec);
                            }
                        }
                        std::filesystem::remove(source, ec);
                    },
                    [&home, &actuGeekPage, pendingImages, url, target, saved] {
                        pendingImages->erase(url);
                        if (*saved) {
                            const auto path = hurbex::pathToUtf8(target);
                            home.setNewsImage(url, path);
                            actuGeekPage->setNewsImage(url, path);
                        }
                    });
            });
        };
        const auto showNewsItems = [&background, &home, &actuGeekPage, imagePathFor,
                                    downloadNewsImage](std::vector<hurbex::NewsItem> items, bool loading, bool failed) {
            auto sharedItems = std::make_shared<std::vector<hurbex::NewsItem>>(std::move(items));
            background.run(
                [sharedItems, imagePathFor] {
                    for (auto& item : *sharedItems) {
                        if (item.imageUrl.empty()) {
                            continue;
                        }
                        std::error_code ec;
                        const auto path = imagePathFor(item.imageUrl);
                        if (std::filesystem::is_regular_file(path, ec) && !ec) {
                            item.imagePath = hurbex::pathToUtf8(path);
                        }
                    }
                },
                [&home, &actuGeekPage, sharedItems, loading, failed, downloadNewsImage] {
                    home.setNewsItems(*sharedItems, loading, failed);
                    actuGeekPage->setNewsItems(*sharedItems, loading, failed);
                    constexpr std::size_t kMaxThumbnailRequests = 64;
                    std::size_t requests = 0;
                    for (const auto& item : *sharedItems) {
                        if (item.imagePath.empty() && !item.imageUrl.empty() && requests < kMaxThumbnailRequests) {
                            downloadNewsImage(item.imageUrl);
                            ++requests;
                        }
                    }
                });
        };
        const auto finishNews = [showNewsItems](hurbex::NewsRefreshResult result) {
            showNewsItems(std::move(result.items), false, !result.updated);
        };
        auto loadNews = [&background, newsService = news.get(), showNewsItems] {
            auto items = std::make_shared<std::vector<hurbex::NewsItem>>();
            background.run(
                [newsService, items] { *items = newsService->cached(); },
                [items, showNewsItems] { showNewsItems(std::move(*items), false, false); });
        };
        auto refreshNews = [newsService = news.get(), finishNews] { newsService->refresh(finishNews); };
        auto openNews = [&app](const std::string& url) {
            return hurbex::NewsService::isSafeNewsLink(url) && app.system.openUri(url);
        };
        auto articleAction = [newsService = news.get()](const std::string& url, hurbex::NewsArticleAction action) {
            return newsService->setArticleAction(url, action);
        };
        home.setNewsActions(loadNews, refreshNews, openNews, std::move(articleAction));
        actuGeekPage->setNewsActions(loadNews, refreshNews, std::move(openNews));
        loadNews();
    }
    const auto online = hurbex::readOnlineConfig(exeDir / "assets" / "online.json");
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
    // The Windows "Open" and "Save as" windows, owned by the Hurbex window (the active window
    // of this thread), with translated file filters.
    const auto makePicker = [&translator] {
        const auto wide = [&translator](const char* key) { return hurbex::pathFromUtf8(translator.tr(key)).wstring(); };
        return hurbex::FilePicker(GetActiveWindow(), {.pictures = wide("files.pictures"),
                                                      .programs = wide("files.programs"),
                                                      .exportFile = wide("files.export"),
                                                      .png = wide("files.png")});
    };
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
    gameActions.restore = [&app, &background](const hurbex::SaveCopy& copy, const std::filesystem::path& folder,
                                              std::function<void(bool)> done) {
        // The game's own folder is never a saves folder (a restore would replace the game).
        const auto game = app.library->find(copy.game);
        const auto gameFolder = game ? game->installDir : std::filesystem::path();
        auto ok = std::make_shared<bool>(false);
        background.run([&app, copy, folder, gameFolder, ok] { *ok = app.saves->restore(copy, folder, gameFolder); },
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
            .looks =
                [&covers, pathOf](const hurbex::GameId& id) {
                    // A background kept at the size of a screen is shown small: a thumbnail in the
                    // gallery's folder, deleted with the others when the window closes.
                    static std::atomic<std::uint64_t> number{0};
                    const auto folder = hurbex::paths::dataDir() / "covers" / "gallery";
                    std::error_code ec;
                    std::filesystem::create_directories(folder, ec);
                    std::vector<hurbex::VisualLook> looks;
                    for (const auto& look : covers.otherLooks(id)) {
                        hurbex::VisualLook shown{look.key, pathOf(look.cover), {}};
                        if (look.source == hurbex::BackdropSource::Cover) {
                            shown.backdrop = shown.cover;
                        } else if (look.backdrop && look.backdrop->extension() == ".tga") {
                            shown.backdrop = pathOf(look.backdrop); // an old banner, small already
                        } else if (look.backdrop) {
                            const auto reduced = folder / std::format("thumb-look-{}.tga", ++number);
                            if (hurbex::WicCoverImages::makeThumbnail(*look.backdrop, reduced, 400, 225)) { // 16:9
                                shown.backdrop = hurbex::pathToUtf8(reduced);
                            }
                        }
                        looks.push_back(std::move(shown));
                    }
                    return looks;
                },
            .applyLook = [&covers](const hurbex::GameId& id, const std::string& key) { return covers.applyLook(id, key); },
            .forgetLook = [&covers](const hurbex::GameId& id, const std::string& key) { covers.forgetLook(id, key); },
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

    // Local profile: level, XP, badges. The header shows its initials.
    hurbex::ProfileViewModel profilePage(*app.storage, *app.library, screens, translator);
    profilePage.bind(*context);
    screens.add(hurbex::Screen::Profile, context->LoadDocument(screenFile("profile.rml")));
    profilePage.setOnInitials([&nav](const Rml::String& initials) { nav.setProfileInitials(initials); });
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
    nav.setProfileInitials(profilePage.initials());
    screens.onScreenChanged([&profilePage](hurbex::Screen s) {
        if (s == hurbex::Screen::Profile) {
            profilePage.refresh();
        }
    });

    // Notifications panel (header's bell). The service may change on the scan thread:
    // the panel is refreshed on the UI thread, with a sound when something new arrives.
    hurbex::NotificationsViewModel notesPanel(*app.notifications, *app.library, screens, translator);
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
    notesPanel.setOnUnread([&nav, &sounds, &lastUnread](int unread) {
        if (unread > lastUnread) {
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
    settingsActions.chooseHomeWallpaper = [&background, &dispatcher, makePicker, wallpaperFile](
                                              std::function<void(bool, bool, std::string)> done) {
        dispatcher.post([&background, makePicker, wallpaperFile, done] {
            const auto picture = makePicker().pickFile(hurbex::FileKind::Picture, {});
            if (!picture) {
                done(false, false, {});
                return;
            }

            static std::atomic_uint64_t sequence{0};
            const auto timestamp =
                std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::system_clock::now().time_since_epoch())
                    .count();
            const std::string id = std::to_string(timestamp) +
                                   std::to_string(sequence.fetch_add(1, std::memory_order_relaxed));
            const auto target = wallpaperFile(id);
            if (target.empty()) {
                done(true, false, {});
                return;
            }

            auto ok = std::make_shared<bool>(false);
            background.run(
                [picture, target, ok] {
                    std::error_code ec;
                    std::filesystem::create_directories(target.parent_path(), ec);
                    if (!ec) {
                        hurbex::WicImageDecoder decoder;
                        *ok = decoder.makeWallpaper(*picture, target);
                    }
                },
                [ok, id, done] { done(true, *ok, id); });
        });
    };
    settingsActions.applyHomeWallpaper = [&homeView, &background, wallpaperFile](
                                             const std::string& id, const std::string& previous,
                                             std::function<void(bool)> done) {
        const auto current = wallpaperFile(id);
        if (current.empty()) {
            done(false);
            return;
        }
        homeView.setWallpaper(hurbex::pathToUtf8(current));
        const auto old = wallpaperFile(previous);
        if (old.empty() || old == current) {
            done(true);
            return;
        }
        auto ok = std::make_shared<bool>(false);
        background.run(
            [old, ok] {
                std::error_code ec;
                std::filesystem::remove(old, ec);
                *ok = !ec;
            },
            [ok, done] { done(*ok); });
    };
    settingsActions.resetHomeWallpaper = [&homeView, &background, wallpaperFile](
                                             const std::string& previous, std::function<void(bool)> done) {
        homeView.setWallpaper({});
        const auto old = wallpaperFile(previous);
        if (old.empty()) {
            done(true);
            return;
        }
        auto ok = std::make_shared<bool>(false);
        background.run(
            [old, ok] {
                std::error_code ec;
                std::filesystem::remove(old, ec);
                *ok = !ec;
            },
            [ok, done] { done(*ok); });
    };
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
    settingsPage.bind(*context);
    screens.add(hurbex::Screen::Settings, context->LoadDocument(screenFile("settings.rml")));
    screens.onScreenChanged([&settingsPage](hurbex::Screen s) {
        if (s == hurbex::Screen::Settings) {
            settingsPage.refresh();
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

    // Welcome screen: first launch (no account in v1), or "See the welcome screen again".
    hurbex::WelcomeViewModel welcome(*app.storage, screens, translator, settingsActions);
    welcome.bind(*context);
    screens.add(hurbex::Screen::Welcome, context->LoadDocument(screenFile("welcome.rml")));
    welcome.setOnName([&nav, &profilePage] { nav.setProfileInitials(profilePage.initials()); });
    screens.onScreenChanged([&welcome](hurbex::Screen s) {
        if (s == hurbex::Screen::Welcome) {
            welcome.start();
        }
    });

    // Command palette (Ctrl K or the header's Search button), a document above every screen.
    hurbex::PaletteViewModel palette(*app.library, *app.launch, *app.sessions, gameSettings, screens, translator);
    palette.setCoverLookup(coverOf);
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
    // PS / Guide belongs to Hurbex in full screen only: its hint goes away in a simple window.
    doc->SetClass("simple-window", windowed || !Backend::IsFullScreen());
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
        Backend::SetOnFullScreenChanged([&dispatcher, &app, showWindowBar, doc](bool fullScreen) {
            dispatcher.post([&app, showWindowBar, doc, fullScreen] {
                showWindowBar(fullScreen);
                doc->SetClass("simple-window", !fullScreen);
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
    nav.setUpdateActions(
        [&app, &nav, &updates, &dispatcher, &running, offeredUpdate] {
            if (!offeredUpdate->has_value()) {
                return;
            }
            if (!app.launch->runningGames().empty()) {
                nav.setUpdateState("in_game"); // never while a game runs: "Try again" after it
                return;
            }
            nav.setUpdateState("downloading");
            updates.download(**offeredUpdate, [&app, &nav, &dispatcher, &running](std::optional<std::filesystem::path> installer) {
                dispatcher.post([&app, &nav, &running, installer] {
                    // /SILENT: no questions, only a progress window; the installer opens the new
                    // version when it is done (installer/hurbex.iss). Hurbex closes to be replaced.
                    if (installer &&
                        app.system.startProcess(*installer, "/SILENT /SUPPRESSMSGBOXES /NORESTART /CLOSEAPPLICATIONS", installer->parent_path(), false)) {
                        running = false;
                    } else {
                        nav.setUpdateState("failed");
                    }
                });
            });
        },
        [] {}); // "Later": hidden until the next start
    if (!bench && !hasArgument(arguments, "--demo") && !hasArgument(arguments, "--showcase")) {
        updates.check([&dispatcher, &nav, offeredUpdate](std::optional<hurbex::Release> release) {
            dispatcher.post([&nav, offeredUpdate, release] { // network thread -> UI thread
                *offeredUpdate = release;
                if (release) {
                    nav.showUpdate(hurbex::toString(release->version));
                }
            });
        });
    }

    // Sleep during a game (GameSleep.h): minimised and memory freed, back when the game ends.
    hurbex::WindowSleep windowSleep(frames.window());

    // Controllers (services/gamepad + adapters/gamepad_sdl). The buttons become the keys Hurbex
    // already knows (arrows, Enter, Esc, the menu key), so every screen that works with the
    // keyboard works with a controller. During a game only the PS / Guide button acts
    // (GamepadService): reading a controller takes nothing away from the game.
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
    std::function<void()> guidePressed; // PS / Guide, set below once the running game is known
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
        // The news panel, while it is open, then what is under the games, reached with Down: Play
        // and the hub (Row view) or the front page (carousel). Up or Circle / B goes back up.
        Rml::Element* homeNews = onHome && homeMenu == nullptr ? screenDoc->GetElementById("news-panel") : nullptr;
        if (homeNews != nullptr && !homeNews->IsVisible(true)) {
            homeNews = nullptr;
        }
        Rml::Element* homeBelow = !onHome || home.layout() == hurbex::HomeLayout::Grid ? nullptr
                                  : screenDoc->GetElementById(home.layout() == hurbex::HomeLayout::Row ? "row-body" : "headline");
        const bool inBelow = homeMenu == nullptr && homeNews == nullptr && hurbex::GamepadNavigation::inside(focus, homeBelow);
        const bool keys = palette.isOpen() ||
                          (onHome && homeMenu == nullptr && homeNews == nullptr && !inToolbar && !inBelow);
        const auto direction = [&](Rml::Input::KeyIdentifier key, hurbex::FocusDirection to) {
            if (homeMenu != nullptr) {
                padNavigation.move(*context, to, nullptr, screenDoc, homeMenu);
            } else if (homeNews != nullptr) {
                padNavigation.move(*context, to, nullptr, screenDoc, homeNews);
            } else if (inBelow) {
                if (!padNavigation.move(*context, to, nullptr, screenDoc, homeBelow) && to == hurbex::FocusDirection::Up) {
                    screenDoc->Focus(); // back to the games
                }
            } else if (keys && onHome && to == hurbex::FocusDirection::Down && homeBelow != nullptr) {
                padNavigation.move(*context, to, nullptr, screenDoc, homeBelow);
            } else if (inToolbar) {
                if (to == hurbex::FocusDirection::Up) {
                    padNavigation.move(*context, to, screens.header(), screenDoc); // up to the header
                } else if (!padNavigation.move(*context, to, nullptr, screenDoc, homeToolbar) &&
                           to == hurbex::FocusDirection::Down) {
                    screenDoc->Focus(); // nothing below in the toolbar: back to the games
                }
            } else if (keys && onHome && to == hurbex::FocusDirection::Up && home.atTopRow() && homeToolbar != nullptr) {
                // From the games to the toolbar: always on the view shown, next to the other two.
                if (Rml::Element* view = homeToolbar->QuerySelector(".view.on")) {
                    padNavigation.choose(*view);
                } else {
                    padNavigation.move(*context, to, nullptr, screenDoc, homeToolbar);
                }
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
            } else if (homeNews != nullptr) {
                home.closeNews();
                screenDoc->Focus();
            } else if (inBelow) {
                screenDoc->Focus(); // back to the games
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
            // The tabs of the screen (a game page, the settings), else Home <-> Statistics.
            if (hurbex::GamepadNavigation::cycleTabs(screenDoc, action == Action::NextScreen ? 1 : -1)) {
                break;
            }
            if (const auto tab = hurbex::nextTab(current, action == Action::NextScreen ? 1 : -1)) {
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
        case Action::Profile:
            if (current != hurbex::Screen::Home || palette.isOpen()) {
                go(hurbex::Screen::Profile);
            } else if (homeMenu == nullptr && homeNews == nullptr && !hurbex::GamepadNavigation::dialogOpen(*context)) {
                home.toggleView(); // already on Home: R3 goes to the next view (carousel, grid, row)
                screenDoc->Focus(); // what had the focus may belong to the view left
            }
            break;
        case Action::Notifications:
            if (!welcome) {
                notesPanel.toggle();
            }
            break;
        case Action::ShowHurbex:
            if (guidePressed) {
                guidePressed();
            }
            break;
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
    startGamepads();
    // Session screen (session.rml): "launching" for a moment, then sleep; recap at the end.
    hurbex::SessionViewModel sessionScreen(*app.library, *app.sessions, *app.storage, translator);
    sessionScreen.setCoverLookup(coverOf);
    sessionScreen.setTintLookup(tintOf);
    sessionScreen.setBannerLookup([&covers](const hurbex::GameId& id) { // the picture behind the recap
        const auto file = covers.banner(id);
        return file ? hurbex::pathToUtf8(*file) : std::string();
    });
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
    sessionScreen.setOnLaunchDone([&windowSleep, &sounds] {
        sounds.play("launch/sleep.ogg");
        windowSleep.sleep();
    });

    // One game at a time: starting another one asks first, closes the first one, then starts the
    // second (SwitchGame.h). Every "Play" goes through LaunchService, hence through this gate.
    hurbex::SwitchGameViewModel switchGame(translator);
    switchGame.bind(*context);
    Rml::ElementDocument* switchDoc = context->LoadDocument(screenFile("switch.rml"));
    if (switchDoc != nullptr) {
        switchDoc->Hide();
    }
    std::jthread closeTimer; // waits for the game to close; replaced (stopped) at each attempt
    switchGame.setActions({
        .close =
            [&app, &dispatcher, &switchGame, &closeTimer](const hurbex::GameId& id, bool force, std::uint64_t attempt) {
                // Listing the processes is slow: on this thread, every 300 ms, 10 s at most.
                closeTimer = std::jthread([&app, &dispatcher, &switchGame, id, force, attempt](std::stop_token stop) {
                    (void)(force ? app.launch->forceClose(id) : app.launch->askToClose(id));
                    std::mutex m;
                    std::condition_variable_any cv;
                    std::unique_lock lock(m);
                    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(10);
                    bool open = app.launch->hasProcess(id);
                    while (open && !stop.stop_requested() && std::chrono::steady_clock::now() < end) {
                        cv.wait_for(lock, stop, std::chrono::milliseconds(300), [] { return false; });
                        open = app.launch->hasProcess(id);
                    }
                    if (stop.stop_requested()) {
                        return;
                    }
                    dispatcher.post([&app, &switchGame, id, open, attempt] {
                        if (open) {
                            switchGame.timeUp(attempt);
                        } else {
                            app.launch->onGameExited(id); // no need to wait for the process tracker
                        }
                    });
                });
            },
        .start =
            [&app, &dispatcher, &home](const hurbex::SwitchGame::Wanted& wanted) {
                // After the events of the game that ends (its session is recorded first).
                dispatcher.post([&app, &home, wanted] {
                    home.selectGame(wanted.game.id);
                    (void)app.launch->play(wanted.game, wanted.options);
                });
            },
        .resume = [&home] { home.resumeGame(); },
        .nameOf =
            [&app](const hurbex::GameId& id) {
                const auto game = app.library->find(id);
                return game ? game->name : std::string(id);
            },
        .setVisible =
            [&screens, &motion, &padNavigation, switchDoc](bool visible) {
                if (switchDoc == nullptr) {
                    return;
                }
                if (!visible) {
                    switchDoc->Hide();
                    if (Rml::ElementDocument* current = screens.document(screens.current())) {
                        current->Focus();
                    }
                    return;
                }
                if (!switchDoc->IsVisible()) {
                    switchDoc->Show(Rml::ModalFlag::Modal, Rml::FocusFlag::Document);
                    motion.enter(*switchDoc, hurbex::Motion::Entrance::Pop);
                }
                if (Rml::Element* cancel = switchDoc->GetElementById("switch-cancel")) {
                    padNavigation.choose(*cancel); // closing a game is never one press away
                }
            },
    });
    home.setQuitGame([&switchGame](const hurbex::GameId& id) { switchGame.askToQuit(id); });
    if (!bench) {
        app.launch->setGate([&app, &switchGame](const hurbex::Game& game, const hurbex::LaunchOptions& options) {
            const auto running = app.launch->runningGames();
            if (running.empty()) {
                return true;
            }
            switchGame.ask(running.front(), {game, options});
            return false;
        });
    }

    // Hurbex comes back while a game runs (PS / Guide, or the taskbar): Home, on that game.
    const auto showRunningGame = [&app, &home, &screens, &palette] {
        const auto running = app.launch->runningGames();
        if (running.empty()) {
            return;
        }
        if (palette.isOpen()) {
            palette.close();
        }
        if (screens.current() != hurbex::Screen::Home) {
            screens.show(hurbex::Screen::Home);
        }
        home.setRunningGame(running.front());
        home.selectGame(running.front());
    };
    auto cameBackAt = std::chrono::steady_clock::time_point{};
    guidePressed = [&app, &home, &sessionScreen, &switchGame, &cameBackAt, showRunningGame, mainWindow, windowed, context] {
        // Only when Hurbex is a full-screen console (kept while it is minimised). In a simple
        // window the button is left to Windows and to the game.
        if (windowed || !Backend::IsFullScreen()) {
            return;
        }
        const bool playing = !app.launch->runningGames().empty();
        const auto now = std::chrono::steady_clock::now();
        if (hurbex::isInFront(mainWindow)) {
            // Already here: back to the game, as on a console. Not right after coming back (a
            // press read twice), nor over the launching screen or a question.
            if (playing && !sessionScreen.isVisible() && !switchGame.isOpen() &&
                !hurbex::GamepadNavigation::dialogOpen(*context) && now - cameBackAt > std::chrono::milliseconds(700)) {
                home.resumeGame();
            }
            return;
        }
        cameBackAt = now;
        hurbex::bringToFront(mainWindow);
        if (playing) {
            Backend::SetFullScreen(true); // the whole screen, even if the game changed its resolution
            showRunningGame();
        }
    };
    std::jthread launchTimer; // ends the launching screen; replaced (stopped) at each launch

    // Both events are published on the UI thread (play() from a click, the end through UiDispatcher).
    if (!bench) {
        app.bus.subscribe<hurbex::events::PartieCommencee>([&](const hurbex::events::PartieCommencee& e) {
            sounds.stopMusic(); // no menu music over a game, even when "sleep during a game" is off
            home.setRunningGame(e.game);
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
            sessionScreen.gameStarted(e.game);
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
        app.bus.subscribe<hurbex::events::PartieReprise>([&](const hurbex::events::PartieReprise&) {
            // After the click or the press that asked for it (sleeping frees the pictures).
            dispatcher.post([&sleepPolicy, &windowSleep, &sounds] {
                if (sleepPolicy.gameResumed() == hurbex::GameSleepPolicy::Action::Sleep) {
                    sounds.play("launch/sleep.ogg");
                    windowSleep.sleep();
                }
            });
        });
        const auto showStillRunning = [&app, &home] {
            const auto running = app.launch->runningGames();
            home.setRunningGame(running.empty() ? hurbex::GameId() : running.front());
        };
        app.bus.subscribe<hurbex::events::LancementAbandonne>(
            [&sleepPolicy, &switchGame, showStillRunning](const hurbex::events::LancementAbandonne& e) {
                sleepPolicy.gameAbandoned();
                showStillRunning();
                switchGame.gameEnded(e.game);
            });
        app.bus.subscribe<hurbex::events::PartieTerminee>([&, showStillRunning](const hurbex::events::PartieTerminee& e) {
            showStillRunning();
            // Closed to leave its place to another game: straight to that one, no recap between.
            const bool replaced = switchGame.isClosing(e.session.game);
            const bool closedByPlayer = switchGame.closedByPlayer(e.session.game);
            switchGame.gameEnded(e.session.game);
            if (replaced) {
                (void)sleepPolicy.gameEnded();
                return;
            }
            if (sleepPolicy.gameEnded() == hurbex::GameSleepPolicy::Action::Wake) {
                windowSleep.wake();
                if (!windowed && Backend::IsFullScreen()) {
                    Backend::SetFullScreen(true); // the whole screen again, even if the game changed its resolution
                }
                sounds.play("launch/wake.ogg");
            }
            if (sleepPolicy.runningGames() == 0) {
                sounds.playMusic(kMenuMusic); // the last game ended: the menu music comes back
            }
            sessionScreen.gameEnded(e.session, closedByPlayer);
            const auto xp = profilePage.lastSessionXpText();
            sessionScreen.setRecapExtra(xp);
            for (const auto& badge : profilePage.lastSessionNewBadges()) {
                sounds.play("notify/badge.wav");
                app.notifications->add({.kind = hurbex::NotificationKind::BadgeUnlocked, .detail = badge});
            }
        });
    }

    // Benchmark (Bench.h): the carousel goes right to the last game, then back to the first, etc.
    std::unique_ptr<hurbex::Bench> benchmark;
    if (bench) {
        hurbex::Bench::Options options;
        options.outputDir = argumentValue(arguments, "--bench-out=").value_or((hurbex::paths::dataDir() / "bench").string());
        int direction = 1;
        benchmark = std::make_unique<hurbex::Bench>(
            dispatcher, options,
            [&home, direction]() mutable {
                const int next = home.selectedIndex() + direction;
                if (next < 0 || next >= home.gameCount()) {
                    direction = -direction;
                }
                home.moveSelection(direction);
            },
            [&running] { running = false; });
        benchmark->start();
    }

    motion.applyClasses(*context); // every document is loaded now
    splash.finish(); // Hurbex is ready: the logo fades out above the first screen
    while (running) {
        // power_save = true : la boucle dort tant qu'il ne se passe rien (0 % CPU).
        running = Backend::ProcessEvents(context, &onKeyDown, true);
        const bool uiWork = dispatcher.drain(); // may set running = false (end of the benchmark)
        if (closeAfterErase) {
            break; // the data is deleted at the next start, once the database is closed
        }
        const auto currentMinute = std::chrono::floor<std::chrono::minutes>(std::chrono::system_clock::now());
        const bool statusChanged = currentMinute != lastStatusMinute;
        if (statusChanged) {
            lastStatusMinute = currentMinute;
            updateSystemStatus();
        }
        if (!frames.needsFrame(uiWork || (statusChanged && hurbex::showsHeader(screens.current())), *context)) {
            continue; // woke up for nothing (backend timer): nothing to draw
        }
        if (windowSleep.minimised()) {
            // Minimised: keep the data and the animations up to date, but draw nothing
            // (no GPU work). The window shown again sends messages: a frame is drawn then.
            context->Update();
            frames.frameSkipped(*context);
            continue;
        }
        if (sleepPolicy.sleeping()) {
            sleepPolicy.wokenByPlayer(); // shown again by the player during the game
            showRunningGame();
        }
        if (frameCounter != nullptr) {
            frameCounter->SetClass("visible", g_shortcuts.showFrameCounter);
            if (g_shortcuts.showFrameCounter) {
                frameCounter->SetInnerRML(framesLabel + " " + std::to_string(frames.framesDrawn() + 1));
            }
        }
        context->Update();
        homeView.afterUpdate();
        motion.afterUpdate(*context);
        splash.afterUpdate();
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
    systemInterface.setOnTextureFailed({}); // no retry scheduled while RmlUi shuts down
    app.notifications->setOnChanged({});
    g_shortcuts = {};
    if (!windowed) {
        Backend::SetOnFullScreenChanged({}); // nothing posted about a document RmlUi is about to destroy
    }
    Rml::Shutdown();
    Backend::Shutdown();
    if (SUCCEEDED(comReady)) {
        CoUninitialize();
    }
    return 0;
}
