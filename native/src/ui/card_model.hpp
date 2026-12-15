#pragma once

#include "sim/vassal/research.hpp"

#include <optional>
#include <span>
#include <string>
#include <vector>

namespace waffle::sim::browser { struct PracticeEffectgenerateStock; }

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

// The physical card face shared by the board, Shop, Library and inspector
// (browser getGamepieceFace + piece-face-chrome.js). Definition values come
// from readPieceFace; settlement readings overwrite the live fields.
struct FaceInput {
    std::string kind, icon;
    double amount{};
    std::vector<std::string> traits;
};

struct FaceYield {
    std::string icon, season;
    double value{};
    bool variable{};
};

// Non-empty when a printed base zero stands for a conditional yield.
std::string variableStockFormula(const sim::browser::PracticeEffectgenerateStock&, std::string_view activation);

struct FaceBonus {
    std::string kind, unit;
    double amount{};
    std::vector<std::string> traits;
};

struct FaceTrigger {
    std::string event, icon, trait;
};

struct PieceFace {
    std::string id, name, kind, tier, category, lane, source, nextSeason, allegiance, politicalIcon;
    std::vector<std::string> stockTraits;
    std::vector<FaceYield> production;
    std::vector<FaceInput> inputs;
    std::vector<FaceBonus> bonuses;
    std::vector<FaceTrigger> triggers;
    double stock{}, stockCapacity{}, politicalOutput{};
    double workerCapacity{}, workers{}, workerMultiplier{1}, workerBonus{1};
    double fill{}, charge{}, chargeThreshold{}, footprint{1};
    std::optional<double> completedCycles;
    double requiredCycles{};
    // Catalogue and draft pieces advertise capacity. Only an installed
    // Practice has a current Stock balance and assigned workers to report.
    bool producesStock{}, inactive{}, installed{};
};

std::optional<PieceFace> readPieceFace(const sim::RuntimeState&, std::string_view id, std::string_view tier = {},
    double qualityBonus = 0);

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
