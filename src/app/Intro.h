#pragma once
// The intro video (assets/video/intro.mp4), played full screen when Hurbex starts, before the
// logo (Splash.h). Any press skips it: a key, a click, or A, B, Start or View on a controller.
// It can be turned off in Settings ("Intro video"); its sound follows "Interface sounds".
//
// It blocks, like the logo: nothing else is loaded yet. A video that cannot be played (missing
// file, no decoder) or that stops giving pictures ends it at once: Hurbex still starts.

#include "hurbex/core/ports/IVideoPlayer.h"

#include <filesystem>
#include <string>

namespace Rml {
class Context;
}

namespace hurbex::app {

// Returns false when the window was closed during the intro (Hurbex must then quit).
bool playIntro(Rml::Context& context, const std::string& screenFile, const std::filesystem::path& video, bool sound,
               IVideoPlayer& player);

} // namespace hurbex::app
