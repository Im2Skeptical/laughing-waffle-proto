#include "sim/practice/detail.hpp"
#include "sim/settlement/birth_storage.hpp"
#include "sim/settlement/prelude.hpp"
#include "sim/step/replay.hpp"
#include "sim/step/stages.hpp"
#include "sim/territory/territory.hpp"
#include "sim/vassal/action_choices.hpp"
#include "sim/vassal/detail.hpp"
#include "sim/vassal/presentation.hpp"
#include "sim/world/new_game.hpp"
#include "tools/json_file.hpp"
#include "tools/regional_bot_losses.hpp"

#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {

using namespace waffle::sim;
using namespace waffle::sim::runtime;
namespace json = waffle::core::json;
using content::Activation;

void require(bool test, std::string_view detail)
{
    if (!test) throw std::runtime_error(std::string(detail));
}

void near(double actual, double expected)
{
    require(std::abs(actual - expected) < 1e-10, "Wrong shop odds");
}

void check_content(const RuntimeState& state)
{
    // The admitted and seeded lunar table in DESIGN §3.
    const std::array work{
        "bowmaking", "fm_commonMeasures", "papermaking", "scarredShields", "weaponsmithing", "fm_ragPulping",
        "doomsdayChronicle", "observation", "forage", "measuredRations", "pastoralism", "trailProvisioning",
        "fm_handQuern", "fm_hearthBarter", "rm_scrubForaging", "patternCarving", "fm_guildFees",
        "fe_roadRequisition", "fm_scrapGathering", "fe_salvageDetail", "trophyRubbings"};
    const std::array feast{"fm_spoiledStores"};
    const std::array influence{
        "fm_openLessons", "fm_publicDrills", "fm_seigneurialMuster", "fe_barrackLevy", "fm_debtService",
        "fm_closedSchool", "fm_frontierRelief", "fe_rationRoll", "fe_capitalDole", "fm_civicRegisters",
        "fm_sharedWorkshops", "fe_billetingOrders", "fm_oathSupper", "fm_courtGossip", "fm_forcedPageantry",
        "fe_officersFeast", "fe_victoryProcession", "fm_publicDisputation", "fm_ransomedKin", "fm_shieldEscorts",
        "fm_travellingTutors", "fe_borderOaths", "fm_roadsideAlms", "fm_swornPatrols", "fe_curfewRounds"};
    const std::array reckoning{"monsterHunting"};
    const auto check = [&](auto cards, Activation phase) {
        for (const auto* card : cards) {
            const auto id = state.find_id<PracticeId>(card);
            require(bool(id), card);
            const auto& def = practice::detail::definition(state, id);
            require(def.activation.type == phase && def.activationMask == content::mask_bit(phase) &&
                !def.activation.stage, card);
        }
    };
    check(work, Activation::work);
    check(feast, Activation::feast);
    check(influence, Activation::influence);
    check(reckoning, Activation::reckoning);
    const auto& compiled = *state.compiledContent;
    for (const auto& row : compiled.practices()) {
        require(row.value.activation.type != Activation::growth, "Unexpected Growth activation");
        for (const auto& effect : compiled.tables.view(row.value.effects))
            if (const auto* convert = std::get_if<content::PracticeEffectconvertPopulation>(&effect))
                require(!convert->filter || !convert->filter->classId, "Residency filter survived compilation");
    }
    for (const auto trait : regional::need_names) {
        const auto id = state.find_id<TraitId>(trait);
        const auto& cards = state.content->config.gamepieces.practices;
        require(std::ranges::any_of(cards, [&](const auto& card) {
            const auto& [key, raw] = card;
            const auto& def = practice::detail::definition(state, state.find_id<PracticeId>(key));
            return def.pool == content::Pool::common && !raw.locked.value_or(false) &&
                def.minimumQuality <= content::Quality::silver &&
                !practice::detail::has(vassal::detail::fullMapSeedCardIds, key) &&
                vassal::detail::full_map_offer(key, raw.fullMapOffer.value_or(false)) &&
                practice::detail::has(compiled.tables.view(def.stockTraits), id) &&
                std::ranges::any_of(compiled.tables.view(def.effects), [](const auto& effect) {
                    return content::opcode(effect) == content::EffectOp::generateStock;
                });
        }), trait);
    }
    for (const auto& site : state.tables.view(state.hot.world.sites))
        for (const auto& cell : state.tables.view(site.detailedState.structureSlots.origins))
            require(!regional::removes_structure(state.name(cell.structureId)), "Removed Housing is still installed");
}

SiteId first_player(const RuntimeState& state)
{
    for (const auto id : settlement::active_sites(state)) {
        const auto& site = settlement::site_at(state, id);
        if (practice::detail::holder(state, site.regionId) == state.practiceVocabulary.player) return id;
    }
    throw std::runtime_error("Expected a player region");
}

void populate(RuntimeState& state, SiteId id, unsigned count)
{
    const std::array bins{settlement::PopulationBin{settlement::Residency::villager,
        {state.practiceVocabulary.player, state.populationVocabulary.specialties.front(),
         state.populationVocabulary.stages.front(), {}}, count}};
    settlement::LedgerScratch scratch;
    settlement::write_population_bins(state, id, bins, scratch);
}

