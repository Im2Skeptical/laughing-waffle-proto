#include "connected_map.hpp"

#include <algorithm>
#include <cmath>
#include <chrono>
#include <iterator>
#include <numbers>

namespace waffle::connected {
namespace {

constexpr SDL_FColor seam{.13f, .12f, .085f, 1};
constexpr SDL_FColor gold{1, .82f, .48f, 1};
constexpr SDL_FColor ivory{1, .94f, .77f, 1};
constexpr std::array<std::array<float, 3>, 4> factions{{
    {.69f, .78f, .46f}, {.81f, .56f, .34f}, {.60f, .63f, .55f}, {.87f, .40f, .35f}}};
constexpr std::array<SDL_FColor, 4> borderInk{{
    {228.f / 255, 194.f / 255, 113.f / 255, 1}, {193.f / 255, 122.f / 255, 87.f / 255, 1},
    {143.f / 255, 147.f / 255, 110.f / 255, .9f}, {193.f / 255, 81.f / 255, 101.f / 255, 1}}};
constexpr std::array<SDL_FColor, 4> borderLight{{
    {1, .93f, .72f, 1}, {.96f, .84f, .71f, 1}, {}, {1, .69f, .60f, 1}}};
constexpr SDL_FColor borderShadow{.047f, .09f, .106f, .98f};
constexpr float transitionMs = 265.f;

SDL_FColor withAlpha(SDL_FColor colour, float alpha)
{
    colour.a = alpha;
    return colour;
}

SDL_FPoint between(SDL_FPoint a, SDL_FPoint b, float t)
{
    return {std::lerp(a.x, b.x, t), std::lerp(a.y, b.y, t)};
}

bool sameArea(SDL_FRect a, SDL_FRect b)
{
    return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
}

SDL_FPoint offset(SDL_FPoint at, SDL_FPoint unit, SDL_FPoint local)
{
    return {at.x + unit.x * local.x - unit.y * local.y, at.y + unit.y * local.x + unit.x * local.y};
}

SDL_FPoint direction(SDL_FPoint from, SDL_FPoint to, float scale)
{
    const auto dx = to.x - from.x, dy = to.y - from.y;
    const auto length = std::hypot(dx, dy);
    return length > 0 ? SDL_FPoint{dx * scale / length, dy * scale / length} : SDL_FPoint{scale, 0};
}

}

void RegionalMap::setOutputSize(int width, int height)
{
    // Android can report the portrait surface before the landscape safe area.
    denseOutput_ = std::max(width, height) >= 1500;
}

void RegionalMap::prepare(SDL_Renderer* renderer, std::shared_ptr<const MapGeography> geography, const Snapshot& opening)
{
    const bool sameWorld = geography == geography_;
    if (!geography || (sameWorld && (requestedDetail_ || !denseOutput_))) return;
    if (pendingTerrain_.valid()) {
        if (pendingTerrain_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
        // Reuse the decoded art if this world was replaced mid-bake.
        art_ = pendingTerrain_.get().first;
    }
    // Keep the current map visible during a resize. Only swap the texture
    // and its weather field together once the denser bake is ready.
    if (!sameWorld) {
        geography_ = std::move(geography);
        baked_.reset();
        invalidateTerrain();
    }
    requestedDetail_ = denseOutput_;
    const auto limit = SDL_GetNumberProperty(SDL_GetRendererProperties(renderer), SDL_PROP_RENDERER_MAX_TEXTURE_SIZE_NUMBER, 0);
    const auto detailLimit = requestedDetail_ ? static_cast<int>(std::min<Sint64>(limit, 4096)) : 0;
    pendingTerrain_ = std::async(std::launch::async, [art = art_, geography = geography_, opening, detailLimit] {
        auto artwork = art ? art : prepareMapArtwork();
        auto terrain = bakeMapTerrain(*artwork, *geography, opening, detailLimit);
        return std::pair(std::move(artwork), std::move(terrain));
    });
}

void RegionalMap::prepareTextures(SDL_Renderer* renderer, SDL_FRect area)
{
    if (pendingTerrain_.valid() &&
        pendingTerrain_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        auto [art, terrain] = pendingTerrain_.get();
        if (baked_) invalidateTerrain();
        art_ = std::move(art);
        baked_ = std::make_shared<const MapTerrain>(std::move(terrain));
        dirty_ = true;
    }
    if (!baked_) return;
    // Match the more demanding screen axis. Settling a gesture must never
    // substitute a prefiltered render target for the texture used in motion.
    const auto x = area.w * camera_.zoom * .94 * (baked_->max[0] - baked_->min[0]) / baked_->full.width;
    const auto y = area.h * camera_.zoom * .84 * (baked_->max[1] - baked_->min[1]) / (baked_->full.height / 2);
    const auto footprint = std::max(x, y);
    const auto level = footprint > 1. && !baked_->detail.rgba.empty() ? -1 :
        static_cast<int>(std::clamp(-std::log2(footprint), 0., 4.));
    if (terrainReady() && terrainLod_ == level) return;
    const auto start = SDL_GetTicksNS();
    const auto upload = [&](const MapPixels& image) {
        auto* texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC,
            image.width, image.height);
        if (!texture) throw std::runtime_error(SDL_GetError());
        if (!SDL_UpdateTexture(texture, nullptr, image.rgba.data(), image.width * 4)) {
            SDL_DestroyTexture(texture);
            throw std::runtime_error(SDL_GetError());
        }
        SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_LINEAR);
        SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
        return texture;
    };
    terrain_.reset();
    terrain_.reset(upload(baked_->level(level)));
    if (!towns_) towns_.reset(upload(art_->towns.pixels));
    terrainLod_ = level;
    textureBytes_ = baked_->level(level).rgba.size() + art_->towns.pixels.rgba.size();
    uploadMs_ = static_cast<double>(SDL_GetTicksNS() - start) / 1e6;
    dirty_ = true;
}

void RegionalMap::reset()
{
    camera_ = target_ = {};
    regionalPanAllowance_ = 0.f;
    borders_.clear();
    ink_.clear();
    roads_.clear();
    changedAt_.reset();
    revision_.reset();
    wasLive_ = false;
    dirty_ = true;
    revealedAt_ = 0;
    invalidateTerrain();
}

void RegionalMap::invalidateTerrain()
{
    terrain_.reset();
    towns_.reset();
    atmosphere_.release();
    textureBytes_ = 0;
}

void RegionalMap::overview()
{
    target_ = {};
    regionalPanAllowance_ = 0.f;
}

void RegionalMap::reveal(Uint64 now) { revealedAt_ = now; }

