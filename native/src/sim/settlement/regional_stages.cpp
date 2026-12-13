#include "sim/settlement/regional_stages.hpp"

#include "sim/content/compiled_content.hpp"
#include "sim/practice/stock.hpp"
#include "sim/settlement/population.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace waffle::sim::regional {
namespace {

using core::json::Value;
using content::Activation;
using namespace runtime;

constexpr std::array workCards{
    "bowmaking", "fm_commonMeasures", "papermaking", "scarredShields", "weaponsmithing",
    "fm_ragPulping", "doomsdayChronicle", "observation", "forage", "measuredRations", "pastoralism",
    "trailProvisioning", "fm_handQuern", "fm_hearthBarter", "rm_scrubForaging", "patternCarving",
    "fm_guildFees", "fe_roadRequisition", "fm_scrapGathering", "fe_salvageDetail", "trophyRubbings"};
constexpr std::array influenceCards{
    "fm_openLessons", "fm_publicDrills", "fm_seigneurialMuster", "fe_barrackLevy", "fm_debtService",
    "fm_closedSchool", "fm_frontierRelief", "fe_rationRoll", "fe_capitalDole", "fm_civicRegisters",
    "fm_sharedWorkshops", "fe_billetingOrders", "fm_oathSupper", "fm_courtGossip", "fm_forcedPageantry",
    "fe_officersFeast", "fe_victoryProcession", "fm_publicDisputation", "fm_ransomedKin", "fm_shieldEscorts",
    "fm_travellingTutors", "fe_borderOaths", "fm_roadsideAlms", "fm_swornPatrols", "fe_curfewRounds"};

bool lunar(Activation activation)
{
    return activation >= Activation::birth && activation <= Activation::death;
}

Activation remap(std::string_view id, Activation original)
{
    if (!lunar(original)) return original;
    if (std::ranges::find(workCards, id) != workCards.end()) return Activation::work;
    if (std::ranges::find(influenceCards, id) != influenceCards.end()) return Activation::influence;
    if (id == "fm_spoiledStores") return Activation::feast;
    if (id == "monsterHunting") return Activation::reckoning;
    // The capture also contains closed-pool legacy Practices.
    return original == Activation::faith ? Activation::rite : Activation::work;
}

const Value& required(const Value& object, std::string_view key)
{
    const auto* field = object.find(key);
    if (!field) throw std::invalid_argument("Missing regional stages field " + std::string(key));
    return *field;
}

unsigned whole(const Value& value, unsigned max)
{
    const auto number = value.as_number();
    if (!(number >= 0 && number <= max && number == std::floor(number)))
        throw std::invalid_argument("Invalid regional stages integer");
    return static_cast<unsigned>(number);
}

bool met(const Region& region, const StageSettings& target)
{
    return std::ranges::all_of(target.needs, [&](Need need) {
        const auto& supply = region.lastNeeds[static_cast<unsigned>(need)];
        const auto amount = need == Need::edible ? 1u : target.needAmount;
        return supply.supplied >= amount;
    });
}

} // namespace

bool removes_structure(std::string_view id)
{
    constexpr std::array removed{"mudHouses", "timberHouse", "stoneHouse", "longhouse",
                                  "fm_crumblingCottages", "fm_crowdedTenement"};
    return std::ranges::find(removed, id) != removed.end();
}

void compile(CompiledContent& compiled)
{
    compiled.mandates = mandate_content();
    compiled.mandateProtectionLabel = "Reprieve";
    auto& tables = compiled.tables;
    auto practices = tables.view(compiled.values.gamepieces.practices);
    compiled.originalLunarTiming.resize(practices.size(), Activation::season);
    for (auto& row : practices) {
        auto& def = row.value;
        const auto id = compiled.ids.get<PracticeId>().at(row.key.value);
        auto& origin = compiled.originalLunarTiming[row.key.value];
        auto& activation = def.activation;
        const auto change = [&](Activation& timing) {
            if (lunar(timing)) origin = timing;
            timing = remap(id, timing);
            def.activationMask |= content::mask_bit(timing);
        };
        def.activationMask = 0;
        if (lunar(activation.type)) {
            activation.stage.reset();
            def.stageMask = 1;
        }
        change(activation.type);
        if (activation.also) for (auto& timing : tables.view(*activation.also)) change(timing);
        if (def.populationCondition == content::PopulationCondition::housed)
            def.populationCondition = content::PopulationCondition::stageSupplied;
        if (id == "fe_rationRoll" || id == "fe_capitalDole") def.populationCondition = content::PopulationCondition::fed;
        for (auto& effect : tables.view(def.effects)) {
            if (auto* convert = std::get_if<content::PracticeEffectconvertPopulation>(&effect); convert && convert->filter)
                convert->filter->classId.reset();
        }
    }
    for (auto& row : tables.view(compiled.values.gamepieces.structures)) {
        row.value.housing.reset();
        row.value.construction.activation.type = Activation::work;
    }
    compiled.values.settings.values.phaseDurationSec = 1;
}

