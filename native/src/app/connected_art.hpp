#pragma once

#include <SDL3/SDL_rect.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

class SdlRmlRenderer;

namespace waffle::connected {

struct CrestArtwork;

struct ArtworkPixels {
    std::vector<unsigned char> rgba;
    int width{}, height{};
};

struct Artwork {
    std::string css;
    std::map<std::string, std::string, std::less<>> sprites;
    std::map<std::string, SDL_FRect, std::less<>> calendarFrames;
    ArtworkPixels cards, title, calendar;
    std::shared_ptr<const CrestArtwork> crests;
};

Artwork prepareArtwork();
void installArtworkTextures(SdlRmlRenderer& bridge, Artwork& art);
#if WAFFLE_DEVELOPMENT
Artwork prepareReloadedArtwork(const std::map<std::string, std::string, std::less<>>& sprites);
#endif

}
