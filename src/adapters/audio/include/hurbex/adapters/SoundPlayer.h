#pragma once
// Sons d'interface (assets/sfx) avec miniaudio. Désactivables dans les Paramètres.

#include <filesystem>
#include <memory>
#include <string>
#include <thread>

namespace hurbex {

// Windows takes about 0.4 s to open the audio device: a thread does it, so that the window does not
// wait. Until it is ready play() does nothing; the volume and the music asked for are kept and
// applied then. The other functions are called from one thread only (the UI's).
class SoundPlayer {
public:
    // sfxDir: assets/sfx (short sounds). musicDir: assets/music (long tracks, streamed).
    explicit SoundPlayer(std::filesystem::path sfxDir, std::filesystem::path musicDir = {});
    ~SoundPlayer();
    SoundPlayer(const SoundPlayer&) = delete;
    SoundPlayer& operator=(const SoundPlayer&) = delete;

    // name : chemin relatif dans assets/sfx, ex. "ui/tap.wav" (.wav or .ogg). Ne bloque jamais.
    void play(const std::string& name);
    // Decodes a sound into memory (play() does it the first time). False if missing or unreadable.
    bool load(const std::string& name);
    void setEnabled(bool enabled) { enabled_ = enabled; }
    void setVolume(float volume); // 0..1
    [[nodiscard]] bool isEnabled() const { return enabled_; }
    // False when Windows has no audio device: play() then does nothing.
    [[nodiscard]] bool isReady() const;
    void waitUntilOpened(); // the device is open, or there is none (tests)

    // Background music: one track at a time, looped, streamed from disk (never fully decoded in
    // memory) and faded in. name: path relative to assets/music, e.g. "menu.ogg". Does nothing when
    // music is off, there is no audio device or the file is missing. The master volume
    // (setVolume) applies to the music too.
    void playMusic(const std::string& name);
    // Stops and releases the track (the stream is freed: used while a game runs).
    void stopMusic();
    // Music on/off (Settings). Turning it off stops the track.
    void setMusicEnabled(bool enabled);
    [[nodiscard]] bool isMusicEnabled() const { return musicEnabled_; }

private:
    struct Engine;
    void startMusic(const std::string& name); // engine_->mutex is held

    std::unique_ptr<Engine> engine_;
    std::filesystem::path dir_;
    std::filesystem::path musicDir_;
    bool enabled_ = true;
    bool musicEnabled_ = true;
    std::jthread opener_; // last: it uses everything above
};

} // namespace hurbex
