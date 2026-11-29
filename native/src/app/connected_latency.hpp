#pragma once

#include "ui/connected_model.hpp"

#include <SDL3/SDL.h>
#include <functional>

namespace waffle::connected {

class View;
class Session;

struct LatencyFixture {
    Second timelineEnd, stockBoundary, warmup;
    std::vector<Second> targets;
    unsigned intervalMs;
};

LatencyFixture readLatencyFixture(const std::string& path);
void runLatencyFixture(const LatencyFixture&, const std::string& report, SDL_Window*, SDL_Renderer*,
    View&, Session&, const std::function<void()>& draw);

}
