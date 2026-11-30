#pragma once

#include "timegraph/forecast.hpp"

namespace waffle::connected {

using timegraph::Second;

enum class Series {
    population, food, currency, faith, happiness, housing, villagers, strangers,
    villagerWorkers, strangerWorkers, loyalShare, force, requiredForce, unrest,
    totalResidents, crownResidents, playerResidents,
    prestige, regions, chaos, monsters, pressure, resistance, count
};
using SeriesValues = std::array<float, static_cast<std::size_t>(Series::count)>;
struct GraphLine {
    Series series{};
    timegraph::StockType stock{};
    friend bool operator==(const GraphLine&, const GraphLine&) = default;
};
struct PlotSample {
    SeriesValues series;
    timegraph::StockAmounts stock;
    float value(GraphLine line) const
    {
        return line.stock ? timegraph::stockAmount(stock, line.stock) : series[static_cast<std::size_t>(line.series)];
    }
};
inline constexpr std::size_t civilizationScope = 0; // Region ordinal + 1 for a settlement.
inline constexpr std::size_t localSeriesCount = static_cast<std::size_t>(Series::prestige);
SeriesValues plotValues(const timegraph::SummaryHeader& header, const timegraph::SiteSummary* site = nullptr);

struct Band {
    float first{}, last{}, low{}, high{};
    void append(float value);
    void append(Band tail);
};

struct Column {
    Second first{}, last{};
    Band band;
};

enum EventKind : unsigned {
    deaths = 1, collapse = 2, migration = 4, raid = 8, territory = 16,
    outcome = 32, succession = 64, vassalEnd = 128, runEnd = 256,
};

struct ChronicleEvent {
    Second second{};
    unsigned kinds{};
    timegraph::ChronicleSummary figures;
    std::optional<sim::browser::RunEndReason> terminal;
    int regionDelta{};
};

std::string eventText(const ChronicleEvent& event);
const char* terminalText(sim::browser::RunEndReason reason);

// A running, interleaved min/max pyramid. Each full 16-second block is
// folded once. A wide viewport samples one level, in screen-sized work.
class Chart {
public:
    static constexpr Second blockSeconds = 16;
    static constexpr Second exactSeconds = 512;
    static constexpr std::size_t maxColumns = 224;

    void begin(const timegraph::Coverage& info);
    void append(const timegraph::SummaryHeader& header, std::span<const timegraph::RegionChange> changes);
    void columns(Series series, std::size_t scope, Second first, Second last, std::size_t limit,
                 std::vector<Column>& out) const;
    void stockColumns(timegraph::StockType type, std::size_t scope, Second first, Second last,
                      std::size_t limit, std::vector<Column>& out) const;
    std::size_t bytes() const;

    timegraph::GenerationId generation{};
    Second start{}, end{};
    std::optional<Second> through;
    std::optional<sim::browser::RunEndReason> terminal;
    std::vector<ChronicleEvent> events;
    std::vector<std::size_t> landmarks;
    std::vector<Second> tenureEnds;

private:
    static constexpr std::array civSeries{Series::population, Series::food, Series::currency,
        Series::totalResidents, Series::crownResidents, Series::monsters,
        Series::pressure, Series::resistance};
    static constexpr std::array localSeries{Series::population, Series::food, Series::currency,
        Series::requiredForce, Series::unrest, Series::crownResidents,
        Series::playerResidents};
    using CivBands = std::array<Band, civSeries.size()>;
    std::vector<std::vector<CivBands>> levels_;
    CivBands currentCiv_{};

    // Only blocks with a value change need a regional envelope. Gaps hold
    // the preceding block's last value. The latest block can still grow.
    struct Track {
        struct Entry { Second block; Band band; };
        std::vector<Entry> entries;
        // Completed pairs, groups of four, etc., indexed by entry ordinal.
        // Even a dense, rapidly changing custom series has logarithmic lookup.
        std::vector<std::vector<Band>> groups;
        void set(Second offset, float value);
        Band range(Second firstBlock, Second lastBlock) const;
        std::size_t bytes() const;
    };
    struct StockTrack {
        timegraph::StockType type;
        Track amounts;
        struct Removal { Second offset; Band before; };
        std::optional<Removal> removal;
        void update(Second offset, const timegraph::StockAmounts& holders);
    };
    struct RegionTracks {
        std::array<Track, localSeries.size()> fixed;
        std::vector<StockTrack> stocks;
    };
    std::vector<RegionTracks> regions_;
    void trackColumns(const Track& track, Second first, Second last, std::size_t limit,
                      std::vector<Column>& out) const;
    void finishBlock();
    timegraph::SummaryHeader previous_{};
};

struct TimeWindow {
    Second first{}, last{};
    friend bool operator==(const TimeWindow&, const TimeWindow&) = default;
    Second span() const { return last > first ? last - first : 1; }
    Second at(double fraction) const;
    double fraction(Second second) const;
    TimeWindow centered(Second second, Second width) const;
    TimeWindow zoom(Second anchor, double factor) const;
};

}