void check_growth(RuntimeState state)
{
    const auto id = first_player(state);
    auto& site = settlement::site_at(state, id);
    auto& stage = state.regionalStages->regions[site.regionId.value];
    require(stage.stage == regional::Stage::village, "Player opening stage should be Village");
    const auto slot = site.detailedState.practiceSlots.slots.back() ? site.detailedState.practiceSlots.slots.back()
        : site.detailedState.practiceSlots.slots[2];
    state.tables.at(slot).practiceId = state.find_id<PracticeId>("logging");
    populate(state, id, 100);
    site.detailedState.mealRelief = DetailedSettlementMealRelief{.faction = state.practiceVocabulary.player, .fullyFed = true};
    for (auto& stock : state.practiceStock) if (stock) *stock = 0;
    for (unsigned moon = 1; moon <= 4; ++moon) {
        state.practiceStock[slot.value] = 2;
        regional::supply_needs(state);
        require(stage.lastNeeds[1].required == 2 && stage.lastNeeds[1].supplied == 2 &&
            state.practiceStock[slot.value] == 0, "Construction need did not debit Stock");
        regional::advance_stages(state);
        require(stage.stage == (moon < 4 ? regional::Stage::village : regional::Stage::town), "Wrong advancing moon");
        require(stage.needStreak == moon % 4, "Wrong proving streak");
        if (moon == 1) {
            const auto saved = export_native_state(state);
            const auto restored = admit_native_state(saved);
            require(state_digest(restored) == state_digest(state), "Proving streak did not survive save");
            const auto& suppliers = restored.regionalStages->regions[site.regionId.value].lastNeeds[1].sources;
            require(suppliers == std::vector{site.regionId}, "Construction supplier did not survive save");
        }
    }
    require(site.detailedState.unlockedPracticeSlots == 4, "Town slots were not unlocked");
    require(regional::birth_room(state, site.regionId, 500) == 0, "Town population cap did not block births");
    state.practiceStock[slot.value] = 1;
    regional::supply_needs(state);
    require(!regional::upkeep_met(stage) && stage.lastNeeds[1].supplied == 1 &&
        state.practiceStock[slot.value] == 0, "Partial draw did not consume available Stock");
    regional::advance_stages(state);
    require(stage.stage == regional::Stage::town && stage.needStreak == 0, "Unmet upkeep changed stage");

    auto supplied = state;
    const auto foodHost = site.detailedState.practiceSlots.slots[0];
    for (auto* world : {&state, &supplied}) {
        world->tables.at(foodHost).practiceId = world->find_id<PracticeId>("forage");
        world->practiceStock[foodHost.value] = 17;
    }
    supplied.regionalStages->regions[site.regionId.value].lastNeeds[1].supplied = 2;
    const auto growth = lunar_schedule_at_second(3, 1);
    StageContext context{.lunar = growth};
    for (auto* world : {&state, &supplied}) {
        settlement::begin_moon_turn(*world, lunar_schedule_at_second(1, 1));
        world->hot.tSec = 3;
        auto& cohort = settlement::site_at(*world, id).detailedState.populationByClass.villager;
        cohort.faith.tier = world->faithStage.faith.back();
        require(run_stage(Stage::regional_growth, *world, context), "Growth failed");
    }
    require(state.hot.rng.seed == supplied.hot.rng.seed, "Blocked births changed RNG draws");
    require(settlement::population_totals(state, id).byResidency[0].total() == 100, "Upkeep failed to block births");
    require(settlement::population_totals(supplied, id).byResidency[0].total() > 100, "Test window rolled no births");
    site.detailedState.populationByClass.villager.happiness.status = state.faithStage.happiness.back();
    state.hot.tSec = 4;
    context.lunar = lunar_schedule_at_second(4, 1);
    require(run_stage(Stage::faith, state, context), "Rite failed");
    require(site.detailedState.populationByClass.villager.happiness.status == state.faithStage.happiness[1],
        "Unmet upkeep failed to cap happiness");
}

void check_food_room(RuntimeState state)
{
    auto content = std::make_shared<CapturedContent>(*state.content);
    content->config.settings.values.birthRateDiamond = 0.99;
    state.content = std::move(content);
    auto players = vassal::detail::player_sites(state);
    require(players.size() == 2, "Expected two Growth test regions");
    std::ranges::sort(players, {}, [&](SiteId id) { return settlement::site_at(state, id).regionId; });
    const auto& a = settlement::site_at(state, players[0]);
    const auto& b = settlement::site_at(state, players[1]);
    require(practice::detail::has(state.topology->neighbors(a.regionId), b.regionId), "Opening regions cannot share meals");
    for (const auto id : players) {
        auto& site = settlement::site_at(state, id);
        populate(state, id, 59);
        site.detailedState.populationByClass.villager.faith.tier = state.faithStage.faith.back();
        state.regionalStages->regions[site.regionId.value].lastNeeds[0] = {1, 1};
    }
    for (auto& stock : state.practiceStock) if (stock) *stock = 0;
    const auto host = b.detailedState.practiceSlots.slots[0];
    state.tables.at(host).practiceId = state.find_id<PracticeId>("forage");
    state.practiceStock[host.value] = 2;
    state.hot.world.connections = state.tables.table<Connection>().append(1, "Growth test road");
    state.tables.view(state.hot.world.connections).front() = {a.regionId, b.regionId};
    rebuild_runtime_indexes(state);
    auto ample = state;
    ample.practiceStock[host.value] = 8;
    auto disconnected = state;
    disconnected.hot.world.connections = {};
    rebuild_runtime_indexes(disconnected);

    for (auto* world : {&state, &ample, &disconnected}) {
        world->hot.tSec = 3;
        StageContext context{.lunar = lunar_schedule_at_second(3, 1)};
        require(run_stage(Stage::regional_growth, *world, context), "Could not run food-led Growth");
    }
    const auto total = [](const RuntimeState& world, SiteId id) {
        return settlement::population_totals(world, id).byResidency[0].total();
    };
    require(total(ample, players[0]) > 60 && total(ample, players[1]) > 59, "Growth fixture did not roll the expected births");
    require(total(state, players[0]) == 60 && total(state, players[1]) == 59, "Earlier authored region did not reserve the shared meal");
    require(total(disconnected, players[0]) == 59 && total(disconnected, players[1]) == 60, "Unconnected region reserved remote Edible");
    require(state.practiceStock[host.value] == 2 && ample.practiceStock[host.value] == 8, "Growth reservations consumed Edible");
    require(state.hot.rng.seed == ample.hot.rng.seed && state.hot.rng.seed == disconnected.hot.rng.seed,
            "Food-blocked births changed the RNG draws");
}

