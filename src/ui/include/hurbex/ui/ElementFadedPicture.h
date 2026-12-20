#pragma once
// <faded-picture> in an RML screen: a picture that fades into what is behind it, toward the left
// and the bottom (zoneAlpha, Backdrop.h). Home's Row view shows the chosen game's banner with it,
// over the player's wallpaper.
//
// The fade is in the corners of a small grid of triangles (their colours), so the picture is
// drawn once, with no extra layer: a `mask-image` did the same for about 2 ms more per frame on a
// modest graphics chip (bench/README.md).

#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/Geometry.h>
#include <RmlUi/Core/Texture.h>

#include <string>

namespace hurbex {

class ElementFadedPicture final : public Rml::Element {
public:
    explicit ElementFadedPicture(const Rml::String& tag);

    // The picture to show (path with forward slashes); "" = nothing.
    void setPicture(const std::string& file);

protected:
    void OnRender() override;
    void OnResize() override;

private:
    void makeGeometry(float opacity);

    std::string file_;
    Rml::Texture texture_;
    Rml::Geometry geometry_;
    float drawnOpacity_ = -1.0F; // opacity the geometry was made for; -1: to make again
};

// Makes <faded-picture> known to RmlUi. Once, after Rml::Initialise() and before loading Home.
void registerFadedPictureElement();

} // namespace hurbex
