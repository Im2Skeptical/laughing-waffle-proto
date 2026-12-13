#pragma once

#include <string>
#include <string_view>
#include <optional>

namespace waffle {

enum class NewGameRuleset { standard, regionalStages };

std::optional<NewGameRuleset> parseNewGameRuleset(std::string_view id);
NewGameRuleset profileNewGameRuleset();

struct BuildLabel {
	std::string title;
	std::string detail;
};

const BuildLabel& buildLabel();

} // namespace waffle