void check_population_loss(RuntimeState state)
{
    const auto id = first_player(state);
    auto& site = settlement::site_at(state, id);
    populate(state, id, 90);
    const auto initial = state;
    require(advance_one_second(state), "Could not run Work");
    auto& memory = site.detailedState.populationByClass.villager.happiness;
    memory.missedFeedStreak = state.compiledContent->settings().missedFeedStreakForStarvation - 1;
    for (auto& stock : state.practiceStock) if (stock) *stock = 0;
    const auto& board = site.detailedState.practiceSlots.slots;
    const auto edible = std::ranges::find_if(board, [&](auto row) {
        return row && state.content->migration.ediblePractices[state.tables.at(row).practiceId.value];
    });
    require(edible != board.end(), "Opening region has no Edible host");
    state.practiceStock[edible->value] = 1;
    require(advance_one_second(state), "Could not run Feast");
    require(settlement::population_totals(state, id).byResidency[0].total() == 30, "Starvation did not kill the unfed share");
    require(site.detailedState.history->lastDeathCount == 60 &&
        state.hot.civilization.chaos.pendingLosses.prematureDeaths >= 60, "Starvation did not feed death history and Chaos");
    require(state.hot.civilization.currentMoonTurn->migrationIntents.size() == 0, "Starvation reserved migration");

    state = initial;
    settlement::begin_moon_turn(state, lunar_schedule_at_second(1, 1));
    state.hot.tSec = 4;
    auto& loyal = settlement::site_at(state, id).detailedState.populationByClass.villager;
    loyal.faith = {state.faithStage.faith.front()};
    loyal.happiness.status = state.faithStage.happiness.front();
    StageContext rite{.lunar = lunar_schedule_at_second(4, 1)};
    require(run_stage(Stage::faith, state, rite), "Could not run Rite");
    const auto counts = settlement::faction_totals(state, id);
    const auto defected = std::ranges::find(counts, state.practiceVocabulary.neutral, &FactionPopulationTotal::key);
    const auto expected = std::ceil(90 * state.compiledContent->settings().bronzeCollapseLossRate);
    require(defected != counts.end() && defected->value == expected, "Bronze collapse did not cause defection");
    require(settlement::population_totals(state, id).byResidency[0].total() == 90 &&
        state.hot.civilization.currentMoonTurn->migrationIntents.size() == 0, "Defection moved residents");
}

void check_collapse_variants(json::Value capture)
{
    using regional::Collapse;
    // The standard capture sets this weight to zero. Exercise the accounting
    // path with a nonzero captured setting as well.
    auto capturedSettings = *capture.find("settings");
    auto values = *capturedSettings.find("values");
    values.set("externalEmigrationChaosWeight", json::Value(.125));
    capturedSettings.set("values", std::move(values));
    capture.set("settings", std::move(capturedSettings));
    auto state = build_new_game(1, browser::import_game_config(capture), &capture, true);
    const auto id = first_player(state);
    populate(state, id, 90);
    const auto& settings = state.compiledContent->settings();
    const auto rate = settings.bronzeCollapseLossRate;
    const auto lost = std::ceil(90 * rate);
    for (const auto variant : {Collapse::defect, Collapse::emigrate, Collapse::returnToHolder}) {
        auto world = state;
        world.regionalStages->collapse = variant;
        auto& site = settlement::site_at(world, id);
        auto& cohort = site.detailedState.populationByClass.villager;
        const auto allegiance = [&](FactionId faction) {
            const auto counts = settlement::faction_totals(world, id);
            const auto found = std::ranges::find(counts, faction, &FactionPopulationTotal::key);
            return found == counts.end() ? 0.0 : found->value;
        };
        const auto rite = [&](double second, SymbolId happiness) {
            settlement::begin_moon_turn(world, lunar_schedule_at_second(second - 3, 1));
            world.hot.tSec = second;
            cohort.happiness.status = happiness;
            StageContext context{.lunar = lunar_schedule_at_second(second, 1)};
            require(run_stage(Stage::faith, world, context), "Could not run variant Rite");
        };

        cohort.faith = {world.faithStage.faith.front()};
        rite(4, world.faithStage.happiness.front());
        const auto emigrating = variant == Collapse::emigrate;
        require(allegiance(world.practiceVocabulary.player) == 90 - lost, "Collapse selected the wrong loyal share");
        require(allegiance(world.practiceVocabulary.neutral) == (emigrating ? 0 : lost),
            "Collapse changed the wrong allegiance");
        require(settlement::population_totals(world, id).byResidency[0].total() == (emigrating ? 90 - lost : 90),
            "Collapse removed the wrong number of residents");
        require(!site.detailedState.history || site.detailedState.history->lastDeathSec != 4, "Emigration counted as deaths");
        const auto& chaos = *world.hot.civilization.chaos.lastMoonIncome;
        require(chaos.externalEmigrants == (emigrating ? lost : 0), "Wrong external emigrant total");
        near(chaos.externalEmigrationPressure, emigrating ? lost * settings.externalEmigrationChaosWeight : 0);

        const auto saved = export_native_state(world);
        const auto restored = admit_native_state(saved);
        require(restored.regionalStages->collapse == variant && state_digest(restored) == state_digest(world),
            "Collapse variant did not survive save");
        const auto* extension = saved.find("nativePrototype");
        require(extension && extension->find("schema")->as_number() == 1, "Collapse changed the extension schema");
        world.regionalStages->regions[site.regionId.value].lastNeeds[0] = {1, 1};
        rite(10, world.faithStage.happiness.back());
        const auto returned = variant == Collapse::returnToHolder ? std::ceil(lost * rate) : 0;
        require(allegiance(world.practiceVocabulary.player) == 90 - lost + returned, "Positive Rite returned the wrong share");
        require(allegiance(world.practiceVocabulary.neutral) == (emigrating ? 0 : lost - returned),
            "Positive Rite changed the wrong unaffiliated share");
    }
}