bool RegionalMap::animate(Uint64 now, bool reduced)
{
    const auto old = camera_;
    const auto elapsed = std::min(now - lastFrame_, Uint64{40});
    const auto ease = reduced ? 1.f : 1.f - std::exp(-static_cast<float>(elapsed) / 42.f);
    const auto toward = [ease](float at, float to) {
        return std::abs(at - to) < .001f ? to : std::lerp(at, to, ease);
    };
    camera_ = {toward(old.zoom, target_.zoom), toward(old.x, target_.x), toward(old.y, target_.y)};
    lastFrame_ = now;
    return old.zoom != camera_.zoom || old.x != camera_.x || old.y != camera_.y;
}

void RegionalMap::limitCamera()
{
    const auto stretch = (target_.zoom - 1) / 2;
    target_.x = std::clamp(target_.x, -.15f - stretch - regionalPanAllowance_, .15f + stretch);
    target_.y = std::clamp(target_.y, -.12f - stretch, .12f + stretch);
}

void RegionalMap::zoom(float steps, SDL_FPoint anchor, SDL_FRect area)
{
    const auto old = target_.zoom;
    target_.zoom = std::clamp(old * std::pow(1.19f, steps), 1.f, 3.5f);
    if (target_.zoom == 1) {
        target_ = {};
        return;
    }
    const auto ratio = target_.zoom / old;
    target_.x = target_.x * ratio + ((anchor.x - area.x) / area.w - .5f) * (1 - ratio);
    target_.y = target_.y * ratio + ((anchor.y - area.y) / area.h - .46f) * (1 - ratio);
    limitCamera();
}

void RegionalMap::beginPan() { target_ = camera_; }

void RegionalMap::pan(SDL_FPoint delta, SDL_FRect area)
{
    target_.x += delta.x / area.w;
    target_.y += delta.y / area.h;
    limitCamera();
    camera_ = target_;
}

void RegionalMap::pinch(float factor, SDL_FPoint from, SDL_FPoint to, SDL_FRect area)
{
    const auto old = target_.zoom;
    target_.zoom = std::clamp(old * factor, 1.f, 3.5f);
    const auto ratio = target_.zoom / old;
    target_.x = target_.x * ratio + (to.x - from.x) / area.w +
        ((from.x - area.x) / area.w - .5f) * (1 - ratio);
    target_.y = target_.y * ratio + (to.y - from.y) / area.h +
        ((from.y - area.y) / area.h - .46f) * (1 - ratio);
    limitCamera();
    camera_ = target_;
}

void RegionalMap::focus(Point point, float minimumZoom, float leftOffset)
{
    target_.zoom = std::max(minimumZoom, target_.zoom);
    regionalPanAllowance_ = leftOffset > 0.f ? .4f : 0.f;
    if (leftOffset > 0.f) {
        // A reader can cover a selection at the eastern edge. Give the camera
        // extra leftward travel while the reader is open.
        const auto x = static_cast<float>(point[0] - .5) * .94f;
        const auto needed = (.35f + leftOffset - regionalPanAllowance_) / std::max(.04f, .5f - x);
        target_.zoom = std::clamp(std::max(target_.zoom, needed), minimumZoom, 3.5f);
        target_.x = -leftOffset - x * target_.zoom;
        target_.y = -static_cast<float>(point[1] - .5) * .84f * target_.zoom;
        limitCamera();
        return;
    }
    const auto reach = std::min(1.f, .15f + (target_.zoom - 1.f));
    target_.x = -static_cast<float>(point[0] - .5) * target_.zoom * .94f * reach;
    target_.y = -static_cast<float>(point[1] - .5) * target_.zoom * .84f * reach;
    limitCamera();
}

SDL_FPoint RegionalMap::project(Point point, SDL_FRect area) const
{
    return {area.x + area.w * (.5f + static_cast<float>(point[0] - .5) * camera_.zoom * .94f + camera_.x),
        area.y + area.h * (.46f + static_cast<float>(point[1] - .5) * camera_.zoom * .84f + camera_.y)};
}

std::optional<RegionalMap::Hit> RegionalMap::hit(SDL_FPoint point, SDL_FRect area, const Snapshot& snapshot,
    const std::vector<RegionShape>& shapes) const
{
    const auto targetRadius = std::clamp(area.h * .064f, 12.f, 20.f);
    float closest = targetRadius * targetRadius;
    std::optional<Hit> settlement;
    if (!SDL_PointInRectFloat(&point, &area)) return {};
    for (std::size_t i = 0; i < shapes.size(); ++i) {
        if (!snapshot.regions[i].hasSite && !snapshot.regions[i].occupied) continue;
        const auto anchor = project(shapes[i].label, area);
        const auto dx = point.x - anchor.x, dy = point.y - anchor.y;
        const auto distance = dx * dx + dy * dy;
        if (distance <= closest) {
            closest = distance;
            settlement = Hit{i, true};
        }
    }
    if (settlement) return settlement;

    const Point local{
        .5 + ((point.x - area.x) / area.w - .5f - camera_.x) / (camera_.zoom * .94f),
        .5 + ((point.y - area.y) / area.h - .46f - camera_.y) / (camera_.zoom * .84f)};
    for (std::size_t i = 0; i < shapes.size(); ++i) {
        const auto& polygon = shapes[i].outline;
        if (polygon.size() < 3) continue;
        bool inside = false;
        auto a = polygon.back();
        for (const auto& b : polygon) {
            if ((a[1] > local[1]) != (b[1] > local[1]) &&
                local[0] < (b[0] - a[0]) * (local[1] - a[1]) / (b[1] - a[1]) + a[0])
                inside = !inside;
            a = b;
        }
        if (inside) {
            // On a dense phone a zoomed gate can be hundreds of pixels
            // across. The visible building is a settlement touch target too.
            const auto site = landmark(area, i, snapshot.regions[i]);
            return Hit{i, site.w > 0 && SDL_PointInRectFloat(&point, &site)};
        }
    }
    return {};
}

RegionalMap::Territory RegionalMap::blend(const Territory& from, const Territory& to, float t)
{
    auto result = Territory{{std::lerp(from.colour[0], to.colour[0], t), std::lerp(from.colour[1], to.colour[1], t),
                std::lerp(from.colour[2], to.colour[2], t)},
        std::lerp(from.control, to.control, t), std::lerp(from.scale, to.scale, t),
        std::lerp(from.presence, to.presence, t), std::lerp(from.creep, to.creep, t), std::lerp(from.market, to.market, t)};
    // The viewed second owns milestones, even mid-transition or when scrubbing back.
    result.stage = to.stage;
    result.development = std::lerp(from.development, to.development, t);
    result.ruin = std::lerp(from.ruin, to.ruin, t);
    result.unrest = std::lerp(from.unrest, to.unrest, t);
    for (std::size_t i = 0; i < result.ownership.size(); ++i)
        result.ownership[i] = std::lerp(from.ownership[i], to.ownership[i], t);
    return result;
}

