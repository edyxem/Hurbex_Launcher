// Where Hurbex starts.
// 1. Opens the window (RmlUi's Win32 + Direct3D 11 backend).
// 2. Puts the modules together (Composition.cpp), then the parts of the window (parts/), one per
//    subject. Each one gets what they all share (Shell.h) and the other parts it works with.
// 3. Loop: waits for a Windows event (0 % CPU at rest), updates, draws.
//
// The order counts: a part is made after the ones it uses, a screen is loaded after its view-model,
// and at the end everything goes away in the opposite order.

#include "BackgroundQueue.h"
#include "Bench.h"
#include "Composition.h"
#include "FrameScheduler.h"
#include "OpenLibrary.h"
#include "Shell.h"
#include "Shortcuts.h"
#include "Splash.h"
#include "StartOptions.h"
#include "UiDispatcher.h"
#include "WindowSleep.h"
#include "hurbex/adapters/AppPaths.h"
#include "hurbex/adapters/SingleInstance.h"
#include "hurbex/adapters/SoundPlayer.h"
#include "hurbex/core/Events.h"
#include "hurbex/core/Utf8Path.h"
#include "hurbex/export/DataErase.h"
#include "hurbex/journal/Journal.h"
#include "hurbex/journal/JournalEvents.h"
#include "hurbex/library/GameSettings.h"
#include "hurbex/ui/GameSleep.h"
#include "hurbex/ui/HomeView.h"
#include "hurbex/ui/HomeViewModel.h"
#include "hurbex/ui/InterfaceSize.h"
#include "hurbex/ui/Motion.h"
#include "hurbex/ui/NavViewModel.h"
#include "hurbex/ui/PlatformsViewModel.h"
#include "hurbex/ui/RoundedPicture.h"
#include "hurbex/ui/ScreenHost.h"
#include "hurbex/ui/SettingValues.h"
#include "hurbex/ui/StatsViewModel.h"
#include "hurbex/ui/TranslatingSystemInterface.h"
#include "hurbex/ui/Translator.h"
#include "parts/ControllersPart.h"
#include "parts/CoversPart.h"
#include "parts/FriendsPart.h"
#include "parts/GamePart.h"
#include "parts/NewsPart.h"
#include "parts/OnlineServices.h"
#include "parts/PalettePart.h"
#include "parts/PhotosPart.h"
#include "parts/PlayPart.h"
#include "parts/ProfilePart.h"
#include "parts/SettingsPart.h"
#include "parts/UpdatesPart.h"
#include "parts/WelcomePart.h"
#include "parts/WindowBarPart.h"

#include <RmlUi/Core.h>
#include <RmlUi_Backend.h>
#include <array>
#include <chrono>
#include <filesystem>
#include <memory>
#include <objbase.h>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <windows.h>

namespace {

constexpr int kWidth = 1280;
constexpr int kHeight = 800;
constexpr std::string_view kStopped = "hurbex.stopped"; // last line of the journal after a clean stop

// "Animation effects" switched off in Windows (Accessibility > Visual effects): the player's
// choice for every program, used until Hurbex's own "animations" setting is chosen.
bool windowsAnimationsOff() {
    BOOL on = TRUE;
    return SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &on, 0) != FALSE && on == FALSE;
}

// The fonts (assets/fonts, OFL licence).
void loadFonts(const std::filesystem::path& folder) {
    constexpr std::array kFonts = {"Anybody-Expanded-ExtraBold.ttf",
                                   "Anybody-Expanded-SemiBold.ttf",
                                   "Rubik-Regular.ttf",
                                   "Rubik-Medium.ttf",
                                   "Rubik-SemiBold.ttf",
                                   "Oxanium-Medium.ttf",
                                   "Oxanium-Bold.ttf"};
    for (const char* font : kFonts) {
        Rml::LoadFontFace((folder / font).string(), std::string_view(font) == "Rubik-Regular.ttf");
    }
}

