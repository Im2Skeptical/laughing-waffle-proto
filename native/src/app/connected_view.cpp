#include "connected_view.hpp"
#include "connected_markup.hpp"
#include "connected_layout.hpp"
#include "sdl_asset_file.hpp"
#include "sdl_rml_renderer.hpp"
#if WAFFLE_DEVELOPMENT
#include "connected_dev.hpp"
#endif

#include <RmlUi/Core/Elements/ElementFormControl.h>
#include <RmlUi/Core/StyleSheetContainer.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace waffle::connected {
namespace {

using Colour = std::array<Uint8, 4>;

using namespace markup;

// Bundle both cuts of the same family. A system-dependent serif changes
// line breaks between desktop captures and Android. Lato supplies missing glyphs.
void loadFonts()
{
    using Style = Rml::Style::FontStyle;
    using Weight = Rml::Style::FontWeight;
    const auto face = [](const char* file, const char* family, Weight weight, bool fallback = false) {
        if (!Rml::LoadFontFace(gameAssetPath(file), family, Style::Normal, weight, fallback))
            throw std::runtime_error(std::string("Could not load native UI font ") + file);
    };
    face("ui/LatoLatin-Regular.ttf", "Lato", Weight::Normal, true);
    face("ui/LatoLatin-Bold.ttf", "Lato", Weight::Bold);
    face("ui/WaffleTitling-Regular.ttf", "Book", Weight::Normal);
    face("ui/WaffleTitling-Bold.ttf", "Book", Weight::Bold);
    face("ui/WaffleTitlingSC-Regular.ttf", "Titling", Weight::Normal);
    face("ui/WaffleTitlingSC-Bold.ttf", "Titling", Weight::Bold);
}

bool contains(SDL_FRect rect, SDL_FPoint p)
{
    return SDL_PointInRectFloat(&p, &rect);
}

void colour(SDL_Renderer* renderer, Colour rgba)
{
    SDL_SetRenderDrawColor(renderer, rgba[0], rgba[1], rgba[2], rgba[3]);
}

void line(SDL_Renderer* renderer, SDL_FPoint a, SDL_FPoint b, Colour ink)
{
    colour(renderer, ink);
    SDL_RenderLine(renderer, a.x, a.y, b.x, b.y);
}

// Pick a quiet margin on this world's overview, independent of time, zoom
// and current ownership. Scrubbing or dragging must not move a touch target.
SDL_FPoint growthPosition(SDL_FRect area, SDL_FRect card, float density, std::span<const RegionShape> shapes)
{
    const RegionalMap overview;
    const auto margin = 8.f * density;
    const auto right = area.w - card.w - 156.f * density;
    const auto bottom = area.h - card.h - 17 * density; // Clear the raised Present control.
    SDL_FPoint best{right, bottom};
    float bestCost = 1e9f;
    // Prefer the usual lower-right slot. Leave the camera and threat summary
    // their own space, and penalize obscuring a single roof more than a border.
    for (const bool upper : {false, true}) {
        const auto minX = upper ? 243 * density : margin;
        const auto maxX = upper ? area.w - card.w - margin : right;
        for (int step = 0; step <= 12; ++step) {
            const float x = std::lerp(maxX, minX, step / 12.f);
            const float y = upper ? margin : bottom;
            float cost = (upper ? 1.f : 0.f) + step * .025f;
            const SDL_FRect box{area.x + x, area.y + y, card.w, card.h};
            for (const auto& shape : shapes) {
                const auto p = overview.project(shape.label, area);
                const SDL_FRect site{p.x - 40 * density, p.y - 38 * density, 80 * density, 76 * density};
                SDL_FRect intersection;
                if (SDL_GetRectIntersectionFloat(&box, &site, &intersection))
                    cost += 12 * intersection.w * intersection.h / (site.w * site.h);
            }
            if (cost < bestCost) {
                bestCost = cost;
                best = {x, y};
            }
            if (cost == 0) return best;
        }
    }
    return best;
}

constexpr std::array<const char*, 4> holderClass{"player", "crown", "neutral", "monster"};

void show(Rml::Element& element, bool visible)
{
    element.SetProperty("display", visible ? "block" : "none");
}

}

std::string View::documentMarkup(const std::string& path, const std::string& atlasCss)
{
    auto rml = waffle::readAsset(path.c_str());
    const auto replace = [&](std::string_view marker, const std::string& content) {
        const auto at = rml.find(marker);
        if (at == std::string::npos) throw std::runtime_error("Missing RML mount: " + std::string(marker));
        rml.replace(at, marker.size(), content);
    };
    const auto directory = path.substr(0, path.find_last_of('/') + 1);
    for (const auto& [slot, file] : layout::fragments)
        replace("<!-- mount:" + std::string(slot) + " -->", waffle::readAsset((directory + std::string(file)).c_str()));
    std::string stylesheet = R"(<style>
        @spritesheet graphChrome {
            src: /ui/folio-observatory.png;
            tablet-outer: 0px 0px 2172px 724px;
            tablet-inner: 108px 108px 1956px 508px;
        }
    )";
    for (const auto file : layout::styles)
        stylesheet += waffle::readAsset((directory + std::string(file)).c_str());
    replace("<!-- interaction styles -->", stylesheet + "</style>");
    constexpr std::string_view marker = "<!-- atlas styles -->";
    replace(marker, atlasCss);
    return rml;
}

void View::setBaseStyleSheet(const Rml::StyleSheetContainer& sheet)
{
    baseStyleSheet_ = Rml::MakeShared<Rml::StyleSheetContainer>();
    baseStyleSheet_->MergeStyleSheetContainer(sheet);
    activeTextEffectSheet_ = nullptr;
    updateTextEffects();
}