float RegionalMap::progress(Uint64 now) const
{
    if (!changedAt_) return 1.f;
    const auto remaining = 1.f - std::clamp(static_cast<float>(now - *changedAt_) / transitionMs, 0.f, 1.f);
    return 1.f - remaining * remaining * remaining;
}

void RegionalMap::updateInk(const Snapshot& snapshot, Display display)
{
    // Preview requests cancel motion immediately, including the frames while a
    // new restore is being prepared. Returning to Live also snaps to its state.
    if (changedAt_ && (display.reduced || !display.live || progress(display.now) >= 1.f)) {
        changedAt_.reset();
        dirty_ = true;
    }
    const bool adjacentLiveViews = wasLive_ && display.live;
    wasLive_ = display.live;
    if (revision_ == display.revision) return;
    revision_ = display.revision;
    dirty_ |= capital_ != snapshot.capital;
    capital_ = snapshot.capital;

    incoming_.clear();
    for (const auto& region : snapshot.regions) {
        const bool creep = region.occupied;
        const auto footprint = 4.3f + .24f * static_cast<float>(std::sqrt(std::clamp(region.population, 0., 300.)));
        const auto holder = static_cast<std::size_t>(region.holder);
        auto& ink = incoming_.emplace_back(Territory{factions[holder],
            region.holder == Holder::neutral ? 0.f : creep ? .19f : .135f, footprint,
            region.hasSite || creep ? 1.f : 0.f, creep ? 1.f : 0.f, region.holder == Holder::neutral ? 1.f : 0.f});
        ink.ownership[holder] = 1;
        if (region.stage && region.hasSite && (region.ruin || region.crown == CrownRank::none)) {
            ink.stage = static_cast<int>(region.stage->rank);
            ink.development = static_cast<float>(ink.stage);
            ink.ruin = region.ruin ? 1.f : 0.f;
            ink.unrest = region.ruin || region.unrestFraction <= 0 ? 0.f :
                .65f + .35f * static_cast<float>(region.unrestFraction);
        }
    }
    incomingRoads_.clear();
    for (auto [a, b] : snapshot.roads) incomingRoads_.emplace_back(std::min(a, b), std::max(a, b));
    std::ranges::sort(incomingRoads_);
    incomingRoads_.erase(std::unique(incomingRoads_.begin(), incomingRoads_.end()), incomingRoads_.end());

    const bool advanced = snapshot.second > second_;
    second_ = snapshot.second;
    if (incoming_ == ink_ && incomingRoads_ == roads_) return;
    if (advanced && adjacentLiveViews && !display.reduced && ink_.size() == incoming_.size()) {
        const auto at = progress(display.now);
        if (changedAt_) {
            for (std::size_t i = 0; i < ink_.size(); ++i) from_[i] = blend(from_[i], ink_[i], at);
        } else from_ = ink_;

        std::vector<RoadInk> next;
        next.reserve(roads_.size() + incomingRoads_.size() + roadInk_.size());
        if (changedAt_) {
            for (const auto& road : roadInk_)
                next.push_back({road.edge, std::lerp(road.from, road.to, at), 0.f});
        } else {
            for (const auto& road : roads_) next.push_back({road, 1.f, 0.f});
        }
        for (const auto& road : incomingRoads_) {
            const auto it = std::ranges::lower_bound(next, road, {}, &RoadInk::edge);
            if (it != next.end() && it->edge == road) it->to = 1.f;
            else next.insert(it, {road, 0.f, 1.f});
        }
        std::erase_if(next, [](const auto& road) { return road.from == 0.f && road.to == 0.f; });
        roadInk_ = std::move(next);
        changedAt_ = display.now;
    } else changedAt_.reset();
    ink_.swap(incoming_);
    roads_.swap(incomingRoads_);
    dirty_ = true;
}

void RegionalMap::triangle(SDL_FPoint a, SDL_FPoint b, SDL_FPoint c, SDL_FColor ink)
{
    triangle(a, b, c, ink, ink, ink);
}

void RegionalMap::triangle(SDL_FPoint a, SDL_FPoint b, SDL_FPoint c, SDL_FColor ca, SDL_FColor cb, SDL_FColor cc)
{
    mesh_.push_back({a, ca, {}});
    mesh_.push_back({b, cb, {}});
    mesh_.push_back({c, cc, {}});
}

void RegionalMap::stroke(SDL_FPoint a, SDL_FPoint b, float width, SDL_FColor ink)
{
    const float dx = b.x - a.x, dy = b.y - a.y;
    const auto square = dx * dx + dy * dy;
    if (square < .0001f) return;
    const auto radius = width * .5f / std::sqrt(square);
    const auto nx = dy * radius, ny = -dx * radius;
    const SDL_FPoint al{a.x + nx, a.y + ny}, ar{a.x - nx, a.y - ny};
    const SDL_FPoint bl{b.x + nx, b.y + ny}, br{b.x - nx, b.y - ny};
    triangle(al, ar, bl, ink);
    triangle(ar, br, bl, ink);
}

void RegionalMap::settlement(SDL_FPoint p, float size, const Territory& territory, bool capital,
    bool selected, bool hovered, bool pressed)
{
    const auto alpha = territory.presence;
    const auto halo = selected || hovered || pressed;
    const float scale = .7f + .3f * alpha;
    size *= scale;
    if (halo) {
        const float r = size + (pressed ? 5.f : 4.f);
        const SDL_FPoint ring[]{{p.x, p.y - r}, {p.x + r, p.y}, {p.x, p.y + r}, {p.x - r, p.y}};
        for (int i = 0; i < 4; ++i) {
            stroke(ring[i], ring[(i + 1) % 4], 3.8f, withAlpha(seam, alpha));
            stroke(ring[i], ring[(i + 1) % 4], selected || pressed ? 1.9f : 1.15f,
                withAlpha(pressed || hovered ? ivory : gold, alpha));
        }
    }
    const auto at = [&](float x, float y) { return SDL_FPoint{p.x + x * size, p.y + y * size}; };
    if (capital) {
        const auto bannerInk = withAlpha(gold, alpha * (1.f - territory.creep));
        stroke(at(-.1f, -.7f), at(-.1f, -1.51f), 1.5f, bannerInk);
        triangle(at(-.1f, -1.50f), at(.66f, -1.31f), at(-.1f, -1.12f), bannerInk);
    }
    if (baked_) return;
    const SDL_FColor banner{territory.colour[0], territory.colour[1], territory.colour[2], alpha};
    const auto dark = withAlpha(seam, alpha);
    if (territory.creep < 1.f) {
        const auto town = 1.f - territory.creep;
        stroke(at(-.88f, .12f), at(.88f, .12f), size * .88f, withAlpha(dark, alpha * town));
        triangle(at(-.94f, .12f), at(-.1f, -.87f), at(.78f, .12f), withAlpha(banner, alpha * town));
        stroke(at(-.89f, .38f), at(.89f, .38f), size * .34f, withAlpha(banner, alpha * town));
        stroke(at(-.12f, .2f), at(-.12f, .52f), size * .27f, withAlpha(dark, alpha * town));
        const auto wing = std::clamp(size - 5.15f, 0.f, 1.f);
        if (wing > 0.f) {
            triangle(at(.36f, .11f), at(.73f, -.5f), at(1.05f, .11f), withAlpha(banner, alpha * town * wing));
        }
    }
    if (territory.creep > 0.f) {
        const auto threat = alpha * territory.creep;
        triangle(at(-.9f, -.25f), at(-.5f, -.9f), at(0, .75f), withAlpha(banner, threat));
        triangle(at(.9f, -.25f), at(.5f, -.9f), at(0, .75f), withAlpha(banner, threat));
        stroke(at(-.46f, -.12f), at(.46f, -.12f), size * .44f, withAlpha(banner, threat));
        stroke(at(-.40f, -.07f), at(-.16f, -.07f), 1.6f, withAlpha(dark, threat));
        stroke(at(.16f, -.07f), at(.40f, -.07f), 1.6f, withAlpha(dark, threat));
    }
}

