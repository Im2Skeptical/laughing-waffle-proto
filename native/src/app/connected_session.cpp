#include "connected_session.hpp"

#include "core/sha256.hpp"
#include "sdl_asset_file.hpp"
#include "sim/content/compiled_content.hpp"
#include "sim/territory/detail.hpp"
#include "sim/vassal/detail.hpp"
#include "sim/world/generate.hpp"
#include "sim/world/new_game.hpp"
#include "sim/world/topology.hpp"
#include "timegraph/anchor.hpp"

#if WAFFLE_DEV_CASES
#include "connected_cases.hpp"
#endif

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <ranges>

namespace waffle::connected {
namespace {

using core::json::Value;
using sim::RuntimeState;
using namespace sim::runtime;
using Clock = std::chrono::steady_clock;

template<class T>
bool ready(const std::future<T>& future)
{
    return future.valid() && future.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
}

template<class T, class Field>
const T& cold(const RuntimeState& state, ColdRef<T, Field> ref)
{
    return state.cold.at(ref.row).get();
}

const Value& field(const Value& value, std::string_view key)
{
    if (const auto* item = value.find(key)) return *item;
    throw std::invalid_argument("Missing browser field " + std::string(key));
}

auto geometry(const RuntimeState& state)
{
    auto geography = std::make_shared<MapGeography>();
    const auto seed = sim::generated_regional_seed(state.topology->definition_id());
    if (!seed) throw std::invalid_argument("The connected game requires a generated regional world");
    sim::RegionalOutlines outlines;
    sim::RegionalEdgeInks edgeInk;
    geography->seed = *seed;
    const auto world = sim::generate_regional_world(*seed, &outlines, &edgeInk, &geography->oceanSides);
    Point min{1e9, 1e9}, max{-1e9, -1e9};
    for (const auto& outline : outlines) {
        for (const auto& point : outline) {
            for (int axis = 0; axis < 2; ++axis) {
                min[axis] = std::min(min[axis], point[axis]);
                max[axis] = std::max(max[axis], point[axis]);
            }
        }
    }
    const auto normalize = [&](Point point) -> Point {
        return {(point[0] - min[0]) / (max[0] - min[0]), (point[1] - min[1]) / (max[1] - min[1])};
    };
    geography->min = min;
    geography->max = max;
    for (const auto& row : state.tables.view(state.hot.world.regions)) {
        const auto it = std::ranges::find(world.regions, state.name(row.id), &sim::RegionalWorld::Region::id);
        if (it == world.regions.end()) throw std::invalid_argument("Unknown map region");
        const auto ordinal = static_cast<std::size_t>(it - world.regions.begin());
        auto& outline = outlines[ordinal];
        for (auto& point : outline) point = normalize(point);
        auto& shape = geography->shapes.emplace_back(RegionShape{normalize(it->labelPoint), std::move(outline), {}});
        for (auto& edge : edgeInk[ordinal]) {
            using Kind = sim::RegionalEdgeInk::Kind;
            const auto feature = edge.kind == Kind::river ? RegionShape::Feature::river :
                edge.kind == Kind::ridge ? RegionShape::Feature::ridge : edge.kind == Kind::exterior ?
                RegionShape::Feature::exterior : RegionShape::Feature::frontier;
            for (auto& point : edge.points) point = normalize(point);
            shape.ink.push_back({feature, std::move(edge.points), edge.neighbor, edge.worldSide});
        }
    }
    return geography;
}

Card card(const RuntimeState& state, Index<PracticeSlot> index)
{
    const auto& slot = state.tables.at(index);
    Card result;
    result.id = state.name(slot.practiceId);
    const auto def = std::ranges::find(state.content->config.gamepieces.practices, result.id,
        &sim::browser::GamepiecesPractices::value_type::first);
    if (def == state.content->config.gamepieces.practices.end()) {
        result.name = result.id;
        return result;
    }
    // This is a content key, not a display label. The same key selects the
    // frame, stock limit and sockets on an offer and its installed copy.
    result.quality = sim::vassal::detail::qualityIds[static_cast<std::size_t>(slot.tier)];
    result.name = def->second.label;
    result.rule = def->second.ui.rule;
    result.mode = def->second.mode == "charge" ? "Charge" : "Scheduled";
    result.charge = state.practiceCharge[index.value];
    result.stock = state.practiceStock[index.value];
    result.workerCapacity = def->second.workerCapacity;
    for (const auto& tag : def->second.tags) {
        if (!result.tags.empty()) result.tags += " / ";
        result.tags += tag;
    }
    return result;
}

bool practiceShop(std::string_view family)
{
    constexpr std::array names{"practiceReform", "foodShop", "housingShop", "stockShop", "classMarket"};
    return std::ranges::find(names, family) != names.end();
}

sim::Action action(Second second, const char* kind, Value::Object payload)
{
    return {static_cast<double>(second), kind, Value(std::move(payload)), {}};
}

const Vassal* currentVassal(const RuntimeState& state)
{
    return state.indexes.currentVassal ? &state.tables.at(state.indexes.currentVassal).value : nullptr;
}

void decisions(Snapshot& view, const RuntimeState& state)
{
    if (view.terminal) return;
    const auto& lineage = state.hot.civilization.vassalLineage;
    const auto* active = currentVassal(state);
    if (!active) {
        const auto& candidates = cold(state, lineage.pendingCandidates);
        for (std::size_t i = 0; i < candidates.size(); ++i)
            view.choices.push_back({Decision::chooseVassal, std::to_string(i), candidates[i].archetype});
        return;
    }
    const auto& vassal = *active;
    view.vassalRegion = state.name(vassal.locationRegionId);
    if (!view.vassalRegion.empty()) view.vassalPortrait = readActiveVassalPortrait(state);
    const auto& map = vassal.lifeMap;
    if (map.pendingResolution) {
        const auto second = static_cast<Second>(map.pendingResolution->resolveSec);
        view.choices.push_back({Decision::advance, {}, "Advance to " + std::to_string(second) + " s"});
        return;
    }
    if (lineage.pendingHeirloomLoadout || !cold(state, vassal.developmentChoiceQueue).empty()) return;
    if (vassal.commissionOffers && vassal.commissionOffers->size()) {
        for (const auto& offer : state.tables.view(*vassal.commissionOffers))
            view.choices.push_back({Decision::commission, std::string(state.name(offer.offerId)), cold(state, offer.label)});
        return;
    }
    if (!map.currentNodeId) {
        const auto& graph = cold(state, map.graph);
        for (const auto& id : cold(state, map.availableNodeIds)) {
            const auto node = std::ranges::find(graph.nodes, id, &sim::browser::LifeMapGraphNode::id);
            if (node != graph.nodes.end() && practiceShop(node->family))
                view.choices.push_back({Decision::enterShop, id, node->family == "practiceReform" ? "Practice Reform" : "Practice shop"});
        }
        return;
    }
    const auto& nodes = cold(state, map.nodeStates);
    const auto node = std::ranges::find(nodes, state.name(*map.currentNodeId), &sim::browser::LifeMapNodeStates::value_type::first);
    if (node == nodes.end() || node->second.resolving || node->second.contentMode != "shop") return;
    view.shop = node->first;
    if (const auto& select = node->second.shopSelection; select.has_key() && select.value() && !select.value()->selectedTag) {
        for (const auto& choice : select.value()->choices)
            if (choice.enabled) view.choices.push_back({Decision::specialty, choice.id, choice.label});
        return;
    }
    // This slice stages one reorder against the confirmed board.
    if (node->second.purchasedOffers.empty() && !node->second.practiceDraftOrder) {
        view.choices.push_back({Decision::reorder, {}, {}});
        // A reorder preserves the shop's empty-confirm time. Ask the action
        // engine to price that confirmation on an independent working copy.
        auto quote = state;
        if (sim::apply_action(quote, action(view.second, "vassalConfirmLifeNode", {{"nodeId", Value(view.shop)}}))) {
            const auto* actor = currentVassal(quote);
            if (actor && actor->lifeMap.pendingResolution)
                view.shopSeconds = static_cast<Second>(actor->lifeMap.pendingResolution->resolveSec) - view.second;
            else view.shopSeconds = 0;
        }
    }
}

Snapshot snapshot(const RuntimeState& state, bool live,
                  const std::shared_ptr<const timegraph::StockCatalog>& stock)
{
    Snapshot result;
    result.second = static_cast<Second>(state.hot.tSec);
    result.year = state.hot.year;
    result.prestige = state.hot.civilization.prestige.value_or(0);
    if (state.regionalStages) result.realm = readRealmBoard(state);
    if (state.hot.civilization.treasury) result.grossPrestige = state.hot.civilization.treasury->grossIncome;
    result.capital = state.name(state.hot.civilization.capitalRegionId);
    result.terminal = state.hot.runStatus && state.hot.runStatus->complete;
    if (result.terminal) {
        const auto& status = *state.hot.runStatus;
        result.outcome = RunOutcome{status.reason, static_cast<Second>(status.tSec), static_cast<Second>(status.year)};
    }
    result.tenuresRemaining = static_cast<int>(state.hot.civilization.vassalLineage.tenuresRemaining);
    result.bestSurvivalYear = static_cast<Second>(
        cold(state, state.hot.persistentKnowledge).maxObservedCivilizationSurvivalYear.value_or(0));
    const auto seasons = state.tables.view(state.hot.seasons);
    if (const auto index = state.hot.currentSeasonIndex; index >= 0 && index < static_cast<double>(seasons.size())) {
        result.seasonWheelTurns = (index + state.hot.seasonClockSec / std::max(1., state.hot.seasonDurationSec)) /
            static_cast<double>(seasons.size());
        result.season = state.name(seasons[static_cast<std::size_t>(index)]);
        if (!result.season.empty())
            result.season.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(result.season.front())));
    }
    const auto regions = state.tables.view(state.hot.world.regions);
    std::vector<timegraph::SiteSummary> summaries(regions.size());
    const auto totals = timegraph::summarize(state, summaries, stock.get());
    result.stockCatalog = stock;
    result.chaos = {state.hot.civilization.chaos.monsterPressure,
        state.compiledContent->settings().monsterExpansionThreshold, totals.chaosPower, totals.chaosResistance};
    for (const auto& source : regions) {
        Region region;
        region.id = state.name(source.id);
        region.name = state.topology->region_name(source.id);
        region.biome = static_cast<std::uint8_t>(state.topology->biome(source.id));
        region.occupied = source.monster && !source.monster->cleared.value_or(false);
        if (source.controller == state.practiceVocabulary.player) region.holder = Holder::player;
        else if (region.occupied) region.holder = Holder::monster;
        else if (state.hot.civilization.remnant && source.controller == state.hot.civilization.remnant->faction)
            region.holder = Holder::crown;
        const auto& data = summaries[result.regions.size()];
        region.population = data.population;
        region.food = data.food;
        region.currency = data.currency;
        region.housing = data.housing;
        if (state.regionalStages) region.stage = readRegionalStage(state, source.id.value);
        region.loyalSharePercent = data.loyalSharePercent;
        region.holdingForce = data.holdingForce;
        region.requiredForce = data.requiredForce;
        region.stock = data.stock;
        result.regions.push_back(std::move(region));
    }
    for (const auto& site : state.tables.view(state.hot.world.sites)) {
        auto& region = result.regions.at(site.regionId.value);
        region.hasSite = true;
        // The same base demand as the Food phase and browser population readout.
        region.mealDemand = std::ceil(region.population / 30.);
        const auto& local = site.detailedState;
        if (local.lastMeal) {
            const auto& meal = state.tables.at(*local.lastMeal);
            region.lastMealShort = meal.consumed < meal.demand;
        }
        if (local.control && local.control->unrest) {
            const auto& episode = *local.control->unrest;
            if (episode.untilSec > episode.startedSec)
                region.unrestFraction = std::clamp((episode.untilSec - state.hot.tSec) /
                    (episode.untilSec - episode.startedSec), 0., 1.);
        }
        region.settlement = cold(state, site.name);
#if WAFFLE_DEV_CASES
        region.siteId = state.name(site.id);
#endif
        if (state.hot.civilization.remnant) {
            if (region.id == state.name(state.hot.civilization.remnant->capitalRegionId))
                region.crown = CrownRank::capital;
            else if (region.settlement == "Remnant Province") region.crown = CrownRank::province;
        }
        region.ruin = site.simulationMode == state.territory.ruin;
        region.detailed = site.simulationMode == state.territory.detailed && !site.neutral;
        if (region.holder == Holder::player && region.detailed) {
            ++result.settlementCount;
            result.souls += region.population;
        }
        if (!region.detailed) continue;
        const auto& board = site.detailedState.practiceSlots.slots;
        for (std::size_t i = 0; i < board.size(); ++i) {
            if (board[i]) region.cards[i] = card(state, board[i]);
            region.cards[i].locked = i >= site.detailedState.unlockedPracticeSlots;
        }
    }
    for (const auto& road : state.tables.view(state.hot.world.connections))
        result.roads.emplace_back(road.regionAId.value, road.regionBId.value);
    const auto crestStart = Clock::now();
    result.crests = readCrests(state);
    result.crestModelMs = std::chrono::duration<double, std::milli>(Clock::now() - crestStart).count();
    if (live) decisions(result, state);
    return result;
}

}

