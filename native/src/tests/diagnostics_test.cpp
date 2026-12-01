#include "app/diagnostics.hpp"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdio>
#include <stdexcept>

int main(int argc, char** argv)
{
    if (argc != 3) return 2;
    const std::string_view mode(argv[1]);
    waffle::connected::Diagnostics diagnostics;
    diagnostics.start(std::filesystem::u8path(argv[2]));
    if (!diagnostics.available()) return 1;
    if (mode == "--force-crash") {
        diagnostics.phase("Forced startup crash before asset loading");
        RaiseException(0xe057a11e, EXCEPTION_NONCONTINUABLE, 0, nullptr);
        return 2;
    }
    if (mode == "--rotate") {
        const std::string message(512, 'x');
        for (int i = 0; i < 800; ++i) diagnostics.event(message);
        diagnostics.warning(R"(Failed while reading C:\Users\private\canary.json)");
        diagnostics.startupFailure(std::runtime_error("rect has a negative size"));
        diagnostics.startupFailure(std::runtime_error(R"(Could not read C:\Users\private\canary.json)"));
        diagnostics.startupFailure(std::runtime_error("player-canary"));
        return 0;
    }
    if (!diagnostics.crashPending()) return 1;
    if (mode == "--offer-crash") {
        diagnostics.offerCrashFolder();
        return diagnostics.crashPending() ? 1 : 0;
    }
    if (mode == "--check-and-bundle") {
        diagnostics.acknowledgeCrashes();
        if (diagnostics.crashPending()) return 1;
        std::puts(diagnostics.bundle(R"({"reducedMotion":true})").c_str());
        return 0;
    }
    return 2;
}
