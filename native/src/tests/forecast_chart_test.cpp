#include "ui/forecast_chart.hpp"

#include <algorithm>
#include <iostream>

namespace {

using namespace waffle::connected;
using namespace waffle::timegraph;

void expect(bool ok, const char* message)
{
    if (!ok) throw std::runtime_error(message);
}

void envelopes()
{
    Chart chart;
    chart.begin({.generation = 1, .start = 64, .target = 32064, .regions = 2});
    SummaryHeader header;
    std::array<SiteSummary, 2> sites;
    sites[0].population = 99;
    sites[1].population = 24;
    sites[1].residency[0] = {{18, 7}, 50, 100};
    sites[1].residency[1] = {{6, 4}, 100, 0};
    sites[1].requiredForce = 29;
    header.residency[0] = {100, 23};
    header.chaosRawPressure = 3;
    header.totalResidents = 123;
    header.crownResidents = 24;
    sites[1].crown = 1;
    const auto values = plotValues(header, &sites[1]);
    expect(values[static_cast<std::size_t>(Series::faith)] == 62.5 &&
        values[static_cast<std::size_t>(Series::happiness)] == 75, "Settlement beliefs are not population weighted");
    const auto total = plotValues(header);
    expect(values[static_cast<std::size_t>(Series::villagerWorkers)] == 7 &&
        values[static_cast<std::size_t>(Series::strangers)] == 6 &&
        total[static_cast<std::size_t>(Series::villagerWorkers)] == 23 &&
        total[static_cast<std::size_t>(Series::pressure)] == 3, "Series scopes lost residency or pressure values");
    const auto get = [](const auto& row, Series series) { return row[static_cast<std::size_t>(series)]; };
    expect(get(values, Series::totalResidents) == 24 && get(values, Series::crownResidents) == 24 &&
        get(values, Series::playerResidents) == 0 && get(total, Series::totalResidents) == 123 &&
        get(total, Series::crownResidents) == 24, "Population follows region control and includes unaffiliated residents");
    std::vector<Column> columns;
    for (Second sec = 64; sec <= chart.end; ++sec) {
        header.second = static_cast<double>(sec);
        header.population = sec == 32063 ? 10000 : 123;
        sites[1].food = sec == 31997 ? 224 : 8;
        sites[1].stock[0] = sec >= 31993 && sec <= 31999 ? StockAmount{1, static_cast<float>(sites[1].food)} : StockAmount{};
        const std::array changes{RegionChange{0, sites[0]}, RegionChange{1, sites[1]}};
        // Region zero stays constant after publication. Region one has an
        // isolated spike and a Stock holder which appears and disappears.
        chart.append(header, sec == chart.start ? std::span<const RegionChange>(changes) :
            std::span<const RegionChange>(changes).subspan(1, sec == 31993 || sec == 31997 ||
                sec == 31998 || sec == 32000 ? 1 : 0));
        if (sec >= 31997 && sec <= 32000) {
            // Inspect the same spike while its leaf is growing, when it
            // folds into a parent, and after the next leaf opens.
            chart.columns(Series::food, 2, 31968, sec, 1, columns);
            const auto peak = std::ranges::max_element(columns, {}, [](const auto& c) { return c.band.high; });
            expect(peak != columns.end() && peak->band.high == 224 && columns.back().last == sec &&
                columns.back().band.last == sites[1].food, "Regional envelope lost the growing or folded tail");
        }
        if (sec == 321) {
            chart.columns(Series::food, 2, chart.start, chart.end, Chart::maxColumns, columns);
            expect(!columns.empty() && columns.back().last == 321, "Published partial block did not reach the last row");
        }
    }
    chart.columns(Series::food, 2, chart.start, chart.end, Chart::maxColumns, columns);
    expect(columns.size() <= Chart::maxColumns + 1 && columns.back().last == chart.end, "Viewport scaled with the horizon");
    auto max = std::ranges::max_element(columns, {}, [](const auto& col) { return col.band.high; });
    expect(max != columns.end() && max->band.high == 224 && max->first <= 31997 && max->last >= 31997,
        "Decimation lost a single-second spike");
    chart.columns(Series::food, 1, 31900, chart.end, 40, columns);
    expect(!columns.empty() && columns.back().band.high == 0, "Settlement scopes share values");
    chart.columns(Series::requiredForce, 2, 31900, chart.end, 40, columns);
    expect(!columns.empty() && columns.back().band.high == 29, "Local Force series did not reach the chart");
    chart.columns(Series::population, 0, 31900, chart.end, 40, columns);
    max = std::ranges::max_element(columns, {}, [](const auto& col) { return col.band.high; });
    expect(max != columns.end() && max->band.high == 10000 && columns.back().band.last == 123,
        "Civilization tail lost its extrema or final point");
    chart.stockColumns(1, 2, chart.start, chart.end, Chart::maxColumns, columns);
    max = std::ranges::max_element(columns, {}, [](const auto& col) { return col.band.high; });
    expect(columns.size() <= Chart::maxColumns + 1 && columns.front().band.first == 0 && columns.back().band.last == 0 &&
        max != columns.end() && max->band.high == 224,
        "Stock envelopes lost their late discovery, removal or spike");
    chart.stockColumns(1, 1, chart.start, chart.end, Chart::maxColumns, columns);
    expect(!columns.empty() && columns.front().band.high == 0, "Stock escaped its regional scope");
    chart.stockColumns(1, 1, 300, 200, Chart::maxColumns, columns);
    expect(columns.empty(), "An absent Stock line escaped a clipped comparison window");
}

void sparseRanges()
{
    Chart chart;
    chart.begin({.generation = 1, .start = 7, .target = 4102, .regions = 1});
    std::vector<float> exact;
    std::vector<Column> columns;
    RegionChange change{};
    SummaryHeader header;
    for (Second i = 0; i < 4096; ++i) {
        // Dense changes, hundreds of unchanged blocks, then a returning holder.
        const float amount = (i > 107 && i < 3001) ? 9.f : static_cast<float>((i * 13) % 51);
        const bool installed = i < 789 || i > 1890;
        change.values.stock[0] = installed ? StockAmount{2, amount} : StockAmount{};
        change.values.food = installed ? amount : 0;
        header.second = static_cast<double>(chart.start + i);
        exact.push_back(static_cast<float>(change.values.food));
        chart.append(header, std::span(&change, 1));

        if (i % 131 && i != 4095) continue;
        for (const auto first : {Second{0}, i / 3}) {
            for (const auto last : {i / 2, i}) {
                for (const auto limit : {1u, 5u, 79u}) {
                    for (const bool stock : {false, true}) {
                        if (stock) chart.stockColumns(2, 1, chart.start + first, chart.start + last, limit, columns);
                        else chart.columns(Series::food, 1, chart.start + first, chart.start + last, limit, columns);
                        expect(!columns.empty() && columns.back().last == chart.start + last, "Missing sparse range");
                        for (const auto& col : columns) {
                            const auto lo = col.first - chart.start;
                            const auto hi = std::min(i, ((col.last - chart.start) / Chart::blockSeconds + 1) * Chart::blockSeconds - 1);
                            const auto values = std::span(exact).subspan(lo, hi - lo + 1);
                            const auto extrema = std::ranges::minmax(values);
                            expect(col.band.first == values.front() && col.band.last == values.back() &&
                                col.band.low == extrema.min && col.band.high == extrema.max,
                                "Indexed regional band differs from dense samples");
                        }
                    }
                }
            }
        }
    }
}

void clippedStockRemoval()
{
    Chart chart;
    chart.begin({.generation = 1, .start = 5, .target = 1500, .regions = 1});
    RegionChange change{};
    change.values.stock[0] = {1, 9};
    SummaryHeader header;
    std::vector<Column> columns;
    for (Second offset = 0; offset <= 1071; ++offset) {
        if (offset == 1061) change.values.stock = {};
        header.second = static_cast<double>(chart.start + offset);
        chart.append(header, std::span(&change, offset == 0 || offset == 1061 ? 1 : 0));
        if (offset < 1061) continue;
        for (auto limit : {1u, 200u}) {
            chart.stockColumns(1, 1, chart.start, chart.start + 1060, limit, columns);
            expect(columns.back().band.last == (offset == 1071 ? 0 : 9),
                "Clipped Stock envelope showed the trailing absence before its removal");
            chart.stockColumns(1, 1, chart.start, chart.start + offset, limit, columns);
            expect(columns.back().band.last == 0, "Published Stock removal did not reach the chart");
        }
    }
}

void chronicle()
{
    Chart chart;
    chart.begin({.generation = 2, .start = 100, .target = 500, .regions = 0});
    SummaryHeader row;
    row.second = 100;
    row.population = 118;
    row.chronicle.controlledRegions = 3;
    row.currentVassalResolutionSecond = 102;
    chart.append(row, {});
    row.second = 101;
    row.population = 85;
    row.chronicle.deaths = 5;
    row.chronicle.migrations = 2;
    chart.append(row, {});
    row.second = 102;
    row.currentVassalResolutionSecond = -1;
    row.currentVassal.value = 1;
    row.chronicle.controlSignature = 8;
    row.chronicle.controlledRegions = 2;
    row.chronicle.deaths = row.chronicle.migrations = 0;
    row.chronicle.raids = 1;
    chart.append(row, {});
    row.second = 103;
    row.terminal = waffle::sim::browser::RunEndReason::territorialLoss;
    row.chronicle.raids = 0;
    chart.append(row, {});
    expect(chart.through == 103 && chart.events.size() == 3 && chart.landmarks.size() == 3,
        "Chronicle did not keep ordered, notable event seconds");
    expect(chart.events[0].kinds == (deaths | collapse | migration) &&
        chart.events[1].kinds == (territory | outcome | succession | raid) && chart.events[1].regionDelta == -1,
        "Events at a shared second did not merge");
    expect(chart.events[2].terminal == row.terminal && eventText(chart.events[2]) == "All territory lost",
        "Run end event lost its specific reason");
    const TimeWindow bounds{64, 32064};
    const auto view = bounds.zoom(12064, .5);
    expect(view.span() == 16000 && view.fraction(12064) == bounds.fraction(12064),
        "Zoom did not keep time under the pointer");
    const auto ending = bounds.centered(32064, 400);
    expect(ending.first == 31664 && ending.at(.5) == 31864 && ending.last == 32064,
        "Overview pan did not stop at the horizon");
}

}

int main(int argc, char** argv)
{
    try {
        if (argc != 2) throw std::invalid_argument("Usage: forecast_chart_test <envelopes|chronicle>");
        const std::string_view mode = argv[1];
        if (mode == "envelopes") {
            envelopes();
            sparseRanges();
            clippedStockRemoval();
        }
        else if (mode == "chronicle") chronicle();
        else throw std::invalid_argument("Unknown forecast chart test");
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
