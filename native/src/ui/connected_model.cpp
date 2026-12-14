#include "connected_model.hpp"

#include "sim/settlement/mandates.hpp"
#include "sim/state/runtime_state.hpp"

#include <algorithm>

namespace waffle::connected {

std::span<const DevelopmentStep> developmentSteps()
{
    // Share the projection across the map, board and Practice Reform. The
    // regional settings own the unlock schedule, including the initial slots.
    static const auto steps = [] {
        namespace regional = sim::regional;
        constexpr std::array tiers{"Bronze", "Silver", "Gold", "Diamond"};
        std::array<DevelopmentStep, regional::settings.size()> result;
        for (unsigned i = 0; i < result.size(); ++i) {
            const auto& stage = regional::settings[i];
            std::vector<std::string> needs;
            for (auto need : stage.needs) {
                needs.emplace_back(need == regional::Need::edible ? "Full meals" :
                    std::to_string(stage.needAmount) + " " + std::string(regional::need_names[static_cast<unsigned>(need)]));
            }
            result[i] = {std::string(stage.name), tiers[i], std::move(needs), stage.cap, stage.slots,
                i, stage.threshold, regional::advance_moons};
        }
        return result;
    }();
    return steps;
}

const DevelopmentStep* practiceUnlock(std::size_t slotIndex)
{
    for (const auto& step : developmentSteps())
        if (slotIndex < step.slots) return &step;
    return nullptr;
}

std::string RegionalStage::summary() const
{
    return name + " · " + std::to_string(slots) + " slots · " + tier;
}

std::string RegionalStage::destination() const
{
    const auto steps = developmentSteps();
    if (rank + 1 >= steps.size()) return name + " · Fully developed";
    const auto& next = steps[rank + 1];
    return name + " to " + next.name + " · " + std::to_string(streak) + "/" + std::to_string(next.moons) + " moons";
}

RegionalStage readRegionalStage(const sim::RuntimeState& state, std::size_t region)
{
    const auto& regionState = state.regionalStages->regions.at(region);
    const auto& step = developmentSteps()[static_cast<unsigned>(regionState.stage)];
    constexpr std::array glyphs{"I", "II", "III", "IV"};
    return {step.name, glyphs[step.rank], step.tier, step.cap, step.slots, step.rank, regionState.needStreak};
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
