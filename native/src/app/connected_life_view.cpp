#include "connected_view.hpp"
#include "connected_markup.hpp"
#include "connected_vassal_view.hpp"

#include <algorithm>

namespace waffle::connected {
namespace {

using namespace markup;
using core::json::Value;
using Colour = std::array<Uint8, 4>;

void line(SDL_Renderer* renderer, SDL_FPoint a, SDL_FPoint b, Colour ink)
{
    SDL_SetRenderDrawColor(renderer, ink[0], ink[1], ink[2], ink[3]);
    SDL_RenderLine(renderer, a.x, a.y, b.x, b.y);
}

}

void View::setLifeOpen(bool open)
{
    if (lifeOpen_ != open) runHudKey_.reset();
    if (open) closeSettlementReading();
    lifeOpen_ = open;
    if (!open) refreshShopLayout(false);
    lifeDirty_ = markersDirty_ = true;
    lifeNode_.clear();
    heirloomPicks_.clear();
    candidateId_.clear();
    inspectedHeirloom_.clear();
    founderDossier_ = candidateAtlas_ = prestigeLedger_ = false;
    resetShopSelection();
    shopDraft_ = {};
    shopNode_.clear();
    shopPage_ = 0;
    lifeRoute_ = false;
    lifeChartOverview_ = false;
    syncLifeAtlas(false);
    lifeDraft_ = {};
    lifePick_.reset();
    lifeConfirm_.reset();
    life_ = {};
    lifeRevision_ = ~std::uint64_t{};
    element("life-screen").SetProperty("display", open ? "block" : "none");
    element("map").SetProperty("display", open ? "none" : "block");
    document_->SetClass("life-open", open);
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
    const bool choseVassal = snapshot && !snapshot->vassalRegion.empty();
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
        if (portrait.empty()) locate.RemoveProperty("decorator");
        else locate.SetProperty("decorator", "image(" + dockPortrait_ + " cover)");
    }
    if (locate.HasAttribute("disabled") == available) {
        locate.SetClass("available", available);
        if (available) locate.RemoveAttribute("disabled");
        else locate.SetAttribute("disabled", "");
    }
}

namespace {

constexpr std::array nodeClasses{"locked", "available", "current", "completed"};
constexpr std::array nodeInks{Colour{84, 83, 66, 255}, Colour{174, 188, 117, 255},
    Colour{239, 192, 108, 255}, Colour{115, 157, 173, 255}};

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
    const bool choosing = !life_.candidates.empty() && !showRecap && life_.decision != "Heirloom vault overflow";
    const auto selectedCandidate = std::ranges::find(life_.candidates, candidateId_, &LifeCandidate::id);
    if (!choosing || selectedCandidate == life_.candidates.end()) candidateAtlas_ = founderDossier_ = false;
    syncLifeAtlas((choosing && candidateAtlas_) || (!readOnly && !lifeChartOverview_ && (life_.atlasDecision ||
        (recap && recap->atlas && !recap->ended && (!recap->ready || showRecap)))));
    refreshLifeTargets(snapshot);
    const auto hud = !choosing ? vassalHud(life_) : std::string{};
    element("life-screen").SetClass("with-hud", !hud.empty());
    if (hud != lifeHudMarkup_) element("life-hud").SetInnerRML(lifeHudMarkup_ = hud);
    if (lifeNode_.empty()) {
        const auto available = std::ranges::find(life_.nodes, NodeStatus::available, &LifeNode::status);
        if (available != life_.nodes.end()) lifeNode_ = available->id;
        else if (!life_.nodes.empty()) lifeNode_ = life_.nodes.front().id;
    }
    auto& chart = element("life-chart");
    auto& inspector = element("life-inspector");
    auto* focus = context_.GetFocusElement();
    const auto focusOp = focus ? focus->GetAttribute<Rml::String>("data-op", "") : "";
    const auto focusId = focus ? focus->GetAttribute<Rml::String>("data-id", "") : "";
    const bool restoreFocus = focusOp.starts_with("life-") && focus->IsPseudoClassSet("focus-visible") && !dialog_;