void check_life_stage_transitions(json::Value capture)
{
    auto settings = *capture.find("settings");
    auto values = *settings.find("values");
    for (const auto* rate : {"birthRateBronze", "birthRateSilver", "birthRateGold", "birthRateDiamond"})
        values.set(rate, json::Value(0.0));
    values.set("childToAdultRate", json::Value(.1));
    values.set("adultToElderRate", json::Value(.1));
    values.set("newElderAge", json::Value(74.0));
    values.set("elderMortality75Plus", json::Value(1.0));
    settings.set("values", std::move(values));
    capture.set("settings", std::move(settings));
    const auto config = browser::import_game_config(capture);
    std::uint32_t defaultSeedAfterBirth{};

    for (const bool regionalStages : {false, true}) {
        auto state = build_new_game(1, config, &capture, regionalStages);
        const auto id = first_player(state);
        const auto& lex = state.populationVocabulary;
        const auto [crown, neutral, player] = lex.factions;
        const auto [adult, child, elder] = lex.stages;
        const auto ordinary = lex.specialties.front();
        using settlement::PopulationBin;
        constexpr auto villager = settlement::Residency::villager;
        const std::array bins{PopulationBin{villager, {player, ordinary, adult, {}}, 9},
                              PopulationBin{villager, {neutral, ordinary, adult, {}}, 1},
                              PopulationBin{villager, {player, ordinary, child, {}}, 9},
                              PopulationBin{villager, {crown, ordinary, child, {}}, 1}};
        settlement::LedgerScratch scratch;
        for (const auto& site : state.tables.view(state.hot.world.sites))
            if (!site.neutral)
                settlement::write_population_bins(state, site.id,
                    site.id == id ? std::span<const PopulationBin>(bins) : std::span<const PopulationBin>{}, scratch);

        const auto count = [&](FactionId faction, LifeStageId kind, std::optional<std::uint64_t> age = {}) {
            const auto& population = settlement::site_at(state, id).detailedState.populationByClass;
            const auto ledger = settlement::population_bins(state, population, villager);
            for (std::size_t index = 0; index < ledger.size(); ++index)
                if (ledger.keys[index].allegiance == faction && ledger.keys[index].kind == kind &&
                    ledger.keys[index].age == age) return ledger.counts[index];
            return std::uint64_t{0};
        };
        // After 10 birth draws, only the first of each set of 10 transition
        // draws succeeds. The two minority bins come first in ledger order.
        state.hot.rng.seed = 725;
        state.hot.year = 1;
        settlement::begin_moon_turn(state, lunar_schedule_at_second(1, 1));
        settlement::resolve_birth_cohorts(state);
        if (!regionalStages) {
            require(count(player, child) == 8 && count(crown, child) == 1 &&
                count(player, elder, 74) == 1 && count(neutral, adult) == 1,
                "Default lifecycle allocation changed");
            defaultSeedAfterBirth = state.hot.rng.seed;
            continue;
        }

        require(count(crown, adult) == 1 && count(player, child) == 9,
            "Regional maturation did not move the child whose RNG roll succeeded");
        require(count(neutral, elder, 74) == 1 && count(player, adult) == 9,
            "Regional elder transition did not move the adult whose RNG roll succeeded");
        require(state.hot.rng.seed == defaultSeedAfterBirth, "Lifecycle transitions changed the draw count");

        state.hot.year = 2;
        state.hot.tSec = 31;
        settlement::begin_moon_turn(state, lunar_schedule_at_second(31, 1));
        settlement::resolve_birth_cohorts(state);
        require(count(neutral, elder, 75) == 1, "Regional minority elder did not age");
        StageContext context{.lunar = lunar_schedule_at_second(33, 1)};
        state.hot.tSec = 33;
        require(run_stage(Stage::death, state, context), "Could not run regional mortality");
        require(count(neutral, elder, 75) == 0, "Regional mortality did not remove the minority elder");
    }
}

void check_holding_attribution(RuntimeState state)
{
    using waffle::tools::HoldingLosses;
    const auto id = first_player(state);
    const auto& site = settlement::site_at(state, id);
    populate(state, id, 90);
    HoldingLosses losses(state);
    const settlement::PopulationObservation observe(state, &HoldingLosses::population_changed, &losses);
    state.hot.tSec = 4;
    regional::collapse_population(state, id, 50);
    state.hot.tSec = 5;
    territory::resolve_control(state);
    losses.sample();
    losses.sample();
    require(losses.records.size() == 1, "Unrest did not record exactly one holding loss");
    const auto& loss = losses.records.front();
    require(loss.find("region")->as_string() == state.name(site.regionId) &&
        loss.find("second")->as_number() == 5 && loss.find("cause")->as_string() == "controlBelowThreshold",
        "Holding loss has the wrong boundary or cause");
    require(loss.find("peakLoyal")->as_number() == 90 && loss.find("loyal")->as_number() == 40,
        "Holding loss has the wrong peak or final loyalty");
    const auto& defections = *loss.find("decomposition")->find("defections");
    require(defections.find("events")->as_number() == 1 && defections.find("loyalDelta")->as_number() == -50 &&
        defections.find("populationDelta")->as_number() == 0, "Holding loss did not distinguish defections from deaths");
    near(defections.find("sharePointsLost")->as_number(), loss.find("shareDeclinePoints")->as_number());
}

