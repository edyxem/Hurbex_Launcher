#pragma once
// The game picture behind Home (mockup screen LogoKeyArt, "G — chosen"): the banner of the
// selected game, in two layers that take turns. When the player moves to another game, the new
// picture fades in on the free layer while the old one fades out on the other; once faded out,
// the old layer is emptied so that its picture leaves the graphics memory.
//
// This class only decides WHICH layer does what. HomeView (RmlUi) does the fading. No RmlUi
// here, so it is unit-tested (tests/test_backdrop.cpp).

#include <array>
#include <optional>
#include <string>

namespace hurbex {

// What the view must do after BackdropLayers::show().
struct BackdropChange {
    int show = -1;    // layer (0 or 1) to fade in with `file`; -1: none
    int hide = -1;    // layer to fade out; -1: none
    std::string file; // the picture of the layer shown
};

class BackdropLayers {
public:
    // Asks for `file` behind Home ("" = no picture). Nothing to do when it is already in front.
    [[nodiscard]] BackdropChange show(const std::string& file);

    // Called at the end of a layer's fade-out. A layer that came back in front meanwhile keeps its
    // picture: nullopt. Otherwise the layer is emptied and its file is returned, to be freed.
    [[nodiscard]] std::optional<std::string> settle(int layer);

    // The layer in front (-1: no picture shown) and the picture of a layer.
    [[nodiscard]] int front() const { return front_; }
    [[nodiscard]] const std::string& file(int layer) const;

private:
    std::array<std::string, 2> files_;
    int front_ = -1; // the layer shown, or -1
    int last_ = -1;  // the layer shown last, even if hidden since (still fading out)
};

// The zone of the chosen game's picture in the Row view: how much of it shows (0 to 1) at the place
// (u, v) of the window, 0 to 1 from the left and from the top. Whole in the top right, it fades out
// toward the left (the game's name and Play) and the bottom, into the player's wallpaper.
[[nodiscard]] float zoneAlpha(float u, float v);

} // namespace hurbex
