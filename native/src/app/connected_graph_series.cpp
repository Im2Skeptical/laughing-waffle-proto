#include "connected_view.hpp"
#include "connected_graph_series.hpp"
#include "connected_markup.hpp"

#include <algorithm>
#include <charconv>

namespace waffle::connected {
namespace {

using GroupSet = std::bitset<std::tuple_size_v<SeriesValues>>;

constexpr std::uint64_t mask(std::initializer_list<Series> series)
{
    std::uint64_t value = 0;
    for (const auto item : series) value |= std::uint64_t{1} << index(item);
    return value;
}

constexpr std::array groupIds{"graph-people", "graph-belief", "graph-stock", "graph-realm", "graph-chaos"};
constexpr std::array groupMasks{
    mask({Series::population, Series::housing, Series::villagers, Series::strangers,
          Series::villagerWorkers, Series::strangerWorkers}),
    mask({Series::faith, Series::happiness}),
    mask({Series::food, Series::currency, Series::housing, Series::population}),
    mask({Series::prestige, Series::regions, Series::loyalShare, Series::force, Series::requiredForce, Series::unrest}),
    mask({Series::chaos, Series::monsters, Series::pressure, Series::resistance}),
};

bool available(std::size_t column, bool local)
{
    if (local) return column < localSeriesCount;
    return column < index(Series::loyalShare) || column >= localSeriesCount;
}

GroupSet groupSelection(std::size_t group, bool local)
{
    GroupSet allowed;
    for (std::size_t i = 0; i < allowed.size(); ++i) allowed.set(i, available(i, local));
    return GroupSet(groupMasks[group]) & allowed;
}

constexpr std::array legendIds{"graph-label-one", "graph-label-two"};
constexpr std::size_t pageSize = legendIds.size();

}

void View::rebuildSeriesMenu()
{
    if (seriesMenuLocal_ == localGraph_) return;
    seriesMenuLocal_ = localGraph_;
    std::string rml;
    for (std::size_t i = 0; i < seriesCount; ++i) {
        if (!available(i, localGraph_)) continue;
        const auto id = std::to_string(i);
        const auto& legend = legends[i];
        rml += "<button class=\"tab\" id=\"series-" + id + "\" data-op=\"graph-series-toggle\" data-id=\"" +
            id + "\" data-help=\"" + markup::escape(legend.help) + "\">" + legend.name + "</button>";
    }
    element("graph-individual").SetInnerRML(rml);
}

void View::refreshSeries()
{
    if (!seriesDirty_) return;
    seriesDirty_ = false;
    activeSeries_.clear();
    const auto& choices = seriesChoices();
    for (std::size_t i = 0; i < seriesCount; ++i)
        if (choices[i]) activeSeries_.push_back(static_cast<Series>(i));
    const auto pages = std::max<std::size_t>(1, (activeSeries_.size() + pageSize - 1) / pageSize);
    legendPage_ = std::min(legendPage_, pages - 1);
    for (std::size_t i = 0; i < legendIds.size(); ++i) {
        auto& key = element(legendIds[i]);
        const auto entry = pageSize * legendPage_ + i;
        const bool present = entry < activeSeries_.size();
        key.SetProperty("visibility", present || (entry == 0) ? "visible" : "hidden");
        if (!present) {
            key.SetInnerRML(entry == 0 ? "No series selected" : "");
            key.RemoveAttribute("data-help");
            key.SetProperty("color", "#b3a88c");
            key.SetAttribute("disabled", "");
            continue;
        }
        const auto series = activeSeries_[entry];
        const auto& label = legends[index(series)];
        key.RemoveAttribute("disabled");
        key.SetInnerRML(label.name);
        key.SetProperty("color", label.colour);
        key.SetClass("on", seriesHelp_ == series);
        key.SetAttribute("data-help", label.help);
    }
    for (const auto& [id, enabled] : {std::pair{"graph-key-prev", legendPage_ > 0},
            {"graph-key-next", legendPage_ + 1 < pages}}) {
        auto& button = element(id);
        if (enabled) button.RemoveAttribute("disabled");
        else button.SetAttribute("disabled", "");
    }
    element("graph-key-page").SetProperty("display", pages > 1 ? "flex" : "none");
    element("graph-key-count").SetInnerRML(std::to_string(legendPage_ + 1) + " / " + std::to_string(pages));

    if (!seriesMenu_) return;
    rebuildSeriesMenu();
    element("graph-choices-title").SetInnerRML("Graph series · " + markup::escape(graphScopeLabel_));
    const auto press = [](Rml::Element& button, bool on) {
        button.SetClass("on", on);
        button.SetAttribute("aria-pressed", on ? "true" : "false");
    };
    for (std::size_t i = 0; i < groupIds.size(); ++i) {
        const auto group = groupSelection(i, localGraph_);
        auto& button = element(groupIds[i]);
        button.SetProperty("display", group.any() ? "inline-block" : "none");
        press(button, group.any() && (group & choices) == group);
    }
    for (int i = 0; i < element("graph-individual").GetNumChildren(); ++i) {
        auto& button = *element("graph-individual").GetChild(i);
        press(button, choices[button.GetAttribute<int>("data-id", 0)]);
    }
}

void View::showSeriesHelp(std::optional<Series> series)
{
    if (seriesHelp_ == series) return;
    seriesHelp_ = series;
    seriesDirty_ = true;
    auto& help = element("graph-series-help");
    help.SetProperty("display", series ? "block" : "none");
    if (!series) return;
    const auto& label = legends[index(*series)];
    help.SetInnerRML("<strong>" + std::string(label.name) + "</strong><p>" +
        label.help + " Each trace uses its own scale.</p>");
}

bool View::activateSeries(std::string_view op, std::string_view id)
{
    if (op == "graph-scope") {
        localGraph_ = !localGraph_;
        legendPage_ = 0;
    } else if (op == "graph-choose-series") {
        showGraphInspector(!seriesMenu_, false);
    } else if (op == "graph-series-toggle") {
        std::size_t column{};
        const auto end = id.data() + id.size();
        const auto [at, error] = std::from_chars(id.data(), end, column);
        if (error == std::errc{} && at == end && column < seriesCount && available(column, localGraph_))
            seriesChoices_[localGraph_].flip(column);
    } else if (const auto it = std::ranges::find(groupIds, op); it != groupIds.end()) {
        const auto group = groupSelection(static_cast<std::size_t>(it - groupIds.begin()), localGraph_);
        auto& choices = seriesChoices_[localGraph_];
        if ((group & choices) != group) choices |= group;
        else {
            GroupSet retained;
            for (std::size_t i = 0; i < groupIds.size(); ++i) {
                if (i == static_cast<std::size_t>(it - groupIds.begin())) continue;
                const auto other = groupSelection(i, localGraph_);
                if ((other & choices) == other) retained |= other;
            }
            choices &= ~(group & ~retained);
        }
    } else if (op == "graph-key-prev" || op == "graph-key-next") {
        if (op == "graph-key-next") ++legendPage_;
        else if (legendPage_) --legendPage_;
    } else if (op == "graph-help-one" || op == "graph-help-two") {
        const auto entry = pageSize * legendPage_ + (op == "graph-help-two");
        if (entry < activeSeries_.size()) {
            const auto series = activeSeries_[entry];
            if (seriesHelp_ == series) showSeriesHelp({});
            else {
                showGraphInspector(false, false);
                showSeriesHelp(series);
            }
        }
        return true;
    } else return false;
    if (op != "graph-choose-series") showSeriesHelp({});
    seriesDirty_ = true;
    return true;
}

}
