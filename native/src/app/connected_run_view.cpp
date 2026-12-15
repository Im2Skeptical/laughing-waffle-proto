#include "connected_view.hpp"
#include "connected_markup.hpp"
#include "sdl_rml_renderer.hpp"

#include <RmlUi/Core/ElementText.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace waffle::connected {
namespace {

using sim::browser::RunEndReason;

struct Ending {
    const char* cause;
    const char* explanation;
};

Ending ending(RunEndReason reason)
{
    switch (reason) {
    case RunEndReason::monsterOverrun:
        return {"Monster overrun",
            "Monster Spawns have taken every player settlement. Supplied defenses can repel them while their Stock lasts. "
            "Reducing Chaos pressure can delay new Monsters."};
    case RunEndReason::territorialLoss:
        return {"All territory lost", "Your civilization no longer controls any settlements."};
    case RunEndReason::tenuresExhausted:
        return {"Tenures exhausted", "Each death or retirement spent one tenure. Your dynasty has no tenures remaining."};
    }
    return {"Civilization lost", "Your civilization reached a loss condition."};
}

// Hold lever (browser time-lever-pixi / time-controls-pixi). The handle
// travels 2%..82% of the track; its normalised position maps to the control
// on a 1.5 power curve, with detents at -1, 0 and +1.
constexpr double leverCurve = 1.5, leverSnap = .07, leverSticky = .5;
constexpr float leverHandle = .16f, leverInset = .02f, leverTravel = .8f;
constexpr std::array leverLocks{-1., 0., 1.};
constexpr std::array leverSteps{-4., -2., -1., 0., 1., 2., 4.};

double leverControl(double norm)
{
    norm = std::clamp(norm, -1., 1.);
    return std::copysign(std::pow(std::abs(norm), leverCurve) * Session::maxPlaybackControl, norm);
}

double leverNorm(double control)
{
    const auto magnitude = std::min(1., std::abs(control) / Session::maxPlaybackControl);
    return std::copysign(std::pow(magnitude, 1. / leverCurve), control);
}

// Detents return the lock's exact control so -1, 0 and +1 are exact rates.
double snappedControl(double norm)
{
    norm = std::clamp(norm, -1., 1.);
    auto control = leverControl(norm);
    auto distance = leverSnap;
    for (const auto lock : leverLocks) {
        const auto gap = std::abs(leverNorm(lock) - norm);
        if (gap <= distance) {
            distance = gap;
            control = lock;
        }
    }
    return control;
}

std::string rateText(double rate)
{
    char text[24];
    std::snprintf(text, sizeof text, "%sx%.1f", rate < 0 ? "-" : "", std::abs(rate));
    return text;
}

void visible(Rml::Element& element, bool show)
{
    element.SetProperty("display", show ? "block" : "none");
}

void disabled(Rml::Element& element, bool value)
{
    if (value == element.HasAttribute("disabled")) return;
    if (value) element.SetAttribute("disabled", "");
    else element.RemoveAttribute("disabled");
}

void pressed(Rml::Element& element, bool value)
{
    if (element.IsClassSet("on") == value && element.HasAttribute("aria-pressed")) return;
    element.SetClass("on", value);
    element.SetAttribute("aria-pressed", value ? "true" : "false");
}

}

void View::resetRun()
{
    showRealmBoard(false);
    hideRunOutcome();
    seenOutcome_.reset();
    runHudKey_.reset();
    runFrameAt_ = 0;
    committedReading_.reset();
    committedFeedback_.clear();
    element("committed-feedback").SetClass("has-feedback", false);
    element("clock").RemoveAttribute("data-help");
    element("prestige-accent").SetInnerRML("");
    showComingDark(false);
}

