#pragma once

#include "crest_model.hpp"
#include "timegraph/summary.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace waffle::sim { struct RuntimeState; namespace browser { enum class RunEndReason; } }

namespace waffle::connected {

using Second = std::uint64_t;
using Point = std::array<double, 2>;

struct RegionShape {
    enum class Feature { frontier, exterior, river, ridge };
    struct InkLine {
        Feature feature;
        std::vector<Point> points;
        int neighbor{-1}, worldSide{-1};
    };
    Point label{};
    std::vector<Point> outline;
    std::vector<InkLine> ink;
};

struct MapGeography {
    std::uint32_t seed{};
    Point min{}, max{};
    std::array<bool, 4> oceanSides{};
    std::vector<RegionShape> shapes;
};

struct Card {
    std::string id, name, rule, mode, quality, tags;
    double charge{}, workerCapacity{};
    std::optional<double> stock;
    bool locked{};
};

enum class Holder { player, crown, neutral, monster };
enum class CrownRank { none, province, capital };

struct DevelopmentStep {
    std::string name, tier;
    std::vector<std::string> requirements;
    unsigned cap{}, slots{}, rank{}, threshold{}, moons{};
};
std::span<const DevelopmentStep> developmentSteps();
const DevelopmentStep* practiceUnlock(std::size_t slotIndex);

struct RegionalStage {
    std::string name, glyph, tier;
    unsigned cap{}, slots{}, rank{}, streak{};
    std::string summary() const;
    std::string destination() const;
};

struct MandateCard {
    std::string label, rule;
    Second income{};
    bool active{};
    std::string id;
};

using RealmBoard = std::vector<MandateCard>;
RegionalStage readRegionalStage(const sim::RuntimeState&, std::size_t region);
RealmBoard readRealmBoard(const sim::RuntimeState&);
std::string mandateRule(const sim::RuntimeState&, std::string_view id);

struct Region {
    std::string id, name, settlement;
#if WAFFLE_DEV_CASES
    std::string siteId;
#endif
    Holder holder{Holder::neutral};
    CrownRank crown{CrownRank::none};
    std::uint8_t biome{};
    double population{}, food{}, currency{}, housing{};
    double loyalSharePercent{}, holdingForce{}, requiredForce{};
    timegraph::StockAmounts stock;
    double mealDemand{}, unrestFraction{};
    bool lastMealShort{};
    std::optional<RegionalStage> stage;
    std::array<Card, 5> cards;
    bool hasSite{}, detailed{}, ruin{}, occupied{};
};

enum class Decision { chooseVassal, commission, enterShop, specialty, reorder, advance };

struct Choice {
    Decision kind{};
    std::string id, label;
};

struct RunOutcome {
    sim::browser::RunEndReason reason;
    Second second{}, year{};
    friend bool operator==(const RunOutcome&, const RunOutcome&) = default;
};

struct ChaosSummary {
    double progress{}, threshold{}, power{}, resistance{};
};

struct ChaosReading {
    std::vector<std::pair<std::string, double>> pressure;
    double populationResistance{}, practiceResistance{}, repelGain{};
    std::string spawn;
    std::optional<Second> spawnSecond;
};

struct Snapshot {
    Second second{};
    double year{}, prestige{};
    std::size_t settlementCount{};
    double souls{};
    double grossPrestige{};
    ChaosSummary chaos;
    bool terminal{};
    std::optional<RunOutcome> outcome;
    Second bestSurvivalYear{};
    int tenuresRemaining{};
    double seasonWheelTurns{};
    std::string season;
    std::string capital, vassalRegion, vassalPortrait, shop;
    std::optional<Second> shopSeconds;
    std::vector<Choice> choices;
    std::vector<Region> regions;
    std::optional<RealmBoard> realm;
    std::vector<std::pair<std::size_t, std::size_t>> roads;
    CrestAtlas crests;
    std::shared_ptr<const timegraph::StockCatalog> stockCatalog;
    double crestModelMs{};
};

struct Selection {
    std::string region;
    std::optional<std::size_t> card;
    std::optional<std::size_t> destination;

    const Region* selected(const Snapshot* snapshot) const;
    void select(std::string id);
    bool inspect(const Snapshot* snapshot, std::size_t slot);
    bool stage(const Snapshot* snapshot, std::size_t slot);
};

}