void Session::open(const Launch& launch)
{
    if (busy() || suspended_) return;
    auto previous = std::move(run_);
    live();
    chart_ = {};
    previousChart_ = {};
    projectedOutcome_.reset();
    bestSurvivalYear_ = 0;
    error_.clear();
    opening_ = true;
    job_ = std::async(std::launch::async, [this, launch, previous = std::move(previous)] {
        if (previous) forecast_.cancel(previous->generation);
        auto run = std::make_shared<Run>();
        auto data = [&]() -> SavedRun {
#if WAFFLE_DEV_CASES
            if (launch.caseFile) return readBrowserSave(launch.caseFile->snapshot);
#endif
            if (launch.nativeSave) return readNativeSave(launch.save);
            if (!launch.save.empty()) return readBrowserSave(core::json::parse(
                readAsset(reinterpret_cast<const char*>(launch.save.u8string().c_str()))));
            auto wire = core::json::parse(readGameAsset("game/opening.json"));
            if (launch.longBenchmark) {
                auto config = field(wire, "gameConfig");
                auto settings = field(config, "settings");
                auto values = field(settings, "values");
                values.set("phaseDurationSec", Value(64.));
                values.set("monsterExpansionThreshold", Value(1e9));
                settings.set("values", std::move(values));
                config.set("settings", std::move(settings));
                wire.set("gameConfig", std::move(config));
                return readBrowserSave(wire);
            }
            const auto& config = field(wire, "gameConfig");
            auto base = sim::build_new_game(launch.seed, sim::browser::import_game_config(config), &config,
                launch.regionalStages);
            auto live = base;
            sim::initialize_replay_clock(live);
            return {std::move(base), {}, std::move(live)};
        }();
        run->base = std::make_shared<RuntimeState>(std::move(data.base));
        run->live = std::make_shared<RuntimeState>(std::move(data.live));
        run->journal = std::move(data.journal);
        run->geography = geometry(*run->live);
        run->stock = std::make_shared<const timegraph::StockCatalog>(*run->base);
        run->snapshot = snapshot(*run->live, true, run->stock);
#if WAFFLE_DEV_CASES
        if (launch.caseFile)
            validateCaseIntent(launch.caseFile->intent, run->snapshot, readLifeMap(*run->live, true, true));
#endif
        run->tenures = readTenures(*run->live);
        run->horizon = launch.horizon;
        if (launch.nativeSave) {
            const auto* actor = currentVassal(*run->live);
            run->resumeLife = actor && actor->lifeMap.pendingResolution && !run->snapshot.terminal;
        }
        run->generation = forecast_.start(*run->base, run->journal, run->snapshot.second + run->horizon,
            timegraph::BoundaryActions::pending, {}, run->stock);
        return std::shared_ptr<const Run>(std::move(run));
    });
}

