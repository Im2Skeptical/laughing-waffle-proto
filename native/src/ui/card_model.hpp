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
};

struct FaceBonus {
    std::string kind, unit;
    double amount{};
    std::vector<std::string> traits;
};

struct FaceTrigger {
    std::string event, icon, trait;
};

struct PieceFace {
    std::string id, kind, tier, category, lane, source, nextSeason, allegiance, politicalIcon;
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
    bool producesStock{}, inactive{};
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
