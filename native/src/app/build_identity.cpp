#include "build_identity.hpp"

#include "core/json.hpp"
#include "sdl_asset_file.hpp"

#include <SDL3/SDL.h>

#include <exception>
#include <string_view>

#ifndef WAFFLE_APP_VERSION
#define WAFFLE_APP_VERSION "unknown"
#endif
#ifndef WAFFLE_BUILD_CHANNEL
#define WAFFLE_BUILD_CHANNEL "desktop"
#endif

namespace waffle {
namespace {

using core::json::Value;

std::string text(const Value* value)
{
	return value && value->kind() == Value::Kind::string ? value->as_string() : std::string();
}

std::string deployDetail(const std::string& root)
{
	const std::string path = root + "deploy.json";
	SDL_PathInfo info{};
	if (!SDL_GetPathInfo(path.c_str(), &info)) return "No deploy record";
	try {
		const auto record = core::json::parse(readAsset(path.c_str()));
		std::string detail = text(record.find("branch"));
		// Slots default to the branch name (with '/' as '-'); show custom ones.
		const std::string slot = text(record.find("slot"));
		std::string slug = detail;
		for (char& c : slug) {
			const bool plain = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
				c == '.' || c == '_' || c == '-';
			if (!plain) c = '-';
		}
		if (!slot.empty() && slot != slug) detail = slot + (detail.empty() ? "" : " (" + detail + ")");
		const Value* lanes = record.find("lanes");
		for (const std::string_view lane : {"code", "ui", "art"}) {
			const Value* entry = lanes ? lanes->find(lane) : nullptr;
			const std::string hash = text(entry ? entry->find("hash") : nullptr);
			if (hash.empty()) continue;
			if (!detail.empty()) detail += " · ";
			detail += std::string(lane) + " " + hash.substr(0, 7);
		}
		return detail.empty() ? "Empty deploy record" : detail;
	} catch (const std::exception&) {
		return "Unreadable deploy record";
	}
}

} // namespace

const BuildLabel& buildLabel()
{
	// The overlay only changes between launches, so read it once.
	static const BuildLabel label = [] {
		BuildLabel result{"v" WAFFLE_APP_VERSION " · " WAFFLE_BUILD_CHANNEL, {}};
		if (const auto& root = assetOverlayRoot(); !root.empty()) result.detail = deployDetail(root);
		return result;
	}();
	return label;
}

} // namespace waffle