void check_shop(RuntimeState state)
{
    using regional::Stage;
    near(regional::shop_odds(Stage::hamlet, 1000, true)[0], 1);
    near(regional::shop_odds(Stage::village, 0, false)[1], .1);
    near(regional::shop_odds(Stage::village, 120, true)[1], .75);
    const auto gold = regional::shop_odds(Stage::town, 240, false);
    near(gold[2], .3);
    near(gold[0], .35);
    near(gold[1], .35);
    near(gold[3], 0);
    const auto diamond = regional::shop_odds(Stage::city, 530, true);
    near(diamond[3], .55);
    near(diamond[0], .15);

    const auto& site = settlement::site_at(state, first_player(state));
    const auto region = site.regionId;
    browser::LifeMapNodeState node{.nodeId = "shop", .family = "neutralMarket"};
    Vassal actor{};
    actor.locationRegionId = region;
    actor.classId = browser::SpecialistClass::scholar;
    actor.stats.cunning = 100;
    actor.heirlooms = vassal::detail::store<decltype(actor.heirlooms)>(state, browser::VassalHeirlooms{});
    actor.discoveryAccess = true;
    state.hot.civilization.research.total = 1000;
    const auto inventory = vassal::detail::shop_inventory(state, actor, node);
    require(!inventory.empty() && node.discoveryAccess == true && !actor.discoveryAccess, "Discovery was not spent in shop");
    for (const auto& offer : inventory) {
        const auto& item = offer.intervention;
        require(item.targetRegionId == state.name(region), "Shop offered remote placement");
        const auto base = vassal::detail::quality_index(item.resultingTier.value_or(item.tier.value_or("bronze")));
        require(base + item.qualityBonus.value_or(0) <= 1, "Scholar exceeded regional tier cap");
        if (item.structureId) require(!regional::removes_structure(*item.structureId), "Removed Housing offered");
    }
    node.family = "publicWorks";
    const auto categories = vassal::detail::shop_specialties(state, actor, node);
    require(categories.value()->choices.size() == 2 &&
        categories.value()->choices[0].id == "Stock" && categories.value()->choices[1].id == "Special",
        "Public Works still has Housing");
}

void check_replay(const RuntimeState& initial)
{
    auto live = initial;
    for (unsigned sec = 1; sec <= 96; ++sec) {
        require(advance_one_second(live), "Prototype run stopped before replay check");
        const auto& turn = *live.hot.civilization.currentMoonTurn;
        require(live.name(turn.phaseId) == regional::phases[(sec - 1) % 6], "Wrong prototype moon phase");
        require(turn.migrationIntents.size() == 0 && turn.movements.size() == 0, "Prototype wrote migration");
        if (sec > 12) continue;
        const auto wire = json::stringify(export_native_state(live));
        auto restored = admit_native_state(json::parse(wire));
        require(json::stringify(export_native_state(restored)) == wire, "Prototype save round-trip differed");
        auto next = live;
        require(advance_one_second(next) && advance_one_second(restored), "Restore could not advance");
        require(state_digest(restored) == state_digest(next), "Restored prototype diverged on next second");
    }
    const auto result = rebuildStateAtSecond(initial, ActionJournal{}, live.hot.tSec);
    require(result.result && state_digest(*result.state) == state_digest(live), "Prototype replay differed");
}

