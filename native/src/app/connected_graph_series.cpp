#include "connected_view.hpp"
#include "connected_graph_series.hpp"
#include "connected_markup.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace waffle::connected {
namespace {

constexpr std::array tabIds{"graph-chaos", "graph-stock", "graph-people"};
constexpr std::array chaos{GraphLine{Series::monsters}, GraphLine{Series::resistance}, GraphLine{Series::pressure}};
constexpr std::array resources{GraphLine{Series::food}, GraphLine{Series::currency}};
constexpr std::array population{GraphLine{Series::totalResidents}, GraphLine{Series::crownResidents},
    GraphLine{Series::playerResidents}};

std::string_view traitLabel(std::string_view trait)
{
    return trait == "Edible" ? "Food" : trait;
}

std::string stockIcon(std::string_view trait)
{
    std::string icon = "stock-";
    for (const auto ch : trait) icon += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return icon;
}

bool specific(std::string_view trait) { return trait != "Edible" && trait != "Construction"; }

std::string graphIcon(GraphLine line, const timegraph::StockCatalog* catalog)
{
    if (line.stock && catalog) {
        const auto& traits = catalog->traits(line.stock);
        const auto first = std::ranges::find_if(traits, specific);
        return stockIcon(first == traits.end() ? traits.front() : *first);
    }
    switch (line.series) {
        case Series::food: return "stock-edible";
        case Series::currency: return "stock-currency";
        case Series::crownResidents: return "crown";
        case Series::playerResidents: return "freeAllegiance";
        case Series::totalResidents: return "birth";
        case Series::monsters: return "death";
        case Series::resistance: return "faith";
        case Series::pressure: return "phase";
        default: return "stock";
    }
}

std::string graphHelp(GraphLine line, const timegraph::StockCatalog* catalog)
{
    if (line.stock && catalog) {
        std::string text = "Stock held across installed holders of this type. Each unit counts once. Traits";
        for (const auto& trait : catalog->traits(line.stock)) text += " · " + std::string(traitLabel(trait));
        return text;
    }
    return legends[index(line.series)].help;
}

std::string colour(Ink ink)
{
    return "rgb(" + std::to_string(ink[0]) + "," + std::to_string(ink[1]) + "," + std::to_string(ink[2]) + ")";
}

std::optional<float> traceDistance(const std::vector<SDL_FPoint>& points, SDL_FPoint point)
{
    if (points.empty() || point.x < points.front().x || point.x > points.back().x + 1.f) return {};
    const auto right = std::ranges::lower_bound(points, point.x, {}, &SDL_FPoint::x);
    if (right == points.begin() || right == points.end())
        return std::abs(point.y - (right == points.end() ? points.back().y : right->y));
    const auto left = right - 1;
    const auto ratio = (point.x - left->x) / (right->x - left->x);
    return std::abs(point.y - std::lerp(left->y, right->y, ratio));
}

}

Ink graphInk(GraphLine line, const timegraph::StockCatalog* catalog)
{
    if (!line.stock || !catalog) return legends[index(line.series)].ink;
    constexpr std::array stockInks{Ink{115, 182, 138}, Ink{216, 173, 82}, Ink{119, 159, 205},
        Ink{197, 136, 110}, Ink{177, 153, 203}, Ink{146, 181, 176}, Ink{194, 185, 128}, Ink{177, 132, 154}};
    std::uint32_t hash = 0;
    for (const auto& trait : catalog->traits(line.stock)) {
        for (const auto ch : trait) hash = 31 * hash + static_cast<unsigned char>(ch);
        hash = 31 * hash + '+';
    }
    return stockInks[hash % stockInks.size()];
}

std::string graphName(GraphLine line, const timegraph::StockCatalog* catalog)
{
    if (!line.stock || !catalog) return legends[index(line.series)].name;
    const auto& traits = catalog->traits(line.stock);
    const bool hasSpecific = std::ranges::any_of(traits, specific);
    std::string name;
    for (const auto& trait : traits) {
        if (hasSpecific && !specific(trait)) continue;
        if (!name.empty()) name += " / ";
        name += traitLabel(trait);
    }
    return name + " Stock";
}

