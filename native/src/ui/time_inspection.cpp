#include "time_inspection.hpp"

#include "sim/state/runtime_state.hpp"
#include "sim/vassal/detail.hpp"

#include <algorithm>
#include <cctype>

namespace waffle::connected {
namespace {

using namespace sim::runtime;

std::string title(std::string_view id)
{
    std::string result;
    for (const char ch : id) {
        const auto c = static_cast<unsigned char>(ch);
        if (!result.empty() && std::isupper(c)) result += ' ';
        result += result.empty() ? static_cast<char>(std::toupper(c)) : ch;
    }
    return result;
}

PhaseTotals readRegionalMoonPhase(const sim::RuntimeState& state, std::size_t phase)
{
    const auto& civ = state.hot.civilization;
    const auto current = civ.currentMoonTurn && civ.currentMoonTurn->phaseIndex >= double(phase);
    const auto& turn = current ? civ.currentMoonTurn : civ.lastMoonTurn;
    if (!turn) return {};
    PhaseTotals result{current ? PhaseTotals::Source::current : PhaseTotals::Source::previous};
    auto& [one, two, three, four] = result.values;
    for (const auto& [region, row] : state.tables.view(turn->regions)) {
        if (phase == 1 && row.food) {
            const auto& meal = state.tables.at(*row.food);
            one += meal.demand;
            two += meal.consumed;
        } else if (phase == 2) {
            if (row.birth) {
                const auto& people = state.tables.at(*row.birth).byClass.villager;
                one += people.births;
                two += people.matured;
                three += people.newElders;
            }
            if (row.death) four += state.tables.at(*row.death).byClass.villager.naturalDeaths;
        } else if (phase == 3 && row.faith) {
            one += state.tables.at(*row.faith).byClass.villager.faithShifted;
        }
    }
    if (phase == 3) {
        if (civ.chaos.lastMoonIncome) two = civ.chaos.lastMoonIncome->totalIncome.value_or(0);
        for (const auto income : state.regionalStages->lastMandateIncome) three += static_cast<double>(income);
    }
    return result;
}

}

PhaseTotals readMoonPhase(const sim::RuntimeState& state, std::size_t phase)
{
    if (state.regionalStages) return readRegionalMoonPhase(state, phase);
    const auto& civ = state.hot.civilization;
    const auto collect = [&](const MoonTurn& turn, PhaseTotals::Source source) {
        PhaseTotals report;
        auto& [one, two, three, four] = report.values;
        for (const auto& [region, row] : state.tables.view(turn.regions)) {
            switch (phase) {
            case 0: if (row.birth) {
                const auto& [a, b] = state.tables.at(*row.birth).byClass;
                one += a.births + b.births;
                two += a.matured + b.matured;
                three += a.newElders + b.newElders;
                report.source = source;
            } break;
            case 1: if (row.food) {
                const auto& food = state.tables.at(*row.food);
                one += food.demand;
                two += food.consumed;
                three += food.byClass.villager.migrants + food.byClass.stranger.migrants;
                report.source = source;
            } break;
            case 2: if (row.housing) {
                const auto& housing = state.tables.at(*row.housing);
                one += housing.population;
                two += housing.capacity;
                three += housing.migrants;
                report.source = source;
            } break;
            case 3: if (row.faith) {
                const auto& [a, b] = state.tables.at(*row.faith).byClass;
                one += static_cast<int>(a.faithShifted) + static_cast<int>(b && b->faithShifted);
                two += a.displaced + (b ? b->displaced : 0);
                report.source = source;
            } break;
            case 4: if (row.migration) report.source = source; break;
            case 5: if (row.death) {
                const auto& death = state.tables.at(*row.death);
                one += death.arrivalDeaths;
                two += death.hardshipDeaths;
                three += death.byClass.villager.naturalDeaths + death.byClass.stranger.naturalDeaths;
                four += death.storedFoodRot + death.looseFoodRot;
                report.source = source;
            } break;
            }
        }
        if (phase == 3 && civ.chaos.lastMoonIncome) three = civ.chaos.lastMoonIncome->totalIncome.value_or(0);
        if (phase == 4) {
            if (turn.migrationIntentSummaries)
                for (const auto& intent : state.tables.view(*turn.migrationIntentSummaries)) one += intent.requested;
            for (const auto& move : state.tables.view(turn.movements)) two += move.amount;
            for (const auto& loss : state.tables.view(turn.unresolved)) three += loss.count;
        }
        return report;
    };
    if (civ.currentMoonTurn) {
        auto report = collect(*civ.currentMoonTurn, PhaseTotals::Source::current);
        if (report.source == PhaseTotals::Source::current) return report;
    }
    if (civ.lastMoonTurn) {
        auto report = collect(*civ.lastMoonTurn, PhaseTotals::Source::previous);
        report.source = PhaseTotals::Source::previous;
        return report;
    }
    return {};
}

std::vector<Tenure> readTenures(const sim::RuntimeState& state)
{
    const auto& lineage = state.hot.civilization.vassalLineage;
    const auto actors = state.tables.view(lineage.vassalsById);
    std::vector<Tenure> tenures;
    for (const auto id : state.tables.view(lineage.selectedVassalIds)) {
        const auto actor = std::ranges::find(actors, id, &Entry<VassalId, Vassal>::key);
        if (actor == actors.end()) continue;
        const auto& vassal = actor->value;
        const auto end = vassal.endSec ? vassal.endSec : vassal.deathSec;
        auto& tenure = tenures.emplace_back(Tenure{std::string(state.name(id)),
            "Vassal " + std::to_string(tenures.size() + 1), static_cast<Second>(vassal.selectedSec),
            end ? std::optional(static_cast<Second>(*end)) : std::nullopt, {}});
        const auto& graph = sim::vassal::detail::read(state, vassal.lifeMap.graph);
        state.histories.at(vassal.lifeEvents.row).for_each([&](const auto& row, const auto& page) {
            const auto kind = state.name(row.kind);
            if (kind == "selected" || (row.nodeId && kind != "nodeEntered")) return;
            std::string label;
            if (row.nodeId) {
                const auto node = std::ranges::find(graph.nodes, state.name(*row.nodeId), &sim::browser::LifeMapGraphNode::id);
                if (node != graph.nodes.end()) {
                    if (node->signatureNode) label = node->signatureNode->label;
                    else {
                        using namespace sim::vassal::detail;
                        const auto family = std::ranges::find(nodeFamilyLabels, node->family, &NodeFamilyLabel::id);
                        label = family == std::end(nodeFamilyLabels) ?
                            title(node->family) : std::string(family->label);
                    }
                    label.insert(0, "Entered ");
                }
            }
            if (label.empty()) label = row.text ? std::string(page.text.at(row.text->value)) : title(kind);
            const auto second = static_cast<Second>(row.tSec);
            // Keep same-second events together so the label and hit target agree.
            if (!tenure.events.empty() && tenure.events.back().second == second)
                tenure.events.back().label += " · " + label;
            else tenure.events.push_back({second, std::move(label)});
        });
    }
    return tenures;
}

}
