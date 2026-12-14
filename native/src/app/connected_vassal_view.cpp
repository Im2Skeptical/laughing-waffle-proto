#include "connected_vassal_view.hpp"
#include "connected_view.hpp"
#include "connected_layout.hpp"
#include "connected_markup.hpp"
#include "sim/vassal/presentation.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <numeric>
#include <optional>
#include <span>
#include <vector>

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
            escape(effect.before) + (effect.before == effect.after ? "" :
                "  ›  <span class=\"effect-after\">" + escape(effect.after) + "</span>") + "</strong></div>";
    return html;
}

std::string portrait(std::string_view path, std::string_view style)
{
    return "<div class=\"" + std::string(style) + "\" style=\"decorator:image(" + escape(path) + " contain);\"></div>";
}

std::string relicFace(const HeirloomReading& item, std::string_view verb, bool inheritance = false)
{
    return relicArt(item.id, "relic-object") + "<div class=\"relic-copy\"><div><strong>" +
        escape(item.label) + "</strong> <span class=\"relic-rarity " + escape(inheritance ? item.condition : item.rarity) + "\">" +
        escape(inheritance ? item.condition : item.rarity) + "</span></div><div class=\"relic-effect\">" + escape(item.effect) +
        "</div></div>" + (verb.empty() ? "" : "<span class=\"relic-verb\">" + escape(verb) + "</span>");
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

std::vector<std::size_t> candidateOrder(const LifeReading& life)
{
    std::vector<std::size_t> indices(life.candidates.size());
    std::iota(indices.begin(), indices.end(), 0);
    if (life.choosingFounder)
        std::ranges::stable_partition(indices, [&](auto index) { return life.candidates[index].identity == "warrior"; });
    return indices;
}

std::string_view founderArt(bool warrior)
{
    return warrior ? "/ui/founder-warrior.png" : "/ui/founder-scholar.png";
}

constexpr std::string_view mysteryArt = "/images/dark-fantasy/vassal-class-v1/mystery.png";
constexpr std::string_view lockedTip = "Future founding class · Another founding class joins a later run. "
    "Begin with a Warlord or Philosopher for now.";

std::string_view founderStatTip(std::string_view name)
{
    if (name == "Cunning")
        return "Base attribute · +1 Prestige per completed node, on top of 3 base. Scholars replace this with "
            "Ingenuity and keep the base income.";
    if (name == "Intelligence")
        return "Base attribute · 8% off Prestige costs per point, up to 60%. Costs round up. Warriors replace "
            "this with Prowess and lose the discount.";
    if (name == "Wisdom")
        return "Base attribute · +1 EXP per completed node, on top of 2 base. Both classes keep this attribute.";
    if (name == "Effectiveness")
        return "Base attribute · 8% off time costs per point, up to 60%. Costs round up. Also discounts Delve.";
    if (name == "Prowess")
        return "Class attribute · Replaces Intelligence. Each point gives +1 global Martial Force and +15% of "
            "the base RISK success chance. A base chance of 50% becomes 57.5% at 1 and 65% at 2, capped at 100%. "
            "Loses Intelligence’s 8% Prestige-cost discount. Natural mortality is a separate roll.";
    return "Class attribute · Replaces Cunning. Each point gives +5% shop-quality chance and +1 Research on "
        "DISCOVERY. Above 100%, surplus rolls for another tier. 125% is one sure tier and a 25% chance of a "
        "second, up to Diamond. Prices stay the same. Loses Cunning’s extra Prestige per node. The 3 base stays.";
}

struct FounderAbility {
    std::string_view title, summary, art, tip;
};

constexpr FounderAbility warriorAbilities[]{
    {"Personal Retinue", "+1 Martial Force per 10 held Prestige", "vigil",
        "+1 global Martial Force per 10 Prestige you hold. No population cap. Spending Prestige lowers the "
        "bonus. Supplied Retinue improvements add Force directly."},
    {"Risk reward", "+15 Prestige on RISK success", "crisis",
        "+15 Prestige on every successful RISK, on top of the action reward. Applies to all risky node actions, "
        "including Relic searches. Protection after a failed roll does not count as success."},
};
constexpr FounderAbility scholarAbilities[]{
    {"Commissions", "Gain Prestige each Commission completion", "patronage",
        "Always keep one Commission underway. Finish it through your nodes, then pick the next of 3. "
        "Easy 20 · Medium 40 · Hard 60 Prestige. Structures pay when construction starts. Gain 30 Prestige "
        "and Gold-or-better Relics are tiered tasks."},
    {"Delve", "Spend 10 years to reroll shop offers", "study",
        "Spend 10 base years to refresh a shop’s offers, less Effectiveness. No Prestige cost. Repeatable "
        "before purchases are staged. Time, aging and mortality resolve before new offers appear."},
};

std::string dossierHelp(std::string_view classes, std::string_view title, std::string_view tip)
{
    return "<button class=\"button dossier-control " + std::string(classes) + "\" data-op=\"help-pin\" data-id=\"" +
        escape(title) + "\" data-help=\"" + escape(tip) + "\" aria-label=\"" + escape(title) + "\">";
}

// The Chronicle crest (vassal-life-hud-pixi.js). Geometry is the browser's
// CREST table in stage units; 1em is 10 units, so View::syncWindow scales the
// whole crest about the bar's pivot by setting one font-size on #life-hud.
namespace crest {

constexpr double pivotX = 712, top = 34;
constexpr std::string_view artDir = "/images/dark-fantasy/chronicle-hud-frames-v1/";

std::string em(double units) { return number(units / 10, 3) + "em"; }

std::string box(double x, double y, double w, double h)
{
    return "left:" + em(x) + ";top:" + em(y) + ";width:" + em(w) + ";height:" + em(h) + ";";
}

// Stage position to crest position.
std::string stage(double x, double y, double w, double h) { return box(x - pivotX, y - top, w, h); }

// Shows texture rows/columns [from, to) stretched into a box: the browser's addSliced pieces.
std::string window(std::string_view file, double texW, double texH, double fromX, double fromY,
    double x, double y, double w, double h, double sx, double sy, std::string_view extra = {})
{
    return "<div class=\"crest-slice\" style=\"" + box(x, y, w, h) + "\"><div style=\"" +
        box(-fromX * sx, -fromY * sy, texW * sx, texH * sy) + "decorator:image(" + std::string(artDir) +
        std::string(file) + " fill);" + std::string(extra) + "\"></div></div>";
}

// Five-slice carving: ends and centre ornament keep their size; the plain runs stretch.
std::string sliced(std::string_view file, double texW, double texH, std::array<double, 4> cuts, double width,
    double unit, std::optional<std::pair<double, double>> rows = {}, double height = 0)
{
    const auto [a, b, c, d] = cuts;
    const double fixed = (a + (c - b) + (texW - d)) * unit;
    const double extra = std::max(0., width - fixed - ((b - a) + (d - c)) * unit);
    const std::array<std::array<double, 3>, 5> spans{{{0, a, 0}, {a, b, .5}, {b, c, 0}, {c, d, .5}, {d, texW, 0}}};
    std::vector<std::array<double, 3>> bands{{0, texH, texH * unit}};
    if (rows) {
        const auto [r0, r1] = *rows;
        bands = {{0, r0, r0 * unit}, {r0, r1, std::max(1., height - (r0 + texH - r1) * unit)}, {r1, texH, (texH - r1) * unit}};
    }
    std::string html;
    double atY = 0;
    for (const auto& [y0, y1, h] : bands) {
        double atX = 0;
        for (const auto& [x0, x1, share] : spans) {
            if (x1 <= x0) continue;
            const double w = (x1 - x0) * unit + extra * share;
            html += window(file, texW, texH, x0, y0, atX, atY, w, h, w / (x1 - x0), h / (y1 - y0));
            atX += w;
        }
        atY += h;
    }
    return html;
}

std::string text(double x, double y, double w, double h, std::string_view classes, const std::string& value)
{
    return "<div class=\"crest-text " + std::string(classes) + "\" style=\"" + box(x, y, w, h) + "line-height:" + em(h) +
        ";\"><span>" + escape(value) + "</span></div>";
}

// The browser measures plaques with an Arial probe (about 0.56 em per figure).
double textWidth(std::string_view value, double size) { return static_cast<double>(value.size()) * size * .56; }

std::string_view statIcon(std::string_view label)
{
    if (label == "Cunning") return "prestige";
    if (label == "Intelligence") return "stock-instrument";
    if (label == "Wisdom") return "faith";
    if (label == "Effectiveness") return "phase";
    if (label == "Ingenuity") return "stock-knowledge";
    return "stock-arms";
}

}

}

