// Tests of the game picture behind Home (src/ui/logic/Backdrop.cpp): two layers take turns
// so that one picture fades out while the next fades in.
#include "hurbex/ui/Backdrop.h"

#include <catch2/catch_test_macros.hpp>

using namespace hurbex;

TEST_CASE("Backdrop: the first picture goes on the first layer, nothing to hide") {
    BackdropLayers layers;
    const BackdropChange change = layers.show("a.tga");
    CHECK(change.show == 0);
    CHECK(change.hide == -1);
    CHECK(change.file == "a.tga");
    CHECK(layers.front() == 0);
}

TEST_CASE("Backdrop: the same picture again changes nothing") {
    BackdropLayers layers;
    (void)layers.show("a.tga");
    const BackdropChange change = layers.show("a.tga");
    CHECK(change.show == -1);
    CHECK(change.hide == -1);
}

TEST_CASE("Backdrop: a new picture goes on the other layer, the old one fades out") {
    BackdropLayers layers;
    (void)layers.show("a.tga");
    const BackdropChange change = layers.show("b.tga");
    CHECK(change.show == 1);
    CHECK(change.hide == 0);
    CHECK(layers.front() == 1);
    // Once faded out, the old layer is emptied and its picture can leave the graphics memory.
    CHECK(layers.settle(0) == std::optional<std::string>("a.tga"));
    CHECK(layers.file(0).empty());
}

TEST_CASE("Backdrop: no picture hides the one shown") {
    BackdropLayers layers;
    (void)layers.show("a.tga");
    const BackdropChange change = layers.show("");
    CHECK(change.show == -1);
    CHECK(change.hide == 0);
    CHECK(layers.front() == -1);
    CHECK(layers.settle(0) == std::optional<std::string>("a.tga"));
    // Still no picture: nothing more to do.
    CHECK(layers.show("").hide == -1);
}

TEST_CASE("Backdrop: quick moves keep the picture in front and free only the others") {
    BackdropLayers layers;
    (void)layers.show("a.tga"); // layer 0
    (void)layers.show("b.tga"); // layer 1, layer 0 fading out
    (void)layers.show("c.tga"); // layer 0 again, layer 1 fading out
    // The end of the first fade-out finds layer 0 in front again: it keeps its new picture.
    CHECK_FALSE(layers.settle(0).has_value());
    CHECK(layers.file(0) == "c.tga");
    CHECK(layers.settle(1) == std::optional<std::string>("b.tga"));
}

TEST_CASE("Backdrop: going back to the picture that is fading out reuses its layer") {
    BackdropLayers layers;
    (void)layers.show("a.tga"); // layer 0
    (void)layers.show("b.tga"); // layer 1
    const BackdropChange change = layers.show("a.tga");
    CHECK(change.show == 0);
    CHECK(change.hide == 1);
    // A picture still in front is never freed, even from the other layer's end of fade.
    (void)layers.show("b.tga"); // layer 1 in front with b, layer 0 fading out with a
    (void)layers.show("b.tga");
    CHECK(layers.settle(0) == std::optional<std::string>("a.tga"));
}

TEST_CASE("Backdrop: after hiding, a new picture does not cut the fade-out short") {
    BackdropLayers layers;
    (void)layers.show("a.tga"); // layer 0
    (void)layers.show("");      // layer 0 fading out
    const BackdropChange next = layers.show("b.tga");
    CHECK(next.show == 1); // the other layer: layer 0 finishes fading out
    CHECK(next.hide == -1);
    // The same picture back while it fades out: its own layer comes back.
    (void)layers.show("");
    CHECK(layers.show("b.tga").show == 1);
}

TEST_CASE("Row view: the game's picture is whole in the top right and gone on the left and at the bottom") {
    CHECK(hurbex::zoneAlpha(1.0F, 0.0F) == 1.0F);
    CHECK(hurbex::zoneAlpha(0.0F, 0.0F) == 0.0F);
    CHECK(hurbex::zoneAlpha(1.0F, 1.0F) == 0.0F);
    CHECK(hurbex::zoneAlpha(0.4F, 0.0F) < hurbex::zoneAlpha(0.5F, 0.0F)); // smooth, no edge
}
