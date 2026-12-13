#include "connected_stone.hpp"

#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/Decorator.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementUtilities.h>
#include <RmlUi/Core/Factory.h>
#include <RmlUi/Core/Geometry.h>
#include <RmlUi/Core/Mesh.h>
#include <RmlUi/Core/PropertyDefinition.h>
#include <RmlUi/Core/RenderManager.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace waffle::connected {
namespace {

using Point = Rml::Vector2f;
using Contour = Rml::Vector<Point>;
using Colour = Rml::Colourb;

enum Profile { slab, fine, studded, relief, seal, dockLeft, dockRight, dockWhole };

Contour contour(Profile profile, Point size, float dp)
{
    const auto [w, h] = size;
    if (profile <= seal) {
        const float c = std::min({4 * dp, w / 8, h / 8});
        return {{c, 0}, {w-c, 0}, {w, c}, {w, h-c}, {w-c, h}, {c, h}, {0, h-c}, {0, c}};
    }

    // The visible dock pads follow the browser contour independently of the button box.
    Contour points;
    const auto arc = [&](Point center, float radius, float from, float to, int steps) {
        for (int i = 0; i <= steps; ++i) {
            const float a = std::lerp(from, to, static_cast<float>(i) / steps) * std::numbers::pi_v<float>;
            points.emplace_back(center.x + std::cos(a) * radius, center.y + std::sin(a) * radius);
        }
    };
    const float seam = std::min({5 * dp, w / 2, h / 2});
    const float round = std::min(h / 2, profile == dockWhole ? w / 2 : w - seam);
    if (profile == dockWhole) {
        arc({w-round, h/2}, round, -.5f, .5f, 24);
    } else {
        arc({w-seam, seam}, seam, -.5f, 0, 6);
        arc({w-seam, h-seam}, seam, 0, .5f, 6);
    }
    arc({round, h/2}, round, .5f, 1.5f, 24);
    if (profile == dockRight) {
        for (auto& point : points) point.x = w - point.x;
        std::ranges::reverse(points);
    }
    return points;
}

Contour inset(Contour points, Point size, float amount)
{
    const Point offset{std::min(amount, size.x / 2), std::min(amount, size.y / 2)};
    for (auto& point : points) point = offset + point * ((size - offset * 2) / size);
    return points;
}

void polygon(Rml::Mesh& mesh, const Contour& points, Colour colour, float opacity, Point offset, float tile = 1)
{
    const auto start = static_cast<int>(mesh.vertices.size());
    for (const auto& point : points)
        mesh.vertices.push_back({offset + point, colour.ToPremultiplied(opacity), point / tile});
    for (int i = 1; i + 1 < static_cast<int>(points.size()); ++i)
        mesh.indices.insert(mesh.indices.end(), {start, start + i, start + i + 1});
}

void ring(Rml::Mesh& mesh, const Contour& outer, const Contour& inner, Colour colour, float opacity, Point offset)
{
    for (std::size_t i = 0; i < outer.size(); ++i) {
        const auto j = (i + 1) % outer.size();
        polygon(mesh, {outer[i], outer[j], inner[j], inner[i]}, colour, opacity, offset);
    }
}

void rect(Rml::Mesh& mesh, float x, float y, float w, float h, Colour colour, float opacity, Point offset)
{
    polygon(mesh, {{x, y}, {x+w, y}, {x+w, y+h}, {x, y+h}}, colour, opacity, offset);
}

// Use vertex colour for directional light. The SDL backend needs no shader
// or offscreen surface, and the mesh is cached with the element's geometry.
void light(Rml::Mesh& mesh, const Contour& face, Point size, Point offset, float opacity)
{
    const auto first = mesh.vertices.size();
    polygon(mesh, face, {}, opacity, offset);
    for (auto i = first; i < mesh.vertices.size(); ++i) {
        auto& v = mesh.vertices[i];
        const auto y = (v.position.y - offset.y) / size.y;
        v.colour = (y < .5f ? Colour(188, 216, 208, 30) : Colour(0, 5, 12, 104))
            .ToPremultiplied(opacity * std::abs(1 - 2 * y));
    }
}

void lozenge(Rml::Mesh& mesh, Point centre, float radius, Colour rim, float opacity)
{
    const Contour points{{0,-radius},{radius,0},{0,radius},{-radius,0}};
    polygon(mesh, points, rim, opacity, centre);
    polygon(mesh, {points[0], points[1], points[3]}, Colour(255,236,176,154), opacity, centre);
    polygon(mesh, {points[1], points[2], points[3]}, Colour(66,33,12,136), opacity, centre);
}

struct Paint {
    Rml::Geometry cuts, surface, trim;
};

class Stone final : public Rml::Decorator {
public:
    Stone(Profile profile, Colour rim, Rml::Texture texture) : profile_(profile), rim_(rim) { AddTexture(texture); }