void Session::suspend()
{
    if (suspended_) return;
    // Finish any accepted action before saving its committed frontier.
    if (job_.valid()) {
        job_.wait();
        update();
    }
    if (run_) forecast_.cancel(run_->generation);
    // Keep the displayed preview while the same timeline is rebuilt.
    clearTransferRecovery();
    suspendedView_ = requested_;
    restore_ = {};
    scrubPending_ = false;
    suspended_ = true;
}

void Session::resume()
{
    if (!suspended_) return;
    suspended_ = false;
    if (!run_) return;
    auto run = std::make_shared<Run>(*run_);
    run->divergence.reset();
    run->generation = forecast_.start(*run->base, run->journal, run->snapshot.second + run->horizon,
        timegraph::BoundaryActions::pending, {}, run->stock);
    run_ = std::move(run);
    chart_ = {};
    previousChart_ = {};
    projectedOutcome_.reset();
    if (suspendedView_) {
        requested_.reset();
        if (preview_) {
            requested_ = preview_->second;
            requestedGeneration_ = previewGeneration_;
        }
    }
}

void Session::close()
{
    suspend();
    run_.reset();
    chart_ = {};
    previousChart_ = {};
    projectedOutcome_.reset();
    bestSurvivalYear_ = 0;
    suspendedView_.reset();
    live();
    suspended_ = false;
    opening_ = true;
    error_.clear();
}