void RegionalMap::sprite(const MapRect& source, SDL_FPoint lo, SDL_FPoint hi, float alpha, bool mirror)
{
    const auto& atlas = art_->towns.pixels;
    const auto footprint = std::max(.001f, std::max((hi.x - lo.x) / source.w, (hi.y - lo.y) / source.h));
    const auto level = std::clamp(static_cast<int>(std::floor(-std::log2(footprint))), 0, 4);
    const auto& frame = art_->townLevels.at({source.x, source.y})[level];
    auto u = static_cast<float>(frame.x) / atlas.width, ur = static_cast<float>(frame.x + frame.w) / atlas.width;
    const auto v = static_cast<float>(frame.y) / atlas.height, vb = static_cast<float>(frame.y + frame.h) / atlas.height;
    if (mirror) std::swap(u, ur);
    const SDL_FColor ink{1, 1, 1, alpha};
    const SDL_Vertex a{lo, ink, {u, v}}, b{{hi.x, lo.y}, ink, {ur, v}},
        c{{lo.x, hi.y}, ink, {u, vb}}, d{hi, ink, {ur, vb}};
    buildings_.insert(buildings_.end(), {a, b, c, c, b, d});
}

float RegionalMap::districtUnit(SDL_FRect area, std::size_t index) const
{
    const auto nw = project(baked_->min, area), se = project(baked_->max, area);
    const auto texel = std::min((se.x - nw.x) / baked_->full.width, (se.y - nw.y) / (baked_->full.height / 2));
    return texel * static_cast<float>(baked_->sites[index].districtScale);
}

// The visible skyline and ground contact of the landmark, not the transparent
// margins in its source sheet. Used by every layer that floats over the map.
SDL_FRect RegionalMap::landmark(SDL_FRect area, std::size_t index, const Region& region) const
{
    if (!baked_ || index >= baked_->sites.size() || !region.stage || !region.hasSite || region.occupied) return {};
    const auto& plan = baked_->sites[index];
    if (!region.ruin && region.crown != CrownRank::none) {
        if (plan.keepMax == plan.keepMin) return {};
        const auto a = project(plan.keepMin, area), b = project(plan.keepMax, area);
        return {a.x, a.y, b.x - a.x, b.y - a.y};
    }
    const auto unit = districtUnit(area, index);
    const auto p = project(plan.districtOrigin, area);
    const auto stage = region.stage->rank;
    const auto half = (stage >= 2 ? 49.f : stage ? 42.f : 38.f) * unit;
    const float spire = static_cast<float>(plan.spireWidth) * 1.30f + 4.f;
    const auto rise = (region.ruin ? 44.f : stage >= 3 ? spire : stage ? 43.f : 32.f) * unit;
    const auto foot = (stage >= 2 || region.ruin ? 12.f : 7.f) * unit;
    return {p.x - half, p.y - rise, 2 * half, rise + foot};
}

// The hall, market, mill and gate share their feet across live play and
// reverse scrubbing. Population fills the outer plots without rescaling them.
void RegionalMap::districts(SDL_FRect area, std::size_t index, const Territory& site)
{
    const auto& plan = baked_->sites[index];
    auto centre = project(plan.districtOrigin, area);
    const auto unit = districtUnit(area, index);
    centre.y -= unit * 4.f;
    const float direction = plan.westBank ? -1.f : 1.f;
    const float opacity = site.presence * (1.f - site.creep);
    const auto fade = [](float x) { return std::clamp(x, 0.f, 1.f); };
    const auto inhabited = 1.f - site.ruin;
    const auto outer = fade((site.scale - 4.6f) / 1.5f);
    const auto village = fade(site.development);
    const auto town = fade(site.development - 1.f);
    const auto city = fade(site.development - 2.f);
    const auto plant = [&](MapRect frame, float x, float y, float w, float alpha, float ratio = 0.f) {
        if (alpha <= 0 || !frame.w) return;
        const float left = centre.x + (x * direction - w * .5f) * unit;
        const float foot = centre.y + y * unit;
        const float h = w * (ratio > 0 ? ratio : static_cast<float>(frame.h) / frame.w);
        sprite(frame, {left, foot - h * unit}, {left + w * unit, foot}, alpha * opacity);
    };
    plant(plan.pair, -17, -4, 24, inhabited);
    plant(plan.pair, 21, -6, 22, outer * inhabited);
    plant(plan.spire, -14, 0, static_cast<float>(plan.spireWidth), city * inhabited, 1.30f);
    plant(plan.street, -27, 1, 34, town * inhabited);
    plant(plan.street, 31, 0, 35, city * inhabited);
    plant(plan.works, 19, 1, 40, village * inhabited, 1.02f);
    plant(plan.hall, -3, 5, 33, inhabited);
    plant(plan.pair, -13, 10, 18, inhabited);
    plant(plan.pair, 11, 11, 22, outer * inhabited);
    plant(plan.pair, 27, 8, 19, village * outer * inhabited);
    plant(plan.yard, -29, 12, 29, village * inhabited);
    plant(plan.street, 33, 12, 32, town * inhabited);
    plant(plan.rampart, 0, 20, 74, town * inhabited, .68f);
    if (site.ruin > 0)
        plant(art_->towns.frame("ruins" + std::to_string(site.stage)), 0, 13, 59.f + 8.f * site.stage, site.ruin);
    if (site.unrest > 0)
        plant(art_->towns.frame("unrest"), 3, -3, 68, site.unrest);
}