void start(RuntimeState& state, std::span<const int> provinces)
{
    state.regionalStages->researchAtLastRite = state.hot.civilization.research.total;
    auto& regional = state.regionalStages->regions;
    const auto world = state.tables.view(state.hot.world.regions);
    const auto capital = state.hot.civilization.remnant->capitalRegionId;
    for (auto& site : state.tables.view(state.hot.world.sites)) {
        const auto id = site.regionId;
        auto& entry = regional.at(id.value);
        const auto& totals = settlement::population_totals(state, site.id).byResidency;
        const auto population = totals[0].total() + totals[1].total();
        if (world[id.value].controller == state.practiceVocabulary.player) entry.stage = Stage::village;
        else if (id == capital) entry.stage = Stage::town;
        else if (site.simulationMode == state.find_id<SiteModeId>("ruin") || !population) entry.stage = Stage::hamlet;
        else if (std::ranges::find(provinces, static_cast<int>(id.value)) != provinces.end()) entry.stage = Stage::village;
        else {
            const auto fit = std::ranges::find_if(settings, [&](const auto& row) { return population <= row.cap; });
            entry.stage = fit == settings.end() ? Stage::city : static_cast<Stage>(fit - settings.begin());
        }
        site.detailedState.unlockedPracticeSlots = settings_for(entry.stage).slots;
    }
}

Value export_extension(const RuntimeState& state)
{
    Value regions(Value::Object{});
    const auto world = state.tables.view(state.hot.world.regions);
    for (const auto& entry : world) {
        const auto& region = state.regionalStages->regions.at(entry.id.value);
        Value needs(Value::Object{});
        for (std::size_t i = 0; i < need_names.size(); ++i) {
            const auto& supply = region.lastNeeds[i];
            if (!supply.required) continue;
            Value reading(Value::Object{{"required", Value(double(supply.required))}, {"supplied", Value(supply.supplied)}});
            if (!supply.sources.empty()) {
                Value::Array sources;
                for (const auto source : supply.sources) sources.emplace_back(std::string(state.name(source)));
                reading.set("sources", Value(std::move(sources)));
            }
            needs.set(std::string(need_names[i]), std::move(reading));
        }
        regions.set(std::string(state.name(entry.id)), Value(Value::Object{
            {"stage", Value(std::string(settings_for(region.stage).name))},
            {"needStreak", Value(double(region.needStreak))}, {"lastNeeds", std::move(needs)}}));
    }
    const auto& data = *state.regionalStages;
    Value::Array board, income, carry;
    for (std::size_t slot = 0; slot < max_mandate_slots; ++slot) {
        const auto mandate = data.realmBoard[slot];
        board.push_back(mandate ? Value(std::string(mandate_definition(state, *mandate).id)) : Value{});
        income.emplace_back(double(data.lastMandateIncome[slot]));
        carry.emplace_back(double(data.mandateCarry[slot]));
    }
    Value extension(Value::Object{{"rulesetId", Value(std::string(ruleset_id))},
        {"schema", Value(double(schema))}, {"regions", std::move(regions)},
        {"realmBoard", Value(std::move(board))}, {"lastMandateIncome", Value(std::move(income))},
        {"mandateCarry", Value(std::move(carry))},
        {"researchAtLastRite", Value(data.researchAtLastRite)}, {"repelledStrength", Value(data.repelledStrength)}});
    if (data.mandateDivisor) extension.set("mandateDivisor", Value(double(*data.mandateDivisor)));
    if (data.tripledOutput != Output::normal)
        extension.set("tripledOutput", Value(std::string(output_names[static_cast<unsigned>(data.tripledOutput)])));
    if (data.collapse != Collapse::defect)
        extension.set("collapse", Value(std::string(collapse_names[static_cast<unsigned>(data.collapse)])));
    return extension;
}

