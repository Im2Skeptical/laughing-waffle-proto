#include "connected_latency.hpp"

#include "connected_view.hpp"
#include "core/json.hpp"
#include "demo_benchmark.hpp"
#include "sdl_asset_file.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>

namespace waffle::connected {
namespace {

using core::json::Value;

void require(bool condition, std::string_view message)
{
    if (!condition) throw std::runtime_error(std::string(message));
}

Second integer(const Value& field)
{
    const double value = field.as_number();
    require(value >= 0 && value <= 32000 && std::floor(value) == value, "Invalid fixture number");
    return static_cast<Second>(value);
}

const Value& field(const Value& data, std::string_view key)
{
    const auto* value = data.find(key);
    require(value != nullptr, "Missing fixture field: " + std::string(key));
    return *value;
}

Value number(double value) { return Value(value); }

double milliseconds(Uint64 first, Uint64 last) { return static_cast<double>(last - first) / 1e6; }

struct Pointer {
    SDL_Renderer* renderer;
    SDL_WindowID window;
    View& view;

    SDL_Event at(Second target, Uint32 type) const
    {
        const auto plot = view.plot();
        const auto x = plot.x + plot.w * static_cast<float>(view.graphWindow().fraction(target));
        float windowX{}, windowY{};
        require(SDL_RenderCoordinatesToWindow(renderer, x, plot.y + plot.h / 2, &windowX, &windowY), SDL_GetError());
        SDL_Event event{};
        event.type = type;
        if (type == SDL_EVENT_MOUSE_MOTION) {
            event.motion.windowID = window;
            event.motion.which = SDL_PEN_MOUSEID - 1; // Fixture-only mouse ID.
            event.motion.state = SDL_BUTTON_LMASK;
            event.motion.x = windowX;
            event.motion.y = windowY;
        } else {
            event.button.windowID = window;
            event.button.button = SDL_BUTTON_LEFT;
            event.button.down = type == SDL_EVENT_MOUSE_BUTTON_DOWN;
            event.button.x = windowX;
            event.button.y = windowY;
        }
        return event;
    }
};

}

LatencyFixture readLatencyFixture(const std::string& path)
{
    const auto data = core::json::parse(waffle::readAsset(path.c_str()));
    require(integer(field(data, "format")) == 1, "Unsupported input latency fixture");
    LatencyFixture fixture{integer(field(data, "timelineEnd")), integer(field(data, "stockBoundary")),
        integer(field(data, "warmup")), {}, static_cast<unsigned>(integer(field(data, "intervalMs")))};
    auto previous = fixture.warmup;
    for (const auto& entry : field(data, "targets").as_array()) {
        const auto target = integer(entry);
        require(target > 0 && target < fixture.timelineEnd && target != previous, "Invalid scrub target");
        fixture.targets.push_back(target);
        previous = target;
    }
    require(fixture.warmup > 0 && fixture.warmup < fixture.timelineEnd && fixture.intervalMs >= 100 &&
        std::ranges::find(fixture.targets, fixture.stockBoundary) != fixture.targets.end(), "Incomplete latency fixture");
    return fixture;
}

void runLatencyFixture(const LatencyFixture& fixture, const std::string& report, SDL_Window* window,
    SDL_Renderer* renderer, View& view, Session& session, const std::function<void()>& draw)
{
    const auto present = [&] { require(SDL_RenderPresent(renderer), SDL_GetError()); };
    const auto render = [&] { draw(); present(); };
    const auto readyBy = SDL_GetTicks() + 90000;
    while (session.opening() || !session.chart().through || !view.terrainReady() ||
        session.chart().through != session.coverage()->publishedThrough ||
        session.coverage()->completion == timegraph::Completion::running) {
        require(SDL_GetTicks() < readyBy && session.error().empty(), "Atlas or forecast did not settle: " + session.error());
        SDL_PumpEvents();
        SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
        render();
    }
    require(session.liveSnapshot()->second == 0 && session.actionCount() == 0, "Fixture is not an opening");
    require(session.chart().through == fixture.timelineEnd &&
        session.coverage()->completion == timegraph::Completion::terminal, "Native timeline ended at another second");
    const auto lower = view.graphWindow().first;
    const auto upper = view.graphWindow().last;
    require(lower == 0 && upper == fixture.timelineEnd, "Native plot span differs from the fixture timeline");
    const auto windowID = SDL_GetWindowID(window);
    const Pointer pointer{renderer, windowID, view};
    view.input(pointer.at(fixture.warmup, SDL_EVENT_MOUSE_BUTTON_DOWN));
    const auto warmed = [&] { return session.previewReady() && session.displayed()->second == fixture.warmup; };
    while (!warmed()) {
        require(SDL_GetTicks() < readyBy, "Native graph drag did not start");
        render();
    }

    Value::Array samples, pacing;
    Uint64 next = SDL_GetTicksNS() + 1000000000, lastPresent = 0;
    unsigned frames = 0;
    for (const auto target : fixture.targets) {
        Uint64 input = 0;
        unsigned framesToVisible = 0;
        const auto deadline = next + 5000000000;
        while (true) {
            const auto now = SDL_GetTicksNS();
            if (now >= deadline) throw std::runtime_error("Native scrub failed at second " + std::to_string(target));
            if (!input && now >= next) {
                auto event = pointer.at(target, SDL_EVENT_MOUSE_MOTION);
                event.common.timestamp = SDL_GetTicksNS();
                require(SDL_PushEvent(&event), SDL_GetError());
            }
            SDL_Event event;
            while (SDL_PollEvent(&event)) {
                require(event.type != SDL_EVENT_QUIT && event.type != SDL_EVENT_WINDOW_CLOSE_REQUESTED,
                    "Native fixture window was closed");
                if (event.type == SDL_EVENT_MOUSE_MOTION && event.motion.which == SDL_PEN_MOUSEID - 1) {
                    input = event.common.timestamp;
                    require(view.input(event) && session.requested() == target,
                        "Native pointer did not request second " + std::to_string(target));
                }
            }
            draw();
            const auto submit = SDL_GetTicksNS();
            present();
            const auto end = SDL_GetTicksNS();
            if (lastPresent) pacing.push_back(number(milliseconds(lastPresent, end)));
            lastPresent = end;
            ++frames;
            if (input) ++framesToVisible;
            if (!input || !session.previewReady() || session.displayed()->second != target) continue;
            samples.emplace_back(Value::Object{
                {"second", number(static_cast<double>(target))}, {"frames", number(framesToVisible)},
                {"ms", number(milliseconds(input, end))}, {"submitMs", number(milliseconds(input, submit))},
                {"visibleFrame", number(frames)}});
            next = input + static_cast<Uint64>(fixture.intervalMs) * 1000000;
            break;
        }
    }
    view.input(pointer.at(fixture.targets.back(), SDL_EVENT_MOUSE_BUTTON_UP));
    require(session.liveSnapshot()->second == 0 && session.actionCount() == 0, "Native scrub changed the opening timeline");

    int width{}, height{}, outputWidth{}, outputHeight{}, vsync{};
    require(SDL_GetWindowSize(window, &width, &height) && SDL_GetRenderOutputSize(renderer, &outputWidth, &outputHeight) &&
        SDL_GetRenderVSync(renderer, &vsync), SDL_GetError());
    const auto* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window));
    auto memory = waffle::ReadDemoMetrics(renderer);
#if defined(__ANDROID__)
    std::ifstream status("/proc/self/status");
    std::string key, rest;
    while (status >> key) {
        if (key == "VmRSS:") {
            Uint64 kib{};
            if (status >> kib) memory.working_set = kib * 1024;
            break;
        }
        std::getline(status, rest);
    }
#endif
    const auto* backend = SDL_GetRendererName(renderer);
    const auto json = core::json::stringify(Value(Value::Object{
        {"samples", Value(std::move(samples))}, {"pacingMs", Value(std::move(pacing))},
        {"timelineEnd", number(static_cast<double>(fixture.timelineEnd))}, {"vsync", number(vsync)},
        {"width", number(width)}, {"height", number(height)},
        {"outputWidth", number(outputWidth)}, {"outputHeight", number(outputHeight)},
        {"refreshHz", number(mode ? mode->refresh_rate : 0)}, {"backend", Value(backend ? backend : "")},
        {"workingSetBytes", number(static_cast<double>(memory.working_set.value_or(0)))},
        {"privateBytes", number(static_cast<double>(memory.private_bytes.value_or(0)))}})) + "\n";
    require(SDL_SaveFile(report.c_str(), json.data(), json.size()), SDL_GetError());
}

}
