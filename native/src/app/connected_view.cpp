#include "connected_view.hpp"
#include "connected_markup.hpp"
#include "sdl_asset_file.hpp"
#include "sdl_rml_renderer.hpp"
#if WAFFLE_DEVELOPMENT
#include "connected_dev.hpp"
#endif

#include <RmlUi/Core/Elements/ElementFormControl.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace waffle::connected {
namespace {

using Colour = std::array<Uint8, 4>;

using namespace markup;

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

constexpr std::array<const char*, 4> holderClass{"player", "crown", "neutral", "monster"};

void show(Rml::Element& element, bool visible)
{
    element.SetProperty("display", visible ? "block" : "none");
}

}

std::string View::documentMarkup(const std::string& path, const std::string& atlasCss)
{
    auto rml = waffle::readAsset(path.c_str());
    const auto before = [&](std::string_view id) {
        const auto at = rml.find("id=\"" + std::string(id) + '"');
        if (at == std::string::npos) throw std::runtime_error("Missing RML anchor: " + std::string(id));
        return rml.rfind('<', at);
    };
    constexpr std::string_view styles = "<!-- interaction styles -->";
    std::string directory = path;
    directory.resize(directory.find_last_of('/') + 1);
    rml.replace(rml.find(styles), styles.size(), "<style>" + waffle::readAsset((directory + "interaction.rcss").c_str()) +
        waffle::readAsset((directory + "connected-layout.rcss").c_str()) +
        waffle::readAsset((directory + "connected-settlement.rcss").c_str()) +
        waffle::readAsset((directory + "connected-vassal.rcss").c_str()) +
        waffle::readAsset((directory + "connected-cards.rcss").c_str()) + R"(
        #map-graphics { display: none; position: absolute; z-index: 2; right: 2%; top: 12%; width: 200dp; padding: 10dp; }
        #map-graphics .toggle { display: block; width: 100%; box-sizing: border-box; text-align: left;
            height: 32dp; margin-top: 3dp; }
        </style>)");
    rml.insert(before("notice"), R"(
        <div id="cards-layer">
            <div id="research-library" class="panel card-window" role="dialog" aria-modal="true" aria-label="Research Library">
                <div class="card-window-head"><h2>Research Library</h2>
                    <button class="button" id="library-close" data-op="cards-close">Close</button></div>
                <div id="research-progress"></div>
                <div id="research-filters"></div>
                <div id="research-results" role="status"></div>
                <div id="research-scroll" class="card-window-scroll"></div>
            </div>
            <div id="card-window" class="panel card-window" role="dialog" aria-modal="true" aria-label="Card inspector">
                <div class="card-window-head"><h2 id="card-window-title"></h2>
                    <button class="button" id="card-close" data-op="cards-close">Back</button></div>
                <div id="card-window-scroll" class="card-window-scroll"></div>
            </div>
        </div>)");
    rml.insert(before("opening"), R"(
        <div id="map-graphics" class="panel" role="group" aria-label="Map graphics">
            <button id="graphics-fog" class="toggle on" data-op="graphics-fog" aria-pressed="true">Fog On</button>
            <button id="graphics-clouds" class="toggle on" data-op="graphics-clouds" aria-pressed="true">Clouds On</button>
            <button id="graphics-shadows" class="toggle on" data-op="graphics-shadows" aria-pressed="true">Cloud shadows On</button>
            <button id="graphics-wisps" class="toggle on" data-op="graphics-wisps" aria-pressed="true">Wisps On</button>
            <button id="graphics-water" class="toggle on" data-op="graphics-water" aria-pressed="true">Water animation On</button>
        </div>)");
    constexpr std::string_view marker = "<!-- atlas styles -->";
    rml.replace(rml.find(marker), marker.size(), atlasCss);
    rml.insert(before("life-chart"), "<div id=\"life-hud\" role=\"group\" aria-label=\"Vassal status\"></div>");
    // RmlUi owns the calendar texture, which the SDL wheel renderer also samples.
    const auto play = rml.find('>', before("play"));
    if (play == std::string::npos) throw std::runtime_error("Unclosed RML play element");
    rml.insert(play + 1,
        "<div style=\"position:absolute;width:1px;height:1px;pointer-events:none;"
        "decorator:image(/connected-calendar fill);\"></div>");
    return rml;
}

