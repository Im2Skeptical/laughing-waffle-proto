#include "tools/regional_bot.hpp"
#include "tools/regional_bot_losses.hpp"

#include "sim/practice/stock.hpp"
#include "sim/settlement/mandates.hpp"
#include "sim/settlement/population.hpp"
#include "sim/stages/housing.hpp"
#include "sim/step/stages.hpp"
#include "sim/vassal/detail.hpp"
#include "sim/vassal/presentation.hpp"

#include <chrono>
#include <map>
#include <set>

namespace waffle::tools {
namespace {

using namespace sim;
using namespace sim::runtime;
using core::json::Value;
using Clock = std::chrono::steady_clock;
namespace regional = sim::regional;

std::string stage_name(regional::Stage stage) { return std::string(regional::settings_for(stage).name); }

double held(const RuntimeState& state) { return state.hot.civilization.prestige.value_or(0); }
double gross(const RuntimeState& state) { return state.hot.civilization.treasury->grossIncome; }

bool terminal(const RuntimeState& state) { return state.hot.runStatus && state.hot.runStatus->complete; }

std::uint64_t population(const RuntimeState& state, SiteId site)
{
    const auto& people = settlement::population_totals(state, site).byResidency;
    return people[0].total() + people[1].total();
}

std::vector<std::string_view> unavailable_needs(const RuntimeState& state, const Site& site)
{
    const auto rank = static_cast<unsigned>(state.regionalStages->regions[site.regionId.value].stage);
    if (rank + 1 == regional::settings.size()) return {};
    std::array<bool, regional::need_names.size()> producible{};
    const auto& definitions = *state.compiledContent;
    const auto& regions = state.tables.view(state.hot.world.regions);
    const auto add = [&](const Site& provider) {
        for (const auto& slot : state.tables.view(provider.detailedState.practiceSlots.rows)) {
            const auto& card = practice::detail::definition(state, slot.practiceId);
            if (!std::ranges::any_of(definitions.tables.view(card.effects), [](const auto& effect) {
                    return content::opcode(effect) == content::EffectOp::generateStock;
                })) continue;
            for (std::size_t i = 0; i < producible.size(); ++i) {
                const auto trait = state.find_id<TraitId>(regional::need_names[i]);
                producible[i] |= practice::detail::has(definitions.tables.view(card.stockTraits), trait);
            }
        }
    };
    add(site);
    if (!(site.detailedState.control && site.detailedState.control->unrest)) {
        const auto roads = practice::detail::roads(state, site.regionId);
        for (const auto neighbor : state.topology->neighbors(site.regionId)) {
            if (!practice::detail::has(roads, neighbor) || regions[neighbor.value].controller != state.practiceVocabulary.player)
                continue;
            if (const auto* provider = settlement::detailed_site(state, neighbor); provider && !provider->neutral) add(*provider);
        }
    }
    std::vector<std::string_view> result;
    for (const auto need : regional::settings[rank + 1].needs) {
        const auto i = static_cast<unsigned>(need);
        if (!producible[i]) result.push_back(regional::need_names[i]);
    }
    return result;
}

struct Boundary {
    Index<Entry<VassalId, Vassal>> vassal;
    double held{}, gross{}, commissions{}, commissionAward{};
    std::size_t completed{};
    std::optional<browser::VassalHeirlooms> completingLoadout;
};

struct Report {
    RuntimeState& state;
    HoldingLosses losses;
    using Cards = std::map<std::string, double>;
    struct Production {
        Cards cards;
        std::set<std::string> trailCapacityStructures;
        double total{}, trailSlotCapacity{};
    };
    struct Year {
        double node{}, territory{}, mandate{}, commission{}, other{}, spent{};
        unsigned nodes{};
    } year;
    Value::Array actions, purchases, years, deaths;
    std::map<std::string, double> mandates;
    std::map<RegionId, Production> edible;
    Value peakEdible, peakTrail;
    std::array<std::optional<double>, regional::settings.size()> firstStage{};
    std::array<std::set<RegionId>, regional::settings.size()> reached;
    std::uint64_t regionMoons{}, capMoons{}, blockedCapMoons{}, unresolvedDecisionSeconds{};
    unsigned nodes{};
    double highestOffer{}, peak{}, trailPeak{}, firstSecond{};
    Boundary tick;
    EventKindId generated = state.find_id<EventKindId>("stockGenerated");
    double yearSeconds, moonSeconds;

