#if !defined(__ANDROID__)
#define SDL_MAIN_HANDLED
#endif
#include <SDL3/SDL_main.h>

#include "connected_smoke.hpp"
#include "connected_latency.hpp"
#include "connected_layout.hpp"
#include "connected_stone.hpp"
#include "connected_view.hpp"
#include "demo_benchmark.hpp"
#include "diagnostics.hpp"
#include "frame_stats.hpp"
#include "game_build_info.hpp"
#include "sdl_asset_file.hpp"
#include "sdl_rml_renderer.hpp"

#if WAFFLE_DEV_CASES
#include "connected_cases.hpp"
#if defined(__ANDROID__)
#include "connected_android_cases.hpp"
#endif
#endif

#include <charconv>
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <memory>
#include <sstream>
#include <stdexcept>

namespace {

using namespace waffle::connected;
using waffle::core::json::Value;

struct Options {
    Launch launch;
    bool smoke{}, interactionSmoke{}, settlementSmoke{}, crestSmoke{}, runSmoke{}, direct{}, record{}, noMapEffects{};
    bool researchSmoke{}, timeInspectionSmoke{}, shellSmoke{}, shellPreferences{}, chaosSmoke{}, atlasStudy{}, benchmarkReduced{};
    bool fitSmoke{}, profileNewGameSmoke{};
    std::optional<waffle::NewGameRuleset> newGameRuleset;
    std::filesystem::path lifeShop, vassalFixture, territoryFixture;
    unsigned frames{};
    int width = 1120, height = 640;
    const layout::PhonePreset* phonePreset{};
    std::string capture, report, startupProfile, benchmarkDiagnostics;
    std::string latencyFixture, latencyReport;
    std::filesystem::path saveSmokeDirectory;
#if WAFFLE_DEV_CASES
    std::string casePath, casePanel, caseRegion, caseNode, caseTab, caseLabel, caseNote;
    std::filesystem::path exportCase, starterCases, cardRulesJson;
    std::optional<Second> caseSecond;
    bool caseCheck{}, caseToolsSmoke{};
#endif
#if WAFFLE_DEVELOPMENT
    bool reloadSmoke{};
    bool forceStartupCrash{};
#endif
};

template<class T>
bool parseNumber(std::string_view text, T& value)
{
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    return result.ec == std::errc{} && result.ptr == text.data() + text.size();
}

bool parse(int argc, char** argv, Options& options)
{
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--smoke") options.smoke = true;
        else if (arg == "--profile-new-game-smoke") options.profileNewGameSmoke = true;
        else if (arg == "--new-game-ruleset" && i + 1 < argc) {
            options.newGameRuleset = waffle::parseNewGameRuleset(argv[++i]);
            if (!options.newGameRuleset) return false;
        }
#if WAFFLE_DEVELOPMENT
        else if (arg == "--reload-smoke") options.reloadSmoke = true;
        else if (arg == "--force-startup-crash") options.forceStartupCrash = true;
#endif
#if WAFFLE_DEV_CASES
        else if (arg == "--regional-stages") options.launch.regionalStages = true;
        else if (arg == "--case" && i + 1 < argc) options.casePath = argv[++i];
        else if (arg == "--export-case" && i + 1 < argc) options.exportCase = std::filesystem::u8path(argv[++i]);
        else if (arg == "--make-starter-cases" && i + 1 < argc) options.starterCases = std::filesystem::u8path(argv[++i]);
        else if (arg == "--case-check") options.caseCheck = true;
        else if (arg == "--card-rules-json" && i + 1 < argc) options.cardRulesJson = std::filesystem::u8path(argv[++i]);
        else if (arg == "--case-tools-smoke") options.caseToolsSmoke = true;
        else if (arg == "--case-panel" && i + 1 < argc) options.casePanel = argv[++i];
        else if (arg == "--case-region" && i + 1 < argc) options.caseRegion = argv[++i];
        else if (arg == "--case-node" && i + 1 < argc) options.caseNode = argv[++i];
        else if (arg == "--case-tab" && i + 1 < argc) options.caseTab = argv[++i];
        else if (arg == "--case-label" && i + 1 < argc) options.caseLabel = argv[++i];
        else if (arg == "--case-note" && i + 1 < argc) options.caseNote = argv[++i];
        else if (arg == "--case-second" && i + 1 < argc) {
            if (!parseNumber(argv[++i], options.caseSecond.emplace())) return false;
        }
#endif
        else if (arg == "--no-map-effects") options.noMapEffects = true;
        else if (arg == "--bench-reduced-motion") options.benchmarkReduced = true;
        else if (arg == "--atlas-study") options.atlasStudy = true;
        else if (arg == "--interaction-smoke") options.interactionSmoke = true;
        else if (arg == "--shell-smoke") options.shellSmoke = true;
        else if (arg == "--shell-preferences") options.shellPreferences = true;
        else if (arg == "--record") options.record = true;
        else if (arg == "--settlement-smoke") options.settlementSmoke = true;
        else if (arg == "--chaos-smoke") options.chaosSmoke = true;
        else if (arg == "--research-smoke") options.researchSmoke = true;
        else if (arg == "--crest-smoke") options.crestSmoke = true;
        else if (arg == "--run-smoke") options.runSmoke = true;
        else if (arg == "--fit-smoke") options.fitSmoke = true;
        else if (arg == "--time-inspection-smoke") options.timeInspectionSmoke = true;
        else if (arg == "--territory-smoke" && i + 1 < argc) options.territoryFixture = std::filesystem::u8path(argv[++i]);
        else if (arg == "--life-smoke" && i + 1 < argc) options.lifeShop = std::filesystem::u8path(argv[++i]);
        else if (arg == "--vassal-smoke" && i + 1 < argc) options.vassalFixture = std::filesystem::u8path(argv[++i]);
        else if (arg == "--device" && i + 1 < argc) {
            const auto preset = std::ranges::find(layout::phonePresets, argv[++i], &layout::PhonePreset::name);
            if (preset == layout::phonePresets.end()) return false;
            options.width = preset->width;
            options.height = preset->height;
            options.phonePreset = &*preset;
        }
        else if (arg == "--size" && i + 2 < argc) {
            if (!parseNumber(argv[++i], options.width) || !parseNumber(argv[++i], options.height) ||
                options.width < 640 || options.height < 360) return false;
        } else if (arg == "--save-smoke" && i + 1 < argc) options.saveSmokeDirectory = std::filesystem::u8path(argv[++i]);
        else if (arg == "--long-benchmark") options.launch.longBenchmark = true;
        else if (arg == "--seed" && i + 1 < argc) {
            if (!parseNumber(argv[++i], options.launch.seed)) return false;
            options.direct = true;
        } else if (arg == "--load" && i + 1 < argc) {
            options.launch.save = std::filesystem::u8path(argv[++i]);
            options.direct = true;
        } else if (arg == "--capture" && i + 1 < argc) {
            options.capture = argv[++i];
        } else if (arg == "--profile-startup" && i + 1 < argc) {
            options.startupProfile = argv[++i];
        } else if (arg == "--input-latency" && i + 2 < argc) {
            options.latencyFixture = argv[++i];
            options.latencyReport = argv[++i];
        } else if (arg == "--bench-copy-diagnostics" && i + 1 < argc) {
            options.benchmarkDiagnostics = argv[++i];
        } else if (arg == "--bench" && i + 1 < argc) {
            if (!parseNumber(argv[++i], options.frames) || !options.frames) return false;
            if (i + 1 < argc && !std::string_view(argv[i + 1]).starts_with("--")) options.report = argv[++i];
        } else return false;
    }
    return (!options.fitSmoke || !options.frames) &&
        !(options.frames && (options.smoke || options.interactionSmoke || options.shellSmoke || options.shellPreferences || options.profileNewGameSmoke ||
        options.settlementSmoke || options.researchSmoke || options.crestSmoke || options.runSmoke ||
        options.timeInspectionSmoke || options.chaosSmoke || !options.lifeShop.empty() || !options.territoryFixture.empty() || !options.capture.empty())) &&
#if WAFFLE_DEVELOPMENT
        (!options.forceStartupCrash || argc == 2) &&
        (!options.reloadSmoke || (!options.frames && !options.smoke && options.capture.empty() &&
            options.launch.save.empty() && options.startupProfile.empty())) &&
#endif
        (!options.shellPreferences || !options.capture.empty()) &&
        (!options.timeInspectionSmoke || !options.launch.save.empty()) &&
        (!options.record || (options.interactionSmoke && !options.capture.empty())) &&
        (!options.launch.longBenchmark || (options.frames && options.launch.save.empty())) &&
        (options.benchmarkDiagnostics.empty() || (options.frames && options.launch.longBenchmark)) &&
        (!options.noMapEffects || options.frames) &&
        (!options.benchmarkReduced || options.frames) &&
        (!options.atlasStudy || !options.capture.empty()) &&
        (options.startupProfile.empty() || (!options.frames && !options.smoke && !options.interactionSmoke &&
            !options.shellSmoke && !options.shellPreferences && !options.profileNewGameSmoke && !options.settlementSmoke && !options.researchSmoke &&
            !options.crestSmoke && !options.runSmoke && !options.timeInspectionSmoke && !options.chaosSmoke &&
            options.capture.empty() && options.saveSmokeDirectory.empty() && options.launch.save.empty() &&
            options.lifeShop.empty() && options.vassalFixture.empty() && options.territoryFixture.empty()));
}