bool Session::save(const SaveSlots& slots, Slot slot) const
{
    if (!run_ || busy()) return false;
    slots.write(slot, *run_->base, run_->journal, *run_->live);
    return true;
}

std::function<SaveMetadata()> Session::saveTask(SaveSlots slots, Slot slot) const
{
    if (!run_ || busy()) return {};
    return [run = run_, slots = std::move(slots), slot] {
        return slots.write(slot, *run->base, run->journal, *run->live);
    };
}

bool Session::exportSave(std::string_view location) const
{
    if (!run_ || busy()) return false;
    writePortableSave(location, *run_->base, run_->journal, *run_->live);
    return true;
}

void Session::transact(std::vector<sim::Action> actions, bool resolve, std::optional<Second> target)
{
    error_.clear();
    job_ = std::async(std::launch::async, [this, previous = run_, retain = chart_.through, projected = projectedOutcome_,
                                           actions = std::move(actions), resolve, target] {
        auto live = std::make_shared<RuntimeState>(*previous->live);
        auto journal = previous->journal.to_json().as_array();
        for (const auto& command : actions) {
            const auto result = sim::apply_action(*live, command);
            if (!result) throw std::runtime_error(command.kind + ": " + std::string(result.reason));
            journal.emplace_back(Value::Object{{"tSec", Value(command.tSec)}, {"kind", Value(command.kind)},
                                                {"payload", command.payload}});
        }
        auto run = std::make_shared<Run>();
        run->journal = sim::ActionJournal::from_json(Value(std::move(journal)));
        if (!resolve && !actions.empty() &&
            (actions.back().kind == "vassalConfirmLifeNode" || actions.back().kind == "vassalRerollShop")) {
            auto recap = readLifeResolution(*previous->live, *live, actions.back().kind);
            const auto* actor = currentVassal(*live);
            if (recap.ready || (actor && actor->lifeMap.pendingResolution)) run->recap = std::move(recap);
        }
        auto advance = target;
        if (resolve) {
            const auto* actor = currentVassal(*live);
            if (actor && actor->lifeMap.pendingResolution) {
                const auto pending = *actor->lifeMap.pendingResolution;
                advance = static_cast<Second>(std::max(live->hot.tSec + 1, pending.resolveSec));
                if (actions.empty()) run->recap = previous->recap;
                if (actions.empty() && !run->recap) {
                    // A native save contains the original browser actions. Rebuild
                    // the boundary before its final confirmation for an exact recap.
                    const auto& entries = run->journal.entries();
                    const auto confirm = std::ranges::find_if(entries | std::views::reverse, [&](const auto& entry) {
                        return entry.tSec == pending.startSec &&
                            (entry.kind == "vassalConfirmLifeNode" || entry.kind == "vassalRerollShop");
                    });
                    if (confirm != (entries | std::views::reverse).end()) {
                        auto prefix = run->journal.to_json().as_array();
                        prefix.resize(static_cast<std::size_t>(confirm.base() - entries.begin() - 1));
                        auto before = sim::rebuildStateAtSecond(*previous->base,
                            sim::ActionJournal::from_json(Value(std::move(prefix))), pending.startSec);
                        if (before.state && currentVassal(*before.state))
                            run->recap = readLifeResolution(*before.state, *live, confirm->kind);
                    }
                    if (!run->recap) run->recap = readLifeResolution(*live, *live, {}, true);
                }
            }
        }
        if (advance) {
            sim::ReplayCursor replay(run->journal, live->hot.tSec, true);
            while (live->hot.tSec < *advance && !(live->hot.runStatus && live->hot.runStatus->complete)) {
                if (auto result = replay.advance(*live); !result)
                    throw std::runtime_error("Advance failed: " + std::string(result.reason));
            }
            if (run->recap) finishLifeResolution(*run->recap, *live);
        }
        run->live = std::move(live);
        run->base = previous->base;
        run->stock = previous->stock;
        run->geography = previous->geography;
        run->horizon = previous->horizon;
        run->snapshot = snapshot(*run->live, true, run->stock);
        run->tenures = readTenures(*run->live);
        // Waiting for time without a decision preserves the forecast's branch.
        // An already computed terminal timeline remains usable immediately.
        if (target && projected && run->snapshot.outcome == projected) {
            run->generation = previous->generation;
            return std::shared_ptr<const Run>(std::move(run));
        }
        if (!target) run->divergence = previous->snapshot.second;
        run->generation = forecast_.start(*run->base, run->journal, run->snapshot.second + run->horizon,
            timegraph::BoundaryActions::pending, run->divergence && retain && *retain > *run->divergence
                ? retain : std::nullopt, run->stock);
        return std::shared_ptr<const Run>(std::move(run));
    });
}

bool Session::submit(const LifeCommand& command)
{
    if (!run_ || run_->snapshot.terminal || busy() || opening_ || previewing() || suspended_) return false;
    if (command.advance) {
        if (!currentVassal(*run_->live) || !currentVassal(*run_->live)->lifeMap.pendingResolution) return false;
        transact({}, true);
    } else {
        transact({action(run_->snapshot.second, command.kind.c_str(), command.payload)});
    }
    return true;
}

bool Session::lifePending() const
{
    const auto* actor = run_ && !run_->snapshot.terminal ? currentVassal(*run_->live) : nullptr;
    return actor && actor->lifeMap.pendingResolution.has_value();
}

LifeReading Session::lifeMap(bool detail) const
{
    if (!run_) return {};
    const auto& state = previewState_ ? *previewState_ : *run_->live;
    return readLifeMap(state, !previewing(), detail);
}

ShopDraft Session::shopDraft() const
{
    return ShopDraft(run_ ? run_->live : nullptr);
}

