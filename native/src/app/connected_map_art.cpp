#include "connected_map_art.hpp"
#include "connected_art_manifest.hpp"

#include "core/json.hpp"
#include "sdl_asset_file.hpp"

#include <webp/decode.h>
#include <stb_image.h>

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace waffle::connected {
namespace {

using core::json::Value;
constexpr std::string_view directory = "images/dark-fantasy/map-generation-prototype/";

std::string mapAsset(std::string_view name, std::string_view extension)
{
    return readGameAsset(std::string(directory) + "assets/runtime/" + std::string(name) + std::string(extension));
}

MapPixels decode(std::string_view name)
{
    const auto source = mapAsset(name, ".webp");
    const auto* encoded = reinterpret_cast<const std::uint8_t*>(source.data());
    MapPixels result;
    if (!WebPGetInfo(encoded, source.size(), &result.width, &result.height) ||
        result.width <= 0 || result.height <= 0 || result.width > 4096 || result.height > 4096)
        throw std::runtime_error("Invalid map atlas dimensions: " + std::string(name));
    result.rgba.resize(static_cast<std::size_t>(result.width) * result.height * 4);
    if (!WebPDecodeRGBAInto(encoded, source.size(), result.rgba.data(), result.rgba.size(), result.width * 4))
        throw std::runtime_error("Could not decode map atlas: " + std::string(name));
    return result;
}

// Filter each cell independently in premultiplied colour before packing mip levels.
MapPixels decodeGrid(const std::string& path, int columns, int width, int height, std::vector<int> cuts = {})
{
    const auto source = readGameAsset(path);
    int sourceWidth{}, sourceHeight{};
    const std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
        stbi_load_from_memory(reinterpret_cast<const stbi_uc*>(source.data()), static_cast<int>(source.size()),
            &sourceWidth, &sourceHeight, nullptr, 4), stbi_image_free);
    if (cuts.empty()) cuts = {sourceHeight / 2};
    cuts.push_back(sourceHeight);
    if (!pixels || sourceWidth < columns * width)
        throw std::runtime_error("Could not decode atlas: " + path);
    MapPixels result{columns * width, static_cast<int>(cuts.size()) * height,
        std::vector<std::uint8_t>(columns * width * height * 4 * cuts.size())};
    for (int row = 0; row < static_cast<int>(cuts.size()); ++row) for (int col = 0; col < columns; ++col) {
        const int start = row ? cuts[row - 1] : 0, rows = cuts[row] - start;
        if (rows < height || cuts[row] > sourceHeight) throw std::runtime_error("Invalid atlas row: " + path);
        for (int y = 0; y < height; ++y) for (int x = 0; x < width; ++x) {
            const auto sx = (col * width + x) * sourceWidth / (columns * width);
            const auto sy = start + y * rows / height;
            const auto right = (col * width + x + 1) * sourceWidth / (columns * width);
            const auto bottom = start + (y + 1) * rows / height;
            std::array<unsigned, 4> sum{};
            for (int yy = sy; yy < bottom; ++yy) for (int xx = sx; xx < right; ++xx) {
                const auto* p = pixels.get() + (static_cast<std::size_t>(yy) * sourceWidth + xx) * 4;
                for (int ch = 0; ch < 3; ++ch) sum[ch] += p[ch] * p[3];
                sum[3] += p[3];
            }
            auto* out = result.at(col * width + x, row * height + y);
            if (sum[3]) for (int ch = 0; ch < 3; ++ch) out[ch] = (sum[ch] + sum[3] / 2) / sum[3];
            const auto count = (right - sx) * (bottom - sy);
            out[3] = (sum[3] + count / 2) / count;
        }
    }
    return result;
}

MapPixels decodeCloud(std::string_view name, int columns)
{
    return decodeGrid(std::string(directory) + std::string(name) + ".png", columns, 128, 128);
}

MapAtlas districtSheet(const std::string& path, std::initializer_list<std::string_view> roles,
    int size = 160, std::vector<int> cuts = {})
{
    // Cut along the transparent gutters. Restore the drawing proportions in
    // the site plan. No neighbouring roof can bleed into the next mip level.
    MapAtlas sheet{decodeGrid(path, 5, size, size, std::move(cuts)), {}};
    constexpr std::array cultures{"plains", "forest", "islands", "swamp", "mountains"};
    int row = 0;
    for (const auto role : roles) {
        for (int col = 0; col < 5; ++col) {
            const auto key = std::string(cultures[col]) + "/" + std::string(role);
            sheet.frames.emplace(key, MapRect{size * col, size * row, size, size});
        }
        ++row;
    }
    for (std::size_t i = 3; i < sheet.pixels.rgba.size(); i += 4)
        if (sheet.pixels.rgba[i] < 70) sheet.pixels.rgba[i] = 0;
    return sheet;
}

MapAtlas ruins()
{
    constexpr int w = 288, h = 192;
    MapAtlas sheet{decodeGrid("ui/folio-ruins.png", 2, w, h), {}};
    for (int i = 0; i < 4; ++i)
        sheet.frames.emplace("ruins" + std::to_string(i), MapRect{(i % 2) * w, (i / 2) * h, w, h});
    return sheet;
}

MapRect rect(const Value& record, const MapPixels& pixels)
{
    const auto& values = artField(record, "rect").as_array();
    const auto at = [&](int i) { return static_cast<int>(values.at(i).as_number()); };
    const MapRect box{at(0), at(1), at(2), at(3)};
    if (box.x < 0 || box.y < 0 || box.w < 1 || box.h < 1 ||
        box.x + box.w > pixels.width || box.y + box.h > pixels.height)
        throw std::runtime_error("Map atlas frame is outside its sheet");
    return box;
}

std::string key(const Value& record, std::string_view field)
{
    return artField(record, field).as_string();
}

template<class Key>
MapAtlas atlas(std::string_view image, const Value& records, Key name)
{
    MapAtlas result{decode(image), {}};
    for (const auto& row : records.as_array()) {
        // Cut illustrations never enter the browser's placement candidates.
        const auto* cuts = row.find("cutRuns");
        if (cuts && !cuts->as_object().empty()) continue;
        if (!result.frames.emplace(name(row), rect(row, result.pixels)).second)
            throw std::runtime_error("Duplicate map atlas frame");
    }
    return result;
}

MapAtlas combine(const std::vector<MapAtlas>& sheets, const MapAtlas& relief, decltype(MapArtwork::townLevels)& levels)
{
    struct Tile { const MapPixels* sheet; std::string name; MapRect src, dst; int level; bool bone; };
    std::vector<Tile> tiles;
    const auto add = [&](const MapAtlas& sheet, const std::string& name, MapRect frame, bool bone) {
        for (int level = 0; level < 5; ++level) {
            const auto scale = 1 << level;
            if (scale > 1 && std::min(frame.w, frame.h) / scale < 2) break;
            tiles.push_back({&sheet.pixels, name, frame,
                {0, 0, (frame.w + scale - 1) / scale, (frame.h + scale - 1) / scale}, level, bone});
        }
    };
    for (const auto& sheet : sheets)
        for (const auto& [name, frame] : sheet.frames) add(sheet, name, frame, false);
    for (const auto& [name, frame] : relief.frames)
        if (name.starts_with("terrain-bone-border-")) add(relief, name, frame, true);
    std::ranges::stable_sort(tiles, std::greater{}, [](const auto& tile) { return tile.dst.h; });

    MapAtlas result;
    auto& packed = result.pixels;
    packed.width = 1024;
    int x = 0, y = 0, rowHeight = 0;
    for (auto& tile : tiles) {
        const auto w = tile.dst.w + 2, h = tile.dst.h + 2;
        if (x + w > packed.width) { x = 0; y += rowHeight; rowHeight = 0; }
        tile.dst.x = x + 1;
        tile.dst.y = y + 1;
        rowHeight = std::max(rowHeight, h);
        x += w;
    }
    packed.height = y + rowHeight;
    packed.rgba.resize(static_cast<std::size_t>(packed.width) * packed.height * 4);
    for (const auto& tile : tiles) {
        const auto scale = 1 << tile.level;
        const auto colour = [&](int x, int y) {
            const auto* p = tile.sheet->at(tile.src.x + x, tile.src.y + y);
            std::array<unsigned, 4> texel{p[0], p[1], p[2], p[3]};
            if (tile.bone) {
                if (p[3] < 65 || (p[2] > p[0] + 8 && p[1] > p[0] + 3)) return std::array<unsigned, 4>{};
                for (int ch = 0; ch < 3; ++ch) texel[ch] = static_cast<unsigned>(std::round(85 + ((p[ch] & 248) + 4 - 85) * .86));
            }
            return texel;
        };
        for (int dy = 0; dy < tile.dst.h; ++dy) for (int dx = 0; dx < tile.dst.w; ++dx) {
            auto* pixel = packed.at(tile.dst.x + dx, tile.dst.y + dy);
            const auto sx = dx * scale, sy = dy * scale;
            if (scale == 1) {
                const auto texel = colour(sx, sy);
                std::copy(texel.begin(), texel.end(), pixel);
                continue;
            }
            const auto right = std::min(sx + scale, tile.src.w), bottom = std::min(sy + scale, tile.src.h);
            const auto samples = (right - sx) * (bottom - sy);
            std::array<unsigned, 4> sum{};
            for (int y = sy; y < bottom; ++y) for (int x = sx; x < right; ++x) {
                const auto texel = colour(x, y);
                for (int ch = 0; ch < 3; ++ch) sum[ch] += texel[ch] * texel[3];
                sum[3] += texel[3];
            }
            if (sum[3]) for (int ch = 0; ch < 3; ++ch) pixel[ch] = (sum[ch] + sum[3] / 2) / sum[3];
            pixel[3] = (sum[3] + samples / 2) / samples;
        }
        // Transparent margins between independent artwork prevent atlas bleed.
        for (int dy = -1; dy <= tile.dst.h; ++dy) for (int dx = -1; dx <= tile.dst.w; ++dx) {
            if (dx >= 0 && dx < tile.dst.w && dy >= 0 && dy < tile.dst.h) continue;
            const auto sx = tile.dst.x + std::clamp(dx, 0, tile.dst.w - 1);
            const auto sy = tile.dst.y + std::clamp(dy, 0, tile.dst.h - 1);
            std::copy_n(packed.at(sx, sy), 4, packed.at(tile.dst.x + dx, tile.dst.y + dy));
        }
        if (!tile.level) result.frames.emplace(tile.name, tile.dst);
    }
    for (const auto& [name, frame] : result.frames) levels[{frame.x, frame.y}].fill(frame);
    for (const auto& tile : tiles) {
        const auto& frame = result.frames.at(tile.name);
        auto& chain = levels[{frame.x, frame.y}];
        for (int n = tile.level; n < 5; ++n)
            if (chain[n].w * chain[n].h >= tile.dst.w * tile.dst.h) chain[n] = tile.dst;
    }
    return result;
}

}

