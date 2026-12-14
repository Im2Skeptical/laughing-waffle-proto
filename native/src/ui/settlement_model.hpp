#pragma once

#include "connected_model.hpp"
#include "card_model.hpp"

#include <span>

namespace waffle::sim { struct RuntimeState; }
namespace waffle::sim::runtime { struct Site; struct StructureCell; }

namespace waffle::connected {

enum class SettlementTab { overview, census, moon, structures, practices, board };

struct Reading {
    std::string key, label, value, detail;
    bool warning{};
    std::optional<double> fill;
    std::string sources;
};

struct Census {
    double children{}, adults{}, elders{}, scholars{}, warriors{};
    std::vector<std::pair<double, double>> elderAges;
    std::string mood, faith, faithTrend;
    double fullMeals{}, missedMeals{}, faithStreak{};
    bool collapse{};
};

struct MealReading {
    Second second{};
    double demand{}, consumed{}, ratio{}, villagerRatio{}, strangerRatio{};
};

struct AgeBreakdown {
    std::array<double, 3> counts{}; // Children, adults, Elders.
    double total() const { return counts[0] + counts[1] + counts[2]; }
};

struct CensusFaction {
    std::string name, icon, colour;
    std::array<AgeBreakdown, 3> specialty; // Ordinary, Warrior, Scholar.
};

struct Demographics {
    AgeBreakdown ages;
    std::array<double, 2> residency{};
    std::optional<MealReading> meal;
    std::vector<CensusFaction> factions;
    std::vector<Reading> rates, labour, lastMoon;
    std::optional<Second> lastMoonStart;
};

struct GarrisonChoice {
    std::string id, name, reason;
    std::size_t region{};
    double defense{};
    bool current{};
};

struct GarrisonReading {
    std::string supported;
    double defense{}, force{}, warriors{};
    std::vector<GarrisonChoice> choices;
};

struct SettlementOverview {
    std::array<Census, 2> census;
    std::optional<MealReading> meal;
    std::string housingMoodCap;
    std::vector<Reading> economy, control;
    std::optional<GarrisonReading> garrison;
};

struct StorefrontReading {
    std::string identity;
    double defense{};
    std::vector<Reading> offers;
};

struct MoonReading {
    double index{};
    Second started{};
    bool current{};
    std::vector<Reading> phases;
};

struct Building {
    std::size_t origin{}, width{};
    std::string id, name, rule, status;
    bool warning{};
    std::vector<Reading> details;
    std::string tier;
    std::optional<double> completedCycles;
    double cycles{};
    std::vector<CardFigure> recipe;
    PieceFace face;
};

struct StructureReading {
    std::size_t capacity{}, occupied{};
    std::vector<Building> buildings;
};

struct PracticeReading {
    double workers{}, effective{}, capacity{}, charge{}, threshold{};
    double chargeGain{}, outputMultiplier{1};
    std::optional<double> stock, stockCapacity;
    bool scholar{}, chargeMode{};
    std::string category, schedule, trigger, discharge, outputTraits;
    std::vector<Reading> inputs, providers, activity;
    Reading status;
    double capacityMultiplier{1};
    std::vector<Reading> multiplierSources;
};

struct PracticeFace {
    std::string allegiance, outputIcon, outputValue, activation;
    double workers{}, capacity{}, charge{}, threshold{};
    bool scholar{};
    unsigned effects{};
    std::optional<PieceFace> piece;
    std::optional<std::pair<double, double>> multipliers;
};

enum FaceEffect : unsigned { faceActivation = 1, faceStock = 2, faceResearch = 4, faceAllegiance = 8, faceCharge = 16 };

struct SupportChange {
    std::string name;
    std::array<double, 3> output{}, capacity{};
    std::vector<Reading> sources;
};

struct PracticeSupport {
    double output{1}, capacity{1};
    std::vector<Reading> sources;
};

PracticeSupport readPracticeSupport(const sim::RuntimeState&, const sim::runtime::Site&, std::size_t slot,
    bool scholar, std::optional<std::span<const sim::runtime::StructureCell>> board = {});

struct SettlementReading {
    struct Advance {
        std::string next, benefits;
        unsigned threshold{}, streak{}, moons{};
        struct Need {
            std::string label;
            std::vector<std::string> sources;
            unsigned goal{}, upkeep{}, required{};
            double supplied{};
            bool meal{}, possible{};
            bool missedUpkeep() const { return required && supplied < upkeep; }
            bool met() const { return required >= goal && supplied >= goal; }
            bool shortfall() const { return supplied < required; }
        };
        std::vector<Need> needs;
    };
    std::optional<Advance> advance;
    std::optional<SettlementOverview> overview;
    std::optional<StorefrontReading> storefront;
    std::optional<MoonReading> moon;
    std::optional<StructureReading> structures;
    std::optional<PracticeReading> practice;
    std::optional<Demographics> demographics;
    std::array<PracticeFace, 5> faces;
    std::string constructionSummary, roadSummary;
};

SettlementReading readSettlement(const sim::RuntimeState& state, const Region& region,
    SettlementTab tab, std::optional<std::size_t> slot = {}, std::string_view stockDetail = {});

}
