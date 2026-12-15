#include "connected_smoke.hpp"
#if WAFFLE_DEV_CASES
#include "connected_cases.hpp"
#endif
#include "connected_markup.hpp"
#include "connected_view.hpp"
#include "connected_vassal_view.hpp"
#include "core/sha256.hpp"
#include "diagnostics.hpp"
#include "frame_stats.hpp"
#include "sdl_asset_file.hpp"
#include "sim/practice/stock.hpp"
#include "sim/settlement/mandates.hpp"
#include "sim/territory/detail.hpp"
#include "timegraph/anchor.hpp"

#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/ElementText.h>
#include <RmlUi/Core/FontEngineInterface.h>
#include <RmlUi/Core/Elements/ElementFormControlSelect.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <numeric>
#include <thread>

namespace waffle::connected {
namespace {

void require(bool condition, const char* message)
{
    if (condition) return;
    // Exception text is withheld from diagnostics; the console names the check.
    std::fprintf(stderr, "smoke: %s\n", message);
    throw std::runtime_error(message);
}

void checkCalendarPassage()
{
    constexpr CalendarPassage span{0, 64, 6, 32};
    const auto close = [](double a, double b) { return std::abs(a - b) < 1e-8; };
    const auto start = sampleCalendarPassage(span, 0);
    const auto wound = sampleCalendarPassage(span, 180);
    const auto mid = sampleCalendarPassage(span, 1040);
    const auto settled = sampleCalendarPassage(span, 1900);
    const auto locked = sampleCalendarPassage(span, 2200);
    require(start.second == 0 && start.digits == std::array<Second, 3>{0, 0, 0} &&
        start.sunTurns == 0 && start.moonTurns == 0 && wound.progress == 0 && close(wound.recoil, 0) &&
        close(sampleCalendarPassage(span, 90).recoil, -.035), "Clock wind-up moved an elapsed reading");
    require(mid.progress == .5 && mid.second == 32 && mid.digits == std::array<Second, 3>{1, 0, 0} &&
        close(mid.sunTurns, 1) && close(mid.moonTurns, 31. / 6) && mid.lift[0] == 4,
        "Recap midpoint omitted a whole turn or a counter rollover");
    require(settled.progress == 1 && settled.second == 64 && settled.lift[0] == 4 && !settled.locked &&
        sampleCalendarPassage(span, 1975).recoil > 0 && sampleCalendarPassage(span, 1985).lift[0] == 0 &&
        locked.locked && locked.digits == std::array<Second, 3>{2, 0, 0} && close(locked.sunTurns, 2) &&
        close(locked.moonTurns, 63. / 6), "Clock did not rebound and lock at the exact endpoint");
    const auto at = [](Second second) { return sampleCalendarPassage({0, second, 12, 32}, 1900); };
    require(at(1).moonTurns == 0 && at(1).digits == std::array<Second, 3>{0, 0, 0} &&
        at(2).digits == std::array<Second, 3>{0, 0, 1} && at(2).lift[2] == 4 &&
        at(11).digits == std::array<Second, 3>{0, 0, 5} && at(12).digits == std::array<Second, 3>{0, 1, 0} &&
        at(31).digits == std::array<Second, 3>{0, 2, 3} && at(32).digits == std::array<Second, 3>{1, 0, 0},
        "Clock second one or phase, Moon and Year boundary changed buckets");
    const auto projected = sampleCalendarPassage({0, 90, 6, 32, 7}, 2200);
    require(projected.digits == std::array<Second, 3>{7, 4, 5} && close(projected.sunTurns, 1 + 26. / 32) &&
        close(projected.moonTurns, 2 + 5. / 6) && projected.moonPhase == 5,
        "Extinction compression or authoritative readings changed");
}

bool canReorder(const Snapshot& view)
{
    return std::ranges::any_of(view.choices, [](const auto& choice) { return choice.kind == Decision::reorder; });
}

}

struct InteractionProbe {
    void checkShopTickets();
    View& view;
    const SmokeFrame& present;

    void lifeMap(Session& session, const SaveSlots& store, const std::filesystem::path& shop);
    void vassalDecisions(Session&, const SaveSlots&, const std::filesystem::path& fixtures);
    void settlement(Session& session);
    void chaos(Session& session);
    void research(Session& session);
    void crests(Session& session);
    void stockRecovery(Session& session);
    void run(Session& session, const SaveSlots& store);
    void timeInspection(Session& session);
    void fit(std::string_view checkpoint);
    void regionalShell(Session& session, const SaveSlots& store, bool fromTitle);
#if WAFFLE_DEV_CASES
    void nextChoices(Session& session);
    void regionalRelics(Session& session);
    void regionalAtlas(Session& session);
    void regionalShop(Session& session);
    void regionalBoard(Session& session);
    void courtPlacement(Session& session);
#endif
    void shellRecovery(Session& session, const SaveSlots& store);
    void shellPreferences(Session& session);
    void territory(Session& session, const SaveSlots& store, const std::filesystem::path& fixture);
    bool reduced() const { return view.document_->IsClassSet("reduce-motion"); }

    Rml::Element& control(const char* selector)
    {
        auto* element = view.document_->QuerySelector(selector);
        if (!element) throw std::runtime_error(std::string("Interactive control is missing: ") + selector);
        return *element;
    }

    SDL_FPoint center(Rml::Element& element)
    {
        const auto at = element.GetAbsoluteOffset(Rml::BoxArea::Border) +
            element.GetBox().GetSize(Rml::BoxArea::Border) * .5f;
        return {at.x, at.y};
    }

    void pointer(Uint32 type, SDL_FPoint point, bool touch = false)
    {
        SDL_RenderCoordinatesToWindow(view.renderer_, point.x, point.y, &point.x, &point.y);
        SDL_Event event{};
        event.type = type;
        if (type == SDL_EVENT_MOUSE_MOTION) {
            event.motion.x = point.x;
            event.motion.y = point.y;
            event.motion.which = touch ? SDL_TOUCH_MOUSEID : 0;
        } else {
            event.button.button = SDL_BUTTON_LEFT;
            event.button.x = point.x;
            event.button.y = point.y;
            event.button.which = touch ? SDL_TOUCH_MOUSEID : 0;
        }
        require(view.input(event), "Pointer closed the connected view");
    }

    void key(SDL_Keycode keycode, SDL_Keymod modifiers = SDL_KMOD_NONE)
    {
        SDL_Event event{};
        event.type = SDL_EVENT_KEY_DOWN;
        event.key.key = keycode;
        event.key.mod = modifiers;
        require(view.input(event), "Keyboard closed the connected view");
        event.type = SDL_EVENT_KEY_UP;
        require(view.input(event), "Keyboard release closed the connected view");
    }

    void finger(Uint32 type, SDL_FingerID id, SDL_FPoint point, Uint64 timestamp = 0)
    {
        int width{}, height{};
        require(SDL_GetWindowSize(SDL_GetRenderWindow(view.renderer_), &width, &height), "Missing touch window size");
        SDL_RenderCoordinatesToWindow(view.renderer_, point.x, point.y, &point.x, &point.y);
        SDL_Event event{};
        event.type = type;
        event.tfinger.timestamp = timestamp;
        event.tfinger.fingerID = id;
        event.tfinger.x = point.x / width;
        event.tfinger.y = point.y / height;
        require(view.input(event), "Finger closed the connected view");
    }

    void click(const char* selector, bool touch = false)
    {
        const std::string_view target = selector;
        if ((target == "#save-game" || target == "#title-game") && view.shell_.screen() == Screen::game)
            click("#game-menu", touch);
        auto& button = control(selector);
        button.ScrollIntoView(Rml::ScrollAlignment::Nearest);
        present(nullptr);
        const auto at = center(button);
        pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, at, touch);
        pointer(SDL_EVENT_MOUSE_BUTTON_UP, at, touch);
        present(nullptr);
    }

    // Press and release the Hold lever where its handle would sit for the
    // given control (-4..4), mirroring the lever's 1.5 power curve.
    void lever(double value, bool touch = false)
    {
        auto& track = control("#run-controls");
        present(nullptr);
        const auto offset = track.GetAbsoluteOffset(Rml::BoxArea::Border);
        const auto size = track.GetBox().GetSize(Rml::BoxArea::Border);
        const auto norm = std::copysign(std::pow(std::min(1., std::abs(value) / 4.), 1. / 1.5), value);
        const SDL_FPoint at{offset.x + size.x * .5f,
            offset.y + size.y * static_cast<float>(.02 + .8 * (1. - norm) / 2. + .08)};
        pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, at, touch);
        pointer(SDL_EVENT_MOUSE_BUTTON_UP, at, touch);
        present(nullptr);
    }

    void settingsClick(const char* selector, bool touch = false)
    {
        const bool opened = !view.graphicsOpen_;
        if (opened) click("#graphics", touch);
        click(selector, touch);
        if (opened) click("#graphics", touch);
    }

    void scrub(Second second, Uint32 type)
    {
        const auto area = view.plot();
        finger(type, 1, {view.xAt(second), area.y + area.h / 2});
    }

    void touchHelp()
    {
        auto& card = control("[data-op=settlement-practice][data-id='1']");
        card.ScrollIntoView(Rml::ScrollAlignment::Nearest);
        present(nullptr);
        const auto at = center(card);
        finger(SDL_EVENT_FINGER_DOWN, 1, at);
        SDL_Delay(460);
        present(nullptr);
        require(view.longPress_ && !view.currentHelp_.empty(), "Touch hold did not expose Practice help");
        finger(SDL_EVENT_FINGER_UP, 1, at);
        present(nullptr);
    }

    void selectCapital(const Session& session, const Selection& selection)
    {
        const auto& regions = session.displayed()->regions;
        const auto capital = std::ranges::find(regions, session.displayed()->capital, &Region::id);
        require(capital != regions.end(), "Capital marker is missing");
        const auto i = static_cast<std::size_t>(capital - regions.begin());
        const auto point = view.map_.project(session.shapes()[i].label, view.bounds("map"));
        finger(SDL_EVENT_FINGER_DOWN, 1, point);
        finger(SDL_EVENT_FINGER_UP, 1, point);
        pointer(SDL_EVENT_MOUSE_MOTION, {5, 5});
        require(selection.region == capital->id, "Map selection did not open the capital");
    }

    void touchCamera()
    {
        const auto area = view.bounds("map");
        const SDL_FPoint left{area.x + area.w * .35f, area.y + area.h * .4f};
        const SDL_FPoint right{area.x + area.w * .65f, left.y};
        const auto original = view.map_.project({.2, .2}, area);
        finger(SDL_EVENT_FINGER_DOWN, 1, left);
        finger(SDL_EVENT_FINGER_MOTION, 1, {left.x + 25, left.y});
        require(std::abs(view.map_.project({.2, .2}, area).x - original.x) > 15, "Finger pan did not move the camera");
        finger(SDL_EVENT_FINGER_DOWN, 2, right);
        const auto before = view.map_.project({.8, .2}, area).x - view.map_.project({.2, .2}, area).x;
        finger(SDL_EVENT_FINGER_MOTION, 2, {right.x + 30, right.y});
        const auto after = view.map_.project({.8, .2}, area).x - view.map_.project({.2, .2}, area).x;
        require(after > before + 10, "Pinch did not increase camera scale");
        finger(SDL_EVENT_FINGER_UP, 1, {left.x + 25, left.y});
        finger(SDL_EVENT_FINGER_UP, 2, {right.x + 30, right.y});
        require(view.drag_ == View::Drag::none && view.selection_.region.empty(), "Pinch release selected a region");
        view.map_.reset();
        view.markersDirty_ = true;
        present(nullptr);
    }

    void shell(Session& session, const SaveSlots& store);
    void forecast(Session& session);
    void mapInteraction(Session& session);
    void mapTransition(Session& session);
    void atlasCapture(Session& session);
    void mapScrub(Session& session);
    void mapGraphics(Session& session);


};

void InteractionProbe::fit(std::string_view checkpoint)
{
    using Rml::BoxArea;
    using Rml::Style::Overflow;
    // A slot book, catalogue or contextual reading is a viewport onto a
    // variable-length collection. Its frame, heading and controls still fit.
    constexpr std::array<std::string_view, 12> scrollCollections{
        "slot-scroll", "research-scroll", "card-window-scroll", "card-window-symbols", "card-reference-scroll",
        "help-pin-scroll", "shop-market", "shop-recovery",
        "settlement-reading-scroll", "life-option-reading", "life-world-reading", "life-inspector",
    };
    constexpr std::array primary{
        "header", "screen-dock", "graph-control-row", "graph-labels", "run-controls", "graph-moon-reference",
        "panel", "settlement-scroll", "life-candidate-rail", "life-tableau",
        "research-library", "card-glance-panel", "card-window", "card-window-symbols", "card-reference-scroll", "shop-decision", "shop-composer",
        "realm-board",
        "shell-content", "shell-panel", "opening", "outcome-dialog", "help-pin-panel", "coming-dark",
    };
    constexpr std::array<std::string_view, 6> captionFrames{
        "header", "dock-settlement", "life-toggle", "dock-atlas", "graph-moon-reference", "settlement-time",
    };
    const auto named = [](const auto& names, const Rml::String& id) {
        return std::ranges::any_of(names, [&](std::string_view name) { return name == id; });
    };
    const auto rect = [](Rml::Element& node, BoxArea area) {
        const auto at = node.GetAbsoluteOffset(area);
        const auto size = node.GetBox().GetSize(area);
        return SDL_FRect{at.x, at.y, size.x, size.y};
    };
    const auto fits = [](SDL_FRect inner, SDL_FRect outer, float tolerance) {
        return inner.x >= outer.x - tolerance && inner.y >= outer.y - tolerance &&
            inner.x + inner.w <= outer.x + outer.w + tolerance && inner.y + inner.h <= outer.y + outer.h + tolerance;
    };
    const float rounding = std::max(2.f, view.density_);
    const auto fail = [&](const Rml::Element& node, std::string_view reason) {
        const auto name = node.GetId().empty() ? node.GetClassNames() : "#" + node.GetId();
        const auto mode = view.lifeModal_.empty() ? "" : " (" + view.lifeModal_ + ")";
        const auto message = "Fit " + std::string(checkpoint) + mode + ": " + name + " " + std::string(reason);
        SDL_LogError(SDL_LOG_CATEGORY_TEST, "%s", message.c_str());
        throw std::runtime_error(message);
    };
    auto& root = view.element(view.shell_.screen() == Screen::game && !view.loadingVisible_ ?
        "layout-frame" : "safe-content");
    const auto outer = rect(root, BoxArea::Content);
    for (const auto* id : primary) {
        auto* panel = view.document_->GetElementById(id);
        if (!panel || !panel->IsVisible(true)) continue;
        if (!fits(rect(*panel, BoxArea::Border), outer, rounding)) fail(*panel, "extends outside the fitted area");
    }
    if (view.stageAdvanceOpen_ && !fits(rect(view.element("settlement-reading"), BoxArea::Border), outer, rounding))
        fail(view.element("settlement-reading"), "extends outside the fitted area");
    const auto audit = [&](auto&& visit, Rml::Element& node) -> void {
        if (!node.IsVisible(true)) return;
        if (node.IsClassSet("shop-tableau")) {
            const auto* host = view.lifeModal_ == "specialty" ? "life-tableau-body" : "shop-composer";
            if (!fits(rect(node, BoxArea::Border), rect(view.element(host), BoxArea::Padding), rounding))
                fail(node, "extends outside the Shop board area");
        }
        const bool stageReading = view.stageAdvanceOpen_ && node.GetId() == "settlement-reading-scroll";
        if (named(scrollCollections, node.GetId()) && !stageReading) return;
        const auto& style = node.GetComputedValues();
        const bool fixedReading = node.IsClassSet("settlement-population-panel") || node.IsClassSet("census-population");
        if ((fixedReading || style.overflow_y() == Overflow::Auto || style.overflow_y() == Overflow::Scroll) &&
            node.GetScrollHeight() > node.GetClientHeight() + rounding)
            fail(node, "requires vertical scrolling (" + std::to_string(static_cast<int>(node.GetScrollHeight())) +
                "px of content in " + std::to_string(static_cast<int>(node.GetClientHeight())) + "px)");
        if (auto* text = rmlui_dynamic_cast<Rml::ElementText*>(&node); text && text->GetFontFaceHandle()) {
            const auto& metrics = Rml::GetFontEngineInterface()->GetFontMetrics(text->GetFontFaceHandle());
            const auto offset = text->GetAbsoluteOffset();
            for (const auto& line : text->GetLines()) {
                if (line.width == 0) continue;
                const auto origin = offset + line.position;
                const SDL_FRect ink{origin.x, origin.y - metrics.ascent, static_cast<float>(line.width),
                    metrics.ascent + metrics.descent};
                for (auto* parent = text->GetParentNode(); parent && parent != &root; parent = parent->GetParentNode()) {
                    const auto& clip = parent->GetComputedValues();
                    const bool caption = parent->IsClassSet("marker") || named(captionFrames, parent->GetId());
                    if (!caption && clip.overflow_x() == Overflow::Visible && clip.overflow_y() == Overflow::Visible) continue;
                    const auto box = rect(*parent, BoxArea::Padding);
                    const bool ellipsis = clip.text_overflow() != Rml::Style::TextOverflow::Clip;
                    if ((!ellipsis && (caption || clip.overflow_x() != Overflow::Visible) &&
                            (ink.x < box.x - rounding || ink.x + ink.w > box.x + box.w + rounding)) ||
                        ((caption || clip.overflow_y() != Overflow::Visible) &&
                            (ink.y < box.y - rounding || ink.y + ink.h > box.y + box.h + rounding)))
                        fail(*parent, "clips text '" + line.text + "' (ink " + std::to_string(static_cast<int>(ink.w)) + "x" +
                            std::to_string(static_cast<int>(ink.h)) + " in " + std::to_string(static_cast<int>(box.w)) + "x" +
                            std::to_string(static_cast<int>(box.h)) + ")");
                }
            }
        }
        for (int i = 0; i < node.GetNumChildren(); ++i) visit(visit, *node.GetChild(i));
    };
    auto& surface = view.element(view.shell_.screen() == Screen::game && !view.loadingVisible_ ?
        "layout-frame" : "shell-content");
    audit(audit, surface);
    // A single caption can fit the hit target and still hug its top rail.
    // Compare actual text baselines, including stacked labels, with each
    // control's centre. The frame itself can have a one-sided gold bevel.
    if (surface.GetId() == "layout-frame") {
        for (const auto* id : {"run-calendar", "run-outcome", "run-tenures", "realm-prestige", "game-menu",
                "research-hud", "time-state", "settlement-tab-0", "settlement-tab-1"}) {
            auto* control = view.document_->GetElementById(id);
            if (!control || !control->IsVisible(true)) continue;
            const auto box = rect(*control, BoxArea::Border);
            float top = box.y + box.h, bottom = box.y;
            const auto lines = [&](auto&& visit, Rml::Element& node) -> void {
                if (!node.IsVisible(true)) return;
                if (auto* text = rmlui_dynamic_cast<Rml::ElementText*>(&node); text && text->GetFontFaceHandle()) {
                    const auto& metrics = Rml::GetFontEngineInterface()->GetFontMetrics(text->GetFontFaceHandle());
                    for (const auto& line : text->GetLines()) {
                        if (!line.width) continue;
                        const auto baseline = text->GetAbsoluteOffset().y + line.position.y;
                        top = std::min(top, baseline - metrics.ascent);
                        bottom = std::max(bottom, baseline + metrics.descent);
                    }
                }
                for (int i = 0; i < node.GetNumChildren(); ++i) visit(visit, *node.GetChild(i));
            };
            lines(lines, *control);
            const auto offset = (top + bottom - 2 * box.y - box.h) / 2;
            if (bottom > top && std::abs(offset) > std::max(2.f, view.density_ * 2.5f))
                fail(*control, "has an off-centre caption (" + markup::number(offset / view.density_, 1) + "dp)");
        }
    }
}

void checkScreenFit(View& view, std::string_view checkpoint)
{
    const SmokeFrame frame;
    InteractionProbe{view, frame}.fit(checkpoint);
}

void InteractionProbe::regionalShell(Session& session, const SaveSlots& store, bool fromTitle)
{
    auto& shell = view.shell_;
    if (fromTitle) {
        require(control("#title-prototype").IsVisible(true), "The title omitted the prototype label");
        present("regional-title");
#if WAFFLE_DEV_CASES
        click("[data-op=dev-tools]", true);
        require(control("[data-op=dev-other-ruleset]").GetInnerRML() == "New game · Standard rules",
            "Developer tools did not expose standard rules");
        click("[data-op=dev-other-ruleset]", true);
        require(shell.screen() == Screen::newGame && !shell.newGameRegionalStages(),
            "Developer tools did not open the standard slot book");
        click("[data-op=back-slots]", true);
#endif
        click("[data-op=title-setup]", true);
        static_cast<Rml::ElementFormControl&>(control("#seed")).SetValue("42");
        click("[data-op=start]", true);
    } else {
        click("[data-op=dev-tools]", true);
        present("regional-launcher");
        click("[data-op=dev-other-ruleset]", true);
    }
    require(shell.screen() == Screen::newGame && shell.newGameRegionalStages(), "Prototype did not open the slot book");
    require(control("#shell-panel .slot-head h2").GetInnerRML() == "New game · Regional Stages",
        "Regional Stages slot book has the wrong heading");
    present("regional-new-game");
    click("[data-op=slot][data-id='1']", true);
    waitFor(session, [&] {
        shell.update();
        return view.openingReady() && session.liveSnapshot() && view.terrainReady() &&
            store.inspect(Slot::first).metadata.has_value();
    }, present);
    require(session.liveSnapshot()->realm.has_value() && session.mapGeography()->seed == 42,
        "Regional New Game did not launch Regional Stages with the entered seed");
    if (view.openingTour_) {
        present("regional-tour");
        require(!view.element("atlas-growth").IsVisible(true), "Skip to outcome overlaps the Atlas goal");
        click("#opening-skip", true);
    }
    present(nullptr);
    if (session.previewing()) click("#live", true);
    present("regional-opened");
    const auto original = session.liveDigest();
    require(control("#research-hud").GetInnerRML().find("Library") != std::string::npos &&
        !view.element("run-best").IsVisible(true), "Regional HUD still shows Research or duplicate tenure statistics");
    click("#research-hud", true);
    present("regional-library");
    require(view.libraryOpen_ && control("#library-title").GetInnerRML() == "Card Library" &&
        control("#research-progress").GetInnerRML().find("Town") != std::string::npos &&
        control("#research-progress").GetInnerRML().find("Diamond") != std::string::npos,
        "Regional Library is missing the local development ladder");
    click("#library-close", true);
    // A fresh regional opening has no appointed Vassal. Choose from a
    // different second, then dismiss over the exact control we used to need.
    const auto live = session.liveSnapshot()->second;
    waitFor(session, [&] { return session.chart().through.value_or(live) > live; }, present);
    require(session.scrub(live + 1), "Opening forecast unavailable before appointment");
    waitFor(session, [&] { return session.previewReady(); }, present);
    const auto returnPad = center(control("#live"));
    present("regional-before-appointment");
    click("#life-toggle", true);
    present("regional-founder");
    require(view.choosingVassal() && !view.lifeReadOnly_ && !session.previewing() &&
        session.displayedDigest() == original, "Opening an appointment did not restore Present");
    finger(SDL_EVENT_FINGER_DOWN, 1, returnPad);
    finger(SDL_EVENT_FINGER_UP, 1, returnPad);
    present(nullptr);
    require(!view.lifeOpen_ && session.liveDigest() == original && !session.previewing(),
        "Tapping off the appointment changed the opening run");
    if (session.projectedOutcome()) {
        const auto journal = session.journalDigest();
        click("#run-outcome", true);
        require(view.shownOutcome_ && view.outcomeProjected_, "No projected outcome above the Life pad");
        click("#life-toggle", true);
        present("regional-forecast-appointment");
        require(!view.shownOutcome_ && !view.outcomePassage_ && view.choosingVassal() &&
            !session.previewing() && !view.lifeReadOnly_, "Forecast dialog blocked Choose Vassal");
        key(SDLK_ESCAPE);
        present(nullptr);
        require(!view.lifeOpen_ && session.liveDigest() == original && session.journalDigest() == journal,
            "Opening an appointment from the forecast changed the run");
    }
    click("#game-menu", true);
    require(shell.screen() == Screen::pause, "Prototype did not open Save and menu");
    click("#title-game", true);
    require(shell.screen() == Screen::title, "Prototype save did not return to title");
    click("[data-op=load]", true);
    click("[data-op=slot][data-id='1']", true);
    waitFor(session, [&] { return view.openingReady(); }, present);
    shell.update();
    require(session.liveSnapshot() && session.liveSnapshot()->realm &&
        session.liveDigest() == original, "Reload did not restore the prototype opening");
    present("regional-loaded");
    require(view.terrainReady(), "Reload revealed the Atlas before the terrain and settlements were ready");
    std::puts("Regional Stages New Game and native save reload passed");
}

void regionalShellSmoke(Session& session, View& view, const SmokeFrame& frame, const SaveSlots& store, bool fromTitle)
{
    InteractionProbe{view, frame}.regionalShell(session, store, fromTitle);
}

void InteractionProbe::checkShopTickets()
{
    const auto market = view.bounds("shop-market");
    Rml::ElementList pieces;
    control("#shop-market").QuerySelectorAll(pieces, ".shop-ticket.piece-ticket");
    for (auto* ticket : pieces) {
        auto* face = ticket->QuerySelector(".shop-offer-face .piece-face .f-name");
        auto* price = ticket->QuerySelector(".shop-cost button.offer-price");
        auto* receipt = ticket->QuerySelector(".shop-receipt");
        auto* content = receipt ? receipt : face;
        require(content && price && !(receipt && face) &&
            view.bounds(*content).y + view.bounds(*content).h <= view.bounds(*price).y + 1,
            "A printed offer lost its inscription or its independent price ticket");
    }
    Rml::ElementList prices;
    control("#shop-market").QuerySelectorAll(prices, "button.offer-price");
    for (auto* price : prices) {
        const auto box = view.bounds(*price);
        require(box.y >= market.y - 1 && box.y + box.h <= market.y + market.h + 1,
            "An offer needs scrolling to read its price");
        auto* units = price->QuerySelector("span");
        require(units && units->GetScrollWidth() <= units->GetClientWidth() + 2,
            "A calendar or currency value escaped its price tag");
    }
}

#if WAFFLE_DEV_CASES
void InteractionProbe::regionalShop(Session& session)
{
    if (!view.shopOpen_ || !view.life_.shop) return;
    require(view.document_->IsClassSet("full-decision"), "The timeline still owns part of the shop");
    checkShopTickets();
    const auto market = view.bounds("shop-market");
    Rml::ElementList prices;
    control("#shop-market").QuerySelectorAll(prices, "button.offer-price");
    if (auto* delve = view.document_->QuerySelector("#shop-checkout .shop-alternative button")) {
        const auto footer = view.bounds("shop-checkout");
        const auto at = center(*delve);
        require(at.y >= footer.y && at.y < footer.y + footer.h, "Delve fell outside the checkout");
    }
    if (!view.life_.shop->stage || view.life_.shop->realm) return;
    const auto live = session.liveDigest();
    const auto journal = session.journalDigest();
    const auto tap = [&](const char* selector) {
        const auto point = center(control(selector));
        finger(SDL_EVENT_FINGER_DOWN, 1, point);
        finger(SDL_EVENT_FINGER_UP, 1, point);
        present(nullptr);
    };
    if (view.document_->QuerySelector("#shop-practices .growth-slot")) {
        const auto before = view.life_.shop->staged.size();
        tap("#shop-practices .growth-slot");
        require(view.helpPage_ == View::HelpPage::topic && view.document_->QuerySelector(".unlock-guide .tier-supply"),
            "Locked Practice did not show the development goal");
        present("market-growth");
        tap("#help-pin-close");
        require(view.shopOpen_ && view.helpPage_ == View::HelpPage::closed && before == view.life_.shop->staged.size(),
            "Inspecting a locked slot changed the draft");
    }
    if (view.document_->QuerySelector(".shop-offer[data-op=cards-shop]")) {
        tap(".shop-offer[data-op=cards-shop]");
        require(view.glanceOpen_ && !view.inspectedCard_, "Tapping an offer skipped its quick read");
        require(view.bounds("card-glance-panel").x >= market.x + market.w - 1,
            "A shop reading obscures another offer or price");
        const auto initialCard = view.glanceOpener_->GetAttribute<Rml::String>("data-card", "");
        auto& summary = view.element("card-glance-rules");
        if (initialCard == "dryFarming|silver")
            require(summary.QuerySelector(".rr-upgrade") &&
                summary.QuerySelector(".rr-upgrade")->GetInnerRML().find("+1 Stock capacity") != std::string::npos,
                "The Silver offer did not explain the change from the Bronze Library card");
        require(summary.GetScrollHeight() <= summary.GetClientHeight() + 2, "Offer summary needs scrolling");
        present("market-glance");
        const auto staged = view.life_.shop->staged.size();
        Rml::ElementList paintings;
        control("#shop-market").QuerySelectorAll(paintings, ".shop-offer[data-op=cards-shop][data-card]");
        if (paintings.size() > 1) {
            auto* original = view.glanceOpener_.get();
            const auto alternative = center(*paintings[1]);
            finger(SDL_EVENT_FINGER_DOWN, 1, alternative);
            finger(SDL_EVENT_FINGER_UP, 1, alternative);
            present(nullptr);
            require(view.glanceOpen_ && view.glanceOpener_.get() == paintings[1] &&
                staged == view.life_.shop->staged.size(), "A second offer did not switch the quick read safely");
            present("market-compare");
            const auto back = center(*original);
            finger(SDL_EVENT_FINGER_DOWN, 1, back);
            finger(SDL_EVENT_FINGER_UP, 1, back);
            present(nullptr);
            require(view.glanceOpener_.get() == original, "Returning to the first quick read missed its card");
        }
        if (!prices.empty()) {
            const auto point = center(*prices.front());
            const auto panel = view.bounds("card-glance-panel");
            const auto source = view.shopSource_;
            if (!SDL_PointInRectFloat(&point, &panel)) {
                finger(SDL_EVENT_FINGER_DOWN, 1, point);
                finger(SDL_EVENT_FINGER_UP, 1, point);
                present(nullptr);
                require(!view.glanceOpen_ && !view.inspectedCard_ && staged == view.life_.shop->staged.size() &&
                    view.shopSource_ == source, "Dismissing a quick read over a price activated the ticket");
                tap(".shop-offer[data-op=cards-shop]");
            }
        }
        tap("#card-expand");
        require(view.inspectedCard_ && !view.glanceOpen_ && staged == view.life_.shop->staged.size(),
            "Expanding an offer missed the inspector or changed the draft");
        present("market-inspect");
        tap("#card-close");
    }
    const auto count = view.life_.shop->staged.size();
    if (view.document_->QuerySelector(".offer-price.unaffordable")) {
        tap(".offer-price.unaffordable");
        require(view.shopTargets_.empty() && view.life_.shop->staged.size() == count &&
            !control(".shop-commands .blocked-reason").GetInnerRML().empty(), "Blocked offer did not explain the restriction");
        present("market-blocked");
        tap(".shop-commands [data-op=life-clear-selection]");
    }
    if (count && view.document_->QuerySelector(".shop-cost .shop-undo")) {
        const auto before = view.life_.shop->offers;
        tap(".shop-cost .shop-undo");
        require(view.life_.shop->staged.size() < count, "Undo purchase left the draft unchanged");
        for (const auto& blocked : before) {
            if (blocked.blockedLabel != "Undo first") continue;
            const auto& offers = view.life_.shop->offers;
            const auto after = std::ranges::find(offers, blocked.id, &ShopItem::id);
            if (after != offers.end() && after->reason.empty())
                require(blocked.cost == after->cost, "Undo changed the displayed price of an alternative");
        }
        present("market-undo");
        constexpr auto installed = "#shop-practices .shop-practice-card:not(.staged)";
        if (view.document_->QuerySelector(installed)) {
            tap(installed);
            require(view.glanceOpen_ && view.shopSource_.first.empty() && view.bounds("card-move").w > 0,
                "An installed Practice did not open its quick read with a Move action");
            present("market-board-read");
            const auto board = view.bounds("shop-practices");
            const auto panel = view.bounds("card-glance-panel");
            require(panel.x + panel.w <= board.x + 1, "Board reading covers another Practice");
            Rml::ElementList neighbours;
            control("#shop-practices").QuerySelectorAll(neighbours, ".shop-practice-card[data-card]");
            if (neighbours.size() > 1) {
                auto* first = view.glanceOpener_.get();
                for (auto* next : {neighbours[1], first}) {
                    const auto at = center(*next);
                    finger(SDL_EVENT_FINGER_DOWN, 1, at);
                    finger(SDL_EVENT_FINGER_UP, 1, at);
                    present(nullptr);
                    require(view.glanceOpener_.get() == next && next->IsClassSet("reading-card") &&
                        view.shopSource_.first.empty() && !view.inspectedCard_,
                        "Comparing installed Practices selected a move or missed the piece");
                }
            }
            tap("#card-expand");
            require(view.inspectedCard_ && view.shopSource_.first.empty(), "Full details armed a move");
            present("market-board-details");
            tap("#card-close");
            tap(installed);
            tap("#card-move");
            require(!view.glanceOpen_ && !view.shopSource_.first.empty(), "Move did not select the installed card");
            present("market-board");
            if (view.document_->QuerySelector("#shop-recovery .valid-target[data-op=life-scrap]")) {
                const auto piece = view.shopSource_.second;
                tap("#shop-recovery [data-op=life-scrap]");
                require(std::ranges::find(view.life_.shop->discarded, piece, &ShopPiece::id) !=
                    view.life_.shop->discarded.end(), "Discarded Practice was not recoverable");
                present("market-discard");
                const auto recover = "[data-op=life-recover][data-id='" + piece + "']";
                tap(recover.c_str());
                require(view.document_->QuerySelector(".open-practice.valid-target"), "Empty slot did not accept a recovered Practice");
                present("market-recover");
                tap(".open-practice.valid-target");
                require(std::ranges::find(view.life_.shop->practices, piece, &ShopPiece::id) !=
                    view.life_.shop->practices.end(), "Recovery did not place the Practice in an open slot");
                tap("#shop-heading [data-op=life-revert]");
                tap("#shop-heading [data-op=life-revert]");
                require(std::ranges::find(view.life_.shop->practices, piece, &ShopPiece::id) !=
                    view.life_.shop->practices.end(), "Undo did not restore the discarded Practice");
            } else tap(".shop-commands [data-op=life-clear-selection]");
        }
        const auto chosen = std::ranges::find_if(view.life_.shop->offers, [](const auto& offer) {
            return offer.reason.empty() && offer.kind == "practice" && offer.mode == "learn";
        });
        if (chosen != view.life_.shop->offers.end()) {
            const auto id = chosen->id;
            const auto price = ".offer-price[data-id='" + id + "']";
            if (view.document_->QuerySelector(price)) {
                const auto quotedTime = chosen->price.time;
                tap(price.c_str());
                require(view.shopSource_.second == id, "Tapping the quote did not select the Practice");
                require(control("#dock-action").HasAttribute("disabled"), "Selected offer can be skipped at checkout");
                require(control("#shop-checkout .shop-total-label").GetInnerRML() == "Selected price" &&
                    control("#shop-checkout .shop-total").GetInnerRML().find(quotedTime) != std::string::npos,
                    "Placement showed the checkout penalty instead of the selected price");
                present("market-select");
                tap("[data-op=life-insert-mode][data-id=insert]");
                require(view.shopInsert_, "The insertion alternative was unreachable");
                present("market-insert");
                tap("[data-op=life-insert-mode][data-id=replace]");
                require(!view.shopInsert_, "The replacement alternative was unreachable");
                const auto target = std::ranges::find_if(view.shopTargets_, [](const auto& entry) {
                    return entry.control.first == "life-slot" && entry.reason.empty();
                });
                if (target != view.shopTargets_.end()) {
                    const auto slot = "[data-op=life-slot][data-id='" + target->control.second + "']";
                    tap(slot.c_str());
                    require(view.life_.shop->staged.size() == count, "Replacement was not staged");
                    require(control("#shop-checkout .shop-total-label").GetInnerRML() == "Draft total",
                        "Replacing a Practice did not restore the draft total");
                    present("market-replace");
                    tap("#shop-heading [data-op=life-revert]");
                }
            }
        }
        tap("#shop-heading [data-op=life-revert]");
        require(view.life_.shop->staged.size() == count, "Undo did not restore the receipt");
    }
    tap("#shop-heading .shop-minimize");
    require(!view.shopOpen_ && !view.document_->IsClassSet("full-decision"), "Minimized shop still owns timeline");
    present("market-minimized");
    tap(".next-choices-page [data-op=life-open-decision]");
    require(view.shopOpen_ && view.life_.shop && view.life_.shop->staged.size() == count &&
        session.liveDigest() == live && session.journalDigest() == journal, "Returning to shop lost the draft or committed it");
    present("market-restored");
    std::puts("Regional shop touch passed");
}

