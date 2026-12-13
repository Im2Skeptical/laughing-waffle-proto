#include "sim/browser/detail/json_path.hpp"
#include "sim/browser/generated/game_state.hpp"
#include "sim/stages/housing.hpp"
#include "sim/state/runtime_state.hpp"
#include "sim/step/advance_second.hpp"
#include "sim/step/stages.hpp"
#include "sim/settlement/site_access.hpp"
#include "sim/vassal/detail.hpp"
#include "sim/vassal/presentation.hpp"
#include "sim/world/new_game.hpp"
#include "tools/json_file.hpp"
#include "tools/parity_masks.hpp"
#include "tools/parity_run.hpp"
#include "tools/replay_checks.hpp"
#include "tools/reference_topology.hpp"
#include "tools/regional_bot.hpp"
#include "tools/timegraph_tool.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cmath>
#include <functional>
#include <iostream>
#include <map>
#include <tuple>

namespace {

namespace json = waffle::core::json;
namespace browser = waffle::sim::browser;
namespace sim = waffle::sim;
namespace runtime = waffle::sim::runtime;
using browser::detail::index_path;
using browser::detail::property_path;
using waffle::tools::read_file;
using waffle::tools::write_file;
using json::Value;

std::size_t leaf_count(const Value* value)
{
    if (!value) return 0;
    std::size_t count = 0;
    if (value->kind() == Value::Kind::array) {
        for (const auto& child : value->as_array()) count += leaf_count(&child);
    } else if (value->kind() == Value::Kind::object) {
        for (const auto& property : value->as_object()) count += leaf_count(&property.value);
    }
    return std::max<std::size_t>(1, count);
}

struct Diff {
    std::size_t differing_leaves = 0;
    std::string first_path;
};

void compare(Diff& diff, const std::string& path, const Value* left, const Value* right)
{
    if (left && right && left->kind() == right->kind()) {
        switch (left->kind()) {
        case Value::Kind::null: return;
        case Value::Kind::boolean:
            if (left->as_bool() == right->as_bool()) return;
            break;
        case Value::Kind::number:
            if (left->as_number() == right->as_number()) return;
            break;
        case Value::Kind::string:
            if (left->as_string() == right->as_string()) return;
            break;
        case Value::Kind::array: {
            const auto& a = left->as_array();
            const auto& b = right->as_array();
            for (std::size_t i = 0; i < std::max(a.size(), b.size()); ++i)
                compare(diff, index_path(path, i), i < a.size() ? &a[i] : nullptr, i < b.size() ? &b[i] : nullptr);
            return;
        }
        case Value::Kind::object: {
            struct Children {
                std::string_view key;
                const Value* left = nullptr;
                const Value* right = nullptr;
            };
            std::map<std::u16string, Children> children;
            for (const auto& prop : left->as_object()) {
                auto& child = children[json::utf16_sort_key(prop.key)];
                child.key = prop.key;
                child.left = &prop.value;
            }
            for (const auto& prop : right->as_object()) {
                auto& child = children[json::utf16_sort_key(prop.key)];
                child.key = prop.key;
                child.right = &prop.value;
            }
            for (const auto& entry : children) {
                const auto& child = entry.second;
                compare(diff, property_path(path, child.key), child.left, child.right);
            }
            return;
        }
        }
    }
    if (diff.differing_leaves == 0) diff.first_path = path;
    diff.differing_leaves += std::max(leaf_count(left), leaf_count(right));
}

int diff_files(const Value& left, const Value& right)
{
    Diff diff;
    compare(diff, "$", &left, &right);
    if (diff.differing_leaves == 0) {
        std::cout << "State values match.\n";
        return 0;
    }
    std::cout << diff.differing_leaves << " differing leaves.\n"
              << "First divergent path: " << diff.first_path << '\n';
    return 1;
}

#include "sim/state/mirror_fields.generated.inc"

// Bytes outside the enclosing object, counting live elements rather than
// vector capacity and excluding allocator/control-block overhead.
template<class T>
std::size_t mirror_dynamic_bytes(const T& value)
{
    if constexpr (std::is_same_v<T, std::string>) {
        const auto* begin = reinterpret_cast<const char*>(&value);
        const std::less<const void*> less;
        return less(value.data(), begin) || !less(value.data(), begin + sizeof(value))
            ? value.size() + 1 : 0;
    } else if constexpr (std::is_same_v<T, Value>) {
        switch (value.kind()) {
        case Value::Kind::string: return mirror_dynamic_bytes(value.as_string());
        case Value::Kind::array: return mirror_dynamic_bytes(value.as_array());
        case Value::Kind::object: return mirror_dynamic_bytes(value.as_object());
        default: return 0;
        }
    } else if constexpr (std::is_same_v<T, Value::Property>) {
        return mirror_dynamic_bytes(value.key) + mirror_dynamic_bytes(value.value);
    } else if constexpr (requires { value.has_key(); }) {
        return value.has_key() ? mirror_dynamic_bytes(value.value()) : 0;
    } else if constexpr (requires { value.has_value(); }) {
        return value ? mirror_dynamic_bytes(*value) : 0;
    } else if constexpr (requires { value.first; value.second; }) {
        return mirror_dynamic_bytes(value.first) + mirror_dynamic_bytes(value.second);
    } else if constexpr (std::ranges::range<T>) {
        std::size_t bytes = 0;
        if constexpr (requires { value.capacity(); }) bytes = value.size() * sizeof(typename T::value_type);
        for (const auto& element : value) bytes += mirror_dynamic_bytes(element);
        return bytes;
    } else if constexpr (requires { value.valueless_by_exception(); }) {
        return std::visit([](const auto& member) { return mirror_dynamic_bytes(member); }, value);
    } else if constexpr (requires { typename std::tuple_size<T>::type; }) {
        return std::apply([](const auto&... members) {
            return (std::size_t{0} + ... + mirror_dynamic_bytes(members));
        }, value);
    } else if constexpr (requires { mirror_fields(value, [](const auto&) {}); }) {
        std::size_t bytes = 0;
        mirror_fields(value, [&](const auto& field) { bytes += mirror_dynamic_bytes(field); });
        return bytes;
    } else {
        return 0;
    }
}


sim::RuntimeState admit_parity_state(const Value& input, const std::filesystem::path& topologyDir)
{
    const auto state = browser::import_game_state(input);
    const auto topology = waffle::tools::reference_topology_override(
        topologyDir, WAFFLE_REFERENCE_TOPOLOGY_DIR, state.world.definitionId);
    return sim::admit_runtime(state, topology ? &*topology : nullptr, input.find("gameConfig"));
}

struct StepOptions {
    std::filesystem::path from, expectDir, masks, report, topologyDir, actions;
    std::optional<std::size_t> warmup;
    std::size_t seconds{};
    bool time{}, pause{};
};

StepOptions parse_step_options(int argc, char** argv)
{
    StepOptions options;
    for (int index = 2; index < argc; ++index) {
        const std::string_view flag = argv[index];
        if (flag == "--time" && !options.time) {
            options.time = true;
            continue;
        }
        if (flag == "--pause" && !options.pause) {
            options.pause = true;
            continue;
        }
        if (index + 1 == argc) throw std::invalid_argument("step: missing value for " + std::string(flag));
        const std::string_view value = argv[++index];
        if (flag == "--from" && options.from.empty()) options.from = value;
        else if (flag == "--expect-dir" && options.expectDir.empty()) options.expectDir = value;
        else if (flag == "--masks" && options.masks.empty()) options.masks = value;
        else if (flag == "--report" && options.report.empty()) options.report = value;
        else if (flag == "--topology-dir" && options.topologyDir.empty()) options.topologyDir = value;
        else if (flag == "--actions" && options.actions.empty()) options.actions = value;
        else if (flag == "--warmup" && !options.warmup) {
            const auto end = value.data() + value.size();
            std::size_t seconds{};
            const auto parsed = std::from_chars(value.data(), end, seconds);
            if (parsed.ec != std::errc{} || parsed.ptr != end)
                throw std::invalid_argument("step: --warmup must be a nonnegative integer");
            options.warmup = seconds;
        }
        else if (flag == "--seconds" && options.seconds == 0) {
            const auto end = value.data() + value.size();
            const auto parsed = std::from_chars(value.data(), end, options.seconds);
            if (parsed.ec != std::errc{} || parsed.ptr != end || options.seconds == 0)
                throw std::invalid_argument("step: --seconds must be a positive integer");
        } else {
            throw std::invalid_argument("step: unknown or repeated option " + std::string(flag));
        }
    }
    if (options.from.empty() || options.expectDir.empty() || options.masks.empty() || options.seconds == 0)
        throw std::invalid_argument("Usage: waffle_parity step --from <state.json> --seconds <k> "
                                    "--expect-dir <directory> --masks <masks.json> "
                                    "[--warmup <k>] [--actions <journal.json>] [--pause] [--report <path>] "
                                    "[--time] [--topology-dir <directory>]");
    if (!options.actions.empty() && options.time)
        throw std::invalid_argument("step: use run --report to time replay with actions");
    return options;
}

struct StepTiming {
    std::size_t steps{};
    double microseconds{};
};

struct StageTiming {
    using Clock = std::chrono::steady_clock;
    struct Sample {
        Clock::duration elapsed{};
        std::size_t calls{};
    };
    std::array<Sample, static_cast<std::size_t>(sim::Stage::final_flush) + 1> stages{};
    Clock::time_point start;

