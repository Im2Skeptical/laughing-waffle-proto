#pragma once

#include <SDL3/SDL_rect.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace waffle::connected {

struct MapArtwork;
struct CrestArtwork;

struct Artwork {
    std::string css;
    std::map<std::string, std::string, std::less<>> sprites;
    std::map<std::string, SDL_FRect, std::less<>> calendarFrames;
    std::vector<unsigned char> rgba;
    int width{}, height{};
    std::shared_ptr<const MapArtwork> map;
    std::shared_ptr<const CrestArtwork> crests;
};

Artwork prepareArtwork();
#if WAFFLE_DEVELOPMENT
Artwork prepareReloadedArtwork(const std::map<std::string, std::string, std::less<>>& sprites);
#endif

}