bool scripted(const Options& options, bool includeFit = true)
{
    return (includeFit && options.fitSmoke) || options.interactionSmoke || options.settlementSmoke || options.researchSmoke || options.crestSmoke ||
        options.runSmoke || options.timeInspectionSmoke || options.shellSmoke || options.shellPreferences || options.profileNewGameSmoke ||
#if WAFFLE_DEV_CASES
        options.caseToolsSmoke ||
#endif
#if WAFFLE_DEVELOPMENT
        options.reloadSmoke ||
#endif
        options.chaosSmoke || !options.lifeShop.empty() || !options.vassalFixture.empty() || !options.territoryFixture.empty();
}

#if WAFFLE_DEV_CASES
void check(bool ok, std::string error);

bool hasCaseOptions(const Options& options)
{
    return !options.casePath.empty() || !options.exportCase.empty() || !options.starterCases.empty();
}

bool validCaseOptions(const Options& options)
{
    const int modes = static_cast<int>(!options.casePath.empty()) + static_cast<int>(!options.exportCase.empty()) +
        static_cast<int>(!options.starterCases.empty());
    const bool exporting = !options.exportCase.empty();
    const bool opening = !options.casePath.empty();
    const bool metadata = options.caseSecond || !options.casePanel.empty() || !options.caseRegion.empty() ||
        !options.caseNode.empty() || !options.caseTab.empty() || !options.caseLabel.empty() || !options.caseNote.empty();
    return modes <= 1 && (!metadata || exporting) && (!options.caseCheck || opening) &&
        (!modes || (!options.smoke && !scripted(options, false) && (!options.fitSmoke || options.caseCheck) &&
            !options.frames && options.saveSmokeDirectory.empty() &&
            options.latencyFixture.empty() && options.startupProfile.empty() && (!options.direct || exporting) &&
            (options.capture.empty() || options.caseCheck)));
}

// Writes every gamepiece's rules reading for card-rules-parity.mjs.
void writeCardRules(const Options& options)
{
    Session session;
    session.open(options.launch);
    waitFor(session, [&] { return !session.opening(); }, {});
    const auto quote = [](std::string_view text) {
        std::string out = "\"";
        for (const char c : text) {
            if (c == '"' || c == '\\') { out += '\\'; out += c; }
            else if (c == '\n') out += "\\n";
            else out += c;
        }
        return out + "\"";
    };
    std::string json = "{";
    bool first = true;
    for (const auto& id : session.gamepieceIds()) {
        const auto rules = session.cardRules(id);
        if (!rules) continue;
        json += std::string(first ? "" : ",") + "\n" + quote(id) + ":{\"type\":" + quote(rules->type) +
            ",\"classLabel\":" + quote(rules->classLabel) + ",\"trigger\":" + quote(rules->trigger) +
            ",\"flavour\":" + quote(rules->flavour) + ",\"effects\":[";
        for (std::size_t i = 0; i < rules->effects.size(); ++i)
            json += std::string(i ? "," : "") + "[" + quote(rules->effects[i].timing) + "," + quote(rules->effects[i].fullText()) + "]";
        json += "],\"requirements\":[";
        for (std::size_t i = 0; i < rules->requirements.size(); ++i) json += std::string(i ? "," : "") + quote(rules->requirements[i]);
        json += "],\"mechanics\":[";
        for (std::size_t i = 0; i < rules->mechanics.size(); ++i) json += std::string(i ? "," : "") + quote(rules->mechanics[i].name);
        json += "]}";
        first = false;
    }
    json += "\n}\n";
    check(SDL_SaveFile(options.cardRulesJson.string().c_str(), json.data(), json.size()), SDL_GetError());
    std::printf("Card rules written for %zu gamepieces\n", session.gamepieceIds().size());
}

void exportCaseFromLaunch(const Options& options)
{
    Session session;
    session.open(options.launch);
    waitFor(session, [&] { return !session.opening(); }, {});
    if (options.caseSecond && *options.caseSecond != session.liveSnapshot()->second) {
        const auto second = *options.caseSecond;
        waitFor(session, [&] {
            const auto coverage = session.coverage();
            return (session.chart().through && *session.chart().through >= second) ||
                (coverage && coverage->completion != waffle::timegraph::Completion::running);
        }, {});
        check(session.scrub(second) && session.requested() == second, "The case second is outside the available timeline");
        waitFor(session, [&] { return session.previewReady(); }, {});
    }
    CaseIntent intent;
    if (!options.casePanel.empty()) intent.panel = parseCasePanel(options.casePanel);
    intent.region = options.caseRegion;
    intent.node = options.caseNode;
    intent.tab = options.caseTab;
    const auto& displayed = *session.displayed();
    const auto life = session.lifeMap(true);
    if (intent.panel == CasePanel::settlement || intent.panel == CasePanel::settlementAdvance ||
        intent.panel == CasePanel::regionalAdvance) {
        if (intent.region.empty()) intent.region = displayed.capital;
        if (intent.panel == CasePanel::settlement && intent.tab.empty()) intent.tab = "overview";
    }
    if (intent.panel == CasePanel::lifeDecision && intent.node.empty()) intent.node = life.current;
    const auto region = std::ranges::find(displayed.regions, intent.region, &Region::id);
    if (region != displayed.regions.end()) intent.site = region->siteId;
    validateCaseIntent(intent, displayed, life);
    auto label = options.caseLabel.empty() ? std::string(casePanelName(intent.panel)) : options.caseLabel;
    writeCase(options.exportCase, {std::move(label), options.caseNote, std::move(intent), session.caseSnapshot()});
    std::printf("Case exported at second %llu\n", static_cast<unsigned long long>(displayed.second));
}
#endif

