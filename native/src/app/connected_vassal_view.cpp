#include "connected_vassal_view.hpp"
#include "connected_view.hpp"
#include "connected_layout.hpp"
#include "connected_markup.hpp"

#include <algorithm>
#include <cmath>
#include <span>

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

std::string portrait(std::string_view path, std::string_view style)
{
    return "<div class=\"" + std::string(style) + "\" style=\"decorator:image(" + escape(path) + " contain);\"></div>";
}

std::string heirloomFace(const HeirloomReading& item, std::string_view context)
{
    auto html = "<div class=\"heirloom-face\"><p class=\"gold\">" + escape(context) + "</p>";
    if (item.id.empty()) return html + "<p class=\"quiet\">Empty</p></div>";
    html += relicArt(item.id, "heirloom-face-art") + "<strong>" + escape(item.label) +
        "</strong><p class=\"relic-rarity " + escape(item.rarity) + "\">" + escape(item.rarity) +
        "</p><p>" + escape(item.effect) + "</p>";
    if (!item.inheritance.empty()) html += "<p class=\"quiet\">" + escape(item.inheritance) + "</p>";
    return html + "</div>";
}

std::string_view classSummary(std::string_view identity)
{
    if (identity == "scholar") return "Pursue Research, improve shop finds and earn Prestige through Commissions.";
    if (identity == "warrior") return "Build Martial Force, take risks and turn victories into Prestige.";
    return "Uses the four base attributes and their personal Signature.";
}

std::string_view traitEffect(std::string_view trait)
{
    if (trait == "Cunning") return "+1 Prestige per completed node per point, above the base of 3.";
    if (trait == "Wisdom") return "+1 EXP per completed node per point, above the base of 2.";
    if (trait == "Effectiveness") return "8% less time per point, up to 60%. Time costs round up.";
    if (trait == "Intelligence") return "8% less Prestige per point, up to 60%. Costs round up.";
    if (trait == "Ingenuity") return "Replaces Cunning. Each point gives +5% shop-quality chance and +1 Research on Discovery.";
    return "Replaces Intelligence. Each point gives +1 Martial Force and increases base RISK success chance by 15%, up to 100%.";
}

}

std::string candidateCards(const LifeReading& life, std::string_view selected, bool dossier, bool disabled)
{
    const bool founder = life.choosingFounder;
    auto html = std::string(dossier ? "<div class=\"founder-dossier\">" : "<div class=\"life-candidates\">");
    if (dossier) {
        const auto candidate = std::ranges::find(life.candidates, selected, &LifeCandidate::id);
        if (candidate != life.candidates.end())
            html += "<button class=\"button founder-hero\" data-op=\"life-candidate-focus\" aria-label=\"Preview birthplace on atlas\">" +
                portrait(candidate->art, "founder-portrait") + "<h2>" + escape(candidate->name) +
                "</h2><p class=\"quiet\">" + escape(candidate->location) + " · View on atlas</p></button>";
        html += "<div class=\"founder-tabs\" role=\"group\" aria-label=\"Founder classes\">";
    }
    for (std::size_t i = 0; i < life.candidates.size(); ++i) {
        const auto& candidate = life.candidates[i];
        const auto id = std::to_string(i);
        const auto chosen = candidate.id == selected;
        if (dossier) {
            html += button("life-candidate", id, candidate.name, chosen ? "founder-tab chosen" : "founder-tab");
            continue;
        }
        if (!founder) {
            html += "<div class=\"life-candidate-slot" + std::string(chosen ? " chosen" : "") +
                "\"><button class=\"button successor-face\" data-op=\"life-candidate\" data-id=\"" + id +
                "\" aria-pressed=\"" + (chosen ? "true" : "false") + "\"><div class=\"successor-identity\">" +
                portrait(candidate.art, "life-portrait") + "<div><h3>Vassal " + std::to_string(i + 1) +
                "</h3><p>" + escape(candidate.name) + " · " + escape(candidate.location) + "</p><p>Age " +
                number(candidate.age) + " · " + number(candidate.prestige) + " Prestige</p></div></div>" +
                "<p class=\"life-candidate-stat\">";
            for (const auto& [trait, value] : candidate.stats)
                html += escape(trait.substr(0, 3)) + " " + number(value) + "  ";
            html += "</p>";
            if (!candidate.signature.empty())
                html += "<p class=\"candidate-signature\">" + escape(candidate.signature) + "</p><p>" +
                    escape(candidate.signatureDetail) + "</p>";
            html += "</button>";
            html += chosen ? button("life-appoint", {}, "Selected · Double-tap to confirm", "successor-footer", {}, disabled) :
                "<p class=\"successor-footer\">Tap to preview</p>";
            html += "</div>";
            continue;
        }
        html += "<button class=\"button life-candidate" + std::string(chosen ? " chosen" : "") +
            "\" data-op=\"life-candidate\" data-id=\"" + id + "\" aria-pressed=\"" +
            (chosen ? "true" : "false") + "\">" +
            portrait(candidate.art, "life-portrait") + "<h3>" + escape(candidate.name) + "</h3>";
        html += "<p class=\"gold\">Unlocks " + std::string(candidate.identity == "scholar" ? "Scholars" : "Warriors") + "</p>" +
            "<p class=\"quiet\">" + std::string(classSummary(candidate.identity)) + "</p></button>";
    }
    if (founder) {
        for (std::size_t i = life.candidates.size(); i < 4; ++i) {
            if (dossier) html += "<span class=\"founder-tab locked\" data-help=\"Future founder class\" aria-label=\"Future class slot locked\">Locked</span>";
            else html += "<div class=\"life-candidate locked\" data-help=\"Future founder class\">" +
                portrait("/images/dark-fantasy/vassal-class-v1/mystery.png", "life-portrait") +
                "<p>Locked</p></div>";
        }
    }
    return html + (dossier ? "</div></div>" : "</div>");
}

