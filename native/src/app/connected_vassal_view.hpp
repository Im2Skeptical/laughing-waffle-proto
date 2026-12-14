#pragma once

#include "ui/life_map.hpp"

#include <functional>
#include <string_view>

namespace waffle::connected {

std::string vassalHud(const LifeReading&, const std::function<std::string(std::string_view)>& icon);
std::string candidateCards(const LifeReading&, std::string_view selected, bool disabled);
std::string candidateDossier(const LifeReading&, const LifeCandidate&,
    const std::function<std::string(std::string_view)>& icon);
std::string prestigeLedger(const VassalStatus&);
std::string heirloomInventory(const VassalStatus&, std::string_view section, bool nextPage);
std::string pausedRelic(const LifeReading&, const std::vector<std::size_t>& picks, bool reviewing, bool disabled);
std::string nodeInspection(const LifeReading&, const LifeNode&);
std::string lifeRecap(const LifeResolution&, const std::array<Second, 4>& calendar);
std::string_view crossroadsMode(const LifeChoice&);

}
