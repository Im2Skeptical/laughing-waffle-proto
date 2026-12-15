#include "connected_view.hpp"
#include "connected_markup.hpp"
#include "sdl_rml_renderer.hpp"

#include <RmlUi/Core/ElementText.h>
#include <RmlUi/Core/ElementUtilities.h>
#include <RmlUi/Core/Transform.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace waffle::connected {
namespace {

constexpr std::array recapDigits{"recap-clock-year", "recap-clock-moon", "recap-clock-phase"};
constexpr std::array outcomeDigits{"outcome-clock-year", "outcome-clock-moon", "outcome-clock-phase"};
constexpr double sweepStart = 180, sweepEnd = 1900, liftMs = 85;
constexpr double turn = 2 * std::numbers::pi;

auto calendarDigits(const CalendarPassage& span, Second second)
{
    const auto elapsed = span.outcomeYear && second ? second - 1 : second;
    const auto phase = span.moon / moonPhases.size();
    return std::array<Second, 3>{
        span.outcomeYear && second == span.end ? *span.outcomeYear : elapsed / span.year,
        elapsed % span.year / span.moon, (span.outcomeYear ? elapsed : elapsed % span.year) % span.moon / phase};
}

double visibleTurns(double turns, double maximum)
{
    return turns <= 0 ? 0 : std::clamp(std::floor(turns), 1., maximum) + std::fmod(turns, 1.);
}

void shift(Rml::Element& element, double dp)
{
    if (dp == 0) element.RemoveProperty("transform");
    else element.SetProperty(Rml::PropertyId::Transform,
        Rml::Transform::MakeProperty({Rml::Transforms::TranslateY(static_cast<float>(dp), Rml::Unit::DP)}));
}

double angleAt(SDL_FRect face, SDL_FPoint point)
{
    return std::atan2(point.y - face.y - face.h * .5f, point.x - face.x - face.w * .5f);
}

void visible(Rml::Element& node, bool show, const char* display = "block")
{
    node.SetProperty("display", show ? display : "none");
}

// Draw the small information stud on top of the moving calendar texture.
// It shares the hub's hit area and stays upright as both wheels turn.
void drawPhaseHint(SDL_Renderer* renderer, SDL_FPoint at, float radius, bool highlighted)
{
    constexpr int sides = 16;
    constexpr SDL_FColor ink{.12f, .07f, .03f, 1.f};
    const SDL_FColor brass = highlighted ? SDL_FColor{1.f, .95f, .72f, 1.f} : SDL_FColor{1.f, .8f, .43f, 1.f};
    std::array<SDL_Vertex, sides * 6 + 18> mesh{};
    int count = 0;
    const auto point = [&](float x, float y, SDL_FColor colour) {
        return SDL_Vertex{{at.x + x * radius, at.y + y * radius}, colour, {}};
    };
    const auto disc = [&](float r, SDL_FColor colour) {
        auto last = point(r, 0, colour);
        for (int i = 1; i <= sides; ++i) {
            const auto theta = turn * i / sides;
            mesh[count++] = point(0, 0, colour);
            mesh[count++] = last;
            last = point(r * static_cast<float>(std::cos(theta)), r * static_cast<float>(std::sin(theta)), colour);
            mesh[count++] = last;
        }
    };
    const auto stroke = [&](float halfWidth, float top, float bottom) {
        const auto a = point(-halfWidth, top, ink), b = point(halfWidth, top, ink);
        const auto c = point(halfWidth, bottom, ink), d = point(-halfWidth, bottom, ink);
        for (const auto& vertex : {a, b, c, a, c, d}) mesh[count++] = vertex;
    };
    disc(1.f, ink);
    disc(.86f, brass);
    stroke(.14f, -.59f, -.33f);
    stroke(.13f, -.16f, .40f);
    stroke(.30f, .38f, .54f);
    SDL_RenderGeometry(renderer, nullptr, mesh.data(), count, nullptr, 0);
}

void drawRecapTicks(SDL_Renderer* renderer, SDL_FRect face)
{
    constexpr int count = 48;
    const SDL_FPoint centre{face.x + face.w * .5f, face.y + face.h * .5f};
    const auto point = [&](double angle, float radius) {
        const auto distance = face.w * radius / 332.f;
        return SDL_FPoint{centre.x + distance * static_cast<float>(std::cos(angle)),
            centre.y + distance * static_cast<float>(std::sin(angle))};
    };
    std::array<SDL_FPoint, count + 1> rim;
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 139, 112, 73, 210);
    for (int i = 0; i <= count; ++i) rim[i] = point(turn * i / count, 174);
    SDL_RenderLines(renderer, rim.data(), static_cast<int>(rim.size()));
    SDL_SetRenderDrawColor(renderer, 195, 164, 105, 150);
    for (int i = 0; i <= count; ++i) rim[i] = point(turn * i / count, 182);
    SDL_RenderLines(renderer, rim.data(), static_cast<int>(rim.size()));
    for (int i = 0; i < count; ++i) {
        const auto angle = turn * i / count;
        const auto inner = point(angle, i % 4 == 0 ? 174.f : 179.f);
        const auto outer = point(angle, 185.f);
        SDL_RenderLine(renderer, inner.x, inner.y, outer.x, outer.y);
    }
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
}

}

