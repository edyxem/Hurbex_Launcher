#pragma once
// What every part of the window (src/app/parts) shares: the modules, the threads, the screens.
// WinMain makes each of them once and lends them all through this one object, so a part says only
// what it needs besides.

#include "BackgroundQueue.h"
#include "Composition.h"
#include "StartOptions.h"
#include "hurbex/adapters/FilePicker.h"
#include "hurbex/adapters/SoundPlayer.h"
#include "hurbex/journal/Journal.h"
#include "hurbex/library/GameSettings.h"
#include "hurbex/ui/HomeView.h"
#include "hurbex/ui/HomeViewModel.h"
#include "hurbex/ui/NavViewModel.h"
#include "hurbex/ui/ScreenHost.h"
#include "hurbex/ui/Translator.h"

#include <RmlUi/Core/Context.h>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace hurbex {

inline constexpr const char* kMenuMusic = "menu.ogg"; // assets/music

struct Shell {
    App& app;
    UiDispatcher& dispatcher;
    BackgroundQueue& background;
    Journal& journal;
    const Translator& translator;
    const StartOptions& options;
    std::filesystem::path exeDir;
    Rml::Context& context;
    ScreenHost& screens;
    SoundPlayer& sounds;
    HomeViewModel& home;
    HomeView& homeView;
    NavViewModel& nav;
    GameSettings& gameSettings;

    // A document of ui/screens; null when it cannot be read.
    [[nodiscard]] Rml::ElementDocument* load(const char* file) const;
    // A saved setting, and one that is on or off (SettingValues.h).
    [[nodiscard]] std::optional<std::string> setting(std::string_view key) const;
    [[nodiscard]] bool isOn(std::string_view key, bool byDefault) const;
    [[nodiscard]] bool inFrench() const;
    // A new scan of the library, then Home shows it; `done` comes after.
    void rescan(std::function<void()> done = {}) const;

    // Windows' "Open" and "Save as" windows run their own message loop: never open one inside an
    // RmlUi event (a click), RmlUi would get new events while still handling the click and crash.
    // `ask` runs right after the click, with those windows ready (owned by Hurbex's own window).
    void afterClick(std::function<void(FilePicker&)> ask) const;
};

} // namespace hurbex
