// Decision choice surfaces ported from the browser's node-decision modal
// (vassal-node-decision/cards.js, resource-cost-pixi.js) and level-up modal
// (vassal-level-up-modal-pixi.js). Geometry is in browser design units, where
// one unit is half a dp.
#include "connected_view.hpp"
#include "connected_markup.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <string>
#include <vector>

namespace waffle::connected {
namespace {

using namespace markup;

std::string u(double units) { return number(units * .5, 2) + "dp"; }

std::string box(double x, double y, double w, double h)
{
    return "left:" + u(x) + ";top:" + u(y) + ";width:" + u(w) + ";height:" + u(h) + ";";
}

// The leading number of a cost such as "4 Food".
std::string amount(const std::string& text) { return text.substr(0, text.find(' ')); }

struct FooterResource {
    std::string icon, value, tone;
};

}

std::string View::costFooter(const ChoiceCardSpec& card, double y) const
{
    const double height = card.footerHeight, gap = 8;
    const double width = card.width - 12;
    const auto& cost = *card.cost;
    std::vector<FooterResource> resources;
    if (cost.prestigeCost > 0)
        resources.push_back({"prestige", number(cost.prestigeCost), card.unaffordable ? "cost-short" : ""});
    if (cost.prestigeGain > 0) resources.push_back({"prestige", "+" + number(cost.prestigeGain), "cost-gain"});
    for (const auto& entry : cost.costs) {
        if (entry.icon == "prestige") continue;
        const bool added = entry.icon == "pressure";
        resources.push_back({added ? "monster" : entry.icon, (added ? "+" : "") + amount(entry.text),
            added ? "cost-pressure" : ""});
    }
    const auto n = static_cast<double>(resources.size());
    const double rowH = n ? std::min(52 * .8, (height - 32) * .48 / n) : 0;
    const double rowsH = n * rowH + std::max(0., n - 1) * gap;
    const double timeH = std::min(52 * 1.25, n ? (height - 24 - rowsH - gap) * .9 : height - 24);
    const double timeY = std::max(8., (height - timeH - rowsH - (n ? gap : 0)) / 2);

    std::string tone = card.selected ? " selected" : card.unaffordable ? " unaffordable" : "";
    if (card.disabled && !card.selected && !card.unaffordable) tone += " muted";
    std::string html = "<button class=\"cost-footer" + tone + "\" data-op=\"" + card.op + "\" data-id=\"" +
        escape(card.id) + "\" aria-label=\"" + escape(card.footerLabel) + "\" style=\"" + box(6, y, width, height) +
        "\"" + (card.disabled ? " disabled=\"disabled\"" : "") + "><div class=\"cost-frame\"></div>";
    const double glass = std::min(24., timeH * .42);
    html += "<div class=\"cost-hourglass\" style=\"" + box(13 - glass / 2, timeY + timeH / 2 - glass / 2, glass, glass) +
        "\">" + cardIcon("hourglass") + "</div>";

    // Keep all three units readable in the narrower crossroads column.
    std::string duration = cost.duration;
    if (duration.size() > 18 || width < 300) {
        constexpr std::array suffix{"yr", "mo", "ph"};
        duration.clear();
        for (std::size_t i = 0; i < cost.time.size(); ++i) {
            if (cost.time[i] <= 0) continue;
            if (!duration.empty()) duration += "  ";
            duration += number(cost.time[i]) + " " + suffix[i];
        }
    }
    if (duration.empty()) duration = "No time";
    const auto type = std::min(26., (width - 56) / (.55 * static_cast<double>(duration.size())));
    html += "<div class=\"cost-time\" style=\"" + box(26, timeY, width - 52, timeH) +
        "font-size:" + u(type) + ";line-height:" + u(timeH) + ";\">" + escape(duration) + "</div>";
    const double inset = std::min(22., width * .055);
    for (std::size_t i = 0; i < resources.size(); ++i) {
        const double rowY = timeY + timeH + gap + static_cast<double>(i) * (rowH + gap);
        html += "<div class=\"cost-rule\" style=\"" + box(inset, rowY - gap / 2, width - inset * 2, 1) + "\"></div>";
        const double icon = std::min(52 * .76, rowH);
        html += "<div class=\"cost-row " + resources[i].tone + "\" style=\"" + box(inset, rowY, width - inset * 2, rowH) +
            "line-height:" + u(rowH) + ";\"><span class=\"cost-icon\" style=\"width:" + u(icon) + ";height:" + u(icon) +
            ";\">" + cardIcon(resources[i].icon) + "</span><span style=\"font-size:" + u(40 * .82 * icon / (52 * .76)) +
            ";\">" + escape(resources[i].value) + "</span></div>";
    }
    if (card.selected && card.op != "life-world-mode") html += "<div class=\"cost-mark cost-check\"></div>";
    else if (card.unaffordable) html += "<div class=\"cost-mark cost-alert\">!</div>";
    return html + "</button>";
}

// actionCard: illustration under a title plate, an optional summary shade and
// the face label, with the price footer below. The face inspects; the footer
// chooses.
std::string View::actionCard(const ChoiceCardSpec& card) const
{
    const double w = card.width, h = card.height, art = h - 12;
    std::string html = "<div class=\"choice-card action-card" + std::string(card.selected ? " chosen" : "") +
        (card.disabled ? " unavailable" : "") + (card.tier.empty() ? "" : " tier-" + card.tier) + "\" style=\"width:" +
        u(w) + ";height:" + u(h + (card.cost ? 8 + 112 : 0)) + ";\">";
    html += "<button class=\"choice-face\" data-op=\"" + card.inspectOp + "\" data-id=\"" + escape(card.id) +
        "\" aria-label=\"" + escape(card.title) + "\"" + (card.help.empty() ? "" : " data-help=\"" + escape(card.help) + "\"") +
        " style=\"" + box(0, 0, w, h) + "\"" + (card.disabled && card.inspectOp == card.op ? " disabled=\"disabled\"" : "") + ">";
    html += "<div class=\"choice-art\" style=\"" + box(6, 6, w - 12, art) + "decorator:image(" + escape(card.art) + " cover);\"></div>";
    html += "<div class=\"choice-plate\" style=\"" + box(7, 7, w - 14, 83) + "\"></div>";
    html += "<div class=\"choice-title\" style=\"" + box(18, 13, w - 36, 76) + "\">" + escape(card.title) + "</div>";
    if (!card.summary.empty()) {
        const double lines = std::max(1., std::ceil(static_cast<double>(card.summary.size()) * 24 * .5 / (w - 40)) +
            static_cast<double>(std::ranges::count(card.summary, '\n')));
        const double textH = std::min(lines * 28, art - 160);
        const double textY = art - 58 - textH;
        html += "<div class=\"choice-summary-shade\" style=\"" + box(7, textY - 12, w - 14, textH + 24) + "\"></div>";
        std::string summary;
        for (const char c : card.summary) summary += c == '\n' ? std::string("<br/>") : escape(std::string(1, c));
        html += "<div class=\"choice-summary\" style=\"" + box(20, textY, w - 40, textH) + "\">" + summary + "</div>";
    }
    html += "<div class=\"choice-face-label\" style=\"" + box(18, art - 36, w - 36, 30) + "\">" + escape(card.faceLabel) +
        "</div></button>";
    if (card.cost) html += costFooter(card, h + 8);
    return html + "</div>";
}

// Keep the complete effects legible over a dimmed field.
std::string View::outcomeCard(const ChoiceCardSpec& card, const std::vector<std::string>& effects) const
{
    const double w = card.width, h = card.height;
    std::string html = "<div class=\"choice-card outcome-card" + std::string(card.selected ? " chosen" : "") +
        (card.disabled ? " unavailable" : "") + (card.tier.empty() ? "" : " tier-" + card.tier) + "\" style=\"width:" +
        u(w) + ";height:" + u(h + (card.cost ? 8 + 112 : 0)) + ";\">";
    html += "<button class=\"choice-face\" data-op=\"" + card.op + "\" data-id=\"" + escape(card.id) + "\" aria-pressed=\"" +
        (card.selected ? "true" : "false") + "\"" + (card.help.empty() ? "" : " data-help=\"" + escape(card.help) + "\"") +
        " style=\"" + box(0, 0, w, h) + "\"" + (card.disabled ? " disabled=\"disabled\"" : "") + ">";
    html += "<div class=\"outcome-art\" style=\"" + box(4, 4, w - 8, h - 8) +
        "decorator:image(" + escape(card.art) + " cover);\"></div>";
    html += "<div class=\"outcome-title\" style=\"" + box(20, 20, w - 40, 80) + "\">" + escape(card.title) + "</div>";
    html += "<div class=\"outcome-effects\" style=\"" + box(20, 110, w - 40, h - 124) + "\">";
    for (const auto& effect : effects)
        html += std::string("<p class=\"") + (effect.starts_with("-") ? "loss" : "gain") +
            "\">" + escape(effect) + "</p>";
    html += "</div></button>";
    if (card.cost) html += costFooter(card, h + 8);
    return html + "</div>";
}

// Both scales share the browser's fixed corners and repeating edge art in RCSS.
std::string paintedPanel(bool wide)
{
    std::string html = wide ? "<div class=\"painted-panel wide-rim\" aria-hidden=\"true\">" :
        "<div class=\"painted-panel\" aria-hidden=\"true\">";
    for (const auto* piece : {"tl", "tr", "bl", "br"})
        html += "<div class=\"rim-ink rim-" + std::string(piece) + "\"></div>";
    for (const auto* edge : {"top", "bottom", "left", "right"})
        html += "<div class=\"rim-" + std::string(edge) + "\"><div class=\"rim-ink rim-strip\"></div></div>";
    return html + "</div>";
}

// One level-up tablet (addTablet): socketed stat icon, the stat name in its
// colour, the change, and the effect after the point.
std::string View::levelTablet(std::size_t index, const LifeChoice& choice, bool chosen, bool other, bool disabled) const
{
    const auto statId = [&] {
        for (const auto& [key, value] : choice.command.payload)
            if (key == "statId" && value.kind() == core::json::Value::Kind::string) return value.as_string();
        return std::string{};
    }();
    const auto& preview = *choice.preview;
    const auto& change = preview.effects.front();
    std::string_view icon = statId == "cunning" ? (choice.label == "Ingenuity" ? "stock-knowledge" : "prestige") :
        statId == "wisdom" ? "faith" : statId == "effectiveness" ? "phase" :
        choice.label == "Prowess" ? "stock-arms" : "stock-instrument";
    std::string upper;
    for (const char c : choice.label) upper += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return "<button class=\"level-tablet stat-" + statId + (chosen ? " chosen" : "") + (other ? " other" : "") +
        "\" data-op=\"life-choice\" data-id=\"" + std::to_string(index) + "\" aria-pressed=\"" + (chosen ? "true" : "false") +
        "\" data-help=\"" + escape(choice.label + " · Now " + preview.summary + " · After " + preview.power) + "\"" + (disabled ? " disabled=\"disabled\"" : "") + ">" +
        "<div class=\"tablet-fill\"></div>" + paintedPanel() +
        "<div class=\"tablet-socket\"><div class=\"tablet-well\"></div>"
        "<div class=\"tablet-glow\"><div><div><div></div></div></div></div>"
        "<div class=\"tablet-ring\"></div><div class=\"tablet-icon\">" + cardIcon(icon) + "</div></div>" +
        "<div class=\"tablet-name\">" + escape(upper) + "</div>" +
        "<div class=\"tablet-change\"><span class=\"tablet-before\">" + escape(change.before) +
        "</span><span class=\"tablet-arrow\"><span class=\"arrow-shaft\"></span><span class=\"arrow-head\"></span></span><span class=\"tablet-after\">" + escape(change.after) +
        "</span></div><div class=\"tablet-effect\">" + escape(preview.power) + "</div></button>";
}

}