void InteractionProbe::courtPlacement(Session& session)
{
    if (!view.life_.shop || !view.life_.shop->realm) return;
    const auto& shop = *view.life_.shop;
    require(shop.offers.size() == 3, "Court did not show three offers");
    const auto initial = session.liveDigest();
    const auto offer = shop.offers.front().id;
    const auto ticket = "[data-op=life-offer][data-id='" + offer + "']";
    const auto realm = *shop.realm;
    if (!shop.offers.front().reason.empty()) {
        // A blocked quote is an inspection. No placement has begun, so
        // leaving the Court must remain possible.
        const auto count = shop.staged.size();
        click(ticket.c_str(), true);
        require(view.shopTargets_.empty() && view.life_.shop->staged.size() == count &&
            !control(".shop-commands .blocked-reason").GetInnerRML().empty() &&
            control("#shop-market .offer-price").IsClassSet("unaffordable") &&
            !control("#shop-market .offer-price").IsClassSet("selected") &&
            !control("#dock-action").HasAttribute("disabled"), "A blocked Mandate hid the reason or trapped the player");
        present("court-unavailable");
        click(".shop-commands [data-op=life-clear-selection]", true);
        require(view.shopSource_.first.empty() && session.liveDigest() == initial, "Inspecting a blocked Mandate changed the run");
        return;
    }
    const auto place = [&](bool replace) {
        // Exercise the farthest seat as well as the ordinary first occupied seat.
        const auto slot = std::find_if(realm.rbegin(), realm.rend(), [&](const auto& item) {
            return item.active && item.label.empty() != replace;
        });
        if (slot == realm.rend()) return;
        const auto i = static_cast<std::size_t>(slot.base() - realm.begin() - 1);
        const auto before = center(control(ticket.c_str()));
        click(ticket.c_str(), true);
        require(control("#dock-action").HasAttribute("disabled"), "Court allowed leaving with an unplaced Mandate");
        present(replace ? "court-choose-replace" : "court-choose-install");
        const auto target = "[data-op=life-mandate-slot][data-id='" + std::to_string(i) + "']";
        const bool blocked = control(target.c_str()).IsClassSet("invalid-target");
        click(target.c_str(), true);
        if (blocked) {
            require(!view.life_.shop->stagedMandate && !view.shopError_.empty() &&
                control("#dock-action").HasAttribute("disabled") && session.liveDigest() == initial,
                "An unavailable Mandate seat accepted a draft or hid the reason");
            present("court-blocked");
            click(".shop-commands [data-op=life-clear-selection]", true);
            return;
        }
        require(view.life_.shop->stagedMandate == i, "Court did not stage into the tapped slot");
        const auto& staged = view.life_.shop->staged.front();
        require(staged.price.prestige == sim::regional::mandate_price +
            (replace ? sim::regional::replacement_price : 0), "Court staged the wrong quote");
        auto& receipt = control("#shop-market .shop-ticket.issued");
        require(receipt.QuerySelector(".shop-receipt") && !receipt.QuerySelector(".mandate-art") &&
            control(target.c_str()).QuerySelector(".mandate-art"), "A placed Mandate must move from offer to seat");
        present(replace ? "court-replacement" : "court-install");
        const auto undo = "[data-op=life-undo-purchase][data-id='" + staged.id + "']";
        const auto after = center(control(undo.c_str()));
        require(std::abs(before.x - after.x) < 2.f * view.density_, "Selecting a Mandate moved its card");
        click(undo.c_str(), true);
        require(!view.life_.shop->stagedMandate && session.liveDigest() == initial,
            "Undo did not restore offers without changing live state");
    };
    place(false);
    place(true);
    std::puts("Court touch passed: staged installation and replacement, then undid both");
}

void InteractionProbe::regionalRelics(Session& session)
{
    if (!view.life_.nextChoicesOnly || !control("#life-overlay").IsClassSet("relic-decision")) return;
    const auto live = session.liveDigest();
    const auto journal = session.journalDigest();
    auto& body = control("#life-tableau-body");
    const auto tap = [&](const char* selector) {
        const auto at = center(control(selector));
        const auto box = view.bounds("life-tableau-body");
        require(at.y > box.y && at.y < box.y + box.h && at.x > box.x && at.x < box.x + box.w,
            "A relic control required scrolling");
        finger(SDL_EVENT_FINGER_DOWN, 1, at);
        finger(SDL_EVENT_FINGER_UP, 1, at);
        present(nullptr);
    };
    constexpr auto offer = "button.relic-row.offer:not(.blocked):not(.chosen)";
    if (body.QuerySelector(offer)) tap(offer);
    if (!body.QuerySelector(".relic-decline")) return;
    require(view.document_->IsClassSet("full-decision"), "Relic vault left the graph active");
    present("relic-selected");
    const auto plan = [&](const char* selector, const char* frame) {
        if (!body.QuerySelector(selector)) return;
        tap(selector);
        if (view.relicEquipSlot_ && !view.relicDestination_) {
            present("relic-displaced");
            tap("button.relic-row.discard:not(.worn)");
        }
        require(view.relicDestination_ && body.QuerySelector(".relic-commit"), "Relic preview committed on touch");
        present(frame);
        const auto terms = view.bounds(control(".relic-terms"));
        const auto quote = view.bounds(control(".relic-quote"));
        require(quote.y >= terms.y - 1 && quote.y + quote.h <= terms.y + terms.h + 1 &&
            quote.x + quote.w <= view.bounds(control(".relic-back")).x + 1,
            "Relic costs overlap the decision or its controls");
        Rml::ElementList risks;
        body.QuerySelectorAll(risks, ".relic-costs > span");
        for (auto* risk : risks) {
            const auto box = view.bounds(*risk);
            require(box.h <= 21 * view.density_ && box.x + box.w <= quote.x + quote.w + 1,
                "A relic percentage wrapped away from its label or escaped the quote");
        }
        const auto marked = view.relicDestination_;
        click("#life-tableau-close", true);
        require(!view.document_->IsClassSet("full-decision") && !view.document_->QuerySelector(".life-node") &&
            view.document_->QuerySelector(".relic-return"),
            "Minimized relic lost the regional return control");
        present("relic-return");
        const auto reopen = center(control(".relic-return"));
        finger(SDL_EVENT_FINGER_DOWN, 1, reopen);
        finger(SDL_EVENT_FINGER_UP, 1, reopen);
        present(nullptr);
        require(!view.context_.GetHoverElement(), "Reopening a relic left a different destination highlighted");
        require(view.document_->IsClassSet("full-decision") && view.relicDestination_ == marked && body.QuerySelector(".relic-commit"),
            "Returning lost the quoted relic transaction");
        key(SDLK_ESCAPE);
        present(nullptr);
        require(!view.relicDestination_ && !body.QuerySelector(".relic-commit"), "Back committed a relic");
        if (view.relicEquipSlot_) {
            key(SDLK_ESCAPE);
            present(nullptr);
        }
        require(!view.relicEquipSlot_ && session.liveDigest() == live && session.journalDigest() == journal,
            "Relic comparison changed the run");
    };
    plan("button.relic-row.install:not(.blocked)", "relic-slot");
    plan("button.relic-row.move:not(.blocked)", "relic-swap");
    if (body.QuerySelector(offer)) {
        tap(".relic-decline");
        tap(offer);
        require(!view.relicDestination_ && !body.QuerySelector(".relic-commit") && session.liveDigest() == live,
            "Switching offers retained an old relic destination");
        present("relic-changed");
        // The second offer can combine a pressure cost and a level-up with
        // both mortality checks. Exercise the narrower, three-button quote.
        plan(".relic-column:last-child button.relic-row.install:not(.blocked)", "relic-carried");
    }
    std::puts("Regional relic touch passed");
}

void InteractionProbe::nextChoices(Session& session)
{
    if (!view.life_.nextChoicesOnly || !view.life_.decision.empty() || !view.lifeModal_.empty()) return;
    auto& plane = view.element("life-route-plane");
    Rml::ElementList cards;
    plane.QuerySelectorAll(cards, ".next-choice-card");
    const auto count = std::ranges::count(view.life_.nodes, NodeStatus::available, &LifeNode::status);
    require(std::ssize(cards) == count && !plane.QuerySelector(".life-node"),
        "The Regional Life Map must show only the available nodes");
    const auto digest = session.liveDigest();
    std::vector<std::string> enabled;
    for (auto* card : cards)
        if (!card->HasAttribute("disabled")) enabled.push_back(card->GetAttribute<Rml::String>("data-id", ""));
    unsigned index = 0;
    for (const auto& id : enabled) {
        const auto selector = ".next-choice-card[data-id='" + id + "']";
        click(selector.c_str(), true);
        require(view.dialog_ && view.lifeConfirm_ && !view.lifeConfirm_->payload.empty() &&
            view.lifeConfirm_->payload.front().value.as_string() == id,
            "Touching a next choice did not open its entry confirmation");
        require(control("#reform-dialog").IsClassSet("path-confirmation") &&
            control("#dialog-confirm").GetInnerRML() == "Take this path" &&
            (count <= 1 || control("#dialog-cost").GetInnerRML().find("closes the others") != std::string::npos),
            "Path confirmation omitted the commitment");
        const auto label = "path-" + std::to_string(++index);
        present(label.c_str());
        click("#dialog-back", true);
        require(!view.dialog_ && session.liveDigest() == digest, "Backing out changed the Regional Life Map");
    }
    std::printf("Regional Life Map passed: %zu cards, %zu entry confirmations\n", cards.size(), enabled.size());
}

namespace { std::vector<std::uint8_t> atlasPixels(SDL_Renderer* renderer, SDL_FRect area); }

void InteractionProbe::regionalAtlas(Session& session)
{
    if (!session.displayed()->realm || !view.selection_.region.empty()) return;
    // Use the regional camera and a compact viewport which previously
    // switched texture pipelines on the first idle frame after a pinch.
    auto& atlas = view.map_;
    const auto viewport = view.bounds("map");
    const auto saved = atlas.camera_, target = atlas.target_;
    const auto draw = [&](SDL_FRect area) {
        SDL_SetRenderClipRect(view.renderer_, nullptr);
        SDL_RenderClear(view.renderer_);
        atlas.draw(view.renderer_, area, *session.displayed(), session.shapes(), {}, {}, false,
            {1000, session.viewRevision(), true, false, stillMap});
        return atlasPixels(view.renderer_, area);
    };
    const auto first = draw(viewport);
    require(first == draw(viewport), "Atlas lost detail after the first frame");
    require(atlas.terrainReady() && atlas.baked_, "Regional case has no painted terrain");
    const auto& terrain = *atlas.baked_;
    const auto& source = terrain.level(atlas.terrainLod_);
    const auto nw = atlas.project(terrain.min, viewport), se = atlas.project(terrain.max, viewport);
    require((&source == &terrain.detail || terrain.detail.rgba.empty()) ||
        (source.width >= se.x - nw.x && terrain.naturalHeight(atlas.terrainLod_) >= se.y - nw.y),
        "Atlas is magnifying a coarse level while finer terrain is available");
    const auto checkMesh = [&] {
        const auto& texture = terrain.level(atlas.terrainLod_);
        const auto top = static_cast<float>(terrain.naturalHeight(atlas.terrainLod_)) / texture.height;
        for (const auto& vertex : atlas.occupation_) {
            const auto uv = vertex.tex_coord;
            require(uv.x >= 0 && uv.x <= 1 && uv.y > top && uv.y < 1,
                "A monster region sampled outside its terrain layer");
        }
    };
    checkMesh();
    const float scale = std::min(1.f, 630.f / viewport.w);
    const SDL_FRect compact{viewport.x, viewport.y, viewport.w * scale, viewport.h * scale};
    for (const auto& [area, zoom] : {std::pair{compact, 1.3f}, std::pair{viewport, 1.3f},
            std::pair{viewport, 3.5f}}) {
        atlas.camera_.zoom = zoom;
        atlas.target_.zoom = zoom + (zoom < 3 ? .2f : -.2f);
        const auto moving = draw(area);
        atlas.target_ = atlas.camera_;
        checkMesh();
        require(moving == draw(area), "Settling a pinch changed the Atlas at the same scale");
    }
    atlas.camera_ = saved;
    atlas.target_ = target;
    require(first == draw(viewport), "Reset zoom did not restore the original Atlas detail");
    const auto origin = session.liveSnapshot()->second;
    const auto initial = session.liveDigest();
    const auto cameraRail = view.bounds("map-tools");
    const auto calendar = view.bounds("graph-calendar");
    require(!SDL_HasRectIntersectionFloat(&cameraRail, &calendar), "Atlas controls overlap the calendar");
    const auto originalMotion = view.reduced_;
    view.reduced_ = true;
    click("#map-tools [data-op=zoom-in]", true);
    require(atlas.camera_.zoom > 1.f, "The Atlas zoom control did not work with reduced motion");
    present("atlas-zoom");
    click("#map-tools [data-op=zoom-out]", true);
    require(atlas.camera_.zoom < 1.01f, "Zoom out did not return to overview");
    click("#map-tools [data-op=zoom-in]", true);
    click("#map-tools [data-op=zoom-reset]", true);
    require(atlas.camera_ == saved, "Reset left the Atlas displaced");
    click("#graph-stock", true);
    require(view.overlayVisible_ && view.overlayTab_ == View::GraphTab::resources, "Missing regional stock overlay");
    present("atlas-stock");
    click("#graph-chaos", true);
    require(view.overlayVisible_ && view.overlayTab_ == View::GraphTab::chaos, "Missing regional Chaos overlay");
    present("atlas-chaos");
    click("#graph-people", true);
    view.reduced_ = originalMotion;
    present(nullptr);
    const auto verify = [&] {
        const auto& map = view.map_;
        const auto& regions = session.displayed()->regions;
        Rml::ElementList counts;
        control("#graph-label-one").QuerySelectorAll(counts, ".plot-cohort-count");
        if (!counts.empty()) {
            PlotSample sample;
            require(counts.size() == 3 && view.activeSeries_.size() == counts.size() &&
                session.readPlot(session.generation(), view.graphScope_, session.displayed()->second,
                    std::span(&sample, 1)) == 1, "Population key has no matching chart sample");
            for (std::size_t i = 0; i < counts.size(); ++i)
                require(counts[i]->GetInnerRML() == markup::number(sample.value(view.activeSeries_[i]), 0),
                    "Atlas population key does not match the displayed second");
        }
        require(map.ink_.size() == regions.size() && !map.transitioning(),
            "The restored Atlas has stale regional ink");
        for (std::size_t i = 0; i < regions.size(); ++i) {
            const auto& region = regions[i];
            if (!region.stage || !region.hasSite || (!region.ruin && region.crown != CrownRank::none)) continue;
            require(map.ink_[i].development == static_cast<float>(region.stage->rank) &&
                (map.ink_[i].ruin > 0) == region.ruin, "Atlas buildings differ from the restored region");
        }
    };
    if (!session.displayed()->terminal) {
        // Sample a short forecast in both directions. No particular seed or
        // stage change is required. Some cases end before the first sample.
        waitFor(session, [&] {
            const auto coverage = session.coverage();
            return session.chart().through.value_or(0) >= origin + 48 ||
                (coverage && coverage->completion != timegraph::Completion::running);
        }, present);
        const auto through = session.chart().through.value_or(origin);
        if (through > origin) {
            for (const auto offset : {24u, 48u, 1u}) {
                const auto target = std::min(through, origin + offset);
                // A terminal forecast can clamp two samples to the same endpoint.
                if (session.displayed()->second == target) continue;
                require(session.scrub(target), "Regional Atlas scrub was rejected");
                waitFor(session, [&] { return session.previewReady(); }, present);
                require(session.displayed()->second == target && session.displayedDigest() == session.replayDigest(target),
                    "Restored regional forecast differs from replay");
                verify();
                present(offset == 24 ? "atlas-forward" : offset == 48 ? "atlas-later" : "atlas-back");
                const auto where = session.viewedVassalRegion();
                require(control("#research-hud").GetAttribute<Rml::String>("data-library-region", "") == where,
                    "Forecast HUD lost the Vassal's location");
                if (offset == 24 && !where.empty()) {
                    click("#research-hud", true);
                    present("atlas-forecast-library");
                    require(view.libraryOpen_ && control("#research-progress").GetInnerRML().find("Vassal in ") != std::string::npos &&
                        session.displayed()->choices.empty(), "Forecast Library lost the Vassal or enabled Live decisions");
                    click("#library-close", true);
                }
            }
            click("#live", true);
            verify();
            require(session.displayedDigest() == initial && !session.previewing(), "Regional Atlas failed to restore Live");
        }
    }
    if (!session.displayed()->terminal && !session.displayed()->vassalRegion.empty()) {
        click("#research-hud", true);
        present("atlas-library");
        require(view.libraryOpen_ && control("#research-progress").GetInnerRML().find(
            developmentSteps()[session.research().tier].name + " · ") != std::string::npos,
            "Regional Library did not report the active Vassal's stage");
        click("#library-close", true);
    }
    auto& goal = view.element("atlas-growth");
    if (!goal.IsVisible(true)) return;
    const auto id = goal.GetAttribute<Rml::String>("data-id", "");
    require(view.map_.goal_ == id, "The highlighted settlement differs from the Atlas objective");
    click("#atlas-growth", true);
    require(view.stageAdvanceOpen_ && view.selection_.region == id, "Atlas goal did not disclose the featured holding");
    present("atlas-ledger");
    const auto finalRank = developmentSteps().back().rank;
    click((".stage-track [data-id='" + std::to_string(finalRank) + "']").c_str(), true);
    require(view.stagePreview_ == finalRank && view.selection_.region == id,
        "Previewing the final stage lost the selected Atlas holding");
    present("atlas-final-stage");
    click("#settlement-reading-close", true);
    require(!view.stagePreview_, "The Atlas retained a stage preview after closing Development");
    waitFor(session, [&] { return atlas.camera_ == atlas.target_; }, present);
    present("atlas-selected");
    const auto found = std::ranges::find(session.displayed()->regions, id, &Region::id);
    const auto i = static_cast<std::size_t>(found - session.displayed()->regions.begin());
    require(i < session.shapes().size(), "Atlas development selection lost its region");
    const auto field = view.bounds("map");
    const auto skyline = [&] { return atlas.landmark(field, i, session.displayed()->regions[i]); };
    const auto verifySite = [&] {
        const auto site = skyline();
        if (site.w == 0) return;
        for (const auto& badge : view.crests_.targets_)
            if (badge.region == i && badge.part == CrestLayer::Part::stock)
                require(!SDL_HasRectIntersectionFloat(&site, &badge.box), "Regional stock obscures the selected skyline");
        if (const auto emblem = view.crests_.bounds(i))
            require(!SDL_HasRectIntersectionFloat(&site, &*emblem), "The pinned crest obscures its own settlement");
    };
    verifySite();
    if (skyline().w > 0) {
        const auto camera = atlas.camera_;
        const auto anchor = atlas.project(session.shapes()[i].label, field);
        atlas.pinch(3.5f, anchor, {field.x + field.w * .26f, field.y + field.h / 2}, field);
        for (const bool north : {true, false}) {
            const auto site = skyline();
            const float dy = north ? field.y + 4 - site.y : field.y + field.h - 4 - site.y - site.h;
            atlas.pan({0, dy}, field);
            view.markersDirty_ = true;
            present(north ? "atlas-north" : "atlas-south");
            verifySite();
        }
        atlas.target_ = atlas.camera_ = camera;
        view.markersDirty_ = true;
        present(nullptr);
    }
    click("#region-return", true);
    require(!view.stageAdvanceOpen_ && view.selection_.region.empty() && initial == session.liveDigest(),
        "Closing the development ledger changed the saved run or left a region selected");
    std::puts("Regional Atlas passed: building continuity, replay and development touch");
}

void InteractionProbe::regionalBoard(Session& session)
{
    if (view.caseIntent().panel != CasePanel::settlement || !view.settlementReading_.advance ||
        view.settlementTab_ != SettlementTab::overview || view.settlementReadingOpen_) return;
    const auto* site = view.selection_.selected(session.displayed());
    if (!site || !site->stage) return;
    const auto rank = site->stage->rank;
    const auto digest = session.liveDigest();
    const auto journal = session.journalDigest();
    const auto tap = [&](const char* selector) {
        const auto point = center(control(selector));
        finger(SDL_EVENT_FINGER_DOWN, 1, point);
        finger(SDL_EVENT_FINGER_UP, 1, point);
        present(nullptr);
    };
    tap(".town-front");
    require(view.stageAdvanceOpen_ && !view.stagePreview_, "Development did not start at the current settlement");
    present("board-goal");
    key(SDLK_TAB);
    key(SDLK_RETURN);
    present(nullptr);
    require(view.stagePreview_ == 0, "Keyboard did not reach the first development milestone");
    tap((".stage-track [data-id='" + std::to_string(rank) + "']").c_str());
    if (view.document_->QuerySelector(".next-source")) {
        const auto row = control(".next-source").GetAttribute<unsigned>("data-id", 0);
        const auto count = view.settlementReading_.advance->needs.at(row).sources.size();
        for (std::size_t i = 1; i <= count; ++i) {
            tap(".next-source");
            require(view.supplierPages_.at(row) == i % count, "Development supplier failed to cycle");
            if (i == 1) present("board-next-source");
        }
    }
    const auto steps = developmentSteps();
    for (const auto& step : steps) {
        const auto selector = ".stage-track [data-id='" + std::to_string(step.rank) + "']";
        tap(selector.c_str());
        require(view.stagePreview_ == step.rank && control(selector.c_str()).IsClassSet("viewing"),
            "Tapping the chart selected the wrong stage");
        if (step.rank > rank + 1)
            require(!view.element("settlement-reading-scroll").QuerySelector(".stage-progress"),
                "Future stage displayed an unrelated streak");
        const auto label = "board-" + step.name;
        present(label.c_str());
    }
    key(SDLK_ESCAPE);
    present(nullptr);
    require(!view.stageAdvanceOpen_ && !view.stagePreview_ && view.supplierPages_.empty(), "Back retained the preview");
    for (std::size_t i = 0; i < site->cards.size(); ++i) {
        if (!site->cards[i].locked || !site->cards[i].id.empty()) continue;
        const auto selector = ".growth-slot[data-id='" + std::to_string(i) + "']";
        click(selector.c_str(), true);
        const auto* step = practiceUnlock(i);
        require(step && view.stagePreview_ == step->rank && view.stageAdvanceOpen_,
            "A future Practice slot opened the wrong stage");
        click("#settlement-reading-close", true);
    }
    if (view.element("stock-page").IsVisible(true)) {
        const auto first = control("#overview-stock .stock-disclosure").GetAttribute<Rml::String>("data-id", "");
        tap("#stock-page");
        require(view.stockPage_ == 1 && first != control("#overview-stock .stock-disclosure").GetAttribute<Rml::String>("data-id", ""),
            "The stock ledger did not turn to a new set of goods");
        present("board-more-goods");
        tap("#overview-stock .stock-disclosure");
        require(view.settlementReadingOpen_, "Second-page stock did not disclose its sources");
        tap("#settlement-reading-close");
        require(view.stockPage_ == 1, "Closing a supplier discarded the Stock page");
        const auto limit = view.settlementReading_.overview->economy.size();
        for (std::size_t i = 0; view.stockPage_ && i < limit; ++i) tap("#stock-page");
        require(!view.stockPage_ && first == control("#overview-stock .stock-disclosure").GetAttribute<Rml::String>("data-id", ""),
            "The stock ledger did not wrap back to the first page");
    }
    if (view.document_->QuerySelector("#overview-stock .stock-disclosure")) {
        tap("#overview-stock .stock-disclosure");
        require(view.settlementReadingOpen_ && view.document_->QuerySelector("#stock-drilldown"),
            "Stock entry did not open its sources");
        present("board-source");
        click("#settlement-reading-close", true);
    }
    require(!view.settlementReadingOpen_ && session.liveDigest() == digest && session.journalDigest() == journal,
        "Inspecting stage or stock changed the run");
}

void regionalCaseSmoke(Session& session, View& view, const SmokeFrame& frame)
{
    InteractionProbe probe{view, frame};
    if (view.caseIntent().panel == CasePanel::settlement) probe.regionalBoard(session);
    else if (view.caseIntent().panel != CasePanel::atlas) {
        probe.nextChoices(session);
        probe.regionalRelics(session);
        probe.regionalShop(session);
        probe.courtPlacement(session);
    } else probe.regionalAtlas(session);
}
#endif

namespace {

std::vector<std::uint8_t> atlasPixels(SDL_Renderer* renderer, SDL_FRect area)
{
    const SDL_Rect crop{static_cast<int>(area.x), static_cast<int>(area.y), static_cast<int>(area.w),
        static_cast<int>(area.h)};
    const std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> raw(
        SDL_RenderReadPixels(renderer, &crop), SDL_DestroySurface);
    require(raw != nullptr, "Could not read the atlas for pixel comparison");
    const std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> pixels(
        SDL_ConvertSurface(raw.get(), SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface);
    require(pixels != nullptr, "Could not normalize the atlas pixels");
    std::vector<std::uint8_t> result;
    const auto* data = static_cast<const std::uint8_t*>(pixels->pixels);
    for (int y = 0; y < pixels->h; ++y)
        result.insert(result.end(), data + y * pixels->pitch, data + y * pixels->pitch + pixels->w * 4);
    return result;
}

}

void InteractionProbe::mapInteraction(Session& session)
{
    const auto& snapshot = *session.displayed();
    const auto& shapes = session.shapes();
    const auto area = view.bounds("map");
    const auto capital = std::ranges::find(snapshot.regions, snapshot.capital, &Region::id);
    require(capital != snapshot.regions.end(), "Map smoke has no capital");
    const auto at = view.map_.project(shapes[capital - snapshot.regions.begin()].label, area);
    pointer(SDL_EVENT_MOUSE_MOTION, at);
    present(nullptr);
    require(view.hoveredRegion_ == capital->id && control("#markers").GetChild(
        static_cast<int>(capital - snapshot.regions.begin()))->IsClassSet("hovered"),
        "Mouse did not highlight the capital and its label");
    pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, at);
    require(view.pressedRegion_ == capital->id && view.selection_.region.empty(),
        "Mouse press did not hold the settlement before committing");
    present("n04k-map-pressed");
    pointer(SDL_EVENT_MOUSE_BUTTON_UP, at);
    present("n04k-map-selected");
    require(view.selection_.region == capital->id && control("#markers").GetChild(
        static_cast<int>(capital - snapshot.regions.begin()))->IsClassSet("selected"),
        "Mouse release did not select the capital");
    view.selection_.select({});
    view.map_.overview();
    view.map_.animate(SDL_GetTicks(), true);
    present(nullptr);

    // Use a point inside a province but beyond the settlement glyph's target.
    std::optional<SDL_FPoint> field;
    for (float y = area.y + 9; y < area.y + area.h - 9 && !field; y += 5) {
        for (float x = area.x + 9; x < area.x + area.w - 9; x += 5) {
            const auto target = view.map_.hit({x, y}, area, snapshot, shapes);
            if (target && !target->settlement && snapshot.regions[target->region].id != capital->id &&
                view.hit({x, y}) == snapshot.regions[target->region].id) {
                field = SDL_FPoint{x, y};
                break;
            }
        }
    }
    require(field.has_value(), "Map smoke has no exposed province to touch");
    const auto id = view.hit(*field);
    finger(SDL_EVENT_FINGER_DOWN, 1, *field);
    require(view.hoveredRegion_ == *id && view.pressedRegion_ == *id && view.selection_.region.empty(),
        "Touch did not give immediate province press feedback");
    SDL_Delay(460);
    present(nullptr);
    require(view.longPress_ && !view.currentHelp_.empty(), "Province hold did not expose map help");
    finger(SDL_EVENT_FINGER_UP, 1, *field);
    require(view.selection_.region.empty() && view.hoveredRegion_.empty(), "Map help hold selected a province");
    finger(SDL_EVENT_FINGER_DOWN, 1, *field);
    finger(SDL_EVENT_FINGER_UP, 1, *field);
    require(view.selection_.region == *id && view.hoveredRegion_.empty(), "Touch tap did not select a province");
    view.selection_.select({});
    view.map_.reset();
    view.markersDirty_ = true;
    present(nullptr);
}

void InteractionProbe::atlasCapture(Session& session)
{
    view.setBenchmarkDisplay(stillMap, true);
    waitFor(session, [&] { return view.openingReady() && view.terrainReady(); }, present);
    const auto area = view.bounds("map");
    std::printf("Atlas viewport %.0f %.0f %.0f %.0f\n", area.x, area.y, area.w, area.h);
    present("atlas-overview");
    view.map_.focus({.5, .5}, 3.f);
    view.map_.animate(SDL_GetTicks(), true);
    view.markersDirty_ = true;
    present("atlas-close");
}

void atlasCapture(Session& session, View& view, const SmokeFrame& frame)
{
    InteractionProbe{view, frame}.atlasCapture(session);
}

void InteractionProbe::mapTransition(Session& session)
{
    const auto& exact = *session.displayed();
    auto advanced = exact;
    ++advanced.second;
    require(advanced.regions.size() > 3 && !advanced.roads.empty(), "Map motion fixture is incomplete");
    advanced.regions[0].holder = Holder::monster;
    advanced.regions[0].occupied = true;
    advanced.regions[1].population = 275.;
    advanced.regions[1].hasSite = true;
    advanced.regions[2].hasSite = false;
    advanced.regions[2].holder = Holder::neutral;
    advanced.roads.erase(advanced.roads.begin());
    const auto newRoad = [](auto edge) { return edge == std::pair<std::size_t, std::size_t>{0, 2} ||
        edge == std::pair<std::size_t, std::size_t>{2, 0}; };
    if (std::ranges::none_of(advanced.roads, newRoad)) advanced.roads.emplace_back(0, 2);

    RegionalMap map(view.map_.art_);
    const auto area = view.bounds("map");
    // A compact opening can be followed by a dense surface in either
    // orientation. An in-flight upgrade must never blank the old map.
    const auto render = [&](const char*) {
        map.draw(view.renderer_, area, exact, session.shapes(), {}, {}, false, {1000, 1, false, true});
    };
    map.setOutputSize(640, 360);
    map.prepare(view.renderer_, session.mapGeography(), exact);
    waitFor(session, [&] { return map.terrainReady(); }, render);
    if (view.map_.baked_ && !view.map_.baked_->detail.rgba.empty()) {
        map.setOutputSize(1440, 3120);
        map.prepare(view.renderer_, session.mapGeography(), exact);
        require(map.terrainReady() && map.pendingTerrain_.valid(), "Portrait startup failed to upgrade terrain in place");
        waitFor(session, [&] { return !map.pendingTerrain_.valid(); }, render);
        require(map.terrainReady() && !map.baked_->detail.rgba.empty(), "Dense output retained the compact Atlas");
        map.setOutputSize(3120, 1440);
        map.prepare(view.renderer_, session.mapGeography(), exact);
        require(!map.pendingTerrain_.valid(), "Orientation change restarted the same terrain bake");
    }
    const auto crown = std::ranges::find(exact.regions, CrownRank::capital, &Region::crown);
    require(crown != exact.regions.end(), "Opening map has no Crown art identity");
    const auto& crownPlan = map.baked_->sites[static_cast<std::size_t>(crown - exact.regions.begin())];
    require(crownPlan.buildings.size() > 3 && !map.baked_->roads.empty(), "Illustrated city or roads were not planned");
    require(crownPlan.enclosure.empty() && !crownPlan.lanes.empty(), "Crown city did not use its distinct street plan");
    for (auto [a, b] : exact.roads) {
        const auto road = map.baked_->roads.find({std::min(a, b), std::max(a, b)});
        require(road != map.baked_->roads.end() && road->second.size() >= 2,
            "An opening connection has no terrain route");
    }
    require(std::ranges::any_of(map.baked_->roadArtwork, [](const auto& entry) { return !entry.second.stencil.empty(); }),
        "Opening terrain routes have no painted road stencils");
    if (area.w < 415.f) require(map.terrainLod_ >= 1, "Compact map uploaded the full terrain level");
    const auto draw = [&](const Snapshot& state, RegionalMap::Display display) {
        display.graphics = stillMap;
        SDL_SetRenderClipRect(view.renderer_, nullptr);
        SDL_RenderClear(view.renderer_);
        map.draw(view.renderer_, area, state, session.shapes(), {}, {}, false, display);
        return atlasPixels(view.renderer_, area);
    };
    const auto initial = draw(exact, {1000, 1, false, true});
    require(draw(advanced, {1010, 2, false, true}) == initial && map.transitioning(),
        "Live map did not retain its starting ink on the first transition frame");
    const auto midway = draw(advanced, {1080, 2, false, true});
    const auto restored = draw(advanced, {1090, 2, false, false});
    require(!map.transitioning() && midway != initial && midway != restored && restored != initial,
        "Map did not ease in Live and snap on entering a scrub");
    require(draw(advanced, {1100, 3, true, false}) == restored, "Reduced motion changed exact preview ink");
    require(draw(exact, {1110, 4, true, false}) == initial, "Reverse preview did not render the exact prior map");
    map.invalidateTerrain();
    require(!map.terrainReady() && map.textureBytes() == 0, "Backgrounding retained atlas textures");
    require(draw(exact, {1120, 4, true, false}) == initial, "Terrain release and bake changed the resumed map");
    require(draw(exact, {1130, 5, true, true}) == initial &&
        draw(advanced, {1140, 6, true, true}) == restored && !map.transitioning(),
        "Reduced motion eased a Live state change");
    if (!map.monsterSprites_.empty()) {
        const auto sprite = map.monsterSprites_.front();
        const auto planted = map.buildings_[sprite.first + 2].position.x;
        std::array<Uint64, 240> costs{};
        bool moved = false;
        for (std::size_t i = 0; i < costs.size(); ++i) {
            const auto start = SDL_GetTicksNS();
            map.moveMonsterSprites(i + 1);
            costs[i] = SDL_GetTicksNS() - start;
            moved |= map.buildings_[sprite.first].position.x != sprite.left;
        }
        require(moved && map.buildings_[sprite.first + 2].position.x == planted,
            "Ambient sprite motion did not preserve the terrain contact");
        map.moveMonsterSprites(0);
        require(map.buildings_[sprite.first].position.x == sprite.left, "Disabling sprite motion did not restore the frame");
        std::ranges::sort(costs);
        std::printf("Ambient sprite CPU update for %zu sprites, p50 %.4f ms / p95 %.4f ms\n",
            map.monsterSprites_.size(), costs[costs.size() / 2] / 1e6, costs[costs.size() * 95 / 100] / 1e6);
    }
    // Use a bent crossing for the turnaround and rewind even when the seed
    // has no connected island at its opening.
    map.ferries_.clear();
    map.ferryVertices_.clear();
    const std::vector<MapTerrain::FerryStop> crossing{{{.32, .44}, 0}, {{.35, .45}, 10}, {{.37, .47}, 20}};
    map.ferry(area, crossing, 1.f, 1.f);
    const auto first = map.ferries_.front().first;
    map.moveFerries(area, 0);
    const auto berth = map.mesh_[first].position;
    map.moveFerries(area, 24);
    require(map.mesh_[first].position.x != berth.x, "Ferry never reached its far berth");
    std::array<Uint64, 240> ferryCosts{};
    for (std::size_t i = 0; i < ferryCosts.size(); ++i) {
        const auto start = SDL_GetTicksNS();
        map.moveFerries(area, i + 1);
        ferryCosts[i] = SDL_GetTicksNS() - start;
    }
    require(map.mesh_[first].position.x == berth.x && map.mesh_[first].position.y == berth.y,
        "Ferry pose did not restore after a complete trip");
    std::ranges::sort(ferryCosts);
    std::printf("Ferry CPU update for one sprite, p50 %.4f ms / p95 %.4f ms\n",
        ferryCosts[ferryCosts.size() / 2] / 1e6, ferryCosts[ferryCosts.size() * 95 / 100] / 1e6);
    present(nullptr);
}