void View::refreshRealmBoard(const Snapshot* snapshot)
{
    using namespace markup;
    auto& readout = element("realm-prestige");
    const bool regional = snapshot && snapshot->realm.has_value();
    document_->SetClass("regional-stages", regional);
    if (!regional) {
        if (realmOpen_) showRealmBoard(false);
        return;
    }
    std::string tooltip = "Prestige last Moon";
    std::string cards;
    unsigned active = 0;
    for (const auto& entry : *snapshot->realm) {
        if (entry.active) ++active;
        const auto income = "+" + std::to_string(entry.income);
        if (entry.label.empty()) {
            cards += entry.active ? "<div class=\"realm-card realm-empty\">Empty slot</div>" :
                "<div class=\"realm-card realm-empty\">Locked slot</div>";
            continue;
        }
        tooltip += " · " + entry.label + " " + income + (entry.active ? "" : " (Inactive)");
        cards += "<div class=\"realm-card" + std::string(entry.active ? "" : " inactive") + "\">" +
            "<div class=\"mandate-art\" data-mandate=\"" + escape(entry.id) + "\"></div><strong>" + escape(entry.label) + "</strong><p>" +
            escape(entry.rule) + "</p><span class=\"realm-income\">" + income +
            " last Moon</span>" + (entry.active ? "" : "<small>Inactive</small>") + "</div>";
    }
    if (tooltip != prestigeHelp_) readout.SetAttribute("data-help", prestigeHelp_ = std::move(tooltip));
    const auto caption = number(snapshot->prestige) + " Prestige";
    if (readout.GetAttribute<Rml::String>("aria-label", "") != caption) {
        readout.SetAttribute("aria-label", caption);
        readout.SetInnerRML("<span class=\"prestige-value\">" + number(snapshot->prestige) +
            "</span><span class=\"prestige-label\">Prestige</span>");
    }
    if (!realmOpen_) return;
    auto html = "<p class=\"quiet\">" + std::to_string(active) +
        " active slots · Mandates pay Prestige in Rite.</p><div class=\"realm-cards\">" + cards + "</div>";
    if (html != realmMarkup_) element("realm-body").SetInnerRML(realmMarkup_ = std::move(html));
}

void View::showRealmBoard(bool open)
{
    const auto* snapshot = session_.displayed();
    if (open && (!snapshot || !snapshot->realm)) return;
    if (realmOpen_ == open) return;
    realmOpen_ = open;
    element("realm-shade").SetClass("shown", open);
    element("realm-prestige").SetAttribute("aria-expanded", open ? "true" : "false");
    if (open) {
        refreshRealmBoard(snapshot);
        element("realm-close").Focus();
    } else if (shell_.screen() == Screen::game) element("realm-prestige").Focus();
}

void View::refreshComingDark(const Snapshot* snapshot)
{
    if (!snapshot) return;
    const auto revision = session_.viewRevision();
    if (chaosRevision_ == revision) return;
    chaosRevision_ = revision;
    const auto& chaos = snapshot->chaos;
    auto progress = std::round(chaos.progress);
    if (chaos.progress < chaos.threshold) progress = std::min(progress, std::max(0., std::ceil(chaos.threshold) - 1));
    const auto badge = "Creep " + markup::number(progress) + " / " + markup::number(chaos.threshold);
    if (chaosBadge_ != badge)
        static_cast<Rml::ElementText*>(element("chaos-badge").GetChild(0))->SetText(chaosBadge_ = badge);
    const auto fill = static_cast<int>(100 * std::clamp(chaos.progress / std::max(1., chaos.threshold), 0., 1.));
    if (chaosFill_ != fill) {
        chaosFill_ = fill;
        element("chaos-fill").SetProperty("transform", "scaleX(" + markup::number(fill / 100., 2) + ")");
    }
    const auto reading = session_.chaos();
    element("chaos-summary").SetInnerRML("Chaos " + markup::number(std::round(chaos.power)) +
        " · Resistance " + markup::number(std::round(chaos.resistance)));
    const auto spawn = reading.spawn.substr(0, reading.spawn.find(" · "));
    element("chaos-spawn").SetInnerRML(reading.spawnSecond ? "Last: " + markup::escape(spawn) :
        "Repelled monsters: +" + markup::number(reading.repelGain) + " Strength");
    if (!chaosOpen_) return;
    auto line = [](std::string_view label, double amount) {
        return "<div class=\"chaos-line\"><span>" + markup::escape(label) + "</span><strong>" +
            markup::number(amount, 2) + "</strong></div>";
    };
    auto detail = "<p class=\"chaos-lead\">" + badge + " · Full meter triggers a Spawn</p>" +
        line("Accumulated Chaos", chaos.power) + line("Resistance", chaos.resistance) +
        "<p class=\"quiet\">" + (chaos.power <= chaos.resistance ? std::string("Chaos is contained.") :
            markup::number(chaos.power - chaos.resistance, 2) + " Chaos above containment.") + "</p>" +
        line("Population & Faith", reading.populationResistance) + line("Practice effects", reading.practiceResistance);
    detail += "<h3>Latest Spawn</h3>";
    if (reading.spawnSecond) detail += "<p>" + markup::escape(reading.spawn) +
        " · s " + std::to_string(*reading.spawnSecond) + "</p>";
    else detail += "<p class=\"quiet\">No Spawn recorded. Repelled Monsters gain " +
        markup::number(reading.repelGain) + " Strength.</p>";
    detail += "<h3>Last reckoning</h3>";
    if (reading.pressure.empty()) detail += "<p class=\"quiet\">No Faith reckoning yet.</p>";
    else for (const auto& [source, value] : reading.pressure) detail += line(source, value);
    if (chaosDetails_ != detail) {
        auto& content = element("chaos-details");
        auto& panel = element("chaos-panel");
        const auto scroll = panel.GetScrollTop();
        content.SetInnerRML(chaosDetails_ = std::move(detail));
        panel.SetScrollTop(scroll);
    }
}