std::string candidateDetails(const LifeReading& life, const LifeCandidate& candidate)
{
    std::string html = "<div class=\"founder-details\"><p class=\"quiet\">" + escape(candidate.location) +
        " · Age " + number(candidate.age) + " · " + number(candidate.prestige) + " Prestige</p>";
    html += "<p class=\"life-state\">" + std::string(classSummary(candidate.identity)) + "</p>";
    if (life.choosingFounder)
        html += "<p class=\"quiet\">Appointment begins this tenure. The Founding milestone later establishes the specialist class and unlocks its abilities.</p>";
    if (!candidate.signature.empty())
        html += "<div class=\"vassal-preview\"><p class=\"gold\">Signature · " + escape(candidate.signature) +
            "</p><p>" + escape(candidate.signatureDetail) + "</p></div>";
    html += "<div class=\"candidate-traits\">";
    for (const auto& [trait, value] : candidate.stats)
        html += "<p><strong>" + escape(trait) + " " + number(value) + "</strong><br/>" +
            escape(traitEffect(trait)) + "</p>";
    html += "</div>";
    if (candidate.identity == "scholar")
        html += "<p><strong>Commissions</strong> · Complete tasks for 20, 40 or 60 Prestige.</p>"
            "<p><strong>Delve</strong> · Refresh shop offers for 10 base years, reduced by Effectiveness.</p>";
    if (candidate.identity == "warrior")
        html += "<p><strong>Personal Retinue</strong> · +1 Martial Force per 10 held Prestige.</p>"
            "<p><strong>Risk reward</strong> · +15 Prestige for a successful RISK roll.</p>";
    return html + "</div>";
}

std::string prestigeLedger(const VassalStatus& hud)
{
    auto html = "<h2>Prestige ledger</h2><p class=\"gold\">" + number(hud.prestige) +
        " available · +" + number(hud.prestigeIncome) + " per completed node</p>";
    for (const auto& [source, amount] : hud.prestigeSources)
        html += "<div class=\"vassal-effect\"><span>" + escape(source) + "</span><strong>+" + number(amount) + "</strong></div>";
    return html;
}