    Report(RuntimeState& state, double yearSeconds, double moonSeconds)
        : state(state), losses(state), yearSeconds(yearSeconds), moonSeconds(moonSeconds) {}

    Boundary snapshot(bool mayConfirm = false) const
    {
        Boundary result{state.indexes.currentVassal, held(state), gross(state)};
        if (result.vassal) {
            const auto& vassal = state.tables.at(result.vassal).value;
            result.completed = state.histories.at(vassal.lifeMap.completedNodeIds.row).size();
            result.commissions = vassal.completedCommissions.value_or(0);
            if (vassal.commission.has_key() && vassal.commission.value())
                result.commissionAward = vassal.commission.value()->prestige;
            const auto& pending = vassal.lifeMap.pendingResolution;
            if (mayConfirm || (pending && pending->resolveSec <= state.hot.tSec)) {
                const auto& loadout = vassal::detail::read(state, vassal.heirlooms);
                if (std::ranges::any_of(loadout.equipped, [](const auto& item) { return item.has_value(); }))
                    result.completingLoadout = loadout;
            }
        }
        return result;
    }

    void boundary(const Boundary& before, double mandate = 0)
    {
        const auto earned = gross(state) - before.gross;
        const auto multiplier = state.regionalStages && state.regionalStages->tripledOutput == regional::Output::prestige ? 3 : 1;
        double nodeGains = 0, territory = 0, commission = 0;
        if (before.vassal) {
            const auto& actor = state.tables.at(before.vassal).value;
            const auto& completed = state.histories.at(actor.lifeMap.completedNodeIds.row);
            if (completed.size() > before.completed) {
                const auto last = state.name(completed.at(completed.size() - 1));
                const auto& statuses = vassal::detail::read(state, actor.lifeMap.nodeStates);
                const auto status = std::ranges::find(statuses, last, &browser::LifeMapNodeStates::value_type::first);
                auto gains = vassal::resolution_gains(state, actor, status->second.family);
                if (actor.endedReason && before.completingLoadout) {
                    // Inheritance cleared the loadout after the node paid.
                    auto credited = state;
                    vassal::detail::replace(credited, actor.heirlooms, *before.completingLoadout);
                    gains = vassal::resolution_gains(credited, actor, status->second.family);
                }
                nodeGains = gains.prestige * multiplier;
                territory = gains.territoryPrestige * multiplier;
                ++year.nodes;
                ++nodes;
            }
            if (actor.completedCommissions.value_or(0) > before.commissions)
                commission = std::floor(before.commissionAward) * multiplier;
            if (actor.endedReason && state.indexes.currentVassal != before.vassal) {
                if (actor.isDead) {
                    deaths.emplace_back(Value::Object{{"second", Value(state.hot.tSec)},
                        {"vassalId", Value(std::string(state.name(actor.vassalId)))},
                        {"reason", Value(std::string(state.name(*actor.deathCause)))},
                        {"prestigeHeld", Value(held(state))}, {"mostExpensiveOffer", Value(highestOffer)}});
                }
                highestOffer = 0;
            }
        }
        year.node += nodeGains - territory;
        year.territory += territory;
        year.mandate += mandate;
        year.commission += commission;
        year.other += earned - mandate - nodeGains - commission;
        year.spent += before.held + earned - held(state);
    }