void RegionalMap::buildings(SDL_FRect area, std::size_t index, Point anchor,
    const Territory& territory)
{
    if (!baked_) return;
    const auto& plan = baked_->sites[index];
    if (territory.stage >= 0 && territory.creep < 1.f) {
        districts(area, index, territory);
    } else if (territory.creep < 1.f && !plan.buildings.empty()) {
        const auto alpha = territory.presence * (1.f - territory.creep);
        for (const auto& piece : plan.buildings) {
            // Scale the individual village buildings around their planted feet.
            // Crown modules keep their fitted dimensions through Live growth.
            const auto size = !plan.enclosure.empty() ? .86 + territory.scale * .020 : 1.;
            const auto lo = project({piece.at[0] - piece.width * size * .5, piece.at[1] - piece.height * size}, area);
            const auto hi = project({piece.at[0] + piece.width * size * .5, piece.at[1]}, area);
            if (piece.frame == piece.market) sprite(piece.frame, lo, hi, alpha);
            else {
                if (territory.market < 1.f) sprite(piece.frame, lo, hi, alpha * (1.f - territory.market));
                if (territory.market > 0.f) sprite(piece.market, lo, hi, alpha * territory.market);
            }
        }
    }
    if (territory.creep > 0.f || (territory.stage < 0 && plan.buildings.empty() && territory.presence > 0.f)) {
        const auto radius = std::max(plan.radiusX, .017);
        const auto height = std::max(plan.radiusY, .031);
        const auto kind = territory.creep > 0.f ? "monster" : territory.market > .5f ? "neutral" : "player";
        // sprite() selects the mip from the projected footprint, just as for districts.
        const auto& frame = art_->towns.frame(std::string(kind) + "/0");
        const auto lo = project({anchor[0] - radius, anchor[1] - height}, area);
        const auto hi = project({anchor[0] + radius, anchor[1] + height * .35}, area);
        if (territory.creep > 0.f)
            monsterSprites_.push_back({buildings_.size(), index, lo.x, hi.x, std::min(3.f, (hi.x - lo.x) * .07f)});
        sprite(frame, lo, hi,
            (territory.creep > 0.f ? territory.creep : 1.f) * territory.presence);
    }
}

void RegionalMap::moveMonsterSprites(Uint64 phase)
{
    monsterPhase_ = phase;
    for (const auto& sprite : monsterSprites_) {
        // Sway the sprite above its fixed contact with the terrain. Keep it in
        // the town batch so movement doesn't require another submit or rebuild.
        const auto shift = phase ? sprite.amplitude *
            std::sin(static_cast<float>((phase + 19 * sprite.region) % 120) * .05235988f) : 0.f;
        buildings_[sprite.first].position.x = sprite.left + shift;
        buildings_[sprite.first + 1].position.x = buildings_[sprite.first + 4].position.x = sprite.right + shift;
    }
}

void RegionalMap::ferry(SDL_FRect area, const std::vector<MapTerrain::FerryStop>& stops, float scale, float alpha)
{
    const auto first = project(stops.front().at, area), last = project(stops.back().at, area);
    const auto dock = [&](SDL_FPoint at, SDL_FPoint toward) {
        const auto unit = direction(at, toward, scale);
        stroke(offset(at, unit, {-1.6f, .25f}), offset(at, unit, {3.1f, .25f}), 2.8f * scale, withAlpha(seam, alpha));
        stroke(offset(at, unit, {-1.6f, 0}), offset(at, unit, {2.7f, 0}), 1.7f * scale, {.69f, .60f, .44f, alpha});
        for (float x : {-.8f, .3f, 1.4f})
            stroke(offset(at, unit, {x, -.85f}), offset(at, unit, {x, .85f}), .22f * scale, {.40f, .34f, .24f, alpha});
    };
    dock(first, project(stops[1].at, area));
    dock(last, project(stops[stops.size() - 2].at, area));

    // The browser's timber hull, sail and wake are drawn geometry. Keep its
    // local vertices so a new pose can update the existing atlas submission.
    const auto start = mesh_.size();
    stroke({-2.3f, .6f}, {1.8f, .6f}, 2.4f, {.06f, .17f, .19f, .6f * alpha});
    stroke({-2.1f, -.8f}, {-3.7f, -1.65f}, .25f, {.84f, .89f, .80f, .7f * alpha});
    stroke({-2.1f, .8f}, {-3.7f, 1.65f}, .25f, {.84f, .89f, .80f, .7f * alpha});
    stroke({-1.9f, 0}, {1.2f, 0}, 2.65f, withAlpha(seam, alpha));
    const SDL_FColor timber{.69f, .54f, .35f, alpha};
    stroke({-1.9f, 0}, {1.2f, 0}, 2.15f, timber);
    triangle({1.2f, -1.075f}, {2.5f, 0}, {1.2f, 1.075f}, timber);
    triangle({-1.9f, -1.075f}, {-2.5f, 0}, {-1.9f, 1.075f}, timber);
    triangle({-.6f, -1}, {1.5f, 0}, {-.6f, 1}, {.96f, .91f, .77f, alpha});
    ferries_.push_back({start, mesh_.size(), &stops, scale});
    for (std::size_t i = start; i < mesh_.size(); ++i) ferryVertices_.push_back(mesh_[i].position);
}

void RegionalMap::moveFerries(SDL_FRect area, Second second)
{
    ferrySecond_ = second;
    const auto phase = static_cast<double>(second % 48);
    const bool forward = phase < 24;
    const auto progress = (forward ? phase : 48 - phase) / 24;
    std::size_t vertex = 0;
    for (const auto& sprite : ferries_) {
        const auto& stops = *sprite.stops;
        const auto distance = progress * stops.back().distance;
        const auto next = std::ranges::lower_bound(stops.begin() + 1, stops.end(), distance, {}, &MapTerrain::FerryStop::distance);
        const auto a = project(std::prev(next)->at, area), b = project(next->at, area);
        const auto span = next->distance - std::prev(next)->distance;
        const auto at = between(a, b, static_cast<float>((distance - std::prev(next)->distance) / span));
        const auto unit = direction(a, b, forward ? sprite.scale : -sprite.scale);
        for (auto i = sprite.first; i < sprite.end; ++i) mesh_[i].position = offset(at, unit, ferryVertices_[vertex++]);
    }
}