void View::updateTextEffects()
{
    // RmlUi instances font effects at stylesheet parse time, with no context
    // density. Feed it already-resolved pixels and reuse each rounded palette.
    std::string css;
    const auto effect = [&](std::string_view selectors, std::string_view name,
                            std::initializer_list<float> lengths, std::string_view colour) {
        css += selectors;
        css += " { font-effect: ";
        css += name;
        css += '(';
        for (const auto length : lengths) {
            const auto px = std::lround(length * density_);
            css += std::to_string(name == "outline" ? std::max(1L, px) : px) + "px ";
        }
        css += colour;
        css += "); }\n";
    };
    // Canvas strokes are centered. RmlUi outlines extend outward from the ink.
    effect(".crest-text", "outline", {1.f}, "#0b0c0b");
    effect(".crest-tab-text", "outline", {.75f}, "#1a0b0b");
    effect(".crest-bag-count", "outline", {.75f}, "#101314");
    effect(".fn", "outline", {.75f}, "#221b14");
    effect(".fn.f-allegiance", "outline", {1.f}, "#151a20");
    effect(".choice-face-label", "outline", {1.f}, "#111714");
    // Pixi shadows at the default 30-degree angle, distance 3u and 2u.
    effect(".tablet-after", "shadow", {1.299f, .75f}, "#000000b3");
    effect("#shell-intro h1, .menu-choice, #outcome-title, .rr-title, .life-reader-title h2, .founder-name", "shadow", {0, 1.5f}, "#04090bd9");
    effect(".level-banner-title", "shadow", {.866f, .5f}, "#000000cc");

    auto& sheet = textEffectSheets_[css];
    if (!sheet) sheet = Rml::Factory::InstanceStyleSheetString(css);
    if (!sheet) throw std::runtime_error("Could not load fitted font effects");
    if (sheet.get() == activeTextEffectSheet_) return;
    activeTextEffectSheet_ = sheet.get();
    document_->SetStyleSheetContainer(baseStyleSheet_->CombineStyleSheetContainer(*sheet));
}

View::View(Rml::Context& context, SDL_Renderer* renderer, Session& session, Selection& selection, Shell& shell,
           Artwork art, SdlRmlRenderer& bridge, const layout::PhonePreset* phonePreset, bool testWindowHidden)
    : context_(context), renderer_(renderer), bridge_(bridge), session_(session), selection_(selection), shell_(shell),
      sprites_(std::move(art.sprites)), crests_(std::move(art.crests)), phonePreset_(phonePreset),
      testWindowHidden_(testWindowHidden)
{
    loadFonts();
    auto model = context_.CreateDataModel("connected");
    if (!model || !model.Bind("clock", &currentClock_) || !model.Bind("status", &currentStatus_) ||
        !model.Bind("progress", &currentProgress_))
        throw std::runtime_error("Could not bind the connected view");
    bindings_ = model.GetModelHandle();
    const auto rml = documentMarkup(gameAssetPath("ui/connected.rml"), art.css);
    document_ = context.LoadDocumentFromMemory(rml, "connected.rml");
    if (!document_) throw std::runtime_error("Could not load the connected view");
    setBaseStyleSheet(*document_->GetStyleSheetContainer());
    loadPresentationText(gameAssetPath("ui/presentation.json"));
#if WAFFLE_DEVELOPMENT
    development_ = std::make_unique<DevelopmentUi>(*this, rml, std::move(art.css));
#endif
    graphPlot_ = &element("plot");
    mountRegionalOverlay();
    element("graphics").SetInnerRML(cardIcon("hourglass"));
    calendarWheels_ = {&element("graph-sun"), &element("graph-moon")};
    calendarLabels_ = {static_cast<Rml::ElementText*>(element("graph-season").GetChild(0)),
        static_cast<Rml::ElementText*>(element("graph-phase").GetChild(0))};
    tenureButtons_ = {&element("graph-tenure"), &element("graph-tenure-prev"), &element("graph-tenure-next")};
    calendarSprites_[0] = art.calendarFrames.at("solar-wheel");
    calendarSprites_[1] = art.calendarFrames.at("moon-wheel");
    calendarBezel_ = art.calendarFrames.at("lunar-bezel");
    std::string phaseTabs;
    for (std::size_t i = 0; i < moonPhases.size(); ++i) {
        const auto& phase = moonPhases[i];
        calendarSprites_[i + 2] = art.calendarFrames.at(phase.id);
        phaseTabs += "<button class=\"tab\" id=\"moon-" + std::string(phase.id) +
            "\" data-op=\"graph-moon-phase\" data-id=\"" + phase.id + "\">" + phase.name + "</button>";
    }
    element("graph-moon-tabs").SetInnerRML(phaseTabs);
    document_->AddEventListener(Rml::EventId::Click, this);
    document_->AddEventListener(Rml::EventId::Change, this);
    document_->Show(Rml::ModalFlag::None, Rml::FocusFlag::Document);
    refreshPreferences();
    mapHand_.reset(SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_POINTER));
    mapPan_.reset(SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_MOVE));
    syncWindow();
}

View::~View()
{
    if (shellGate_) bridge_.ReleaseTexture(*shellGate_);
    if (lifeGate_) bridge_.ReleaseTexture(*lifeGate_);
    if (mapCursor_) SDL_SetCursor(SDL_GetDefaultCursor());
    document_->RemoveEventListener(Rml::EventId::Click, this);
    document_->RemoveEventListener(Rml::EventId::Change, this);
    document_->Close();
    context_.RemoveDataModel("connected");
}

