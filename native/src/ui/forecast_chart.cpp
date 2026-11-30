#include "ui/forecast_chart.hpp"

#include <algorithm>
#include <cmath>
#include <bit>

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
    regions_.resize(info.regions);
    const auto reserveRows = info.publishedThrough && info.completion != timegraph::Completion::running
        ? *info.publishedThrough - start + 1 : end - start + 1;
    for (auto blocks = (reserveRows + blockSeconds - 1) / blockSeconds; blocks; blocks /= 2) {
        auto& level = levels_.emplace_back();
        level.reserve(static_cast<std::size_t>(blocks));
    }
}

void Chart::finishBlock()
{
    levels_.front().push_back(currentCiv_);
    for (std::size_t i = 1; i < levels_.size(); ++i) {
        const auto& child = levels_[i - 1];
        if (child.size() % 2) break;
        auto combined = child[child.size() - 2];
        for (std::size_t j = 0; j < combined.size(); ++j) combined[j].append(child.back()[j]);
        levels_[i].push_back(combined);
    }
}

void Chart::Track::set(Second offset, float value)
{
    const float prior = entries.empty() ? 0 : entries.back().band.last;
    if (value == prior) return;
    const auto block = offset / blockSeconds;
    if (!entries.empty() && entries.back().block == block) {
        entries.back().band.append(value);
        return;
    }
    // A new block seals the previous entry. Fold complete pairs once,
    // even when their simulation seconds are far apart.
    for (auto count = entries.size(), level = std::size_t{0}; count && !(count % 2); count /= 2, ++level) {
        auto pair = level ? groups[level - 1][count - 2] : entries[count - 2].band;
        pair.append(level ? groups[level - 1].back() : entries.back().band);
        if (level == groups.size()) groups.emplace_back();
        groups[level].push_back(pair);
    }
    const float first = offset % blockSeconds ? prior : value;
    Band band{first, first, first, first};
    band.append(value);
    entries.push_back({block, band});
}

Band Chart::Track::range(Second firstBlock, Second lastBlock) const
{
    const auto begin = std::ranges::lower_bound(entries, firstBlock, {}, &Entry::block);
    const auto end = std::ranges::upper_bound(begin, entries.end(), lastBlock, {}, &Entry::block);
    const auto held = begin == entries.begin() ? 0.f : (begin - 1)->band.last;
    Band result{held, held, held, held};
    if (begin == end) return result;
    auto at = static_cast<std::size_t>(begin - entries.begin());
    if (begin->block == firstBlock) result = entries[at++].band;
    const auto finish = static_cast<std::size_t>(end - entries.begin());
    // The last entry is open and has no folded parents yet.
    const auto sealed = std::min(finish, entries.size() - 1);
    while (at < sealed) {
        const auto level = std::min<unsigned>(std::countr_zero(at), std::bit_width(sealed - at) - 1);
        result.append(level ? groups[level - 1][at >> level] : entries[at].band);
        at += std::size_t{1} << level;
    }
    if (at < finish) result.append(entries[at].band);
    return result;
}

std::size_t Chart::Track::bytes() const
{
    auto total = entries.capacity() * sizeof(Entry) + groups.capacity() * sizeof(groups.front());
    for (const auto& group : groups) total += group.capacity() * sizeof(Band);
    return total;
}

void Chart::StockTrack::update(Second offset, const timegraph::StockAmounts& holders)
{
    const auto held = std::ranges::find(holders, type, &timegraph::StockAmount::type);
    if (held != holders.end()) {
        removal.reset();
        amounts.set(offset, held->amount);
    } else if (!amounts.entries.empty() && amounts.entries.back().band.last != 0) {
        const auto block = offset / blockSeconds;
        removal = Removal{offset, amounts.range(block, block)};
        amounts.set(offset, 0);
    }
}

