#include "connected_view.hpp"

#include <algorithm>
#include <cmath>

namespace waffle::connected {
namespace {

template<class Tenures>
auto tenureAt(Tenures& tenures, Second second)
{
    auto after = std::ranges::upper_bound(tenures, second, {}, &Tenure::first);
    return after == tenures.begin() ? after : after - 1;
}

}

const Tenure* View::focusedTenure() const
{
    if (!tenureId_ || !session_.liveSnapshot()) return nullptr;
    const auto& tenures = session_.tenures();
    const auto it = std::ranges::find(tenures, *tenureId_, &Tenure::id);
    return it == tenures.end() ? nullptr : &*it;
}

TimeWindow View::focusedBounds() const
{
    const auto* tenure = focusedTenure();
    if (!tenure || graphBounds_.last <= graphBounds_.first) return graphBounds_;
    const auto& chart = session_.chart();
    const auto first = std::clamp(tenure->first, graphBounds_.first, graphBounds_.last - 1);
    auto last = tenure->last.value_or(chart.terminal && chart.through ? *chart.through : graphBounds_.last);
    if (!tenure->last) {
        const auto forecastEnd = std::ranges::upper_bound(chart.tenureEnds, graphLive_);
        if (forecastEnd != chart.tenureEnds.end()) last = *forecastEnd;
    }
    return {first, std::clamp(last, first + 1, graphBounds_.last)};
}

bool View::stepTenure(int direction)
{
    if (!session_.liveSnapshot() || session_.opening() || session_.busy()) return false;
    const auto& tenures = session_.tenures();
    if (tenures.empty()) return false;
    const auto viewed = session_.requested().value_or(session_.displayed()->second);
    auto target = tenureId_ ? std::ranges::find(tenures, *tenureId_, &Tenure::id) : tenureAt(tenures, viewed);
    if (target == tenures.end()) return false;
    if (direction) {
        if ((direction < 0 && target == tenures.begin()) || (direction > 0 && target + 1 == tenures.end())) return false;
        target += direction;
    }
    tenureId_ = target->id;
    graphWindow_ = focusedBounds();
    graphZoomed_ = false;
    hoverSecond_.reset();
    graphPin_.reset();
    session_.setPlayback(0);
    if (direction || viewed < graphWindow_.first || viewed > graphWindow_.last) {
        if (target->first == graphLive_) returnLive();
        else if (session_.scrub(target->first)) selection_.destination.reset();
    }
    return true;
}

void View::refreshTenure(bool moving)
{
    const auto* tenure = focusedTenure();
    const auto* snapshot = session_.displayed();
    bool hasTenures{}, previous{}, next{};
    if (snapshot) {
        const auto& tenures = session_.tenures();
        hasTenures = !tenures.empty();
        if (hasTenures) {
            const auto selected = tenure ? std::ranges::find(tenures, tenure->id, &Tenure::id) :
                tenureAt(tenures, session_.requested().value_or(snapshot->second));
            previous = selected != tenures.begin() && selected != tenures.end();
            next = selected != tenures.end() && selected + 1 != tenures.end();
        }
    }
    auto& focus = *tenureButtons_[0];
    const std::string_view label = tenure ? std::string_view(tenure->label) : "Tenure";
    if (graphTenureLabel_ != label) {
        graphTenureLabel_ = label;
        focus.SetInnerRML(graphTenureLabel_);
        focus.SetClass("on", tenure != nullptr);
        focus.SetAttribute("aria-pressed", tenure ? "true" : "false");
    }
    const std::array enabled{hasTenures, previous, next};
    for (std::size_t i = 0; i < enabled.size(); ++i) {
        auto& button = *tenureButtons_[i];
        const auto disabled = !moving || !enabled[i];
        if (disabled && !button.HasAttribute("disabled")) button.SetAttribute("disabled", "");
        else if (!disabled && button.HasAttribute("disabled")) button.RemoveAttribute("disabled");
    }
}

const LifeMarker* View::lifeEventAt(SDL_FPoint point) const
{
    const auto* tenure = focusedTenure();
    if (!tenure || !session_.chart().through) return nullptr;
    const auto area = plot();
    if (!SDL_PointInRectFloat(&point, &area) || point.y > area.y + (touch_ ? 22.f : 15.f) * density_) return nullptr;
    const LifeMarker* found = nullptr;
    auto distance = (touch_ ? 12.f : 8.f) * density_;
    for (const auto& event : tenure->events) {
        if (event.second < graphWindow_.first || event.second > graphWindow_.last ||
            event.second > *session_.chart().through) continue;
        const auto dx = std::abs(xAt(event.second) - point.x);
        if (dx < distance) {
            found = &event;
            distance = dx;
        }
    }
    return found;
}

}