bool automated(const Options& options)
{
    return options.smoke || !options.capture.empty() || scripted(options) || options.frames ||
#if WAFFLE_DEV_CASES
        options.caseCheck ||
#endif
        !options.startupProfile.empty() || !options.latencyFixture.empty();
}

struct Graphics {
    SDL_Window* window{};
    SDL_Renderer* renderer{};
    std::unique_ptr<SdlRmlRenderer> bridge;
    bool initialized{};
    ~Graphics()
    {
        if (initialized) Rml::Shutdown();
        bridge.reset();
        if (renderer) SDL_DestroyRenderer(renderer);
        if (window) SDL_DestroyWindow(window);
        SDL_Quit();
    }
};

struct TemporarySaves {
    std::filesystem::path directory;
    ~TemporarySaves()
    {
        if (directory.empty()) return;
        const SaveSlots store(directory);
        std::error_code ignored;
        for (const auto slot : slots) std::filesystem::remove(store.path(slot), ignored);
        std::filesystem::remove(directory, ignored);
    }
};

struct System final : Rml::SystemInterface {
    explicit System(Diagnostics& diagnostics) : diagnostics(diagnostics) {}
    SDL_Window* window{};
    waffle::DemoClock clock;
    Diagnostics& diagnostics;
    bool loggedUiWarning{}, loggedUiError{};
    double GetElapsedTime() override { return clock.GetElapsedTime(); }
    bool LogMessage(Rml::Log::Type type, const Rml::String& message) override
    {
        if (type == Rml::Log::LT_WARNING && !loggedUiWarning) {
            loggedUiWarning = true;
            diagnostics.warning("RmlUi reported a warning");
        } else if (type == Rml::Log::LT_ERROR || type == Rml::Log::LT_ASSERT) {
            clock.last_error = message;
            if (!loggedUiError) {
                loggedUiError = true;
                diagnostics.error("RmlUi reported an error");
            }
        }
#if !defined(__ANDROID__)
        // Console only: RCSS and markup warnings are how live reload reports
        // mistakes. The diagnostics log above keeps its details withheld.
        if (type <= Rml::Log::LT_WARNING) std::fprintf(stderr, "rml: %s\n", message.c_str());
#endif
        return true;
    }
    void ActivateKeyboard(Rml::Vector2f, float) override
    {
        if (!window || SDL_TextInputActive(window)) return;
        const auto props = SDL_CreateProperties();
        SDL_SetNumberProperty(props, SDL_PROP_TEXTINPUT_TYPE_NUMBER, SDL_TEXTINPUT_TYPE_NUMBER);
        SDL_StartTextInputWithProperties(window, props);
        SDL_DestroyProperties(props);
    }
    void DeactivateKeyboard() override
    {
        if (window) SDL_StopTextInput(window);
    }
};

void check(bool ok, std::string error)
{
    if (!ok) throw std::runtime_error(error);
}

double elapsed(Uint64 start, Uint64 end = SDL_GetTicksNS())
{
    return static_cast<double>(end - start) / 1e6;
}

class Lifecycle {
public:
    Lifecycle(Session& session, Shell& shell, View& view, SdlRmlRenderer& renderer, Diagnostics& diagnostics)
        : session_(session), shell_(shell), view_(view), renderer_(renderer), diagnostics_(diagnostics)
    {
        check(SDL_AddEventWatch(watch, this), SDL_GetError());
    }
    ~Lifecycle() { SDL_RemoveEventWatch(watch, this); }

    void suspend()
    {
        if (session_.suspended()) return;
        diagnostics_.event("Entering background");
        const auto start = SDL_GetTicksNS();
        view_.silenceTimeline();
        session_.suspend();
        view_.cancelInput();
        view_.releaseTerrain();
        Rml::ReleaseTextures(&renderer_);
        const bool written = shell_.autosave();
        if (const auto* live = session_.liveSnapshot()) {
            SDL_Log("N04E pause second=%llu autosave=%d textures=%llu work_ms=%.3f",
                static_cast<unsigned long long>(live->second), written,
                static_cast<unsigned long long>(renderer_.texture_bytes()), elapsed(start));
        }
        resumeStart_ = 0;
        background_ = true;
    }

    void foreground()
    {
        if (!background_) return;
        diagnostics_.event("Entered foreground");
        resumeStart_ = SDL_GetTicksNS();
        background_ = false;
    }

    void update()
    {
        if (!background_ && session_.suspended()) {
            view_.syncWindow();
            session_.resume();
            view_.recoverDisplay("The game resumed after a display interruption.");
        }
    }

    void focusLost()
    {
        if (!background_ && !shell_.choosingFile())
            view_.recoverDisplay("The game paused when the window lost focus.");
    }

    void resetDisplay()
    {
        view_.releaseTerrain();
        Rml::ReleaseTextures(&renderer_);
        renderer_.ClearError();
        view_.recoverDisplay("The graphics device was recovered.");
    }

    void presented()
    {
        if (resumeStart_ && !session_.opening() && session_.liveSnapshot()) {
            SDL_Log("N04E resume second=%llu generation=%llu first_present_ms=%.3f",
                static_cast<unsigned long long>(session_.liveSnapshot()->second),
                static_cast<unsigned long long>(session_.generation()), elapsed(resumeStart_));
            resumeStart_ = 0;
        }
    }

    bool background() const { return background_; }

private:
    static bool SDLCALL watch(void* user, SDL_Event* event)
    {
        // SDL's Android lifecycle watcher runs on the SDL event-pump thread,
        // before SDL backs up the EGL context. These events are not queued.
        auto& self = *static_cast<Lifecycle*>(user);
        if (event->type == SDL_EVENT_WILL_ENTER_BACKGROUND) self.suspend();
        else if (event->type == SDL_EVENT_DID_ENTER_FOREGROUND) self.foreground();
        return true;
    }

    Session& session_;
    Shell& shell_;
    View& view_;
    SdlRmlRenderer& renderer_;
    Diagnostics& diagnostics_;
    Uint64 resumeStart_{};
    bool background_{};
};

Value stats(const std::vector<double>& samples)
{
    if (samples.empty()) return {};
    const auto data = waffle::SummarizeFrameTimes(samples);
    return Value(Value::Object{{"p50", Value(data.p50)}, {"p95", Value(data.p95)},
        {"p99", Value(data.p99)}, {"max", Value(data.max)}});
}

void paint(View& view, waffle::DemoClock& clock, Uint64 start)
{
    clock.seconds = elapsed(start) / 1000;
    view.prepareFrame();
    view.drawFrame();
}

