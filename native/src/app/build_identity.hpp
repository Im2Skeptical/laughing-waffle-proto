#pragma once

#include <string>

namespace waffle {

// Title-screen build identity beside game_build_info.hpp's version and commit:
// the Android channel (empty on desktop) and, for dev installs, the slot or
// branch and per-lane hashes from the deploy record that phone.ps1 or the
// in-app updater writes beside the asset overlay.
struct BuildLabel {
	std::string channel;
	std::string detail;
};

const BuildLabel& buildLabel();

} // namespace waffle
