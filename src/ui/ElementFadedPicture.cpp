#include "hurbex/ui/ElementFadedPicture.h"

#include "hurbex/ui/Backdrop.h"

#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/ElementInstancer.h>
#include <RmlUi/Core/Factory.h>
#include <RmlUi/Core/Mesh.h>
#include <RmlUi/Core/RenderManager.h>

#include <algorithm>
#include <cmath>
#include <memory>

namespace hurbex {
namespace {

constexpr int kColumns = 24; // enough for a smooth fade, next to nothing to draw
constexpr int kRows = 15;

} // namespace

ElementFadedPicture::ElementFadedPicture(const Rml::String& tag) : Rml::Element(tag) {}

void ElementFadedPicture::setPicture(const std::string& file) {
    file_ = file;
    texture_ = {}; // loaded when it is drawn
    drawnOpacity_ = -1.0F;
}

void ElementFadedPicture::OnResize() { drawnOpacity_ = -1.0F; }

void ElementFadedPicture::makeGeometry(float opacity) {
    drawnOpacity_ = opacity;
    geometry_ = {};
    const Rml::Vector2f box = GetBox().GetSize(Rml::BoxArea::Content);
    const Rml::Vector2i picture = texture_.GetDimensions();
    if (box.x <= 0 || box.y <= 0 || picture.x <= 0 || picture.y <= 0) {
        return;
    }
    // "cover": the picture fills the box, its middle is kept.
    const float boxShape = box.x / box.y;
    const float pictureShape = static_cast<float>(picture.x) / static_cast<float>(picture.y);
    const Rml::Vector2f shown(std::min(1.0F, boxShape / pictureShape), std::min(1.0F, pictureShape / boxShape));
    const Rml::Vector2f first((1.0F - shown.x) * 0.5F, (1.0F - shown.y) * 0.5F);

    Rml::Mesh mesh;
    for (int row = 0; row <= kRows; ++row) {
        for (int column = 0; column <= kColumns; ++column) {
            const float u = static_cast<float>(column) / kColumns;
            const float v = static_cast<float>(row) / kRows;
            const auto alpha = static_cast<Rml::byte>(std::lround(255.0F * zoneAlpha(u, v) * opacity));
            Rml::Vertex vertex;
            vertex.position = {box.x * u, box.y * v};
            vertex.colour = Rml::ColourbPremultiplied(alpha, alpha, alpha, alpha);
            vertex.tex_coord = {first.x + shown.x * u, first.y + shown.y * v};
            mesh.vertices.push_back(vertex);
        }
    }
    constexpr int kAcross = kColumns + 1;
    for (int row = 0; row < kRows; ++row) {
        for (int column = 0; column < kColumns; ++column) {
            const int corner = row * kAcross + column;
            for (const int index : {corner, corner + kAcross, corner + 1, corner + 1, corner + kAcross, corner + kAcross + 1}) {
                mesh.indices.push_back(index);
            }
        }
    }
    geometry_ = GetRenderManager()->MakeGeometry(std::move(mesh));
}

void ElementFadedPicture::OnRender() {
    Rml::RenderManager* render = GetRenderManager();
    const float opacity = GetComputedValues().opacity();
    if (render == nullptr || file_.empty() || opacity <= 0.0F) {
        return;
    }
    if (!texture_) {
        texture_ = render->LoadTexture(file_);
        drawnOpacity_ = -1.0F;
    }
    if (drawnOpacity_ != opacity) {
        makeGeometry(opacity);
    }
    if (geometry_) {
        geometry_.Render(GetAbsoluteOffset(Rml::BoxArea::Content), texture_);
    }
}

void registerFadedPictureElement() {
    static const auto instancer = std::make_unique<Rml::ElementInstancerGeneric<ElementFadedPicture>>();
    Rml::Factory::RegisterElementInstancer("faded-picture", instancer.get());
}

} // namespace hurbex
