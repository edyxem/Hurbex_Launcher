// Point d'entrée de Hurbex.
// 1. Ouvre la fenêtre (backend RmlUi Win32 + Direct3D 11).
// 2. Assemble les modules (Composition.cpp).
// 3. Boucle : attend un événement Windows (0 % CPU au repos), met à jour, dessine.

#include "BackgroundQueue.h"
#include "GamepadInput.h"
#include "GamepadWaker.h"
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
#include "hurbex/metadata/MetadataService.h"
#include "hurbex/news/NewsService.h"
#include "hurbex/adapters/ShareCardRenderer.h"
#include "hurbex/adapters/WicImageDecoder.h"
#include "hurbex/adapters/SoundPlayer.h"
#include "hurbex/adapters/StartupEntries.h"
#include "hurbex/adapters/SingleInstance.h"
#include "hurbex/core/Events.h"
#include "hurbex/core/Utf8Path.h"
#include "hurbex/export/DataExport.h"
#include "hurbex/library/CoverService.h"
#include "hurbex/ui/Format.h"
#include "hurbex/library/GameSettings.h"
#include "hurbex/ui/HomeView.h"
#include "hurbex/ui/Motion.h"
#include "hurbex/ui/GameSleep.h"
#include "hurbex/ui/GameViewModel.h"
#include "hurbex/ui/GamepadNavigation.h"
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
#include "hurbex/ui/WelcomeViewModel.h"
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
constexpr int kHeight = 800;

// What the global shortcuts need (onKeyDown is a plain function given to the backend).
struct ShortcutTargets {
    hurbex::HomeViewModel* home = nullptr;
    hurbex::IStorage* storage = nullptr;
    bool showFrameCounter = false; // F9 (debug builds)
    hurbex::PaletteViewModel* palette = nullptr; // Ctrl K
    hurbex::LaunchService* launch = nullptr;     // F7 (debug): end the running games
    hurbex::INavigator* navigator = nullptr;     // Esc on the pages without their own keys
    std::function<void(hurbex::AnimationLevel)> applyAnimations; // F11 (debug)
};
ShortcutTargets g_shortcuts;

