#include "connected_map_art.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <queue>
#include <set>

namespace waffle::connected {
namespace {

using Surface = MapTerrain::Surface;
constexpr int step = 2;
constexpr double foundationMargin = 5;

Point mix(Point a, Point b, double t) { return {std::lerp(a[0], b[0], t), std::lerp(a[1], b[1], t)}; }
double distance(Point a, Point b)
{
    const auto dx = b[0] - a[0], dy = b[1] - a[1];
    return std::sqrt(dx * dx + dy * dy);
}

struct RouteGrid {
    const MapTerrain& terrain;
    const std::vector<int>& regions;
    int width, height, x0, y0, columns, rows;
    std::vector<std::uint8_t> foundations, town;
    std::vector<float> cost;

    RouteGrid(const MapTerrain& terrain, const MapGeography& geography, const Snapshot& snapshot,
        const std::vector<int>& regions)
        : terrain(terrain), regions(regions), width(terrain.full.width), height(terrain.full.height / 2),
          foundations(terrain.surfaces.size()), town(terrain.surfaces.size())
    {
        // Live geography is contained in the padded bake. Keep the lattice
        // origin with the world even if the visible camera changes.
        const auto lo = terrain.pixel({0, 0}), hi = terrain.pixel({1, 1});
        x0 = std::max(0, static_cast<int>(std::floor(lo[0])) - 2);
        y0 = std::max(0, static_cast<int>(std::floor(lo[1])) - 2);
        columns = (std::min(width, static_cast<int>(std::ceil(hi[0])) + 2) - x0 + step - 1) / step;
        rows = (std::min(height, static_cast<int>(std::ceil(hi[1])) + 2) - y0 + step - 1) / step;
        const auto mark = [&](std::vector<std::uint8_t>& mask, Point p, double rx, double ry) {
            for (int y = std::max(0, static_cast<int>(std::floor(p[1] - ry))); y < height && y <= p[1] + ry; ++y)
                for (int x = std::max(0, static_cast<int>(std::floor(p[0] - rx))); x < width && x <= p[0] + rx; ++x) {
                    const auto dx = (x - p[0]) / rx, dy = (y - p[1]) / ry;
                    if (dx * dx + dy * dy <= 1.) mask[y * width + x] = 1;
                }
        };
        for (std::size_t i = 0; i < terrain.sites.size(); ++i) {
            const auto& site = terrain.sites[i];
            for (const auto p : site.foundations) mark(foundations, p, foundationMargin, foundationMargin);
            const auto p = terrain.pixel(geography.shapes[i].label);
            mark(town, p, 23 * site.unit * std::sqrt(.65), 16 * site.unit * std::sqrt(.65));
        }

        cost.resize(static_cast<std::size_t>(columns) * rows);
        for (int n = 0; n < static_cast<int>(cost.size()); ++n) {
            const auto p = point(n);
            const auto i = index(p), region = regions[i];
            if (region < 0 || foundations[i] || town[i]) continue;
            constexpr std::array weights{1.f, 2.8f, 1.6f, 1.f, 1.f, 2.1f, 1.f};
            const auto surface = terrain.surfaces[i];
            if (surface == Surface::river) cost[n] = 14;
            else if (surface == Surface::ground) cost[n] = weights[snapshot.regions[region].biome];
        }
    }

    Point point(int cell) const { return {double(x0 + cell % columns * step), double(y0 + cell / columns * step)}; }
    int index(Point p) const { return static_cast<int>(p[1]) * width + static_cast<int>(p[0]); }

    int nearest(Point p) const
    {
        auto best = std::numeric_limits<double>::infinity();
        int result = -1;
        for (int i = 0; i < static_cast<int>(cost.size()); ++i) {
            if (!cost[i]) continue;
            const auto q = point(i);
            const auto dx = p[0] - q[0], dy = p[1] - q[1], d = dx * dx + dy * dy;
            if (d < best) { best = d; result = i; }
        }
        return result;
    }

    bool passable(Point p, bool ferry) const
    {
        if (p[0] < 0 || p[1] < 0 || p[0] >= width || p[1] >= height) return false;
        const auto i = index(p);
        const auto surface = terrain.surfaces[i];
        return !foundations[i] && ((regions[i] >= 0 && (surface == Surface::ground || surface == Surface::river)) ||
            (ferry && (surface == Surface::sea || surface == Surface::pool)));
    }

