#pragma once

#include "ui/life_map.hpp"

namespace waffle::connected {

std::string vassalHud(const LifeReading&);
std::string candidateCards(const LifeReading&, std::string_view selected, bool dossier);
std::string candidateDetails(const LifeReading&, const LifeCandidate&, bool atlas, bool disabled);
std::string prestigeLedger(const VassalStatus&);
std::string heirloomInventory(const VassalStatus&, std::string_view section);
std::string nodeInspection(const LifeReading&, const LifeNode&);
std::string decisionCard(std::size_t index, const LifeChoice&, bool selected, bool disabled);
std::string decisionPreview(const LifePreview&);
std::string lifeRecap(const LifeResolution&, Second year, Second season, bool terminal, bool continuingCampaign);

}
