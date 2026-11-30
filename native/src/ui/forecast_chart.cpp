#include "ui/forecast_chart.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace waffle::connected {

SeriesValues plotValues(const timegraph::SummaryHeader& header, const timegraph::SiteSummary* site)
{
    const auto& stats = header.chronicle;
    SeriesValues values{static_cast<float>(header.population), static_cast<float>(header.food),
        static_cast<float>(header.currency), stats.faith, stats.happiness, static_cast<float>(header.housing),
        static_cast<float>(header.residency[0].population), static_cast<float>(header.residency[1].population),
        static_cast<float>(header.residency[0].freeWorkers), static_cast<float>(header.residency[1].freeWorkers),
        0, 0, 0, 0,
        static_cast<float>(header.totalResidents), static_cast<float>(header.crownResidents),
        static_cast<float>(header.population),
        static_cast<float>(header.prestige), static_cast<float>(stats.controlledRegions),
        static_cast<float>(header.chaosPower), static_cast<float>(header.monsterCount),
        static_cast<float>(header.chaosRawPressure), static_cast<float>(header.chaosResistance)};
    if (site) {
        const auto& [villagers, strangers] = site->residency;
        const auto weight = [&](double villager, double stranger) {
            return site->population > 0 ? static_cast<float>((villager * villagers.workers.population +
                stranger * strangers.workers.population) / site->population) : 0.f;
        };
        const std::array local{static_cast<float>(site->population), static_cast<float>(site->food),
            static_cast<float>(site->currency), weight(villagers.faith, strangers.faith),
            weight(villagers.happiness, strangers.happiness), static_cast<float>(site->housing),
            static_cast<float>(villagers.workers.population), static_cast<float>(strangers.workers.population),
            static_cast<float>(villagers.workers.freeWorkers), static_cast<float>(strangers.workers.freeWorkers),
            static_cast<float>(site->loyalSharePercent), static_cast<float>(site->holdingForce),
            static_cast<float>(site->requiredForce), static_cast<float>(site->unrestYears),
            static_cast<float>(site->population), site->crown ? static_cast<float>(site->population) : 0.f,
            site->player ? static_cast<float>(site->population) : 0.f};
        std::ranges::copy(local, values.begin());
    }
    return values;
}

void Band::append(float value)
{
    last = value;
    low = std::min(low, value);
    high = std::max(high, value);
}

void Band::append(Band tail)
{
    last = tail.last;
    low = std::min(low, tail.low);
    high = std::max(high, tail.high);
}

void Chart::begin(const timegraph::Coverage& info)
{
    generation = info.generation;
    start = info.start;
    end = info.target;
    currentSites_.resize(info.regions);
    previousSites_.resize(info.regions);
    stockTracks_.resize(info.regions);
    // These tables have known sizes. Regional records grow in pages so
    // publishing another block never copies all the earlier envelopes.
    const auto reserveRows = info.publishedThrough && info.completion != timegraph::Completion::running
        ? *info.publishedThrough - start + 1 : end - start + 1;
    for (auto blocks = (reserveRows + blockSeconds - 1) / blockSeconds; blocks; blocks /= 2) {
        auto& level = levels_.emplace_back();
        level.civilization.reserve(static_cast<std::size_t>(blocks));
        level.indices.reserve(static_cast<std::size_t>(blocks) * info.regions);
    }
}

void Chart::Level::appendLocal(const LocalBands& bands, std::size_t regionCount)
{
    if (indices.size() >= regionCount) {
        const auto previous = indices[indices.size() - regionCount];
        if (std::memcmp(&record(previous), &bands, sizeof(bands)) == 0) {
            indices.push_back(previous);
            return;
        }
    }
    if (pages.empty() || pages.back().size() == pageSize) pages.emplace_back().reserve(pageSize);
    auto& page = pages.back();
    indices.push_back((pages.size() - 1) * pageSize + page.size());
    page.push_back(bands);
}

