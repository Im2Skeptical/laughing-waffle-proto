#pragma once

#include "connected_markup.hpp"
#include "ui/connected_model.hpp"

namespace waffle::connected::markup {

inline std::string country(const Region& region)
{
    constexpr std::array names{"plain", "mountain", "forest", "plain", "island", "marsh"};
    return std::string("country-") + names.at(region.biome);
}

// Use the same silhouettes on the ledger, the locked foundation and the
// active growth objective. The small crest retains a four-step scale.
inline std::string skyline(unsigned rank)
{
    return "<span class=\"skyline rank-" + std::to_string(rank) + "\" aria-hidden=\"true\"></span>";
}

inline std::string unlockHelp(const DevelopmentStep& step)
{
    auto help = step.name + " opens Practice slot " + std::to_string(step.slots) + ". Maintain " +
        std::to_string(step.threshold) + " residents and these supplies for " + std::to_string(step.moons) +
        " consecutive moons.";
    for (const auto& requirement : step.requirements) help += " " + requirement + ".";
    return help;
}

inline std::string foundation(const DevelopmentStep& step, bool inspect)
{
    auto html = "<div class=\"foundation\">" + skyline(step.rank) +
        "<strong>" + escape(step.name) + (inspect ? "  ›" : "") + "</strong><span>" +
        std::to_string(step.threshold) + " residents</span>";
    for (const auto& requirement : step.requirements)
        html += "<span class=\"foundation-goods\">" + escape(requirement) + "</span>";
    return html + "<span class=\"proving-time\">" + std::to_string(step.moons) + " moons</span></div>";
}

}
