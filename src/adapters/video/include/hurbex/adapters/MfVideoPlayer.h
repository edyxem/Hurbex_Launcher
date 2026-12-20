#pragma once
// IVideoPlayer with Media Foundation's media engine (part of Windows 8 and later): it decodes the
// video (H.264 MP4…) and its sound in sync on its own threads; each new picture is copied into a
// WIC bitmap ("frame server" mode, no window of its own) and handed to the interface as RGBA.

#include "hurbex/core/ports/IVideoPlayer.h"

#include <memory>

namespace hurbex {

class MfVideoPlayer final : public IVideoPlayer {
public:
    MfVideoPlayer();
    ~MfVideoPlayer() override;
    MfVideoPlayer(const MfVideoPlayer&) = delete;
    MfVideoPlayer& operator=(const MfVideoPlayer&) = delete;

    bool play(const std::filesystem::path& file, bool sound, int maxWidth, int maxHeight) override;
    bool nextFrame(VideoFrame& frame) override;
    [[nodiscard]] bool finished() const override;
    void stop() override;

private:
    struct State;
    std::unique_ptr<State> state_;
};

} // namespace hurbex