void Chart::append(const timegraph::SummaryHeader& header, std::span<const timegraph::RegionChange> changes)
{
    const auto second = static_cast<Second>(header.second);
    const auto offset = second - start;
    const auto index = offset % blockSeconds;
    const auto totals = plotValues(header);
    for (std::size_t i = 0; i < civSeries.size(); ++i) {
        const float value = totals[static_cast<std::size_t>(civSeries[i])];
        if (index) currentCiv_[i].append(value);
        else currentCiv_[i] = {value, value, value, value};
    }
    for (const auto& [region, site] : changes) {
        auto& tracks = regions_[region];
        const auto values = plotValues(header, &site);
        for (std::size_t i = 0; i < localSeries.size(); ++i)
            tracks.fixed[i].set(offset, values[static_cast<std::size_t>(localSeries[i])]);
        for (auto& stock : tracks.stocks) stock.update(offset, site.stock);
        for (const auto& amount : site.stock) {
            if (!amount.type) break;
            if (std::ranges::find(tracks.stocks, amount.type, &StockTrack::type) != tracks.stocks.end()) continue;
            tracks.stocks.push_back({amount.type, {}});
            tracks.stocks.back().amounts.set(offset, amount.amount);
        }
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
    const auto regions = regions_.size();
    if (scope > regions) return;
    if ((scope && series == Series::totalResidents) || (!scope && series == Series::playerResidents))
        series = Series::population;
    const auto choices = scope ? std::span<const Series>(localSeries) : std::span<const Series>(civSeries);
    const auto found = std::ranges::find(choices, series);
    if (found == choices.end()) return;
    const auto column = static_cast<std::size_t>(found - choices.begin());
    if (scope) return trackColumns(regions_[scope - 1].fixed[column], first, last, limit, out);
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
            if (blockIndex == layer.size()) part = currentCiv_[column];
            else part = layer[blockIndex][column];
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
    if (!through || !scope || scope > regions_.size() || last < first || last < start || first > *through || !limit)
        return;
    const auto& tracks = regions_[scope - 1].stocks;
    const auto track = std::ranges::find(tracks, type, &StockTrack::type);
    if (track == tracks.end()) {
        out.push_back({std::max(first, start), std::min(last, *through), {}});
        return;
    }
    trackColumns(track->amounts, first, last, limit, out);
    // Until the open leaf closes, trailing absence starts at the removal
    // second. A comparison viewport can end earlier in that same leaf.
    const auto& removal = track->removal;
    const auto published = *through - start;
    const auto block = (last - start) / blockSeconds;
    if (removal && last - start < removal->offset && removal->offset / blockSeconds == block &&
        published / blockSeconds == block && published % blockSeconds != blockSeconds - 1) {
        auto& tail = out.back();
        const auto begin = (tail.first - start) / blockSeconds;
        if (begin == block) tail.band = removal->before;
        else {
            tail.band = track->amounts.range(begin, block - 1);
            tail.band.append(removal->before);
        }
    }
}

void Chart::trackColumns(const Track& track, Second first, Second last, std::size_t limit,
                         std::vector<Column>& out) const
{
    const auto lower = std::max(first, start) - start;
    const auto upper = std::min(last, *through) - start;
    if (lower > upper) return;
    Second step = blockSeconds;
    for (std::size_t i = 1; (last - first) / step >= limit && i < levels_.size(); ++i) step *= 2;
    for (auto block = lower / step * step; block <= upper; block += step) {
        const auto end = std::min(block + step - 1, upper);
        out.push_back({start + block, start + end, track.range(block / blockSeconds, end / blockSeconds)});
    }
}

std::size_t Chart::bytes() const
{
    std::size_t total = events.capacity() * sizeof(ChronicleEvent) + landmarks.capacity() * sizeof(std::size_t) +
        tenureEnds.capacity() * sizeof(Second) + sizeof(currentCiv_) + levels_.capacity() * sizeof(levels_.front()) +
        regions_.capacity() * sizeof(RegionTracks);
    for (const auto& level : levels_) total += level.capacity() * sizeof(CivBands);
    for (const auto& region : regions_) {
        for (const auto& track : region.fixed) total += track.bytes();
        total += region.stocks.capacity() * sizeof(StockTrack);
        for (const auto& stock : region.stocks) total += stock.amounts.bytes();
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
