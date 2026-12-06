#include "sim/settlement/mandates.hpp"

#include "sim/content/compiled_content.hpp"
#include "sim/practice/stock.hpp"
#include "sim/settlement/site_access.hpp"
#include "sim/vassal/detail.hpp"

#include <algorithm>
#include <cmath>

namespace waffle::sim::regional {
namespace {

using namespace runtime;
constexpr unsigned realm_divisor = 900;
constexpr std::array definitions{
    Mandate{MandateId::contentedRealm, "contentedRealm", "Contented Realm", Pool::common,
        {Measure::loyalResidents, {0, 1, 2}, realm_divisor, {}}},
    Mandate{MandateId::charterOfTowns, "charterOfTowns", "Charter of Towns", Pool::common,
        {Measure::heldRegions, {0, 1, 3, 6}, 4, {}}},
    Mandate{MandateId::provisionedRealm, "provisionedRealm", "Provisioned Realm", Pool::common,
        {Measure::suppliedRegions, {1, 1, 1, 1}, 2, {}}},
    Mandate{MandateId::tribute, "tribute", "Tribute", Pool::common,
        {Measure::heldRegions, {0, 0, 2, 2}, 1, Consume{"Currency", 1}}},
    Mandate{MandateId::wardens, "wardensMandate", "Wardens' Mandate", Pool::common,
        {Measure::containment, {1}, 2, {}}},
    Mandate{MandateId::faith, "mandateOfFaith", "Mandate of Faith", Pool::common,
        {Measure::faithfulResidents, {0, 1, 2, 3}, realm_divisor, {}}},
    Mandate{MandateId::learning, "mandateOfLearning", "Mandate of Learning", Pool::scholar,
        {Measure::research, {1}, 2, {}}},
    Mandate{MandateId::arms, "mandateOfArms", "Mandate of Arms", Pool::warrior,
        {Measure::repelledAttacks, {1}, 1, {}}},
};

template<std::size_t Size>
std::size_t grade(const std::array<SymbolId, Size>& ranks, SymbolId id)
{
    return std::ranges::find(ranks, id) - ranks.begin();
}

struct Measurement { std::uint64_t count; std::size_t grade; };

Measurement measure_region(const RuntimeState& state, const Site& site, Measure measure)
{
    const auto& region = state.regionalStages->regions[site.regionId.value];
    const auto stage = static_cast<std::size_t>(region.stage);
    const auto& cohort = site.detailedState.populationByClass.villager;
    switch (measure) {
    case Measure::loyalResidents: {
        const auto people = settlement::faction_totals(state, site.id);
        const auto loyal = std::ranges::find(people, state.practiceVocabulary.player, &FactionPopulationTotal::key);
        return {loyal == people.end() ? 0 : static_cast<std::uint64_t>(loyal->value),
                grade(state.faithStage.happiness, cohort.happiness.status)};
    }
    case Measure::heldRegions:
        return {1, stage};
    case Measure::suppliedRegions:
        return {needs_met(region) ? 1u : 0u, stage};
    case Measure::faithfulResidents:
        return {settlement::population_totals(state, site.id).byResidency[0].total(),
                grade(state.faithStage.faith, cohort.faith.tier)};
    case Measure::containment: {
        const auto& chaos = state.hot.civilization.chaos;
        const auto resistance = chaos.lastMoonIncome ? chaos.lastMoonIncome->resistance : 0;
        return {resistance >= chaos.chaosPower.value_or(0) ? 1u : 0u, 0};
    }
    default:
        return {0, 0};
    }
}

} // namespace

std::span<const Mandate> mandate_content() { return definitions; }

const Mandate& mandate_definition(const RuntimeState& state, MandateId id)
{
    return state.compiledContent->mandates[static_cast<std::size_t>(id)];
}

const Mandate* find_mandate(const RuntimeState& state, std::string_view id)
{
    const auto defs = state.compiledContent->mandates;
    const auto found = std::ranges::find(defs, id, &Mandate::id);
    return found == defs.end() ? nullptr : &*found;
}

std::size_t mandate_slots(const RuntimeState& state)
{
    if (!state.regionalStages) return 0;
    const auto regions = state.tables.view(state.hot.world.regions);
    const auto towns = std::ranges::count_if(regions, [&](const auto& region) {
        return region.controller == state.practiceVocabulary.player &&
               state.regionalStages->regions[region.id.value].stage >= Stage::town;
    });
    return std::min(max_mandate_slots, std::size_t(2 + towns));
}

unsigned mandate_divisor(const RuntimeState& state, const PrestigeIncome& op)
{
    if (op.measure == Measure::loyalResidents || op.measure == Measure::faithfulResidents)
        return state.regionalStages->mandateDivisor.value_or(op.divisor);
    return op.divisor;
}

static std::uint64_t weighted_count(RuntimeState& state, const PrestigeIncome& op)
{
    const auto& data = *state.regionalStages;
    if (op.measure == Measure::research) {
        const auto gained = std::max(0.0, state.hot.civilization.research.total - data.researchAtLastRite);
        return op.weights[0] * static_cast<std::uint64_t>(gained);
    }
    if (op.measure == Measure::repelledAttacks)
        return op.weights[0] * static_cast<std::uint64_t>(data.repelledStrength);
    std::uint64_t weighted = 0;
    const auto regions = state.tables.view(state.hot.world.regions);
    for (const auto id : settlement::detailed_sites(state)) {
        const auto& site = settlement::site_at(state, id);
        if (regions[site.regionId.value].controller != state.practiceVocabulary.player) continue;
        auto [count, rank] = measure_region(state, site, op.measure);
        if (!count || rank >= op.weights.size() || !op.weights[rank]) continue;
        if (op.consume) {
            const auto trait = state.find_id<TraitId>(op.consume->trait);
            count = static_cast<std::uint64_t>(practice::consume_stock_units(state, site, trait, double(count), op.consume->amount));
        }
        weighted += op.weights[rank] * count;
    }
    return weighted;
}

double measure_income(RuntimeState& state, const PrestigeIncome& op)
{
    return double(weighted_count(state, op) / op.divisor);
}

void pay_mandates(RuntimeState& state)
{
    auto& data = *state.regionalStages;
    auto& civ = state.hot.civilization;
    data.lastMandateIncome.fill(0);
    const auto active = mandate_slots(state);
    for (std::size_t slot = 0; slot < active; ++slot) {
        const auto id = data.realmBoard[slot];
        if (!id) continue;
        const auto& op = mandate_definition(state, *id).prestigeIncome;
        const auto divisor = mandate_divisor(state, op);
        const auto numerator = data.mandateCarry[slot] + weighted_count(state, op);
        data.mandateCarry[slot] = static_cast<unsigned>(numerator % divisor);
        const auto income = vassal::detail::credit_realm_prestige(state, double(numerator / divisor));
        data.lastMandateIncome[slot] = static_cast<std::uint64_t>(income);
    }
    data.researchAtLastRite = civ.research.total;
    data.repelledStrength = 0;
}

} // namespace waffle::sim::regional
