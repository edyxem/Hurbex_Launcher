#pragma once
// <video> in an RML screen: shows the pictures of a video handed by the app (IVideoPlayer),
// whole and centred in the element (black bands when the shapes differ, the body is black).
// Each new picture becomes a texture of its own; the previous one is released at once.

#include "hurbex/core/ports/IVideoPlayer.h"

#include <RmlUi/Core/CallbackTexture.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/Geometry.h>

namespace hurbex {

class ElementVideo final : public Rml::Element {
public:
    explicit ElementVideo(const Rml::String& tag);

    // The picture to show from now on (copied).
    void setFrame(const VideoFrame& frame);

protected:
    void OnRender() override;
    void OnResize() override;

private:
    Rml::Vector2i size_;
    Rml::CallbackTexture texture_;
    Rml::Geometry geometry_;
    bool placeChanged_ = true; // the element or the picture changed size: the quad is made again
};

// Makes <video> known to RmlUi. Once, after Rml::Initialise() and before loading a screen with it.
void registerVideoElement();

} // namespace hurbex