std::string heirloomInventory(const VassalStatus& hud, std::string_view section, bool nextPage)
{
    auto html = std::string("<div class=\"heirloom-tabs\">");
    for (const auto label : {"Equipped", "Carry", "Vault"})
        html += button("life-heirlooms", label, label, section == label ? "heirloom-tab chosen" : "heirloom-tab");
    const bool vaulted = section == "Vault";
    if (vaulted) {
        html += button("life-heirloom-page", "previous", "‹", "heirloom-tab", "Previous vault page", !nextPage);
        html += button("life-heirloom-page", "next", "›", "heirloom-tab", "Next vault page", nextPage);
    }
    html += "</div><div class=\"heirloom-grid\">";
    const auto slots = section == "Vault" ? std::span<const HeirloomReading>(hud.vault) :
        section == "Carry" ? std::span<const HeirloomReading>(hud.carry) : std::span<const HeirloomReading>(hud.equipped);
    const std::size_t offset = vaulted && nextPage ? 3 : 0;
    for (std::size_t i = offset; i < offset + 3; ++i)
        html += heirloomFace(slots[i], std::string(section) + " " + std::to_string(i + 1));
    return html + "</div>";
}

std::string nodeInspection(const LifeReading& life, const LifeNode& node)
{
    auto html = "<div class=\"life-reader-title\"><h2>" + escape(node.label) + "</h2>" +
        button("life-dismiss-node", {}, "×", "life-reader-close", "Close node inspection") + "</div>";
    if (node.signature) html += "<p class=\"candidate-signature\">Signature node</p>";
    if (node.risky) html += "<p class=\"vassal-risk\">Some choices here can kill this Vassal.</p>";
    if (!node.description.empty()) html += "<p class=\"life-state\">" + escape(node.description) + "</p>";
    if (!node.detail.empty()) html += "<p class=\"quiet life-state\">" + escape(node.detail) + "</p>";
    if (node.status == NodeStatus::available)
        html += "<p class=\"quiet life-state\">" + escape(life.location) + (life.status ?
            " · " + number(life.status->prestige) + " Prestige</p>" : "</p>");
    return html;
}

std::string vassalHud(const LifeReading& life)
{
    if (!life.status) return {};
    const auto& hud = *life.status;
    std::string html = "<div class=\"vassal-hud\"><div class=\"vassal-lintel\"></div><div class=\"vassal-hud-head\">";
    if (!hud.portrait.empty())
        html += "<button class=\"button vassal-hud-portrait-button\" data-op=\"life-location\" data-help=\"Open " +
            escape(life.location) + "\" aria-label=\"Open the Vassal's current region\">" +
            portrait(hud.portrait, "vassal-hud-portrait") + "</button>";
    html += "<h2>" + escape(life.name) + "</h2><span>Age " + number(hud.age) + "</span></div>" +
        button("life-prestige", {}, number(hud.prestige) + " Prestige", "vassal-ledger-button", "Inspect Prestige sources") +
        "<div class=\"vassal-stats\">";
    for (const auto& [label, value] : hud.stats)
        html += "<span>" + escape(label) + " <strong>" + number(value) + "</strong></span>";
    html += "</div><div class=\"vassal-exp\">Level " + number(hud.level) + " · " + number(hud.exp, 1) + "/10 EXP";
    if (hud.exp > 0)
        html += "<div class=\"progress\"><div class=\"progress-fill\" style=\"width:" +
            number(std::clamp(hud.exp * 10, 0., 100.)) + "%;\"></div></div>";
    html += "</div><div class=\"vassal-heirlooms\">";
    for (const auto& item : hud.equipped) {
        const auto label = item.id.empty() ? "Empty heirloom socket" : item.label + " · " + item.rarity;
        html += "<button class=\"button vassal-relic\" data-op=\"life-heirlooms\" data-id=\"Equipped\" data-help=\"" +
            escape(label) + "\" aria-label=\"" + escape(label) + "\">" +
            (item.id.empty() ? "<div class=\"vassal-relic-image\">·</div>" : relicArt(item.id, "vassal-relic-image")) + "</button>";
    }
    html += button("life-heirlooms", "Carry", "Heirlooms", "vassal-ledger-button", "Inspect carried and vaulted Heirlooms") + "</div>";
    if (!hud.commission.empty())
        html += "<div class=\"vassal-goal\" data-help=\"" + escape(hud.commissionHelp) + "\"><strong>" +
            escape(hud.commission) + "</strong><p>" + escape(hud.commissionDetail) + "</p></div>";
    else if (!hud.retinue.empty()) html += "<p class=\"vassal-goal\">" + escape(hud.retinue) + "</p>";
    return html + "</div>";
}

