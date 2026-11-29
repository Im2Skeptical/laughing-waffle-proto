#pragma once

#include <SDL3/SDL_render.h>

#include <filesystem>
#include <string>
#include <string_view>

namespace waffle::connected::diagnostics_platform {

unsigned processId();
std::string operatingSystem();
std::string gpu(SDL_Renderer* renderer, std::string_view backend);

#if defined(_WIN32)
void installCrashFilter(const std::filesystem::path& base, const std::filesystem::path& log);
void removeCrashFilter();
bool openFolder(const std::filesystem::path& path) noexcept;
#endif

}