void InteractionProbe::mapScrub(Session& session)
{
    const auto graphics = view.graphics_;
    view.graphics_ = stillMap;
    const auto live = session.liveSnapshot()->second;
    const auto through = *session.chart().through;
    for (const bool reduce : {false, true}) {
        if (reduced() != reduce) settingsClick("#motion");
        const auto target = std::min(live + (reduce ? 91 : 57), through);
        scrub(live + 2, SDL_EVENT_FINGER_DOWN);
        scrub(target, SDL_EVENT_FINGER_MOTION);
        waitFor(session, [&] { return session.previewReady(); }, present);
        require(view.drag_ == View::Drag::graph && session.displayed()->second == target &&
            session.displayedDigest() == session.replayDigest(target), "Dragging did not restore the requested exact map");
        require(!view.map_.transitioning(), "First restored frame still had Live map easing");
        // Compare the first rendered restore with a forced snap at the same camera/second.
        const auto area = view.bounds("map");
        view.drawFrame();
        const auto first = atlasPixels(view.renderer_, area);
        view.reduced_ = !reduce;
        view.drawFrame();
        require(atlasPixels(view.renderer_, area) == first, "First scrub frame depends on Motion");
        view.reduced_ = reduce;
        scrub(target, SDL_EVENT_FINGER_UP);
        click("#live");
    }
    settingsClick("#motion");
    view.graphics_ = graphics;
}

void InteractionProbe::mapGraphics(Session& session)
{
    const auto live = session.liveSnapshot()->second;
    const auto target = std::min(live + 152, *session.chart().through);
    scrub(target, SDL_EVENT_FINGER_DOWN);
    scrub(target, SDL_EVENT_FINGER_UP);
    waitFor(session, [&] { return session.previewReady(); }, present);
    require(session.displayed()->second == target && view.graphics_ == MapGraphics{}, "Graphics should start enabled");
    const auto before = session.displayedDigest();
    auto area = view.bounds("map");
    // The shared readers now float over the atlas. Compare the exposed terrain
    // below Coming Dark so control chrome cannot affect the result.
    area.w *= .38f;
    area.y += area.h * .22f;
    area.h *= .56f;
    const auto readAtlas = [&] {
        pointer(SDL_EVENT_MOUSE_MOTION, {1, 1});
        present(nullptr);
        view.drawFrame();
        return atlasPixels(view.renderer_, area);
    };
    auto& ambient = view.map_.atmosphere_;
    waitFor(session, [&] { return ambient.sampled_ == target; }, present);
    const auto full = readAtlas();
    require(ambient.water_ && ambient.sky_ && ambient.sampled_ == target, "Enabled graphics did not sample the viewed instant");
    click("#graphics");
    require(view.graphicsOpen_, "Could not open graphics settings");
    const auto frame = ambient.samples_;
    present(nullptr);
    require(ambient.samples_ == frame, "Paused view repainted unchanged weather");
    for (const auto* name : {"#graphics-fog", "#graphics-clouds", "#graphics-shadows", "#graphics-wisps", "#graphics-water"}) {
        const auto previous = ambient.samples_;
        click(name, true);
        require(control(name).GetAttribute<Rml::String>("aria-pressed", "") == "false" &&
            ambient.samples_ == previous + 1 && ambient.graphics_ == view.graphics_,
            "Setting did not refresh paused weather exactly once");
    }
    require(view.graphics_ == stillMap && !ambient.water_ && !ambient.sky_ && ambient.sampled_ == 0,
        "All-off graphics retained animated layers or a nonzero sample time");
    present("n04l-graphics-off");
    const auto still = readAtlas();
    require(still != full, "Graphics did not affect the map pixels");
    settingsClick("#motion");
    require(readAtlas() == still, "Motion changed the phase-zero atlas");
    for (const auto* name : {"#graphics-fog", "#graphics-clouds", "#graphics-shadows", "#graphics-wisps", "#graphics-water"})
        click(name);
    require(!ambient.water_ && ambient.sky_ && ambient.sampled_ == 0, "Reduced Motion left an animated phase active");
    settingsClick("#motion");
    click("#graphics");
    present("n04l-graphics-on");
    require(readAtlas() == full, "Re-enabling graphics did not restore the exact held phase");
    view.releaseTerrain();
    require(!view.mapTextureBytes(), "Backgrounding retained graphics textures");
    view.drawFrame();
    require(atlasPixels(view.renderer_, area) == full, "Re-upload changed the restored graphics");
    const auto sample = ambient.samples_;
    ambient.update(view.renderer_, view.map_.art_, view.map_.baked_, session.mapGeography()->seed,
        target + 1, ambient.lastPaint_ + 1, view.graphics_, false);
    require(ambient.samples_ == sample && !ambient.pending_.valid(), "Weather submitted a sample within the 30 Hz interval");
    scrub(target + 5, SDL_EVENT_FINGER_DOWN);
    scrub(target + 5, SDL_EVENT_FINGER_UP);
    waitFor(session, [&] { return session.previewReady() && ambient.sampled_ == target + 5; }, present);
    scrub(target, SDL_EVENT_FINGER_DOWN);
    scrub(target, SDL_EVENT_FINGER_UP);
    waitFor(session, [&] { return session.previewReady() && ambient.sampled_ == target; }, present);
    view.drawFrame();
    require(atlasPixels(view.renderer_, area) == full, "Rewinding weather did not restore the exact held pixels");
    require(session.displayedDigest() == before && session.displayedDigest() == session.replayDigest(target),
        "Changing graphics altered the restored state");
    click("#live");
}

void InteractionProbe::forecast(Session& session)
{
    const auto& chart = session.chart();
    const auto live = session.liveSnapshot()->second;
    require(view.comparisonVisible_ && session.previousChart().through && session.divergence() &&
        *session.divergence() < live, "Previous forecast and its divergence did not display after the reform");
    present("n04i-01-comparison");

    if (view.graphScope_ == civilizationScope) click("#graph-scope", true);
    click("#graph-chaos");
    require(control("#graph-label-one").GetInnerRML().find("Monsters") != std::string::npos &&
        view.graphScope_ != civilizationScope && !view.graphColumns_[0].empty(),
        "Regional Chaos tab did not draw the shared Chaos series");
    present("n04i-02-settlement-chaos");
    click("#graph-scope");
    click("#graph-stock");
    require(view.graphScope_ == civilizationScope &&
        view.activeSeries_ == std::vector{GraphLine{Series::food}, GraphLine{Series::currency}},
        "Civilization Resources tab did not replace the Chaos preset");

    const auto boundsBefore = view.graphWindow();
    control("#plot").Focus(true);
    key(SDLK_EQUALS);
    present(nullptr);
    require(view.graphWindow().span() < boundsBefore.span(), "Time zoom did not narrow the viewport");
    while (view.graphWindow().span() > Chart::exactSeconds) {
        key(SDLK_EQUALS);
        present(nullptr);
    }
    require(view.exactCurrent_.count > 0, "Close zoom did not read exact summary rows");
    const auto overview = view.bounds("graph-overview");
    pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, {overview.x + overview.w * .95f, overview.y + overview.h / 2}, true);
    pointer(SDL_EVENT_MOUSE_BUTTON_UP, {overview.x + overview.w * .95f, overview.y + overview.h / 2}, true);
    present(nullptr);
    require(view.graphWindow().first > boundsBefore.first, "Time overview did not pan");
    click("#live");
    require(view.graphWindow().first <= live && view.graphWindow().last >= live, "Live did not recenter the viewport");
    control("#plot").Focus(true);
    auto target = live;
    const auto steps = session.calendarSteps();
    const std::array<SDL_Keymod, 4> mods{SDL_KMOD_NONE, SDL_KMOD_SHIFT, SDL_KMOD_CTRL, SDL_KMOD_ALT};
    for (std::size_t i = 0; i < steps.size(); ++i) {
        key(SDLK_RIGHT, mods[i]);
        target += steps[i];
        require(session.requested() == target, "Keyboard calendar step did not select the expected second");
    }
    key(SDLK_HOME);
    require(!session.previewing(), "Home did not return to Live");
    key(SDLK_PAGEDOWN);
    require(session.requested() && *session.requested() > live, "Next event did not move the cursor");
    const auto next = *session.requested();
    key(SDLK_PAGEUP);
    require(session.requested() && *session.requested() < next, "Previous event did not move the cursor");
    key(SDLK_HOME);
    // The comparison was checked above. Retire it before sampling a marker whose
    // screen position can change when the old forecast expires between frames.
    session.clearComparison();
    view.graphZoomed_ = false;
    present(nullptr);

    require(chart.terminal && !view.eventPins_.empty() && chart.events.back().terminal,
        "Run end was not marked on the timegraph");
    const auto terminal = chart.events.back().second;
    const auto plot = view.plot();
    const SDL_FPoint marker{view.xAt(terminal), plot.y + 5 * view.density_};
    pointer(SDL_EVENT_MOUSE_MOTION, marker);
    present(nullptr);
    require(view.currentReadout_.find(terminalText(*chart.terminal)) != std::string::npos,
        "Event hover did not identify the terminal reason");
    finger(SDL_EVENT_FINGER_DOWN, 1, marker);
    SDL_Delay(460);
    present(nullptr);
    present(nullptr);
    require(view.longPress_ && view.currentReadout_.find(terminalText(*chart.terminal)) != std::string::npos,
        "Event long press did not identify the terminal reason");
    finger(SDL_EVENT_FINGER_UP, 1, marker);
    require(!session.previewing(), "Releasing an event help hold changed the scrub");
    pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, marker);
    pointer(SDL_EVENT_MOUSE_BUTTON_UP, marker);
    require(session.requested() == terminal, "Clicking the event marker did not jump to its exact second");
    waitFor(session, [&] { return session.previewReady(); }, present);
    require(session.displayed()->second == terminal && session.displayedDigest() == session.replayDigest(terminal),
        "Event preview differs from authoritative replay");
    present("n04i-03-run-end");
    click("#live");
    require(!session.previewing() && session.displayed()->second == live, "Live did not clear the event preview");
    std::printf("Forecast interaction passed: comparison, series and scope, pan and zoom, calendar and events, terminal t=%llu\n",
        static_cast<unsigned long long>(terminal));
}

void waitFor(Session& session, const std::function<bool()>& condition, const SmokeFrame& frame)
{
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    do {
        session.update();
        if (!session.error().empty()) throw std::runtime_error(session.error());
        if (frame) frame(nullptr);
        if (condition()) return;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    } while (std::chrono::steady_clock::now() < deadline);
    throw std::runtime_error("Session checkpoint timed out");
}

void profileStartup(Session& session, Selection& selection, Shell& shell, View& view, const SmokeFrame& frame,
                    const std::function<void(const char*)>& sample, std::uint32_t seed)
{
    require(shell.screen() == Screen::title, "Startup profile did not open at the title");
    sample("title");
    InteractionProbe probe{view, frame};
    static_cast<Rml::ElementFormControl&>(probe.control("#seed")).SetValue(std::to_string(seed));
    const auto start = probe.center(probe.control("[data-op=start]"));
    probe.pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, start);
    probe.pointer(SDL_EVENT_MOUSE_BUTTON_UP, start);
    require(shell.screen() == Screen::newGame, "The first title frame did not open the slot book");
    sample("title_interactive");
    frame(nullptr);
    probe.click("[data-op=slot][data-id='1']");
    waitFor(session, [&] { return view.openingReady() && view.terrainReady(); }, frame);
    sample("atlas");
    probe.selectCapital(session, selection);
    frame(nullptr);
    sample("settlement");
}

void preparePracticeShop(Session& session, Selection& selection, const SmokeFrame& frame)
{
    waitFor(session, [&] { return !session.opening(); }, frame);
    const auto* opening = session.displayed();
    require(opening && opening->regions.size() == 20, "Missing opening world");
    selection.select(opening->capital);
    require(selection.inspect(opening, 0), "Opening inspection failed");
    for (int decision = 0; decision < 6 && !canReorder(*session.displayed()); ++decision) {
        const auto& choices = session.displayed()->choices;
        require(!choices.empty(), "No path to the Practice shop");
        const auto random = std::ranges::find(choices, "random", &Choice::id);
        require(session.choose(random == choices.end() ? choices.front() : *random), "Shop decision rejected");
        waitFor(session, [&] { return !session.busy(); }, frame);
    }
    const auto& view = *session.displayed();
    require(canReorder(view), "Practice shop is unavailable");
    selection.select(view.vassalRegion);
    require(selection.inspect(&view, 0), "Practice inspection failed");
    require(selection.stage(&view, 1), "Could not stage Practice reorder");
}

void smoke(Session& session, Selection& selection, const SmokeFrame& frame, View* view)
{
    waitFor(session, [&] { return !session.opening(); }, frame);
    const auto openingSecond = session.displayed()->second;
    const auto openingActions = session.actionCount();
    require(session.displayedDigest() == session.replayDigest(openingSecond), "Opening differs from authoritative replay");
    if (view) waitFor(session, [&] { return view->openingReady() && view->terrainReady(); }, frame);
    if (frame) frame("01-regional-map");
    if (frame) {
        if (view) {
            InteractionProbe probe{*view, frame};
            probe.touchCamera();
            probe.mapInteraction(session);
            probe.mapTransition(session);
            probe.selectCapital(session, selection);
        }
        else selection.select(session.displayed()->capital);
        frame("02-settlement");
        if (view) {
            InteractionProbe probe{*view, frame};
            probe.touchHelp();
            require(!selection.card, "Releasing touch help pinned the Practice");
            probe.click("[data-op=settlement-practice][data-id='0']");
            require(!selection.card, "Quick read selected a slot before expansion");
            probe.click("#card-expand");
            require(selection.card == 0, "Card click did not pin Practice inspection");
            frame("03-practice-inspection");
            probe.key(SDLK_ESCAPE);
            probe.pointer(SDL_EVENT_MOUSE_MOTION, {5, 5});
        } else require(selection.inspect(session.displayed(), 0), "Opening inspection failed");
        if (!view) frame("03-practice-inspection");
    }
    preparePracticeShop(session, selection, frame);
    waitFor(session, [&] {
        const auto coverage = session.coverage();
        return coverage && coverage->completion != timegraph::Completion::running &&
            session.chart().through == coverage->publishedThrough;
    }, frame);
    const auto* original = selection.selected(session.displayed());
    require(original && !original->cards[1].id.empty(), "Smoke requires two real Practices");
    const auto first = original->cards[0].id;
    const auto second = original->cards[1].id;
    const auto generation = session.generation();
    const auto count = session.actionCount();
    const auto before = session.displayed()->second;
    const auto duration = session.displayed()->shopSeconds;
    require(duration.has_value(), "Practice decision did not quote its time cost");
    // The Life Map smoke owns player-facing Reform. Apply the prepared action here to
    // retain this smoke's forecast-replacement, exact replay and map-transition fixture.
    if (frame) frame("04-forecast-edit");
    require(session.reorder(selection.region, *selection.card, *selection.destination), "Board change rejected");
    selection.destination.reset();
    selection.card.reset();
    if (view) {
        waitFor(session, [&] { return !session.busy(); }, frame);
        require(view->liveMapTransitioning(), "Committed time did not start a Live map transition");
        for (const auto* shot : {"n04k-live-00", "n04k-live-01", "n04k-live-02", "n04k-live-03"}) {
            frame(shot);
            SDL_Delay(58);
        }
        SDL_Delay(55);
        frame("n04k-live-04");
    }
    if (frame) {
        waitFor(session, [&] {
            const auto coverage = session.coverage();
            return !session.busy() && coverage && (coverage->completion != timegraph::Completion::running ||
                session.chart().through.value_or(0) >= session.liveSnapshot()->second + 320);
        }, frame);
        frame("06-forecast-running");
    }
    waitFor(session, [&] {
        const auto coverage = session.coverage();
        return !session.busy() && coverage && coverage->publishedThrough && session.chart().through == coverage->publishedThrough &&
            coverage->completion != timegraph::Completion::running;
    }, frame);
    require(session.generation() > generation && session.actionCount() == count + 2, "Board change did not replace forecast");
    const auto* changed = selection.selected(session.displayed());
    require(changed && changed->cards[0].id == second && changed->cards[1].id == first, "Committed Practice order did not change");
    const auto liveSecond = session.displayed()->second;
    require(liveSecond == before + *duration, "Live time differs from Practice quote");
    require(session.previousChart().through && session.divergence() == before,
        "Practice action did not retain the revealed predecessor and edit second");
    if (view) {
        InteractionProbe probe{*view, frame};
        probe.forecast(session);
        probe.mapScrub(session);
        probe.mapGraphics(session);
    }
    const auto liveDigest = session.displayedDigest();
    require(*session.chart().through >= liveSecond + 2, "Forecast stopped before a second can be scrubbed");
    const auto target = std::min(liveSecond + 79, *session.chart().through);
    require(session.scrub(liveSecond + 1), "Scrub initiation failed");
    if (view) {
        InteractionProbe probe{*view, frame};
        probe.scrub(liveSecond, SDL_EVENT_FINGER_DOWN);
        probe.scrub(target, SDL_EVENT_FINGER_MOTION);
    }
    else require(session.scrub(target), "Scrub replacement failed");
    waitFor(session, [&] { return session.previewReady(); }, frame);
    require(session.displayed()->second == target, "Obsolete scrub won");
    require(session.displayedDigest() == session.replayDigest(target), "Displayed restore differs from authoritative replay");
    require(!session.reorder(selection.region, 1, 0), "Forecast preview accepted a live edit");
    require(selection.inspect(session.displayed(), 1), "Preview Practice inspection failed");
    if (frame) frame("07-forecast-preview");
    if (view) InteractionProbe{*view, frame}.scrub(target, SDL_EVENT_FINGER_UP);
    require(session.scrub(liveSecond + 1), "Return-to-live cancellation setup failed");
    if (view) InteractionProbe{*view, frame}.click("#live");
    else session.live();
    session.update();
    require(!session.previewing() && session.displayed()->second == liveSecond && session.displayedDigest() == liveDigest,
            "Return to live failed");
    if (frame) frame("08-return-to-live");
    std::printf("Connected smoke passed: opening t=%llu with %zu actions, generation %llu, %zu actions, scrub t=%llu, live t=%llu\n",
        static_cast<unsigned long long>(openingSecond), openingActions,
        static_cast<unsigned long long>(session.generation()), session.actionCount(),
        static_cast<unsigned long long>(target), static_cast<unsigned long long>(liveSecond));
    if (view) {
        InteractionProbe probe{*view, frame};
        probe.settingsClick("#motion");
        require(probe.reduced(), "Motion toggle did not update the presentation");
        probe.settingsClick("#motion");
    }
}

void InteractionProbe::settlement(Session& session)
{
    const auto tab = [&](unsigned index) {
        return "[data-op=settlement-tab][data-id='" + std::to_string(index) + "']";
    };
    const auto checkOverview = [&](const sim::RuntimeState& state) {
        using namespace sim::runtime;
        const auto regionId = state.find_id<RegionId>(view.selection_.region);
        const auto sites = state.tables.view(state.hot.world.sites);
        const auto site = std::ranges::find(sites, regionId, &Site::regionId);
        require(site != sites.end() && view.settlementReading_.overview.has_value(), "Census missing");
        const auto& local = site->detailedState;
        const auto& reading = *view.settlementReading_.overview;
        const auto independentCount = [&](const auto& classRow, const Census& actual) {
            double elders = 0, scholars = static_cast<double>(classRow.specialists.scholar.adults + classRow.specialists.scholar.children);
            for (const auto& cohort : state.tables.view(classRow.eldersByAge)) elders += cohort.count;
            for (const auto& cohort : state.tables.view(classRow.specialists.scholar.eldersByAge)) scholars += cohort.count;
            return actual.children == classRow.children && actual.adults == classRow.adults &&
                actual.elders == elders && actual.scholars == scholars;
        };
        require(independentCount(local.populationByClass.villager, reading.census[0]) &&
            independentCount(local.populationByClass.stranger, reading.census[1]), "Overview census differs from replay");
        require(reading.meal.has_value() == local.lastMeal.has_value(), "Overview meal presence differs");
        if (local.lastMeal) {
            const auto& expected = state.tables.at(*local.lastMeal);
            require(reading.meal->consumed == expected.consumed && reading.meal->demand == expected.demand &&
                reading.meal->second == expected.tSec, "Overview meal differs from replay");
        }
        require(view.settlementReadSecond_ == state.hot.tSec &&
            view.element("settlement-time").GetAttribute<Rml::String>("aria-label", "").ends_with(
                "Second " + std::to_string(view.settlementReadSecond_.value())),
            "Settlement reading and displayed clock disagree");
        const auto& capacities = state.content->migration.structureHousing;
        double capacity = 0;
        for (const auto& cell : state.tables.view(local.structureSlots.origins))
            if (!cell.construction)
                capacity += std::floor(capacities[cell.structureId.value] * (1 + .25 * std::max(0., cell.qualityBonus.value_or(0))));
        require(view.selection_.selected(session.displayed())->housing == capacity, "Overview housing differs from replay");
        return local;
    };

    waitFor(session, [&] { return view.openingReady(); }, present);
    selectCapital(session, view.selection_);
    present(nullptr);
    click("#dock-settlement");
    present("01-overview-live");
    const auto capital = view.selection_.region;
    const auto live = session.displayed()->second;
    const auto liveDigest = session.liveDigest();
    const auto journal = session.journalDigest();
    const auto openingRegion = *view.selection_.selected(session.displayed());
    checkOverview(session.replayStateForTest(live));
    require(view.settlementScreen_ && view.bounds("panel").w >= view.bounds("layout-frame").w * .95f &&
        control("#board").GetNumChildren() == 5 && !view.document_->QuerySelector("[data-op=stage]"),
        "Full-width Overview omitted its board or exposed standalone Reform");
    require(view.bounds("panel").y + view.bounds("panel").h < view.bounds("timegraph").y + 4,
        "Settlement body obscured the dock");
    click("#overview-provisions [data-reading=housing] button", true);
    require(view.settlementReadingOpen_ && control("#settlement-reading-scroll").GetInnerRML().find(
        view.settlementReading_.overview->economy[1].detail) != std::string::npos,
        "Overview housing did not disclose its capacity explanation");
    key(SDLK_ESCAPE);
    click("#settlement-labour", true);
    require(view.settlementReadingOpen_ && control("#settlement-reading-scroll").GetInnerRML().find("Assigned labour") != std::string::npos,
        "Construction strip did not show its Elder Order and labour reading");
    key(SDLK_ESCAPE);

    control(tab(0).c_str()).Focus(true);
    key(SDLK_RIGHT);
    present("n04w-01-census");
    const auto& census = view.settlementReading_.demographics;
    require(view.settlementTab_ == SettlementTab::census && census && census->ages.total() == openingRegion.population &&
        !census->factions.empty() && !census->labour.empty() &&
        view.context_.GetFocusElement() == &control(tab(1).c_str()) &&
        control(tab(1).c_str()).GetAttribute<Rml::String>("aria-selected", "") == "true",
        "Keyboard did not enter the Demographics census or retain tab focus");
    click(".census-faction .census-measure");
    require(view.settlementReadingOpen_, "Cohort did not open its detail");
    click("#settlement-reading-scroll .term", true);
    require(view.helpPage_ != View::HelpPage::closed, "Cohort term did not open its linked detail");
    key(SDLK_ESCAPE);
    require(view.settlementReadingOpen_, "Closing a linked term closed the census reader");
    key(SDLK_ESCAPE);
    present(nullptr);
    require(!view.settlementReadingOpen_ && view.settlementTab_ == SettlementTab::census,
        "Closing census detail changed the active tab");
    present("n04w-02-allegiance");
    click(tab(0).c_str(), true);

    const auto& board = *view.settlementReading_.structures;
    require(board.capacity > 0 && board.occupied > 0 && !board.buildings.empty(), "Capital construction board is empty");
    const auto underway = std::ranges::find_if(board.buildings, [](const auto& row) { return row.completedCycles.has_value(); });
    const bool hasUnderway = underway != board.buildings.end();
    const auto origin = hasUnderway ? underway->origin : board.buildings.front().origin;
    const auto building = "[data-op=settlement-building][data-id='" + std::to_string(origin) + "']";
    const auto at = center(control(building.c_str()));
    finger(SDL_EVENT_FINGER_DOWN, 1, at);
    finger(SDL_EVENT_FINGER_UP, 1, at);
    present("02a-structure-glance");
    require(view.glanceOpen_ && !view.building_ && !view.inspectedCard_, "Structure skipped its quick read");
    click("#card-expand");
    present("02-structure-inspection");
    require(view.building_ == origin && view.inspectedCard_ && view.inspectedCard_->kind == "structure",
        "Touch did not pin a Structure");
    if (hasUnderway) {
        control(".construction-comparison").ScrollIntoView(Rml::ScrollAlignment::Start);
        present("n04w-03-site-comparison");
        require(view.document_->QuerySelector(".building-underway .f-inputs") &&
            view.document_->QuerySelector(".building-underway .f-tally"),
            "Underway Structure omitted its per-cycle recipe or cycle tally");
    }
    key(SDLK_ESCAPE);
    present(nullptr);
    require(!view.building_ && view.settlementTab_ == SettlementTab::overview &&
        view.context_.GetFocusElement() == &control(building.c_str()),
        "Escape did not close Structure reading and restore focus");

    const auto* card = "[data-op=settlement-practice][data-id='0']";
    const auto point = center(control(card));
    pointer(SDL_EVENT_MOUSE_MOTION, point);
    SDL_Delay(460);
    present("03-practice-board");
    require(!view.inspectedCard_ && view.currentHelp_ == "card:" + openingRegion.cards[0].id + "|" + openingRegion.cards[0].quality &&
        view.element("help").IsClassSet("card-quick") && view.element("help").QuerySelector(".rr .rr-effects") &&
        (!control(card).HasAttribute("data-counters") || view.element("help").QuerySelector(".rr-counters")) &&
        view.element("help").GetInnerRML().find(openingRegion.cards[0].name) != std::string::npos,
        "Mouse hover did not open the quick Practice reading");
    touchHelp();
    require(!view.inspectedCard_, "Releasing a Practice long press pinned its quick read");
    click(card);
    present("03b-practice-glance");
    require(view.glanceOpen_ && !view.inspectedCard_ && view.element("card-glance-rules").QuerySelector(".rr-effects"),
        "Practice tap did not pin the rules beside the card");
    click(building.c_str(), true);
    require(view.glanceOpen_ && view.glanceOpener_.get() == &control(building.c_str()) &&
        !view.inspectedCard_ && !view.building_, "Reading a Practice blocked comparison with its Structure");
    click(card, true);
    require(view.glanceOpener_.get() == &control(card) && control(card).IsClassSet("reading-card"),
        "Reading a Structure blocked comparison with a Practice");
    key(SDLK_ESCAPE);
    present(nullptr);
    require(!view.cardOverlayOpen() && view.context_.GetFocusElement() == &control(card), "Quick read lost Practice focus");
    click(card);
    click("#card-expand");
    present("04-practice-inspection");
    require(view.inspectedCard_ && view.inspectedCard_->id == openingRegion.cards[0].id &&
        view.document_->QuerySelector("#board .piece-face .piece-rim") &&
        view.document_->QuerySelector(".inspection-piece .piece-face"),
        "Pinned Practice or its Board face is missing");
    key(SDLK_ESCAPE);
    present(nullptr);
    require(!view.inspectedCard_ && view.settlementTab_ == SettlementTab::overview &&
        view.context_.GetFocusElement() == &control(card), "Escape did not restore the originating Practice");

    const auto target = std::min<Second>(live + 108, *session.chart().through);
    require(target > live, "Settlement smoke lacks future coverage");
    scrub(target, SDL_EVENT_FINGER_DOWN);
    scrub(target, SDL_EVENT_FINGER_UP);
    waitFor(session, [&] { return session.previewReady(); }, present);
    require(session.displayed()->second == target && session.displayedDigest() == session.replayDigest(target),
        "Settlement preview differs from authoritative replay");
    const auto replay = session.replayStateForTest(target);
    const auto local = checkOverview(replay);
    require(view.document_->QuerySelector(".reading-changed"), "Scrubbed values did not highlight changes");
    present("05-overview-preview");
    click(tab(1).c_str());
    require(view.settlementReading_.demographics && !view.settlementReading_.demographics->lastMoon.empty(),
        "Demographics omitted the retained local Moon");
    click("[data-op=settlement-census-moon]");
    present("n04w-04-labour-and-last-moon");
    key(SDLK_ESCAPE);
    click(tab(0).c_str());
    click("[data-op=settlement-moon]");
    const auto moon = session.settlement(*view.selection_.selected(session.displayed()), SettlementTab::moon, {}).moon;
    require(moon && moon->phases.size() == 6 && view.settlementReadingOpen_,
        "Moon preview lacks the six phase readings");
    const auto& civilization = replay.hot.civilization;
    const auto& expectedMoon = civilization.currentMoonTurn ? civilization.currentMoonTurn : civilization.lastMoonTurn;
    require(expectedMoon && moon->index == expectedMoon->moonIndex && moon->started == expectedMoon->startedSec,
        "Displayed Moon differs from replay");
    present("06-moon-report");
    key(SDLK_ESCAPE);
    click(card);
    click("#card-expand");
    const auto practice = session.settlement(*view.selection_.selected(session.displayed()), SettlementTab::practices, 0).practice;
    const auto slot = local.practiceSlots.slots[0].value;
    require(view.inspectedCard_ && practice && practice->stock == replay.practiceStock[slot] &&
        (!practice->chargeMode || practice->charge == replay.practiceCharge[slot]), "Practice Stock or Charge differs from replay");
    require(!view.document_->QuerySelector("[data-op=stage]"), "Preview exposed a Practice Reform command");
    present("07-practice-preview");
    key(SDLK_ESCAPE);
    const auto& regions = session.displayed()->regions;
    const auto charged = std::ranges::find_if(regions, [](const auto& region) {
        return std::ranges::any_of(region.cards, [](const auto& card) { return card.mode == "Charge"; });
    });
    if (charged != regions.end()) {
        const auto index = std::ranges::find(charged->cards, "Charge", &Card::mode) - charged->cards.begin();
        view.selectRegion(charged->id);
        present(nullptr);
        click(("[data-op=settlement-practice][data-id='" + std::to_string(index) + "']").c_str());
        click("#card-expand");
        const auto charge = session.settlement(*charged, SettlementTab::practices, index).practice;
        const auto regionId = replay.find_id<sim::runtime::RegionId>(charged->id);
        const auto sites = replay.tables.view(replay.hot.world.sites);
        const auto site = std::ranges::find(sites, regionId, &sim::runtime::Site::regionId);
        require(site != sites.end(), "Charge Practice has no settlement in replay");
        const auto chargeSlot = site->detailedState.practiceSlots.slots[index].value;
        require(view.inspectedCard_ && charge && charge->threshold >= 1 && charge->charge == replay.practiceCharge[chargeSlot],
            "Charge inspector omitted the threshold or disagrees with the preview");
        present("08-charge-inspection");
        control("[data-reading=practice-charge]").ScrollIntoView(Rml::ScrollAlignment::Start);
        present("08b-charge-meter");
        key(SDLK_ESCAPE);
    }
    key(SDLK_ESCAPE);
    present(nullptr);
    require(!session.previewing() && session.displayed()->second == live, "Escape did not return to Live");
    view.selectRegion(capital);
    present(nullptr);
    std::optional<Second> activation;
    for (auto s = live + 2; s < live + 32 && s < *session.chart().through; ++s) {
        const auto sample = readSettlement(session.replayStateForTest(s), openingRegion, SettlementTab::practices);
        if (std::ranges::any_of(sample.faces, [](const auto& face) { return face.effects & faceActivation; })) {
            activation = s;
            break;
        }
    }
    require(activation.has_value() && session.scrub(*activation - 1), "Fixture has no local Practice activation");
    waitFor(session, [&] { return session.previewReady(); }, present);
    require(!view.document_->QuerySelector(".face-pulse"), "Manual scrubbing animated a Practice");
    require(session.setPlayback(1), "Could not play into a local Practice activation");
    session.updatePlayback(1);
    waitFor(session, [&] { return session.previewReady() && session.displayed()->second == activation; }, present);
    require(view.document_->QuerySelector("#board .piece-face .face-pulse[data-pulse-second]"),
        "Activation did not pulse its face section");
    present("n04w-11-activation-pulse");
    click("#live");
    require(session.liveDigest() == liveDigest && session.journalDigest() == journal,
        "Settlement inspection modified authoritative state or journal");
    std::printf("Settlement smoke passed: full-width Overview and Demographics, cards, touch and keyboard, structure and Practice inspection, authoritative residents, meal, Moon and Stock at s %llu.\n",
        static_cast<unsigned long long>(target));
}

void settlementSmoke(Session& session, View& view, const SmokeFrame& frame)
{
    InteractionProbe{view, frame}.settlement(session);
}

void InteractionProbe::chaos(Session& session)
{
    waitFor(session, [&] { return view.openingReady() && session.projectedOutcome().has_value(); }, present);
    selectCapital(session, view.selection_);
    const auto live = session.liveDigest();
    const auto journal = session.journalDigest();
    const auto end = session.projectedOutcome()->second;
    present("n04w-05-creep-badge");
    click("#chaos-control", true);
    require(view.chaosOpen_ && control("#chaos-control").GetAttribute<Rml::String>("aria-expanded", "") == "true",
        "Touch did not expand the Coming Dark");
    const auto bounds = [](Rml::Element& node) {
        const auto at = node.GetAbsoluteOffset(Rml::BoxArea::Border);
        const auto size = node.GetBox().GetSize(Rml::BoxArea::Border);
        return SDL_FRect{at.x, at.y, size.x, size.y};
    };
    const auto panelBounds = bounds(control("#chaos-panel"));
    const auto zoomBounds = bounds(control("[data-op=zoom-in]"));
    require(!SDL_HasRectIntersectionFloat(&panelBounds, &zoomBounds),
        "Coming Dark overlaps the map zoom controls");
    present("n04w-06-coming-dark-opening");
    require(session.scrub(end), "Could not restore the end to inspect Chaos");
    waitFor(session, [&] { return session.previewReady(); }, present);
    const auto replay = session.replayStateForTest(end);
    const auto& chaos = replay.hot.civilization.chaos;
    const auto reading = session.chaos();
    require(session.displayed()->chaos.progress == chaos.monsterPressure &&
        session.displayed()->chaos.power == chaos.chaosPower.value_or(0) && chaos.lastMonsterSpawn &&
        reading.spawnSecond == chaos.lastMonsterSpawn->tSec && !reading.pressure.empty(),
        "Coming Dark disagrees with replay or omitted the latest Spawn and pressure");
    require(control("#chaos-details").GetInnerRML().find("Latest Spawn") != std::string::npos &&
        session.displayedDigest() == session.replayDigest(end) && session.liveDigest() == live &&
        session.journalDigest() == journal, "Chaos inspection modified authoritative state or omitted the Spawn");
    present("n04w-07-coming-dark-reckoning");
    auto& panel = control("#chaos-panel");
    panel.Focus(true);
    if (panel.GetScrollHeight() > panel.GetClientHeight() + 1.f) {
        key(SDLK_END);
        require(panel.GetScrollTop() > 0, "Keyboard could not reach the pressure breakdown");
    }
    present("n04w-08-pressure-breakdown");
    key(SDLK_ESCAPE);
    require(!view.chaosOpen_ && session.previewing(), "Closing the Coming Dark disturbed viewed time");
    click("#live");
    settingsClick("#motion");
    // The player HUD has no Live advance (browser parity, Cam 5 Dec 2026);
    // the session API remains for scripted and developer-case scaffolding.
    require(!view.document_->QuerySelector("#run-advance"), "The HUD still offers Advance Live");
    require(session.advanceTarget() == end && session.advanceLive(end), "Could not advance Live to the consequential end");
    waitFor(session, [&] { return session.liveSnapshot()->terminal && view.shownOutcome_.has_value(); }, present);
    require(reduced() && !control("#outcome-dialog").IsClassSet("emphasis") &&
        control("#outcome-year").GetInnerRML().ends_with(std::to_string(end)) &&
        view.committedFeedback_.find("Time committed") != std::string::npos &&
        session.liveDigest() == session.replayDigest(end) && session.journalDigest() == journal,
        "Committed outcome feedback differs from replay or ignores Motion");
    present("n04w-09-consequential-outcome");
    click("#outcome-browse", true);
    waitFor(session, [&] { return session.previewReady(); }, present);
    click("#live");
    present("n04w-10-consequential-time");
    view.shell_.open(Launch{.seed = 42});
    waitFor(session, [&] { return view.openingReady(); }, present);
    preparePracticeShop(session, view.selection_, present);
    require(view.committedFeedback_.starts_with("Practice specialty") &&
        view.committedFeedback_.find("+10 earned") != std::string::npos &&
        view.document_->QuerySelector("#prestige-accent .prestige-ink") &&
        session.liveDigest() == session.replayDigest(session.liveSnapshot()->second),
        "Practice specialty Prestige feedback omitted its source or disagrees with replay");
    present("n04w-12-prestige-gain");
    std::printf("Chaos smoke passed: touch disclosure, restored Creep and Spawn at s %llu, reduced-motion outcome and replay digests.\n",
        static_cast<unsigned long long>(end));
}