void Chart::finishBlock()
{
    auto& fine = levels_.front();
    fine.civilization.push_back(currentCiv_);
    const auto regions = currentSites_.size();
    for (const auto& site : currentSites_) fine.appendLocal(site, regions);
    const auto combine = [](auto bands, const auto& tail) {
        for (std::size_t i = 0; i < bands.size(); ++i) bands[i].append(tail[i]);
        return bands;
    };
    for (std::size_t i = 1; i < levels_.size(); ++i) {
        const auto& child = levels_[i - 1];
        const auto count = child.civilization.size();
        if (count % 2) break;
        auto& parent = levels_[i];
        parent.civilization.push_back(combine(child.civilization[count - 2], child.civilization.back()));
        for (std::size_t region = 0; region < regions; ++region) {
            const auto left = child.indices[(count - 2) * regions + region];
            const auto right = child.indices[(count - 1) * regions + region];
            if (left == right) parent.appendLocal(child.record(left), regions);
            else parent.appendLocal(combine(child.record(left), child.record(right)), regions);
        }
    }
}

void Chart::StockTrack::append(Second index, float amount)
{
    if (index == 0) current = {amount, amount, amount, amount};
    else {
        if (next < index) current.append(0);
        current.append(amount);
    }
    next = index + 1;
}

void Chart::StockTrack::finish(Second block)
{
    if (next < blockSeconds) current.append(0);
    next = 0;
    if (levels.empty()) levels.emplace_back().resize(block);
    levels[0].push_back(std::exchange(current, Band{}));
    for (std::size_t i = 1; block % 2 == 1; ++i) {
        block /= 2;
        if (i == levels.size()) levels.emplace_back().resize(block);
        const auto& child = levels[i - 1];
        auto combined = child[2 * block];
        combined.append(child[2 * block + 1]);
        levels[i].push_back(combined);
    }
}

void Chart::append(const timegraph::SummaryHeader& header, std::span<const timegraph::SiteSummary> sites)
{
    const auto second = static_cast<Second>(header.second);
    const auto offset = second - start;
    const auto index = offset % blockSeconds;
    const auto put = [&](auto& bands, const auto& series, const SeriesValues& values) {
        for (std::size_t i = 0; i < bands.size(); ++i) {
            const auto value = values[static_cast<std::size_t>(series[i])];
            if (index) bands[i].append(value);
            else bands[i] = {value, value, value, value};
        }
    };
    put(currentCiv_, civSeries, plotValues(header));
    for (std::size_t i = 0; i < sites.size(); ++i) {
        const auto& site = sites[i];
        auto& tracks = stockTracks_[i];
        for (const auto& amount : site.stock) {
            if (!amount.type) break;
            auto at = std::ranges::find(tracks, amount.type, &StockTrack::type);
            if (at == tracks.end()) {
                tracks.push_back({.type = amount.type});
                at = tracks.end() - 1;
            }
            at->append(index, amount.amount);
        }
        if (index == blockSeconds - 1)
            for (auto& track : tracks) track.finish(offset / blockSeconds);
        auto& previous = previousSites_[i];
        if (index && std::memcmp(&site, &previous, sizeof(site)) == 0) continue;
        previous = site;
        put(currentSites_[i], localSeries, plotValues(header, &site));
    }
    if (index == blockSeconds - 1) finishBlock();

    const auto& stats = header.chronicle;
    unsigned kinds = (stats.deaths ? deaths : 0u) | (stats.migrations ? migration : 0u) |
        (stats.raids ? raid : 0u) | (header.terminal ? runEnd : 0u);
    int delta = 0;
    if (through) {
        delta = static_cast<int>(stats.controlledRegions) - static_cast<int>(previous_.chronicle.controlledRegions);
        const bool changed = stats.controlSignature != previous_.chronicle.controlSignature;
        if (changed) kinds |= territory;
        if (!changed && previous_.population >= 8 && header.population <= previous_.population * .75)
            kinds |= collapse;
        if (previous_.currentVassalResolutionSecond == header.second &&
            header.currentVassalResolutionSecond != header.second) kinds |= outcome;
        if (header.currentVassal && header.currentVassal != previous_.currentVassal) kinds |= succession;
        if (header.latestVassalEndSecond > previous_.latestVassalEndSecond ||
            (!header.currentVassal && previous_.currentVassal)) kinds |= vassalEnd;
    } else if (header.currentVassal && !second) {
        kinds |= succession;
    }
    if (kinds) {
        if (kinds & vassalEnd) tenureEnds.push_back(second);
        if (kinds & ~(deaths | migration) || stats.deaths >= 3 || stats.migrations >= 3)
            landmarks.push_back(events.size());
        events.push_back({second, kinds, stats, header.terminal, delta});
    }
    through = second;
    terminal = header.terminal;
    previous_ = header;
}

