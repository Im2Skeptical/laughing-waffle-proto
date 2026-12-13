#include "build_identity.hpp"

#include "build_profile.hpp"
#include "core/json.hpp"
#include "game_build_info.hpp"
#include "sdl_asset_file.hpp"

#include <SDL3/SDL.h>

#include <array>
#include <exception>

#ifndef WAFFLE_BUILD_CHANNEL
#define WAFFLE_BUILD_CHANNEL "desktop"
#endif

namespace waffle {
namespace {

using core::json::Value;

constexpr std::array rulesets{
	std::pair{"standard", NewGameRuleset::standard},
	std::pair{"regional-stages", NewGameRuleset::regionalStages},
};

std::string text(const Value* value)
{
	return value && value->kind() == Value::Kind::string ? value->as_string() : std::string();
}

const Value* field(const Value* object, std::string_view key)
{
	return object && object->kind() == Value::Kind::object ? object->find(key) : nullptr;
}

void append(std::string& line, std::string_view part)
{
	if (part.empty()) return;
	if (!line.empty()) line += " · ";
	line += part;
}

Value deployRecord()
{
	if (const auto& root = assetOverlayRoot(); !root.empty()) {
		const std::string path = root + "deploy.json";
		SDL_PathInfo info{};
		if (SDL_GetPathInfo(path.c_str(), &info)) {
			try { return core::json::parse(readAsset(path.c_str())); }
			catch (const std::exception&) { SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Unreadable deploy record"); }
		}
	}
	return {};
}

std::string readableBranch(std::string_view branch)
{
	for (const std::string_view prefix : {"t3-", "t3/", "proto-", "proto/"})
		if (branch.starts_with(prefix)) branch.remove_prefix(prefix.size());
	if (branch == "main") return "Main game";
	if (branch.empty() || branch == "HEAD") return "Laughing Waffle";
	std::string title(branch);
	for (auto& c : title) {
		if (c == '-' || c == '/' || c == '_') c = ' ';
		else if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
	}
	if (title.front() >= 'a' && title.front() <= 'z') title.front() -= 'a' - 'A';
	return title;
}

} // namespace

std::optional<NewGameRuleset> parseNewGameRuleset(std::string_view id)
{
	for (const auto& [name, ruleset] : rulesets)
		if (id == name) return ruleset;
	return std::nullopt;
}

NewGameRuleset profileNewGameRuleset()
{
	return parseNewGameRuleset(buildProfile::newGame).value();
}

const BuildLabel& buildLabel()
{
	// The overlay only changes between launches, so read it once.
	static const BuildLabel label = [] {
		const auto record = deployRecord();
		auto branch = text(field(&record, "branch"));
		if (branch.empty()) branch = connected::buildBranch;
		auto revision = text(field(&record, "revision"));
		if (revision.empty()) revision = connected::shortBuildCommit;
		BuildLabel result{text(field(&record, "title")), {}};
		if (result.title.empty()) result.title = buildProfile::title;
		if (result.title.empty()) result.title = readableBranch(branch);
		const std::string_view channel = WAFFLE_BUILD_CHANNEL;
		if (channel != "desktop") append(result.detail, channel);
		append(result.detail, branch);
		append(result.detail, revision);
		const auto* lanes = field(&record, "lanes");
		for (const std::string_view lane : {"code", "ui", "art"}) {
			const auto hash = text(field(field(lanes, lane), "hash"));
			if (!hash.empty()) append(result.detail, std::string(lane) + " " + hash.substr(0, 7));
		}
		return result;
	}();
	return label;
}

} // namespace waffle
