#include "connected_map_art.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace waffle::connected {
namespace {

constexpr std::array<std::string_view, 6> biomes{"plains", "mountains", "forest", "plains", "islands", "swamp"};
constexpr double pi = std::numbers::pi;
struct Plot { double x, y; std::string_view role; double size; };
constexpr Plot villagePlots[]{
    {0, -5, "hall", 17}, {-9, -6, "pair", 7}, {9, -5, "pair", 7},
    {-16, -3, "house", 5.8}, {16, -2, "workshop", 7}, {-13, 4, "pair", 7},
    {-5, 9, "house", 6}, {3, 10, "pair", 7}, {11, 7, "house", 6},
    {-7, -11, "house", 5.6}, {1, -12, "house", 5.6}, {9, -10, "house", 5.6},
    {-19, 2, "house", 5.2}, {18, 5, "house", 5.2}, {-12, 10, "house", 5.2},
    {-6, 0, "house", 5.8}, {3, 1, "pair", 6.8}, {-3, 6, "house", 5.2}};
// Offsets are relative to the browser's centred palace and governor's hall.
constexpr Plot capitalPlots[]{
    {0, 2, "citadelRear", 32}, {-12, 4, "citadelLeft", 24}, {22, 8, "citadelRight", 24},
    {4, 22, "citadelGate", 32}, {3, 9, "citadelMiddle", 32}, {0, 0, "citadelPalace", 22},
    {-3, -12, "citadelCrown", 20}};
constexpr Plot provincePlots[]{
    {15, 2, "provinceWing", 14}, {0, 0, "provinceHall", 20}, {5, 15, "provinceCourt", 18}, {-1, 24, "provinceGate", 14}};

struct Ground {
    const MapTerrain& terrain;
    const std::vector<int>& regions;

    bool aboveRegion(int x, int y, int index) const
    {
        return x >= 0 && x < terrain.full.width && y >= 0 && y < terrain.full.height / 2 &&
            regions[y * terrain.full.width + x] == index;
    }

    int region(Point p) const
    {
        if (terrain.surfaceAt(p) != MapTerrain::Surface::ground) return -1;
        return regions[static_cast<int>(p[1]) * terrain.full.width + static_cast<int>(p[0])];
    }

    template<class Predicate>
    bool rectangle(double left, double top, double right, double bottom, const Predicate& contains) const
    {
        for (auto y = std::floor(top); y <= bottom; ++y)
            for (auto x = std::floor(left); x <= right; ++x)
                if (!contains(Point{x, y})) return false;
        return true;
    }