void import_extension(RuntimeState& state, const Value& extension)
{
    if (!state.hot.rulesetId || required(extension, "rulesetId").as_string() != ruleset_id ||
        required(extension, "schema").as_number() != schema)
        throw std::invalid_argument("Unknown native prototype ruleset or schema");
    const auto& regions = required(extension, "regions");
    auto& target = state.regionalStages->regions;
    if (regions.as_object().size() != target.size()) throw std::invalid_argument("Invalid regional stages region count");
    for (const auto& row : state.tables.view(state.hot.world.regions)) {
        const auto& record = required(regions, state.name(row.id));
        auto& region = target.at(row.id.value);
        const auto& stage = required(record, "stage").as_string();
        const auto found = std::ranges::find(settings, stage, &StageSettings::name);
        if (found == settings.end()) throw std::invalid_argument("Unknown regional stage");
        region.stage = static_cast<Stage>(found - settings.begin());
        region.needStreak = whole(required(record, "needStreak"), advance_moons - 1);
        for (const auto& need : required(record, "lastNeeds").as_object()) {
            const auto name = std::ranges::find(need_names, need.key);
            if (name == need_names.end()) throw std::invalid_argument("Unknown regional stage need");
            const auto amount = whole(required(need.value, "required"), settings.back().needAmount);
            const auto supplied = required(need.value, "supplied").as_number();
            if (!(amount > 0 && supplied >= 0 && supplied <= amount))
                throw std::invalid_argument("Invalid regional stages supply");
            auto& supply = region.lastNeeds[name - need_names.begin()];
            supply = {amount, supplied};
            if (const auto* sources = need.value.find("sources")) {
                for (const auto& source : sources->as_array()) {
                    const auto id = state.find_id<RegionId>(source.as_string());
                    if (!id || id.value >= target.size() || std::ranges::find(supply.sources, id) != supply.sources.end())
                        throw std::invalid_argument("Invalid regional stages supplier");
                    supply.sources.push_back(id);
                }
            }
        }
    }
    for (const auto& site : state.tables.view(state.hot.world.sites)) {
        if (site.detailedState.unlockedPracticeSlots != settings_for(target[site.regionId.value].stage).slots ||
            state.indexes.sites[site.id.value].byResidency[1].total() != 0)
            throw std::invalid_argument("Invalid regional stages slots or residency");
    }
    auto& data = *state.regionalStages;
    if (const auto* divisor = extension.find("mandateDivisor")) {
        data.mandateDivisor = whole(*divisor, 1000000);
        if (!*data.mandateDivisor) throw std::invalid_argument("Invalid Mandate divisor");
    }
    if (const auto* output = extension.find("tripledOutput")) {
        const auto found = std::ranges::find(output_names, output->as_string());
        if (found == output_names.end()) throw std::invalid_argument("Invalid tripled output");
        data.tripledOutput = static_cast<Output>(found - output_names.begin());
    }
    if (const auto* collapse = extension.find("collapse")) {
        const auto found = std::ranges::find(collapse_names, collapse->as_string());
        if (found == collapse_names.end()) throw std::invalid_argument("Invalid collapse variant");
        data.collapse = static_cast<Collapse>(found - collapse_names.begin());
    }
    const auto& board = required(extension, "realmBoard").as_array();
    const auto& income = required(extension, "lastMandateIncome").as_array();
    const auto& carry = required(extension, "mandateCarry").as_array();
    if (board.size() != max_mandate_slots || income.size() != max_mandate_slots || carry.size() != max_mandate_slots)
        throw std::invalid_argument("Invalid realm board slot count");
    for (std::size_t slot = 0; slot < max_mandate_slots; ++slot) {
        data.realmBoard[slot].reset();
        if (board[slot].kind() != Value::Kind::null) {
            const auto* def = find_mandate(state, board[slot].as_string());
            if (!def) throw std::invalid_argument("Unknown realm board Mandate");
            data.realmBoard[slot] = def->key;
        }
        const auto amount = income[slot].as_number();
        if (!(amount >= 0 && amount < 0x1p53 && amount == std::floor(amount)))
            throw std::invalid_argument("Invalid Mandate income");
        data.lastMandateIncome[slot] = static_cast<std::uint64_t>(amount);
        const auto def = data.realmBoard[slot];
        const auto maxCarry = def ? mandate_divisor(state, mandate_definition(state, *def).prestigeIncome) - 1 : 0;
        data.mandateCarry[slot] = whole(carry[slot], maxCarry);
    }
    data.researchAtLastRite = required(extension, "researchAtLastRite").as_number();
    data.repelledStrength = required(extension, "repelledStrength").as_number();
    if (!(std::isfinite(data.researchAtLastRite) && data.researchAtLastRite >= 0 &&
          std::isfinite(data.repelledStrength) && data.repelledStrength >= 0))
        throw std::invalid_argument("Invalid Mandate measurement window");
}