void check_mandate_measures(RuntimeState state)
{
    using enum regional::MandateId;
    using enum regional::Stage;
    const auto sites = vassal::detail::player_sites(state);
    require(sites.size() == 2, "Expected two opening regions");
    const auto measure = [&](regional::MandateId id, unsigned divisor = 0) {
        auto op = regional::mandate_definition(state, id).prestigeIncome;
        if (divisor) op.divisor = divisor;
        return regional::measure_income(state, op);
    };
    auto& data = *state.regionalStages;
    auto& a = settlement::site_at(state, sites[0]);
    auto& b = settlement::site_at(state, sites[1]);
    auto& regionA = data.regions[a.regionId.value];
    auto& regionB = data.regions[b.regionId.value];
    require(regional::mandate_slots(state) == 2 && data.realmBoard[0] == contentedRealm, "Wrong opening realm board");
    regionA.stage = town;
    regionB.stage = city;
    require(regional::mandate_slots(state) == 4, "Town and City should each add a slot");
    populate(state, a.id, 7);
    populate(state, b.id, 13);
    require(regional::collapse_population(state, a.id, 2) == 2, "Could not set up unaffiliated residents");
    auto& citizenA = a.detailedState.populationByClass.villager;
    auto& citizenB = b.detailedState.populationByClass.villager;
    citizenA.happiness.status = state.faithStage.happiness[1];
    citizenB.happiness.status = state.faithStage.happiness[2];
    citizenA.faith.tier = state.faithStage.faith[0];
    citizenB.faith.tier = state.faithStage.faith[3];
    require(measure(contentedRealm, 10) == 3, "Loyal weights must exclude unaffiliated and floor after summing regions");
    citizenB.happiness.status = state.faithStage.happiness[0];
    require(measure(contentedRealm, 1) == 5, "Negative happiness should have zero weight");
    require(measure(charterOfTowns) == 2, "Wrong stage weights");
    require(measure(faith, 10) == 3, "Wrong faith weights");
    regionA.lastNeeds[1] = {2, 1};
    require(measure(provisionedRealm) == 0, "An undersupplied region counted");
    regionA.lastNeeds[1].supplied = 2;
    require(measure(provisionedRealm) == 1, "Supplied regions did not count");

    auto& civ = state.hot.civilization;
    civ.chaos.chaosPower = 9;
    civ.chaos.lastMoonIncome.emplace().resistance = 8;
    require(measure(wardens) == 0, "Wardens paid below containment");
    civ.chaos.lastMoonIncome->resistance = 9;
    require(measure(wardens) == 1, "Resistance equal to accumulated Chaos should contain it");
    civ.research.total = 14;
    data.researchAtLastRite = 9;
    require(measure(learning) == 2, "Learning should count the window's Research once");
    data.repelledStrength = 7;
    require(measure(arms) == 7, "Arms should count Strength");

    // A fraction of a Currency token cannot fund a region and must remain in Stock.
    for (auto& stock : state.practiceStock) if (stock) *stock = 0;
    const auto host = a.detailedState.practiceSlots.slots[0];
    state.tables.at(host).practiceId = state.find_id<PracticeId>("fm_hearthBarter");
    state.practiceStock[host.value] = 0.5;
    require(measure(tribute) == 0 && state.practiceStock[host.value] == 0.5, "Tribute debited a failed payment");
    state.practiceStock[host.value] = 1.5;
    data.realmBoard = {tribute, tribute, learning, arms, charterOfTowns};
    const auto prestige = *civ.prestige;
    const auto grossIncome = civ.treasury->grossIncome;
    regional::pay_mandates(state);
    require(data.lastMandateIncome == std::array<std::uint64_t, 5>{2, 0, 2, 7, 0} &&
        state.practiceStock[host.value] == 0.5, "Mandates must pay and consume from left to right");
    require(*civ.prestige == prestige + 11 && civ.treasury->grossIncome == grossIncome + 11,
        "Mandate income did not post to the shared treasury");
    require(data.researchAtLastRite == 14 && data.repelledStrength == 0, "Timed measures were counted twice");

    const auto regions = state.tables.view(state.hot.world.regions);
    for (auto& region : regions) {
        if (region.controller == state.practiceVocabulary.player) continue;
        region.controller = state.practiceVocabulary.player;
        data.regions[region.id.value].stage = town;
        if (regional::mandate_slots(state) == 5) break;
    }
    require(regional::mandate_slots(state) == 5 && data.realmBoard.back() == charterOfTowns, "Fifth slot should reactivate");
    regionA.stage = village;
    regionB.stage = hamlet;
    regional::pay_mandates(state);
    require(regional::mandate_slots(state) == 3 && data.realmBoard[3] == arms && !data.lastMandateIncome[3],
        "Losing slots should keep inactive Mandates");

    auto rounding = state;
    auto& board = *rounding.regionalStages;
    board.realmBoard = {learning, learning};
    rounding.hot.civilization.research.total += 1;
    regional::pay_mandates(rounding);
    require(board.lastMandateIncome[0] == 0 && board.lastMandateIncome[1] == 0,
        "Each Mandate must floor its own income before credit");
}

void check_mandate_carry(RuntimeState state)
{
    auto& board = *state.regionalStages;
    board.realmBoard = {regional::MandateId::learning};
    ++state.hot.civilization.research.total;
    regional::pay_mandates(state);
    require(board.mandateCarry[0] == 1 && board.lastMandateIncome[0] == 0, "Learning did not retain its remainder");
    auto restored = admit_native_state(export_native_state(state));
    require(state_digest(restored) == state_digest(state), "Mandate carry did not survive a native save");
    auto withoutCarry = restored;
    withoutCarry.regionalStages->mandateCarry[0] = 0;
    require(state_digest(withoutCarry) != state_digest(state), "State digest omitted Mandate carry");
    for (auto* world : {&state, &restored}) {
        ++world->hot.civilization.research.total;
        regional::pay_mandates(*world);
        const auto& data = *world->regionalStages;
        require(data.mandateCarry[0] == 0 && data.lastMandateIncome[0] == 1, "Learning did not combine two moons");
    }
    require(state_digest(restored) == state_digest(state), "Restored carry paid a different amount");
}

void check_faith_scope(RuntimeState state)
{
    const auto sites = settlement::active_sites(state);
    const auto found = std::ranges::find_if(sites, [&](auto id) {
        const auto& site = settlement::site_at(state, id);
        return practice::detail::holder(state, site.regionId) == state.practiceVocabulary.external;
    });
    require(found != sites.end(), "Expected a Crown region");
    const auto id = *found;
    auto& cohort = settlement::site_at(state, id).detailedState.populationByClass.villager;
    cohort.faith = {state.faithStage.faith.front()};
    cohort.happiness.status = state.faithStage.happiness.front();
    settlement::begin_moon_turn(state, lunar_schedule_at_second(1, 1));
    state.hot.tSec = 4;
    StageContext rite{.lunar = lunar_schedule_at_second(4, 1)};
    require(run_stage(Stage::faith, state, rite), "Rite failed");
    require(!cohort.faith.collapseActive.value_or(false), "Crown should not run Bronze defection");
}