View::View(Rml::Context& context, SDL_Renderer* renderer, Session& session, Selection& selection, Shell& shell,
           Artwork art, SdlRmlRenderer& bridge)
    : context_(context), renderer_(renderer), bridge_(bridge), session_(session), selection_(selection), shell_(shell),
      sprites_(std::move(art.sprites)), crests_(std::move(art.crests))
{
    if (!Rml::LoadFontFace(gameAssetPath("ui/LatoLatin-Regular.ttf"), "Lato", Rml::Style::FontStyle::Normal,
            Rml::Style::FontWeight::Auto, true))
        throw std::runtime_error("Could not load native UI font");
    auto model = context_.CreateDataModel("connected");
    if (!model || !model.Bind("clock", &currentClock_) || !model.Bind("status", &currentStatus_) ||
        !model.Bind("progress", &currentProgress_))
        throw std::runtime_error("Could not bind the connected view");
    bindings_ = model.GetModelHandle();
    const auto rml = documentMarkup(gameAssetPath("ui/connected.rml"), art.css);
    document_ = context.LoadDocumentFromMemory(rml, "connected.rml");
    if (!document_) throw std::runtime_error("Could not load the connected view");
    loadPresentationText(gameAssetPath("ui/presentation.json"));
#if WAFFLE_DEVELOPMENT
    development_ = std::make_unique<DevelopmentUi>(*this, rml, std::move(art.css));
#endif
    element("panel-content").SetInnerRML(
        "<div id=\"settlement-head\"></div><button id=\"settlement-time\" data-op=\"help-pin\" data-id=\"Settlement time\""
        " data-help=\"The settlement shows the viewed second. Only Live permits decisions.\" aria-label=\"Settlement time help\"></button>"
        "<div id=\"settlement-scroll\" role=\"tabpanel\"></div>");
    graphPlot_ = &element("plot");
    calendarWheels_ = {&element("graph-sun"), &element("graph-moon")};
    calendarLabels_ = {static_cast<Rml::ElementText*>(element("graph-season").GetChild(0)),
        static_cast<Rml::ElementText*>(element("graph-phase").GetChild(0))};
    tenureButtons_ = {&element("graph-tenure"), &element("graph-tenure-prev"), &element("graph-tenure-next")};
    calendarSprites_[0] = art.calendarFrames.at("solar-wheel");
    calendarSprites_[1] = art.calendarFrames.at("moon-wheel");
    std::string phaseTabs;
    for (std::size_t i = 0; i < moonPhases.size(); ++i) {
        const auto& phase = moonPhases[i];
        calendarSprites_[i + 2] = art.calendarFrames.at(phase.id);
        phaseTabs += "<button class=\"tab\" id=\"moon-" + std::string(phase.id) +
            "\" data-op=\"graph-moon-phase\" data-id=\"" + phase.id + "\">" + phase.name + "</button>";
    }
    element("graph-moon-tabs").SetInnerRML(phaseTabs);
#if defined(__ANDROID__)
    document_->SetClass("touch-screen", true);
#endif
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
    if (mapCursor_) SDL_SetCursor(SDL_GetDefaultCursor());
    document_->RemoveEventListener(Rml::EventId::Click, this);
    document_->RemoveEventListener(Rml::EventId::Change, this);
    document_->Close();
    context_.RemoveDataModel("connected");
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

void View::syncWindow()
{
    int width = 0, height = 0;
    SDL_GetRenderOutputSize(renderer_, &width, &height);
    if (width <= 0 || height <= 0) return;
    context_.SetDimensions({width, height});
    const auto window = SDL_GetRenderWindow(renderer_);
#if defined(__ANDROID__)
    density_ = std::max(1.f, SDL_GetWindowDisplayScale(window));
#else
    density_ = std::clamp(std::min(width / 1120.f, height / 640.f), .78f, 1.5f);
#endif
    context_.SetDensityIndependentPixelRatio(density_);
    SDL_Rect safe{};
    SDL_FPoint start{}, end{static_cast<float>(width), static_cast<float>(height)};
    if (SDL_GetWindowSafeArea(window, &safe) && safe.w > 0 && safe.h > 0) {
        SDL_RenderCoordinatesFromWindow(renderer_, static_cast<float>(safe.x), static_cast<float>(safe.y),
            &start.x, &start.y);
        SDL_RenderCoordinatesFromWindow(renderer_, static_cast<float>(safe.x + safe.w),
            static_cast<float>(safe.y + safe.h), &end.x, &end.y);
    }
    SDL_Log("Viewport %dx%d px, %.2f px/dp, safe %.0f,%.0f-%.0f,%.0f", width, height, density_,
        start.x, start.y, end.x, end.y);
    auto& root = element("safe-content");
    root.SetProperty("left", number(start.x) + "px");
    root.SetProperty("top", number(start.y) + "px");
    root.SetProperty("width", number(end.x - start.x) + "px");
    root.SetProperty("height", number(end.y - start.y) + "px");
    markersDirty_ = true;
    updateLayout();
}

std::optional<std::string> View::hit(SDL_FPoint point) const
{
    const auto* view = session_.displayed();
    if (!view || session_.opening() || shell_.screen() != Screen::game || (lifeOpen_ && !lifeAtlas_) || dialog_) return {};
    const auto map = bounds("map");
    if (!contains(map, point) || contains(bounds("map-tools"), point) || contains(bounds("atlas-totals"), point) ||
        contains(bounds("legend"), point) || (graphicsOpen_ && contains(bounds("map-graphics"), point)) ||
        (chaosOpen_ && contains(bounds("chaos-panel"), point))) return {};
    if (const auto* crest = crests_.hit(point)) return view->regions[crest->region].id;
    for (const auto& [label, index] : markerTargets_)
        if (index < view->regions.size() && contains(label, point)) return view->regions[index].id;
    if (const auto target = map_.hit(point, map, *view, session_.shapes())) return view->regions[target->region].id;
    return {};
}

std::optional<std::size_t> View::cardAt(SDL_FPoint point) const
{
    const auto* board = document_->GetElementById("board");
    if (!board || !contains(bounds("settlement-scroll"), point)) return {};
    for (int i = 0; i < board->GetNumChildren(); ++i) {
        auto* card = board->GetChild(i);
        const auto offset = card->GetAbsoluteOffset(Rml::BoxArea::Border);
        const auto size = card->GetBox().GetSize(Rml::BoxArea::Border);
        if (contains({offset.x, offset.y, size.x, size.y}, point)) return static_cast<std::size_t>(i);
    }
    return {};
}

bool View::canStage(const Snapshot& snapshot, const Region* site) const
{
    return !session_.previewing() && !session_.busy() && site && site->holder == Holder::player &&
        site->id == snapshot.vassalRegion &&
        std::ranges::any_of(snapshot.choices, [](const auto& choice) { return choice.kind == Decision::reorder; });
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
    placed.push_back(bounds("legend"));
    placed.push_back(bounds("map-tools"));
    placed.push_back(bounds("atlas-totals"));
    positionVassalLocation(*snapshot, area, placed);
    crests_.position(map_, area, *snapshot, shapes, selection_.region, hoveredRegion_, density_, placed);
    const auto priority = [&](const Region& region) {
        if (region.id == selection_.region) return 0;
        if (region.id == hoveredRegion_) return 1;
        if (region.id == snapshot->capital || region.holder == Holder::player) return 2;
        return region.holder == Holder::monster ? 3 : 4;
    };
    for (int tier = 0; tier < 5; ++tier) {
        for (int i = 0; i < markers.GetNumChildren(); ++i) {
            const auto index = static_cast<std::size_t>(i);
            const auto& region = snapshot->regions[index];
            if (priority(region) != tier) continue;
            auto& marker = *markers.GetChild(i);
            marker.SetClass("hovered", region.id == hoveredRegion_);
            const auto point = map_.project(shapes[index].label, area);
            const auto size = marker.GetBox().GetSize(Rml::BoxArea::Border);
            const bool pinned = tier < 2;
            const bool inside = contains(area, point);
            bool visible = false;
            if ((inside || pinned) && size.x + 4 < area.w && size.y + 4 < area.h) {
                const float anchorX = std::clamp(point.x - area.x, 2.f, area.w - 2);
                const float anchorY = std::clamp(point.y - area.y, 2.f, area.h - 2);
                const float gap = 7.f * density_;
                const auto place = [&](float offsetX, float offsetY) {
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
                    if (pinned && (!inside || std::hypot(from.x - to.x, from.y - to.y) > gap + 2))
                        markerLeaders_.emplace_back(from, to);
                    return true;
                };
                const float above = -size.y - gap;
                visible = place(0, gap) || place(0, above);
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
    if (dialogClosedAt_ && (reduced_ || now_ - dialogClosedAt_ >= 90)) {
        show(element("reform-dialog"), false);
        dialogClosedAt_ = 0;
    }
    if (shell_.screen() == Screen::title || shell_.screen() == Screen::load || shell_.screen() == Screen::import) {
        return;
    }
    if (!session_.previewing()) refreshLifeFlow();
    if (const auto* live = session_.liveSnapshot()) map_.prepare(session_.mapGeography(), *live);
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
            if (pendingAction_ == "reform") {
                selection_.card.reset();
                selection_.destination.reset();
                show(element("reform-dialog"), false);
                dialogClosedAt_ = 0;
                notify("Practice Reform complete. Updating the forecast.");
            } else if (pendingAction_ == "garrison") {
                notify("Garrison support updated.");
            } else if (pendingAction_ == "life" || pendingAction_ == "shop") {
                if (pendingAction_ == "shop") {
                    shopDraft_ = session_.shopDraft();
                    resetShopSelection();
                    shopError_.clear();
                }
                if (lifeOpen_ && session_.lifeResolution()) notify("");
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
        markerSizesDirty_ |= selectedRegion_.empty() != selection_.region.empty();
        if (selectedRegion_ != selection_.region && snapshot && !selection_.region.empty()) {
            const auto chosen = std::ranges::find(snapshot->regions, selection_.region, &Region::id);
            if (chosen != snapshot->regions.end())
                map_.focus(session_.shapes()[static_cast<std::size_t>(chosen - snapshot->regions.begin())].label);
        }
        refreshPanel(snapshot);
        refreshComingDark(snapshot);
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
    if ((!lifeOpen_ || lifeAtlas_) && (map_.animate(now_, reduced_) || markersDirty_)) {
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
        helpPage_ == HelpPage::closed && !openingTour_ && (session_.playbackRate() || session_.followingForecast())) {
        const auto requested = session_.requested();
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
        const bool backdrop = (screen == Screen::pause || screen == Screen::save || shownOutcome_) &&
            !loadingVisible_ && session_.displayed();
        if (timelineBackdrop_ != backdrop) {
            timelineBackdrop_ = backdrop;
            element("timegraph").SetClass("timeline-backdrop", backdrop);
        }
        refreshHelp();
        updateLayout();
    };
    refreshLabels();
    // Last chance before drawing: a restore that finished during layout is
    // presented this frame instead of the next. That costs a second layout on
    // the frame where it lands, which is cheaper than a frame of scrub latency.
    if (session_.previewing() && !session_.previewReady()) {
        const auto revision = session_.viewRevision();
        session_.updatePreview();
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
        !session_.opening() && !session_.suspended() && !dialog_ && !shownOutcome_ && !seriesMenu_ && !moonReport_ &&
        helpPage_ == HelpPage::closed && !openingTour_ &&
        !(session_.previewing() && !session_.previewReady()) &&
        !(SDL_GetWindowFlags(window) & (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED));
    if (audible) audio_.update(session_.playbackTime(), session_.playbackRate());
    else audio_.stop();
    auto& button = element("graph-audio");
    const auto text = audio_.enabled() ? audio_.available() ? "Sound On" : "Sound unavailable" : "Sound Off";
    if (button.GetInnerRML() != text) {
        button.SetInnerRML(text);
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
    colour(renderer_, {22, 24, 20, 255});
    SDL_RenderClear(renderer_);
    const auto screen = shell_.screen();
    if (const auto* snapshot = session_.displayed(); (!lifeOpen_ || lifeAtlas_) && snapshot && !session_.opening() &&
        (screen == Screen::game || screen == Screen::pause || screen == Screen::save)) {
        const auto mapStart = measureMapDraw_ ? SDL_GetTicksNS() : 0;
        const RegionalMap::Display display{now_, session_.viewRevision(), reduced_,
            !session_.previewing() && drag_ != Drag::graph && screen == Screen::game && !shownOutcome_,
            graphics_, lifeAtlas_ ? lifeTargets_ : garrisonHighlights_};
        const bool pressed = drag_ == Drag::map && !moved_ && pressedRegion_ == hoveredRegion_;
        map_.draw(renderer_, bounds("map"), *snapshot, session_.shapes(), selection_.region, hoveredRegion_, pressed, display);
        if (lifeAtlas_) drawLifeRoute(*snapshot);
        crests_.draw(renderer_, map_, *snapshot, session_.shapes(), hoveredRegion_, pressed,
            element("map").IsPseudoClassSet("focus-visible"), display, session_.recoveredTransfers());
        drawVassalLocation();
        if (mapStart) mapDrawMs_ = static_cast<double>(SDL_GetTicksNS() - mapStart) / 1e6;
        for (const auto& [anchor, label] : markerLeaders_)
            line(renderer_, anchor, label, {199, 175, 120, 255});
    }
    if (lifeOpen_ && !lifeAtlas_ && (screen == Screen::game || screen == Screen::pause || screen == Screen::save))
        drawLifePaths();
    if (timelineBackdrop_) {
        // The RmlUi dimmer and dialog composite over these drawing layers.
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_NONE);
        const auto panel = bounds("timegraph");
        colour(renderer_, previewing_ ? Colour{32, 43, 50, 255} : Colour{36, 35, 29, 255});
        SDL_RenderFillRect(renderer_, &panel);
        drawGraph();
        drawCalendar();
    }
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND_PREMULTIPLIED);
    context_.Render();
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_NONE);
    SDL_SetRenderClipRect(renderer_, nullptr);
    if (screen == Screen::game && !shownOutcome_ && !cardOverlayOpen() && helpPage_ == HelpPage::closed) {
        drawGraph();
        if (!loadingVisible_) drawCalendar();
    }
#if WAFFLE_DEVELOPMENT
    development_->endRender();
#endif
}

}