    const bool showShop = life_.shop && !lifeRoute_ && !choosing && !showRecap;
    chart.SetClass("candidates", choosing);
    refreshShopLayout(showShop, disabled);
    std::string graph = "<h2 class=\"life-chart-title\">" + std::string(!choosing ? "Life Map" :
        !life_.choosingFounder ? "Choose Next Vassal" : founderDossier_ ? "Founder dossier" : "Who will lead your people?") + "</h2>";
    if (choosing) {
        graph += candidateCards(life_, candidateId_, founderDossier_);
    } else {
        for (const auto& node : life_.nodes) {
            const bool pinned = std::ranges::find(lifePins_, node.id) != lifePins_.end();
            graph += "<button class=\"button life-node " + std::string(nodeClasses[static_cast<std::size_t>(node.status)]) +
                (node.id == lifeNode_ ? " chosen" : "") + (pinned ? " pinned" : "") + "\" data-op=\"life-node\" data-id=\"" + escape(node.id) +
                "\" data-help=\"" + escape(node.label + (node.detail.empty() ? "" : " · " + node.detail)) +
                "\" aria-label=\"" + escape(node.label + (node.signature ? ", Signature" : "") +
                    (node.risky ? ", Risk" : "") + (pinned ? ", Pinned" : "")) +
                "\" style=\"left:" + number(nodeX(node), 2) + "%;top:" + number(nodeY(life_, node), 2) + "%;\"></button>";
        }
        graph += "<p class=\"life-legend\"><span style=\"color:#c7d592;\">Available</span> · "
            "<span class=\"gold\">Current</span> · <span style=\"color:#9fbfcf;\">Completed</span> · Locked" +
            std::string(lifePins_.empty() ? "" : " · <span class=\"life-pin-legend\">Planned route</span>") + "</p>";
    }
    if (graph != lifeChartMarkup_) {
        const auto scroll = chart.GetScrollTop();
        chart.SetInnerRML(lifeChartMarkup_ = std::move(graph));
        chart.SetScrollTop(scroll);
    }

