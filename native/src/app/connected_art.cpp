#include "connected_art.hpp"
#include "connected_art_manifest.hpp"
#include "connected_crests.hpp"
#include "connected_map_art.hpp"
#include "sdl_asset_file.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <memory>
#include <stb_image.h>

namespace waffle::connected {
namespace {
Artwork buildArtwork(
#if WAFFLE_DEVELOPMENT
    const std::map<std::string, std::string, std::less<>>& current
#endif
)
{
    constexpr int columns = 16, tileWidth = 96, tileHeight = 128;
    const std::string directory = WAFFLE_ART_ROOT "images/sprite-sheets/";
    Artwork art;
    art.width = columns * tileWidth;
    art.css = "<style>@spritesheet connectedCards { src: /connected-cards;";
    std::vector<unsigned char> titlePixels;
    int titleWidth{}, titleHeight{};
#if WAFFLE_DEVELOPMENT
    int nextIndex = 0;
    for (const auto& [key, sprite] : current)
        if (sprite.starts_with("card")) nextIndex = std::max(nextIndex, std::stoi(sprite.substr(4)) + 1);
#endif
    for (const std::string name : {"full-map-content-prototype", "settlement-pieces-0",
                                    "settlement-pieces-1", "settlement-pieces-2", "full-map-chaos-dictator",
                                    "resource-language"}) {
        const auto manifest = core::json::parse(readAsset((directory + name + ".json").c_str()));
        const auto encoded = readAsset((directory + name + ".png").c_str());
        int width{}, height{};
        const std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> image(stbi_load_from_memory(
            reinterpret_cast<const stbi_uc*>(encoded.data()), static_cast<int>(encoded.size()),
            &width, &height, nullptr, 4), stbi_image_free);
        if (!image) throw std::runtime_error("Could not decode " + name);
        for (const auto& row : artField(manifest, "frames").as_object()) {
            auto key = std::filesystem::path(row.key).stem().string();
            if (name == "full-map-chaos-dictator" && key.starts_with("chaos_")) key.erase(0, 6);
            constexpr std::array wheelArt{"solar-wheel", "moon-wheel", "birth", "food",
                "housing", "faith", "migration", "death"};
            if (name == "resource-language" && std::ranges::find(wheelArt, key) == wheelArt.end()) continue;
#if WAFFLE_DEVELOPMENT
            if (art.sprites.contains(key)) continue;
            const auto existing = current.find(key);
            const int index = existing == current.end() ? nextIndex++ : std::stoi(existing->second.substr(4));
#else
            const int index = static_cast<int>(art.sprites.size());
#endif
            const auto sprite = "card" + std::to_string(index);
            if (!art.sprites.emplace(key, sprite).second) continue;
            const int x = index % columns * tileWidth, y = index / columns * tileHeight;
            if (name == "resource-language")
                art.calendarFrames.emplace(key, SDL_FRect{static_cast<float>(x), static_cast<float>(y), tileWidth, tileHeight});
            if (y >= art.height) {
                art.height = y + tileHeight;
                art.rgba.resize(static_cast<std::size_t>(art.width) * art.height * 4);
            }
            const auto& frame = artField(row.value, "frame");
            const auto coord = [&](std::string_view name) { return static_cast<int>(artField(frame, name).as_number()); };
            const auto sx = coord("x"), sy = coord("y"), sw = coord("w"), sh = coord("h");
            if (sx < 0 || sy < 0 || sw < 1 || sh < 1 || sx + sw > width || sy + sh > height ||
                artField(row.value, "rotated").as_bool() || artField(row.value, "trimmed").as_bool())
                throw std::runtime_error("Unsupported atlas frame " + row.key);
            if (key == "fm_frontierWatch") {
                titleWidth = sw;
                titleHeight = sh;
                titlePixels.resize(static_cast<std::size_t>(sw) * sh * 4);
                for (int dy = 0; dy < sh; ++dy)
                    std::copy_n(image.get() + (static_cast<std::size_t>(sy + dy) * width + sx) * 4,
                        sw * 4, titlePixels.data() + static_cast<std::size_t>(dy) * sw * 4);
            }
            for (int dy = 0; dy < tileHeight; ++dy) {
                const auto fromY = sy + dy * sh / tileHeight;
                for (int dx = 0; dx < tileWidth; ++dx) {
                    const auto fromX = sx + dx * sw / tileWidth;
                    const auto* src = image.get() + (static_cast<std::size_t>(fromY) * width + fromX) * 4;
                    auto* dst = art.rgba.data() + (static_cast<std::size_t>(y + dy) * art.width + x + dx) * 4;
                    for (int channel = 0; channel < 3; ++channel)
                        dst[channel] = static_cast<unsigned char>((src[channel] * src[3] + 127) / 255);
                    dst[3] = src[3];
                }
            }
            art.css += sprite + ": " + std::to_string(x) + "px " + std::to_string(y) + "px " +
                std::to_string(tileWidth) + "px " + std::to_string(tileHeight) + "px;";
        }
    }
    if (titleWidth > 0 && titleWidth <= art.width) {
        const auto top = art.height;
        art.height += titleHeight;
        art.rgba.resize(static_cast<std::size_t>(art.width) * art.height * 4);
        for (int y = 0; y < titleHeight; ++y) {
            const auto* src = titlePixels.data() + static_cast<std::size_t>(y) * titleWidth * 4;
            auto* dst = art.rgba.data() + static_cast<std::size_t>(top + y) * art.width * 4;
            for (int x = 0; x < titleWidth; ++x) {
                for (int channel = 0; channel < 3; ++channel)
                    dst[x * 4 + channel] = static_cast<unsigned char>((src[x * 4 + channel] * src[x * 4 + 3] + 127) / 255);
                dst[x * 4 + 3] = src[x * 4 + 3];
            }
        }
        art.sprites.emplace("titleArtwork", "titleArtwork");
        art.css += "titleArtwork: 0px " + std::to_string(top) + "px " +
            std::to_string(titleWidth) + "px " + std::to_string(titleHeight) + "px;";
    }
    art.crests = prepareCrestArtwork();
    const auto& resources = art.crests->atlas;
    const auto top = art.height;
    art.height += resources.pixels.height;
    art.rgba.resize(static_cast<std::size_t>(art.width) * art.height * 4);
    for (int y = 0; y < resources.pixels.height; ++y) for (int x = 0; x < resources.pixels.width; ++x) {
        const auto* src = resources.pixels.at(x, y);
        auto* dst = art.rgba.data() + (static_cast<std::size_t>(top + y) * art.width + x) * 4;
        for (int channel = 0; channel < 3; ++channel)
            dst[channel] = static_cast<unsigned char>((src[channel] * src[3] + 127) / 255);
        dst[3] = src[3];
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
    art.map = prepareMapArtwork();
    return art;
}
}

Artwork prepareArtwork() { return buildArtwork(
#if WAFFLE_DEVELOPMENT
    {}
#endif
); }

#if WAFFLE_DEVELOPMENT
Artwork prepareReloadedArtwork(const std::map<std::string, std::string, std::less<>>& sprites)
{
    auto next = buildArtwork(sprites);
    for (const auto& [key, sprite] : sprites)
        if (!next.sprites.contains(key)) throw std::runtime_error("Atlas removed the active sprite " + key);
    return next;
}
#endif

}
