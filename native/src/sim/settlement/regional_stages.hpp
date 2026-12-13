#pragma once

#include "core/json.hpp"
#include "sim/state/tables.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace waffle::sim {

struct CompiledContent;
struct RuntimeState;
struct StageContext;

namespace regional {

inline constexpr std::string_view ruleset_id = "full-map-stages-v1";
inline constexpr unsigned schema = 1;
inline constexpr unsigned advance_moons = 4;
inline constexpr std::array<std::string_view, 6> phases{
    "work", "feast", "growth", "rite", "influence", "reckoning"};

enum class Stage : std::uint8_t { hamlet, village, town, city };
enum class Need : std::uint8_t { edible, construction, tool, metal };
inline constexpr std::array<std::string_view, 4> need_names{"Edible", "Construction", "Tool", "Metal"};

struct StageSettings {
    std::string_view name;
    unsigned cap, slots, threshold, needAmount;
    std::span<const Need> needs;
    unsigned researchThreshold, researchFullThreshold;
};

inline constexpr std::array edible{Need::edible};
inline constexpr std::array construction{Need::edible, Need::construction};
inline constexpr std::array city_needs{Need::edible, Need::construction, Need::tool, Need::metal};
inline constexpr std::array settings{
    StageSettings{"Hamlet", 60, 2, 0, 0, {}, 0, 0},
    StageSettings{"Village", 150, 3, 40, 1, edible, 0, 120},
    StageSettings{"Town", 500, 4, 100, 2, construction, 120, 360},
    StageSettings{"City", 1200, 5, 400, 3, city_needs, 360, 700},
};

constexpr const StageSettings& settings_for(Stage stage) { return settings[static_cast<unsigned>(stage)]; }

struct NeedSupply {
    unsigned required{};
    double supplied{};
    std::vector<runtime::RegionId> sources;
};

struct Region {
    Stage stage{};
    unsigned needStreak{};
    std::array<NeedSupply, need_names.size()> lastNeeds;
};

enum class MandateId : std::uint8_t {
    contentedRealm, charterOfTowns, provisionedRealm, tribute, wardens, faith, learning, arms
};
inline constexpr std::size_t max_mandate_slots = 5;
enum class Output : std::uint8_t { normal, edible, construction, tool, metal, currency, conversion, prestige };
inline constexpr std::array<std::string_view, 8> output_names{
    "none", "Edible", "Construction", "Tool", "Metal", "Currency", "conversion", "Prestige"};
enum class Collapse : std::uint8_t { defect, emigrate, returnToHolder };
inline constexpr std::array<std::string_view, 3> collapse_names{"defect", "emigrate", "return"};

struct State {
    std::vector<Region> regions;
    std::array<std::optional<MandateId>, max_mandate_slots> realmBoard{MandateId::contentedRealm};
    std::array<std::uint64_t, max_mandate_slots> lastMandateIncome{};
    std::array<unsigned, max_mandate_slots> mandateCarry{};
    std::optional<unsigned> mandateDivisor;
    Output tripledOutput{};
    Collapse collapse{};
    double researchAtLastRite{};
    double repelledStrength{};
};

void pay_mandates(RuntimeState& state);

bool removes_structure(std::string_view id);
void compile(CompiledContent& content);
void start(RuntimeState& state, std::span<const int> provinces);
core::json::Value export_extension(const RuntimeState& state);
void import_extension(RuntimeState& state, const core::json::Value& extension);
bool upkeep_met(const Region& region);
bool needs_met(const Region& region);
void supply_needs(RuntimeState& state);
void clear_meal_suppliers(RuntimeState& state);
void advance_stages(RuntimeState& state);
std::uint64_t birth_room(const RuntimeState& state, runtime::RegionId region, std::uint64_t population);
void starve_population(RuntimeState& state, runtime::SiteId site, double count);
double collapse_population(RuntimeState& state, runtime::SiteId site, double count);
void rejoin_holder(RuntimeState& state, runtime::SiteId site, double rate);
std::array<double, 4> shop_odds(Stage cap, double research, bool discovery);

} // namespace regional
} // namespace waffle::sim
