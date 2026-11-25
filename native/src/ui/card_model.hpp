#pragma once

#include "sim/vassal/research.hpp"

#include <optional>
#include <span>
#include <string>
#include <vector>

namespace waffle::connected {

struct CardFigure {
    std::string icon, label, value;
};

struct CardReading {
    std::string id, name, kind, type, tier, pool, rule, flavor, trigger, discharge, search;
    std::vector<std::string> traits, tags;
    std::vector<CardFigure> figures, inputs;
    double cycles{}, chargeThreshold{}, chargeGain{};
};

struct ResearchFilters {
    std::string search, pool, type, trait, availability;
};

struct ResearchLibrary {
    std::string lineagePool;
    std::vector<CardReading> cards;
};

struct ResearchMilestone {
    double threshold;
    std::string label;
};

std::optional<CardReading> readCard(const sim::RuntimeState&, std::string_view id, std::string_view tier = {});
ResearchLibrary readResearchLibrary(const sim::RuntimeState&);
std::optional<ResearchMilestone> nextMilestone(const sim::vassal::ResearchProgression&);
bool matchesResearchFilters(const CardReading&, const ResearchFilters&, const sim::vassal::ResearchProgression&);
std::string calendarCost(const sim::RuntimeState&, double seconds);

}