std::string Session::checkout(const ShopDraft& draft, const LifeCommand& command)
{
    if (command.kind != "vassalConfirmLifeNode" && command.kind != "vassalRerollShop")
        return "Choose checkout or Delve to finish editing the shop.";
    return commitLife(draft, command);
}

std::string Session::commitLife(const ShopDraft& draft, const LifeCommand& command)
{
    if (previewing()) return "Return to Live to check out.";
    if (!run_ || run_->snapshot.terminal || busy() || opening_ || suspended_) return "A decision is unavailable right now.";
    if (!draft.belongsTo(run_->live)) return "Live has changed. Choose again from the current decision.";
    std::vector<sim::Action> actions;
    actions.reserve(draft.commands().size() + 1);
    for (const auto& edit : draft.commands())
        actions.push_back(action(run_->snapshot.second, edit.kind.c_str(), edit.payload));
    actions.push_back(action(run_->snapshot.second, command.kind.c_str(), command.payload));
    transact(std::move(actions));
    return {};
}

bool Session::choose(const Choice& choice)
{
    if (!run_ || busy() || opening_ || previewing() || suspended_) return false;
    const auto& view = run_->snapshot;
    const auto valid = std::ranges::any_of(view.choices, [&](const Choice& option) {
        return choice.kind == option.kind && choice.id == option.id;
    });
    if (!valid) return false;
    switch (choice.kind) {
        case Decision::chooseVassal:
            transact({action(view.second, "settlementSelectVassal", {{"candidateIndex", Value(std::stod(choice.id))}})});
            return true;
        case Decision::commission:
            transact({action(view.second, "vassalChooseCommission", {{"offerId", Value(choice.id)}})});
            return true;
        case Decision::enterShop:
            transact({action(view.second, "vassalEnterLifeNode", {{"nodeId", Value(choice.id)}})});
            return true;
        case Decision::specialty:
            transact({action(view.second, "vassalSelectLifeOption",
                {{"nodeId", Value(view.shop)}, {"optionId", Value(choice.id)}})});
            return true;
        case Decision::advance:
            transact({}, true);
            return true;
        default:
            return false;
    }
}

bool Session::reorder(std::string_view regionId, std::size_t from, std::size_t to)
{
    if (!run_ || busy() || opening_ || previewing() || suspended_ || from == to) return false;
    const auto& view = run_->snapshot;
    if (regionId != view.vassalRegion || !std::ranges::any_of(view.choices, [](const Choice& choice) {
        return choice.kind == Decision::reorder;
    })) return false;
    const auto region = std::ranges::find(view.regions, regionId, &Region::id);
    if (region == view.regions.end() || region->holder != Holder::player || from >= region->cards.size() ||
        to >= region->cards.size() || region->cards[from].id.empty() || region->cards[to].locked) return false;
    transact({action(view.second, "vassalReorderShopPurchase", {
                  {"nodeId", Value(view.shop)}, {"offerId", Value("practice:" + region->cards[from].id)},
                  {"toIndex", Value(static_cast<double>(to))}}),
              action(view.second, "vassalConfirmLifeNode", {{"nodeId", Value(view.shop)}})}, true);
    return true;
}

std::optional<Second> Session::advanceTarget() const
{
    if (!run_ || run_->snapshot.terminal || busy() || opening_ || previewing() || suspended_ ||
        currentVassal(*run_->live) || chart_.through <= run_->snapshot.second) return {};
    if (projectedOutcome_) return projectedOutcome_->second;
    const auto live = run_->snapshot.second;
    const auto year = calendarSteps().back();
    return std::min(live + year - live % year, *chart_.through);
}

bool Session::advanceLive(Second confirmed)
{
    const auto available = advanceTarget();
    if (!available || confirmed <= run_->snapshot.second || confirmed > *available ||
        confirmed > *chart_.through) return false;
    transact({}, false, confirmed);
    return true;
}

void Session::update()
{
    if (suspended_) return;
    if (ready(job_)) {
        try {
            auto next = job_.get();
            const bool sameTimeline = run_ && next->generation == run_->generation;
            if (!sameTimeline) {
                previousChart_ = !next->snapshot.terminal && next->divergence && chart_.through &&
                    *chart_.through > *next->divergence ? std::move(chart_) : Chart{};
                chart_ = {};
                projectedOutcome_.reset();
            } else previousChart_ = {};
            bestSurvivalYear_ = std::max(bestSurvivalYear_, next->snapshot.bestSurvivalYear);
            if (const auto& end = next->snapshot.outcome) bestSurvivalYear_ = std::max(bestSurvivalYear_, end->year);
            run_ = std::move(next);
            live();
        } catch (const std::exception& failure) {
            error_ = failure.what();
            opening_ = false;
        }
    }
    summaryMs_ = 0;
    if (busy()) return;
    updatePreview();
    if (const auto info = coverage()) {
        const auto start = Clock::now();
        readChart(*info);
        summaryMs_ = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
        const bool chartComplete = info->completion != timegraph::Completion::running &&
            chart_.through == info->publishedThrough;
        if (info->completion == timegraph::Completion::failed) error_ = info->error;
        if (chartComplete) opening_ = false;
        // A finished worker can still have summaries waiting to enter the chart.
        if (suspendedView_ && chart_.through &&
            (*chart_.through >= *suspendedView_ || chartComplete)) {
            const auto target = *suspendedView_;
            suspendedView_.reset();
            requestPreview(target, false);
        }
    }
}

bool Session::previewReconstructionReady() const
{
    return ready(restore_);
}

void Session::updatePreview()
{
    if (!ready(restore_)) return;
    scrubPending_ = false;
    auto result = restore_.get();
    if (result.generation != requestedGeneration_ || result.second != requested_) return;
    if (result.status == timegraph::RestoreStatus::ready) {
        previewState_ = std::move(*result.state);
        preview_ = snapshot(*previewState_, false, run_->stock);
        previewGeneration_ = result.generation;
        ++viewRevision_;
#if WAFFLE_DEVELOPMENT
        restoreMs_ = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - restoreRequestedAt_).count();
#endif
    } else {
        live();
        error_ = result.error.empty() ? "That second is unavailable" : result.error;
    }
}

