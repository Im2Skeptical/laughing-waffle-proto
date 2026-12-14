#include "settlement_model.hpp"
#include "time_inspection.hpp"

#include "sim/practice/stock.hpp"
#include "sim/practice/recipes.hpp"
#include "sim/settlement/population.hpp"
#include "sim/step/advance_second.hpp"
#include "sim/territory/detail.hpp"

#include <algorithm>
#include <cstdio>
#include <map>

namespace waffle::connected {
namespace {

using sim::RuntimeState;
using namespace sim::runtime;
namespace stock = sim::practice::detail;
namespace content = sim::content;

std::string units(double value)
{
    char buffer[48];
    std::snprintf(buffer, sizeof(buffer), value == std::floor(value) ? "%.0f" : "%.1f", value);
    return buffer;
}

std::string title(std::string_view value)
{
    std::string result;
    for (const char ch : value) {
        if (!result.empty() && result.back() >= 'a' && result.back() <= 'z' && ch >= 'A' && ch <= 'Z') result += ' ';
        result += ch == '_' || ch == '-' ? ' ' : ch;
    }
    if (!result.empty() && result.front() >= 'a' && result.front() <= 'z') result.front() -= 'a' - 'A';
    return result;
}

std::string mood(const RuntimeState& state, SymbolId id)
{
    const auto name = id ? state.name(id) : "";
    return name == "positive" ? "Content" : name == "negative" ? "Distressed" : "Steady";
}

std::string faction(const RuntimeState& state, FactionId id)
{
    if (id == state.practiceVocabulary.player) return "Your faction";
    if (id == state.practiceVocabulary.external) return "Crown";
    if (!id || id == state.practiceVocabulary.frontier || id == state.practiceVocabulary.neutral) return "Unheld";
    return title(state.name(id));
}

template<class Key>
std::string names(const RuntimeState& state, std::span<const Key> keys)
{
    std::string result;
    for (auto key : keys) {
        if (!result.empty()) result += " / ";
        result += state.name(key);
    }
    return result;
}

std::string second(double value) { return "s " + units(value); }
std::string percent(double fraction) { return units(fraction * 100) + "%"; }

std::string demand(double consumed, double needed)
{
    return units(consumed) + " / " + units(needed);
}

Census census(const RuntimeState& state, const PopulationClass& population, const sim::PopulationTotals& totals)
{
    Census result;
    result.children = static_cast<double>(totals.children);
    result.adults = static_cast<double>(totals.adults);
    result.elders = static_cast<double>(totals.elders);
    for (const auto& row : state.tables.view(population.eldersByAge))
        result.elderAges.emplace_back(static_cast<double>(row.age), static_cast<double>(row.count));
    result.scholars = sim::settlement::cohort_total(sim::settlement::cohort_view(state, population.specialists.scholar));
    result.warriors = sim::settlement::cohort_total(sim::settlement::cohort_view(state, population.specialists.warrior));
    result.mood = mood(state, population.happiness.status);
    result.faith = population.faith.tier ? title(state.name(population.faith.tier)) : "Unrecorded";
    if (population.faith.trend) result.faithTrend = mood(state, *population.faith.trend);
    result.fullMeals = population.happiness.fullFeedStreak;
    result.missedMeals = population.happiness.missedFeedStreak;
    result.faithStreak = population.faith.streak;
    result.collapse = population.faith.collapseActive.value_or(false);
    return result;
}

std::string practiceName(const RuntimeState& state, PracticeId id)
{
    const auto key = state.name(id);
    const auto& definitions = state.content->config.gamepieces.practices;
    const auto found = std::ranges::find(definitions, key, &sim::browser::GamepiecesPractices::value_type::first);
    return found != definitions.end() ? found->second.label : std::string(key);
}

std::string marketTerms(const NeutralStock& offer)
{
    return units(offer.price) + " Currency / unit · Restocks " + units(offer.replenishment) + " each Food phase";
}

StorefrontReading storefront(const RuntimeState& state, const NeutralMarket& market)
{
    StorefrontReading result{title(state.cold.at(market.template_.row).get()), market.defense};
    for (const auto& offer : state.tables.view(market.stocks)) {
        result.offers.push_back({std::string(state.name(offer.id)), state.cold.at(offer.label.row).get(),
            units(offer.stock) + " / " + units(offer.capacity),
            names(state, state.tables.view(offer.traits)) + " · " + marketTerms(offer)});
    }
    return result;
}

const char* garrisonReason(sim::territory::GarrisonTarget status)
{
    using Target = sim::territory::GarrisonTarget;
    switch (status) {
    case Target::eligible: return "";
    case Target::noSettlement: return "No active settlement";
    case Target::notAllied: return "Outside your holdings";
    case Target::notConnected: return "No connecting road";
    case Target::noSupportingStructure: return "A supporting Structure is required";
    }
    return "";
}

std::optional<GarrisonReading> garrisonChoices(const RuntimeState& state, const Site& site,
    const sim::territory::Force& military)
{
    const auto source = site.regionId;
    if (!sim::territory::can_assign_garrison(state, source)) return {};
    const auto& garrison = site.detailedState.garrison;
    const auto assigned = garrison && garrison->supportTargetRegionId.has_key() ?
        garrison->supportTargetRegionId.value().value_or(RegionId{}) : RegionId{};
    const auto neighbors = sim::territory::neighbors(state, source);
    const auto eligibility = [&](RegionId target) { return sim::territory::garrison_target(state, site, target); };
    using Target = sim::territory::GarrisonTarget;
    if (!assigned && std::ranges::none_of(neighbors, [&](RegionId id) { return eligibility(id) == Target::eligible; }))
        return {};
    GarrisonReading reading{assigned ? std::string(state.topology->region_name(assigned)) : "Local",
        military.defense, military.force, military.warriors};
    reading.choices.reserve(neighbors.size() + 1);
    reading.choices.push_back({{}, "Local support", {}, source.value, military.defense, !assigned});
    for (const auto target : neighbors) {
        const auto reason = eligibility(target);
        const auto defense = reason == Target::eligible ?
            sim::territory::military(state, target, state.practiceVocabulary.player).defense : 0.;
        reading.choices.push_back({std::string(state.name(target)), std::string(state.topology->region_name(target)),
            garrisonReason(reason), target.value, defense, assigned == target});
    }
    std::stable_partition(reading.choices.begin() + 1, reading.choices.end(),
        [](const auto& choice) { return choice.reason.empty(); });
    return reading;
}

SettlementOverview overview(const RuntimeState& state, const Region& region, const Site& site, std::string_view stockDetail)
{
    SettlementOverview result;
    const auto& local = site.detailedState;
    const auto& pop = sim::settlement::population_totals(state, site.id).byResidency;
    result.census = {census(state, local.populationByClass.villager, pop[0]),
                     census(state, local.populationByClass.stranger, pop[1])};

    std::string mealDetail = "No meal recorded";
    bool shortage = false;
    std::optional<double> mealFill;
    if (local.lastMeal) {
        const auto& meal = state.tables.at(*local.lastMeal);
        result.meal = {static_cast<Second>(meal.tSec), meal.demand, meal.consumed, meal.ratio,
            meal.byClass.villager.ratio, meal.byClass.stranger.ratio};
        shortage = meal.consumed < meal.demand;
        mealFill = meal.ratio;
        mealDetail = (shortage ? "Last meal short · " : "Last meal met · ") +
            demand(meal.consumed, meal.demand) + " at " + second(meal.tSec);
    }
    if (local.lastMoonResult) {
        const auto& moon = state.tables.at(*local.lastMoonResult);
        if (moon.housing && moon.faith) {
            const auto& lastHousing = state.tables.at(*moon.housing);
            if (lastHousing.overflow > 0) result.housingMoodCap = mood(state, lastHousing.happinessCap);
        }
    }
    if (region.population > 0 && region.food <= 0) {
        mealDetail = "No local reserve · " + mealDetail;
        shortage = true;
    }
    result.economy.push_back({"food", "Food", units(region.food), mealDetail, shortage, mealFill});
    const double overflow = std::max(0.0, region.population - region.housing);
    if (!region.stage)
        result.economy.push_back({"housing", "Housing", demand(region.population, region.housing),
            overflow > 0 ? units(overflow) + " over capacity" : units(region.housing - region.population) + " places free",
            overflow > 0, region.housing > 0 ? region.population / region.housing : (overflow > 0 ? 1. : 0.)});
    result.economy.push_back({"currency", "Currency", units(region.currency), ""});

    struct StockGroup {
        std::string traits, sources;
        double local{}, linked{};
        std::optional<RegionId> supplier;
        bool several{};
    };
    std::vector<StockGroup> groups;
    const auto groupFor = [&](auto traits) -> StockGroup& {
        std::vector<std::string_view> tags;
        for (const auto trait : traits) tags.push_back(state.name(trait));
        std::ranges::sort(tags);
        std::string label;
        for (const auto tag : tags) {
            if (!label.empty()) label += " / ";
            label += tag;
        }
        auto group = std::ranges::find(groups, label, &StockGroup::traits);
        if (group == groups.end()) group = groups.insert(groups.end(), {std::move(label)});
        return *group;
    };
    std::string offers;
    double market = 0;
    const auto detailTraits = stockDetail.starts_with("stock-") ? stockDetail.substr(6) : std::string_view{};
    const auto addProvider = [&](StockGroup& group, RegionId host, Index<PracticeSlot> index, double amount) {
        if (group.traits != detailTraits) return;
        if (!group.sources.empty()) group.sources += '\n';
        const auto& slot = state.tables.at(index);
        group.sources += practiceName(state, slot.practiceId) + " · " + std::string(state.topology->region_name(host)) +
            " · " + units(amount);
        if (const auto* provider = sim::territory::site_at_region(state, host)) {
            const auto scholar = stock::workers(state, *provider)[slot.slot].scholar;
            group.sources += " / " + units(stock::stock_capacity(state, *provider, index, scholar));
        }
        group.sources += " stored";
    };
    for (const auto& source : stock::stock_sources(state, site, false)) {
        if (source.traits.empty()) continue;
        if (source.priced) {
            if (stockDetail == "market-stock") {
                const auto& offer = state.tables.at(source.market);
                if (!offers.empty()) offers += '\n';
                offers += state.cold.at(offer.label.row).get() + " · " + std::string(state.topology->region_name(source.region)) +
                    " · " + units(offer.stock) + " / " + units(offer.capacity) + " (" +
                    names(state, state.tables.view(offer.traits)) + ") · " + marketTerms(offer);
            }
            market += source.remaining;
            continue;
        }
        if (!source.practice) continue;
        auto& group = groupFor(source.traits);
        if (source.region == site.regionId) group.local += source.remaining;
        else if (source.remaining > 0) {
            group.linked += source.remaining;
            if (group.supplier && group.supplier != source.region) group.several = true;
            group.supplier = source.region;
        }
        addProvider(group, source.region, source.practice, source.remaining);
    }
    for (const auto index : local.practiceSlots.slots) {
        if (!index || state.practiceStock[index.value].value_or(0) > 0) continue;
        const auto practice = state.tables.at(index).practiceId;
        const auto& def = stock::definition(state, practice);
        const auto traits = state.compiledContent->tables.view(def.stockTraits);
        if (!traits.empty()) addProvider(groupFor(traits), site.regionId, index, 0.);
    }
    std::ranges::sort(groups, {}, &StockGroup::traits);
    for (auto& group : groups) {
        const auto available = group.local + group.linked;
        auto detail = units(group.local) + " local · " + units(group.linked) + " linked";
        if (region.stage && !group.several) {
            if (!group.supplier) detail = group.local ? "Stored here" : "No stock";
            else if (!group.local) detail = units(group.linked) + " from " +
                std::string(state.topology->region_name(*group.supplier));
        }
        result.economy.push_back({"stock-" + group.traits, group.traits, units(available), detail, false, {},
            std::move(group.sources)});
    }
    if (market > 0)
        result.economy.push_back({"market-stock", "Market offers", units(market), "Purchased with local Currency",
            false, {}, std::move(offers)});

    const auto holder = stock::holder(state, site.regionId);
    const auto* control = local.control ? &*local.control : nullptr;
    if (control && control->unrest) {
        const auto& unrest = *control->unrest;
        result.control.push_back({"holding", "Holding", "Unrest",
            faction(state, unrest.previousController) + " lost control · " +
            units(std::max(0., unrest.untilSec - state.hot.tSec)) + " s left", true});
    } else if (region.holder == Holder::player || region.holder == Holder::crown) {
        const bool noLoyalResidents = region.population > 0 && region.loyalSharePercent == 0;
        const bool atRisk = noLoyalResidents || region.holdingForce < region.requiredForce;
        result.control.push_back({"holding", "Holding", atRisk ? "At risk" : faction(state, holder),
            noLoyalResidents ? "No loyal residents" : units(region.loyalSharePercent) + "% loyal · " +
            demand(region.holdingForce, region.requiredForce) + " Force (have / needed)", atRisk, region.loyalSharePercent / 100});
    } else {
        result.control.push_back({"holding", "Holding", region.holder == Holder::monster ? "Creep" : "Unheld", ""});
    }
    if (control && control->claimant)
        result.control.push_back({"claim", "Claimant", faction(state, *control->claimant),
            units(control->claimChecks) + " completed claim checks", true});
    const auto military = sim::territory::military(state, site.regionId, holder);
    std::string supply = "No recorded upkeep";
    bool unsupplied = false;
    if (local.garrison) {
        const auto& garrison = *local.garrison;
        unsupplied = garrison.supplied == false;
        if (garrison.supplied) supply = unsupplied ? "Unsupplied" : "Supplied";
        if (garrison.required) supply += " · " + demand(garrison.paid.value_or(0), *garrison.required) + " Edible paid";
        if (garrison.supportTargetRegionId.has_key())
            if (const auto target = garrison.supportTargetRegionId.value())
                supply += " · supports " + std::string(state.topology->region_name(*target));
    }
    const auto upkeep = sim::practice::garrison_upkeep_cost(state, site);
    if ((!local.garrison || !local.garrison->required) && upkeep > 0)
        supply += " · " + units(upkeep) + " Edible upkeep";
    if (military.sentWarriors > 0) supply += " · " + units(military.sentWarriors) + " sent";
    if (military.received > 0) supply += " · " + units(military.received) + " Force received";
    result.control.push_back({"garrison", "Garrison", units(military.warriors) + " Warriors",
        supply, unsupplied});
    result.control.push_back({"defense", "Defense", units(military.defense), units(military.force) + " holding Force"});
    result.garrison = garrisonChoices(state, site, military);
    return result;
}

std::string flow(const RuntimeState& state, const MigrationReport& row)
{
    std::string detail;
    for (const auto& move : state.tables.view(row.inbound)) {
        detail += " +" + units(move.survivors) + " from " +
            (move.external.value_or(false) ? std::string("outside") : std::string(state.topology->region_name(move.sourceRegionId))) +
            " (" + title(state.name(move.reason)) + ").";
    }
    for (const auto& move : state.tables.view(row.outbound))
        detail += " −" + units(move.amount) + " to " + std::string(state.topology->region_name(move.destinationRegionId)) +
            " (" + title(state.name(move.reason)) + ").";
    for (const auto& intent : state.tables.view(row.intents))
        if (intent.unresolved > 0)
            detail += " " + units(intent.unresolved) + " " + title(state.name(intent.reason)) +
                " unresolved (" + title(state.name(intent.unresolvedOutcome)) + ").";
    return detail;
}

std::optional<MoonReading> moon(const RuntimeState& state, const Site& site)
{
    const auto& civ = state.hot.civilization;
    const auto& turn = civ.currentMoonTurn ? civ.currentMoonTurn : civ.lastMoonTurn;
    if (!turn) return {};
    const bool inProgress = civ.currentMoonTurn && turn->phaseIndex < static_cast<int>(sim::LunarPhase::death);
    MoonReading result{turn->moonIndex, static_cast<Second>(turn->startedSec), inProgress};
    const auto rows = state.tables.view(turn->regions);
    const auto it = std::ranges::find(rows, site.regionId, &Entry<RegionId, MoonRegionResult>::key);
    if (it == rows.end()) return result;
    const auto& row = it->value;
    const auto missing = result.current ? "Awaiting result" : "No local result";
    if (state.regionalStages) {
        for (const auto& phase : regionalMoonPhases)
            result.phases.push_back({phase.id, phase.name, {}, phase.rule});
        if (row.food) {
            const auto& meal = state.tables.at(*row.food);
            result.phases[1].value = demand(meal.consumed, meal.demand) + " Edible";
            result.phases[1].warning = meal.consumed < meal.demand;
        }
        if (row.birth) {
            const auto& births = state.tables.at(*row.birth).byClass.villager;
            result.phases[2].value = units(births.births) + " born";
            result.phases[2].detail = units(births.matured) + " matured · " +
                units(births.newElders) + " became Elders";
            if (row.death) result.phases[2].detail += " · " +
                units(state.tables.at(*row.death).byClass.villager.naturalDeaths) + " natural deaths";
        }
        if (row.faith) {
            const auto& faith = state.tables.at(*row.faith).byClass.villager;
            result.phases[3].value = faith.faithShifted ? "Faith shifted" : "Faith held";
            result.phases[3].detail = mood(state, faith.happiness) + " · " + title(state.name(faith.faith));
        }
        return result;
    }
    for (auto label : {"Birth", "Food", "Housing", "Faith", "Migration", "Death"})
        result.phases.push_back({label, label, missing, ""});
    if (row.birth) {
        const auto& by = state.tables.at(*row.birth).byClass;
        result.phases[0].value = units(by.villager.births + by.stranger.births) + " born";
        result.phases[0].detail = units(by.villager.births) + " Villager / " + units(by.stranger.births) +
            " Stranger · " + units(by.villager.matured + by.stranger.matured) + " matured · " +
            units(by.villager.newElders + by.stranger.newElders) + " became Elders";
    }
    if (row.food) {
        const auto& meal = state.tables.at(*row.food);
        auto& phase = result.phases[1];
        phase.warning = meal.consumed < meal.demand;
        phase.value = phase.warning ? "Meal shortfall" : "Meal met";
        phase.detail = demand(meal.consumed, meal.demand) + " Edible";
        if (meal.byClass.villager.demand > 0) phase.detail += " · " + percent(meal.byClass.villager.ratio) + " Villager demand met";
        if (meal.byClass.stranger.demand > 0) phase.detail += " · " + percent(meal.byClass.stranger.ratio) + " Stranger demand met";
        if (meal.savedStock > 0) phase.detail += " · " + units(meal.savedStock) + " Edible saved";
        if (row.currencySpent > 0) phase.detail += " · " + units(row.currencySpent) + " Currency spent this Moon";
        phase.fill = meal.ratio;
    }
    if (row.housing) {
        const auto& house = state.tables.at(*row.housing);
        result.phases[2] = {"Housing", "Housing", demand(house.population, house.capacity) + " places",
            units(house.overflow) + " over capacity · " + units(house.migrants) + " displaced · happiness capped at " +
            mood(state, house.happinessCap), house.overflow > 0};
    }
    if (row.faith) {
        const auto& faith = state.tables.at(*row.faith).byClass;
        auto& phase = result.phases[3];
        const auto add = [&](const auto& reading, std::string_view label) {
            if (!phase.detail.empty()) phase.detail += " · ";
            phase.detail += label;
            phase.detail += " " + mood(state, reading.happiness) + ", ";
            if (reading.faithShifted) phase.detail += title(state.name(reading.previousFaith)) + " to ";
            phase.detail += title(state.name(reading.faith));
            if (reading.displaced > 0) phase.detail += " · " + units(reading.displaced) + " displaced";
            phase.warning |= reading.collapseEntered;
        };
        add(faith.villager, "Villagers");
        if (faith.stranger) add(*faith.stranger, "Strangers");
        phase.value = phase.warning ? "Faith collapse" :
            faith.villager.faithShifted || (faith.stranger && faith.stranger->faithShifted) ? "Faith shifted" : "Faith held";
    }
    if (row.migration) {
        const auto& report = state.tables.at(*row.migration);
        double arrivals = 0, departures = 0;
        for (const auto& arrival : state.tables.view(report.inbound)) arrivals += arrival.survivors;
        for (const auto& departure : state.tables.view(report.outbound)) departures += departure.amount;
        result.phases[4] = {"Migration", "Migration", "+" + units(arrivals) + " / −" + units(departures), flow(state, report)};
    }
    if (row.death) {
        const auto& report = state.tables.at(*row.death);
        const auto natural = report.byClass.villager.naturalDeaths + report.byClass.stranger.naturalDeaths;
        result.phases[5] = {"Death", "Death", units(natural + report.hardshipDeaths + report.arrivalDeaths) + " deaths",
            units(natural) + " natural · " + units(report.hardshipDeaths) + " hardship · " + units(report.arrivalDeaths) +
            " on arrival · " + units(report.storedFoodRot + report.looseFoodRot) + " Food spoiled", report.hardshipDeaths > 0};
    }
    return result;
}

Demographics demographics(const RuntimeState& state, const Region& region, const Site& site)
{
    using namespace sim::settlement;
    const auto& local = site.detailedState;
    const auto& population = local.populationByClass;
    const auto& totals = population_totals(state, site.id).byResidency;
    const auto& vocabulary = state.populationVocabulary;
    const auto& settings = state.compiledContent->settings();
    Demographics result;
    const bool joint = population.villager.joint || population.stranger.joint;
    if (joint) result.factions = {{"Free realm", "freeAllegiance", "census-free"}, {"Crown", "crown", "census-crown"},
        {"Unaffiliated", "population", "unaffiliated"}};
    else result.factions = {{"Allegiance unrecorded", "population", "unaffiliated"}};

    if (local.lastMeal) {
        const auto& meal = state.tables.at(*local.lastMeal);
        result.meal = MealReading{static_cast<Second>(meal.tSec), meal.demand, meal.consumed,
            meal.ratio, meal.byClass.villager.ratio, meal.byClass.stranger.ratio};
    }

    constexpr std::array birthLabels{"Villagers", "Strangers"};
    const std::array birthRates{settings.birthRateBronze, settings.birthRateSilver, settings.birthRateGold, settings.birthRateDiamond};
    const std::array faithDivisors{settings.bronzeChaosResistancePopulation, settings.silverChaosResistancePopulation,
        settings.goldChaosResistancePopulation, settings.diamondChaosResistancePopulation};
    double elderPrestige = 0, faithResistance = 0;
    std::map<double, double> elderAges;
    for (const auto residency : {Residency::villager, Residency::stranger}) {
        if (region.stage && residency == Residency::stranger) continue;
        const auto index = static_cast<std::size_t>(residency);
        const auto& people = population_class(population, residency);
        result.residency[index] = totals[index].total();
        const auto tier = std::ranges::find(state.faithStage.faith, people.faith.tier) - state.faithStage.faith.begin();
        const auto rate = std::clamp(birthRates[tier < 4 ? tier : 0], 0., 1.);
        if (totals[index].total() > 0) {
            const auto maturity = std::clamp(settings.childToAdultRate, 0., 1.);
            const auto aging = std::clamp(settings.adultToElderRate, 0., 1.);
            result.rates.push_back({{}, region.stage ? "Residents" : birthLabels[index],
                title(state.name(people.faith.tier)) + " Faith",
                percent(rate) + " birth · " + percent(maturity) + " maturity · " + percent(aging) + " Elder transition"});
            result.rates.push_back({{}, region.stage ? "Expected per Growth phase" : "Expected per Birth phase",
                units(totals[index].adults * rate) + " born · " + units(totals[index].children * maturity) + " mature", ""});
            if (tier < 4)
                faithResistance += totals[index].total() / faithDivisors[tier] * settings.populationChaosResistanceMultiplier;
        }
        for (const auto& age : state.tables.view(people.eldersByAge)) {
            elderAges[age.age] += age.count;
            elderPrestige += age.count * std::max(0., std::max(45., static_cast<double>(age.age)) - settings.elderPrestigeBaseAge);
        }
        if (joint) {
            const auto bins = population_bins(state, population, residency);
            for (std::size_t i = 0; i < bins.size(); ++i) {
                const auto bin = bins[i];
                const auto allegiance = bin.key.allegiance == vocabulary.factions[2] ? 0u :
                    bin.key.allegiance == vocabulary.factions[0] ? 1u : 2u;
                const auto specialty = bin.key.specialty == vocabulary.specialties[2] ? 1u :
                    bin.key.specialty == vocabulary.specialties[1] ? 2u : 0u;
                const auto age = bin.key.kind == vocabulary.stages[1] ? 0u :
                    bin.key.kind == vocabulary.stages[0] ? 1u : 2u;
                result.factions[allegiance].specialty[specialty].counts[age] += bin.count;
            }
        } else {
            std::array<Cohort, 3> parts;
            CohortScratch scratch;
            split_specialist_cohorts(state, people, parts, scratch);
            for (const auto role : {0u, 1u, 2u}) {
                const auto& part = parts[role == 0 ? 0 : 3 - role];
                auto& age = result.factions.front().specialty[role].counts;
                age[0] += part.children;
                age[1] += part.adults;
                for (const auto& elder : part.elders) age[2] += elder.count;
            }
        }
    }
    for (const auto& row : result.factions)
        for (const auto& role : row.specialty)
            for (std::size_t i = 0; i < role.counts.size(); ++i) result.ages.counts[i] += role.counts[i];

    const auto assign = stock::workers(state, site);
    double workers = 0, scholars = 0;
    for (const auto& slot : assign) {
        workers += slot.tokens;
        scholars += slot.scholar;
    }
    auto workerDetail = "One token per " + units(std::max(1., settings.populationPerToken)) +
        " eligible non-Scholar adults or Elders";
    if (!region.stage) workerDetail += " in each residency";
    if (joint) workerDetail += region.stage ? " per allegiance" : " and allegiance";
    workerDetail += ". Each adult or Elder Scholar can fill one Scholar socket.";
    if (joint) workerDetail += " Influence requires matching allegiance. Resources accept any allegiance.";
    result.labour.push_back({{}, "Assigned labour", units(workers) + " tokens · " + units(scholars) + " Scholars", workerDetail});
    std::string ages;
    for (const auto& [age, count] : elderAges) {
        if (!ages.empty()) ages += " · ";
        ages += units(count) + " aged " + units(age);
    }
    const auto elders = result.ages.counts[2];
    const auto average = elders ? std::floor(elderPrestige / elders) : 0.;
    const auto coordination = elders ? (elders - 1) * settings.resistancePerAdditionalElder : 0.;
    result.labour.push_back({{}, "Elder Order", units(elders) + " Elders", ages});
    result.labour.push_back({{}, "Elder Prestige", units(elderPrestige) + " total · " + units(average) + " average",
        "Order Resistance " + units(average + coordination) + " · " + units(average) + " from Prestige, " +
        units(coordination) + " from coordination."});
    result.labour.push_back({{}, "Population Resistance", units(region.holder == Holder::player ? faithResistance : 0.),
        region.holder == Holder::player ? "Local population and Faith contribution to the Coming Dark." :
        "Only Free realm holdings contribute to your civilization's containment."});

    if (local.lastMoonResult) {
        const auto& last = state.tables.at(*local.lastMoonResult);
        if (last.birth && last.death) {
            if (const auto& previous = state.hot.civilization.lastMoonTurn)
                result.lastMoonStart = static_cast<Second>(previous->startedSec);
            const auto& births = state.tables.at(*last.birth).byClass;
            const auto& deaths = state.tables.at(*last.death);
            result.lastMoon = {
                {{}, "Births", units(births.villager.births + births.stranger.births), ""},
                {{}, "Matured", units(births.villager.matured + births.stranger.matured), ""},
                {{}, "New Elders", units(births.villager.newElders + births.stranger.newElders), ""},
                {{}, "Deaths", units(deaths.byClass.villager.naturalDeaths + deaths.byClass.stranger.naturalDeaths +
                    deaths.hardshipDeaths + deaths.arrivalDeaths), ""}
            };
            if (last.migration) {
                const auto& migration = state.tables.at(*last.migration);
                double arrivals = 0, departures = 0;
                for (const auto& move : state.tables.view(migration.inbound)) arrivals += move.survivors;
                for (const auto& move : state.tables.view(migration.outbound)) departures += move.amount;
                result.lastMoon.push_back({{}, "Arrived / departed", demand(arrivals, departures), ""});
            }
        }
    }
    return result;
}

std::string cost(const RuntimeState& state, const content::StockInput& input)
{
    return units(input.amount) + " " + names(state, state.compiledContent->tables.view(input.traits));
}

std::string providerName(const RuntimeState& state, const StockProvider& receipt)
{
    std::string result;
    if (receipt.practiceId) result = practiceName(state, *receipt.practiceId);
    else if (receipt.label) result = state.name(*receipt.label);
    if (result.empty()) result = "Stock";
    return result + " · " + std::string(state.topology->region_name(receipt.regionId));
}

std::string historyText(const RuntimeState& state, const HistoryPayload& page, HistoryTextId id)
{
    return std::string(id.value & history_symbol_bit ? state.name(SymbolId{id.value & ~history_symbol_bit}) :
        page.text.at(id.value));
}

std::string blockReason(std::string reason)
{
    if (reason == "capacityFull") return "Hosted Stock was full.";
    if (reason == "requiresScholar") return "A Scholar was required.";
    if (reason == "noTraining") return "No eligible adults to train.";
    if (reason == "unmetCondition") return "A recipe condition was unmet.";
    if (reason == "noExternalTarget") return "No eligible target was available.";
    if (reason == "alreadyDischarged") return "Already discharged in this chain.";
    return title(reason);
}

void trace(const RuntimeState& state, const Site& site, const PracticeSlot& slot, PracticeReading& result)
{
    if (!site.detailedState.practiceActivationTrace) return;
    using sim::practice::EventKind;
    struct Activation { double second, root; std::optional<double> slot; };
    std::optional<Activation> activation;
    std::optional<Reading> latest, blocked;
    std::vector<Reading> receipts;
    const auto& events = state.practiceVocabulary.events;
    const auto& history = state.histories.at(site.detailedState.practiceActivationTrace->row);
    const auto duplicate = std::ranges::count(state.tables.view(site.detailedState.practiceSlots.rows),
        slot.practiceId, &PracticeSlot::practiceId) > 1;
    history.for_each([&](const PracticeEventTrace& entry, const HistoryPayload& page) {
        if (entry.targetPracticeId != slot.practiceId && entry.practiceId != slot.practiceId) return;
        if (duplicate && entry.slotIndex != static_cast<double>(slot.slot)) return;
        const auto kind = entry.kind;
        const auto is = [&](EventKind expected) { return kind == events[static_cast<std::size_t>(expected)]; };
        if (is(EventKind::activated) || is(EventKind::discharged)) {
            activation = {entry.tSec, entry.rootId, entry.slotIndex};
            latest = Reading{"activation", "Last activation",
                (is(EventKind::discharged) ? "Discharged · " : "Activated · ") + second(entry.tSec), ""};
            if (blocked) blocked->warning = false;
            receipts.clear();
            if (entry.providers) for (const auto& receipt : page.view(*entry.providers)) {
                receipts.push_back({"receipt-" + std::to_string(receipts.size()), title(state.name(receipt.kind)),
                    units(receipt.amount) + " " + names(state, page.view(receipt.traits)), providerName(state, receipt)});
            }
        } else if (is(EventKind::dischargeBlocked) || is(EventKind::cascadeDeferred)) {
            blocked = Reading{"blocked", "Last block", second(entry.tSec),
                entry.reason ? blockReason(historyText(state, page, *entry.reason)) : "The discharge could not resolve.", true};
        }
    });
    if (latest) {
        result.activity.push_back(std::move(*latest));
        history.for_each([&](const PracticeEventTrace& entry, const HistoryPayload& page) {
            if (entry.tSec != activation->second || entry.rootId != activation->root ||
                entry.practiceId != slot.practiceId || (entry.slotIndex && entry.slotIndex != activation->slot) ||
                !entry.amount) return;
            const auto key = "effect-" + std::to_string(result.activity.size());
            if (entry.kind == events[static_cast<std::size_t>(EventKind::stockGenerated)])
                result.activity.push_back({key, "Produced", units(*entry.amount) + " " +
                    (entry.traits ? names(state, page.view(*entry.traits)) : result.outputTraits), ""});
            else if (entry.kind == events[static_cast<std::size_t>(EventKind::chaosIncreased)])
                result.activity.push_back({key, "Generated", units(*entry.amount) + " Chaos", ""});
            else if (entry.kind == events[static_cast<std::size_t>(EventKind::populationConverted)])
                result.activity.push_back({key, "Converted", units(*entry.amount) + " residents", ""});
        });
        for (auto& receipt : receipts) result.activity.push_back(std::move(receipt));
    }
    if (blocked) result.activity.push_back(std::move(*blocked));
}

std::array<PracticeFace, 5> practiceFaces(const RuntimeState& state, const Site& site, const Region& region)
{
    std::array<PracticeFace, 5> result;
    const auto workers = stock::workers(state, site);
    const auto& slots = site.detailedState.practiceSlots.slots;
    for (std::size_t i = 0; i < slots.size(); ++i) {
        if (!slots[i]) continue;
        const auto& slot = state.tables.at(slots[i]);
        const auto& def = stock::definition(state, slot.practiceId);
        auto& face = result[i];
        if (slot.allegiance == state.practiceVocabulary.player) face.allegiance = "freeAllegiance";
        else if (state.hot.civilization.remnant && slot.allegiance == state.hot.civilization.remnant->faction)
            face.allegiance = "crown";
        face.workers = workers[i].tokens;
        face.capacity = def.workerCapacity;
        face.scholar = workers[i].scholar;
        if (def.charge) {
            face.charge = state.practiceCharge[slots[i].value];
            face.threshold = stock::threshold(state, site, def, workers[i].scholar);
        }
        if (const auto card = readCard(state, region.cards[i].id, region.cards[i].quality)) {
            const auto stock = std::ranges::find(card->figures, "Stock output", &CardFigure::label);
            const auto research = std::ranges::find(card->figures, "research", &CardFigure::icon);
            if (stock != card->figures.end() || region.cards[i].stock) {
                face.outputIcon = stock != card->figures.end() ? stock->icon : "stock";
                if (region.cards[i].stock) face.outputValue = units(*region.cards[i].stock);
            } else if (research != card->figures.end()) {
                face.outputIcon = research->icon;
                face.outputValue = research->value;
            }
            const auto cycle = std::ranges::find(card->figures, "activation", &CardFigure::icon);
            face.activation = cycle == card->figures.end() ? card->trigger : cycle->value;
        }
        if (auto piece = readPieceFace(state, region.cards[i].id, region.cards[i].quality)) {
            const auto index = slots[i];
            piece->stock = state.practiceStock[index.value].value_or(0);
            if (piece->stockCapacity > 0)
                piece->stockCapacity = stock::stock_capacity(state, site, index, workers[i].scholar);
            piece->workers = workers[i].tokens;
            if (piece->producesStock || piece->category == "influence" || def.charge)
                piece->workerMultiplier = std::round((1 + workers[i].effective * piece->workerBonus) * 100) / 100;
            if (def.charge) {
                piece->charge = face.charge;
                piece->chargeThreshold = face.threshold;
                piece->fill = std::min(1.0, face.charge / std::max(1.0, face.threshold));
            }
            if (piece->category == "influence")
                piece->allegiance = face.allegiance == "crown" ? "crown" : "player";
            if (piece->producesStock) {
                const auto support = readPracticeSupport(state, site, i, workers[i].scholar);
                face.multipliers = std::pair{support.output, support.capacity};
            }
            face.piece = std::move(piece);
        }
    }

    if (!site.detailedState.practiceActivationTrace || state.hot.tSec == 0) return result;
    using sim::practice::EventKind;
    const auto kind = [&](EventKind value) { return state.practiceVocabulary.events[static_cast<std::size_t>(value)]; };
    const auto& history = state.histories.at(site.detailedState.practiceActivationTrace->row);
    history.for_each([&](const PracticeEventTrace& event, const HistoryPayload&) {
        if (event.tSec != state.hot.tSec || !event.slotIndex || *event.slotIndex < 0 || *event.slotIndex >= slots.size()) return;
        const auto i = static_cast<std::size_t>(*event.slotIndex);
        if (!slots[i]) return;
        const auto& slot = state.tables.at(slots[i]);
        if (event.instanceId.has_key() && event.instanceId.value() && event.instanceId.value() != slot.instanceId) return;
        if (event.targetPracticeId != slot.practiceId && event.practiceId != slot.practiceId) return;
        auto& face = result[i];
        if (event.kind == kind(EventKind::activated) || event.kind == kind(EventKind::discharged)) {
            face.effects |= faceActivation;
            if (face.outputIcon == "research") face.effects |= faceResearch;
        } else if (event.kind == kind(EventKind::stockGenerated)) face.effects |= faceStock;
        else if (event.kind == kind(EventKind::populationConverted)) face.effects |= faceAllegiance;
        else if (event.kind == kind(EventKind::chargeGained)) face.effects |= faceCharge;
    });
    return result;
}

PracticeReading readSettlementPractice(const RuntimeState& state, const Site& site, Index<PracticeSlot> index)
{
    PracticeReading result;
    const auto& slot = state.tables.at(index);
    const auto& def = stock::definition(state, slot.practiceId);
    const auto& tables = state.compiledContent->tables;
    const auto assignment = stock::workers(state, site)[slot.slot];
    result.workers = assignment.tokens;
    result.effective = assignment.effective;
    result.scholar = assignment.scholar;
    result.capacity = def.workerCapacity;
    result.category = def.category == content::Category::influence ? "Influence" :
        def.category == content::Category::resource ? "Resource" : "";
    result.stock = state.practiceStock[index.value];
    if (result.stock) {
        result.stockCapacity = stock::stock_capacity(state, site, index, assignment.scholar);
        auto support = readPracticeSupport(state, site, slot.slot, assignment.scholar);
        result.outputMultiplier = support.output;
        result.capacityMultiplier = support.capacity;
        result.multiplierSources = std::move(support.sources);
    }
    result.outputTraits = names(state, tables.view(def.stockTraits));
    result.chargeMode = def.charge.has_value();
    if (result.chargeMode) {
        result.charge = state.practiceCharge[index.value];
        result.threshold = stock::threshold(state, site, def, assignment.scholar);
        result.chargeGain = stock::charge_gain(state, site, def, assignment);
        const auto& definitions = state.content->config.gamepieces.practices;
        const auto it = std::ranges::find(definitions, state.name(slot.practiceId),
            &sim::browser::GamepiecesPractices::value_type::first);
        if (it != definitions.end() && it->second.charge) {
            result.trigger = it->second.charge->triggerText;
            result.discharge = it->second.charge->dischargeText;
        }
    } else {
        const auto label = [&](content::Activation activation) {
            return title(state.name(state.practiceVocabulary.activations[static_cast<std::size_t>(activation)]));
        };
        result.schedule = label(def.activation.type);
        if (def.activation.seasonKeys) {
            result.schedule.clear();
            for (const auto season : tables.view(*def.activation.seasonKeys)) {
                if (!result.schedule.empty()) result.schedule += " / ";
                result.schedule += title(state.name(state.practiceVocabulary.seasons[static_cast<std::size_t>(season)]));
            }
        }
        if (def.activation.also) for (const auto activation : tables.view(*def.activation.also))
            result.schedule += " / " + label(activation);
        if (def.activation.stage == content::Stage::afterMeals) result.schedule += " · After meals";
        if (def.activation.stage == content::Stage::preRouting) result.schedule += " · Before routing";
        if (def.activation.stage == content::Stage::postRouting) result.schedule += " · After routing";
        if (def.cadenceMoons) result.schedule += " · Every " + units(*def.cadenceMoons) + " Moons";
    }
    const auto addCosts = [&](auto range, const char* label) {
        for (const auto& entry : tables.view(range))
            result.inputs.push_back({"input-" + std::to_string(result.inputs.size()), label, cost(state, entry), ""});
    };
    addCosts(def.require_, "Requires");
    addCosts(def.consume, "Consumes");
    const auto plan = sim::practice::plan_stock(state, site, tables.view(def.consume), tables.view(def.require_),
        &slot, assignment.scholar, false);
    for (const auto& provider : plan.providers) {
        const auto& receipt = provider.receipt.record;
        auto label = title(state.name(receipt.kind));
        if (provider.paymentFor) label = "Market payment";
        auto detail = providerName(state, receipt);
        if (receipt.unitPrice) detail += " · " + units(*receipt.unitPrice) + " Currency each";
        if (!provider.receipt.substitution.empty())
            detail += " · substitutes for " + names(state, provider.receipt.substitution);
        result.providers.push_back({"provider-" + std::to_string(result.providers.size()), std::move(label),
            units(receipt.amount) + " " + names(state, provider.receipt.traits), std::move(detail)});
    }
    result.status = {"status", "Status", "Scheduled", ""};
    if (!stock::eligible(state, site, result.chargeMode)) {
        result.status.value = "Inactive";
        result.status.detail = "This settlement cannot run this Practice at the displayed second.";
    } else if (!plan.ok && plan.missing) {
        result.status.value = "Inputs short";
        result.status.detail = "Missing " + units(plan.missing->amount) + " " + names(state, plan.missing->traits);
        result.status.warning = true;
    } else if (def.scholarRequired.value_or(false) && !result.scholar) {
        result.status.value = "Needs a Scholar";
        result.status.warning = true;
    } else if (result.chargeMode) {
        result.status.value = result.charge < result.threshold ? "Gathering Charge" : "Threshold met";
        result.status.detail = result.charge < result.threshold ? result.trigger : "Checks its recipe on a Discharge opportunity.";
    } else {
        result.status.detail = result.schedule;
    }
    trace(state, site, slot, result);
    return result;
}

StructureReading readSettlementStructures(const RuntimeState& state, const Site& site)
{
    StructureReading result;
    if (site.neutral) return result;
    const auto& board = site.detailedState.structureSlots;
    result.capacity = stock::region_at(state, site.regionId).structureCapacity;
    for (const auto cell : state.tables.view(board.footprint)) result.occupied += static_cast<bool>(cell);
    const auto& definitions = state.content->config.gamepieces.structures;
    const auto& tables = state.compiledContent->tables;
    // The authored reading describes the qualifying Practices and special
    // conditions. Labels below expose the individual modifier entries.
    constexpr std::array labels{"Occupation", "Output multiplier", "Stock capacity multiplier", "Local defense",
        "Network garrison", "Garrison upkeep", "Output", "Candidate history", "Charge gain",
        "Charge threshold reduction", "Stock substitution", "Support", "Defense", "Defense multiplier", "Retinue Force",
        "Loss defense", "Currency wildcard", "Input consumption reduction", "Effect bonus", "Flexible provider",
        "Scaling cap", "Preview", "Loss resistance", "Stock defense", "Network support", "Stock support", "Evacuation share"};
    for (const auto& cell : state.tables.view(board.origins)) {
        Building b{cell.origin, cell.width, std::string(state.name(cell.structureId))};
        const auto authored = std::ranges::find(definitions, b.id, &sim::browser::GamepiecesStructures::value_type::first);
        b.name = authored == definitions.end() ? b.id : authored->second.label;
        if (authored != definitions.end()) b.rule = authored->second.ui.rule;
        const auto& def = stock::definition(state, cell.structureId);
        constexpr std::array tiers{"bronze", "silver", "gold", "diamond"};
        b.tier = tiers[static_cast<std::size_t>(std::clamp(
            static_cast<double>(def.minimumQuality) + cell.qualityBonus.value_or(0), 0.0, 3.0))];
        b.status = "Built";
        if (cell.construction) {
            b.status = "Under construction";
            b.completedCycles = cell.construction->completedCycles;
            b.cycles = def.construction.cycles;
            if (const auto card = readCard(state, b.id, b.tier))
                for (const auto& input : card->inputs)
                    if (input.label == "Per cycle") b.recipe.push_back(input);
            b.details.push_back({"construction", "Construction cycles",
                demand(cell.construction->completedCycles, def.construction.cycles), "", false,
                cell.construction->completedCycles / std::max(1., def.construction.cycles)});
            for (const auto& input : tables.view(def.construction.consume))
                b.details.push_back({"build-" + std::to_string(b.details.size()), "Per cycle", cost(state, input), ""});
        } else if (cell.upkeepActive == false) {
            b.status = "Upkeep missed";
            b.warning = true;
        }
        if (def.housing) b.details.push_back({"housing", "Base housing", units(*def.housing), ""});
        if (cell.qualityBonus) b.details.push_back({"quality", "Quality bonus", "+" + units(*cell.qualityBonus), ""});
        if (def.mealExtra && *def.mealExtra != 0)
            b.details.push_back({"meals", "Extra meal demand", units(*def.mealExtra) + " Edible", ""});
        if (def.specialistGate && *def.specialistGate > 0)
            b.details.push_back({"gate", "Specialists required", units(*def.specialistGate) +
                (def.pool == content::Pool::scholar ? " Scholars" : " Warriors"), ""});
        if (def.modifiers) for (const auto& mod : tables.view(*def.modifiers)) {
            const std::string label = labels.at(static_cast<std::size_t>(mod.kind));
            std::string value = mod.amount ? units(*mod.amount) : "Enabled by this building";
            if (mod.from && mod.to) value = std::string(state.name(*mod.from)) + " for " + std::string(state.name(*mod.to));
            if (mod.arms) value += " · " + units(*mod.arms) + " Arms";
            if (mod.warriors) value += " · " + units(*mod.warriors) + " Warriors";
            b.details.push_back({"mod-" + std::to_string(b.details.size()), label, value, mod.query ? "Conditional base modifier" : "Base modifier"});
        }
        if (def.upkeep) for (const auto& input : tables.view(def.upkeep->consume)) {
            const auto timing = authored != definitions.end() && authored->second.upkeep ?
                title(authored->second.upkeep->activation) : "Scheduled";
            b.details.push_back({"upkeep-" + std::to_string(b.details.size()), "Upkeep", cost(state, input),
                timing + (def.upkeep->disables ? " · missed upkeep suspends modifiers" : "")});
        }
        if (auto piece = readPieceFace(state, b.id, {}, cell.qualityBonus.value_or(0))) {
            piece->completedCycles = b.completedCycles;
            piece->inactive = cell.construction.has_value() || cell.upkeepActive == false;
            b.face = std::move(*piece);
        }
                result.buildings.push_back(std::move(b));
    }
    return result;
}

}

PracticeSupport readPracticeSupport(const RuntimeState& state, const Site& site, std::size_t slot,
    bool scholar, std::optional<std::span<const sim::runtime::StructureCell>> board)
{
    const auto& row = state.tables.at(site.detailedState.practiceSlots.slots[slot]);
    const auto& def = stock::definition(state, row.practiceId);
    PracticeSupport result;
    const auto add = [&](content::ModifierKind kind, std::string_view label) {
        const auto value = sim::practice::read_stock_multiplier(state, site, def, kind, scholar, board);
        for (const auto& source : value.sources) {
            std::string name(source.source);
            if (source.structure) {
                const auto id = state.name(source.structure);
                const auto& defs = state.content->config.gamepieces.structures;
                const auto found = std::ranges::find(defs, id, &sim::browser::GamepiecesStructures::value_type::first);
                name = found == defs.end() ? std::string(id) : found->second.label;
            }
            result.sources.push_back({{}, name, (source.amount >= 0 ? "+" : "") + units(source.amount), std::string(label)});
        }
        return value.factor;
    };
    result.output = add(content::ModifierKind::outputMultiplier, "Output multiplier");
    result.capacity = add(content::ModifierKind::capacity, "Capacity multiplier");
    return result;
}

SettlementReading readSettlement(const RuntimeState& state, const Region& region,
    SettlementTab tab, std::optional<std::size_t> slot, std::string_view stockDetail)
{
    SettlementReading result;
    const auto key = state.find_id<RegionId>(region.id);
    if (!key || key.value >= state.indexes.sitesByRegion.size()) return result;
    const auto* detailed = sim::settlement::detailed_site(state, key);
    if (!detailed) return result;
    const auto& site = *detailed;
    if (region.stage && (tab == SettlementTab::overview || tab == SettlementTab::board)) {
        namespace regional = sim::regional;
        const auto& stage = state.regionalStages->regions[key.value];
        const auto rank = static_cast<unsigned>(stage.stage) + 1;
        auto& advance = result.advance.emplace();
        if (rank < regional::settings.size()) {
            const auto& next = regional::settings[rank];
            const auto& goal = developmentSteps()[rank];
            advance.next = next.name;
            advance.benefits = "Practice slot " + units(goal.slots) + " · " + goal.tier + " offers · Capacity " + units(goal.cap);
            advance.threshold = next.threshold;
            advance.streak = stage.needStreak;
            advance.moons = regional::advance_moons;
            const bool held = region.holder == Holder::player;
            const auto& reachable = stock::stock_sources(state, site, !held, {}, true);
            for (const auto need : next.needs) {
                const auto i = static_cast<unsigned>(need);
                const auto& supply = stage.lastNeeds[i];
                const bool meal = need == regional::Need::edible;
                const auto amount = meal ? 1u : next.needAmount;
                const auto trait = state.find_id<TraitId>(regional::need_names[i]);
                auto suppliers = supply.sources;
                if (suppliers.empty()) {
                    for (const auto& source : reachable)
                        if ((meal || !source.priced) && stock::has(source.traits, trait) &&
                            std::ranges::find(suppliers, source.region) == suppliers.end())
                            suppliers.push_back(source.region);
                }
                const bool supplied = supply.required && supply.supplied >= amount;
                const bool available = supplied || !suppliers.empty();
                Reading reading{{}, std::string(regional::need_names[i]),
                    supplied ? "Met" : !supply.required ? "Not tested" : available ? "Short" : "Missing", {}, !supplied};
                if (!meal) {
                    if (supply.required) {
                        reading.detail = demand(supply.supplied, amount);
                        reading.value += " " + reading.detail;
                    } else reading.value = "Needs " + units(amount) + " · untested";
                }
                for (const auto supplier : suppliers) {
                    if (!reading.sources.empty()) reading.sources += ", ";
                    reading.sources += state.topology->region_name(supplier);
                }
                if (reading.sources.empty()) reading.sources = supplied ? "Source not recorded" : "No supplier";
                advance.needs.push_back(std::move(reading));
            }
        }
    }
    if (site.neutral) {
        if (tab == SettlementTab::census) result.demographics = demographics(state, region, site);
        else result.storefront = storefront(state, state.tables.at(*site.neutral));
        return result;
    }
    switch (tab) {
        case SettlementTab::board:
            result.faces = practiceFaces(state, site, region);
            result.structures = readSettlementStructures(state, site);
            [[fallthrough]];
        case SettlementTab::overview: {
            result.overview = overview(state, region, site, stockDetail);
            const auto& board = site.detailedState.structureSlots;
            const auto buildings = state.tables.view(board.origins);
            const auto underway = std::ranges::count_if(buildings, [](const auto& cell) { return cell.construction.has_value(); });
            const auto occupied = std::ranges::count_if(state.tables.view(board.footprint), [](const auto cell) {
                return static_cast<bool>(cell);
            });
            result.constructionSummary = units(buildings.size() - underway) + " built";
            if (underway) result.constructionSummary += " · " + units(underway) + " underway";
            result.constructionSummary += " · " + demand(occupied, stock::region_at(state, key).structureCapacity) + " spaces";
            for (const auto neighbor : sim::territory::roads(state, key)) {
                if (!result.roadSummary.empty()) result.roadSummary += " · ";
                result.roadSummary += state.topology->region_name(neighbor);
            }
            break;
        }
        case SettlementTab::moon: result.moon = moon(state, site); break;
        case SettlementTab::structures: result.structures = readSettlementStructures(state, site); break;
        case SettlementTab::practices: {
            result.faces = practiceFaces(state, site, region);
            const auto& slots = site.detailedState.practiceSlots.slots;
            if (slot && *slot < slots.size() && slots[*slot])
                result.practice = readSettlementPractice(state, site, slots[*slot]);
            break;
        }
        case SettlementTab::census: result.demographics = demographics(state, region, site); break;
    }
    return result;
}

}