void View::showComingDark(bool open)
{
    if (chaosOpen_ == open) return;
    chaosOpen_ = open;
    markerSizesDirty_ = markersDirty_ = true;
    auto& panel = element("chaos-panel");
    panel.SetClass("chaos-open", open);
    auto& button = element("chaos-control");
    button.SetClass("on", open);
    button.SetAttribute("aria-expanded", open ? "true" : "false");
    if (open) {
        auto& summary = element("coming-dark");
        summary.SetClass("summary-collapsed", false);
        auto& collapse = element("chaos-collapse");
        collapse.SetAttribute("aria-expanded", "true");
        collapse.SetAttribute("aria-label", "Collapse the Coming Dark");
        collapse.SetInnerRML("‹");
        chaosRevision_ = ~std::uint64_t{};
        refreshComingDark(session_.displayed());
        panel.SetScrollTop(0);
        panel.Focus();
    } else button.Focus();
}

void View::toggleComingDarkSummary()
{
    auto& summary = element("coming-dark");
    const bool collapse = !summary.IsClassSet("summary-collapsed");
    if (collapse) showComingDark(false);
    summary.SetClass("summary-collapsed", collapse);
    auto& button = element("chaos-collapse");
    button.SetAttribute("aria-expanded", collapse ? "false" : "true");
    button.SetAttribute("aria-label", collapse ? "Expand the Coming Dark" : "Collapse the Coming Dark");
    button.SetInnerRML(collapse ? "›" : "‹");
    button.Focus();
    markerSizesDirty_ = markersDirty_ = true;
}

void View::refreshCommittedFeedback()
{
    const auto* live = session_.liveSnapshot();
    if (!live || session_.opening()) return;
    const CommittedReading current{live->second, live->prestige, live->grossPrestige, session_.generation()};
    const auto previous = std::exchange(committedReading_, current);
    if (!previous || current.second < previous->second ||
        (previous->generation == current.generation && previous->second == current.second)) return;

    const auto earned = current.gross - previous->gross;
    const auto paid = previous->prestige + earned - current.prestige;
    const bool treasury = earned > 0 || paid > 0;
    if (!treasury && current.second == previous->second) return;

    std::string source;
    const auto* recap = session_.lifeResolution();
    const auto kind = session_.lastActionKind();
    if (pendingAction_ == "reform") source = "Practice Reform";
    else if (pendingAction_ == "shop") source = "Shop checkout";
    else if (recap && recap->after.second == current.second && recap->ready) source = recap->title;
    else if (pendingAction_ == "life" && kind == "vassalConfirmLifeNode")
        source = recap ? recap->title : "Life decision";
    else if (pendingAction_ == "life" && kind == "vassalRerollShop") source = "Delve";
    else if (earned > 0 && current.second == previous->second && kind == "vassalSelectLifeOption")
        source = "Practice specialty";
    else source = current.second > previous->second ? "Time committed" : "Decision";

    std::string feedback = source;
    if (treasury) {
        feedback += " · Prestige " + markup::number(previous->prestige) + " to " + markup::number(current.prestige);
        if (earned > 0) feedback += " · +" + markup::number(earned) + " earned";
        if (paid > 0) feedback += " · " + markup::number(paid) + " paid";
    }
    if (const auto elapsed = current.second - previous->second; elapsed > 0)
        feedback += " · " + session_.calendarCost(static_cast<double>(elapsed));
    if (live->outcome) feedback += " · " + std::string(ending(live->outcome->reason).cause);
    else if (recap && recap->ready && recap->after.second == current.second) feedback += " · " + recap->result;
    if (feedback == committedFeedback_) return;
    auto& event = element("committed-feedback");
    event.SetInnerRML("<span class=\"committed-ink\">" + markup::escape(feedback) + "</span>");
    event.SetClass("has-feedback", true);
    auto& clock = element("clock");
    clock.SetAttribute("data-help", feedback);
    element("prestige-accent").SetInnerRML(treasury ? "<span class=\"prestige-ink\"></span>" : "");
    committedFeedback_ = std::move(feedback);
}

