#pragma once

#include "ui/life_map.hpp"

namespace waffle::connected {

std::string vassalHud(const LifeReading&);
std::string candidateCards(const LifeReading&, std::string_view selected, bool dossier, bool disabled);
std::string candidateDetails(const LifeReading&, const LifeCandidate&);
std::string prestigeLedger(const VassalStatus&);
std::string heirloomInventory(const VassalStatus&, std::string_view section, bool nextPage);
std::string nodeInspection(const LifeReading&, const LifeNode&);
std::string lifeRecap(const LifeResolution&, const std::array<Second, 4>& calendar);
std::string_view crossroadsMode(const LifeChoice&);

}