    bool dry(Point p) const
    {
        p = {std::round(p[0]), std::round(p[1])};
        return passable(p, false) && terrain.surfaces[index(p)] == Surface::ground;
    }

    bool clear(Point a, Point b, bool dryOnly = false) const
    {
        const auto steps = std::max(1, static_cast<int>(std::ceil(distance(a, b))));
        for (int n = 0; n <= steps; ++n) {
            const auto p = mix(a, b, double(n) / steps);
            if (!passable(p, false) || town[index(p)]) return false;
            if (dryOnly && terrain.surfaces[index(p)] != Surface::ground) return false;
        }
        return true;
    }

    std::vector<Point> search(int from, int to, bool ferry) const
    {
        if (from < 0 || to < 0) return {};
        struct Entry { double score; int cell; };
        const auto compare = [](Entry a, Entry b) { return a.score > b.score; };
        std::priority_queue<Entry, std::vector<Entry>, decltype(compare)> queue(compare);
        std::vector<float> scores(cost.size(), std::numeric_limits<float>::infinity());
        std::vector<int> previous(cost.size(), -1);
        std::vector<std::uint8_t> closed(cost.size());
        const auto goal = point(to);
        const auto estimate = [&](Point p) {
            const auto dx = std::abs(p[0] - goal[0]), dy = std::abs(p[1] - goal[1]);
            // Exact unobstructed cost on the eight-neighbour lattice.
            return (std::max(dx, dy) + (std::numbers::sqrt2 - 1) * std::min(dx, dy)) / step;
        };
        const auto weight = [&](int i, Point p) {
            if (cost[i] || !ferry) return cost[i];
            const auto pixel = index(p);
            const auto surface = terrain.surfaces[pixel];
            return !foundations[pixel] && !town[pixel] && (surface == Surface::sea || surface == Surface::pool) ? 20.f : 0.f;
        };
        scores[from] = 0;
        queue.push({estimate(point(from)), from});
        while (!queue.empty()) {
            const auto current = queue.top().cell;
            queue.pop();
            if (closed[current]) continue;
            if (current == to) {
                std::vector<Point> path;
                for (int at = to; at != -1; at = previous[at]) path.push_back(point(at));
                std::ranges::reverse(path);
                return path;
            }
            closed[current] = 1;
            const auto base = point(current);
            const auto startWeight = weight(current, base);
            for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx) {
                const int col = current % columns + dx, row = current / columns + dy;
                if ((!dx && !dy) || col < 0 || row < 0 || col >= columns || row >= rows) continue;
                const int next = row * columns + col;
                if (closed[next]) continue;
                const auto p = point(next);
                const auto endWeight = weight(next, p);
                if (!endWeight || !passable(mix(base, p, .5), ferry)) continue;
                if (dx && dy && (!passable({p[0], base[1]}, ferry) || !passable({base[0], p[1]}, ferry))) continue;
                const auto alt = scores[current] + (startWeight + endWeight) * .5 * (dx && dy ? std::numbers::sqrt2 : 1.);
                if (alt >= scores[next]) continue;
                scores[next] = static_cast<float>(alt);
                previous[next] = current;
                queue.push({alt + estimate(p), next});
            }
        }
        return {};
    }
};

std::vector<Point> shapeRoute(const RouteGrid& grid, const std::vector<Point>& path)
{
    auto result = path;
    if (path.size() < 3) return result;
    // Relax the dry lattice corners, leaving bridge and ferry samples fixed.
    auto next = result;
    for (int pass = 0; pass < 16; ++pass) {
        for (std::size_t i = 1; i + 1 < path.size(); ++i) {
            const auto a = result[i - 1], b = result[i + 1];
            const auto q = mix(result[i], mix(a, b, .5), .5);
            next[i] = grid.dry(path[i]) && grid.dry(q) && grid.clear(a, q) && grid.clear(q, b) ? q : result[i];
        }
        result.swap(next);
    }
    const auto relaxed = result;
    std::vector<double> walked(path.size());
    for (std::size_t i = 1; i < path.size(); ++i)
        walked[i] = walked[i - 1] + distance(relaxed[i - 1], relaxed[i]);
    constexpr double protectedLength = 32, spanLength = 130;
    const auto total = walked.back();
    if (total < protectedLength * 3) return result;
    const auto middle = total - 2 * protectedLength;
    const auto spans = std::max(1L, std::lround(middle / spanLength));
    for (int span = 0; span < spans; ++span) {
        const auto start = protectedLength + middle * span / spans, end = protectedLength + middle * (span + 1) / spans;
        const auto first = static_cast<std::size_t>(std::lower_bound(walked.begin(), walked.end(), start) - walked.begin());
        const auto last = static_cast<std::size_t>(std::upper_bound(walked.begin(), walked.end(), end) - walked.begin());
        if (last - first < 3 || std::ranges::any_of(relaxed.begin() + first, relaxed.begin() + last,
                [&](Point p) { return !grid.dry(p); })) continue;
        const auto a = relaxed[first], b = relaxed[last - 1];
        const auto length = std::max(1., distance(a, b));
        const auto sign = (span + static_cast<int>(std::floor(path.front()[0] / 17 + path.front()[1] / 13))) % 2 ? 1 : -1;
        for (const auto amount : {1., .65, .35}) {
            for (auto i = first; i < last; ++i) {
                const auto wave = std::sin(std::numbers::pi * (walked[i] - start) / (end - start));
                const auto offset = sign * wave * wave * std::min(20., (end - start) * .16) * amount;
                result[i] = {relaxed[i][0] - (b[1] - a[1]) / length * offset, relaxed[i][1] + (b[0] - a[0]) / length * offset};
            }
            bool clear = true;
            for (auto i = first; clear && i <= last; ++i)
                clear = grid.dry(result[i]) && grid.clear(result[i - 1], result[i]);
            if (clear) break;
            std::copy(relaxed.begin() + first, relaxed.begin() + last, result.begin() + first);
        }
    }
    return result;
}

Point world(const MapTerrain& terrain, Point p) { return terrain.world({p[0] - .5, p[1] - .5}); }

std::vector<MapTerrain::RoadSample> samples(const RouteGrid& grid, const std::vector<Point>& path)
{
    std::vector<MapTerrain::RoadSample> result{{world(grid.terrain, path.front()), Surface::ground}};
    for (std::size_t i = 1; i < path.size(); ++i) {
        const auto a = path[i - 1], b = path[i];
        if (distance(a, b) < .01) continue;
        const auto s = grid.terrain.surfaceAt(mix(a, b, .5));
        if (result.size() > 1 && s != Surface::river && s == result.back().surface) {
            const auto from = grid.terrain.pixel(result[result.size() - 2].at);
            const auto chord = distance(from, b);
            const auto cross = (a[0] - from[0]) * (b[1] - from[1]) - (a[1] - from[1]) * (b[0] - from[0]);
            const auto ferry = s == Surface::sea || s == Surface::pool;
            // Sub-texel simplification trims the dynamic overlay mesh.
            // Wet runs stay short for the ferry dash, and bridges stay fixed.
            if (chord > 0 && chord < (ferry ? 12. : 16.) && std::abs(cross) < chord * .24 &&
                (ferry || grid.clear(from, b, true))) {
                result.back().at = world(grid.terrain, b);
                continue;
            }
        }
        result.push_back({world(grid.terrain, b), s});
    }
    return result;
}

bool openWater(Surface surface) { return surface == Surface::sea || surface == Surface::pool; }

MapTerrain::RoadArtwork paintRoad(const RouteGrid& grid, const MapArtwork& art,
    const Snapshot& snapshot, const std::vector<int>& regions, const std::vector<MapTerrain::RoadSample>& route,
    unsigned& bridgeVariant)
{
    MapTerrain::RoadArtwork result;
    const auto& terrain = grid.terrain;
    const auto width = terrain.full.width, height = terrain.full.height / 2;
    std::vector<Point> points;
    for (std::size_t i = 1; i < route.size(); ++i) {
        const auto a = terrain.pixel(route[i - 1].at), b = terrain.pixel(route[i].at);
        const auto steps = static_cast<int>(std::ceil(distance(a, b)));
        for (int j = 0; j < steps; ++j) points.push_back(mix(a, b, double(j) / steps));
    }
    points.push_back(terrain.pixel(route.back().at));
    const auto wet = [&](std::size_t i) { return openWater(terrain.surfaceAt(points[i])); };
    for (std::size_t first = 0; first < points.size();) {
        if (!wet(first)) { ++first; continue; }
        auto last = first;
        while (last + 1 < points.size() && wet(last + 1)) ++last;
        if (first > 0 && last + 1 < points.size()) {
            auto& stops = result.ferries.emplace_back();
            stops.push_back({world(terrain, points[first - 1]), 0.});
            for (auto n = first; n <= last + 1; ++n)
                stops.push_back({world(terrain, points[n]), stops.back().distance + distance(points[n - 1], points[n])});
        }
        first = last + 1;
    }

    std::map<int, MapTerrain::RoadTexel> pixels;
    const auto dot = [&](int x, int y, std::uint32_t color, unsigned alpha, std::size_t step, bool bridge = false) {
        if (x < 0 || y < 0 || x >= width || y >= height || !alpha) return;
        const auto key = y * width + x;
        if (regions[key] < 0 || openWater(terrain.surfaces[key])) return;
        if (!bridge && terrain.surfaces[key] == Surface::river) return;
        pixels[key] = {x, y, color << 8 | alpha, static_cast<float>(step) / std::max<std::size_t>(1, points.size() - 1)};
    };
    constexpr std::array<std::string_view, 7> biomes{"plains", "mountains", "forest", "plains", "islands", "swamp", "plains"};
    constexpr std::array<std::array<unsigned, 2>, 7> colours{{
        {0xa28d65, 0xc3b18a}, {0x8b7161, 0xbfa991}, {0x6b6446, 0xa49b70}, {0xa28d65, 0xc3b18a},
        {0xa7a27a, 0xd0c6a0}, {0x6e6958, 0xaaa18b}, {0xa28d65, 0xc3b18a}}};
    std::array<std::array<MapRect, 2>, biomes.size()> stamps;
    for (std::size_t i = 0; i < stamps.size(); ++i) {
        const auto prefix = "road-" + std::string(biomes[i]);
        stamps[i] = {art.ground.frame(prefix + "-5"), art.ground.frame(prefix + "-10")};
    }
    for (std::size_t i = 0; i < points.size(); ++i) {
        const auto p = points[i];
        const auto x = static_cast<int>(std::lround(p[0])), y = static_cast<int>(std::lround(p[1]));
        for (const auto d : {-1, 1}) {
            dot(x + d, y, 0x695338, 205, i);
            dot(x, y + d, 0x695338, 205, i);
        }
    }
    for (std::size_t i = 0; i < points.size(); ++i) {
        const auto p = points[i], a = points[i < 2 ? 0 : i - 2], b = points[std::min(points.size() - 1, i + 2)];
        const auto x = static_cast<int>(std::lround(p[0])), y = static_cast<int>(std::lround(p[1]));
        if (x < 0 || y < 0 || x >= width || y >= height) continue;
        const auto region = regions[y * width + x];
        if (region < 0) continue;
        const auto biome = snapshot.regions[region].biome;
        const auto horizontal = std::abs(b[0] - a[0]) > std::abs(b[1] - a[1]);
        const auto stamp = stamps[biome][horizontal];
        const auto along = static_cast<int>(i % 32);
        const auto* texel = art.ground.pixels.at(stamp.x + (horizontal ? along : 15),
            stamp.y + (horizontal ? 15 : along));
        const auto base = colours[biome][i % 11 >= 3];
        unsigned colour{};
        for (int channel = 0; channel < 3; ++channel)
            colour = colour << 8 | static_cast<unsigned>(std::lround(
                std::lerp(double(base >> (16 - 8 * channel) & 255), double(texel[channel]), .42)));
        dot(x, y, colour, 255, i);
    }
    for (std::size_t first = 0; first < points.size();) {
        if (terrain.surfaceAt(points[first]) != Surface::river) { ++first; continue; }
        auto last = first;
        while (last + 1 < points.size() && terrain.surfaceAt(points[last + 1]) == Surface::river) ++last;
        const auto a = points[first > 2 ? first - 3 : 0], b = points[std::min(points.size() - 1, last + 3)];
        first = last + 1;
        const auto length = distance(a, b);
        if (length < 1) continue;
        const auto stamp = art.relief.frame("terrain-bridge-" + std::to_string(bridgeVariant++ % 8));
        const auto span = length + 1.28, depth = std::min(2.56, span * stamp.h / stamp.w);
        const auto centre = mix(a, b, .5);
        const auto dx = (b[0] - a[0]) / length, dy = (b[1] - a[1]) / length;
        for (int y = static_cast<int>(std::floor(centre[1] - std::abs(dy) * span / 2 - depth)); y <= centre[1] + std::abs(dy) * span / 2 + depth; ++y)
            for (int x = static_cast<int>(std::floor(centre[0] - std::abs(dx) * span / 2 - depth)); x <= centre[0] + std::abs(dx) * span / 2 + depth; ++x) {
                const auto ox = x + .5 - centre[0], oy = y + .5 - centre[1];
                const auto u = .5 + (ox * dx + oy * dy) / span, v = .5 + (oy * dx - ox * dy) / depth;
                if (u < 0 || v < 0 || u >= 1 || v >= 1) continue;
                const auto* p = art.relief.pixels.at(stamp.x + static_cast<int>(u * stamp.w), stamp.y + static_cast<int>(v * stamp.h));
                dot(x, y, unsigned(p[0]) << 16 | unsigned(p[1]) << 8 | p[2], p[3], last, true);
            }
    }
    result.stencil.reserve(pixels.size());
    int minX = width, minY = height, maxX = 0, maxY = 0;
    for (const auto& [key, pixel] : pixels) {
        result.stencil.push_back(pixel);
        minX = std::min(minX, pixel.x);
        minY = std::min(minY, pixel.y);
        maxX = std::max(maxX, pixel.x + 1);
        maxY = std::max(maxY, pixel.y + 1);
    }
    result.stencilMin = world(terrain, {double(minX), double(minY)});
    result.stencilMax = world(terrain, {double(maxX), double(maxY)});
    return result;
}

}