void View::releaseTerrain()
{
    map_.invalidateTerrain();
    crests_.release();
    if (shellGate_) bridge_.ReleaseTexture(*shellGate_);
    shellGate_.reset();
    if (lifeGate_) bridge_.ReleaseTexture(*lifeGate_);
    lifeGate_.reset();
}

Rml::Element& View::element(const char* id) const
{
    // RmlUi searches the entire document breadth first. Reacquire controls
    // when a panel remounts and its observer expires.
    auto found = elements_.find(id);
    if (found != elements_.end()) {
        if (auto* node = found->second.get()) return *node;
    }
#if WAFFLE_DEVELOPMENT
    development_->searched();
#endif
    auto* node = document_->GetElementById(id);
    if (!node) throw std::runtime_error(std::string("Missing connected control: ") + id);
    elements_.insert_or_assign(id, node->GetObserverPtr());
    return *node;
}

SDL_FRect View::bounds(const char* id) const
{
    return bounds(element(id));
}

SDL_FRect View::bounds(Rml::Element& node)
{
    const auto offset = node.GetAbsoluteOffset(Rml::BoxArea::Content);
    const auto size = node.GetBox().GetSize();
    return {offset.x, offset.y, size.x, size.y};
}

SDL_FRect View::plot() const { return bounds(*graphPlot_); }

void View::setDockAction(DockActionSlot slot, std::string_view label, DockActionIcon icon, std::string_view op, bool enabled)
{
    auto& action = element("dock-action");
    if (dockActionSlot_ != slot) {
        dockActionSlot_ = slot;
        const bool left = slot == DockActionSlot::lowerLeft;
        action.SetClass("dock-left", left);
        action.SetClass("dock-right", !left);
        document_->SetClass("has-left-dock-action", left);
        document_->SetClass("has-right-dock-action", !left);
        action.SetClass("dock-action-open", true);
    }
    if (action.GetAttribute<Rml::String>("data-op", "") != op) action.SetAttribute("data-op", std::string(op));
    if (action.GetAttribute<Rml::String>("aria-label", "") != label) {
        action.SetAttribute("aria-label", std::string(label));
        element("dock-action-label").SetInnerRML(markup::escape(label));
    }
    auto& symbol = element("dock-action-symbol");
    symbol.SetClass("dock-check", icon == DockActionIcon::check);
    symbol.SetClass("dock-enter", icon == DockActionIcon::enter);
    symbol.SetClass("dock-person", icon == DockActionIcon::person);
    action.SetClass("awaiting-choice", !enabled);
    if (action.HasAttribute("disabled") == enabled) {
        if (enabled) action.RemoveAttribute("disabled");
        else action.SetAttribute("disabled", "disabled");
    }
}

void View::clearDockAction()
{
    if (!dockActionSlot_) return;
    dockActionSlot_.reset();
    auto& action = element("dock-action");
    action.SetClass("dock-action-open", false);
    action.RemoveAttribute("data-op");
    document_->SetClass("has-left-dock-action", false);
    document_->SetClass("has-right-dock-action", false);
}

bool View::overDockAction(SDL_FPoint point) const
{
    if (!dockActionSlot_) return false;
    const auto area = bounds("dock-action");
    return SDL_PointInRectFloat(&point, &area);
}

void View::syncWindow()
{
    int width = 0, height = 0;
    SDL_GetRenderOutputSize(renderer_, &width, &height);
    if (width <= 0 || height <= 0) return;
    map_.setOutputSize(width, height);
    context_.SetDimensions({width, height});
    const auto window = SDL_GetRenderWindow(renderer_);
    SDL_Rect safe{};
    SDL_FPoint start{}, end{static_cast<float>(width), static_cast<float>(height)};
    if (SDL_GetWindowSafeArea(window, &safe) && safe.w > 0 && safe.h > 0) {
        SDL_RenderCoordinatesFromWindow(renderer_, static_cast<float>(safe.x), static_cast<float>(safe.y),
            &start.x, &start.y);
        SDL_RenderCoordinatesFromWindow(renderer_, static_cast<float>(safe.x + safe.w),
            static_cast<float>(safe.y + safe.h), &end.x, &end.y);
    }
    if (phonePreset_) {
        const auto cutout = std::round(static_cast<float>(width) * phonePreset_->leftInset / phonePreset_->width);
        start.x = std::max(start.x, cutout);
    }
    const auto scale = std::min((end.x - start.x) / layout::designWidth, (end.y - start.y) / layout::designHeight);
    density_ = scale * layout::designUnitsPerDp;
    context_.SetDensityIndependentPixelRatio(density_);
    updateTextEffects();
    const auto displayScale = phonePreset_ ? phonePreset_->displayScale : SDL_GetWindowDisplayScale(window);
    SDL_Log("Viewport %dx%d px, scale %.3f px/dp (display %.3f), safe %.0f,%.0f-%.0f,%.0f",
        width, height, density_, displayScale, start.x, start.y, end.x, end.y);
    auto& root = element("safe-content");
    root.SetProperty("left", number(start.x) + "px");
    root.SetProperty("top", number(start.y) + "px");
    root.SetProperty("width", number(end.x - start.x) + "px");
    root.SetProperty("height", number(end.y - start.y) + "px");
    const auto frameWidth = std::round(layout::designWidth * scale);
    const auto frameHeight = std::round(layout::designHeight * scale);
    auto& frame = element("layout-frame");
    frame.SetProperty("left", number(std::floor((end.x - start.x - frameWidth) / 2.f)) + "px");
    frame.SetProperty("top", number(std::floor((end.y - start.y - frameHeight) / 2.f)) + "px");
    frame.SetProperty("width", number(frameWidth) + "px");
    frame.SetProperty("height", number(frameHeight) + "px");
    // Browser getCrestLayout: the Vassal crest grows (up to 1.3x) so its numerals stay at least 11 CSS px.
    const auto cssPerUnit = scale / std::max(displayScale, .01f);
    const auto crestScale = std::clamp(11.f / (24.f * cssPerUnit), 1.f, 1.3f);
    element("life-hud").SetProperty("font-size", number(5.f * crestScale, 3) + "dp");
    auto& compass = element("graph-calendar");
    const auto wheelSize = std::round(frameWidth * .129f);
    const auto diameter = number(wheelSize) + "px";
    compass.SetProperty("width", diameter);
    compass.SetProperty("height", diameter);
    // The phase reference is part of the hub. Reserve only the lower
    // bearing (2dp) and the 6dp separation between wheel and camera rail.
    element("map-tools").SetProperty("bottom", number(std::round(wheelSize + 8 * density_)) + "px");
    markersDirty_ = markerSizesDirty_ = pieceFacesDirty_ = true;
    updateLayout();
}