void chaosSmoke(Session& session, View& view, const SmokeFrame& frame)
{
    InteractionProbe{view, frame}.chaos(session);
}

void InteractionProbe::research(Session& session)
{
    waitFor(session, [&] { return view.openingReady(); }, present);
    selectCapital(session, view.selection_);
    for (const auto* id : {"taxAssessment", "ossuaryKeeping", "corpseGarden", "borderTolling"}) {
        const auto face = session.pieceFace(id);
        const auto rules = session.cardRules(id);
        require(face && rules && std::ranges::any_of(face->production, &FaceYield::variable) &&
            std::ranges::any_of(rules->effects, [](const auto& effect) {
                return effect.text.starts_with("Produce X Stock. X is ");
            }) && std::ranges::any_of(session.cardSymbols(*face, *rules), [](const auto& symbol) {
                return symbol.kind == "glyph" && symbol.value == "X";
            }), "Variable Stock needs the same X on the card, rules and symbol key");
    }
    require(variableStockFormula(sim::browser::PracticeEffectgenerateStock{}, "birth").empty(),
        "A literal zero was mistaken for a variable Stock yield");
    present("01-research-hud");
    const auto second = session.displayed()->second;
    const auto live = session.liveDigest();
    const auto journal = session.journalDigest();
    auto reference = session.replayStateForTest(second);
    const auto offeredStructure = session.pieceFace("fm_leakingGranary", "silver");
    const auto placedStructure = readPieceFace(reference, "fm_leakingGranary", {}, 1);
    require(offeredStructure && placedStructure && offeredStructure->tier == "silver" &&
        offeredStructure->tier == placedStructure->tier && offeredStructure->name == placedStructure->name &&
        !offeredStructure->bonuses.empty() && !placedStructure->bonuses.empty() &&
        offeredStructure->bonuses.front().amount == placedStructure->bonuses.front().amount,
        "An upgraded Structure changed its printed quality or bonus between offer and board");
    const auto initial = sim::vassal::research_progression(reference);
    const auto tiers = sim::vassal::research_progression(reference).tiers;
    for (std::size_t i = 1; i < tiers.size(); ++i) {
        reference.hot.civilization.research.total = std::nextafter(tiers[i].threshold, 0.);
        const auto before = sim::vassal::research_progression(reference);
        require(before.tier == i - 1 && !before.tiers[i].unlocked && before.tiers[i].chance == 0,
            "Research unlocked a tier before its threshold");
        require(nextMilestone(before)->threshold == tiers[i].threshold, "Next tier milestone was not the next threshold");
        reference.hot.civilization.research.total = tiers[i].threshold;
        const auto hash = sim::state_digest(reference);
        const auto after = sim::vassal::research_progression(reference);
        require(after.tier == i && after.tiers[i].unlocked && after.tiers[i].chance == (i == 1 ? .1 : 1. / (i + 1)),
            "Tier or offer chance failed to change at the Research threshold");
        require(sim::state_digest(reference) == hash, "Reading Research changed the reference state");
    }
    reference.hot.civilization.research.total = reference.compiledContent->settings().researchSilverFullThreshold;
    const auto full = sim::vassal::research_progression(reference);
    require(full.tier == 1 && full.tiers[1].chance == .5 && full.tiers[0].chance == .5,
        "Silver did not reach the full chance at the configured threshold");

    const auto hud = center(control("#research-hud"));
    finger(SDL_EVENT_FINGER_DOWN, 1, hud);
    finger(SDL_EVENT_FINGER_UP, 1, hud);
    present("02-research-library");
    require(view.libraryOpen_ && view.researchFilters_.pool == "common", "Research HUD did not open the Common catalogue");
    require(std::ranges::all_of(view.library_.cards, [&](const CardReading& card) { return view.sprites_.contains(card.id); }),
        "The Research catalogue is missing captured card art");
    const auto dryFarming = std::ranges::find(view.library_.cards, "dryFarming", &CardReading::id);
    require(dryFarming != view.library_.cards.end() && !dryFarming->figures.empty() &&
        dryFarming->figures.front().value.find("Summer 2 / Autumn 6") != std::string::npos &&
        dryFarming->figures.front().value.find("Winter") == std::string::npos,
        "Stock face listed an inactive season or an incorrect seasonal amount");
    const auto apply = [&](const char* selector, const char* value) {
        auto& field = control(selector);
        auto* select = rmlui_dynamic_cast<Rml::ElementFormControlSelect*>(&field);
        require(select != nullptr, "Research filter is not a select field");
        select->SetValue(value);
        present(nullptr);
    };
    // The scrolling viewport deliberately escapes the screen-fit check. Its
    // individual cards must still fit, including multi-cell structures and
    // long two-line names, even when they're below the visible catalogue.
    apply("#research-pool", "");
    Rml::ElementList catalogue;
    view.element("research-scroll").QuerySelectorAll(catalogue, ".library-card");
    require(catalogue.size() == view.library_.cards.size(), "All pools omitted available gamepieces");
    for (auto* card : catalogue) {
        auto* face = card->QuerySelector(".piece-face");
        auto* name = card->QuerySelector(".f-name span");
        auto* paint = card->QuerySelector(".piece-art");
        const auto id = card->GetAttribute<Rml::String>("data-id", "");
        require(face && name && paint && !paint->IsClassSet("blank") && face->QuerySelector(".f-jewel"),
            ("Missing printed card elements on " + id).c_str());
        const auto area = view.bounds(*face);
        const auto label = view.bounds(*name);
        const auto tolerance = std::max(2.f, view.density_);
        const auto rail = area.h * 4 / (face->IsClassSet("practice") ? 238.f : 160.f);
        require(label.w > 0 && label.h > 0 && label.x >= area.x - tolerance &&
            label.x + label.w <= area.x + area.w + tolerance && label.y + label.h <= area.y + area.h - rail + tolerance,
            ("Inscription escaped the card on " + id).c_str());
        require(!face->QuerySelector(".stock-value, .stock-full"), "An uninstalled Library piece claimed a stock balance");
        Rml::ElementList plates;
        face->QuerySelectorAll(plates, ".fp, .f-jewel, .f-worker");
        for (auto* plate : plates) {
            const auto slot = view.bounds(*plate);
            require(slot.x >= area.x - tolerance && slot.y >= area.y - tolerance &&
                slot.x + slot.w <= area.x + area.w + tolerance && slot.y + slot.h <= area.y + area.h + tolerance,
                ("Printed plate escaped the card on " + id + " (" + plate->GetClassNames() + ")").c_str());
        }
        // A fitting printed face is no help if its rules cover the actions.
        // Resolve real font metrics at the test viewport without rendering
        // hundreds of frames or relying on which catalogue rows are onscreen.
        require(view.openCardGlance(*card), ("No quick read for " + id).c_str());
        view.context_.Update();
        const auto panel = view.bounds("card-glance-panel");
        const auto expand = view.bounds("card-expand");
        auto& rules = view.element("card-glance-rules");
        const auto safe = view.bounds("layout-frame");
        require(panel.x >= safe.x - tolerance && panel.x + panel.w <= safe.x + safe.w + tolerance &&
            panel.y >= safe.y - tolerance && panel.y + panel.h <= safe.y + safe.h + tolerance &&
            expand.h > 0 && expand.y + expand.h <= panel.y + panel.h + tolerance,
            ("Quick read escaped its safe frame on " + id).c_str());
        require(rules.GetClientHeight() > 0 && rules.GetScrollHeight() <= rules.GetClientHeight() + tolerance &&
            rules.GetScrollWidth() <= rules.GetClientWidth() + tolerance,
            ("Quick read needs scrolling on " + id).c_str());
        view.backCards();
    }
    std::printf("Card fit passed: %zu printed faces and quick reads across all pools.\n", catalogue.size());
    require(catalogue.size() > 1, "Library lacks a comparison pair");
    // The catalogue sweep restored focus to the very last entry.
    catalogue.front()->ScrollIntoView(Rml::ScrollAlignment::Start);
    present(nullptr);
    for (auto* piece : {catalogue[0], catalogue[1]}) {
        const auto at = center(*piece);
        finger(SDL_EVENT_FINGER_DOWN, 1, at);
        finger(SDL_EVENT_FINGER_UP, 1, at);
        present(piece == catalogue.front() ? "02d-library-first" : "02e-library-compare");
        require(view.glanceOpen_ && view.glanceOpener_.get() == piece,
            "Library summary hid the adjacent painting or ignored comparison");
    }
    key(SDLK_ESCAPE);
    present(nullptr);
    // Verify that drawn requirement marks, nested symbol links and the
    // compact numeric reading survive expansion at the same scroll offset.
    click(".library-card[data-id=brickmaking]", true);
    click("#card-expand", true);
    present("02b-materials");
    require(view.element("card-window-face").QuerySelector(".mark-require") &&
        view.element("card-window-scroll").QuerySelector(".rr-stock .rr-good") &&
        view.element("card-window-symbols").QuerySelector(".mark-require") &&
        view.element("card-window-symbols").QuerySelector(".fitting-head"),
        "Required materials or board modifiers are missing from the shared symbol key");
    key(SDLK_ESCAPE);
    present(nullptr);
    click(".library-card[data-id=taxAssessment]", true);
    click("#card-expand", true);
    present("02c-variable");
    require(view.element("card-window-face").QuerySelector(".f-yields"), "Variable Practice lost its yield plate");
    key(SDLK_ESCAPE);
    present(nullptr);
    // Exercise a dense institution at the actual scroll position as well.
    click(".library-card[data-id=forbiddenObservatory]", true);
    present("02a-observatory-reading");
    Rml::ElementList threatened;
    auto& reading = view.element("card-glance-rules");
    reading.QuerySelectorAll(threatened, ".rr-group .rr-line");
    require(view.glanceOpen_ && threatened.size() == 3 && reading.QuerySelector(".rr-effects > .rr-line"),
        "Observatory must distinguish three conditional bonuses from its candidate bonus");
    key(SDLK_ESCAPE);
    present(nullptr);
    apply("#research-pool", "scholar");
    require(view.researchFilters_.pool == "scholar", "Class pool selection did not apply");
    apply("#research-pool", "common");
    apply("#research-type", "structure");
    apply("#research-trait", "Food");
    apply("#research-availability", "unlocked");
    click("#research-search");
    SDL_Event input{};
    input.type = SDL_EVENT_TEXT_INPUT;
    input.text.text = "granary";
    require(view.input(input), "Research input closed the view");
    present("03-research-filtered");
    require(view.researchFilters_.search == "granary" && view.researchFilters_.type == "structure" &&
        view.researchFilters_.trait == "Food" && view.researchFilters_.availability == "unlocked", "Research filters did not apply");
    Rml::ElementList cards;
    view.element("research-scroll").QuerySelectorAll(cards, ".library-card");
    require(cards.size() == 1 && cards.front()->GetAttribute<Rml::String>("data-id", "") == "granary",
        "Combined class, type, Trait, unlock and text filters returned the wrong cards");
    click("[data-op=cards-card][data-id=granary]", true);
    present("03b-library-glance");
    require(view.glanceOpen_ && view.libraryOpen_ && !view.inspectedCard_, "Library skipped its quick read");
    click("#card-expand", true);
    present("04-library-inspector");
    require(view.inspectedCard_ && view.inspectedCard_->id == "granary" &&
        view.element("card-window-scroll").QuerySelector(".rr .rr-title") &&
        view.element("card-window-symbols").QuerySelector(".sym-row") &&
        view.element("card-window-face").QuerySelector(".piece-fit"), "Library card did not use the three-column inspection");
    {
        // The browser's reading: chips, the title plaque and the Requirement line.
        const auto reading = view.element("card-window-scroll").GetInnerRML();
        require(reading.find("rr-chip") != std::string::npos && reading.find("Granary") != std::string::npos,
            "Inspection omitted the reading chips or title");
    }
    click("#card-window-scroll .term-link");
    present("04a-nested-glossary");
    require(view.inspectedCard_ && view.cardTermPath_.size() == 1 && view.element("card-reference").IsClassSet("card-open"),
        "A rules term did not open its reference over the card");
    const auto firstTerm = view.cardTermPath_.front();
    if (view.element("card-reference-scroll").QuerySelector(".term-link")) {
        click("#card-reference-scroll .term-link");
        require(view.cardTermPath_.size() == 2, "A term inside a reference did not open a nested reference");
        click(".card-reference-back");
        require(view.cardTermPath_.size() == 1 && view.cardTermPath_.front() == firstTerm, "Back did not return to the first reference");
    }
    key(SDLK_ESCAPE);
    present(nullptr);
    require(view.cardTermPath_.empty() && view.inspectedCard_, "Escape did not close the reference over the card");
    click("#card-window-symbols .term-link");
    present("04c-symbol-reference");
    require(view.cardTermPath_.size() == 1, "A Symbols row did not open its reference");
    const auto readingPosition = view.element("card-window-scroll").GetScrollTop();
    while (!view.cardTermPath_.empty()) {
        key(SDLK_ESCAPE);
        present(nullptr);
    }
    require(view.inspectedCard_ && !view.element("card-reference").IsClassSet("card-open") &&
        view.element("card-window-scroll").GetScrollTop() == readingPosition, "Closing a definition lost the card reading position");
    key(SDLK_ESCAPE);
    present(nullptr);
    require(view.libraryOpen_ && !view.inspectedCard_ && view.researchFilters_.search == "granary",
        "Closing the inspector lost the Library filters");
    apply("#research-availability", "locked");
    require(view.element("research-scroll").QuerySelector(".empty-reading"), "Locked filter included a Bronze card");
    click("[data-op=cards-clear]");
    apply("#research-type", "practice");
    auto& viewport = view.element("research-scroll");
    const auto clip = view.bounds("research-scroll");
    const SDL_FPoint swipeFrom{clip.x + clip.w / 2, clip.y + clip.h * .82f};
    const SDL_FPoint swipeTo{swipeFrom.x, clip.y + clip.h * .22f};
    finger(SDL_EVENT_FINGER_DOWN, 1, swipeFrom);
    finger(SDL_EVENT_FINGER_MOTION, 1, swipeTo);
    finger(SDL_EVENT_FINGER_UP, 1, swipeTo);
    present("04b-library-scrolled");
    require(viewport.GetScrollTop() > 0 && !view.inspectedCard_, "Library swipe did not scroll the cards");
    cards.clear();
    viewport.QuerySelectorAll(cards, ".library-card");
    const auto visible = std::ranges::find_if(cards, [&](auto* item) {
        const auto at = center(*item);
        return SDL_PointInRectFloat(&at, &clip);
    });
    require(visible != cards.end(), "Scrolled Library has no visible card");
    const auto opener = (*visible)->GetObserverPtr();
    const auto libraryPosition = viewport.GetScrollTop();
    (*visible)->Focus(true);
    key(SDLK_RETURN);
    present(nullptr);
    require(view.glanceOpen_ && view.context_.GetFocusElement() == &view.element("card-expand"),
        "Keyboard did not focus Full details");
    key(SDLK_RETURN);
    present(nullptr);
    require(view.inspectedCard_.has_value(), "Keyboard did not open a card in the scrolled Library");
    key(SDLK_ESCAPE);
    present(nullptr);
    require(view.researchFilters_.type == "practice" && viewport.GetScrollTop() == libraryPosition &&
        view.context_.GetFocusElement() == opener.get(), "Returning from a card lost the filter, scroll or focus");
    click("#library-close");
    click("#dock-settlement");
    click("[data-op=settlement-practice][data-id='0']");
    click("#card-expand");
    present("05-settlement-inspector");
    require(view.inspectedCard_ && view.element("card-window-scroll").QuerySelector(".multiplier-pair"),
        "Settlement inspector omitted the paired multipliers");
    key(SDLK_ESCAPE);
    present(nullptr);
    click("#dock-atlas");
    require(session.liveDigest() == live && session.displayedDigest() == live && session.journalDigest() == journal,
        "Reading or inspecting cards changed the authoritative state or journal");
    // The browser fixture puts Observation one activation below a tier unlock.
    if (initial.tier + 1 < initial.tiers.size() && initial.total == initial.tiers[initial.tier + 1].threshold - 1) {
        const auto target = second + 1;
        require(session.scrub(target), "Could not request the Research transition second");
        waitFor(session, [&] { return session.previewReady(); }, present);
        require(view.research_.tier == initial.tier + 1 && view.research_.total == initial.total + 1,
            "Restoring the activation second did not update the Research HUD");
        click("#research-hud");
        present("06-threshold-transition");
        require(session.displayedDigest() == session.replayDigest(target) && session.liveDigest() == live &&
            session.journalDigest() == journal, "The restored Research Library changed the digest or journal");
        key(SDLK_ESCAPE);
        key(SDLK_ESCAPE);
        present(nullptr);
        require(view.research_.tier == initial.tier, "Back to Live did not restore the earlier Research tier");
    }
    std::puts("Research smoke passed: threshold and offer chance transitions, Library filters and search, shared inspector and immutable digest.");
}

void researchSmoke(Session& session, View& view, const SmokeFrame& frame)
{
    InteractionProbe{view, frame}.research(session);
}

void InteractionProbe::territory(Session& session, const SaveSlots& store, const std::filesystem::path& fixture)
{
    using namespace sim::runtime;
    using core::json::Value;
    const auto idle = [&] { waitFor(session, [&] { return view.openingReady() && !session.busy(); }, present); };
    const auto pick = [&](const char* id) {
        view.selectRegion(id);
        present(nullptr);
        const auto* selected = view.selection_.selected(session.displayed());
        require(selected && selected->id == id, "Territory fixture is missing the selected region");
        return *selected;
    };
    const auto restore = [&](Second second) {
        require(session.scrub(second), "Could not request territory fixture second");
        waitFor(session, [&] { return session.previewReady(); }, present);
        require(session.displayed()->second == second && view.settlementReadRevision_ == session.viewRevision() &&
            session.displayedDigest() == session.replayDigest(second), "Territory panel missed the authoritative restore");
    };
    const auto tap = [&](const char* selector) {
        auto& button = control(selector);
        button.ScrollIntoView(Rml::ScrollAlignment::Nearest);
        present(nullptr);
        const auto at = center(button);
        finger(SDL_EVENT_FINGER_DOWN, 1, at);
        finger(SDL_EVENT_FINGER_UP, 1, at);
        present(nullptr);
    };
    const auto checkRuin = [&](std::string_view heading) {
        require(view.selection_.selected(session.displayed())->ruin && !view.settlementReading_.overview &&
            !view.document_->GetElementById("settlement-tabs") && !view.document_->GetElementById("overview-total") &&
            view.panelMarkup_.find(heading) != std::string::npos, "Ruin exposed an active settlement readout");
    };

    idle();
    waitFor(session, [&] { return view.terrainReady(); }, present);
    pick("R12");
    click("#dock-settlement");
    const auto& economy = view.settlementReading_.overview->economy;
    const auto hosted = std::ranges::find_if(economy, [](const auto& row) {
        return row.key.starts_with("stock-") && row.detail.find("1 linked") != std::string::npos;
    });
    require(hosted != economy.end() && hosted->sources.empty(), "Hosted Stock fixture did not show linked providers");
    const auto providers = "[data-op=settlement-stock][data-id='" + hosted->key + "']";
    click(providers.c_str());
    const auto named = control("#stock-drilldown .stock-source-list").GetInnerRML();
    require(named.find("Central Plains") != std::string::npos && named.find('\n') != std::string::npos,
        "Hosted Stock omitted the named provider breakdown");
    present("01a-hosted-providers");
    click("#settlement-reading-close");
    require(!view.settlementReadingOpen_ && view.selection_.region == "R12",
        "Closing Stock sources changed the selected region");
    click("[data-op=settlement-stock][data-id='market-stock']");
    require(control("#stock-drilldown .stock-source-list").GetInnerRML().find("Currency / unit") != std::string::npos,
        "Stock disclosure did not show named offers");
    present("01-stock-sources");
    click("#dock-atlas");
    pick("R04");
    const auto& market = view.settlementReading_.storefront;
    require(market && market->identity == "Grain Village" && !market->offers.empty() &&
        market->offers.front().value.find('/') != std::string::npos &&
        market->offers.front().detail.find("each Food phase") != std::string::npos,
        "Neutral storefront omitted its identity, capacity or replenishment");
    click("#dock-settlement");
    present("02-neutral-storefront");
    require(view.settlementScreen_ && !view.document_->QuerySelector("#board"), "Neutral destination exposed an active board");
    click("#dock-atlas");

    pick("R16");
    restore(1584);
    checkRuin("Monster-held ruin · Strength 3");
    require(view.panelMarkup_.find("Repelled") != std::string::npos &&
        view.panelMarkup_.find("Next attack target") != std::string::npos &&
        view.selection_.selected(session.displayed())->population == 0, "Ruin threat or graph population changed");
    const auto at1584 = session.replayStateForTest(1584);
    const auto* ruin = sim::territory::site_at_region(at1584, at1584.find_id<RegionId>("R16"));
    require(ruin->detailedState.populationByClass.villager.children == 6 &&
        ruin->detailedState.populationByClass.villager.adults == 18, "Ruin lost the dormant census");
    present("03-monster-ruin");

    view.shell_.open({.save = fixture});
    idle();
    waitFor(session, [&] { return view.terrainReady(); }, present);
    require(session.liveSnapshot() && session.liveSnapshot()->second == 9, "Prepared territory run did not open");
    const auto restored = pick("R12");
    click("#dock-settlement");
    require(restored.detailed && !restored.ruin && restored.population > 0 && view.settlementReading_.overview &&
        view.document_->GetElementById("settlement-tabs") && view.document_->GetElementById("overview-total"),
        "Conquered ruin did not restore its active census and boards");
    present("04-restored-settlement");
    restore(0);
    checkRuin("Unrestored ruin");
    present("05-cleared-ruin");
    click("#live");
    click("#dock-atlas");

    pick("R16");
    click("#dock-settlement");
    click("[data-op=settlement-tab][data-id='1']");
    const auto oldScope = view.localGraph_;
    tap("[data-op=settlement-cycle][data-id=next]");
    require(view.selection_.region == "R09" && view.settlementTab_ == SettlementTab::census &&
        oldScope && view.localGraph_ && view.graphScopeLabel_ == view.selection_.selected(session.displayed())->name,
        "Touch settlement cycle lost world order, tab or plot scope");
    present("06-next-settlement");
    key(SDLK_LEFTBRACKET);
    present(nullptr);
    require(view.selection_.region == "R16" && view.settlementTab_ == SettlementTab::census,
        "Keyboard settlement cycle did not wrap in reverse");
    present("07-previous-settlement");
    click("[data-op=settlement-cycle][data-id=next]");
    require(view.selection_.region == "R09", "Mouse settlement cycle did not select the next holding");
    key(SDLK_LEFTBRACKET);
    present(nullptr);
    click("[data-op=settlement-tab][data-id='0']");

    control("[data-op=settlement-garrison]").Focus(true);
    key(SDLK_RETURN);
    present(nullptr);
    const auto& choices = view.settlementReading_.overview->garrison->choices;
    const auto legal = std::ranges::find(choices, "R09", &GarrisonChoice::id);
    require(legal != choices.end() && legal->reason.empty() &&
        std::ranges::find(view.map_.garrisonTargets_, legal->region) != view.map_.garrisonTargets_.end(),
        "Legal garrison target was not highlighted");
    const auto live = session.replayStateForTest(9);
    require(legal->defense == sim::territory::military(live, live.find_id<RegionId>("R09"),
        live.practiceVocabulary.player).defense, "Garrison chooser Defense differs from replay");
    const auto* ally = "[data-op=settlement-garrison-target][data-id=R09]";
    require(view.context_.GetFocusElement() == &control(ally), "Keyboard focus did not enter the garrison choices");
    const auto invalid = std::ranges::find_if(choices, [](const auto& choice) { return !choice.reason.empty(); });
    require(invalid != choices.end(), "Missing an ineligible garrison target");
    const auto invalidControl = "[data-op=settlement-garrison-target][data-id='" + invalid->id + "']";
    require(control(invalidControl.c_str()).HasAttribute("disabled") &&
        view.panelMarkup_.find(invalid->reason) != std::string::npos, "Ineligible garrison target has no disabled reason");
    const auto startingActions = session.actionCount();
    tap(invalidControl.c_str());
    require(!view.dialog_ && session.actionCount() == startingActions, "Touch on ineligible target submitted an action");

    view.element("settlement-scroll").SetScrollTop(0);
    present("06-garrison-choices");
    const auto clock = view.bounds("settlement-time");
    const auto overviewBack = view.bounds(control("[data-op=settlement-garrison-cancel]"));
    require(clock.y + clock.h <= overviewBack.y + 1.f, "Overview button crowds the settlement clock");
    control(ally).Focus(true);
    key(SDLK_RETURN);
    present("07-garrison-confirm");
    require(view.dialog_ && session.actionCount() == startingActions, "Garrison choice skipped confirmation");
    key(SDLK_ESCAPE);
    present(nullptr);
    require(view.garrisonChoosing_ && !view.dialog_ && session.actionCount() == startingActions,
        "Cancel committed or discarded the garrison chooser");
    click(ally);
    tap("#dialog-confirm");
    idle();

    const auto verifyAssignment = [&](std::size_t expectedCount, const char* target) {
        const auto second = session.displayed()->second;
        require(second == 9 && expectedCount == session.actionCount() &&
            session.displayedDigest() == session.replayDigest(second), "Applied support diverges from authoritative replay");
        require(session.save(store, Slot::first), "Could not inspect the UI journal");
        const auto save = readNativeSave(store.path(Slot::first));
        const auto& entry = save.journal.entries().back();
        const auto* source = entry.payload.find("regionId");
        const auto* destination = entry.payload.find("targetRegionId");
        require(entry.tSec == second && entry.kind == "settlementAssignGarrison" && source &&
            source->as_string() == "R16" && destination && (target ? destination->as_string() == target :
            destination->kind() == Value::Kind::null), "Garrison journal payload differs from the browser action");
        const auto* guard = sim::settlement::detailed_site(save.live, save.live.find_id<RegionId>("R16"));
        const auto& assigned = guard->detailedState.garrison->supportTargetRegionId;
        require(assigned.has_key() && (target ? assigned.value() == save.live.find_id<RegionId>(target) :
            !assigned.value()), "The restored garrison disagrees with its journal");
    };
    verifyAssignment(startingActions + 1, "R09");
    require(!view.garrisonChoosing_ && view.garrisonHighlights_.empty() &&
        view.settlementReading_.overview->garrison->supported != "Local",
        "Committed assignment left highlights or failed to update the Overview");
    present("08-support-assigned");
    click("[data-op=settlement-garrison]");
    tap("[data-op=settlement-garrison-target][data-id='']");
    control("#dialog-confirm").Focus(true);
    key(SDLK_RETURN);
    idle();
    verifyAssignment(startingActions + 2, nullptr);
    require(view.settlementReading_.overview->garrison->supported == "Local", "Local support label did not return");
    click("#dock-atlas");
    require(view.map_.garrisonTargets_.empty(), "Atlas displayed stale garrison highlights after returning");
    std::puts("Territory smoke passed: s 1584 ruin, restored settlement, market and Stock, cycling, disabled and legal support, local recall and replay.");
}

void territorySmoke(Session& session, View& view, const SmokeFrame& frame, const SaveSlots& store,
                    const std::filesystem::path& fixture)
{
    InteractionProbe{view, frame}.territory(session, store, fixture);
}

void InteractionProbe::crests(Session& session)
{
    using namespace sim::runtime;
    using Part = CrestLayer::Part;
    const auto index = [&](std::string_view id) {
        const auto& rows = session.displayed()->regions;
        const auto row = std::ranges::find(rows, id, &Region::id);
        require(row != rows.end(), "Seed-42 crest fixture is missing a region");
        return static_cast<std::size_t>(row - rows.begin());
    };
    const auto at = [&](std::string_view id, Part part) {
        const auto i = index(id);
        const auto& targets = view.crests_.targets_;
        const auto target = std::ranges::find_if(targets, [&](const auto& hit) { return hit.region == i && hit.part == part; });
        if (target == targets.end()) throw std::runtime_error("Crest " + std::string(id) + " has no visible hit area for part " +
            std::to_string(static_cast<int>(part)));
        const auto box = target->box;
        const SDL_FPoint center{box.x + box.w / 2, box.y + box.h / 2};
        require(view.crests_.hit(center) == &*target, "Crest readout hit area overlaps another target");
        return center;
    };
    const auto restore = [&](Second second) {
        require(session.scrub(second), "Could not request the crest fixture second");
        waitFor(session, [&] { return session.previewReady(); }, present);
        require(session.displayed()->second == second && view.crests_.revision_ == session.viewRevision() &&
            view.crests_.second_ == second && !view.crests_.changedAt_ &&
            session.displayedDigest() == session.replayDigest(second), "Crest did not snap on the restored frame");
        return session.replayStateForTest(second);
    };
    const auto town = [&](const sim::RuntimeState& state, std::string_view id, CrestControl control) {
        const auto i = index(id);
        const auto& row = session.displayed()->crests.regions[i];
        const auto& region = state.tables.view(state.hot.world.regions)[i];
        const auto* site = sim::territory::site_at_region(state, region.id);
        require(row.town && site && row.control == control, "Town crest control disagrees with the fixture");
        const auto& people = site->detailedState.populationByClass;
        double adults = 0, residents = 0, workers = 0;
        const auto& settings = state.compiledContent->settings();
        for (const auto* cohort : {&people.villager, &people.stranger}) {
            adults = cohort->adults;
            for (const auto& elders : state.tables.view(cohort->eldersByAge)) adults += elders.count;
            residents += adults + cohort->children;
            workers += std::floor(adults / std::max(1., settings.populationPerToken));
        }
        double assigned = 0;
        for (const auto& slot : sim::practice::detail::workers(state, *site)) assigned += slot.tokens;
        const auto factions = sim::settlement::faction_totals(state, site->id);
        const auto count = [&](auto id) {
            const auto found = std::ranges::find_if(factions, [&](const auto& entry) { return entry.key == id; });
            return found == factions.end() ? 0. : found->value;
        };
        const auto free = count(state.practiceVocabulary.player), crown = count(state.practiceVocabulary.external);
        require(row.allegiance == std::array{free, crown, residents - free - crown} && row.assigned == assigned &&
            row.workers == std::max(assigned, workers) && row.prestige == std::floor(residents / 20.), "Crest counts differ from replay");
        require(row.income == (region.controller == state.practiceVocabulary.player), "Prestige activity differs from replay");
        if (row.held) {
            const auto military = sim::territory::military(state, region.id, region.controller);
            const auto resistance = sim::territory::resistance(state, *site, region.controller);
            const auto pressure = residents * resistance.units / (residents - resistance.loyal) / 10.;
            const auto limit = .7 / (1. + military.force / pressure);
            require(row.force == military.force && row.zeroForceShare == .7 &&
                std::abs(row.minimumShare - limit) < 1e-12 && row.minimumLoyal == std::ceil(residents * limit - 1e-9),
                "Force shield or sword differs from rebuilt state");
        } else require(row.minimumShare == 0 && row.zeroForceShare == 0, "An unheld crest has holding markers");
        if (control == CrestControl::unrest) {
            const auto& episode = *site->detailedState.control->unrest;
            require(row.unrestYears == (episode.untilSec - state.hot.tSec) / (4 * settings.seasonDurationSec) &&
                row.unrestChaos == settings.unrestChaosPerYear, "Unrest years or Chaos differs from replay");
        }
    };
    const auto monster = [&](const sim::RuntimeState& state, std::string_view id, std::string_view target) {
        const auto& row = session.displayed()->crests.regions[index(id)];
        const auto regions = state.tables.view(state.hot.world.regions);
        const auto expected = regions[index(id)].monster->defense;
        const auto& destination = regions[index(target)];
        const auto defense = sim::territory::military(state, destination.id, destination.controller).defense;
        require(row.monster && row.monster->strength == expected && row.monster->target == index(target) &&
            row.monster->defense == defense && row.monster->willBeRepelled == (defense > 0 && defense >= expected),
            "Monster attack readout differs from rebuilt state");
        return *row.monster;
    };

    waitFor(session, [&] { return view.openingReady(); }, present);
    present("01-overview");
    const auto opening = session.replayStateForTest(0);
    town(opening, "R12", CrestControl::supported);
    town(opening, "R10", CrestControl::supported);
    town(opening, "R04", CrestControl::unheld);
    monster(opening, "R16", "R08");
    require(session.displayed()->crests.regions[index("R10")].crown, "Opening Crown crest has no capital finial");
    require(std::ranges::none_of(view.crests_.expanded_, std::identity{}), "Overview unexpectedly disclosed full crests");
    const auto playerRegion = index("R12");
    const auto area = view.bounds("map");
    const auto atlasCamera = view.map_.camera_;
    const auto openingCrest = at("R12", Part::workers);
    const auto touchCrest = [&](Uint64 timestamp = 0) {
        finger(SDL_EVENT_FINGER_DOWN, 1, openingCrest, timestamp);
        finger(SDL_EVENT_FINGER_UP, 1, openingCrest, timestamp);
        present(nullptr);
    };
    const auto firstTap = SDL_GetTicksNS();
    touchCrest(firstTap);
    require(view.element("panel").IsVisible(true) && view.element("settlement-practices").IsVisible(true) &&
        !view.settlementScreen_, "The first crest tap did not disclose the regional board on the atlas");
    touchCrest(firstTap + SDL_MS_TO_NS(80));
    require(view.settlementScreen_ && view.selection_.region == "R12",
        "A second tap at the original crest position did not open Settlement");
    present("n07i-crest-double-tap");
    click("#dock-atlas", true);
    waitFor(session, [&] { return view.map_.camera_ == atlasCamera; }, present);
    touchCrest();
    present("n07i-region-board");
    click("#region-return", true);
    waitFor(session, [&] { return view.map_.camera_ == atlasCamera; }, present);
    require(view.selection_.region.empty() && view.graphScope_ == civilizationScope,
        "Returning from the regional board did not restore Civilization scope");
    RegionalMap easternSelection;
    easternSelection.focus({1., .5}, 1.03f, .29f);
    easternSelection.animate(SDL_GetTicks(), true);
    require(easternSelection.project({1., .5}, area).x < area.x + area.w * .39f,
        "Far eastern selection is hidden by the regional reader");
    const auto playerAnchor = view.map_.project(session.shapes()[playerRegion].label, area);
    view.map_.zoom(12, playerAnchor, area);
    view.map_.animate(SDL_GetTicks(), true);
    view.markersDirty_ = true;
    present("01b-unselected-zoom");
    require(view.crests_.expanded_[playerRegion], "An unselected crest did not disclose when its region fit");
    at("R12", Part::allegiance);
    view.map_.overview();
    view.map_.animate(SDL_GetTicks(), true);
    view.markersDirty_ = true;
    present(nullptr);

    const auto worker = at("R12", Part::workers);
    pointer(SDL_EVENT_MOUSE_MOTION, worker);
    SDL_Delay(460);
    present("02-workers-hover");
    if (view.hoveredRegion_ != "R12" || view.currentHelp_.find("1 assigned, 0 unused") == std::string::npos) {
        const auto* target = view.crests_.hit(view.pointer_);
        throw std::runtime_error("Worker help mismatch. Region " + view.hoveredRegion_ + ", part " +
            (target ? std::to_string(static_cast<int>(target->part)) : "none") + ", dwell " +
            std::to_string(view.now_ - view.hoveredAt_) + " ms, tooltip: " + view.currentHelp_);
    }
    pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, worker);
    present(nullptr);
    require(view.crests_.pressed_ && view.selection_.region.empty(), "Crest press feedback did not precede activation");
    pointer(SDL_EVENT_MOUSE_BUTTON_UP, worker);
    present(nullptr);
    require(view.selection_.region == "R12", "Releasing the crest did not select its region");
    require(view.bounds("map").w == area.w && view.graphScope_ != civilizationScope,
        "Regional selection changed atlas bounds or kept civilization scope");
    present("n07b-region-selected");
    view.map_.overview();
    view.map_.animate(SDL_GetTicks(), true);
    view.markersDirty_ = true;
    pointer(SDL_EVENT_MOUSE_MOTION, {1, 1});
    view.element("graphics").Focus();
    view.element("map").Focus(true);
    present("03-held-selected");
    require(!view.crests_.placements_.empty() && view.crests_.placements_.front().full && view.map_.camera_.zoom == 1,
        "Selected crest lost full disclosure at overview scale");
    require(view.crests_.focused_, "Selected crest did not show keyboard focus");
    at("R12", Part::stock);
    pointer(SDL_EVENT_MOUSE_MOTION, {1, 1});
    view.element("graphics").Focus();
    view.selectRegion("R10");
    present("04-crown-selected");
    at("R10", Part::crown);
    view.selectRegion("R04");
    present("05-unheld-selected");
    at("R04", Part::prestige);

    view.selectRegion("R20");
    town(restore(966), "R20", CrestControl::unrest);
    waitFor(session, [&] { return view.map_.camera_ == view.map_.target_; }, present);
    present("06-unrest-preview");
    const auto unrest = at("R20", Part::allegiance);
    finger(SDL_EVENT_FINGER_DOWN, 1, unrest);
    SDL_Delay(460);
    present("07-unrest-touch-help");
    require(view.longPress_ && view.currentHelp_.find("10 years remaining") != std::string::npos,
        "Touch did not expose the Unrest explanation");
    finger(SDL_EVENT_FINGER_UP, 1, unrest);

    view.selectRegion("R16");
    const auto repelledState = restore(1584);
    const auto repelled = monster(repelledState, "R16", "R08");
    const auto& event = *repelledState.hot.civilization.chaos.lastMonsterSpawn;
    require(repelled.repelGain == *event.strengthAfter - *event.strengthBefore && repelled.strength == 3,
        "Restored repel feedback differs from the retained attack outcome");
    waitFor(session, [&] { return view.map_.camera_ == view.map_.target_; }, present);
    present("08-monster-repel");
    const auto badge = at("R16", Part::monster);
    pointer(SDL_EVENT_MOUSE_MOTION, badge);
    SDL_Delay(460);
    present(nullptr);
    require(view.currentHelp_.find("Monster Strength 3") != std::string::npos, "Mouse did not expose Monster Strength help");
    finger(SDL_EVENT_FINGER_DOWN, 1, badge);
    SDL_Delay(460);
    present("09-monster-touch-help");
    require(view.longPress_ && view.currentHelp_.find("Last: Repelled") != std::string::npos,
        "Touch did not expose the Monster's attack and repel help");
    finger(SDL_EVENT_FINGER_UP, 1, badge);
    require(view.selection_.region == "R16", "Touch inspection changed selection");

    restore(1);
    require(!session.displayed()->crests.transfers.empty(), "A retained Stock transfer did not reach the atlas");
    present("10-transfer-preview");

    // Use view-only samples to check the motion endpoints independently of
    // how far a particular live action advances time.
    const auto first = *session.displayed();
    auto next = first;
    const auto player = index("R12");
    ++next.second;
    next.crests.regions[player].workers += 9;
    CrestLayer animation(view.crests_.artwork_);
    animation.update(first, {1000, 1, false, true});
    animation.update(next, {1010, 2, false, true});
    require(animation.changedAt_ == 1010 && animation.at(player, 0).workers == first.crests.regions[player].workers &&
        animation.at(player, .5f).workers == first.crests.regions[player].workers + 4.5,
        "Live crests did not ease from the previously displayed value");
    animation.update(next, {1020, 2, true, true});
    require(!animation.changedAt_ && animation.at(player, 1).workers == next.crests.regions[player].workers,
        "Disabling Motion did not snap a Live crest");
    std::printf("Crest smoke passed: seed 42, held/unheld/Monster at s 0, transfer at s 1, Unrest at s 966, repel at s 1584.\n");
}