void planMapRoads(MapTerrain& terrain, const MapArtwork& art, const MapGeography& geography, const Snapshot& snapshot,
    const std::vector<int>& regions)
{
    const RouteGrid grid(terrain, geography, snapshot, regions);
    std::set<MapTerrain::Road> edges;
    for (auto [a, b] : snapshot.roads) edges.emplace(std::min(a, b), std::max(a, b));
    for (std::size_t i = 0; i < geography.shapes.size(); ++i)
        for (const auto& edge : geography.shapes[i].ink)
            if (edge.neighbor >= 0) {
                const auto next = static_cast<std::size_t>(edge.neighbor);
                edges.emplace(std::min(i, next), std::max(i, next));
            }
    std::vector<int> starts;
    for (const auto& site : terrain.sites) starts.push_back(grid.nearest(terrain.pixel(site.entrance)));
    auto bridgeVariant = geography.seed;
    for (const auto& [a, b] : edges) {
        auto path = grid.search(starts[a], starts[b], false);
        if (path.empty()) path = grid.search(starts[a], starts[b], true);
        if (path.empty()) continue;
        const auto from = terrain.pixel(terrain.sites[a].entrance), to = terrain.pixel(terrain.sites[b].entrance);
        // Keep the first clear approach when a very narrow site can't reach
        // its road anchor directly without crossing a foundation or water.
        if (grid.passable(from, false) && grid.passable(mix(from, path.front(), .5), false)) path.front() = from;
        if (grid.passable(to, false) && grid.passable(mix(to, path.back(), .5), false)) path.back() = to;
        const auto edge = MapTerrain::Road{a, b};
        auto route = samples(grid, shapeRoute(grid, path));
        terrain.roadArtwork.emplace(edge, paintRoad(grid, art, snapshot, regions, route, bridgeVariant));
        terrain.roads.emplace(edge, std::move(route));
    }
    for (auto& site : terrain.sites) std::vector<Point>{}.swap(site.foundations);
}

}