    std::string html;
    if (readOnly) html += "<p class=\"life-brief quiet\">Preview · Return to Live to act.</p>";
    else if (busy && !life_.progress) html += "<p class=\"life-brief pending\">Applying decision…</p>";
    if (!life_.succession.empty() && !showRecap) html += "<p class=\"life-brief gold\">" + escape(life_.succession) + "</p>";
    if (showRecap) {
        const auto calendar = session_.calendarSteps();
        html += lifeRecap(*recap, calendar.back(), calendar[2], snapshot.terminal, life_.atlasDecision && life_.decision != "Crossroads");
    } else if (life_.status && !choosing && (prestigeLedger_ || !inspectedHeirloom_.empty())) {
        html += button("life-close-inspection", {}, "Back to Life Map");
        html += prestigeLedger_ ? prestigeLedger(*life_.status) : heirloomInventory(*life_.status, inspectedHeirloom_);
    } else {
        if (choosing) {
            html += "<div class=\"life-brief\">";
            if (selectedCandidate != life_.candidates.end() && (founderDossier_ || candidateAtlas_)) {
                html += candidateDetails(life_, *selectedCandidate, candidateAtlas_, disabled);
            } else if (life_.choosingFounder) {
                html += "<h2>Appoint your first leader</h2><p>Compare the Warlord and Philosopher to see their attributes and abilities.</p>"
                    "<p class=\"quiet\">Your leader begins their tenure now. Their later Founding milestone establishes Warriors or Scholars.</p>";
            } else {
                html += "<h2>Succession</h2><p>" + number(life_.tenures) +
                    " tenures remaining</p><p class=\"quiet\">Select a portrait to review their Signature and see their location on the atlas.</p>";
            }
            if (life_.canReroll && !founderDossier_ && !candidateAtlas_) {
                html += button("life-reroll", {}, "Reroll candidates", "decision",
                    "Generate a new pool. Free and unlimited.", disabled);
                html += "<p class=\"life-summary\">Free · " + number(life_.rerolls) + " used</p>";
            }
            html += "</div>";
        }
        const auto node = std::ranges::find(life_.nodes, lifeNode_, &LifeNode::id);
        if (!showShop && !choosing && !lifeAtlas_ && node != life_.nodes.end() && node->status != NodeStatus::current) {
            html += nodeInspection(life_, *node);
            if (node->status == NodeStatus::available) {
                html += button("life-enter", node->id, "Enter " + node->label, "decision primary", {}, disabled);
            }
            if (!readOnly && (std::ranges::find(lifePins_, node->id) != lifePins_.end() ||
                    plannedLifeRoute(life_, {static_cast<std::size_t>(node - life_.nodes.begin())}))) {
                const auto pinned = std::ranges::find(lifePins_, node->id) != lifePins_.end();
                html += button("life-pin", node->id, pinned ? "Remove route pin" : "Pin route here", "decision",
                    "Plan a route through this node.");
            }
            if (!lifePins_.empty()) html += button("life-clear-pins", {}, "Clear route pins");
            if (!life_.current.empty()) html += button("life-current", {}, "Back to current node", "decision");
            else if (!life_.decision.empty()) html += "<div class=\"life-brief\"></div>";
        }
        if (!choosing && !showShop && (lifeAtlas_ || node == life_.nodes.end() || node->status == NodeStatus::current || life_.current.empty())) {
            if (!life_.decision.empty()) html += "<h2>" + escape(life_.decision) + "</h2>";
            if (life_.atlasDecision && !readOnly) {
                html += button("life-map-mode", {}, lifeAtlas_ ? "View Life Map" : "Choose on atlas", "decision");
                if (lifeAtlas_ && !lifeTargets_.empty())
                    html += "<p class=\"quiet\">Choose a marked region or a card below.</p>";
            }
            if (life_.shop) html += button("life-route", {}, "Return to shop");
            if (!life_.decisionDetail.empty())
                html += "<p class=\"quiet life-state\">" + escape(life_.decisionDetail) + "</p>";
            if (life_.progress) {
                const auto [start, end] = *life_.progress;
                const auto shown = std::clamp(snapshot.second, start, end);
                const auto fraction = end > start ? double(shown - start) / double(end - start) : 1.;
                html += "<div class=\"progress life-progress\"><div class=\"progress-fill\" style=\"width:" +
                    number(100 * fraction) + "%;\"></div></div><p class=\"life-summary\">" +
                    std::to_string(start) +  " s to " + std::to_string(end) + " s · At " + std::to_string(snapshot.second) + " s</p>";
            }
            const auto isSelected = [&](std::size_t i) {
                return life_.choices[i].selected || (!readOnly && lifePick_ == i);
            };
            for (std::size_t i = 0; !life_.shop && i < life_.choices.size(); ++i) {
                const auto& choice = life_.choices[i];
                if (!lifeTarget_.empty() && !choice.target.empty() && lifeTarget_ != choice.target && !isSelected(i)) continue;
                if (choice.command.kind == "vassalConfirmLifeNode") continue;
                html += decisionCard(i, choice, isSelected(i) || std::ranges::find(heirloomPicks_, i) != heirloomPicks_.end(), disabled);
                if (isSelected(i) && choice.preview) html += decisionPreview(*choice.preview);
            }
            if (!lifeTarget_.empty()) html += button("life-all-targets", {}, "Show all targets", "decision");
            bool shownPreview = std::ranges::any_of(life_.choices, [](const LifeChoice& choice) { return choice.selected && choice.preview; });
            for (std::size_t i = 0; !life_.shop && i < life_.choices.size(); ++i) {
                const auto& choice = life_.choices[i];
                if (choice.command.kind != "vassalConfirmLifeNode") continue;
                if (!shownPreview && choice.preview) {
                    html += decisionPreview(*choice.preview);
                    shownPreview = true;
                }
                html += decisionCard(i, choice, false, disabled);
            }
            if (lifePick_ && *lifePick_ < life_.choices.size())
                html += button("life-finish-choice", {}, "Confirm " + life_.choices[*lifePick_].label, "decision primary", {}, disabled);
            if (!readOnly && (!lifeDraft_.empty() || lifePick_))
                html += button("life-clear-choice", {}, "Clear choice", "decision", {}, disabled);
            if (life_.decision == "Successor's Heirlooms" || life_.decision == "Heirloom vault overflow") {
                const bool overflow = life_.decision == "Heirloom vault overflow";
                html += button("life-inheritance", {}, "Confirm " + std::string(overflow ? "vault" : "loadout"),
                    "decision primary", {}, disabled || (overflow && heirloomPicks_.size() != 6));
            }
        }
    }
    if (!showShop && !choosing && !prestigeLedger_ && inspectedHeirloom_.empty() && !life_.events.empty()) {
        html += "<div class=\"life-brief\"></div><p class=\"gold\">Life events</p>";
        for (const auto& [second, event] : life_.events)
            html += "<p class=\"quiet life-entry\">" + std::to_string(second) + " s · " + escape(event) + "</p>";
    }
    if (html != lifeInspectorMarkup_) {
        const auto scroll = inspector.GetScrollTop();
        inspector.SetInnerRML(lifeInspectorMarkup_ = std::move(html));
        inspector.SetScrollTop(scroll);
    }
    if (restoreFocus) {
        Rml::ElementList controls;
        element(showShop ? "shop-decision" : "life-screen").QuerySelectorAll(controls, "button");
        Rml::Element* next = nullptr;
        for (auto* control : controls) {
            if (control->HasAttribute("disabled")) continue;
            if (control->GetAttribute<Rml::String>("data-op", "") == focusOp &&
                control->GetAttribute<Rml::String>("data-id", "") == focusId) {
                next = control;
                break;
            }
        }
        if (!next && showShop && focusOp == "life-shop-page")
            next = element("shop-composer").QuerySelector("[data-op=life-shop-page]:not([disabled])");
        if (next && context_.GetFocusElement() != next) next->Focus(true);
    }
    if (shopFocusBoard_ && !dialog_) {
        shopFocusBoard_ = false;
        if (auto* target = element("shop-composer").QuerySelector(".valid-target:not(.chosen)")) {
            target->Focus(true);
            target->ScrollIntoView(Rml::ScrollAlignment::Nearest);
        }
    }
}

