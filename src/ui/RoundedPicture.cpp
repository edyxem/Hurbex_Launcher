#include "hurbex/ui/RoundedPicture.h"

#include "hurbex/ui/PictureFit.h"

#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/Decorator.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/Factory.h>
#include <RmlUi/Core/Geometry.h>
#include <RmlUi/Core/MeshUtilities.h>
#include <RmlUi/Core/PropertyDefinition.h>
#include <RmlUi/Core/RenderBox.h>
#include <RmlUi/Core/RenderManager.h>

#include <memory>
#include <utility>

namespace hurbex {
namespace {

class RoundedPicture final : public Rml::Decorator {
  public:
    explicit RoundedPicture(Rml::Texture picture) { AddTexture(picture); }

    // Called by RmlUi when the element appears or changes size: the shape, ready to be drawn.
    Rml::DecoratorDataHandle GenerateElementData(Rml::Element* element, Rml::BoxArea area) const override {
        const Rml::RenderBox box = element->GetRenderBox(area);
        const Rml::Vector2f size = box.GetFillSize();
        const Rml::Vector2f corner = box.GetFillOffset();
        const Rml::Vector2i picture = GetTexture().GetDimensions();
        const auto alpha = static_cast<Rml::byte>(element->GetComputedValues().opacity() * 255.0F);
        Rml::Mesh mesh;
        Rml::MeshUtilities::GenerateBackground(mesh, box, Rml::ColourbPremultiplied(alpha, alpha));
        const PictureFit fit =
            coverFit(static_cast<float>(picture.x), static_cast<float>(picture.y), size.x, size.y);
        for (Rml::Vertex& vertex : mesh.vertices) {
            const Rml::Vector2f place = vertex.position - corner;
            vertex.tex_coord = {fit.left + place.x * fit.perPixelX, fit.top + place.y * fit.perPixelY};
        }
        // RmlUi keeps this number for us and gives it back in the two functions below. It has no
        // other place for our data, so the memory is released there, by ReleaseElementData().
        auto shape = std::make_unique<Rml::Geometry>(element->GetRenderManager()->MakeGeometry(std::move(mesh)));
        return reinterpret_cast<Rml::DecoratorDataHandle>(shape.release());
    }

    void ReleaseElementData(Rml::DecoratorDataHandle data) const override {
        const std::unique_ptr<Rml::Geometry> shape(reinterpret_cast<Rml::Geometry*>(data));
    }

    void RenderElement(Rml::Element* element, Rml::DecoratorDataHandle data) const override {
        reinterpret_cast<const Rml::Geometry*>(data)->Render(element->GetAbsoluteOffset(Rml::BoxArea::Border),
                                                             GetTexture());
    }
};

class RoundedPictureInstancer final : public Rml::DecoratorInstancer {
  public:
    RoundedPictureInstancer() {
        file_ = RegisterProperty("src", "").AddParser("string").GetId();
        RegisterShorthand("decorator", "src", Rml::ShorthandType::FallThrough);
    }

    Rml::SharedPtr<Rml::Decorator> InstanceDecorator(const Rml::String&, const Rml::PropertyDictionary& properties,
                                                     const Rml::DecoratorInstancerInterface& tools) override {
        const Rml::Property* file = properties.GetProperty(file_);
        const Rml::Texture picture = file != nullptr ? tools.GetTexture(file->Get<Rml::String>()) : Rml::Texture();
        return picture ? Rml::MakeShared<RoundedPicture>(picture) : nullptr;
    }

  private:
    Rml::PropertyId file_ = Rml::PropertyId::Invalid;
};

} // namespace

void registerRoundedPicture() {
    static RoundedPictureInstancer instancer; // RmlUi keeps its address until Rml::Shutdown()
    Rml::Factory::RegisterDecoratorInstancer("rounded-picture", &instancer);
}

} // namespace hurbex