bool upkeep_met(const Region& region) { return met(region, settings_for(region.stage)); }

bool needs_met(const Region& region)
{
    return std::ranges::all_of(region.lastNeeds, [](const auto& need) { return need.supplied >= need.required; });
}

void clear_meal_suppliers(RuntimeState& state)
{
    for (auto& region : state.regionalStages->regions)
        region.lastNeeds[static_cast<unsigned>(Need::edible)].sources.clear();
}

void supply_needs(RuntimeState& state)
{
    const auto edible = static_cast<unsigned>(Need::edible);
    for (auto& region : state.regionalStages->regions)
        for (std::size_t i = 0; i < region.lastNeeds.size(); ++i) {
            auto& supply = region.lastNeeds[i];
            supply.required = 0;
            supply.supplied = 0;
            if (i != edible) supply.sources.clear();
        }
    for (const auto id : settlement::active_sites(state)) {
        const auto& site = settlement::site_at(state, id);
        auto& region = state.regionalStages->regions[site.regionId.value];
        const auto rank = static_cast<unsigned>(region.stage);
        const auto population = settlement::population_totals(state, id).byResidency[0].total();
        // For a shared need, the higher proving amount also covers upkeep.
        const auto plan = [&](const StageSettings& target) {
            for (const auto need : target.needs)
                region.lastNeeds[static_cast<unsigned>(need)].required = need == Need::edible ? 1 : target.needAmount;
        };
        plan(settings[rank]);
        if (rank + 1 < settings.size() && population >= settings[rank + 1].threshold) plan(settings[rank + 1]);
        for (std::size_t i = 0; i < region.lastNeeds.size(); ++i) {
            auto& need = region.lastNeeds[i];
            if (!need.required) {
                need.sources.clear();
                continue;
            }
            if (i == edible) {
                const auto& relief = site.detailedState.mealRelief;
                need.supplied = relief && relief->fullyFed ? 1 : 0;
            } else {
                need.supplied = practice::consume_stage_stock(state, site, state.find_id<TraitId>(need_names[i]),
                    need.required, need.sources);
            }
        }
    }
}

void advance_stages(RuntimeState& state)
{
    const auto player = state.practiceVocabulary.player;
    const auto regions = state.tables.view(state.hot.world.regions);
    for (auto& site : state.tables.view(state.hot.world.sites)) {
        const auto id = site.regionId;
        auto& region = state.regionalStages->regions[id.value];
        const auto next = static_cast<unsigned>(region.stage) + 1;
        const auto population = settlement::population_totals(state, site.id).byResidency[0].total();
        if (regions[id.value].controller != player || site.neutral || next == settings.size() ||
            population < settings[next].threshold || !upkeep_met(region) || !met(region, settings[next])) {
            region.needStreak = 0;
            continue;
        }
        if (++region.needStreak < advance_moons) continue;
        region.stage = static_cast<Stage>(next);
        region.needStreak = 0;
        site.detailedState.unlockedPracticeSlots = settings[next].slots;
        practice::EventData event{};
        event.fields.amount = next;
        practice::emit(state, practice::EventKind::stageAdvanced, id, event);
    }
}

std::uint64_t birth_room(const RuntimeState& state, RegionId id, std::uint64_t population)
{
    const auto& region = state.regionalStages->regions[id.value];
    const auto cap = settings_for(region.stage).cap;
    return upkeep_met(region) && population < cap ? cap - population : 0;
}