void View::refreshSeries()
{
    const auto tab = graphPreviousContext_ ? previousGraphTab_ : graphTab_;
    const auto* snapshot = session_.displayed();
    std::array<GraphLine, graphLineLimit> stocks{};
    std::span<const GraphLine> choices;
    if (graphPreviousContext_) choices = previousGraphSeries_;
    else if (tab == GraphTab::chaos) choices = chaos;
    else if (tab == GraphTab::population) choices = population;
    else if (graphScope_ == civilizationScope) choices = resources;
    else if (snapshot && graphScope_ <= snapshot->regions.size() && snapshot->stockCatalog) {
        auto at = stocks.begin();
        for (const auto& held : snapshot->regions[graphScope_ - 1].stock) {
            if (!held.type) break;
            *at++ = {Series::food, held.type};
        }
        choices = std::span<const GraphLine>(stocks.begin(), at);
        std::ranges::sort(std::span(stocks.begin(), at), [&](GraphLine a, GraphLine b) {
            return snapshot->stockCatalog->traits(a.stock) < snapshot->stockCatalog->traits(b.stock);
        });
    }
    if (!seriesDirty_ && std::ranges::equal(activeSeries_, choices)) {
        refreshSeriesKey();
        return;
    }
    seriesDirty_ = false;
    activeSeries_.assign(choices.begin(), choices.end());
    graphTraceCount_ = 0;
    if (!readingLine_ || std::ranges::find(activeSeries_, *readingLine_) == activeSeries_.end())
        readingLine_ = activeSeries_.empty() ? std::nullopt : std::optional(activeSeries_.front());
    if (seriesHelp_ && std::ranges::find(activeSeries_, *seriesHelp_) == activeSeries_.end()) showSeriesHelp({});
    refreshSeriesKey();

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

void View::refreshSeriesKey()
{
    const auto* snapshot = session_.displayed();
    const auto& chart = graphPreviousContext_ ? session_.previousChart() : session_.chart();
    const auto second = snapshot && chart.through && snapshot->second >= chart.start && snapshot->second <= *chart.through ?
        std::optional(snapshot->second) : std::nullopt;
    const bool rebuild = seriesDirty_ || shownLine_ != readingLine_ || !keyInitialised_ ||
        keyScope_ != graphScope_ || keyGeneration_ != chart.generation;
    if (!rebuild && second == keySecond_ && keyScope_ == graphScope_ && keyGeneration_ == chart.generation) return;
    keySecond_ = second;
    keyGeneration_ = chart.generation;
    keyScope_ = graphScope_;
    keyInitialised_ = true;
    shownLine_ = readingLine_;
    auto& key = element("graph-label-one");
    if (!readingLine_) {
        key.SetInnerRML("<span class='graph-key-name'>No Stock</span>");
        key.SetAttribute("disabled", "");
        key.RemoveAttribute("aria-label");
        return;
    }

    const auto* catalog = snapshot ? snapshot->stockCatalog.get() : nullptr;
    const auto label = graphName(*readingLine_, catalog);
    const bool census = std::ranges::equal(activeSeries_, population);
    if (rebuild) {
        key.RemoveAttribute("disabled");
        if (census) {
            constexpr std::array names{"All", "Crown", "Yours"};
            std::string rows;
            for (std::size_t i = 0; i < population.size(); ++i) {
                const auto line = population[i];
                const auto name = i == 0 && graphScope_ == civilizationScope ? "World" : names[i];
                rows += "<span class=\"plot-cohort" + std::string(*readingLine_ == line ? " watching" : "") +
                    "\"><span class=\"plot-cohort-name\" style=\"color:" + colour(graphInk(line, catalog)) + ";\">" +
                    name + "</span><span class=\"plot-cohort-count\"></span></span>";
            }
            key.SetInnerRML(rows);
        } else {
            const auto ink = colour(graphInk(*readingLine_, catalog));
            key.SetInnerRML("<span class='graph-key-name'>" + markup::escape(label) + "</span>" +
                "<span class='graph-key-face'>" + cardIcon(graphIcon(*readingLine_, catalog)) +
                "<span class='graph-key-ink' style='background-color:" + ink + "'></span></span>" +
                "<span class='graph-key-value'></span>");
        }
    }
    // Read one exact sample in the displayed scope. Never substitute a saved
    // frontier value for an unavailable forecast sample.
    PlotSample sample;
    const bool ready = second && session_.readPlot(chart.generation, graphScope_, *second, std::span(&sample, 1));
    const auto value = [&](GraphLine line) {
        if (!ready) return std::string("–");
        return markup::number(sample.value(line), line.series == Series::resistance || line.series == Series::pressure ? 2 : 0);
    };
    key.SetAttribute("aria-label", label + " " + value(*readingLine_) + " · Inspect series");
    if (census) {
        for (std::size_t i = 0; i < population.size(); ++i)
            key.GetChild(static_cast<int>(i))->GetChild(1)->SetInnerRML(value(population[i]));
    } else key.QuerySelector(".graph-key-value")->SetInnerRML(value(*readingLine_));
}

void View::showSeriesHelp(std::optional<GraphLine> series)
{
    if (seriesHelp_ == series) return;
    seriesHelp_ = series;
    auto& help = element("graph-series-help");
    help.SetProperty("display", series ? "block" : "none");
    element("graph-label-one").SetClass("on", series.has_value());
    if (!series) return;
    const auto* snapshot = session_.displayed();
    const auto* catalog = snapshot ? snapshot->stockCatalog.get() : nullptr;
    help.SetInnerRML("<strong>" + markup::escape(graphName(*series, catalog)) + "</strong><p>" +
        markup::escape(graphHelp(*series, catalog)) + "</p>");
}

void View::pickSeries(SDL_FPoint point, bool cycle)
{
    if (!graphTraceCount_ || !SDL_PointInRectFloat(&point, &graphTraceArea_)) return;
    std::array<std::pair<float, std::size_t>, graphLineLimit> hits;
    auto end = hits.begin();
    const auto tolerance = (touch_ ? 16.f : 7.f) * density_;
    for (std::size_t i = 0; i < graphTraceCount_; ++i) {
        const auto& trace = graphTraces_[i];
        const auto current = traceDistance(trace.current, point).value_or(tolerance + 1);
        const auto previous = traceDistance(trace.previous, point).value_or(tolerance + 1);
        const auto distance = std::min(current, previous);
        if (distance <= tolerance) *end++ = {distance, i};
    }
    if (end == hits.begin()) return;
    std::sort(hits.begin(), end);
    const auto tied = std::find_if(hits.begin(), end, [&](const auto& hit) {
        return hit.first > hits.front().first + 2.f * density_;
    });
    const auto chosen = std::find_if(hits.begin(), tied, [&](const auto& hit) {
        return graphTraces_[hit.second].line == readingLine_;
    });
    const auto next = chosen == tied ? hits.begin() : cycle ? chosen + 1 : chosen;
    readingLine_ = graphTraces_[(next == tied ? hits.begin() : next)->second].line;
}

bool View::activateSeries(std::string_view op)
{
    if (op == "graph-scope") {
        if (graphPreviousContext_) return true;
        localGraph_ = !localGraph_;
    } else if (const auto it = std::ranges::find(tabIds, op); it != tabIds.end()) {
        if (graphPreviousContext_) return true;
        const auto tab = static_cast<GraphTab>(it - tabIds.begin());
        if (graphTab_ == tab) return true;
        graphTab_ = tab;
    } else if (op == "graph-help-one") {
        if (seriesHelp_) showSeriesHelp({});
        else if (readingLine_) {
            showMoonReference(false);
            showSeriesHelp(readingLine_);
        }
        return true;
    } else return false;
    showSeriesHelp({});
    seriesDirty_ = true;
    return true;
}

bool View::keySeries(SDL_Keycode key, Rml::Element* focus)
{
    if (!focus || (key != SDLK_LEFT && key != SDLK_RIGHT)) return false;
    const int direction = key == SDLK_LEFT ? -1 : 1;
    if (focus->GetId() == "graph-label-one" && readingLine_ && !activeSeries_.empty()) {
        const auto at = std::ranges::find(activeSeries_, *readingLine_);
        const auto count = static_cast<int>(activeSeries_.size());
        const auto next = (static_cast<int>(at - activeSeries_.begin()) + direction + count) % count;
        readingLine_ = activeSeries_[next];
        if (seriesHelp_) showSeriesHelp(readingLine_);
        return true;
    }
    const auto current = std::ranges::find_if(tabIds, [&](const char* id) { return focus->GetId() == id; });
    if (current == tabIds.end() || graphPreviousContext_) return false;
    const auto next = (static_cast<int>(current - tabIds.begin()) + direction + 3) % 3;
    element(tabIds[next]).Focus(true);
    activateSeries(tabIds[next]);
    return true;
}

void View::mountRegionalOverlay()
{
    auto node = document_->CreateElement("div");
    node->SetId("graph-regional-overlay");
    regionalOverlay_ = element("map").AppendChild(std::move(node));
    graphBadges_.clear();
    overlayVisible_ = false;
    overlayDirty_ = true;
}

void View::GraphBadge::refreshContent()
{
    if ((!expanded && content == compact) || (expanded && content.size() == compact.size() + detail.size() &&
        content.starts_with(compact) && content.ends_with(detail))) return;
    content = compact;
    if (expanded) content += detail;
    element->SetInnerRML(content);
}

void View::refreshRegionalOverlay(const Snapshot* snapshot, bool visible)
{
    visible = visible && snapshot && !settlementScreen_;
    if (overlayVisible_ != visible) {
        overlayVisible_ = visible;
        regionalOverlay_->SetProperty("display", visible ? "block" : "none");
        overlayDirty_ = true;
        markersDirty_ = true;
    }
    if (!visible) return;
    const auto tab = session_.previousPreview() ? previousGraphTab_ : graphTab_;
    const auto revision = session_.viewRevision();
    if (!overlayDirty_ && overlayTab_ == tab && overlayRevision_ == revision && overlayRegion_ == selection_.region) return;
    overlayDirty_ = false;
    if (overlayTab_ != tab) markersDirty_ = true;
    overlayTab_ = tab;
    overlayRevision_ = revision;
    overlayRegion_ = selection_.region;
    if (graphBadges_.size() != snapshot->regions.size()) {
        regionalOverlay_->SetInnerRML("");
        graphBadges_.clear();
        for (std::size_t i = 0; i < snapshot->regions.size(); ++i) {
            auto node = document_->CreateElement("div");
            node->SetClass("graph-badge", true);
            graphBadges_.push_back({.element = regionalOverlay_->AppendChild(std::move(node))});
        }
        markersDirty_ = true;
    }
    const auto foodIcon = tab == GraphTab::resources ? cardIcon("stock-edible") : "";
    const auto currencyIcon = tab == GraphTab::resources ? cardIcon("stock-currency") : "";
    const auto value = [](const std::string& icon, double amount, std::string_view cls = "") {
        return icon + "<span class='" + std::string(cls) + "'>" +
            markup::number(std::floor(amount)) + "</span>";
    };
    for (std::size_t i = 0; i < graphBadges_.size(); ++i) {
        auto& badge = graphBadges_[i];
        auto& node = *badge.element;
        const auto& region = snapshot->regions[i];
        const auto& crest = snapshot->crests.regions[i];
        std::string content, details;
        float width = 44, height = 17, detailHeight = 0;
        const bool unrest = crest.unrestYears.has_value();
        if (tab == GraphTab::chaos) {
            if (unrest) {
                width = 66;
                height = 24;
                content = "Unrest " + markup::number(std::ceil(*crest.unrestYears)) + "y<div class='unrest-segments'>";
                for (int part = 0; part < 10; ++part) {
                    const auto percent = std::clamp(region.unrestFraction * 10 - part, 0., 1.) * 100;
                    content += "<span class='unrest-tick'><span class='unrest-fill' style='width:" +
                        markup::number(percent, 1) + "%'></span></span>";
                }
                content += "</div>";
            } else if (crest.held && region.population > 0 &&
                region.loyalSharePercent <= (crest.minimumShare + .10) * 100) {
                width = 55;
                content = "<span class='warning'>At risk</span>";
            }
        } else if (region.hasSite && !region.ruin && !crest.monster) {
            width = 63;
            const auto warning = region.lastMealShort ? "shortage" : region.food < region.mealDemand ? "warning" : "";
            content = value(foodIcon, region.food, warning) + value(currencyIcon, region.currency);
            if (snapshot->stockCatalog) {
                for (const auto& stock : region.stock) {
                    if (!stock.type) break;
                    const auto& traits = snapshot->stockCatalog->traits(stock.type);
                    if (traits.size() == 1 && (traits.front() == "Edible" || traits.front() == "Currency")) continue;
                    const GraphLine line{Series::food, stock.type};
                    details += "<span class='graph-badge-stock'>" +
                        value(cardIcon(graphIcon(line, snapshot->stockCatalog.get())), stock.amount) + " " +
                        markup::escape(graphName(line, snapshot->stockCatalog.get())) + "</span>";
                    detailHeight += 13;
                }
                for (const auto& issue : crest.stock) {
                    if (issue.issue != StockException::missing) continue;
                    details += "<span class='graph-badge-stock shortage'>" + cardIcon(stockIcon(issue.trait)) +
                        "! " + markup::escape(issue.trait) + "</span>";
                    detailHeight += 13;
                }
            }
        }
        if (badge.compact.empty() != content.empty() || (width != badge.width || height != badge.height ||
            detailHeight != badge.detailHeight)) {
            badge.height = height;
            badge.width = width;
            badge.detailHeight = detailHeight;
            markersDirty_ = true;
        }
        badge.compact = std::move(content);
        badge.detail = std::move(details);
        badge.refreshContent();
        if (badge.compact.empty()) continue;
        const auto set = [&](const char* cls, bool on) {
            if (node.IsClassSet(cls) != on) node.SetClass(cls, on);
        };
        set("player", region.holder == Holder::player);
        set("crown", region.holder == Holder::crown);
        set("unrest", unrest);
    }
}

void View::positionRegionalOverlay()
{
    if (!overlayVisible_) return;
    const auto* snapshot = session_.displayed();
    const auto area = bounds("map");
    const auto& shapes = session_.shapes();
    auto& occupied = mapObstacles_;
    for (const bool selected : {true, false}) {
        for (std::size_t i = 0; i < graphBadges_.size() && i < shapes.size(); ++i) {
            if ((snapshot->regions[i].id == selection_.region) != selected) continue;
            auto& badge = graphBadges_[i];
            auto anchor = map_.project(shapes[i].label, area);
            bool visible = false;
            if (!badge.compact.empty() && SDL_PointInRectFloat(&anchor, &area)) {
                const auto emblem = crests_.bounds(i);
                if (emblem) anchor = {emblem->x + emblem->w * .5f, emblem->y + emblem->h + 3.f};
                else {
                    const auto roof = map_.landmark(area, i, snapshot->regions[i]);
                    anchor.y = std::max(anchor.y + std::max(9.f, area.h * .028f), roof.y + roof.h + 2 * density_);
                }
                constexpr float expandedWidth = 124.f;
                const auto fullWidth = expandedWidth * density_;
                const auto fullHeight = (badge.height + badge.detailHeight) * density_;
                const bool canExpand = badge.detailHeight > 0 && (selected ||
                    fitsRegion(map_, shapes[i], area, {anchor.x - fullWidth * .5f, anchor.y, fullWidth, fullHeight}));
                const auto place = [&](bool expanded) {
                    const auto shownWidth = expanded ? expandedWidth : badge.width;
                    const auto width = shownWidth * density_, height = expanded ? fullHeight : badge.height * density_;
                    if (width + 4 >= area.w || height + 4 >= area.h) return false;
                    for (const auto& offset : std::array<SDL_FPoint, 5>{{{0, 0}, {-.25f, 0}, {.25f, 0},
                            {0, -32}, {0, 18}}}) {
                        const int x = static_cast<int>(std::clamp(anchor.x - area.x + (offset.x - .5f) * width,
                            2.f, area.w - width - 2.f));
                        const int y = static_cast<int>(std::clamp(anchor.y - area.y + offset.y * density_,
                            2.f, area.h - height - 2.f));
                        const SDL_FRect box{area.x + x, area.y + y, width, height};
                        if (std::ranges::any_of(occupied, [&](const auto& item) {
                            return SDL_HasRectIntersectionFloat(&box, &item);
                        })) continue;
                        if (expanded && !selected && !fitsRegion(map_, shapes[i], area, box)) continue;
                        if (badge.expanded != expanded) {
                            badge.expanded = expanded;
                            badge.refreshContent();
                        }
                        if (badge.shownWidth != shownWidth) {
                            badge.shownWidth = shownWidth;
                            badge.element->SetProperty("width", markup::number(shownWidth) + "dp");
                        }
                        if (badge.x != x) badge.element->SetProperty(Rml::PropertyId::Left, Rml::Property(float(x), Rml::Unit::PX));
                        if (badge.y != y) badge.element->SetProperty(Rml::PropertyId::Top, Rml::Property(float(y), Rml::Unit::PX));
                        badge.x = x;
                        badge.y = y;
                        badge.box = box;
                        occupied.push_back(box);
                        return true;
                    }
                    return false;
                };
                visible = (canExpand && place(true)) || place(false);
            }
            if (badge.visible != visible) {
                badge.visible = visible;
                badge.element->SetProperty("display", visible ? "block" : "none");
            }
        }
    }
}

}
