#include "asset_overlay.hpp"

#include <SDL3/SDL.h>

namespace waffle {

const std::string& assetOverlayRoot() {
#if defined(WAFFLE_ASSET_OVERLAY) && defined(SDL_PLATFORM_ANDROID)
	static const std::string root = [] {
		const char* external = SDL_GetAndroidExternalStoragePath();
		return external ? std::string(external) + "/overlay/" : std::string();
	}();
#else
	static const std::string root;
#endif
	return root;
}

std::string assetPath(const std::string& path) {
	const auto& root = assetOverlayRoot();
	if (root.empty() || path.empty() || path.front() == '/' || ("/" + path + "/").find("/../") != std::string::npos) {
		return path;
	}
	std::string candidate = root + path;
	SDL_PathInfo info{};
	if (SDL_GetPathInfo(candidate.c_str(), &info) && info.type == SDL_PATHTYPE_FILE) return candidate;
	return path;
}

} // namespace waffle