CalendarPose sampleCalendarPassage(const CalendarPassage& span, Uint64 elapsedMs)
{
    CalendarPose pose;
    const auto t = static_cast<double>(elapsedMs);
    if (t < sweepStart) pose.recoil = -.035 * std::sin(t / sweepStart * std::numbers::pi);
    else if (t < sweepEnd) {
        const auto p = (t - sweepStart) / (sweepEnd - sweepStart);
        pose.progress = p * p * (3 - 2 * p);
    } else {
        pose.progress = 1;
        pose.locked = elapsedMs >= passageDurationMs;
        const auto p = std::min(1., (t - sweepEnd) / (passageDurationMs - sweepEnd));
        pose.recoil = .045 * std::sin(3 * std::numbers::pi * p) * (1 - p) * (1 - p);
    }

    const auto duration = span.end - span.start;
    const auto elapsed = duration * pose.progress;
    pose.second = span.start + elapsed;
    const auto second = static_cast<Second>(std::floor(pose.second));
    const auto lunarTime = [](double second) { return std::max(0., second - 1.); };
    const auto moonStart = lunarTime(static_cast<double>(span.start));
    const auto moonElapsed = lunarTime(pose.second) - moonStart;
    const auto moonSpan = lunarTime(static_cast<double>(span.end)) - moonStart;
    pose.sunTurns = static_cast<double>(span.start % span.year) / span.year - .65 * pose.recoil / turn +
        (span.outcomeYear ? visibleTurns(static_cast<double>(duration) / span.year, 1) * pose.progress : elapsed / span.year);
    pose.moonTurns = std::fmod(moonStart, span.moon) / span.moon + pose.recoil / turn +
        (span.outcomeYear ? visibleTurns(moonSpan / span.moon, 2) * pose.progress : moonElapsed / span.moon);
    const auto orbit = pose.moonTurns - std::floor(pose.moonTurns);
    pose.moonPhase = static_cast<std::size_t>(std::floor(orbit * moonPhases.size() + 1e-9)) % moonPhases.size();
    pose.digits = calendarDigits(span, second);

    if (!duration || second <= span.start || t >= sweepEnd + liftMs) return pose;
    const auto offset = span.outcomeYear ? Second{1} : Second{0};
    const auto bucketSecond = second - offset;
    const auto yearEdge = bucketSecond - bucketSecond % span.year;
    const auto moonEdge = bucketSecond - (bucketSecond - yearEdge) % span.moon;
    const auto phaseEdge = bucketSecond - (span.outcomeYear ? bucketSecond : bucketSecond - moonEdge) %
        (span.moon / moonPhases.size());
    const std::array edges{yearEdge + offset, moonEdge + offset, phaseEdge + offset};
    for (std::size_t i = 0; i < edges.size(); ++i) {
        auto edge = edges[i];
        if (i == 0 && span.outcomeYear && second == span.end && pose.digits[0] != bucketSecond / span.year)
            edge = span.end;
        if (edge <= span.start || calendarDigits(span, edge - 1)[i] == pose.digits[i]) continue;
        // Invert smoothstep to locate the most recent bucket change even when a
        // frame skipped across several buckets. The lift remains wall-clock sized.
        const auto fraction = static_cast<double>(edge - span.start) / duration;
        const auto p = .5 - std::sin(std::asin(1 - 2 * fraction) / 3);
        const auto tick = sweepStart + p * (sweepEnd - sweepStart);
        pose.lift[i] = 4.f * static_cast<float>(std::clamp(1 - (t - tick) / liftMs, 0., 1.));
    }
    return pose;
}