namespace {

enum class PopulationChange { starvation, defection, emigration, returnToHolder };

double change_population(RuntimeState& state, SiteId id, double count, PopulationChange change)
{
    if (count <= 0) return 0;
    auto& site = settlement::site_at(state, id);
    const auto& populations = site.detailedState.populationByClass;
    using settlement::PopulationBin;
    struct Scratch {
        std::vector<PopulationBin> bins, eligible, selected, removed;
        settlement::LedgerScratch ledger;
    };
    thread_local Scratch work;
    settlement::collect_population(state, populations, work.bins);
    const auto unaffiliated = state.practiceVocabulary.neutral;
    const auto holder = practice::detail::holder(state, site.regionId);
    double lost = 0;
    const auto take = [&](auto filter, double wanted) {
        work.eligible.clear();
        std::ranges::copy_if(work.bins, std::back_inserter(work.eligible), filter);
        settlement::allocate_population(state, work.eligible, wanted, work.selected, work.ledger);
        settlement::remove_population(work.bins, work.selected, work.removed);
        for (auto bin : work.removed) {
            lost += static_cast<double>(bin.count);
            if (change == PopulationChange::defection || change == PopulationChange::returnToHolder) {
                bin.key.allegiance = change == PopulationChange::defection ? unaffiliated : holder;
                work.bins.push_back(bin);
            }
        }
    };
    const auto adult = state.populationVocabulary.stages[0];
    if (change == PopulationChange::returnToHolder) {
        const auto eligible = [&](const auto& bin) { return bin.key.kind == adult && bin.key.allegiance == unaffiliated; };
        double population = 0;
        for (const auto& bin : work.bins) if (eligible(bin)) population += static_cast<double>(bin.count);
        take(eligible, std::ceil(population * count));
    } else if (change == PopulationChange::emigration) {
        // Happiness is one record per region, so every adult is equally unhappy:
        // emigrants leave in proportion across allegiances, keeping the holder's share.
        take([&](const auto& bin) { return bin.key.kind == adult; }, count);
    } else if (change != PopulationChange::starvation) {
        take([&](const auto& bin) { return bin.key.kind == adult && bin.key.allegiance == holder && holder != unaffiliated; }, count);
        if (lost < count)
            take([&](const auto& bin) { return bin.key.kind == adult && bin.key.allegiance != holder && bin.key.allegiance != unaffiliated; }, count - lost);
    } else {
        take([](const auto&) { return true; }, count);
    }
    if (!lost) return 0;
    using Cause = settlement::PopulationCause;
    const auto cause = change == PopulationChange::defection ? Cause::defection :
        change == PopulationChange::emigration ? Cause::emigration :
        change == PopulationChange::returnToHolder ? Cause::returnToHolder : Cause::starvation;
    settlement::write_population_bins(state, id, work.bins, work.ledger, true, cause);
    if (change == PopulationChange::emigration)
        state.hot.civilization.chaos.pendingLosses.externalEmigrants += lost;
    if (change != PopulationChange::starvation) return lost;

    auto& history = site.detailedState.history;
    if (!history) history.emplace();
    history->deaths = history->deaths.value_or(0) + lost;
    history->lastDeathSec = state.hot.tSec;
    history->lastDeathCount = lost;
    if (holder == state.practiceVocabulary.player) state.hot.civilization.chaos.pendingLosses.prematureDeaths += lost;
    practice::EventData event{};
    event.fields.amount = lost;
    event.fields.premature = true;
    practice::emit(state, practice::EventKind::populationDied, site.regionId, event);
    return lost;
}

} // namespace

void starve_population(RuntimeState& state, SiteId site, double count)
{
    change_population(state, site, count, PopulationChange::starvation);
}

double collapse_population(RuntimeState& state, SiteId site, double count)
{
    const auto change = state.regionalStages->collapse == Collapse::emigrate
        ? PopulationChange::emigration : PopulationChange::defection;
    return change_population(state, site, count, change);
}

void rejoin_holder(RuntimeState& state, SiteId site, double rate)
{
    change_population(state, site, rate, PopulationChange::returnToHolder);
}

std::array<double, 4> shop_odds(Stage stage, double research, bool discovery)
{
    std::array<double, 4> odds{};
    const auto cap = static_cast<unsigned>(stage);
    if (!cap) {
        odds.front() = 1;
        return odds;
    }
    const auto& row = settings_for(stage);
    const auto progress = std::clamp((research - row.researchThreshold) /
        (row.researchFullThreshold - row.researchThreshold), 0.0, 1.0);
    odds[cap] = .1 + .4 * progress + (discovery ? .25 : 0);
    std::fill_n(odds.begin(), cap, (1 - odds[cap]) / cap);
    return odds;
}

} // namespace waffle::sim::regional
