#pragma once

#include <SDL3/SDL_render.h>

#include <chrono>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <mutex>
#include <string>
#include <string_view>

namespace waffle::connected {

class Diagnostics {
public:
    Diagnostics() = default;
    ~Diagnostics();
    Diagnostics(const Diagnostics&) = delete;
    Diagnostics& operator=(const Diagnostics&) = delete;

    void start(const std::filesystem::path& dataDirectory) noexcept;
    bool available() const { return !directory_.empty(); }
    void phase(std::string_view name) noexcept;
    void startupFailure(const std::exception& failure) noexcept;
    static std::string_view exceptionText(const std::exception& failure) noexcept;
    void graphics(SDL_Window* window, SDL_Renderer* renderer) noexcept;

    // Pass application-owned text and technical values only. External errors,
    // paths, command lines and save contents belong outside this interface.
    void event(std::string_view text) noexcept;
    void warning(std::string_view text) noexcept;
    void error(std::string_view text) noexcept;

    bool crashPending() const;
    void acknowledgeCrashes();
    void offerCrashFolder() noexcept;
    bool openFolder() const noexcept;
    std::string bundle(std::string_view preferencesJson);

private:
    void write(std::string_view level, std::string_view text) noexcept;
    std::filesystem::path directory_, logPath_;
    std::string session_;
    std::string_view phase_ = "entry";
    const std::chrono::steady_clock::time_point started_ = std::chrono::steady_clock::now();
    std::mutex logMutex_;
    std::FILE* log_{};
    std::size_t logSize_{};
    unsigned bundles_{};
};

}