void check_territory_income(const RuntimeState& ordinary, const RuntimeState& prototype)
{
    Vassal actor{.stats = {.cunning = 2}};
    auto baseline = ordinary;
    auto variant = prototype;
    for (auto* state : {&baseline, &variant}) {
        actor.heirlooms = vassal::detail::store<decltype(actor.heirlooms)>(*state, browser::VassalHeirlooms{});
        const auto sites = vassal::detail::player_sites(*state);
        populate(*state, sites[0], 39);
        populate(*state, sites[1], 59);
        const auto gains = vassal::resolution_gains(*state, actor, "court");
        const auto territory = state->regionalStages ? 0 : 3;
        require(gains.prestige == 5 + territory && gains.territoryPrestige == territory,
            "Territory income should floor per region and apply only in the default full-map ruleset");
    }
}

using json::Value;

void check_court(RuntimeState state)
{
    using namespace vassal::detail;
    const auto candidate = read(state, state.hot.civilization.vassalLineage.pendingCandidates).front();
    const auto select = apply_action(state, {0, "settlementSelectVassal", Value(Value::Object{{"candidateIndex", Value(0.0)}})});
    require(bool(select), select.reason);
    auto& actor = state.tables.at(state.indexes.currentVassal).value;
    auto graph = read(state, actor.lifeMap.graph);
    std::vector<std::string> courts;
    const auto collect_courts = [&] {
        courts.clear();
        for (const auto& node : graph.nodes) {
            if (node.family != regional::court_family) continue;
            require(node.band == "mid" || node.band == "late", "Court appeared Early");
            courts.push_back(node.id);
        }
    };
    collect_courts();
    for (std::uint32_t i = 1; courts.size() < 2 && i <= 64; ++i) {
        auto seed = i;
        if (auto generated = action_graph(state, candidate, state.name(actor.vassalId), seed)) {
            graph = std::move(*generated);
            collect_courts();
        }
    }
    require(courts.size() >= 2, "Expected two Courts on a generated Life Map");
    const auto first = courts[0];
    const auto second = courts[1];
    std::erase_if(graph.edges, [&](const auto& edge) { return edge.fromNodeId == first; });
    graph.edges.push_back({first, second});
    replace(state, actor.lifeMap.graph, graph);
    replace(state, actor.lifeMap.availableNodeIds, browser::StringArray{first});
    actor.initialAge = 18;
    actor.stats.effectiveness = 0;
    *state.hot.civilization.prestige = 100;
    const auto initial = state;

    const auto current_node = [](const RuntimeState& world) {
        const auto& vassal = world.tables.at(world.indexes.currentVassal).value;
        const auto nodes = read(world, vassal.lifeMap.nodeStates);
        const auto active = std::ranges::find(nodes, world.name(*vassal.lifeMap.currentNodeId),
                                             &browser::LifeMapNodeStates::value_type::first);
        return active->second;
    };
    auto trial = state;
    const auto enter = Action{0, "vassalEnterLifeNode", Value(Value::Object{{"nodeId", Value(first)}})};
    require(bool(apply_action(trial, enter)), "Could not enter duplicate Court");
    Value::Array actions;
    const auto act = [&](std::string kind, std::string node, Value::Object extra = {}) {
        extra.push_back({"nodeId", Value(std::move(node))});
        Action action{state.hot.tSec, std::move(kind), Value(std::move(extra))};
        const auto result = apply_action(state, action);
        require(bool(result), result.reason);
        actions.emplace_back(Value::Object{{"tSec", Value(action.tSec)}, {"kind", Value(std::move(action.kind))},
            {"payload", std::move(action.payload)}});
    };
    act("vassalEnterLifeNode", first);
    const auto inventory = current_node(state).inventory;
    require(inventory.size() == 3 && state_digest(state) == state_digest(trial), "Court offers differed for the same seed");
    require(state.hot.rng.vassalSeed != initial.hot.rng.vassalSeed &&
        state.hot.rng.vassalLifeMapSeed == initial.hot.rng.vassalLifeMapSeed, "Court used the wrong RNG substream");
    require(std::ranges::none_of(inventory, [](const auto& offer) {
        return offer.offerId == "court:mandateOfArms" || offer.offerId == "court:mandateOfLearning";
    }), "Unclassed Vassal drew a class Mandate");
    for (const auto [identity, allowed, banned] : {
        std::tuple{browser::SpecialistClass::scholar, "court:mandateOfLearning", "court:mandateOfArms"},
        std::tuple{browser::SpecialistClass::warrior, "court:mandateOfArms", "court:mandateOfLearning"}}) {
        auto classed = trial.tables.at(trial.indexes.currentVassal).value;
        classed.classId = identity;
        auto room = current_node(trial);
        const auto offers = shop_inventory(trial, classed, room);
        require(std::ranges::find(offers, allowed, &browser::ShopOffer::offerId) != offers.end() &&
            std::ranges::find(offers, banned, &browser::ShopOffer::offerId) == offers.end(), "Court class pool was wrong");
    }
    const auto chosen = inventory.front().offerId;
    act("vassalPurchaseShopOffer", first, {{"offerId", Value(chosen)}});
    require(current_node(state).purchasedOffers.front().prestigeCost == 30 && *state.hot.civilization.prestige == 100 &&
        !state.regionalStages->realmBoard[1], "Court purchase should stage into the first empty slot");
    const auto other = inventory.back().offerId;
    require(apply_action(state, {0, "vassalPurchaseShopOffer",
        Value(Value::Object{{"nodeId", Value(first)}, {"offerId", Value(other)}})}).reason == "mandateAlreadyPurchased",
        "Court allowed a second purchase");
    act("vassalUndoShopPurchase", first, {{"offerId", Value(chosen)}});
    require(current_node(state).inventory.front().offerId == chosen && current_node(state).purchasedOffers.empty(),
        "Undo did not restore Court inventory");
    act("vassalPurchaseShopOffer", first, {{"offerId", Value(chosen)}});
    auto restored = admit_native_state(export_native_state(state));
    require(state_digest(restored) == state_digest(state), "Staged Court purchase did not round-trip");
    const Action confirm{0, "vassalConfirmLifeNode", Value(Value::Object{{"nodeId", Value(first)}})};
    require(bool(apply_action(restored, confirm)), "Restored Court purchase could not confirm");
    act(confirm.kind, first);
    require(state_digest(restored) == state_digest(state), "Restored Court confirmation differed");
    const auto* installed = regional::find_mandate(state, std::string_view(chosen).substr(6));
    const auto& pending = state.tables.at(state.indexes.currentVassal).value.lifeMap.pendingResolution;
    require(state.regionalStages->realmBoard[1] == installed->key && *state.hot.civilization.prestige == 70 &&
        pending && pending->resolveSec == 160, "Court should commit one Mandate and resolve in five years");
    while (state.hot.tSec < 160) require(advance_one_second(state), "Court fixture ended before node resolution");

    act("vassalEnterLifeNode", second);
    require(state.regionalStages->mandateCarry[0] > 0, "Court fixture has no carry to discard");
    const auto choices = current_node(state).inventory;
    const auto replacement = std::ranges::find_if(choices, [](const auto& offer) { return offer.offerId != "court:contentedRealm"; });
    const auto before = *state.hot.civilization.prestige;
    act("vassalPurchaseShopOffer", second, {{"offerId", Value(replacement->offerId)}, {"toIndex", Value(0.0)}});
    require(current_node(state).purchasedOffers.front().prestigeCost == 40, "Court replacement price differed");
    act("vassalConfirmLifeNode", second);
    const auto* def = regional::find_mandate(state, std::string_view(replacement->offerId).substr(6));
    require(*state.hot.civilization.prestige == before - 40 && state.regionalStages->realmBoard[0] == def->key,
        "Court replacement did not discard the prior Mandate");
    require(state.regionalStages->mandateCarry[0] == 0, "Court replacement retained the prior Mandate carry");
    const auto journal = ActionJournal::from_json(Value(std::move(actions)));
    const auto rebuilt = rebuildStateAtSecond(initial, journal, 160);
    require(rebuilt.result && state_digest(*rebuilt.state) == state_digest(state), "Court replay differed");
    const auto saved = export_native_state(state);
    restored = admit_native_state(saved);
    require(json::stringify(export_native_state(restored)) == json::stringify(saved) &&
        state_digest(restored) == state_digest(state), "Purchased board did not round-trip");
}

