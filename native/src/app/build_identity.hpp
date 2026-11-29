#pragma once

#include <string>

namespace waffle {

// Title-screen build identity: app version and channel, then, for Android dev
// installs, the branch and per-lane hashes from the deploy record that
// native/tools/phone.ps1 writes beside the asset overlay.
struct BuildLabel {
	std::string version;
	std::string detail;
};

const BuildLabel& buildLabel();

} // namespace waffle
