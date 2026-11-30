#pragma once

#include <array>
#include <cstddef>
#include <string_view>

namespace waffle::sim {
struct RuntimeState;

namespace vassal {
struct ResearchTier {
    std::string_view id;
    double threshold{}, chance{};
    bool unlocked{};
    bool operator==(const ResearchTier&) const = default;
};

struct ResearchProgression {
    double total{}, silverFullThreshold{};
    std::size_t tier{};
    std::array<ResearchTier, 4> tiers;
    bool operator==(const ResearchProgression&) const = default;
};

ResearchProgression research_progression(const RuntimeState& state);
}
}
