// The UI sounds of assets/sfx (Vorbis .ogg and PCM .wav) can be decoded by miniaudio.
// Skipped when the PC (or the CI machine) has no audio device.
#include "hurbex/adapters/SoundPlayer.h"

#include <catch2/catch_test_macros.hpp>

#include <array>

#ifndef HURBEX_SOURCE_DIR
#  error "HURBEX_SOURCE_DIR must be defined by tests/CMakeLists.txt"
#endif

TEST_CASE("Sounds: every UI sound can be decoded") {
    hurbex::SoundPlayer player(std::filesystem::path(HURBEX_SOURCE_DIR) / "assets" / "sfx");
    player.waitUntilOpened();
    if (!player.isReady()) {
        SKIP("no audio device on this machine");
    }
    // Every sound the code plays (grep "\.wav\|\.ogg" in src).
    constexpr std::array kSounds = {"ui/move.wav",      "ui/move-2.wav",   "ui/tap.wav",       "ui/switch.wav",
                                    "ui/enter.wav",     "ui/deny.wav",     "ui/arrange.wav",   "ui/dice.wav",
                                    "ui/saved.wav",     "ui/back.ogg",     "ui/open.ogg",      "ui/close.ogg",
                                    "launch/chime.wav", "launch/sleep.ogg", "launch/wake.ogg", "notify/badge.wav",
                                    "notify/ping.wav"};
    for (const char* name : kSounds) {
        INFO(name);
        CHECK(player.load(name));
    }
    CHECK_FALSE(player.load("ui/does-not-exist.ogg"));
}

TEST_CASE("Sounds: a player used and closed at once, before the audio device is open") {
    for (int i = 0; i < 3; ++i) {
        hurbex::SoundPlayer player(std::filesystem::path(HURBEX_SOURCE_DIR) / "assets" / "sfx",
                                   std::filesystem::path(HURBEX_SOURCE_DIR) / "assets" / "sfx");
        player.setVolume(0.0F); // silent
        player.play("ui/tap.wav");
        player.playMusic("ui/back.ogg");
        if (i == 1) {
            player.stopMusic();
        }
    }
}