void View::drawLifePaths()
{
    if (element("life-chart").IsClassSet("candidates")) return;
    const auto area = bounds("life-chart");
    SDL_SetRenderDrawColor(renderer_, 28, 33, 25, 255);
    SDL_RenderFillRect(renderer_, &area);
    for (int row = 1; row < 6; ++row) {
        const auto y = area.y + area.h * (.05f + .15f * row);
        line(renderer_, {area.x + 1, y}, {area.x + area.w - 1, y}, {40, 47, 35, 255});
    }
    const auto point = [&](const LifeNode& node) {
        return SDL_FPoint{area.x + 1 + static_cast<float>((area.w - 2) * nodeX(node) / 100),
            area.y + 1 + static_cast<float>((area.h - 2) * nodeY(life_, node) / 100)};
    };
    const auto edge = [&](std::size_t from, std::size_t to, Colour ink) {
        const auto a = point(life_.nodes[from]), b = point(life_.nodes[to]);
        const auto middle = (a.x + b.x) / 2;
        line(renderer_, a, {middle, a.y}, ink);
        line(renderer_, {middle, a.y}, {middle, b.y}, ink);
        line(renderer_, {middle, b.y}, b, ink);
    };
    for (const auto& [from, to] : life_.paths) {
        const auto& source = life_.nodes[from];
        const auto& target = life_.nodes[to];
        const auto status = target.status == NodeStatus::completed && source.status != NodeStatus::completed
            ? NodeStatus::locked : target.status;
        edge(from, to, nodeInks[static_cast<std::size_t>(status)]);
    }
    for (std::size_t i = 1; i < lifePlan_.size(); ++i)
        edge(lifePlan_[i - 1], lifePlan_[i], {163, 226, 251, 255});
    const auto radius = (context_.GetDimensions().x <= 820 ? 9.5f : 14.5f) * density_;
    for (const auto& node : life_.nodes) {
        const auto p = point(node);
        const auto bounds = SDL_FRect{p.x - radius, p.y - radius, radius * 2, radius * 2};
        SDL_SetRenderDrawColor(renderer_, 34, 39, 31, 255);
        SDL_RenderFillRect(renderer_, &bounds);
        const auto ink = node.status == NodeStatus::locked ? Colour{159, 150, 119, 255} : nodeInks[static_cast<std::size_t>(node.status)];
        drawNodeIcon(renderer_, node, p, radius / 51, ink);
    }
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
    pendingAction_ = "life";
    pendingGeneration_ = session_.generation();
    lifeFeedback_ = command.feedback;
    notify("");
}