bool View::overMap(SDL_FPoint point) const
{
    if (!contains(bounds("map"), point) || realmOpen_ || (lifeOpen_ && !lifeAtlas_) || cardOverlayOpen() ||
        helpPage_ != HelpPage::closed ||
        (settlementReadingOpen_ && contains(bounds("settlement-reading"), point))) return false;
    if (lifeModal_ == "world") return !overGraphInspector(point);
    if (!lifeModal_.empty()) return false;
    return !contains(bounds("coming-dark"), point) && !contains(bounds("chaos-collapse"), point) &&
        !contains(bounds("map-tools"), point) &&
        (!element("atlas-growth").IsVisible(true) || !contains(bounds("atlas-growth"), point)) &&
        (!settlementScreen_ || garrisonChoosing_ || lifeOpen_) &&
        !(document_->IsClassSet("settlement-selected") && !lifeOpen_ && contains(bounds("panel"), point)) &&
        !(lifeAtlas_ && document_->IsClassSet("life-choosing") && contains(bounds("life-candidate-rail"), point)) &&
        !(graphicsOpen_ && contains(bounds("map-graphics"), point)) &&
        !overGraphInspector(point);
}

std::optional<std::string> View::hit(SDL_FPoint point) const
{
    const auto* view = session_.displayed();
    if (!view || session_.opening() || shell_.screen() != Screen::game || dialog_ || !overMap(point)) return {};
    const auto map = bounds("map");
    if (overlayVisible_) {
        for (std::size_t i = 0; i < graphBadges_.size(); ++i) {
            const auto& badge = graphBadges_[i];
            if (badge.visible && contains(badge.box, point)) return view->regions[i].id;
        }
    }
    if (const auto* crest = crests_.hit(point)) return view->regions[crest->region].id;
    for (const auto& [label, index] : markerTargets_)
        if (index < view->regions.size() && contains(label, point)) return view->regions[index].id;
    if (const auto target = map_.hit(point, map, *view, session_.shapes())) return view->regions[target->region].id;
    return {};
}

namespace {

std::string regionLabel(const Region& region)
{
    if (region.name.empty()) return region.id;
    constexpr std::pair<std::string_view, std::string_view> directions[] = {
        {"Northwestern ", "NW "}, {"Northeastern ", "NE "},
        {"Southwestern ", "SW "}, {"Southeastern ", "SE "}
    };
    for (const auto& [prefix, abbreviation] : directions)
        if (region.name.starts_with(prefix)) return std::string(abbreviation) + region.name.substr(prefix.size());
    return region.name;
}

}

void View::refreshMarkers(const Snapshot* snapshot)
{
    auto& markers = element("markers");
    if (!snapshot) {
        markerLeaders_.clear();
        markerTargets_.clear();
        markerPositions_.clear();
        markerVassalRegion_.clear();
        vassalMarker_.reset();
        if (markers.HasChildNodes()) markers.SetInnerRML("");
        return;
    }
    if (markerVassalRegion_ != snapshot->vassalRegion || previewing_ != session_.previewing()) {
        markerVassalRegion_ = snapshot->vassalRegion;
        markersDirty_ = true;
    }
    if (!markers.HasChildNodes()) {
        std::string markup;
        for (const auto& region : snapshot->regions)
            markup += "<div class=\"marker\">" + escape(regionLabel(region)) + "</div>";
        markers.SetInnerRML(markup);
        markerPositions_.assign(snapshot->regions.size(), {-1.f, -1.f});
        markersDirty_ = markerSizesDirty_ = true;
    }
    for (std::size_t i = 0; i < snapshot->regions.size(); ++i) {
        const auto& region = snapshot->regions[i];
        auto& marker = *markers.GetChild(static_cast<int>(i));
        const auto stage = region.stage ? region.stage->name : std::string{};
        if (marker.GetAttribute<Rml::String>("data-stage", "") != stage) {
            marker.SetAttribute("data-stage", stage);
            marker.SetInnerRML((region.stage ? "<span class=\"stage-glyph\">" + escape(region.stage->glyph) +
                " </span>" : "") + escape(regionLabel(region)));
            markersDirty_ = markerSizesDirty_ = true;
        }
        const auto change = [&](const char* name, bool on) {
            if (marker.IsClassSet(name) == on) return false;
            marker.SetClass(name, on);
            return true;
        };
        for (std::size_t holder = 0; holder < holderClass.size(); ++holder) {
            const bool changed = change(holderClass[holder], holder == static_cast<std::size_t>(region.holder));
            if (holder == static_cast<std::size_t>(Holder::player) ||
                holder == static_cast<std::size_t>(Holder::monster)) markersDirty_ |= changed;
        }
        markersDirty_ |= change("selected", region.id == selection_.region);
        if (lifeAtlas_) markersDirty_ |= change("life-target", std::ranges::find(lifeTargets_, i) != lifeTargets_.end());
    }
    markersDirty_ |= crests_.needsLayout(*snapshot, selection_.region);
}