// Raccourcis globaux. Renvoie false si la touche est « consommée ».
bool onKeyDown(Rml::Context* context, Rml::Input::KeyIdentifier key, int modifiers, float /*dpRatio*/,
               bool priority) {
    if (!priority) {
        return true;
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
std::unique_ptr<hurbex::App> openApp(hurbex::UiDispatcher& dispatcher, bool demo, const std::filesystem::path& exeDir) {
    try {
        return std::make_unique<hurbex::App>(dispatcher, demo);
    } catch (const std::exception&) {
    }
    hurbex::Translator tr; // the language setting is in the file that cannot be read: Windows' language
    tr.load(exeDir / "ui" / "i18n" / (defaultLanguage() + ".json"));
    const auto wide = [&tr](const char* key) { return hurbex::pathFromUtf8(tr.tr(key)).wstring(); };
    const auto database = hurbex::App::databaseFile(demo);
    const std::wstring question = wide("startup.library_broken") + std::wstring(2, L'\n') + database.wstring();
    if (MessageBoxW(nullptr, question.c_str(), wide("app.title").c_str(), MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) {
        return nullptr;
    }
    if (moveLibraryAside(database)) {
        try {
            return std::make_unique<hurbex::App>(dispatcher, demo);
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
    // --bench always uses the demo games (it never touches the real library).
    const bool bench = hasArgument(arguments, "--bench");
    const bool demo = hasArgument(arguments, "--demo");
    const auto exeDir = hurbex::paths::executableDir();
    hurbex::UiDispatcher dispatcher;
    const auto appHolder = openApp(dispatcher, bench || demo, exeDir);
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
    // The window opens maximized; --windowed keeps it at 1280 x 800 (benchmark comparisons).
    if (hasArgument(arguments, "--windowed")) {
        ShowWindow(GetActiveWindow(), SW_RESTORE);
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
    sounds.setMusicEnabled(!bench && keys::readSwitch(settingOf(keys::kMusic), keys::kMusicOnByDefault));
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
    // The tint of each cover (CoverTint.h): the colour of the backgrounds for that game.
    const auto tintOf = [&covers](const hurbex::GameId& id) -> std::optional<hurbex::Rgb> {
        const auto tint = covers.tint(id);
        return tint ? std::optional<hurbex::Rgb>(hurbex::Rgb{tint->r, tint->g, tint->b}) : std::nullopt;
    };
    home.setTintLookup(tintOf);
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
            .hasBanner = [&covers](const hurbex::GameId& id) { return covers.banner(id).has_value(); },
            .saveBanner = [&covers](const hurbex::GameId& id,
                                    const std::filesystem::path& picture) { return covers.importBanner(id, picture); },
            .language = hurbex::isFrench(translator.tr("app.locale")) ? "fr" : "en"},
        hurbex::paths::dataDir() / "covers" / "downloads");
    // What was found online, kept in memory (the database is read once per game); emptied when
    // a new answer arrives.
    auto infoCache = std::make_shared<std::map<hurbex::GameId, hurbex::GameInfo>>();
    const bool playerReadsFrench = hurbex::isFrench(translator.tr("app.locale"));
    const auto infoOf = [&metadata, infoCache, playerReadsFrench](const hurbex::GameId& id) {
        if (const auto it = infoCache->find(id); it != infoCache->end()) {
            return it->second;
        }
        hurbex::GameInfo info;
        if (const auto page = metadata.cached(id)) {
            info.name = page->name;
            info.description = page->description;
            info.english = playerReadsFrench && page->descriptionLang != "fr" && !page->description.empty();
            info.translated = !page->translatedFrom.empty() && !page->description.empty();
            info.genres = page->genres;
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
    // Covers made before tints existed: their tint is computed once, on the worker thread.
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
    const auto pickFile = [makePicker](hurbex::FileKind kind) { return makePicker().pickFile(kind, {}); };
    home.refresh(); // with the collections
    hurbex::GameActions gameActions;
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
    gameActions.changeCover = [&covers, &background, &home, &dispatcher, pickFile](const hurbex::GameId& id,
                                                                                  std::function<void(bool, bool)> done) {
        dispatcher.post([&covers, &background, &home, pickFile, id, done] { // after the click (see above)
        const auto picture = pickFile(hurbex::FileKind::Picture);
        if (!picture) {
            done(false, false);
            return;
        }
        auto ok = std::make_shared<bool>(false);
        background.run([&covers, id, picture, ok] { *ok = covers.importCover(id, *picture); },
                       [&home, ok, done] {
                           home.refresh(); // the cards show the new cover
                           done(true, *ok);
                       });
        });
    };
    gameActions.hasChosenCover = [&covers](const hurbex::GameId& id) { return covers.hasChosenCover(id); };
    gameActions.banner = [&covers](const hurbex::GameId& id) {
        const auto file = covers.banner(id);
        return file ? hurbex::pathToUtf8(*file) : std::string();
    };
    gameActions.tint = tintOf;
    gameActions.resetCover = [&covers, &home](const hurbex::GameId& id) {
        covers.resetCover(id);
        home.refresh();
    };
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

    if (!bench && hurbex::WelcomeViewModel::shouldShow(*app.storage)) {
        screens.show(hurbex::Screen::Welcome);
        welcome.start(); // shown before any listener could react to a change of screen
    } else {
        screens.show(hurbex::Screen::Home);
    }

    hurbex::app::GamepadInput gamepadInput(app.system, [&nav, &translator](std::string_view key, std::string_view detail) {
        std::string text = translator.tr(std::string(key));
        constexpr std::string_view mark = "{buttons}";
        if (const auto at = text.find(mark); at != std::string::npos) {
            text.replace(at, mark.size(), detail);
        }
        nav.setControllerNotice(text);
    }, keys::readGamepadBindings(settingOf(keys::kGamepadBindings))); // saved mapping, else the default one
    hurbex::app::GamepadWaker gamepadWaker([&dispatcher] { dispatcher.wake(); }); // see GamepadWaker.h
    hurbex::GamepadNavigation gamepadNavigation;
    {
        // Shows a screen from the gamepad: closes the palette first; nothing during the welcome screen.
        const auto goTo = [&screens, &palette](hurbex::Screen target) {
            if (screens.current() == hurbex::Screen::Welcome) {
                return;
            }
            if (palette.isOpen()) {
                palette.close();
            }
            screens.show(target);
        };
        hurbex::GamepadCommands commands;
        commands.menu = [context] { // same as the keyboard's menu key (the Home screen opens the game menu)
            context->ProcessKeyDown(Rml::Input::KI_APPS, 0);
            context->ProcessKeyUp(Rml::Input::KI_APPS, 0);
        };
        commands.notifications = [&screens, &notesPanel] {
            if (screens.current() != hurbex::Screen::Welcome) {
                notesPanel.toggle();
            }
        };
        commands.settings = [&screens, goTo] {
            const hurbex::Screen current = screens.current();
            goTo(current == hurbex::Screen::Settings ? hurbex::parentScreen(current) : hurbex::Screen::Settings);
        };
        commands.search = [&screens, &palette] {
            if (screens.current() == hurbex::Screen::Welcome) {
                return;
            }
            if (palette.isOpen()) {
                palette.close();
            } else {
                palette.open();
            }
        };
        commands.prevScreen = [&screens, goTo] { goTo(hurbex::adjacentTab(screens.current(), -1)); };
        commands.nextScreen = [&screens, goTo] { goTo(hurbex::adjacentTab(screens.current(), +1)); };
        commands.home = [goTo] { goTo(hurbex::Screen::Home); };
        commands.profile = [goTo] { goTo(hurbex::Screen::Profile); };
        gamepadNavigation.setCommands(std::move(commands));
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
    sessionScreen.setOnLaunchDone([&windowSleep, &sounds] {
        sounds.play("launch/sleep.ogg");
        windowSleep.sleep();
    });
    std::jthread launchTimer; // ends the launching screen; replaced (stopped) at each launch

    // Both events are published on the UI thread (play() from a click, the end through UiDispatcher).
    if (!bench) {
        app.bus.subscribe<hurbex::events::PartieCommencee>([&](const hurbex::events::PartieCommencee& e) {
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
            if (sleepPolicy.gameEnded() == hurbex::GameSleepPolicy::Action::Wake) {
                windowSleep.wake();
                sounds.play("launch/wake.ogg");
            }
            if (sleepPolicy.runningGames() == 0) {
                sounds.playMusic(kMenuMusic); // the last game ended: the menu music comes back
            }
            sessionScreen.gameEnded(e.session);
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
        bool controllerWork = false;
        // The controller drives Hurbex only while its window is in front (not a game played over it).
        if (!windowSleep.minimised() && !sleepPolicy.sleeping() && hurbex::app::ownsForegroundWindow()) {
            const hurbex::GamepadButtons buttons = gamepadInput.poll();
            controllerWork = gamepadNavigation.update(
                *context, buttons, std::chrono::steady_clock::now(), headerDoc,
                screens.document(screens.current()), [context] {
                    if (onKeyDown(context, Rml::Input::KI_ESCAPE, 0, 1.0f, true)) {
                        context->ProcessKeyDown(Rml::Input::KI_ESCAPE, 0);
                        context->ProcessKeyUp(Rml::Input::KI_ESCAPE, 0);
                    }
                });
        }
        const auto currentMinute = std::chrono::floor<std::chrono::minutes>(std::chrono::system_clock::now());
        const bool statusChanged = currentMinute != lastStatusMinute;
        if (statusChanged) {
            lastStatusMinute = currentMinute;
            updateSystemStatus();
        }
        if (!frames.needsFrame(uiWork || controllerWork ||
                                   (statusChanged && hurbex::showsHeader(screens.current())),
                               *context)) {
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
    Rml::Shutdown();
    Backend::Shutdown();
    if (SUCCEEDED(comReady)) {
        CoUninitialize();
    }
    return 0;
}
