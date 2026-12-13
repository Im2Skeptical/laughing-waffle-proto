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

using Score = std::tuple<double, unsigned, double, double, double, double, double, double, double>;

// Estimate output from the installed dependency graph. Stock-triggered Charge
// needs a live event source in its trigger scope, even if a remote region can
// supply the resulting Stock once made.
class Production {
    struct Producer {
        RegionId region;
        const content::PracticeDefinition* card;
        bool enabled{};
    };
    const RuntimeState& state;
    std::vector<Producer> producers;

    bool reachable(RegionId from, RegionId to) const
    {
        return from == to || practice::detail::has(practice::detail::roads(state, from), to);
    }

    bool supplies(const content::PracticeDefinition& card, std::span<const TraitId> traits) const
    {
        return practice::detail::intersects(state.compiledContent->tables.view(card.stockTraits), traits);
    }

    bool produces(const content::PracticeDefinition& card) const
    {
        const auto& tables = state.compiledContent->tables;
        return std::ranges::any_of(tables.view(card.effects), [](const auto& effect) {
            return content::opcode(effect) == content::EffectOp::generateStock;
        });
    }

    bool available(RegionId region, std::span<const TraitId> traits) const
    {
        return std::ranges::any_of(producers, [&](const auto& producer) {
            return producer.enabled && reachable(region, producer.region) && supplies(*producer.card, traits);
        });
    }

    bool ready(const Producer& producer) const
    {
        using namespace content;
        const auto& card = *producer.card;
        const auto& tables = state.compiledContent->tables;
        const auto inReach = [&](const auto& input) { return available(producer.region, tables.view(input.traits)); };
        if (!std::ranges::all_of(tables.view(card.consume), inReach) ||
            !std::ranges::all_of(tables.view(card.require_), inReach)) return false;
        if (!card.charge) return true;
        return std::ranges::any_of(tables.view(card.charge->trigger.any), [&](const auto& event) {
            const auto* stock = std::get_if<TriggerClausestockGenerated>(&event);
            if (!stock) return true; // Non-Stock triggers are conditional opportunities.
            return std::ranges::any_of(producers, [&](const auto& source) {
                if (!source.enabled || (stock->traitsAny && !supplies(*source.card, tables.view(*stock->traitsAny))))
                    return false;
                const auto scope = stock->scope.value_or(TriggerScope::local);
                return scope == TriggerScope::civilization || source.region == producer.region ||
                    (scope == TriggerScope::connected && reachable(producer.region, source.region)) ||
                    (scope == TriggerScope::adjacent &&
                        practice::detail::has(state.topology->neighbors(producer.region), source.region));
            });
        });
    }

public:
    explicit Production(const RuntimeState& state) : state(state)
    {
        for (const auto id : player_sites(state)) {
            const auto& site = settlement::site_at(state, id);
            for (const auto& slot : state.tables.view(site.detailedState.practiceSlots.rows)) {
                const auto& card = practice::detail::definition(state, slot.practiceId);
                if (produces(card)) producers.push_back({site.regionId, &card});
            }
        }
        bool changed;
        do {
            changed = false;
            for (auto& producer : producers) {
                if (producer.enabled || !ready(producer)) continue;
                producer.enabled = true;
                changed = true;
            }
        } while (changed);
    }

    double progress(const Site& site, double population) const
    {
        const auto& region = state.regionalStages->regions[site.regionId.value];
        const auto rank = static_cast<unsigned>(region.stage);
        if (rank + 1 == regional::settings.size()) return rank;
        const auto& next = regional::settings[rank + 1];
        const auto& tables = state.compiledContent->tables;
        double needs = 0;
        for (const auto need : next.needs) {
            const auto i = static_cast<unsigned>(need);
            const auto trait = state.find_id<TraitId>(regional::need_names[i]);
            const auto traits = std::span(&trait, 1);
            const auto& supply = region.lastNeeds[i];
            if (supply.required && supply.supplied >= supply.required) needs += 1;
            else if (available(site.regionId, traits)) needs += .8;
            else if (std::ranges::any_of(producers, [&](const auto& producer) {
                return reachable(site.regionId, producer.region) && supplies(*producer.card, traits);
            })) needs += .3;
            else if (std::ranges::any_of(state.compiledContent->practices(), [&](const auto& entry) {
                const auto& future = entry.value;
                if (!future.charge || future.locked.value_or(false) || !supplies(future, traits) || !produces(future))
                    return false;
                return std::ranges::any_of(tables.view(future.charge->trigger.any), [&](const auto& event) {
                    const auto* stock = std::get_if<content::TriggerClausestockGenerated>(&event);
                    return stock && stock->traitsAny && std::ranges::any_of(producers, [&](const auto& feeder) {
                        return feeder.enabled && feeder.region == site.regionId &&
                            supplies(*feeder.card, tables.view(*stock->traitsAny));
                    });
                });
            })) needs += .15;
        }
        return rank + .5 * std::min(1.0, population / next.threshold) + .5 * needs / next.needs.size();
    }
};

