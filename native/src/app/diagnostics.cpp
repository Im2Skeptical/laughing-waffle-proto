#include "diagnostics.hpp"
#include "diagnostics_platform.hpp"
#include "game_build_info.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <stdexcept>
#include <system_error>
#include <vector>

#ifdef __ANDROID__
#include <android/log.h>
#endif
#ifdef _WIN32
#include <share.h>
#endif

namespace waffle::connected {
namespace {

namespace fs = std::filesystem;
constexpr std::size_t logLimit = 256 * 1024;
constexpr std::size_t retainedSessions = 4;
constexpr std::size_t retainedCrashes = 3;

bool sessionId(std::string_view text)
{
    if (text.size() != 29 || text[20] != '-') return false;
    return std::ranges::all_of(text.substr(0, 20), [](char c) { return c >= '0' && c <= '9'; }) &&
        std::ranges::all_of(text.substr(21), [](char c) {
            return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
        });
}

std::vector<fs::path> reports(const fs::path& directory, std::string_view prefix, std::string_view suffix)
{
    std::vector<fs::path> result;
    for (const auto& entry : fs::directory_iterator(directory)) {
        const auto utf8 = entry.path().filename().u8string();
        const std::string_view name(reinterpret_cast<const char*>(utf8.data()), utf8.size());
        std::error_code ignored;
        if (name.size() == prefix.size() + 29 + suffix.size() && name.starts_with(prefix) &&
                name.ends_with(suffix) && sessionId(name.substr(prefix.size(), 29)) &&
                fs::is_regular_file(entry.symlink_status(ignored)))
            result.push_back(entry.path());
    }
    std::ranges::sort(result, std::greater<>{});
    return result;
}

void discardFile(const fs::path& path) noexcept
{
    std::error_code ignored;
    fs::remove(path, ignored);
}

std::FILE* openLog(const fs::path& path)
{
#ifdef _WIN32
    return _wfsopen(path.c_str(), L"wb", _SH_DENYNO);
#else
    return std::fopen(path.c_str(), "wb");
#endif
}

std::vector<fs::path> bundleInputs(const fs::path& directory)
{
    auto files = reports(directory, "log-", ".log");
    for (const auto extension : {".txt", ".dmp"}) {
        auto crashes = reports(directory, "crash-", extension);
        files.insert(files.end(), crashes.begin(), crashes.end());
    }
    return files;
}

}

void writeDiagnosticsZip(const fs::path& output, const std::vector<fs::path>& files, std::string_view preferencesJson);

Diagnostics::~Diagnostics()
{
    if (log_) event("Session ended");
#ifdef _WIN32
    if (available()) diagnostics_platform::removeCrashFilter();
#endif
    if (log_) std::fclose(log_);
}

void Diagnostics::start(const fs::path& dataDirectory) noexcept
{
    if (available() || dataDirectory.empty()) return;
    try {
        auto directory = dataDirectory / "diagnostics";
        fs::create_directories(directory);
        SDL_Time now{};
        SDL_GetCurrentTime(&now);
        char id[32];
        std::snprintf(id, sizeof(id), "%020llu-%08x", static_cast<unsigned long long>(now),
            diagnostics_platform::processId());
        session_ = id;
        logPath_ = directory / ("log-" + session_ + ".log");
#ifdef _WIN32
        diagnostics_platform::installCrashFilter(directory / ("crash-" + session_), logPath_);
#endif
        directory_ = std::move(directory);
        log_ = openLog(logPath_);
        event("Laughing Waffle v" + std::string(gameVersion) + " commit=" + buildCommit);
        event(diagnostics_platform::operatingSystem());
        if (!log_) warning("Could not open the session log");
        const auto logs = reports(directory_, "log-", ".log");
        for (std::size_t i = retainedSessions; i < logs.size(); ++i)
            if (logs[i] != logPath_) discardFile(logs[i]);
        const auto notes = reports(directory_, "crash-", ".txt");
        for (std::size_t i = retainedCrashes; i < notes.size(); ++i) {
            auto path = notes[i];
            discardFile(path.replace_extension(".pending"));
            discardFile(path.replace_extension(".dmp"));
            discardFile(notes[i]);
        }
    } catch (...) {
        warning("Could not initialize all diagnostics");
    }
}

void Diagnostics::phase(std::string_view name) noexcept
{
    phase_ = name;
    event(name);
}

std::string_view Diagnostics::exceptionText(const std::exception& failure) noexcept
{
    const std::string_view text = failure.what();
    // Only application and driver vocabulary goes into support bundles. SDL,
    // filesystem and save-reader exceptions can contain arbitrary input.
    constexpr std::string_view messages[]{
        "Could not load native UI font", "Could not bind the connected view", "Could not load the connected view",
        "EGL not initialized", "Missing native window", "Android activity has been destroyed",
        "rect has a negative size", "No safe area within viewport", "Texture framebuffer was incomplete",
        "Texture was not created with this renderer", "You can't present on a render target",
        "Renderer's window has been destroyed, can't use further", "Out of memory", "bad allocation",
        "Incompatible case build. Open the case with its source version and commit",
        "Incompatible case GameState schema",
        "Incompatible case content. The captured configuration does not match its digest",
        "Unknown case panel. Use atlas, settlement, life-map, life-decision, regional-advance, settlement-advance, realm or moon",
        "Unknown case region", "Case advancement panel needs an active Regional Stages settlement",
        "Case panel needs an active Regional Stages run", "Case panel did not restore", "Reopened case snapshot digest differs",
        "Prototype did not open the slot book", "Regional New Game opened the default ruleset",
        "Prototype did not open Save and menu",
        "Prototype save did not return to title", "Reload did not restore the prototype opening",
        "Court did not show three offers", "Court did not stage into the tapped slot", "Court staged the wrong quote",
        "Undo did not restore offers without changing live state", "Court checkout did not install the staged Mandate",
        "Case RNG does not match its snapshot", "Case exceeds the 8 MiB size limit",
    };
    for (const auto message : messages)
        if (text == message) return text;
    constexpr std::string_view prefixes[]{
        "Missing RML mount", "Missing connected control", "Could not restore the graphics device",
        "Could not read", "Missing required game asset", "Unable to make EGL context current",
        "unable to show color buffer in an OS-native window", "unable to create an EGL window surface",
    };
    for (const auto prefix : prefixes)
        if (text.starts_with(prefix)) return prefix;
    return text.empty() ? "No exception text was provided" : "Private exception details withheld";
}

void Diagnostics::startupFailure(const std::exception& failure) noexcept
{
    const auto* systemError = dynamic_cast<const std::system_error*>(&failure);
    const auto code = systemError ? systemError->code().value() : 0;
    char text[192];
    std::snprintf(text, sizeof(text), "Fatal error during %.*s (code=%d)", static_cast<int>(phase_.size()),
        phase_.data(), code);
    error(text);
    const auto detail = exceptionText(failure);
    std::snprintf(text, sizeof(text), "Unhandled exception: %.*s", static_cast<int>(detail.size()), detail.data());
    error(text);
}

void Diagnostics::graphics(SDL_Window* window, SDL_Renderer* renderer) noexcept
{
    try {
        const char* name = SDL_GetRendererName(renderer);
        const std::string_view backend = name ? name : "unknown";
        auto gpu = diagnostics_platform::gpu(renderer, backend);
        constexpr std::string_view pciBus = "/PCIe/SSE2";
        if (const auto index = gpu.find(pciBus); index != std::string::npos)
            gpu.replace(index, pciBus.size(), " PCIe SSE2");
        if (gpu.find_first_of("/\\") != std::string::npos) gpu = "<redacted GPU name>";
        const auto display = SDL_GetDisplayForWindow(window);
        const auto* mode = SDL_GetCurrentDisplayMode(display);
        int width{}, height{};
        SDL_GetRenderOutputSize(renderer, &width, &height);
        const auto scale = SDL_GetDisplayContentScale(display);
        char text[384];
        std::snprintf(text, sizeof(text),
            "Renderer=%.*s GPU=%.160s display=%dx%d output=%dx%d logical_dpi=%.1f pixel_density=%.2f",
            static_cast<int>(backend.size()), backend.data(), gpu.c_str(), mode ? mode->w : 0, mode ? mode->h : 0,
            width, height, static_cast<double>(scale) * 96.0, static_cast<double>(SDL_GetWindowPixelDensity(window)));
        event(text);
    } catch (...) {
        warning("Could not identify graphics device");
    }
}

void Diagnostics::event(std::string_view text) noexcept { write("INFO", text); }
void Diagnostics::warning(std::string_view text) noexcept { write("WARN", text); }
void Diagnostics::error(std::string_view text) noexcept { write("ERROR", text); }

void Diagnostics::write(std::string_view level, std::string_view text) noexcept
{
    // Defensive fallback for a driver-supplied string containing a path.
    if (text.find_first_of("/\\") != std::string_view::npos) text = "<path-bearing diagnostic>";
    std::array<char, 1024> line{};
    const auto elapsed = std::chrono::steady_clock::now() - started_;
    const auto milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count();
    const auto length = std::snprintf(line.data(), line.size(), "%9llu ms %-5.*s %.*s\n",
        static_cast<unsigned long long>(milliseconds), static_cast<int>(level.size()), level.data(),
        static_cast<int>(std::min(text.size(), line.size() - 42)), text.data());
    if (length < 0 || static_cast<std::size_t>(length) >= line.size()) return;
    for (int i = 0; i < length - 1; ++i)
        if (static_cast<unsigned char>(line[i]) < ' ') line[i] = ' ';
#ifdef __ANDROID__
    if (level != "INFO") __android_log_write(level == "ERROR" ? ANDROID_LOG_ERROR : ANDROID_LOG_WARN,
        "WaffleDiagnostics", line.data());
#endif
    const std::scoped_lock lock(logMutex_);
    if (!log_) return;
    if (logSize_ + length > logLimit) {
        std::fclose(log_);
        log_ = openLog(logPath_);
        if (!log_) return;
        const int headerSize = std::fprintf(log_, "Laughing Waffle v%s commit=%s\nLog rotated within this session\n",
            gameVersion, buildCommit);
        logSize_ = headerSize < 0 ? 0 : static_cast<std::size_t>(headerSize);
    }
    logSize_ += std::fwrite(line.data(), 1, length, log_);
    std::fflush(log_);
}

bool Diagnostics::crashPending() const
{
    return available() && !reports(directory_, "crash-", ".pending").empty();
}

void Diagnostics::acknowledgeCrashes()
{
    for (const auto& path : reports(directory_, "crash-", ".pending")) discardFile(path);
}

bool Diagnostics::openFolder() const noexcept
{
#ifdef _WIN32
    return available() && diagnostics_platform::openFolder(directory_);
#else
    return false;
#endif
}

void Diagnostics::offerCrashFolder() noexcept
{
#ifdef _WIN32
    try {
        if (!crashPending()) return;
        event("Previous crash notice offered");
        const SDL_MessageBoxButtonData buttons[] = {
            {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Show crash folder"},
            {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Dismiss"}
        };
        const SDL_MessageBoxData notice{SDL_MESSAGEBOX_WARNING, nullptr, "Laughing Waffle closed unexpectedly",
            "A crash report was saved on this device. You can open the folder to inspect it.", 2, buttons, nullptr};
        int choice = -1;
        if (!SDL_ShowMessageBox(&notice, &choice)) {
            warning("Could not display previous crash notice");
            return;
        }
        if (choice == 1 && !openFolder()) {
            warning("Could not open crash folder");
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, "Could not open the crash folder",
                "Try again the next time you launch the game.", nullptr);
            return;
        }
        acknowledgeCrashes();
        event(choice == 1 ? "Crash folder opened" : "Crash notice dismissed");
    } catch (...) {
        warning("Could not read previous crash reports");
    }
#endif
}

std::string Diagnostics::bundle(std::string_view preferencesJson)
{
    if (!available()) throw std::runtime_error("Diagnostics directory unavailable");
    const auto name = "diagnostics-" + session_ + "-" + std::to_string(++bundles_) + ".zip";
    const auto archive = directory_ / name;
    auto temporary = archive;
    temporary += ".tmp";
    try {
        writeDiagnosticsZip(temporary, bundleInputs(directory_), preferencesJson);
        fs::rename(temporary, archive);
        event("Diagnostics ZIP created");
    } catch (...) {
        discardFile(temporary);
        warning("Could not create diagnostics ZIP");
        throw;
    }
    return name;
}

}
