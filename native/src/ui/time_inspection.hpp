#pragma once

#include "connected_model.hpp"

namespace waffle::sim { struct RuntimeState; }

namespace waffle::connected {

struct PhaseReference {
    const char* id;
    const char* name;
    const char* rule;
    std::array<const char*, 4> labels;
};

inline constexpr std::array<PhaseReference, 6> moonPhases{{
    {"birth", "Birth", "Buildings resolve and the population changes through births and maturation.",
        {"Births", "Became adults", "Became elders"}},
    {"food", "Food", "Administration moves food, then eating records shortages and starvation migrants.",
        {"Meal demand", "Food eaten", "Food migrants"}},
    {"housing", "Housing", "Housing is checked after any starvation migrants have already been reserved.",
        {"Population assessed", "Housing capacity", "Housing migrants"}},
    {"faith", "Faith", "Happiness evidence changes faith and can create social displacement.",
        {"Faith shifts", "Faith migrants", "Chaos this Moon"}},
    {"migration", "Migration", "All displaced people share one destination and arrival process.",
        {"Requested", "Moved", "Unplaced"}},
    {"death", "Death", "Arrival hardship, natural mortality, and perishability resolve.",
        {"Arrival deaths", "Hardship deaths", "Natural deaths", "Food rotted"}},
}};

inline constexpr std::array<PhaseReference, 6> regionalMoonPhases{{
    {"work", "Work", "Practices produce Stock and Structures build.", {}},
    {"feast", "Feast", "Meals and garrison upkeep are supplied, then holdings draw their stage needs.",
        {"Meal demand", "Food eaten"}},
    {"growth", "Growth", "Food and stage capacity limit births. Residents age and supplied holdings can advance.",
        {"Births", "Became adults", "Became Elders", "Natural deaths"}},
    {"rite", "Rite", "Faith and happiness change. Chaos and Resistance resolve, and Mandates pay Prestige.",
        {"Faith shifts", "Chaos this Moon", "Mandate Prestige"}},
    {"influence", "Influence", "Allegiance and Force determine who holds each region.", {}},
    {"reckoning", "Reckoning", "Creep advances and Monsters may spawn or attack.", {}},
}};

struct PhaseTotals {
    enum class Source { unresolved, previous, current };
    Source source{};
    std::array<double, 4> values{};
};

struct LifeMarker {
    Second second{};
    std::string label;
};

struct Tenure {
    std::string id, label;
    Second first{};
    std::optional<Second> last;
    std::vector<LifeMarker> events;
};

PhaseTotals readMoonPhase(const sim::RuntimeState&, std::size_t phase);
std::vector<Tenure> readTenures(const sim::RuntimeState&);

}