    Rml::DecoratorDataHandle GenerateElementData(Rml::Element* element, Rml::BoxArea area) const override
    {
        const auto box = element->GetRenderBox(area);
        const auto [w, h] = box.GetFillSize();
        if (w <= 0 || h <= 0) return INVALID_DECORATORDATAHANDLE;
        const auto dp = Rml::ElementUtilities::GetDensityIndependentPixelRatio(element);
        const auto& style = element->GetComputedValues();
        const auto opacity = style.opacity();
        const auto offset = box.GetFillOffset();
        const bool dock = profile_ >= dockLeft;
        const Point size{w, h - (dock ? std::min(2 * dp, h / 4) : 0)};
        const auto face = contour(profile_, size, dp);
        const Colour shadow(9, 12, 13, 216), bone(224, 212, 180, 46);
        Rml::Mesh cuts, surface, trim;
        if (dock) polygon(cuts, face, shadow, opacity, offset + Point{0, h - size.y});
        const bool overlay = profile_ == relief || profile_ == seal;
        if (!overlay) polygon(surface, face, style.image_color(), opacity, offset, 32 * dp);
        if (dock || overlay || profile_ == studded || profile_ == fine)
            light(trim, face, size, offset, opacity);

        if (dock) {
            auto inner = inset(face, size, 2.5f * dp);
            ring(trim, face, inset(face, size, 1.5f * dp), rim_, opacity, offset);
            ring(trim, inner, inset(face, size, 3.5f * dp), Colour(rim_.red, rim_.green, rim_.blue, 82), opacity, offset);
        } else if (overlay) {
            if (w > 12 * dp && h > 8 * dp) {
                rect(trim, 4*dp, 0, w-8*dp, dp, Colour(255,235,178,65), opacity, offset);
                rect(trim, 4*dp, h-2*dp, w-8*dp, 2*dp, Colour(4,8,10,130), opacity, offset);
            }
            if (profile_ == seal && w > 90 * dp && h > 24 * dp) {
                ring(trim, inset(face, size, 3*dp), inset(face, size, 3.7f*dp), rim_, opacity * .48f, offset);
                for (float x : {14*dp, w-14*dp})
                    lozenge(trim, offset + Point{x, h/2}, 4*dp, rim_, opacity);
            }
        } else if (profile_ != slab) {
            ring(trim, face, inset(face, size, dp), rim_, opacity, offset);
            if (w > 16 * dp && h > 13 * dp) {
                rect(trim, 4*dp, 1.5f*dp, w-8*dp, .5f*dp, bone, opacity, offset);
                rect(trim, 2*dp, h-2*dp, w-4*dp, dp, shadow, opacity, offset);
                rect(trim, w-2*dp, 2.5f*dp, dp, h-4.5f*dp, shadow, opacity, offset);
            }
            if (profile_ == studded && w > 110 * dp && h > 50 * dp) {
                for (float x : {4*dp, w-4*dp}) for (float y : {4*dp, h-4*dp}) {
                    rect(trim, x-1.5f*dp, y-1.5f*dp, 3*dp, 3*dp, shadow, opacity, offset);
                    rect(trim, x-dp, y-dp, 2*dp, 2*dp, rim_, opacity, offset);
                }
            }
        }

        auto& render = *element->GetRenderManager();
        return reinterpret_cast<Rml::DecoratorDataHandle>(new Paint{
            render.MakeGeometry(std::move(cuts)), render.MakeGeometry(std::move(surface)), render.MakeGeometry(std::move(trim))});
    }

    void ReleaseElementData(Rml::DecoratorDataHandle data) const override { delete reinterpret_cast<Paint*>(data); }

    void RenderElement(Rml::Element* element, Rml::DecoratorDataHandle data) const override
    {
        auto& paint = *reinterpret_cast<Paint*>(data);
        const auto translation = element->GetAbsoluteOffset(Rml::BoxArea::Border);
        if (profile_ >= dockLeft) paint.cuts.Render(translation);
        if (profile_ != relief && profile_ != seal) paint.surface.Render(translation, GetTexture());
        if (profile_ != slab) paint.trim.Render(translation);
    }

private:
    Profile profile_;
    Colour rim_;
};

class StoneInstancer final : public Rml::DecoratorInstancer {
public:
    StoneInstancer()
    {
        profile_ = RegisterProperty("profile", "slab").AddParser("keyword", "slab, fine, studded, relief, seal, dock-left, dock-right, dock-whole").GetId();
        rim_ = RegisterProperty("rim", "#8b7049").AddParser("color").GetId();
        RegisterShorthand("decorator", "profile, rim?", Rml::ShorthandType::FallThrough);
    }

    Rml::SharedPtr<Rml::Decorator> InstanceDecorator(const Rml::String&, const Rml::PropertyDictionary& properties,
        const Rml::DecoratorInstancerInterface& interface) override
    {
        return Rml::MakeShared<Stone>(static_cast<Profile>(properties.GetProperty(profile_)->Get<int>()),
            properties.GetProperty(rim_)->Get<Colour>(), interface.GetTexture("/ui/stone-tile.png"));
    }

private:
    Rml::PropertyId profile_{}, rim_{};
};

}

void registerStoneDecorator()
{
    static StoneInstancer instancer;
    Rml::Factory::RegisterDecoratorInstancer("stone-surface", &instancer);
}

}