void benchmark(SDL_Renderer* renderer, SdlRmlRenderer& bridge, View& view, Session& session, Selection& selection, Shell& shell,
    waffle::DemoClock& clock, const Options& options, double startup, Uint64 start)
{
    const auto present = [&] {
#if defined(__ANDROID__)
        SDL_PumpEvents();
#endif
        paint(view, clock, start);
        check(SDL_RenderPresent(renderer), SDL_GetError());
    };
    waitFor(session, [&] { return !session.opening(); }, [&](const char*) { present(); });
    const double ready = elapsed(start);
    preparePracticeShop(session, selection, [&](const char*) { present(); });

    // Exercise the same graph pointer path once before timing the replacement.
    waitFor(session, [&] {
        return session.chart().through && *session.chart().through > session.liveSnapshot()->second + 3;
    }, [&](const char*) { present(); });
    present();
    const auto warm = view.plot();
    view.scrubAt(warm.x + warm.w * .75f);
    waitFor(session, [&] { return session.previewReady(); }, [&](const char*) { present(); });
    session.live();
    // Cold terrain preparation is reported separately from loaded scrubs.
    waitFor(session, [&] {
        const auto coverage = session.coverage();
        return coverage && coverage->completion != waffle::timegraph::Completion::running &&
            session.chart().through == coverage->publishedThrough && view.terrainReady();
    }, [&](const char*) { present(); });
    selection.stage(session.displayed(), 1);
    check(session.reorder(selection.region, *selection.card, *selection.destination), "Could not start benchmark Practice action");
    selection.destination.reset();
    selection.card.reset();

    std::vector<double> frames, renders, summaries, decimations, restoreRender, visible, scrubFrames, loadedMapDraw;
    std::vector<double> loadedVisible, loadedFrames, settlementModel, crestModel;
    std::vector<Second> targets;
    Value::Array missedScrubs;
    std::optional<Uint64> input;
    std::optional<double> diagnosticsRequestMs;
    bool inputLoaded = false, readyAfterMiss = false;
    unsigned inputFrame{}, frame{};
    Uint64 available{}, complete{};
    Second lastTarget = 0;
    const auto generation = session.generation();
    const auto forecastStarted = SDL_GetTicksNS();
    const auto terrainReadyAtStart = view.terrainReady();
    view.measureMapDraw();
    for (; frame < options.frames; ++frame) {
        const auto frameStart = SDL_GetTicksNS();
        const auto coverage = session.coverage();
        const bool loaded = !session.busy() && coverage && coverage->generation != generation;
        const bool forecasting = loaded && coverage->completion == waffle::timegraph::Completion::running;
        if (forecasting && !options.benchmarkDiagnostics.empty() && !diagnosticsRequestMs) {
            const auto beforeCopy = SDL_GetTicksNS();
            shell.copyDiagnostics();
            diagnosticsRequestMs = elapsed(beforeCopy);
        }
        if (loaded && !available) available = frameStart;
        if (loaded && !forecasting && !complete) complete = frameStart;
        if (loaded && session.chart().through && !input && (forecasting || visible.size() < 64)) {
            const auto& chart = session.chart();
            const auto cap = *chart.through;
            const auto live = session.liveSnapshot()->second;
            if (cap > live + 3) {
                // Spread offsets across anchors and vary the residual 0..63 steps.
                const auto target = live + 1 + (static_cast<Second>(frame) * 137) % (cap - live);
                const auto area = view.plot();
                const auto x = area.x + area.w * static_cast<float>(view.graphWindow().fraction(target));
                if (target != lastTarget && view.scrubAt(x)) {
                    input = frameStart;
                    inputLoaded = forecasting;
                    inputFrame = frame;
                    lastTarget = target;
                }
            }
        }
        const auto summaryBefore = session.chart().through;
        session.update();
        const auto summaryMs = session.summaryMs();
        const auto renderStart = SDL_GetTicksNS();
        present();
        const auto end = SDL_GetTicksNS();
        if (input && frame == inputFrame && !session.previewReady())
            readyAfterMiss = session.previewReconstructionReady();
        if (forecasting) {
            frames.push_back(elapsed(frameStart, end));
            renders.push_back(elapsed(renderStart, end));
            loadedMapDraw.push_back(view.mapDrawMs());
            decimations.push_back(view.graphSampleMs());
            if (session.chart().through != summaryBefore) summaries.push_back(summaryMs);
        }
        if (input && session.previewReady()) {
            targets.push_back(session.displayed()->second);
            settlementModel.push_back(view.settlementModelMs());
            crestModel.push_back(session.displayed()->crestModelMs);
            restoreRender.push_back(elapsed(renderStart, end));
            visible.push_back(elapsed(*input, end));
            scrubFrames.push_back(frame - inputFrame + 1.);
            if (inputLoaded) {
                loadedVisible.push_back(visible.back());
                loadedFrames.push_back(scrubFrames.back());
            }
            if (frame != inputFrame) {
                missedScrubs.emplace_back(Value::Object{
                    {"second", Value(static_cast<double>(session.displayed()->second))},
                    {"input_frame", Value(static_cast<double>(inputFrame))},
                    {"presented_frame", Value(static_cast<double>(frame))},
                    {"loaded", Value(inputLoaded)}, {"ready_after_first_paint", Value(readyAfterMiss)},
                    {"elapsed_ms", Value(visible.back())},
                });
            }
            input.reset();
        }
        if (loaded && !forecasting && visible.size() >= 64 && session.chart().through == coverage->publishedThrough) break;
        if (!session.error().empty()) throw std::runtime_error(session.error());
    }
    const auto final = session.coverage();
    check(final && final->publishedThrough && !frames.empty() && !visible.empty(), "Benchmark did not sample replacement and scrubs");
    auto process = waffle::ReadDemoMetrics(renderer);
#if defined(__ANDROID__)
    std::ifstream status("/proc/self/status");
    for (std::string line; std::getline(status, line);) {
        unsigned long long kib{};
        if (std::sscanf(line.c_str(), "VmRSS: %llu kB", &kib) == 1) process.working_set = kib * 1024;
    }
#endif
    const auto reconstructed = session.benchmarkReconstruction(targets);
    for (std::size_t i = 0; i < restoreRender.size(); ++i) restoreRender[i] += reconstructed[i];
    // Time cached map submission separately, with the forecast and timed scrubs complete.
    std::vector<double> mapDraw;
    mapDraw.reserve(240);
    for (int i = 0; i < 240; ++i) {
        present();
        mapDraw.push_back(view.mapDrawMs());
    }
    const auto backend = SDL_GetRendererName(renderer);
    const Value result(Value::Object{
        {"startup_first_present_ms", Value(startup)}, {"startup_interactive_ms", Value(ready)},
        {"replacement_job_ms", Value(elapsed(forecastStarted, available))},
        {"replacement_forecast_ms", complete ? Value(elapsed(available, complete)) : Value()},
        {"published_through", Value(static_cast<double>(*final->publishedThrough))},
        {"target_sec", Value(static_cast<double>(final->target))},
        {"completion", Value(std::array{"running", "horizon", "terminal", "storageLimit", "retained", "failed"}
            [static_cast<std::size_t>(final->completion)])},
        {"frames_forecasting", Value(static_cast<double>(frames.size()))},
        {"diagnostics_request_ms", diagnosticsRequestMs ? Value(*diagnosticsRequestMs) : Value()},
        {"scrubs", Value(static_cast<double>(visible.size()))},
        {"scrubs_started_during_forecast", Value(static_cast<double>(loadedVisible.size()))},
        {"summary_batches", Value(static_cast<double>(summaries.size()))},
        {"frame_ms", stats(frames)}, {"summary_transfer_ms", stats(summaries)},
        {"terrain_bake_ms", Value(view.terrainBakeMs())}, {"steady_map_draw_ms", stats(mapDraw)},
        {"terrain_ready_before_timed_run", Value(terrainReadyAtStart)},
        {"loaded_map_draw_ms", stats(loadedMapDraw)},
        {"terrain_upload_ms", Value(view.terrainUploadMs())},
        {"map_texture_bytes", Value(static_cast<double>(view.mapTextureBytes()))},
        {"graph_decimation_ms", stats(decimations)},
        {"render_present_ms", stats(renders)}, {"isolated_reconstruction_ms", stats(reconstructed)},
        {"reconstruction_plus_render_ms", stats(restoreRender)},
        {"scrub_to_present_ms", stats(visible)}, {"scrub_to_present_frames", stats(scrubFrames)},
        {"loaded_scrub_to_present_ms", stats(loadedVisible)}, {"loaded_scrub_to_present_frames", stats(loadedFrames)},
        {"missed_scrubs", Value(std::move(missedScrubs))},
        {"settlement_model_ms_per_scrub", stats(settlementModel)},
        {"crest_model_ms_per_scrub", stats(crestModel)},
        {"working_set_bytes", Value(static_cast<double>(process.working_set.value_or(0)))},
        {"private_bytes", Value(static_cast<double>(process.private_bytes.value_or(0)))},
        {"forecast_charged_bytes", Value(static_cast<double>(session.storage().chargedBytes()))},
        {"chart_bytes", Value(static_cast<double>(session.chart().bytes()))},
        {"previous_chart_bytes", Value(static_cast<double>(session.previousChart().bytes()))},
        {"texture_bytes", Value(static_cast<double>(bridge.texture_bytes()))},
        {"backend", Value(backend ? backend : "")}, {"gpu", Value(process.gpu)}});
    const auto json = waffle::core::json::stringify(result) + "\n";
    if (options.report.empty()) {
#if defined(__ANDROID__)
        SDL_Log("N04E benchmark %s", json.c_str());
#else
        std::fputs(json.c_str(), stdout);
#endif
    }
    else check(SDL_SaveFile(options.report.c_str(), json.data(), json.size()), SDL_GetError());
}

