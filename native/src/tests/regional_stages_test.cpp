#include "sim/practice/detail.hpp"
#include "sim/settlement/prelude.hpp"
#include "sim/step/replay.hpp"
#include "sim/step/stages.hpp"
#include "sim/vassal/detail.hpp"
#include "sim/world/new_game.hpp"
#include "tools/json_file.hpp"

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
        check_population_loss(prototype);
        check_shop(prototype);
        check_replay(prototype);
        std::cout << "Regional stages checks passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