void crestSmoke(Session& session, View& view, const SmokeFrame& frame)
{
    InteractionProbe probe{view, frame};
    probe.crests(session);
    probe.stockRecovery(session);
}

void InteractionProbe::stockRecovery(Session& session)
{
    if (!view.selection_.region.empty()) click("#region-return");
    require(view.selection_.region.empty() && view.graphScope_ == civilizationScope,
        "Regional return did not restore the atlas and Civilization scope");
    constexpr Second boundary = 2;
    constexpr Second previous = boundary - 1;
    const auto live = session.liveDigest();
    const auto journal = session.journalDigest();
    const auto earlier = session.replayStateForTest(previous);
    const auto current = session.replayStateForTest(boundary);
    std::vector<TransferReading> expected, retained;
    appendStockTransfers(earlier, previous, expected);
    appendStockTransfers(current, boundary, retained);
    require(expected.size() == 1 && retained.size() == 1 &&
        earlier.hot.world.regions.size() > std::max(expected.front().source, expected.front().destination) &&
        session.displayed()->regions[expected.front().source].id == "R10" &&
        session.displayed()->regions[expected.front().destination].id == "R09",
        "Seed 42 no longer overwrites the R10 to R09 Stock batch at second 2");

    waitFor(session, [&] { return view.terrainReady(); }, present);
    view.graphWindow_ = {0, 32};
    present(nullptr);
    const auto plot = view.plot();
    const auto at = [&](Second second) { return SDL_FPoint{view.xAt(second), plot.y + plot.h / 2}; };
    const auto noRecovery = [&] {
        return !session.transferRestore_.valid() && !session.attemptedTransferRecovery_ &&
            session.recoveredTransfers().empty() && !view.crests_.hasRecovered_;
    };
    const auto restore = [&](Second second) {
        waitFor(session, [&] { return session.previewReady() && session.displayed()->second == second; }, present);
    };
    pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, at(4));
    for (const auto second : {previous, boundary, previous, boundary}) {
        pointer(SDL_EVENT_MOUSE_MOTION, at(second));
        restore(second);
        SDL_Delay(45);
        present(nullptr);
        require(view.drag_ == View::Drag::graph && noRecovery(), "Stock recovery ran during a graph drag");
    }
    SDL_Delay(165);
    present("11-stock-before-recovery");
    require(noRecovery() && session.displayedDigest() == session.replayDigest(boundary) &&
        std::ranges::equal(session.displayed()->crests.transfers, retained),
        "A held pointer recovered Stock or changed the displayed boundary");
    const auto area = view.bounds("map");
    view.drawFrame();
    const auto before = atlasPixels(view.renderer_, area);
    pointer(SDL_EVENT_MOUSE_MOTION, at(boundary));
    pointer(SDL_EVENT_MOUSE_BUTTON_UP, at(boundary));
    present(nullptr);
    require(noRecovery(), "Stock recovery ran before the scrub settled");

    const auto frameMs = [](Uint64 since) { return (SDL_GetTicksNS() - since) / 1e6; };
    std::vector<double> idleFrames;
    double queuedFrame = 0, recoveredFrame = 0;
    waitFor(session, [&] { return session.transferRestore_.valid(); }, [&](const char*) {
        const auto start = SDL_GetTicksNS();
        present(nullptr);
        if (session.transferRestore_.valid()) queuedFrame = frameMs(start);
        else idleFrames.push_back(frameMs(start));
    });
    const auto queued = SDL_GetTicksNS();
    const auto charged = session.storage().chargedBytes();
    waitFor(session, [&] { return view.crests_.hasRecovered_; }, [&](const char*) {
        const auto start = SDL_GetTicksNS();
        present(nullptr);
        if (view.crests_.hasRecovered_) recoveredFrame = frameMs(start);
    });
    const auto queuedToDraw = frameMs(queued);
    require(std::ranges::equal(session.recoveredTransfers(), expected) &&
        std::ranges::equal(session.displayed()->crests.transfers, retained) &&
        session.displayedDigest() == session.replayDigest(boundary),
        "Recovered Stock differs from the previous batch or altered the displayed snapshot");
    require(session.storage().chargedBytes() == charged, "Stock recovery grew the forecast's retained storage");
    view.drawFrame();
    require(atlasPixels(view.renderer_, area) != before, "Recovered Stock did not reach atlas pixels");
    present("12-stock-after-recovery");
    const bool motion = view.reduced_;
    view.reduced_ = true;
    present(nullptr);
    require(view.crests_.hasRecovered_, "Motion Off hid the held Stock packets");
    view.reduced_ = motion;

    std::vector<double> workerMs;
    std::size_t restoredBytes = 0;
    for (int i = 0; i < 24; ++i) {
        const auto start = SDL_GetTicksNS();
        const auto result = session.forecast_.backgroundStateAtSecond(session.generation(), previous).get();
        workerMs.push_back(frameMs(start));
        require(result.status == timegraph::RestoreStatus::ready && result.state,
            "Could not sample the previous Stock restore");
        restoredBytes = timegraph::detail::runtime_bytes(*result.state);
    }

    pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, at(4));
    pointer(SDL_EVENT_MOUSE_MOTION, at(boundary));
    restore(boundary);
    require(noRecovery(), "Starting a new scrub left the recovered packets in the atlas");
    pointer(SDL_EVENT_MOUSE_BUTTON_UP, at(boundary));
    waitFor(session, [&] { return session.transferRestore_.valid(); }, present);
    pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, at(6));
    pointer(SDL_EVENT_MOUSE_MOTION, at(7));
    restore(7);
    require(noRecovery(), "The new scrub did not cancel the pending Stock recovery");
    pointer(SDL_EVENT_MOUSE_BUTTON_UP, at(7));
    waitFor(session, [&] { return session.transferRestore_.valid(); }, present);
    const auto generation = session.generation();
    session.suspend();
    session.resume();
    require(session.generation() != generation && !session.transferRestore_.valid() && session.recoveredTransfers().empty(),
        "A generation change retained the older Stock recovery");
    require(session.liveDigest() == live && session.journalDigest() == journal,
        "Stock recovery changed the live state or action journal");
    const auto worker = SummarizeFrameTimes(workerMs);
    const auto idleP50 = idleFrames.empty() ? 0. : SummarizeFrameTimes(idleFrames).p50;
    std::printf("Stock recovery smoke passed: seed 42 s 2, R10 to R09 from s 1. "
        "Frames idle p50 / queue / recovery %.3f / %.3f / %.3f ms, queue present to recovery present %.3f ms. "
        "Worker turnaround p50 / p95 %.3f / %.3f ms, transient restore %zu B, retained charge delta 0 B.\n",
        idleP50, queuedFrame, recoveredFrame, queuedToDraw,
        worker.p50, worker.p95, restoredBytes);
}

void InteractionProbe::shell(Session& session, const SaveSlots& store)
{
    auto& shell = view.shell_;
    const auto live = session.liveSnapshot()->second;
    click("#title-game");
    require(view.dialog_ && shell.screen() == Screen::pause, "Title bypassed confirmation for unsaved progress");
    present("09-return-confirm");
    key(SDLK_ESCAPE);
    require(!view.dialog_ && session.liveSnapshot()->second == live, "Cancel did not preserve the run");
    click("#save-game");
    present("10-save");
    click("[data-op=slot][data-id='1']");
    require(shell.screen() == Screen::game && !shell.hasUnsavedProgress() && !view.noticeError_,
        "Manual save did not return to the game");
    present("11-save-feedback");
    click("#save-game");
    click("[data-op=slot][data-id='1']");
    require(view.dialog_ && shell.overwrite() == Slot::first, "Occupied slot bypassed confirmation");
    present("12-overwrite-confirm");
    click("#dialog-back");
    require(!view.dialog_ && !shell.overwrite() && shell.screen() == Screen::save,
        "Cancel did not return to the save list");
    click("[data-op=slot][data-id='1']");
    click("#dialog-confirm");
    require(shell.screen() == Screen::game, "Overwrite did not save");
    click("#title-game");
    require(shell.screen() == Screen::title, "Saved run did not return to title");
    present("13-title");
    if (shell.diagnosticsAvailable()) {
        click("[data-op=title-setup]", true);
        click("[data-op=copy-diagnostics]", true);
        waitFor(session, [&] {
            shell.update();
            return !shell.copyingDiagnostics();
        }, present);
        require(!shell.messageError() && shell.message() == "Diagnostics ZIP created.",
            "The title screen did not create a diagnostics ZIP");
        present("n05e-diagnostics-created");
    }
    std::ofstream(store.path(Slot::second), std::ios::binary) << "not a save";
    const auto path = store.path(Slot::first).u8string();
    auto incompatible = readAsset(reinterpret_cast<const char*>(path.c_str()));
    const auto stamp = incompatible.find("\"saveVersion\":1");
    require(stamp != std::string::npos, "Missing slot version");
    incompatible[stamp + std::string_view("\"saveVersion\":").size()] = '2';
    std::ofstream(store.path(Slot::third), std::ios::binary) << incompatible;
    click("[data-op=load]");
    present("14-load");
    for (const auto selector : {"[data-op=slot][data-id='2']", "[data-op=slot][data-id='3']"})
        require(control(selector).HasAttribute("disabled"), "Invalid slot can be loaded");
    click("[data-op=slot][data-id='1']");
    waitFor(session, [&] { return view.openingReady(); }, present);
    shell.update();
    require(session.liveSnapshot()->second == live, "Load did not resume the saved frontier");
    click("#title-game");
    click("[data-op=continue]");
    waitFor(session, [&] { return view.openingReady(); }, present);
    shell.update();
    require(session.liveSnapshot()->second == live, "Continue did not resume the latest save");
    click("#title-game");
    click("[data-op=title-setup]", true);
    control("#seed").Focus(true);
    SDL_Event text{};
    text.type = SDL_EVENT_TEXT_INPUT;
    text.text.text = "42";
    view.input(text);
    key(SDLK_RETURN);
    require(shell.screen() == Screen::newGame, "New Game did not open the slot book");
    present(nullptr);
    click("[data-op=slot][data-id='2']");
    require(view.dialog_ && shell.overwrite() == Slot::second, "New Game did not confirm replacement");
    click("#dialog-confirm");
    require(session.opening(), "New Game did not start a fresh run");
    waitFor(session, [&] { return view.openingReady(); }, present);
    shell.update();
    require(shell.seedInput() == "42" && session.actionCount() == 0 && view.selection_.region.empty(),
        "New Game did not use the entered seed or clear the previous run");
    click("#title-game");
    const auto started = store.inspect(Slot::second).metadata;
    require(shell.screen() == Screen::title && started && started->second == 0,
        "Starting the new run did not save to its selected slot");
    std::puts("Connected shell passed: title, seed entry, save and overwrite, load, Continue and autosave confirmation");
}

void shellSmoke(Session& session, View& view, const SmokeFrame& frame, const SaveSlots& store)
{
    InteractionProbe{view, frame}.shell(session, store);
}

void InteractionProbe::shellRecovery(Session& session, const SaveSlots& store)
{
    checkCalendarPassage();
    auto& shell = view.shell_;
    const auto pump = [&](auto done) { waitFor(session, done, present); };
    const auto ready = [&] { pump([&] { return view.openingReady() && !session.busy(); }); };
    const auto blocked = store.path(Slot::autosave);
    require(std::filesystem::create_directories(blocked), "Could not make the autosave failure fixture");
    ready();
    shell.show(Screen::title);
    present("n07f-01-title-no-save");
    require(!view.document_->QuerySelector("[data-op=continue]"), "Continue appears without a readable save");
    click("[data-op=start]", true);
    require(shell.screen() == Screen::newGame && !shell.newGameRegionalStages(),
        "Standard New Game did not open the standard slot book");
    present("n07f-02-new");
    const auto safe = view.bounds("safe-content");
    const auto checkEmptyBook = [&] {
        auto& book = control("#slot-scroll");
        auto& back = control("[data-op=back-slots]");
        const auto backAt = center(back);
        const auto bookArea = view.bounds(book);
        const auto first = center(control("[data-op=slot][data-id='1']"));
        const auto second = center(control("[data-op=slot][data-id='2']"));
        const auto third = center(control("[data-op=slot][data-id='3']"));
        require(first.x < second.x && second.x < third.x &&
            std::abs(first.y - third.y) <= 1.f && SDL_PointInRectFloat(&third, &bookArea) &&
            !control("#slot-scroll-cue").IsClassSet("overflowing"), "Empty slots do not fit in one visible row");
        for (const auto* selector : {"[data-op=slot][data-id='1']", "[data-op=slot][data-id='2']", "[data-op=slot][data-id='3']"}) {
            auto& action = control(selector);
            const auto status = view.bounds(*action.GetParentNode()->GetChild(0)->GetChild(1));
            require(status.h > 0 && status.y + status.h <= view.bounds(action).y,
                "Slot status overlaps its action");
        }
        require(SDL_PointInRectFloat(&backAt, &safe) &&
            back.GetBox().GetSize(Rml::BoxArea::Border).x >= bookArea.w - 1.f,
            "Back does not fill the slot book width inside the safe area");
    };
    checkEmptyBook();
    click("[data-op=back-slots]", true);
    click("[data-op=load]");
    present("n07f-04-load");
    checkEmptyBook();
    key(SDLK_ESCAPE);
    shell.show(Screen::game);
    present(nullptr);
    require(session.choose(session.liveSnapshot()->choices.front()), "Could not commit the founder for the save test");
    ready();
    const auto digest = session.liveDigest();
    const auto journal = session.journalDigest();
    const auto frontier = session.liveSnapshot()->second;
    require(session.actionCount() == 1 && digest == session.replayDigest(frontier), "Committed founder differs from replay");

    selectCapital(session, view.selection_);
    present(nullptr);
    const auto selected = view.selection_.region;
    const auto forecastComplete = [&] {
        const auto coverage = session.coverage();
        return coverage && coverage->completion != timegraph::Completion::running;
    };
    pump([&] { return forecastComplete() && session.chart().through == session.coverage()->publishedThrough; });
    const auto preview = std::min(frontier + 3207, *session.chart().through);
    require(session.scrub(preview), "Could not request a preview to pause");
    pump([&] { return session.previewReady(); });
    const auto viewedDigest = session.displayedDigest();
    click("#game-menu", true);
    present("n04v-01-pause");
    require(shell.screen() == Screen::pause && session.displayedDigest() == viewedDigest &&
        view.selection_.region == selected, "Pause changed the timeline or selection");
    click("[data-op=resume]", true);
    require(shell.screen() == Screen::game && session.requested() == preview && session.displayedDigest() == viewedDigest,
        "Continue did not resume the held preview");

    session.suspend();
    view.releaseTerrain();
    session.resume();
    // Let the worker finish before the first foreground frame drains any summaries.
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    while (!forecastComplete() && std::chrono::steady_clock::now() < deadline)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    require(forecastComplete(), "Resumed forecast worker did not finish");
    view.recoverDisplay("The game resumed after a display interruption.");
    pump([&] { return session.previewReady() && !session.previousPreview(); });
    present("n04v-02-display-recovery");
    require(shell.screen() == Screen::pause && !shell.pauseReason().empty() &&
        session.requested() == preview && session.displayedDigest() == viewedDigest && view.selection_.region == selected,
        "Display recovery did not preserve the viewed state and selection");
    click("[data-op=resume]");
    click("#atlas-totals", true);
    require(view.helpPage_ == View::HelpPage::topic, "Touch did not pin the holdings readout");
    click("#help-pin-scroll [data-op=help-glossary]");
    require(view.helpPage_ == View::HelpPage::glossary, "Pinned help did not open the shared glossary");
    present("n04v-03-glossary");
    click("#help-pin-scroll [data-id='Research']", true);
    require(view.helpPage_ == View::HelpPage::term && control("#help-pin-title").GetInnerRML() == "Research",
        "Glossary term did not open its explanation");
    click("#help-pin-scroll [data-op=help-back]");
    click("#help-pin-scroll [data-op=help-back]");
    key(SDLK_ESCAPE);
    present(nullptr);
    require(view.helpPage_ == View::HelpPage::closed && view.selection_.region == selected,
        "Closing help changed the selected settlement");

    shell.updateAutosave(std::chrono::steady_clock::now() + std::chrono::seconds(21));
    pump([&] { return !shell.saveFailure().empty(); });
    click("#game-menu");
    present("n04v-04-save-recovery");
    require(view.element("last-save").GetInnerRML().find("yet") != std::string::npos &&
        !control("#export-game").HasAttribute("disabled"), "Save failure has no visible recovery controls");
    const auto backup = blocked.parent_path() / "portable.save";
    shell.exportFile(backup.string());
    require(sim::state_digest(readNativeSave(backup).live) == digest, "Portable export did not replay the committed run");
    require(std::filesystem::remove(blocked), "Could not clear the autosave failure fixture");
    present(nullptr);
    click("[data-op=retry-save]", true);
    require(shell.saveFailure().empty() && shell.lastSave() && shell.lastSave()->second == frontier &&
        sim::state_digest(readNativeSave(blocked).live) == digest, "Retry did not recover the committed save");
    click("[data-op=resume]");
    require(view.element("game-menu").GetInnerRML().find("Saved ") != std::string::npos,
        "Live play has no last-successful-save time");

    click("#title-game");
    present("n07f-05-title-with-save");
    {
        // A compatible save can carry a verbose timestamp in its display header.
        // Extend only that string, leaving the replay payload and checksum intact.
        const auto path = blocked.u8string();
        auto save = readAsset(reinterpret_cast<const char*>(path.c_str()));
        const auto timestamp = core::json::stringify(core::json::Value(store.inspect(Slot::autosave).metadata->savedAt));
        const auto at = save.find(timestamp);
        require(at < save.find('\n'), "Could not find the save header timestamp");
        std::string note = "Saved on Monday, 30 November 2026 at 07:25:00 UTC. ";
        for (int i = 0; i < 2; ++i)
            note += "The chronicle was archived at the end of the autumn season. The local time is available in the archive. ";
        save.replace(at, timestamp.size(), core::json::stringify(core::json::Value(note)));
        const auto occupied = store.path(Slot::third);
        std::ofstream(occupied, std::ios::binary) << save;
        require(store.inspect(Slot::third).metadata.has_value(), "Tall occupied slot fixture is unreadable");
        click("[data-op=load]");
        present("n07f-09-load-overflow");
        auto& book = control("#slot-scroll");
        const auto back = center(control("[data-op=back-slots]"));
        require(control("#slot-scroll-cue").IsClassSet("overflowing") && SDL_PointInRectFloat(&back, &safe),
            "Occupied compact book hid its overflow cue or Back");
        key(SDLK_END);
        require(book.GetScrollTop() > 0, "End did not scroll the slot book");
        key(SDLK_HOME);
        const auto point = center(book);
        SDL_Event wheel{};
        wheel.type = SDL_EVENT_MOUSE_WHEEL;
        wheel.wheel.y = -3;
        SDL_RenderCoordinatesToWindow(view.renderer_, point.x, point.y, &wheel.wheel.mouse_x, &wheel.wheel.mouse_y);
        pointer(SDL_EVENT_MOUSE_MOTION, point);
        require(view.input(wheel) && book.GetScrollTop() > 0, "Mouse wheel did not scroll the slot book");
        key(SDLK_HOME);
        finger(SDL_EVENT_FINGER_DOWN, 1, point);
        finger(SDL_EVENT_FINGER_MOTION, 1, {point.x, point.y - 35});
        finger(SDL_EVENT_FINGER_UP, 1, {point.x, point.y - 35});
        require(book.GetScrollTop() > 0 && shell.screen() == Screen::load,
            "Touch drag did not scroll the slot book without selecting a slot");
        key(SDLK_END);
        present("n07f-10-load-scrolled");
        const auto scrolledBack = center(control("[data-op=back-slots]"));
        require(scrolledBack.x == back.x && scrolledBack.y == back.y, "Back moved when the slot book scrolled");
        click("[data-op=back-slots]", true);
        require(std::filesystem::remove(occupied), "Could not clear the tall occupied slot fixture");
    }
    click("[data-op=load]");
    const auto invalid = blocked.parent_path() / "invalid.json";
    std::ofstream(invalid, std::ios::binary) << "{\"timeline\":{},\"meta\":{\"schemaVersion\":32}}";
    shell.importFile(invalid.string());
    pump([&] { return shell.messageError(); });
    require(shell.screen() == Screen::load && !store.inspect(Slot::first).metadata,
        "An unsupported browser save altered a destination slot");
    shell.importFile(backup.string());
    pump([&] { return shell.screen() == Screen::import; });
    present("n04v-05-import-destination");
    click("[data-op=slot][data-id='1']", true);
    require(shell.screen() == Screen::load && sim::state_digest(readNativeSave(store.path(Slot::first)).live) == digest,
        "Imported native backup did not replay from the chosen slot");
    click("[data-op=slot][data-id='1']");
    ready();
    require(session.liveDigest() == digest && session.journalDigest() == journal && shell.lastSave() &&
        session.replayDigest(frontier) == digest, "Loading the imported slot changed the frontier or journal");
    click("#title-game");
    click("[data-op=load]");
    const auto copied = readNativeSave(backup);
    using core::json::Value;
    const auto browser = blocked.parent_path() / "browser-runner.json";
    std::ofstream(browser, std::ios::binary) << core::json::stringify(Value(Value::Object{
        {"meta", Value(Value::Object{{"schemaVersion", Value(33.)}})},
        {"timeline", Value(Value::Object{
            {"baseStateData", sim::browser::export_game_state(sim::export_runtime(copied.base))},
            {"actions", copied.journal.to_json()},
            {"historyEndSec", Value(static_cast<double>(frontier))}, {"cursorSec", Value(0.)}
        })}
    }));
    shell.importFile(browser.string());
    pump([&] { return shell.screen() == Screen::import; });
    click("[data-op=slot][data-id='1']");
    require(view.dialog_ && shell.overwrite() == Slot::first, "Import replaced an occupied slot without confirmation");
    click("#dialog-confirm");
    require(sim::state_digest(readNativeSave(store.path(Slot::first)).live) == digest,
        "Imported browser journal did not replay from its new slot");
    click("[data-op=slot][data-id='1']");
    ready();

    settingsClick("#motion");
    click("#graphics");
    click("#graphics-fog");
    click("#graphics-water", true);
    require(reduced() && !view.graphics_.fog && !view.graphics_.water, "Preference controls did not change");
    present("n04v-06-preferences");
    click("#graphics");
    click("#title-game");

    Launch broken;
    broken.save = blocked.parent_path() / "retry.save";
    broken.nativeSave = true;
    shell.open(broken);
    const auto failureDeadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!shell.openingFailed() && std::chrono::steady_clock::now() < failureDeadline) {
        present(nullptr);
        SDL_Delay(1);
    }
    require(shell.openingFailed(), "Opening read failure did not reach the Retry screen");
    present("n04v-07-opening-recovery");
    std::filesystem::copy_file(backup, broken.save);
    click("#opening-retry", true);
    ready();
    require(session.liveDigest() == digest, "Retry did not reopen the original launch");
    settingsClick("#motion");
    click("#title-game");
    shell.start("42");
    present(nullptr);
    click("#opening-cancel", true);
    pump([&] { return shell.screen() == Screen::title; });
    click("[data-op=start]");
    click("[data-op=slot][data-id='2']", true);
    present("n07f-06-loading");
    require(view.loadingVisible_ && !view.element("play").IsVisible(true),
        "Loading exposed the unfinished game HUD");
    pump([&] { return view.openingTour_ && session.previewReady(); });
    require(session.displayed()->second < *session.chart().through, "Opening skipped the animated reveal");
    present("n04v-08-opening-tour");
    click("#game-menu", true);
    const auto elapsed = view.openingElapsed_;
    SDL_Delay(50);
    present("n07f-07-opening-pause");
    require(shell.screen() == Screen::pause && view.openingTour_ && view.openingElapsed_ == elapsed,
        "Pause advanced the opening reveal");
    click("[data-op=resume]", true);
    view.smokeAnimationTime_ = 10000;
    pump([&] { return view.shownOutcome_ && view.outcomeProjected_ && session.previewReady(); });
    const auto outcome = session.projectedOutcome();
    require(session.liveSnapshot()->second == 0 && !session.actionCount() &&
        session.displayed()->second == *session.chart().through &&
        (!outcome || outcome->second == session.displayed()->second), "Opening tour did not reach the forecast outcome");
    const auto settlements = std::ranges::count_if(session.displayed()->regions, [](const auto& region) {
        return region.detailed && region.holder == Holder::player;
    });
    require(control("#atlas-settlements").GetInnerRML() == std::to_string(settlements),
        "Atlas headline did not use the viewed holdings at the outcome");
    require(view.outcomePassage_ && view.outcomePassage_->pose.second == 0 && !view.outcomePassage_->pose.locked,
        "Foreseen extinction did not start on its first visible frame");
    const auto openingLive = session.liveDigest();
    const auto openingJournal = session.journalDigest();
    view.smokeAnimationTime_ = 11040;
    present("anim-extinction-mid");
    require(view.outcomePassage_->pose.progress == .5 && !view.outcomeGuidance_.endpoint,
        "Extinction did not sweep or drew a Monster endpoint on Population");
    key(SDLK_ESCAPE);
    present(nullptr);
    require(!view.outcomePassage_ && !view.outcomeGuidance_.rim, "Escape left projected guidance or a clock running");

    click("#graph-chaos");
    view.smokeAnimationTime_ = 12000;
    click("#run-outcome");
    std::array<PlotSample, 1> endingPlot;
    require(view.outcomePassage_ && view.outcomePassage_->pose.second == 0 && view.outcomeGuidance_.endpoint &&
        session.readPlot(session.chart().generation, civilizationScope, outcome->second, endingPlot) == 1 &&
        view.outcomeGuidance_.count == static_cast<int>(endingPlot.front().value({Series::monsters})),
        "Reopen did not restart at zero or show the visible terminal Monsters count");
    view.smokeAnimationTime_ = 12500;
    present("anim-guidance-peak");
    const auto brightRim = view.outcomeGuidance_.rim;
    require(std::abs(view.outcomeGuidance_.monster - .75) < 1e-9, "Monster trace pulse did not reach peak");
    view.smokeAnimationTime_ = 12900;
    present("anim-guidance-dim");
    require(view.outcomeGuidance_.rim < brightRim && std::abs(view.outcomeGuidance_.rim - .35) < 1e-9,
        "Plot and Present rims did not reach the low phase together");
    view.smokeAnimationTime_ = 13040;
    present("anim-extinction-chaos-mid");
    view.smokeAnimationTime_ = 14200;
    present("n04v-09-opening-outcome");
    require(view.outcomePassage_->pose.locked && control("#outcome-clock-year").GetInnerRML() == std::to_string(outcome->year),
        "Animated extinction did not lock to the authoritative Year");
    click("#live", true);
    require(!view.shownOutcome_ && !session.previewing() && !view.outcomeGuidance_.rim && !view.outcomeGuidance_.endpoint &&
        session.liveDigest() == openingLive && session.journalDigest() == openingJournal,
        "Present left guidance open or changed Live state or journal");

    // Measure the same graph and outcome screen with and without animation.
    // The frame callback submits and presents the real SDL/RmlUi frame.
    const auto measure = [&](bool reducedMotion, Uint64 started) {
        view.setBenchmarkDisplay(view.graphics_, reducedMotion);
        view.smokeAnimationTime_ = started;
        click("#run-outcome");
        require(view.outcomePassage_ && view.outcomePassage_->pose.locked == reducedMotion,
            "Motion Reduced did not snap the projected clock in its first frame");
        if (reducedMotion)
            require(control("#outcome-clock-year").GetInnerRML() == std::to_string(outcome->year) &&
                view.outcomeGuidance_.rim == 1 && view.outcomeGuidance_.monster == .65 && view.outcomeGuidance_.endpoint,
                "Reduced guidance or final projected readings were missing");
        std::vector<double> ms;
        for (Uint64 frame = 1; frame <= 48; ++frame) {
            view.smokeAnimationTime_ = started + 180 + 24 * frame;
            const auto tick = SDL_GetTicksNS();
            present(nullptr);
            ms.push_back(static_cast<double>(SDL_GetTicksNS() - tick) / 1e6);
        }
        if (reducedMotion) {
            require(view.outcomeGuidance_.rim == 1 && view.outcomeGuidance_.monster == .65,
                "Reduced guidance changed with elapsed time");
            present("anim-guidance-reduced");
        }
        click("#live", true);
        return waffle::SummarizeFrameTimes(std::move(ms));
    };
    const auto motion = measure(false, 15000), still = measure(true, 17000);
    std::printf("Animation frames (48 each, prepare/draw/present): motion %.2f/%.2f ms p50/p95, reduced %.2f/%.2f ms\n",
        motion.p50, motion.p95, still.p50, still.p95);
    view.setBenchmarkDisplay(view.graphics_, false);
    view.smokeAnimationTime_.reset();
    click("#graph-people");
    click("#life-toggle", true);
    require(view.lifeOpen_, "The dock did not open the founder introduction from Present");
    present("n04v-10-founder");
    key(SDLK_ESCAPE);
    require(!view.lifeOpen_, "Escape did not close the founder introduction");
    settingsClick("#motion");
    require(reduced(), "The motion preference was not restored before the restart check");
    std::puts("Shell recovery passed: pause, lifecycle, pinned glossary, autosave retry, portable replay, import and opening");
}

void InteractionProbe::shellPreferences(Session& session)
{
    waitFor(session, [&] { return view.openingReady(); }, present);
    require(reduced() && !view.graphics_.fog && !view.graphics_.water && view.graphics_.shadows &&
        view.graphics_.clouds && view.graphics_.wisps, "Restart did not read the saved device preferences");
    click("#graphics");
    require(control("#graphics-fog").GetInnerRML() == "Fog Off" &&
        control("#graphics-water").GetInnerRML() == "Water animation Off", "Restarted graphics labels disagree with storage");
    present("n04v-11-preferences-restarted");
    std::puts("Shell preferences persisted across processes");
}

void shellRecoverySmoke(Session& session, View& view, const SmokeFrame& frame, const SaveSlots& store)
{
    InteractionProbe{view, frame}.shellRecovery(session, store);
}

void shellPreferencesSmoke(Session& session, View& view, const SmokeFrame& frame)
{
    InteractionProbe{view, frame}.shellPreferences(session);
}

