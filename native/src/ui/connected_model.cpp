#include "connected_model.hpp"

#include "sim/settlement/mandates.hpp"
#include "sim/state/runtime_state.hpp"

#include <algorithm>

namespace waffle::connected {

std::string RegionalStage::summary() const
{
    return name + ": " + std::to_string(slots) + " slots, " + tier;
}

RegionalStage readRegionalStage(const sim::RuntimeState& state, std::size_t region)
{
    const auto stage = state.regionalStages->regions.at(region).stage;
    const auto& settings = sim::regional::settings_for(stage);
    constexpr std::array glyphs{"I", "II", "III", "IV"};
    constexpr std::array tiers{"Bronze", "Silver", "Gold", "Diamond"};
    const auto rank = static_cast<unsigned>(stage);
    return {std::string(settings.name), glyphs[rank], tiers[rank], settings.cap, settings.slots, rank};
}

std::string mandateRule(const sim::RuntimeState& state, std::string_view id)
{
    const auto* definition = sim::regional::find_mandate(state, id);
    if (!definition) return {};
    constexpr std::array rules{
        "Joyful and Content loyal residents earn Prestige.",
        "Established holdings earn Prestige. Higher stages count more.",
        "Earn Prestige from holdings that supply all their needs.",
        "Towns and Cities spend Currency to earn Prestige.",
        "Earn Prestige when Resistance contains Creep.",
        "Residents with higher Faith earn more Prestige.",
        "Research gained since the last Rite earns Prestige.",
        "Repelling Monster attacks earns Prestige."
    };
    return rules[static_cast<unsigned>(definition->key)];
}

RealmBoard readRealmBoard(const sim::RuntimeState& state)
{
    const auto& realm = *state.regionalStages;
    const auto active = sim::regional::mandate_slots(state);
    RealmBoard result;
    for (std::size_t i = 0; i < realm.realmBoard.size(); ++i) {
        if (const auto id = realm.realmBoard[i]) {
            const auto& definition = sim::regional::mandate_definition(state, *id);
            result.push_back({std::string(definition.label), mandateRule(state, definition.id),
                realm.lastMandateIncome[i], i < active, std::string(definition.id)});
        } else if (i < active) result.push_back({{}, {}, 0, true});
        else result.push_back({});
    }
    while (!result.empty() && !result.back().active && result.back().label.empty()) result.pop_back();
    return result;
}

const Region* Selection::selected(const Snapshot* snapshot) const
{
    if (!snapshot) return nullptr;
    const auto match = std::ranges::find(snapshot->regions, region, &Region::id);
    return match == snapshot->regions.end() ? nullptr : &*match;
}

void Selection::select(std::string id)
{
    region = std::move(id);
    card.reset();
    destination.reset();
}

bool Selection::inspect(const Snapshot* snapshot, std::size_t slot)
{
    const auto* site = selected(snapshot);
    if (!site || slot >= site->cards.size() || site->cards[slot].id.empty()) return false;
    card = slot;
    destination.reset();
    return true;
}

bool Selection::stage(const Snapshot* snapshot, std::size_t slot)
{
    const auto* site = selected(snapshot);
    if (!site || !card || slot == *card || slot >= site->cards.size() || site->cards[slot].locked) return false;
    destination = slot;
    return true;
}

}
