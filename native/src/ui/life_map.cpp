#include "life_map.hpp"
#include "card_model.hpp"

#include "sim/step/replay.hpp"
#include "sim/settlement/site_access.hpp"
#include "sim/settlement/mandates.hpp"
#include "sim/practice/stock.hpp"
#include "sim/vassal/action_structures.hpp"
#include "sim/vassal/action_choices.hpp"
#include "sim/territory/detail.hpp"
#include "sim/vassal/detail.hpp"
#include "sim/vassal/presentation.hpp"
#include "sim/world/topology.hpp"

#include <algorithm>
#include <array>
#include <span>

namespace waffle::connected {
namespace {

using core::json::Value;
using sim::RuntimeState;
using sim::runtime::Vassal;
using namespace sim::vassal::detail;

struct ReadingText { std::string_view id, text; };
#include "vassal_readings.inc"

std::string readingText(std::span<const ReadingText> readings, std::string_view id)
{
    const auto found = std::ranges::find(readings, id, &ReadingText::id);
    return found == readings.end() ? "" : std::string(found->text);
}

std::string portraitArt(const sim::browser::Portrait& portrait, std::string_view founder, double age)
{
    if (!founder.empty())
        return "/images/dark-fantasy/vassal-class-v1/" + std::string(founder) + "-founder.png";
    // Browser portrait keys are ASCII and ordered by the serialized descriptor.
    const auto key = core::json::stringify(Value(Value::Object{
        {"skinTone", Value(portrait.skinTone)}, {"hairStyle", Value(portrait.hairStyle)},
        {"hairColor", Value(portrait.hairColor)}, {"faceShape", Value(portrait.faceShape)},
        {"clothingColor", Value(portrait.clothingColor)}, {"accessory", Value(portrait.accessory)},
        {"expression", Value(portrait.expression)}}));
    std::uint32_t hash{};
    for (const unsigned char c : key) hash = hash * 31 + c;
    return "/images/dark-fantasy/vassal-portraits-v1/legacy-0" + std::to_string(hash % 8 + 1) +
        (age < 36 ? "-youth" : age >= 55 ? "-elder" : "") + ".png";
}

std::string title(std::string_view id)
{
    std::string result;
    for (const char c : id) {
        if (c >= 'A' && c <= 'Z' && !result.empty()) result += ' ';
        result += c == '-' ? ' ' : c;
    }
    if (!result.empty() && result.front() >= 'a' && result.front() <= 'z') result.front() -= 'a' - 'A';
    return result;
}

std::string regionName(const RuntimeState& state, std::string_view id)
{
    const auto region = state.find_id<sim::runtime::RegionId>(id);
    return region ? std::string(state.topology->region_name(region)) : std::string(id);
}

std::string settlementName(const RuntimeState& state, std::string_view id)
{
    const auto area = regionName(state, id);
    const auto region = state.find_id<sim::runtime::RegionId>(id);
    if (const auto* site = sim::settlement::detailed_site(state, region)) {
        const auto& name = read(state, site->name);
        if (!name.empty() && name != "Free Settlement" && name != area) return area + " · " + name;
    }
    return area;
}

std::string statLabel(std::string_view id, std::string_view identity)
{
    if (id == "cunning" && identity == "scholar") return "Ingenuity";
    if (id == "intelligence" && identity == "warrior") return "Prowess";
    return title(id);
}

double prestigeAccount(const RuntimeState& state, const Vassal& actor)
{
    return state.hot.rulesetId ? state.hot.civilization.prestige.value_or(0) : actor.prestige;
}

std::string nodeLabel(const sim::browser::LifeMapGraphNode& node)
{
    if (node.signatureNode) return node.signatureNode->label;
    if (node.stockOutput) return *node.stockOutput + " Stock Supply";
    const auto family = node.specialRelic.value_or(false) ? "specialRelic" : node.family;
    const auto label = std::ranges::find(nodeFamilyLabels, family, &NodeFamilyLabel::id);
    return label == std::end(nodeFamilyLabels) ? title(family) : std::string(label->label);
}

std::string nodeIcon(const sim::browser::LifeMapGraphNode& node)
{
    return node.signatureNode ? node.signatureNode->variantId : node.family;
}

std::string quoteReason(const RuntimeState& state, const LifeCommand& command)
{
    auto draft = state;
    const auto result = sim::apply_action(draft, {state.hot.tSec, command.kind, Value(command.payload), {}});
    return result ? "" : actionReason(result.reason);
}

LifeCommand nodeCommand(std::string kind, std::string_view id, std::string feedback,
                        Value::Object payload = {})
{
    payload.emplace_back("nodeId", Value(std::string(id)));
    return {std::move(kind), std::move(payload), std::move(feedback)};
}

void addChoice(LifeReading& view, const RuntimeState& state, LifeChoice choice, bool quote = false)
{
    if (quote && choice.reason.empty()) choice.reason = quoteReason(state, choice.command);
    view.choices.push_back(std::move(choice));
}

HeirloomReading readHeirloom(const RuntimeState& state, std::string_view id, const sim::browser::Heirloom* item = nullptr)
{
    const auto def = std::ranges::find(heirloomDefs, id, &HeirloomDef::id);
    if (def == std::end(heirloomDefs)) return {};
    HeirloomReading result{std::string(id), std::string(heirloom_label(state, *def)), title(def->quality),
        readingText(heirloomEffects, id)};
    if (item) {
        using enum sim::browser::InheritanceState;
        switch (item->inheritanceState) {
        case sanctified:
            result.condition = "Sanctified";
            result.inheritance = "Survives this life and becomes Unmarked when inherited.";
            break;
        case unmarked:
            result.condition = "Unmarked";
            result.inheritance = "Survives this life and becomes Fragile.";
            break;
        case fragile:
            result.condition = "Fragile";
            result.inheritance = "50% chance to break at the end of this life.";
            break;
        }
        result.inheritance = result.condition + " · " + result.inheritance;
        if (def->mandate && item->protectionSpent) result.effect = "Protection spent this life.";
    }
    return result;
}

std::string relicLabel(const RuntimeState& state, std::string_view id)
{
    auto reading = readHeirloom(state, id);
    return reading.label.empty() ? title(id) : std::move(reading.label);
}

std::string durationLabel(const RuntimeState& state, double seconds)
{
    const auto season = state.hot.seasonDurationSec;
    const auto year = season * static_cast<double>(state.hot.seasons.size());
    const auto unit = [](double n, std::string_view word) {
        return decimal(n) + " " + std::string(word) + (n == 1 ? "" : "s");
    };
    std::string result;
    if (year > 0 && seconds >= year) {
        result = unit(std::floor(seconds / year), "year");
        seconds = std::fmod(seconds, year);
    }
    if (season > 0 && seconds >= season) {
        if (!result.empty()) result += " ";
        result += unit(std::floor(seconds / season), "season");
        seconds = std::fmod(seconds, season);
    }
    if (seconds > 0 || result.empty()) {
        if (!result.empty()) result += " ";
        result += decimal(seconds) + " s";
    }
    return result;
}

// getVassalPhaseDurationParts: whole years only when a year holds whole phases.
std::array<double, 3> timeParts(const RuntimeState& state, double seconds)
{
    const auto phase = std::max(1e-9, state.compiledContent->settings().phaseDurationSec);
    auto remaining = std::max(0., std::floor(seconds / phase + 1e-6));
    const auto perYear = state.hot.seasonDurationSec * 4 / phase;
    const auto years = perYear > 0 && perYear == std::floor(perYear) ? std::floor(remaining / perYear) : 0.;
    remaining -= years * perYear;
    return {years, std::floor(remaining / 6), std::fmod(remaining, 6)};
}

// formatVassalPhaseDuration
std::string phaseLabel(const std::array<double, 3>& time)
{
    std::string result;
    const auto add = [&](double n, std::string_view word) {
        if (!result.empty()) result += ", ";
        result += decimal(n) + " " + std::string(word) + (n == 1 ? "" : "s");
    };
    if (time[0]) add(time[0], "year");
    if (time[1]) add(time[1], "moon");
    if (time[2] || result.empty()) add(time[2], "phase");
    return result;
}

// getVassalStatPresentation's powerLabel for one stat value.
std::string statPower(const RuntimeState& state, const Vassal& actor, std::string_view id, double value,
                      std::string_view identity)
{
    const auto mods = sim::vassal::detail::bonuses(state, actor);
    const auto v = whole(value);
    if (id == "cunning" && identity == "scholar") return decimal(std::round(v * 5)) + "% quality uplift";
    if (id == "intelligence" && identity == "warrior") return "+" + decimal(v) + " Martial Force";
    if (id == "cunning") return "+" + decimal(3 + v + mods.cunning) + " Prestige per completed node";
    if (id == "wisdom")
        return "+" + decimal(2 + whole(v * mods.wisdomMultiplier) + mods.development) + " EXP per completed node";
    return decimal(std::min(60., v * 8)) + "% " + (id == "effectiveness" ? "Phase" : "Prestige") + "-cost discount";
}

std::string choiceRegion(const RuntimeState& state, const Vassal& actor, const sim::browser::LifeMapOption& option)
{
    const std::string origin(state.name(actor.locationRegionId));
    if (option.intervention && option.intervention->kind == "connection") {
        const auto& route = *option.intervention;
        if (route.regionAId && route.regionBId) return *route.regionAId == origin ? *route.regionBId : *route.regionAId;
    }
    if (option.classAction && option.classAction->targetId) return *option.classAction->targetId;
    return option.locationRegionId.value_or(option.regionId.value_or(origin));
}

LifePreview optionPreview(const RuntimeState& state, const Vassal& actor,
                          const sim::browser::LifeMapNodeState& node, const sim::browser::LifeMapOption& option,
                          bool selected = true)
{
    const auto price = sim::vassal::quote_choice(state, actor, node, option);
    const auto initialAge = sim::vassal::mortality_at(state, actor, state.hot.tSec).age;
    const auto mortality = sim::vassal::mortality_at(state, actor, state.hot.tSec + price.seconds);
    LifePreview preview{settlementName(state, choiceRegion(state, actor, option))};
    preview.time = timeParts(state, price.seconds);
    preview.duration = phaseLabel(preview.time);
    preview.prestigeCost = price.prestige;
    if (!option.classAction && !node.campaign) preview.prestigeGain = std::floor(option.prestigeDelta.value_or(0));
    {
        // optionEffect (vassal-node-decision/cards.js), split into its lines.
        auto& lines = preview.outcomes;
        if (option.description) {
            std::string_view rest = *option.description;
            for (auto cut = rest.find(" · "); ; cut = rest.find(" · ")) {
                lines.emplace_back(rest.substr(0, cut));
                if (cut == std::string_view::npos) break;
                rest.remove_prefix(cut + std::string_view(" · ").size());
            }
        }
        if (option.quality) lines.push_back(title(*option.quality));
        if (option.inheritanceState == "sanctified") lines.push_back("Sanctified");
        if (option.inheritanceState == "fragile") lines.push_back("Fragile");
        if (option.prestigeDelta) {
            const auto total = *option.prestigeDelta;
            lines.push_back((total >= 0 ? "+" : "") + decimal(total) + " Prestige");
        }
        const auto stat = [&](const auto& id, const auto& delta, const auto& label, bool sign) {
            if (id && delta) lines.push_back((sign && *delta >= 0 ? "+" : "") + decimal(*delta) + " " + label.value_or(title(*id)));
        };
        stat(option.statId, option.statDelta, option.statLabel, true);
        stat(option.lossStatId, option.lossStatDelta, option.lossStatLabel, false);
        if (option.intervention && option.intervention->kind == "connection") lines.push_back("Create this route");
        if (option.locationRegionId) lines.push_back("Move to this settlement");
        if (option.legacyStartingPrestigeBonus)
            lines.push_back("Future Vassals +" + decimal(*option.legacyStartingPrestigeBonus) + " starting Prestige");
        if (option.immediateDeathChance.value_or(0) > 0 && !option.timeCostTier)
            lines.push_back(decimal(std::round(*option.immediateDeathChance * 10000) / 100) + "% immediate death risk");
        if (lines.empty()) lines.push_back("Apply this choice when the node is confirmed.");
    }
    const auto percent = [](double chance) { return decimal(std::round(chance * 10) / 10) + "%"; };
    if (option.randomReward.has_key() && option.randomReward.value()) {
        const auto& reward = *option.randomReward.value();
        const auto relic = std::round(reward.relicChance * 100);
        preview.summary = decimal(relic) + "% ordinary relic · " + decimal(100 - relic) + "% " +
            (reward.statDelta ? "+" + decimal(reward.statDelta) : std::string("gain to")) + " a random ability";
    }
    if (price.prestige) preview.costs.push_back({"prestige", decimal(price.prestige) + " Prestige"});
    if (price.pressure) preview.costs.push_back({"pressure", decimal(price.pressure) + " Monster pressure"});
    if (option.foodCost.value_or(0)) preview.costs.push_back({"stock-food", decimal(*option.foodCost) + " Food"});
    if (option.classAction && option.classAction->currency.value_or(0))
        preview.costs.push_back({"stock-currency", decimal(*option.classAction->currency) + " Currency"});
    if (option.risk) preview.risks.push_back({"Encounter failure " + percent(*option.risk), *option.risk > 0});
    if (option.baseDanger || option.immediateDeathChance) {
        const auto risk = immediate_risk(state, actor, option);
        preview.risks.push_back({"Immediate death risk " + percent(risk * 100), risk > 0});
    }
    preview.risks.push_back({"Age " + decimal(mortality.age) + " · " + percent(mortality.chance * 100) + " mortality", mortality.chance > 0});
    if (option.effects) for (const auto& effect : *option.effects) {
        const auto* pressure = std::get_if<sim::browser::PracticeEffectaddMonsterPressure>(&effect);
        if (!pressure || pressure->amount == 0) continue;
        preview.monsterPressure = "+" + decimal(pressure->amount);
        preview.consequences.push_back(preview.monsterPressure + " Monster pressure");
    }
    if (!selected) return preview;
    preview.effects.push_back({"Age", decimal(initialAge), decimal(mortality.age)});

    const auto identity = actor.classId ? class_name(actor) : actor.founderClassId
        ? state.name(*actor.founderClassId) : std::string_view{};
    auto projected = actor;
    const auto statEffect = [&](const auto& id, const auto& delta, const auto& label) {
        if (!id || !delta) return;
        const auto index = std::ranges::find(statIds, *id);
        if (index == statIds.end()) return;
        auto& value = projected.stats.*statMembers[index - statIds.begin()];
        const auto before = value;
        value = std::max(0., whole(value) + std::floor(*delta));
        preview.effects.push_back({label.value_or(statLabel(*id, identity)), decimal(before), decimal(value)});
    };
    statEffect(option.statId, option.statDelta, option.statLabel);
    statEffect(option.lossStatId, option.lossStatDelta, option.lossStatLabel);

    const auto account = prestigeAccount(state, actor);
    const bool encounter = node.campaign && option.id != "campaign-leave";
    const auto gains = encounter ? sim::vassal::ResolutionGains{} : sim::vassal::resolution_gains(state, projected, node.family);
    const auto exp = actor.developmentProgress + gains.exp;
    auto delta = !option.classAction && !encounter ? std::floor(option.prestigeDelta.value_or(0)) : 0.;
    if (node.family == "patronage" && delta > 0 &&
        std::ranges::any_of(read(state, actor.heirlooms).equipped, [](const auto& item) {
            return item && item->definitionId == "courtiersBrooch";
        })) delta *= 2;
    if (state.hot.rulesetId && option.legacyReward && option.legacyReward->kind != "stat")
        delta += option.legacyReward->amount;
    preview.effects.push_back({"Prestige", decimal(account),
        decimal(std::max(0., account - price.prestige + delta) + gains.prestige)});
    preview.effects.push_back({"EXP", decimal(actor.developmentProgress) + "/10",
        decimal(std::fmod(exp, sim::vassal::development_threshold)) + "/10"});
    if (exp >= sim::vassal::development_threshold) {
        const auto count = std::floor(exp / sim::vassal::development_threshold);
        preview.levelUpReward = decimal(count) + (count == 1 ? " level-up choice" : " level-up choices");
        preview.consequences.push_back(preview.levelUpReward + " on completion");
    }
    preview.note = "Estimated on completion. Encounter rewards, Commission payouts and changes during elapsed time can affect the result.";
    if (encounter) preview.note = "Shows the time and spending for this encounter. Encounter rewards depend on the roll.";
    if (option.description) preview.consequences.push_back(*option.description);
    if (option.foodCost.value_or(0) && option.regionId && *option.regionId != state.name(actor.locationRegionId))
        preview.consequences.push_back("Food is drawn from " + regionName(state, state.name(actor.locationRegionId)) + ".");
    if (option.classAction) {
        const auto& action = *option.classAction;
        if (action.count && action.classId)
            preview.consequences.push_back("Train up to " + decimal(*action.count) + " " + title(*action.classId) + "s.");
        if (action.research) preview.consequences.push_back("+" + decimal(*action.research) + " Research");
        if (action.destinationId)
            preview.consequences.push_back("Destination · " + regionName(state, *action.destinationId));
    }
    if (option.force && option.defense && option.mode) {
        const auto force = sim::vassal::campaign_force(state, actor, *option.mode);
        std::string breakdown = decimal(force.prowess) + " Prowess";
        if (*option.mode != "duel") breakdown += " + " + decimal(force.retinue) + " Retinue";
        if (*option.mode == "attack") breakdown += " + " + decimal(force.warriors) + " eligible Warriors";
        preview.consequences.push_back("Force " + decimal(*option.force) + " · " + breakdown);
        auto defense = "Defense " + decimal(*option.defense);
        if (option.stage == "alliance" && state.hot.rulesetId && option.regionId) {
            const auto region = state.find_id<sim::runtime::RegionId>(*option.regionId);
            const auto garrison = sim::territory::military(state, region, sim::territory::region_at(state, region).controller);
            if (*option.defense > garrison.defense) defense += " · Settlement baseline";
            else defense += " · " + decimal(garrison.defense - garrison.received) + " local + " +
                decimal(garrison.received) + " road support";
        } else if (option.stage == "nest") defense += " · Creep defense + 4 nest defense";
        preview.consequences.push_back(std::move(defense));
    }
    if (option.locationRegionId)
        preview.effects.push_back({"Seat", settlementName(state, state.name(actor.locationRegionId)), preview.settlement});
    if (option.expedition.value_or(false)) preview.consequences.push_back("Expedition without a road.");
    if (option.intervention && option.intervention->kind == "connection")
        preview.effects.push_back({"Road", "No direct road", "Connect " + regionName(state, state.name(actor.locationRegionId)) +
            " and " + preview.settlement});
    if (option.randomReward.has_key() && option.randomReward.value())
        preview.consequences.push_back(percent(option.randomReward.value()->relicChance * 100) + " chance to find a Relic.");
    if (option.legacyReward) {
        const auto& reward = *option.legacyReward;
        preview.consequences.push_back("+" + decimal(reward.amount) + (reward.statId ? " successor " + statLabel(*reward.statId,
            identity) : " legacy Prestige"));
    }
    if (option.legacyStartingPrestigeBonus)
        preview.consequences.push_back("+" + decimal(*option.legacyStartingPrestigeBonus) + " successor Prestige");
    return preview;
}

void confirmChoice(LifeReading& view, const RuntimeState& state, const Vassal& actor,
                   const sim::browser::LifeMapNodeState& node, const sim::browser::LifeMapOption& option,
                   bool actionable)
{
    using Destination = LifeChoice::Destination;
    const auto commands = [&](std::string label, Destination destination = Destination::none, Value::Object payload = {},
                              const sim::browser::Heirloom* displaced = nullptr,
                              std::optional<LifeChoice::RelicBagSwap> bagSwap = {}) {
        auto command = nodeCommand("vassalConfirmLifeNode", node.nodeId, "Choice committed");
        if (destination != Destination::none) {
            const auto target = destination == Destination::equip ? "equip" : destination == Destination::carry ? "carry" : "decline";
            payload.emplace(payload.begin(), "destination", Value(target));
            command.payload.emplace_back("acquire", Value(std::move(payload)));
        }
        auto preview = optionPreview(state, actor, node, option);
        if (option.definitionId) preview.incoming = readHeirloom(state, *option.definitionId);
        if (displaced) preview.displaced = readHeirloom(state, displaced->definitionId, displaced);
        addChoice(view, state, {std::move(label), {}, {}, option.definitionId.value_or(""), std::move(command),
            false, {}, {}, std::move(preview), std::move(bagSwap), destination}, actionable);
    };
    if ((node.family != "relic" && !node.rewardAcquisition) || option.emptyRelic.value_or(false)) {
        commands("Confirm " + option.label);
        return;
    }
    const auto& inventory = read(state, actor.heirlooms);
    const bool roomToEquip = std::ranges::any_of(inventory.equipped, [](const auto& item) { return !item; });
    const bool roomToCarry = std::ranges::any_of(inventory.carry, [](const auto& item) { return !item; });
    if (roomToEquip) commands("Equip " + option.label, Destination::equip);
    else for (std::size_t i = 0; i < inventory.equipped.size(); ++i) {
        const auto& equipped = *inventory.equipped[i];
        Value::Object acquire{{"replaceEquippedIndex", Value(double(i))}};
        if (roomToCarry) {
            commands("Move to carry: " + relicLabel(state, equipped.definitionId), Destination::equip, std::move(acquire), &equipped);
            continue;
        }
        for (std::size_t j = 0; j < inventory.carry.size(); ++j) {
            const auto& carried = *inventory.carry[j];
            auto swap = acquire;
            swap.emplace_back("discard", Value(Value::Object{{"location", Value("carry")}, {"index", Value(double(j))}}));
            commands("Discard " + relicLabel(state, carried.definitionId), Destination::equip, std::move(swap), &carried,
                LifeChoice::RelicBagSwap{i, readHeirloom(state, equipped.definitionId, &equipped)});
        }
        // A full bag also permits giving up the displaced item itself.
        acquire.emplace_back("discard", Value(Value::Object{{"location", Value("equipped")}, {"index", Value(double(i))}}));
        commands("Discard " + relicLabel(state, equipped.definitionId), Destination::equip, std::move(acquire), &equipped,
            LifeChoice::RelicBagSwap{i, readHeirloom(state, equipped.definitionId, &equipped), true});
    }
    if (roomToCarry) commands("Carry " + option.label, Destination::carry);
    else for (std::size_t i = 0; i < inventory.carry.size(); ++i)
        commands("Replace carried " + relicLabel(state, inventory.carry[i]->definitionId),
            Destination::carry, {{"replaceCarryIndex", Value(double(i))}}, &*inventory.carry[i]);
    commands("Decline relic", Destination::decline);
}

ShopCost shopPrice(const RuntimeState& state, double prestige, double currency, double pressure, double seconds)
{
    return {prestige, currency, pressure, seconds > 0 ? calendarCost(state, seconds) : "",
        seconds > 0 ? timeParts(state, seconds) : std::array<double, 3>{}};
}

std::string shopCost(const ShopCost& price)
{
    std::string cost;
    const auto append = [&](double amount, std::string_view unit) {
        if (!amount) return;
        if (!cost.empty()) cost += " · ";
        cost += decimal(amount) + " " + std::string(unit);
    };
    append(price.prestige, "Prestige");
    append(price.currency, "Currency");
    append(price.pressure, "Monster pressure");
    if (!price.time.empty()) cost += (cost.empty() ? "" : " · ") + price.time;
    return cost.empty() ? "Free" : cost;
}

std::string structureLabel(const RuntimeState& state, std::string_view id)
{
    const auto& defs = state.content->config.gamepieces.structures;
    const auto found = std::ranges::find(defs, id, &sim::browser::GamepiecesStructures::value_type::first);
    return found == defs.end() ? title(id) : found->second.label;
}

std::string practiceLabel(const RuntimeState& state, std::string_view id)
{
    const auto& defs = state.content->config.gamepieces.practices;
    const auto found = std::ranges::find(defs, id, &sim::browser::GamepiecesPractices::value_type::first);
    return found == defs.end() ? title(id) : found->second.label;
}

ShopPiece practicePiece(const RuntimeState& state, const sim::vassal::ShopPractice& slot, std::size_t index)
{
    return {"practice:" + slot.id, slot.id, practiceLabel(state, slot.id),
        slot.receipt, index, 1, false, slot.tier};
}

std::string structureTier(std::string_view minimum, double bonus)
{
    return std::string(qualityIds[static_cast<std::size_t>(std::clamp(
        static_cast<double>(quality_index(minimum)) + bonus, 0.0, 3.0))]);
}

void readShopBoard(ShopReading& shop, const RuntimeState& state, const Vassal& actor,
                   const sim::browser::LifeMapNodeState& node)
{
    if (state.regionalStages) shop.stage = readRegionalStage(state, actor.locationRegionId.value);
    if (state.regionalStages && node.family == sim::regional::court_family) {
        shop.realm = readRealmBoard(state);
        shop.replacementPrice = decimal(sim::regional::replacement_price) + " Prestige";
        shop.installation = decimal(sim::regional::mandate_price);
        shop.replacement = decimal(sim::regional::mandate_price + sim::regional::replacement_price);
        shop.funds = decimal(prestigeAccount(state, actor)) + " Prestige";
    } else if (const auto* site = sim::settlement::detailed_site(state, actor.locationRegionId)) {
        const auto draft = structure_draft(state, *site, node);
        shop.cells.resize(draft.slots.size());
        for (const auto& cell : draft.slots) {
            if (!cell) continue;
            const auto& placement = cell->placement;
            const auto receipt = std::ranges::find_if(node.purchasedOffers, [&](const auto& item) {
                return item.placement && item.placement->placementId == placement.placementId;
            });
            const auto origin = static_cast<std::size_t>(placement.origin);
            const auto width = static_cast<std::size_t>(placement.width);
            const auto label = structureLabel(state, placement.structureId);
            std::fill_n(shop.cells.begin() + origin, width, label);
            shop.structures.push_back({"structure:" + placement.placementId, placement.structureId, label,
                receipt == node.purchasedOffers.end() ? "" : receipt->offerId, origin, width,
                cell->confirmed && cell->confirmed->origin != origin,
                std::string(qualityIds[static_cast<std::size_t>(std::clamp(static_cast<double>(
                    sim::practice::detail::definition(state, state.find_id<sim::runtime::StructureId>(placement.structureId)).minimumQuality)
                    + placement.qualityBonus.value_or(0), 0.0, 3.0))])});
        }
        for (const auto& row : state.tables.view(site->detailedState.structureSlots.origins)) {
            const auto id = "structure:" + std::string(state.name(row.placementId));
            if (std::ranges::find(shop.structures, id, &ShopPiece::id) != shop.structures.end()) continue;
            const auto art = std::string(state.name(row.structureId));
            shop.demolished.push_back({id, art, structureLabel(state, art), {}, row.origin, row.width});
        }
        const auto board = sim::vassal::read_shop_practices(state, *site, node);
        shop.capacity = board.capacity;
        shop.practices.resize(5);
        for (std::size_t i = 0; i < board.order.size(); ++i) {
            const auto& slot = board.order[i];
            if (slot.id.empty()) continue;
            auto piece = practicePiece(state, slot, i);
            if (i < board.capacity) {
                const auto original = site->detailedState.practiceSlots.slots[i];
                piece.moved = original && state.name(state.tables.at(original).practiceId) != slot.id;
                if (!original && slot.receipt.empty()) piece.moved = true;
                shop.practices[i] = std::move(piece);
            }
            else shop.discarded.push_back(std::move(piece));
        }
    }
}

// A short reading for side-by-side comparison. Amounts are base values.
// The inspector retains the complete conditions, multipliers and costs.
void offerReading(const RuntimeState& state, ShopItem& item, double qualityBonus)
{
    using namespace sim::browser;
    const auto& defs = state.content->config.gamepieces;
    if (item.kind == "structure") {
        const auto face = readPieceFace(state, item.piece, item.tier, qualityBonus);
        if (!face) return;
        item.benefit = decimal(face->footprint) + (face->footprint == 1 ? " space" : " spaces");
        item.timing = decimal(face->requiredCycles) + (face->requiredCycles == 1 ? " cycle" : " cycles");
        if (!face->bonuses.empty()) {
            const auto& bonus = face->bonuses.front();
            const auto label = bonus.kind == "housingCapacity" ? "Housing" :
                bonus.kind == "population" ? "Support" : bonus.kind == "stock" ? "Capacity" : "Output multiplier";
            item.timing = item.benefit + " · " + item.timing;
            item.benefit = (bonus.amount > 0 ? "+" : "") + decimal(bonus.amount) + bonus.unit + " " + label;
        }
        return;
    }
    if (item.kind != "practice") return;
    const auto it = std::ranges::find(defs.practices, item.piece, &GamepiecesPractices::value_type::first);
    if (it == defs.practices.end()) return;
    const auto& def = it->second;
    if (item.mode == "remove") {
        item.benefit = "Remove Practice";
        item.timing = "From this board";
        return;
    }
    // A short comparison alongside the base yield. Keep full conditions,
    // secondary effects and stacked bonuses in the shared rules inspector.
    if (!def.consume.empty()) {
        const auto& input = def.consume.front();
        if (def.consume.size() == 1 && input.traits.size() == 1)
            item.condition = "Uses " + decimal(input.amount) + " " + input.traits.front();
        else item.condition = "Uses supplies";
    } else if (!def.require.empty()) {
        const auto& input = def.require.front();
        item.condition = def.require.size() == 1 && input.traits.size() == 1 ?
            "Needs " + input.traits.front() : "Needs supplies";
    } else if (def.stockMultipliers) {
        for (const auto& modifier : *def.stockMultipliers) {
            std::visit([&](const auto& entry) {
                if (entry.biome && entry.amount > 0)
                    item.condition = "Bonus in " + *entry.biome;
            }, modifier);
            if (!item.condition.empty()) break;
        }
    }
    const auto& activation = def.activation;
    item.timing = activation.type == "passive" ? "Passive" : title(activation.type) + " phase";
    if (def.charge) item.timing = "At " + decimal(def.charge->threshold) + " charge";
    else if (activation.type == "season") {
        const auto& seasons = activation.seasonKeys;
        if (!seasons || seasons->empty() || seasons->size() == 4) item.timing = "Each season";
        else {
            item.timing.clear();
            for (const auto& key : *seasons) {
                if (!item.timing.empty()) item.timing += " · ";
                item.timing += title(seasons->size() > 2 ? key.substr(0, 3) : key);
            }
        }
    } else if (activation.also && !activation.also->empty()) item.timing = "Multiple phases";
    if (def.cadenceMoons && *def.cadenceMoons > 1) item.timing = "Every " + decimal(*def.cadenceMoons) + " moons";
    for (const auto& effect : def.effects) {
        if (const auto* output = std::get_if<PracticeEffectgenerateStock>(&effect)) {
            const auto trait = std::ranges::find_if(def.stockTraits, [](const auto& name) {
                return name != "Edible" && name != "Construction";
            });
            const auto good = trait != def.stockTraits.end() ? *trait :
                def.stockTraits.empty() ? std::string("Stock") : def.stockTraits.front();
            if (output->activationAmounts || output->seasonAmounts || !output->amount) {
                item.benefit = good;
                // Keep a variable harvest attached to its season.
                if (output->seasonAmounts && activation.seasonKeys && !activation.seasonKeys->empty()) {
                    const auto& amounts = *output->seasonAmounts;
                    const auto yield = [&](const std::string& key) {
                        const auto amount = key == "spring" ? amounts.spring : key == "summer" ? amounts.summer :
                            key == "autumn" ? amounts.autumn : amounts.winter;
                        return amount.value_or(output->amount);
                    };
                    if (activation.seasonKeys->size() <= 2) {
                        item.timing.clear();
                        for (const auto& key : *activation.seasonKeys) {
                            if (!item.timing.empty()) item.timing += ", ";
                            // Keep the amount on the same line as the season.
                            item.timing += title(key) + "\xc2\xa0" + decimal(yield(key));
                        }
                    } else {
                        const auto [low, high] = std::ranges::minmax_element(*activation.seasonKeys, {}, yield);
                        item.benefit = decimal(yield(*low));
                        if (yield(*low) != yield(*high)) item.benefit += "–" + decimal(yield(*high));
                        item.benefit += " " + good;
                    }
                } else if (output->populationBand) item.timing = "By population";
                else if (output->externalConnectionScale.value_or(false)) item.timing = "By connections";
                else if (output->localDeathScale.value_or(false)) item.timing = "By local deaths";
                else item.timing = "Variable yield";
            } else item.benefit = "+" + decimal(output->amount) + " " + good;
            return;
        }
        if (const auto* research = std::get_if<PracticeEffectresearch>(&effect))
            item.benefit = "+" + decimal(research->amount) + " Research";
        if (const auto* influence = std::get_if<PracticeEffectconvertPopulation>(&effect))
            item.benefit = "Convert up to " + decimal(influence->amount);
        if (const auto* housing = std::get_if<PracticeEffectaddHousingForPhase>(&effect))
            item.benefit = "+" + decimal(housing->amount) + " Housing";
        if (const auto* support = std::get_if<PracticeEffectbankSupport>(&effect))
            item.benefit = "+" + decimal(support->amount) + " Support";
        if (const auto* force = std::get_if<PracticeEffectpoliticalForce>(&effect))
            item.benefit = "+" + decimal(force->amount) + " Force";
        if (const auto* training = std::get_if<PracticeEffecttrain>(&effect))
            item.benefit = "Train " + decimal(training->amount) +
                (training->classId == SpecialistClass::scholar ? " Scholar" : " Warrior") +
                (training->amount == 1 ? "" : "s");
        if (const auto* resistance = std::get_if<PracticeEffectaddFaithChaosResistance>(&effect))
            item.benefit = "+" + decimal(resistance->amount) + " Resistance";
        if (const auto* bonus = std::get_if<PracticeEffectbankCandidateDevelopment>(&effect))
            item.benefit = "+" + decimal(bonus->amount) + " Development";
        if (const auto* bonus = std::get_if<PracticeEffectbankPreview>(&effect))
            item.benefit = "+" + decimal(bonus->amount) + " Preview";
        if (const auto* bonus = std::get_if<PracticeEffectboostSeasonalFood>(&effect))
            item.benefit = "+" + decimal(bonus->amount) + " seasonal Food";
        if (const auto* saving = std::get_if<PracticeEffectreduceLocalFoodRequirement>(&effect))
            item.benefit = "Save " + decimal(saving->amount) + " Edible";
        if (!item.benefit.empty()) return;
    }
    item.benefit = def.tags.empty() ? title(def.pool) : def.tags.front();
}

// A full Practice prefix is rejected before discounts are calculated.
// When one Undo would reopen the slot, price the alternatives in that
// draft. Eligibility and placement always come from the current draft.
void pricePracticeAlternatives(const RuntimeState& state, const sim::browser::LifeMapNodeState& node,
                               std::vector<sim::vassal::ShopQuote>& quotes)
{
    if (std::ranges::none_of(quotes, [](const auto& quote) { return quote.reason == "practicePrefixFull"; }))
        return;
    const auto learn = [](const auto& row) {
        return row.intervention.kind == "practice" && row.intervention.mode == "learn";
    };
    if (std::ranges::count_if(node.purchasedOffers, learn) != 1) return;
    const auto& receipt = *std::ranges::find_if(node.purchasedOffers, learn);
    const auto undo = nodeCommand("vassalUndoShopPurchase", node.nodeId, {}, {{"offerId", Value(receipt.offerId)}});
    auto trial = state;
    if (!sim::apply_action(trial, {state.hot.tSec, undo.kind, Value(undo.payload), {}}) ||
        !trial.indexes.currentVassal) return;
    const auto& prior = trial.tables.at(trial.indexes.currentVassal).value;
    const auto& nodes = read(trial, prior.lifeMap.nodeStates);
    const auto before = std::ranges::find(nodes, node.nodeId, &sim::browser::LifeMapNodeStates::value_type::first);
    if (before == nodes.end()) return;
    for (const auto& alternative : sim::vassal::quote_shop(trial, prior, before->second, true)) {
        auto found = std::ranges::find_if(quotes, [&](const auto& quote) {
            return quote.reason == "practicePrefixFull" && quote.offer.offerId == alternative.offer.offerId;
        });
        if (found != quotes.end()) found->price = alternative.price;
    }
}

void readShop(LifeReading& view, const RuntimeState& state, const Vassal& actor,
              const sim::browser::LifeMapNodeState& node, bool actionable)
{
    auto& shop = view.shop.emplace();
    shop.region = view.location;
    const auto phase = state.compiledContent->settings().phaseDurationSec;
    readShopBoard(shop, state, actor, node);
    if (const auto* site = sim::settlement::detailed_site(state, actor.locationRegionId); site && !shop.realm) {
        shop.funds = decimal(state.hot.civilization.prestige.value_or(actor.prestige)) + " Prestige · " +
            decimal(std::floor(action_stock_total(state, site, state.practiceVocabulary.currency) * 10) / 10) + " Currency";
    }
    auto quotes = sim::vassal::quote_shop(state, actor, node, actionable);
    if (state.regionalStages && actionable) pricePracticeAlternatives(state, node, quotes);
    for (const auto& quote : quotes) {
        const auto& offer = quote.offer;
        const auto& change = offer.intervention;
        const auto& price = quote.price;
        ShopItem item{offer.offerId, offer.label, change.structureId.value_or(change.practiceId.value_or(""))};
        item.kind = change.kind;
        item.mode = change.mode;
        item.piece = item.art;
        item.price = shopPrice(state, price.prestigeCost, price.currencyCost, price.monsterPressureCost, price.phaseCost * phase);
        item.cost = shopCost(item.price);
        if (!quote.reason.empty()) {
            item.reason = actionReason(quote.reason);
            const bool draftFull = state.regionalStages && quote.reason == "practicePrefixFull" &&
                std::ranges::any_of(node.purchasedOffers, [](const auto& receipt) {
                    return receipt.intervention.kind == "practice" && receipt.intervention.mode == "learn";
                });
            if (draftFull) item.reason = "Undo a staged Practice to choose a different one.";
            item.blockedLabel = draftFull ? "Undo first" : quote.reason == "insufficientPrestige" ? "Low Prestige" :
                quote.reason == "insufficientCurrency" ? "Low Currency" :
                quote.reason == "mandateAlreadyPurchased" ? "Undo first" :
                quote.reason == "practicePrefixFull" ? "Slots full" :
                quote.reason == "noCompatibleSpan" ? "No space" :
                quote.reason == "neutralStorefront" ? "Unheld" : "Unavailable";
        }
        if (change.kind == "mandate") item.description = mandateRule(state, std::string_view(item.id).substr(6));
        else if (change.kind == "connection" && change.regionAId && change.regionBId) {
            item.label = change.mode == "add" ? "Build road" : "Remove road";
            item.description = title(change.mode) + " route · " + regionName(state, *change.regionAId) +
                " to " + regionName(state, *change.regionBId);
        } else if (change.kind == "practiceSlot") item.description = "Unlock a permanent space on this settlement's Practice board.";
        else if (change.structureId) {
            item.tier = structureTier(change.tier.value_or("bronze"), change.qualityBonus.value_or(0));
            const auto& defs = state.content->config.gamepieces.structures;
            const auto def = std::ranges::find(defs, *change.structureId, &sim::browser::GamepiecesStructures::value_type::first);
            if (def != defs.end()) item.description = decimal(def->second.footprint) + "-space building";
        } else if (change.practiceId) {
            item.tier = change.resultingTier.value_or(change.tier.value_or("bronze"));
            const auto& defs = state.content->config.gamepieces.practices;
            const auto def = std::ranges::find(defs, *change.practiceId, &sim::browser::GamepiecesPractices::value_type::first);
            if (def != defs.end()) item.description = def->second.ui.rule;
        }
        for (const auto& span : quote.placements) {
            ShopSpan available{span.origin, span.width};
            for (const auto& structure : span.demolished) {
                if (!available.replacement.empty()) available.replacement += ", ";
                available.replacement += structureLabel(state, structure);
            }
            item.spans.push_back(std::move(available));
        }
        item.command = nodeCommand("vassalPurchaseShopOffer", node.nodeId, "Staged " + item.label,
            {{"offerId", Value(item.id)}});
        offerReading(state, item, change.qualityBonus.value_or(0));
        shop.offers.push_back(std::move(item));
    }
    double prestige = 0, currency = 0, pressure = 0;
    for (const auto& receipt : node.purchasedOffers) {
        prestige += receipt.prestigeCost;
        currency += receipt.currencyCost;
        pressure += receipt.monsterPressureCost;
        std::string label = receipt.label.value_or(receipt.intervention.kind == "practiceSlot"
            ? "Unlock Practice slot " + decimal(receipt.intervention.capacity.value_or(0)) : title(receipt.intervention.kind));
        ShopItem staged{receipt.offerId, std::move(label)};
        staged.price = shopPrice(state, receipt.prestigeCost, receipt.currencyCost, receipt.monsterPressureCost, receipt.phaseCost * phase);
        staged.cost = shopCost(staged.price);
        const auto& change = receipt.intervention;
        staged.kind = change.kind;
        staged.mode = change.mode;
        staged.piece = change.practiceId.value_or(change.structureId.value_or(""));
        if (change.kind == "mandate" && shop.realm && receipt.tableauIndex) {
            const auto slot = static_cast<std::size_t>(*receipt.tableauIndex);
            shop.stagedMandate = slot;
            if (receipt.inventoryIndex && *receipt.inventoryIndex >= 0 && *receipt.inventoryIndex <= shop.offers.size())
                shop.stagedOfferIndex = static_cast<std::size_t>(*receipt.inventoryIndex);
            staged.description = mandateRule(state, std::string_view(staged.id).substr(6));
        }
        if (change.kind == "connection" && change.regionAId && change.regionBId) {
            staged.label = change.mode == "add" ? "Build road" : "Remove road";
            staged.description = regionName(state, *change.regionAId) + " to " + regionName(state, *change.regionBId);
        }
        if (receipt.placement) {
            staged.description = (receipt.placement->width == 1 ? "Space " : "Spaces ") + decimal(receipt.placement->origin + 1);
            if (receipt.placement->width > 1)
                staged.description += "–" + decimal(receipt.placement->origin + receipt.placement->width);
        }
        staged.command = nodeCommand("vassalUndoShopPurchase", node.nodeId, "Purchase removed",
            {{"offerId", Value(receipt.offerId)}});
        staged.tier = change.resultingTier.value_or(change.tier.value_or(""));
        if (change.structureId) staged.tier = structureTier(change.tier.value_or("bronze"), change.qualityBonus.value_or(0));
        offerReading(state, staged, change.qualityBonus.value_or(0));
        shop.staged.push_back(std::move(staged));
    }
    if (node.removalReceipts) {
        for (const auto& receipt : *node.removalReceipts) {
            prestige += receipt.prestigeCost.value_or(0);
            pressure += receipt.monsterPressureCost.value_or(0);
        }
    }
    auto confirm = nodeCommand("vassalConfirmLifeNode", node.nodeId, "Shop committed");
    std::string error;
    auto seconds = node.accumulatedPhaseCost * phase;
    if (actionable) {
        auto draft = state;
        const auto result = sim::apply_action(draft, {state.hot.tSec, confirm.kind, Value(confirm.payload), {}});
        if (!result) error = actionReason(result.reason);
        else if (draft.indexes.currentVassal) {
            const auto& pending = draft.tables.at(draft.indexes.currentVassal).value.lifeMap.pendingResolution;
            if (pending) seconds = pending->resolveSec - state.hot.tSec;
        }
    }
    shop.checkoutPrice = shopPrice(state, prestige, currency, pressure, seconds);
    shop.total = shopCost(shop.checkoutPrice);
    shop.changed = !shop.staged.empty() || node.practiceDraftOrder.has_value() || node.structureDraftEdits.has_value();
    if (shop.changed) confirm.feedback = "Shop committed · " + shop.total;
    view.choices.push_back({shop.changed ? "Review checkout" : "Leave shop", shop.total,
        std::move(error), {}, std::move(confirm)});
    if (class_name(actor) == "scholar") {
        auto delve = nodeCommand("vassalRerollShop", node.nodeId, "Delve begun");
        std::string reason;
        std::string detail = "Spend time to refresh this shop.";
        if (actionable) {
            auto draft = state;
            const auto result = sim::apply_action(draft, {state.hot.tSec, delve.kind, Value(delve.payload), {}});
            if (!result) reason = actionReason(result.reason);
            else if (const auto& pending = draft.tables.at(draft.indexes.currentVassal).value.lifeMap.pendingResolution) {
                const auto risk = sim::vassal::mortality_at(state, actor, pending->resolveSec);
                detail = calendarCost(state, pending->resolveSec - state.hot.tSec) +
                    " · Age " + decimal(risk.age) + " · " + decimal(std::round(risk.chance * 1000) / 10) + "% mortality";
            }
        }
        view.choices.push_back({"Delve", std::move(detail), std::move(reason), {}, std::move(delve)});
    }
}

void activeChoices(LifeReading& view, const RuntimeState& state, const Vassal& actor,
                   const sim::browser::LifeMapNodeState& node, bool actionable)
{
    if (node.contentMode == "shop") {
        if (node.shopSelection.has_key() && node.shopSelection.value() && !node.shopSelection.value()->selectedTag) {
            view.shopSpecialty = true;
            view.decisionDetail = "Choose a specialty to reveal its offers.";
            for (const auto& option : node.shopSelection.value()->choices)
                addChoice(view, state, {option.label, option.description, option.enabled ? "" : "Specialty unavailable.",
                    {}, nodeCommand("vassalSelectLifeOption", node.nodeId, "Specialty chosen", {{"optionId", Value(option.id)}})});
        } else {
            readShop(view, state, actor, node, actionable);
        }
        return;
    }
    view.atlasDecision = node.family == "crossroads" || node.campaign.has_value();
    if (node.campaign && node.campaign->lastResult) view.decisionDetail = node.campaign->lastResult->text;
    if (node.rewardAcquisition) {
        // The encounter is over. Its reward uses the normal acquisition
        // controls even when the original choice was made on the Atlas.
        view.atlasDecision = false;
        view.decisionDetail = "Claim your reward: " + node.rewardAcquisition->label;
        confirmChoice(view, state, actor, node, *node.rewardAcquisition, actionable);
        return;
    }
    if (node.campaign && !node.campaign->failed) {
        for (const auto* mode : {"attack", "duel", "quest"}) {
            addChoice(view, state, {title(mode), {}, {}, {}, nodeCommand("vassalSelectLifeOption", node.nodeId,
                "Campaign mode set", {{"optionId", Value(std::string("campaign-mode:") + mode)}}),
                node.campaign->mode == mode}, actionable);
        }
    }
    const sim::browser::LifeMapOption* selected = nullptr;
    for (const auto& option : node.options) {
        if (node.campaign && option.mode && *option.mode != node.campaign->mode && node.selectedOptionId != option.id) continue;
        const bool chosen = node.selectedOptionId == option.id;
        if (chosen) selected = &option;
        const bool road = option.intervention && option.intervention->kind == "connection";
        const auto target = road || option.locationRegionId || option.regionId ? choiceRegion(state, actor, option) : "";
        auto preview = optionPreview(state, actor, node, option, chosen);
        if (option.definitionId) preview.incoming = readHeirloom(state, *option.definitionId);
        addChoice(view, state, {option.label, {}, {}, option.definitionId.value_or(""),
            nodeCommand("vassalSelectLifeOption", node.nodeId, "Option selected", {{"optionId", Value(option.id)}}),
            chosen, target, road ? std::string(state.name(actor.locationRegionId)) : "",
            std::move(preview)}, actionable);
    }
    if (selected) confirmChoice(view, state, actor, node, *selected, actionable);
}

void readEvents(LifeReading& view, const RuntimeState& state, const Vassal& actor)
{
    const auto& history = state.histories.at(actor.lifeEvents.row);
    history.for_each([&](const auto& row, const auto& page) {
        const auto kind = state.name(row.kind);
        std::string text;
        if (kind == "nodeEntered" && row.nodeId) {
            const auto& graph = read(state, actor.lifeMap.graph);
            const auto node = std::ranges::find(graph.nodes, state.name(*row.nodeId), &sim::browser::LifeMapGraphNode::id);
            if (node != graph.nodes.end()) text = "Entered " + nodeLabel(*node);
        }
        if (text.empty()) text = row.text ? std::string(page.text.at(row.text->value)) : title(kind);
        view.events.emplace_back(static_cast<Second>(row.tSec), row.result
            ? text + " · " + title(page.text.at(row.result->value)) : text);
        if (view.events.size() > 8) view.events.erase(view.events.begin());
    });
    std::ranges::reverse(view.events);
}

// Compare the accepted inventory to the preceding one. A full-bag swap
// changes three objects and only one of them is a new relic.
void describeRelicChange(LifeResolution& recap, const RuntimeState& before, const Vassal& actor,
    const RuntimeState& accepted, const Vassal& after)
{
    const auto& previous = read(before, actor.heirlooms);
    const auto& current = read(accepted, after.heirlooms);
    const auto contains = [](const auto& slots, const auto& item) {
        return std::ranges::any_of(slots, [&](const auto& slot) { return slot && slot->instanceId == item.instanceId; });
    };
    std::string changes;
    for (const auto& item : current.equipped) {
        if (!item || contains(previous.equipped, *item)) continue;
        recap.acquired = readHeirloom(accepted, item->definitionId, &*item);
        recap.result = "Equipped " + relicLabel(accepted, item->definitionId);
    }
    for (const auto& item : current.carry) {
        if (!item || contains(previous.carry, *item)) continue;
        const auto name = relicLabel(accepted, item->definitionId);
        if (contains(previous.equipped, *item)) changes = "Moved " + name + " to the bag";
        else {
            recap.acquired = readHeirloom(accepted, item->definitionId, &*item);
            recap.acquired->effect = "Stored in the bag. Equip it to gain its effect.";
            recap.result = "Added " + name + " to the bag";
        }
    }
    for (const auto& item : previous.equipped) {
        if (!item || contains(current.equipped, *item) || contains(current.carry, *item)) continue;
        changes = "Discarded " + relicLabel(before, item->definitionId);
    }
    for (const auto& item : previous.carry) {
        if (!item || contains(current.carry, *item) || contains(current.equipped, *item)) continue;
        if (!changes.empty()) changes += " · ";
        changes += "Discarded " + relicLabel(before, item->definitionId);
    }
    if (!changes.empty()) recap.events.push_back(std::move(changes));
}

LifeMoment moment(const RuntimeState& state, const Vassal& actor)
{
    const auto seasons = state.tables.view(state.hot.seasons);
    const auto season = static_cast<std::size_t>(state.hot.currentSeasonIndex);
    return {static_cast<Second>(state.hot.tSec),
        sim::vassal::mortality_at(state, actor, actor.endSec.value_or(state.hot.tSec)).age,
        prestigeAccount(state, actor), actor.developmentProgress,
        (season < seasons.size() ? title(state.name(seasons[season])) + " · " : "") + "Year " + decimal(state.hot.year)};
}

VassalStatus status(const RuntimeState& state, const Vassal& actor, std::string_view identity)
{
    VassalStatus hud;
    hud.age = sim::vassal::mortality_at(state, actor, actor.endSec.value_or(state.hot.tSec)).age;
    hud.portrait = portraitArt(read(state, actor.portrait), actor.founderClassId ? state.name(*actor.founderClassId) : "", hud.age);
    hud.level = std::max(0., actor.nextDevelopmentChoiceId - 1);
    hud.exp = actor.developmentProgress;
    hud.identity = std::string(identity);
    hud.pendingLevels = static_cast<double>(read(state, actor.developmentChoiceQueue).size());
    hud.prestige = prestigeAccount(state, actor);
    hud.prestigeIncome = sim::vassal::resolution_gains(state, actor, {}).prestige;
    hud.prestigeSources.emplace_back("Vassal base", 3);
    const auto mods = bonuses(state, actor);
    if (identity != "scholar") {
        hud.prestigeSources.emplace_back("Cunning", whole(actor.stats.cunning));
        if (mods.cunning) hud.prestigeSources.emplace_back("Equipped Heirlooms", mods.cunning);
    }
    if (state.hot.rulesetId && !state.regionalStages) {
        for (const auto id : player_sites(state)) {
            const auto& site = sim::settlement::site_at(state, id);
            const auto& people = sim::settlement::population_totals(state, id).byResidency;
            const auto income = static_cast<double>((people[0].total() + people[1].total()) / 20);
            hud.prestigeSources.emplace_back(regionName(state, state.name(site.regionId)), income);
        }
    }
    if (mods.patronage) hud.prestigeSources.emplace_back("Equipped Heirlooms · Patronage only", mods.patronage);
    for (std::size_t i = 0; i < statIds.size(); ++i)
        hud.stats.emplace_back(statLabel(statIds[i], identity), actor.stats.*statMembers[i]);
    const auto& heirlooms = read(state, actor.heirlooms);
    const auto add = [&](const auto& slots, auto& readings) {
        for (std::size_t i = 0; i < slots.size(); ++i)
            if (slots[i]) readings[i] = readHeirloom(state, slots[i]->definitionId, &*slots[i]);
    };
    add(heirlooms.equipped, hud.equipped);
    add(heirlooms.carry, hud.carry);
    add(read(state, state.hot.civilization.heirloomVault), hud.vault);
    if (actor.commission.has_key() && actor.commission.value()) {
        const auto& commission = *actor.commission.value();
        hud.commission = read(state, commission.label);
        hud.commissionDetail = (commission.amount ? decimal(commission.progress) + "/" + decimal(*commission.amount) : "In progress") +
            " · " + decimal(commission.prestige) + " Prestige";
        hud.commissionHelp = read(state, commission.description);
    } else if (actor.classId == sim::browser::SpecialistClass::warrior) {
        hud.retinue = "Retinue +" + decimal(sim::territory::retinue(state, actor)) +
            " · Next at " + decimal((std::floor(std::max(0., prestigeAccount(state, actor)) / 10) + 1) * 10) + " Prestige";
    }
    return hud;
}

}

LifeResolution readLifeResolution(const RuntimeState& before, const RuntimeState& accepted,
    std::string_view command, bool resumed)
{
    if (!before.indexes.currentVassal) return {};
    const auto& actor = before.tables.at(before.indexes.currentVassal).value;
    const auto& after = accepted.tables.at(before.indexes.currentVassal).value;
    const auto& pending = after.lifeMap.pendingResolution;
    const auto nodeId = pending ? std::optional(pending->nodeId) : actor.lifeMap.currentNodeId;
    if (!nodeId) return {};
    const auto& graph = read(before, actor.lifeMap.graph);
    const auto node = std::ranges::find(graph.nodes, before.name(*nodeId), &sim::browser::LifeMapGraphNode::id);
    const auto& nodes = read(accepted, after.lifeMap.nodeStates);
    const auto active = std::ranges::find(nodes, before.name(*nodeId), &sim::browser::LifeMapNodeStates::value_type::first);
    const bool delve = command == "vassalRerollShop" ||
        (pending && pending->kind == sim::browser::PendingLifeMapKind::shopDelve);
    const bool atlas = active != nodes.end() && (active->second.family == "crossroads" || active->second.campaign);
    auto region = std::string(accepted.name(after.locationRegionId));
    if (active != nodes.end()) {
        const auto& decision = active->second;
        const auto choice = std::ranges::find(decision.options, decision.selectedOptionId.value_or(""),
            &sim::browser::LifeMapOption::id);
        if (choice != decision.options.end()) region = choiceRegion(before, actor, *choice);
    }
    const auto start = pending ? pending->startSec : before.hot.tSec;
    LifeResolution resolution{.actor = std::string(before.name(actor.vassalId)),
        .title = delve ? "Delve" : node != graph.nodes.end() ? nodeLabel(*node) : "Life decision",
        .region = settlementName(accepted, region),
        .before = moment(before, actor), .delve = delve, .resumed = resumed, .atlas = atlas,
        .start = static_cast<Second>(start), .node = std::string(before.name(*nodeId))};
    if (command == "vassalConfirmLifeNode" && !after.endedReason && !resumed) {
        // Accepting the reward clears rewardAcquisition on the node.
        const auto& priorNodes = read(before, actor.lifeMap.nodeStates);
        const auto prior = std::ranges::find(priorNodes, before.name(*nodeId), &sim::browser::LifeMapNodeStates::value_type::first);
        if (prior != priorNodes.end() && (prior->second.family == "relic" || prior->second.rewardAcquisition)) {
            describeRelicChange(resolution, before, actor, accepted, after);
            const auto& reward = prior->second.rewardAcquisition;
            if (resolution.result.empty() && reward && reward->definitionId)
                resolution.result = "Declined " + relicLabel(before, *reward->definitionId);
        }
        if (resolution.result.empty() && active != nodes.end() && active->second.family == "relic") {
            const auto& decision = active->second;
            const auto option = std::ranges::find(decision.options, decision.selectedOptionId.value_or(""),
                &sim::browser::LifeMapOption::id);
            if (option != decision.options.end() && option->definitionId && !option->emptyRelic.value_or(false))
                resolution.result = "Declined " + relicLabel(accepted, *option->definitionId);
        }
    }
    if (resumed && active != nodes.end() && active->second.family == "relic" && !after.endedReason) {
        // A saved resolution may only carry the post-choice inventory.
        // Identify what it contains without inventing a displacement.
        const auto& decision = active->second;
        const auto option = std::ranges::find(decision.options, decision.selectedOptionId.value_or(""),
            &sim::browser::LifeMapOption::id);
        if (option != decision.options.end() && option->definitionId) {
            const auto& gear = read(accepted, after.heirlooms);
            const auto identify = [&](const auto& items, bool equipped) {
                for (const auto& item : items) {
                    if (!item || item->definitionId != *option->definitionId) continue;
                    resolution.acquired = readHeirloom(accepted, item->definitionId, &*item);
                    resolution.result = resolution.acquired->label + (equipped ? " · Equipped" : " · In the bag");
                    if (!equipped) resolution.acquired->effect = "Stored in the bag. Equip it to gain its effect.";
                    break;
                }
            };
            identify(gear.equipped, true);
            if (!resolution.acquired) identify(gear.carry, false);
        }
    }
    if (!pending && (after.endedReason || !after.lifeMap.currentNodeId || (accepted.hot.runStatus && accepted.hot.runStatus->complete)))
        finishLifeResolution(resolution, accepted);
    return resolution;
}

void finishLifeResolution(LifeResolution& recap, const RuntimeState& state)
{
    const auto& lineage = state.hot.civilization.vassalLineage;
    const auto id = state.find_id<sim::runtime::VassalId>(recap.actor);
    const auto actors = state.tables.view(lineage.vassalsById);
    const auto actor = std::ranges::find_if(actors, [&](const auto& entry) { return entry.value.vassalId == id; });
    if (actor == actors.end()) return;
    const auto& vassal = actor->value;
    recap.after = moment(state, vassal);
    recap.ended = vassal.endedReason.has_value();
    const auto& nodes = read(state, vassal.lifeMap.nodeStates);
    const auto node = std::ranges::find(nodes, recap.node, &sim::browser::LifeMapNodeStates::value_type::first);
    if (recap.ended) {
        recap.result = std::string(state.name(vassal.archetype)) + (vassal.isDead ? " died" : " retired");
        if (vassal.deathCause) recap.result += " · " + title(state.name(*vassal.deathCause));
        if (lineage.lastInheritanceReport) {
            const auto& inheritance = read(state, *lineage.lastInheritanceReport);
            if (inheritance.vassalId == recap.actor)
                for (const auto& item : inheritance.entries)
                    recap.events.push_back(item.label + " · " + title(item.outcome));
        }
    } else if (recap.delve) recap.result = "The Shop has new offers.";
    else {
        if (vassal.lifeMap.currentNodeId && node != nodes.end() && node->second.campaign && node->second.campaign->lastResult)
            recap.result = node->second.campaign->lastResult->text;
        if (recap.result.empty()) recap.result = "Decision resolved.";
    }
    if (node != nodes.end() && node->second.resolvedSec == state.hot.tSec && node->second.mortality) {
        const auto& age = *node->second.mortality;
        if (age.chance > 0) recap.events.push_back("Age roll " + decimal(std::round(age.roll * 1000) / 10) +
            " against " + decimal(std::round(age.chance * 1000) / 10) + "% mortality");
        if (node->second.resolutionResult == "mandatePrevented")
            recap.events.push_back(std::string(mandate_protection_label(state)) + " prevented death.");
    }
    const auto& queue = read(state, vassal.developmentChoiceQueue);
    if (!recap.ended && !queue.empty())
        recap.events.push_back(queue.size() == 1 ? "Level up ready" : std::to_string(queue.size()) + " level-ups ready");
    recap.ready = true;
}

std::string actionReason(std::string_view code)
{
    constexpr std::pair<std::string_view, std::string_view> messages[]{
        {"insufficientPrestige", "Not enough Prestige."},
        {"insufficientCurrency", "This settlement has insufficient available Currency."},
        {"practiceUnlockUnavailable", "This slot is unavailable or you have insufficient Prestige."},
        {"offerUnavailable", "That offer is no longer in this shop."},
        {"mandateAlreadyPurchased", "Undo the staged Mandate to choose another."},
        {"invalidMandateSlot", "Choose an active Mandate slot."},
        {"nodeUnavailable", "This node cannot be entered from your current path."},
        {"nodeAlreadyActive", "Finish the current node first."},
        {"resolutionPending", "Advance to resolve the current decision."},
        {"commissionRequired", "Choose a Commission first."},
        {"heirloomLoadoutRequired", "Set the successor's Heirloom loadout first."},
        {"developmentChoiceRequired", "Choose a development stat first."},
        {"campaignUnavailable", "This encounter is unavailable with your current force or resources."},
        {"warriorRequired", "This node requires an established Warrior."},
        {"shopSpecialtyRequired", "Choose a shop specialty first."},
        {"connectionUnavailable", "This route already exists or cannot be removed."},
        {"shopUnavailable", "There is no active shop at this site."},
        {"outsideConstructionStrip", "The building extends beyond the construction strip."},
        {"stagedStructureOverlap", "That footprint overlaps a staged building."},
        {"noCompatibleSpan", "There is no compatible span in the construction strip."},
        {"invalidPurchaseOrder", "Choose an unlocked Practice slot."},
        {"invalidReplacement", "The Practice to replace is no longer in that slot."},
        {"practicePrefixFull", "The staged Practices need more unlocked slots."},
        {"practiceUnlockInUse", "A staged choice still uses this Practice slot."},
        {"placementUnavailable", "That Structure is no longer available."},
        {"placementLocked", "This Structure placement cannot be edited."},
        {"scholarRequired", "Only an established Scholar can Delve."},
        {"stagedPurchases", "Remove staged purchases before delving."},
        {"neutralStorefront", "A neutral storefront cannot install this card."},
        {"heirloomOverflowPending", "Choose which Heirlooms to keep in the vault first."}
    };
    const auto match = std::ranges::find(messages, code, &std::pair<std::string_view, std::string_view>::first);
    return match == std::end(messages) ? title(code) + "." : std::string(match->second);
}

std::string readActiveVassalPortrait(const RuntimeState& state)
{
    if (!state.indexes.currentVassal) return {};
    const auto& actor = state.tables.at(state.indexes.currentVassal).value;
    const auto age = sim::vassal::mortality_at(state, actor, actor.endSec.value_or(state.hot.tSec)).age;
    return portraitArt(read(state, actor.portrait), actor.founderClassId ? state.name(*actor.founderClassId) : "", age);
}

LifeReading readLifeMap(const RuntimeState& state, bool actionable, bool detail)
{
    LifeReading view;
    view.nextChoicesOnly = state.regionalStages.has_value();
    const auto& lineage = state.hot.civilization.vassalLineage;
    const bool terminal = state.hot.runStatus && state.hot.runStatus->complete;
    view.tenures = lineage.tenuresRemaining;
    view.rerolls = lineage.candidateRerollCount;
    const auto* actor = state.indexes.currentVassal ? &state.tables.at(state.indexes.currentVassal).value : nullptr;
    const bool choosing = !actor;
    if (choosing) {
        const auto& pool = read(state, lineage.pendingCandidates);
        view.choosingFounder = std::ranges::any_of(pool, [](const auto& candidate) { return candidate.founderClassId.has_value(); });
        for (std::size_t i = 0; i < pool.size(); ++i) {
            const auto& source = pool[i];
            const auto identity = source.founderClassId.value_or(!source.classId ? "" :
                source.classId == sim::browser::SpecialistClass::warrior ? "warrior" : "scholar");
            LifeCandidate candidate{source.candidateId, source.archetype, portraitArt(source.portrait,
                source.founderClassId.value_or(""), source.founderClassId ? source.age : 35),
                settlementName(state, source.locationRegionId), source.locationRegionId, identity,
                source.signatureNode ? source.signatureNode->label : "",
                source.signatureNode ? source.signatureNode->description : "", source.age, source.prestige};
            const std::array values{source.stats.cunning, source.stats.wisdom, source.stats.effectiveness, source.stats.intelligence};
            for (std::size_t stat = 0; stat < statIds.size(); ++stat)
                candidate.stats.emplace_back(statLabel(statIds[stat], identity), values[stat]);
            candidate.command = {"settlementSelectVassal", {{"candidateIndex", Value(double(i))}}, source.archetype + " appointed"};
            view.candidates.push_back(std::move(candidate));
        }
        const bool overflow = lineage.pendingVaultOverflow && !read(state, *lineage.pendingVaultOverflow).empty();
        view.canReroll = actionable && !terminal && !overflow && !pool.empty();
        if (overflow) {
            view.decision = "Heirloom vault overflow";
            view.decisionDetail = "The vault holds six Heirlooms. Select six to keep and confirm the inheritance.";
            for (const auto& item : read(state, *lineage.pendingVaultOverflow)) {
                LifePreview preview;
                preview.incoming = readHeirloom(state, item.definitionId, &item);
                view.choices.push_back({relicLabel(state, item.definitionId), {}, {}, item.definitionId,
                    {"vassalResolveVaultOverflow", {{"instanceId", Value(item.instanceId)}}, {}}, false, {}, {}, std::move(preview)});
            }
        }
        const auto actors = state.tables.view(lineage.vassalsById);
        if (!actors.empty()) {
            actor = &actors.back().value;
            if (actor->endedReason) {
                view.succession = std::string(state.name(actor->archetype)) + (actor->isDead ? " died" : " retired");
                if (actor->deathCause) view.succession += " · " + title(state.name(*actor->deathCause));
                if (actor->endSec) view.succession += " at " + decimal(*actor->endSec) + " s";
            }
        }
    }
    if (!actor) return view;
    view.actor = state.name(actor->vassalId);
    view.name = state.name(actor->archetype);
    view.region = state.name(actor->locationRegionId);
    view.location = settlementName(state, view.region);
    const auto identity = actor->classId ? class_name(*actor) : actor->founderClassId
        ? state.name(*actor->founderClassId) : std::string_view{};
    if (detail) {
        view.status = status(state, *actor, identity);
        readEvents(view, state, *actor);
    }
    const auto& map = actor->lifeMap;
    const auto& graph = read(state, map.graph);
    const auto& available = read(state, map.availableNodeIds);
    const auto& states = read(state, map.nodeStates);
    if (map.currentNodeId) view.current = state.name(*map.currentNodeId);
    view.nodes.reserve(graph.nodes.size());
    for (const auto& source : graph.nodes) {
        auto label = nodeLabel(source);
        const auto icon = nodeIcon(source);
        const auto family = source.specialRelic.value_or(false) ? "specialRelic" : source.family;
        LifeNode node{source.id, label, icon, {}, source.signatureNode ? source.signatureNode->description : source.stockOutput
            ? "Choose Practices that produce " + *source.stockOutput + " Stock." : readingText(nodeDescriptions, family),
            source.position.x, source.position.y};
        node.signature = source.signatureNode.has_value();
        if (view.nextChoicesOnly) {
            if (source.signatureNode && source.signatureNode->groupId == "tagShop" && source.signatureNode->tag)
                node.description = "Choose " + *source.signatureNode->tag + " Practices or Structures.";
            else if (family == "foodShop") node.description = "Choose Food Practices or Structures.";
            else if (family == "housingShop") node.description = "Choose Housing Practices or Structures.";
            else if (family == "patronage") node.description = "Seek a patron to earn Prestige.";
            else if (family == "practiceReform") node.description = "Change the Practices in this settlement.";
            else if (family == "publicWorks") node.description = "Build or replace a Structure here.";
            else if (family == "crossroads") node.description = "Travel, build a road or tour this region.";
        }
        node.risky = icon == "crisis" || icon == "monsterHunt" || icon == "relic";
        const auto existing = std::ranges::find(states, source.id, &sim::browser::LifeMapNodeStates::value_type::first);
        if (source.id == view.current && !choosing) {
            node.status = NodeStatus::current;
            view.decision = label;
        } else if (existing != states.end() && existing->second.resolved) {
            node.status = NodeStatus::completed;
            node.detail = "Completed" + (existing->second.resolvedSec ? " at " + decimal(*existing->second.resolvedSec) + " s" : "") +
                (existing->second.resolutionResult ? " · " + title(*existing->second.resolutionResult) : "");
        } else if (!terminal && !choosing && std::ranges::find(available, source.id) != available.end()) {
            node.reachable = true;
            auto command = nodeCommand("vassalEnterLifeNode", source.id, "Entered " + label);
            node.detail = actionable ? quoteReason(state, command) : "Return to Live to enter this node.";
            if (node.detail.empty() || !actionable) node.status = NodeStatus::available;
        } else node.detail = "Locked · This node is not a direct continuation of your route.";
        view.graphMinY = std::min(view.graphMinY, node.y);
        view.graphMaxY = std::max(view.graphMaxY, node.y);
        view.nodes.push_back(std::move(node));
    }
    const auto index = [&](std::string_view id) {
        return static_cast<std::size_t>(std::ranges::find(view.nodes, id, &LifeNode::id) - view.nodes.begin());
    };
    for (const auto& edge : graph.edges) {
        const auto from = index(edge.fromNodeId), to = index(edge.toNodeId);
        if (from < view.nodes.size() && to < view.nodes.size()) view.paths.emplace_back(from, to);
    }
    if (!detail || choosing || terminal) return view;
    if (map.pendingResolution) {
        const auto& pending = *map.pendingResolution;
        view.progress.emplace(static_cast<Second>(pending.startSec), static_cast<Second>(pending.resolveSec));
        view.decisionDetail = pending.kind == sim::browser::PendingLifeMapKind::shopDelve ? "Delve in progress" :
            pending.kind == sim::browser::PendingLifeMapKind::campaignEncounter ? "Campaign encounter in progress" : "Resolution in progress";
    } else if (lineage.pendingHeirloomLoadout) {
        view.decision = "Successor's Heirlooms";
        view.decisionDetail = "Choose up to three Heirlooms from the vault, then confirm the loadout.";
        for (const auto& item : read(state, state.hot.civilization.heirloomVault)) {
            if (!item) continue;
            LifePreview preview;
            preview.incoming = readHeirloom(state, item->definitionId, &*item);
            view.choices.push_back({relicLabel(state, item->definitionId), {}, {}, item->definitionId,
                {"vassalConfirmHeirloomLoadout", {{"instanceId", Value(item->instanceId)}}, {}}, false, {}, {}, std::move(preview)});
        }
    } else if (const auto& queue = read(state, actor->developmentChoiceQueue); !queue.empty()) {
        view.decision = "Level up";
        view.decisionDetail = "Choose a stat to unlock the next node." +
            (queue.size() > 1 ? " " + std::to_string(queue.size()) + " upgrades queued." : "");
        for (const auto& id : queue.front().offeredStatIds) {
            const auto stat = std::ranges::find(statIds, id);
            if (stat == statIds.end()) continue;
            const auto value = actor->stats.*statMembers[stat - statIds.begin()];
            const auto label = statLabel(id, identity);
            LifePreview preview{view.location};
            preview.effects.push_back({label, decimal(value), decimal(whole(value) + 1)});
            preview.summary = statPower(state, *actor, id, value, identity);
            preview.power = statPower(state, *actor, id, whole(value) + 1, identity);
            view.choices.push_back({label, {}, {}, {}, {"vassalChooseDevelopmentStat",
                {{"choiceId", Value(queue.front().choiceId)}, {"statId", Value(id)}}, "Stat improved"},
                false, {}, {}, std::move(preview)});
        }
    } else if (actor->commissionOffers && actor->commissionOffers->size()) {
        view.decision = "Commission";
        view.decisionDetail = "Complete it through your vassal’s nodes, then choose the next.";
        for (const auto& offer : state.tables.view(*actor->commissionOffers)) {
            LifePreview preview{offer.locationLabel ? read(state, *offer.locationLabel) : view.location};
            preview.effects.push_back({"Commission", "Open offer", "Active"});
            preview.consequences.push_back(read(state, offer.description));
            preview.consequences.push_back(std::string(state.name(offer.difficulty)));
            preview.consequences.push_back("Reward on completion · " + decimal(offer.prestige) + " Prestige");
            view.choices.push_back({read(state, offer.label), {}, {}, {}, {"vassalChooseCommission",
                {{"offerId", Value(std::string(state.name(offer.offerId)))}}, "Commission accepted"},
                false, {}, {}, std::move(preview)});
        }
    } else if (!view.current.empty()) {
        const auto node = std::ranges::find(states, view.current, &sim::browser::LifeMapNodeStates::value_type::first);
        if (node != states.end()) activeChoices(view, state, *actor, node->second, actionable);
    }
    return view;
}

std::optional<std::vector<std::size_t>> plannedLifeRoute(const LifeReading& life, std::vector<std::size_t> pins)
{
    if (pins.empty()) return std::vector<std::size_t>{};
    const auto count = life.nodes.size();
    std::vector<std::vector<std::size_t>> outgoing(count);
    for (const auto& [from, to] : life.paths) outgoing[from].push_back(to);
    const auto pathsFrom = [&](std::size_t start) {
        std::vector<std::size_t> previous(count, count), queue{start};
        previous[start] = start;
        for (std::size_t i = 0; i < queue.size(); ++i) {
            for (const auto next : outgoing[queue[i]]) {
                if (previous[next] != count) continue;
                previous[next] = queue[i];
                queue.push_back(next);
            }
        }
        return previous;
    };
    std::vector<std::pair<std::size_t, std::size_t>> order;
    for (const auto pin : pins) {
        const auto paths = pathsFrom(pin);
        order.emplace_back(std::ranges::count_if(pins, [&](auto next) { return paths[next] != count; }), pin);
    }
    std::ranges::sort(order, std::greater<>{});
    std::vector<std::size_t> starts;
    for (std::size_t i = 0; i < count; ++i) {
        const auto& node = life.nodes[i];
        if ((!life.current.empty() && node.id == life.current) || (life.current.empty() && node.reachable)) starts.push_back(i);
    }
    std::ranges::sort(starts, {}, [&](auto i) -> const std::string& { return life.nodes[i].id; });
    const auto first = order.front().second;
    if (const auto match = std::ranges::find(starts, first); match != starts.end())
        std::rotate(starts.begin(), match, match + 1);
    const auto origin = std::ranges::find_if(starts, [&](auto start) { return pathsFrom(start)[first] != count; });
    if (origin == starts.end()) return {};
    std::vector<std::size_t> route{*origin};
    for (const auto& [_, pin] : order) {
        const auto start = route.back();
        const auto paths = pathsFrom(start);
        if (paths[pin] == count) return {};
        std::vector<std::size_t> segment;
        for (auto cursor = pin; cursor != start; cursor = paths[cursor]) segment.push_back(cursor);
        route.insert(route.end(), segment.rbegin(), segment.rend());
    }
    return route;
}

ShopDraft::ShopDraft(std::shared_ptr<const sim::RuntimeState> baseline)
    : base_(std::move(baseline)), projected_(base_)
{}

std::string ShopDraft::check(const LifeCommand& command) const
{
    if (!projected_) return "The shop is no longer available.";
    auto next = *projected_;
    const auto result = sim::apply_action(next, {next.hot.tSec, command.kind, Value(command.payload), {}});
    return result ? "" : actionReason(result.reason);
}

std::string ShopDraft::stage(const LifeCommand& command)
{
    if (!projected_) return "The shop is no longer available.";
    auto next = std::make_shared<RuntimeState>(*projected_);
    const auto result = sim::apply_action(*next, {next->hot.tSec, command.kind, Value(command.payload), {}});
    if (!result) return actionReason(result.reason);
    commands_.push_back(command);
    projected_ = std::move(next);
    return {};
}

bool ShopDraft::undo()
{
    if (empty()) return false;
    ShopDraft restored(base_);
    for (std::size_t i = 0; i + 1 < commands_.size(); ++i)
        if (!restored.stage(commands_[i]).empty()) return false;
    *this = std::move(restored);
    return true;
}

LifeReading ShopDraft::reading() const
{
    return projected_ ? readLifeMap(*projected_, true, true) : LifeReading{};
}

ShopReading ShopDraft::board() const
{
    ShopReading board;
    if (!projected_ || !projected_->indexes.currentVassal) return board;
    const auto& state = *projected_;
    const auto& actor = state.tables.at(state.indexes.currentVassal).value;
    if (!actor.lifeMap.currentNodeId) return board;
    const auto& nodes = read(state, actor.lifeMap.nodeStates);
    const auto node = std::ranges::find(nodes, state.name(*actor.lifeMap.currentNodeId),
        &sim::browser::LifeMapNodeStates::value_type::first);
    if (node != nodes.end()) readShopBoard(board, state, actor, node->second);
    return board;
}

std::vector<SupportChange> ShopDraft::supportChanges(const LifeCommand* placement) const
{
    if (!projected_) return {};
    if (placement) {
        auto candidate = *this;
        if (!candidate.stage(*placement).empty()) return {};
        return candidate.supportChanges();
    }
    const auto& state = *projected_;
    if (!state.indexes.currentVassal) return {};
    const auto& actor = state.tables.at(state.indexes.currentVassal).value;
    const auto* site = sim::settlement::detailed_site(state, actor.locationRegionId);
    if (!site || site->neutral || !actor.lifeMap.currentNodeId) return {};
    const auto& nodes = read(state, actor.lifeMap.nodeStates);
    const auto node = std::ranges::find(nodes, state.name(*actor.lifeMap.currentNodeId),
        &sim::browser::LifeMapNodeStates::value_type::first);
    if (node == nodes.end()) return {};
    const auto draft = structure_draft(state, *site, node->second);
    if (!draft.result) return {};
    std::vector<sim::runtime::StructureCell> ready, finished;
    for (const auto& slot : draft.slots) {
        if (!slot) continue;
        auto cell = slot->confirmed.value_or(sim::runtime::StructureCell{
            .structureId = state.find_id<sim::runtime::StructureId>(slot->placement.structureId),
            .qualityBonus = slot->placement.qualityBonus});
        cell.origin = static_cast<std::uint32_t>(slot->placement.origin);
        if (slot->confirmed) ready.push_back(cell);
        finished.push_back(cell);
    }
    const auto staffing = sim::practice::detail::workers(state, *site);
    std::vector<SupportChange> result;
    for (const auto slot : site->detailedState.practiceSlots.slots) {
        if (!slot) continue;
        const auto& row = state.tables.at(slot);
        const auto& def = sim::practice::detail::definition(state, row.practiceId);
        if (def.stockCapacity <= 0) continue;
        const auto scholar = staffing[row.slot].scholar;
        const auto before = readPracticeSupport(state, *site, row.slot, scholar);
        auto checkout = readPracticeSupport(state, *site, row.slot, scholar, std::span<const sim::runtime::StructureCell>(ready));
        auto after = readPracticeSupport(state, *site, row.slot, scholar, std::span<const sim::runtime::StructureCell>(finished));
        if (before.output == checkout.output && before.capacity == checkout.capacity &&
            checkout.output == after.output && checkout.capacity == after.capacity) continue;
        for (const auto& source : before.sources) {
            const bool retained = std::ranges::any_of(after.sources, [&](const Reading& other) {
                return other.label == source.label && other.detail == source.detail && other.value == source.value;
            });
            if (!retained) {
                auto removed = source;
                removed.label += " · removed";
                after.sources.push_back(std::move(removed));
            }
        }
        result.push_back({practiceLabel(state, state.name(row.practiceId)), {before.output, checkout.output, after.output},
            {before.capacity, checkout.capacity, after.capacity}, std::move(after.sources)});
    }
    return result;
}

}
