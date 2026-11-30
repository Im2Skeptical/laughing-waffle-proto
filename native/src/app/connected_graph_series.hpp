#pragma once

#include "ui/forecast_chart.hpp"

namespace waffle::connected {

using Ink = std::array<std::uint8_t, 3>;

struct Legend {
    const char* name;
    const char* colour;
    Ink ink;
    const char* help;
    float minimumScale = 1;
    const char* unit = "";
};

inline constexpr std::array<Legend, std::tuple_size_v<SeriesValues>> legends{{
    {"Population", "#d6e5aa", {196, 219, 140}, "People of every residency and age in this scope."},
    {"Food", "#eed398", {228, 188, 107}, "Food held as loose or preserved Stock."},
    {"Currency", "#f1cf82", {237, 190, 93}, "Currency held in Stock."},
    {"Faith", "#dbc9f2", {194, 165, 228}, "Faith tiers weighted by population, from no Faith to Diamond.", 100, "%"},
    {"Happiness", "#a9dbc7", {132, 203, 173}, "Happiness weighted by population, from distressed to flourishing.", 100, "%"},
    {"Housing", "#adcce4", {145, 190, 223}, "Places available in completed Housing."},
    {"Villagers", "#dfe7b9", {208, 223, 150}, "Residents with Villager status, including children and elders."},
    {"Strangers", "#e7b8d4", {214, 146, 186}, "Residents with Stranger status, including children and elders."},
    {"Free Villager workers", "#b3d89c", {153, 204, 130}, "Villager adults and elders remaining after Practice staffing."},
    {"Free Stranger workers", "#c9a9a4", {196, 149, 138}, "Stranger adults and elders remaining after Practice staffing."},
    {"Loyal share", "#afe0dc", {124, 204, 200}, "Share of local residents allied to the holder.", 100, "%"},
    {"Holding Force", "#e9b997", {218, 157, 118}, "Force available to the holder in this region."},
    {"Required Force", "#e69a89", {215, 133, 113}, "Force needed to hold the region at its current loyal share."},
    {"Unrest left", "#eea590", {220, 127, 105}, "Game years remaining before local Unrest ends.", 1, " y"},
    {"Total population", "#decaff", {166, 134, 215}, "All residents in this scope, including those in unheld towns."},
    {"Crown population", "#e2a986", {193, 122, 87}, "Everyone living in Crown-controlled territory, regardless of allegiance."},
    {"Player population", "#efd395", {194, 151, 58}, "Everyone living in player-controlled territory, regardless of allegiance."},
    {"Prestige", "#f2d386", {237, 190, 93}, "Civilization Prestige available for Vassal decisions."},
    {"Controlled", "#d6e5aa", {196, 219, 140}, "Regions controlled by your Civilization."},
    {"Chaos", "#efa899", {223, 129, 111}, "Accumulated Chaos available to drive new Monster Spawns."},
    {"Monsters", "#efa899", {184, 78, 78}, "Active Monsters on the map.", 15},
    {"Chaos Income", "#f2c488", {232, 154, 85}, "Chaos pressure generated in the last resolved Faith phase."},
    {"Chaos Resistance", "#ade0d7", {115, 201, 200}, "Chaos Resistance from population Faith and phase modifiers."},
}};

constexpr std::size_t index(Series series) { return static_cast<std::size_t>(series); }
Ink graphInk(GraphLine line, const timegraph::StockCatalog* catalog);
std::string graphName(GraphLine line, const timegraph::StockCatalog* catalog);

}
