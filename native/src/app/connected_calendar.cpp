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
            const auto& phase = moonPhases[phaseIndex];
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
        button.SetInnerRML(std::string(moonPhases[i].name) + (i == activePhase_ ? " •" : ""));
    }
    const auto& phase = moonPhases[selectedPhase_];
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
    for (const bool moon : {false, true}) {
        const auto face = bounds(*calendarWheels_[moon]);
        const auto pad = 3.f * density_;
        const SDL_FRect artwork{face.x + pad, face.y + pad, face.w - 2 * pad, face.h - 2 * pad};
        bridge_.DrawCalendarRegion(calendarSprites_[moon], artwork, calendarAngles_[moon]);
        if (moon) {
            const SDL_FRect icon{face.x + face.w * .33f, face.y + face.h * .33f, face.w * .34f, face.h * .34f};
            bridge_.DrawCalendarRegion(calendarSprites_[activePhase_ + 2], icon);
        }
    }
}

bool View::beginCalendar(SDL_FPoint point)
{
    if (session_.opening() || session_.busy() || !session_.browseThrough()) return false;
    for (const auto moon : {false, true}) {
        auto& wheel = *calendarWheels_[moon];
        const auto face = bounds(wheel);
        if (!SDL_PointInRectFloat(&point, &face)) continue;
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
    if (moonDrag_ && std::hypot(dx, dy) < face.w * .22f) showGraphInspector(false, !moonReport_);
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
    const auto id = seriesMenu_ ? "graph-choices" : moonReport_ ? "graph-moon-report" :
        seriesHelp_ ? "graph-series-help" : nullptr;
    if (!id) return false;
    const auto area = bounds(id);
    return SDL_PointInRectFloat(&point, &area);
}

void View::showGraphInspector(bool series, bool moon)
{
    if (seriesMenu_ == series && moonReport_ == moon) return;
    const bool calendarChanged = moonReport_ != moon;
    seriesMenu_ = series;
    moonReport_ = moon;
    showSeriesHelp({});
    visible(element("graph-choices"), series);
    visible(element("graph-moon-report"), moon);
    for (const auto& [id, open] : {std::pair{"graph-choose-series", series}, {"graph-moon-reference", moon}}) {
        auto& button = element(id);
        button.SetClass("on", open);
        button.SetAttribute("aria-expanded", open ? "true" : "false");
    }
    if (series) {
        rebuildSeriesMenu();
        seriesDirty_ = true;
    }
    if (moon) {
        selectedPhase_ = activePhase_;
        moonReportedPhase_.reset();
    }
    if (!series && !moon && shell_.screen() == Screen::game)
        element(calendarChanged ? "graph-moon-reference" : "graph-choose-series").Focus();
}

}