void View::refreshRun()
{
    const auto* viewed = session_.displayed();
    const auto* live = session_.liveSnapshot();
    const bool ready = viewed && live && !session_.opening();
    if (ready != runStripVisible_) {
        runStripVisible_ = ready;
        element("run-strip").SetProperty("display", ready ? "flex" : "none");
        element("time-state").SetProperty("display", ready ? "flex" : "none");
    }
    if (!ready) {
        runHudKey_.reset();
        return;
    }

    const auto end = live->outcome ? live->outcome : session_.projectedOutcome();
    if (shell_.screen() == Screen::game && toured_ && openingGoal_ && session_.previewReady() &&
        viewed->second == *openingGoal_) {
        openingGoal_.reset();
        if (end && end->second == viewed->second && !live->terminal) showRunOutcome(*end, true, true);
    }
    const auto through = session_.browseThrough();
    const bool active = shell_.screen() == Screen::game && !session_.busy() && through.has_value();
    const RunHudKey key{session_.viewRevision(), session_.generation(), through, end,
        session_.playbackRate(), session_.previewing(), session_.previousPreview(), session_.followingForecast(),
        graphWorking_, active, live->terminal};
    if (runHudKey_ == key) return;
    const bool returnChanged = !runHudKey_ || runHudKey_->preview != key.preview || runHudKey_->terminal != key.terminal;
    const bool outcomeChanged = !runHudKey_ || runHudKey_->outcome != key.outcome ||
        runHudKey_->active != key.active || runHudKey_->terminal != key.terminal;
    const bool transportChanged = !runHudKey_ || runHudKey_->rate != key.rate ||
        runHudKey_->follow != key.follow || runHudKey_->active != key.active;
    runHudKey_ = key;

    if (live->outcome && seenOutcome_ != live->outcome && active) {
        const auto* recap = session_.lifeResolution();
        const bool awaitingRecap = lifeOpen_ && recap && recap->ready && dismissedLifeRecap_ != session_.generation();
        if (!awaitingRecap) {
            seenOutcome_ = live->outcome;
            showRunOutcome(*live->outcome, false, true);
        }
    }
    if (shownOutcome_ && outcomeProjected_ && shownOutcome_ != end) hideRunOutcome();
    const auto first = session_.chart().start;
    const auto best = std::max(session_.bestSurvivalYear(), viewed->bestSurvivalYear);
    const int left = std::clamp(viewed->tenuresRemaining, 0, 10);
    const bool regional = viewed->realm.has_value();
    const char* mode = key.preview ? (key.previous ? "Old forecast" :
        viewed->second <= live->second ? "History" : "Forecast") : live->terminal ? "Run ended" : "Live";
    const std::string boundary = live->terminal ? "End " : "Live ";
    std::array<std::pair<const char*, std::string>, 11> labels{{
        {"time-state-name", mode},
        {"run-year", "Year " + markup::number(viewed->year)},
        {"run-season", viewed->season},
        {"run-tenure-count", regional ? std::to_string(left) + (left == 1 ? " Tenure" : " Tenures") :
            "Tenures " + std::to_string(left) + "/10"},
        {"run-best", std::to_string(10 - left) + " used" + (best ? " · Best " + std::to_string(best) : "")},
        {"run-cause", end ? ending(end->reason).cause : "Survival"},
        {"run-loss-year", end ? std::string(live->terminal ? "Ended · Year " : "Foreseen · Year ") +
            std::to_string(end->year) : key.working ? "Forecasting…" : "No end in forecast"},
        {"run-viewed", std::string(mode) + " · " + std::to_string(viewed->second) + " s"},
        {"run-live-time", key.preview ? "Read-only · " + boundary + std::to_string(live->second) + " s" :
            live->terminal ? "Read-only timeline" : "Decision boundary"},
        {"run-bounds", through ? std::to_string(first) + "–" + std::to_string(*through) + " s" : "—"},
        {"run-transport-state", key.follow ? "Following" : key.rate > 0 ? "Playing" :
            key.rate < 0 ? "Rewinding" : "Bounds"}
    }};
    for (std::size_t i = 0; i < labels.size(); ++i) {
        auto& [id, value] = labels[i];
        if (runLabels_[i] == value) continue;
        if (std::string_view(id) == "run-best")
            element("run-tenures").SetAttribute("data-help", value + ". Focus the viewed Vassal tenure.");
        auto& node = element(id);
        if (auto* child = node.GetChild(0)) static_cast<Rml::ElementText*>(child)->SetText(value);
        else node.SetInnerRML(markup::escape(value));
        runLabels_[i] = std::move(value);
    }

    if (outcomeChanged) {
        auto& outcome = element("run-outcome");
        outcome.SetClass("foreseen", end.has_value() && !live->terminal);
        outcome.SetClass("ended", live->terminal);
        disabled(outcome, !end || !active);
    }
    if (returnChanged) {
        auto& returnButton = element("live");
        element("present-label").SetInnerRML(live->terminal ? (key.preview ? "Go to End" : "End") :
            (key.preview ? "Go to Present" : "Present"));
        returnButton.SetAttribute("data-help", live->terminal ?
            "Return to the confirmed end (Home)." : "Return to Present (Home).");
        element("run-mode").SetClass("read-only", key.preview || live->terminal);
        element("time-state").SetClass("read-only", key.preview || live->terminal);
    }
    if (transportChanged) refreshLever(active);
    auto& follow = element("run-follow");
    if (transportChanged) pressed(follow, key.follow);
    disabled(follow, !active || live->terminal || session_.chart().through <= live->second);
}

