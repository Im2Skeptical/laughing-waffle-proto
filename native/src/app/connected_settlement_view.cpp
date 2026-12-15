#include "connected_view.hpp"
#include "connected_development.hpp"

#include <RmlUi/Core/ElementText.h>

#include <algorithm>
#include <chrono>
#include <cmath>

namespace waffle::connected {
namespace {

using namespace markup;
using Values = std::map<std::string, std::string, std::less<>>;

constexpr std::array tabNames{"Overview", "Demographics"};
constexpr std::array holderNames{"Your holding", "Crown holding", "Unheld", "Creep"};
constexpr std::array classNames{"Villagers", "Strangers"};
constexpr std::array overviewLedgers{"overview-population", "overview-faith", "overview-provisions", "overview-stock", "overview-control"};
constexpr auto populationIcon =
    "<span class=\"card-icon\" style=\"decorator:image(face-population contain);\"></span>";

constexpr auto regionalOverviewLayout =
    "<div class=\"regional-overview\"><div id=\"overview-advance\"></div>"
    "<div id=\"settlement-practices\"></div><div id=\"settlement-construction\"></div></div>";

constexpr auto overviewLayout =
    "<div class=\"settlement-overview\">"
    "<div id=\"overview-advance\"></div>"
    "<section class=\"settlement-stock-panel settlement-scroll-lane settlement-group\">"
    "<div class=\"stock-head\"><h3>Regional Stock</h3><button id=\"stock-page\" class=\"button\""
    " data-op=\"settlement-stock-page\" data-help=\"Next page of stock\">1 / 1</button></div>"
    "<p id=\"overview-empty-stock\" class=\"quiet\">No hosted Stock</p><div id=\"overview-stock\"></div></section>"
    "<div class=\"settlement-boards\"><section class=\"settlement-practice-panel settlement-group\">"
    "<h3>Practices</h3><div id=\"settlement-practices\"></div></section>"
    "<section class=\"settlement-construction-panel settlement-group\">"
    "<div id=\"settlement-construction\"></div>"
    "<button class=\"button settlement-measure\" id=\"settlement-labour\" data-op=\"settlement-labour\""
    " data-help=\"Inspect Elder Order, Resistance and assigned labour.\">Elder Order &amp; labour</button></section></div>"
    "<section class=\"settlement-population-panel settlement-group\"><h3>People &amp; allegiance</h3>"
    "<div class=\"resident-total\"><span id=\"overview-population-icon\"></span>"
    "<div><strong id=\"overview-total\" class=\"resident-number\">0</strong><span>Residents</span></div><div id=\"resident-limit\"></div></div>"
    "<div id=\"overview-population\"></div><div id=\"overview-control\"></div><div id=\"overview-provisions\"></div>"
    "<p id=\"overview-empty-faith\" class=\"quiet\">No residents</p><div id=\"overview-faith\"></div>"
    "<div id=\"garrison-entry\"></div><div class=\"settlement-population-links\"><div id=\"overview-boards\"></div>"
    "<button class=\"button settlement-measure\" data-op=\"settlement-moon\""
    " data-help=\"Inspect this settlement’s phase outcomes for the current or latest Moon.\">Local Moon</button></div></section></div>";

std::string qty(double value)
{
    return number(value, value == std::floor(value) ? 0 : 1);
}

std::string nextNeed(const Region& region, const SettlementReading::Advance& advance)
{
    if (region.holder != Holder::player) return advance.next.empty() ? region.stage->summary() : "Take control to develop";
    for (const auto& need : advance.needs)
        if (need.missedUpkeep())
            return need.meal ? "Upkeep · Feed all residents" : "Upkeep · " + need.label + " " +
                qty(need.supplied) + " / " + qty(need.upkeep);
    if (advance.next.empty()) return "Maintain supplies for births";
    if (region.population < advance.threshold) return "Reach " + qty(advance.threshold) + " residents";
    for (const auto& need : advance.needs)
        if (!need.met()) return need.meal ? "Feed all residents" : "Supply " + qty(need.goal) + " " + need.label;
    return "Maintain supplies until Growth";
}

std::string provingMarks(const SettlementReading::Advance& advance)
{
    if (!advance.moons) return {};
    std::string marks = "<div class=\"stage-progress\" aria-hidden=\"true\">";
    for (unsigned i = 0; i < advance.moons; ++i)
        marks += i < advance.streak ? "<span class=\"proved\"></span>" : "<span></span>";
    return marks + "</div>";
}

std::string developmentControl(const Region& region, const SettlementReading::Advance& advance, bool wide)
{
    const auto& stage = *region.stage;
    auto need = nextNeed(region, advance);
    if (advance.streak && region.holder == Holder::player && region.population >= advance.threshold &&
        std::ranges::all_of(advance.needs, &SettlementReading::Advance::Need::met)) {
        need = advance.needs.size() > 2 ? "All supplies met · Maintain until Growth" : "Full meals";
        if (advance.needs.size() == 2) {
            const auto& supply = advance.needs.back();
            need += " · " + supply.label + " " + qty(supply.supplied) + " / " + qty(supply.goal);
        }
    }
    if (wide) {
        const auto title = stage.destination();
        const auto prize = advance.next.empty() ? qty(stage.slots) + " slots · " + stage.tier + " offers · Capacity " +
            qty(stage.cap) : advance.benefits;
        return "<button class=\"button town-front\" data-op=\"settlement-advance\" data-id=\"\" data-help=\"" +
            escape("Development · " + title + ". " + prize) + "\">" + landscape(region) +
            "<div class=\"town-goal\"><div class=\"town-heading\">" +
            skyline(stage.rank + (advance.next.empty() ? 0 : 1)) + "<strong>" + escape(title) +
            "</strong><span>›</span></div>" + provingMarks(advance) +
            "<div class=\"town-need\">" + escape(need) + "</div><div class=\"town-prize\">" +
            escape(prize) + "</div></div></button>";
    }
    return "<button class=\"button stage-advance-button\" data-op=\"settlement-advance\" data-id=\"\" data-help=\"" +
        escape("Development · " + need + ". " + advance.benefits) + "\">" + skyline(stage.rank) +
        "<strong>" + escape(stage.destination()) + "</strong><span class=\"next-need\">" +
        escape(need) + "   ›</span></button>";
}

std::string supplier(const SettlementReading::Advance::Need& need, std::size_t row,
    std::span<const std::size_t> pages)
{
    if (need.sources.empty()) return need.supplied ? "Source not recorded" : "No supplier";
    const auto count = need.sources.size();
    const auto page = row < pages.size() ? pages[row] % count : 0;
    auto name = escape(need.sources[page]);
    if (need.possible) name = "Possible · " + name;
    if (count == 1) return name;
    return "<button class=\"next-source\" data-op=\"settlement-supplier\" data-id=\"" +
        std::to_string(row) + "\" data-help=\"Next supplier for " + escape(need.label) + "\">" +
        name + "  " + std::to_string(page + 1) + "/" + std::to_string(count) + " ›</button>";
}

std::string advancement(const Region& region, const SettlementReading::Advance& advance, bool wide,
    std::optional<unsigned> preview, std::span<const std::size_t> pages)
{
    const auto& stage = *region.stage;
    const auto steps = developmentSteps();
    const auto rank = preview.value_or(stage.rank);
    const auto& shown = steps[rank];
    const auto caption = rank == stage.rank ? region.name + " · " + stage.name : shown.name + " preview · Now " + stage.name;
    auto html = "<div class=\"growth-ledger\"><div class=\"growth-region\">" + landscape(region, rank) +
        "<div class=\"growth-name\">" + escape(caption) + "</div><div class=\"stage-track\">";
    for (const auto& step : steps) {
        const auto tone = step.rank == stage.rank ? "reached" : step.rank < stage.rank ? "passed" :
            step.rank == stage.rank + 1 ? "target" : "future";
        const bool selected = step.rank == rank;
        html += std::string("<button class=\"step ") + tone + (selected ? " viewing" : "") +
            "\" data-op=\"settlement-tier\" data-id=\"" + std::to_string(step.rank) +
            "\" aria-pressed=\"" + (selected ? "true" : "false") + "\">" + skyline(step.rank) +
            "<span>" + escape(step.name) + "</span><span>" + qty(step.slots) + " slots</span></button>";
    }
    html += "</div></div><div class=\"growth-proof\">";
    // Only the immediate goal has measured progress. Later steps describe
    // the rules without carrying today's supplies or streak into the future.
    if (rank < stage.rank || rank > stage.rank + 1) {
        html += tierGuide(shown);
        return html + "<p class=\"growth-instruction\">" + escape(stage.destination()) + "</p></div></div>";
    }
    if (advance.next.empty()) {
        html += "<h3>" + escape(stage.name) + " upkeep</h3><p class=\"growth-prize\">" +
            qty(stage.slots) + " Practice slots · " + escape(stage.tier) + " offers · Capacity " +
            qty(stage.cap) + "</p>";
    } else {
        html += "<h3>" + escape(stage.name + " to " + advance.next) + "</h3><p class=\"growth-prize\">" +
            escape(advance.benefits) + "</p><p class=\"growth-check\">" +
            qty(region.population) + " / " + qty(advance.threshold) + " residents   ·   " +
            qty(advance.streak) + " / " + qty(advance.moons) + " moons</p>" + provingMarks(advance);
    }
    // On the settlement board the painted landscape and the stage road
    // fill the left page. The narrow Atlas reader stacks the supplies.
    if (!wide) html += "</div></div>";
    html += "<div class=\"growth-supplies\">";
    if (wide && !advance.needs.empty()) {
        const auto& destination = advance.next.empty() ? stage.name : advance.next;
        html += "<div class=\"stage-need stage-key\"><strong>" + escape(destination) +
            " needs</strong><span>Last check</span><span>Supplier</span></div>";
    }
    for (std::size_t row = 0; row < advance.needs.size(); ++row) {
        const auto& need = advance.needs[row];
        // Below the population threshold, the last check can be upkeep
        // alone. Show that check separately from the larger promotion goal.
        const auto label = need.meal ? "Full meals" : qty(need.goal) + " " + need.label;
        const auto amount = qty(need.supplied) + " / " + qty(need.required);
        const auto result = !need.required ? std::string("Not tested") : need.meal ?
            (need.met() ? "Fed" : "Short") : need.required < need.goal ?
            "Upkeep " + amount : (need.met() ? "Met " : "Short ") + amount;
        const auto tone = need.shortfall() ? " stage-short" : !need.met() ? " stage-pending" : "";
        html += "<div class=\"stage-need" + std::string(tone) + "\"><strong>" + escape(label) +
            "</strong><span>" + escape(result) + "</span><span>" + supplier(need, row, pages) + "</span></div>";
    }
    const bool missedUpkeep = std::ranges::any_of(advance.needs, &SettlementReading::Advance::Need::missedUpkeep);
    html += "</div><p class=\"growth-instruction\">";
    if (missedUpkeep && region.holder == Holder::player) {
        html += "Births pause until all upkeep is supplied.";
    } else {
        html += "<strong>" + escape(nextNeed(region, advance)) + ".</strong>";
        if (!advance.next.empty() && region.holder == Holder::player)
            html += " A missed requirement at Growth resets the streak.";
    }
    html += "</p>";
    return wide ? html + "</div></div>" : html;
}

std::string meter(double ratio, const char* treatment = "")
{
    return "<div class=\"settlement-meter " + std::string(treatment) +
        "\"><div style=\"width:" + number(std::clamp(ratio, 0., 1.) * 100) + "%;\"></div></div>";
}

std::string regionalStatus(const Region& region, std::string population, std::string food)
{
    const auto housing = qty(region.population) + " / " + qty(region.stage ? region.stage->cap : region.housing);
    const auto force = qty(region.holdingForce) + " / " + qty(region.requiredForce);
    const auto staffed = region.holder == Holder::player || region.holder == Holder::crown;
    const auto warning = staffed && (region.loyalSharePercent <= 0 || region.holdingForce < region.requiredForce);
    return "<div class=\"regional-status\"><div class=\"regional-control\" data-help=\"" +
        escape(qty(region.loyalSharePercent) + "% loyal residents · " + force + " Force (have / needed)") +
        "\"><div class=\"regional-status-values\"><span>" + qty(region.loyalSharePercent) + "% loyal</span><span>" +
        force + " Force</span></div>" + meter(region.loyalSharePercent / 100, warning ? "ledger-warning" : "") +
        "</div><div class=\"regional-resources\"><div class=\"regional-status-cell\" data-help=\"" + std::string(region.stage ? "Population / Stage cap" : "Population / Housing capacity") + "\">" +
        std::move(population) + "<span>" + housing + "</span></div><div class=\"regional-status-cell\" data-help=\"" +
        escape("Hosted Food · " + qty(region.mealDemand) + " needed at meals · " + qty(region.currency) + " Currency") + "\">" +
        std::move(food) + "<span>" + qty(region.food) + "</span></div></div></div>";
}

std::string rows(const std::vector<Reading>& readings, Values& values, std::string_view prefix)
{
    std::string html;
    for (const auto& reading : readings) {
        const auto key = std::string(prefix) + reading.key;
        values[key] = reading.value + "\n" + reading.detail;
        html += "<div class=\"ledger-row";
        if (reading.warning) html += " ledger-warning";
        html += "\" data-reading=\"" + escape(key) + "\"><div class=\"ledger-line\"><span>" +
            escape(reading.label) + "</span><span class=\"ledger-value\">" + escape(reading.value) +
            "</span></div>";
        if (reading.fill) html += meter(*reading.fill);
        if (!reading.detail.empty()) html += "<p class=\"quiet ledger-detail\">" + escape(reading.detail) + "</p>";
        html += "</div>";
    }
    return html;
}

std::string group(std::string_view title, std::string body)
{
    return "<div class=\"settlement-group\"><h3>" + std::string(title) + "</h3>" + body + "</div>";
}

std::string ageBar(const AgeBreakdown& ages, double maximum)
{
    constexpr std::array styles{"younger", "adult", "elder"};
    std::string html = "<div class=\"settlement-meter\">";
    if (maximum > 0) {
        for (std::size_t i = 0; i < ages.counts.size(); ++i)
            if (ages.counts[i] > 0)
                html += "<div class=\"" + std::string(styles[i]) + "\" style=\"width:" +
                    number(100 * ages.counts[i] / maximum, 2) + "%;\"></div>";
    }
    return html + "</div>";
}

std::string cohortCounts(const AgeBreakdown& ages)
{
    return qty(ages.counts[0]) + " children · " + qty(ages.counts[1]) + " adults · " +
        qty(ages.counts[2]) + " Elders";
}

std::string censusMeasure(std::string_view title, std::string body, std::string_view help, std::string_view term = {})
{
    return "<button class=\"button census-measure\" data-op=\"settlement-measure\" data-id=\"" + escape(title) +
        "\" data-help=\"" + escape(help) + "\" data-term=\"" + escape(term) + "\" aria-label=\"" +
        escape(title) + "\">" + std::move(body) + "</button>";
}

std::string censusPanel(const Region& region, const Demographics& reading, const auto& cardIcon)
{
    constexpr std::array ageNames{"Children", "Adults", "Elders"};
    constexpr std::array ageTerms{"Population", "Workers", "Elder Order"};
    constexpr std::array ageCopy{
        "Children need meals and housing. Warriors start providing Force as adults.",
        "Adults can provide labour. Loyal adult Warriors also provide baseline Force.",
        "Elders can provide labour and contribute Prestige and Resistance to the Elder Order."
    };
    constexpr std::array roleNames{"Ordinary", "Warriors", "Scholars"};
    constexpr std::array roleIcons{"population", "warrior", "research"};
    constexpr std::array roleCopy{
        "Villager or Stranger residency and faction allegiance are independent of specialist class.",
        "Loyal adult and Elder Warriors provide the holder’s baseline Force while working.",
        "Adult and Elder Scholars can fill specialist Practice sockets."
    };
    std::array<AgeBreakdown, 3> roleTotals{};
    for (const auto& row : reading.factions)
        for (std::size_t i = 0; i < row.specialty.size(); ++i)
            for (std::size_t j = 0; j < row.specialty[i].counts.size(); ++j)
                roleTotals[i].counts[j] += row.specialty[i].counts[j];

    const bool neutral = region.holder == Holder::neutral;
    const auto residents = qty(region.population) + " residents";
    const auto residency = qty(reading.residency[0]) + " Villagers · " + qty(reading.residency[1]) + " Strangers";
    const auto pressure = region.population - region.housing;
    const auto housing = qty(region.population) + " / " + qty(region.stage ? region.stage->cap : region.housing);
    const auto housingDetail = pressure > 0 ? qty(pressure) + " above capacity" : qty(-pressure) + " places free";
    const auto meal = reading.meal ? qty(reading.meal->consumed) + " / " + qty(reading.meal->demand) : "—";
    const auto mealDetail = reading.meal ? "Edible Stock supplied at s " + std::to_string(reading.meal->second) :
        neutral ? "No active meal demand" : "First meal has yet to resolve";
    std::string population = "<h3>Population</h3>" + landscape(region) +
        std::string("<div class=\"census-residents\">") +
        censusMeasure("Residents and growth", std::string(populationIcon) +
            "<div class=\"census-resident-stat\"><strong class=\"census-number\">" + qty(region.population) +
            "</strong><span>Residents</span></div>" + (region.stage ? "" : "<p>" + escape(residency) + "</p>"),
            neutral ? "This town’s population stays stable until a faction takes control." : "View local growth and Faith.",
            "Population") +
        "</div><div class=\"census-age-key\">";
    for (std::size_t i = 0; i < reading.ages.counts.size(); ++i) {
        const auto title = qty(reading.ages.counts[i]) + " " + ageNames[i];
        population += censusMeasure(title, "<span class=\"census-person\"><span></span><span></span></span>"
            "<div><strong>" + qty(reading.ages.counts[i]) + "</strong><span>" + ageNames[i] + "</span></div>",
            region.stage && i == 0 ? "Children need meals. Warriors start providing Force as adults." : ageCopy[i],
            ageTerms[i]);
    }
    const auto readingLine = [&](std::string_view icon, std::string_view label, const std::string& value,
                                 const std::string& detail) {
        return "<div class=\"census-value-line\">" + cardIcon(icon) + "<strong>" + std::string(label) +
            "</strong><strong class=\"census-value\">" + value + "</strong></div><p>" + detail + "</p>";
    };
    const auto housingFill = region.housing > 0 ? region.population / region.housing : (pressure > 0 ? 1. : 0.);
    population += "</div><div class=\"census-age-meter\">" + ageBar(reading.ages, reading.ages.total()) +
        "</div><div class=\"census-provision census-housing\">" +
        (region.stage ?
            censusMeasure("Stage capacity", readingLine("population", "Stage cap", qty(region.population) + " / " +
                qty(region.stage->cap), escape(region.stage->name)), "Population cap set by the regional stage.",
                "Population") + meter(region.population / std::max(1.0, double(region.stage->cap))) :
            censusMeasure("Housing capacity", readingLine("housing", "Housing", housing, housingDetail),
                residents + " · " + housingDetail +
                    ". Housing pressure affects happiness and migration.", "Housing") +
            meter(housingFill, pressure > 0 ? "ledger-warning" : "")) +
        "</div><div class=\"census-provision census-meals\">" +
        censusMeasure("Last resolved meal", readingLine("stock-edible", "Meals", meal, mealDetail),
            mealDetail + ". Meals draw from local, allied and market supply.", "Stock") +
        meter(reading.meal ? reading.meal->ratio : 0, reading.meal && reading.meal->ratio < 1 ? "ledger-warning" : "") +
        "</div>";

    const auto hasRole = std::ranges::any_of(roleTotals, [](const auto& role) { return role.total() > 0; });
    std::string grid = "<h3>Allegiance &amp; class</h3>";
    if (!hasRole) grid += "<p class=\"quiet\">No residents</p>";
    else grid += "<div class=\"census-grid census-head\"><span>Allegiance</span>";
    std::string absent;
    for (std::size_t i = 0; i < roleTotals.size(); ++i) {
        if (!roleTotals[i].total()) {
            if (!absent.empty()) absent += " · ";
            absent += roleNames[i];
            continue;
        }
        const auto total = qty(roleTotals[i].total());
        grid += censusMeasure(roleNames[i], cardIcon(roleIcons[i]) + "<strong>" + roleNames[i] +
            "</strong><p>" + total + "</p>", cohortCounts(roleTotals[i]) + ". " +
                (region.stage && i == 0 ? "Ordinary residents have no specialist class." : roleCopy[i]), roleNames[i]);
    }
    if (hasRole) grid += "</div>";
    for (const auto& row : reading.factions) {
        AgeBreakdown ages;
        for (const auto& role : row.specialty)
            for (std::size_t i = 0; i < ages.counts.size(); ++i) ages.counts[i] += role.counts[i];
        if (!ages.total()) continue;
        grid += "<div class=\"census-grid census-faction " + row.colour + "\">" +
            censusMeasure(row.name + " allegiance", cardIcon(row.icon) + "<strong>" + escape(row.name) +
                "</strong><p>" + qty(ages.total()) + "</p>", cohortCounts(ages) +
                ". Allegiance records whom residents support.", "Allegiance");
        for (std::size_t i = 0; i < row.specialty.size(); ++i) {
            if (!roleTotals[i].total()) continue;
            const auto& role = row.specialty[i];
            grid += censusMeasure(row.name + " · " + roleNames[i], std::string(role.total() ? "<strong>" : "<strong class=\"zero-count\">") + qty(role.total()) + "</strong>" +
                ageBar(role, roleTotals[i].total()), cohortCounts(role) +
                ". The bar shows this allegiance’s share of the class, split by age.", "Allegiance");
        }
        grid += "</div>";
    }
    if (hasRole && !absent.empty()) grid += "<p class=\"absent-classes\">No members · " + escape(absent) + "</p>";
    const auto lastMoon = reading.lastMoon.empty() ? "No complete local Moon yet" :
        region.stage ? "Births, aging and deaths" : "Births, aging, deaths and migration";
    grid += "<button class=\"button settlement-measure\" data-op=\"settlement-census-moon\" data-help=\"" +
        std::string(lastMoon) + "\">Last Moon · " + lastMoon + "</button>";
    return "<div class=\"census-panel\"><section class=\"settlement-group census-population settlement-scroll-lane\">" + population +
        "</section><section class=\"settlement-group census-allegiance settlement-scroll-lane\">" + grid + "</section></div>";
}

std::string ruinLanding(const Snapshot& snapshot, const Region& site, Values& values)
{
    const auto i = static_cast<std::size_t>(&site - snapshot.regions.data());
    const auto& monster = snapshot.crests.regions[i].monster;
    if (!monster)
        return "<div class=\"territory-landing\">" + group("Unrestored ruin",
            "<p class=\"quiet\">The settlement lies idle until it is restored.</p>") + "</div>";

    std::vector<Reading> threat;
    if (monster->target) {
        const auto& target = snapshot.regions[*monster->target];
        const auto detail = monster->defense ? qty(*monster->defense) + " Defense · " +
            (monster->willBeRepelled ? "Would repel the attack" : "Would be overrun") : "";
        threat.push_back({"target", "Next attack target", target.name, detail});
    } else threat.push_back({"target", "Next attack target", "None", ""});
    if (monster->repelGain)
        threat.push_back({"repel", "Last attack", "Repelled",
            "+" + qty(*monster->repelGain) + " Strength at s " + qty(monster->repelSecond)});
    const auto title = "Monster-held ruin · Strength " + qty(monster->strength);
    return "<div class=\"territory-landing monster-landing\">" + group(title, rows(threat, values, "monster-")) + "</div>";
}

std::string storefrontLanding(const StorefrontReading& market, const Region& region, Values& values)
{
    const auto identity = market.identity == region.settlement ? "" : escape(market.identity) + " · ";
    std::string readout = "<p class=\"quiet\">" + identity + qty(region.population) +
        " residents · " + qty(market.defense) + " Defense</p>";
    readout += rows(market.offers, values, "storefront-");
    readout += "<p class=\"quiet\">Adjacent road-connected towns buy supplies through meals and recipes using local Currency.</p>";
    return "<div class=\"territory-landing market-landing settlement-scroll-lane\">" + group("Neutral storefront", std::move(readout)) + "</div>";
}

std::string stockSources(const Reading& stock)
{
    const bool market = stock.key == "market-stock";
    const auto accounting = market ? "Meals and recipes can buy these goods with local Currency." :
        "Producers store these goods. At meals, each allied settlement uses its own stock first.";
    const auto title = market ? " for sale" : " in stock";
    return "<div id=\"stock-drilldown\" class=\"territory-landing\"><h3>" +
        escape(stock.value + title) + "</h3><p class=\"stock-source-list\">" +
        escape(stock.sources.empty() ? stock.detail : stock.sources) + "</p><p class=\"quiet\">" + accounting + "</p>" +
        button("help-term", "Stock & Trait", "Stock & Trait", "term") + "</div>";
}

std::string garrisonPicker(const GarrisonReading& garrison)
{
    auto html = "<div id=\"garrison-picker\" class=\"settlement-group territory-landing\"><h3>Garrison support</h3>"
        "<p>Assigned to " + escape(garrison.supported) + " · " + qty(garrison.defense) +
        " local Defense · " + qty(garrison.force) + " holding Force</p>";
    html += "<p class=\"quiet\">Choose where your garrison serves. Eligible allies are marked on the atlas.</p>";
    if (garrison.warriors <= 0) html += "<p class=\"quiet\">No loyal Warriors are available to send.</p>";
    html += "<div class=\"garrison-targets\">";
    for (const auto& choice : garrison.choices) {
        const auto detail = !choice.reason.empty() ? choice.reason : qty(choice.defense) + " current Defense";
        const auto label = choice.name + (choice.current ? " · Assigned" : "");
        html += "<div class=\"garrison-choice\">" + button("settlement-garrison-target", choice.id, label,
            choice.current ? "garrison-target on" : "garrison-target", detail, choice.current || !choice.reason.empty()) +
            "<p class=\"quiet\">" + escape(detail) + "</p></div>";
    }
    return html + "</div></div>";
}

bool canManageGarrison(const Session& session, const Snapshot* snapshot)
{
    return snapshot && !snapshot->terminal && !session.previewing() && !session.busy();
}

bool setText(Rml::ElementText& node, const std::string& text)
{
    if (text == node.GetText()) return false;
    node.SetText(text);
    return true;
}

void visibility(Rml::Element& node, bool visible)
{
    if (node.IsClassSet("reading-hidden") == !visible) return;
    node.SetClass("reading-hidden", !visible);
}

std::string moonReport(const MoonReading* moon, Values& values)
{
    if (!moon) return "<p class=\"empty-reading\">No Moon has resolved here yet.</p>";
    std::string html = "<div class=\"moon-heading\"><h3>Moon " + qty(moon->index + 1) +
        "</h3><span class=\"quiet\">" + (moon->current ? "In progress" : "Last completed") +
        " · began at s " + std::to_string(moon->started) + "</span></div>";
    if (moon->phases.empty()) return html + "<p class=\"empty-reading\">No local results for this Moon.</p>";
    return html + "<div class=\"moon-report\">" + rows(moon->phases, values, "moon-") + "</div>";
}

std::string practiceDetails(const PracticeReading* practice, Values& values)
{
    if (!practice) return "";
    const auto& p = *practice;
    const auto staffing = qty(p.workers) + " / " + qty(p.capacity) + " workers";
    std::vector<Reading> mechanics{
        {"staff", "Staffing", staffing, (p.scholar ? "1 Scholar assigned" : "No Scholar assigned") +
            std::string(" · effective staffing ") + qty(p.effective)}
    };
    if (p.chargeMode)
        mechanics.push_back({"charge", "Charge", qty(p.charge) + " / " + qty(p.threshold),
            "+" + qty(p.chargeGain) + " per trigger · " + p.discharge,
            false, p.threshold > 0 ? p.charge / p.threshold : 0});
    mechanics.push_back(p.status);
    if (p.stock)
        mechanics.push_back({"stock", "Hosted Stock", qty(*p.stock) + " / " + qty(p.stockCapacity.value_or(0)),
            p.outputTraits + " · ×" + qty(p.outputMultiplier) + " output"});
    const auto stockDetail = p.inputs.empty() ? "<p class=\"quiet\">No recurring Stock costs</p>" :
        rows(p.inputs, values, "practice-") + rows(p.providers, values, "practice-");
    const auto activity = p.activity.empty() ? "<p class=\"quiet\">No recent activation recorded.</p>" :
        rows(p.activity, values, "practice-");
    std::string help = "<div class=\"settlement-help\">";
    if (p.chargeMode) help += button("help-term", "Charge & Discharge", "Charge & Discharge", "term");
    help += button("help-term", "Stock & Trait", "Stock & Trait", "term") + "</div>";
    return help + group("Operation", rows(mechanics, values, "practice-")) +
        group("Stock inputs &amp; providers", stockDetail) + group("Activity", activity);
}

void replace(Rml::Context& context, Rml::Element& root, std::string& oldMarkup, std::string next,
    bool restoreFocus)
{
    if (next == oldMarkup) return;
    auto* focus = context.GetFocusElement();
    auto* ancestor = focus;
    while (ancestor && ancestor != &root) ancestor = ancestor->GetParentNode();
    const bool keyboard = ancestor && focus->IsPseudoClassSet("focus-visible") && restoreFocus;
    const auto op = keyboard ? focus->GetAttribute<Rml::String>("data-op", "") : "";
    const auto id = keyboard ? focus->GetAttribute<Rml::String>("data-id", "") : "";
    root.SetInnerRML(oldMarkup = std::move(next));
    if (op.empty()) return;
    Rml::ElementList controls;
    root.QuerySelectorAll(controls, "button");
    Rml::Element* candidate = nullptr;
    for (auto* control : controls) {
        if (control->HasAttribute("disabled")) continue;
        const auto operation = control->GetAttribute<Rml::String>("data-op", "");
        if (operation == op && control->GetAttribute<Rml::String>("data-id", "") == id) {
            candidate = control;
            break;
        }
        if (!candidate) candidate = control;
    }
    if (candidate) candidate->Focus(true);
}

}

void View::syncOverview(const Region& region, const SettlementOverview& reading, bool comparable)
{
    const auto update = [&](std::size_t ledger, std::span<const Reading> readings) {
        auto& parent = element(overviewLedgers[ledger]);
        auto& cache = overviewRows_[ledger];
        auto* cursor = parent.GetChild(0);
        for (std::size_t i = 0; i < readings.size(); ++i) {
            const auto& value = readings[i];
            const auto [entry, created] = cache.try_emplace(value.key);
            auto& row = entry->second;
            if (created) {
                auto node = document_->CreateElement("div");
                node->SetClass("ledger-row", true);
                node->SetAttribute("data-reading", value.key);
                const bool age = ledger == 0;
                const bool hasMeter = age || value.fill || value.key == "food" || value.key == "holding";
                const std::string meterMarkup = age ? "<div class=\"settlement-meter reading-hidden\">"
                    "<div class=\"younger\"></div><div class=\"adult\"></div><div class=\"elder\"></div></div>" :
                    hasMeter ? "<div class=\"settlement-meter reading-hidden\"><div></div></div>" : "";
                const auto line = ledger == 3 ?
                    "<button class=\"ledger-line stock-disclosure\" data-op=\"settlement-stock\" data-id=\"" +
                        escape(value.key) + "\" data-help=\"" + escape(value.label + " · Inspect sources") +
                        "\" aria-label=\"" + escape(value.label) + "\">" :
                    "<button class=\"ledger-line overview-disclosure\" data-op=\"settlement-measure\">";
                // The whole Stock entry, including the source split, opens its ledger.
                std::string extra;
                if (ledger == 3) {
                    extra = "<p class=\"quiet ledger-detail reading-hidden\">0</p><span class=\"stock-emblem\">";
                    // Each stock row is keyed by its sorted trait combination.
                    // Keep every icon when a large inventory needs two columns.
                    auto traits = std::string_view(value.label);
                    while (!traits.empty()) {
                        const auto split = traits.find(" / ");
                        const auto icon = value.key == "market-stock" ? faceSprite("trade") :
                            faceSprite("trait:" + std::string(traits.substr(0, split)));
                        extra += "<span style=\"decorator:image(" + icon + " contain);\"></span>";
                        if (split == std::string::npos) break;
                        traits.remove_prefix(split + 3);
                    }
                    extra += "</span>";
                }
                node->SetInnerRML(line + "<span>0</span><span class=\"ledger-value\">0</span>" +
                    meterMarkup + extra + "</button>");
                row.node = parent.InsertBefore(std::move(node), cursor);
                auto* label = row.node->GetChild(0);
                row.text[0] = static_cast<Rml::ElementText*>(label->GetChild(0)->GetChild(0));
                row.text[1] = static_cast<Rml::ElementText*>(label->GetChild(1)->GetChild(0));
                row.meter = hasMeter ? label->GetChild(2) : nullptr;
                if (ledger == 3) row.text[2] = static_cast<Rml::ElementText*>(label->GetChild(hasMeter ? 3 : 2)->GetChild(0));
                else label->SetAttribute("data-id", ledger == 1 ? value.label + " · Faith & mood" : value.label);
            } else if (row.node != cursor) {
                parent.InsertBefore(parent.RemoveChild(row.node), cursor);
            }
            cursor = row.node->GetNextSibling();
            auto label = value.label;
            auto amount = value.value;
            if (region.stage) {
                if (ledger == 0) {
                    const auto& people = reading.census[i];
                    label = "Young " + qty(people.children);
                    amount = "Adults " + qty(people.adults) + " · Elders " + qty(people.elders);
                } else if (ledger == 1) label = "Mood & faith";
                else if (ledger == 2) label = value.key == "food" ? "Local food" : "Local Currency";
                else if (ledger == 4 && value.key == "holding" && value.fill && !value.warning) {
                    label = "Loyalty";
                    amount = qty(region.loyalSharePercent) + "%";
                }
            }
            bool changed = setText(*row.text[0], label);
            changed |= setText(*row.text[1], ledger == 3 ? amount + " ›" : amount);
            auto detail = value.detail;
            auto* meter = row.meter;
            std::array<int, 3> widths{};
            if (value.fill) widths[0] = static_cast<int>(std::round(std::clamp(*value.fill, 0., 1.) * 100));
            if (ledger == 0) {
                const auto& people = reading.census[i];
                const auto total = people.children + people.adults + people.elders;
                if (total > 0) {
                    detail += " · " + qty(people.scholars) + " Scholars · " + qty(people.warriors) + " Warriors";
                    for (const auto& [age, count] : people.elderAges)
                        detail += " · " + qty(count) + " aged " + qty(age);
                    widths[0] = static_cast<int>(std::round(100 * people.children / total));
                    widths[1] = static_cast<int>(std::round(100 * (people.children + people.adults) / total)) - widths[0];
                    widths[2] = 100 - widths[0] - widths[1];
                }
            }
            if (ledger == 3) {
                changed |= setText(*row.text[2], detail);
                visibility(*row.text[2]->GetParentNode(), !detail.empty());
            } else {
                auto& control = *row.node->GetChild(0);
                const auto help = detail.empty() ? value.value : value.value + " · " + detail;
                if (control.GetAttribute<Rml::String>("data-help", "") != help) {
                    control.SetAttribute("data-help", help);
                    changed = true;
                }
            }
            if (meter) visibility(*meter, value.fill.has_value() || (ledger == 0 && widths[0] + widths[1] + widths[2] > 0));
            if (meter && widths != row.widths) {
                const auto bars = static_cast<std::size_t>(meter->GetNumChildren());
                for (std::size_t j = 0; j < bars; ++j)
                    if (widths[j] != row.widths[j])
                        meter->GetChild(static_cast<int>(j))->SetProperty("width", std::to_string(widths[j]) + "%");
                row.widths = widths;
                changed = true;
            }
            if (row.warning != value.warning) {
                row.node->SetClass("ledger-warning", row.warning = value.warning);
                changed = true;
            }
            const bool highlight = comparable && !created && changed;
            if (row.highlighted != highlight) row.node->SetClass("reading-changed", row.highlighted = highlight);
        }
        while (cursor) {
            auto* next = cursor->GetNextSibling();
            cache.erase(cursor->GetAttribute<Rml::String>("data-reading", ""));
            parent.RemoveChild(cursor);
            cursor = next;
        }
    };
    std::array<Reading, 2> population;
    std::array<Reading, 2> faith;
    std::size_t faithCount = 0;
    const std::size_t censusCount = region.stage ? 1 : reading.census.size();
    for (std::size_t i = 0; i < censusCount; ++i) {
        const auto& people = reading.census[i];
        const auto total = people.children + people.adults + people.elders;
        const auto label = region.stage ? "Residents" : classNames[i];
        population[i] = {label, label, qty(total), total > 0 ?
            qty(people.children) + " children · " + qty(people.adults) + " adults · " + qty(people.elders) + " Elders" : ""};
        if (total <= 0) continue;
        auto cause = people.fullMeals > 0 ? qty(people.fullMeals) + " full meals in a row" :
            people.missedMeals > 0 ? qty(people.missedMeals) + " missed meals in a row" : "No current meal streak";
        if (reading.meal) {
            const auto ratio = i == 0 ? reading.meal->villagerRatio : reading.meal->strangerRatio;
            cause += " · " + number(ratio * 100) + "% fed last meal";
        }
        if (people.faithStreak > 0 && !people.faithTrend.empty())
            cause += " · " + people.faithTrend + " for " + qty(people.faithStreak) + " Faith checks";
        if (!reading.housingMoodCap.empty()) cause += " · Last housing cap " + reading.housingMoodCap;
        if (people.collapse) cause += " · Faith collapse active";
        faith[faithCount++] = {label, label, people.mood + " · " + people.faith, std::move(cause),
            people.collapse || people.mood == "Distressed"};
    }
    auto& limit = element("resident-limit");
    if (region.stage && limit.GetAttribute<int>("data-rank", -1) != static_cast<int>(region.stage->rank)) {
        limit.SetAttribute("data-rank", static_cast<int>(region.stage->rank));
        limit.SetInnerRML("<strong>" + qty(region.stage->cap) + "</strong><span>Capacity</span>");
    }
    auto& total = element("overview-total");
    setText(*static_cast<Rml::ElementText*>(total.GetChild(0)), qty(region.population));
    visibility(element("overview-empty-faith"), faithCount == 0);
    const auto economy = std::span<const Reading>(reading.economy);
    const std::size_t baseEconomy = region.stage ? 2 : 3;
    visibility(element("overview-empty-stock"), economy.size() == baseEconomy);
    update(0, std::span(population).first(censusCount));
    update(1, std::span(faith).first(faithCount));
    update(2, economy.first(baseEconomy));
    auto stock = economy.subspan(baseEconomy);
    auto& pane = element("overview-stock");
    pane.SetClass("many-goods", region.stage && stock.size() > 5);
    pane.SetClass("stock-grid", region.stage && stock.size() > 7);
    auto& page = element("stock-page");
    constexpr std::size_t pageSize = 12;
    const auto pages = region.stage ? (stock.size() + pageSize - 1) / pageSize : 1;
    if (stockPage_ >= pages) stockPage_ = 0;
    visibility(page, pages > 1);
    if (pages > 1) {
        const auto text = std::to_string(stockPage_ + 1) + " / " + std::to_string(pages) + " ›";
        setText(*static_cast<Rml::ElementText*>(page.GetChild(0)), text);
        stock = stock.subspan(stockPage_ * pageSize);
        stock = stock.first(std::min(stock.size(), pageSize));
    }
    update(3, stock);
    update(4, reading.control);
}

std::string View::practiceBoard(const Snapshot& snapshot, const Region& site) const
{
    const bool consecutive = session_.playbackRate() > 0 && snapshot.second > 0 &&
        settlementFaceSecond_ == snapshot.second - 1 && selectedRegion_ == site.id &&
        renderedSettlementTab_ == SettlementTab::overview;
    const bool showEffects = consecutive || !session_.previewing();
    std::string html = "<div id=\"board\">";
    for (std::size_t i = 0; i < site.cards.size(); ++i) {
        const auto& card = site.cards[i];
        const auto& face = settlementReading_.faces[i];
        const bool placed = !card.id.empty();
        if (!placed && !card.locked && site.stage) {
            html += "<button class=\"card piece-slot open-practice\" disabled=\"disabled\">"
                "<div class=\"open-inscription\"><strong>Slot " + std::to_string(i + 1) +
                " open</strong><span>Choose a Practice at a shop</span></div></button>";
            continue;
        }
        if (!placed && card.locked && site.stage && settlementReading_.advance) {
            if (const auto* step = practiceUnlock(i)) {
                html += "<button class=\"card piece-slot locked growth-slot\" data-op=\"settlement-advance\" data-id=\"" +
                    std::to_string(i) + "\" aria-label=\"" + escape(unlockHelp(*step)) + "\" data-help=\"" +
                    escape(unlockHelp(*step)) + "\">" + foundation(*step, true) + "</button>";
                continue;
            }
        }
        html += "<button class=\"card piece-slot";
        if (!placed) html += card.locked ? " empty disabled locked" : " empty disabled";
        const auto help = placed ? card.name + " · " + card.rule +
            (face.activation.empty() ? "" : " · " + face.activation) +
            (face.allegiance.empty() ? "" : face.allegiance == "crown" ? " · Crown allegiance" : " · Free realm allegiance") :
            card.locked ? "This slot is locked." : "No Practice is installed in this slot.";
        if (placed && face.piece) {
            const auto& piece = *face.piece;
            std::string counters;
            const auto add = [&](std::string_view label, double current, double capacity) {
                if (capacity <= 0) return;
                if (!counters.empty()) counters += "   ·   ";
                counters += std::string(label) + " " + qty(current) + " / " + qty(capacity);
            };
            add("Stock", piece.stock, piece.stockCapacity);
            add("Charge", piece.charge, piece.chargeThreshold);
            add("Workers", piece.workers, piece.workerCapacity);
            if (face.multipliers && *face.multipliers != std::pair{1., 1.}) {
                if (!counters.empty()) counters += "   ·   ";
                counters += "Output ×" + qty(face.multipliers->first) + "   ·   Capacity ×" + qty(face.multipliers->second);
            }
            if (!counters.empty()) html += "\" data-counters=\"" + escape(counters);
        }
        html += "\" data-op=\"settlement-practice\" data-id=\"" + std::to_string(i) + "\" aria-label=\"" +
            escape(placed ? card.name : card.locked ? "Locked slot" : "Empty slot") + "\" data-help=\"" + escape(help) +
            (placed ? "\" data-card=\"" + escape(card.id + "|" + card.quality) : std::string{}) +
            (placed ? "\"" : "\" disabled=\"disabled\"") + ">";
        if (placed && face.piece) {
            FaceOptions options;
            options.pulses = showEffects ? face.effects : 0;
            if (options.pulses) options.pulseSecond = snapshot.second;
            options.fittings = face.multipliers;
            html += pieceFace(*face.piece, options);
        } else {
            if (card.locked) html += "<div class=\"slot-lock\"><span></span></div>";
            html += "<div class=\"card-name\">" + escape(placed ? card.name : card.locked ? "Locked" : "Empty") + "</div>";
        }
        html += "</button>";
    }
    return html + "</div>";
}

std::string View::structureBoard(const StructureReading* board)
{
    if (!board || !board->capacity) return "<p class=\"empty-reading\">No construction board at this settlement.</p>";
    std::string html = "<div class=\"moon-heading\"><h3>Construction</h3><span class=\"quiet\">" +
        std::to_string(board->occupied) + " / " + std::to_string(board->capacity) + " occupied</span></div>";
    html += "<div class=\"construction-board\">";
    for (std::size_t cell = 0; cell < board->capacity;) {
        const auto it = std::ranges::find(board->buildings, cell, &Building::origin);
        if (it == board->buildings.end()) {
            html += "<div class=\"construction-empty\"><span class=\"plot-mark\"></span></div>";
            ++cell;
            continue;
        }
        const auto& b = *it;
        html += "<button class=\"button building piece-slot";
        if (b.warning) html += " building-warning";
        if (b.completedCycles) html += " building-underway";
        html += "\" style=\"flex-grow:" + std::to_string(b.width) + ";\" data-op=\"settlement-building\" data-id=\"" +
            std::to_string(cell) + "\" aria-label=\"" + escape(b.name) + "\" data-card=\"" +
            escape(b.id + "|" + b.tier + (b.face.inactive ? "|inactive" : "")) + "\" data-help=\"" +
            escape(b.name + " · " + b.rule + " · " + b.status) + "\">" + pieceFace(b.face) + "</button>";
        cell += std::max(std::size_t{1}, b.width);
    }
    return html + "</div>";
}

void View::refreshAtlasGrowth(const Snapshot* world)
{
    auto& flag = element("atlas-growth");
    const Region* home = nullptr;
    if (world && world->realm && !world->terminal) {
        // Follow a fixed holding while scrubbing. Chasing whichever site
        // happens to be nearest to its next stage would move the goal at
        // every Growth check.
        for (const auto& site : world->regions) {
            if (!site.stage || !site.detailed || site.ruin || site.holder != Holder::player) continue;
            if (!home || site.id == world->vassalRegion || site.id == world->capital) home = &site;
            if (site.id == world->capital) break;
        }
    }
    const auto wanted = home ? home->id : std::string{};
    if (flag.GetAttribute<Rml::String>("data-id", "") != wanted) {
        flag.SetAttribute("data-id", wanted);
        flag.SetClass("available", home != nullptr);
        markersDirty_ = true;
    }
    if (!home) return;
    const auto& stage = *home->stage;
    const auto steps = developmentSteps();
    const auto* goal = stage.rank + 1 < steps.size() ? &steps[stage.rank + 1] : nullptr;
    std::string text = "Fully developed";
    if (goal) {
        const auto progress = home->population < goal->threshold ?
            qty(home->population) + "/" + qty(goal->threshold) + " residents" :
            qty(stage.streak) + "/" + qty(goal->moons) + " moons";
        text = "To " + goal->name + " · " + progress;
    }
    std::string scene = landscape(*home);
    if (session_.previewing() && session_.previewReady()) {
        if (const auto* live = session_.liveSnapshot()) {
            auto original = std::ranges::find(live->regions, home->id, &Region::id);
            if (original != live->regions.end() && original->stage && original->stage->rank != stage.rank) {
                // Compare with the actual present, never the previous frame.
                // Scrubbing back must remove the preview without a false loss.
                const auto change = static_cast<int>(stage.slots) - static_cast<int>(original->stage->slots);
                const auto label = std::string(change > 0 ? "+" : "") + std::to_string(change) +
                    (std::abs(change) == 1 ? " Practice slot" : " Practice slots");
                scene = "<div class=\"atlas-delta\">" + scene + "<span>" + label + "</span></div>";
            }
        }
    }
    auto next = scene + "<div class=\"atlas-growth-text\"><strong>" +
        escape(home->name) + "</strong><div class=\"atlas-earned\">" +
        escape(stage.glyph) + " " + escape(stage.name) + " · " + qty(stage.slots) + " slots · " + escape(stage.tier) +
        "</div><div>" + escape(text) + "   ›</div></div>";
    if (atlasGrowthMarkup_ == next) return;
    flag.SetInnerRML(atlasGrowthMarkup_ = std::move(next));
    flag.SetAttribute("aria-label", "Development · " + home->name + " · " + stage.destination());
    flag.SetAttribute("data-help", goal ? stage.destination() + ". " + unlockHelp(*goal) : stage.summary());
}

void View::refreshPanel(const Snapshot* snapshot)
{
    const auto* site = selection_.selected(snapshot);
    const bool sameRegion = selectedRegion_ == selection_.region;
    if (!site && sameRegion && !settlementDirty_ && !settlementReadSecond_) return;
    const auto before = settlementReadSecond_;
    const bool sameReading = sameRegion && !settlementDirty_ && settlementReadGeneration_ == session_.generation();
    // A restore from either forecast can replace the displayed state at the same second.
    const bool readingChanged = !sameReading || settlementReadRevision_ != session_.viewRevision();
    auto& head = element("settlement-head");
    auto& body = element("settlement-scroll");
    if (!sameRegion) {
        stockPage_ = 0;
        building_.reset();
        closeSettlementReading();
        markersDirty_ = true;
    }
    const bool canManage = canManageGarrison(session_, snapshot);
    const auto* section = body.GetChild(0);
    const bool wasChoosing = section && section->GetId() == "garrison-picker";
    if (!canManage || !sameRegion || settlementTab_ != SettlementTab::overview) garrisonChoosing_ = false;
    if (document_->IsClassSet("settlement-selected") != (site != nullptr))
        markerSizesDirty_ = true;
    document_->SetClass("settlement-selected", site != nullptr);
    auto& panel = element("panel-content");
    const auto land = site && site->stage ? country(*site) : std::string{};
    if (panel.GetAttribute<Rml::String>("data-land", "") != land)
        panel.SetAttribute("data-land", land);
    if (site && snapshot && readingChanged) {
        const auto start = std::chrono::steady_clock::now();
        const auto request = !settlementScreen_ || settlementTab_ == SettlementTab::overview ?
            SettlementTab::board : settlementTab_;
        settlementReading_ = session_.settlement(*site, request, {});
        settlementModelMs_ = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        settlementReadSecond_ = snapshot->second;
        settlementReadGeneration_ = session_.generation();
        settlementReadRevision_ = session_.viewRevision();
    } else if (!site) {
        settlementReadSecond_.reset();
        settlementReading_ = {};
    }
    const bool actionStateChanged = busy_ != session_.busy() || previewing_ != session_.previewing();
    if (site && !readingChanged &&
        !(actionStateChanged && settlementReading_.overview && settlementReading_.overview->garrison))
        return;

    std::string header;
    std::string html;
    Values values;
    garrisonHighlights_.clear();
    const GarrisonReading* garrison = settlementReading_.overview && settlementReading_.overview->garrison ?
        &*settlementReading_.overview->garrison : nullptr;
    if (!garrison) garrisonChoosing_ = false;
    if (!site) {
        header = "<h2>Settlements</h2>";
        html = "<p class=\"empty-reading\">Select a region to view its settlement.</p>";
    } else {
        const auto holder = holderNames[static_cast<std::size_t>(site->holder)];
        const bool named = site->hasSite && !site->ruin && site->name != site->settlement;
        const auto& name = named && settlementScreen_ && !site->stage ? site->settlement : site->name;
        const auto& subtitle = settlementScreen_ ? site->name : site->settlement;
        const bool cycles = std::ranges::any_of(snapshot->regions, [&](const auto& candidate) {
            return candidate.id != site->id && candidate.detailed && candidate.holder == Holder::player;
        });
        const bool regionalBoard = !settlementScreen_ && settlementReading_.overview;
        header = regionalBoard ? "<div class=\"settlement-identity has-regional-status\">" :
            "<div class=\"settlement-identity\">";
        if (settlementScreen_)
            header += button("settlement-cycle", "previous", "‹", "settlement-step", "Previous home settlement [", !cycles);
        header += "<div class=\"settlement-identity-copy\"><h2 class=\"settlement-name\">" + escape(name) +
            "</h2><p class=\"settlement-location quiet\">" +
            escape(site->stage ? site->stage->name + " · " + holder : named ? subtitle + " · " + holder : holder) + "</p></div>";
        if (settlementScreen_)
            header += button("settlement-cycle", "next", "›", "settlement-step", "Next home settlement ]", !cycles);
        header += "</div>";
        if (regionalBoard) header += regionalStatus(*site, populationIcon, cardIcon("food"));
        if (garrisonChoosing_) {
            header += button("settlement-garrison-cancel", {}, "‹ Overview", "settlement-back");
        } else if (settlementScreen_ && site->detailed && !site->ruin) {
            header += "<div id=\"settlement-tabs\" class=\"settlement-tabs\" role=\"tablist\" aria-label=\"Settlement sections\">";
            for (std::size_t i = 0; i < tabNames.size(); ++i) {
                const auto index = std::to_string(i);
                header += "<button class=\"tab settlement-tab\" role=\"tab\" aria-controls=\"settlement-scroll\""
                    " id=\"settlement-tab-" + index + "\" data-op=\"settlement-tab\" data-id=\"" +
                    index + "\"><span>" + tabNames[i] + "</span></button>";
            }
            header += "</div>";
        }
        const auto& read = settlementReading_;
        if (site->ruin) html = ruinLanding(*snapshot, *site, values);
        else if (read.storefront) html = storefrontLanding(*read.storefront, *site, values);
        else if (!site->detailed) html = "<p class=\"empty-reading\">No active settlement here.</p>";
        else if (garrisonChoosing_) {
            html = garrisonPicker(*garrison);
            for (const auto& choice : garrison->choices)
                if (!choice.id.empty() && choice.reason.empty()) garrisonHighlights_.push_back(choice.region);
        } else if (read.demographics) {
            html = censusPanel(*site, *read.demographics, [this](std::string_view icon) { return cardIcon(icon); });
        } else if (read.overview) html = settlementScreen_ ? overviewLayout : regionalOverviewLayout;
    }
    document_->SetClass("settlement-garrison-picking", garrisonChoosing_);
    const auto scroll = body.GetScrollTop();
    const bool tabChanged = renderedSettlementTab_ != settlementTab_;
    const bool headerChanged = settlementHeader_ != header;
    const bool remount = panelMarkup_ != html;
    const bool showOverview = settlementReading_.overview && !garrisonChoosing_;
    const auto* focus = context_.GetFocusElement();
    const bool keyboard = focus && focus->IsPseudoClassSet("focus-visible");
    if (remount) {
        settlementPracticeMarkup_.clear();
        settlementConstructionMarkup_.clear();
        for (auto& ledger : overviewRows_) ledger.clear();
        garrisonEntry_.clear();
        overviewBoards_.clear();
        overviewAdvanceMarkup_.clear();
    }
    replace(context_, head, settlementHeader_, std::move(header), !dialog_);
    if (headerChanged || tabChanged) {
        auto* tabs = head.GetElementById("settlement-tabs");
        if (tabs) {
            for (int i = 0; i < tabs->GetNumChildren(); ++i) {
                auto& tab = *tabs->GetChild(i);
                const bool selected = static_cast<int>(settlementTab_) == i;
                tab.SetClass("on", selected);
                tab.SetAttribute("aria-selected", selected ? "true" : "false");
                if (selected) body.SetAttribute("aria-labelledby", tab.GetId());
            }
        } else body.RemoveAttribute("aria-labelledby");
    }
    replace(context_, body, panelMarkup_, std::move(html), !dialog_);
    const bool comparable = sameReading && before && settlementReadSecond_ != before;
    if (site && showOverview) {
        if (settlementReading_.advance)
            replace(context_, element("overview-advance"), overviewAdvanceMarkup_,
                developmentControl(*site, *settlementReading_.advance, settlementScreen_), !dialog_);
        if (settlementScreen_) {
            syncOverview(*site, *settlementReading_.overview, comparable);
            auto& icon = element("overview-population-icon");
            if (!icon.GetNumChildren()) icon.SetInnerRML(populationIcon);
            auto& entry = element("garrison-entry");
            const auto markup = !garrison ? "" : button("settlement-garrison", {},
                pendingAction_ == "garrison" && session_.busy() ?
                    "Assigning garrison…" : "Garrison support · " + garrison->supported,
                "garrison-entry", "Garrison support · " + garrison->supported + ". " +
                (canManage ? "Choose where this garrison serves." :
                session_.previewing() ? "Return to Live to assign support." : snapshot->terminal ? "This run has ended." :
                "A decision is being applied."), !canManage);
            replace(context_, entry, garrisonEntry_, markup, !dialog_);
            const auto& census = settlementReading_.overview->census;
            setText(*static_cast<Rml::ElementText*>(element("settlement-labour").GetChild(0)),
                "Labour · " + qty(census[0].elders + census[1].elders) + " Elders" +
                    (site->id == snapshot->vassalRegion ? " · Vassal here" : ""));
            const auto& roads = settlementReading_.roadSummary;
            replace(context_, element("overview-boards"), overviewBoards_,
                roads.empty() ? "" : button("help-pin", "Connected roads", "Roads", "settlement-measure", roads), !dialog_);
        }
        replace(context_, element("settlement-practices"), settlementPracticeMarkup_, practiceBoard(*snapshot, *site), !dialog_);
        replace(context_, element("settlement-construction"), settlementConstructionMarkup_,
            structureBoard(settlementReading_.structures ? &*settlementReading_.structures : nullptr), !dialog_);
        settlementFaceSecond_ = snapshot->second;
    }
    if (stageAdvanceOpen_ && site && settlementReading_.advance) {
        auto& reading = element("settlement-reading-scroll");
        replace(context_, reading, stageAdvanceMarkup_,
            advancement(*site, *settlementReading_.advance, settlementScreen_, stagePreview_, supplierPages_), !dialog_);
    }
    if (wasChoosing != garrisonChoosing_ && keyboard && !dialog_) {
        Rml::Element* next = nullptr;
        if (garrisonChoosing_) {
            const auto choice = std::ranges::find_if(garrison->choices, [](const auto& row) {
                return !row.current && row.reason.empty();
            });
            if (choice != garrison->choices.end())
                next = body.QuerySelector("[data-op=settlement-garrison-target][data-id='" + choice->id + "']");
        } else next = body.QuerySelector("[data-op=settlement-garrison]");
        if (next && !next->HasAttribute("disabled")) next->Focus(true);
    }
    if (!sameRegion || tabChanged || wasChoosing != garrisonChoosing_) body.SetScrollTop(0);
    else if (remount) body.SetScrollTop(scroll);
    if (comparable && !showOverview) {
        Rml::ElementList entries;
        body.QuerySelectorAll(entries, "[data-reading]");
        for (auto* row : entries) {
            const auto key = row->GetAttribute<Rml::String>("data-reading", "");
            const auto past = panelValues_.find(key);
            const auto next = values.find(key);
            const bool changed = past != panelValues_.end() && next != values.end() && past->second != next->second;
            row->SetClass("reading-changed", false);
            row->SetClass("reading-changed", changed);
        }
    }
    panelValues_ = std::move(values);
    renderedSettlementTab_ = settlementTab_;
    settlementDirty_ = false;
}

void View::placeSettlementReading(Rml::Element& reader, Rml::Element* opener) const
{
    const auto frame = bounds("layout-frame");
    const auto anchor = opener ? bounds(*opener) : frame;
    const auto width = frame.w * .42f;
    const auto height = frame.h * .65f;
    const auto right = anchor.x + anchor.w - frame.x + 6 * density_;
    const auto left = anchor.x - frame.x - width - 6 * density_;
    const auto x = right + width <= frame.w ? right : std::max(0.f, left);
    const auto y = std::clamp(anchor.y - frame.y, frame.h * .072f, frame.h * .765f - height);
    reader.SetProperty("left", number(x) + "px");
    reader.SetProperty("top", number(y) + "px");
}

void View::showSettlementReading(std::string title, std::string body, Rml::Element* opener)
{
    auto& reader = element("settlement-reading");
    settlementReadingOpener_ = opener ? opener->GetObserverPtr() : Rml::ObserverPtr<Rml::Element>{};
    settlementReadingOpen_ = true;
    reader.SetClass("reading-open", true);
    element("settlement-reading-title").SetInnerRML(escape(title));
    auto& scroll = element("settlement-reading-scroll");
    scroll.SetInnerRML(std::move(body));
    scroll.SetScrollTop(0);
    placeSettlementReading(reader, opener);
    element("settlement-reading-close").Focus(true);
}

void View::closeSettlementReading()
{
    stageAdvanceOpen_ = false;
    stagePreview_.reset();
    supplierPages_.clear();
    stageAdvanceMarkup_.clear();
    if (!settlementReadingOpen_) return;
    settlementReadingOpen_ = false;
    element("settlement-reading").SetClass("reading-open", false);
    element("settlement-reading").SetClass("stage-advance", false);
    element("settlement-reading").SetClass("stock-reading", false);
    document_->SetClass("reading-development", false);
    if (auto* opener = settlementReadingOpener_.get()) opener->Focus(true);
    settlementReadingOpener_.reset();
}

void View::openStageAdvance(Rml::Element& control)
{
    const auto* region = selection_.selected(session_.displayed());
    if (!region || !settlementReading_.advance) return;
    stageAdvanceOpen_ = true;
    stagePreview_.reset();
    supplierPages_.clear();
    if (control.IsClassSet("growth-slot"))
        if (const auto* step = practiceUnlock(control.GetAttribute<int>("data-id", 0))) stagePreview_ = step->rank;
    stageAdvanceMarkup_ = advancement(*region, *settlementReading_.advance, settlementScreen_, stagePreview_, supplierPages_);
    showSettlementReading("Development", stageAdvanceMarkup_, &control);
    auto& reader = element("settlement-reading");
    reader.SetClass("stage-advance", true);
    document_->SetClass("reading-development", true);
    reader.RemoveProperty("left");
    reader.RemoveProperty("top");
}

void View::openSettlementCard(Rml::Element* opener)
{
    if (settlementTab_ != SettlementTab::overview) return;
    const auto* region = selection_.selected(session_.displayed());
    if (!region) return;
    std::optional<CardReading> card;
    std::optional<PieceFace> face;
    Values values;
    std::string detail;
    if (building_ && settlementReading_.structures) {
        const auto& buildings = settlementReading_.structures->buildings;
        const auto it = std::ranges::find(buildings, *building_, &Building::origin);
        if (it == buildings.end()) return;
        card = session_.card(it->id, it->tier);
        if (!card) return;
        if (!it->face.kind.empty()) face = it->face;
        detail = "<p class=\"gold\">" + escape(it->status) + "</p>";
        if (it->completedCycles) {
            detail += "<div class=\"construction-comparison\"><div class=\"construction-current\"><strong>Site now</strong><p>" +
                qty(*it->completedCycles) + " / " + qty(it->cycles) + " cycles</p>" +
                cardProgress(*it->completedCycles, it->cycles) + "</div><div><strong>When built</strong><p>" +
                escape(it->rule) + "</p></div></div>";
        }
        detail += rows(it->details, values, "card-building-");
    } else if (selection_.card && *selection_.card < region->cards.size()) {
        const auto& slot = region->cards[*selection_.card];
        card = session_.card(slot.id, slot.quality);
        if (!card) return;
        auto read = session_.settlement(*region, SettlementTab::practices, selection_.card);
        if (!read.practice) return;
        face = read.faces[*selection_.card].piece;
        if (read.faces[*selection_.card].multipliers) inspectedMultipliers_ = *read.faces[*selection_.card].multipliers;
        const auto& practice = *read.practice;
        if (practice.stock) detail = multiplierFittings(practice.outputMultiplier, practice.capacityMultiplier) +
            button("help-term", "Output & Capacity", "Output & Capacity", "term") +
            multiplierLedger(practice.multiplierSources);
        if (practice.chargeMode) detail += cardProgress(practice.charge, practice.threshold);
        detail += practiceDetails(&practice, values);
    }
    if (!card) return;
    openCard(std::move(*card), std::move(detail), std::move(face));
    if (opener) cardOpener_ = opener->GetObserverPtr();
    element("card-window").SetClass("settlement-anchored", true);
    element("cards-layer").SetClass("settlement-anchored", true);
}

void View::refreshSettlementTime()
{
    const auto* snapshot = session_.displayed();
    std::string mode, text;
    if (snapshot && document_->IsClassSet("settlement-selected")) {
        mode = !session_.previewing() ? "Live" : !session_.previewReady() ? "Seeking" :
            session_.previousPreview() ? "History" : "Forecast";
        text = mode + " · Second " + std::to_string(snapshot->second);
    }
    auto& time = element("settlement-time");
    if (text != settlementTime_) {
        settlementTime_ = std::move(text);
        time.SetAttribute("aria-label", settlementTime_);
        time.SetAttribute("data-help", settlementTime_ + ". Only Live permits decisions.");
        if (auto* child = time.GetChild(0)) static_cast<Rml::ElementText*>(child)->SetText(mode);
        else if (!mode.empty()) time.SetInnerRML(mode);
    }
    if (time.IsClassSet("preview-time") != session_.previewing())
        time.SetClass("preview-time", session_.previewing());
}

void View::activateSettlement(std::string_view op, const std::string& id, Rml::Element& control)
{
    if (op == "settlement-stock-page") {
        if (const auto* site = selection_.selected(session_.displayed()); site && settlementReading_.overview) {
            ++stockPage_;
            syncOverview(*site, *settlementReading_.overview, false);
        }
        return;
    }
    if ((op == "settlement-tier" || op == "settlement-supplier") && stageAdvanceOpen_ && settlementReading_.advance) {
        const auto* region = selection_.selected(session_.displayed());
        if (!region || !region->stage) return;
        const auto index = control.GetAttribute<unsigned>("data-id", 0);
        if (op == "settlement-tier") {
            if (index >= developmentSteps().size()) return;
            stagePreview_ = index;
        } else {
            const auto& needs = settlementReading_.advance->needs;
            if (index >= needs.size() || needs[index].sources.empty()) return;
            supplierPages_.resize(needs.size());
            supplierPages_[index] = (supplierPages_[index] + 1) % needs[index].sources.size();
        }
        replace(context_, element("settlement-reading-scroll"), stageAdvanceMarkup_,
            advancement(*region, *settlementReading_.advance, settlementScreen_, stagePreview_, supplierPages_), true);
        return;
    }
    if (op == "settlement-advance") {
        openStageAdvance(control);
        return;
    }
    if (op == "settlement-tab") {
        const auto next = static_cast<SettlementTab>(std::stoul(id));
        if (next != settlementTab_) {
            settlementTab_ = next;
            settlementDirty_ = true;
        }
    } else if (op == "settlement-building") {
        selection_.card.reset();
        building_ = std::stoul(id);
        openSettlementCard(&control);
    } else if (op == "settlement-practice") {
        building_.reset();
        if (selection_.inspect(session_.displayed(), std::stoul(id))) openSettlementCard(&control);
    } else if (op == "settlement-cycle") {
        cycleSettlement(id == "next");
    } else if (op == "settlement-stock" || op == "settlement-moon" || op == "settlement-labour") {
        const auto* region = selection_.selected(session_.displayed());
        if (!region) return;
        Values values;
        if (op == "settlement-stock") {
            const auto model = session_.settlement(*region, SettlementTab::overview, {}, id);
            if (!model.overview) return;
            const auto& economy = model.overview->economy;
            const auto it = std::ranges::find(economy, id, &Reading::key);
            if (it != economy.end()) {
                element("settlement-reading").SetClass("stock-reading", true);
                showSettlementReading(it->label, stockSources(*it), &control);
            }
        } else if (op == "settlement-moon") {
            const auto model = session_.settlement(*region, SettlementTab::moon, {});
            showSettlementReading("Local Moon", moonReport(model.moon ? &*model.moon : nullptr, values), &control);
        } else {
            const auto model = session_.settlement(*region, SettlementTab::census, {});
            if (model.demographics)
                showSettlementReading("Elder Order & labour", rows(model.demographics->labour, values, "labour-"), &control);
        }
    } else if (op == "settlement-census-moon" && settlementReading_.demographics) {
        const auto& census = *settlementReading_.demographics;
        Values values;
        showSettlementReading("Last complete Moon",
            census.lastMoon.empty() ? "<p class=\"quiet\">No complete local Moon yet.</p>" :
                (census.lastMoonStart ? "<p>Began at s " + std::to_string(*census.lastMoonStart) + "</p>" : "") +
                    rows(census.lastMoon, values, "census-moon-"), &control);
    } else if (op == "settlement-measure") {
        const auto reading = control.GetAttribute<Rml::String>("data-help", "");
        const auto term = control.GetAttribute<Rml::String>("data-term", "");
        auto body = "<p>" + escape(reading) + "</p>";
        if (settlementReading_.demographics) {
            const auto& census = *settlementReading_.demographics;
            Values values;
            if (id == "Residents and growth") body += rows(census.rates, values, "census-growth-");
            if (term == "Elder Order") body += rows(census.labour, values, "census-labour-");
        }
        if (!term.empty() && !cardGlossary(term).empty())
            body += button("help-term", term, term, "term");
        else if (!term.empty()) body += button("help-pin", term, term, "term", reading);
        showSettlementReading(id, std::move(body), &control);
    } else if (op == "settlement-reading-close") {
        closeSettlementReading();
    } else if (op == "settlement-garrison" && selectedRegion_ == selection_.region &&
               canManageGarrison(session_, session_.displayed())) {
        notify("");
        garrisonChoosing_ = true;
        settlementDirty_ = true;
        map_.overview();
    } else if (op == "settlement-garrison-target") {
        chooseGarrison(id);
    } else if (op == "settlement-garrison-cancel") {
        garrisonChoosing_ = false;
        settlementDirty_ = true;

    }
}

void View::cycleSettlement(bool next)
{
    const auto* snapshot = session_.displayed();
    const auto* site = selection_.selected(snapshot);
    if (!site) return;
    const auto count = snapshot->regions.size();
    auto index = static_cast<std::size_t>(site - snapshot->regions.data());
    const auto step = next ? 1 : count - 1;
    for (std::size_t offset = 1; offset < count; ++offset) {
        index = (index + step) % count;
        const auto& candidate = snapshot->regions[index];
        if (candidate.detailed && candidate.holder == Holder::player) {
            selectRegion(candidate.id);
            return;
        }
    }
}

bool View::chooseGarrison(const std::string& id)
{
    if (!garrisonChoosing_ || selectedRegion_ != selection_.region || !canManageGarrison(session_, session_.displayed()) ||
        !settlementReading_.overview || !settlementReading_.overview->garrison) return false;
    const auto& garrison = *settlementReading_.overview->garrison;
    const auto choice = std::ranges::find(garrison.choices, id, &GarrisonChoice::id);
    if (choice == garrison.choices.end()) return false;
    if (!choice->reason.empty()) {
        notify(choice->reason + ".", true);
        return true;
    }
    if (choice->current) return true;
    garrisonTarget_ = id;
    confirm(Confirmation::garrison, id.empty() ? "Restore local support" : "Assign garrison support",
        id.empty() ? "Return this garrison to local duty." : "Send this garrison to " + choice->name + ".",
        id.empty() ? qty(choice->defense) + " current local Defense" :
            qty(garrison.defense) + " local Defense · " + qty(choice->defense) + " at " + choice->name,
        id.empty() ? "Restore support" : "Assign support");
    return true;
}

void View::confirmGarrison()
{
    if (!garrisonTarget_) return;
    using core::json::Value;
    const auto target = std::move(*garrisonTarget_);
    garrisonTarget_.reset();
    if (!garrisonChoosing_ || !canManageGarrison(session_, session_.displayed()) ||
        !session_.submit({"settlementAssignGarrison", {{"regionId", Value(selection_.region)},
            {"targetRegionId", target.empty() ? Value(nullptr) : Value(target)}}})) {
        notify("Garrison assignment is unavailable in this view.", true);
        return;
    }
    notify("");
    pendingAction_ = "garrison";
    pendingGeneration_ = session_.generation();
    garrisonChoosing_ = false;
    settlementDirty_ = true;
}

bool View::backSettlement()
{
    if (garrisonChoosing_) garrisonChoosing_ = false;
    else if (settlementScreen_ && settlementTab_ != SettlementTab::overview) settlementTab_ = SettlementTab::overview;
    else return false;
    settlementDirty_ = true;
    return true;
}

Rml::Element& View::settlementScrollTarget(Rml::Element* target) const
{
    auto& body = element("settlement-scroll");
    if (settlementScreen_) {
        for (auto* node = target; node && node != &body; node = node->GetParentNode())
            if (node->IsClassSet("settlement-scroll-lane")) return *node;
    }
    return body;
}

bool View::keySettlement(SDL_Keycode key, Rml::Element* focus)
{
    if (lifeOpen_ || shell_.screen() != Screen::game) return false;
    if (key == SDLK_LEFTBRACKET || key == SDLK_RIGHTBRACKET) {
        cycleSettlement(key == SDLK_RIGHTBRACKET);
        return true;
    }
    if (!focus) return false;
    auto& head = element("settlement-head");
    auto& body = element("settlement-scroll");
    auto* ancestor = focus;
    while (ancestor && ancestor != &head && ancestor != &body) ancestor = ancestor->GetParentNode();
    if (!ancestor) return false;
    if ((key == SDLK_LEFT || key == SDLK_RIGHT) && focus->GetAttribute<Rml::String>("data-op", "") == "settlement-tab") {
        const auto offset = key == SDLK_RIGHT ? 1 : tabNames.size() - 1;
        const auto index = static_cast<std::size_t>(focus->GetAttribute<int>("data-id", 0));
        const auto next = (index + offset) % tabNames.size();
        const auto selector = "[data-op=settlement-tab][data-id='" + std::to_string(next) + "']";
        if (auto* tab = head.QuerySelector(selector)) {
            tab->Focus(true);
            activate(*tab);
        }
        return true;
    }
    auto& scroll = settlementScrollTarget(focus);
    const auto y = scroll.GetScrollTop();
    const auto page = scroll.GetClientHeight() * .85f;
    switch (key) {
        case SDLK_UP: scroll.SetScrollTop(y - 32 * density_); return true;
        case SDLK_DOWN: scroll.SetScrollTop(y + 32 * density_); return true;
        case SDLK_PAGEUP: scroll.SetScrollTop(y - page); return true;
        case SDLK_PAGEDOWN: scroll.SetScrollTop(y + page); return true;
        case SDLK_HOME: scroll.SetScrollTop(0); return true;
        case SDLK_END: scroll.SetScrollTop(scroll.GetScrollHeight()); return true;
        default: return false;
    }
}

}