    static void observe(void* context, sim::Stage stage, bool entering)
    {
        auto& report = *static_cast<Report*>(context);
        if (!entering) report.losses.sample();
        if (stage != sim::Stage::faith && stage != sim::Stage::vassal_check) return;
        if (entering) {
            report.tick = report.snapshot();
            return;
        }
        double paid = 0;
        if (stage == sim::Stage::faith && report.state.regionalStages) {
            const auto& data = *report.state.regionalStages;
            for (std::size_t i = 0; i < data.realmBoard.size(); ++i) {
                if (!data.realmBoard[i]) continue;
                const auto& def = regional::mandate_definition(report.state, *data.realmBoard[i]);
                const auto income = double(data.lastMandateIncome[i]);
                report.mandates[std::string(def.id)] += income;
                paid += income;
            }
        }
        report.boundary(report.tick, paid);
    }

    void collect_edible(double second, double firstEvent)
    {
        for (const auto id : settlement::detailed_sites(state)) {
            const auto& site = settlement::site_at(state, id);
            if (!site.detailedState.practiceActivationTrace) continue;
            const auto& trace = state.histories.at(site.detailedState.practiceActivationTrace->row);
            for (auto i = trace.size(); i > 0; --i) {
                const auto event = trace.at(i - 1);
                if (event.tSec != second) break;
                if (event.kind != generated || !event.practiceId || !event.amount ||
                    event.id.value_or(0) < firstEvent || !event.controller.has_key() ||
                    event.controller.value() != state.practiceVocabulary.player) continue;
                const auto& def = practice::detail::definition(state, *event.practiceId);
                if (!practice::detail::has(state.compiledContent->tables.view(def.stockTraits), state.practiceVocabulary.edible))
                    continue;
                auto& produced = edible[site.regionId];
                const auto card = state.name(*event.practiceId);
                produced.cards[std::string(card)] += *event.amount;
                produced.total += *event.amount;
                if (card != "trailProvisioning" || !event.slotIndex) continue;
                const auto& board = site.detailedState.practiceSlots.slots;
                const auto index = static_cast<std::size_t>(*event.slotIndex);
                if (index >= board.size() || !board[index] || state.tables.at(board[index]).practiceId != *event.practiceId)
                    continue;
                const auto scholar = event.scholarStaffed.value_or(false);
                produced.trailSlotCapacity = std::max(produced.trailSlotCapacity,
                    practice::detail::stock_capacity(state, site, board[index], scholar));
                const auto modifiers = practice::read_stock_multiplier(state, site, def, content::ModifierKind::capacity, scholar);
                for (const auto& source : modifiers.sources)
                    if (source.structure && source.amount > 0)
                        produced.trailCapacityStructures.emplace(state.name(source.structure));
            }
        }
    }

    void observe_regions()
    {
        if (!state.regionalStages) return;
        for (const auto id : vassal::detail::player_sites(state)) {
            const auto region = settlement::site_at(state, id).regionId;
            const auto stage = static_cast<unsigned>(state.regionalStages->regions[region.value].stage);
            if (!firstStage[stage]) firstStage[stage] = state.hot.tSec / yearSeconds;
            for (unsigned i = 0; i <= stage; ++i) reached[i].insert(region);
        }
    }