Score score(const RuntimeState& state, double foodReliability)
{
    unsigned holdings = 0, fed = 0;
    double progress = 0, loyal = 0, population = 0, food = 0;
    const auto production = state.regionalStages ? std::optional(Production(state)) : std::nullopt;
    for (const auto id : player_sites(state)) {
        const auto& site = settlement::site_at(state, id);
        ++holdings;
        const auto& meal = site.detailedState.lastMeal;
        if (meal && state.tables.at(*meal).ratio >= 1) ++fed;
        const auto people = settlement::population_totals(state, id).byResidency;
        const auto count = double(people[0].total() + people[1].total());
        population += count;
        if (production) progress += production->progress(site, count);
        for (const auto& entry : settlement::faction_totals(state, id))
            if (entry.key == state.practiceVocabulary.player) loyal += entry.value;
        for (const auto& source : practice::detail::stock_sources(state, site, true))
            if (practice::detail::has(source.traits, state.practiceVocabulary.edible)) food += source.remaining;
    }
    return {state.hot.tSec, holdings, progress, production ? foodReliability : double(fed), loyal, population, food,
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

    bool consider(Trial trial)
    {
        if (done()) return false;
        if (!scripted()) {
            const auto begin = Clock::now();
            const auto from = trial.state.hot.tSec;
            double foodReliability = 0;
            while (trial.state.hot.tSec < deadline && advance_one_second(trial.state)) {
                if (!trial.state.regionalStages || static_cast<std::uint64_t>(trial.state.hot.tSec) % 6 != 2) continue;
                for (const auto id : settlement::detailed_sites(trial.state)) {
                    const auto& site = settlement::site_at(trial.state, id);
                    if (practice::detail::holder(trial.state, site.regionId) != trial.state.practiceVocabulary.player) continue;
                    const auto& meal = site.detailedState.lastMeal;
                    if (meal) foodReliability += trial.state.tables.at(*meal).ratio;
                }
            }
            ++forecast.alternatives;
            forecast.seconds += static_cast<std::uint64_t>(trial.state.hot.tSec - from);
            forecast.milliseconds += std::chrono::duration<double, std::milli>(Clock::now() - begin).count();
            const auto candidate = score(trial.state, foodReliability);
            if (bestScore && candidate <= *bestScore) return false;
            bestScore = candidate;
        }
        best.actions = std::move(trial.actions);
        return true;
    }
};

bool confirm(DecisionSearch& search, Trial trial, const std::string& node, std::string_view destination)
{
    const auto action = [&] {
        return trial.apply("vassalConfirmLifeNode", {{"nodeId", Value(node)},
            {"acquire", Value(Value::Object{{"destination", Value(std::string(destination))}})}});
    };
    const auto before = trial.state.indexes.currentVassal;
    if (!action()) return false;
    // Tour and Campaign can reveal an acquisition before committing any time.
    if (before && trial.state.indexes.currentVassal == before && actor(trial.state).lifeMap.currentNodeId &&
        !actor(trial.state).lifeMap.pendingResolution && current_node(trial.state).rewardAcquisition &&
        !action()) return false;
    return search.consider(std::move(trial));
}

void try_purchase(DecisionSearch& search, const Trial& from, std::optional<Trial>& next, const std::string& node,
                  const std::string& offer, Value::Object placement = {})
{
    if (search.done()) return;
    auto trial = from;
    placement.emplace_back("nodeId", Value(node));
    placement.emplace_back("offerId", Value(offer));
    if (!trial.apply("vassalPurchaseShopOffer", std::move(placement))) return;
    const auto& placed = current_node(trial.state);
    const auto& receipt = latest_bot_purchase(placed);
    if (search.free_only() && (receipt.prestigeCost > 0 || receipt.monsterPressureCost > 0 || receipt.currencyCost > 0))
        return;
    if (trial.state.regionalStages && search.policy == BotPolicy::greedy &&
        std::ranges::any_of(placed.purchasedOffers, [](const auto& purchase) { return purchase.monsterPressureCost > 0; }))
        return;
    search.best.mostExpensiveOffer = std::max(search.best.mostExpensiveOffer,
        receipt.prestigeCost + receipt.monsterPressureCost);
    if (confirm(search, trial, node, "decline")) next = std::move(trial);
}

void shop_purchases(DecisionSearch& search, const Trial& trial, std::optional<Trial>& next)
{
    const auto& state = trial.state;
    const auto& vassal = actor(state);
    const auto& node = current_node(state);
    const auto* site = settlement::detailed_site(state, vassal.locationRegionId);
    const auto board = site ? sim::vassal::read_shop_practices(state, *site, node) : sim::vassal::ShopPracticeBoard{};
    const auto full = board.capacity && board.order.size() >= board.capacity &&
        std::ranges::none_of(std::span(board.order).first(board.capacity), [](const auto& card) { return card.id.empty(); });
    const auto offers = sim::vassal::quote_shop(state, vassal, node, true);
    for (const auto& quote : offers) {
        if (search.done()) return;
        const auto& offer = quote.offer;
        search.best.mostExpensiveOffer = std::max(search.best.mostExpensiveOffer,
            quote.price.prestigeCost + quote.price.monsterPressureCost);
        if (search.free_only() && quote.price.prestigeCost > 0 && node.family != regional::court_family) continue;
        if (node.family == regional::court_family) {
            for (std::size_t slot = 0; slot < regional::mandate_slots(state); ++slot)
                try_purchase(search, trial, next, node.nodeId, offer.offerId, {{"toIndex", Value(double(slot))}});
        } else if (offer.intervention.kind == "structure" && !quote.placements.empty()) {
            for (const auto& position : quote.placements)
                try_purchase(search, trial, next, node.nodeId, offer.offerId, {{"origin", Value(double(position.origin))}});
        } else if (site && offer.intervention.kind == "practice" && offer.intervention.mode == "learn" &&
                   full) {
            for (const auto& card : std::span(board.order).first(board.capacity)) {
                if (!card.receipt.empty()) continue;
                try_purchase(search, trial, next, node.nodeId, offer.offerId, {{"replacePracticeId", Value(card.id)}});
            }
        } else {
            try_purchase(search, trial, next, node.nodeId, offer.offerId);
        }
    }
}

void shop(DecisionSearch& search, const Trial& trial)
{
    const auto& node = current_node(trial.state);
    const auto checkout = trial.state.regionalStages && search.policy == BotPolicy::greedy;
    if (!checkout) {
        std::optional<Trial> unused;
        if (!search.scripted()) confirm(search, trial, node.nodeId, "decline");
        shop_purchases(search, trial, unused);
        if (search.scripted()) confirm(search, trial, node.nodeId, "decline");
        return;
    }

    // Compare each incremental cart with confirming the current cart. The
    // legal receipt list and quotes enforce reservations and Court's limit.
    DecisionSearch local{search.policy, search.deadline, search.forecast};
    confirm(local, trial, node.nodeId, "decline");
    auto cart = trial;
    for (;;) {
        std::optional<Trial> next;
        shop_purchases(local, cart, next);
        if (!next) break;
        cart = std::move(*next);
    }
    search.best.mostExpensiveOffer = std::max(search.best.mostExpensiveOffer, local.best.mostExpensiveOffer);
    if (local.bestScore && (!search.bestScore || *local.bestScore > *search.bestScore)) {
        search.bestScore = local.bestScore;
        search.best.actions = std::move(local.best.actions);
    }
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
    const auto horizon = state.regionalStages ? regional_bot_horizon_years : bot_horizon_years;
    DecisionSearch search{policy, state.hot.tSec + horizon * yearSeconds, forecast};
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