void check_reprieve(RuntimeState state, bool prototype)
{
    using namespace vassal::detail;
    const auto result = apply_action(state, {0, "settlementSelectVassal", Value(Value::Object{{"candidateIndex", Value(0.0)}})});
    require(bool(result), result.reason);
    auto& actor = state.tables.at(state.indexes.currentVassal).value;
    const auto def = std::ranges::find(heirloomDefs, "mandateOfHeaven", &HeirloomDef::id);
    const auto label = prototype ? "Reprieve" : "Mandate of Heaven";
    require(heirloom_label(state, *def) == label, "Wrong protection Heirloom label");
    const auto acquired = acquire_relic(state, actor, def->id, Value(Value::Object{{"destination", Value(std::string("equip"))}}), true);
    require(bool(acquired), acquired.reason);
    browser::LifeMapNodeState node{.family = "crisis"};
    const browser::LifeMapOption danger{.id = "test-danger", .immediateDeathChance = 1.0};
    require(bool(commit_node_choice(state, actor, node, danger, 0)), "Danger resolution failed");
    require(node.mandatePreventedDeath.value_or(false) && state.indexes.currentVassal, "Protection behavior changed");
    const auto vassals = export_runtime(state).civilization.vassalLineage.vassalsById;
    const auto& events = vassals.front().second.lifeEvents;
    require(std::ranges::any_of(events, [&](const auto& event) {
        return event.text == std::string(label) + " prevented a fatal Crisis.";
    }), "Protection event used the wrong label");
}

} // namespace

int main(int argc, char** argv)
{
    try {
        require(argc == 2, "Expected opening fixture");
        const auto fixture = json::parse(waffle::tools::read_file(argv[1]));
        const auto* capture = fixture.find("gameConfig");
        const auto config = browser::import_game_config(*capture);
        auto ordinary = build_new_game(1, config, capture);
        const auto plain = export_native_state(ordinary);
        require(!plain.find("nativePrototype"), "Default save has a prototype extension");
        require(json::sha256_value(plain) == "5397bb4298029e816d4cfc900dd3fd66c0df3dbc5add1f1ddda146e24d34d0b7",
            "Default opening canonical hash changed");
        const auto prototype = build_new_game(1, config, capture, true);
        check_content(prototype);
        check_growth(prototype);
        check_food_room(prototype);
        check_population_loss(prototype);
        check_collapse_variants(*capture);
        check_life_stage_transitions(*capture);
        check_holding_attribution(prototype);
        check_shop(prototype);
        check_replay(prototype);
        check_mandate_measures(prototype);
        check_mandate_carry(prototype);
        check_faith_scope(prototype);
        check_territory_income(ordinary, prototype);
        check_court(prototype);
        check_reprieve(ordinary, false);
        check_reprieve(prototype, true);
        std::cout << "Regional stages checks passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