void InteractionProbe::lifeMap(Session& session, const SaveSlots& store, const std::filesystem::path& shop)
{
    const auto idle = [&] { waitFor(session, [&] { return !session.busy() && view.openingReady(); }, present); };
    const auto apply = [&](const char* selector, bool confirm = false) {
        const auto old = session.generation();
        click(selector, true);
        if (confirm) click("#dialog-confirm");
        idle();
        if (session.generation() <= old)
            throw std::runtime_error(std::string("Life Map action did not replace the forecast: ") + selector);
    };
    const auto actionControl = [&](const auto& choice) {
        const auto found = std::ranges::find_if(view.life_.choices, choice);
        if (found == view.life_.choices.end()) {
            auto message = "Life Map choice is missing at " + view.life_.current + " · " + view.life_.decision;
            for (const auto& option : view.life_.choices) message += " | " + option.label + " " + option.reason;
            throw std::runtime_error(message);
        }
        if (found->command.kind == "vassalConfirmLifeNode" && view.dockActionSlot_ == View::DockActionSlot::lowerRight)
            return std::string("#dock-action");
        const auto index = found - view.life_.choices.begin();
        return "[data-op=life-choice][data-id='" + std::to_string(index) + "']";
    };
    const auto actionKind = [&](std::string_view kind) {
        return actionControl([&](const LifeChoice& option) {
            return option.command.kind == kind && option.reason.empty();
        });
    };
    const auto finishResolution = [&] {
        waitFor(session, [&] { return !session.busy() && !session.lifePending(); }, present);
        if (view.lifeOpen_ && view.document_->QuerySelector("[data-op=life-continue]"))
            click("[data-op=life-continue]", true);
    };
    const auto shopControl = [](std::string_view op, std::string_view id) {
        return "[data-op='" + std::string(op) + "'][data-id='" + std::string(id) + "']";
    };
    const auto locateOffer = [&](std::string_view id) {
        const auto selector = shopControl("life-offer", id);
        const auto previous = shopControl("life-shop-page", "previous");
        while (view.shopPage_ > 0 && !view.document_->QuerySelector(selector)) {
            const auto page = view.shopPage_;
            click(previous.c_str());
            require(view.shopPage_ < page, "The previous offer button did not change page");
        }
        const auto next = shopControl("life-shop-page", "next");
        while (!view.document_->QuerySelector(selector)) {
            const auto* forward = view.document_->QuerySelector(next);
            if (!forward || forward->HasAttribute("disabled")) break;
            const auto page = view.shopPage_;
            click(next.c_str());
            require(view.shopPage_ > page, "The next offer button did not change page");
        }
        return selector;
    };
    const auto pickOffer = [&](const ShopItem& offer) { click(locateOffer(offer.id).c_str()); };
    const auto tap = [&](const std::string& selector) {
        auto& button = control(selector.c_str());
        button.ScrollIntoView(Rml::ScrollAlignment::Nearest);
        present(nullptr);
        const auto at = center(button);
        finger(SDL_EVENT_FINGER_DOWN, 1, at);
        finger(SDL_EVENT_FINGER_UP, 1, at);
        present(nullptr);
    };
    const auto drag = [&](const std::string& source, const std::string& target, const char* capture = nullptr) {
        auto& from = control(source.c_str());
        from.ScrollIntoView(Rml::ScrollAlignment::Nearest);
        present(nullptr);
        const auto start = center(from);
        pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, start);
        pointer(SDL_EVENT_MOUSE_MOTION, {start.x + std::max(12.f, 8.f * view.density_), start.y});
        present(nullptr);
        auto& to = control(target.c_str());
        const auto end = center(to);
        pointer(SDL_EVENT_MOUSE_MOTION, end);
        require(to.IsClassSet("drop-hover"), "Mouse drag did not highlight its target");
        if (capture) present(capture);
        const auto at = center(control(target.c_str()));
        pointer(SDL_EVENT_MOUSE_BUTTON_UP, at);
        present(nullptr);
    };
    const auto touchDrag = [&](const std::string& source, const std::string& target,
                               const char* capture = nullptr, bool cancel = false, const char* releaseElsewhere = nullptr) {
        auto& from = control(source.c_str());
        from.ScrollIntoView(Rml::ScrollAlignment::Nearest);
        present(nullptr);
        auto& to = control(target.c_str());
        const auto start = center(from), end = center(to);
        const auto commands = view.shopDraft_.commands();
        const auto selection = view.shopSource_;
        const auto live = session.liveDigest();
        const auto journal = session.journalDigest();
        const auto draftUnchanged = [&] {
            return std::ranges::equal(view.shopDraft_.commands(), commands, [](const auto& a, const auto& b) {
                return a.kind == b.kind && core::json::canonical_json(core::json::Value(a.payload)) ==
                    core::json::canonical_json(core::json::Value(b.payload));
            }) && view.shopSource_ == selection;
        };
        const auto ghostAt = [&](SDL_FPoint point) {
            auto& ghost = control("#shop-drag-ghost");
            const auto origin = ghost.GetAbsoluteOffset(Rml::BoxArea::Border);
            auto topLeft = Rml::Vector2f{point.x - 30.f * view.density_, point.y - 40.f * view.density_};
            return ghost.GetNumChildren() > 1 && ghost.Project(topLeft) && (topLeft - origin).Magnitude() < 2.f;
        };
        finger(SDL_EVENT_FINGER_DOWN, 1, start);
        require(view.shopPressed_.has_value(), ("Touch did not arm the Shop face: " + source).c_str());
        const bool towardLeft = view.shopPressed_->rail ? std::string_view(view.shopPressed_->rail) == "shop-recovery" :
            end.x < start.x;
        const float direction = towardLeft ? -1.f : 1.f;
        const SDL_FPoint pickup{start.x + direction * 8.f * view.density_, start.y};
        finger(SDL_EVENT_FINGER_MOTION, 1, pickup);
        present(nullptr);
        require(view.shopDragStarted_ && ghostAt(pickup), "Touch did not pick up the Shop face at its ghost offset");
        require(view.document_->QuerySelector(".shop-lifted"), "Pickup left a duplicate piece in its original place");
        finger(SDL_EVENT_FINGER_MOTION, 1, {(start.x + end.x) / 2.f, (start.y + end.y) / 2.f});
        finger(SDL_EVENT_FINGER_MOTION, 1, end);
        present(capture);
        require(view.shopDragStarted_ && ghostAt(end) && draftUnchanged() &&
            session.liveDigest() == live && session.journalDigest() == journal,
            "Touch drag did not follow the finger or modified state before release");
        require(view.document_->QuerySelector(target) == &to, "Shop rebuilt a drop target during a held drag");
        if (target != "#shop-heading" && target != "#shop-market") {
            require(view.shopDropPreview_ && control("#shop-candidate-layer").HasChildNodes(),
                ("Touch drag omitted its candidate or red rejection: " + target).c_str());
        }
        auto& candidate = control("#shop-candidate-layer");
        if (capture && std::string_view(capture) == "drag-practice-replacement")
            require(candidate.QuerySelector(".shop-projected-pile") && candidate.QuerySelector(".shop-drop-guide"),
                "Practice preview did not show the displaced card and slot guide");
        if (capture && std::string_view(capture) == "drag-rejected")
            require(candidate.QuerySelector(".shop-drop-guide.rejected"), "In-band rejection did not outline the strip");
        if (capture && std::string_view(capture) == "drag-structure-preview")
            require(candidate.QuerySelector(".shop-projected-footprint.staged"), "The candidate footprint is missing");
        const bool valid = view.shopDropPreview_ && view.shopDropPreview_->reason.empty();
        if (valid && view.document_->QuerySelector(".shop-projected-card.staged .piece-face"))
            require(control("#shop-drag-ghost").IsClassSet("shop-snapped"), "Drag preview duplicated the lifted piece");
        const auto release = releaseElsewhere ? center(control(releaseElsewhere)) : end;
        finger(cancel ? SDL_EVENT_FINGER_CANCELED : SDL_EVENT_FINGER_UP, 1, release);
        present(nullptr);
        require(!view.shopPressed_ && !view.shopDragStarted_ && !view.inspectedCard_ &&
            !view.document_->QuerySelector(".shop-lifted") && !control("#shop-layer").IsClassSet("shop-lifting") &&
            !control("#shop-drag-ghost").IsClassSet("shop-snapped") &&
            !control("#shop-drag-ghost").HasChildNodes() && !control("#shop-candidate-layer").HasChildNodes() &&
            session.liveDigest() == live && session.journalDigest() == journal, "Shop drag release or cancel leaked input or Live state");
        require(cancel || releaseElsewhere || !valid ? draftUnchanged() :
            view.shopDraft_.commands().size() == commands.size() + 1,
            "Shop drag did not stage exactly the expected edit count");
    };
    idle();
    present("01-atlas");
    require(control("#dock-atlas").IsClassSet("on") && control("#dock-vassal").HasAttribute("disabled"),
        "Atlas dock did not reflect the opening view");
    click("#dock-settlement", true);
    require(view.settlementScreen_ && view.selection_.region == session.displayed()->capital &&
        control("#dock-settlement").IsClassSet("on"),
        "Settlement shortcut did not open the capital");
    click("#dock-atlas");
    selectCapital(session, view.selection_);
    present(nullptr);
    const auto atlas = view.bounds("map");
    for (const auto& shape : session.shapes()) {
        const auto point = view.map_.project(shape.label, atlas);
        const auto target = view.hit(point);
        if (!SDL_PointInRectFloat(&point, &atlas) || !target || *target == view.selection_.region) continue;
        pointer(SDL_EVENT_MOUSE_MOTION, point);
        break;
    }
    present("01a-selected-and-hovered");
    require(!view.hoveredRegion_.empty() && view.hoveredRegion_ != view.selection_.region,
        "Label smoke did not find a separate hovered region");
    std::vector<SDL_FRect> visibleLabels;
    auto& markers = control("#markers");
    for (int i = 0; i < markers.GetNumChildren(); ++i) {
        const auto& region = session.displayed()->regions.at(static_cast<std::size_t>(i));
        auto& label = *markers.GetChild(i);
        if (region.id == view.selection_.region || region.id == view.hoveredRegion_)
            require(!label.IsClassSet("occluded"), "Selected or hovered regional name was hidden");
        if (label.IsClassSet("occluded")) continue;
        const auto at = label.GetAbsoluteOffset(Rml::BoxArea::Border);
        const auto size = label.GetBox().GetSize(Rml::BoxArea::Border);
        const SDL_FRect box{at.x, at.y, size.x, size.y};
        require(std::ranges::none_of(visibleLabels, [&](const auto& other) {
            return SDL_HasRectIntersectionFloat(&box, &other);
        }), "Visible regional labels overlap");
        visibleLabels.push_back(box);
    }
    view.setDockAction(View::DockActionSlot::lowerLeft, "Choose Vassal", View::DockActionIcon::person, "life-toggle", false);
    present(nullptr);
    auto& leftAction = control("#dock-action");
    require(leftAction.IsClassSet("dock-left") && leftAction.HasAttribute("disabled") &&
        view.document_->IsClassSet("has-left-dock-action"), "The shared left dock action did not cover the navigation pads");
    view.setDockAction(View::DockActionSlot::lowerLeft, "Choose Vassal", View::DockActionIcon::person, "life-toggle", true);
    present(nullptr);
    click("#dock-action", true);
    view.clearDockAction();
    present(nullptr);
    require(view.life_.candidates.size() >= 2, "Opening candidates not displayed");
    present("02-vassal-candidates");
    if (!view.life_.choosingFounder) {
        apply("[data-op=life-reroll]");
        require(view.life_.rerolls == 1, "Reroll count did not update");
    }
    click("[data-op=life-candidate][data-id='0']");
    apply(view.life_.choosingFounder ? "[data-op=life-appoint]" : "#dock-action[data-op=life-appoint]", view.life_.choosingFounder);
    require(!view.life_.actor.empty(), "Vassal appointment did not show its graph");
    const auto vassalRegion = session.displayed()->vassalRegion;
    click("#dock-vassal");
    require(!view.lifeOpen_ && !vassalRegion.empty() && view.selection_.region == vassalRegion,
        "Locate shortcut did not show the viewed Vassal");
    click("#life-toggle");
    const auto firstNode = std::ranges::find(view.life_.nodes, NodeStatus::available, &LifeNode::status);
    require(firstNode != view.life_.nodes.end(), "Opening route has no available node");
    click(("[data-op=life-node][data-id='" + firstNode->id + "']").c_str());
    present("03-life-route");
    apply("#dock-action[data-op=life-enter-armed]", true);
    present("04-specialty");
    require(view.document_->QuerySelector(".shop-specialty-preview .piece-face.practice") &&
        view.document_->QuerySelector(".shop-specialty-preview .piece-face.structure"),
        "Specialty preview omitted the installed board");
    const auto beforeSpecialty = session.actionCount();
    const auto beforeShopDigest = session.displayedDigest();
    click(actionKind("vassalSelectLifeOption").c_str());
    require(view.life_.shop && session.actionCount() == beforeSpecialty && session.displayedDigest() == beforeShopDigest,
        "Specialty changed Live before checkout");
    const auto practice = std::ranges::find_if(view.life_.shop->offers, [](const ShopItem& item) {
        return item.kind == "practice" && item.mode == "learn" && item.reason.empty();
    });
    require(practice != view.life_.shop->offers.end(), "Seed 42 Shop has no Practice offer");
    const auto offerId = practice->id;
    const auto practiceId = practice->piece;
    const auto firstPractice = view.life_.shop->practices.front().id;
    const auto face = "[data-drag-id='" + offerId + "']";
    const auto firstSlot = shopControl("life-slot", "0");
    const auto secondSlot = shopControl("life-slot", "1");
    locateOffer(offerId);
    auto& practiceFace = control(face.c_str());
    practiceFace.ScrollIntoView(Rml::ScrollAlignment::Nearest);
    present(nullptr);
    const auto tapStart = center(practiceFace);
    const SDL_FPoint near{tapStart.x + 3.f * view.density_, tapStart.y};
    finger(SDL_EVENT_FINGER_DOWN, 1, tapStart);
    finger(SDL_EVENT_FINGER_MOTION, 1, near);
    finger(SDL_EVENT_FINGER_UP, 1, near);
    present(nullptr);
    require(view.glanceOpen_ && !view.inspectedCard_ && !view.shopPressed_, "A sub-threshold touch did not show the Shop quick read");
    click("#card-expand");
    require(view.inspectedCard_.has_value(), "Full details did not inspect the Shop offer");
    click("#card-close");
    auto& holdFace = control(face.c_str());
    const auto hold = center(holdFace);
    finger(SDL_EVENT_FINGER_DOWN, 1, hold);
    SDL_Delay(460);
    present(nullptr);
    require(view.longPress_ && !view.currentHelp_.empty() && !view.shopDragStarted_, "Stationary Shop hold lost help");
    finger(SDL_EVENT_FINGER_UP, 1, hold);
    present(nullptr);
    require(!view.inspectedCard_, "Releasing a Shop hold also inspected its offer");
    touchDrag(face, firstSlot, "drag-practice-replacement", true);
    touchDrag(face, firstSlot, nullptr, false, "#shop-heading");
    for (const auto& slot : {firstSlot, secondSlot}) {
        const auto index = slot == firstSlot ? 0u : 1u;
        const auto replaced = view.life_.shop->practices[index].id;
        require(!replaced.empty(), "Practice replacement exhibit needs two occupied slots");
        touchDrag(face, slot);
        require(view.life_.shop->practices[index].art == practiceId &&
            std::ranges::find(view.life_.shop->discarded, replaced, &ShopPiece::id) != view.life_.shop->discarded.end(),
            "Touch replaced the wrong Practice");
        if (index == 0) {
            touchDrag(slot, "#shop-recovery");
            const auto removed = std::ranges::find(view.life_.shop->discarded, "practice:" + practiceId, &ShopPiece::id);
            require(removed != view.life_.shop->discarded.end() && !removed->receipt.empty(),
                "Discarding a staged Practice returned its purchase");
            touchDrag(shopControl("life-recover", removed->id), slot);
        }
        touchDrag(slot, "#shop-market");
        require(view.life_.shop->staged.empty() && view.life_.shop->practices[index].id == replaced,
            "The Shop-side Practice return left a receipt or lost the replaced card");
    }
    control(locateOffer(offerId).c_str()).Focus(true);
    key(SDLK_RETURN);
    present(nullptr);
    require(view.context_.GetFocusElement() == &control("[data-op=life-slot][data-id='0']"),
        "Keyboard selection did not focus a legal destination");
    key(SDLK_RETURN);
    present("04a-practice-replacement");
    require(view.life_.shop->practices.front().art == practiceId &&
        std::ranges::find(view.life_.shop->discarded, firstPractice, &ShopPiece::id) != view.life_.shop->discarded.end(),
        "Practice replacement did not show both cards");
    click("#shop-decision [data-op=life-route]", true);
    require(view.lifeOpen_ && !view.shopOpen_ && view.life_.shop->staged.size() == 1,
        "Minimizing the Shop lost its draft or the Life Map");
    click("#dock-action[data-op=life-open-decision]", true);
    require(view.shopOpen_ && view.life_.shop->practices.front().art == practiceId && session.actionCount() == beforeSpecialty,
        "Returning to the Shop lost the staged Practice or wrote to the journal");
    const auto receipt = view.life_.shop->staged.front().id;
    click(shopControl("life-receipt", receipt).c_str());
    tap(shopControl("life-slot", "1"));
    require(view.life_.shop->practices[1].art == practiceId, "The staged Practice did not reorder");
    click("[data-op=life-revert]");
    require(view.life_.shop->practices.front().art == practiceId, "Undo did not restore the staged order");
    present("04c-staged-undo");
    const auto oldPractice = view.life_.shop->practices[1].id;
    touchDrag(shopControl("life-slot", "1"), shopControl("life-slot", "4"), "drag-rejected");
    drag(shopControl("life-slot", "1"), shopControl("life-slot", "4"));
    require(view.life_.shop->practices[1].id == oldPractice && view.shopError_ == actionReason("invalidPurchaseOrder"),
        "An invalid drop changed the board or hid its reason");
    drag(shopControl("life-slot", "1"), shopControl("life-slot", "2"), "04b-practice-drag");
    require(view.life_.shop->practices[2].id == oldPractice, "Installed Practice did not reorder");
    touchDrag(shopControl("life-slot", "2"), "#shop-recovery");
    require(std::ranges::find(view.life_.shop->discarded, oldPractice, &ShopPiece::id) != view.life_.shop->discarded.end(),
        "Discard did not preserve the Practice for recovery");
    touchDrag(shopControl("life-recover", oldPractice), shopControl("life-slot", "2"));
    require(view.life_.shop->practices[2].id == oldPractice, "Discarded Practice did not recover");
    click(shopControl("life-slot", "2").c_str());
    tap("#card-move");
    tap("[data-op=life-scrap]");
    tap(shopControl("life-recover", oldPractice));
    tap(shopControl("life-slot", "2"));
    require(view.life_.shop->practices[2].id == oldPractice, "Tap discard and recovery changed");
    auto& dockAction = control("#dock-action");
    require(dockAction.IsClassSet("dock-right") && view.document_->IsClassSet("has-right-dock-action"),
        "Shop checkout did not replace the right dock transport");
    dockAction.Focus(true);
    key(SDLK_TAB);
    key(SDLK_TAB, SDL_KMOD_SHIFT);
    require(view.context_.GetFocusElement() == &dockAction, "Shop keyboard traversal skipped the dock action");
    require(view.life_.shop->practices.front().art == practiceId && session.actionCount() == beforeSpecialty &&
        session.displayedDigest() == beforeShopDigest, "Shop keyboard traversal changed Live or discarded the draft");
    click("[data-op=life-cancel-draft]");
    require(view.life_.shopSpecialty && session.actionCount() == beforeSpecialty &&
        session.displayedDigest() == beforeShopDigest, "Clear draft changed Live");
    click(actionKind("vassalSelectLifeOption").c_str());
    const auto practiceAgain = std::ranges::find(view.life_.shop->offers, practiceId, &ShopItem::piece);
    require(practiceAgain != view.life_.shop->offers.end(), "Clear draft consumed specialty RNG from Live");
    pickOffer(*practiceAgain);
    click("[data-op=life-slot][data-id='0']", true);
    const auto paidPrice = view.life_.shop->checkoutPrice.prestige;
    apply(actionKind("vassalConfirmLifeNode").c_str());
    require(!view.dialog_ && session.actionCount() == beforeSpecialty + 3 &&
        session.displayedDigest() == session.replayDigest(session.displayed()->second),
        "Practice checkout did not journal specialty, purchase and confirmation atomically");
    if (paidPrice > 0) {
        require(view.committedFeedback_.starts_with("Shop checkout") &&
            view.committedFeedback_.find(markup::number(paidPrice) + " paid") != std::string::npos,
            "Committed Shop checkout omitted its Prestige price");
        waitFor(session, [&] { return view.lifeModal_ == "recap"; }, present);
        present("n04w-13-prestige-price");
    }
    finishResolution();
    require(!view.life_.events.empty(), "Resolved node did not emit life events");
    present("06-outcome");
    const auto crossroads = std::ranges::find_if(view.life_.nodes, [](const LifeNode& node) {
        return node.status == NodeStatus::available && node.label == "Crossroads";
    });
    require(crossroads != view.life_.nodes.end(), "Seed 42 has no reachable Crossroads");
    click(("[data-op=life-node][data-id='" + crossroads->id + "']").c_str());
    apply("#dock-action[data-op=life-enter-armed]", true);
    present("06a-crossroads");
    const auto optionCount = session.actionCount();
    if (!view.lifeTargets_.empty()) {
        control("#map").Focus(true);
        key(SDLK_RETURN);
        present(nullptr);
    }
    if (std::ranges::none_of(view.life_.choices, &LifeChoice::selected))
        click(actionKind("vassalSelectLifeOption").c_str(), true);
    require(session.actionCount() == optionCount, "Staging a life option entered the journal early");
    const auto optionGeneration = session.generation();
    click(actionKind("vassalConfirmLifeNode").c_str());
    require(!view.dialog_, "Node choice asked for a second confirmation");
    idle();
    require(session.generation() > optionGeneration, "Crossroads did not commit");
    finishResolution();


    // Use the pinned parity exhibit for a structure with actual Currency and
    // a second offer whose payment cannot be met.
    view.shell_.open(Launch{.save = shop / "shop.json", .horizon = 512});
    idle();
    click("#life-toggle");
    require(view.life_.shop.has_value(), "Currency exhibit did not open its shop");
    present("07-shop");
    checkShopTickets();
    const auto offer = std::ranges::find_if(view.life_.shop->offers, [](const ShopItem& item) { return !item.spans.empty(); });
    require(offer != view.life_.shop->offers.end(), "No affordable structure placement is available");
    const auto placed = *offer;
    pickOffer(placed);
    const auto span = placed.spans.front();
    const auto destination = "[data-op=life-origin][data-id='" + std::to_string(span.origin) + "']";
    require(control(destination.c_str()).IsClassSet("valid-target"), "Construction destination is not marked");
    present("08-placement");
    const auto stagedGeneration = session.generation();
    const auto stagedDigest = session.displayedDigest();
    click(destination.c_str(), true);
    require(session.generation() == stagedGeneration && session.displayedDigest() == stagedDigest &&
        view.life_.shop->staged.size() == 1 &&
        view.life_.shop->staged.front().cost.find("Currency") != std::string::npos &&
        view.life_.shop->cells.at(span.origin) != "",
        "Staged purchase did not show its cost and placement");
    present("10-staged-purchase");

    const auto blocked = std::ranges::find_if(view.life_.shop->offers, [](const ShopItem& item) {
        return item.reason.find("insufficient available Currency") != std::string::npos;
    });
    require(blocked != view.life_.shop->offers.end(), "Missing Currency rejection on the offer");
    const auto rejected = *blocked;
    pickOffer(rejected);
    const auto liveBeforeRejection = session.displayedDigest();
    const auto beforeCount = session.actionCount();
    const auto beforeGeneration = session.generation();
    require(view.selectedOffer() && view.selectedOffer()->reason == rejected.reason &&
        !session.busy(), "Blocked offer did not explain its payment");
    present("11-insufficient-currency");
    view.stageShop(rejected.command);
    require(view.shopError_ == rejected.reason && view.life_.shop->staged.size() == 1,
        "Rejected edit changed the detached draft");
    auto invalidCheckout = view.life_.choices.front().command;
    invalidCheckout.payload.front().value = core::json::Value("stale-node");
    view.submitShop(invalidCheckout);
    for (int attempts = 0; session.busy() && attempts < 400; ++attempts) {
        session.update();
        present(nullptr);
        SDL_Delay(1);
    }
    require(session.error().ends_with("nodeUnavailable") && session.actionCount() == beforeCount &&
        session.generation() == beforeGeneration && session.displayedDigest() == liveBeforeRejection &&
        view.life_.shop->staged.size() == 1 && view.shopError_ == actionReason("nodeUnavailable"),
        "Rejected checkout changed the run or lost its draft and reason");

    const auto unlock = std::ranges::find_if(view.life_.shop->offers, [](const ShopItem& item) {
        return item.id.starts_with("practice-slot:");
    });
    require(unlock != view.life_.shop->offers.end(), "Missing Practice slot offer");
    pickOffer(*unlock);
    click("[data-op=life-purchase]");
    present("11a-slot-unlock");
    const auto route = std::ranges::find(view.life_.shop->offers, "legacy-route-add", &ShopItem::id);
    require(route != view.life_.shop->offers.end(), "Missing route offer");
    pickOffer(*route);
    click("[data-op=life-purchase]");
    present("11b-connection");
    const auto roads = session.displayed()->roads.size();
    present("09-purchase-checkout");
    click(actionKind("vassalConfirmLifeNode").c_str());
    require(!view.dialog_, "Paid checkout asked for a second confirmation");
    idle();
    require(session.actionCount() == beforeCount + 4 && session.generation() > beforeGeneration,
        "Checkout did not append one complete batch");
    require(session.displayed()->roads.size() == roads + 1, "Checkout did not build the staged connection");
    const auto activeRegion = std::ranges::find(session.displayed()->regions,
        session.displayed()->vassalRegion, &Region::id);
    require(activeRegion != session.displayed()->regions.end() && !activeRegion->cards[3].locked,
        "Checkout did not unlock the staged Practice slot");
    waitFor(session, [&] { return !session.busy() && !session.lifePending(); }, present);
    const auto* recap = session.lifeResolution();
    require(recap && recap->ready, "Checkout did not show resolution");
    const auto start = recap->start, end = recap->after.second;
    const auto target = start + (end - start) / 2;
    waitFor(session, [&] { return session.chart().through.value_or(0) >= end; }, present);
    scrub(target, SDL_EVENT_FINGER_DOWN);
    scrub(target, SDL_EVENT_FINGER_UP);
    waitFor(session, [&] { return session.previewReady(); }, present);
    require(session.displayed()->second == target && session.displayedDigest() == session.replayDigest(target),
        "Displayed Life Map preview differs from rebuildStateAtSecond");
    require(!session.submit(rejected.command) && view.lifeReadOnly_, "Timegraph Preview accepted a purchase");
    present("12-read-only-preview");
    click("#live");
    if (session.previewing() || session.displayed()->second != end)
        throw std::runtime_error("Back to Live restored " + std::to_string(session.displayed()->second) +
            " instead of " + std::to_string(end) + (session.previewing() ? " (preview)" : " (live)"));
    finishResolution();
    const auto digest = session.displayedDigest(), second = session.displayed()->second;
    require(digest == session.replayDigest(second), "Paid checkout differs from authoritative replay");
    click("#save-game");
    click("[data-op=slot][data-id='1']");
    if (view.dialog_) click("#dialog-confirm");
    require(store.inspect(Slot::first).metadata.has_value(), "Life Map save slot is missing");
    present("13-saved");
    view.shell_.show(Screen::load);
    present(nullptr);
    click("[data-op=slot][data-id='1']");
    idle();
    require(session.displayed()->second == second && session.displayedDigest() == digest,
        "Loaded Life Map state differs from the saved frontier");
    click("#life-toggle");
    present("14-loaded");

    const auto openShop = [&](const std::string& id) {
        view.shell_.open(Launch{.save = shop / (id + ".json"), .horizon = 128});
        idle();
        click("#life-toggle");
        require(view.life_.shop || view.life_.shopSpecialty, "The browser reference Shop is not reachable");
    };
    const auto readFixture = [&](const std::string& id) {
        std::ifstream input(shop / (id + ".json"), std::ios::binary);
        return core::json::parse(std::string(std::istreambuf_iterator<char>(input), {}));
    };
    const auto exactCheckout = [&](const std::string& id) {
        apply(actionKind("vassalConfirmLifeNode").c_str());
        const auto frontier = session.displayed()->second;
        require(session.displayedDigest() == session.replayDigest(frontier),
            "Reference Shop checkout diverged from authoritative replay");
        require(core::json::canonical_json(session.journalForTest()) ==
            core::json::canonical_json(readFixture(id + "-journal")), "Shop action payloads differ from the browser journal");
        const auto expected = readBrowserSave(readFixture(id + "-checked-out"));
        require(session.replayDigest(static_cast<Second>(expected.live.hot.tSec)) == sim::state_digest(expected.live),
            "Shop checkout state differs from the browser reference");
        finishResolution();
    };
    const auto pick = [&](std::string_view id) {
        click(locateOffer(id).c_str());
    };
    const auto slot = [&](std::size_t index) { return shopControl("life-slot", std::to_string(index)); };
    const auto space = [&](std::size_t index) { return shopControl("life-origin", std::to_string(index)); };
    const auto building = [&](std::string_view id) {
        const auto found = std::ranges::find(view.life_.shop->structures, id, &ShopPiece::id);
        require(found != view.life_.shop->structures.end(), "Expected Structure is missing from the tableau");
        return *found;
    };

    openShop("shop-drag");
    const std::string repeat = "life-d02-r01:r0:structure:0";
    const auto plan = "[data-drag-id='" + repeat + "']";
    const auto currentOffer = [&] { return *std::ranges::find(view.life_.shop->offers, repeat, &ShopItem::id); };
    const auto firstSpan = currentOffer().spans.front();
    require(firstSpan.width == 2, "Touch construction exhibit did not offer a multi-cell footprint");
    touchDrag(plan, space(firstSpan.origin), "drag-structure-preview");
    const auto firstCommission = *std::ranges::find(view.life_.shop->structures, repeat, &ShopPiece::receipt);
    require(firstCommission.width == 2 && firstCommission.origin == firstSpan.origin,
        "Touch did not stage the full footprint at the hovered origin");
    const auto otherSpans = currentOffer().spans;
    require(!otherSpans.empty(), "The repeat commission has no second legal span");
    const auto secondOrigin = otherSpans.back().origin;
    touchDrag(space(firstCommission.origin), space(secondOrigin));
    require(building(firstCommission.id).origin == secondOrigin, "A multi-cell commission did not move on touch");
    touchDrag(plan, space(firstCommission.origin));
    require(view.life_.shop->staged.size() == 2, "Repeat commission did not stage separately");
    const auto secondCommission = *std::ranges::find_if(view.life_.shop->structures, [&](const ShopPiece& piece) {
        return piece.origin == firstCommission.origin;
    });
    require(secondCommission.receipt != firstCommission.receipt && !secondCommission.receipt.empty(),
        "Repeat placements did not retain distinct receipts");
    const auto otherTicket = "[data-shop-ticket='life-d02-r01:r0:structure:1'] .shop-cost";
    touchDrag(space(secondCommission.origin), otherTicket, "drag-ticket-return");
    require(view.life_.shop->staged.size() == 1 && view.life_.shop->staged.front().id == firstCommission.receipt &&
        building(firstCommission.id).origin == secondOrigin, "Ticket drop undid the wrong commission");
    auto& rail = control("#shop-market");
    auto& railFace = control(plan.c_str());
    rail.SetScrollTop(0);
    present(nullptr);
    const auto swiped = center(railFace);
    const auto scrolled = SDL_FPoint{swiped.x + 3.f * view.density_, swiped.y - 35.f * view.density_};
    const auto beforeSwipe = view.shopDraft_.commands().size();
    const auto swipeLive = session.liveDigest();
    const auto swipeJournal = session.journalDigest();
    require(rail.GetScrollHeight() > rail.GetClientHeight() + 1.f, "Market swipe fixture has no scroll range");
    finger(SDL_EVENT_FINGER_DOWN, 1, swiped);
    finger(SDL_EVENT_FINGER_MOTION, 1, scrolled);
    finger(SDL_EVENT_FINGER_MOTION, 1, {scrolled.x + 32.f * view.density_, scrolled.y});
    require(rail.GetScrollTop() > 0 && view.drag_ == View::Drag::lifeOffers && !view.shopDragStarted_,
        "A dominant vertical first movement did not lock to Market scroll");
    finger(SDL_EVENT_FINGER_UP, 1, scrolled);
    present(nullptr);
    require(!view.inspectedCard_ && view.shopDraft_.commands().size() == beforeSwipe &&
        session.liveDigest() == swipeLive && session.journalDigest() == swipeJournal,
        "Market swipe released as a tap or staged an action");
    const std::string remove = "life-d02-r01:r0:practice:2";
    const auto bystander = view.life_.shop->practices[1].id;
    require(!bystander.empty() && view.life_.shop->practices.front().art == "fm_fallowFields", "Missing named removal exhibit");
    locateOffer(remove);
    touchDrag("[data-drag-id='" + remove + "']", slot(1));
    require(std::ranges::find(view.life_.shop->practices, bystander, &ShopPiece::id) != view.life_.shop->practices.end() &&
        std::ranges::find(view.life_.shop->practices, "fm_fallowFields", &ShopPiece::art) == view.life_.shop->practices.end(),
        "A Remove Practice drop did not remove the named card");

    const std::string practices = "seed-42-shops";
    openShop(practices);
    const auto random = actionControl([](const LifeChoice& choice) {
        return choice.command.kind == "vassalSelectLifeOption" && choice.command.payload.front().value.as_string() == "random";
    });
    tap(random);
    const std::string practiceOffer = "life-milestone-milestone-1:r0:practice:0";
    pick(practiceOffer);
    click(shopControl("life-insert-mode", "insert").c_str());
    drag("[data-drag-op='life-offer'][data-drag-id='" + practiceOffer + "']", slot(0));
    require(control(shopControl("life-undo-purchase", practiceOffer).c_str()).GetParentNode()->IsClassSet("shop-ticket-actions"),
        "The staged Practice has no inline undo under its offer");
    view.element("shop-market").SetScrollTop(0);
    present("04d-reference-staged");
    exactCheckout(practices);

    const std::string structures = "action-structure-shop";
    openShop(structures);
    const auto shopDigest = session.liveDigest();
    const auto shopJournal = session.journalDigest();
    pick("life-d02-r01:r0:structure:0");
    click(shopControl("cards-shop", "life-d02-r01:r0:structure:0").c_str());
    click("#card-expand");
    present("15b-shop-card-inspector");
    require(view.inspectedCard_ && view.inspectedCard_->kind == "structure", "Shop did not open the shared inspector");
    click("#card-close");
    const auto supportOrigin = building("structure:R12:support").origin;
    auto& supportSpace = control(space(supportOrigin).c_str());
    supportSpace.ScrollIntoView(Rml::ScrollAlignment::Nearest);
    present(nullptr);
    pointer(SDL_EVENT_MOUSE_MOTION, center(supportSpace));
    control("#shop-support").ScrollIntoView(Rml::ScrollAlignment::Start);
    present("15c-hover-consequences");
    require(control("#shop-support").GetInnerRML().find("Fallow Fields") != std::string::npos &&
        control("#shop-support").QuerySelector(".support-value.changed"), "Hovering a replacement hid its capacity cost");
    require(session.liveDigest() == shopDigest && session.journalDigest() == shopJournal,
        "Inspecting or hovering Shop construction changed the authoritative state");
    tap("[data-op=life-purchase]");
    const auto reserved = std::ranges::find_if(view.life_.shop->structures, [](const ShopPiece& piece) {
        return !piece.receipt.empty();
    });
    require(reserved != view.life_.shop->structures.end(), "Staged Structure is missing");
    view.element("shop-market").SetScrollTop(0);
    present("15d-public-works-dock");
    const auto reservation = *reserved;
    drag(space(reservation.origin), space(5), "16-structure-drag");
    require(building(reservation.id).origin == 5, "Reserved Structure did not move");
    tap("[data-op=life-revert]");
    require(building(reservation.id).origin == reservation.origin, "Undo did not restore reservation");
    tap(space(reservation.origin));
    require(view.glanceOpen_, "Reserved construction did not open its quick read");
    present("16a-structure-glance");
    tap("#card-move");
    tap(space(5));
    require(building(reservation.id).origin == 5, "Move did not place the reserved Structure");
    const auto oldHousing = building("structure:R12:housing:2");
    drag(space(oldHousing.origin), space(3));
    const auto support = building("structure:R12:support");
    click(space(support.origin).c_str());
    tap("#card-move");
    tap("[data-op=life-scrap]");
    require(std::ranges::find(view.life_.shop->demolished, support.id, &ShopPiece::id) != view.life_.shop->demolished.end(),
        "Demolition is missing from the board preview");
    require(control("#shop-support").QuerySelector(".support-value.changed") &&
        session.liveDigest() == shopDigest && session.journalDigest() == shopJournal,
        "Staging demolition failed to preview its contribution without mutating Live");
    tap(shopControl("life-recover", support.id));
    tap(space(support.origin));
    require(building(support.id).origin == support.origin, "Demolished Structure did not recover");
    tap("[data-op=life-revert]");
    present("17-demolition");
    exactCheckout(structures);

    const std::string unlocks = "action-shop-unlocks";
    openShop(unlocks);
    pick("practice-slot:4");
    tap("[data-op=life-purchase]");
    pick("practice-slot:5");
    tap("[data-op=life-purchase]");
    tap(shopControl("life-undo-purchase", "practice-slot:4"));
    require(view.shopError_ == actionReason("practiceUnlockInUse") && view.life_.shop->capacity == 5,
        "A rejected slot undo changed the draft");
    tap(shopControl("life-undo-purchase", "practice-slot:5"));
    require(view.life_.shop->capacity == 4, "Undo did not relock the Practice slot");
    pick("practice-slot:5");
    tap("[data-op=life-purchase]");
    exactCheckout(unlocks);

    const std::string currency = "action-shop-currency";
    openShop(currency);
    pick("life-d03-r03:r0:structure:1");
    require(view.selectedOffer() && view.selectedOffer()->reason == actionReason("insufficientCurrency"),
        "Blocked Structure did not disclose its Currency cost");
    pick("life-d03-r03:r0:structure:0");
    tap("[data-op=life-purchase]");
    exactCheckout(currency);

    view.shell_.open(Launch{.save = shop / "retirement.json", .horizon = 128});
    idle();
    click("#life-toggle");
    require(view.life_.succession.find("retired") != std::string::npos && !view.life_.candidates.empty(),
        "Retirement did not display the successor candidates and end of tenure");
    present("15-succession");
    std::printf("Life Map smoke passed: detached draft, cancel and rejection, mouse, keyboard and touch, "
        "four browser reference checkouts, replay scrub t=%llu, live save/load t=%llu\n",
        static_cast<unsigned long long>(target), static_cast<unsigned long long>(second));
}

