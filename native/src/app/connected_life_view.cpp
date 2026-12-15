#include "connected_view.hpp"
#include "sdl_rml_renderer.hpp"
#include <RmlUi/Core/Transform.h>
#include "connected_development.hpp"
#include "connected_vassal_view.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <vector>

namespace waffle::connected {
namespace {

using namespace markup;
using core::json::Value;
using Colour = std::array<Uint8, 4>;

std::string_view nextChoiceArt(std::string_view icon)
{
    if (icon == "crossroads") return "travel";
    if (icon == "court") return "realm";
    if (icon == "patronage") return "patronage";
    if (icon == "practiceReform") return "reform";
    if (icon == "publicWorks") return "works";
    if (icon == "housingShop") return "housing";
    if (icon == "removePractice" || icon == "removeStructure") return "removal";
    if (icon == "training") return "training";
    if (icon == "philosopherFounding") return "founding";
    if (icon == "discovery") return "discovery";
    if (icon == "development") return "development";
    if (icon == "crisis" || icon == "campaign" || icon == "challenge" || icon == "monsterHunt") return "crisis";
    if (icon == "legacy" || icon == "legacyPlus") return "succession";
    if (icon == "relic" || icon == "specialRelic") return "legacy";
    return "settlement";
}

// Ease between lanes without joining unrelated branches at a shared elbow.
// Every connector has a separate arrow and a thickness in layout units.
void routeEdge(SDL_Renderer* renderer, SDL_FPoint a, SDL_FPoint b, Colour ink, float dp, bool highlighted)
{
    constexpr int steps = 20;
    std::array<SDL_Vertex, 6 * steps + 3> vertices;
    int count = 0;
    const SDL_FColor tint{ink[0]/255.f, ink[1]/255.f, ink[2]/255.f, 1.f};
    const auto add = [&](SDL_FPoint p) { vertices[count++] = {p, tint, {}}; };
    const auto width = std::max(.65f, (highlighted ? 1.45f : .75f) * dp);
    SDL_FPoint prevLeft{}, prevRight{};
    for (int i = 0; i <= steps; ++i) {
        const float t = static_cast<float>(i) / steps;
        const SDL_FPoint p{std::lerp(a.x, b.x, t), std::lerp(a.y, b.y, t*t*(3 - 2*t))};
        const float dx = b.x - a.x, dy = (b.y - a.y) * 6*t*(1-t);
        const auto inv = 1.f / std::max(1.f, std::hypot(dx, dy));
        const SDL_FPoint tangent{dx*inv, dy*inv}, normal{-dy*inv, dx*inv};
        const SDL_FPoint left{p.x - width*normal.x, p.y - width*normal.y};
        const SDL_FPoint right{p.x + width*normal.x, p.y + width*normal.y};
        if (i) {
            add(prevLeft); add(prevRight); add(left);
            add(left); add(prevRight); add(right);
        }
        if (i == 12) {
            add({p.x + 4*dp*tangent.x, p.y + 4*dp*tangent.y});
            for (const float sign : {-1.f, 1.f})
                add({p.x + dp*(sign*3.5f*normal.x - 3*tangent.x), p.y + dp*(sign*3.5f*normal.y - 3*tangent.y)});
        }
        prevLeft = left;
        prevRight = right;
    }
    SDL_RenderGeometry(renderer, nullptr, vertices.data(), count, nullptr, 0);
}

}

bool View::choosingVassal() const
{
    return lifeOpen_ && document_->IsClassSet("life-choosing") &&
        (lifeModal_.empty() || lifeModal_ == "founder" || lifeModal_ == "dossier");
}

void View::setLifeOpen(bool open)
{
    recapPassage_.reset();
    stopDecisionClose();
    lifeDecisionSubmitted_ = false;
    if (lifeOpen_ != open) runHudKey_.reset();
    if (open) closeSettlementReading();
    lifeOpen_ = open;
    if (!open) refreshShopLayout(false);
    lifeDirty_ = markersDirty_ = true;
    lifeNode_.clear();
    lifeNodeTap_.reset();
    heirloomPicks_.clear();
    candidateId_.clear();
    candidateTap_.reset();
    inspectedHeirloom_.clear();
    relicEquipSlot_.reset();
    relicDestination_.reset();
    founderDossier_ = candidateAtlas_ = prestigeLedger_ = false;
    heirloomNextPage_ = false;
    resetShopSelection();
    shopDraft_ = {};
    shopNode_.clear();
    shopPage_ = 0;
    lifeRoute_ = false;
    lifeRouteZoom_ = 1.f;
    lifeRoutePan_ = {};
    syncLifeRouteCamera();
    lifeChartOverview_ = false;
    syncLifeAtlas(false);
    lifeDraft_ = {};
    lifePick_.reset();
    lifeConfirm_.reset();
    life_ = {};
    lifeRevision_ = ~std::uint64_t{};
    element("life-screen").SetProperty("display", open ? "block" : "none");
    element("life-hud").SetClass("shown", false);
    element("map").SetProperty("display", open ? "none" : "block");
    document_->SetClass("life-open", open);
    document_->SetClass("life-choosing", false);
    document_->SetClass("life-dock-covered", false);
    document_->SetClass("full-decision", false);
    lifeModal_.clear();
    lifeReadingChoice_.reset();
    lifeWorldFilter_.clear();
    element("life-overlay").SetClassNames("");
    element("map").SetClass("life-world", false);
    clearDockAction();
    lifeModalOpener_.reset();
    refreshDock(session_.displayed());
    if (!open) element("life-toggle").Focus();
}

void View::setSettlementScreen(bool open)
{
    if (settlementScreen_ == open) return;
    settlementScreen_ = open;
    closeSettlementReading();
    settlementDirty_ = markersDirty_ = true;
    document_->SetClass("settlement-screen", open);
    refreshDock(session_.displayed());
}

void View::refreshDock(const Snapshot* snapshot)
{
    const bool settlement = selection_.selected(snapshot) != nullptr;
    const auto update = [&](const char* id, bool current, bool available) {
        auto& button = element(id);
        if (button.IsClassSet("on") != current || !button.HasAttribute("aria-pressed")) {
            button.SetClass("on", current);
            button.SetAttribute("aria-pressed", current ? "true" : "false");
        }
        if (button.HasAttribute("disabled") == available) {
            if (available) button.RemoveAttribute("disabled");
            else button.SetAttribute("disabled", "");
        }
    };
    update("dock-atlas", !lifeOpen_ && !settlement, snapshot);
    update("life-toggle", lifeOpen_, snapshot);
    update("dock-settlement", !lifeOpen_ && settlement, snapshot);
    // Preview snapshots omit live decisions and the Vassal location. The
    // route's label must describe the appointment available at Present.
    const auto* live = session_.liveSnapshot();
    const bool choseVassal = live && !live->vassalRegion.empty();
    auto& route = element("life-toggle");
    if (route.IsClassSet("life-route") != choseVassal) {
        route.SetClass("life-route", choseVassal);
        element("life-pad-label").SetInnerRML(choseVassal ? "Life Map" : "Choose Vassal");
        auto& symbol = element("life-pad-symbol");
        symbol.SetClass("person-symbol", !choseVassal);
        symbol.SetClass("branch-symbol", choseVassal);
        route.SetAttribute("data-help", choseVassal ? "Open the Vassal Life Map." : "Choose your Vassal.");
    }
    auto& locate = element("dock-vassal");
    const bool available = snapshot && !snapshot->vassalRegion.empty();
    const auto portrait = available ? std::string_view(snapshot->vassalPortrait) : std::string_view{};
    if (portrait != dockPortrait_) {
        dockPortrait_ = portrait;
        auto& face = element("dock-portrait");
        if (portrait.empty()) face.RemoveProperty("decorator");
        else face.SetProperty("decorator", "image(" + dockPortrait_ + " cover)");
    }
    if (locate.HasAttribute("disabled") == available) {
        locate.SetClass("available", available);
        if (available) locate.RemoveAttribute("disabled");
        else locate.SetAttribute("disabled", "");
    }
}

namespace {

constexpr std::array nodeClasses{"locked", "available", "current", "completed"};
constexpr std::array nodeInks{Colour{117, 116, 94, 255}, Colour{146, 232, 189, 255},
    Colour{255, 205, 110, 255}, Colour{139, 186, 207, 255}};

double nodeX(const LifeNode& node) { return 4 + 92 * node.x; }
double nodeY(const LifeReading& life, const LifeNode& node)
{
    const auto spread = life.graphMaxY - life.graphMinY;
    return spread > 0 ? 19 + 63 * (node.y - life.graphMinY) / spread : 50;
}

bool inventoryChoice(const LifeChoice& choice)
{
    return choice.command.kind == "vassalConfirmHeirloomLoadout" || choice.command.kind == "vassalResolveVaultOverflow";
}

std::vector<std::size_t> pinIndices(const LifeReading& life, const std::vector<std::string>& pins)
{
    std::vector<std::size_t> indices;
    for (const auto& id : pins) {
        const auto node = std::ranges::find(life.nodes, id, &LifeNode::id);
        if (node != life.nodes.end()) indices.push_back(node - life.nodes.begin());
    }
    return indices;
}

// Contours from the browser's life-map-node-icon.js, drawn at the native
// node button's scale. Shop specialties share the browser's card fan.
void drawNodeIcon(SDL_Renderer* renderer, const LifeNode& node, SDL_FPoint p, float scale, Colour ink)
{
    const auto stroke = [&](std::initializer_list<SDL_FPoint> points, SDL_FPoint offset = SDL_FPoint{}) {
        std::array<SDL_FPoint, 24> vertices;
        std::size_t i = 0;
        for (const auto at : points)
            vertices[i++] = {p.x + (at.x + offset.x) * scale, p.y + (at.y + offset.y) * scale};
        SDL_RenderLines(renderer, vertices.data(), static_cast<int>(i));
        // SDL line primitives are one physical pixel even on high-DPI phones.
        const int weight = std::clamp(static_cast<int>(std::round(scale * 4)), 1, 3);
        for (int j = 1; j < weight; ++j) {
            for (std::size_t k = 0; k < i; ++k) {
                vertices[k].x += j == 1 ? 1.f : -1.f;
                vertices[k].y += j == 1 ? 0.f : 1.f;
            }
            SDL_RenderLines(renderer, vertices.data(), static_cast<int>(i));
        }
    };
    auto family = std::string_view(node.icon);
    if (family == "legacyPlus") family = "legacy";
    const bool removal = family == "removePractice" || family == "removeStructure";
    if (removal) family = family == "removePractice" ? "practiceReform" : "publicWorks";
    SDL_SetRenderDrawColor(renderer, ink[0], ink[1], ink[2], ink[3]);
    if (family == "patronage") {
        stroke({{-12,-29},{12,-29},{7,-16},{22,0},{26,20},{15,29},{-15,29},{-26,20},{-22,0},{-7,-16},{-12,-29}});
        stroke({{-12,-14},{12,-14}}); stroke({{0,-3},{0,17}});
    } else if (family == "development" || family == "philosopherFounding" || family == "discovery" || family == "training") {
        stroke({{-29,-23},{-10,-25},{0,-18},{10,-25},{29,-23},{29,22},{10,20},{0,27},{-10,20},{-29,22},{-29,-23}});
        stroke({{0,-18},{0,27}}); stroke({{-22,-9},{-9,-7}}); stroke({{9,-7},{22,-9}});
        stroke({{-22,3},{-9,5}}); stroke({{9,5},{22,3}});
    } else if (family == "crossroads") {
        stroke({{-23,27},{0,4},{23,27}}); stroke({{0,4},{0,-28}}); stroke({{-8,-21},{0,-33},{8,-21}});
    } else if (family == "crisis") {
        stroke({{1,-33},{-25,5},{-6,5},{-15,33},{27,-12},{6,-12},{16,-33},{1,-33}});
    } else if (family == "relic" || family == "specialRelic") {
        stroke({{-18,-6},{0,-32},{18,-6},{14,8},{18,28},{-18,28},{-14,8},{-18,-6}});
        stroke({{-12,-2},{0,-18},{12,-2}}); stroke({{-6,10},{0,2},{6,10},{0,18},{-6,10}});
    } else if (family == "legacy" || family == "warlordFounding") {
        stroke({{-30,-23},{-14,-10},{0,-31},{14,-10},{30,-23},{23,25},{-23,25},{-30,-23}});
        stroke({{-23,14},{23,14}}); stroke({{-5,-2},{0,-9},{5,-2},{0,5},{-5,-2}});
    } else if (family == "monsterHunt") {
        stroke({{-14,-19},{-30,-32},{-27,-7},{-20,3},{-18,18},{-8,20},{-8,29},{8,29},{8,20},
            {18,18},{20,3},{27,-7},{30,-32},{14,-19},{0,-24},{-14,-19}});
        stroke({{-14,-3},{-5,1}}); stroke({{5,1},{14,-3}}); stroke({{0,12},{0,19}});
    } else if (family == "practiceReform" || family == "publicWorks" || family == "neutralMarket" ||
        family == "classMarket" || family.ends_with("Shop")) {
        stroke({{-15,-26},{-29,-18},{-21,24},{-12,20}});
        stroke({{15,-26},{29,-18},{21,24},{12,20}});
        stroke({{-14,-25},{14,-25},{17,-22},{17,25},{14,28},{-14,28},{-17,25},{-17,-22},{-14,-25}});
        stroke({{-9,-15},{9,-15}});
        if (family == "publicWorks") stroke({{-8,17},{8,-1},{2,-6},{12,4}});
        else if (family == "practiceReform") stroke({{-8,11},{-4,18},{4,19},{9,10},{7,2},{1,4},{-1,12},{-8,11}});
        else if (family == "stockShop") stroke({{-8,1},{8,1},{8,17},{-8,17},{-8,1},{8,17}});
        else if (family == "neutralMarket") {
            stroke({{-10,1},{10,1},{5,-4}}); stroke({{10,13},{-10,13},{-5,18}});
        } else if (family == "foodShop") {
            stroke({{0,-4},{0,18}}); stroke({{-7,0},{0,5},{7,0}}); stroke({{-7,8},{0,13},{7,8}});
        } else if (family == "housingShop") {
            stroke({{-10,6},{0,-4},{10,6},{7,6},{7,17},{-7,17},{-7,6},{-10,6}});
        } else if (family == "knowledgeShop") {
            stroke({{-10,0},{0,3},{10,0},{10,15},{0,18},{-10,15},{-10,0}}); stroke({{0,3},{0,18}});
        } else stroke({{0,-4},{7,5},{0,14},{-7,5},{0,-4}});
    } else {
        stroke({{0,-32},{9,-10},{31,-10},{14,5},{21,29},{0,15},{-21,29},{-14,5},{-31,-10},{-9,-10},{0,-32}});
    }
    if (removal) stroke({{-26,29},{27,-28}});
    if (node.signature) {
        SDL_SetRenderDrawColor(renderer, 242, 208, 125, 255);
        stroke({{0,-11},{4,-4},{11,0},{4,4},{0,11},{-4,4},{-11,0},{-4,-4},{0,-11}}, {39,-37});
    }
    if (node.risky) {
        SDL_SetRenderDrawColor(renderer, 250, 161, 131, 255);
        stroke({{0,-12},{12,9},{-12,9},{0,-12}}, {39,37});
        stroke({{0,-4},{0,4}}, {39,37});
    }
}

}

void View::refreshLife(const Snapshot& snapshot)
{
    const bool readOnly = session_.previewing();
    const bool busy = session_.busy();
    const bool rebuild = lifeRevision_ != session_.viewRevision() || lifeReadOnly_ != readOnly;
    if (!rebuild && !lifeDirty_ && lifeBusy_ == busy) return;
    if (shopPressed_ && (rebuild || busy)) cancelInput();
    if (rebuild) {
        const auto actor = life_.actor, current = life_.current, decision = life_.decision;
        const bool wasShop = life_.shop.has_value();
        life_ = session_.lifeMap(true);
        lifeRevision_ = session_.viewRevision();
        if (!readOnly) {
            if (session_.currentDraft(lifeDraft_) && !lifeDraft_.empty()) life_ = lifeDraft_.reading();
            else {
                lifeDraft_ = session_.shopDraft();
                lifePick_.reset();
            }
        }
        if (!readOnly && (life_.shop || life_.shopSpecialty)) {
            if (shopDraft_.empty() || shopNode_ != life_.current || !session_.currentDraft(shopDraft_)) {
                shopDraft_ = session_.shopDraft();
                shopNode_ = life_.current;
                shopPage_ = 0;
                shopError_.clear();
                shopConstruction_ = life_.shop && std::ranges::any_of(life_.shop->offers, [](const ShopItem& item) {
                    return item.kind == "structure";
                });
            } else life_ = shopDraft_.reading();
        }
        if (actor != life_.actor || current != life_.current || decision != life_.decision || wasShop != life_.shop.has_value()) {
            relicEquipSlot_.reset();
            relicDestination_.reset();
            lifeReadingChoice_.reset();
            lifeWorldFilter_.clear();
            resetShopSelection();
            lifeRoute_ = false;
            lifeChartOverview_ = false;
            lifeTarget_.clear();
            heirloomPicks_.clear();
            if (!life_.current.empty()) lifeNode_ = life_.current;
            else if (actor != life_.actor) lifeNode_.clear();
            element("life-inspector").SetScrollTop(0);
        }
        if (lifePinActor_ != life_.actor) {
            lifePinActor_ = life_.actor;
            lifePins_.clear();
        }
        if (!lifePins_.empty()) {
            std::erase_if(lifePins_, [&](const auto& id) {
                const auto node = std::ranges::find(life_.nodes, id, &LifeNode::id);
                return node == life_.nodes.end() || !plannedLifeRoute(life_, {static_cast<std::size_t>(node - life_.nodes.begin())});
            });
        }
        lifePlan_ = plannedLifeRoute(life_, pinIndices(life_, lifePins_)).value_or(std::vector<std::size_t>{});
    }
    lifeReadOnly_ = readOnly;
    lifeBusy_ = busy;
    lifeDirty_ = false;
    const bool disabled = readOnly || busy || snapshot.terminal;
    const auto* recap = session_.lifeResolution();
    const bool showRecap = !readOnly && recap && recap->ready && dismissedLifeRecap_ != session_.generation();
    const bool enteringRecap = showRecap && (!recapPassage_ || recapPassageGeneration_ != session_.generation());
    if (enteringRecap) {
        const auto steps = session_.calendarSteps();
        recapPassage_ = PassagePlayback{{recap->start, std::max(recap->start, recap->after.second), steps[1], steps[3]}};
        recapPassageGeneration_ = session_.generation();
    } else if (!showRecap) recapPassage_.reset();
    const bool choosing = !life_.candidates.empty() && !showRecap && life_.decision != "Heirloom vault overflow";
    const auto selectedCandidate = std::ranges::find(life_.candidates, candidateId_, &LifeCandidate::id);
    if (!choosing || selectedCandidate == life_.candidates.end()) {
        candidateId_.clear();
        candidateAtlas_ = founderDossier_ = false;
        candidateTap_.reset();
    }
    const bool showShop = life_.shop && !lifeRoute_ && !choosing && !showRecap;
    const bool founder = choosing && life_.choosingFounder;
    const bool rail = choosing && !founder;
    const bool inspecting = life_.status && (prestigeLedger_ || !inspectedHeirloom_.empty());
    if (lifeDecisionSubmitted_ && !busy && !session_.lifePending()) lifeDecisionSubmitted_ = false;
    const bool showDecision = !lifeDecisionSubmitted_ && !readOnly && !choosing && !showRecap && !showShop && !life_.shop && !life_.decision.empty() &&
        !lifeChartOverview_ && !inspecting && !(life_.decision == "Crossroads" && life_.progress);
    const bool world = showDecision && life_.atlasDecision;
    if (world && life_.decision == "Crossroads" && lifeWorldFilter_.empty()) {
        const auto eligible = [&](std::string_view mode) {
            return std::ranges::any_of(life_.choices, [&](const LifeChoice& choice) {
                return choice.command.kind == "vassalSelectLifeOption" && choice.reason.empty() && crossroadsMode(choice) == mode;
            });
        };
        lifeWorldFilter_ = eligible("move") ? "move" : eligible("build") ? "build" : "tour";
    }
    // The vault can precede the first appointment, with no Life Map to
    // return to. Keep its selections live while the Atlas is visible.
    const bool minimizedVault = lifeChartOverview_ && !showRecap && life_.decision == "Heirloom vault overflow";
    syncLifeAtlas(choosing || world || minimizedVault);
    refreshLifeTargets(snapshot);
    const bool enteringChooser = choosing && !document_->IsClassSet("life-choosing");
    document_->SetClass("life-choosing", choosing);

    auto& screen = element("life-screen");
    auto& inspector = element("life-inspector");
    auto& overlay = element("life-overlay");
    auto& dockAction = element("dock-action");
    auto* focus = context_.GetFocusElement();
    const auto opener = focus ? focus->GetObserverPtr() : Rml::ObserverPtr<Rml::Element>{};
    const auto focusOp = focus ? focus->GetAttribute<Rml::String>("data-op", "") : "";
    const auto focusId = focus ? focus->GetAttribute<Rml::String>("data-id", "") : "";
    const bool keyboard = focus && focus->IsPseudoClassSet("focus-visible");
    const bool hadDockFocus = focus == &dockAction;
    refreshShopLayout(showShop, disabled);
    const auto updateMarkup = [](Rml::Element& target, std::string& cache, std::string next) {
        if (next == cache) return;
        const auto scroll = target.GetScrollTop();
        target.SetInnerRML(cache = std::move(next));
        target.SetScrollTop(scroll);
    };

    const auto hud = choosing ? std::string{} :
        vassalHud(life_, [this](std::string_view icon) { return cardIcon(icon); });
    screen.SetClass("with-hud", !hud.empty());
    element("life-hud").SetClass("shown", !hud.empty());
    screen.SetClass("choosing", choosing);
    screen.SetClass("with-candidate-rail", rail || (founder && candidateAtlas_));
    screen.SetClass("founder-atlas-preview", founder && candidateAtlas_);
    updateMarkup(element("life-hud"), lifeHudMarkup_, hud);

    const auto node = std::ranges::find(life_.nodes, lifeNode_, &LifeNode::id);
    const bool showGraph = !choosing && !minimizedVault;
    screen.SetClass("with-route", showGraph);
    screen.SetClass("next-choices", life_.nextChoicesOnly);
    std::string graph;
    if (showGraph && life_.nextChoicesOnly) {
        const auto location = std::ranges::find(snapshot.regions, life_.region, &Region::id);
        const auto place = location != snapshot.regions.end() ? country(*location) : "country-plain";
        auto& route = element("life-route");
        if (route.GetAttribute<Rml::String>("data-land", "") != place)
            route.SetAttribute("data-land", place);
        const auto count = std::ranges::count(life_.nodes, NodeStatus::available, &LifeNode::status);
        graph = "<div class=\"next-choices-page\"><h2>" +
            escape(count ? "Choose a path" :
                life_.decision.empty() ? "Your path" : life_.decision) + "</h2>";
        if (count) graph += count > 5 ? "<div class=\"next-choice-cards compact\">" : "<div class=\"next-choice-cards\">";
        for (const auto& entry : life_.nodes) {
            if (entry.status != NodeStatus::available) continue;
            graph += "<button class=\"button next-choice-card\" data-op=\"life-enter\" data-id=\"" +
                escape(entry.id) + "\" aria-label=\"" + escape(entry.label) + "\"" +
                (disabled ? " disabled=\"disabled\"" : "") + ">";
            if (count <= 5)
                graph += "<div class=\"next-choice-art path-" + std::string(nextChoiceArt(entry.icon)) + "\"></div>";
            graph += "<strong>" + escape(entry.label) + "</strong><span>" + escape(entry.description) + "</span>";
            if (entry.risky) graph += "<small>Risk of death</small>";
            graph += "</button>";
        }
        if (count) graph += "</div>";
        if (!life_.decision.empty() && !life_.progress && !showDecision && !showShop && !inspecting && !showRecap) {
            const auto resume = lifeChartOverview_ && !life_.shop && !count ?
                pausedRelic(life_, heirloomPicks_, relicDestination_.has_value(), disabled) : std::string{};
            if (life_.shop && !count) {
                const auto& shop = *life_.shop;
                graph += "<div class=\"paused-market\"><div>" + escape(shop.region) + "</div><p>" +
                    std::string(shop.changed ? "Draft total" : "On leaving") + " · " +
                    escape(shop.total) + "</p>" + button("life-open-decision", {},
                        shop.realm ? "Return to Court" : "Return to shop", "decision", {}, disabled) + "</div>";
            } else graph += resume.empty() ? button("life-open-decision", {}, "Open " + life_.decision,
                "decision", {}, disabled) : resume;
        } else if (readOnly) graph += "<p class=\"quiet\">Return to Present to enter a node.</p>";
        graph += "</div>";
    } else if (showGraph) {
        for (const auto& entry : life_.nodes) {
            const bool pinned = std::ranges::find(lifePins_, entry.id) != lifePins_.end();
            const bool chosen = entry.id == lifeNode_;
            graph += "<button class=\"button life-node " + std::string(nodeClasses[static_cast<std::size_t>(entry.status)]) +
                (chosen ? " chosen" : "") + (pinned ? " pinned" : "") + "\" data-op=\"life-node\" data-id=\"" + escape(entry.id) +
                "\" aria-pressed=\"" + (chosen ? "true" : "false") +
                "\" data-help=\"" + (chosen ? "" : escape(entry.label + (entry.detail.empty() ? "" : " · " + entry.detail))) +
                "\" aria-label=\"" + escape(entry.label + (entry.signature ? ", Signature" : "") +
                    (entry.risky ? ", Risk" : "") + (pinned ? ", Pinned" : "")) +
                "\" style=\"left:" + number(nodeX(entry), 2) + "%;top:" + number(nodeY(life_, entry), 2) + "%;\"></button>";
        }
        graph += "<p class=\"life-legend\"><span style=\"color:#92e8bd;\">Available</span> · "
            "<span class=\"gold\">Current</span> · <span style=\"color:#9fbfcf;\">Completed</span> · Locked" +
            std::string(lifePins_.empty() ? "" : " · <span class=\"life-pin-legend\">Planned route</span>") + "</p>";
    }
    updateMarkup(element("life-route-plane"), lifeRouteMarkup_, std::move(graph));

    std::string candidates;
    if (rail) {
        candidates = "<div class=\"life-rail-head\"><h2>Choose a Vassal</h2>";
        if (life_.canReroll)
            candidates += button("life-reroll", {}, "Reroll candidates", "decision",
                "Generate a new pool. Free and unlimited.", disabled);
        candidates += button("life-close-chooser", {}, "Close") + "</div>" +
            candidateCards(life_, candidateId_, disabled);
    } else if (founder && candidateAtlas_) {
        candidates = "<div class=\"life-rail-head\"><h2>" + escape(selectedCandidate->name) + "</h2>" +
            button("life-candidate-back", {}, "Back to dossier") + "</div>";
    }
    updateMarkup(element("life-candidate-rail"), lifeCandidateMarkup_, std::move(candidates));

    const bool armed = life_.decision.empty() && node != life_.nodes.end() && node->status == NodeStatus::available;
    const bool canReopen = (node != life_.nodes.end() && node->status == NodeStatus::current) ||
        (!life_.decision.empty() && life_.current.empty());
    const bool showRouteAction = showGraph && !life_.nextChoicesOnly && !lifeDecisionSubmitted_ && !showShop && !showRecap && !showDecision && !inspecting &&
        (armed || (canReopen && !life_.progress));

    std::string reading;
    if (showGraph && !life_.nextChoicesOnly && !showShop && node != life_.nodes.end() && !showDecision && !showRecap && !inspecting) {
        reading = nodeInspection(life_, *node);
        if (!readOnly && (std::ranges::find(lifePins_, node->id) != lifePins_.end() ||
                plannedLifeRoute(life_, {static_cast<std::size_t>(node - life_.nodes.begin())}))) {
            const bool pinned = std::ranges::find(lifePins_, node->id) != lifePins_.end();
            reading += button("life-pin", node->id, pinned ? "Remove pin" : "Pin route", "decision",
                "Plan a route through this node.");
        }
        if (!lifePins_.empty()) reading += button("life-clear-pins", {}, "Clear pins");
        if (node->status == NodeStatus::completed) {
            for (const auto& [second, event] : life_.events)
                reading += "<p class=\"quiet life-entry\">" + std::to_string(second) + " s · " + escape(event) + "</p>";
        }
        positionLifeReader();
    }
    if (!showShop && !showDecision && !showRecap && !inspecting) {
        if (readOnly && !life_.nextChoicesOnly) reading += "<p class=\"quiet\">Preview · Return to Live to act.</p>";
        else if (life_.progress) {
            const auto [start, end] = *life_.progress;
            const auto shown = std::clamp(snapshot.second, start, end);
            const auto fraction = end > start ? double(shown - start) / double(end - start) : 1.;
            reading += "<p class=\"life-summary\">Resolving " + escape(life_.decision) + "</p><div class=\"progress life-pending-progress\">"
                "<div class=\"progress-fill\" style=\"width:" + number(100 * fraction) + "%;\"></div>"
                "<div class=\"life-pending-gleam\" aria-hidden=\"true\"><span></span></div></div>";
        } else if (busy) reading += "<p class=\"pending\">Applying decision…</p>";
    }
    inspector.SetClass("shown", !reading.empty());
    updateMarkup(inspector, lifeInspectorMarkup_, std::move(reading));

    std::string mode, title, html, actions, worldReading, optionReading, family;
    const bool relicDecision = showDecision && !world && !life_.shopSpecialty &&
        std::ranges::any_of(life_.choices, [](const LifeChoice& choice) {
            return choice.destination != LifeChoice::Destination::none ||
                (choice.command.kind == "vassalSelectLifeOption" && choice.preview && choice.preview->incoming);
        });
    const bool recapChoosesVassal = showRecap && recap->ended && !snapshot.terminal;
    bool showConfirm = false, canConfirm = false;
    if (showRecap) {
        mode = "recap";
        if (enteringRecap) html = lifeRecap(*recap, session_.calendarSteps());
        if (!recapChoosesVassal)
            actions = button("life-continue", {}, snapshot.terminal ? "View run outcome" : "Continue", "decision primary");
    } else if (inspecting) {
        mode = prestigeLedger_ ? "ledger" : "heirlooms";
        title = prestigeLedger_ ? "Prestige ledger" : "Heirlooms";
        html = prestigeLedger_ ? prestigeLedger(*life_.status) :
            heirloomInventory(*life_.status, inspectedHeirloom_, heirloomNextPage_);
    } else if (founder && !candidateAtlas_) {
        mode = founderDossier_ ? "dossier" : "founder";
        title = founderDossier_ ? selectedCandidate->name : "Who will lead your people?";
        html = founderDossier_ ?
            candidateDossier(life_, *selectedCandidate, [this](std::string_view icon) { return cardIcon(icon); }) :
            candidateCards(life_, candidateId_, disabled);
    } else if (showDecision && life_.shopSpecialty) {
        mode = "specialty";
        title = life_.decision;
        const auto node = std::ranges::find(life_.nodes, life_.current, &LifeNode::id);
        if (node != life_.nodes.end()) family = node->icon;
        html = shopSpecialties(snapshot, disabled);
    } else if (relicDecision) {
        mode = "decision";
        title = life_.decision == "Crossroads" || !std::ranges::any_of(life_.choices, [](const auto& choice) {
            return choice.command.kind == "vassalSelectLifeOption";
        }) ? "Relic reward" : life_.decision;
        family = "relic";
        html = relicChoices(disabled);
    } else if (showDecision) {
        const bool inventory = life_.decision == "Successor's Heirlooms" || life_.decision == "Heirloom vault overflow";
        const auto hasChoice = [&](std::string_view command) {
            return std::ranges::any_of(life_.choices, [&](const LifeChoice& choice) { return choice.command.kind == command; });
        };
        mode = world ? "world" : inventory ? "inventory" :
            hasChoice("vassalChooseDevelopmentStat") ? "development" :
            hasChoice("vassalChooseCommission") ? "commission" : "decision";
        title = life_.decision;
        if (mode == "commission") title = "Choose a Commission";
        if (mode == "development") title = "LEVEL UP";
        const bool illustrated = mode == "decision";
        const bool crossroads = world && life_.decision == "Crossroads";
        if (inventory) {
            const bool overflow = life_.decision == "Heirloom vault overflow";
            title = overflow ? "Keep six heirlooms" : "Heirlooms";
            const auto count = std::to_string(heirloomPicks_.size());
            const auto free = (overflow ? 6u : 3u) - heirloomPicks_.size();
            const auto remaining = life_.choices.size() - heirloomPicks_.size();
            const auto text = overflow ? count + " / 6 kept · " +
                (free ? "Choose " + std::to_string(free) + " more. The rest will be lost." :
                 std::to_string(remaining) + (remaining == 1 ? " heirloom will" : " heirlooms will") +
                    " be lost forever. Remove a selection to swap.") :
                count + " / 3 equipped · " + (free ? "Choose in slot order. Unused heirlooms stay in the vault." :
                    "All slots filled. Remove a selection to swap.");
            html += "<p class=\"gold life-state\">" + text + "</p>";
        } else if (!life_.decisionDetail.empty() && mode != "development")
            html += "<p class=\"quiet life-state\">" + escape(life_.decisionDetail) + "</p>";
        if (!life_.succession.empty()) html += "<p class=\"gold life-state\">" + escape(life_.succession) + "</p>";
        if (busy || life_.progress) html += "<p class=\"quiet\">" + std::string(
            life_.progress ? "Resolving decision…" : "Applying decision…") + "</p>";
        const double prestige = life_.status ? life_.status->prestige : 0;
        if (crossroads) {
            // world-screen.js: Move, Build a route and Tour as illustrated action
            // cards. Each quotes its selected option or its cheapest legal one.
            html += "<div class=\"life-world-modes\">";
            constexpr std::array<std::array<std::string_view, 2>, 3> modes{{
                {"move", "Move"}, {"build", "Build a route"}, {"tour", "Tour"}}};
            for (const auto& [id, label] : modes) {
                std::vector<const LifeChoice*> group, open;
                for (const auto& choice : life_.choices)
                    if (choice.command.kind == "vassalSelectLifeOption" && crossroadsMode(choice) == id) {
                        group.push_back(&choice);
                        if (choice.reason.empty()) open.push_back(&choice);
                    }
                const auto& priced = open.empty() ? group : open;
                const auto chosen = std::ranges::find_if(group, &LifeChoice::selected);
                const auto cheapest = std::ranges::min_element(priced, {}, [](const LifeChoice* choice) {
                    const auto& quote = choice->preview;
                    return quote ? std::pair{quote->prestigeCost, quote->time[0] * 1e6 + quote->time[1] * 6 + quote->time[2]}
                                 : std::pair{0., 0.};
                });
                const LifeChoice* quoted = chosen != group.end() ? *chosen : cheapest != priced.end() ? *cheapest : nullptr;
                const bool varies = quoted && quoted->preview && std::ranges::any_of(priced, [&](const LifeChoice* choice) {
                    return choice->preview && choice->preview->prestigeGain != quoted->preview->prestigeGain;
                });
                const bool from = quoted && chosen == group.end() && quoted->preview &&
                    std::ranges::any_of(priced, [&](const LifeChoice* choice) {
                        return choice->preview && (choice->preview->prestigeCost != quoted->preview->prestigeCost ||
                            choice->preview->time != quoted->preview->time);
                    });
                const bool active = lifeWorldFilter_ == id;
                std::string summary;
                const auto count = std::to_string(open.size());
                if (id == "move") {
                    std::vector<double> rewards;
                    for (const auto* choice : open)
                        if (choice->preview && std::ranges::find(rewards, choice->preview->prestigeGain) == rewards.end())
                            rewards.push_back(choice->preview->prestigeGain);
                    std::ranges::sort(rewards);
                    summary = count + " nearby settlement" + (open.size() == 1 ? "" : "s");
                    if (!rewards.empty()) {
                        summary += "\n+" + number(rewards.front());
                        if (rewards.size() > 1) summary += " to +" + number(rewards.back());
                        summary += " Prestige";
                    }
                } else if (id == "build") {
                    summary = count + " possible road" + (open.size() == 1 ? "" : "s");
                } else if (!group.empty()) {
                    summary = group.front()->preview && !group.front()->preview->summary.empty() ?
                        group.front()->preview->summary : group.front()->label;
                } else summary = "No local activity is available";
                const bool randomTour = id == "tour" && !group.empty() && group.front()->preview &&
                    !group.front()->preview->summary.empty();
                std::optional<LifePreview> cost;
                if (quoted && quoted->preview) {
                    cost = *quoted->preview;
                    if (chosen == group.end() && varies) cost->prestigeGain = 0;
                }
                ChoiceCardSpec card{.op = "life-world-mode", .inspectOp = "life-world-mode", .id = std::string(id),
                    .title = id == "tour" && !randomTour ? "Local activity" : std::string(label),
                    .art = "deed-" + std::string(id),
                    .summary = summary, .faceLabel = from ? "From" : active ? (chosen == group.end() ? "Pick target" : "Selected") : "Choose",
                    .footerLabel = std::string(from ? "From " : "Choose ") + std::string(label),
                    // The native world column is narrower than the browser's, so the
                    // three 282-unit columns shrink to fit beside the map.
                    .width = 270};
                card.selected = active;
                card.disabled = disabled || open.empty();
                card.unaffordable = cost && cost->prestigeCost > prestige;
                card.cost = cost ? &*cost : nullptr;
                html += actionCard(card);
            }
            html += "</div>";
        }
        family = [&] {
            const auto node = std::ranges::find(life_.nodes, life_.current, &LifeNode::id);
            return node == life_.nodes.end() ? std::string{} : node->icon;
        }();
        const auto deed = [](std::string_view type) {
            if (type == "crossroads") return "deed-move";
            if (type == "crisis" || type == "monsterHunt" || type == "campaign") return "deed-crisis";
            if (type == "patronage") return "deed-patronage";
            if (type == "development" || type == "training") return "deed-training";
            if (type == "settlement" || type == "founding") return "deed-founding";
            if (type == "legacy" || type == "legacyPlus") return "deed-legacy";
            return "deed-discovery";
        };
        // simpleOutcomes: personal choices state every effect; others show art.
        const bool outcomes = family == "patronage" || family == "development";
        const auto optionCount = std::ranges::count_if(life_.choices, [](const LifeChoice& choice) {
            return choice.command.kind == "vassalSelectLifeOption" && choice.art.empty();
        });
        const double cardWidth = std::min(400., std::floor((2256. - 16. * static_cast<double>(optionCount - 1)) /
            static_cast<double>(std::max<std::ptrdiff_t>(1, optionCount))));

        const auto confirmationCount = std::ranges::count_if(life_.choices, [](const LifeChoice& choice) {
            return choice.command.kind == "vassalConfirmLifeNode";
        });
        showConfirm = confirmationCount == 1 || (confirmationCount == 0 &&
            (world || (illustrated && hasChoice("vassalSelectLifeOption"))));
        const LifePreview* preview = nullptr;
        html += std::string("<div class=\"life-choice-grid") + (illustrated ? " illustrated" : "") +
            (inventory && life_.choices.size() > 9 ? " many" : "") +
            (illustrated && lifeReadingChoice_ ? " with-reading" : "") + "\">";
        for (std::size_t i = 0; i < life_.choices.size(); ++i) {
            const auto& choice = life_.choices[i];
            const bool selected = choice.selected || (!readOnly && lifePick_ == i);
            if (crossroads && choice.command.kind == "vassalSelectLifeOption" && crossroadsMode(choice) != lifeWorldFilter_) continue;
            if (!lifeTarget_.empty() && !choice.target.empty() && lifeTarget_ != choice.target && !selected) continue;
            if (choice.command.kind == "vassalConfirmLifeNode") {
                if (crossroads && std::ranges::none_of(life_.choices, [&](const LifeChoice& option) {
                    return option.selected && crossroadsMode(option) == lifeWorldFilter_;
                })) continue;
                if (confirmationCount > 1) html += decisionCard(i, choice, false, disabled);
                else canConfirm = choice.reason.empty() && !disabled;
                if (!preview && choice.preview) preview = &*choice.preview;
                continue;
            }
            if (world && !choice.target.empty() && lifeTarget_.empty() && !selected) continue;
            // Crossroads targets are picked on the map; the reading names them.
            if (crossroads && choice.command.kind == "vassalSelectLifeOption") {
                if (selected && choice.preview) preview = &*choice.preview;
                continue;
            }
            if (mode == "development" && choice.preview && !choice.preview->effects.empty()) {
                html += levelTablet(i, choice, selected, lifePick_ && !selected, disabled);
                continue;
            }
            if (illustrated && choice.command.kind == "vassalSelectLifeOption" && choice.art.empty()) {
                ChoiceCardSpec card{.op = "life-choice", .inspectOp = "life-inspect-choice", .id = std::to_string(i),
                    .title = choice.label, .art = deed(family),
                    .faceLabel = "Inspect", .help = choice.reason.empty() ? choice.detail : choice.reason,
                    .footerLabel = "Choose " + choice.label, .width = cardWidth};
                card.selected = selected;
                card.disabled = disabled || !choice.reason.empty();
                card.unaffordable = choice.preview && choice.preview->prestigeCost > prestige;
                card.cost = choice.preview ? &*choice.preview : nullptr;
                if (outcomes && choice.preview) {
                    card.op = card.inspectOp = "life-choice";
                    html += outcomeCard(card, choice.preview->outcomes);
                } else html += actionCard(card);
                if (selected && choice.preview) preview = &*choice.preview;
                continue;
            }
            const auto card = decisionCard(i, choice,
                selected || std::ranges::find(heirloomPicks_, i) != heirloomPicks_.end(), disabled);
            html += card;
            if (selected && choice.preview) preview = &*choice.preview;
        }
        html += "</div>";
        if (illustrated && lifeReadingChoice_ && *lifeReadingChoice_ < life_.choices.size()) {
            const auto& choice = life_.choices[*lifeReadingChoice_];
            optionReading = "<div class=\"life-reader-title\"><h3>" +
                escape(choice.label) + "</h3>" + button("life-close-choice-reading", {}, "Close") + "</div>";
            if (choice.preview) optionReading += decisionPreview(*choice.preview);
            else optionReading += "<p>" + escape(choice.detail) + "</p>";
        } else if (world) {
            worldReading = preview ? decisionPreview(*preview) : "<p class=\"quiet\">Choose a highlighted target or option.</p>";
        } else if (preview && !illustrated && mode != "development") html += decisionPreview(*preview);
        const auto confirmation = std::ranges::find_if(life_.choices, [](const LifeChoice& choice) {
            return choice.command.kind == "vassalConfirmLifeNode" && !choice.reason.empty();
        });
        if (confirmation != life_.choices.end()) html += "<p class=\"vassal-risk\">" + escape(confirmation->reason) + "</p>";
        if (!lifeTarget_.empty() && !crossroads) html += button("life-all-targets", {}, "Show all targets");
        // The browser has no Clear choice: picking another option replaces the pick.
        if (mode == "development") {
            const bool ready = lifePick_ && *lifePick_ < life_.choices.size();
            html += "<div class=\"level-plaque-slot\"><button class=\"level-plaque" + std::string(ready ? " ready" : "") +
                "\" data-op=\"life-finish-choice\"" + (disabled || !ready ? " disabled=\"disabled\"" : "") + ">" +
                paintedPanel() + "<span>" + escape(ready ? "Level up " + life_.choices[*lifePick_].label :
                    "Choose an attribute") + "</span></button></div>";
        }
        if (inventory) {
            const bool overflow = life_.decision == "Heirloom vault overflow";
            const auto label = overflow ? "Keep six & discard " + std::to_string(life_.choices.size() - 6) :
                heirloomPicks_.empty() ? "Continue unequipped" : "Equip " + std::to_string(heirloomPicks_.size()) +
                    (heirloomPicks_.size() == 1 ? " heirloom" : " heirlooms");
            actions += button("life-inheritance", {}, label,
                "decision primary", {}, disabled || (overflow && heirloomPicks_.size() != 6));
        }
    }

    const bool opened = lifeModal_.empty() && !mode.empty();
    const bool closed = mode.empty() && !lifeModal_.empty();
    const bool chooserChanged = choosing && (enteringChooser || mode != lifeModal_);
    if (!mode.empty() || readOnly || !session_.error().empty()) stopDecisionClose();
    const bool preserveClosingContents = decisionClose_ && mode.empty();
    // Appointments render the calendar below their scrim. Other decisions
    // may take over the wheel's space for an action or a target preview.
    document_->SetClass("life-dock-covered", !choosing && !mode.empty() && mode != "recap");
    // Keep the graph geometry intact for Minimize. While a decision covers
    // it, both SDL and RmlUi must treat the lower band as part of the dialog.
    document_->SetClass("full-decision", showShop || (mode == "decision" && relicDecision) || mode == "inventory");
    if (rail || mode == "dossier") {
        setDockAction(DockActionSlot::lowerLeft, "Confirm", DockActionIcon::check, "life-appoint",
            !disabled && selectedCandidate != life_.candidates.end());
    } else if (recapChoosesVassal) {
        setDockAction(DockActionSlot::lowerLeft, "Choose Vassal", DockActionIcon::person, "life-continue", !busy);
    } else if (showConfirm) {
        setDockAction(DockActionSlot::lowerRight, canConfirm ? "Confirm" : world ? "Pick target" : "Choose first",
            canConfirm ? DockActionIcon::check : DockActionIcon::enter, "life-confirm-choice", canConfirm);
    } else if (minimizedVault) {
        setDockAction(DockActionSlot::lowerLeft, "Return to vault", DockActionIcon::enter, "life-open-decision", !disabled);
    } else if (showRouteAction) {
        const auto label = armed ? "Enter" : life_.shop ? "Return to Shop" : "Open decision";
        setDockAction(DockActionSlot::lowerRight, label, DockActionIcon::enter,
            armed ? "life-enter-armed" : "life-open-decision", !disabled);
    } else if (!showShop) clearDockAction();
    if (mode != lifeModal_) {
        element("map").SetClass("life-world", world);
        overlay.SetClassNames(preserveClosingContents ? "shown decision closing" : mode.empty() ? "" : "shown " + mode);
        element("life-tableau").SetAttribute("aria-modal", mode == "world" ? "false" : "true");
        element("life-tableau").SetAttribute("aria-labelledby", mode == "recap" ? "recap-headline" : "life-tableau-title");
        auto& close = element("life-tableau-close");
        close.SetInnerRML(showDecision ? "Minimize" : "Close");
        if (mode == "recap") close.SetAttribute("disabled", "");
        else close.RemoveAttribute("disabled");
        element("life-tableau-body").SetScrollTop(0);
        lifeModal_ = std::move(mode);
    }
    element("map").SetClass("crossroads-world", world && life_.decision == "Crossroads");
    auto titleMarkup = escape(title);
    if (lifeModal_ == "development" && life_.status) {
        // vassal-level-up-modal-pixi.js: one amber stud per queued level, at most five.
        const auto queued = static_cast<int>(life_.status->pendingLevels);
        titleMarkup = "<span class=\"level-banner-title\">" + titleMarkup + "</span><span class=\"level-pips\">";
        if (queued > 5) titleMarkup += "<span class=\"level-pip-more\">+" + std::to_string(queued - 5) + "</span>";
        for (int i = 0; i < std::min(queued, 5); ++i) titleMarkup += "<span class=\"level-pip\"></span>";
        titleMarkup += "</span>";
    }
    if (!preserveClosingContents) {
        const auto identity = lifeModal_ == "dossier" && selectedCandidate != life_.candidates.end() ?
            std::string_view(selectedCandidate->identity) :
            lifeModal_ == "development" && life_.status ? std::string_view(life_.status->identity) : "";
        overlay.SetClass("vault-overflow", lifeModal_ == "inventory" && life_.decision == "Heirloom vault overflow");
        overlay.SetClass("relic-decision", relicDecision && lifeModal_ == "decision");
        overlay.SetClass("class-warrior", identity == "warrior");
        overlay.SetClass("class-scholar", identity == "scholar");
        overlay.SetClass("beside-crest", !hud.empty() &&
            (lifeModal_ == "decision" || lifeModal_ == "specialty" || lifeModal_ == "world" || lifeModal_ == "inventory"));
        element("life-tableau-title").SetAttribute("data-family", family);
        updateMarkup(element("life-tableau-title"), lifeTitle_, std::move(titleMarkup));
        if (!showRecap || enteringRecap) updateMarkup(element("life-tableau-body"), lifeModalMarkup_, std::move(html));
        element("life-option-reading").SetClass("shown", !optionReading.empty());
        updateMarkup(element("life-option-reading"), lifeReadingMarkup_, std::move(optionReading));
        updateMarkup(element("life-world-reading"), lifeWorldMarkup_, std::move(worldReading));
        updateMarkup(element("life-tableau-actions"), lifeActionsMarkup_, std::move(actions));
    }
    overlay.SetClass("recap-dock-next", recapChoosesVassal);
    if (!dialog_) {
        if (enteringRecap) {
            if (recapChoosesVassal) dockAction.Focus(keyboard);
            else if (auto* next = element("life-tableau-actions").QuerySelector("button")) next->Focus(keyboard);
        } else if (chooserChanged) {
            // Start keyboard navigation on a real choice, including after
            // the birthplace preview.
            auto& panel = element(lifeModal_.empty() ? "life-candidate-rail" : "life-tableau");
            auto* first = panel.QuerySelector(candidateAtlas_ && founder ? "[data-op=life-candidate-back]" :
                founderDossier_ ? "[data-op=life-candidate-focus]" : "[data-op=life-candidate]");
            if (first) first->Focus(keyboard);
        } else if (opened) {
            lifeModalOpener_ = opener;
            auto* first = relicDecision || lifeModal_ == "inventory" ?
                overlay.QuerySelector("button.relic-row:not([disabled])") : nullptr;
            (first ? *first : element("life-tableau-close")).Focus(keyboard);
        } else if (closed) {
            if (dockActionSlot_ && !dockAction.HasAttribute("disabled")) dockAction.Focus(keyboard);
            else if (auto* resume = screen.QuerySelector("[data-op=life-open-decision]")) resume->Focus(keyboard);
            else if (auto* opener = lifeModalOpener_.get()) opener->Focus(keyboard);
            lifeModalOpener_.reset();
        } else if (keyboard && focusOp.starts_with("life-") && !hadDockFocus) {
            const auto selector = "[data-op=\"" + focusOp + "\"]" +
                (focusId.empty() ? "" : "[data-id=\"" + escape(focusId) + "\"]");
            auto& root = showShop ? element("shop-decision") : lifeModal_.empty() ? screen : overlay;
            auto* next = root.QuerySelector(selector);
            if (relicDecision && !next) {
                // Discard replaces the three columns. Keep the keyboard in
                // the choices when Back or Undo removes its focused button.
                next = root.QuerySelector("button.relic-row.move:not([disabled])");
                if (!next) next = root.QuerySelector("button.relic-row:not([disabled])");
            }
            if (showShop && focusOp == "life-shop-page" && (!next || next->HasAttribute("disabled")))
                next = element("shop-composer").QuerySelector("[data-op=life-shop-page]:not([disabled])");
            if (next && !next->HasAttribute("disabled") && context_.GetFocusElement() != next) next->Focus(true);
        } else if (keyboard && hadDockFocus && !dockActionSlot_) {
            if (auto* next = element("life-route-plane").QuerySelector(".life-node.chosen")) next->Focus(true);
        }
    }
    if (shopFocusBoard_ && !dialog_) {
        shopFocusBoard_ = false;
        if (auto* target = element("shop-composer").QuerySelector(".valid-target:not(.chosen)")) {
            target->Focus(true);
            target->ScrollIntoView(Rml::ScrollAlignment::Nearest);
        }
    }
}

void View::positionLifeReader()
{
    const auto node = std::ranges::find(life_.nodes, lifeNode_, &LifeNode::id);
    if (node == life_.nodes.end()) return;
    const auto x = 50 + lifeRoutePan_.x + (nodeX(*node) - 50) * lifeRouteZoom_;
    const auto y = 50 + lifeRoutePan_.y + (nodeY(life_, *node) - 50) * lifeRouteZoom_;
    auto& reader = element("life-inspector");
    const auto anchor = number(std::clamp(x + (x < 48 ? 4.0 : -32.0), 0., 69.), 2) + "%";
    const auto vertical = number(std::clamp(11 + y * .89 - 14, 24., 60.), 2) + "%";
    if (reader.GetAttribute<Rml::String>("data-anchor", "") == anchor + vertical) return;
    reader.SetAttribute("data-anchor", anchor + vertical);
    reader.SetProperty("left", anchor);
    reader.SetProperty("top", vertical);
}

void View::syncLifeRouteCamera()
{
    const auto margin = (lifeRouteZoom_ - 1.f) * 50.f;
    lifeRoutePan_.x = std::clamp(lifeRoutePan_.x, -margin, margin);
    lifeRoutePan_.y = std::clamp(lifeRoutePan_.y, -margin, margin);
    auto& plane = element("life-route-plane");
    const auto scale = number(lifeRouteZoom_ * 100, 2) + "%";
    plane.SetProperty("left", number(lifeRoutePan_.x - margin, 2) + "%");
    plane.SetProperty("top", number(lifeRoutePan_.y - margin, 2) + "%");
    plane.SetProperty("width", scale);
    plane.SetProperty("height", scale);
    positionLifeReader();
}

void View::drawLifePaths()
{
    if (document_->IsClassSet("life-choosing") || life_.nextChoicesOnly) return;
    const auto area = bounds("life-route");
    const auto plane = bounds("life-route-plane");
    const SDL_Rect clip{static_cast<int>(area.x + 1), static_cast<int>(area.y + 1),
        static_cast<int>(area.w - 2), static_cast<int>(area.h - 2)};
    if (clip.w <= 0 || clip.h <= 0) return;
    SDL_SetRenderClipRect(renderer_, &clip);
    SDL_SetRenderDrawColor(renderer_, 12, 23, 29, 255);
    SDL_RenderFillRect(renderer_, &area);
    if (!lifeGate_) {
        Rml::Vector2i size;
        lifeGate_ = bridge_.LoadTexture(size, "/images/dark-fantasy/chronicle-gate-v1/chronicle-gate.png");
    }
    bridge_.DrawTextureWash(*lifeGate_, area, .22f);
    const auto point = [&](const LifeNode& node) {
        return SDL_FPoint{plane.x + static_cast<float>(plane.w * nodeX(node) / 100),
            plane.y + static_cast<float>(plane.h * nodeY(life_, node) / 100)};
    };
    for (const auto& [from, to] : life_.paths) {
        const auto& source = life_.nodes[from];
        const auto& target = life_.nodes[to];
        const auto status = target.status == NodeStatus::completed && source.status != NodeStatus::completed
            ? NodeStatus::locked : target.status;
        routeEdge(renderer_, point(source), point(target), nodeInks[static_cast<std::size_t>(status)], density_,
            status != NodeStatus::locked);
    }
    for (std::size_t i = 1; i < lifePlan_.size(); ++i)
        routeEdge(renderer_, point(life_.nodes[lifePlan_[i - 1]]), point(life_.nodes[lifePlan_[i]]),
            {120, 217, 255, 255}, density_, true);
    const auto radius = 14.5f * density_;
    for (const auto& node : life_.nodes) {
        const auto p = point(node);
        const auto bounds = SDL_FRect{p.x - radius, p.y - radius, radius * 2, radius * 2};
        if (node.id == lifeNode_) SDL_SetRenderDrawColor(renderer_, 80, 61, 29, 255);
        else if (node.status == NodeStatus::available) SDL_SetRenderDrawColor(renderer_, 24, 66, 59, 255);
        else SDL_SetRenderDrawColor(renderer_, 19, 33, 38, 255);
        SDL_RenderFillRect(renderer_, &bounds);
        const auto ink = node.status == NodeStatus::locked ? Colour{209, 194, 158, 255} : nodeInks[static_cast<std::size_t>(node.status)];
        drawNodeIcon(renderer_, node, p, radius / 46, ink);
    }
    SDL_SetRenderClipRect(renderer_, nullptr);
}

void View::submitLife(const LifeCommand& command)
{
    if (!lifeDraft_.empty() && (command.kind == "vassalConfirmLifeNode")) {
        if (const auto error = session_.commitLife(lifeDraft_, command); !error.empty()) {
            notify(error, true);
            return;
        }
    } else if (!session_.submit(command)) {
        notify(session_.previewing() ? "Return to Live to make decisions." : "This decision is unavailable.", true);
        return;
    }
    if (command.kind == "vassalConfirmLifeNode" && lifeModal_ == "decision" && !life_.shop && !life_.shopSpecialty) {
        lifeDecisionSubmitted_ = true;
        beginDecisionClose();
    }
    pendingAction_ = "life";
    pendingGeneration_ = session_.generation();
    lifeFeedback_ = command.feedback;
    notify("");
}

void View::beginDecisionClose()
{
    if (reduced_) return;
    auto& tableau = element("life-tableau");
    const auto pos = tableau.GetAbsoluteOffset(Rml::BoxArea::Border);
    const auto size = tableau.GetBox().GetSize(Rml::BoxArea::Border);
    if (size.x <= 0 || size.y <= 0) return;
    SDL_FPoint target{pos.x + size.x / 2, pos.y + size.y / 2};
    const auto node = std::ranges::find(life_.nodes, life_.current, &LifeNode::id);
    if (node != life_.nodes.end()) {
        const auto plane = bounds("life-route-plane");
        const auto area = bounds("life-route");
        const SDL_FPoint origin{plane.x + static_cast<float>(plane.w * nodeX(*node) / 100),
            plane.y + static_cast<float>(plane.h * nodeY(life_, *node) / 100)};
        if (SDL_PointInRectFloat(&origin, &area)) target = origin;
    }
    decisionClose_ = DecisionClose{animationNow(), {pos.x, pos.y, size.x, size.y}, target};
    const auto parent = element("life-overlay").GetAbsoluteOffset(Rml::BoxArea::Content);
    auto& outline = element("life-close-outline");
    for (const auto& [name, value] : {std::pair{"left", pos.x - parent.x}, {"top", pos.y - parent.y},
                                     {"width", size.x}, {"height", size.y}})
        outline.SetProperty(name, number(value, 2) + "px");
}

void View::stopDecisionClose()
{
    if (!decisionClose_) return;
    decisionClose_.reset();
    auto& overlay = element("life-overlay");
    if (overlay.IsClassSet("closing")) overlay.SetClassNames("");
    auto& outline = element("life-close-outline");
    outline.RemoveProperty("transform");
    outline.RemoveProperty("opacity");
    element("life-scrim").RemoveProperty("opacity");
    auto& tableau = element("life-tableau");
    tableau.RemoveProperty("opacity");
    tableau.RemoveProperty("transform");
}

void View::updateDecisionClose()
{
    if (!decisionClose_) return;
    const auto elapsed = animationNow() - decisionClose_->started;
    if (elapsed >= 130 || reduced_ || dialog_ || shell_.screen() != Screen::game ||
        helpPage_ != HelpPage::closed || cardOverlayOpen() || shownOutcome_) {
        stopDecisionClose();
        return;
    }
    const auto& panel = decisionClose_->panel;
    const auto& target = decisionClose_->target;
    const auto tail = 1.f - static_cast<float>(elapsed) / 130;
    const auto visible = tail * tail * tail;
    const auto travel = 1.f - visible;
    const auto contents = std::max(0.f, 1.f - travel / .28f);
    const auto x = (target.x - panel.x - panel.w / 2) * travel;
    const auto y = (target.y - panel.y - panel.h / 2) * travel;
    const auto scaleX = std::lerp(1.f, 36.f * density_ / panel.w, travel);
    const auto scaleY = std::lerp(1.f, 36.f * density_ / panel.h, travel);
    const auto transform = Rml::Transform::MakeProperty({Rml::Transforms::Translate2D(x, y),
        Rml::Transforms::Scale2D(scaleX, scaleY)});
    auto& outline = element("life-close-outline");
    outline.SetProperty(Rml::PropertyId::Transform, transform);
    outline.SetProperty(Rml::PropertyId::Opacity, Rml::Property(1.f - .7f * contents, Rml::Unit::NUMBER));
    element("life-scrim").SetProperty(Rml::PropertyId::Opacity, Rml::Property(visible, Rml::Unit::NUMBER));
    if (contents > 0) {
        auto& tableau = element("life-tableau");
        tableau.SetProperty(Rml::PropertyId::Transform, transform);
        tableau.SetProperty(Rml::PropertyId::Opacity, Rml::Property(contents, Rml::Unit::NUMBER));
    } else element("life-overlay").SetClass("close-outline-only", true);
}

void View::activateLife(std::string_view op, const std::string& id)
{
    if (op == "life-toggle") {
        // Appointments use indices into the current pool. Resolve Present
        // before reading any candidates, including a pending scrub request.
        const auto* live = session_.liveSnapshot();
        if (!lifeOpen_ && session_.previewing() && live && !live->terminal &&
            (live->vassalRegion.empty() || !session_.previewReady() || !session_.lifeMap(false).candidates.empty()))
            returnLive();
        setLifeOpen(!lifeOpen_);
        return;
    }
    if (op == "life-atlas" || op == "life-settlement" || op == "life-location") {
        const auto* snapshot = session_.displayed();
        if (!snapshot || session_.opening()) return;
        const auto previous = selection_.region;
        if (lifeOpen_) setLifeOpen(false);
        if (op == "life-atlas") {
            setSettlementScreen(false);
            localGraph_ = false;
            selectRegion({});
            if (!atlasCamera_) map_.overview();
            markersDirty_ = true;
            element("map").Focus();
        } else {
            const auto& destination = op == "life-location" ? snapshot->vassalRegion :
                previous.empty() ? snapshot->capital : previous;
            focusVassalRegion(destination);
            const bool settlement = op == "life-settlement";
            setSettlementScreen(settlement);
            element(settlement ? "dock-atlas" : "map").Focus();
        }
        return;
    }
    if (!lifeOpen_) return;
    if (op == "life-zoom") {
        lifeRouteZoom_ = id == "reset" ? 1.f : std::clamp(lifeRouteZoom_ + (id == "in" ? .25f : -.25f), 1.f, 2.f);
        syncLifeRouteCamera();
        return;
    }
    if (op == "life-close-chooser") {
        setLifeOpen(false);
        return;
    }
    if (op == "life-tableau-close") {
        if (lifeModal_ == "recap") continueLife();
        else if (prestigeLedger_ || !inspectedHeirloom_.empty()) activateLife("life-close-inspection", {});
        else if (lifeModal_ != "inventory" && life_.choosingFounder && !life_.candidates.empty()) setLifeOpen(false);
        else {
            lifeChartOverview_ = true;
            lifeDirty_ = true;
        }
        return;
    }
    if (op == "life-enter-armed") {
        activateLife("life-enter", lifeNode_);
        return;
    }
    if (op == "life-open-decision") {
        if (life_.shop) activateLife("life-route", {});
        else {
            lifeChartOverview_ = false;
            lifeDirty_ = true;
        }
        return;
    }
    if (op == "life-prestige" || op == "life-heirlooms" || op == "life-close-inspection") {
        prestigeLedger_ = op == "life-prestige";
        inspectedHeirloom_ = op == "life-heirlooms" ? id : "";
        heirloomNextPage_ = false;
        element("life-inspector").SetScrollTop(0);
        lifeDirty_ = true;
        return;
    }
    if (op == "life-heirloom-page") {
        heirloomNextPage_ = id == "next";
        lifeDirty_ = true;
        return;
    }
    if (op == "life-dismiss-node") {
        lifeNode_.clear();
        lifeDirty_ = true;
        return;
    }
    if (op == "life-pin" || op == "life-clear-pins") {
        if (session_.previewing()) return;
        if (op == "life-clear-pins") lifePins_.clear();
        else if (const auto pin = std::ranges::find(lifePins_, id); pin != lifePins_.end()) lifePins_.erase(pin);
        else {
            const auto index = pinIndices(life_, {id});
            if (index.empty() || !plannedLifeRoute(life_, index)) return;
            lifePins_.push_back(id);
            if (!plannedLifeRoute(life_, pinIndices(life_, lifePins_))) {
                lifePins_ = {id};
                notify("Route updated to follow a different branch.");
            }
        }
        lifePlan_ = plannedLifeRoute(life_, pinIndices(life_, lifePins_)).value_or(std::vector<std::size_t>{});
        lifeDirty_ = true;
        return;
    }
    if ((op == "life-candidate" || op == "life-candidate-focus" || op == "life-reroll" || op == "life-appoint") &&
        (!choosingVassal() || session_.busy() || session_.previewing() || lifeReadOnly_ ||
            lifeRevision_ != session_.viewRevision())) return;
    if (op == "life-candidate" || op == "life-candidate-focus" || op == "life-candidate-back") {
        if (op == "life-candidate-back") {
            candidateTap_.reset();
            if (candidateAtlas_) candidateAtlas_ = false;
            else {
                founderDossier_ = false;
                candidateId_.clear();
            }
        } else if (op == "life-candidate") {
            const auto index = std::stoul(id);
            if (index >= life_.candidates.size()) return;
            const auto& id = life_.candidates[index].id;
            const auto now = SDL_GetTicks();
            const auto* focus = context_.GetFocusElement();
            const bool pointer = !focus || !focus->IsPseudoClassSet("focus-visible");
            if (!life_.choosingFounder && pointer && candidateId_ == id && candidateTap_ && now - *candidateTap_ <= 450) {
                candidateTap_.reset();
                activateLife("life-appoint", {});
                return;
            }
            if (!life_.choosingFounder && pointer) candidateTap_ = now;
            else candidateTap_.reset();
            candidateId_ = id;
            founderDossier_ = life_.choosingFounder;
            candidateAtlas_ = !founderDossier_;
        } else candidateAtlas_ = true;
        if (candidateAtlas_) {
            const auto candidate = std::ranges::find(life_.candidates, candidateId_, &LifeCandidate::id);
            if (candidate != life_.candidates.end()) {
                syncLifeAtlas(true);
                focusVassalRegion(candidate->region);
            }
        }
        element("life-inspector").SetScrollTop(0);
        lifeDirty_ = true;
        return;
    }
    if (op == "life-continue") {
        continueLife();
        return;
    }
    if (op == "life-confirm-choice") {
        const auto choice = std::ranges::find_if(life_.choices, [](const LifeChoice& entry) {
            return entry.command.kind == "vassalConfirmLifeNode";
        });
        if (choice != life_.choices.end()) activateLife("life-choice", std::to_string(choice - life_.choices.begin()));
        return;
    }
    if (op == "life-all-targets") {
        lifeTarget_.clear();
        lifeDirty_ = true;
        return;
    }
    if (op == "life-world-mode") {
        if (lifeWorldFilter_ == id) return;
        lifeWorldFilter_ = id;
        activateLife("life-clear-choice", {});
        // world-screen.js chooseMode: Tour has one option, so choosing the mode picks it.
        if (id == "tour") {
            const auto tour = std::ranges::find_if(life_.choices, [](const LifeChoice& choice) {
                return choice.command.kind == "vassalSelectLifeOption" && choice.reason.empty() &&
                    crossroadsMode(choice) == "tour";
            });
            if (tour != life_.choices.end()) activateLife("life-choice", std::to_string(tour - life_.choices.begin()));
        }
        return;
    }
    if (op == "life-finish-choice") {
        if (lifePick_ && *lifePick_ < life_.choices.size()) submitLife(life_.choices[*lifePick_].command);
        return;
    }
    if (op == "life-clear-choice") {
        relicDestination_.reset();
        relicEquipSlot_.reset();
        lifeDraft_ = session_.shopDraft();
        life_ = session_.lifeMap(true);
        lifePick_.reset();
        lifeReadingChoice_.reset();
        lifeTarget_.clear();
        lifeDirty_ = true;
        return;
    }
    if (op == "life-inspect-choice" || op == "life-close-choice-reading") {
        if (op == "life-inspect-choice") lifeReadingChoice_ = std::stoul(id);
        else lifeReadingChoice_.reset();
        lifeDirty_ = true;
        return;
    }
    if (op == "life-relic-back") {
        if (relicDestination_) relicDestination_.reset();
        else relicEquipSlot_.reset();
        lifeDirty_ = true;
        return;
    }
    if (op == "life-relic-confirm") {
        if (lifeModal_ != "decision" || !relicDestination_ || *relicDestination_ >= life_.choices.size() ||
            !element("life-overlay").IsClassSet("relic-decision") || session_.busy() || session_.previewing()) return;
        const auto& choice = life_.choices[*relicDestination_];
        if (choice.command.kind != "vassalConfirmLifeNode" || !choice.reason.empty()) return;
        if (choice.relicBagSwap && choice.relicBagSwap->equippedSlot != relicEquipSlot_) return;
        const auto command = choice.command;
        submitLife(command);
        return;
    }
    if (op == "life-node") {
        // Browser parity: a second tap on the same available node within the
        // double-click window asks to enter it, like the dock's Enter.
        const auto now = SDL_GetTicks();
        const auto* focus = context_.GetFocusElement();
        const bool pointer = !focus || !focus->IsPseudoClassSet("focus-visible");
        const auto node = std::ranges::find(life_.nodes, id, &LifeNode::id);
        const bool available = node != life_.nodes.end() && node->status == NodeStatus::available;
        if (available && pointer && lifeNode_ == id && lifeNodeTap_ && now - *lifeNodeTap_ <= 360) {
            lifeNodeTap_.reset();
            activateLife("life-enter", id);
            return;
        }
        if (available && pointer) lifeNodeTap_ = now;
        else lifeNodeTap_.reset();
        lifeNode_ = id;
        if (!life_.current.empty() && lifeNode_ == life_.current && !life_.shop) lifeChartOverview_ = false;
        lifeDirty_ = true;
        element("life-inspector").SetScrollTop(0);
        return;
    }
    if (activateShop(op, id)) return;
    if (op == "life-route") {
        lifeRoute_ = !lifeRoute_;
        if (life_.shop) lifeNode_ = life_.current;
        lifeDirty_ = true;
        element("life-inspector").SetScrollTop(0);
    } else if (op == "life-board") {
        if (const auto* view = session_.liveSnapshot(); view && !view->vassalRegion.empty()) selectRegion(view->vassalRegion);
        setLifeOpen(false);
    } else if (op == "life-reroll") {
        if (!life_.canReroll) return;
        candidateId_.clear();
        candidateTap_.reset();
        candidateAtlas_ = false;
        lifeDirty_ = true;
        submitLife(LifeCommand{"settlementRerollVassals", {}, "New candidates have arrived"});
    } else if (op == "life-appoint") {
        const auto candidate = std::ranges::find(life_.candidates, candidateId_, &LifeCandidate::id);
        if (candidate == life_.candidates.end()) return;
        if (!life_.choosingFounder) {
            submitLife(candidate->command);
            return;
        }
        lifeConfirm_ = candidate->command;
        confirm(Confirmation::life, "Appoint " + candidate->name + "?", "This Vassal will begin their tenure.",
            candidate->location, "Appoint");
    } else if (op == "life-enter") {
        if (session_.busy() || session_.previewing() || !life_.decision.empty()) return;
        const auto node = std::ranges::find(life_.nodes, id, &LifeNode::id);
        if (node == life_.nodes.end() || node->status != NodeStatus::available) return;
        lifeConfirm_ = LifeCommand{"vassalEnterLifeNode", {{"nodeId", Value(id)}}, "Entered " + node->label};
        if (life_.nextChoicesOnly) {
            const auto paths = std::ranges::count(life_.nodes, NodeStatus::available, &LifeNode::status);
            std::string consequence = paths > 1 ? "Taking this path closes the others." : "This is the last available path.";
            if (node->risky) consequence += " Some choices here can kill this Vassal.";
            confirm(Confirmation::life, node->label, node->description, consequence, "Take this path");
            element("reform-dialog").SetClass("path-confirmation", true);
            auto& scene = element("dialog-scene");
            scene.SetClassNames("path-" + std::string(nextChoiceArt(node->icon)));
            scene.SetInnerRML("<span>" + escape(life_.location) + "</span>");
        } else {
            confirm(Confirmation::life, "Enter " + node->label + "?", node->description,
                node->risky ? "Some choices here can kill this Vassal. · " + life_.location : life_.location, "Enter node");
        }
    } else if (op == "life-inheritance") {
        const bool overflow = life_.decision == "Heirloom vault overflow";
        if (lifeModal_ != "inventory" || session_.busy() || session_.previewing() ||
            (overflow ? heirloomPicks_.size() != 6 : heirloomPicks_.size() > 3)) return;
        Value::Array ids;
        for (const auto index : heirloomPicks_) {
            if (index >= life_.choices.size() || !inventoryChoice(life_.choices[index])) return;
            ids.push_back(life_.choices[index].command.payload.front().value);
        }
        submitLife(LifeCommand{overflow ? "vassalResolveVaultOverflow" : "vassalConfirmHeirloomLoadout",
            {{overflow ? "keepInstanceIds" : "equippedInstanceIds", Value(std::move(ids))}}, "Inheritance recorded"});
    } else if (op == "life-choice") {
        const auto index = std::stoul(id);
        if (index >= life_.choices.size()) return;
        const auto& choice = life_.choices[index];
        if (lifeModal_ == "decision" && !life_.shopSpecialty && choice.command.kind == "vassalSelectLifeOption" &&
            !element("life-overlay").IsClassSet("relic-decision")) {
            lifeReadingChoice_ = index;
            lifeDirty_ = true;
        }
        if (!choice.reason.empty()) {
            if (life_.shop) {
                shopError_ = choice.reason;
                lifeDirty_ = true;
            } else notify(choice.reason, true);
            return;
        }
        if (life_.shopSpecialty && choice.command.kind == "vassalSelectLifeOption") {
            const auto command = choice.command;
            stageShop(command);
        } else if (life_.shop && (choice.command.kind == "vassalConfirmLifeNode" || choice.command.kind == "vassalRerollShop")) {
            const auto command = choice.command;
            submitShop(command);
        } else if (inventoryChoice(choice)) {
            const auto found = std::ranges::find(heirloomPicks_, index);
            if (found != heirloomPicks_.end()) heirloomPicks_.erase(found);
            else if (heirloomPicks_.size() < (life_.decision == "Heirloom vault overflow" ? 6 : 3))
                heirloomPicks_.push_back(index);
            else return; // The full-row instruction explains how to swap.
            lifeDirty_ = true;
        } else if (choice.command.kind == "vassalConfirmLifeNode" || choice.command.kind == "vassalRerollShop") {
            if (choice.relicBagSwap) {
                const auto slot = choice.relicBagSwap->equippedSlot;
                if (!relicEquipSlot_) {
                    relicDestination_.reset();
                    relicEquipSlot_ = slot;
                    element("life-tableau-body").SetScrollTop(0);
                    lifeDirty_ = true;
                    return;
                }
                if (*relicEquipSlot_ != slot) return;
            }
            if (lifeModal_ == "decision" && element("life-overlay").IsClassSet("relic-decision")) {
                if (relicDestination_ == index) relicDestination_.reset();
                else relicDestination_ = index;
                lifeDirty_ = true;
                return;
            }
            const auto command = choice.command;
            submitLife(command);
        } else if (choice.command.kind == "vassalSelectLifeOption") {
            const auto command = choice.command;
            if (choice.selected) return;
            relicDestination_.reset();
            relicEquipSlot_.reset();
            if (choice.target.empty()) lifeTarget_.clear();
            else if (lifeAtlas_) {
                lifeTarget_ = choice.target;
                markersDirty_ = true;
            }
            stageLife(command);
        } else if (choice.command.kind == "vassalChooseDevelopmentStat") {
            lifePick_ = index;
            lifeDirty_ = true;
        } else submitLife(choice.command);
    }
}

}