void View::activateLife(std::string_view op, const std::string& id)
{
    if (op == "life-toggle") {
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
            map_.overview();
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
    if (op == "life-prestige" || op == "life-heirlooms" || op == "life-close-inspection") {
        prestigeLedger_ = op == "life-prestige";
        inspectedHeirloom_ = op == "life-heirlooms" ? id : "";
        element("life-inspector").SetScrollTop(0);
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
    if (op == "life-candidate" || op == "life-candidate-focus" || op == "life-candidate-back") {
        if (op == "life-candidate-back") {
            if (candidateAtlas_) candidateAtlas_ = false;
            else {
                founderDossier_ = false;
                candidateId_.clear();
            }
        } else if (op == "life-candidate") {
            const auto index = std::stoul(id);
            if (index >= life_.candidates.size()) return;
            candidateId_ = life_.candidates[index].id;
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
    if (op == "life-map-mode") {
        lifeChartOverview_ = lifeAtlas_;
        lifeTarget_.clear();
        lifeDirty_ = true;
        return;
    }
    if (op == "life-all-targets") {
        lifeTarget_.clear();
        lifeDirty_ = true;
        return;
    }
    if (op == "life-finish-choice") {
        if (lifePick_ && *lifePick_ < life_.choices.size()) submitLife(life_.choices[*lifePick_].command);
        return;
    }
    if (op == "life-clear-choice") {
        lifeDraft_ = session_.shopDraft();
        life_ = session_.lifeMap(true);
        lifePick_.reset();
        lifeTarget_.clear();
        lifeDirty_ = true;
        return;
    }
    if (op == "life-node" || op == "life-current") {
        lifeNode_ = op == "life-current" ? life_.current : id;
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
        lifeConfirm_ = LifeCommand{"settlementRerollVassals", {}, "New candidates have arrived"};
        confirm(Confirmation::life, "Reroll candidates?", "The current candidates will leave.", "Free · unlimited", "Reroll");
    } else if (op == "life-appoint") {
        if (session_.busy() || session_.previewing()) return;
        const auto candidate = std::ranges::find(life_.candidates, candidateId_, &LifeCandidate::id);
        if (candidate == life_.candidates.end()) return;
        lifeConfirm_ = candidate->command;
        confirm(Confirmation::life, "Appoint " + candidate->name + "?", "This Vassal will begin their tenure.",
            candidate->location, "Appoint");
    } else if (op == "life-enter") {
        const auto node = std::ranges::find(life_.nodes, id, &LifeNode::id);
        if (node == life_.nodes.end() || node->status != NodeStatus::available) return;
        lifeConfirm_ = LifeCommand{"vassalEnterLifeNode", {{"nodeId", Value(id)}}, "Entered " + node->label};
        confirm(Confirmation::life, "Enter " + node->label + "?", node->description,
            node->risky ? "Some choices here can kill this Vassal. · " + life_.location : life_.location, "Enter node");
    } else if (op == "life-inheritance") {
        const bool overflow = life_.decision == "Heirloom vault overflow";
        Value::Array ids;
        for (const auto index : heirloomPicks_) ids.push_back(life_.choices.at(index).command.payload.front().value);
        lifeConfirm_ = LifeCommand{overflow ? "vassalResolveVaultOverflow" : "vassalConfirmHeirloomLoadout",
            {{overflow ? "keepInstanceIds" : "equippedInstanceIds", Value(std::move(ids))}}, "Inheritance recorded"};
        confirm(Confirmation::life, overflow ? "Confirm vault?" : "Confirm loadout?",
            overflow ? "Unselected Heirlooms will be lost." : "The chosen Heirlooms will be equipped for this tenure.",
            {}, "Confirm");
    } else if (op == "life-choice") {
        const auto index = std::stoul(id);
        if (index >= life_.choices.size()) return;
        const auto& choice = life_.choices[index];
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
            lifeConfirm_ = choice.command;
            const bool checkout = choice.command.kind == "vassalConfirmLifeNode";
            const auto& shop = *life_.shop;
            std::string summary = checkout ? "Apply the board shown in this draft." : "Refresh this shop's offers.";
            if (checkout && !shop.discarded.empty())
                summary += " Discard " + std::to_string(shop.discarded.size()) + (shop.discarded.size() == 1 ? " Practice." : " Practices.");
            if (checkout && !shop.demolished.empty())
                summary += " Demolish " + std::to_string(shop.demolished.size()) + (shop.demolished.size() == 1 ? " Structure." : " Structures.");
            confirm(Confirmation::shop, checkout ? "Confirm checkout?" : "Delve?", summary,
                choice.detail, checkout ? "Check out" : "Delve");
        } else if (inventoryChoice(choice)) {
            const auto found = std::ranges::find(heirloomPicks_, index);
            if (found != heirloomPicks_.end()) heirloomPicks_.erase(found);
            else if (heirloomPicks_.size() < (life_.decision == "Heirloom vault overflow" ? 6 : 3))
                heirloomPicks_.push_back(index);
            else notify("The selection is full. Deselect an Heirloom to make room.", true);
            lifeDirty_ = true;
        } else if (choice.command.kind == "vassalConfirmLifeNode" || choice.command.kind == "vassalRerollShop") {
            lifeConfirm_ = choice.command;
            auto detail = choice.preview ? choice.preview->settlement + " · " + choice.preview->duration : choice.detail;
            auto summary = std::string("Commit this decision and update the forecast.");
            if (choice.preview && choice.preview->incoming) {
                const auto& incoming = *choice.preview->incoming;
                summary = "Incoming · " + incoming.label + " · " + incoming.rarity + " · " + incoming.effect;
                if (choice.preview->displaced) {
                    const auto& old = *choice.preview->displaced;
                    detail = "Replaced · " + old.label + " · " + old.rarity + " · " + old.effect;
                }
            }
            confirm(Confirmation::life, choice.label + "?", summary, detail, "Confirm");
        } else if (choice.command.kind == "vassalSelectLifeOption") {
            const auto command = choice.command;
            if (choice.selected) return;
            if (choice.target.empty()) lifeTarget_.clear();
            else if (lifeAtlas_) {
                lifeTarget_ = choice.target;
                selectRegion(choice.target);
            }
            stageLife(command);
        } else if (choice.command.kind == "vassalChooseDevelopmentStat" || choice.command.kind == "vassalChooseCommission") {
            lifePick_ = index;
            lifeDirty_ = true;
        } else submitLife(choice.command);
    }
}

}