std::string candidateCards(const LifeReading& life, std::string_view selected, bool disabled)
{
    const bool founder = life.choosingFounder;
    auto html = std::string("<div class=\"life-candidates\">");
    for (const auto i : candidateOrder(life)) {
        const auto& candidate = life.candidates[i];
        const auto id = std::to_string(i);
        const auto chosen = candidate.id == selected;
        if (!founder) {
            html += "<div class=\"life-candidate-slot" + std::string(chosen ? " chosen" : "") +
                "\"><button class=\"button successor-face\" data-op=\"life-candidate\" data-id=\"" + id +
                "\" aria-pressed=\"" + (chosen ? "true" : "false") + "\"><div class=\"successor-identity\">" +
                portrait(candidate.art, "life-portrait") + "<div><h3>Vassal " + std::to_string(i + 1) +
                "</h3><p>" + escape(candidate.name) + " · " + escape(candidate.location) + "</p><p>Age " +
                number(candidate.age) + " · " + number(candidate.prestige) + " Prestige</p></div></div>" +
                "<p class=\"life-candidate-stat\">";
            for (const auto& [trait, value] : candidate.stats)
                html += "<span>" + escape(trait.substr(0, 3)) + " <strong>" + number(value) + "</strong></span>";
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
        // protovassal-introduction-pixi.js: a 520-unit painted panel in the
        // class colours, the framed founder portrait, name, unlock and playstyle.
        const bool warrior = candidate.identity == "warrior";
        std::string name;
        for (const char c : candidate.name) name += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        html += "<button class=\"button founder-card class-" + candidate.identity + (chosen ? " chosen" : "") +
            "\" data-op=\"life-candidate\" data-id=\"" + id + "\" aria-pressed=\"" + (chosen ? "true" : "false") +
            "\" aria-label=\"" + escape(candidate.name) + " details\"><div class=\"founder-fill\"></div>" +
            paintedPanel() +
            portrait(founderArt(warrior), "founder-crest") +
            "<div class=\"founder-name titling\">" + escape(name) + "</div><div class=\"founder-unlocks\">UNLOCKS " +
            (warrior ? "WARRIOR" : "SCHOLAR") + "</div><div class=\"founder-playstyle\">" +
            std::string(classSummary(candidate.identity)) + "</div>" + (chosen ? "<div class=\"founder-focus\"></div>" : "") +
            "</button>";
    }
    if (founder) {
        for (std::size_t i = life.candidates.size(); i < 4; ++i) {
            html += "<div class=\"founder-card locked\" data-help=\"" + escape(lockedTip) + "\">"
                "<div class=\"founder-fill\"></div>" + paintedPanel() +
                portrait(mysteryArt, "founder-crest founder-mystery") +
                "<div class=\"founder-question titling\">?</div><div class=\"founder-name titling\">LOCKED</div></div>";
        }
    }
    return html + "</div>";
}

std::string candidateDossier(const LifeReading& life, const LifeCandidate& candidate,
    const std::function<std::string(std::string_view)>& icon)
{
    const bool warrior = candidate.identity == "warrior";
    const std::string_view replaced = warrior ? "Intelligence" : "Cunning";
    const std::string_view featured = warrior ? "Prowess" : "Ingenuity";
    const auto style = warrior ? "class-warrior" : "class-scholar";
    std::string html = "<div class=\"founder-dossier " + std::string(style) + "\">"
        "<button class=\"button dossier-control dossier-banner class-panel\" data-op=\"life-candidate-focus\" "
        "aria-label=\"Preview birthplace on the atlas\" data-help=\"Preview birthplace on the atlas.\">" +
        paintedPanel(true) + portrait(founderArt(warrior), "dossier-portrait") +
        "<div class=\"dossier-name titling\">" + (warrior ? "WARLORD" : "PHILOSOPHER") +
        "</div><div class=\"dossier-unlocks\">" + (warrior ? "UNLOCKS WARRIOR" : "UNLOCKS SCHOLAR") +
        "</div><div class=\"dossier-flavour\">" +
        (warrior ? "Their courage outlives their name." : "A patient mind leaves its mark.") + "</div></button>";
    html += "<div class=\"dossier-label dossier-attributes\">ATTRIBUTES</div><div class=\"dossier-stats\">";
    for (const std::string_view base : {"Cunning", "Intelligence", "Wisdom", "Effectiveness"}) {
        const bool special = base == replaced;
        const auto name = special ? featured : base;
        html += dossierHelp(special ? "dossier-chip class-panel" : "dossier-chip", name, founderStatTip(name));
        if (special) html += "<div class=\"dossier-halo\"></div>";
        html +=
            paintedPanel() + "<div class=\"tablet-socket\"><div class=\"tablet-ring\"></div>"
            "<div class=\"tablet-icon\">" + icon(crest::statIcon(name)) + "</div></div><div class=\"dossier-stat titling\">" +
            escape(name) + "</div>";
        if (special) html += "<div class=\"dossier-replacement\"><span>" + escape(base) + "</span> replaced</div>";
        html += "</button>";
    }
    html += "</div>" + dossierHelp("dossier-feature class-panel", featured, founderStatTip(featured)) +
        "<div class=\"dossier-halo\"></div>" + paintedPanel() +
        "<div class=\"dossier-feature-title\">CLASS ATTRIBUTE · " +
        (warrior ? "PROWESS" : "INGENUITY") + "</div><div class=\"dossier-effects\">" +
        (warrior ? "<div><span></span>+1 Martial Force per point</div><div><span></span>15% increased RISK success chance per point</div>" :
            "<div><span></span>+5% shop-quality chance per point</div><div><span></span>+1 Research on DISCOVERY per point</div>") +
        "</div><div class=\"dossier-chevron\">›</div></button>";
    html += "<div class=\"dossier-label dossier-ability-label\">CLASS ABILITIES</div><div class=\"dossier-abilities\">";
    for (const auto& ability : warrior ? warriorAbilities : scholarAbilities) {
        html += dossierHelp("dossier-ability", ability.title, "Class ability · " + std::string(ability.tip)) +
            "<div class=\"dossier-ability-art art-" + std::string(ability.art) + "\"></div>" +
            paintedPanel() + "<div class=\"dossier-info\">i</div><div class=\"dossier-accent\"></div>"
            "<div class=\"dossier-ability-name titling\">" + escape(ability.title) + "</div><div class=\"dossier-summary\">" +
            escape(ability.summary) + "</div><div class=\"dossier-more\">DETAILS ›</div></button>";
    }
    html += "</div>" + button("life-candidate-back", {}, "‹  BACK TO LEADERS", "dossier-back") +
        "<div class=\"dossier-tabs\" role=\"group\" aria-label=\"Founder classes\">";
    for (const auto index : candidateOrder(life)) {
        const auto& tab = life.candidates[index];
        const bool chosen = tab.id == candidate.id;
        html += "<button class=\"button dossier-control founder-tab class-" + escape(tab.identity) +
            (chosen ? " chosen class-panel" : "") + "\" data-op=\"life-candidate\" data-id=\"" + std::to_string(index) +
            "\" aria-pressed=\"" + (chosen ? "true" : "false") + "\">" +
            (chosen ? "<div class=\"dossier-halo\"></div>" : "") + paintedPanel() +
            portrait(founderArt(tab.identity == "warrior"), "dossier-emblem") +
            "<div class=\"dossier-tab-name\">" + escape(tab.name) + "</div></button>";
    }
    for (auto slot = life.candidates.size(); slot < 4; ++slot)
        html += dossierHelp("founder-tab locked", "Locked tradition", lockedTip) + paintedPanel() +
            portrait(mysteryArt, "dossier-emblem") + "<div class=\"dossier-lock\"><div></div></div>"
            "<div class=\"dossier-tab-name\">Locked</div></button>";
    html += "</div>";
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

std::string pausedRelic(const LifeReading& life, const std::vector<std::size_t>& picks, bool reviewing, bool disabled)
{
    // A pending reward has no offer selection. Use the first legal
    // destination to identify it, just as on the comparison screen.
    const HeirloomReading* item = nullptr;
    std::string art;
    for (const auto& choice : life.choices) {
        if (!choice.preview || !choice.preview->incoming) continue;
        if (choice.selected || choice.destination != LifeChoice::Destination::none) {
            item = &*choice.preview->incoming;
            break;
        }
        if (choice.command.kind == "vassalSelectLifeOption")
            art += relicArt(choice.preview->incoming->id, "relic-object");
    }
    const bool loadout = life.decision == "Successor's Heirlooms";
    if (loadout) {
        for (const auto index : picks) {
            if (index >= life.choices.size()) continue;
            const auto& preview = life.choices[index].preview;
            if (preview && preview->incoming) art += relicArt(preview->incoming->id, "relic-object");
        }
        if (art.empty()) art = relicArt("bag", "relic-object");
    }
    if (!item && art.empty()) return {};
    if (item) art = relicArt(item->id, "relic-object");
    const auto label = loadout ? std::to_string(picks.size()) + " / 3 equipped" : item ? item->label : "Choose a relic";
    const auto action = loadout ? "Return to loadout" : reviewing ? "Review choice" : "Return to relics";
    return std::string("<button class=\"button relic-return\" data-op=\"life-open-decision\"") +
        (disabled ? " disabled=\"disabled\"" : "") + "><div class=\"relic-tray\">" + art +
        "</div><strong>" + escape(label) + "</strong><span>" + action + "</span></button>";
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

std::string vassalHud(const LifeReading& life, const std::function<std::string(std::string_view)>& icon)
{
    if (!life.status) return {};
    const auto& hud = *life.status;
    using namespace crest;
    std::string html = "<div class=\"crest\">";

    // Lintel: neutral stone; class identity lives in the medallion.
    html += "<div class=\"crest-lintel\" style=\"" + stage(680, 74, 960, 65) + "\">";
    for (int i = 0; i < 4; ++i)
        html += "<div class=\"crest-art\" style=\"" + box(i * 256, 0, 256, 65) + "decorator:image(" + std::string(artDir) +
            "lintel-mid.png fill);\"></div>";
    html += "</div><div class=\"crest-art\" style=\"" + stage(620, 74, 89, 113) + "decorator:image(" + std::string(artDir) +
        "lintel-cap-left.png fill);\"></div><div class=\"crest-art\" style=\"" + stage(1700 - 81, 74, 81, 113) +
        "decorator:image(" + std::string(artDir) + "lintel-cap-right.png fill);\"></div>";

    // Portrait medallion breaking the bar's left end. The portrait is 90 units (browser 106)
    // so its square corners stay under the opaque ring; RmlUi does not clip it round.
    const auto location = "Open " + life.location;
    html += "<button class=\"button crest-portrait\" data-op=\"life-location\" style=\"" + stage(515, 66, 90, 90) +
        "\" data-help=\"" + escape(life.name + " · " + location) + "\" aria-label=\"" + escape(life.name) +
        ". Open the Vassal's current region\">" + (hud.portrait.empty() ? "" : portrait(hud.portrait, "crest-portrait-art")) +
        "</button>";
    const bool classRing = hud.identity == "scholar" || hud.identity == "warrior";
    html += "<div class=\"crest-art\" style=\"" + (classRing ? stage(483, 34, 154, 154) : stage(489.5, 38.5, 141, 145)) +
        "decorator:image(" + std::string(artDir) + (classRing ? "medallion-" + hud.identity : std::string("medallion")) +
        ".png fill);\"></div>";

    // Life plaque: Age and Level over the EXP groove.
    constexpr double threshold = 10, lifeW = 180, lifeH = 86;
    const auto level = number(hud.level);
    const auto age = number(std::floor(hud.age));
    const auto exp = std::max(0., std::floor(hud.exp));
    const auto pending = hud.pendingLevels;
    html += "<div class=\"crest-life\" style=\"" + stage(646, 56, lifeW, lifeH) + "\" data-help=\"" +
        escape("Age " + age + " · Level " + level + " · EXP " + number(exp) + " / " + number(threshold) + " · " +
            (pending > 0 ? number(pending) + (pending == 1 ? " level" : " levels") + " to choose." :
                "Completed nodes add EXP; each full groove is a level and an attribute point.")) +
        "\" aria-label=\"" + escape("Age " + age + ", Level " + level + ", " + number(exp) + " of 10 EXP") + "\">" +
        sliced("stat-plaque.png", 62, 57, {12, 20, 42, 50}, lifeW, 1.15, std::pair{24., 46.}, lifeH);
    if (pending > 0) html += "<div class=\"crest-glow\" style=\"" + box(lifeW / 2 - 14, -6, 28, 28) + "\"></div>";
    html += text(15, 26, lifeW * .58 - 18, 24, "crest-age", "AGE " + age) +
        text(lifeW * .42, 26, lifeW * .58 - 15, 24, "crest-level", "LV " + level);
    const double ratio = std::clamp(exp / threshold, 0., 1.), gx = 14, gy = 52, gw = lifeW - 28, gh = 20, gu = gh / 23;
    html += "<div class=\"crest-slice\" style=\"" + box(gx, gy, gw, gh) + "\">" +
        sliced("exp-groove-empty.png", 122, 23, {8, 60, 62, 114}, gw, gu) + "</div>";
    if (ratio > 0) {
        const double inner = 6 * gu;
        html += "<div class=\"crest-slice crest-exp-full\" style=\"" + box(gx, gy, inner + (gw - 2 * inner) * ratio, gh) + "\">" +
            sliced("exp-groove-full.png", 122, 23, {8, 60, 62, 114}, gw, gu) + "</div>";
    }
    for (int q = 1; q <= 3; ++q) {
        const double sx = gx + 7 + (gw - 14) * q / 4, sy = gy + gh / 2;
        html += "<div class=\"crest-slice\" style=\"" + box(sx - 5.5, sy - 5.5, 11, 11) + "\"><div style=\"" +
            box(-6 * 1.1, -5 * 1.1, 64 * 1.1, 64 * 1.1) +
            "decorator:image(/images/dark-fantasy/class-picker-frames-v1/window-corner-tl.png fill);" +
            (ratio >= q / 4. ? "" : "image-color:#5f5c55;") + "\"></div></div>";
    }
    html += "</div>";

    // Prestige bank and income pendants, joined by two brass rods.
    const auto prestige = number(std::max(0., hud.prestige));
    const double pendantX = 836, pendantY = 62, pendantU = 1.15;
    const double pendantW = std::clamp(textWidth(prestige, 26) + 74, 104., 200.);
    html += "<button class=\"button crest-pendant\" data-op=\"life-prestige\" style=\"" +
        stage(pendantX, pendantY, pendantW, 75) + "\" data-help=\"" +
        escape("Prestige " + prestige + " · Spent on Lifegraph choices; earned by completed nodes.") +
        "\" aria-label=\"" + escape(prestige + " Prestige. Inspect Prestige sources") + "\">" +
        sliced("pendant.png", 90, 65, {28, 45, 45, 60}, pendantW, pendantU) +
        "<div class=\"crest-icon\" style=\"" + box(12, 33, 28, 28) + "\">" + icon("prestige") + "</div>" +
        text(46, 33, pendantW - 58, 28, "crest-prestige", prestige) + "</button>";
    const double incomeX = pendantX + pendantW + 6, incomeW = 104;
    for (const double y : {32., 62.})
        html += "<div class=\"crest-rod\" style=\"" + stage(pendantX + pendantW - 5, pendantY + y - 1.5, incomeX - pendantX - pendantW + 10, 3) + "\"></div>";
    const auto income = "+" + number(hud.prestigeIncome);
    html += "<div class=\"crest-income\" style=\"" + stage(incomeX, pendantY, incomeW, 75) + "\" data-help=\"" +
        escape(income + " Prestige per completed node, from the Vassal and player-held regions. "
            "Node rewards are additional; Delve and campaign encounters award no node income.") +
        "\" aria-label=\"" + escape(income + " Prestige income") + "\">" +
        sliced("pendant.png", 90, 65, {28, 45, 45, 60}, incomeW, pendantU) +
        text(14, 33, incomeW - 28, 28, "crest-income-value", income) + "</div>";
    const double prestigeRight = incomeX + incomeW;

    // Tabs draw beneath the plaques and sockets so stat values stay readable.
    std::string upper;
    // Stat plaques: icon and value; the label lives in the help.
    const double statsX = std::max(1080., prestigeRight + 8);
    for (std::size_t i = 0; i < hud.stats.size(); ++i) {
        const auto& [label, value] = hud.stats[i];
        upper += "<div class=\"crest-stat\" style=\"" + stage(statsX + static_cast<double>(i) * 74, 68, 68, 63) +
            "\" data-help=\"" + escape(label + " " + number(value) + " · " + std::string(traitEffect(label))) +
            "\" aria-label=\"" + escape(label + " " + number(value)) + "\"><div class=\"crest-art\" style=\"" +
            box(0, 0, 68.2, 62.7) + "decorator:image(" + std::string(artDir) + "stat-plaque.png fill);\"></div>" +
            "<div class=\"crest-icon\" style=\"" + box(6, 28, 26, 26) + "\">" + icon(statIcon(label)) + "</div>" +
            text(34, 29, 30, 24, "crest-stat-value", number(value)) + "</div>";
    }

    // Heirloom sockets and the bag.
    const double heirloomsX = 1386 + statsX - 1080, size = 54, step = 62, cy = 100;
    std::size_t carried = 0;
    for (const auto& item : hud.carry) carried += !item.id.empty();
    for (int i = 0; i < 4; ++i) {
        const double cx = heirloomsX + i * step + size / 2;
        upper += "<div class=\"crest-socket\" style=\"" + stage(cx - 31, cy - 31, 62, 62) + "\"><div class=\"crest-socket-well\"></div>"
            "<div class=\"crest-socket-ring\"></div></div>";
        const auto slot = stage(cx - size / 2, cy - size / 2, size, size);
        if (i < 3) {
            const auto& item = hud.equipped[static_cast<std::size_t>(i)];
            const auto label = item.id.empty() ? std::string("Empty heirloom socket") : item.label + " · " + item.rarity;
            upper += "<button class=\"button crest-heirloom\" data-op=\"life-heirlooms\" data-id=\"Equipped\" style=\"" + slot +
                "\" data-help=\"" + escape(label) + "\" aria-label=\"" + escape(label) + "\">" +
                (item.id.empty() ? std::string{} : relicArt(item.id, "crest-heirloom-art")) + "</button>";
        } else {
            const auto label = "Heirloom bag · " + std::to_string(carried) + "/3 carried. Open to inspect active, carried and stored heirlooms.";
            upper += "<button class=\"button crest-heirloom\" data-op=\"life-heirlooms\" data-id=\"Carry\" style=\"" + slot +
                "\" data-help=\"" + escape(label) + "\" aria-label=\"" + escape(label) + "\">" +
                relicArt("bag", "crest-heirloom-art") +
                (carried ? text(28, 32, 24, 20, "crest-bag-count", std::to_string(carried)) : std::string{}) + "</button>";
        }
    }

    // Hanging tabs: task (Commission or Retinue) and location, measured right to left.
    struct Tab { std::string value, help; };
    std::vector<Tab> tabs;
    if (!hud.commission.empty()) {
        const auto progress = hud.commissionDetail.substr(0, hud.commissionDetail.find(" · "));
        tabs.push_back({hud.commission + (progress.find('/') != std::string::npos ? " " + progress : ""),
            hud.commission + " · " + hud.commissionDetail + (hud.commissionHelp.empty() ? "" : " · " + hud.commissionHelp)});
    } else if (!hud.retinue.empty()) {
        tabs.push_back({hud.retinue.substr(0, hud.retinue.find(" · ")), "Personal Retinue · " + hud.retinue});
    }
    tabs.push_back({life.location, life.location + " · The Vassal's current region."});
    constexpr double tabsRight = 1690, tabY = 113, tabMin = 76, tabGap = 8, tabU = .9;
    double natural = 0;
    for (const auto& tab : tabs) natural += std::max(tabMin, textWidth(tab.value, 20) + 34);
    const double available = tabsRight - (prestigeRight + tabGap * 2) - tabGap * static_cast<double>(tabs.size() - 1);
    const double fit = std::min(1., available / natural);
    double right = tabsRight;
    for (auto tab = tabs.rbegin(); tab != tabs.rend(); ++tab) {
        const double w = std::max(tabMin, textWidth(tab->value, 20) + 34) * fit;
        const double x = right - w;
        right = x - tabGap;
        const double type = std::min(1., (w - 30) / std::max(1., textWidth(tab->value, 20)));
        html += "<div class=\"crest-tab\" style=\"" + stage(x, tabY, w, 73) + "\" data-help=\"" + escape(tab->help) +
            "\" aria-label=\"" + escape(tab->help) + "\">" + sliced("tab.png", 80, 81, {16, 28, 52, 64}, w, tabU) +
            "<div class=\"crest-text crest-tab-text\" style=\"" + box(4, 22, w - 8, 24) + "line-height:" + em(24) +
            ";\"><span style=\"font-size:" + number(2 * type, 3) + "em;\">" + escape(tab->value) + "</span></div></div>";
    }
    html += upper;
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

std::string View::relicChoices(bool disabled) const
{
    using Destination = LifeChoice::Destination;
    // A row always refers to a quoted command. A full-bag swap has one
    // command per pair of equipped and carried slots, revealed in two steps.
    std::string offers, equipped, bag, decline, gearSlot, bagSlot, surrender;
    const LifePreview* reading = nullptr;
    const HeirloomReading* moving = nullptr;
    const LifeChoice* plan = nullptr;
    std::optional<std::size_t> lastSlot;
    for (std::size_t i = 0; i < life_.choices.size(); ++i) {
        const auto& choice = life_.choices[i];
        const auto* preview = choice.preview ? &*choice.preview : nullptr;
        const auto* item = preview && preview->incoming ? &*preview->incoming : nullptr;
        const auto id = std::to_string(i);
        const bool offer = choice.command.kind == "vassalSelectLifeOption";
        const bool selected = offer ? choice.selected : relicDestination_ == i;
        if (offer && selected) reading = preview;
        if (!offer && !reading) reading = preview;
        if (!offer && selected) plan = &choice;
        const auto entry = [&](const HeirloomReading* shown, std::string_view verb, std::string_view style) {
            auto help = shown ? shown->label + " · " + shown->effect : choice.label;
            if (shown && !shown->inheritance.empty()) help += "\n" + shown->inheritance;
            if (offer && preview) {
                if (!preview->duration.empty()) help += "\n" + preview->duration;
                for (const auto& risk : preview->risks) if (risk.danger) help += " · " + risk.label;
            }
            if (!choice.reason.empty()) help = choice.reason;
            std::string body;
            if (style == "install") {
                const bool active = choice.destination == Destination::equip;
                const auto glyph = active ? portrait("/images/dark-fantasy/class-picker-frames-v1/socket.png", "relic-object") :
                    relicArt("bag", "relic-object");
                const auto detail = active ? "Gain its effect while equipped." : "No effect while carried.";
                const auto destination = shown ? "<div class=\"relic-destination\">" + relicArt(shown->id, "relic-object") +
                    "<div class=\"relic-badge\">" + glyph + "</div></div>" : glyph;
                body = destination + "<div class=\"relic-copy\"><strong>" + escape(choice.label) +
                    "</strong><div class=\"relic-effect\">" + detail + "</div></div>" +
                    (selected ? "<span class=\"relic-verb\">Selected</span>" : "");
                help = choice.label + "\n" + detail;
            } else if (offer && shown && preview && !preview->monsterPressure.empty()) {
                const auto pressure = preview->monsterPressure + " pressure";
                body = relicFace(*shown, {}) + "<div class=\"relic-verb\">" + (selected ? escape(verb) : "") +
                    "<div class=\"relic-toll\">" + escape(pressure) + "</div></div>";
                help += "\n" + preview->monsterPressure + " Monster pressure";
            } else body = shown ? relicFace(*shown, offer && !selected ? "" : verb) : "<strong>" + escape(choice.label) + "</strong>";
            return "<button class=\"button life-choice relic-row " + std::string(style) +
                (shown && offer ? " " + escape(shown->rarity) : "") +
                (selected ? " chosen" : "") + (choice.reason.empty() ? "" : " blocked") +
                "\" data-op=\"life-choice\" data-id=\"" + id + "\" data-help=\"" + escape(help) +
                "\" aria-label=\"" + escape(std::string(verb) + " " + help) + "\" aria-pressed=\"" +
                (selected ? "true" : "false") + (disabled ? "\" disabled=\"disabled" : "") + "\">" + body + "</button>";
        };
        if (offer) {
            if (!relicEquipSlot_) offers += entry(item, selected ? "Chosen" : "Choose", "offer");
            continue;
        }
        if (choice.relicBagSwap) {
            const auto& swap = *choice.relicBagSwap;
            if (relicEquipSlot_) {
                if (*relicEquipSlot_ != swap.equippedSlot) continue;
                moving = &swap.equipped;
                if (swap.discardEquipped)
                    surrender = entry(moving, selected ? "To lose" : "Discard", "discard worn");
                else bag += entry(preview && preview->displaced ? &*preview->displaced : nullptr,
                    selected ? "To lose" : "Discard", "discard");
            } else if (lastSlot != swap.equippedSlot) {
                equipped += entry(&swap.equipped, "Replace ›", "move");
                lastSlot = swap.equippedSlot;
            }
            continue;
        }
        if (relicEquipSlot_) continue;
        const auto* displaced = preview && preview->displaced ? &*preview->displaced : nullptr;
        switch (choice.destination) {
        case Destination::equip:
            if (displaced) equipped += entry(displaced, "To bag", "move");
            else gearSlot = entry(item, "Equip", "install");
            break;
        case Destination::carry:
            if (displaced) bag += entry(displaced, "Replace", "discard");
            else bagSlot = entry(item, "Carry", "install");
            break;
        case Destination::decline:
        case Destination::none:
            decline = button("life-choice", id, choice.label, selected ? "decision relic-decline chosen" :
                "decision relic-decline", choice.reason.empty() ? "Review this choice before committing." : choice.reason, disabled);
            break;
        }
    }
    const auto column = [](std::string_view heading, const std::string& cards) {
        return "<div class=\"relic-column\"><h3>" + escape(heading) + "</h3>" + cards + "</div>";
    };
    const auto held = [](const HeirloomReading& item) {
        return "<div class=\"relic-row reserved\" data-help=\"" + escape(item.label + " · " + item.effect +
            (item.inheritance.empty() ? "" : "\n" + item.inheritance)) + "\">" + relicFace(item, {}) + "</div>";
    };
    std::string html = "<div class=\"relic-layout\">";
    if (moving && reading && reading->incoming) {
        html += column("Equip", held(*reading->incoming)) + column("Discard displaced relic", surrender +
            "<p class=\"relic-hint\">Keep your bag intact, or discard a carried item so " + escape(moving->label) +
            " can move to the bag.</p>") + column("Or discard from bag", bag);
    } else {
        const bool reward = offers.empty() && reading && reading->incoming;
        html += column(reward ? "Your reward" : "Choose a relic", reward ? held(*reading->incoming) : offers);
        const auto inventory = [&](std::span<const HeirloomReading> slots, const std::string& destinations,
                                   const std::string& open, bool active) {
            const auto available = std::ranges::find_if(slots, [](const auto& slot) { return slot.id.empty(); });
            const auto free = std::ranges::count_if(slots, [](const auto& slot) { return slot.id.empty(); });
            std::string heading = active ? "Equipped" : "In the bag";
            if (!destinations.empty())
                return column(active ? (bagSlot.empty() ? "Equip · replace one" : "Equip · move one to bag") :
                    "Carry · replace one", destinations);
            if (!open.empty())
                heading = std::string(active ? "Equip in slot " : "Carry in slot ") + std::to_string(available - slots.begin() + 1);
            else heading += " · " + std::to_string(slots.size() - free) + " / " + std::to_string(slots.size());
            std::string list;
            for (const auto& slot : slots) {
                if (!slot.id.empty()) list += held(slot);
                else if (!open.empty() && &slot == &*available) list += open;
            }
            if (list.empty())
                list = std::string("<p class=\"relic-hint\">") + (active ? "Equip a relic to gain its effects." :
                    "Carried relics are inactive.") + "</p>";
            return column(heading, list);
        };
        if (life_.status) {
            html += inventory(life_.status->equipped, equipped, gearSlot, true);
            html += inventory(life_.status->carry, bag, bagSlot, false);
        }
    }
    html += "</div><div class=\"vassal-preview relic-terms\">";
    const auto stakes = [&](const LifePreview& preview, bool specific) {
        auto result = lifeCostMarkup(preview, false);
        for (const auto& risk : preview.risks)
            result += std::string(risk.danger ? "<span class=\"relic-danger\">" : "<span class=\"vassal-risk\">") +
                escape(risk.label) + "</span>";
        if (specific && !preview.monsterPressure.empty())
            result += "<span class=\"relic-pressure\">" + escape(preview.monsterPressure) + " Monster pressure</span>";
        if (!preview.levelUpReward.empty())
            result += "<span class=\"relic-pressure\">" + escape(preview.levelUpReward) + "</span>";
        return result;
    };
    if (!reading) {
        // Show the shared time and risk up front. Monster pressure is
        // specific to each relic and appears on its own row.
        std::optional<std::string> shared;
        for (const auto& offer : life_.choices) {
            if (!offer.preview) { shared.reset(); break; }
            const auto price = stakes(*offer.preview, false);
            if (shared && price != *shared) { shared.reset(); break; }
            shared = price;
        }
        html += "<div class=\"relic-quote\">";
        if (shared) html += "<div class=\"relic-costs\">" + *shared + "</div>";
        return html + "<div class=\"relic-summary\">Choose a relic to compare your options. Hold an item for details.</div></div></div>";
    }

    // The destination remains reversible until the explicit final action.
    std::string confirm, summary;
    if (plan && reading->incoming) {
        const auto& item = reading->incoming->label;
        const auto* displaced = plan->preview && plan->preview->displaced ? &*plan->preview->displaced : nullptr;
        if (plan->destination == Destination::decline) {
            summary = "Leave " + item + " behind. The search still takes time and carries its risks.";
            confirm = "Confirm decline";
        } else {
            const bool equip = plan->destination == Destination::equip;
            confirm = equip ? "Equip relic" : "Carry relic";
            summary = (equip ? "Equip " : "Carry ") + item;
            if (moving && plan->relicBagSwap && !plan->relicBagSwap->discardEquipped) summary += " · Move " + moving->label + " to bag";
            if (displaced && (moving || !equip)) {
                confirm = "Confirm discard";
                summary += " · Lose " + displaced->label + " forever";
            } else if (displaced) summary += " · Move " + displaced->label + " to bag";
            if (!equip && !displaced) summary += " · No effect while carried";
        }
    } else if (plan) {
        summary = plan->label;
        confirm = "Confirm";
    } else if (moving) summary = "Choose what to discard. You can still go back.";
    else summary = "Choose where to put the relic. Only equipped relics grant effects.";
    html += "<div class=\"relic-quote\"><div class=\"relic-costs\">" + stakes(*reading, true) +
        "</div><div class=\"relic-summary\">" + escape(summary) + "</div></div>";
    if (plan || moving) html += button("life-relic-back", {}, plan ? "Undo" : "Back", "decision relic-back",
        plan ? "Clear this destination." : "Choose a different equipped relic.", disabled);
    html += decline;
    if (plan) html += button("life-relic-confirm", {}, confirm, "decision primary relic-commit", summary, disabled);
    return html + "</div>";
}

std::string View::decisionCard(std::size_t index, const LifeChoice& choice, bool selected, bool disabled) const
{
    const bool confirm = choice.command.kind == "vassalConfirmLifeNode";
    const bool commission = choice.command.kind == "vassalChooseCommission";
    const bool development = choice.command.kind == "vassalChooseDevelopmentStat";
    const auto& preview = choice.preview;
    if (commission && preview && preview->consequences.size() >= 3) {
        // vassal-commission-picker-pixi.js: label, description, difficulty and
        // reward in gold, and the ACCEPT cue. The whole card accepts.
        auto difficulty = preview->consequences[1];
        for (auto& c : difficulty) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        const auto& reward = preview->consequences[2];
        constexpr std::string_view separator = " · ";
        const auto at = reward.find(separator);
        const auto prestige = reward.substr(at == std::string::npos ? 0 : at + separator.size());
        return "<button class=\"button life-choice commission-card" + std::string(selected ? " chosen" : "") +
            (choice.reason.empty() ? "" : " blocked") + "\" data-op=\"life-choice\" data-id=\"" + std::to_string(index) +
            "\" data-help=\"" + escape(choice.reason.empty() ? preview->consequences[0] : choice.reason) + "\" aria-label=\"Accept " +
            escape(choice.label) + "\" aria-pressed=\"" + (selected ? "true" : "false") + (disabled ? "\" disabled=\"disabled" : "") +
            "\"><div class=\"commission-title titling\">" + escape(choice.label) + "</div><p class=\"commission-description\">" +
            escape(preview->consequences[0]) + "</p><p class=\"commission-reward\">" + escape(difficulty + " · +" + prestige) +
            "</p><p class=\"commission-accept\">ACCEPT ›</p>" +
            (choice.reason.empty() ? "" : "<p class=\"blocked-reason\">" + escape(choice.reason) + "</p>") + "</button>";
    }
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
    if (preview && preview->incoming && (choice.command.kind == "vassalResolveVaultOverflow" ||
        choice.command.kind == "vassalConfirmHeirloomLoadout")) {
        const auto& item = *preview->incoming;
        const auto pick = std::ranges::find(heirloomPicks_, index);
        const bool overflow = life_.decision == "Heirloom vault overflow";
        const bool full = heirloomPicks_.size() == (overflow ? 6u : 3u);
        const auto mark = selected ? (overflow ? "Kept" : "Slot " + std::to_string(1 + (pick - heirloomPicks_.begin()))) :
            overflow ? (full ? "Lose" : "Keep") : (full ? "Vault" : "Equip");
        const auto help = item.label + " · " + item.rarity + "\n" + item.effect + "\n" + item.inheritance;
        const auto status = !selected && full && overflow ? " discard" : selected ? " chosen" : "";
        return "<button class=\"button life-choice relic-row" + std::string(status) +
            "\" data-op=\"life-choice\" data-id=\"" + std::to_string(index) + "\" data-help=\"" +
            escape(help) + "\" aria-label=\"" + escape(mark + " " + help) + "\" aria-pressed=\"" +
            (selected ? "true" : "false") + (disabled ? "\" disabled=\"disabled" : "") + "\">" +
            relicFace(item, {}, true) + "<span class=\"relic-verb\">" + escape(mark) + "</span></button>";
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
    for (const auto& line : preview.risks) html += "<p class=\"vassal-risk\">" + escape(line.label) + "</p>";
    for (const auto& line : preview.consequences) html += "<p>" + escape(line) + "</p>";
    if (preview.incoming) html += heirloomFace(*preview.incoming, "Incoming Relic");
    if (preview.displaced) html += heirloomFace(*preview.displaced, "Replaced Heirloom");
    html += effectRows(preview.effects);
    if (!preview.note.empty()) html += "<p class=\"quiet\">" + escape(preview.note) + "</p>";
    return html + "</div>";
}

// vassal-resolution-recap-pixi.js and consequential-time-pixi.js: the calendar
// counters before and after the turning point on riveted plates, then the Age,
// Prestige and EXP lines.
std::string lifeRecap(const LifeResolution& recap, const std::array<Second, 4>& calendar)
{
    const auto year = std::max<Second>(1, calendar[3]);
    const auto moon = std::max<Second>(1, calendar[1]);
    const auto phase = std::max<Second>(1, moon / 6);
    const auto counters = [&](Second second) {
        const auto total = std::max<Second>(0, second);
        return std::array<Second, 3>{total / year, total % year / moon, total % year % moon / phase};
    };
    const auto before = counters(recap.start), after = counters(recap.after.second);
    constexpr std::string_view arrow = "<span class=\"recap-arrow\"><span class=\"arrow-shaft\"></span><span class=\"arrow-head\"></span></span>";
    constexpr std::string_view studs = "<span class=\"left\"></span><span class=\"right\"></span></span>";
    constexpr std::array<std::array<std::string_view, 2>, 3> cells{{{"year", "Years"}, {"moon", "Moons"}, {"phase", "Phases"}}};
    const bool award = recap.acquired && !recap.ended;
    std::string html = "<div class=\"vassal-recap\"><div class=\"recap-award\">"
        "<div id=\"recap-clock-face\" class=\"recap-wheel\"></div>";
    if (award) html += relicArt(recap.acquired->id, "relic-object");
    const auto headline = award ? recap.result : recap.ended ? "Tenure ended · " + recap.result :
        recap.delve ? "Delve time" : recap.title;
    const auto detail = award ? recap.acquired->rarity + " · " + recap.acquired->effect :
        recap.ended || recap.result == "Decision resolved." ? recap.region : recap.result;
    html += "<div class=\"recap-award-copy\"><h2 id=\"recap-headline\">" + escape(headline) + "</h2><p>" +
        escape(detail) + "</p></div></div>";
    html += "<div id=\"recap-clock-readings\" class=\"recap-calendar\">";
    for (std::size_t i = 0; i < cells.size(); ++i) {
        html += "<div class=\"recap-tile" + std::string(before[i] != after[i] ? " changed" : "") + "\">" +
            "<span class=\"recap-rivets\">" + std::string(studs) + "<span class=\"recap-rivets lower\">" + std::string(studs) +
            portrait("/images/dark-fantasy/piece-frames-v1/time-" + std::string(cells[i][0]) + ".png", "recap-tile-icon") +
            "<span class=\"recap-tile-name titling\">" + std::string(cells[i][1]) + "</span><span class=\"recap-before titling\">" +
            std::to_string(before[i]) + "</span>" + std::string(arrow) + "<strong class=\"recap-after\" id=\"recap-clock-" +
            std::string(cells[i][0]) + "\">0</strong></div>";
    }
    html += "</div>";
    if (!recap.ended && !recap.delve) {
        const auto change = [&](std::string_view label, std::string from, std::string to) {
            return "<div class=\"recap-change" + std::string(from != to ? " changed" : "") + "\"><span class=\"titling\">" +
                std::string(label) + "</span><strong class=\"titling\">" + from + std::string(arrow) + to + "</strong></div>";
        };
        const auto threshold = "/" + number(sim::vassal::development_threshold);
        html += "<div class=\"recap-changes\">" + change("AGE", number(recap.before.age), number(recap.after.age)) +
            change("PRESTIGE", number(recap.before.prestige), number(recap.after.prestige)) +
            change("EXP", number(recap.before.exp) + threshold, number(recap.after.exp) + threshold) + "</div>";
    }
    if (!recap.events.empty()) {
        html += recap.ended ? "<div class=\"recap-events inheritance\">" : "<div class=\"recap-events\">";
        for (const auto& line : recap.events) html += "<span>" + escape(line) + "</span>";
        html += "</div>";
    }
    if (recap.resumed) html += "<p class=\"quiet\">Changes since the saved resolution.</p>";
    return html + "</div>";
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
    const auto index = static_cast<std::size_t>(region - snapshot.regions.begin());
    const auto anchor = map_.project(session_.shapes()[index].label, area);
    const auto roof = map_.landmark(area, index, *region);
    const auto size = 9 * density_;
    const auto right = roof.w > 0 ? (roof.x + roof.w - anchor.x) / density_ + 10 : 19.f;
    const auto left = roof.w > 0 ? (roof.x - anchor.x) / density_ - 10 : -19.f;
    const SDL_FPoint offsets[]{{right,-17}, {left,-17}, {right,0}, {left,0}, {0,-31}, {0,29}, {34,-19}, {-34,-19}};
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
    recapPassage_.reset();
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