void Session::finishScrubForPresent()
{
    // Layout can overlap the replay, but drawing must consume the result of
    // the latest explicit scrub. Transport and passive preview stay async.
    if (scrubPending_ && restore_.valid()) restore_.wait();
    updatePreview();
}

std::optional<Second> Session::divergence() const
{
    return run_ ? run_->divergence : std::nullopt;
}

std::optional<Second> Session::browseThrough() const
{
    return std::max(chart_.through, previousChart_.through);
}

void Session::clearComparison()
{
    if (!previousChart_.generation || busy()) return;
    // The next forecast transaction retires the worker's retained anchors.
    // Dropping the presentation cache here keeps their teardown off the UI thread.
    previousChart_ = {};
}

void Session::readChart(const timegraph::Coverage& info)
{
    if (chart_.generation != info.generation) chart_.begin(info);
    if (!info.publishedThrough || chart_.through == info.publishedThrough) return;
    auto next = chart_.through ? *chart_.through + 1 : info.start;
    // Leave layout, drawing and input a predictable share of every frame.
    for (int page = 0; page < 8 && next <= *info.publishedThrough; ++page) {
        const auto count = forecast_.readChanges(info.generation, next, changes_);
        if (!count) break;
        std::size_t begin = 0;
        for (std::size_t i = 0; i < count; ++i) {
            const auto& header = changes_.headers[i];
            const auto end = changes_.ends[i];
            chart_.append(header, std::span(changes_.regions).subspan(begin, end - begin));
            begin = end;
            if (header.terminal) {
                projectedOutcome_ = RunOutcome{*header.terminal, static_cast<Second>(header.lossSecond),
                    static_cast<Second>(header.lossYear)};
                bestSurvivalYear_ = std::max(bestSurvivalYear_, projectedOutcome_->year);
            }
        }
        next += count;
    }
}

std::size_t Session::readPlot(timegraph::GenerationId id, std::size_t scope, Second first,
                              std::span<PlotSample> values)
{
    const auto& source = id == chart_.generation ? chart_ : previousChart_;
    if (!run_ || id != source.generation || !source.through || first > *source.through) return 0;
    const auto regions = run_->snapshot.regions.size();
    if (scope > regions) return 0;
    const auto limit = std::min<std::size_t>(values.size(), *source.through - first + 1);
    auto& headers = changes_.headers;
    sites_.resize(headers.size() * regions);
    std::size_t read = 0;
    while (read < limit) {
        const auto count = forecast_.readSummaries(id, first + read,
            std::span(headers).first(std::min(headers.size(), limit - read)), sites_);
        if (!count) break;
        for (std::size_t i = 0; i < count; ++i) {
            const auto* site = scope ? &sites_[i * regions + scope - 1] : nullptr;
            values[read + i] = {plotValues(headers[i], site), site ? site->stock : timegraph::StockAmounts{}};
        }
        read += count;
    }
    return read;
}

std::array<Second, 4> Session::calendarSteps() const
{
    if (!run_) return {1, 6, 8, 32};
    const auto& settings = run_->base->compiledContent->settings();
    const auto phase = static_cast<Second>(std::max(1., std::floor(settings.phaseDurationSec)));
    const auto duration = run_->base->hot.seasonDurationSec;
    const auto season = std::isfinite(duration) && duration >= 1 && duration == std::floor(duration)
        ? static_cast<Second>(duration) : 8;
    return {1, 6 * phase, season, season * std::max<Second>(1, run_->base->hot.seasons.size())};
}

PhaseTotals Session::moonPhase(std::size_t phase) const
{
    return readMoonPhase(previewState_ ? *previewState_ : *run_->live, phase);
}

bool Session::scrub(Second second)
{
    noteScrubInput();
    followingForecast_ = false;
    playbackControl_ = 0;
    if (!requestPreview(second, true)) return false;
    scrubPending_ = true;
    return true;
}

void Session::noteScrubInput()
{
    transferInputAt_ = Clock::now();
    clearTransferRecovery();
}

void Session::clearTransferRecovery()
{
    if (transferRestore_.valid()) {
        forecast_.cancelBackgroundRestore();
        transferRestore_ = {};
    }
    recoveredTransfers_.clear();
    transferPreviewPrepared_ = false;
    attemptedTransferRecovery_ = false;
}

void Session::updateTransferRecovery(bool dragging)
{
    if (!previewReady() || followingForecast_ || playbackControl_ || suspended_ || busy()) return;
    // Even a slow foreground restore gets its own frame before recovery can start.
    if (!transferPreviewPrepared_) {
        transferPreviewPrepared_ = true;
        return;
    }
    if (dragging) return;
    const auto second = preview_->second;
    if (ready(transferRestore_)) {
        const auto result = transferRestore_.get();
        if (result.state && result.generation == previewGeneration_ && result.second + 1 == second)
            appendStockTransfers(*result.state, static_cast<double>(result.second), recoveredTransfers_);
    }
    if (attemptedTransferRecovery_ || second < 2 ||
        Clock::now() - transferInputAt_ < std::chrono::milliseconds(150)) return;
    attemptedTransferRecovery_ = true;
    // Only a Stock batch at the displayed second can have overwritten
    // the still-visible batch from the preceding one.
    const auto& batch = previewState_->hot.civilization.practiceEvents.stockTransfers;
    const auto& chart = previousPreview() ? previousChart_ : chart_;
    if (batch && batch->tSec == second && second > chart.start)
        transferRestore_ = forecast_.backgroundStateAtSecond(previewGeneration_, second - 1);
}