    void close_moon(double second, bool complete)
    {
        const auto make_peak = [&](RegionId region, const Production& production) {
            Value::Object cards;
            for (const auto& [card, amount] : production.cards) cards.emplace_back(card, Value(amount));
            return Value(Value::Object{{"region", Value(std::string(state.name(region)))}, {"second", Value(second)},
                {"moon", Value(std::floor((second - 1) / moonSeconds))}, {"complete", Value(complete)},
                {"amount", Value(production.total)}, {"cards", Value(std::move(cards))}});
        };
        for (const auto& [region, production] : edible) {
            if (production.total > peak) {
                peak = production.total;
                peakEdible = make_peak(region, production);
            }
            const auto trail = production.cards.find("trailProvisioning");
            if (trail != production.cards.end() && trail->second > trailPeak) {
                trailPeak = trail->second;
                peakTrail = make_peak(region, production);
                peakTrail.set("trailAmount", Value(trailPeak));
                peakTrail.set("maxTrailSlotCapacity", Value(production.trailSlotCapacity));
                Value::Array structures;
                for (const auto& structure : production.trailCapacityStructures) structures.emplace_back(structure);
                peakTrail.set("trailCapacityStructures", Value(std::move(structures)));
            }
        }
        edible.clear();
        if (!complete) return;
        for (const auto id : vassal::detail::player_sites(state)) {
            const auto& site = settlement::site_at(state, id);
            const auto cap = state.regionalStages
                ? regional::settings_for(state.regionalStages->regions[site.regionId.value].stage).cap
                : stages::housing_capacity(state, site);
            ++regionMoons;
            if (population(state, id) >= cap) {
                ++capMoons;
                if (state.regionalStages && !unavailable_needs(state, site).empty()) ++blockedCapMoons;
            }
        }
    }

    Value region_rows() const
    {
        const auto extension = state.regionalStages ? regional::export_extension(state) : Value{};
        Value::Object rows;
        for (const auto id : vassal::detail::player_sites(state)) {
            const auto& site = settlement::site_at(state, id);
            const auto name = state.name(site.regionId);
            auto row = state.regionalStages ? *extension.find("regions")->find(name) : Value(Value::Object{
                {"stage", Value{}}, {"lastNeeds", Value(Value::Object{})}});
            const auto cap = state.regionalStages
                ? regional::settings_for(state.regionalStages->regions[site.regionId.value].stage).cap
                : stages::housing_capacity(state, site);
            row.set("population", Value(double(population(state, id))));
            row.set("cap", Value(double(cap)));
            for (const auto& entry : settlement::faction_totals(state, id))
                if (entry.key == state.practiceVocabulary.player) row.set("loyal", Value(entry.value));
            if (state.regionalStages) {
                Value::Array needs;
                for (const auto need : unavailable_needs(state, site)) needs.emplace_back(std::string(need));
                row.set("unproducibleNextNeeds", Value(std::move(needs)));
            }
            rows.emplace_back(std::string(name), std::move(row));
        }
        return Value(std::move(rows));
    }

    void observe_purchase(const Action& action)
    {
        if (action.kind != "vassalPurchaseShopOffer") return;
        const auto& vassal = state.tables.at(state.indexes.currentVassal).value;
        const auto& nodes = vassal::detail::read(state, vassal.lifeMap.nodeStates);
        const auto& nodeId = action.payload.find("nodeId")->as_string();
        const auto node = std::ranges::find(nodes, nodeId, &browser::LifeMapNodeStates::value_type::first);
        if (node == nodes.end()) throw std::logic_error("bot purchase missing staged node " + nodeId);
        const auto& offerId = action.payload.find("offerId")->as_string();
        const auto& receipt = latest_bot_purchase(node->second);
        purchases.emplace_back(Value::Object{{"second", Value(action.tSec)},
            {"region", Value(std::string(state.name(vassal.locationRegionId)))}, {"nodeId", Value(nodeId)},
            {"offer", Value(receipt.label.value_or(offerId))}, {"receiptId", Value(receipt.offerId)},
            {"prestige", Value(receipt.prestigeCost)},
            {"monsterPressure", Value(receipt.monsterPressureCost)}, {"currency", Value(receipt.currencyCost)}});
    }