void View::positionMarkers()
{
    auto& markers = element("markers");
    const auto* snapshot = session_.displayed();
    if (!snapshot || !markers.GetNumChildren()) return;
    if (markerSizesDirty_) {
        updateLayout();
        markerSizesDirty_ = false;
    }
    const auto area = bounds("map");
    const auto& shapes = session_.shapes();
    markerLeaders_.clear();
    markerTargets_.clear();
    auto& placed = mapObstacles_;
    placed.clear();
    placed.reserve(markers.GetNumChildren() * 2 + 3);
    placed.push_back(bounds("map-tools"));
    placed.push_back(bounds("coming-dark"));
    placed.push_back(bounds("chaos-collapse"));
    if (auto& growth = element("atlas-growth"); growth.IsVisible(true)) {
        const auto card = bounds("atlas-growth");
        if (card.w > 0 && card.h > 0) {
            const auto at = growthPosition(area, card, density_, shapes);
            if (std::abs(card.x - area.x - at.x) > 1 || std::abs(card.y - area.y - at.y) > 1) {
                growth.SetProperty(Rml::PropertyId::Left, Rml::Property(at.x, Rml::Unit::PX));
                growth.SetProperty(Rml::PropertyId::Top, Rml::Property(at.y, Rml::Unit::PX));
                updateLayout();
            }
        }
        placed.push_back(bounds("atlas-growth"));
    }
    float visibleRight = area.x + area.w;
    if (!lifeOpen_ && !selection_.region.empty() && (!settlementScreen_ || garrisonChoosing_)) {
        auto& reader = element("panel");
        const auto corner = reader.GetAbsoluteOffset(Rml::BoxArea::Border);
        const auto extent = reader.GetBox().GetSize(Rml::BoxArea::Border);
        placed.push_back({corner.x, corner.y, extent.x, extent.y});
        visibleRight = corner.x;
    }
    positionVassalLocation(*snapshot, area, placed);
    crests_.position(map_, area, *snapshot, shapes, selection_.region, hoveredRegion_, density_, visibleRight, placed,
        overlayVisible_ && overlayTab_ == GraphTab::resources, overlayVisible_ && overlayTab_ == GraphTab::chaos);
    positionRegionalOverlay();
    const auto priority = [&](const Region& region, std::size_t index) {
        if (region.id == selection_.region) return 0;
        if (region.id == hoveredRegion_) return 1;
        if (lifeAtlas_ && std::ranges::find(lifeTargets_, index) != lifeTargets_.end()) return 2;
        return 3;
    };
    for (int tier = 0; tier < 4; ++tier) {
        for (int i = 0; i < markers.GetNumChildren(); ++i) {
            const auto index = static_cast<std::size_t>(i);
            const auto& region = snapshot->regions[index];
            if (priority(region, index) != tier) continue;
            auto& marker = *markers.GetChild(i);
            marker.SetClass("hovered", region.id == hoveredRegion_);
            if (tier == 3) {
                marker.SetClass("occluded", true);
                continue;
            }
            const auto point = map_.project(shapes[index].label, area);
            const auto size = marker.GetBox().GetSize(Rml::BoxArea::Border);
            const bool pinned = tier < 2;
            const bool inside = contains(area, point);
            bool visible = false;
            if ((inside || pinned) && size.x + 4 < area.w && size.y + 4 < area.h) {
                const float anchorX = std::clamp(point.x - area.x, 2.f, area.w - 2);
                const float anchorY = std::clamp(point.y - area.y, 2.f, area.h - 2);
                const float gap = 7.f * density_;
                const auto place = [&](float offsetX, float offsetY, bool attached = false) {
                    const float x = std::clamp(anchorX - size.x / 2 + offsetX, 2.f, area.w - size.x - 2);
                    const float y = std::clamp(anchorY + offsetY, 2.f, area.h - size.y - 2);
                    const float padding = tier < 2 ? 2.f : 4.f * density_;
                    const SDL_FRect box{area.x + x - padding, area.y + y - padding, size.x + 2 * padding, size.y + 2 * padding};
                    if (std::ranges::any_of(placed, [&](const auto& other) { return SDL_HasRectIntersectionFloat(&box, &other); }))
                        return false;
                    auto& previous = markerPositions_[index];
                    if (previous.x != x) marker.SetProperty(Rml::PropertyId::Left, Rml::Property(x, Rml::Unit::PX));
                    if (previous.y != y) marker.SetProperty(Rml::PropertyId::Top, Rml::Property(y, Rml::Unit::PX));
                    previous = {x, y};
                    markerTargets_.emplace_back(SDL_FRect{area.x + x, area.y + y, size.x, size.y}, index);
                    placed.push_back(box);
                    const SDL_FPoint from{area.x + anchorX, area.y + anchorY};
                    const SDL_FPoint to{area.x + std::clamp(anchorX, x, x + size.x),
                        area.y + std::clamp(anchorY, y, y + size.y)};
                    if (pinned && (!inside || (!attached && std::hypot(from.x - to.x, from.y - to.y) > gap + 2)))
                        markerLeaders_.emplace_back(from, to);
                    return true;
                };
                const float above = -size.y - gap;
                const auto silhouette = map_.landmark(area, index, region);
                if (silhouette.w > 0) {
                    const auto stack = crests_.captionBounds(index, silhouette);
                    // Leave room for both the crest and caption padding
                    // when the fitted frame is smaller than one pixel per dp.
                    const auto below = stack.y + stack.h - point.y + std::max(5.f, 3 * density_);
                    const auto upper = stack.y - point.y - size.y - std::max(5.f, gap);
                    visible = place(0, below, true) || place(0, upper, true) ||
                        place(silhouette.w * .5f + size.x * .5f + gap, above) ||
                        place(-silhouette.w * .5f - size.x * .5f - gap, above);
                }
                if (!visible) visible = place(0, gap) || place(0, above);
                if (pinned && !visible)
                    visible = place(size.x * .45f, gap) || place(-size.x * .45f, gap) ||
                        place(size.x * .45f, above) || place(-size.x * .45f, above);
                if (pinned && !visible) {
                    // The selected and hovered names have first use of every
                    // open strip of the atlas, including when panned offscreen.
                    for (float y = 3; y + size.y < area.h && !visible; y += size.y + 4)
                        visible = place(0, y - anchorY) || place(-anchorX, y - anchorY) ||
                            place(area.w - anchorX, y - anchorY);
                }
            }
            marker.SetClass("occluded", !visible);
        }
    }
}

