#include "hurbex/ui/Backdrop.h"

#include <algorithm>

namespace hurbex {

BackdropChange BackdropLayers::show(const std::string& file) {
    BackdropChange change;
    if (front_ >= 0 && files_[static_cast<std::size_t>(front_)] == file) {
        return change; // already in front
    }
    if (file.empty()) {
        change.hide = front_; // -1 when nothing is shown
        front_ = -1;
        return change;
    }
    // The layer that already holds this picture (it is fading out): it simply comes back.
    // Otherwise the layer that was not used last, so that a fade-out is never cut short.
    int target = -1;
    for (int layer = 0; layer < 2; ++layer) {
        if (files_[static_cast<std::size_t>(layer)] == file) {
            target = layer;
        }
    }
    if (target < 0) {
        target = last_ == 0 ? 1 : 0;
    }
    change.show = target;
    change.hide = front_;
    change.file = file;
    files_[static_cast<std::size_t>(target)] = file;
    front_ = target;
    last_ = target;
    return change;
}

std::optional<std::string> BackdropLayers::settle(int layer) {
    if (layer < 0 || layer > 1 || layer == front_) {
        return std::nullopt;
    }
    std::string freed;
    freed.swap(files_[static_cast<std::size_t>(layer)]);
    return freed;
}

const std::string& BackdropLayers::file(int layer) const {
    static const std::string none;
    return layer == 0 || layer == 1 ? files_[static_cast<std::size_t>(layer)] : none;
}

float zoneAlpha(float u, float v) {
    const auto smoothstep = [](float from, float to, float x) {
        const float s = std::clamp((x - from) / (to - from), 0.0F, 1.0F);
        return s * s * (3.0F - 2.0F * s);
    };
    return smoothstep(0.18F, 0.58F, u) * (1.0F - smoothstep(0.45F, 0.95F, v));
}

} // namespace hurbex