// How the player left Home: the view (V), the picture behind it, the info panel (I, L3).
void restoreHome(const hurbex::Shell& shell) {
    namespace keys = hurbex::settings;
    hurbex::App& app = shell.app;
    hurbex::HomeViewModel& home = shell.home;
    home.setBackdropEnabled(shell.isOn(keys::kHomeBackdrop, true));
    // The benchmark: always the carousel, or the view asked with --view=.
    home.setHomeView(shell.options.bench ? shell.options.benchView
                                         : shell.setting(keys::kHomeView).value_or(""));
    home.setHomeViewSaver(
        [&app](const std::string& key) { app.storage->setSetting(std::string(keys::kHomeView), key); });
    shell.homeView.setOnShelfRoom([&home](int room) { home.setShelfRoom(room); });
    home.setSheetShown(shell.isOn(keys::kHomeSheet, true));
    home.setSheetSaver([&app](bool shown) {
        app.storage->setSetting(std::string(keys::kHomeSheet), keys::writeSwitch(shown));
    });
}

// Benchmark (Bench.h): the carousel goes right to the last game, then back to the first, etc.
std::unique_ptr<hurbex::Bench> startBench(const hurbex::Shell& shell, hurbex::WindowSleep& window,
                                          std::function<void()> quit) {
    hurbex::Bench::Options options;
    options.outputDir = shell.options.benchOut.value_or((hurbex::paths::dataDir() / "bench").string());
    if (shell.options.benchShort) {
        options.moving = std::chrono::seconds(5);
        options.idle = std::chrono::seconds(4);
        options.asleep = std::chrono::seconds(8);
    }
    if (shell.options.benchAsleep) {
        options.asleep = std::chrono::seconds(*shell.options.benchAsleep);
    }
    int direction = 1;
    hurbex::Bench::Actions actions;
    actions.step = [&home = shell.home, direction]() mutable {
        const int next = home.selectedIndex() + direction;
        if (next < 0 || next >= home.gameCount()) {
            direction = -direction;
        }
        home.moveSelection(direction);
    };
    actions.sleep = [&window] { window.sleep(); };
    actions.wake = [&window] { window.wake(); };
    actions.quit = std::move(quit);
    auto bench = std::make_unique<hurbex::Bench>(shell.dispatcher, options, std::move(actions));
    bench->start();
    return bench;
}

} // namespace

