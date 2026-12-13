#include "tools/regional_bot_losses.hpp"

namespace waffle::tools {
namespace {

using namespace sim;
using namespace sim::runtime;
using settlement::PopulationCause;
using core::json::Value;

constexpr std::array causes{"otherPopulationChange", "defections", "starvationDeaths", "otherDeaths",
    "rivalConversions", "birthsOrMaturation", "conquest", "externalEmigration", "returnToHolder", "loyalConversions"};

}

HoldingLosses::HoldingLosses(const RuntimeState& state)
    : state(state), holdings(state.hot.world.regions.size())
{
    sample();
}

HoldingLosses::Population HoldingLosses::population(SiteId id) const
{
    Population result;
    for (const auto& entry : settlement::faction_totals(state, id)) {
        result.total += entry.value;
        if (entry.key == state.practiceVocabulary.player) result.loyal = entry.value;
    }
    return result;
}

void HoldingLosses::update(Holding& holding, PopulationCause cause)
{
    const auto after = population(holding.site);
    const auto before = holding.last;
    if (after.loyal == before.loyal && after.total == before.total) return;
    holding.last = after;
    // Keep the latest occurrence of a peak. Earlier changes have already
    // recovered and therefore contribute nothing to the subsequent decline.
    if (after.share() >= holding.peak.share()) {
        holding.peak = after;
        holding.peakSecond = state.hot.tSec;
        holding.changes = {};
    } else {
        const auto index = cause == PopulationCause::conversion && after.loyal > before.loyal
            ? causes.size() - 1 : static_cast<std::size_t>(cause);
        auto& change = holding.changes.at(index);
        change.loyal += after.loyal - before.loyal;
        change.population += after.total - before.total;
        change.sharePoints += 100 * (before.share() - after.share());
        ++change.events;
    }
}

void HoldingLosses::population_changed(void* context, SiteId id, PopulationCause cause)
{
    auto& report = *static_cast<HoldingLosses*>(context);
    const auto& site = settlement::site_at(report.state, id);
    auto& holding = report.holdings[site.regionId.value];
    if (holding.active && holding.site == id) report.update(holding, cause);
}

void HoldingLosses::lost(const Holding& holding, const Site& site, std::string_view reason)
{
    Value record(Value::Object{{"second", Value(state.hot.tSec)},
        {"region", Value(std::string(state.name(site.regionId)))}, {"cause", Value(std::string(reason))}});
    if (reason == "controlBelowThreshold") {
        Value::Object changes;
        for (std::size_t i = 0; i < causes.size(); ++i) {
            const auto& change = holding.changes[i];
            changes.emplace_back(causes[i], Value(Value::Object{{"events", Value(double(change.events))},
                {"loyalDelta", Value(change.loyal)}, {"populationDelta", Value(change.population)},
                {"sharePointsLost", Value(change.sharePoints)}}));
        }
        record.set("peakSecond", Value(holding.peakSecond));
        record.set("peakLoyal", Value(holding.peak.loyal));
        record.set("peakPopulation", Value(holding.peak.total));
        record.set("loyal", Value(holding.last.loyal));
        record.set("population", Value(holding.last.total));
        record.set("shareDeclinePoints", Value(100 * (holding.peak.share() - holding.last.share())));
        record.set("decomposition", Value(std::move(changes)));
    }
    records.push_back(std::move(record));
}

void HoldingLosses::sample()
{
    for (const auto& region : state.tables.view(state.hot.world.regions)) {
        auto& holding = holdings[region.id.value];
        const auto player = state.practiceVocabulary.player;
        if (holding.active) {
            const auto& site = settlement::site_at(state, holding.site);
            const auto& control = site.detailedState.control;
            std::string_view reason;
            // Use the remembered site even after the detailed-site index no
            // longer includes it (Monster overrun).
            update(holding, PopulationCause::other);
            if (region.lostAtSec == state.hot.tSec && site.simulationMode == state.territory.ruin)
                reason = "monsterOverrun";
            else if (!holding.last.total)
                reason = "empty";
            else if (control && control->unrest)
                reason = "controlBelowThreshold";
            else if (region.controller != player || !settlement::detailed_site(state, region.id))
                reason = "other";
            if (!reason.empty()) {
                lost(holding, site, reason);
                holding.active = false;
            }
        } else if (region.controller == player) {
            const auto* site = settlement::detailed_site(state, region.id);
            if (!site || (site->detailedState.control && site->detailedState.control->unrest)) continue;
            const auto counts = population(site->id);
            if (counts.total) holding = {site->id, counts, counts, state.hot.tSec, {}, true};
        }
    }
}

}