void View::refresh()
{
    refreshShell();
#if WAFFLE_DEV_CASES
    if (!caseRestored()) restoreCase();
#endif
    if (dialogClosedAt_ && (reduced_ || now_ - dialogClosedAt_ >= 90)) {
        show(element("reform-dialog"), false);
        dialogClosedAt_ = 0;
    }
    if (shell_.screen() == Screen::title || (slotBook(shell_.screen()) && shell_.screen() != Screen::save)) {
        return;
    }
    if (!session_.previewing()) refreshLifeFlow();
    if (const auto* live = session_.liveSnapshot()) map_.prepare(renderer_, session_.mapGeography(), *live);
    const auto* snapshot = session_.opening() || shell_.openingFailed() ? nullptr : session_.displayed();
    if (const auto* live = session_.liveSnapshot(); snapshot && live &&
        (!committedReading_ || committedReading_->generation != session_.generation() || committedReading_->second != live->second))
        refreshCommittedFeedback();
    if (session_.error() != lastError_) {
        lastError_ = session_.error();
        if (!lastError_.empty() && !shell_.openingFailed() && session_.liveSnapshot()) {
            const auto split = lastError_.find(": ");
            if (pendingAction_ == "shop") {
                shopError_ = split == std::string::npos ? lastError_ : actionReason(lastError_.substr(split + 2));
                lifeDirty_ = true;
            } else if (pendingAction_ == "garrison" && split != std::string::npos)
                notify("Garrison assignment is no longer available.", true);
            else if (pendingAction_ == "life" && split != std::string::npos)
                notify(actionReason(lastError_.substr(split + 2)), true);
            else notify(lastError_, true);
        }
    }
    if (!pendingAction_.empty() && !session_.busy()) {
        if (session_.generation() != pendingGeneration_) {
            if (pendingAction_ == "garrison") {
                notify("Garrison support updated.");
            } else if (pendingAction_ == "life" || pendingAction_ == "shop") {
                if (pendingAction_ == "shop") {
                    shopDraft_ = session_.shopDraft();
                    resetShopSelection();
                    shopError_.clear();
                }
                if (lifeOpen_ && (session_.lifeResolution() || lifeFeedback_.starts_with("Entered "))) notify("");
                else notify(lifeFeedback_ + ".");
            } else {
                notify("Decision recorded.");
            }
        }
        pendingAction_.clear();
    }
    if (revision_ != session_.viewRevision() || opening_ != session_.opening() || busy_ != session_.busy() ||
        previewing_ != session_.previewing() || selectedRegion_ != selection_.region ||
        selectedCard_ != selection_.card || staged_ != selection_.destination || settlementDirty_) {
        markerSizesDirty_ |= selectedRegion_ != selection_.region;
        if (selectedRegion_ != selection_.region && snapshot && !selection_.region.empty()) {
            if (const auto* site = selection_.selected(snapshot)) localGraph_ = site->detailed;
            if (!lifeOpen_ && !settlementScreen_) {
                if (!atlasCamera_) atlasCamera_ = map_.camera_;
                frameSelectedRegion(*snapshot);
            }
        }
        if (selectedRegion_ != selection_.region && selection_.region.empty()) {
            if (atlasCamera_) {
                map_.regionalPanAllowance_ = 0;
                map_.target_ = *atlasCamera_;
                atlasCamera_.reset();
            }
            localGraph_ = false;
            setSettlementScreen(false);
        }
        refreshPanel(snapshot);
        if (restoreStageAdvance_ && snapshot) {
            restoreStageAdvance_ = false;
            if (auto* control = element("panel").QuerySelector("[data-op=settlement-advance]"))
                openStageAdvance(*control);
        }
        refreshComingDark(snapshot);
        refreshAtlasGrowth(snapshot);
        refreshRealmBoard(snapshot);
        refreshMarkers(snapshot);
        refreshDock(snapshot);
        revision_ = session_.viewRevision();
        opening_ = session_.opening();
        busy_ = session_.busy();
        if (previewing_ != session_.previewing()) {
            previewing_ = session_.previewing();
            document_->SetClass("inspection-preview", previewing_);
            element("timegraph").SetClass("preview", previewing_);
            element("live").SetClass("on", !previewing_);
            element("live").SetClass("primary", previewing_);
        }
        selectedRegion_ = selection_.region;
        selectedCard_ = selection_.card;
        staged_ = selection_.destination;
        const auto clock = snapshot ? number(snapshot->prestige) + " Prestige" : "";
        if (clock != currentClock_) {
            currentClock_ = clock;
            bindings_.DirtyVariable("clock");
        }
    }
    if (snapshot && lifeOpen_) refreshLife(*snapshot);
    const bool atlasVisible = !settlementScreen_ || garrisonChoosing_;
    const auto visibleGraphTab = session_.previousPreview() ? previousGraphTab_ : graphTab_;
    refreshRegionalOverlay(snapshot, visibleGraphTab != GraphTab::population && shell_.screen() == Screen::game && !lifeOpen_ && atlasVisible &&
        !session_.opening() && !loadingVisible_);
    if (showsAtlas() && (map_.animate(now_, reduced_) || markersDirty_)) {
        positionMarkers();
        markersDirty_ = false;
    }
    refreshOpening();
    if (!notice_.empty() && !noticeError_ && now_ >= noticeUntil_) notify("");
}