void lifeMapSmoke(Session& session, View& view, const SmokeFrame& frame, const SaveSlots& store,
                  const std::filesystem::path& shop)
{
    InteractionProbe{view, frame}.lifeMap(session, store, shop);
}

void InteractionProbe::vassalDecisions(Session& session, const SaveSlots& store, const std::filesystem::path& fixtures)
{
    using core::json::Value;
    const auto json = [&](const std::string& name) {
        std::ifstream input(fixtures / (name + ".json"), std::ios::binary);
        return core::json::parse(std::string(std::istreambuf_iterator<char>(input), {}));
    };
    const auto idle = [&] { waitFor(session, [&] { return view.openingReady() && !session.busy(); }, present); };
    const auto completed = [&] {
        waitFor(session, [&] { return view.openingReady() && !session.busy() && !session.lifePending(); }, present);
    };
    const auto choiceIndex = [&](std::string_view kind, const Value& payload) {
        const auto selected = std::ranges::find_if(view.life_.choices, [&](const auto& choice) {
            if (choice.command.kind != kind) return false;
            const Value candidate(choice.command.payload);
            for (const auto& property : candidate.as_object()) {
                const auto* expected = payload.find(property.key);
                if (!expected || core::json::canonical_json(*expected) != core::json::canonical_json(property.value)) return false;
            }
            return true;
        });
        if (selected == view.life_.choices.end())
            throw std::runtime_error("Cannot find " + std::string(kind) + " in " + view.life_.decision);
        return static_cast<std::size_t>(selected - view.life_.choices.begin());
    };
    const auto pick = [&](std::size_t index) {
        if (view.life_.choices[index].command.kind == "vassalConfirmLifeNode" &&
            view.dockActionSlot_ == View::DockActionSlot::lowerRight) {
            click("#dock-action", true);
            return;
        }
        click(("[data-op=life-choice][data-id='" + std::to_string(index) + "']").c_str(), true);
    };
    const auto holdRelic = [&](const char* selector, const char* frame) {
        const auto journal = session.journalDigest();
        const auto at = center(control(selector));
        finger(SDL_EVENT_FINGER_DOWN, 1, at);
        SDL_Delay(460);
        present(frame);
        require(view.longPress_ && !view.currentHelp_.empty(), "Relic long press lost its reading");
        const auto row = view.bounds(control(selector)), help = view.bounds("help");
        require(!SDL_HasRectIntersectionFloat(&row, &help), "Relic hold obscured its own row");
        finger(SDL_EVENT_FINGER_UP, 1, at);
        present(nullptr);
        require(!view.relicDestination_ && session.journalDigest() == journal,
            "Releasing a relic reading also selected or committed a destination");
    };
    const auto expect = [&](const std::string& exhibit, const Value& journal) {
        const auto expected = readBrowserSave(json(exhibit));
        const auto second = session.liveSnapshot()->second;
        if (second != expected.live.hot.tSec || session.liveDigest() != sim::state_digest(expected.live) ||
            session.liveDigest() != session.replayDigest(second))
            throw std::runtime_error(exhibit + " differs from browser and authoritative replay at t=" + std::to_string(second));
        if (core::json::canonical_json(journal) != core::json::canonical_json(session.journalForTest()))
            throw std::runtime_error(exhibit + " emitted a different browser journal");
    };
    const auto manifest = json("cases").as_array();
    bool capturedClose = false;
    idle();
    for (const auto& scenario : manifest) {
        const auto name = scenario.find("name")->as_string();
        try {
            view.smokeAnimationTime_ = 30000;
            const bool reducedRecap = name == "final-tenure";
            if (reducedRecap) view.setBenchmarkDisplay(view.graphics_, true);
            const bool midway = scenario.find("midpoint") != nullptr;
            view.shell_.open({.save = fixtures / (name + (midway ? "-midpoint.json" : "-start.json")), .horizon = 640});
            idle();
            if (midway) {
                require(session.lifePending() && session.save(store, Slot::first), "Could not save the mid-resolution frontier");
                view.shell_.open({.save = store.path(Slot::first), .horizon = 640, .nativeSave = true});
            } else {
                click("#life-toggle");
                if (!view.lifeOpen_)
                    throw std::runtime_error("Life Map did not open at the prepared frontier");
                if (name == "founding") present("founding-open");
            }
            auto journal = scenario.find("journal")->as_array();
            for (const auto& entry : journal) {
                const auto kind = entry.find("kind")->as_string();
                const auto& payload = *entry.find("payload");
                if (kind == "settlementSelectVassal") {
                    const auto count = session.actionCount();
                    const auto digest = session.displayedDigest();
                    Rml::ElementList founderCards;
                    control("#life-tableau-body").QuerySelectorAll(founderCards, ".founder-card");
                    require(view.life_.choosingFounder && founderCards.size() == view.life_.candidates.size() &&
                        control(".founder-locked").GetInnerRML().find("2 founding traditions") != std::string::npos &&
                        control("#life-tableau-close").IsVisible(true),
                        "The introduction should reserve full portraits for playable founders and explain the locked traditions");
                    const auto crest = view.bounds(control(".founder-card.class-warrior .founder-crest"));
                    const auto copy = view.bounds(control(".founder-card.class-warrior .founder-copy"));
                    require(crest.w >= 150.f * view.density_ && crest.x + crest.w <= copy.x &&
                        copy.y + copy.h <= view.bounds(control(".founder-locked")).y,
                        "The founder portrait or text overlaps another part of the introduction");
                    present("founder-introduction");
                    const auto plot = view.plot();
                    const SDL_FPoint outside{plot.x + plot.w * .6f, plot.y + plot.h * .5f};
                    finger(SDL_EVENT_FINGER_DOWN, 1, outside);
                    finger(SDL_EVENT_FINGER_CANCELED, 1, outside);
                    require(view.choosingVassal() && !session.previewing(), "Cancelled tap dismissed or scrubbed the founder chooser");
                    finger(SDL_EVENT_FINGER_DOWN, 1, outside);
                    finger(SDL_EVENT_FINGER_UP, 1, outside);
                    present(nullptr);
                    require(!view.lifeOpen_ && !session.previewing() && !view.dockActionSlot_,
                        "Tapping outside the founder chooser leaked through to the graph");

                    const auto live = session.liveSnapshot()->second;
                    waitFor(session, [&] { return session.chart().through.value_or(0) > live; }, present);
                    require(session.scrub(live + 1), "Could not preview before choosing a founder");
                    waitFor(session, [&] { return session.previewReady(); }, present);
                    const auto pad = center(control("#life-toggle"));
                    finger(SDL_EVENT_FINGER_DOWN, 1, pad);
                    finger(SDL_EVENT_FINGER_UP, 1, pad);
                    present("founder-from-forecast");
                    require(view.choosingVassal() && !view.lifeReadOnly_ && !session.previewing() &&
                        session.displayedDigest() == digest, "Choose Vassal did not return to the live candidate pool");
                    key(SDLK_ESCAPE);
                    present(nullptr);
                    require(!view.lifeOpen_ && session.scrub(live + 1), "Could not start a pending scrub before keyboard activation");
                    control("#life-toggle").Focus(true);
                    key(SDLK_RETURN);
                    present(nullptr);
                    require(!session.previewing() && view.context_.GetFocusElement() == &control(".founder-card.class-warrior"),
                        "Keyboard appointment did not cancel the pending preview and focus the first founder");
                    require(control(".founder-card.class-warrior").GetPreviousSibling() == nullptr,
                        "The Warlord was not the first founder in display order");
                    key(SDLK_RETURN);
                    present(nullptr);
                    require(control("#life-tableau-body").GetInnerRML().find("Prowess") != std::string::npos, "Warlord trait was missing");
                    click(".dossier-chip[data-id=Prowess]", true);
                    require(control("#help-pin-scroll").GetInnerRML().find("57.5%") != std::string::npos,
                        "Tapping a dossier attribute did not show its rules");
                    click("#help-pin-close");
                    const auto checkAttributeFit = [&] {
                        const auto bottom = [](Rml::Element& node) {
                            return node.GetAbsoluteOffset(Rml::BoxArea::Border).y +
                                node.GetBox().GetSize(Rml::BoxArea::Border).y;
                        };
                        require(bottom(control(".dossier-effects")) <= bottom(control(".dossier-feature")),
                            "Founder attribute effects run over the bottom frame");
                    };
                    present("founder-dossier-warrior");
                    checkAttributeFit();
                    click("[data-op=life-candidate-focus]");
                    require(view.candidateAtlas_, "The dossier banner did not preview the birthplace");
                    click("[data-op=life-candidate-back]");
                    require(view.founderDossier_ && !view.candidateAtlas_, "Birthplace Back did not return to the dossier");
                    click("[data-op=life-candidate-back]");
                    require(!view.founderDossier_ && view.document_->QuerySelector(".founder-card.class-warrior"),
                        "Dossier Back did not return to the introduction");
                    click("[data-op=life-candidate][data-id='1']");
                    click("[data-op=life-candidate][data-id='0']");
                    require(view.founderDossier_ && control("#life-tableau-body").GetInnerRML().find("Ingenuity") != std::string::npos,
                        "Founder class comparison did not show Ingenuity");
                    present("founder-dossier");
                    checkAttributeFit();
                    require(session.actionCount() == count && session.displayedDigest() == digest, "Founder dossier changed the journal or state");
                    click("#dock-action[data-op=life-appoint]");
                    require(view.dialog_, "Founder appointment did not open its confirmation");
                    pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, outside);
                    pointer(SDL_EVENT_MOUSE_BUTTON_UP, outside);
                    require(view.dialog_ && view.founderDossier_ && !session.previewing() && session.actionCount() == count,
                        "A backdrop click reached the chooser through its confirmation");
                    click("#dialog-confirm");
                    idle();
                    require(!view.life_.actor.empty(), "Confirming the founder did not appoint the actor");
                    {
                        Rml::ElementList stats, sockets;
                        view.document_->QuerySelectorAll(stats, "#life-hud .crest-stat");
                        view.document_->QuerySelectorAll(sockets, "#life-hud .crest-heirloom");
                        require(view.document_->QuerySelector("#life-hud .crest-life") && stats.size() == 4 && sockets.size() == 4 &&
                            view.document_->QuerySelector("#life-hud .crest-tab") &&
                            view.document_->QuerySelector("#life-hud [data-op=life-prestige]"),
                            "Vassal crest missed its life plaque, Prestige pendant, stat plaques, sockets or location tab");
                        require(!view.document_->QuerySelector("#life-hud .crest-exp-full"), "Starting Vassal showed EXP in the groove");
                    }
                    const auto planned = std::ranges::find_if(view.life_.nodes, [&](const LifeNode& node) {
                        const auto i = static_cast<std::size_t>(&node - view.life_.nodes.data());
                        const auto route = plannedLifeRoute(view.life_, {i});
                        return node.status == NodeStatus::locked && route && route->size() > 2;
                    });
                    require(planned != view.life_.nodes.end(), "Missing future node for route planning");
                    const auto nodeId = planned->id;
                    const auto appointed = session.actionCount();
                    click(("[data-op=life-node][data-id='" + nodeId + "']").c_str());
                    click("[data-op=life-pin]");
                    require(view.lifePins_ == std::vector<std::string>{nodeId} && view.lifePlan_.size() > 2,
                        "Route pin did not trace a path from a legal start");
                    const auto via = view.life_.nodes[view.lifePlan_[1]].id;
                    click(("[data-op=life-node][data-id='" + via + "']").c_str());
                    click("[data-op=life-pin]");
                    require(view.lifePins_.size() == 2 && view.lifePlan_.size() > 2, "Compatible route pins did not chain");
                    click(("[data-op=life-node][data-id='" + nodeId + "']").c_str());
                    if (view.comparisonVisible_) {
                        const auto comparison = view.bounds("graph-comparison");
                        const auto inspector = view.bounds("life-inspector");
                        require(!SDL_HasRectIntersectionFloat(&comparison, &inspector),
                            "Before edit label overlapped the Life Map inspector");
                    }
                    present("life-route-pin");
                    click("[data-op=life-clear-pins]");
                    click("[data-op=life-prestige]");
                    require(control("#life-tableau-body").GetInnerRML().find("Vassal base") != std::string::npos,
                        "Prestige ledger missed the base source");
                    present("prestige-ledger");
                    click("#life-tableau-close");
                    click("[data-op=life-location]");
                    require(!view.lifeOpen_ && view.selection_.region == session.displayed()->vassalRegion,
                        "Portrait did not open the viewed Vassal's region");
                    require(view.vassalMarker_.has_value(), "Viewed Vassal marker was missing from the atlas");
                    require(session.actionCount() == appointed && view.lifePins_.empty(), "Route or HUD controls changed the journal");
                    present("vassal-atlas-location");
                } else if (kind == "vassalEnterLifeNode") {
                    const auto id = payload.find("nodeId")->as_string();
                    click(("[data-op=life-node][data-id='" + id + "']").c_str());
                    if (name == "training") {
                        present("life-route-armed");
                        const auto revision = session.liveDigest();
                        click("[data-op=life-zoom][data-id='in']");
                        require(view.lifeRouteZoom_ > 1.f, "Life Map zoom did not respond");
                        const auto route = view.bounds("life-route");
                        const SDL_FPoint start{route.x + route.w * .36f, route.y + route.h * .18f};
                        finger(SDL_EVENT_FINGER_DOWN, 1, start);
                        finger(SDL_EVENT_FINGER_MOTION, 1, {start.x + 18.f, start.y + 10.f});
                        finger(SDL_EVENT_FINGER_UP, 1, {start.x + 18.f, start.y + 10.f});
                        require(view.lifeRoutePan_.x > 0.f, "Life Map did not pan on touch");
                        click("[data-op=life-zoom][data-id='reset']");
                        control("#dock-action[data-op=life-enter-armed]").Focus(true);
                        key(SDLK_RETURN);
                        require(view.dialog_, "Keyboard Enter did not open node entry");
                        key(SDLK_ESCAPE);
                        require(!view.dialog_ && session.liveDigest() == revision,
                            "Canceling node entry changed the active Life Map");
                    }
                    click("#dock-action[data-op=life-enter-armed]");
                    require(view.dialog_, "Armed Life Map node did not open its entry confirmation");
                    if (name == "training") present("node-entry");
                    click("#dialog-confirm");
                    idle();
                    if (name == "training") {
                        present("training-decision");
                        const auto beforeInspect = session.actionCount();
                        const auto digest = session.liveDigest();
                        click("[data-op=life-inspect-choice]", true);
                        require(control("#life-option-reading").IsClassSet("shown"), "Training inspection did not open beside the card");
                        present("training-inspection");
                        key(SDLK_ESCAPE);
                        present(nullptr);
                        require(view.lifeModal_ == "decision" && !control("#life-option-reading").IsClassSet("shown") &&
                            session.actionCount() == beforeInspect && session.liveDigest() == digest,
                            "Closing Training inspection changed the decision or the journal");
                    }
                } else if (kind == "vassalSelectLifeOption") {
                    const auto index = choiceIndex(kind, payload);
                    const auto choice = view.life_.choices[index];
                    const auto count = session.actionCount(), digest = session.liveDigest();
                    if (name == "special-relic") {
                        require(control(".relic-danger").GetInnerRML().find("35%") != std::string::npos,
                            "Special Relic hid the risk until after selection");
                        present("relic-unselected");
                        holdRelic("button.relic-row.offer", "relic-hold");
                        require(!view.document_->QuerySelector("button.relic-row.chosen"), "Reading an offer also chose it");
                        control("#life-tableau-close").Focus(true);
                        key(SDLK_TAB);
                        require(view.context_.GetFocusElement() == &control("button.relic-row.offer"),
                            "Tab skipped the first available relic");
                        key(SDLK_TAB, SDL_KMOD_SHIFT);
                        require(view.context_.GetFocusElement() == &control("#life-tableau-close"),
                            "Shift Tab escaped the relic decision");
                    }
                    if (view.life_.decision == "Crossroads" && view.lifeWorldFilter_ != crossroadsMode(choice))
                        click(("[data-op=life-world-mode][data-id='" + std::string(crossroadsMode(choice)) + "']").c_str());
                    if (view.lifeAtlas_ && !choice.target.empty()) {
                        const auto& regions = session.displayed()->regions;
                        const auto region = std::ranges::find(regions, choice.target, &Region::id);
                        require(region != regions.end(), "Atlas option has an unknown target");
                        const auto ordinal = static_cast<std::size_t>(region - regions.begin());
                        require(std::ranges::find(view.lifeTargets_, ordinal) != view.lifeTargets_.end(), "Legal target lacked an atlas highlight");
                        const auto center = view.map_.project(session.shapes()[ordinal].label, view.bounds("map"));
                        std::optional<SDL_FPoint> hit;
                        for (int y = -20; !hit && y <= 20; y += 4)
                            for (int x = -20; !hit && x <= 20; x += 4)
                                if (const SDL_FPoint point{center.x + x, center.y + y}; view.hit(point) == choice.target) hit = point;
                        require(hit.has_value(), "Legal atlas target could not receive input");
                        finger(SDL_EVENT_FINGER_DOWN, 1, *hit);
                        finger(SDL_EVENT_FINGER_UP, 1, *hit);
                        present(nullptr);
                        require(view.lifeTarget_ == choice.target, "Atlas touch did not target the intended region");
                        const auto target = choiceIndex(kind, payload);
                        if (!view.life_.choices[target].selected) pick(target);
                    } else if (!(view.life_.decision == "Crossroads" && view.life_.choices[index].selected)) pick(index);
                    if (view.life_.decision == "Crossroads") {
                        Rml::ElementList modes;
                        view.document_->QuerySelectorAll(modes, ".life-world-modes .action-card");
                        require(modes.size() == 3 &&
                            view.document_->QuerySelector(".life-world-modes .action-card.chosen .cost-footer.selected"),
                            "Crossroads lacked its three illustrated modes or the chosen price");
                        require(!view.document_->QuerySelector("[data-op=life-clear-choice]"), "Crossroads still offers Clear choice");
                    }
                    require(session.actionCount() == count && session.liveDigest() == digest,
                        "Reversible staging changed the Live journal or state");
                    if (name == "campaign-attack" || name == "crossroads-travel") {
                        click("#life-tableau-close");
                        require(!view.lifeAtlas_ && view.lifeModal_.empty(), "Minimize did not reveal the Life Map");
                        click("#dock-action[data-op=life-open-decision]", true);
                        require(view.lifeAtlas_ && view.lifeModal_ == "world" &&
                            view.life_.choices[choiceIndex(kind, payload)].selected, "Reopen lost the staged world choice");
                    }
                    auto* preview = view.document_->QuerySelector(".vassal-preview");
                    require(preview && preview->GetInnerRML().find("Age") != std::string::npos, "Choice preview omitted its effect");
                    if (name == "campaign-attack")
                        require(preview->GetInnerRML().find("Force") != std::string::npos &&
                            preview->GetInnerRML().find("Defense") != std::string::npos, "Campaign preview omitted force");
                    if (view.lifeAtlas_)
                        waitFor(session, [&] { return view.terrainReady(); }, present);
                    if (!view.lifeAtlas_ && view.lifeModal_ != "decision")
                        preview->ScrollIntoView(Rml::ScrollAlignment::Nearest);
                    present((name + "-preview").c_str());
                    if (name == "relic-age-40" || name == "relic-age-46") {
                        const auto risk = name == "relic-age-40" ? "0.5% mortality" : "2% mortality";
                        require(control(".relic-danger").GetInnerRML().find(risk) != std::string::npos,
                            "Age mortality fraction was displayed as a percentage");
                    }
                    if (name == "relic-comparison" || name == "relic-full-bag") {
                        auto& body = control("#life-tableau-body");
                        auto& portrait = control(".crest-portrait");
                        const auto bottom = portrait.GetAbsoluteOffset(Rml::BoxArea::Border).y +
                            portrait.GetBox().GetSize(Rml::BoxArea::Border).y;
                        require(body.GetAbsoluteOffset(Rml::BoxArea::Border).y >= bottom &&
                            body.GetScrollHeight() <= body.GetClientHeight() + 1 &&
                            body.QuerySelector(".relic-decline") && body.QuerySelector(".relic-row.chosen") &&
                            body.QuerySelector(".relic-row.move") && body.QuerySelector(".relic-terms"),
                            "Relic costs, gear or decline were obscured by the crest or off screen");
                        Rml::ElementList offers;
                        body.QuerySelectorAll(offers, ".relic-row.offer");
                        require(offers.size() == 3 && body.QuerySelector(".relic-row.move")->GetInnerRML().find("Abacus") != std::string::npos,
                            "Relic destinations lost the displaced relic or mixed with offers");
                    }
                } else if (kind == "vassalConfirmHeirloomLoadout" || kind == "vassalResolveVaultOverflow") {
                    const auto ids = payload.as_object().front().value.as_array();
                    if (control("#notice").IsVisible(true)) {
                        const auto notice = view.bounds("notice"), action = view.bounds("life-tableau-actions");
                        require(!SDL_HasRectIntersectionFloat(&notice, &action),
                            "Life notification covered the loadout action");
                    }
                    if (name == "vault-twelve") {
                        require(control("[data-op=life-inheritance]").HasAttribute("disabled"), "Vault allowed an incomplete selection");
                        holdRelic("button.relic-row", "vault-hold");
                        require(view.heirloomPicks_.empty(), "Heirloom hold changed the selection");
                    }
                    for (const auto& id : ids) pick(choiceIndex(kind, Value(Value::Object{{"instanceId", id}})));
                    if (kind == "vassalResolveVaultOverflow") present(name == "vault-twelve" ? "vault-twelve" : "heirloom-overflow");
                    else present(name == "successor-gear" ? "successor-loadout" : "heirloom-loadout");
                    if (name == "vault-twelve" || name == "successor-gear") {
                        auto& body = control("#life-tableau-body");
                        require(body.GetScrollHeight() <= body.GetClientHeight() + 1, "Inheritance choices extended below the body");
                        const auto kept = view.heirloomPicks_;
                        const auto journalBefore = session.journalDigest();
                        require(kept.size() == ids.size() && !control("[data-op=life-inheritance]").HasAttribute("disabled"),
                            "Inheritance selection was incomplete");
                        click("button.relic-row:not(.chosen)", true);
                        require(view.heirloomPicks_ == kept, "A full loadout silently replaced a selection");
                        pick(kept.back());
                        if (name == "vault-twelve")
                            require(control("[data-op=life-inheritance]").HasAttribute("disabled"),
                                "Removing a vault item left Confirm enabled");
                        pick(kept.back());
                        click("#life-tableau-close", true);
                        present((name + "-minimized").c_str());
                        click("[data-op=life-open-decision]", true);
                        require(view.lifeModal_ == "inventory" && kept == view.heirloomPicks_ &&
                            session.journalDigest() == journalBefore, "Reopening lost the inheritance order");
                    }
                    click("[data-op=life-inheritance]", true);
                    require(!view.dialog_, "Heirloom loadout asked for a second confirmation");
                    idle();
                } else if (kind == "vassalChooseCommission") {
                    present("commission");
                    pick(choiceIndex(kind, payload));
                    idle();
                } else if (kind == "vassalChooseDevelopmentStat") {
                    const auto count = session.actionCount();
                    pick(choiceIndex(kind, payload));
                    require(session.actionCount() == count, "Gate selection committed before confirmation");
                    require(view.life_.decisionDetail.find("unlock the next node") != std::string::npos &&
                        view.document_->QuerySelector(".level-tablet.chosen .tablet-effect") &&
                        view.document_->QuerySelector(".level-plaque.ready"),
                        "Level-up tablets lacked the chosen stat's effect or the ready plaque");
                    present("level-up");
                    click("[data-op=life-finish-choice]");
                    idle();
                } else if (kind == "vassalConfirmLifeNode" || kind == "vassalRerollShop") {
                    const auto index = choiceIndex(kind, payload);
                    if (name == "relic-comparison") {
                        const auto count = session.actionCount();
                        const auto& preview = view.life_.choices[index].preview;
                        require(preview && preview->incoming && preview->displaced && preview->incoming->rarity == "Gold" &&
                            preview->displaced->rarity == "Bronze", "Relic replacement lost either rarity or effect reading");
                        // The crest sits under decisions: Minimize, read the bag and sockets, then reopen.
                        click("#life-tableau-close");
                        require(view.lifeModal_.empty(), "Minimize did not reveal the Life Map and crest");
                        click("[data-op=life-heirlooms][data-id='Carry']");
                        require(control("#life-tableau-body").GetInnerRML().find("Carry 1") != std::string::npos, "Heirloom bag did not open");
                        click(".heirloom-tab[data-id='Equipped']", true);
                        require(control("#life-tableau-body").GetInnerRML().find("Fox Mask") != std::string::npos, "Socket contents did not appear");
                        present("heirloom-sockets");
                        click("#life-tableau-close");
                        click("#dock-action[data-op=life-open-decision]", true);
                        require(!view.lifeModal_.empty(), "Reopen did not restore the relic decision");
                        require(session.actionCount() == count, "Heirloom inspection changed the journal");
                    }
                    if (name == "relic-comparison") present("relic-comparison");
                    if (name == "relic-full-bag" || name == "relic-discard-worn") {
                        const auto live = session.liveDigest();
                        const auto journal = session.journalDigest();
                        const auto initial = std::ranges::find_if(view.life_.choices, [](const LifeChoice& choice) {
                            return choice.relicBagSwap && choice.relicBagSwap->equippedSlot == 1;
                        });
                        require(initial != view.life_.choices.end(), "Full bag offered no slot to move");
                        const auto toBag = static_cast<std::size_t>(initial - view.life_.choices.begin());
                        pick(toBag);
                        require(view.relicEquipSlot_ == 1 && session.liveDigest() == live && session.journalDigest() == journal &&
                            control("#life-tableau-body").GetInnerRML().find("Fox Mask can move to the bag") != std::string::npos,
                            "Choosing an equipped Relic skipped the bag discard step");
                        click("[data-op=life-relic-back]");
                        require(!view.relicEquipSlot_ && session.journalDigest() == journal, "Relic Back committed the selection");
                        pick(toBag);
                        require(view.document_->QuerySelector(".relic-row.discard.worn"),
                            "The full bag did not offer to discard the displaced equipment");
                        present("relic-bag-discard");
                    }
                    const bool normalDecision = view.lifeModal_ == "decision" && !view.life_.shop && !view.life_.shopSpecialty;
                    const auto countBeforeConfirm = session.actionCount();
                    const bool relic = control("#life-overlay").IsClassSet("relic-decision");
                    const auto liveBefore = session.liveDigest();
                    const auto journalBefore = session.journalDigest();
                    pick(index);
                    if (relic) {
                        require(view.relicDestination_ == index && session.liveDigest() == liveBefore &&
                            session.journalDigest() == journalBefore && !session.busy(),
                            "Picking a relic destination committed the decision");
                        auto& body = control("#life-tableau-body");
                        const auto quote = view.bounds(control(".relic-summary"));
                        const auto terms = view.bounds(control(".relic-terms"));
                        require(body.GetScrollHeight() <= body.GetClientHeight() + 1 && quote.y + quote.h <= terms.y + terms.h + 1,
                            "Relic commitment extends below the controls");
                        present((name + "-commit").c_str());
                        if (name == "relic-reward") {
                            key(SDLK_ESCAPE);
                            present(nullptr);
                        } else click("[data-op=life-relic-back]", true);
                        require(!view.relicDestination_ && !view.document_->QuerySelector("[data-op=life-relic-confirm]") &&
                            session.journalDigest() == journalBefore, "Undo kept a relic destination or changed the journal");
                        pick(index);
                        click("[data-op=life-relic-confirm]", true);
                    }
                    require(!view.dialog_, "Node confirmation asked a second time");
                    if (normalDecision) {
                        require(view.lifeModal_.empty() && session.actionCount() == countBeforeConfirm &&
                            view.decisionClose_.has_value() != reducedRecap,
                            "Accepted confirm did not immediately close or honor Motion Reduced");
                        if (view.decisionClose_ && !capturedClose) {
                            capturedClose = true;
                            view.smokeAnimationTime_ = 30048;
                            present("anim-decision-close-mid");
                            require(view.decisionClose_ && control("#life-overlay").IsClassSet("close-outline-only") &&
                                control("#life-close-outline").GetComputedValues().pointer_events() == Rml::Style::PointerEvents::None,
                                "Decision close overlay kept its controls or took pointer input");
                        }
                    } else require(!view.decisionClose_, "A World or continuous decision played the node close");
                    if (const auto* save = scenario.find("savePending"); save && save->as_bool()) {
                        waitFor(session, [&] { return !session.busy() && session.lifePending(); }, {});
                        require(session.save(store, Slot::first), "The accepted boundary could not be saved");
                        require(!view.recapPassage_, "Pending save started the clock before the recap displayed");
                        view.shell_.open({.save = store.path(Slot::first), .horizon = 640, .nativeSave = true});
                    }
                    completed();
                }
            }
            completed();
            expect(name + "-expected", Value(journal));
            if (const auto* recap = session.lifeResolution(); recap && recap->ready) {
                require(view.document_->QuerySelector(".vassal-recap") != nullptr, "Resolved decision has no recap");
                if (name == "relic-reward")
                    require(recap->acquired && recap->acquired->id == "signetRing" && recap->result.find("bag") != std::string::npos,
                        "Crossroads reward was lost on its receipt");
                if (name == "relic-discard-worn")
                    require(control(".vassal-recap").GetInnerRML().find("Discarded Fox Mask") != std::string::npos,
                        "Discarding equipment went unreported");
                if (name == "relic-comparison" || name == "relic-full-bag") {
                    const auto receipt = control(".vassal-recap").GetInnerRML();
                    require(receipt.find("Equipped Scholar") != std::string::npos &&
                        receipt.find("Moved Fox Mask to the bag") != std::string::npos &&
                        (name != "relic-full-bag" || receipt.find("Discarded Tutor") != std::string::npos),
                        "Relic recap lost the installed, moved or discarded item");
                }
                require(view.recapPassage_ && view.recapPassage_->span.start == recap->start &&
                    view.recapPassage_->span.end == recap->after.second && !view.decisionClose_ &&
                    view.recapPassage_->pose.second == (reducedRecap ? recap->after.second : recap->start) &&
                    view.recapPassage_->pose.locked == reducedRecap,
                    "Ready recap waited on a close, used the wrong interval or missed Motion Reduced");
                require(!recap->delve || control(".vassal-recap").GetInnerRML().find("Delve time") != std::string::npos,
                    "Delve recap mixed Shop refresh with node completion");
                if (recap->atlas && !recap->ended)
                    require(view.lifeModal_ == "recap", "World decision did not open its centred recap");
                const bool choosesVassal = recap->ended && !session.liveSnapshot()->terminal;
                const auto panel = view.bounds("life-tableau");
                const auto dock = view.bounds("layout-dock");
                require(panel.y + panel.h <= dock.y + 1.f, "Resolution recap extends over the dock");
                auto& body = control("#life-tableau-body");
                const auto content = view.bounds(control(".vassal-recap"));
                const auto wheel = view.bounds("recap-clock-face"), counters = view.bounds("recap-clock-readings");
                require(wheel.y + wheel.h <= counters.y && body.GetScrollHeight() <= body.GetClientHeight() + 1,
                    "Recap clipped the clock or hid events below the fold");
                std::printf("Recap %s resolved=%llu ended=%d queued=%d content=%.1fpx lane=%.1fpx dock-gap=%.1fpx\n",
                    name.c_str(), static_cast<unsigned long long>(recap->after.second), recap->ended,
                    !view.life_.decision.empty(), content.h, body.GetClientHeight(), dock.y - panel.y - panel.h);
                if (choosesVassal) {
                    require(view.dockActionSlot_ == View::DockActionSlot::lowerLeft &&
                        !control("#dock-atlas").IsVisible(true) &&
                        control("#dock-action").GetAttribute<Rml::String>("aria-label", "") == "Choose Vassal",
                        "Tenure recap did not offer Choose Vassal in the left dock slot");
                } else {
                    const auto next = view.bounds("life-tableau-actions");
                    require(next.y + next.h <= panel.y + panel.h - 1.f, "Recap continuation extends beyond the panel");
                }
                if (name.starts_with("relic") || name == "special-relic") {
                    view.smokeAnimationTime_ = *view.recapPassage_->started + 2200;
                    require(view.lifeModal_ == "recap", "Relic result did not open its receipt");
                }
                present((name + "-recap").c_str());
                if (name == "founding") {
                    const auto started = *view.recapPassage_->started;
                    view.smokeAnimationTime_ = started + 1040;
                    present("anim-recap-mid");
                    require(view.recapPassage_->pose.progress == .5 &&
                        view.recapPassage_->pose.second == std::midpoint(double(recap->start), double(recap->after.second)),
                        "Resumed recap did not sample its saved endpoints halfway through the sweep");
                    view.smokeAnimationTime_ = started + 2200;
                    present("anim-recap-locked");
                    require(view.recapPassage_->pose.locked && control("#recap-clock-readings").IsClassSet("clock-locked"),
                        "Recap text did not lock gold");
                }
                if (name == "training") key(SDLK_ESCAPE);
                else click(choosesVassal ? "#dock-action[data-op=life-continue]" : "#life-tableau-actions [data-op=life-continue]");
                require(!view.recapPassage_, "Continue or Escape left the recap clock active");
            }
            if (const auto* successor = scenario.find("successor")) {
                const auto count = session.actionCount();
                const auto before = session.displayedDigest();
                present((name + "-successor-rail").c_str());
                const auto portrait = view.bounds(control("#life-candidate-rail .life-portrait"));
                require(portrait.w >= 70.f * view.density_ && std::abs(portrait.w - portrait.h) < 1.5f &&
                    view.bounds(control("[data-op=life-close-chooser]")).h >= 30.f * view.density_,
                    "Successor portraits or the drawer Close target shrank below their reading size");
                click("p.successor-footer", true);
                require(view.candidateAtlas_ && view.lifeAtlas_ && view.map_.target_.zoom >= 1.75f && view.vassalMarker_ &&
                    view.life_.candidates.front().art.find("legacy-") != std::string::npos &&
                    control("#life-candidate-rail").GetInnerRML().find("candidate-signature") != std::string::npos,
                    "Successor preview lacked the atlas, individual portrait, or Signature");
                const auto map = view.bounds("map");
                const auto rail = view.bounds("life-candidate-rail");
                require(std::abs((map.x + map.w / 2.f) - (rail.x + rail.w / 2.f)) <= 1.5f,
                    "Successor drawer is not centred over the map body");
                require(view.dockActionSlot_ == View::DockActionSlot::lowerLeft &&
                    !control("#dock-action[data-op=life-appoint]").HasAttribute("disabled") &&
                    !control("#committed-feedback").IsVisible(true) &&
                    control(".successor-footer[data-op=life-appoint]").GetInnerRML() == "Appoint Vassal 1",
                    "Successor appointment was ambiguous or overlapped the prior decision receipt");
                // Compare hit areas. Only the appointment button has a gold border.
                const auto appoint = control("button.successor-footer").GetBox().GetSize(Rml::BoxArea::Border);
                const auto face = control(".life-candidate-slot.chosen .successor-face").GetBox().GetSize(Rml::BoxArea::Border);
                require(appoint.y >= 30.f * view.density_ && std::abs(appoint.x - face.x) < 2.f,
                    "The appointment action did not span the selected portrait card");
                require(session.actionCount() == count && session.displayedDigest() == before, "Successor preview changed the journal or state");
                present((name + "-successor-preview").c_str());
                const SDL_FPoint outside{map.x + map.w * .5f, map.y + map.h * .18f};
                const auto selected = view.selection_.region;
                finger(SDL_EVENT_FINGER_DOWN, 1, outside);
                finger(SDL_EVENT_FINGER_MOTION, 1, {outside.x + map.w * .08f, outside.y});
                finger(SDL_EVENT_FINGER_UP, 1, outside);
                require(view.choosingVassal() && view.candidateAtlas_, "Atlas drag dismissed the successor drawer");
                pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, outside);
                pointer(SDL_EVENT_MOUSE_BUTTON_UP, outside);
                present(nullptr);
                require(!view.lifeOpen_ && !view.dockActionSlot_ && view.selection_.region == selected &&
                    view.candidateId_.empty() && !view.candidateTap_ && session.actionCount() == count,
                    "Clicking outside a successor selected a region or retained the appointment");
                const auto live = session.liveSnapshot()->second;
                if (session.chart().start < live) {
                    waitFor(session, [&] { return session.chart().through.value_or(0) >= live; }, present);
                    require(session.scrub(live - 1), "Could not visit the previous tenure before choosing a successor");
                    waitFor(session, [&] { return session.previewReady(); }, present);
                }
                click("#life-toggle", true);
                require(view.choosingVassal() && !session.previewing() && session.displayedDigest() == before &&
                    control("#dock-action[data-op=life-appoint]").HasAttribute("disabled"),
                    "Reopening the successor drawer failed to restore Present with an empty selection");
                click("[data-op=life-candidate][data-id='0']", true);
                require(session.actionCount() == count && !session.busy() && view.candidateAtlas_,
                    "The first tap after reopening accidentally appointed a previous selection");
                click(name == "death" ? "button.successor-footer" : "#dock-action[data-op=life-appoint]", true);
                idle();
                journal.push_back(*successor);
                expect(name + "-successor", Value(journal));
            }
            if (name == "final-tenure") {
                waitFor(session, [&] { return view.shownOutcome_.has_value(); }, present);
                require(control("#outcome-title").GetInnerRML() == "Dynasty Complete", "Last tenure did not hand off to run outcome");
            }
            if (reducedRecap) view.setBenchmarkDisplay(view.graphics_, false);
            view.smokeAnimationTime_.reset();
        } catch (const std::exception& failure) {
            throw std::runtime_error(name + ": " + failure.what());
        }
    }
    require(capturedClose, "Vassal exhibits did not exercise an accepted node close");
    std::printf("Vassal smoke passed: %zu browser exhibits, UI journals and authoritative replay, native save and resume\n", manifest.size());
}