    static void observe(void* context, sim::Stage stage, bool entering)
    {
        auto& timer = *static_cast<StageTiming*>(context);
        const auto now = Clock::now();
        if (entering) timer.start = now;
        else {
            auto& sample = timer.stages[static_cast<std::size_t>(stage)];
            sample.elapsed += now - timer.start;
            ++sample.calls;
        }
    }
};

StepTiming time_steps(const sim::RuntimeState& initial, std::size_t seconds)
{
    using Clock = std::chrono::steady_clock;
    const std::size_t batches = std::clamp<std::size_t>(100000 / seconds, 1, 256);
    StepTiming timing;
    for (std::size_t batch = 0; batch < batches; ++batch) {
        auto state = initial;
        std::size_t advanced = 0;
        const auto begin = Clock::now();
        while (advanced < seconds && sim::advance_one_second(state)) ++advanced;
        const auto elapsed = Clock::now() - begin;
        timing.steps += advanced;
        timing.microseconds += std::chrono::duration<double, std::micro>(elapsed).count();
    }
    return timing;
}

void report_stage_timing(const sim::RuntimeState& initial, std::size_t seconds, Value& report)
{
    const std::size_t batches = std::clamp<std::size_t>(100000 / seconds, 1, 256);
    StageTiming timing;
    std::size_t steps = 0;
    for (std::size_t batch = 0; batch < batches; ++batch) {
        auto state = initial;
        for (std::size_t i = 0; i < seconds && sim::advance_one_second(state, StageTiming::observe, &timing); ++i)
            ++steps;
    }
    Value stages(Value::Object{});
    std::cout << "Stage timing (us/sim-second, calls in " << steps << " timed advances):\n";
    for (std::size_t i = 0; i < timing.stages.size(); ++i) {
        const auto& sample = timing.stages[i];
        const auto name = sim::stage_name(static_cast<sim::Stage>(i));
        const double cost = std::chrono::duration<double, std::micro>(sample.elapsed).count() / static_cast<double>(steps);
        stages.set(std::string(name), Value(Value::Object{{"microsecondsPerSimSecond", Value(cost)},
            {"calls", Value(static_cast<double>(sample.calls))}}));
        std::cout << "  " << name << ' ' << cost << " (" << sample.calls << ")\n";
    }
    report.set("stages", std::move(stages));
}

int step(const StepOptions& options)
{
    const waffle::tools::ParityMasks masks(json::parse(read_file(options.masks)));
    auto initial = admit_parity_state(json::parse(read_file(options.from)), options.topologyDir);
    constexpr double maxSafeInteger = 0x1p53 - 1;
    const auto warmup = options.warmup.value_or(0);
    const auto journal = waffle::tools::load_action_journal(options.actions);
    if (!options.actions.empty()) sim::initialize_replay_clock(initial);
    sim::ReplayCursor replay(journal, initial.hot.tSec, false);
    const double available = maxSafeInteger - initial.hot.tSec;
    if (initial.hot.tSec < 0 || static_cast<double>(warmup) > available ||
        static_cast<double>(options.seconds) > available - static_cast<double>(warmup))
        throw std::invalid_argument("step: comparison range falls outside nonnegative safe integer seconds");
    waffle::tools::require_replay(replay.apply_boundary(initial));
    for (std::size_t second = 0; second < warmup; ++second) {
        if (const auto result = replay.advance(initial); !result) {
            if (result.action) waffle::tools::require_replay(result);
            throw std::invalid_argument("step: warmup stopped at second " + std::to_string(initial.hot.tSec));
        }
    }
    if (options.pause) {
        initial.hot.paused = true;
        initial.hot.phase = browser::Phase::planning;
    }
    auto state = initial;
    const double start = state.hot.tSec;

    Value report(Value::Object{{"startSec", Value(start)}, {"masks", Value(static_cast<double>(masks.size()))}});
    const auto write_report = [&] {
        if (!options.report.empty()) write_file(options.report, json::stringify(report) + '\n');
    };
    std::size_t advances = 0;
    for (std::size_t offset = options.actions.empty() ? 1 : 0; offset <= options.seconds; ++offset) {
        const auto target = static_cast<std::uint64_t>(start) + offset;
        const auto before = state.hot.tSec;
        if (offset != 0 && sim::advance_one_second(state)) {
            ++advances;
            waffle::tools::require_replay(replay.apply_boundary(state));
        }
        const auto source = options.expectDir / ("state-" + std::to_string(target) + ".json");
        auto expected = json::parse(read_file(source));
        auto actual = browser::export_game_state(sim::export_runtime(state));
        // A gate attempt must leave every byte of canonical state unchanged.
        // Leaving the masks off here also checks paused and runStatus themselves.
        const auto* expectedSec = expected.find("tSec");
        if (!expectedSec || expectedSec->kind() != Value::Kind::number ||
            (expectedSec->as_number() != before && expectedSec->as_number() != static_cast<double>(target)))
            throw std::invalid_argument("step: unexpected tSec in " + source.string());
        if (expectedSec->as_number() != before || offset == 0) {
            expected = masks.apply(expected);
            actual = masks.apply(actual);
        }
        const auto expectedHash = json::sha256_value(expected);
        const auto actualHash = json::sha256_value(actual);
        if (expectedHash == actualHash) continue;

        Diff diff;
        compare(diff, "$", &expected, &actual);
        report.set("ok", Value(false));
        report.set("compared", Value(static_cast<double>(offset)));
        report.set("targetSec", Value(static_cast<double>(target)));
        report.set("firstPath", Value(diff.first_path));
        report.set("differingLeaves", Value(static_cast<double>(diff.differing_leaves)));
        report.set("expectedHash", Value(expectedHash));
        report.set("actualHash", Value(actualHash));
        write_report();
        std::cout << "First divergent step toward second " << target << " (" << diff.differing_leaves
                  << " differing leaves)\nFirst divergent path: " << diff.first_path
                  << "\nExpected " << expectedHash << "\nActual   " << actualHash << '\n';
        return 1;
    }

    report.set("ok", Value(true));
    report.set("compared", Value(static_cast<double>(options.seconds)));
    report.set("advanced", Value(static_cast<double>(advances)));
    std::cout << "Step parity matched " << options.seconds << " comparisons (" << advances << " advancing, "
              << options.seconds - advances << " gated), " << masks.size() << " masks.\n";
    if (options.time && advances > 0) {
        const auto timing = time_steps(initial, advances);
        const double perSecond = timing.microseconds / static_cast<double>(timing.steps);
        report.set("timedSteps", Value(static_cast<double>(timing.steps)));
        report.set("microsecondsPerSimSecond", Value(perSecond));
        std::cout << perSecond << " us/sim-second (" << timing.steps << " timed advances).\n";
        report_stage_timing(initial, advances, report);
    }
    write_report();
    return 0;
}

std::filesystem::path scenario_config_file(std::string_view scenario)
{
    const auto reference = std::filesystem::path(WAFFLE_REFERENCE_TOPOLOGY_DIR).parent_path();
    const auto opening = [&](std::string_view id) { return reference / "fixtures" / id / "state-0.json"; };
    if (scenario.empty()) return opening("seed-1");
    const auto idChar = [](char ch) { return (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '-'; };
    if (!std::ranges::all_of(scenario, idChar))
        throw std::invalid_argument("new-game: invalid scenario ID");
    const auto fixture = opening(scenario);
    if (std::filesystem::is_regular_file(fixture)) return fixture;

    // These trace scenarios use the same captured ordinary New Game config.
    // The scenario seed, anchor and actions are outside the opening recipe.
    const auto path = reference / "scenarios" / (std::string(scenario) + ".json");
    if (std::filesystem::is_regular_file(path)) {
        const auto recipe = json::parse(read_file(path));
        const auto* start = recipe.find("start");
        const auto* kind = start ? start->find("kind") : nullptr;
        if (kind && (kind->as_string() == "newGame" || kind->as_string() == "performanceAnchor"))
            return opening("seed-1");
    }
    throw std::invalid_argument("new-game: no captured opening config for scenario " + std::string(scenario));
}

double loyalty(const sim::RuntimeState& state, const runtime::Site& site)
{
    const auto factions = sim::settlement::faction_totals(state, site.id);
    const auto loyal = std::ranges::find(factions, state.practiceVocabulary.player, &sim::FactionPopulationTotal::key);
    return loyal == factions.end() ? 0 : loyal->value;
}

struct YearObservation {
    struct Losses { double starvation{}, defection{}; };
    sim::RuntimeState& state;
    std::vector<Losses> regionalLosses;
    double nodeIncome{}, territoryIncome{}, mandateIncome{}, contentedRealmMaximumWeight{};

    static void observe(void* data, sim::Stage stage, bool before)
    {
        auto& observation = *static_cast<YearObservation*>(data);
        const auto& state = observation.state;
        const auto actor = state.indexes.currentVassal;
        if (before) {
            if (stage != sim::Stage::vassal_check || !actor) return;
            const auto& vassal = state.tables.at(actor).value;
            const auto& pending = vassal.lifeMap.pendingResolution;
            if (!pending || pending->resolveSec > state.hot.tSec || pending->kind != browser::PendingLifeMapKind::nodeResolution)
                return;
            const auto& nodes = sim::vassal::detail::read(state, vassal.lifeMap.nodeStates);
            const auto node = std::ranges::find(nodes, state.name(pending->nodeId), &browser::LifeMapNodeStates::value_type::first);
            if (node == nodes.end()) return;
            const auto gains = sim::vassal::resolution_gains(state, vassal, node->second.family);
            observation.nodeIncome += gains.prestige - gains.territoryPrestige;
            observation.territoryIncome += gains.territoryPrestige;
            return;
        }
        if (!state.regionalStages) return;
        if (stage == sim::Stage::faith) {
            for (const auto income : state.regionalStages->lastMandateIncome) observation.mandateIncome += double(income);
            auto contented = sim::regional::mandate_definition(state, sim::regional::MandateId::contentedRealm).prestigeIncome;
            contented.divisor = 1;
            observation.contentedRealmMaximumWeight = std::max(observation.contentedRealmMaximumWeight,
                sim::regional::measure_income(observation.state, contented));
            for (const auto& [region, row] : state.tables.view(state.hot.civilization.currentMoonTurn->regions)) {
                if (!row.faith || state.tables.view(state.hot.world.regions)[region.value].controller != state.practiceVocabulary.player)
                    continue;
                observation.regionalLosses[region.value].defection += state.tables.at(*row.faith).byClass.villager.displaced;
            }
        } else if (stage == sim::Stage::food) {
            const auto regions = state.tables.view(state.hot.world.regions);
            for (const auto id : sim::settlement::detailed_sites(state)) {
                const auto& site = sim::settlement::site_at(state, id);
                if (regions[site.regionId.value].controller != state.practiceVocabulary.player) continue;
                const auto& history = site.detailedState.history;
                if (history && history->lastDeathSec == state.hot.tSec)
                    observation.regionalLosses[site.regionId.value].starvation += history->lastDeathCount.value_or(0);
            }
        }
    }
};

void run_new_game_years(sim::RuntimeState& state, std::uint32_t seed, unsigned years, const std::filesystem::path& out)
{
    namespace regional = sim::regional;
    const bool prototype = state.regionalStages.has_value();
    const auto world = state.tables.view(state.hot.world.regions);
    YearObservation observation{state, std::vector<YearObservation::Losses>(world.size())};
    Value::Array samples, holdingsLost;
    const auto region_rows = [&] {
        const auto extension = prototype ? regional::export_extension(state) : Value{};
        const auto* records = prototype ? extension.find("regions") : nullptr;
        Value::Object regions;
        for (const auto& region : world) {
            if (region.controller != state.practiceVocabulary.player) continue;
            const auto regionId = state.name(region.id);
            auto row = prototype ? *records->find(regionId) : Value(Value::Object{});
            const auto* site = sim::settlement::detailed_site(state, region.id);
            double population = 0, cap = 0;
            if (site) {
                const auto& people = sim::settlement::population_totals(state, site->id).byResidency;
                population = double(people[0].total() + people[1].total());
                cap = sim::stages::housing_capacity(state, *site);
                row.set("loyalPopulation", Value(loyalty(state, *site)));
            }
            if (prototype) cap = regional::settings_for(state.regionalStages->regions[region.id.value].stage).cap;
            row.set("population", Value(population));
            row.set("cap", Value(cap));
            regions.push_back({std::string(regionId), std::move(row)});
        }
        return Value(std::move(regions));
    };
    const auto opening = Value(Value::Object{{"second", Value(state.hot.tSec)},
        {"prestigeHeld", Value(state.hot.civilization.prestige.value_or(0))}, {"regions", region_rows()}});
    const auto yearSec = state.hot.seasonDurationSec * state.hot.seasons.size();
    auto startSecond = state.hot.tSec;
    unsigned year = 0;
    const auto record = [&] {
        samples.emplace_back(Value::Object{{"year", Value(double(year++))}, {"startSecond", Value(startSecond)},
            {"second", Value(state.hot.tSec)}, {"prestigeHeld", Value(state.hot.civilization.prestige.value_or(0))},
            {"prestigeEarned", Value(Value::Object{{"nodeIncome", Value(observation.nodeIncome)},
                {"territoryTerm", Value(observation.territoryIncome)}, {"mandates", Value(observation.mandateIncome)}})},
            {"regions", region_rows()}});
        if (prototype) samples.back().set("contentedRealmMaximumMoonWeight", Value(observation.contentedRealmMaximumWeight));
        startSecond = state.hot.tSec;
        observation.nodeIncome = observation.territoryIncome = observation.mandateIncome = 0;
        observation.contentedRealmMaximumWeight = 0;
    };
    auto best = regional::Stage::hamlet;
    std::vector<runtime::SiteId> held(world.size());
    const auto observe = [&] {
        for (const auto& region : world) {
            auto& previous = held[region.id.value];
            if (region.controller == state.practiceVocabulary.player) {
                if (const auto* site = sim::settlement::detailed_site(state, region.id)) previous = site->id;
                if (prototype) best = std::max(best, state.regionalStages->regions[region.id.value].stage);
            } else if (previous) {
                const auto& site = sim::settlement::site_at(state, previous);
                const auto& people = sim::settlement::population_totals(state, previous).byResidency;
                const auto [starvation, defection] = observation.regionalLosses[region.id.value];
                const auto meal = site.detailedState.lastMeal;
                holdingsLost.emplace_back(Value::Object{{"region", Value(std::string(state.name(region.id)))},
                    {"second", Value(state.hot.tSec)}, {"monsterAttack", Value(region.lostAtSec == state.hot.tSec)},
                    {"population", Value(double(people[0].total() + people[1].total()))},
                    {"loyalPopulation", Value(loyalty(state, site))}, {"starvationDeaths", Value(starvation)},
                    {"defections", Value(defection)}, {"lastMealRatio", meal ? Value(state.tables.at(*meal).ratio) : Value{}}});
                previous = {};
                observation.regionalLosses[region.id.value] = {};
            }
        }
    };
    observe();
    while (state.hot.tSec < years * yearSec && sim::advance_one_second(state, &YearObservation::observe, &observation)) {
        observe();
        if (state.hot.tSec >= (year + 1) * yearSec) record();
    }
    if (startSecond != state.hot.tSec) record();
    const bool terminal = state.hot.runStatus && state.hot.runStatus->complete;
    constexpr std::array reasons{"monsterOverrun", "territorialLoss", "tenuresExhausted"};
    const auto reason = terminal ? reasons[static_cast<std::size_t>(state.hot.runStatus->reason)] :
        state.hot.tSec >= years * yearSec ? "yearLimit" : "paused";
    Value result(Value::Object{
        {"rulesetId", Value(std::string(prototype ? regional::ruleset_id : "full-map-redesign-v1"))},
        {"seed", Value(double(seed))},
        {"requestedYears", Value(double(years))}, {"endSecond", Value(state.hot.tSec)}, {"endReason", Value(std::string(reason))},
        {"terminal", Value(terminal)}, {"opening", opening}, {"years", Value(std::move(samples))},
        {"holdingsLost", Value(std::move(holdingsLost))}});
    if (prototype) result.set("highestPlayerStage", Value(std::string(regional::settings_for(best).name)));
    write_file(out, json::stringify(result) + '\n');
    std::cout << "Seed " << seed << ": " << reason << " at second " << state.hot.tSec << ".\n";
}

int new_game(int argc, char** argv, bool bot = false)
{
    std::optional<std::uint32_t> seed;
    std::string_view scenario;
    std::filesystem::path out;
    bool time = false, regionalStages = false, explicitRules = false, checkReplay = false;
    std::optional<unsigned> years, divisor;
    std::optional<waffle::tools::BotPolicy> policy;
    std::optional<sim::regional::Output> tripled;
    std::optional<sim::regional::Collapse> collapse;
    for (int i = 2; i < argc; ++i) {
        const std::string_view flag = argv[i];
        if (flag == "--time" && !time && !bot) {
            time = true;
            continue;
        }
        if (flag == "--check-replay" && bot && !checkReplay) {
            checkReplay = true;
            continue;
        }
        if (i + 1 == argc || std::string_view(argv[i + 1]).empty())
            throw std::invalid_argument("new-game: missing value for " + std::string(flag));
        const std::string_view value = argv[++i];
        if (flag == "--scenario" && scenario.empty()) scenario = value;
        else if (flag == "--out" && out.empty()) out = value;
        else if (flag == "--ruleset" && !explicitRules && (value == sim::regional::ruleset_id || value == "full-map-redesign-v1")) {
            explicitRules = true;
            regionalStages = value == sim::regional::ruleset_id;
        } else if (bot && flag == "--policy" && !policy) {
            const auto& names = waffle::tools::bot_policy_names;
            const auto found = std::ranges::find(names, value);
            if (found == names.end()) throw std::invalid_argument("bot: expected greedy, free or script");
            policy = static_cast<waffle::tools::BotPolicy>(found - names.begin());
        } else if (bot && flag == "--triple" && !tripled) {
            const auto& names = sim::regional::output_names;
            const auto found = std::ranges::find(names, value);
            if (found == names.end()) throw std::invalid_argument("bot: unknown output channel");
            tripled = static_cast<sim::regional::Output>(found - names.begin());
        } else if (bot && flag == "--collapse" && !collapse) {
            const auto& names = sim::regional::collapse_names;
            const auto found = std::ranges::find(names, value);
            if (found == names.end()) throw std::invalid_argument("bot: expected --collapse defect|emigrate|return");
            collapse = static_cast<sim::regional::Collapse>(found - names.begin());
        } else if ((flag == "--years" && !years) || (bot && flag == "--divisor" && !divisor)) {
            unsigned number{};
            const auto end = value.data() + value.size();
            const auto parsed = std::from_chars(value.data(), end, number);
            if (parsed.ec != std::errc{} || parsed.ptr != end || number == 0)
                throw std::invalid_argument(std::string(flag) + " must be a positive integer");
            (flag == "--years" ? years : divisor) = number;
        }
        else if (flag == "--seed" && !seed) {
            std::uint32_t parsedSeed{};
            const auto end = value.data() + value.size();
            const auto parsed = std::from_chars(value.data(), end, parsedSeed);
            if (parsed.ec != std::errc{} || parsed.ptr != end)
                throw std::invalid_argument("new-game: --seed must be an unsigned 32-bit integer");
            seed = parsedSeed;
        } else {
            throw std::invalid_argument("new-game: unknown or repeated option " + std::string(flag));
        }
    }
    if (bot && (!seed || out.empty() || !years || !policy))
        throw std::invalid_argument("Usage: waffle_parity bot --seed <n> --policy greedy|free|script --years <n> --out <path> "
            "[--ruleset <id>] [--collapse defect|emigrate|return] [--triple <channel>] [--divisor <n>] [--check-replay]");
    if (!seed || out.empty())
        throw std::invalid_argument("Usage: waffle_parity new-game --seed <n> [--scenario <id>] --out <path> [--time | --years <n>] [--ruleset <id>]");
    if ((divisor || tripled || collapse) && !regionalStages) throw std::invalid_argument("bot: audit settings require full-map-stages-v1");
    if (divisor && *divisor > 1000000) throw std::invalid_argument("bot: --divisor must be at most 1000000");

    if (years && time) throw std::invalid_argument("new-game: --years cannot be timed");
    const auto fixture = json::parse(read_file(scenario_config_file(scenario)));
    const auto* capture = fixture.find("gameConfig");
    if (!capture) throw std::invalid_argument("new-game: missing captured gameConfig");
    const auto config = browser::import_game_config(*capture);
    using Clock = std::chrono::steady_clock;
    const auto begin = Clock::now();
    auto state = sim::build_new_game(*seed, config, capture, regionalStages);
    if (bot) {
        if (regionalStages) {
            state.regionalStages->mandateDivisor = divisor;
            state.regionalStages->tripledOutput = tripled.value_or(sim::regional::Output::normal);
            state.regionalStages->collapse = collapse.value_or(sim::regional::Collapse::defect);
        }
        auto report = waffle::tools::play_regional_bot(std::move(state), *seed, *policy, *years, checkReplay);
        if (divisor) report.set("divisorOverride", Value(double(*divisor)));
        if (tripled) report.set("tripledOutput", Value(std::string(sim::regional::output_names[static_cast<unsigned>(*tripled)])));
        write_file(out, json::stringify(report) + '\n');
        return 0;
    }
    if (years) {
        run_new_game_years(state, *seed, *years, out);
        return 0;
    }
    if (time) {
        std::array<double, 7> samples{};
        samples.front() = std::chrono::duration<double, std::milli>(Clock::now() - begin).count();
        const auto digest = sim::state_digest(state);
        for (std::size_t run = 1; run < samples.size(); ++run) {
            const auto start = Clock::now();
            auto repeated = sim::build_new_game(*seed, config, capture, regionalStages);
            samples[run] = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
            if (sim::state_digest(repeated) != digest) throw std::logic_error("new-game: repeated build changed state");
        }
        std::ranges::sort(samples);
        std::cout << "Seed " << *seed << ": " << samples[samples.size() / 2] << " ms median over 7 builds.\n";
    }
    write_file(out, json::stringify(sim::export_native_state(state)) + '\n');
    return 0;
}

struct StageOptions {
    std::string_view name;
    std::filesystem::path before, after, masks, topologyDir, writeActual;
    bool time{};
};

StageOptions parse_stage_options(int argc, char** argv)
{
    StageOptions options;
    for (int index = 2; index < argc; ++index) {
        const std::string_view flag = argv[index];
        if (flag == "--time" && !options.time) {
            options.time = true;
            continue;
        }
        if (index + 1 == argc) throw std::invalid_argument("stage: missing value for " + std::string(flag));
        const std::string_view value = argv[++index];
        if (value.empty()) throw std::invalid_argument("stage: empty value for " + std::string(flag));
        if (flag == "--stage" && options.name.empty()) options.name = value;
        else if (flag == "--before" && options.before.empty()) options.before = value;
        else if (flag == "--after" && options.after.empty()) options.after = value;
        else if (flag == "--masks" && options.masks.empty()) options.masks = value;
        else if (flag == "--topology-dir" && options.topologyDir.empty()) options.topologyDir = value;
        else if (flag == "--write-actual" && options.writeActual.empty()) options.writeActual = value;
        else throw std::invalid_argument("stage: unknown or repeated option " + std::string(flag));
    }
    if (options.name.empty() || options.before.empty() || options.after.empty())
        throw std::invalid_argument("Usage: waffle_parity stage --stage <name> --before <file> "
                                    "--after <file> [--masks <file>] [--topology-dir <directory>] [--write-actual <file>] [--time]");
    return options;
}

void time_stage(sim::Stage stage, const sim::RuntimeState& initial, sim::StageContext initialContext)
{
    using Clock = std::chrono::steady_clock;
    constexpr std::size_t warmups = 64;
    constexpr std::size_t repeats = 6000;
    auto input = initial;
    std::vector<double> timings;
    timings.reserve(repeats);
    for (std::size_t run = 0; run < warmups + repeats; ++run) {
        input = initial;
        auto context = initialContext;
        const auto start = Clock::now();
        sim::run_stage(stage, input, context);
        const auto elapsed = Clock::now() - start;
        if (run >= warmups)
            timings.push_back(std::chrono::duration<double, std::micro>(elapsed).count());
    }
    std::ranges::sort(timings);
    const auto perInvocation = timings[repeats / 2];
    std::cout << perInvocation << " median us/invocation";
    if (stage == sim::Stage::birth) {
        const auto duration = initial.content->config.settings.values.phaseDurationSec;
        const auto secondsPerMoon = 6 * std::max(1.0, waffle::core::js::floor(duration));
        std::cout << ", " << perInvocation / secondsPerMoon << " us/sim-second";
    }
    std::cout << " (" << repeats << " timed invocations).\n";
}

Value read_stage_boundary(const std::filesystem::path& path, sim::Stage stage)
{
    auto value = json::parse(read_file(path));
    const auto* version = value.find("formatVersion");
    const auto* state = value.find("state");
    const auto* sidecar = value.find("sidecar");
    if (!version || version->kind() != Value::Kind::number || version->as_number() != 1 ||
        !state || state->kind() != Value::Kind::object || !sidecar || sidecar->kind() != Value::Kind::object ||
        value.as_object().size() != 3)
        throw std::invalid_argument("stage: invalid boundary envelope in " + path.string());
    const auto* seasonChanged = sidecar->find("seasonChanged");
    const auto* boardDirty = sidecar->find("_boardDirty");
    const auto* chaosBefore = sidecar->find("chaosBefore");
    const auto chaosKind = stage == sim::Stage::phase_events_and_drain ? Value::Kind::number : Value::Kind::null;
    if (!seasonChanged || seasonChanged->kind() != Value::Kind::boolean ||
        !boardDirty || (boardDirty->kind() != Value::Kind::null &&
            (boardDirty->kind() != Value::Kind::boolean || boardDirty->as_bool())) ||
        !chaosBefore || chaosBefore->kind() != chaosKind || sidecar->as_object().size() != 3)
        throw std::invalid_argument("stage: invalid or unsupported sidecar in " + path.string());
    return value;
}

int stage(const StageOptions& options)
{
    const auto selected = sim::stage_from_name(options.name);
    if (!selected) throw std::invalid_argument("stage: unknown stage " + std::string(options.name));
    const auto name = sim::stage_name(*selected);
    const auto before = read_stage_boundary(options.before, *selected);
    const auto after = read_stage_boundary(options.after, *selected);
    auto state = admit_parity_state(*before.find("state"), options.topologyDir);
    const auto& sidecar = *before.find("sidecar");
    sim::StageContext context{};
    context.seasonChanged = sidecar.find("seasonChanged")->as_bool();
    if (const auto& dirty = *sidecar.find("_boardDirty"); dirty.kind() != Value::Kind::null)
        context.boardDirty = dirty.as_bool();
    if (const auto& chaos = *sidecar.find("chaosBefore"); chaos.kind() != Value::Kind::null)
        context.chaosBefore = chaos.as_number();
    const double second = state.hot.tSec;
    const bool clock = *selected == sim::Stage::advance_clock;
    if (clock) {
        if (state.hot.simStepIndex != second * sim::ticksPerSecond)
            throw std::invalid_argument("stage: advance_clock requires a second-aligned anchor");
        if (state.hot.paused || (state.hot.runStatus && state.hot.runStatus->complete))
            throw std::invalid_argument("stage: advance_clock requires an advancing anchor");
    } else {
        context.lunar = sim::lunar_schedule_at_second(second, state.content->config.settings.values.phaseDurationSec);
    }
    const auto timingInput = options.time ? std::optional{state} : std::nullopt;
    const auto timingContext = context;
    const bool ported = sim::run_stage(*selected, state, context);
    if (clock && !context.clockBoundary)
        throw std::invalid_argument("stage: advance_clock requires an advancing anchor");

    const Value actualSidecar(Value::Object{
        {"seasonChanged", Value(context.seasonChanged)},
        {"_boardDirty", context.boardDirty ? Value(*context.boardDirty) : Value()},
        {"chaosBefore", context.chaosBefore ? Value(*context.chaosBefore) : Value()},
    });

    auto actual = browser::export_game_state(sim::export_runtime(state));
    if (!options.writeActual.empty()) write_file(options.writeActual, json::stringify(actual) + '\n');
    auto expected = *after.find("state");
    if (!options.masks.empty()) {
        const waffle::tools::ParityMasks masks(json::parse(read_file(options.masks)));
        actual = masks.apply(actual);
        expected = masks.apply(expected);
    }
    const auto expectedHash = json::sha256_value(expected);
    const auto actualHash = json::sha256_value(actual);
    Diff diff;
    compare(diff, "$.sidecar", after.find("sidecar"), &actualSidecar);
    if (expectedHash != actualHash) compare(diff, "$", &expected, &actual);
    if (diff.differing_leaves == 0 && expectedHash == actualHash) {
        if (!ported) {
            std::cout << "Stage " << name << " not ported (compared fields matched).\n";
            return 3;
        }
        std::cout << "Stage parity matched " << name << ".\n";
        if (timingInput) time_stage(*selected, *timingInput, timingContext);
        return 0;
    }
    std::cout << "Divergent stage " << name << (ported ? "" : " (not ported)") << " (" << diff.differing_leaves
              << " differing leaves)\nFirst divergent path: " << diff.first_path
              << "\nExpected state hash " << expectedHash << "\nActual state hash   " << actualHash << '\n';
    return 1;
}

template<class T, class Verify>
double median_copy_us(const T& source, std::size_t samples, Verify verify)
{
    using Clock = std::chrono::steady_clock;
    std::vector<double> timings;
    timings.reserve(samples);
    constexpr std::size_t warmup = 5;
    for (std::size_t i = 0; i < samples + warmup; ++i) {
        const auto begin = Clock::now();
        const auto copy = source;
        const auto elapsed = Clock::now() - begin;
        verify(copy);
        if (i >= warmup) timings.push_back(std::chrono::duration<double, std::micro>(elapsed).count());
    }
    std::ranges::sort(timings);
    return timings[timings.size() / 2];
}

Value cold_stats(const sim::RuntimeState& state, std::size_t samples)
{
    Value::Object breakdown;
    const auto measure = [&]<class T>(const std::vector<T>& values, auto size) {
        auto bytes = values.size() * sizeof(T);
        std::size_t records = 0;
        for (const auto& value : values) {
            const auto [entryBytes, entryRecords] = size(value);
            bytes += entryBytes;
            records += entryRecords;
        }
        const auto elapsed = median_copy_us(values, samples, [&](const auto& copy) {
            if (copy.size() != values.size()) throw std::logic_error("cold copy changed table size");
        });
        breakdown.push_back({std::string(T::Name::name), Value(Value::Object{
            {"cursors", Value(static_cast<double>(values.size()))},
            {"records", Value(static_cast<double>(records))},
            {"liveBytes", Value(static_cast<double>(bytes))},
            {"medianCopyUs", Value(elapsed)},
        })});
    };
    state.cold.for_each_table([&](const auto& values) {
        measure(values, [](const auto& value) {
            return std::pair{sizeof(value.get()) + mirror_dynamic_bytes(value.get()), std::size_t{1}};
        });
    });
    state.histories.for_each_table([&](const auto& values) {
        measure(values, [](const auto& history) {
            return std::pair{history.live_bytes(), history.size()};
        });
    });
    return Value(std::move(breakdown));
}

void runtime_stats(const sim::RuntimeState& state)
{
    const auto& hot = state.hot;
    const auto& tables = state.tables;
    std::size_t markets = 0;
    std::uint64_t population = 0;
    std::size_t populationBins = 0;
    std::size_t elderBins = 0;
    std::size_t practiceRows = 0;
    std::size_t structureOrigins = 0;
    std::size_t marketRows = 0;
    const auto elder = state.find_id<runtime::LifeStageId>("elder");
    for (const auto& site : tables.view(hot.world.sites)) {
        const auto& settlement = site.detailedState;
        practiceRows += settlement.practiceSlots.rows.size();
        structureOrigins += settlement.structureSlots.origins.size();
        for (const auto* residency : {&settlement.populationByClass.villager, &settlement.populationByClass.stranger}) {
            if (residency->joint) {
                populationBins += residency->joint->size();
                elderBins += std::ranges::count(tables.view(*residency->joint), elder, &runtime::JointCohort::kind);
            }
        }
        if (site.neutral) {
            ++markets;
            marketRows += tables.at(*site.neutral).stocks.size();
        }
        for (const auto& totals : state.indexes.sites.at(site.id.value).byResidency) population += totals.total();
    }
    constexpr std::size_t samples = 101;
    const auto fullCopy = median_copy_us(state, samples, [&](const auto& copy) {
        if (copy.content != state.content) throw std::logic_error("runtime copy changed captured content");
    });
    const Value result(Value::Object{
        {"tSec", Value(hot.tSec)},
        {"year", Value(hot.year)},
        {"regions", Value(static_cast<double>(hot.world.regions.size()))},
        {"sites", Value(static_cast<double>(hot.world.sites.size()))},
        {"activeSites", Value(static_cast<double>(state.indexes.activeSites.size()))},
        {"roads", Value(static_cast<double>(hot.world.connections.size()))},
        {"practices", Value(static_cast<double>(practiceRows))},
        {"structureOrigins", Value(static_cast<double>(structureOrigins))},
        {"markets", Value(static_cast<double>(markets))},
        {"marketRows", Value(static_cast<double>(marketRows))},
        {"marketTableRows", Value(static_cast<double>(tables.rows<runtime::NeutralStock>().size()))},
        {"populationBins", Value(static_cast<double>(populationBins))},
        {"elderBins", Value(static_cast<double>(elderBins))},
        {"population", Value(static_cast<double>(population))},
        {"pendingEvents", Value(static_cast<double>(hot.civilization.practiceEvents.pending.size()))},
        {"hotBytes", Value(static_cast<double>(state.hot_bytes()))},
        {"copySamples", Value(static_cast<double>(samples))},
        {"medianCopyUs", Value(fullCopy)},
        {"coldSubtrees", cold_stats(state, samples)}
    });
    std::cout << json::stringify(result) << '\n';
}

}

int main(int argc, char** argv)
{
    try {
        const std::string_view command = argc > 1 ? argv[1] : "";
        if ((command == "roundtrip" || command == "runtime-roundtrip") &&
            (argc == 3 || (argc == 5 && std::string_view(argv[3]) == "--out"))) {
            const auto input = json::parse(read_file(argv[2]));
            if (command == "runtime-roundtrip" && input.find("nativePrototype")) {
                const auto output = json::stringify(sim::export_native_state(sim::admit_native_state(input)));
                if (argc == 5) write_file(argv[4], output);
                else std::cout << output;
                return 0;
            }
            auto state = browser::import_game_state(input);
            if (command == "runtime-roundtrip") state = sim::export_runtime(sim::import_runtime(state));
            const auto output = json::stringify(browser::export_game_state(state));
            if (argc == 5) write_file(argv[4], output);
            else std::cout << output;
            return 0;
        }
        if (command == "runtime-stats" && argc == 3) {
            runtime_stats(sim::import_runtime(browser::import_game_state(json::parse(read_file(argv[2])))));
            return 0;
        }
        if (command == "hash" && argc == 3) {
            std::cout << json::sha256_value(json::parse(read_file(argv[2]))) << '\n';
            return 0;
        }
        if (command == "diff" && argc == 4)
            return diff_files(json::parse(read_file(argv[2])), json::parse(read_file(argv[3])));
        if (command == "step") return step(parse_step_options(argc, argv));
        if (command == "new-game") return new_game(argc, argv);
        if (command == "bot") return new_game(argc, argv, true);
        if (command == "stage") return stage(parse_stage_options(argc, argv));
        if (command == "run") return waffle::tools::parity_run(argc, argv);
        if (command == "timegraph") return waffle::tools::timegraph_tool(argc, argv);

        throw std::invalid_argument("Usage: waffle_parity (roundtrip | runtime-roundtrip) <state.json> [--out <path>] | "
                                    "runtime-stats <state.json> | "
                                    "hash <state.json> | diff <a.json> <b.json> | new-game [options] | bot [options] | "
                                    "step [options] | stage [options] | run [options] | timegraph [options]");
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 2;
    }
}