void View::updatePassage(std::optional<PassagePlayback>& passage, bool projected)
{
    if (!passage || passage->pose.locked) return;
    const auto now = animationNow();
    if (!passage->started) passage->started = now;
    const auto elapsed = reduced_ ? passageDurationMs : now - *passage->started;
    const auto pose = sampleCalendarPassage(passage->span, elapsed);
    auto& tiles = element(projected ? "outcome-clock-readings" : "recap-clock-readings");
    if (tiles.IsClassSet("clock-locked") != pose.locked) tiles.SetClass("clock-locked", pose.locked);
    if (!passage->initialized || passage->pose.recoil != pose.recoil) shift(tiles, pose.recoil * 6);
    const auto& ids = projected ? outcomeDigits : recapDigits;
    for (std::size_t i = 0; i < ids.size(); ++i) {
        auto& leaf = element(ids[i]);
        if (!passage->initialized || passage->pose.lift[i] != pose.lift[i]) shift(leaf, -pose.lift[i] * .5);
    }
    passage->pose = pose;
    passage->initialized = true;
}

void View::layoutPassageDigits(PassagePlayback& passage, bool projected)
{
    const auto& ids = projected ? outcomeDigits : recapDigits;
    for (std::size_t i = 0; i < ids.size(); ++i) {
        auto& leaf = element(ids[i]);
        auto& text = *static_cast<Rml::ElementText*>(leaf.GetChild(0));
        const auto& lines = text.GetLines();
        const auto font = text.GetFontFaceHandle();
        if (!font || lines.empty()) continue;
        const bool changed = passage.shownDigits[i] != passage.pose.digits[i];
        if (changed) {
            text.SuppressAutoLayout();
            text.SetText(std::to_string(passage.pose.digits[i]));
            passage.shownDigits[i] = passage.pose.digits[i];
        }
        if (changed || passage.digitFonts[i] != font) {
            passage.digitFonts[i] = font;
            passage.digitWidths[i] = Rml::ElementUtilities::GetStringWidth(&text, text.GetText());
        }
        const auto x = std::round((leaf.GetBox().GetSize().x - passage.digitWidths[i]) / 2.f);
        if (lines.size() == 1 && lines.front().text == text.GetText() && lines.front().position.x == x) continue;
        text.ClearLines();
        text.AddLine({x, 0}, text.GetText());
    }
}

void View::drawPassage(const PassagePlayback& passage, bool projected)
{
    auto face = bounds(projected ? "outcome-clock-face" : "recap-clock-face");
    if (face.w <= 0 || face.h <= 0) return;
    const auto& pose = passage.pose;
    face.y += static_cast<float>(pose.recoil * 17.5) * density_;
    if (!projected) {
        // The counters cover the lower arc of the wheel. They are drawn by
        // RmlUi before the animated disk pass, so clip that pass at their top.
        const auto counters = bounds("recap-clock-readings");
        const auto stage = bounds("layout-frame");
        const auto left = static_cast<int>(std::floor(stage.x));
        const auto top = static_cast<int>(std::floor(stage.y));
        const SDL_Rect clip{left, top, static_cast<int>(std::ceil(stage.x + stage.w)) - left,
            static_cast<int>(std::floor(counters.y)) - top};
        SDL_SetRenderClipRect(renderer_, &clip);
        drawRecapTicks(renderer_, face);
    }
    const auto inset = [&](float scale) {
        const auto pad = (1.f - scale) * .5f;
        return SDL_FRect{face.x + face.w * pad, face.y + face.h * pad, face.w * scale, face.h * scale};
    };
    bridge_.DrawCalendarRegion(calendarSprites_[0], face, 360 * std::remainder(pose.sunTurns, 1.));
    bridge_.DrawCalendarRegion(calendarSprites_[1], inset(.67f), 360 * std::remainder(pose.moonTurns, 1.));
    for (std::size_t i = 0; i < moonPhases.size(); ++i) {
        const auto angle = turn * (pose.moonTurns - .25 - static_cast<double>(i) / moonPhases.size());
        auto icon = inset(.115f);
        icon.x += .235f * face.w * static_cast<float>(std::cos(angle));
        icon.y += .235f * face.h * static_cast<float>(std::sin(angle));
        bridge_.DrawCalendarRegion(calendarSprites_[i + 2], icon, 360 * std::remainder(pose.moonTurns - i / 6., 1.));
    }
    bridge_.DrawCalendarRegion(calendarBezel_, inset(.32f));
    bridge_.DrawCalendarRegion(calendarSprites_[pose.moonPhase + 2], inset(.13f));
    if (!projected) SDL_SetRenderClipRect(renderer_, nullptr);
}