int run(Options options, Uint64 start, Diagnostics& diagnostics)
{
    diagnostics.phase("Validating game assets");
    waffle::verifyGameAssets();
#if WAFFLE_DEV_CASES
    if (!options.starterCases.empty()) {
        makeStarterCases(options.starterCases);
        return 0;
    }
    if (!options.exportCase.empty()) {
        exportCaseFromLaunch(options);
        return 0;
    }
    if (!options.cardRulesJson.empty()) {
        writeCardRules(options);
        return 0;
    }
    if (!options.casePath.empty()) options.launch.caseFile = std::make_shared<CaseFile>(readCase(options.casePath));
#endif
    const auto latency = options.latencyFixture.empty() ? std::nullopt :
        std::optional(readLatencyFixture(options.latencyFixture));
    if (latency) {
        check(!options.frames && !options.smoke && !scripted(options) && options.capture.empty() &&
            options.startupProfile.empty() && options.saveSmokeDirectory.empty() && !options.direct,
            "--input-latency is a standalone mode");
        options.launch.save = std::filesystem::u8path(options.latencyFixture).parent_path() / "state.json";
        options.launch.horizon = latency->timelineEnd;
    }
    if (!options.saveSmokeDirectory.empty()) {
        saveSmoke(options.launch, options.saveSmokeDirectory);
        return 0;
    }
    Session session;
    Selection selection;
    const bool territory = !options.territoryFixture.empty();
    const bool vassalSmoke = !options.vassalFixture.empty();
    if (options.smoke && !options.interactionSmoke && !options.settlementSmoke && !options.crestSmoke &&
        !options.researchSmoke && !options.runSmoke && !options.timeInspectionSmoke && !territory && !vassalSmoke &&
        options.lifeShop.empty() && options.capture.empty()) {
        session.open(options.launch);
        smoke(session, selection, {});
        return 0;
    }
    const bool lifeSmoke = !options.lifeShop.empty();
    const bool isScripted = scripted(options);
    const bool profiling = !options.startupProfile.empty();
    const bool isAutomated = automated(options);
    waffle::SdlAssetFile files;
    System system(diagnostics);
    Graphics graphics;
    diagnostics.phase("Initializing SDL video");
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
    SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
    if (options.timeInspectionSmoke) SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    bool testWindowHidden = false;
#if defined(__ANDROID__)
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
#else
    if (isAutomated) {
        SDL_SetHintWithPriority(SDL_HINT_WINDOW_ACTIVATE_WHEN_SHOWN, "0", SDL_HINT_OVERRIDE);
        const auto* testWindow = SDL_getenv("WAFFLE_TEST_WINDOW");
        // CTest supplies the hidden default even when the verifier requests shown windows.
        testWindowHidden = testWindow && std::string_view(testWindow) == "hidden" &&
            !SDL_getenv("WAFFLE_TEST_SHOW_WINDOWS");
    }
#endif
    check(SDL_Init(SDL_INIT_VIDEO), SDL_GetError());
    const auto flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY |
        (testWindowHidden ? SDL_WINDOW_HIDDEN : 0)
#if defined(__ANDROID__)
        | SDL_WINDOW_FULLSCREEN
#endif
        ;
    diagnostics.phase("Creating window and renderer");
    check(SDL_CreateWindowAndRenderer("Laughing Waffle", options.width, options.height, flags,
        &graphics.window, &graphics.renderer), SDL_GetError());
#if !defined(__ANDROID__)
    SDL_SetWindowMinimumSize(graphics.window, 640, 360);
#endif
    if (diagnostics.available()) diagnostics.graphics(graphics.window, graphics.renderer);
    system.window = graphics.window;
    auto preparingArt = std::async(std::launch::async, prepareArtwork);
    diagnostics.phase("Reading save slots and device preferences");
    TemporarySaves temporary;
    const bool disposableSaves = isScripted || profiling || latency
#if WAFFLE_DEV_CASES
        || options.caseCheck
#endif
        ;
    if (disposableSaves && options.capture.empty()) {
        const auto parent = latency ? std::filesystem::absolute(std::filesystem::u8path(options.latencyReport)).parent_path() :
            std::filesystem::temp_directory_path();
        const auto path = parent /
            ("waffle-interaction-" + std::to_string(SDL_GetPerformanceCounter()));
        check(std::filesystem::create_directory(path), "Could not create temporary save directory");
        temporary.directory = path;
    }
    const auto store = !options.capture.empty() ?
        SaveSlots(std::filesystem::u8path(options.capture) / "saves") : disposableSaves ?
        SaveSlots(temporary.directory / "saves") : SaveSlots::forUser();
    const auto ruleset = options.newGameRuleset.value_or(!isAutomated || options.profileNewGameSmoke
        ? waffle::profileNewGameRuleset() : waffle::NewGameRuleset::standard);
    const bool shellFlow = options.shellSmoke || options.profileNewGameSmoke;
    Shell shell(session, selection, store, !isAutomated || shellFlow, &diagnostics, ruleset);
    if (!profiling && !options.profileNewGameSmoke
#if WAFFLE_DEV_CASES
        && !options.caseToolsSmoke && !(options.launch.regionalStages && options.shellSmoke)
#endif
    ) {
#if WAFFLE_DEV_CASES
        if (options.launch.caseFile) {
            shell.open(options.launch);
            waitFor(session, [&] { return session.liveSnapshot() != nullptr; }, {});
        } else
#endif
        if (!isAutomated && options.direct && options.launch.save.empty() && !options.launch.regionalStages)
            shell.start(std::to_string(options.launch.seed));
        else if (isAutomated || options.direct) shell.open(options.launch);
    }
    diagnostics.phase("Initializing RmlUi");
    const bool paced = SDL_SetRenderVSync(graphics.renderer, isAutomated && !profiling && !latency ? 0 : 1);
    if (latency) check(paced, "Input latency fixture requires renderer vsync");
    graphics.bridge = std::make_unique<SdlRmlRenderer>(graphics.renderer, waffle::gameAssetPath(""));
    graphics.bridge->SetUiRoot(waffle::gameAssetPath("ui/"));
    Rml::SetSystemInterface(&system);
    Rml::SetFileInterface(&files);
    Rml::SetRenderInterface(graphics.bridge.get());
    check(Rml::Initialise(), "Could not initialize RmlUi");
    graphics.initialized = true;
    registerStoneDecorator();
    int width{}, height{};
    check(SDL_GetRenderOutputSize(graphics.renderer, &width, &height), SDL_GetError());
    auto* context = Rml::CreateContext("connected", {width, height});
    check(context != nullptr, "Could not create RmlUi context");
    diagnostics.phase("Preparing startup artwork");
    auto art = preparingArt.get();
    installArtworkTextures(*graphics.bridge, art);
    View view(*context, graphics.renderer, session, selection, shell, std::move(art), *graphics.bridge,
        options.phonePreset, testWindowHidden);
    if (options.frames) view.setBenchmarkDisplay(options.noMapEffects ? stillMap : MapGraphics{}, options.benchmarkReduced);
    const auto paintChecked = [&] {
        paint(view, system.clock, start);
        check(graphics.bridge->error().empty() && system.clock.last_error.empty(),
            graphics.bridge->error() + system.clock.last_error);
    };
    const auto present = [&] {
        paintChecked();
        check(SDL_RenderPresent(graphics.renderer), SDL_GetError());
    };
    diagnostics.phase("Presenting first frame");
    present();
    const auto first = elapsed(start);
    diagnostics.phase("Running game");
#if WAFFLE_DEV_CASES
    if (options.caseCheck) {
        if (!options.capture.empty()) std::filesystem::create_directories(std::filesystem::u8path(options.capture));
        const auto presentCase = [&](const char*) {
            shell.update();
            present();
        };
        waitFor(session, [&] { return view.caseVisualReady(); }, presentCase);
        const auto& file = *options.launch.caseFile;
        const bool resumesDecision = session.lifePending() &&
            (file.intent.panel == CasePanel::lifeMap || file.intent.panel == CasePanel::lifeDecision);
        const auto openedSecond = session.displayed()->second;
        if (resumesDecision) {
            // The regular Life view advances a saved pending decision before
            // showing its recap. Check the case origin while it is still open.
            checkCaseOrigin(session, view, file);
            waitFor(session, [&] {
                const auto* recap = session.lifeResolution();
                return recap && recap->ready;
            }, presentCase);
        }
        for (unsigned frame = 0; frame < 24; ++frame) {
            shell.update();
            present();
            SDL_Delay(17);
        }
        if (options.fitSmoke) {
            checkScreenFit(view, casePanelName(options.launch.caseFile->intent.panel));
            std::printf("Fit check passed panel=%s\n", casePanelName(options.launch.caseFile->intent.panel).data());
        }
        if (!options.capture.empty()) {
            paint(view, system.clock, start);
            const std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> surface(
                SDL_RenderReadPixels(graphics.renderer, nullptr), SDL_DestroySurface);
            check(surface && SDL_SavePNG(surface.get(), (options.capture + "/case.png").c_str()), SDL_GetError());
        }
        if (options.fitSmoke && !resumesDecision &&
            (file.intent.panel == CasePanel::lifeDecision || file.intent.panel == CasePanel::lifeMap ||
                file.intent.panel == CasePanel::atlas || file.intent.panel == CasePanel::settlement))
            regionalCaseSmoke(session, view, [&](const char* label) {
                paintChecked();
                if (label) checkScreenFit(view, label);
                // Read the current frame before presenting swaps the backbuffer.
                if (label && !options.capture.empty()) {
                    const std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> surface(
                        SDL_RenderReadPixels(graphics.renderer, nullptr), SDL_DestroySurface);
                    check(surface && SDL_SavePNG(surface.get(), (options.capture + "/" + label + ".png").c_str()), SDL_GetError());
                }
                check(SDL_RenderPresent(graphics.renderer), SDL_GetError());
            });
        if (resumesDecision) {
            const auto second = session.displayed()->second;
            check(session.liveDigest() == session.replayDigest(second), "Resumed case recap differs from replay");
            std::printf("Case check passed second=%llu panel=%s recapSecond=%llu\n",
                static_cast<unsigned long long>(openedSecond), casePanelName(file.intent.panel).data(),
                static_cast<unsigned long long>(second));
        } else checkCaseReplay(session, view, file);
        check(shell.autosave(), "Disposable case blocked on save");
        check(shell.returnToTitle(), "Disposable case could not close");
        return 0;
    }
#endif
#if WAFFLE_DEVELOPMENT
    if (options.reloadSmoke) {
        view.developmentSmoke(temporary.directory);
        return 0;
    }
#endif
    if (profiling) {
        const auto* backend = SDL_GetRendererName(graphics.renderer);
        Value::Object report{{"version", Value(gameVersion)}, {"commit", Value(buildCommit)},
            {"backend", Value(backend ? backend : "")}, {"width", Value(static_cast<double>(width))},
            {"height", Value(static_cast<double>(height))}, {"first_present_ms", Value(first)}};
        const auto sample = [&](const char* screen) {
            const auto time = elapsed(start);
            if (std::string_view(screen) == "title_interactive") {
                report.push_back({"first_interactive_ms", Value(time)});
                return;
            }
            const auto memory = waffle::ReadDemoMetrics(graphics.renderer);
            const auto ui = graphics.bridge->texture_bytes();
            const auto map = view.mapTextureBytes() + view.crestTextureBytes();
            report.push_back({screen, Value(Value::Object{{"present_ms", Value(time)},
                {"texture_bytes", Value(static_cast<double>(ui + map))},
                {"ui_texture_bytes", Value(static_cast<double>(ui))},
                {"map_and_crest_texture_bytes", Value(static_cast<double>(map))},
                {"working_set_bytes", Value(static_cast<double>(memory.working_set.value_or(0)))},
                {"private_bytes", Value(static_cast<double>(memory.private_bytes.value_or(0)))}})});
        };
        profileStartup(session, selection, shell, view, [&](const char*) {
            SDL_PumpEvents();
            shell.update();
            present();
        }, sample, options.launch.seed);
        const auto json = waffle::core::json::stringify(Value(std::move(report))) + "\n";
        check(SDL_SaveFile(options.startupProfile.c_str(), json.data(), json.size()), SDL_GetError());
        return 0;
    }
    if (isScripted || !options.capture.empty()) {
        if (!options.capture.empty()) std::filesystem::create_directories(std::filesystem::u8path(options.capture));
        const auto recording = std::filesystem::u8path(options.capture) / "frames";
        if (options.record) std::filesystem::create_directories(recording);
        unsigned recorded = 0;
        unsigned fitted = 0;
        Uint64 lastRecorded{};
        bool recordActive = false;
        const auto saveFrame = [&](const std::string& path) {
            const std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> surface(
                SDL_RenderReadPixels(graphics.renderer, nullptr), SDL_DestroySurface);
            check(surface && SDL_SavePNG(surface.get(), path.c_str()), SDL_GetError());
        };
        const auto captureMotion = [&] {
            const auto now = SDL_GetTicks();
            if (!recordActive || now - lastRecorded < 38) return;
            lastRecorded = now;
            std::ostringstream filename;
            filename << options.capture << "/frames/" << std::setfill('0') << std::setw(4) << recorded++ << ".png";
            saveFrame(filename.str());
        };
        const auto frame = [&](const char* capture) {
            if (shellFlow) shell.update();
            const std::string_view label = capture ? capture : "";
            if (options.record && label == "04-forecast-edit") recordActive = true;
            if (capture && !options.capture.empty() && label != "06-forecast-running" &&
                !label.starts_with("n04k-live-") && !label.starts_with("anim-")) {
                // Settle decorative motion before capturing the named state.
                for (int frame = 0; frame < 18; ++frame) {
                    if (shellFlow) shell.update();
                    else session.update();
                    if (recordActive) {
                        paint(view, system.clock, start);
                        captureMotion();
                        check(SDL_RenderPresent(graphics.renderer), SDL_GetError());
                    } else present();
                    SDL_Delay(17);
                }
            }
            paint(view, system.clock, start);
            captureMotion();
            if (capture && !options.capture.empty()) saveFrame(options.capture + "/" + capture + ".png");
            if (capture && options.fitSmoke) {
                checkScreenFit(view, label);
                ++fitted;
            }
            check(graphics.bridge->error().empty() && system.clock.last_error.empty(),
                graphics.bridge->error() + system.clock.last_error);
            check(SDL_RenderPresent(graphics.renderer), SDL_GetError());
            if (label == "08-return-to-live") recordActive = false;
        };
#if WAFFLE_DEV_CASES
        if (options.caseToolsSmoke) view.caseToolsSmoke(frame);
        else
#endif
        if (options.profileNewGameSmoke) regionalShellSmoke(session, view, frame, store, true);
        else if (options.atlasStudy) atlasCapture(session, view, frame);
        else if (lifeSmoke) lifeMapSmoke(session, view, frame, store, options.lifeShop);
        else if (vassalSmoke) vassalDecisionSmoke(session, view, frame, store, options.vassalFixture);
        else if (options.settlementSmoke) settlementSmoke(session, view, frame);
        else if (options.chaosSmoke) chaosSmoke(session, view, frame);
        else if (options.researchSmoke) researchSmoke(session, view, frame);
        else if (options.crestSmoke) crestSmoke(session, view, frame);
        else if (options.runSmoke) runSmoke(session, view, frame, store);
        else if (options.timeInspectionSmoke) timeInspectionSmoke(session, view, frame);
#if WAFFLE_DEV_CASES
        else if (options.shellSmoke && options.launch.regionalStages) regionalShellSmoke(session, view, frame, store, false);
#endif
        else if (options.shellSmoke) shellRecoverySmoke(session, view, frame, store);
        else if (options.shellPreferences) shellPreferencesSmoke(session, view, frame);
        else if (territory) territorySmoke(session, view, frame, store, options.territoryFixture);
        else {
            smoke(session, selection, frame, &view);
            shellSmoke(session, view, frame, store);
        }
        if (options.fitSmoke) {
            check(fitted != 0, "Fit smoke did not reach a screen checkpoint");
            std::printf("Fit smoke passed: %u screen checkpoints.\n", fitted);
        }
        return 0;
    }
    if (options.frames) {
        benchmark(graphics.renderer, *graphics.bridge, view, session, selection, shell, system.clock, options, first, start);
        return 0;
    }
    if (latency) {
        runLatencyFixture(*latency, options.latencyReport, graphics.window, graphics.renderer, view, session,
            [&] { shell.update(); paint(view, system.clock, start); });
        return 0;
    }
    Lifecycle lifecycle(session, shell, view, *graphics.bridge, diagnostics);
    SDL_Log("N04E first_present_ms=%.3f", first);
    std::optional<Uint64> openingStart;
#if defined(__ANDROID__)
    auto surfaceChangedAt = SDL_GetTicks();
    bool retriedSurfaceFrame = false;
#endif
    for (;;) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
#if WAFFLE_DEVELOPMENT
            if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_F6 && !event.key.repeat) {
                view.captureCase(std::filesystem::u8path(WAFFLE_DEV_NATIVE_ROOT "../artifacts/native-cases"));
                continue;
            }