    void close_year()
    {
        const auto earned = year.node + year.territory + year.mandate + year.commission + year.other;
        years.emplace_back(Value::Object{{"year", Value(double(years.size()))}, {"startSecond", Value(firstSecond)},
            {"second", Value(state.hot.tSec)}, {"prestigeHeld", Value(held(state))}, {"prestigeSpent", Value(year.spent)},
            {"prestigeEarned", Value(Value::Object{{"node", Value(year.node)}, {"territory", Value(year.territory)},
                {"mandates", Value(year.mandate)}, {"commissions", Value(year.commission)}, {"other", Value(year.other)},
                {"total", Value(earned)}})}, {"nodesCompleted", Value(double(year.nodes))}, {"regions", region_rows()}});
        firstSecond = state.hot.tSec;
        year = {};
    }
};

}

core::json::Value play_regional_bot(sim::RuntimeState state, std::uint32_t seed, BotPolicy policy,
                                   unsigned years, bool checkReplay)
{
    const auto begin = Clock::now();
    const auto initial = checkReplay ? std::optional(state) : std::nullopt;
    const auto yearSeconds = state.hot.seasonDurationSec * state.hot.seasons.size();
    const auto moonSeconds = 6 * (state.regionalStages ? 1 : state.compiledContent->settings().phaseDurationSec);
    const auto ruleset = state.regionalStages ? regional::ruleset_id : "full-map-redesign-v1";
    auto opening = state;
    const auto forecastBegin = Clock::now();
    while (opening.hot.tSec < bot_horizon_years * yearSeconds && advance_one_second(opening)) {}
    const auto openingMs = std::chrono::duration<double, std::milli>(Clock::now() - forecastBegin).count();
    BotForecast forecast;
    Report report(state, yearSeconds, moonSeconds);
    const settlement::PopulationObservation populationLog(state, &HoldingLosses::population_changed, &report.losses);
    report.observe_regions();
    const auto openingRegions = report.region_rows();
    const auto event_id = [&] { return state.hot.civilization.practiceEvents.nextId; };
    for (;;) {
        for (unsigned decisions = 0; state.hot.tSec < years * yearSeconds && !terminal(state) && !state.hot.paused; ++decisions) {
            if (decisions == 64) throw std::logic_error("bot exceeded the per-second decision bound");
            BotDecision decision;
            try {
                decision = choose_bot_actions(state, policy, yearSeconds, forecast);
            } catch (const std::exception& error) {
                throw std::runtime_error("bot decision at second " + std::to_string(state.hot.tSec) + ": " + error.what());
            }
            report.highestOffer = std::max(report.highestOffer, decision.mostExpensiveOffer);
            if (decision.actions.empty()) {
                if (state.indexes.currentVassal && !state.tables.at(state.indexes.currentVassal).value.lifeMap.pendingResolution)
                    ++report.unresolvedDecisionSeconds;
                break;
            }
            for (const auto& action : decision.actions) try {
                const auto before = report.snapshot(action.kind == "vassalConfirmLifeNode");
                const auto firstEvent = event_id();
                const auto result = sim::apply_action(state, action);
                if (!result) throw std::logic_error("bot action failed: " + action.kind + " " + std::string(result.reason));
                report.losses.sample();
                report.observe_purchase(action);
                if (policy == BotPolicy::free && held(state) < before.held + gross(state) - before.gross)
                    throw std::logic_error("free bot spent Prestige on " + action.kind);
                report.boundary(before);
                report.collect_edible(state.hot.tSec, firstEvent);
                report.actions.emplace_back(Value::Object{{"tSec", Value(action.tSec)}, {"kind", Value(action.kind)}, {"payload", action.payload}});
            } catch (const std::exception& error) {
                throw std::runtime_error("bot " + action.kind + " at second " + std::to_string(action.tSec) + ": " + error.what());
            }
            report.observe_regions();
        }
        if (state.hot.tSec > 0 && std::fmod(state.hot.tSec, moonSeconds) == 0)
            report.close_moon(state.hot.tSec, true);
        if (state.hot.tSec > 0 && std::fmod(state.hot.tSec, yearSeconds) == 0) report.close_year();
        if (state.hot.tSec >= years * yearSeconds || terminal(state) || state.hot.paused) break;
        const auto firstEvent = event_id();
        try {
            if (!advance_one_second(state, &Report::observe, &report)) break;
        } catch (const std::exception& error) {
            throw std::runtime_error("bot tick at second " + std::to_string(state.hot.tSec) + ": " + error.what());
        }
        report.collect_edible(state.hot.tSec, firstEvent);
        report.observe_regions();
    }
    if (state.hot.tSec > 0 && std::fmod(state.hot.tSec, moonSeconds) != 0)
        report.close_moon(state.hot.tSec, false);
    if (report.firstSecond != state.hot.tSec) report.close_year();
    const auto digest = state_digest(state);
    if (initial) {
        const auto replay = rebuildStateAtSecond(*initial, ActionJournal::from_json(Value(report.actions)), state.hot.tSec);
        if (!replay.result || !replay.state || state_digest(*replay.state) != digest)
            throw std::logic_error("bot action journal did not replay to the live state");
    }
    Value::Object byMandate, firstStage, reached;
    for (const auto& [name, amount] : report.mandates) byMandate.emplace_back(name, Value(amount));
    Value highestStage;
    if (state.regionalStages) {
        for (std::size_t i = 0; i < report.firstStage.size(); ++i) {
            const auto name = stage_name(static_cast<regional::Stage>(i));
            const auto first = report.firstStage[i];
            firstStage.emplace_back(name, first ? Value(*first) : Value{});
            reached.emplace_back(name, Value(double(report.reached[i].size())));
            if (first) highestStage = Value(name);
        }
    }
    constexpr std::array reasons{"monsterOverrun", "territorialLoss", "tenuresExhausted"};
    const auto reason = terminal(state) ? reasons[static_cast<std::size_t>(state.hot.runStatus->reason)]
        : state.hot.paused ? "paused" : "yearLimit";
    return Value(Value::Object{
        {"seed", Value(double(seed))}, {"rulesetId", Value(std::string(ruleset))},
        {"policy", Value(std::string(bot_policy_names[static_cast<unsigned>(policy)]))},
        {"collapse", state.regionalStages ? Value(std::string(regional::collapse_names[static_cast<unsigned>(state.regionalStages->collapse)])) : Value{}},
        {"holdingLosses", Value(std::move(report.losses.records))},
        {"requestedYears", Value(double(years))}, {"yearSeconds", Value(yearSeconds)},
        {"endSecond", Value(state.hot.tSec)}, {"endReason", Value(std::string(reason))}, {"terminal", Value(terminal(state))},
        {"openingRegions", openingRegions}, {"annual", Value(std::move(report.years))}, {"nodesCompleted", Value(double(report.nodes))},
        {"highestStage", highestStage}, {"firstStageYear", Value(std::move(firstStage))}, {"regionsReachingStage", Value(std::move(reached))},
        {"regionMoons", Value(double(report.regionMoons))}, {"regionMoonsAtCap", Value(double(report.capMoons))},
        {"regionMoonsAtCapWithUnproducibleNeed", Value(double(report.blockedCapMoons))}, {"mandateIncome", Value(std::move(byMandate))},
        {"vassalDeaths", Value(std::move(report.deaths))}, {"highestEdible", std::move(report.peakEdible)}, {"highestTrailProvisioning", std::move(report.peakTrail)},
        {"unresolvedDecisionSeconds", Value(double(report.unresolvedDecisionSeconds))}, {"stateDigest", Value(std::to_string(digest))},
        {"actions", Value(std::move(report.actions))}, {"replayChecked", Value(checkReplay)},
        {"purchases", Value(std::move(report.purchases))},
        {"forecast", Value(Value::Object{{"horizonYears", Value(double(state.regionalStages ? regional_bot_horizon_years : bot_horizon_years))},
            {"openingSeconds", Value(opening.hot.tSec)}, {"alternatives", Value(double(forecast.alternatives))},
            {"seconds", Value(double(forecast.seconds))}})},
        {"timing", Value(Value::Object{{"wallMilliseconds", Value(std::chrono::duration<double, std::milli>(Clock::now() - begin).count())},
            {"forecastMilliseconds", Value(forecast.milliseconds)}, {"openingForecastMilliseconds", Value(openingMs)}})}});
}

}
