#include "tools/regional_bot.hpp"

#include "sim/practice/stock.hpp"
#include "sim/settlement/population.hpp"
#include "sim/step/advance_second.hpp"
#include "sim/vassal/detail.hpp"
#include "sim/vassal/presentation.hpp"

#include <chrono>
#include <tuple>

namespace waffle::tools {
namespace {

using namespace sim;
using namespace sim::runtime;
using namespace sim::vassal::detail;
using core::json::Value;
using Node = browser::LifeMapNodeState;
using Clock = std::chrono::steady_clock;

const Vassal& actor(const RuntimeState& state)
{
    return state.tables.at(state.indexes.currentVassal).value;
}

const Node& current_node(const RuntimeState& state)
{
    const auto& map = actor(state).lifeMap;
    const auto& nodes = read(state, map.nodeStates);
    return std::ranges::find(nodes, state.name(*map.currentNodeId), &browser::LifeMapNodeStates::value_type::first)->second;
}

struct Trial {
    RuntimeState state;
    std::vector<Action> actions;

    bool apply(std::string_view kind, Value::Object fields)
    {
        Action action{state.hot.tSec, std::string(kind), Value(std::move(fields))};
        if (!apply_action(state, action)) return false;
        actions.push_back(std::move(action));
        return true;
    }
};

using Score = std::tuple<double, unsigned, unsigned, unsigned, double, double, double, double, double>;

Score score(const RuntimeState& state)
{
    unsigned holdings = 0, stages = 0, fed = 0;
    double loyal = 0, population = 0, food = 0;
    for (const auto id : player_sites(state)) {
        const auto& site = settlement::site_at(state, id);
        ++holdings;
        if (state.regionalStages)
            stages += static_cast<unsigned>(state.regionalStages->regions[site.regionId.value].stage);
        const auto& meal = site.detailedState.lastMeal;
        if (meal && state.tables.at(*meal).ratio >= 1) ++fed;
        const auto people = settlement::population_totals(state, id).byResidency;
        population += double(people[0].total() + people[1].total());
        for (const auto& entry : settlement::faction_totals(state, id))
            if (entry.key == state.practiceVocabulary.player) loyal += entry.value;
        for (const auto& source : practice::detail::stock_sources(state, site, true))
            if (practice::detail::has(source.traits, state.practiceVocabulary.edible)) food += source.remaining;
    }
    return {state.hot.tSec, holdings, stages, fed, loyal, population, food,
            -state.hot.civilization.chaos.chaosPower.value_or(0), state.hot.civilization.prestige.value_or(0)};
}

struct DecisionSearch {
    BotPolicy policy;
    double deadline;
    BotForecast& forecast;
    BotDecision best;
    std::optional<Score> bestScore;

    bool scripted() const { return policy == BotPolicy::script; }
    bool free_only() const { return policy == BotPolicy::free; }
    bool done() const { return scripted() && !best.actions.empty(); }