std::string View::lifeCostMarkup(const LifePreview& preview, bool blocked) const
{
    if (preview.duration.empty() && preview.costs.empty()) return {};
    std::string html = blocked ? "<p class=\"card-cost blocked-reason\">" : "<p class=\"card-cost gold\">";
    const auto add = [&](std::string_view icon, const std::string& value) {
        html += "<span class=\"card-price\">" + cardIcon(icon) + escape(value) + "</span>";
    };
    if (!preview.duration.empty()) add("hourglass", preview.duration);
    for (const auto& cost : preview.costs) add(cost.icon, cost.text);
    return html + "</p>";
}

std::string View::decisionCard(std::size_t index, const LifeChoice& choice, bool selected, bool disabled) const
{
    const bool confirm = choice.command.kind == "vassalConfirmLifeNode";
    const bool commission = choice.command.kind == "vassalChooseCommission";
    const bool development = choice.command.kind == "vassalChooseDevelopmentStat";
    const auto& preview = choice.preview;
    auto detail = preview && !confirm ? std::string{} : choice.detail;
    if (preview && preview->incoming && !confirm)
        detail = preview->incoming->rarity + " · " + preview->incoming->effect;
    if (preview && !confirm && !preview->consequences.empty() && detail.empty())
        detail = preview->consequences.front();
    auto label = choice.label;
    if (selected && !confirm) label += " · Selected";
    std::string art, extra;
    if (!choice.art.empty()) art = relicArt(choice.art, "life-choice-art");
    else if (choice.command.kind == "vassalSelectLifeOption" && !life_.shopSpecialty && !life_.atlasDecision) {
        const auto node = std::ranges::find(life_.nodes, life_.current, &LifeNode::id);
        const auto family = node == life_.nodes.end() ? std::string_view{} : std::string_view(node->icon);
        const auto illustration = family == "development" || family == "patronage" || family == "crisis" ? family :
            family == "crossroads" ? "travel" : "legacy";
        art = portrait("/images/dark-fantasy/chronicle-illustrations-v1/" + std::string(illustration) + ".png", "life-choice-art");
    }
    if (development && preview && !preview->effects.empty()) {
        const auto& change = preview->effects.front();
        extra = "<div class=\"vassal-effect stat-exchange\"><strong>" + escape(change.before) +
            " to " + escape(change.after) + "</strong></div><p class=\"quiet\">" + escape(traitEffect(choice.label)) + "</p>";
    }
    if (commission && preview) {
        for (std::size_t i = 1; i < preview->consequences.size(); ++i)
            extra += "<p class=\"gold\">" + escape(preview->consequences[i]) + "</p>";
        extra += "<p class=\"commission-accept\">Accept</p>";
    }
    const bool campaignMode = life_.atlasDecision && !preview && choice.target.empty() &&
        choice.command.kind == "vassalSelectLifeOption";
    if (campaignMode)
        art = portrait("/images/dark-fantasy/chronicle-illustrations-v1/crisis.png", "life-choice-art");
    return "<button class=\"button life-choice" + std::string(selected ? " chosen" : "") +
        (campaignMode ? " world-mode-card" : "") +
        (confirm ? " primary" : "") + (choice.reason.empty() ? "" : " blocked") +
        "\" data-op=\"life-choice\" data-id=\"" + std::to_string(index) + "\" data-help=\"" +
        escape(choice.reason.empty() ? detail : choice.reason) + "\" aria-pressed=\"" +
        (selected ? "true" : "false") + (disabled ? "\" disabled=\"disabled" : "") +
        "\">" + art +
        "<div>" + escape(label) + "</div>" + (detail.empty() ? "" : "<p class=\"quiet\">" + escape(detail) + "</p>") +
        extra +
        (preview ? lifeCostMarkup(*preview, !choice.reason.empty()) : "") +
        (preview && preview->displaced ? "<p class=\"quiet life-displaced\">" + escape(preview->displaced->rarity) + " · " +
            escape(preview->displaced->effect) + "</p>" : "") +
        (choice.reason.empty() ? "" : "<p class=\"blocked-reason\">" + escape(choice.reason) + "</p>") + "</button>";
}

