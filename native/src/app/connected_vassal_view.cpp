#include "connected_vassal_view.hpp"
#include "connected_view.hpp"
#include "connected_markup.hpp"

#include <algorithm>
#include <cmath>

namespace waffle::connected {
namespace {

using namespace markup;

std::string relicArt(std::string_view id, std::string_view classes)
{
    return "<div class=\"" + std::string(classes) + "\" style=\"decorator:image(/images/dark-fantasy/heirlooms-v1/" +
        escape(id) + ".png contain);\"></div>";
}

std::string effectRows(const std::vector<LifeEffect>& effects)
{
    std::string html;
    for (const auto& effect : effects)
        html += "<div class=\"vassal-effect\"><span>" + escape(effect.label) + "</span><strong>" +
            escape(effect.before) + " to " + escape(effect.after) + "</strong></div>";
    return html;
}

}

std::string vassalHud(const LifeReading& life)
{
    if (!life.status) return {};
    const auto& hud = *life.status;
    std::string html = "<div class=\"vassal-hud\"><div class=\"vassal-hud-head\">";
    if (!hud.portrait.empty())
        html += "<div class=\"vassal-hud-portrait\" style=\"decorator:image(" + escape(hud.portrait) + " contain);\"></div>";
    html += "<div class=\"vassal-hud-identity\"><h2>" + escape(life.name) + "</h2><p class=\"quiet\">" +
        escape(life.location) + "</p><p class=\"gold\">Age " + number(hud.age) + " · Level " + number(hud.level) +
        " · " + number(hud.exp, 1) + "/10 EXP</p><div class=\"progress\"><div class=\"progress-fill\" style=\"width:" +
        number(std::clamp(hud.exp * 10, 0., 100.)) + "%;\"></div></div></div></div><div class=\"vassal-stats\">";
    for (const auto& [label, value] : hud.stats)
        html += "<span>" + escape(label) + " <strong>" + number(value) + "</strong></span>";
    html += "</div>";
    if (!hud.heirlooms.empty()) {
        html += "<div class=\"vassal-heirlooms\">";
        for (const auto& [id, label] : hud.heirlooms)
            html += "<span class=\"vassal-relic\" data-help=\"" + escape(label) + "\" aria-label=\"" +
                escape(label) + "\">" + relicArt(id, "vassal-relic-image") + "</span>";
        html += "</div>";
    }
    if (!hud.commission.empty())
        html += "<div class=\"vassal-goal\" data-help=\"" + escape(hud.commissionHelp) + "\"><strong>" +
            escape(hud.commission) + "</strong><p>" + escape(hud.commissionDetail) + "</p></div>";
    else if (!hud.retinue.empty()) html += "<p class=\"vassal-goal\">" + escape(hud.retinue) + "</p>";
    return html + "</div>";
}

std::string decisionCard(std::size_t index, const LifeChoice& choice, bool selected, bool disabled)
{
    const bool confirm = choice.command.kind == "vassalConfirmLifeNode";
    const auto& preview = choice.preview;
    auto detail = preview && !confirm ? preview->duration : choice.detail;
    if (preview && !confirm) for (const auto& cost : preview->costs)
        detail += (detail.empty() ? "" : " · ") + cost;
    if (preview && !confirm && !preview->consequences.empty() && detail.empty())
        detail = preview->consequences.front();
    auto label = choice.label;
    if (selected && !confirm) label += " · Selected";
    return "<button class=\"button life-choice" + std::string(selected ? " chosen" : "") +
        (confirm ? " primary" : "") + (choice.reason.empty() ? "" : " blocked") +
        "\" data-op=\"life-choice\" data-id=\"" + std::to_string(index) + "\" data-help=\"" +
        escape(choice.reason.empty() ? detail : choice.reason) + "\" aria-pressed=\"" +
        (selected ? "true" : "false") + (disabled ? "\" disabled=\"disabled" : "") +
        "\">" + (choice.art.empty() ? "" : relicArt(choice.art, "life-choice-art")) +
        "<div>" + escape(label) + "</div>" + (detail.empty() ? "" : "<p class=\"quiet\">" + escape(detail) + "</p>") +
        (choice.reason.empty() ? "" : "<p class=\"blocked-reason\">" + escape(choice.reason) + "</p>") + "</button>";
}

std::string decisionPreview(const LifePreview& preview)
{
    std::string html = "<div class=\"vassal-preview\">";
    if (!preview.settlement.empty()) html += "<p class=\"gold\">" + escape(preview.settlement) + "</p>";
    if (!preview.duration.empty()) html += "<p>Time · " + escape(preview.duration) + "</p>";
    for (const auto& line : preview.costs) html += "<p>Cost · " + escape(line) + "</p>";
    for (const auto& line : preview.risks) html += "<p class=\"vassal-risk\">" + escape(line) + "</p>";
    for (const auto& line : preview.consequences) html += "<p>" + escape(line) + "</p>";
    html += effectRows(preview.effects);
    if (!preview.note.empty()) html += "<p class=\"quiet\">" + escape(preview.note) + "</p>";
    return html + "</div>";
}

std::string lifeRecap(const LifeResolution& recap, Second year, Second season, bool terminal, bool continuingCampaign)
{
    auto elapsed = recap.after.second - recap.start;
    std::string time;
    const auto append = [&](Second count, std::string_view unit) {
        if (count) time += (time.empty() ? "" : " ") + std::to_string(count) + " " + std::string(unit) + (count == 1 ? "" : "s");
    };
    if (year) { append(elapsed / year, "year"); elapsed %= year; }
    if (season) { append(elapsed / season, "season"); elapsed %= season; }
    append(elapsed, "second");
    if (time.empty()) time = "0 seconds";
    const char* next = terminal ? "View run outcome" : recap.ended ? "Choose successor" : recap.delve ? "Return to Shop" :
        continuingCampaign ? "Continue Campaign" : recap.atlas ? "Return to atlas" : "Continue Life Map";
    std::string events;
    for (const auto& line : recap.events) events += "<p class=\"gold\">" + escape(line) + "</p>";
    return "<div class=\"vassal-recap\"><h2>" + escape(recap.title) + " · " + (recap.ended ? "Tenure ended" : "Resolved") +
        "</h2><p class=\"gold\">" + escape(recap.result) + "</p><p>" + escape(recap.region) + "</p><p>" +
        (recap.delve ? "Delve time · " : "Elapsed · ") + time + "</p><p class=\"quiet\">" +
        escape(recap.before.calendar) + " to " + escape(recap.after.calendar) + "</p>" +
        effectRows({{"Age", number(recap.before.age), number(recap.after.age)},
            {"Prestige", number(recap.before.prestige, 1), number(recap.after.prestige, 1)},
            {"EXP", number(recap.before.exp, 1) + "/10", number(recap.after.exp, 1) + "/10"}}) +
        events + (recap.resumed ? "<p class=\"quiet\">Changes since the saved resolution.</p>" : "") +
        button("life-continue", {}, next, "decision primary") + "</div>";
}

void View::refreshLifeFlow()
{
    if (shell_.screen() != Screen::game || session_.opening()) return;
    if (!lifeOpen_ && session_.resumeLoadedLife()) setLifeOpen(true);
    const auto* recap = session_.lifeResolution();
    if ((!lifeOpen_ && !recap) || session_.busy() || dialog_ || !session_.lifePending()) return;
    const auto generation = session_.generation();
    if (lifePendingSeen_ != generation) {
        lifePendingSeen_ = generation;
        return;
    }
    if (lifeAdvanceAttempt_ == generation) return;
    lifeAdvanceAttempt_ = generation;
    submitLife({{}, {}, "Resolution complete", true});
}

void View::syncLifeAtlas(bool atlas)
{
    if (lifeAtlas_ == atlas) return;
    lifeAtlas_ = atlas;
    markersDirty_ = lifeDirty_ = true;
    element("life-screen").SetClass("atlas-decision", atlas);
    element("map").SetClass("life-atlas", atlas);
    element("map").SetProperty("display", !lifeOpen_ || atlas ? "block" : "none");
    if (atlas) map_.overview();
    else {
        lifeTarget_.clear();
        lifeTargets_.clear();
    }
}

void View::stageLife(const LifeCommand& command)
{
    if (!session_.currentDraft(lifeDraft_)) {
        lifeDraft_ = session_.shopDraft();
    }
    if (const auto error = lifeDraft_.stage(command); !error.empty()) {
        notify(error, true);
        return;
    }
    life_ = lifeDraft_.reading();
    lifeDirty_ = true;
    notify("");
}

bool View::chooseLifeRegion(const std::string& region)
{
    if (!lifeAtlas_) return false;
    if (session_.busy() || session_.previewing() || life_.progress ||
        (session_.lifeResolution() && session_.lifeResolution()->ready && dismissedLifeRecap_ != session_.generation()))
        return true;
    const auto count = std::ranges::count_if(life_.choices, [&](const LifeChoice& choice) {
        return choice.target == region && choice.reason.empty();
    });
    if (!count) {
        notify("Choose a marked region for this decision.", true);
        return true;
    }
    lifeTarget_ = region;
    selectRegion(region);
    if (count == 1) {
        const auto choice = std::ranges::find_if(life_.choices, [&](const LifeChoice& option) {
            return option.target == region && option.reason.empty();
        });
        activateLife("life-choice", std::to_string(choice - life_.choices.begin()));
    } else {
        lifeDirty_ = true;
        notify("");
    }
    element("life-inspector").SetScrollTop(0);
    return true;
}

void View::refreshLifeTargets(const Snapshot& snapshot)
{
    std::vector<std::size_t> targets;
    const auto* recap = session_.lifeResolution();
    if (lifeAtlas_ && !life_.progress && (!recap || !recap->ready || dismissedLifeRecap_ == session_.generation())) {
        for (std::size_t i = 0; i < snapshot.regions.size(); ++i)
            if (std::ranges::any_of(life_.choices, [&](const LifeChoice& choice) {
            return choice.target == snapshot.regions[i].id && choice.reason.empty();
            })) targets.push_back(i);
    }
    if (targets == lifeTargets_) return;
    lifeTargets_ = std::move(targets);
    refreshMarkers(&snapshot);
    markersDirty_ = true;
}

void View::drawLifeRoute(const Snapshot& snapshot)
{
    if (!lifeAtlas_) return;
    const auto selected = std::ranges::find_if(life_.choices, [](const auto& choice) {
        return choice.selected && !choice.routeOrigin.empty();
    });
    if (selected == life_.choices.end()) return;
    const auto point = [&](const std::string& id) -> std::optional<SDL_FPoint> {
        const auto region = std::ranges::find(snapshot.regions, id, &Region::id);
        if (region == snapshot.regions.end()) return {};
        return map_.project(session_.shapes()[region - snapshot.regions.begin()].label, bounds("map"));
    };
    const auto from = point(selected->routeOrigin), to = point(selected->target);
    if (!from || !to) return;
    SDL_SetRenderDrawColor(renderer_, 250, 215, 143, 255);
    for (int i = 0; i < 16; i += 2) {
        const auto at = [&](float t) { return SDL_FPoint{std::lerp(from->x, to->x, t), std::lerp(from->y, to->y, t)}; };
        const auto a = at(i / 16.f), b = at((i + 1) / 16.f);
        SDL_RenderLine(renderer_, a.x, a.y, b.x, b.y);
    }
}

void View::continueLife()
{
    const auto* recap = session_.lifeResolution();
    const auto* live = session_.liveSnapshot();
    if (!recap || !recap->ready || !live || session_.previewing()) return;
    dismissedLifeRecap_ = session_.generation();
    runHudKey_.reset();
    lifeDirty_ = true;
    element("life-inspector").SetScrollTop(0);
    if (live->terminal || (recap->atlas && !recap->ended && !life_.atlasDecision && life_.choices.empty())) {
        setLifeOpen(false);
        if (!live->vassalRegion.empty()) selectRegion(live->vassalRegion);
    }
}

}