bool Session::requestPreview(Second second, bool allowComparison)
{
    if (!run_ || opening_ || busy() || suspended_ || !browseThrough()) return false;
    auto id = generation();
    if (allowComparison && previousChart_.through > chart_.through && divergence() && second >= *divergence() &&
        (!chart_.through || second > *chart_.through)) {
        second = std::min(second, *previousChart_.through);
        id = previousChart_.generation;
    } else {
        if (!chart_.through) return false;
        second = std::clamp(second, chart_.start, *chart_.through);
    }
    if (requested_ == second && requestedGeneration_ == id) return false;
    clearTransferRecovery();
    requested_ = second;
    requestedGeneration_ = id;
    scrubPending_ = false;
#if WAFFLE_DEVELOPMENT
    restoreRequestedAt_ = std::chrono::steady_clock::now();
#endif
    restore_ = forecast_.stateAtSecond(id, second);
    return true;
}

void Session::live()
{
    clearTransferRecovery();
    suspendedView_.reset();
    followingForecast_ = false;
    playbackControl_ = 0;
    requested_.reset();
    restore_ = {};
    scrubPending_ = false;
    preview_.reset();
    previewState_.reset();
    ++viewRevision_;
}

bool Session::followForecast()
{
    if (!run_ || run_->snapshot.terminal || opening_ || busy() || suspended_ ||
        chart_.through <= run_->snapshot.second) return false;
    playbackControl_ = 0;
    clearTransferRecovery();
    followingForecast_ = true;
    requestPreview(*chart_.through, false);
    return true;
}

bool Session::setPlayback(double control)
{
    if (!run_ || opening_ || busy() || suspended_ || !browseThrough()) return false;
    control = std::isfinite(control) ? std::clamp(control, -maxPlaybackControl, maxPlaybackControl) : 0.;
    followingForecast_ = false;
    // A lever drag updates the control every frame; keep the fractional
    // transport clock so the viewed second does not stall between moves.
    const bool continuing = playbackControl_ && control && (playbackControl_ > 0) == (control > 0) &&
        static_cast<Second>(playbackSecond_) == requested_.value_or(displayed()->second);
    playbackControl_ = control;
    if (control) clearTransferRecovery();
    if (!continuing) playbackSecond_ = static_cast<double>(requested_.value_or(displayed()->second));
    if (control) requestPreview(static_cast<Second>(playbackSecond_), true);
    return true;
}

double Session::playbackRate() const
{
    const auto magnitude = std::abs(playbackControl_);
    if (magnitude <= 1) return playbackControl_;
    const auto maxRate = std::max(1., static_cast<double>(playbackSpan_) / 8.);
    return std::copysign(1. + (magnitude - 1.) / (maxPlaybackControl - 1.) * (maxRate - 1.), playbackControl_);
}

double Session::playbackTime() const
{
    const auto second = displayed()->second;
    return playbackControl_ && static_cast<Second>(playbackSecond_) == second
        ? playbackSecond_ : static_cast<double>(second);
}

void Session::updatePlayback(double elapsed)
{
    if (followingForecast_ && chart_.through) {
        if (!restore_.valid()) requestPreview(*chart_.through, false);
    } else if (playbackControl_) {
        const auto through = browseThrough();
        if (!through) { playbackControl_ = 0; return; }
        const auto first = static_cast<double>(chart_.start);
        const auto last = static_cast<double>(*through);
        const auto rate = playbackRate();
        playbackSecond_ = std::clamp(playbackSecond_ + rate * elapsed, first, last);
        // Give each restore a chance to present even if the transport clock
        // advances multiple seconds while the worker is occupied.
        if (restore_.valid()) return;
        requestPreview(static_cast<Second>(playbackSecond_), true);
        if ((rate < 0 && playbackSecond_ == first) || (rate > 0 && playbackSecond_ == last))
            playbackControl_ = 0;
    }
}

std::uint64_t Session::displayedDigest() const
{
    return sim::state_digest(previewState_ ? *previewState_ : *run_->live);
}

#if WAFFLE_DEV_CASES
core::json::Value Session::caseSnapshot() const
{
    if (!run_ || opening_ || busy()) throw std::invalid_argument("Wait for the run to finish opening or applying a decision");
    if (previewing() && !previewReady()) throw std::invalid_argument("Wait for the displayed forecast second to finish loading");
    return sim::export_native_state(previewState_ ? *previewState_ : *run_->live);
}
#endif

std::uint64_t Session::liveDigest() const { return sim::state_digest(*run_->live); }

std::string Session::journalDigest() const
{
    return core::sha256_text(core::json::stringify(run_->journal.to_json()));
}

std::uint64_t Session::replayDigest(Second second) const
{
    return sim::state_digest(replayStateForTest(second));
}

sim::RuntimeState Session::replayStateForTest(Second second) const
{
    auto result = sim::rebuildStateAtSecond(*run_->base, run_->journal, static_cast<double>(second));
    if (!result.result) throw std::runtime_error("Replay oracle failed: " + std::string(result.result.reason));
    return std::move(*result.state);
}

SettlementReading Session::settlement(const Region& region, SettlementTab tab,
    std::optional<std::size_t> slot, std::string_view stockDetail) const
{
    return readSettlement(previewState_ ? *previewState_ : *run_->live, region, tab, slot, stockDetail);
}

sim::vassal::ResearchProgression Session::research() const
{
    return sim::vassal::research_progression(previewState_ ? *previewState_ : *run_->live);
}

std::string Session::viewedVassalRegion() const
{
    // Preview snapshots omit decisions. Read the same state as the offer
    // odds without populating Live-only choices or enabling map actions.
    const auto& state = previewState_ ? *previewState_ : *run_->live;
    if (const auto* actor = currentVassal(state)) return std::string(state.name(actor->locationRegionId));
    return {};
}

ResearchLibrary Session::researchLibrary() const
{
    return readResearchLibrary(previewState_ ? *previewState_ : *run_->live);
}