void View::refreshCalendar(bool moving)
{
    const auto* viewed = session_.displayed();
    if (!viewed) return;
    const bool regional = viewed->realm.has_value();
    const auto& phases = regional ? regionalMoonPhases : moonPhases;
    if (regionalCalendar_ != regional) {
        regionalCalendar_ = regional;
        calendarShown_.reset();
        moonReportedPhase_.reset();
    }
    if (calendarEnabled_ != moving) {
        calendarEnabled_ = moving;
        for (auto* button : calendarWheels_) {
            if (moving) button->RemoveAttribute("disabled");
            else button->SetAttribute("disabled", "");
        }
    }
    if (calendarShown_ != viewed->second) {
        const bool initialize = !calendarShown_;
        calendarShown_ = viewed->second;
        const auto steps = session_.calendarSteps();
        const auto moonElapsed = viewed->second ? viewed->second - 1 : 0;
        const auto phaseIndex = static_cast<std::size_t>((moonElapsed % steps[1]) / (steps[1] / moonPhases.size()));
        calendarAngles_[0] = 360. * (viewed->seasonWheelTurns - std::floor(viewed->seasonWheelTurns));
        calendarAngles_[1] = 360. * static_cast<double>(moonElapsed % steps[1]) / steps[1];
        if (calendarSeason_ != viewed->season) {
            calendarSeason_ = viewed->season;
            calendarLabels_[0]->SetText(calendarSeason_);
        }
        if (initialize || activePhase_ != phaseIndex) {
            activePhase_ = phaseIndex;
            const auto& phase = phases[phaseIndex];
            calendarLabels_[1]->SetText(phase.name);
        }
    }
    if (!moonReport_ || (moonReportedRevision_ == session_.viewRevision() && moonReportedPhase_ == selectedPhase_)) return;
    moonReportedRevision_ = session_.viewRevision();
    moonReportedPhase_ = selectedPhase_;
    auto& tabs = element("graph-moon-tabs");
    for (std::size_t i = 0; i < moonPhases.size(); ++i) {
        auto& button = *tabs.GetChild(static_cast<int>(i));
        button.SetClass("on", i == selectedPhase_);
        button.SetAttribute("aria-pressed", i == selectedPhase_ ? "true" : "false");
        button.SetInnerRML(std::string(phases[i].name) + (i == activePhase_ ? " •" : ""));
    }
    const auto& phase = phases[selectedPhase_];
    const auto report = session_.moonPhase(selectedPhase_);
    constexpr std::array sources{"Awaiting first result", "Previous Moon", "Current Moon"};
    std::string rml = "<p>" + std::string(phase.rule) + "</p><div class=\"quiet\">" +
        sources[static_cast<std::size_t>(report.source)] + " · Civilization totals</div><div id=\"graph-moon-totals\">";
    for (std::size_t i = 0; i < phase.labels.size() && phase.labels[i]; ++i)
        rml += "<div>" + std::string(phase.labels[i]) + "<strong>" +
            (report.source == PhaseTotals::Source::unresolved ? "—" : markup::number(report.values[i], 2)) + "</strong></div>";
    element("graph-moon-reading").SetInnerRML(rml + "</div>");
}

void View::drawCalendar()
{
    constexpr std::array regionalGlyphs{2u, 1u, 0u, 3u, 4u, 5u};
    const auto glyph = [&](std::size_t phase) { return calendarSprites_[2 + (regionalCalendar_ ? regionalGlyphs[phase] : phase)]; };
    for (const bool moon : {false, true}) {
        const auto face = bounds(*calendarWheels_[moon]);
        const auto pad = 1.f;
        const SDL_FRect artwork{face.x + pad, face.y + pad, face.w - 2 * pad, face.h - 2 * pad};
        bridge_.DrawCalendarRegion(calendarSprites_[moon], artwork, calendarAngles_[moon]);
        if (moon) {
            const auto centre = SDL_FPoint{face.x + face.w * .5f, face.y + face.h * .5f};
            const auto radius = face.w * .35f;
            const auto size = face.w * .17f;
            constexpr auto turn = 2 * std::numbers::pi;
            for (std::size_t i = 0; i < moonPhases.size(); ++i) {
                const auto angle = turn * (calendarAngles_[1] / 360. - .25 - static_cast<double>(i) / moonPhases.size());
                const SDL_FRect phase{centre.x + radius * static_cast<float>(std::cos(angle)) - size * .5f,
                    centre.y + radius * static_cast<float>(std::sin(angle)) - size * .5f, size, size};
                bridge_.DrawCalendarRegion(glyph(i), phase);
            }
            const SDL_FRect bezel{centre.x - face.w * .23f, centre.y - face.h * .23f, face.w * .46f, face.h * .46f};
            // The rendered bezel covers the RmlUi button. Reflect its state
            // in the actual emblem without changing the hub's touch bounds.
            const auto& hub = element("graph-moon-reference");
            const bool pressed = hub.IsPseudoClassSet("active") || hub.IsClassSet("key-down");
            const bool raised = moonReport_ || hub.IsPseudoClassSet("hover") || hub.IsPseudoClassSet("focus-visible");
            const auto half = size * (pressed ? .53f : raised ? .76f : .65f);
            const SDL_FRect icon{centre.x - half, centre.y - half, half * 2, half * 2};
            bridge_.DrawCalendarRegion(calendarBezel_, bezel);
            bridge_.DrawCalendarRegion(glyph(activePhase_), icon);
            drawPhaseHint(renderer_, {centre.x + face.w * .122f, centre.y + face.h * .122f},
                face.w * (pressed ? .069f : .079f), raised);
        }
    }
}