#endif
#if !defined(__ANDROID__)
            if (!testWindowHidden && event.type == SDL_EVENT_WINDOW_MINIMIZED) lifecycle.suspend();
            if (!testWindowHidden && event.type == SDL_EVENT_WINDOW_RESTORED) lifecycle.foreground();
#else
            if (event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED || event.type == SDL_EVENT_WINDOW_SAFE_AREA_CHANGED ||
                event.type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED || event.type == SDL_EVENT_WINDOW_FOCUS_GAINED)
                surfaceChangedAt = SDL_GetTicks();
#endif
            if (!testWindowHidden && event.type == SDL_EVENT_WINDOW_FOCUS_LOST) lifecycle.focusLost();
            if (event.type == SDL_EVENT_RENDER_DEVICE_RESET || event.type == SDL_EVENT_RENDER_TARGETS_RESET) {
                diagnostics.warning(event.type == SDL_EVENT_RENDER_DEVICE_RESET ? "Render device reset" : "Render targets reset");
                lifecycle.resetDisplay();
                system.clock.last_error.clear();
            }
            if (event.type == SDL_EVENT_RENDER_DEVICE_LOST) {
                diagnostics.warning("Render device lost");
                lifecycle.resetDisplay();
                system.clock.last_error.clear();
                SDL_DestroyRenderer(graphics.renderer);
                graphics.renderer = SDL_CreateRenderer(graphics.window, nullptr);
                if (!graphics.renderer) {
                    shell.autosave();
                    throw std::runtime_error("Could not restore the graphics device. " + std::string(SDL_GetError()));
                }
                SDL_SetRenderVSync(graphics.renderer, 1);
                graphics.bridge->SetRenderer(graphics.renderer);
                view.setRenderer(graphics.renderer);
                diagnostics.event("Render device restored");
                diagnostics.graphics(graphics.window, graphics.renderer);
            }
            const bool audioChange = event.type == SDL_EVENT_AUDIO_DEVICE_ADDED || event.type == SDL_EVENT_AUDIO_DEVICE_REMOVED;
            if ((!lifecycle.background() || audioChange || event.type == SDL_EVENT_QUIT ||
                    event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) && !view.input(event)) {
                if (!lifecycle.background() && session.liveSnapshot() && !session.opening() && !shell.openingFailed()) {
                    if (!shell.returnToTitle()) {
                        view.recoverDisplay(session.busy() ? "The current decision is finishing." :
                            "Recover your save before closing the window.");
                        continue;
                    }
                } else if (!lifecycle.background()) lifecycle.suspend();
                return 0;
            }
        }
        if (lifecycle.background()
#if defined(__ANDROID__)
            || (SDL_GetWindowFlags(graphics.window) & (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED))
            || !SDL_GetPointerProperty(SDL_GetWindowProperties(graphics.window), SDL_PROP_WINDOW_ANDROID_WINDOW_POINTER, nullptr)
#endif
        ) {
            SDL_Delay(25);
            continue;
        }