void View::refreshLever(bool active)
{
    auto& lever = element("run-controls");
    if (lever.IsClassSet("disabled") == active) lever.SetClass("disabled", !active);
    const auto control = leverDrag_.value_or(session_.followingForecast() ? 0. : session_.playbackControl());
    const auto rate = session_.playbackRate();
    const auto norm = leverNorm(control);
    auto top = markup::number(100. * (leverInset + leverTravel * (1. - norm) / 2.), 2) + "%";
    if (top != leverTop_) element("run-lever-handle").SetProperty("top", leverTop_ = std::move(top));
    const char* tone = std::abs(control) < leverSticky ? "hold" : control < 0 ? "reverse" : rate > 1.05 ? "fast" : "";
    if (tone != leverTone_) {
        auto& handle = element("run-lever-handle");
        for (const auto* name : {"hold", "reverse", "fast"}) handle.SetClass(name, name == std::string_view(tone));
        leverTone_ = tone;
    }
    const bool automatic = session_.followingForecast();
    auto label = automatic ? std::string("AUTO") : rate == 0 ? std::string("Paused") : rateText(rate);
    if (label != leverLabel_) {
        element("run-lever-label").SetInnerRML(markup::escape(label));
        lever.SetClass("playing", !automatic && rate > 0);
        lever.SetClass("rewinding", !automatic && rate < 0);
        lever.SetAttribute("aria-valuenow", markup::number(control, 2));
        lever.SetAttribute("aria-valuetext", automatic ? std::string("Following the forecast") : rate == 0 ? label :
            (rate < 0 ? "Rewinding at " : "Playing at ") + rateText(std::abs(rate)) + " speed");
        leverLabel_ = std::move(label);
    }
}

bool View::beginLever(SDL_FPoint point)
{
    auto& lever = element("run-controls");
    const auto track = bounds(lever);
    if (track.w <= 0 || track.h <= 0 || lever.IsClassSet("disabled")) return false;
    // A little horizontal slack, like the browser's hit area, for thumbs.
    const SDL_FRect hit{track.x - track.w * .2f, track.y, track.w * 1.4f, track.h};
    if (!SDL_PointInRectFloat(&point, &hit)) return false;
    if (session_.opening() || session_.busy() || !session_.browseThrough()) return false;
    lever.Focus();
    lever.SetClass("dragging", true);
    selection_.destination.reset();
    dragLever(point);
    return true;
}

void View::dragLever(SDL_FPoint point)
{
    const auto track = bounds("run-controls");
    if (track.h <= 0) return;
    const auto handle = std::clamp((point.y - track.y) / track.h - leverHandle / 2, leverInset, leverInset + leverTravel);
    const auto control = snappedControl(1. - 2. * (handle - leverInset) / leverTravel);
    leverDrag_ = control;
    session_.setPlaybackSpan(graphWindow_.span());
    session_.setPlayback(control);
    runHudKey_.reset();
}

