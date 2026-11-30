#include "connected_view.hpp"
#include "connected_graph_series.hpp"
#include "connected_markup.hpp"

#include <algorithm>

namespace waffle::connected {
namespace {

using GroupSet = std::bitset<std::tuple_size_v<SeriesValues>>;

constexpr std::uint64_t mask(std::initializer_list<Series> series)
{
    std::uint64_t value = 0;
    for (const auto item : series) value |= std::uint64_t{1} << index(item);
    return value;
}

constexpr std::array tabIds{"graph-chaos", "graph-stock", "graph-people"};
constexpr auto localThreats = mask({Series::unrest, Series::force, Series::requiredForce});
constexpr std::array tabMasks{
    mask({Series::chaos, Series::monsters, Series::pressure, Series::resistance}),
    mask({Series::food, Series::currency, Series::housing, Series::population}),
    mask({Series::population, Series::housing, Series::villagers, Series::strangers,
          Series::villagerWorkers, Series::strangerWorkers}),
};

constexpr std::array legendIds{"graph-label-one", "graph-label-two"};
constexpr std::size_t pageSize = legendIds.size();

}

View::SeriesSet View::seriesChoices() const
{
    if (graphPreviousContext_) return previousGraphSeries_;
    if (localGraph_ && graphTab_ == GraphTab::chaos) return GroupSet(localThreats);
    return GroupSet(tabMasks[static_cast<std::size_t>(graphTab_)]);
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

    const auto tab = graphPreviousContext_ ? previousGraphTab_ : graphTab_;
    for (std::size_t i = 0; i < tabIds.size(); ++i) {
        auto& button = element(tabIds[i]);
        const bool on = i == static_cast<std::size_t>(tab);
        if (button.IsClassSet("on") != on) {
            button.SetClass("on", on);
            button.SetAttribute("aria-pressed", on ? "true" : "false");
        }
        if (graphPreviousContext_ && !button.HasAttribute("disabled")) button.SetAttribute("disabled", "");
        else if (!graphPreviousContext_ && button.HasAttribute("disabled")) button.RemoveAttribute("disabled");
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

bool View::activateSeries(std::string_view op)
{
    if (op == "graph-scope") {
        if (graphPreviousContext_) return true;
        localGraph_ = !localGraph_;
        legendPage_ = 0;
    } else if (const auto it = std::ranges::find(tabIds, op); it != tabIds.end()) {
        if (graphPreviousContext_) return true;
        const auto tab = static_cast<GraphTab>(it - tabIds.begin());
        if (graphTab_ == tab) return true;
        graphTab_ = tab;
        legendPage_ = 0;
    } else if (op == "graph-key-prev" || op == "graph-key-next") {
        if (op == "graph-key-next") ++legendPage_;
        else if (legendPage_) --legendPage_;
    } else if (op == "graph-help-one" || op == "graph-help-two") {
        const auto entry = pageSize * legendPage_ + (op == "graph-help-two");
        if (entry < activeSeries_.size()) {
            const auto series = activeSeries_[entry];
            if (seriesHelp_ == series) showSeriesHelp({});
            else {
                showMoonReference(false);
                showSeriesHelp(series);
            }
        }
        return true;
    } else return false;
    showSeriesHelp({});
    seriesDirty_ = true;
    return true;
}

}