#if WAFFLE_DEVELOPMENT
        view.beginDevelopmentFrame();
        view.pollDevelopment();
#endif
        lifecycle.update();
#if WAFFLE_DEV_CASES && defined(__ANDROID__)
        pollAndroidCase(session, shell);
#endif
        const bool opening = shell.screen() == Screen::game && session.opening();
        if (opening && !openingStart) openingStart = SDL_GetTicksNS();
        shell.update();
        paint(view, system.clock, start);
#if WAFFLE_DEVELOPMENT
        const auto presentStart = SDL_GetTicksNS();
#endif
        const bool displayed = SDL_RenderPresent(graphics.renderer);
#if WAFFLE_DEVELOPMENT
        view.developmentPresent(presentStart);
#endif
        const bool recovering = SDL_HasEvent(SDL_EVENT_RENDER_DEVICE_RESET) || SDL_HasEvent(SDL_EVENT_RENDER_TARGETS_RESET) ||
            SDL_HasEvent(SDL_EVENT_RENDER_DEVICE_LOST);
        if (recovering) continue;
#if defined(__ANDROID__)
        // Android can replace the native surface between the window event
        // and the first present. Discard one interrupted frame and renew its
        // textures. A second failure still goes through normal diagnostics.
        const bool frameFailed = !displayed || !graphics.bridge->error().empty();
        if (frameFailed && !retriedSurfaceFrame && SDL_GetTicks() - surfaceChangedAt <= 250) {
            retriedSurfaceFrame = true;
            diagnostics.warning("Retrying a frame interrupted by an Android surface change");
            const std::runtime_error failure(!displayed ? SDL_GetError() : graphics.bridge->error());
            diagnostics.warning(Diagnostics::exceptionText(failure));
            lifecycle.resetDisplay();
            system.clock.last_error.clear();
            continue;
        }
        retriedSurfaceFrame = false;