    template<class Predicate>
    bool line(Point a, Point b, const Predicate& contains) const
    {
        const auto steps = std::max(1, static_cast<int>(std::ceil(std::hypot(b[0] - a[0], b[1] - a[1]))));
        for (int n = 0; n <= steps; ++n) {
            const auto t = double(n) / steps;
            if (!contains(Point{std::lerp(a[0], b[0], t), std::lerp(a[1], b[1], t)})) return false;
        }
        return true;
    }
};

double distance(Point a, Point b) { return std::hypot(a[0] - b[0], a[1] - b[1]); }

double segmentDistance(Point p, Point a, Point b)
{
    const auto dx = b[0] - a[0], dy = b[1] - a[1];
    const auto length = dx * dx + dy * dy;
    const auto t = length ? std::clamp(((p[0] - a[0]) * dx + (p[1] - a[1]) * dy) / length, 0., 1.) : 0.;
    return distance(p, {a[0] + dx * t, a[1] + dy * t});
}

Point exactWorld(const MapTerrain& terrain, Point raster)
{
    // The terrain samples texel centres; projected landmarks use exact world positions.
    return terrain.world({raster[0] - .5, raster[1] - .5});
}

void addPiece(MapTerrain::SitePlan& site, const MapTerrain& terrain, Point p, double width, double foot,
    MapRect frame, MapRect market)
{
    const auto w = (terrain.max[0] - terrain.min[0]) / terrain.full.width;
    const auto h = (terrain.max[1] - terrain.min[1]) / (terrain.full.height / 2);
    site.buildings.push_back({exactWorld(terrain, {p[0], p[1] + foot}), width * w, width * frame.h / frame.w * h,
        frame, market});
}

// Fit the final gate, outlying roofs and tower now. The same plot is used for
// every age, including the return from a forecast and rebuilding after ruin.
void fitDistrict(MapTerrain::SitePlan& site, const Ground& ground, Point centre, int index)
{
    // Contacts in the local coordinates used by RegionalMap::districts.
    constexpr Point feet[]{{-39, 2}, {-31, -7}, {-14, -10}, {0, -11}, {22, -9},
        {38, -5}, {41, 3}, {26, 8}, {14, 11}, {0, 12}, {-15, 11}, {-27, 9}};
    const auto& terrain = ground.terrain;
    const double side = site.westBank ? -1 : 1;
    double best = std::numeric_limits<double>::max();
    // A small shift inland is preferable to shrinking a whole island town.
    // Do not move its heart far enough to disconnect the planned roads.
    for (double dy : {0., 3., 6., -3., -6.}) for (double dx : {0., 3., -3., 6., -6.}) {
        const Point base{centre[0] + dx, centre[1] + dy};
        if (best == 0) break;
        if (ground.region(base) != index && (dx || dy)) continue;
        constexpr double preferred = .94;
        for (double scale : {preferred, .89, .84, .79, .74, .69, .64, .60}) {
            double score = (preferred - scale) * 70 + .54 * std::abs(dx) + .4 * std::abs(dy);
            if (score >= best) continue;
            for (const auto p : feet)
                if (ground.region({base[0] + side * p[0] * scale, base[1] + p[1] * scale}) != index)
                    score += 3;
            // The silhouette may rise above water, but should not read as
            // another region's spire across the northern border.
            for (double x : {-22., -8.}) {
                const int px = static_cast<int>(base[0] + side * x * scale);
                const int py = static_cast<int>(base[1] - 60 * scale);
                if (!ground.aboveRegion(px, py, index)) score += 5;
            }
            if (score >= best) continue;
            site.districtOrigin = exactWorld(terrain, base);
            site.districtScale = scale;
            // Even a perfect footprint still needs a skyline check below.
            best = score;
        }
    }
    // On narrow headlands tuck the tower into the inner court without
    // shrinking the village that was already on screen.
    const auto origin = terrain.pixel(site.districtOrigin);
    for (double w : {48., 44., 40., 36., 32.}) {
        site.spireWidth = w;
        const int y = static_cast<int>(origin[1] - (8 + 1.30 * w) * site.districtScale);
        bool clear = true;
        for (double x : {-22., -14., -6.}) {
            const int px = static_cast<int>(origin[0] + x * side * site.districtScale);
            if (!ground.aboveRegion(px, y, index)) clear = false;
        }
        if (clear) break;
    }
}

void village(MapTerrain::SitePlan& site, const MapTerrain& terrain, const MapArtwork& art, const Ground& ground,
    const Snapshot& snapshot, int index, const std::vector<Point>& centres, std::uint32_t seed)
{
    const auto centre = centres[index];
    const auto biome = snapshot.regions[index].biome;
    const auto dry = [&](Point p) { return ground.region(p) == index; };
    for (const double scale : {1., .75, .5, .3, .15}) {
        const auto rx = 23 * scale, ry = 16 * scale;
        bool fits = dry(centre);
        for (auto y = -ry; fits && y <= ry; y += 2) for (auto x = -rx; x <= rx; x += 2) {
            if ((x / rx) * (x / rx) + (y / ry) * (y / ry) >= 1 || dry({centre[0] + x, centre[1] + y})) continue;
            fits = false;
            break;
        }
        if (fits) { site.unit = scale; break; }
    }
    const auto unit = site.unit;
    Point near{};
    auto closest = std::numeric_limits<double>::infinity();
    for (std::size_t i = 0; i < centres.size(); ++i) {
        if (i == static_cast<std::size_t>(index) || snapshot.regions[i].biome == 4) continue;
        const auto d = distance(centres[i], centre);
        if (d < closest) { closest = d; near = centres[i]; }
    }
    const auto angle = std::isfinite(closest) ? std::atan2((near[1] - centre[1]) / 16, (near[0] - centre[0]) / 23) : 1.2;
    const auto dx = std::cos(angle), dy = std::sin(angle);
    const Point gate{std::round(centre[0] + dx * 23 * unit * .88), std::round(centre[1] + dy * 16 * unit * .88)};
    Point apron{gate[0] + dx * 12 * unit, gate[1] + dy * 12 * unit};
    while (!dry(apron) && distance(apron, gate) > unit)
        apron = {(apron[0] + gate[0]) * .5, (apron[1] + gate[1]) * .5};
    site.entrance = exactWorld(terrain, gate);
    site.apron = exactWorld(terrain, apron);
    site.angle = angle;
    site.radiusX = 23 * unit * (terrain.max[0] - terrain.min[0]) / terrain.full.width;
    site.radiusY = 16 * unit * (terrain.max[1] - terrain.min[1]) / (terrain.full.height / 2);

    const auto random = [&](unsigned n) { return decorationRandom(seed, (index + 1u) * 3571u + n * 83u); };
    const auto variant = biome == 2 ? static_cast<int>(random(201) * 3) : -1;
    const auto at = [&](double u, double v) -> Point {
        const Point p = variant == 0 ? Point{u + v * v * .018 - 2, v * .85} :
            variant == 1 ? Point{u * 1.06 + (u < 0 ? -2 : 2), v * .82 + (u > 0 ? 2 : -2)} :
            variant == 2 ? Point{u * .78 + v * .4, v * 1.08} : Point{u, v};
        return {centre[0] + p[0] * unit, centre[1] + p[1] * unit};
    };
    const auto court = at(9, 3);
    site.court = exactWorld(terrain, court);
    const auto lane = [&](std::initializer_list<Point> path) {
        for (auto a = path.begin(); a + 1 != path.end(); ++a)
            if (!ground.line(*a, *(a + 1), dry)) return;
        auto a = path.begin();
        for (auto b = a + 1; b != path.end(); a = b++)
            site.lanes.push_back({exactWorld(terrain, *a), exactWorld(terrain, *b)});
    };
    lane({gate, {(gate[0] + court[0]) * .5 + unit, (gate[1] + court[1]) * .5}, court});
    lane({at(-17, 9), at(-8, 10), at(1, 11), court});
    for (unsigned n = 0; n < 21; ++n) {
        const auto a = angle + .24 + n / 20. * (2 * pi - .48);
        const auto irregular = 1 + (random(n + 90) - .5) * .09;
        site.enclosure.push_back(exactWorld(terrain, {centre[0] + std::cos(a) * 23 * unit * .84 * irregular,
            centre[1] + std::sin(a) * 16 * unit * .86 * irregular}));
    }

    const auto prefix = std::string(biomes[biome]) + "/";
    // Plan the artwork for uninhabited and occupied sites as well. Their
    // first visible frame can precede settlement by many years.
    site.hall = art.towns.frame(prefix + "stead");
    site.pair = art.towns.frame(prefix + "cottages");
    site.works = art.towns.frame(prefix + "works");
    site.rampart = art.towns.frame(prefix + "rampart");
    site.spire = art.towns.frame(prefix + "spire");
    site.yard = art.towns.frame(prefix + "yard");
    site.street = art.towns.frame(prefix + "street");
    site.westBank = gate[0] < centre[0];
    fitDistrict(site, ground, centre, index);
    const auto add = [&](Point p, double w, double h, std::string_view role) {
        for (double dx : {-.5, 0., .5}) for (double dy : {-.5, 0., .5})
            if (!dry({p[0] + dx * w, p[1] + dy * h})) return;
        const auto frame = art.towns.frame(prefix + std::string(role));
        addPiece(site, terrain, p, w, h * .25, frame, role == "hall" ? art.towns.frame(prefix + "market") : frame);
    };
    for (unsigned n = 0; const auto& plot : villagePlots) {
        const auto stretch = biome == 1 ? .78 : biome == 2 ? .9 : 1.;
        const auto p = n == 0 ? centre : at(plot.x + (random(n) - .5) * 1.6, plot.y * stretch + random(n + 40) - .5);
        ++n;
        const auto w = plot.size * unit, h = w * .6;
        if (plot.role != "hall" && std::abs(p[0] - centre[0]) < (w + 17 * unit) * .5 &&
            std::abs(p[1] - centre[1]) < (h + 10.2 * unit) * .5) continue;
        if (distance(p, gate) < 5 * unit && plot.role != "hall") continue;
        add(p, w, h, plot.role);
    }
    add(gate, 7 * unit, 3 * unit, "gate");
    std::ranges::stable_sort(site.buildings, {}, [](const auto& piece) { return piece.at[1]; });
}

struct CityPlot {
    Point p;
    double w, h;
    unsigned group{};
};

void city(MapTerrain::SitePlan& site, const MapTerrain& terrain, const MapArtwork& art, const Ground& ground,
    const MapGeography& geography, const Snapshot& snapshot, int index, const std::vector<Point>& centres,
    std::vector<CityPlot>& occupied)
{
    const auto& region = snapshot.regions[index];
    const bool capital = region.crown == CrownRank::capital;
    const auto centre = centres[index];
    const auto own = [&](Point p) { return ground.region(p) == index; };
    const auto envelope = [&](Point p) {
        if (own(p)) return true;
        if (!capital) return false;
        for (double dx : {-4., 0., 4.}) for (double dy : {-4., 0., 4.})
            if (own({p[0] + dx, p[1] + dy})) return true;
        return false;
    };
    const auto random = [&](unsigned n) { return decorationRandom(geography.seed, (index + 1u) * 13007u + n * 673u); };
    const auto dry = [&](Point p) { return ground.region(p) >= 0; };
    std::vector<std::array<Point, 2>> exposed;
    for (const auto& edge : geography.shapes[index].ink) {
        if (edge.neighbor >= 0 && snapshot.regions[edge.neighbor].crown != CrownRank::none) continue;
        for (std::size_t n = 1; n < edge.points.size(); ++n)
            exposed.push_back({terrain.pixel(edge.points[n - 1]), terrain.pixel(edge.points[n])});
    }

    MapTerrain::SitePlan plan = site;
    plan.buildings.clear();
    plan.lanes.clear();
    plan.enclosure.clear();
    const auto first = occupied.size();
    Point monumentLo{1e9, 1e9}, monumentHi{-1e9, -1e9};
    const auto add = [&](Point p, std::string_view role, double w, unsigned group, bool monument) {
        const auto owner = ground.region(p);
        if (owner != index && (!capital || owner < 0 || snapshot.regions[owner].crown == CrownRank::none || !envelope(p))) return false;
        const auto h = w * .55;
        if (!ground.rectangle(p[0] - w / 2, p[1] - h / 2, p[0] + w / 2, p[1] + h / 2,
                [&](Point q) { return monument ? own(q) : envelope(q); })) return false;
        const auto biome = std::string(biomes[region.biome]);
        const auto key = role == "citadelRear" || role == "citadelPalace" || role == "provinceHall"
            ? std::string(role) + "-" + biome : std::string(role);
        const auto frame = art.towns.frame(key);
        const auto left = p[0] - w / 2, bottom = p[1] + h * .25;
        const auto top = bottom - w * frame.h / frame.w;
        if (!ground.rectangle(left, top, left + w, bottom, [&](Point q) { return capital ? dry(q) : own(q); })) return false;
        if (std::ranges::any_of(occupied, [&](const auto& b) {
                return (!group || b.group != group) && std::abs(b.p[0] - p[0]) < (b.w + w) * .45 &&
                    std::abs(b.p[1] - p[1]) < (b.h + h) * .48;
            })) return false;
        if (!monument) {
            const auto margin = w * .5 + (capital ? 10 : 18) + random(static_cast<unsigned>(
                std::lround(p[0] * 31 + p[1] * 17))) * 6;
            if (std::ranges::any_of(exposed, [&](const auto& edge) { return segmentDistance(p, edge[0], edge[1]) < margin; })) return false;
            if (p[0] + w / 2 > monumentLo[0] - 2 && p[0] - w / 2 < monumentHi[0] + 2 &&
                p[1] + h / 2 > monumentLo[1] - 2 && p[1] - h / 2 < monumentHi[1] + 2) return false;
            if (std::abs(p[0] - centre[0]) < 22 && p[1] > centre[1] + 16 && p[1] < centre[1] + 23) return false;
            for (std::size_t n = 0; n < centres.size(); ++n)
                if (n != static_cast<std::size_t>(index) &&
                    std::hypot(p[0] - centres[n][0], (p[1] - centres[n][1]) * 1.4) < 30) return false;
            const auto gate = terrain.pixel(plan.entrance);
            const auto approach = terrain.pixel(plan.apron);
            if (segmentDistance(p, gate, approach) < w * .5 + 3) return false;
        }
        addPiece(plan, terrain, p, w, h * .25, frame, frame);
        occupied.push_back({p, w, h, group});
        if (monument) {
            monumentLo = {std::min(monumentLo[0], left), std::min(monumentLo[1], top)};
            monumentHi = {std::max(monumentHi[0], left + w), std::max(monumentHi[1], bottom)};
            if (const auto contacts = art.crownContacts.find(key); contacts != art.crownContacts.end())
                for (const auto q : contacts->second)
                    plan.foundations.push_back({left + (q[0] + .5) * w / frame.w, top + (q[1] + .5) * w / frame.w});
        }
        return true;
    };
    const auto assemble = [&](const auto& plots, int layout, double scale) {
        plan.buildings.clear();
        plan.foundations.clear();
        occupied.resize(first);
        monumentLo = {1e9, 1e9};
        monumentHi = {-1e9, -1e9};
        for (const auto& plot : plots) {
            const auto wing = plot.role == "citadelLeft" || plot.role == "citadelRight" || plot.role == "provinceWing";
            if (layout == 2 && wing) continue;
            auto x = plot.x, y = plot.y;
            if (wing && layout == 1) { x = x < 0 ? -6 : 18; y = 4; }
            if (!add({centre[0] + x * scale, centre[1] + y * scale}, plot.role, plot.size * scale,
                    (index + 1u) * 1000u, true)) return false;
        }
        return true;
    };
    const auto fitted = capital
        ? assemble(capitalPlots, 0, 1) || assemble(capitalPlots, 1, 1) || assemble(capitalPlots, 2, 1)
        : assemble(provincePlots, 0, 1) || assemble(provincePlots, 2, 1);
    if (!fitted) {
        // A cramped site keeps recognizable Crown architecture at a smaller
        // architectural footprint instead of falling back to a generic market.
        const auto compact = [&](double scale) {
            return capital ? assemble(capitalPlots, 2, scale) : assemble(provincePlots, 2, scale);
        };
        if (!compact(.75) && !compact(.5) && !compact(.3)) { occupied.resize(first); return; }
    }
    plan.keepMin = exactWorld(terrain, monumentLo);
    plan.keepMax = exactWorld(terrain, monumentHi);
    const auto landmarkCount = plan.buildings.size();
    const auto gate = terrain.pixel(plan.entrance);
    const auto nearFoundation = [&](Point p) {
        return std::ranges::any_of(plan.foundations, [&](Point q) { return distance(p, q) < 5; });
    };
    if (nearFoundation(gate)) {
        const auto length = std::max(1., distance(gate, centre));
        const auto dx = (gate[0] - centre[0]) / length, dy = (gate[1] - centre[1]) / length;
        for (auto reach = length; reach <= length + 40; reach += 2) {
            const Point p{centre[0] + dx * reach, centre[1] + dy * reach};
            if (!own(p) || nearFoundation(p)) continue;
            plan.entrance = exactWorld(terrain, p);
            const Point apron{p[0] + dx * 12, p[1] + dy * 12};
            plan.apron = own(apron) ? exactWorld(terrain, apron) : plan.entrance;
            break;
        }
    }

    Point lo = centre, hi = centre;
    for (auto p : geography.shapes[index].outline) {
        p = terrain.pixel(p);
        for (int axis = 0; axis < 2; ++axis) {
            lo[axis] = std::min(lo[axis], p[axis]);
            hi[axis] = std::max(hi[axis], p[axis]);
        }
    }
    // Read the Crown as a keep surrounded by a few distinct residential
    // quarters. Leave bare ground between them instead of paving the region.
    const bool regional = region.stage.has_value();
    const double module = regional ? 1.34 : 1.;
    std::vector<Point> wards;
    unsigned ward = 0;
    for (auto y = lo[1] + 15; y < hi[1]; y += 25 * module) for (auto x = lo[0] + 12; x < hi[0]; x += 30 * module) {
        const Point p{x + (random(7000 + ward) - .5) * 7, y + (random(8000 + ward) - .5) * 5};
        const auto group = (index + 1u) * 1000u + ++ward;
        if (regional && std::hypot(p[0] - centre[0], (p[1] - centre[1]) * 1.3) > (capital ? 72 : 57)) continue;
        if (!add(p, "court", 15 * module, group, false)) continue;
        wards.push_back(p);
        add({p[0] - 11 * module, p[1] - 4 * module}, "galleryNW", 12 * module, group, false);
        add({p[0] + 12 * module, p[1] - 4 * module}, random(9000 + ward) > .65 ? "ruinedGalleryNE" : "galleryNE", 14 * module, group, false);
    }
    const auto radius = std::max(hi[0] - lo[0], hi[1] - lo[1]);
    const double pad = capital ? 4 : 0;
    unsigned salt = 0;
    for (auto y = lo[1] - pad; y <= hi[1] + pad; y += 6 * module) for (auto x = lo[0] - pad; x <= hi[0] + pad; x += 7 * module) {
        const Point p{x + (random(salt++) - .5) * 3 + std::sin((y - centre[1]) / 19) * 2,
            y + (random(salt++) - .5) * 2};
        if (regional) {
            const auto near = [&](Point q) { return std::hypot(p[0] - q[0], (p[1] - q[1]) * 1.45); };
            if (near(centre) > (capital ? 59 : 46) && !std::ranges::any_of(wards, [&](Point q) { return near(q) < 25; }))
                continue;
        }
        const auto edge = !own({p[0] - 9, p[1]}) || !own({p[0] + 9, p[1]}) ||
            !own({p[0], p[1] - 8}) || !own({p[0], p[1] + 8});
        const auto ruined = edge ? random(salt++) > .45 :
            std::hypot(p[0] - centre[0], (p[1] - centre[1]) * 1.1) / radius > .5 && random(salt++) > .6;
        constexpr std::array ruins{Plot{0, 0, "ruinedHouses", 12}, Plot{0, 0, "ruinedGalleryNE", 14},
            Plot{0, 0, "ribRuin", 12}, Plot{0, 0, "brokenWall", 12}};
        constexpr std::array houses{Plot{0, 0, "house", 6}, Plot{0, 0, "house", 6}, Plot{0, 0, "pair", 11},
            Plot{0, 0, "terrace", 15}, Plot{0, 0, "workshop", 10}};
        const auto variant = random(salt++);
        auto plot = ruined ? ruins[static_cast<std::size_t>(variant * ruins.size())] :
            houses[static_cast<std::size_t>(variant * houses.size())];
        if (edge && random(salt++) > .65)
            plot = random(salt++) > .5 ? Plot{0, 0, "rampartNE", 14} : Plot{0, 0, "rampartNW", 11};
        add(p, plot.role, plot.size * module, 0, false);
    }

    // Lanes follow dry ground between neighbouring plots. Draw each pair once.
    for (std::size_t a = first; a < occupied.size(); ++a) {
        auto best = 16. * module;
        auto nearest = a;
        for (std::size_t b = first; b < occupied.size(); ++b) {
            if (a == b) continue;
            const auto d = distance(occupied[a].p, occupied[b].p);
            if (d < best) { best = d; nearest = b; }
        }
        if (a == nearest) continue;
        const auto foot = [&](std::size_t i) -> Point { return {occupied[i].p[0], occupied[i].p[1] + occupied[i].h * .4}; };
        const auto p = foot(a), q = foot(nearest);
        if (ground.line(p, q, dry)) {
            const auto lane = std::array{exactWorld(terrain, p), exactWorld(terrain, q)};
            if (std::ranges::find(plan.lanes, std::array{lane[1], lane[0]}) == plan.lanes.end())
                plan.lanes.push_back(lane);
        }
    }
    // Preserve the order between the connected tiers while depth-sorting infill.
    std::ranges::stable_sort(plan.buildings.begin() + landmarkCount, plan.buildings.end(), {},
        [](const auto& piece) { return piece.at[1]; });
    const auto landmarkDepth = exactWorld(terrain, {centre[0], centre[1] + (capital ? 22 : 24)})[1];
    const auto back = std::upper_bound(plan.buildings.begin() + landmarkCount, plan.buildings.end(), landmarkDepth,
        [](double depth, const auto& piece) { return depth < piece.at[1]; });
    std::rotate(plan.buildings.begin(), plan.buildings.begin() + landmarkCount, back);
    site = std::move(plan);
}

}

void planMapSites(MapTerrain& terrain, const MapArtwork& art, const MapGeography& geography,
    const Snapshot& snapshot, const std::vector<int>& regions)
{
    const Ground ground{terrain, regions};
    terrain.sites.resize(geography.shapes.size());
    std::vector<Point> centres;
    for (const auto& shape : geography.shapes) centres.push_back(terrain.pixel(shape.label));
    std::vector<CityPlot> occupied;
    const auto px = terrain.full.width / (terrain.max[0] - terrain.min[0]);
    for (int i = 0; i < static_cast<int>(terrain.sites.size()); ++i) {
        auto& site = terrain.sites[i];
        village(site, terrain, art, ground, snapshot, i, centres, geography.seed);
        if (snapshot.regions[i].crown != CrownRank::none) continue;
        for (const auto& b : site.buildings) {
            const auto w = b.width * px, h = w * .6;
            auto p = terrain.pixel(b.at);
            p[1] -= h * .25;
            occupied.push_back({p, w, h});
        }
    }
    for (int i = 0; i < static_cast<int>(terrain.sites.size()); ++i)
        if (snapshot.regions[i].crown != CrownRank::none)
            city(terrain.sites[i], terrain, art, ground, geography, snapshot, i, centres, occupied);
}

}
