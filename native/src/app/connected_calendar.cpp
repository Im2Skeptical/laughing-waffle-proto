#include "connected_view.hpp"
#include "connected_markup.hpp"
#include "sdl_rml_renderer.hpp"

#include <RmlUi/Core/ElementText.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace waffle::connected {
namespace {

double angleAt(SDL_FRect face, SDL_FPoint point)
{
    return std::atan2(point.y - face.y - face.h * .5f, point.x - face.x - face.w * .5f);
}

void visible(Rml::Element& node, bool show, const char* display = "block")
{
    node.SetProperty("display", show ? display : "none");
}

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
            const SDL_FRect icon{centre.x - size * .65f, centre.y - size * .65f, size * 1.3f, size * 1.3f};
            bridge_.DrawCalendarRegion(calendarBezel_, bezel);
            bridge_.DrawCalendarRegion(glyph(activePhase_), icon);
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