int APIENTRY WinMain(HINSTANCE, HINSTANCE, char* commandLine, int) {
    const hurbex::StartOptions options = hurbex::readStartOptions(commandLine != nullptr ? commandLine : "");
    hurbex::SingleInstance instance(hurbex::pathFromUtf8(options.trialFolder).wstring());
    if (!instance.isFirst()) {
        instance.callFirst(options.openedLink); // Hurbex is already open: it comes to the front
        return 0;
    }
    if (!options.trialFolder.empty()) {
        hurbex::paths::useDataDir(hurbex::paths::dataDir() / "trials" /
                                  hurbex::pathFromUtf8(options.trialFolder));
    }

    const auto startTime = std::chrono::steady_clock::now(); // for the "first frame < 1 s" budget
    const auto exeDir = hurbex::paths::executableDir();
    // "Delete all my data" was asked last time: done now, before the database opens (DataErase.h).
    hurbex::eraseIfAsked(hurbex::paths::dataDir());
    hurbex::eraseDemoIfAsked(hurbex::paths::dataDir());
    hurbex::UiDispatcher dispatcher;
    // The technical journal (services/journal): hurbex.log, demo.log… beside the database.
    const auto databaseFile = hurbex::App::databaseFile(options.mode);
    auto journalFile = databaseFile;
    journalFile.replace_extension(".log");
    const auto lastThing = hurbex::Journal::lastThing(journalFile);
    hurbex::Journal journal(journalFile);
    if (!lastThing.empty() && lastThing != kStopped) {
        journal.write("hurbex.previous_stop", "clean=no"); // a crash, killed, or the PC turned off
    }
    journal.write("hurbex.started", "version=" HURBEX_VERSION);
    const auto appHolder = hurbex::openApp(dispatcher, options.mode, exeDir, journal);
    if (!appHolder) {
        return 1;
    }
    hurbex::App& app = *appHolder;
    const hurbex::JournalEvents journalEvents(journal, app.bus);

    hurbex::Translator translator;
    const std::string lang = app.storage->setting("language").value_or(hurbex::defaultLanguage());
    translator.load(exeDir / "ui" / "i18n" / (lang + ".json"));

    // COM on the UI thread (single-threaded apartment): the Windows shell needs it to open links
    // and folders reliably, and the "Open" windows use it too.
    const HRESULT comReady = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (!Backend::Initialize("Hurbex", kWidth, kHeight, true)) {
        return 1;
    }
    // Full screen, without the Windows title bar (Hurbex's own comes down from the top,
    // windowbar.rml), or the simple window if the player chose it last time.
    if (options.windowed) {
        ShowWindow(GetActiveWindow(), SW_RESTORE);
    } else {
        Backend::SetFullScreen(app.storage->setting(std::string(hurbex::kFullScreenKey)).value_or("1") !=
                               "0");
    }
    hurbex::TranslatingSystemInterface systemInterface(*Backend::GetSystemInterface(), translator);
    Rml::SetSystemInterface(&systemInterface);
    Rml::SetRenderInterface(Backend::GetRenderInterface());
    Rml::Initialise();
    hurbex::registerRoundedPicture();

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
    applyInterfaceSize(
        options.bench
            ? hurbex::InterfaceSize::Normal
            : hurbex::parseInterfaceSize(
                  app.storage->setting(std::string(hurbex::kInterfaceSizeSettingKey)).value_or("")));

    // Start-up screen (Splash.h): the logo on black right away, while the rest loads. It needs
    // no font, so it comes before them. Not in the benchmark (its first frame is the home screen).
    const auto savedAnimations =
        hurbex::parseAnimationLevel(app.storage->setting(std::string(hurbex::kAnimationSettingKey))
                                        .value_or(windowsAnimationsOff() ? "none" : "full"));
    hurbex::Splash splash;
    if (!options.bench) {
        splash.show(*context, (exeDir / "ui" / "screens" / "splash.rml").string(), savedAnimations);
    }
    loadFonts(exeDir / "assets" / "fonts");

    // MVVM: a view-model is made BEFORE the screen that uses it is loaded.
    // Platforms the player left out of the library (Platforms screen), before the first list.
    hurbex::PlatformsViewModel::applyExcluded(*app.library, *app.storage);
    hurbex::HomeViewModel home(*app.library, *app.launch, *app.sessions, translator);
    home.setAnimationLevel(savedAnimations);
    if (options.bench) {
        home.setAnimationLevel(hurbex::AnimationLevel::Full); // always measure the full effects (not saved)
    }
    // Entrances of screens and panels, cascades (mockup screen Animations).
    hurbex::Motion motion;
    motion.setLevel(home.animationLevel());
    home.bind(*context);
    hurbex::shortcuts() = {&home, app.storage.get(), false};
    // One place applies the "animations" setting everywhere (Settings, welcome, F11).
    const auto applyAnimations = [&home, &motion, context](hurbex::AnimationLevel level) {
        home.setAnimationLevel(level);
        motion.setLevel(level);
        motion.applyClasses(*context);
    };
    hurbex::shortcuts().applyAnimations = applyAnimations;
    app.bus.subscribe<hurbex::events::PartieTerminee>(
        [&home](const hurbex::events::PartieTerminee&) { home.gameEnded(); });
    app.bus.subscribe<hurbex::events::PartieRetrouvee>(
        [&home](const hurbex::events::PartieRetrouvee&) { home.refresh(); });

    Rml::ElementDocument* doc = context->LoadDocument((exeDir / "ui" / "screens" / "home.rml").string());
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
    sounds.setEnabled(!options.bench && keys::readSwitch(settingOf(keys::kSounds), true));
    sounds.setVolume(static_cast<float>(keys::readVolume(settingOf(keys::kVolume))) / 100.0F);
    // Menu background music (assets/music/menu.ogg, streamed, looped). Setting "ui.music". Never in
    // the benchmark; the track stops while a game runs and comes back after the last one.
    sounds.setMusicEnabled(keys::kMenuMusicOffered && !options.bench &&
                           keys::readSwitch(settingOf(keys::kMusic), keys::kMusicOnByDefault));
    sounds.playMusic(hurbex::kMenuMusic);
    app.launch->setSettings(
        {.closeLauncherAfterGame = keys::readSwitch(settingOf(keys::kCloseLauncher), true)});
    const auto playSound = [&sounds](const char* name) { sounds.play(name); };
    home.setSound(playSound);

    // Navigation: the header is its own document, every screen another one (ScreenHost.h).
    hurbex::ScreenHost screens(nullptr);
    screens.setMotion(&motion);
    hurbex::NavViewModel nav(screens, translator);
    hurbex::GameSettings gameSettings(*app.storage);
    hurbex::BackgroundQueue background(dispatcher);
    const hurbex::Shell shell{app,      dispatcher, background, journal, translator, options, exeDir,
                              *context, screens,    sounds,     home,    homeView,   nav,     gameSettings};

    hurbex::OnlineServices online(app, dispatcher, journal, translator, options, exeDir);
    hurbex::PhotosPart photos(shell, online);
    nav.setFriendsOffered(online.friends != nullptr);
    nav.bind(*context);
    photos.mine.bind(*context, "nav"); // in the model of the header: after it
    screens.setHeader(shell.load("header.rml"));
    screens.add(hurbex::Screen::Home, doc);
    screens.onScreenChanged([&sounds](hurbex::Screen) { sounds.play("ui/enter.wav"); });

    if (options.mode == hurbex::LibraryMode::Real) {
        background.run([databaseFile, &journal] { hurbex::makeDailyCopy(databaseFile, journal); }, [] {});
    }
    home.setNavigator(&screens);
    home.setGameSettings(&gameSettings);
    home.setStorage(app.storage.get());
    home.setOpenFolder([&app](const std::filesystem::path& folder) { app.system.openFolder(folder); });
    hurbex::CoversPart covers(shell, online.config);
    restoreHome(shell);
    covers.start();
    home.refresh(); // the cards were built before the covers, the storage and the collections were known

    hurbex::GamePart game(shell, covers);
    covers.retryUnreadable(systemInterface, [&home, &game] {
        home.refresh();
        game.page.refresh();
    });

    // Statistics screen: recomputed each time it is shown (sessions may have changed).
    hurbex::StatsViewModel statsPage(*app.storage, *app.library, translator);
    statsPage.setNavigator(&screens);
    statsPage.setLookups({
        .cover = covers.coverOf,
        .softCover = [&covers, &statsPage](const hurbex::GameId& id) {
            return covers.softCoverOf(id, [&statsPage] { statsPage.showGames(); });
        },
        .tint = covers.tintOf,
        .name = [&covers](const hurbex::GameId& id) { return covers.infoOf(id).name; },
    });
    statsPage.bind(*context);
    screens.add(hurbex::Screen::Stats, shell.load("stats.rml"));
    screens.onScreenChanged([&statsPage](hurbex::Screen s) {
        if (s == hurbex::Screen::Stats) {
            statsPage.refresh();
        }
    });

    hurbex::FriendsPart friends(shell, online, covers, photos, game);
    hurbex::shortcuts().closeFriendsPanel = [&friends] { return friends.closePanel(); };
    hurbex::ProfilePart profile(shell, covers, photos);
    hurbex::NewsPart news(shell, online, friends);

    // Sleep during a game (GameSleep.h); switched on/off in Settings > Game.
    hurbex::GameSleepPolicy sleepPolicy(!options.bench && shell.isOn(keys::kSleep, true));
    hurbex::SettingsPart settings(shell, online, photos,
                                  {applyAnimations, applyInterfaceSize, sleepPolicy, journalFile});
    friends.setOpenAccount([&settings] { settings.openSection("account"); });
    hurbex::WelcomePart welcome(shell, online, photos, profile, settings);
    hurbex::PalettePart palette(shell, covers, online.friends != nullptr);
    hurbex::shortcuts().palette = &palette.model;
    hurbex::shortcuts().navigator = &screens;
    hurbex::shortcuts().launch = app.launch.get();
    std::optional<hurbex::WindowBarPart> windowBar;
    if (!options.windowed) {
        windowBar.emplace(shell);
    }

    if (!options.bench && hurbex::WelcomeViewModel::shouldShow(*app.storage)) {
        screens.show(hurbex::Screen::Welcome);
        welcome.page.start(); // shown before any listener could react to a change of screen
    } else {
        screens.show(hurbex::Screen::Home);
    }

    // After every scan, whoever asked for it: the covers of new games, and the counts of the
    // Settings screen (it may be open while its "Scan" button works).
    app.afterEveryScan = [&covers, &settings] {
        covers.fetch();
        settings.page.libraryChanged();
    };
    // The platforms are scanned in the background: the screen does not wait.
    if (shell.isOn(keys::kScanOnStart, true)) {
        shell.rescan();
    }
    app.watchLocalFolders([&home, &settings] {
        home.refresh();
        settings.page.libraryChanged();
    });

    // Render on demand (FrameScheduler.h): no frame is drawn while nothing moves.
    hurbex::FrameScheduler frames;
    Rml::Element* frameCounter = doc->GetElementById("frame-counter");
    const std::string framesLabel = translator.tr("debug.frames");
    bool running = true;
    const auto quit = [&running] { running = false; };
    hurbex::UpdatesPart updates(shell, covers.network, online, settings, lang, quit);

    hurbex::WindowSleep windowSleep(frames.window());
    news.followFriends(windowSleep);
    friends.followOnline(photos, profile.page, windowSleep);
    hurbex::ControllersPart controllers(shell, palette.model, news.panel, friends, frames.window());
    // A game cut by the last shutdown: counted and its saves copied, or followed again. Once everything
    // that listens is there, and before PlayPart: it looks for the games started without Hurbex.
    app.recoverOpenSessions();
    hurbex::PlayPart play(shell, covers, game, profile.page, controllers, windowSleep, sleepPolicy);
    std::unique_ptr<hurbex::Bench> benchmark;
    if (options.bench) {
        benchmark = startBench(shell, windowSleep, quit);
    } else {
        friends.openLink(options.openedLink); // the link that started Hurbex, if any
        instance.onCalled([&](const std::string& link) {
            dispatcher.post([&, link] {
                windowSleep.wake();
#ifdef HURBEX_WITH_SOCIAL
                online.accounts.answerDiscord(link); // back from Discord's page; nothing for any other link
#endif
                friends.openLink(link);
            });
        });
    }

    motion.applyClasses(*context); // every document is loaded now
    splash.finish();               // Hurbex is ready: the logo fades out above the first screen
    bool wasMinimised = false;
    int graphicsRefused = 0;
    while (running) {
        // power_save = true: the loop sleeps as long as nothing happens (0 % CPU).
        running = Backend::ProcessEvents(context, &hurbex::onKeyDown, true);
        const bool uiWork = dispatcher.drain(); // may set running = false (end of the benchmark)
        if (settings.closeToErase()) {
            break; // the data is deleted at the next start, once the database is closed
        }
        if (!frames.needsFrame(uiWork, *context)) {
            continue; // woke up for nothing (backend timer): nothing to draw
        }
        if (windowSleep.minimised()) {
            // Minimised: keep the data and the animations up to date, but draw nothing
            // (no GPU work). The window shown again sends messages: a frame is drawn then.
            if (!wasMinimised) {
                play.windowMinimised();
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
        // Closed during a game (WindowSleep); already open the rest of the time.
        if (!Backend::OpenGraphics()) {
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
            news.windowShown();
            friends.windowShown();
        }
        play.windowShown();
        if (frameCounter != nullptr) {
            const bool shown = hurbex::shortcuts().showFrameCounter;
            frameCounter->SetClass("visible", shown);
            if (shown) {
                frameCounter->SetInnerRML(framesLabel + " " + std::to_string(frames.framesDrawn() + 1));
            }
        }
        context->Update();
        homeView.afterUpdate();
        friends.afterUpdate();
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
    friends.detach();
    systemInterface.setOnTextureFailed({}); // no retry scheduled while RmlUi shuts down
    news.detach();
    hurbex::shortcuts() = {};
    if (windowBar) {
        windowBar->detach(); // nothing posted about a document RmlUi is about to destroy
    }
    Rml::Shutdown();
    Backend::Shutdown();
    // The window is gone; everything else is still there. The threads that work for the services
    // stop now: what is declared after them is destroyed first, and they would use it once gone.
    background.stop();
    covers.network.stop();
    if (SUCCEEDED(comReady)) {
        CoUninitialize();
    }
    journal.write(kStopped);
    return 0;
}
