#pragma once

#include "sim/step/replay.hpp"

namespace waffle::tools {

enum class BotPolicy { greedy, free, script };
inline constexpr std::array<std::string_view, 3> bot_policy_names{"greedy", "free", "script"};
inline constexpr unsigned bot_horizon_years = 12;

struct BotForecast {
    std::uint64_t alternatives{}, seconds{};
    double milliseconds{};
};

struct BotDecision {
    std::vector<sim::Action> actions;
    double mostExpensiveOffer{};
};

BotDecision choose_bot_actions(const sim::RuntimeState& state, BotPolicy policy,
                               double yearSeconds, BotForecast& forecast);
core::json::Value play_regional_bot(sim::RuntimeState state, std::uint32_t seed, BotPolicy policy,
                                   unsigned years, bool checkReplay);

}