std::string View::decisionPreview(const LifePreview& preview) const
{
    std::string html = "<div class=\"vassal-preview\">";
    if (!preview.settlement.empty()) html += "<p class=\"gold\">" + escape(preview.settlement) + "</p>";
    html += lifeCostMarkup(preview, false);
    for (const auto& line : preview.risks) html += "<p class=\"vassal-risk\">" + escape(line) + "</p>";
    for (const auto& line : preview.consequences) html += "<p>" + escape(line) + "</p>";
    if (preview.incoming) html += heirloomFace(*preview.incoming, "Incoming Relic");
    if (preview.displaced) html += heirloomFace(*preview.displaced, "Replaced Heirloom");
    html += effectRows(preview.effects);
    if (!preview.note.empty()) html += "<p class=\"quiet\">" + escape(preview.note) + "</p>";
    return html + "</div>";
}

std::string lifeRecap(const LifeResolution& recap, const std::array<Second, 4>& calendar)
{
    const auto elapsed = recap.after.second - recap.start;
    const auto year = std::max<Second>(1, calendar[3]);
    const auto moon = std::max<Second>(1, calendar[1]);
    const auto phase = std::max<Second>(1, moon / 6);
    const auto tile = [&](std::string_view label, std::string_view icon, Second count) {
        return "<div class=\"recap-tile\">" + portrait("/images/dark-fantasy/resource-language-v1/" +
            std::string(icon) + ".png", "recap-tile-icon") + "<span>" + std::string(label) + "</span><strong>" +
            std::to_string(count) + "</strong></div>";
    };
    const auto change = [](std::string_view label, double before, double after, int precision) {
        return "<div class=\"recap-change\"><span>" + std::string(label) + "</span><strong>" +
            number(before, precision) + " to " + number(after, precision) + "</strong></div>";
    };
    std::string events;
    for (const auto& line : recap.events) events += "<p class=\"gold\">" + escape(line) + "</p>";
    return "<div class=\"vassal-recap\"><div class=\"recap-wheel\"><div class=\"recap-moon-wheel\"></div></div>"
        "<div class=\"recap-calendar\">" + tile("Year", "year", elapsed / year) + tile("Moon", "moon", elapsed % year / moon) +
        tile("Phase", "phase", elapsed % year % moon / phase) + "</div><div class=\"recap-changes\">" +
        change("Age", recap.before.age, recap.after.age, 0) + change("Prestige", recap.before.prestige, recap.after.prestige, 1) +
        change("EXP", recap.before.exp, recap.after.exp, 1) + "</div><p class=\"recap-result quiet\">" +
        (recap.delve ? "Delve time · " : "") + escape(recap.title) + " · " + escape(recap.result) + "</p>" + events +
        (recap.resumed ? "<p class=\"quiet\">Changes since the saved resolution.</p>" : "") + "</div>";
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
    if (atlas) {
        lifeAtlasReturn_ = AtlasView{map_.camera_, map_.target_, map_.regionalPanAllowance_};
        if (life_.candidates.empty()) map_.overview();
    }
    else {
        if (lifeAtlasReturn_) {
            map_.camera_ = lifeAtlasReturn_->camera;
            map_.target_ = lifeAtlasReturn_->target;
            map_.regionalPanAllowance_ = lifeAtlasReturn_->panAllowance;
            lifeAtlasReturn_.reset();
        }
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

std::string_view crossroadsMode(const LifeChoice& choice)
{
    if (choice.target.empty()) return "tour";
    return choice.routeOrigin.empty() ? "move" : "build";
}

bool View::chooseLifeRegion(const std::string& region)
{
    if (!lifeAtlas_) return false;
    if (!life_.candidates.empty()) return true;
    if (session_.busy() || session_.previewing() || life_.progress ||
        (session_.lifeResolution() && session_.lifeResolution()->ready && dismissedLifeRecap_ != session_.generation()))
        return true;
    const auto matches = [&](const LifeChoice& choice) {
        return choice.target == region && choice.reason.empty() &&
            (life_.decision != "Crossroads" || crossroadsMode(choice) == lifeWorldFilter_);
    };
    const auto count = std::ranges::count_if(life_.choices, matches);
    if (!count) {
        notify("Choose a marked region for this decision.", true);
        return true;
    }
    lifeTarget_ = region;
    markersDirty_ = true;
    if (count == 1) {
        const auto choice = std::ranges::find_if(life_.choices, matches);
        activateLife("life-choice", std::to_string(choice - life_.choices.begin()));
    } else {
        lifeDirty_ = true;
        notify("");
    }
    element("life-inspector").SetScrollTop(0);
    return true;
}

void View::focusVassalRegion(const std::string& id)
{
    const auto* snapshot = session_.displayed();
    if (id.empty() || !snapshot) return;
    const auto region = std::ranges::find(snapshot->regions, id, &Region::id);
    if (region == snapshot->regions.end()) return;
    if (!candidateAtlas_) selectRegion(id);
    map_.focus(session_.shapes()[region - snapshot->regions.begin()].label, candidateAtlas_ ? 1.75f : 1.03f,
        lifeOpen_ ? 0.f : layout::regionalReadingOffset);
    markersDirty_ = true;
}

void View::positionVassalLocation(const Snapshot& snapshot, SDL_FRect area, std::vector<SDL_FRect>& occupied)
{
    vassalMarker_.reset();
    auto id = std::string_view(snapshot.vassalRegion);
    if (lifeAtlas_ && candidateAtlas_) {
        const auto candidate = std::ranges::find(life_.candidates, candidateId_, &LifeCandidate::id);
        if (candidate != life_.candidates.end()) id = candidate->region;
    }
    if (id.empty()) return;
    const auto region = std::ranges::find(snapshot.regions, id, &Region::id);
    if (region == snapshot.regions.end()) return;
    const auto anchor = map_.project(session_.shapes()[region - snapshot.regions.begin()].label, area);
    const auto size = 9 * density_;
    constexpr SDL_FPoint offsets[]{{19,-17}, {-19,-17}, {21,12}, {-21,12}, {0,-31}, {0,29}, {34,-19}, {-34,-19}};
    for (const auto offset : offsets) {
        const SDL_FPoint p{anchor.x + offset.x * density_, anchor.y + offset.y * density_};
        const SDL_FRect box{p.x - size, p.y - size, size * 2, size * 2};
        if (box.x < area.x || box.y < area.y || box.x + box.w > area.x + area.w || box.y + box.h > area.y + area.h) continue;
        if (std::ranges::any_of(occupied, [&](const auto& other) { return SDL_HasRectIntersectionFloat(&box, &other); })) continue;
        occupied.push_back(box);
        auto& vertices = vassalMarker_.emplace();
        const auto ink = candidateAtlas_ || session_.previewing() ? SDL_FColor{.66f, .87f, .98f, 1.f}
            : SDL_FColor{1.f, .84f, .47f, 1.f};
        const auto diamond = [&](std::size_t at, float radius, SDL_FColor fill) {
            vertices[at] = {{p.x, p.y - radius}, fill, {}};
            vertices[at + 1] = {{p.x + radius, p.y}, fill, {}};
            vertices[at + 2] = {{p.x, p.y + radius}, fill, {}};
            vertices[at + 3] = {{p.x - radius, p.y}, fill, {}};
        };
        diamond(0, size, ink);
        diamond(4, size * .74f, {.10f, .11f, .08f, 1.f});
        diamond(8, size * .32f, ink);
        return;
    }
}

void View::drawVassalLocation()
{
    if (!vassalMarker_) return;
    constexpr int triangles[]{0,1,2,0,2,3, 4,5,6,4,6,7, 8,9,10,8,10,11};
    SDL_RenderGeometry(renderer_, nullptr, vassalMarker_->data(), static_cast<int>(vassalMarker_->size()),
        triangles, static_cast<int>(std::size(triangles)));
}

void View::refreshLifeTargets(const Snapshot& snapshot)
{
    std::vector<std::size_t> targets;
    const auto* recap = session_.lifeResolution();
    if (lifeAtlas_ && !life_.progress && (!recap || !recap->ready || dismissedLifeRecap_ == session_.generation())) {
        for (std::size_t i = 0; i < snapshot.regions.size(); ++i)
            if (std::ranges::any_of(life_.choices, [&](const LifeChoice& choice) {
                return choice.target == snapshot.regions[i].id && choice.reason.empty() &&
                    (life_.decision != "Crossroads" || crossroadsMode(choice) == lifeWorldFilter_);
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
    if (life_.current.empty()) lifeNode_.clear();
    element("life-inspector").SetScrollTop(0);
    if (live->terminal) {
        setLifeOpen(false);
        if (!live->vassalRegion.empty()) selectRegion(live->vassalRegion);
    }
}

}
