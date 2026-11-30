#pragma once

#include <string>

namespace waffle {

// Dev Android builds (WAFFLE_ASSET_OVERLAY) read a relative asset from the
// app's external files overlay when phone.ps1 or the in-app updater has placed
// it there, then fall back to the APK. Other builds return the path unchanged.
std::string assetPath(const std::string& path);
// The overlay directory with a trailing slash, or empty when disabled.
const std::string& assetOverlayRoot();

} // namespace waffle