void Chart::columns(Series series, std::size_t scope, Second first, Second last, std::size_t limit,
                    std::vector<Column>& out) const
{
    out.clear();
    if (!through || last < start || first > *through || !limit) return;
    const auto regions = currentSites_.size();
    if (scope > regions) return;
    const auto choices = scope ? std::span<const Series>(localSeries) : std::span<const Series>(civSeries);
    const auto found = std::ranges::find(choices, series);
    if (found == choices.end()) return;
    const auto column = static_cast<std::size_t>(found - choices.begin());
    const auto lower = std::max(first, start) - start;
    const auto upper = std::min(last, *through) - start;
    if (lower > upper) return;
    Second step = blockSeconds;
    std::size_t level = 0;
    for (; (last - first) / step >= limit && level + 1 < levels_.size(); ++level) step *= 2;
    for (auto block = lower / step * step; block <= upper; block += step) {
        std::optional<Band> band;
        const auto end = std::min(block + step - 1, upper);
        std::size_t availableLevel = level;
        auto size = step;
        for (auto row = block; row <= end; row += size) {
            while (availableLevel && row + size - 1 > end) {
                --availableLevel;
                size /= 2;
            }
            const auto& layer = levels_[availableLevel];
            const auto blockIndex = static_cast<std::size_t>(row / size);
            Band part;
            if (blockIndex == layer.civilization.size()) {
                // The last 16-second block is visible while still filling.
                part = scope ? currentSites_[scope - 1][column] : currentCiv_[column];
            } else if (scope) {
                const auto record = layer.indices[blockIndex * regions + scope - 1];
                part = layer.record(record)[column];
            } else part = layer.civilization[blockIndex][column];
            if (band) band->append(part);
            else band = part;
        }
        out.push_back({start + block, start + end, *band});
    }
}

void Chart::stockColumns(timegraph::StockType type, std::size_t scope, Second first, Second last, std::size_t limit,
                         std::vector<Column>& out) const
{
    out.clear();
    if (!through || !scope || scope > stockTracks_.size() || last < start || first > *through || !limit) return;
    const auto lower = std::max(first, start) - start;
    const auto upper = std::min(last, *through) - start;
    if (lower > upper) return;
    const auto& tracks = stockTracks_[scope - 1];
    const auto track = std::ranges::find(tracks, type, &StockTrack::type);
    if (track == tracks.end()) {
        out.push_back({start + lower, start + upper, {}});
        return;
    }
    Second step = blockSeconds;
    std::size_t level = 0;
    while ((last - first) / step >= limit && level + 1 < levels_.size()) {
        ++level;
        step *= 2;
    }
    for (auto block = lower / step * step; block <= upper; block += step) {
        std::optional<Band> band;
        const auto end = std::min(block + step - 1, upper);
        auto size = step;
        auto layer = level;
        for (auto row = block; row <= end; row += size) {
            while (layer && row + size - 1 > end) {
                --layer;
                size /= 2;
            }
            Band part;
            const auto index = row / size;
            if (layer < track->levels.size() && index < track->levels[layer].size())
                part = track->levels[layer][index];
            else if (!layer && index == (*through - start) / blockSeconds && (*through - start) % blockSeconds != blockSeconds - 1) {
                part = track->current;
                if (track->next <= end - row) part.append(0);
            }
            if (band) band->append(part);
            else band = part;
        }
        out.push_back({start + block, start + end, *band});
    }
}

