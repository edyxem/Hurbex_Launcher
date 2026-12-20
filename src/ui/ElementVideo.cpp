#include "hurbex/ui/ElementVideo.h"

#include <RmlUi/Core/ElementInstancer.h>
#include <RmlUi/Core/Factory.h>
#include <RmlUi/Core/Mesh.h>
#include <RmlUi/Core/MeshUtilities.h>
#include <RmlUi/Core/RenderManager.h>

#include <algorithm>
#include <memory>
#include <vector>

namespace hurbex {

ElementVideo::ElementVideo(const Rml::String& tag) : Rml::Element(tag) {}

void ElementVideo::setFrame(const VideoFrame& frame) {
    Rml::RenderManager* render = GetRenderManager();
    if (render == nullptr || frame.width <= 0 || frame.height <= 0 ||
        frame.rgba.size() < static_cast<std::size_t>(frame.width) * static_cast<std::size_t>(frame.height) * 4) {
        return;
    }
    const Rml::Vector2i size(frame.width, frame.height);
    if (size != size_) {
        size_ = size;
        placeChanged_ = true;
    }
    // The texture is made when it is first drawn, from its own copy of the picture.
    auto pixels = std::make_shared<std::vector<Rml::byte>>(frame.rgba.begin(), frame.rgba.end());
    texture_ = render->MakeCallbackTexture([pixels, size](const Rml::CallbackTextureInterface& texture) {
        return texture.GenerateTexture({pixels->data(), pixels->size()}, size);
    });
}

void ElementVideo::OnResize() { placeChanged_ = true; }

void ElementVideo::OnRender() {
    Rml::RenderManager* render = GetRenderManager();
    if (render == nullptr || !texture_ || size_.x <= 0 || size_.y <= 0) {
        return;
    }
    if (placeChanged_) {
        placeChanged_ = false;
        // Whole and centred: the biggest size of the picture's shape that fits in the element.
        const Rml::Vector2f box = GetBox().GetSize(Rml::BoxArea::Content);
        const float scale = std::min(box.x / static_cast<float>(size_.x), box.y / static_cast<float>(size_.y));
        const Rml::Vector2f shown(static_cast<float>(size_.x) * scale, static_cast<float>(size_.y) * scale);
        Rml::Mesh mesh;
        Rml::MeshUtilities::GenerateQuad(mesh, (box - shown) * 0.5F, shown, Rml::ColourbPremultiplied(255, 255, 255, 255),
                                         Rml::Vector2f(0.0F, 0.0F), Rml::Vector2f(1.0F, 1.0F));
        geometry_ = render->MakeGeometry(std::move(mesh));
    }
    geometry_.Render(GetAbsoluteOffset(Rml::BoxArea::Content), texture_);
}

void registerVideoElement() {
    static const auto instancer = std::make_unique<Rml::ElementInstancerGeneric<ElementVideo>>();
    Rml::Factory::RegisterElementInstancer("video", instancer.get());
}

} // namespace hurbex
