#pragma once

#include "connected_shell.hpp"

#include <functional>

namespace waffle::connected {

class View;

// Called after each update. Capture uses the same input/readout path as the
// headless run and renders the named checkpoints.
using SmokeFrame = std::function<void(const char* capture)>;
void preparePracticeShop(Session& session, Selection& selection, const SmokeFrame& frame);
void waitFor(Session& session, const std::function<bool()>& condition, const SmokeFrame& frame);
void profileStartup(Session& session, Selection& selection, Shell& shell, View& view, const SmokeFrame& frame,
                    const std::function<void(const char*)>& sample, std::uint32_t seed);
void smoke(Session& session, Selection& selection, const SmokeFrame& frame, View* view = nullptr);
void atlasCapture(Session& session, View& view, const SmokeFrame& frame);
void shellSmoke(Session& session, View& view, const SmokeFrame& frame, const SaveSlots& store);
void shellRecoverySmoke(Session& session, View& view, const SmokeFrame& frame, const SaveSlots& store);
void shellPreferencesSmoke(Session& session, View& view, const SmokeFrame& frame);
void settlementSmoke(Session& session, View& view, const SmokeFrame& frame);
void chaosSmoke(Session& session, View& view, const SmokeFrame& frame);
void researchSmoke(Session& session, View& view, const SmokeFrame& frame);
void crestSmoke(Session& session, View& view, const SmokeFrame& frame);
void runSmoke(Session& session, View& view, const SmokeFrame& frame, const SaveSlots& store);
void timeInspectionSmoke(Session& session, View& view, const SmokeFrame& frame);
void checkScreenFit(View& view, std::string_view checkpoint);
void regionalShellSmoke(Session&, View&, const SmokeFrame&, const SaveSlots&, bool fromTitle);
#if WAFFLE_DEV_CASES
void regionalLifeCaseSmoke(Session&, View&, const SmokeFrame&);
#endif
void territorySmoke(Session& session, View& view, const SmokeFrame& frame, const SaveSlots& store,
                    const std::filesystem::path& fixture);
void lifeMapSmoke(Session& session, View& view, const SmokeFrame& frame, const SaveSlots& store,
                  const std::filesystem::path& shop);
void vassalDecisionSmoke(Session& session, View& view, const SmokeFrame& frame, const SaveSlots& store,
                         const std::filesystem::path& fixtures);
void saveSmoke(const Launch& launch, const std::filesystem::path& directory);

}
