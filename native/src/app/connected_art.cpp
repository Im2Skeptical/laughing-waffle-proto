#include "connected_art.hpp"
#include "connected_crests.hpp"
#include "connected_art_manifest.hpp"
#include "sdl_rml_renderer.hpp"
#include "sdl_asset_file.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <memory>
#include <stb_image.h>

namespace waffle::connected {
namespace {

void premultiply(unsigned char* dst, const unsigned char* src)
{
    for (int channel = 0; channel < 3; ++channel)
        dst[channel] = static_cast<unsigned char>((src[channel] * src[3] + 127) / 255);
    dst[3] = src[3];
}

// The sheet contains portraits, two-cell buildings and panoramas. Pack them
// at one scale and let the card's cover crop frame the original composition.
// Replicate the outer pixel so linear filtering never borrows a neighbour.
struct CardShelf {
    int x{}, y{}, rowHeight{};

    SDL_Rect append(ArtworkPixels& atlas, const unsigned char* image, int stride, SDL_Rect source)
    {
        const auto scaled = [](int n) { return std::max(1, (n * 2 + 2) / 5); };
        const int w = scaled(source.w), h = scaled(source.h);
        if (x + w + 2 > atlas.width) {
            y += rowHeight;
            x = rowHeight = 0;
        }
        if (w + 2 > atlas.width || y + h + 2 > 4096)
            throw std::runtime_error("Card paintings exceed the mobile atlas");
        const SDL_Rect tile{x + 1, y + 1, w, h};
        x += w + 2;
        rowHeight = std::max(rowHeight, h + 2);
        atlas.height = y + rowHeight;
        atlas.rgba.resize(static_cast<std::size_t>(atlas.width) * atlas.height * 4);

        // Average a centred 2x2 sample in premultiplied space. Picking one
        // texel lost narrow strokes on windows, branches and distant figures.
        const auto sample = [](int i, int extent, int count) {
            return std::max(0, (2 * std::clamp(i, 0, count - 1) + 1) * extent / (2 * count) - 1);
        };
        for (int dy = -1; dy <= h; ++dy) {
            const int sy = source.y + sample(dy, source.h, h);
            const auto* row = image + (static_cast<std::size_t>(sy) * stride + source.x) * 4;
            auto* dest = atlas.rgba.data() + (static_cast<std::size_t>(tile.y + dy) * atlas.width + tile.x - 1) * 4;
            for (int dx = -1; dx <= w; ++dx, dest += 4) {
                const auto* a = row + sample(dx, source.w, w) * 4;
                const auto* b = a + (source.w > 1 ? 4 : 0);
                const auto* c = a + (source.h > 1 ? stride * 4 : 0);
                const auto* d = c + (b - a);
                for (int channel = 0; channel < 3; ++channel)
                    dest[channel] = static_cast<unsigned char>((a[channel] * a[3] + b[channel] * b[3] +
                        c[channel] * c[3] + d[channel] * d[3] + 510) / 1020);
                dest[3] = static_cast<unsigned char>((a[3] + b[3] + c[3] + d[3] + 2) / 4);
            }
        }
        return tile;
    }
};

Artwork buildArtwork(
#if WAFFLE_DEVELOPMENT
    const std::map<std::string, std::string, std::less<>>& current
#endif
)
{
    CardShelf shelf;
    constexpr std::array wheelArt{"solar-wheel", "moon-wheel", "birth", "food",
        "housing", "faith", "migration", "death", "lunar-bezel"};
    // A landscape Pixel draws the solar wheel at 384px. Keep the sheet's
    // 376px square wheels intact instead of compressing them to card tiles.
    // Pack the smaller phase glyphs and hub into a third square.
    constexpr int wheelEdge = 376, glyphEdge = wheelEdge / 3;
    static_assert(wheelArt.size() <= 2 + 3 * 3);
    const std::string directory = "images/sprite-sheets/";
    Artwork art;
    auto& cards = art.cards;
    auto& title = art.title;
    auto& calendar = art.calendar;
    cards.width = 2560;
    cards.rgba.reserve(static_cast<std::size_t>(cards.width) * 4096 * 4);
    calendar.width = 3 * wheelEdge;
    calendar.height = wheelEdge;
    calendar.rgba.resize(static_cast<std::size_t>(calendar.width) * calendar.height * 4);
    art.css = "<style>@spritesheet connectedCards { src: /connected-cards;";
#if WAFFLE_DEVELOPMENT
    int nextIndex = 0;
    for (const auto& [key, sprite] : current)
        if (sprite.starts_with("card")) nextIndex = std::max(nextIndex, std::stoi(sprite.substr(4)) + 1);
#endif
    for (const std::string name : {"full-map-content-prototype", "settlement-pieces-0",
                                    "settlement-pieces-1", "settlement-pieces-2", "full-map-chaos-dictator",
                                    "resource-language"}) {
        const bool wheel = name == "resource-language";
        const auto manifest = core::json::parse(readGameAsset(directory + name + ".json"));
        const auto encoded = readGameAsset(directory + name + ".png");
        int width{}, height{};
        const std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> image(stbi_load_from_memory(
            reinterpret_cast<const stbi_uc*>(encoded.data()), static_cast<int>(encoded.size()),
            &width, &height, nullptr, 4), stbi_image_free);
        if (!image) throw std::runtime_error("Could not decode " + name);
        for (const auto& row : artField(manifest, "frames").as_object()) {
            auto key = std::filesystem::path(row.key).stem().string();
            if (name == "full-map-chaos-dictator" && key.starts_with("chaos_")) key.erase(0, 6);
            const auto wheelSlot = wheel ? std::ranges::find(wheelArt, key) : wheelArt.end();
            if (wheel && wheelSlot == wheelArt.end()) continue;
            const auto& frame = artField(row.value, "frame");
            const auto coord = [&](std::string_view name) { return static_cast<int>(artField(frame, name).as_number()); };
            const auto sx = coord("x"), sy = coord("y"), sw = coord("w"), sh = coord("h");
            if (sx < 0 || sy < 0 || sw < 1 || sh < 1 || sx + sw > width || sy + sh > height ||
                artField(row.value, "rotated").as_bool() || artField(row.value, "trimmed").as_bool())
                throw std::runtime_error("Unsupported atlas frame " + row.key);
            if (key == "fm_frontierWatch") {
                title.width = sw;
                title.height = sh;
                title.rgba.resize(static_cast<std::size_t>(sw) * sh * 4);
                for (int dy = 0; dy < sh; ++dy) for (int dx = 0; dx < sw; ++dx) {
                    const auto* src = image.get() + (static_cast<std::size_t>(sy + dy) * width + sx + dx) * 4;
                    auto* dst = title.rgba.data() + (static_cast<std::size_t>(dy) * sw + dx) * 4;
                    premultiply(dst, src);
                }
            }
            SDL_Rect tile{};
            if (wheel) {
                const int slot = static_cast<int>(wheelSlot - wheelArt.begin());
                if (slot < 2) tile = {slot * wheelEdge, 0, wheelEdge, wheelEdge};
                else tile = {2 * wheelEdge + (slot - 2) % 3 * glyphEdge, (slot - 2) / 3 * glyphEdge, glyphEdge, glyphEdge};
                if (!art.calendarFrames.emplace(key, SDL_FRect{static_cast<float>(tile.x), static_cast<float>(tile.y),
                    static_cast<float>(tile.w), static_cast<float>(tile.h)}).second) continue;
            } else {
#if WAFFLE_DEVELOPMENT
                if (art.sprites.contains(key)) continue;
                const auto existing = current.find(key);
                const int index = existing == current.end() ? nextIndex++ : std::stoi(existing->second.substr(4));
#else
                const int index = static_cast<int>(art.sprites.size());
#endif
                const auto sprite = "card" + std::to_string(index);
                if (!art.sprites.emplace(key, sprite).second) continue;
                tile = shelf.append(cards, image.get(), width, {sx, sy, sw, sh});
                art.css += sprite + ": " + std::to_string(tile.x) + "px " + std::to_string(tile.y) + "px " +
                    std::to_string(tile.w) + "px " + std::to_string(tile.h) + "px;";
                continue;
            }
            for (int dy = 0; dy < tile.h; ++dy) {
                const auto fromY = sy + dy * sh / tile.h;
                for (int dx = 0; dx < tile.w; ++dx) {
                    const auto fromX = sx + dx * sw / tile.w;
                    const auto* src = image.get() + (static_cast<std::size_t>(fromY) * width + fromX) * 4;
                    auto* dst = calendar.rgba.data() +
                        (static_cast<std::size_t>(tile.y + dy) * calendar.width + tile.x + dx) * 4;
                    premultiply(dst, src);
                }
            }
        }
    }
    if (art.calendarFrames.size() != wheelArt.size()) throw std::runtime_error("The calendar atlas is missing wheel artwork");
    if (title.rgba.empty()) throw std::runtime_error("The card atlas is missing the Frontier Watch title artwork");
    art.crests = prepareCrestArtwork();
    const auto& resources = art.crests->atlas;
    const auto top = cards.height;
    if (resources.pixels.width > cards.width || top + resources.pixels.height > 4096)
        throw std::runtime_error("Resource symbols exceed the mobile atlas");
    cards.height += resources.pixels.height;
    cards.rgba.resize(static_cast<std::size_t>(cards.width) * cards.height * 4);
    for (int y = 0; y < resources.pixels.height; ++y) for (int x = 0; x < resources.pixels.width; ++x) {
        const auto* src = resources.pixels.at(x, y);
        auto* dst = cards.rgba.data() + (static_cast<std::size_t>(top + y) * cards.width + x) * 4;
        premultiply(dst, src);
    }
    for (const auto& [key, rect] : resources.frames) {
        const auto sprite = "resource-" + key;
        art.sprites.emplace("resource:" + key, sprite);
        art.css += sprite + ":";
        for (const auto value : {rect.x, top + rect.y, rect.w, rect.h})
            art.css += " " + std::to_string(value) + "px";
        art.css += ";";
    }
    art.css += "}</style>";
    return art;
}

}

Artwork prepareArtwork()
{
#if WAFFLE_DEVELOPMENT
    return buildArtwork({});
#else
    return buildArtwork();
#endif
}

#if WAFFLE_DEVELOPMENT
Artwork prepareReloadedArtwork(const std::map<std::string, std::string, std::less<>>& sprites)
{
    auto next = buildArtwork(sprites);
    for (const auto& [key, sprite] : sprites)
        if (!next.sprites.contains(key)) throw std::runtime_error("Atlas removed the active sprite " + key);
    return next;
}
#endif

void installArtworkTextures(SdlRmlRenderer& bridge, Artwork& art)
{
    bridge.SetPreparedAtlas({art.cards.width, art.cards.height}, std::move(art.cards.rgba));
    bridge.SetPreparedTitle({art.title.width, art.title.height}, std::move(art.title.rgba));
    bridge.SetPreparedCalendar({art.calendar.width, art.calendar.height}, std::move(art.calendar.rgba));
}

}