void View::updateLayout()
{
#if WAFFLE_DEVELOPMENT
    development_->layout();
#else
    context_.Update();
#endif
}

void View::prepareFrame()
{
    now_ = SDL_GetTicks();
    if (openingTour_ && shell_.screen() == Screen::game && runFrameAt_)
        openingElapsed_ += static_cast<double>(std::min<Uint64>(now_ - runFrameAt_, 100)) / 1000.;
    if (runFrameAt_ && shell_.screen() == Screen::game && !dialog_ && !shownOutcome_ && !cardOverlayOpen() &&
        helpPage_ == HelpPage::closed && !openingTour_ && (session_.playbackControl() != 0 || session_.followingForecast())) {
        const auto requested = session_.requested();
        session_.setPlaybackSpan(graphWindow_.span());
        session_.updatePlayback(static_cast<double>(std::min<Uint64>(now_ - runFrameAt_, 100)) / 1000.);
        if (session_.requested() != requested && session_.requested()) focusSecond(*session_.requested());
    }
    runFrameAt_ = now_;
    refresh();
    // Give a pending restore the rest of the frame's preparatory work to
    // finish. Update the seek labels only after this poll, so a ready snapshot
    // can replace the transient request before those labels trigger layout.
    if (session_.previewing() && !session_.previewReady()) {
        updateLayout();
        const auto revision = session_.viewRevision();
        session_.updatePreview();
        if (session_.viewRevision() != revision) refresh();
    }
    const auto refreshLabels = [&] {
        if (shell_.screen() == Screen::game || shell_.screen() == Screen::pause || shell_.screen() == Screen::save) {
            refreshSettlementTime();
            refreshGraph(loadingVisible_);
            refreshRun();
            refreshResearch();
            refreshUtility(session_.displayed());
            if (lifeOpen_ && life_.shop) refreshShopSupport();
            refreshReadout();
        }
        const auto screen = shell_.screen();
        const bool settlementInspection = (inspectedCard_ && element("card-window").IsClassSet("settlement-anchored")) ||
            (settlementReadingOpen_ && helpPage_ != HelpPage::closed);
        // For a quick reading or appointment, keep both the graph and the
        // calendar in place. Draw them below the scrim and any overhanging
        // controls, never through the candidate or tooltip.
        const bool backdrop = screen == Screen::game && (shownOutcome_ || settlementInspection || shopOpen_ ||
            (glanceOpen_ && !libraryOpen_) || choosingVassal()) &&
            !loadingVisible_ && session_.displayed();
        if (timelineBackdrop_ != backdrop) {
            timelineBackdrop_ = backdrop;
            element("timegraph").SetClass("timeline-backdrop", backdrop);
            element("layout-dock").SetClass("timeline-backdrop", backdrop);
        }
        refreshHelp();
        updateDecisionClose();
        const bool showPassage = screen == Screen::game && !dialog_ && helpPage_ == HelpPage::closed;
        if (showPassage) {
            if (outcomePassage_) updatePassage(outcomePassage_, true);
            else if (!cardOverlayOpen()) updatePassage(recapPassage_, false);
        }
        prepareOutcomeGuidance();
        updateLayout();
        if (showPassage) {
            if (outcomePassage_) layoutPassageDigits(*outcomePassage_, true);
            else if (recapPassage_ && !cardOverlayOpen()) layoutPassageDigits(*recapPassage_, false);
        }
        fitPieceFaces();
        if (slotBook(screen)) {
            auto& book = element("slot-scroll");
            auto& cue = element("slot-scroll-cue");
            const bool overflowing = book.GetScrollHeight() > book.GetClientHeight() + 1.f;
            if (cue.IsClassSet("overflowing") != overflowing) cue.SetClass("overflowing", overflowing);
        }
    };
    refreshLabels();
    // Publish the explicit scrub in the same frame even if its replay
    // finishes after layout. Other previews can arrive on a later frame.
    if (session_.previewing() && !session_.previewReady()) {
        const auto revision = session_.viewRevision();
        session_.finishScrubForPresent();
        if (session_.viewRevision() != revision) {
            refresh();
            refreshLabels();
        }
    }
    if (audio_.enabled()) refreshAudio();
    session_.updateTransferRecovery(drag_ == Drag::graph || drag_ == Drag::wheel);
}