#endif
        check(graphics.bridge->error().empty() && system.clock.last_error.empty(),
            graphics.bridge->error() + system.clock.last_error);
        check(displayed, SDL_GetError());
        lifecycle.presented();
        if (openingStart && shell.screen() == Screen::game && !session.opening()) {
            SDL_Log("N04E first_playable_ms=%.3f second=%llu", elapsed(*openingStart),
                static_cast<unsigned long long>(session.liveSnapshot()->second));
            openingStart.reset();
        }
        if (shell.screen() == Screen::title) openingStart.reset();
        if (!paced) SDL_Delay(16);
    }
}

}

int main(int argc, char** argv)
{
    const auto start = SDL_GetTicksNS();
    if (argc == 2 && std::string_view(argv[1]) == "--version") {
        std::printf("Laughing Waffle %s (%s)\n", gameVersion, buildCommit);
        return 0;
    }
    Options options;
    if (!parse(argc, argv, options)
#if WAFFLE_DEV_CASES
        || !validCaseOptions(options)
#endif
    ) {
        std::fputs("Usage: waffle_native_game [--version] [--seed N | --load browser.json] "
                   "[--device pixel6pro|phone20x9] [--size WIDTH HEIGHT] [--fit-smoke] "
                   "[--new-game-ruleset standard|regional-stages] [--profile-new-game-smoke] "
#if WAFFLE_DEVELOPMENT
                   "[--reload-smoke] [--force-startup-crash] "
#endif
#if WAFFLE_DEV_CASES
                   "[--regional-stages] [--case FILE [--case-check [--capture DIR]]] [--export-case FILE [--case-second N] "
                   "[--case-panel PANEL] [--case-region ID] [--case-node ID] [--case-tab TAB] [--case-label LABEL] "
                   "[--case-note NOTE]] [--make-starter-cases DIR] [--case-tools-smoke] "
#endif
                   "[--smoke | --interaction-smoke | --shell-smoke | --shell-preferences --capture DIR | --settlement-smoke | --chaos-smoke | --research-smoke | --crest-smoke | --run-smoke | --time-inspection-smoke --load SAVE_JSON | --territory-smoke SAVE_JSON | --life-smoke FIXTURE_DIR | --vassal-smoke FIXTURE_DIR | --save-smoke DIR | --capture DIR [--record | --atlas-study] | --profile-startup JSON | --input-latency FIXTURE_JSON REPORT_JSON | --bench FRAMES [JSON] [--long-benchmark [--bench-copy-diagnostics DIR]] [--no-map-effects] [--bench-reduced-motion]]\n", stderr);
        return 2;
    }
    Diagnostics diagnostics;
    try {
        if (!options.capture.empty()) diagnostics.start(std::filesystem::u8path(options.capture));
#if WAFFLE_DEV_CASES
        else if (hasCaseOptions(options)) {
            // Case CLI runs can use the game's ordinary UI without writing player diagnostics.
        }
#endif
        else if (!options.benchmarkDiagnostics.empty()) diagnostics.start(std::filesystem::u8path(options.benchmarkDiagnostics));
        else if (!scripted(options) && !options.smoke && options.saveSmokeDirectory.empty() && options.latencyFixture.empty())
            diagnostics.start(SaveSlots::forUser().preferencesPath().parent_path());
        check(options.benchmarkDiagnostics.empty() || diagnostics.available(), "Could not initialize benchmark diagnostics");
#if WAFFLE_DEVELOPMENT
        if (options.forceStartupCrash) {
            diagnostics.phase("Forced startup crash before asset loading");
            SDL_TriggerBreakpoint();
            return 1;
        }
#endif
        if (!automated(options) && !options.smoke && options.saveSmokeDirectory.empty() && diagnostics.available())
            diagnostics.offerCrashFolder();
        return run(options, start, diagnostics);
    } catch (const std::exception& failure) {
        diagnostics.startupFailure(failure);
#if !defined(__ANDROID__)
        const auto detail = Diagnostics::exceptionText(failure);
        std::fprintf(stderr, "%.*s\n", static_cast<int>(detail.size()), detail.data());
        if (argc == 1) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Laughing Waffle could not start", detail.data(), nullptr);
#endif
        return 1;
    }
}
