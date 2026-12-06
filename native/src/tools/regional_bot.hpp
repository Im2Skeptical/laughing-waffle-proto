#pragma once

#include "sim/step/replay.hpp"

#include <algorithm>
#include <stdexcept>

namespace waffle::tools {

enum class BotPolicy { greedy, free, script };
inline constexpr std::array<std::string_view, 3> bot_policy_names{"greedy", "free", "script"};
inline constexpr unsigned bot_horizon_years = 12;
inline constexpr unsigned regional_bot_horizon_years = 36;

struct BotForecast {
    std::uint64_t alternatives{}, seconds{};
    double milliseconds{};
};

struct BotDecision {
    std::vector<sim::Action> actions;
    double mostExpensiveOffer{};
};

// Draft order can differ from purchase order. In particular, a Structure
// offer can produce several distinct commission receipts in one checkout.
inline const sim::browser::PurchaseReceipt& latest_bot_purchase(const sim::browser::LifeMapNodeState& node)
{
    const auto& receipts = node.purchasedOffers;
    const auto receipt = std::ranges::max_element(receipts, {}, &sim::browser::PurchaseReceipt::purchaseSequence);
    if (receipt == receipts.end()) throw std::logic_error("bot purchase produced no receipt");
    return *receipt;
}

BotDecision choose_bot_actions(const sim::RuntimeState& state, BotPolicy policy,
                               double yearSeconds, BotForecast& forecast);
core::json::Value play_regional_bot(sim::RuntimeState state, std::uint32_t seed, BotPolicy policy,
                                   unsigned years, bool checkReplay);

}
