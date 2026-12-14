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

inline std::string landscape(const Region& region, std::optional<unsigned> preview = {})
{
    if (!region.stage) return {};
    const auto rank = preview.value_or(region.stage->rank);
    std::string parts;
    if (rank >= 3) parts += "<span class=\"citadel\"></span>";
    if (rank >= 2) parts += "<span class=\"street\"></span>";
    parts += "<span class=\"stead\"></span>";
    if (rank >= 1) parts += "<span class=\"works\"></span>";
    parts += "<span class=\"hall\"></span>";
    if (rank >= 1) parts += "<span class=\"yard\"></span>";
    if (rank >= 2) parts += "<span class=\"wall\"></span>";
    return "<div class=\"vista " + country(region) + "\">" + parts + "</div>";
}

inline std::string tierGuide(const DevelopmentStep& step)
{
    auto html = "<h3>" + escape(step.name) + "</h3><p class=\"growth-prize\">" + std::to_string(step.slots) +
        " Practice slots · " + escape(step.tier) + " offers · Capacity " + std::to_string(step.cap) + "</p>";
    if (step.rank > 0) {
        html += "<p class=\"growth-check\">From " + escape(developmentSteps()[step.rank - 1].name) + " · " +
            std::to_string(step.threshold) + " residents · " + std::to_string(step.moons) + " consecutive moons</p>";
        for (const auto& need : step.requirements)
            html += "<p class=\"tier-supply\">" + escape(need) + "</p>";
    }
    return html;
}

inline std::string foundation(const DevelopmentStep& step, bool inspect)
{
    return "<div class=\"foundation\"><span class=\"slot-rank\">Slot " + std::to_string(step.slots) +
        "</span>" + skyline(step.rank) + "<strong>" + escape(step.name) + (inspect ? " ›" : "") +
        "</strong><span>" + std::to_string(step.threshold) + " residents</span><span class=\"proving-time\">" +
        std::to_string(step.moons) + " moons</span></div>";
}

}