    void consider(Trial trial)
    {
        if (done()) return;
        if (!scripted()) {
            const auto begin = Clock::now();
            const auto from = trial.state.hot.tSec;
            while (trial.state.hot.tSec < deadline && advance_one_second(trial.state)) {}
            ++forecast.alternatives;
            forecast.seconds += static_cast<std::uint64_t>(trial.state.hot.tSec - from);
            forecast.milliseconds += std::chrono::duration<double, std::milli>(Clock::now() - begin).count();
            const auto candidate = score(trial.state);
            if (bestScore && candidate <= *bestScore) return;
            bestScore = candidate;
        }
        best.actions = std::move(trial.actions);
    }
};

void confirm(DecisionSearch& search, Trial trial, const std::string& node, std::string_view destination)
{
    const auto action = [&] {
        return trial.apply("vassalConfirmLifeNode", {{"nodeId", Value(node)},
            {"acquire", Value(Value::Object{{"destination", Value(std::string(destination))}})}});
    };
    const auto before = trial.state.indexes.currentVassal;
    if (!action()) return;
    // Tour and Campaign can reveal an acquisition before committing any time.
    if (before && trial.state.indexes.currentVassal == before && actor(trial.state).lifeMap.currentNodeId &&
        !actor(trial.state).lifeMap.pendingResolution && current_node(trial.state).rewardAcquisition &&
        !action()) return;
    search.consider(std::move(trial));
}

void try_purchase(DecisionSearch& search, const Trial& from, const std::string& node,
                  const std::string& offer, Value::Object placement = {})
{
    if (search.done()) return;
    auto trial = from;
    placement.emplace_back("nodeId", Value(node));
    placement.emplace_back("offerId", Value(offer));
    if (!trial.apply("vassalPurchaseShopOffer", std::move(placement))) return;
    const auto& receipt = current_node(trial.state).purchasedOffers.back();
    if (search.free_only() && (receipt.prestigeCost > 0 || receipt.monsterPressureCost > 0 || receipt.currencyCost > 0))
        return;
    search.best.mostExpensiveOffer = std::max(search.best.mostExpensiveOffer,
        receipt.prestigeCost + receipt.monsterPressureCost);
    confirm(search, std::move(trial), node, "decline");
}

void shop(DecisionSearch& search, const Trial& trial)
{
    const auto& state = trial.state;
    const auto& vassal = actor(state);
    const auto& node = current_node(state);
    // During a checkout, one staged purchase is sufficient to compare the
    // offered interventions independently. Confirming without a buy is legal.
    if (!search.scripted()) confirm(search, trial, node.nodeId, "decline");
    const auto* site = settlement::detailed_site(state, vassal.locationRegionId);
    const auto offers = sim::vassal::quote_shop(state, vassal, node, true);
    for (const auto& quote : offers) {
        if (search.done()) return;
        const auto& offer = quote.offer;
        search.best.mostExpensiveOffer = std::max(search.best.mostExpensiveOffer,
            quote.price.prestigeCost + quote.price.monsterPressureCost);
        if (search.free_only() && quote.price.prestigeCost > 0 && node.family != regional::court_family) continue;
        if (node.family == regional::court_family) {
            for (std::size_t slot = 0; slot < regional::mandate_slots(state); ++slot)
                try_purchase(search, trial, node.nodeId, offer.offerId, {{"toIndex", Value(double(slot))}});
        } else if (offer.intervention.kind == "structure" && !quote.placements.empty()) {
            for (const auto& position : quote.placements)
                try_purchase(search, trial, node.nodeId, offer.offerId, {{"origin", Value(double(position.origin))}});
        } else if (site && offer.intervention.kind == "practice" && offer.intervention.mode == "learn" &&
                   site->detailedState.practiceSlots.rows.size() >= site->detailedState.unlockedPracticeSlots) {
            for (const auto index : site->detailedState.practiceSlots.slots) {
                if (!index) continue;
                try_purchase(search, trial, node.nodeId, offer.offerId,
                    {{"replacePracticeId", Value(std::string(state.name(state.tables.at(index).practiceId)))}});
            }
        } else {
            try_purchase(search, trial, node.nodeId, offer.offerId);
        }
    }
    if (search.scripted()) confirm(search, trial, node.nodeId, "decline");
}

void options(DecisionSearch& search, const Trial& trial, bool campaignModes = true)
{
    const auto& state = trial.state;
    const auto& vassal = actor(state);
    const auto& node = current_node(state);
    if (node.shopSelection.has_key() && node.shopSelection.value() && !node.shopSelection.value()->selectedTag) {
        for (const auto& specialty : node.shopSelection.value()->choices) {
            if (search.done()) break;
            auto branch = trial;
            if (specialty.enabled && branch.apply("vassalSelectLifeOption",
                {{"nodeId", Value(node.nodeId)}, {"optionId", Value(specialty.id)}})) shop(search, branch);
        }
        return;
    }
    if (node.contentMode == "shop") {
        shop(search, trial);
        return;
    }
    if (node.rewardAcquisition) {
        for (const auto destination : {"equip", "carry", "decline"})
            if (!search.done()) confirm(search, trial, node.nodeId, destination);
        return;
    }
    for (const auto& option : node.options) {
        if (search.done()) return;
        const auto price = sim::vassal::quote_choice(state, vassal, node, option);
        search.best.mostExpensiveOffer = std::max(search.best.mostExpensiveOffer, price.prestige + price.pressure);
        if (search.free_only() && (price.prestige > 0 || price.pressure > 0)) continue;
        auto branch = trial;
        if (!branch.apply("vassalSelectLifeOption", {{"nodeId", Value(node.nodeId)}, {"optionId", Value(option.id)}}))
            continue;
        if (node.family == "relic" || (option.randomReward.has_key() && option.randomReward.value())) {
            for (const auto destination : {"equip", "carry", "decline"})
                if (!search.done()) confirm(search, branch, node.nodeId, destination);
        } else confirm(search, std::move(branch), node.nodeId, "decline");
    }
    if (node.family != "campaign" || !campaignModes) return;
    for (const auto mode : {"campaign-mode:duel", "campaign-mode:quest"}) {
        if (search.done()) break;
        auto branch = trial;
        if (branch.apply("vassalSelectLifeOption", {{"nodeId", Value(node.nodeId)}, {"optionId", Value(mode)}}))
            options(search, branch, false);
    }
}

}

BotDecision choose_bot_actions(const sim::RuntimeState& state, BotPolicy policy,
                               double yearSeconds, BotForecast& forecast)
{
    const auto& civ = state.hot.civilization;
    const auto& lineage = civ.vassalLineage;
    DecisionSearch search{policy, state.hot.tSec + bot_horizon_years * yearSeconds, forecast};
    const auto single = [&](std::string_view kind, Value::Object fields) {
        auto trial = Trial{state};
        if (trial.apply(kind, std::move(fields))) search.consider(std::move(trial));
    };
    if (lineage.pendingVaultOverflow) {
        Value::Array keep;
        const auto count = read(state, civ.heirloomVault).size();
        for (const auto& item : read(state, *lineage.pendingVaultOverflow)) {
            if (keep.size() == count) break;
            keep.emplace_back(item.instanceId);
        }
        single("vassalResolveVaultOverflow", {{"keepInstanceIds", Value(std::move(keep))}});
    } else if (!state.indexes.currentVassal) {
        const auto& candidates = read(state, lineage.pendingCandidates);
        for (std::size_t i = 0; i < candidates.size() && !search.done(); ++i)
            single("settlementSelectVassal", {{"candidateIndex", Value(double(i))}});
    } else {
        const auto& vassal = actor(state);
        const auto& map = vassal.lifeMap;
        const auto& levels = read(state, vassal.developmentChoiceQueue);
        const auto commissions = state.tables.view(vassal.commissionOffers.value_or(Range<CommissionOffer>{}));
        if (map.pendingResolution) return {};
        if (lineage.pendingHeirloomLoadout) {
            Value::Array equipped;
            for (const auto& item : read(state, civ.heirloomVault)) {
                if (equipped.size() == read(state, vassal.heirlooms).equipped.size()) break;
                if (item) equipped.emplace_back(item->instanceId);
            }
            single("vassalConfirmHeirloomLoadout", {{"equippedInstanceIds", Value(std::move(equipped))}});
        } else if (!commissions.empty()) {
            for (const auto& offer : commissions) {
                if (search.done()) break;
                single("vassalChooseCommission", {{"offerId", Value(std::string(state.name(offer.offerId)))}});
            }
        } else if (!levels.empty()) {
            for (const auto& stat : levels.front().offeredStatIds) {
                if (search.done()) break;
                single("vassalChooseDevelopmentStat", {{"choiceId", Value(levels.front().choiceId)}, {"statId", Value(stat)}});
            }
        } else if (map.currentNodeId) {
            options(search, Trial{state});
        } else {
            for (const auto& node : read(state, map.availableNodeIds)) {
                if (search.done()) break;
                auto branch = Trial{state};
                if (branch.apply("vassalEnterLifeNode", {{"nodeId", Value(node)}})) options(search, branch);
            }
        }
    }
    return std::move(search.best);
}

}