void RegionalMap::buildOverlay(SDL_FRect area, const Snapshot& snapshot, const std::vector<RegionShape>& shapes,
    std::string_view selected, std::string_view hovered, bool pressed, float t, Second ferrySecond)
{
    mesh_.clear();
    occupation_.clear();
    buildings_.clear();
    monsterSprites_.clear();
    monsterPhase_ = 0;
    ferries_.clear();
    ferryVertices_.clear();
    const auto at = [&](Point p) { return project(p, area); };
    const auto paint = [&](std::size_t i) { return changedAt_ ? blend(from_[i], ink_[i], t) : ink_[i]; };
    if (baked_) for (const auto& strip : baked_->bones) {
        const auto alpha = paint(strip.region).creep - (strip.neighbor < 0 ? 0.f : paint(strip.neighbor).creep);
        if (alpha <= 0) continue;
        for (const auto& rib : strip.pieces) {
            const auto lo = at({rib.at[0] - rib.width * .5, rib.at[1] - rib.height});
            const auto hi = at({rib.at[0] + rib.width * .5, rib.at[1]});
            sprite(rib.frame, lo, hi, alpha, rib.mirror);
        }
    }
    for (std::size_t i = 0; i < shapes.size(); ++i) {
        const auto region = paint(i);
        const auto& id = snapshot.regions[i].id;
        const auto& border = borders_[i];
        const auto centre = at(shapes[i].label);
        const bool hot = id == hovered, chosen = id == selected;
        const SDL_FColor faction{region.colour[0], region.colour[1], region.colour[2], 1};
        const auto tint = chosen || hot ? withAlpha(gold, hot && pressed ? .30f : chosen ? .18f : .11f)
                                        : withAlpha(faction, region.control * .45f);
        if (baked_ && region.creep > 0.f) {
            const auto height = static_cast<float>(baked_->naturalHeight(terrainLod_));
            const auto origin = static_cast<float>(baked_->occupiedOrigin(terrainLod_));
            const auto rows = static_cast<float>(baked_->level(terrainLod_).height);
            const auto vertex = [&](Point p) {
                return SDL_Vertex{at(p), {1, 1, 1, region.creep},
                    {static_cast<float>((p[0] - baked_->min[0]) / (baked_->max[0] - baked_->min[0])),
                    (origin + height * static_cast<float>((p[1] - baked_->min[1]) / (baked_->max[1] - baked_->min[1]))) / rows}};
            };
            const auto hub = vertex(shapes[i].label);
            auto previous = vertex(shapes[i].outline.back());
            for (const auto& point : shapes[i].outline) {
                const auto next = vertex(point);
                occupation_.insert(occupation_.end(), {hub, previous, next});
                previous = next;
            }
        }
        auto a = at(border.back());
        for (const auto& point : border) {
            const auto b = at(point);
            if (tint.a > 0.f) triangle(centre, a, b, tint);
            a = b;
        }
        if (baked_ && region.presence > 0.f && region.creep < 1.f) {
            constexpr std::array<SDL_FColor, 7> works{{{.55f, .47f, .33f, 1}, {.47f, .40f, .36f, 1},
                {.53f, .50f, .41f, 1}, {.55f, .47f, .33f, 1}, {.48f, .49f, .41f, 1},
                {.38f, .34f, .37f, 1}, {.55f, .47f, .33f, 1}}};
            const auto& site = baked_->sites[i];
            const auto footing = works[snapshot.regions[i].biome];
            const auto inner = withAlpha(footing, region.presence * (1.f - region.creep) * .27f);
            const auto outer = withAlpha(footing, 0);
            const auto hub = shapes[i].label;
            constexpr Point ring[]{{1, 0}, {.71, .71}, {0, 1}, {-.71, .71}, {-1, 0}, {-.71, -.71}, {0, -1}, {.71, -.71}};
            const auto edge = [&](Point p) { return at({hub[0] + p[0] * site.radiusX, hub[1] + p[1] * site.radiusY}); };
            auto prev = edge(ring[7]);
            for (const auto p : ring) {
                const auto next = edge(p);
                triangle(centre, prev, next, inner, outer, outer);
                prev = next;
            }
        }
    }
    const auto texelOrigin = baked_ ? at(baked_->min) : SDL_FPoint{};
    const auto texelEnd = baked_ ? at(baked_->max) : SDL_FPoint{};
    const auto texelWidth = baked_ ? (texelEnd.x - texelOrigin.x) / baked_->full.width : 0.f;
    const auto texelHeight = baked_ ? (texelEnd.y - texelOrigin.y) / (baked_->full.height / 2) : 0.f;
    // Keep the clean ink silhouette in the overview. At close zoom both
    // projected axes must also resolve a full source texel.
    const bool closeRoads = camera_.zoom >= 1.75f && std::min(texelWidth, texelHeight) >= 1.f;
    const auto drawRoad = [&](Road road, float amount) {
        if (amount <= 0) return;
        const auto segment = [&](SDL_FPoint a, SDL_FPoint b, MapTerrain::Surface surface, MapTerrain::Surface previous) {
            if (surface == MapTerrain::Surface::sea || surface == MapTerrain::Surface::pool) {
                stroke(a, between(a, b, .60f), 1.20f, {.68f, .77f, .66f, amount * .76f});
            } else {
                const bool bridge = surface == MapTerrain::Surface::river;
                stroke(a, b, bridge ? 4.5f : 2.7f, withAlpha(seam, amount * .85f));
                stroke(a, b, bridge ? 2.35f : 1.30f, {.76f, .65f, .48f, amount});
            }
            if (previous != surface && (previous == MapTerrain::Surface::sea || surface == MapTerrain::Surface::sea))
                stroke({a.x, a.y - 2}, {a.x, a.y + 2}, 2.8f, {.80f, .68f, .48f, amount});
        };
        if (baked_) {
            const auto it = baked_->roads.find(road);
            if (it != baked_->roads.end()) {
                const auto& path = it->second;
                const auto& artwork = baked_->roadArtwork.at(road);
                if (closeRoads && !artwork.stencil.empty()) {
                    const auto lo = at(artwork.stencilMin), hi = at(artwork.stencilMax);
                    if (hi.x >= area.x && hi.y >= area.y && lo.x < area.x + area.w && lo.y < area.y + area.h)
                        for (const auto& pixel : artwork.stencil) {
                            if (pixel.progress > amount) continue;
                            const auto x = texelOrigin.x + pixel.x * texelWidth, y = texelOrigin.y + pixel.y * texelHeight;
                            if (x + texelWidth < area.x || y + texelHeight < area.y ||
                                x >= area.x + area.w || y >= area.y + area.h) continue;
                            const SDL_FPoint a{x, y}, b{x + texelWidth, y}, c{x, y + texelHeight}, d{b.x, c.y};
                            const auto rgba = pixel.rgba;
                            const SDL_FColor color{(rgba >> 24) / 255.f, (rgba >> 16 & 255) / 255.f,
                                (rgba >> 8 & 255) / 255.f, (rgba & 255) / 255.f * amount};
                            triangle(a, b, c, color);
                            triangle(c, b, d, color);
                        }
                }
                const auto through = amount * static_cast<float>(path.size() - 1);
                auto a = at(path.front().at);
                for (std::size_t j = 1; j < path.size() && j - 1 < through; ++j) {
                    const auto b = at(path[j].at);
                    const auto surface = path[j].surface;
                    if (!closeRoads || artwork.stencil.empty() || surface == MapTerrain::Surface::sea || surface == MapTerrain::Surface::pool)
                        segment(a, between(a, b, std::min(1.f, through - static_cast<float>(j - 1))),
                            surface, artwork.ferries.empty() ? path[j - 1].surface : surface);
                    a = b;
                }
                const auto scale = std::sqrt(texelWidth * texelHeight);
                for (const auto& stops : artwork.ferries) ferry(area, stops, scale, amount);
                return;
            }
            return; // An unroutable connection has no painted land route.
        }
        const auto from = shapes[road.first].label;
        const auto to = shapes[road.second].label;
        auto a = at(from);
        auto previous = MapTerrain::Surface::ground;
        for (int step = 1; step <= 16; ++step) {
            const auto t = std::min(amount, step / 16.f);
            const Point p{std::lerp(from[0], to[0], t), std::lerp(from[1], to[1], t)};
            const auto b = at(p);
            const auto surface = baked_ ? baked_->surfaceAt(baked_->pixel(p)) : MapTerrain::Surface::ground;
            segment(a, b, surface, previous);
            if (t == amount) break;
            previous = surface;
            a = b;
        }
    };
    if (changedAt_) {
        for (const auto& road : roadInk_) drawRoad(road.edge, std::lerp(road.from, road.to, t));
    } else {
        for (const auto& road : roads_) drawRoad(road, 1.f);
    }
    if (!ferries_.empty()) moveFerries(area, ferrySecond);
    // Each geography edge is stored once. Give shared frontiers one stripe
    // per owner, and keep seams inside a faction at ordinary territory weight.
    const auto borderScale = area.w / 2424.f * std::clamp(camera_.zoom, 1.f, 2.f);
    constexpr auto neutral = static_cast<std::size_t>(Holder::neutral);
    for (std::size_t i = 0; i < shapes.size(); ++i) {
        const auto owner = paint(i);
        const auto center = at(shapes[i].label);
        for (const auto& edge : shapes[i].ink) {
            const bool shared = edge.neighbor >= 0;
            const auto neighbour = shared ? paint(static_cast<std::size_t>(edge.neighbor)) : Territory{};
            float separation = 0;
            if (shared) {
                for (std::size_t ownerId = 0; ownerId < owner.ownership.size(); ++ownerId)
                    separation += std::abs(owner.ownership[ownerId] - neighbour.ownership[ownerId]) * .5f;
            } else separation = 1.f;
            const auto held = shared ? 1.f - std::min(owner.market, neighbour.market) : 1.f - owner.market;
            const auto strength = separation * held;
            // All bands share the same bevel-limited joins. Drawing an outline
            // around each little segment leaves dark teeth through the bright line.
            if (edge.points.size() < 2) continue;
            const auto normal = [&](std::size_t p) {
                const auto tangent = direction(at(edge.points[p - 1]), at(edge.points[p]), 1.f);
                return SDL_FPoint{-tangent.y, tangent.x};
            };
            auto left = at(edge.points.front());
            auto join = normal(1);
            const auto sign = std::copysign(1.f, join.x * (center.x - left.x) + join.y * (center.y - left.y));
            for (std::size_t p = 1; p < edge.points.size(); ++p) {
                const auto right = at(edge.points[p]);
                const auto n = normal(p);
                const auto next = p + 1 < edge.points.size() ? normal(p + 1) : n;
                const float divisor = std::max(.55f, 1.f + n.x * next.x + n.y * next.y);
                const SDL_FPoint endJoin{(n.x + next.x) / divisor, (n.y + next.y) / divisor};
                const auto band = [&](float offset, float width, SDL_FColor color) {
                    const auto side = [](SDL_FPoint point, SDL_FPoint axis, float amount) {
                        return SDL_FPoint{point.x + amount * axis.x, point.y + amount * axis.y};
                    };
                    const auto inner = (offset - width * .5f) * borderScale;
                    const auto outer = (offset + width * .5f) * borderScale;
                    const auto a = side(left, join, inner), b = side(left, join, outer);
                    const auto c = side(right, endJoin, inner), d = side(right, endJoin, outer);
                    triangle(a, b, c, color);
                    triangle(b, d, c, color);
                };
                band(0.f, std::lerp(3.1f, 9.5f, strength), borderShadow);
                if (strength < 1.f) band(0.f, 1.5f, withAlpha(borderInk[neutral], .9f * (1.f - strength)));
                const auto stripe = [&](const Territory& side, float offset) {
                    for (std::size_t ink = 0; ink < side.ownership.size(); ++ink) {
                        const auto alpha = side.ownership[ink] * separation;
                        if (ink == neutral || alpha <= 0) continue;
                        band(offset, shared ? 3.f : 5.5f, withAlpha(borderInk[ink], alpha));
                        band(offset, 1.2f, withAlpha(borderLight[ink], .74f * alpha));
                    }
                };
                const auto offset = shared ? 1.55f * sign : 0.f;
                stripe(owner, offset);
                if (shared) stripe(neighbour, -offset);
                left = right;
                join = endJoin;
            }
        }
    }
    const auto drawHighlight = [&](std::size_t i, float weight, SDL_FColor color) {
        const auto& border = borders_[i];
        auto a = at(border.back());
        for (const auto& point : border) {
            const auto b = at(point);
            stroke(a, b, 4.5f, seam);
            stroke(a, b, weight, color);
            a = b;
        }
    };
    for (const auto i : garrisonTargets_)
        drawHighlight(i, 3.f, {.61f, .83f, .74f, 1.f});
    for (std::size_t i = 0; i < shapes.size(); ++i)
        if (snapshot.regions[i].id == hovered && hovered != selected)
            drawHighlight(i, pressed ? 3.f : 1.45f, ivory);
    for (std::size_t i = 0; i < shapes.size(); ++i)
        if (snapshot.regions[i].id == selected)
            drawHighlight(i, 6.f * borderScale, pressed && selected == hovered ? ivory : SDL_FColor{.60f, .91f, .95f, 1});
    for (std::size_t i = 0; i < shapes.size(); ++i) {
        const auto region = paint(i);
        if (region.presence <= 0.f) continue;
        const auto& id = snapshot.regions[i].id;
        const bool capital = id == snapshot.capital, hot = id == hovered;
        const auto anchor = shapes[i].label;
        const auto p = at(anchor);
        if (baked_) {
            const auto& site = baked_->sites[i];
            const float alpha = region.presence * (1.f - region.creep);
            if (alpha > 0 && !site.buildings.empty()) {
                const auto wetland = snapshot.regions[i].biome == 5;
                const SDL_FColor paving = wetland ? SDL_FColor{.53f, .46f, .40f, alpha * .56f}
                    : SDL_FColor{.68f, .60f, .46f, alpha * .56f};
                const auto width = std::clamp(area.w * camera_.zoom / 820.f, .75f, 2.5f);
                for (const auto& lane : site.lanes) stroke(at(lane[0]), at(lane[1]), width, paving);
                if (region.stage < 0 && !site.enclosure.empty()) {
                    const auto open = snapshot.regions[i].biome == 0 || snapshot.regions[i].biome == 2;
                    const auto& wall = site.enclosure;
                    for (std::size_t n = 1; n < wall.size(); ++n) {
                        if (open && n % 4) continue;
                        const auto between = [](Point a, Point b) -> Point {
                            return {std::lerp(a[0], b[0], .75), std::lerp(a[1], b[1], .75)};
                        };
                        const auto end = open ? between(wall[n - 1], wall[n]) : wall[n];
                        stroke(at(wall[n - 1]), at(end), width, {.34f, .32f, .24f, alpha * .68f});
                    }
                }
            }
            buildings(area, i, anchor, region);
        }
        const auto roof = hot || id == selected || id == goal_ ? landmark(area, i, snapshot.regions[i]) : SDL_FRect{};
        if (roof.w > 0) {
            // Bracket the featured holding as well as explicit selections. Keep
            // the arcs out of the painting, especially across a newly built gate.
            const auto centre = SDL_FPoint{roof.x + roof.w * .5f, roof.y + roof.h - roof.w * .12f};
            const auto width = std::clamp(area.w / 890.f, 1.3f, 4.f);
            const auto atAngle = [&](int step) -> SDL_FPoint {
                const float angle = step * std::numbers::pi_v<float> / 16.f;
                return {centre.x + .57f * roof.w * std::cos(angle), centre.y + .17f * roof.w * std::sin(angle)};
            };
            for (int step = 0; step < 32; ++step) {
                const auto arc = step % 16;
                if (arc >= 4 && arc < 12) continue;
                const auto a = atAngle(step), b = atAngle(step + 1);
                stroke(a, b, width * 2.5f, withAlpha(seam, region.presence * .8f));
                stroke(a, b, width * (hot && pressed ? 1.6f : 1.f),
                    withAlpha(hot ? ivory : gold, region.presence));
            }
        }
        const bool pointMarker = roof.w == 0 && (hot || id == selected);
        if (!baked_ || capital || pointMarker)
            settlement(p, region.scale + (capital ? 1.1f : 0.f), region, capital,
                pointMarker && id == selected, pointMarker && hot, pointMarker && hot && pressed);
    }
}

