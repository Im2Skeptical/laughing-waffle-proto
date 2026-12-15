#include "card_model.hpp"

#include "sim/vassal/detail.hpp"

#include <array>
#include <cmath>
#include <sstream>

namespace waffle::connected {

std::string variableStockFormula(const sim::browser::PracticeEffectgenerateStock& effect, std::string_view activation)
{
    using sim::vassal::detail::decimal;
    if (effect.amount != 0 || effect.seasonAmounts) return {};
    if (effect.populationBand.value_or(0) > 0)
        return "1 per " + decimal(*effect.populationBand) + " residents, up to 3 before Structure bonuses";
    if (effect.localDeathScale.value_or(false))
        return "1 per local death this moon, up to " + decimal(effect.localDeathCap.value_or(2));
    if (effect.externalConnectionScale.value_or(false))
        return "1 per road to an external holding, up to 3";
    if (effect.activationAmounts && effect.historyScale == "deathsSinceSpring") {
        if (activation == "season" && effect.activationAmounts->season)
            return decimal(*effect.activationAmounts->season) + ", plus 1 if anyone here has died since last Spring";
        if (activation == "death" && effect.activationAmounts->death)
            return decimal(*effect.activationAmounts->death) + " if anyone here dies this moon";
    }
    return {};
}

namespace {
using namespace sim::vassal::detail;

std::string lower(std::string value)
{
    for (auto& c : value) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return value;
}

std::string title(std::string value)
{
    if (!value.empty() && value.front() >= 'a' && value.front() <= 'z') value.front() -= 'a' - 'A';
    return value;
}

std::string join(const std::vector<std::string>& values, std::string_view separator = " / ")
{
    std::string result;
    for (const auto& value : values) {
        if (!result.empty()) result += separator;
        result += value;
    }
    return result;
}

void addInputs(CardReading& card, std::string_view label, const sim::browser::ConstructionConsume& stock)
{
    for (const auto& entry : stock) {
        const auto trait = entry.traits.empty() ? "" : lower(entry.traits.front());
        card.inputs.push_back({trait.empty() ? "stock" : "stock-" + trait,
            std::string(label), decimal(entry.amount) + " " + join(entry.traits)});
        card.traits.insert(card.traits.end(), entry.traits.begin(), entry.traits.end());
    }
}

void stockOutput(CardReading& card, const sim::browser::PracticeDefinition& def)
{
    using namespace sim::browser;
    std::vector<const PracticeEffectgenerateStock*> stock;
    for (const auto& effect : def.effects) {
        if (const auto* output = std::get_if<PracticeEffectgenerateStock>(&effect)) stock.push_back(output);
        else if (const auto* research = std::get_if<PracticeEffectresearch>(&effect))
            card.figures.push_back({"research", "Research", "+" + decimal(research->amount)});
    }
    if (stock.empty()) return;

    using PhaseAmount = std::optional<double> ActivationAmounts::*;
    constexpr std::pair<std::string_view, PhaseAmount> phases[] = {
        {"season", &ActivationAmounts::season}, {"birth", &ActivationAmounts::birth},
        {"food", &ActivationAmounts::food}, {"housing", &ActivationAmounts::housing},
        {"faith", &ActivationAmounts::faith}, {"migration", &ActivationAmounts::migration},
        {"death", &ActivationAmounts::death}, {"charge", &ActivationAmounts::charge},
        {"passive", &ActivationAmounts::passive}, {"crisis", &ActivationAmounts::crisis}
    };
    using SeasonAmount = std::optional<double> SeasonAmounts::*;
    constexpr std::pair<std::string_view, SeasonAmount> seasons[] = {
        {"spring", &SeasonAmounts::spring}, {"summer", &SeasonAmounts::summer},
        {"autumn", &SeasonAmounts::autumn}, {"winter", &SeasonAmounts::winter}
    };
    std::vector<std::pair<std::string_view, double>> amounts;
    const auto add = [&](std::string_view timing, PhaseAmount phase, SeasonAmount season = nullptr) {
        double total = 0;
        for (const auto* effect : stock) {
            auto amount = effect->amount;
            if (season && effect->seasonAmounts) amount = ((*effect->seasonAmounts).*season).value_or(amount);
            if (phase && effect->activationAmounts) amount = ((*effect->activationAmounts).*phase).value_or(amount);
            total += amount;
        }
        amounts.emplace_back(timing, total);
    };
    const auto addActivation = [&](std::string_view activation) {
        const auto phase = std::ranges::find_if(phases, [activation](const auto& row) { return row.first == activation; });
        const auto member = phase == std::end(phases) ? nullptr : phase->second;
        if (activation != "season") add(activation, member);
        else for (const auto& [name, season] : seasons) {
            if (!def.activation.seasonKeys || def.activation.seasonKeys->empty() ||
                std::ranges::find(*def.activation.seasonKeys, name) != def.activation.seasonKeys->end()) add(name, member, season);
        }
    };
    addActivation(def.activation.type);
    if (def.mode != "charge" && def.activation.also)
        for (const auto& phase : *def.activation.also) addActivation(phase);
    std::vector<std::string> values;
    const bool variable = std::ranges::any_of(stock, [&](const auto* effect) {
        return !variableStockFormula(*effect, def.activation.type).empty();
    });
    for (const auto& [timing, amount] : amounts)
        values.push_back((amounts.size() > 1 ? title(std::string(timing)) + " " : "") + (variable ? "X" : decimal(amount)));
    const CardFigure figure{def.stockTraits.empty() ? "stock" : "stock-" + lower(def.stockTraits.front()),
        "Stock output", join(values) + (def.stockTraits.empty() ? "" : " · " + join(def.stockTraits))};
    card.figures.insert(card.figures.begin(), figure);
}

template<class Def>
CardReading cardReading(const Def& def, std::string_view tier)
{
    CardReading result;
    result.id = def.id;
    result.name = def.label;
    result.tier = tier.empty() ? def.minimumQuality : std::string(tier);
    result.pool = def.pool;
    result.tags = result.traits = def.tags;
    result.rule = def.ui.rule;
    result.flavor = def.flavor.value_or("");
    if constexpr (std::is_same_v<Def, sim::browser::PracticeDefinition>) {
        result.kind = "practice";
        result.type = def.mode == "charge" ? "charge" : "cycle";
        stockOutput(result, def);
        if (def.stockCapacity > 0) result.figures.push_back({"stock-storage", "Base Stock capacity",
            decimal(def.stockCapacity + static_cast<double>(quality_index(result.tier)))});
        if (def.workerCapacity > 0 || def.scholarRequired.value_or(false))
            result.figures.push_back({"staff", "Staffing", decimal(def.workerCapacity) + " workers" +
                (def.scholarRequired.value_or(false) ? " · Scholar required" : "")});
        result.traits.insert(result.traits.end(), def.stockTraits.begin(), def.stockTraits.end());
        addInputs(result, "Requires", def.require);
        addInputs(result, "Consumes", def.consume);
        if (def.charge) {
            result.trigger = def.charge->triggerText;
            result.discharge = def.charge->dischargeText;
            result.chargeThreshold = def.charge->threshold;
            result.chargeGain = def.charge->gain;
        } else {
            const auto& activation = def.activation;
            auto timing = activation.seasonKeys ? join(*activation.seasonKeys) : activation.type;
            if (activation.also) timing += " / " + join(*activation.also);
            if (def.cadenceMoons) timing += " · every " + decimal(*def.cadenceMoons) + " moons";
            result.figures.push_back({"activation", "Activation", title(timing)});
        }
    } else {
        result.kind = result.type = "structure";
        result.cycles = def.construction.cycles;
        result.figures.push_back({"hourglass", "Construction", decimal(result.cycles) + " cycles · " +
            title(def.construction.activation.type)});
        result.figures.push_back({"stock-construction", "Footprint", decimal(def.footprint) +
            (def.footprint == 1 ? " space" : " spaces")});
        if (def.specialistGate.value_or(0) > 0) result.figures.push_back({"staff", "Requires",
            decimal(*def.specialistGate) + (def.pool == "scholar" ? " Scholars" : " Warriors")});
        addInputs(result, "Per cycle", def.construction.consume);
        if (def.upkeep) addInputs(result, "Upkeep · " + title(def.upkeep->activation), def.upkeep->consume);
    }
    std::ranges::sort(result.traits);
    result.traits.erase(std::unique(result.traits.begin(), result.traits.end()), result.traits.end());
    result.search = result.name + " " + result.pool + " " + result.kind + " " + result.type + " " +
        result.rule + " " + result.trigger + " " + result.discharge + " " + join(result.traits);
    for (const auto& figure : result.figures) result.search += " " + figure.label + " " + figure.value;
    result.search = lower(std::move(result.search));
    return result;
}
}

namespace {

// Browser MECHANICS effect bindings, in PracticeEffect variant order.
constexpr std::array<std::string_view, 16> effectIcons{"", "monster", "stock", "", "research", "population",
    "housingCapacity", "food", "faith", "prestige", "activation", "support", "hourglass", "food", "population", "support"};
// Browser MECHANICS event bindings, in TriggerClause variant order.
constexpr std::array<std::pair<std::string_view, std::string_view>, 18> triggerEvents{{
    {"monsterSpawn", "monster"}, {"monsterPressure", "monster"}, {"stockGenerated", "stock"},
    {"stockConsumed", "stock"}, {"chaosIncreased", "chaos"}, {"candidateDevelopment", "development"},
    {"supportContributed", "support"}, {"martialActionResolved", "support"}, {"populationDied", "death"},
    {"monsterDestroyed", "monster"}, {"defenseSucceeded", "defense"}, {"practiceInstalled", "stock"},
    {"dangerSurvived", "danger"}, {"campaignWon", "campaign"}, {"externalTrade", "trade"},
    {"challengeCompleted", "challenge"}, {"settlementLost", "death"}, {"crisisResolved", "danger"}}};
constexpr std::array<std::string_view, 4> seasonNames{"spring", "summer", "autumn", "winter"};
constexpr std::array<std::string_view, 6> moonPhases{"birth", "food", "housing", "faith", "migration", "death"};

double round2(double value) { return std::round(value * 100) / 100; }

double cycleFill(const sim::RuntimeState& state, std::string_view activation,
    const std::optional<sim::browser::StringArray>& seasonKeys, std::string* nextSeason)
{
    const auto time = std::max(0.0, static_cast<double>(state.hot.tSec));
    if (activation == "season") {
        const auto duration = state.hot.seasonDurationSec > 0 ? state.hot.seasonDurationSec : 8.0;
        const auto relevant = [&](std::size_t index) {
            const auto name = seasonNames[index % seasonNames.size()];
            return !seasonKeys || seasonKeys->empty() || std::ranges::find(*seasonKeys, name) != seasonKeys->end();
        };
        // The opening spring has no season-change event; its first repeat is year 2.
        const auto boundary = static_cast<std::size_t>(std::floor(time / duration)) + 1;
        auto next = boundary, previous = boundary - 1;
        while (!relevant(next)) ++next;
        while (previous > 0 && !relevant(previous)) --previous;
        if (nextSeason) *nextSeason = seasonNames[next % seasonNames.size()];
        return (time - previous * duration) / ((next - previous) * duration);
    }
    if (time <= 0) return 0;
    const auto phase = std::max(1.0, std::floor(state.compiledContent->settings().phaseDurationSec));
    const auto period = phase * moonPhases.size();
    const auto found = std::ranges::find(moonPhases, activation);
    const auto offset = 1 + (found == moonPhases.end() ? 0 : found - moonPhases.begin()) * phase;
    return std::fmod(std::fmod(time - offset, period) + period, period) / period;
}

PieceFace practiceFace(const sim::RuntimeState& state, const sim::browser::PracticeDefinition& def, std::string tier)
{
    PieceFace face;
    face.id = def.id;
    face.name = def.label;
    face.kind = "practice";
    face.tier = std::move(tier);
    face.category = def.category.value_or("resource");
    face.lane = def.lane;
    face.source = def.source.icon;
    face.stockTraits = def.stockTraits;
    face.stockCapacity = def.stockCapacity > 0 ? def.stockCapacity + static_cast<double>(quality_index(face.tier)) : 0;
    face.workerCapacity = std::max(0.0, std::floor(def.workerCapacity)) +
        static_cast<double>(quality_index(face.tier)) * std::max(0.0, def.workerCapacityPerQuality.value_or(0));
    face.workerBonus = def.workerBonus;
    double chaos = 0, pressure = 0, conversion = 0, force = 0;
    for (const auto& effect : def.effects) {
        const auto index = effect.index();
        std::visit([&](const auto& entry) {
            using Entry = std::decay_t<decltype(entry)>;
            if constexpr (std::is_same_v<Entry, sim::browser::PracticeEffectaddChaos>) chaos += std::max(0.0, entry.amount);
            else if constexpr (std::is_same_v<Entry, sim::browser::PracticeEffectaddMonsterPressure>) pressure += std::max(0.0, entry.amount);
            bool variable = false;
            if constexpr (std::is_same_v<Entry, sim::browser::PracticeEffectgenerateStock>) {
                face.producesStock = true;
                variable = !variableStockFormula(entry, def.activation.type).empty();
            }
            if constexpr (std::is_same_v<Entry, sim::browser::PracticeEffectconvertPopulation>) conversion += entry.amount;
            if constexpr (std::is_same_v<Entry, sim::browser::PracticeEffectpoliticalForce>) force += entry.amount;
            const auto icon = effectIcons[index];
            if (icon.empty()) return;
            if constexpr (requires { entry.seasonAmounts; }) {
                if (entry.seasonAmounts) {
                    const auto& s = *entry.seasonAmounts;
                    const std::array values{s.spring, s.summer, s.autumn, s.winter};
                    for (std::size_t i = 0; i < values.size(); ++i)
                        if (values[i]) face.production.push_back({std::string(icon), std::string(seasonNames[i]), *values[i]});
                    return;
                }
            }
            if (def.activation.type == "season" && def.activation.seasonKeys && !def.activation.seasonKeys->empty()) {
                for (const auto& season : *def.activation.seasonKeys)
                    face.production.push_back({std::string(icon), season, entry.amount, variable});
                return;
            }
            face.production.push_back({std::string(icon), {}, entry.amount, variable});
        }, effect);
    }
    for (const auto* list : {&def.consume, &def.require})
        for (const auto& input : *list)
            face.inputs.push_back({list == &def.consume ? "consume" : "require", {}, input.amount, input.traits});
    if (pressure) face.inputs.push_back({"monsterPressure", "monster", pressure, {}});
    if (chaos) face.inputs.push_back({"chaos", "chaos", chaos, {}});
    if (face.category == "influence") {
        face.allegiance = "player";
        face.politicalIcon = conversion ? "population" : "support";
        face.politicalOutput = conversion ? conversion : force;
    }
    if (def.charge) {
        face.chargeThreshold = def.charge->threshold;
        for (const auto& clause : def.charge->trigger.any) {
            const auto& [event, icon] = triggerEvents[clause.index()];
            std::vector<FaceTrigger> symbols;
            std::visit([&](const auto& entry) {
                if constexpr (requires { entry.traitsAny; })
                    if (entry.traitsAny && !entry.traitsAny->empty()) {
                        for (const auto& trait : *entry.traitsAny) symbols.push_back({std::string(event), {}, trait});
                        return;
                    }
                symbols.push_back({std::string(event), std::string(icon), {}});
            }, clause);
            for (auto& symbol : symbols)
                if (std::ranges::none_of(face.triggers, [&](const auto& other) {
                        return other.event == symbol.event && other.trait == symbol.trait && other.icon == symbol.icon; }))
                    face.triggers.push_back(std::move(symbol));
        }
    }
    face.fill = face.lane == "charge" ? 0 : cycleFill(state, def.activation.type, def.activation.seasonKeys,
        def.activation.type == "season" ? &face.nextSeason : nullptr);
    return face;
}

PieceFace structureFace(const sim::browser::StructureDefinition& def, double qualityBonus)
{
    PieceFace face;
    face.id = def.id;
    face.name = def.label;
    face.kind = "structure";
    const auto base = quality_index(def.minimumQuality);
    constexpr std::array<std::string_view, 4> tiers{"bronze", "silver", "gold", "diamond"};
    face.tier = tiers[std::min<std::size_t>(3, base + static_cast<std::size_t>(std::max(0.0, qualityBonus)))];
    face.footprint = std::max(1.0, def.footprint);
    face.requiredCycles = def.construction.cycles;
    for (const auto& input : def.construction.consume) face.inputs.push_back({"consume", {}, input.amount, input.traits});
    const auto factor = 1 + .25 * std::max(0.0, qualityBonus);
    if (def.housing && *def.housing) face.bonuses.push_back({"housingCapacity", {}, std::floor(*def.housing * factor), {}});
    if (def.modifiers) for (const auto& mod : *def.modifiers) {
        if (!mod.amount) continue;
        const auto traits = mod.query && mod.query->traitsAny ? *mod.query->traitsAny : std::vector<std::string>{};
        const auto boosted = *mod.amount + std::min(3.0 - static_cast<double>(base), std::max(0.0, qualityBonus));
        if (mod.kind == "capacity") face.bonuses.push_back({"stock", {}, round2(boosted), traits});
        else if (mod.kind == "outputMultiplier") face.bonuses.push_back({"outputMultiplier", {}, round2(boosted), traits});
        else if (mod.kind == "support") face.bonuses.push_back({"population", "%", round2(*mod.amount * factor * 100), {}});
    }
    return face;
}

}

std::optional<PieceFace> readPieceFace(const sim::RuntimeState& state, std::string_view id, std::string_view tier,
    double qualityBonus)
{
    const auto& defs = state.content->config.gamepieces;
    const auto find = [id](const auto& pool) { return std::ranges::find(pool, id, [](const auto& entry) -> const auto& {
        return entry.first;
    }); };
    if (const auto it = find(defs.practices); it != defs.practices.end())
        return practiceFace(state, it->second, tier.empty() ? it->second.minimumQuality : std::string(tier));
    if (const auto it = find(defs.structures); it != defs.structures.end()) {
        // Printed offers, ghosts and inspection know the final tier. Installed
        // buildings carry the quality bonus directly. Never apply both.
        if (!tier.empty() && qualityBonus == 0)
            qualityBonus = std::max(0.0, static_cast<double>(quality_index(tier)) -
                static_cast<double>(quality_index(it->second.minimumQuality)));
        return structureFace(it->second, qualityBonus);
    }
    return {};
}

std::optional<CardReading> readCard(const sim::RuntimeState& state, std::string_view id, std::string_view tier)
{
    const auto& defs = state.content->config.gamepieces;
    const auto find = [id](const auto& pool) { return std::ranges::find(pool, id, [](const auto& entry) -> const auto& {
        return entry.first;
    }); };
    if (const auto it = find(defs.practices); it != defs.practices.end()) return cardReading(it->second, tier);
    if (const auto it = find(defs.structures); it != defs.structures.end()) return cardReading(it->second, tier);
    return {};
}

ResearchLibrary readResearchLibrary(const sim::RuntimeState& state)
{
    ResearchLibrary result;
    const auto& lineage = state.hot.civilization.vassalLineage;
    const auto identity = lineage.establishedClassId ? lineage.establishedClassId : lineage.founderClassId;
    if (identity) result.lineagePool = *identity == sim::browser::SpecialistClass::scholar ? "scholar" : "warrior";
    const auto add = [&](const auto& defs) {
        for (const auto& [id, def] : defs)
            if (!def.locked.value_or(false)) result.cards.push_back(cardReading(def, {}));
    };
    add(state.content->config.gamepieces.practices);
    add(state.content->config.gamepieces.structures);
    std::ranges::sort(result.cards, [](const CardReading& a, const CardReading& b) {
        return std::tie(a.kind, a.name, a.id) < std::tie(b.kind, b.name, b.id);
    });
    return result;
}

std::optional<ResearchMilestone> nextMilestone(const sim::vassal::ResearchProgression& research)
{
    std::optional<ResearchMilestone> next;
    const auto consider = [&](double threshold, std::string label) {
        if (threshold > research.total && (!next || next->threshold > threshold)) next = {threshold, std::move(label)};
    };
    for (const auto& tier : std::span(research.tiers).subspan(1))
        consider(tier.threshold, title(std::string(tier.id)) + " unlocks");
    if (research.silverFullThreshold < research.tiers[2].threshold)
        consider(research.silverFullThreshold, "Silver reaches 50% offer chance");
    return next;
}

bool matchesResearchFilters(const CardReading& card, const ResearchFilters& filter,
    const sim::vassal::ResearchProgression& research)
{
    if (!filter.pool.empty() && filter.pool != card.pool &&
        !(filter.pool.ends_with("+common") && (card.pool == "common" || filter.pool.starts_with(card.pool + "+")))) return false;
    if (!filter.type.empty() && card.kind != filter.type && card.type != filter.type) return false;
    if (!filter.trait.empty() && std::ranges::find(card.traits, filter.trait) == card.traits.end()) return false;
    const bool unlocked = research.tiers[quality_index(card.tier)].unlocked;
    if (!filter.availability.empty() && unlocked != (filter.availability == "unlocked")) return false;
    std::istringstream words(lower(filter.search));
    for (std::string word; words >> word;) if (card.search.find(word) == std::string::npos) return false;
    return true;
}

std::string calendarCost(const sim::RuntimeState& state, double seconds)
{
    const auto& settings = state.compiledContent->settings();
    const auto phase = std::max(1.0, core::js::floor(settings.phaseDurationSec));
    const auto phasesPerYear = settings.seasonDurationSec * 4 / phase;
    auto remaining = std::max(0.0, core::js::floor(seconds / phase));
    std::string result;
    const auto append = [&](double amount, std::string_view unit) {
        if (amount <= 0) return;
        if (!result.empty()) result += ", ";
        result += decimal(amount) + " " + std::string(unit) + (amount == 1 ? "" : "s");
    };
    if (phasesPerYear >= 1 && core::js::floor(phasesPerYear) == phasesPerYear) {
        const auto years = core::js::floor(remaining / phasesPerYear);
        append(years, "year");
        remaining -= years * phasesPerYear;
    }
    const auto moons = core::js::floor(remaining / 6);
    append(moons, "moon");
    append(remaining - moons * 6, "phase");
    return result.empty() ? "0 phases" : result;
}

}