void View::refreshAudio()
{
    const auto window = SDL_GetRenderWindow(renderer_);
    const bool audible = shell_.screen() == Screen::game && session_.displayed() &&
        !session_.opening() && !session_.suspended() && !dialog_ && !shownOutcome_ && !moonReport_ &&
        helpPage_ == HelpPage::closed && !openingTour_ &&
        !(session_.previewing() && !session_.previewReady()) &&
        (testWindowHidden_ || !(SDL_GetWindowFlags(window) & (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED)));
    if (audible) audio_.update(session_.playbackTime(), session_.playbackRate());
    else audio_.stop();
    auto& button = element("graph-audio");
    const auto text = audio_.enabled() ? audio_.available() ? "Sound On" : "Sound unavailable" : "Sound Off";
    if (button.GetAttribute<Rml::String>("aria-label", "") != text) {
        button.SetAttribute("aria-label", text);
        button.SetClass("on", audio_.enabled() && audio_.available());
        button.SetAttribute("aria-pressed", audio_.enabled() ? "true" : "false");
    }
}

void View::drawFrame()
{
#if WAFFLE_DEVELOPMENT
    development_->beginRender();
#endif
    SDL_SetRenderClipRect(renderer_, nullptr);
    colour(renderer_, {12, 16, 17, 255});
    SDL_RenderClear(renderer_);
    const auto screen = shell_.screen();
    const bool game = screen == Screen::game;
    const bool showRun = game && !loadingVisible_;
    const bool drawDockCalendar = dockActionSlot_ != DockActionSlot::lowerRight && !document_->IsClassSet("life-dock-covered");
    outcomeGuidance_.endpoint.reset();
    const auto frame = bounds("layout-frame");
    colour(renderer_, {23, 30, 30, 255});
    SDL_RenderFillRect(renderer_, &frame);
    if (const auto* snapshot = session_.displayed(); showsAtlas() &&
        snapshot && !session_.opening() && game) {
        const auto mapStart = measureMapDraw_ ? SDL_GetTicksNS() : 0;
        const auto& growth = element("atlas-growth");
        const auto goal = growth.IsVisible(true) && selection_.region.empty() && !lifeAtlas_ && !garrisonChoosing_ ?
            growth.GetAttribute<Rml::String>("data-id", "") : std::string{};
        const RegionalMap::Display display{now_, session_.viewRevision(), reduced_,
            !session_.previewing() && drag_ != Drag::graph && !shownOutcome_,
            graphics_, lifeAtlas_ ? lifeTargets_ : garrisonHighlights_,
            overlayVisible_ && overlayTab_ == GraphTab::resources,
            session_.playbackControl() != 0 || session_.followingForecast(), goal};
        const bool pressed = drag_ == Drag::map && !moved_ && pressedRegion_ == hoveredRegion_;
        const bool worldDecision = lifeModal_ == "world";
        const auto& selected = worldDecision ? lifeTarget_ : selection_.region;
        const auto viewport = bounds("map");
        const bool awaitingLayout = !map_.baked_;
        map_.draw(renderer_, viewport, *snapshot, session_.shapes(), selected, hoveredRegion_, pressed, display);
        markersDirty_ |= awaitingLayout && map_.baked_;
        if (worldDecision) {
            const SDL_Rect clip{static_cast<int>(viewport.x), static_cast<int>(viewport.y),
                static_cast<int>(viewport.w), static_cast<int>(viewport.h)};
            SDL_SetRenderClipRect(renderer_, &clip);
        }
        if (lifeAtlas_) drawLifeRoute(*snapshot);
        crests_.draw(renderer_, map_, *snapshot, session_.shapes(), hoveredRegion_, pressed,
            element("map").IsPseudoClassSet("focus-visible"), display, session_.recoveredTransfers());
        drawVassalLocation();
        if (mapStart) mapDrawMs_ = static_cast<double>(SDL_GetTicksNS() - mapStart) / 1e6;
        for (const auto& [anchor, label] : markerLeaders_)
            line(renderer_, anchor, label, {199, 175, 120, 255});
        if (worldDecision) SDL_SetRenderClipRect(renderer_, nullptr);
    }
    if (lifeOpen_ && !lifeAtlas_ && showRun)
        drawLifePaths();
    const bool showTimeline = !document_->IsClassSet("full-decision");
    if (timelineBackdrop_ && showTimeline) {
        // The RmlUi dimmer and dialog composite over these drawing layers.
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_NONE);
        const auto dock = bounds("layout-dock");
        colour(renderer_, {21, 17, 14, 255});
        SDL_RenderFillRect(renderer_, &dock);
        bridge_.DrawTimegraphFrame(bounds("timegraph"));
        drawGraph();
        if (drawDockCalendar) drawCalendar();
    }
    if (!showRun) {
        SDL_SetRenderClipRect(renderer_, nullptr);
        drawShellGate();
    }
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND_PREMULTIPLIED);
    context_.Render();
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_NONE);
    SDL_SetRenderClipRect(renderer_, nullptr);
    if (showRun && !dialog_ && helpPage_ == HelpPage::closed) {
        if (outcomePassage_) {
            drawPassage(*outcomePassage_, true);
            drawOutcomeGuidance();
        }
        else if (recapPassage_ && lifeOpen_ && !cardOverlayOpen()) drawPassage(*recapPassage_, false);
    }
    if (showRun && showTimeline && !timelineBackdrop_ && !shownOutcome_ && !cardOverlayOpen() && helpPage_ == HelpPage::closed) {
        drawGraph();
        if (drawDockCalendar) drawCalendar();
    }
#if WAFFLE_DEVELOPMENT
    development_->endRender();
#endif
}

}
