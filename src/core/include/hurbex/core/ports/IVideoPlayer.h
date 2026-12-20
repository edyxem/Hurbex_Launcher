#pragma once
// Port: plays a short video file (the intro shown when Hurbex starts) and hands its pictures to
// the interface, which draws them. Implemented by src/adapters/video (Media Foundation, part of
// Windows: no library to ship). The sound, when asked, goes straight to the speakers.

#include <cstdint>
#include <filesystem>
#include <vector>

namespace hurbex {

// One picture of the video: 8-bit RGBA, premultiplied alpha (what RmlUi expects), row after row.
struct VideoFrame {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> rgba;
};

class IVideoPlayer {
public:
    virtual ~IVideoPlayer() = default;

    // Opens the file and starts playing it, with its sound or muted. False when it cannot be read.
    // The pictures are never bigger than maxWidth x maxHeight (the window): a 4K video costs no
    // more memory than the screen shows. 0 = the video's own size.
    virtual bool play(const std::filesystem::path& file, bool sound, int maxWidth, int maxHeight) = 0;

    // The picture to show now, when it changed since the last call (true); `frame` is reused.
    virtual bool nextFrame(VideoFrame& frame) = 0;

    // The video reached its end, or failed while playing.
    [[nodiscard]] virtual bool finished() const = 0;

    // Stops the picture and the sound (skipped by the player, or Hurbex closing).
    virtual void stop() = 0;
};

} // namespace hurbex