const MapRect& MapAtlas::frame(std::string_view key) const
{
    const auto it = frames.find(key);
    if (it == frames.end()) throw std::runtime_error("Missing map atlas frame: " + std::string(key));
    return it->second;
}

std::shared_ptr<const MapArtwork> prepareMapArtwork()
{
    const auto load = [](std::string_view name) { return core::json::parse(mapAsset(name, ".json")); };
    const auto kind = [](const Value& row) { return key(row, "kind"); };
    const auto kit = load("terrain-kit-v1");
    const auto monster = load("monster-ground-v1");
    const auto relief = load("relief-v1");
    const auto settlements = load("settlement-buildings-v1");
    const auto cities = load("crown-modular-v1");
    const auto landmarks = load("landmarks-v1");

    auto art = std::make_shared<MapArtwork>();
    art->ground = atlas("terrain-kit-v1", artField(kit, "tiles"), kind);
    art->banks = atlas("bank-profiles-v1", artField(kit, "profiles"), kind);
    art->monster = atlas("monster-ground-v1", artField(monster, "tiles"), kind);
    art->relief = atlas("relief-v1", artField(relief, "frames"), kind);
    art->clouds = {decodeCloud("cloud-banks-v2", 2), decodeCloud("cloud-banks-v3", 4), decodeCloud("cloud-cumulus-v1", 4)};
    for (const auto& row : artField(cities, "frames").as_array()) {
        const auto role = key(row, "role");
        // Upper citadel tiers sit on architecture and never touch a road.
        if (role == "citadelMiddle" || role == "citadelCrown" || role.starts_with("citadelPalace")) continue;
        const auto* contacts = row.find("groundContacts");
        if (!contacts) continue;
        auto& points = art->crownContacts[role];
        for (const auto& entry : contacts->as_array()) {
            const auto& p = entry.as_array();
            points.push_back({p.at(0).as_number(), p.at(1).as_number()});
        }
    }
    auto landmarkArt = atlas("landmarks-v1", artField(landmarks, "frames"), [](const Value& row) {
        return key(row, "kind") + "/" + std::to_string(static_cast<int>(artField(row, "lod").as_number()));
    });
    for (std::size_t i = 0; i < landmarkArt.pixels.rgba.size(); i += 4) {
        auto* pixel = landmarkArt.pixels.rgba.data() + i;
        pixel[3] = pixel[3] < 95 ? 0 : 255;
        for (int ch = 0; ch < 3; ++ch) pixel[ch] = std::min(255, ((pixel[ch] + 6) / 12) * 12);
    }
    art->towns = combine({
        atlas("settlement-buildings-v1", artField(settlements, "frames"),
            [](const Value& row) { return key(row, "biome") + "/" + key(row, "role"); }),
        atlas("crown-modular-v1", artField(cities, "frames"), [](const Value& row) { return key(row, "role"); }),
        districtSheet("ui/folio-steadings.png", {"stead", "cottages"}),
        districtSheet("ui/folio-districts.png", {"works", "rampart", "spire"}, 160, {330, 550}),
        districtSheet("ui/folio-quarters.png", {"yard", "street"}, 112),
        ruins(),
        {decodeGrid("ui/folio-unrest.png", 1, 192, 64), {{"unrest", {0, 0, 192, 128}}}},
        std::move(landmarkArt),
    }, art->relief, art->townLevels);
    return art;
}

double decorationRandom(std::uint32_t seed, std::uint32_t index)
{
    // Identical to the browser map generator. These bits never enter GameState.
    auto value = (seed ^ index) * 1597334677u;
    value = (value ^ (value >> 16)) * 2246822519u;
    return (value ^ (value >> 13)) / 0x1p32;
}

}
