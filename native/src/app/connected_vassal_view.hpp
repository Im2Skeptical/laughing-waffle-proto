#pragma once

#include "ui/life_map.hpp"

namespace waffle::connected {

std::string vassalHud(const LifeReading&);
std::string decisionCard(std::size_t index, const LifeChoice&, bool selected, bool disabled);
std::string decisionPreview(const LifePreview&);
std::string lifeRecap(const LifeResolution&, Second year, Second season, bool terminal, bool continuingCampaign);

}