std::size_t Chart::bytes() const
{
    std::size_t total = events.capacity() * sizeof(ChronicleEvent) + landmarks.capacity() * sizeof(std::size_t) +
        tenureEnds.capacity() * sizeof(Second) +
        previousSites_.capacity() * sizeof(timegraph::SiteSummary) +
        sizeof(currentCiv_) + currentSites_.capacity() * sizeof(LocalBands) +
        levels_.capacity() * sizeof(levels_.front());
    for (const auto& level : levels_) {
        total += level.civilization.capacity() * sizeof(CivBands) + level.indices.capacity() * sizeof(std::size_t) +
            level.pages.capacity() * sizeof(level.pages.front());
        for (const auto& page : level.pages) total += page.capacity() * sizeof(LocalBands);
    }
    total += stockTracks_.capacity() * sizeof(stockTracks_.front());
    for (const auto& tracks : stockTracks_) {
        total += tracks.capacity() * sizeof(StockTrack);
        for (const auto& track : tracks) {
            total += track.levels.capacity() * sizeof(track.levels.front());
            for (const auto& level : track.levels) total += level.capacity() * sizeof(Band);
        }
    }
    return total;
}

const char* terminalText(sim::browser::RunEndReason reason)
{
    using enum sim::browser::RunEndReason;
    switch (reason) {
    case monsterOverrun: return "Monster Overrun";
    case territorialLoss: return "All territory lost";
    case tenuresExhausted: return "No Vassals remain";
    }
    return "Run ended";
}

std::string eventText(const ChronicleEvent& event)
{
    std::string text;
    const auto add = [&](std::string label) {
        if (!text.empty()) text += "  ·  ";
        text += label;
    };
    if (event.terminal) add(terminalText(*event.terminal));
    if (event.kinds & territory) {
        if (event.regionDelta == 0) add("Territory changed");
        else add(std::to_string(std::abs(event.regionDelta)) +
            (event.regionDelta > 0 ? " gained" : " lost") + " · " +
            std::to_string(event.figures.controlledRegions) + " controlled");
    }
    if (event.kinds & raid) add(std::to_string(event.figures.raids) + (event.figures.raids == 1 ? " raid" : " raids"));
    if (event.kinds & collapse) add("Population collapse");
    if (event.kinds & deaths) add(std::to_string(event.figures.deaths) +
        (event.figures.deaths == 1 ? " death" : " deaths"));
    if (event.kinds & migration) add(std::to_string(event.figures.migrations) +
        (event.figures.migrations == 1 ? " migration" : " migrations"));
    if (event.kinds & outcome) add("Vassal decision resolved");
    if (event.kinds & succession) add("Vassal appointed");
    if (event.kinds & vassalEnd) add("Vassal tenure ended");
    return text;
}

Second TimeWindow::at(double ratio) const
{
    return first + static_cast<Second>(std::round(std::clamp(ratio, 0., 1.) * (last - first)));
}

double TimeWindow::fraction(Second second) const
{
    return (static_cast<double>(second) - static_cast<double>(first)) / span();
}

TimeWindow TimeWindow::centered(Second second, Second width) const
{
    width = std::min(width, last - first);
    const auto left = std::clamp(second - std::min(second, width / 2), first, last - width);
    return {left, left + width};
}

TimeWindow TimeWindow::zoom(Second anchor, double factor) const
{
    const auto width = std::max<Second>(8, static_cast<Second>(std::round(span() * factor)));
    const auto offset = static_cast<Second>(std::round(width * std::clamp(fraction(anchor), 0., 1.)));
    const auto left = anchor - std::min(anchor, offset);
    return {left, left + width};
}

}