void View::releaseLever()
{
    element("run-controls").SetClass("dragging", false);
    const auto control = leverDrag_.value_or(0.);
    leverDrag_.reset();
    session_.setPlayback(std::abs(control) < leverSticky ? 0. : control);
    runHudKey_.reset();
}

void View::stepLever(int direction)
{
    if (shell_.screen() != Screen::game || !session_.browseThrough() || session_.busy() || session_.opening()) return;
    const auto current = session_.followingForecast() ? 0. : session_.playbackControl();
    auto next = current;
    if (direction > 0) {
        const auto step = std::ranges::find_if(leverSteps, [&](double value) { return value > current + 1e-6; });
        if (step != leverSteps.end()) next = *step;
    } else {
        const auto step = std::ranges::find_if(leverSteps.rbegin(), leverSteps.rend(),
            [&](double value) { return value < current - 1e-6; });
        if (step != leverSteps.rend()) next = *step;
    }
    session_.setPlaybackSpan(graphWindow_.span());
    if (session_.setPlayback(next)) selection_.destination.reset();
    runHudKey_.reset();
}

void View::showRunOutcome(const RunOutcome& outcome, bool projected, bool emphasis)
{
    cancelInput();
    session_.setPlayback(0);
    shownOutcome_ = outcome;
    outcomeProjected_ = projected;
    const auto copy = ending(outcome.reason);
    auto& overlay = element("outcome-overlay");
    overlay.SetClass("projected", projected);
    element("live").SetClass("outcome-present", projected);
    element("outcome-dialog").SetClass("emphasis", !projected && emphasis && !reduced_);
    element("outcome-title").SetInnerRML(projected ? "Foreseen extinction" :
        outcome.reason == RunEndReason::tenuresExhausted ? "Dynasty Complete" : "Game Over");
    element("outcome-year").SetInnerRML("Year " + std::to_string(outcome.year) + " · s " + std::to_string(outcome.second));
    if (projected) {
        const auto steps = session_.calendarSteps();
        outcomePassage_ = PassagePlayback{{0, outcome.second, steps[1], steps[3], outcome.year}, animationNow()};
    } else outcomePassage_.reset();
    element("outcome-cause").SetInnerRML(copy.cause);
    element("outcome-copy").SetInnerRML(copy.explanation);
    const auto* live = session_.liveSnapshot();
    const auto guidance = live && !live->vassalRegion.empty() ?
        "Your next choice on the Life Map can change this forecast." :
        "Choose a Vassal in the present to change this forecast.";
    element("outcome-guidance").SetInnerRML(projected ? guidance :
        "This run has ended. You can still browse the timeline to inspect what happened.");
    visible(element("outcome-return"), projected);
    visible(element("outcome-new"), !projected);
    visible(element("outcome-copy"), !projected);
    visible(element("outcome-year"), !projected);
    visible(element("outcome-clock"), projected);
    visible(overlay, true);
    element(projected ? "outcome-return" : "outcome-browse").Focus(true);
}

void View::hideRunOutcome(bool browse)
{
    if (!shownOutcome_) return;
    const auto outcome = std::exchange(shownOutcome_, {});
    const bool projected = std::exchange(outcomeProjected_, false);
    outcomePassage_.reset();
    visible(element("outcome-overlay"), false);
    element("live").SetClass("outcome-present", false);
    element("outcome-dialog").SetClass("emphasis", false);
    if (browse) {
        if (!projected) session_.scrub(outcome->second);
        if (const auto* viewed = session_.displayed())
            focusSecond(session_.requested().value_or(viewed->second));
        element("plot").Focus(true);
    } else if (projected) element("run-outcome").Focus(true);
}

bool View::activateRun(std::string_view op, std::string_view id)
{
    if (shell_.screen() != Screen::game || session_.opening() || session_.busy()) return false;
    if (op == "run-follow") {
        if (!session_.followForecast()) return false;
        selection_.destination.reset();
        if (const auto second = session_.requested()) focusSecond(*second);
    } else if (op == "run-outcome") {
        const auto* live = session_.liveSnapshot();
        const auto end = live->outcome ? live->outcome : session_.projectedOutcome();
        if (!end) return false;
        showRunOutcome(*end, !live->terminal, false);
    } else if (op == "run-browse") {
        hideRunOutcome(true);
    } else if (op == "run-new" && shownOutcome_ && !outcomeProjected_) {
        confirm(Confirmation::newRun, "Begin a new game?",
            "Leave this timeline and start a new civilization.", "", "Choose a slot");
    } else return false;
    return true;
}

}
