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

Artwork buildArtwork(
#if WAFFLE_DEVELOPMENT
    const std::map<std::string, std::string, std::less<>>& current
#endif
)
{
    constexpr int columns = 16, tileWidth = 96, tileHeight = 128;
    constexpr std::array wheelArt{"solar-wheel", "moon-wheel", "birth", "food",
        "housing", "faith", "migration", "death", "lunar-bezel"};
    constexpr int wheelColumns = static_cast<int>(wheelArt.size());
    const std::string directory = "images/sprite-sheets/";
    Artwork art;
    auto& cards = art.cards;
    auto& title = art.title;
    auto& calendar = art.calendar;
    cards.width = columns * tileWidth;
    calendar.width = wheelColumns * tileWidth;
    calendar.height = tileHeight;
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
            if (wheel && std::ranges::find(wheelArt, key) == wheelArt.end()) continue;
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
            auto& target = wheel ? calendar : cards;
#if WAFFLE_DEVELOPMENT
            if (!wheel && art.sprites.contains(key)) continue;
            const auto existing = current.find(key);
            const int index = wheel ? static_cast<int>(art.calendarFrames.size()) :
                existing == current.end() ? nextIndex++ : std::stoi(existing->second.substr(4));
#else
            const int index = static_cast<int>(wheel ? art.calendarFrames.size() : art.sprites.size());
#endif
            const int targetColumns = wheel ? wheelColumns : columns;
            const int x = index % targetColumns * tileWidth, y = index / targetColumns * tileHeight;
            if (wheel) {
                if (!art.calendarFrames.emplace(key,
                    SDL_FRect{static_cast<float>(x), static_cast<float>(y), tileWidth, tileHeight}).second) continue;
            } else {
                const auto sprite = "card" + std::to_string(index);
                if (!art.sprites.emplace(key, sprite).second) continue;
                if (y >= cards.height) {
                    cards.height = y + tileHeight;
                    cards.rgba.resize(static_cast<std::size_t>(cards.width) * cards.height * 4);
                }
                art.css += sprite + ": " + std::to_string(x) + "px " + std::to_string(y) + "px " +
                    std::to_string(tileWidth) + "px " + std::to_string(tileHeight) + "px;";
            }
            for (int dy = 0; dy < tileHeight; ++dy) {
                const auto fromY = sy + dy * sh / tileHeight;
                for (int dx = 0; dx < tileWidth; ++dx) {
                    const auto fromX = sx + dx * sw / tileWidth;
                    const auto* src = image.get() + (static_cast<std::size_t>(fromY) * width + fromX) * 4;
                    auto* dst = target.rgba.data() + (static_cast<std::size_t>(y + dy) * target.width + x + dx) * 4;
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
