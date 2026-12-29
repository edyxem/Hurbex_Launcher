// miniaudio est une bibliothèque « un seul fichier » : son code est compilé ici, une seule fois.
// The sounds are .ogg (Vorbis): miniaudio decodes them with stb_vorbis (part of vcpkg's "stb",
// already a dependency). Recipe from the miniaudio documentation: stb_vorbis header first,
// miniaudio implementation, then the stb_vorbis implementation.
#if defined(_MSC_VER)
// Warnings that MSVC reports late (at code generation) for stb_vorbis's functions, so they
// escape the push/pop below: off for this file only. Third-party code, not ours.
#  pragma warning(disable : 4701 4703)
#  pragma warning(push, 0) // third-party code: its warnings are not ours (/W4 /WX)
#endif
#define STB_VORBIS_HEADER_ONLY
#include <stb_vorbis.c>
#define MINIAUDIO_IMPLEMENTATION
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#include <miniaudio.h>
#if defined(_MSC_VER)
#  pragma warning(pop)
#endif

#include "hurbex/adapters/SoundPlayer.h"

#include <condition_variable>
#include <map>
#include <mutex>
#include <string>

namespace hurbex {

struct SoundPlayer::Engine {
    ma_engine engine{};
    // The thread that opens the device also closes it (Windows counts per thread): it waits in
    // between. The mutex guards everything below.
    mutable std::mutex mutex;
    std::condition_variable_any opened, closing;
    bool done = false; // the device was tried
    bool ok = false;   // …and it is open
    float volume = 1.0F;
    std::string wantedMusic; // asked for before the device was open
    // Sons déjà chargés (décodés en mémoire une fois, rejoués sans relire le disque).
    std::map<std::string, std::unique_ptr<ma_sound>> sounds;
    // The background track, streamed (MA_SOUND_FLAG_STREAM), null when nothing plays.
    std::unique_ptr<ma_sound> music;
    std::string musicName;
};

namespace {
constexpr float kMusicGain = 0.35F;         // the music stays well under the interface sounds
constexpr ma_uint64 kMusicFadeInMs = 2000;  // soft start

// miniaudio 0.11.25 reads memory it has just freed when a file cannot be opened (found by
// AddressSanitizer, miniaudio.h: ma_resource_manager_data_buffer_init_ex, "done:" block). So a
// missing file never reaches miniaudio: we check it first.
bool fileExists(const std::filesystem::path& path) {
    std::error_code error;
    return std::filesystem::is_regular_file(path, error);
}
} // namespace

SoundPlayer::SoundPlayer(std::filesystem::path sfxDir, std::filesystem::path musicDir)
    : engine_(std::make_unique<Engine>()), dir_(std::move(sfxDir)), musicDir_(std::move(musicDir)) {
    opener_ = std::jthread([this](const std::stop_token& stop) {
        Engine& e = *engine_;
        const bool ok = ma_engine_init(nullptr, &e.engine) == MA_SUCCESS; // slow: without the mutex
        std::unique_lock lock(e.mutex);
        e.ok = ok;
        e.done = true;
        if (ok) {
            ma_engine_set_volume(&e.engine, e.volume);
            if (!e.wantedMusic.empty()) {
                startMusic(e.wantedMusic);
            }
        }
        e.opened.notify_all();
        e.closing.wait(lock, stop, [] { return false; }); // until the player goes away
        if (ok) {
            ma_engine_uninit(&e.engine);
        }
    });
}

SoundPlayer::~SoundPlayer() {
    waitUntilOpened();
    stopMusic(); // before the engine goes away
    for (auto& [name, sound] : engine_->sounds) {
        ma_sound_uninit(sound.get());
    }
    opener_.request_stop();
    opener_.join();
}

void SoundPlayer::waitUntilOpened() {
    std::unique_lock lock(engine_->mutex);
    engine_->opened.wait(lock, [this] { return engine_->done; });
}

bool SoundPlayer::load(const std::string& name) {
    if (!isReady()) {
        return false;
    }
    if (engine_->sounds.contains(name)) {
        return true;
    }
    if (!fileExists(dir_ / name)) {
        return false; // son manquant : on ne bloque jamais l'interface pour ça
    }
    auto sound = std::make_unique<ma_sound>();
    const std::wstring path = (dir_ / name).wstring();
    if (ma_sound_init_from_file_w(&engine_->engine, path.c_str(), MA_SOUND_FLAG_DECODE, nullptr, nullptr,
                                  sound.get()) != MA_SUCCESS) {
        return false; // son manquant : on ne bloque jamais l'interface pour ça
    }
    engine_->sounds.emplace(name, std::move(sound));
    return true;
}

void SoundPlayer::play(const std::string& name) {
    if (!enabled_ || !load(name)) {
        return;
    }
    ma_sound* sound = engine_->sounds[name].get();
    ma_sound_seek_to_pcm_frame(sound, 0);
    ma_sound_start(sound);
}

void SoundPlayer::setVolume(float volume) {
    const std::scoped_lock lock(engine_->mutex);
    engine_->volume = volume;
    if (engine_->ok) {
        ma_engine_set_volume(&engine_->engine, volume);
    }
}

bool SoundPlayer::isReady() const {
    const std::scoped_lock lock(engine_->mutex);
    return engine_->ok;
}

void SoundPlayer::playMusic(const std::string& name) {
    if (!musicEnabled_ || musicDir_.empty()) {
        return;
    }
    {
        const std::scoped_lock lock(engine_->mutex);
        if (engine_->music && engine_->musicName == name) {
            return; // already playing this track
        }
    }
    stopMusic();
    const std::scoped_lock lock(engine_->mutex);
    if (engine_->ok) {
        startMusic(name);
    } else {
        engine_->wantedMusic = name;
    }
}

void SoundPlayer::startMusic(const std::string& name) {
    if (!fileExists(musicDir_ / name)) {
        return; // no music file (yet): silence, never an error on screen
    }
    auto track = std::make_unique<ma_sound>();
    const std::wstring path = (musicDir_ / name).wstring();
    if (ma_sound_init_from_file_w(&engine_->engine, path.c_str(), MA_SOUND_FLAG_STREAM, nullptr, nullptr,
                                  track.get()) != MA_SUCCESS) {
        return; // no music file (yet): silence, never an error on screen
    }
    ma_sound_set_looping(track.get(), MA_TRUE);
    ma_sound_set_volume(track.get(), kMusicGain);
    ma_sound_set_fade_in_milliseconds(track.get(), 0.0F, 1.0F, kMusicFadeInMs);
    ma_sound_start(track.get());
    engine_->music = std::move(track);
    engine_->musicName = name;
}

void SoundPlayer::stopMusic() {
    const std::scoped_lock lock(engine_->mutex);
    engine_->wantedMusic.clear();
    if (!engine_->music) {
        return;
    }
    ma_sound_stop(engine_->music.get());
    ma_sound_uninit(engine_->music.get());
    engine_->music.reset();
    engine_->musicName.clear();
}

void SoundPlayer::setMusicEnabled(bool enabled) {
    musicEnabled_ = enabled;
    if (!enabled) {
        stopMusic();
    }
}

} // namespace hurbex

// stb_vorbis implementation, last: it defines short macros that must not leak into the code above.
#if defined(_MSC_VER)
#  pragma warning(push, 0)
#endif
#undef STB_VORBIS_HEADER_ONLY
#include <stb_vorbis.c>
#if defined(_MSC_VER)
#  pragma warning(pop)
#endif