std::optional<CardReading> Session::card(std::string_view id, std::string_view tier) const
{
    return readCard(previewState_ ? *previewState_ : *run_->live, id, tier);
}

std::optional<PieceFace> Session::pieceFace(std::string_view id, std::string_view tier) const
{
    return readPieceFace(previewState_ ? *previewState_ : *run_->live, id, tier);
}

std::optional<CardRules> Session::cardRules(std::string_view id, double qualityBonus) const
{
    return readCardRules(previewState_ ? *previewState_ : *run_->live, id, qualityBonus);
}

std::optional<CardRules> Session::cardRulesAt(std::string_view id, std::string_view tier) const
{
    const auto& state = previewState_ ? *previewState_ : *run_->live;
    const auto& structures = state.content->config.gamepieces.structures;
    const auto it = std::ranges::find(structures, id, [](const auto& entry) -> const auto& { return entry.first; });
    double bonus = 0;
    if (it != structures.end() && !tier.empty())
        bonus = std::max(0.0, static_cast<double>(sim::vassal::detail::quality_index(tier)) -
            static_cast<double>(sim::vassal::detail::quality_index(it->second.minimumQuality)));
    return readCardRules(state, id, bonus);
}

std::vector<CardSymbol> Session::cardSymbols(const PieceFace& face, const CardRules& rules, double output, double capacity) const
{
    return waffle::connected::cardSymbols(previewState_ ? *previewState_ : *run_->live, face, rules, output, capacity);
}

std::vector<std::string> Session::gamepieceIds() const
{
    const auto& defs = (previewState_ ? *previewState_ : *run_->live).content->config.gamepieces;
    std::vector<std::string> ids;
    for (const auto& [id, def] : defs.practices) ids.push_back(id);
    for (const auto& [id, def] : defs.structures) ids.push_back(id);
    return ids;
}

ChaosReading Session::chaos() const
{
    const auto& state = previewState_ ? *previewState_ : *run_->live;
    const auto& civ = state.hot.civilization;
    ChaosReading reading;
    reading.practiceResistance = civ.phaseModifiers.faithResistance;
    reading.populationResistance = std::max(0., displayed()->chaos.resistance - reading.practiceResistance);
    reading.repelGain = sim::territory::repel_strength_gain;
    if (civ.chaos.lastMoonIncome) {
        const auto& moon = *civ.chaos.lastMoonIncome;
        reading.pressure = {{"Primordial", moon.primordialPressure.value_or(0)}, {"Unrest", moon.unrestPressure},
            {"Premature deaths", moon.prematureDeathPressure}, {"Old age", moon.oldAgeDeathPressure},
            {"Emigration", moon.externalEmigrationPressure}, {"Internal migration", moon.internalMigrationPressure},
            {"Mitigation applied", moon.prematureDeathMitigation}, {"Total Chaos gained", moon.totalIncome.value_or(0)}};
    }
    if (const auto& spawn = civ.chaos.lastMonsterSpawn) {
        using sim::browser::SpawnOutcome;
        reading.spawnSecond = static_cast<Second>(spawn->tSec);
        const auto target = spawn->targetRegionId ?
            std::string(state.topology->region_name(*spawn->targetRegionId)) : std::string{};
        const auto source = spawn->sourceRegionId ?
            std::string(state.topology->region_name(*spawn->sourceRegionId)) : std::string{};
        switch (spawn->outcome) {
        case SpawnOutcome::intercepted: reading.spawn = "Repelled"; break;
        case SpawnOutcome::expanded: reading.spawn = "Region overrun"; break;
        case SpawnOutcome::appeared: reading.spawn = "Monster appeared"; break;
        case SpawnOutcome::strengthened: reading.spawn = "Monster strengthened"; break;
        case SpawnOutcome::blocked: reading.spawn = "Spawn blocked"; break;
        }
        if (!target.empty()) reading.spawn += " · " + target;
        if (!source.empty() && source != target) reading.spawn += " · from " + source;
        if (spawn->strengthAfter) {
            reading.spawn += " · Strength ";
            if (spawn->strengthBefore && *spawn->strengthBefore != *spawn->strengthAfter)
                reading.spawn += std::to_string(static_cast<int>(*spawn->strengthBefore)) + " to ";
            reading.spawn += std::to_string(static_cast<int>(*spawn->strengthAfter));
        }
        reading.spawn += spawn->cause == sim::browser::SpawnCause::creep ? " · Creep" : " · Direct Spawn";
    }
    return reading;
}

std::string_view Session::lastActionKind() const
{
    const auto& actions = run_->journal.entries();
    return actions.empty() ? std::string_view{} : std::string_view(actions.back().kind);
}

std::string Session::calendarCost(double seconds) const
{
    return connected::calendarCost(previewState_ ? *previewState_ : *run_->live, seconds);
}

std::vector<double> Session::benchmarkReconstruction(std::span<const Second> targets)
{
    // Repack actual published boundaries through the same anchor implementation.
    // Only materializing and replaying to the sampled second are timed here.
    const auto first = chart_.start;
    std::atomic_size_t account{};
    std::vector<double> samples;
    for (const auto target : targets) {
        const auto second = target - (target - first) % sim::replay_anchor_stride;
        auto restored = forecast_.stateAtSecond(generation(), second).get();
        if (restored.status != timegraph::RestoreStatus::ready)
            throw std::runtime_error("Benchmark anchor is unavailable");
        timegraph::detail::Anchor anchor(account, *restored.state, nullptr);
        const auto start = Clock::now();
        auto state = anchor.copy();
        sim::ReplayCursor replay(run_->journal, state.hot.tSec, true);
        if (!replay.advance_to(state, static_cast<double>(target)))
            throw std::runtime_error("Benchmark reconstruction failed");
        samples.push_back(std::chrono::duration<double, std::milli>(Clock::now() - start).count());
    }
    return samples;
}

}