bool View::beginCalendar(SDL_FPoint point)
{
    if (session_.opening() || session_.busy() || !session_.browseThrough()) return false;
    for (const auto moon : {true, false}) {
        auto& wheel = *calendarWheels_[moon];
        const auto face = bounds(wheel);
        if (face.w <= 0 || std::hypot((point.x - face.x) / face.w - .5f,
            (point.y - face.y) / face.h - .5f) > .5f) continue;
        moonDrag_ = moon;
        wheelAngle_ = angleAt(face, point);
        wheelTarget_ = static_cast<double>(session_.requested().value_or(session_.displayed()->second));
        session_.setPlayback(0);
        wheel.Focus();
        wheel.SetClass("dragging", true);
        return true;
    }
    return false;
}

void View::dragCalendar(SDL_FPoint point)
{
    const auto face = bounds(*calendarWheels_[moonDrag_]);
    const auto angle = angleAt(face, point);
    constexpr double turn = 2 * std::numbers::pi;
    const auto delta = std::remainder(angle - wheelAngle_, turn);
    wheelAngle_ = angle;
    moved_ |= std::hypot(point.x - pressed_.x, point.y - pressed_.y) > 3.f * density_;
    const auto cap = session_.browseThrough();
    if (!cap) return;
    const auto steps = session_.calendarSteps();
    wheelTarget_ = std::clamp(wheelTarget_ + delta * steps[moonDrag_ ? 1 : 3] / turn,
        static_cast<double>(session_.chart().start), static_cast<double>(*cap));
    if (!moved_) return;
    const auto target = static_cast<Second>(std::llround(wheelTarget_));
    if (session_.scrub(target)) {
        selection_.destination.reset();
        focusSecond(*session_.requested());
    }
}

void View::releaseCalendar()
{
    calendarWheels_[moonDrag_]->SetClass("dragging", false);
    if (moved_ || longPress_) return;
    const auto face = bounds(*calendarWheels_[moonDrag_]);
    if (!SDL_PointInRectFloat(&pointer_, &face)) return;
    const auto dx = pointer_.x - face.x - face.w * .5f;
    const auto dy = pointer_.y - face.y - face.h * .5f;
    if (moonDrag_ && std::hypot(dx, dy) < face.w * .22f) showMoonReference(!moonReport_);
    else stepCalendar(moonDrag_, dx < 0 ? -1 : 1);
}

void View::stepCalendar(bool moon, int direction)
{
    if (shell_.screen() != Screen::game || !session_.browseThrough() || session_.busy() || session_.opening()) return;
    const auto steps = session_.calendarSteps();
    const auto step = moon ? steps[1] / moonPhases.size() : steps[2];
    const auto second = session_.requested().value_or(session_.displayed()->second);
    const auto target = direction > 0 ? second + step : second - std::min(second, step);
    if (session_.scrub(target)) {
        selection_.destination.reset();
        focusSecond(*session_.requested());
    }
}

bool View::overGraphInspector(SDL_FPoint point) const
{
    const auto id = moonReport_ ? "graph-moon-report" : seriesHelp_ ? "graph-series-help" : nullptr;
    if (!id) return false;
    const auto area = bounds(id);
    return SDL_PointInRectFloat(&point, &area);
}

void View::showMoonReference(bool open)
{
    if (moonReport_ == open) return;
    moonReport_ = open;
    showSeriesHelp({});
    visible(element("graph-moon-report"), open);
    auto& button = element("graph-moon-reference");
    button.SetClass("on", open);
    button.SetAttribute("aria-expanded", open ? "true" : "false");
    if (open) {
        selectedPhase_ = activePhase_;
        moonReportedPhase_.reset();
    } else if (shell_.screen() == Screen::game) element("graph-moon").Focus();
}

}