void vassalDecisionSmoke(Session& session, View& view, const SmokeFrame& frame, const SaveSlots& store,
                         const std::filesystem::path& fixtures)
{
    InteractionProbe{view, frame}.vassalDecisions(session, store, fixtures);
}

void InteractionProbe::run(Session& session, const SaveSlots& store)
{
    using sim::browser::RunEndReason;
    waitFor(session, [&] { return view.openingReady(); }, present);
    const auto projected = session.projectedOutcome();
    require(projected.has_value() && !session.liveSnapshot()->terminal, "Run smoke needs a future outcome");
    const auto first = session.chart().start;
    const auto end = projected->second;
    const bool pending = std::ranges::any_of(session.liveSnapshot()->choices, [](const Choice& choice) {
        return choice.kind == Decision::advance;
    });
    const bool fullRun = projected->reason == RunEndReason::monsterOverrun && end > first + 64;
    const auto readyAt = [&](Second second) {
        waitFor(session, [&] { return session.previewReady() && session.displayed()->second == second; }, present);
    };
    const auto tap = [&](const char* selector) {
        const auto at = center(control(selector));
        finger(SDL_EVENT_FINGER_DOWN, 1, at);
        finger(SDL_EVENT_FINGER_UP, 1, at);
        present(nullptr);
    };
    const auto fileDigest = [&](Slot slot) {
        const auto path = store.path(slot).u8string();
        return core::sha256_text(readAsset(reinterpret_cast<const char*>(path.c_str())));
    };
    const auto checkpoint = [&](Slot slot) {
        view.shell_.show(Screen::save);
        view.shell_.selectSlot(slot);
        require(view.shell_.screen() == Screen::game, "Could not save the test frontier");
        present(nullptr);
        return fileDigest(slot);
    };
    const auto baseSave = checkpoint(Slot::first);
    const auto baseLive = session.liveDigest();
    const auto baseJournal = session.journalDigest();
    require(!view.shell_.hasUnsavedProgress(), "Saved frontier is still marked unsaved");
    view.notify("");
    waitFor(session, [&] { return view.terrainReady(); }, present);
    present("n04n-01-live");

    settingsClick("#run-follow");
    readyAt(end);
    require(session.followingForecast() && !view.shownOutcome_ &&
        control("#time-state-name").GetInnerRML() == "Forecast" &&
        control("#time-state").IsClassSet("read-only") &&
        control("#run-viewed").GetInnerRML().find("Forecast") != std::string::npos &&
        control("#run-live-time").GetInnerRML().find("Read-only") != std::string::npos,
        "Forecast follow did not enter a read-only preview");
    require(control("#run-loss-year").GetInnerRML() == "Foreseen · Year " + std::to_string(projected->year),
        "Forecast cause and year were not visible during scrub");
    require(!session.advanceLive(end) && !session.submit({"vassalRerollCandidates", {}, {}}),
        "A forecast preview accepted a Live action");
    pointer(SDL_EVENT_MOUSE_MOTION, {2, 2});
    present("n04n-02-forecast");

    if (fullRun) {
        scrub(end / 2, SDL_EVENT_FINGER_DOWN);
        scrub(end / 3, SDL_EVENT_FINGER_MOTION);
        scrub(end / 3, SDL_EVENT_FINGER_UP);
        require(session.requested() && *session.requested() < end && !session.followingForecast(),
            "Touch scrub did not detach from forecast follow");
        readyAt(*session.requested());
        const auto state = session.replayStateForTest(session.displayed()->second);
        require(control("#run-year").GetInnerRML() == "Year " + std::to_string(static_cast<int>(state.hot.year)) &&
            control("#run-season").GetInnerRML() == session.displayed()->season,
            "Calendar and its displayed snapshot were out of sync");
        lever(1);
        require(session.playbackRate() == 1 && control("#run-lever-label").GetInnerRML() == "x1.0",
            "Normal forward detent was not selected");
        lever(.3, true);
        const auto hold = session.requested();
        SDL_Delay(70);
        present(nullptr);
        require(!session.playbackRate() && session.requested() == hold &&
            control("#run-lever-label").GetInnerRML() == "Paused", "Releasing near the centre did not pause");
        require(session.scrub(end - 8), "Could not prepare upper playback bound");
        readyAt(end - 8);
        lever(4, true);
        require(session.playbackControl() > 3.9 && session.playbackRate() >= 1, "Full throw did not play forward");
        waitFor(session, [&] { return !session.playbackRate() && session.previewReady(); }, present);
        require(session.displayed()->second == end, "Forward playback crossed or missed the bound");
        require(session.scrub(first + 8), "Could not prepare lower playback bound");
        readyAt(first + 8);
        control("#run-controls").Focus(true);
        key(SDLK_DOWN);
        require(session.playbackControl() == -1, "Lever keyboard did not step to the rewind detent");
        key(SDLK_DOWN);
        key(SDLK_DOWN);
        require(session.playbackControl() == -4, "Lever keyboard did not reach full rewind");
        waitFor(session, [&] { return !session.playbackRate() && session.previewReady(); }, present);
        require(session.displayed()->second == first, "Rewind crossed or missed the bound");
    } else {
        control("#plot").Focus(true);
        key(SDLK_LEFT);
        readyAt(end - 1);
        require(!session.followingForecast(), "Keyboard scrub did not detach from forecast follow");
    }

    const auto beforeDetails = session.displayed()->second;
    view.smokeAnimationTime_ = 10000;
    if (!fullRun) view.activateGraph("graph-chaos");
    click("#run-outcome");
    require(view.shownOutcome_ == projected && view.outcomeProjected_ &&
        control("#outcome-title").GetInnerRML() == "Foreseen extinction" && view.outcomePassage_ &&
        (!fullRun ? !view.outcomeGuidance_.monster && !view.outcomeGuidance_.endpoint : true),
        "Projected outcome or forecast clock was missing");
    const auto projectedPanel = view.bounds("outcome-dialog");
    require(projectedPanel.y + projectedPanel.h <= view.bounds("timegraph").y + 1.f,
        "Projected extinction covers the graph cabinet");
    view.smokeAnimationTime_ = 12200;
    present("n07j-projected-extinction");
    require(view.outcomePassage_->pose.locked && control("#outcome-clock-year").GetInnerRML() == std::to_string(projected->year),
        "Projected Year did not reach the authoritative ending at lock");
    key(SDLK_ESCAPE);
    view.smokeAnimationTime_.reset();
    readyAt(beforeDetails);
    click("#run-outcome");
    require(view.context_.GetFocusElement() == &control("#outcome-return"),
        "Projected outcome did not offer a direct return to Present");
    key(SDLK_TAB);
    require(view.context_.GetFocusElement() == &control("#outcome-browse"), "Projected history is unreachable");
    key(SDLK_TAB, SDL_KMOD_SHIFT);
    require(view.context_.GetFocusElement() == &control("#outcome-return"), "Projected outcome focus left the dialog");
    tap("#outcome-return");
    require(!view.shownOutcome_, "Return to Present left the projected outcome open");
    require(!session.previewing() && !session.followingForecast() && session.liveDigest() == baseLive &&
        session.journalDigest() == baseJournal && fileDigest(Slot::first) == baseSave &&
        !view.shell_.hasUnsavedProgress(), "Browsing changed a saved frontier or journal");

    if (fullRun) {
        preparePracticeShop(session, view.selection_, present);
        const auto& selection = view.selection_;
        require(session.reorder(selection.region, *selection.card, *selection.destination),
            "Could not apply the forecast-changing Practice Reform");
        waitFor(session, [&] { return !session.busy() && session.projectedOutcome().has_value(); }, present);
        require(session.projectedOutcome() != projected && !view.shownOutcome_ &&
            session.liveDigest() == session.replayDigest(session.liveSnapshot()->second),
            "Forecast or replay did not change correctly after the action");
        present("n04n-03-revised");
        view.shell_.show(Screen::load);
        view.shell_.selectSlot(Slot::first);
        waitFor(session, [&] { return view.openingReady(); }, present);
        view.shell_.update();
    }

    if (!fullRun) settingsClick("#motion");
    if (pending) {
        click("#life-toggle");
        waitFor(session, [&] { return session.liveSnapshot()->terminal && session.lifeResolution() &&
            session.lifeResolution()->ready; }, present);
        click("[data-op=life-continue]");
    } else {
        require(session.advanceTarget() == end && session.advanceLive(end), "Could not advance Live to the outcome boundary");
    }
    waitFor(session, [&] { return session.liveSnapshot()->terminal && view.shownOutcome_.has_value(); }, present);
    const auto endingDigest = session.liveDigest();
    require(session.liveSnapshot()->outcome == projected && !view.outcomeProjected_ &&
        session.replayDigest(end) == endingDigest && session.journalDigest() == baseJournal &&
        view.shell_.hasUnsavedProgress(), "Confirmed outcome differs from the forecast or authoritative replay");
    require(control("#outcome-title").GetInnerRML() ==
        (projected->reason == RunEndReason::tenuresExhausted ? "Dynasty Complete" : "Game Over"),
        "Confirmed outcome had the wrong title");
    require(control("#outcome-dialog").IsClassSet("emphasis") != reduced(),
        "Outcome emphasis did not respect Motion");
    if (projected->reason == RunEndReason::tenuresExhausted)
        require(control("#run-tenure-count").GetInnerRML() == "Tenures 0/10" &&
            control("#run-best").GetInnerRML().starts_with("10 used"), "Final tenure was not counted");
    present("n04n-04-run-end");
    tap("#outcome-browse");
    readyAt(end);
    key(SDLK_LEFT);
    readyAt(end - 1);
    require(session.displayed()->second < session.liveSnapshot()->second &&
        !session.submit({"vassalRerollCandidates", {}, {}}), "Ended history allowed an action");
    if (projected->reason == RunEndReason::tenuresExhausted)
        require(control("#run-tenure-count").GetInnerRML() == "Tenures 1/10" &&
            control("#run-best").GetInnerRML().starts_with("9 used"), "Past tenure count did not restore");
    view.document_->Focus(false);
    pointer(SDL_EVENT_MOUSE_MOTION, {2, 2});
    present("n04n-05-history");

    click("#run-outcome");
    click("#outcome-new");
    require(view.dialog_ && view.shownOutcome_, "New Game did not ask for confirmation");
    present("n04n-06-restart-confirmation");
    key(SDLK_ESCAPE);
    require(view.shownOutcome_ && !view.dialog_ && session.liveDigest() == endingDigest &&
        session.journalDigest() == baseJournal && fileDigest(Slot::first) == baseSave,
        "Outcome browsing or cancelling restart changed the save or journal");
    click("#outcome-new");
    control("#dialog-confirm").Focus(true);
    key(SDLK_RETURN);
    present("n07f-08-restart-slots");
    require(view.shell_.screen() == Screen::newGame && session.liveDigest() == endingDigest,
        "Restart left the ended run before a slot was chosen");
    key(SDLK_ESCAPE);
    present(nullptr);
    require(view.shownOutcome_ && view.shell_.screen() == Screen::game,
        "Back did not return to the ended run");
    click("#outcome-new");
    click("#dialog-confirm");
    click("[data-op=slot][data-id='2']", true);
    waitFor(session, [&] { return view.openingReady() && session.liveSnapshot() && !session.liveSnapshot()->terminal; }, present);
    view.shell_.update();
    require(!view.shownOutcome_ && !session.previewing() && session.liveSnapshot()->second == 0 &&
        session.liveSnapshot()->tenuresRemaining == 10 && !session.actionCount(),
        "Confirmed New Game did not create a fresh run");
    require(sim::state_digest(readNativeSave(store.path(Slot::first)).live) == endingDigest &&
        sim::state_digest(readNativeSave(store.path(Slot::second)).live) == session.liveDigest(),
        "Restart did not preserve the ending and the new run in their selected slots");
    std::printf("Run smoke passed: %s, year %llu, second %llu, replay/save/journal checks, confirmed restart.\n",
        terminalText(projected->reason), static_cast<unsigned long long>(projected->year),
        static_cast<unsigned long long>(end));
}

void runSmoke(Session& session, View& view, const SmokeFrame& frame, const SaveSlots& store)
{
    InteractionProbe{view, frame}.run(session, store);
}

void InteractionProbe::timeInspection(Session& session)
{
    waitFor(session, [&] { return view.openingReady() && view.terrainReady(); }, present);
    require(session.tenures().size() >= 2, "Time inspection needs the two-tenure fixture");
    const auto frame = view.bounds("layout-frame");
    const auto map = view.bounds("map");
    require(std::abs(frame.w * 1080.f / 2424.f - frame.h) <= 1.f && map.w >= frame.w * .98f,
        "Native playfield did not use the fitted full-width atlas");
    auto& pad = control("#dock-settlement");
    const auto padCenter = center(pad);
    pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, padCenter, true);
    present("n07b-pad-pressed");
    require(pad.IsPseudoClassSet("active") && !view.settlementScreen_,
        "The dock did not show press feedback before activation");
    pointer(SDL_EVENT_MOUSE_MOTION, {1, 1}, true);
    pointer(SDL_EVENT_MOUSE_BUTTON_UP, {1, 1}, true);
    present("n07b-wheel-hold");
    const auto live = session.liveSnapshot()->second;
    const auto journal = session.journalDigest();
    const auto verifySeek = [&](Second target) {
        require(session.requested() == target, "Time control selected the wrong second");
        waitFor(session, [&] { return session.previewReady(); }, [&](const char*) {
            present(nullptr);
            if (session.previewReady())
                require(view.calendarShown_ == target && view.revision_ == session.viewRevision() &&
                    (!view.overlayVisible_ || view.overlayRevision_ == session.viewRevision()),
                    "A restored second did not reach the frame's calendar and atlas overlay");
        });
        require(session.displayed()->second == target && session.displayedDigest() == session.replayDigest(target),
            "Time inspection differs from authoritative replay");
    };
    const auto wheel = [&](const char* id, bool clockwise, bool touch) {
        const auto at = center(control(id));
        const auto radius = view.bounds(id + 1).w *
            (std::string_view(id) == "#graph-sun" ? .42f : .29f);
        const SDL_FPoint top{at.x, at.y - radius};
        const SDL_FPoint side{at.x + (clockwise ? radius : -radius), at.y};
        const SDL_FPoint bottom{at.x, at.y + radius};
        if (touch) {
            finger(SDL_EVENT_FINGER_DOWN, 1, top);
            finger(SDL_EVENT_FINGER_MOTION, 1, side);
            finger(SDL_EVENT_FINGER_MOTION, 1, bottom);
            finger(SDL_EVENT_FINGER_UP, 1, bottom);
        } else {
            pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, top);
            pointer(SDL_EVENT_MOUSE_MOTION, side);
            pointer(SDL_EVENT_MOUSE_BUTTON_UP, side);
        }
    };
    const auto steps = session.calendarSteps();
    const auto sunTarget = live + (steps[3] + 2) / 4;
    wheel("#graph-sun", true, false);
    verifySeek(sunTarget);
    const auto moonTarget = sunTarget - steps[1] / 2;
    wheel("#graph-moon", false, true);
    verifySeek(moonTarget);
    require(!session.playbackRate() && !session.followingForecast(), "Calendar scrub did not put transport on Hold");
    const auto phaseTarget = moonTarget + steps[1] / moonPhases.size();
    key(SDLK_RIGHT);
    verifySeek(phaseTarget);
    click("#graph-moon-reference");
    require(view.moonReport_ && view.selectedPhase_ == view.activePhase_ &&
        control("#graph-moon-reading").GetInnerRML().find("Current Moon") != std::string::npos,
        "Moon reference did not open at the displayed phase");
    click("#moon-death", true);
    const auto death = control("#graph-moon-reading").GetInnerRML();
    require(death.find("Food rotted") != std::string::npos && death.find("Previous Moon") != std::string::npos,
        "Death reference did not show its totals");
    present("n04s-01-moon-reference");
    key(SDLK_ESCAPE);
    click("#live");
    require(session.journalDigest() == journal, "Read-only inspection wrote a journal entry");

    if (view.graphScope_ != civilizationScope) click("#graph-scope");
    const auto selected = [&](const char* id) { return control(id).IsClassSet("on"); };
    for (const auto& [id, series, image] : {
            std::tuple{"#graph-chaos", Series::pressure, "n07g-civilization-chaos"},
            std::tuple{"#graph-stock", Series::currency, "n07g-civilization-resources"},
            std::tuple{"#graph-people", Series::totalResidents, "n07g-civilization-population"}}) {
        click(id, true);
        require(std::ranges::find(view.activeSeries_, GraphLine{series}) != view.activeSeries_.end() && selected(id) &&
            selected("#graph-chaos") + selected("#graph-stock") + selected("#graph-people") == 1,
            "Graph tabs did not activate exactly one fixed basket");
        const auto target = control(id).GetBox().GetSize(Rml::BoxArea::Border);
        require(target.x >= 110.f * view.density_ - 1.f && target.y >= 34.f * view.density_ - 1.f,
            "Graph tab touch target shrank");
        click(selected("#graph-chaos") ? "#graph-stock" : "#graph-chaos", true);
        require(!selected(id), "The larger graph tab target did not switch categories");
        click((std::string(id) + " .graph-tab-face").c_str(), true);
        require(selected(id), "The visible graph tab did not activate its category");
        present(image);
    }
    selectCapital(session, view.selection_);
    present(nullptr);
    require(view.graphScope_ != civilizationScope && selected("#graph-people"), "Changing scope changed the selected tab");
    present("n07g-region-population");
    const auto overlap = [&] {
        const auto area = view.plot();
        for (std::size_t i = 0; i < view.graphTraceCount_; ++i) {
            const auto& points = view.graphTraces_[i].current;
            for (std::size_t j = i + 1; j < view.graphTraceCount_; ++j) {
                const auto& other = view.graphTraces_[j].current;
                for (std::size_t p = 0; p < std::min(points.size(), other.size()); ++p) {
                    const auto point = points[p];
                    if (point.x < area.x + 10 || point.x >= area.x + area.w - 2 ||
                        std::abs(point.x - view.xAt(live)) < 6 || view.eventAt(point) || view.lifeEventAt(point))
                        continue;
                    if (point.x == other[p].x && point.y == other[p].y) return std::optional(point);
                }
            }
        }
        return std::optional<SDL_FPoint>{};
    }();
    require(overlap.has_value(), "Population fixture has no visible overlapping lines");
    pointer(SDL_EVENT_MOUSE_MOTION, *overlap);
    present("n07g-key-hover");
    require(!session.previewing() && view.readingLine_, "Line hover affected time or left the key blank");
    const auto hoveredLine = view.readingLine_;
    finger(SDL_EVENT_FINGER_DOWN, 1, *overlap);
    finger(SDL_EVENT_FINGER_UP, 1, *overlap);
    verifySeek(view.secondAt(overlap->x));
    require(view.readingLine_ != hoveredLine, "Touch did not cycle the overlapping graph lines");
    present("n07g-key-tap-and-scrub");
    click("#live");
    const auto reading = view.readingLine_;
    control("#graph-label-one").Focus(true);
    key(SDLK_RIGHT);
    present(nullptr);
    require(view.readingLine_ != reading && !session.previewing(), "Keyboard did not change the graph key independently of time");
    click("#graph-label-one", true);
    require(view.seriesHelp_ == view.readingLine_, "The selected key did not open its reading");
    present("n07g-series-help");
    key(SDLK_ESCAPE);
    const auto graphScope = view.graphScope_;
    click("#graph-stock", true);
    const auto& stock = session.displayed()->regions[graphScope - 1].stock;
    require(view.graphScope_ == graphScope && std::ranges::all_of(view.activeSeries_,
        [&](GraphLine line) { return line.stock && std::ranges::find(stock, line.stock, &timegraph::StockAmount::type) != stock.end(); }),
        "Regional Resources did not show the installed Stock types");
    PlotSample sample;
    require(session.readPlot(session.generation(), graphScope, live, std::span(&sample, 1)) == 1,
        "Could not read the live second's regional summary");
    for (const auto& held : stock)
        if (held.type) require(sample.value({Series::food, held.type}) == held.amount,
            "Regional Stock summary disagreed with the live reading");
    present("n07g-region-resources");
    click("#graph-chaos");
    require(view.graphScope_ == graphScope && view.activeSeries_.size() == 3, "Regional Chaos lost its fixed basket");
    present("n07g-region-chaos");
    click("#graph-people");

    click("#graph-tenure", true);
    const auto current = session.tenures().back().id;
    require(view.tenureId_ == current && view.graphWindow_.first == session.tenures().back().first,
        "Graph did not focus the current Vassal tenure");
    click("#graph-tenure-prev");
    const auto& first = session.tenures().front();
    verifySeek(first.first);
    require(view.tenureId_ == first.id && !first.events.empty(), "Previous tenure or persisted events are missing");
    const auto pin = first.events.front().second;
    pointer(SDL_EVENT_MOUSE_MOTION, {view.xAt(pin), view.plot().y + 4});
    present(nullptr);
    require(view.currentReadout_.find(first.events.front().label) != std::string::npos,
        "Focused tenure pin did not show the persisted event label");
    present("n04s-04-tenure");
    const auto area = view.plot();
    const SDL_FPoint end{area.x + area.w - 2, area.y + area.h - 3};
    const auto endSecond = view.secondAt(end.x);
    pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, end);
    pointer(SDL_EVENT_MOUSE_BUTTON_UP, end);
    verifySeek(endSecond);
    const SDL_FPoint event{view.xAt(pin), area.y + 4};
    pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, event);
    pointer(SDL_EVENT_MOUSE_BUTTON_UP, event);
    verifySeek(pin);
    click("#graph-tenure-next", true);
    require(view.tenureId_ == current && session.displayed()->second == live && !session.previewing(),
        "Next tenure did not return to the committed boundary");

    const auto generation = session.generation();
    wheel("#graph-sun", true, false); // Put a restore in flight, then cancel it via Back to Live.
    click("#live");
    present("n07b-present");
    const auto& choices = session.liveSnapshot()->choices;
    const auto decision = std::ranges::find(choices, Decision::commission, &Choice::kind);
    require(decision != choices.end() && session.choose(*decision), "Focused fixture could not select a Commission");
    waitFor(session, [&] { return !session.busy() && session.generation() != generation &&
        session.chart().through && *session.chart().through > live; }, present);
    require(view.tenureId_ == current && !session.previewing() && session.displayed()->second == live &&
        session.displayedDigest() == session.replayDigest(live) && session.journalDigest() != journal,
        "A change of generation lost the focus, journal decision or committed snapshot");
    key(SDLK_HOME);
    click("#graph-tenure");
    require(!view.tenureId_ && view.graphWindow_.first == session.chart().start, "Full timeline did not return");
    present("n04s-05-timeline");
    require(!view.audio_.enabled() && !view.audio_.available(), "Timeline audio must start off");
    click("#graph-audio");
    require(view.audio_.enabled() && view.audio_.available() && !view.audio_.playing(), "Audio should prepare silently on Hold");
    lever(1);
    waitFor(session, [&] { return session.previewReady() && view.audio_.playing(); }, present);
    auto soundEvent = SDL_Event{};
    soundEvent.type = SDL_EVENT_AUDIO_DEVICE_REMOVED;
    soundEvent.adevice.which = view.audio_.device();
    require(view.input(soundEvent) && !view.audio_.playing() && !view.audio_.available(),
        "Removing the audio device retained its stream");
    soundEvent.type = SDL_EVENT_AUDIO_DEVICE_ADDED;
    require(view.input(soundEvent) && view.audio_.available(), "Audio did not recover on device add");
    lever(-1);
    waitFor(session, [&] { return view.audio_.playing() && session.playbackRate() == -1; }, present);
    lever(0);
    require(!view.audio_.playing(), "Hold left timeline sound playing");
    lever(1);
    waitFor(session, [&] { return session.previewReady() && view.audio_.playing(); }, present);
    click("#save-game");
    require(!view.audio_.playing() && view.shell_.screen() == Screen::save, "Menu did not silence timeline sound");
    key(SDLK_ESCAPE);
    present(nullptr);
    click("[data-op=resume]");
    click("#graph-audio");
    require(!view.audio_.enabled() && !view.audio_.available(), "Sound Off retained the device stream");
    std::puts("Time inspection smoke passed: Sun/Moon drag, reverse and Hold, Moon totals, series and legend, tenure replay, audio lifecycle.");
}

void timeInspectionSmoke(Session& session, View& view, const SmokeFrame& frame)
{
    InteractionProbe{view, frame}.timeInspection(session);
}

void saveSmoke(const Launch& launch, const std::filesystem::path& directory)
{
    SaveSlots store(directory);
    for (auto slot : slots) std::filesystem::remove(store.path(slot));
    Diagnostics diagnostics;
    diagnostics.start(directory);
    Session session;
    Selection selection;
    Shell shell(session, selection, store, true, &diagnostics);
    shell.open(launch);
    smoke(session, selection, {});
    const auto digest = session.displayedDigest();
    const auto live = session.liveSnapshot()->second;
    const auto count = session.actionCount();
    const auto generation = session.generation();
    require(session.scrub(live + 1), "Could not enter preview before saving");
    waitFor(session, [&] { return session.previewReady(); }, {});
    require(session.displayedDigest() != digest, "Save test requires a distinct preview");
    const auto previewDigest = session.displayedDigest();
    shell.show(Screen::save);
    shell.selectSlot(Slot::first);
    require(shell.screen() == Screen::game, "Manual save failed");
    shell.show(Screen::save);
    shell.selectSlot(Slot::first);
    require(shell.overwrite() == Slot::first && shell.screen() == Screen::save, "Overwrite confirmation missing");
    shell.confirmOverwrite();
    require(shell.screen() == Screen::game, "Atomic overwrite failed");
    const auto manual = store.inspect(Slot::first).metadata;
    require(manual && manual->regions == 20 && manual->second == live &&
        manual->year == session.liveSnapshot()->year && !manual->savedAt.empty() && !manual->version.empty(),
        "Manual metadata does not describe the live state");
    session.suspend();
    require(session.suspended() && !session.coverage() && session.displayedDigest() == previewDigest,
        "Suspend did not pause forecast or retain the held frame");
    require(shell.autosave(), "Background autosave failed");
    session.resume();
    waitFor(session, [&] { return session.previewReady() && !session.previousPreview(); }, {});
    require(session.generation() > generation && session.liveDigest() == digest && session.displayedDigest() == previewDigest,
        "Resume changed the live or held state");

    const auto verifyReopened = [&] {
        waitFor(session, [&] { return session.liveSnapshot() && !session.opening(); }, {});
        shell.update();
        require(!shell.hasUnsavedProgress(), "The reopened save was marked unsaved");
        require(session.liveSnapshot()->second == live && session.actionCount() == count &&
            session.displayedDigest() == digest && session.replayDigest(live) == digest, "Loaded state differs from live digest");
        require(session.chart().through && *session.chart().through > live, "Load did not restart the forecast");
    };
    require(shell.returnToTitle(), "Could not return to title");
    shell.show(Screen::load);
    shell.selectSlot(Slot::first);
    verifyReopened();
    require(shell.returnToTitle(), "Could not return to title after load");
    shell.continueGame();
    verifyReopened();

    const auto contents = [](const std::filesystem::path& path) {
        return readAsset(reinterpret_cast<const char*>(path.u8string().c_str()));
    };
    const auto manualPath = store.path(Slot::first);
    const auto original = contents(manualPath);
    const auto backup = directory / "private-n05f-backup.save";
    shell.exportFile(backup.string());
    require(shell.message() == "Backup exported." && std::filesystem::remove(manualPath),
        "Could not export and delete the original slot");
    require(shell.returnToTitle(), "Could not return to title for backup restore");
    shell.show(Screen::load);
    const auto import = [&](const auto& path) {
        shell.importFile(path.string());
        waitFor(session, [&] {
            shell.update();
            return shell.messageError() || shell.screen() == Screen::import;
        }, {});
    };
    import(backup);
    require(shell.screen() == Screen::import, "Could not validate the native backup");
    shell.selectSlot(Slot::third);
    require(shell.screen() == Screen::load && !std::filesystem::exists(manualPath),
        "Could not restore to a different slot");
    shell.selectSlot(Slot::third);
    verifyReopened();
    const auto portable = contents(backup);
    require(portable.substr(portable.find('\n')) == original.substr(original.find('\n')),
        "The backup did not preserve the complete journal and digest");
    require(shell.returnToTitle(), "Could not return to title after backup restore");
    shell.show(Screen::load);

    const auto target = store.path(Slot::third);
    const auto restored = contents(target);
    const auto invalid = directory / "private-n05f-invalid.json";
    auto wrongChecksum = restored;
    constexpr std::string_view checksumField = "\"sha256\":\"";
    const auto checksumStart = wrongChecksum.find(checksumField);
    require(checksumStart != std::string::npos, "Save checksum is missing");
    const auto checksum = checksumStart + checksumField.size();
    wrongChecksum.at(checksum) = wrongChecksum.at(checksum) == '0' ? '1' : '0';
    for (const auto& [data, expected] : {
             std::pair{restored.substr(0, restored.size() / 2), "Corrupt save data"},
             std::pair{wrongChecksum, "Corrupt save data"},
             std::pair{std::string{}, "Save file is empty"},
             std::pair{std::string{"{\"format\":\"some-other-game\"}"}, "Unrecognized save format"}}) {
        std::ofstream(invalid, std::ios::binary) << data;
        import(invalid);
        require(shell.screen() == Screen::load && shell.message().find(expected) != std::string::npos,
            "Invalid import did not give the expected message");
        require(contents(target) == restored, "An invalid import changed the restored slot");
    }
#if defined(_WIN32)
    import(backup);
    require(shell.screen() == Screen::import, "Could not validate backup for read-only destination");
    constexpr auto writeBits = std::filesystem::perms::owner_write | std::filesystem::perms::group_write |
        std::filesystem::perms::others_write;
    shell.selectSlot(Slot::third);
    require(shell.overwrite() == Slot::third, "Could not confirm overwrite for a read-only slot");
    std::filesystem::permissions(target, writeBits, std::filesystem::perm_options::remove);
    shell.confirmOverwrite();
    std::filesystem::permissions(target, writeBits, std::filesystem::perm_options::add);
    require(shell.screen() == Screen::import && shell.messageError() &&
        shell.message().starts_with("Could not write the imported save.") && contents(target) == restored,
        "Failed import overwrite did not preserve the read-only slot");
#endif

    auto bytes = original;
    const auto version = bytes.find("\"saveVersion\":1");
    require(version != std::string::npos, "Save version stamp is missing");
    bytes[version + std::string_view("\"saveVersion\":").size()] = '2';
    std::ofstream(store.path(Slot::second), std::ios::binary) << bytes;
    bytes[version + std::string_view("\"saveVersion\":").size()] = '1';
    bytes.back() = '!';
    std::ofstream(store.path(Slot::third), std::ios::binary) << bytes;
    for (const auto& [slot, expected] : {std::pair{Slot::second, "Incompatible save version"},
                                       std::pair{Slot::third, "Corrupt save data"}}) {
        require(store.inspect(slot).error == expected, "Slot list did not report the expected error");
        session.close();
        shell.open(Launch{.save = store.path(slot), .nativeSave = true});
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (session.busy() && std::chrono::steady_clock::now() < deadline) {
            shell.update();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        require(shell.screen() == Screen::game && shell.openingFailed() &&
            session.error().find(expected) != std::string::npos && !session.liveSnapshot(),
            "Invalid save did not offer opening recovery");
    }
    shell.open(launch);
    waitFor(session, [&] { return !session.opening(); }, {});
    Shell unableToSave(session, selection, SaveSlots(target));
    unableToSave.show(Screen::save);
    unableToSave.selectSlot(Slot::first);
    if (unableToSave.overwrite()) unableToSave.confirmOverwrite();
    require(unableToSave.screen() == Screen::save && unableToSave.messageError() && session.liveSnapshot(),
        "Failed save lost the run or hid its error");
    std::filesystem::path latestLog;
    for (const auto& file : std::filesystem::directory_iterator(directory / "diagnostics")) {
        if (file.path().extension() == ".log" && file.path() > latestLog) latestLog = file.path();
    }
    require(!latestLog.empty(), "Save diagnostics did not create a log");
    std::ifstream logFile(latestLog, std::ios::binary);
    const std::string log(std::istreambuf_iterator<char>{logFile}, {});
    std::size_t importErrors{};
    constexpr std::string_view importError = "Could not read or replay an imported save";
    for (auto pos = log.find(importError); pos != std::string::npos; pos = log.find(importError, pos + importError.size()))
        ++importErrors;
    require(importErrors >= 4 && log.find("private-n05f") == std::string::npos &&
        log.find(directory.string()) == std::string::npos, "Diagnostics omitted failures or exposed save paths");
#if defined(_WIN32)
    require(log.find("Could not write the imported save to <manual slot>") != std::string::npos,
        "Diagnostics omitted the read-only destination failure");
#endif
    std::puts("Native save slots passed: live digest, overwrite, load, autosave, continue, suspend/resume, "
        "backup restore, invalid files, write failure and path-free diagnostics");
}

}