void RegionalMap::draw(SDL_Renderer* renderer, SDL_FRect area, const Snapshot& snapshot,
    const std::vector<RegionShape>& shapes, std::string_view selected, std::string_view hovered, bool pressed, Display display)
{
    if (shapes.empty() || area.w <= 0 || area.h <= 0) return;
    if (borders_.empty()) {
        for (const auto& shape : shapes) {
            auto& border = borders_.emplace_back();
            for (const auto& point : shape.outline) {
                if (border.empty()) {
                    border.push_back(point);
                    continue;
                }
                const auto dx = point[0] - border.back()[0], dy = point[1] - border.back()[1];
                if (dx * dx + dy * dy > .009 * .009) border.push_back(point);
            }
            if (border.size() < 3) border = shape.outline;
        }
    }
    prepareTextures(renderer, area);
    updateInk(snapshot, display);
    if (!display.live || display.reduced) revealedAt_ = 0;
    const auto elapsed = std::clamp(static_cast<float>(display.now - revealedAt_) / 300.f, 0.f, 1.f);
    const auto reveal = !revealedAt_ ? 1.f : 1 - (1 - elapsed) * (1 - elapsed);
    const SDL_Rect clip{static_cast<int>(area.x), static_cast<int>(area.y), static_cast<int>(area.w), static_cast<int>(area.h)};
    SDL_SetRenderClipRect(renderer, &clip);
    SDL_SetRenderDrawColorFloat(renderer, sea_.r, sea_.g, sea_.b, 1);
    SDL_RenderFillRect(renderer, &area);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_FRect destination{};
    auto* terrain = terrain_.get();
    if (terrain) {
        const auto origin = project(baked_->min, area), end = project(baked_->max, area);
        destination = {origin.x, origin.y, end.x - origin.x, end.y - origin.y};
        const auto& pixels = baked_->level(terrainLod_);
        const SDL_FRect source{0, 0, static_cast<float>(pixels.width), static_cast<float>(baked_->naturalHeight(terrainLod_))};
        SDL_SetTextureAlphaModFloat(terrain, reveal);
        SDL_RenderTexture(renderer, terrain, &source, &destination);
        atmosphere_.update(renderer, art_, baked_, geography_->seed, snapshot.second, display.now,
            display.graphics, display.reduced);
        atmosphere_.drawWater(renderer, destination);
    }
    const auto ferrySecond = display.reduced || display.graphics == stillMap ? 0 : snapshot.second;
    if (dirty_ || changedAt_ || !sameArea(area, drawnArea_) || camera_ != drawnCamera_ ||
        selected_ != selected || hovered_ != hovered || goal_ != display.goal || pressed_ != pressed ||
        !std::ranges::equal(garrisonTargets_, display.garrisonTargets)) {
        goal_ = display.goal;
        garrisonTargets_.assign(display.garrisonTargets.begin(), display.garrisonTargets.end());
        buildOverlay(area, snapshot, shapes, selected, hovered, pressed, progress(display.now), ferrySecond);
        selected_ = selected;
        hovered_ = hovered;
        pressed_ = pressed;
        drawnArea_ = area;
        drawnCamera_ = camera_;
        dirty_ = false;
    }
    if (terrain && !occupation_.empty())
        SDL_RenderGeometry(renderer, terrain, occupation_.data(), static_cast<int>(occupation_.size()), nullptr, 0);
    if (!ferries_.empty() && ferrySecond_ != ferrySecond) moveFerries(area, ferrySecond);
    const auto* vertices = &mesh_;
    if (reveal < 1.f) {
        faded_ = mesh_;
        for (auto& vertex : faded_) vertex.color.a *= reveal;
        vertices = &faded_;
    }
    SDL_RenderGeometry(renderer, nullptr, vertices->data(), static_cast<int>(vertices->size()), nullptr, 0);
    if (towns_ && !buildings_.empty()) {
        if (!monsterSprites_.empty()) {
            const auto phase = display.reduced || !display.live || display.graphics == stillMap ? 0 : display.now / 33;
            if (monsterPhase_ != phase) moveMonsterSprites(phase);
        }
        SDL_RenderGeometry(renderer, towns_.get(), buildings_.data(), static_cast<int>(buildings_.size()), nullptr, 0);
    }
    if (terrain) atmosphere_.drawSky(renderer, destination);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    SDL_SetRenderClipRect(renderer, nullptr);
}

}
