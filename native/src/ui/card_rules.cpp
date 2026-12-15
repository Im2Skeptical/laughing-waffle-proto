#include "card_rules.hpp"

#include "sim/vassal/detail.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <variant>

namespace waffle::connected {
namespace {
using namespace sim::browser;
using sim::vassal::detail::decimal;

std::string title(std::string_view value)
{
    std::string result(value);
    if (!result.empty()) result.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(result.front())));
    return result;
}

std::string lower(std::string value)
{
    for (auto& c : value) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return value;
}

std::string join(const std::vector<std::string>& values, std::string_view separator)
{
    std::string result;
    for (const auto& value : values) {
        if (!result.empty()) result += separator;
        result += value;
    }
    return result;
}

// String(Math.round(value * 100) / 100)
std::string fmt(double value) { return decimal(std::floor(value * 100 + .5) / 100); }
std::string traitsStock(const std::vector<std::string>& values) { return join(values, " or ") + " Stock"; }

std::string collapse(std::string text)
{
    std::string result;
    for (const char c : text)
        if (!(c == ' ' && !result.empty() && result.back() == ' ')) result += c;
    return result;
}

// defs/mechanics.js
struct Mechanic { std::string_view id, name, icon, definition; };
constexpr std::array<Mechanic, 34> mechanics{{
    {"outputMultiplier", "Output Multiplier", "stock", "Adds to the base ×1 Stock output pool. The card states its conditions. Capacity, recipe costs, Research and Charge gain are separate."},
    {"capacityMultiplier", "Capacity Multiplier", "stock", "Adds to the base ×1 hosted Stock capacity pool. More room does not increase production. The card states its conditions."},
    {"creep", "Creep", "monster", "The shared Monster threat meter. At 100 Creep by default, trigger a Monster Spawn and retain excess Creep. Direct Creep gains bypass Resistance."},
    {"monsterSpawn", "Monster Spawn", "monster", "One Monster threat resolution. It advances one front. A successful defense holds the region and gives the repelled Monster +1 Strength for its next attack. With no advancing front, a Spawn may create or strengthen a Monster. A direct Spawn leaves Creep unchanged. Each resolution emits one global event."},
    {"monsterActivity", "Monster activity", "monster", "A regional Monster advance, expansion, appearance or strengthening. One Monster Spawn may cause activity in more than one region. This is separate from Creep gain and the once-per-Spawn event."},
    {"synthesis", "Synthesis", "knowledge", "Counts other Scholar-staffed Practices with currently supplied recipes in this settlement. The card states whether it adds to Output or Capacity Multiplier."},
    {"monsterTrophies", "Monster Trophies", "monster", "Counts Monsters destroyed by this civilisation. Trophies persist across Vassal lives; they are not spendable Stock. The card states whether it adds to Output or Capacity Multiplier."},
    {"economicRegions", "Economic Regions", "trade", "Counts occupied settlements in the same connected trade zone. The card gives its Output Multiplier contribution."},
    {"stock", "Stock", "stock", "Resources held by a Practice. Each unit carries its host's Stock traits. Produce adds units up to capacity; Consume spends matching units."},
    {"chaos", "Chaos", "chaos", "Accumulated threat. Chaos exceeding Resistance generates passive Creep."},
    {"research", "Research", "research", "Research gained by the realm, separate from hosted Stock."},
    {"training", "Specialist training", "population", "Trains the named specialist class. The card specifies the amount and requirements."},
    {"housing", "Housing", "housingCapacity", "Room for population. This Practice effect adds Housing for the current phase."},
    {"mealSaving", "Meal saving", "food", "Reduces Edible Stock needed at the settlement's next meal."},
    {"resistance", "Chaos resistance", "faith", "Contains accumulated Chaos. Passive Creep stops while Resistance meets or exceeds Chaos. Direct Creep gains bypass it."},
    {"development", "Development", "prestige", "A bonus to a future Vassal candidate of the named class."},
    {"shopQuality", "Shop quality bonus", "activation", "A banked quality bonus for the next local shop, capped at 3."},
    {"support", "Support", "support", "Martial Support or a banked contribution. The card specifies which action can use it."},
    {"preview", "Preview", "hourglass", "A banked local preview bonus, capped at 3."},
    {"seasonalFood", "Seasonal food boost", "food", "Extra Stock for one local seasonal Food Practice in its next two seasons this year."},
    {"conversion", "Conversion", "population", "Converts eligible residents to the institution's allegiance using its recipe and targeting rules."},
    {"politicalForce", "Political Force", "support", "Supplied occupation or defensive Force, with the duration stated on the card."},
    {"death", "Death", "death", "A population death. The card specifies scope and qualifying conditions."},
    {"monsterDestruction", "Monster destruction", "monster", "A Monster actually destroyed, distinct from repelling its attack."},
    {"defense", "Defense", "defense", "A successful defense against an attack. The card specifies the relevant settlement."},
    {"installation", "Practice installation", "stock", "A Practice installed in a settlement."},
    {"danger", "Danger", "danger", "A survived Danger event."},
    {"campaign", "Campaign", "campaign", "A won Campaign."},
    {"externalTrade", "External Trade", "trade", "A resolved external Trade."},
    {"challenge", "Challenge", "challenge", "A completed Challenge."},
    {"settlementLoss", "Settlement loss", "death", "A settlement lost to Monsters."},
    {"crisis", "Crisis", "danger", "A resolved Crisis."},
    {"", "", "", ""}, {"", "", "", ""},
}};

const Mechanic& mechanic(std::string_view id)
{
    const auto found = std::ranges::find(mechanics, id, &Mechanic::id);
    return found == mechanics.end() ? mechanics.back() : *found;
}

// PracticeEffect variant order: op, MECHANIC_EFFECTS label and mechanic.
struct EffectBinding { std::string_view op, label, mechanic; };
constexpr std::array<EffectBinding, 16> effectBindings{{
    {"addMonsterPressure", "Creep", "creep"}, {"triggerMonsterSpawn", "Monster Spawn", "monsterSpawn"},
    {"generateStock", "Stock", "stock"}, {"addChaos", "Chaos", "chaos"}, {"research", "Research", "research"},
    {"train", "Specialists trained", "training"}, {"addHousingForPhase", "Housing", "housing"},
    {"reduceLocalFoodRequirement", "Edible saved", "mealSaving"},
    {"addFaithChaosResistance", "Chaos resistance", "resistance"},
    {"bankCandidateDevelopment", "Candidate development", "development"},
    {"bankShopQuality", "Shop quality bonus", "shopQuality"}, {"bankSupport", "Support banked", "support"},
    {"bankPreview", "Preview bonus", "preview"}, {"boostSeasonalFood", "Seasonal food boost", "seasonalFood"},
    {"convertPopulation", "Population conversion", "conversion"}, {"politicalForce", "Political Force", "politicalForce"},
}};

// TriggerClause variant order: kind, MECHANIC_EVENTS name and mechanic.
struct EventBinding { std::string_view kind, name, mechanic; };
constexpr std::array<EventBinding, 18> eventBindings{{
    {"monsterSpawn", "Monster Spawn", "monsterSpawn"}, {"monsterPressure", "Monster activity", "monsterActivity"},
    {"stockGenerated", "Stock production", "stock"}, {"stockConsumed", "Stock consumption", "stock"},
    {"chaosIncreased", "Chaos increase", "chaos"}, {"candidateDevelopment", "Candidate Development", "development"},
    {"supportContributed", "Support contribution", "support"}, {"martialActionResolved", "Martial action", "support"},
    {"populationDied", "Population death", "death"}, {"monsterDestroyed", "Monster destruction", "monsterDestruction"},
    {"defenseSucceeded", "Successful Defense", "defense"}, {"practiceInstalled", "Practice installation", "installation"},
    {"dangerSurvived", "Survived Danger", "danger"}, {"campaignWon", "Campaign victory", "campaign"},
    {"externalTrade", "External Trade", "externalTrade"}, {"challengeCompleted", "Completed Challenge", "challenge"},
    {"settlementLost", "Settlement loss", "settlementLoss"}, {"crisisResolved", "Resolved Crisis", "crisis"},
}};

const EffectBinding* effectBinding(std::string_view op)
{
    const auto found = std::ranges::find(effectBindings, op, &EffectBinding::op);
    return found == effectBindings.end() ? nullptr : &*found;
}

const EventBinding* eventBinding(std::string_view kind)
{
    const auto found = std::ranges::find(eventBindings, kind, &EventBinding::kind);
    return found == eventBindings.end() ? nullptr : &*found;
}

std::string_view className(SpecialistClass value) { return value == SpecialistClass::scholar ? "Scholar" : "Warrior"; }
std::string_view classId(SpecialistClass value) { return value == SpecialistClass::scholar ? "scholar" : "warrior"; }

// mechanic-readings.js describeMechanicEffect
template<class Effect>
std::string describeEffect(const Effect& effect, double amount)
{
    const auto n = decimal(amount);
    std::string text;
    if constexpr (std::is_same_v<Effect, PracticeEffectaddMonsterPressure>) return "Gain " + n + " Creep";
    else if constexpr (std::is_same_v<Effect, PracticeEffectaddChaos>) return "Gain " + n + " Chaos";
    else if constexpr (std::is_same_v<Effect, PracticeEffecttriggerMonsterSpawn>)
        return amount == 1 ? "Trigger a Monster Spawn" : "Trigger " + n + " Monster Spawns";
    else {
        if constexpr (std::is_same_v<Effect, PracticeEffectconvertPopulation>) {
            std::vector<std::string> who;
            if (effect.filter) {
                if (effect.filter->classId && !effect.filter->classId->empty()) who.push_back(*effect.filter->classId);
                if (effect.filter->kind && !effect.filter->kind->empty()) who.push_back(*effect.filter->kind);
                if (effect.filter->specialty && !effect.filter->specialty->empty())
                    who.push_back(*effect.filter->specialty == "ordinary" ? "non-specialist" : *effect.filter->specialty);
            }
            text = collapse((effect.train ? "Train as " + std::string(className(*effect.train)) + " and convert" : std::string("Convert")) +
                " up to " + n + " eligible " + join(who, " ") + " opposing residents to this institution's allegiance" +
                (effect.reach.value_or("") == "connectedAdjacent" ? "; first eligible adjacent road-connected region" : "; local"));
        } else if constexpr (std::is_same_v<Effect, PracticeEffectpoliticalForce>)
            text = "+" + n + " supplied " + (effect.defenseOnly.value_or(false) ? "monster defence" : "occupation") +
                " Force until next " + effect.duration.value_or("moon") + " (refreshes)";
        else if constexpr (std::is_same_v<Effect, PracticeEffectgenerateStock>) text = "Produce " + n + " Stock";
        else if constexpr (std::is_same_v<Effect, PracticeEffectresearch>) text = "Gain " + n + " Research";
        else if constexpr (std::is_same_v<Effect, PracticeEffecttrain>)
            text = "Train " + n + " " + std::string(className(effect.classId)) + (amount == 1 ? "" : "s");
        else if constexpr (std::is_same_v<Effect, PracticeEffectaddHousingForPhase>) text = "Gain " + n + " Housing for this phase";
        else if constexpr (std::is_same_v<Effect, PracticeEffectreduceLocalFoodRequirement>)
            text = "Use " + n + " less Edible Stock at this settlement's next meal";
        else if constexpr (std::is_same_v<Effect, PracticeEffectaddFaithChaosResistance>)
            text = "Gain " + n + " Chaos resistance until the next Birth phase";
        else if constexpr (std::is_same_v<Effect, PracticeEffectbankCandidateDevelopment>)
            text = "Next " + std::string(className(effect.classId)) + " candidate gains " + n + " Development";
        else if constexpr (std::is_same_v<Effect, PracticeEffectbankShopQuality>)
            text = "Gain " + n + " quality bonus for the next local shop (up to 3)";
        else if constexpr (std::is_same_v<Effect, PracticeEffectbankPreview>) text = "Gain " + n + " local preview bonus (up to 3)";
        else if constexpr (std::is_same_v<Effect, PracticeEffectboostSeasonalFood>)
            text = "One local seasonal Food Practice produces " + n + " extra Stock in its next two seasons this year";
        else if constexpr (std::is_same_v<Effect, PracticeEffectbankSupport>)
            text = "Bank " + n + " " + title(effect.bank) + " Support for a future martial action (up to 10)";
        if constexpr (requires { effect.historyScale; }) {
            if (effect.historyScale && *effect.historyScale == "losses") text += "; +1 per lost settlement (up to +4)";
            else if (effect.historyScale && !effect.historyScale->empty()) {
                const auto& h = *effect.historyScale;
                text += "; increased by " + std::string(h == "deaths" ? "local deaths" : h == "deathsSinceSpring" ?
                    "local deaths since Spring" : h);
            }
        }
        if constexpr (requires { effect.populationBand; })
            if (effect.populationBand && *effect.populationBand)
                text += "; +1 per " + decimal(*effect.populationBand) + " residents (maximum +3 before Structure bonuses)";
        return text;
    }
}

// describeMechanicTrigger
std::string describeTrigger(const ChargeTrigger& trigger)
{
    if (trigger.any.empty()) return {};
    std::vector<std::string> clauses;
    for (const auto& clause : trigger.any) {
        const auto& binding = eventBindings[clause.index()];
        if (binding.kind == "monsterSpawn") {
            clauses.emplace_back("every Monster Spawn");
            continue;
        }
        std::vector<std::string> details;
        std::string scope = "local";
        std::visit([&](const auto& entry) {
            if constexpr (requires { entry.scope; }) if (entry.scope) scope = *entry.scope;
            if constexpr (requires { entry.traitsAny; })
                if (entry.traitsAny && !entry.traitsAny->empty()) details.push_back("Stock with " + join(*entry.traitsAny, " or "));
            if constexpr (requires { entry.tagsAny; })
                if (entry.tagsAny && !entry.tagsAny->empty()) details.push_back("Practices tagged " + join(*entry.tagsAny, " or "));
            if constexpr (requires { entry.scholarStaffed; })
                if (entry.scholarStaffed.value_or(false)) details.emplace_back("Scholar-staffed Practices");
            if constexpr (requires { entry.pool; })
                if (entry.pool && !entry.pool->empty()) details.push_back(title(*entry.pool) + " Practices");
            if constexpr (requires { entry.classId; })
                if (entry.classId) details.push_back(title(classId(*entry.classId)) + " class");
            if constexpr (requires { entry.premature; })
                if (entry.premature.value_or(false)) details.emplace_back("premature deaths only");
            if constexpr (requires { entry.martial; })
                if (entry.martial.value_or(false)) details.emplace_back("martial events only");
            if constexpr (requires { entry.actionKindsAny; })
                if (entry.actionKindsAny && !entry.actionKindsAny->empty())
                    details.push_back(join(*entry.actionKindsAny, " or ") + " actions");
            if constexpr (requires { entry.minimumSources; })
                if (entry.minimumSources && *entry.minimumSources)
                    details.push_back("at least " + decimal(*entry.minimumSources) + " contributing regions");
            if constexpr (requires { entry.faction; })
                if (entry.faction && !entry.faction->empty())
                    details.push_back("faction: " + (*entry.faction == "beneficiary" ? std::string("this Practice's beneficiary") : *entry.faction));
            if constexpr (requires { entry.controller; })
                if (entry.controller && !entry.controller->empty())
                    details.push_back("controller: " + (*entry.controller == "beneficiary" ? std::string("this Practice's beneficiary") : *entry.controller));
        }, clause);
        const std::string where = scope == "local" ? "in this settlement" : scope == "adjacent" ? "in this or an adjacent region" :
            scope == "connected" ? "in this or a connected region" : scope == "civilization" ? "anywhere in the civilisation" :
            "(unsupported scope)";
        clauses.push_back(std::string(binding.name) + " " + where + (details.empty() ? "" : " (" + join(details, "; ") + ")"));
    }
    return "On " + join(clauses, " or ") + (trigger.anotherPractice.value_or(false) ? "; another Practice only" : "") + ".";
}

// describePracticeMultiplier
template<class Mod>
std::string describeMultiplier(const Mod& mod, std::string_view pool)
{
    const auto biome = mod.biome.value_or("");
    std::string scope;
    if (mod.perRegion.value_or(false))
        scope = " per connected " + (biome == "mountains" ? std::string("mountain") : biome) + " region";
    else if (!biome.empty()) scope = " in " + biome;
    std::string season;
    if (mod.seasonKeys) {
        std::vector<std::string> names;
        for (const auto& key : *mod.seasonKeys) names.push_back(title(key));
        season = " during " + join(names, " or ");
    }
    const auto supply = mod.stockedTraitsAny ? " while a local Practice holds " + join(*mod.stockedTraitsAny, " or ") + " Stock" : "";
    return "+" + decimal(mod.amount) + " " + std::string(pool) + " Multiplier" + scope + season + supply + ".";
}

double seasonAmount(const std::optional<SeasonAmounts>& seasons, std::string_view timing, double fallback)
{
    if (!seasons) return fallback;
    const auto key = lower(std::string(timing));
    const auto pick = key == "spring" ? seasons->spring : key == "summer" ? seasons->summer :
        key == "autumn" ? seasons->autumn : key == "winter" ? seasons->winter : std::optional<double>{};
    return pick.value_or(fallback);
}

std::string defaultPracticeFlavour(const PracticeDefinition& def, std::string_view classLabel)
{
    if (def.id == "anatomicalStudy") return "The dead keep no secrets from a patient scholar.";
    if (def.id == "logging") return "Every winter hearth begins beneath a summer canopy.";
    if (def.id == "smelting") return "The mountain yields its blood only to fire.";
    if (def.id == "charcoalBurning") return "What the forest gives, the furnace remembers.";
    if (def.id == "scholarship") return "Ink outlives the hand that spills it.";
    const auto tagged = [&](std::string_view tag) { return std::ranges::find(def.tags, tag) != def.tags.end(); };
    if (tagged("Ancestral")) return "What we inherit, we must learn to carry.";
    if (tagged("Knowledge")) return "A candle spent in study may spare a city from the dark.";
    if (classLabel == "Warrior") return "Peace is kept by hands that remember war.";
    if (tagged("Food")) return "Even beneath a darkened sky, the table must be laid.";
    return "The realm endures through the work of ordinary hands.";
}

void addMechanic(CardRules& rules, std::string_view id)
{
    const auto& found = mechanic(id);
    if (found.id.empty() || std::ranges::any_of(rules.mechanics, [&](const auto& row) { return row.id == id; })) return;
    rules.mechanics.push_back({std::string(found.id), std::string(found.name), std::string(found.icon), std::string(found.definition)});
}

void addKeyword(CardRules& rules, const PracticeDefinition& def)
{
    const auto& scale = def.keywordOutputScale ? def.keywordOutputScale : def.keywordCapacityScale;
    if (!scale) return;
    const auto& keyword = mechanic(scale->keyword);
    if (keyword.id.empty()) return;
    const std::string pool = def.keywordCapacityScale ? "Capacity" : "Output";
    rules.keywordName = keyword.name;
    rules.effects.push_back({{}, "+" + decimal(scale->amount) + " " + pool + " Multiplier per " +
        (scale->per == 1 ? std::string{} : decimal(scale->per) + " ") + std::string(keyword.name) +
        (scale->cap ? " (maximum +" + decimal(*scale->cap * scale->amount) + ")" : std::string{}) + ".", true});
    rules.keywordDefinition = scale->keyword == "synthesis" ?
        "Count other Scholar-staffed Practices in this settlement whose Consume and Require inputs can currently be supplied. Each counts once; this Practice never counts itself. Empty Stock recipes qualify. Timing and Charge readiness are not conditions." :
        scale->keyword == "monsterTrophies" ?
        "Count monsters actually destroyed by this civilisation, by Hunt or Campaign. Neutral conquests and successful defenses do not count. Trophies survive Vassal death; they are a count, not spendable Stock." :
        "Count occupied settlements in this road-connected trade zone, including this one and neutral towns. Frontier and ruins break the zone. Each counts once; connecting two zones joins them.";
    rules.keywordDefinition += " +" + decimal(scale->amount) + " per " + decimal(scale->per) + " count" +
        (scale->per == 1 ? "" : "s") + (scale->cap ? ", capped at +" + decimal(*scale->cap * scale->amount) : std::string{}) +
        ". This contribution adds to the base 1 and other multiplier sources. Base Stock yields, recipes, Research and Charge gain are unchanged. " +
        (pool == "Capacity" ? "Output is unchanged." : "Capacity is unchanged.");
    addMechanic(rules, scale->keyword);
}

CardRules practiceRules(const PracticeDefinition& def, bool workerGates)
{
    CardRules rules;
    const bool charge = def.mode == "charge";
    const auto& activation = def.activation;
    struct Timing { std::string activation, label; };
    std::vector<Timing> times;
    if (charge) times.push_back({"charge", {}});
    else {
        std::vector<std::string> types{activation.type};
        if (activation.also) types.insert(types.end(), activation.also->begin(), activation.also->end());
        for (const auto& type : types) {
            if (type == "season") {
                if (activation.seasonKeys && !activation.seasonKeys->empty())
                    for (const auto& key : *activation.seasonKeys) times.push_back({type, title(key)});
                else for (const auto* key : {"spring", "summer", "autumn", "winter"}) times.push_back({type, title(key)});
            } else if (type == "passive") times.push_back({type, "While active"});
            else if (type == "crisis") times.push_back({type, "During a Crisis"});
            else times.push_back({type, title(type) + " phase" + (type == activation.type && activation.stage.value_or("") == "preRouting" ?
                ", before meals" : type == activation.type && activation.stage.value_or("") == "afterMeals" ? ", after meals" : "")});
        }
    }
    const bool hunt = def.externalAction.value_or("") == "hunt";
    for (const auto& timing : times)
        for (const auto& effect : def.effects)
            std::visit([&](const auto& entry) {
                using Entry = std::decay_t<decltype(entry)>;
                if constexpr (std::is_same_v<Entry, PracticeEffectaddChaos> || std::is_same_v<Entry, PracticeEffectaddMonsterPressure>) return;
                else {
                    double amount = entry.amount;
                    if constexpr (requires { entry.seasonAmounts; }) amount = seasonAmount(entry.seasonAmounts, timing.label, entry.amount);
                    auto text = describeEffect(entry, amount);
                    if constexpr (std::is_same_v<Entry, PracticeEffectgenerateStock>) {
                        const auto formula = variableStockFormula(entry, timing.activation);
                        if (!formula.empty()) text = "Produce X Stock. X is " + formula + ".";
                    }
                    if (hunt && std::is_same_v<Entry, PracticeEffectgenerateStock>)
                        text += ", plus Stock equal to the defeated Monster's Strength (added after Output Multiplier and worker bonuses)";
                    rules.effects.push_back({timing.label, std::move(text), false});
                }
            }, effect);
    if (def.stockMultipliers)
        for (const auto& mod : *def.stockMultipliers)
            std::visit([&](const auto& entry) {
                using Entry = std::decay_t<decltype(entry)>;
                rules.effects.push_back({{}, describeMultiplier(entry,
                    std::is_same_v<Entry, PracticeStockMultipliercapacity> ? "Capacity" : "Output"), true});
            }, mod);
    if (rules.effects.empty() && (def.supportMultiplier.value_or(0) || def.defenseMultiplier.value_or(0)))
        rules.effects.push_back({"While supplied", "Contribute extra " + std::string(def.defenseMultiplier.value_or(0) ? "defensive " : "") +
            "Martial Support from local Warriors" + (def.retinueForce.value_or(0) ? "; gain " + decimal(*def.retinueForce) +
            " Warrior Retinue Force" : std::string{}), false});
    if (rules.effects.empty() && def.responseAction.value_or("") == "rescue")
        rules.effects.push_back({"During a Crisis", "Rescue up to 5 people into available Housing in a connected friendly settlement", false});
    if (rules.effects.empty() && !def.consume.empty())
        for (const auto& timing : times) {
            std::vector<std::string> losses;
            for (const auto& input : def.consume) losses.push_back("Lose " + decimal(input.amount) + " " + traitsStock(input.traits));
            rules.effects.push_back({timing.label, join(losses, "; "), false});
        }
    for (const auto& input : def.consume)
        rules.requirements.push_back("Consume " + decimal(input.amount) + " " + traitsStock(input.traits) + ".");
    for (const auto& input : def.require)
        rules.requirements.push_back("Require " + decimal(input.amount) + " " + traitsStock(input.traits) + " (kept).");
    if (workerGates && def.scholarRequired.value_or(false)) rules.requirements.emplace_back("Requires a Scholar worker.");
    if (workerGates && def.specialistRequired && !def.specialistRequired->empty())
        rules.requirements.push_back("Requires " + title(*def.specialistRequired) + " population here.");
    if (def.minimumWarriors.value_or(0)) rules.requirements.push_back("Requires at least " + decimal(*def.minimumWarriors) + " Warriors here.");
    if (def.connectedSupportRequired.value_or(false)) rules.requirements.emplace_back("Requires a connected Warrior settlement.");
    if (def.minimumSupportRequired.value_or(0))
        rules.requirements.push_back("Requires at least " + decimal(*def.minimumSupportRequired) + " Martial Support.");
    if (def.positiveSupportRequired.value_or(false)) rules.requirements.emplace_back("Requires Martial Support here.");
    const auto condition = def.condition.value_or("");
    if (condition == "diverseStock") rules.requirements.emplace_back("Requires two stocked Practices with different Stock traits in the supply network.");
    else if (condition == "ruins") rules.requirements.emplace_back("Requires an adjacent ruined or Monster-occupied region.");
    else if (condition == "deaths") rules.requirements.emplace_back("Only Activates when someone dies in this settlement.");
    else if (condition == "chaos") rules.requirements.emplace_back("Requires Chaos to have increased this moon.");
    else if (condition == "externalConnection") rules.requirements.emplace_back("Requires a connection to a frontier or external settlement.");
    if (def.populationConsume)
        for (const auto& p : *def.populationConsume)
            rules.requirements.push_back("Sacrifice " + decimal(p.amount) + " local " + p.filter.kind + " " + p.filter.specialty +
                "; any allegiance. One real death, never multiplied.");
    if (def.populationRequire)
        for (const auto& p : *def.populationRequire)
            rules.requirements.push_back("Keep " + decimal(p.amount) + " " + (p.other ? "other " : "") + "local " + p.filter.kind + " " +
                p.filter.specialty + ".");
    if (def.requireBaseHeadroom.value_or(false)) rules.requirements.emplace_back("Complete base Stock output must fit before activation.");
    const auto population = def.populationCondition.value_or("");
    if (population == "housed") rules.requirements.emplace_back("Housing must cover every local resident.");
    if (population == "relief") rules.requirements.emplace_back("After local shortage: this allegiance must actually supply the civilian meal this Food phase.");
    if (hunt) {
        rules.requirements.emplace_back("Requires an adjacent Monster whose Strength does not exceed local Martial Force.");
        for (auto& effect : rules.effects) if (!effect.passive) effect.text = "On a successful Hunt: " + effect.text;
    }
    rules.type = charge ? "Charge" : "Cycle";
    rules.passive = activation.type == "passive";
    rules.classLabel = def.pool == "common" ? "Neutral" : title(def.pool);
    if (charge && def.charge) {
        rules.trigger = describeTrigger(def.charge->trigger);
        if (rules.trigger.starts_with("On ")) rules.trigger = "Charge on " + rules.trigger.substr(3);
    }
    rules.flavour = def.flavor ? *def.flavor : defaultPracticeFlavour(def, rules.classLabel);
    for (const auto& effect : def.effects) {
        std::visit([&](const auto& entry) {
            using Entry = std::decay_t<decltype(entry)>;
            if constexpr (std::is_same_v<Entry, PracticeEffectaddChaos>) rules.chaosCost += std::max(0.0, entry.amount);
            if constexpr (std::is_same_v<Entry, PracticeEffectaddMonsterPressure>) rules.monsterPressureCost += std::max(0.0, entry.amount);
        }, effect);
    }
    addKeyword(rules, def);
    return rules;
}

std::string practiceScope(const std::optional<ModifiersQuery>& maybe)
{
    if (!maybe) return "local Practices";
    const auto& q = *maybe;
    std::vector<std::string> parts;
    const auto any = [](const std::optional<StringArray>& values) { return values && !values->empty(); };
    if (any(q.traitsAny)) parts.push_back("with " + join(*q.traitsAny, " or ") + " Stock");
    if (any(q.tagsAny)) parts.push_back("tagged " + join(*q.tagsAny, " or "));
    if (any(q.consumesAny)) parts.push_back("consuming " + join(*q.consumesAny, " or ") + " Stock");
    if (any(q.requiresAny)) parts.push_back("requiring " + join(*q.requiresAny, " or ") + " Stock");
    if (any(q.requiresOrConsumesAny)) parts.push_back("requiring or consuming " + join(*q.requiresOrConsumesAny, " or ") + " Stock");
    if (q.scholarStaffed.value_or(false)) parts.emplace_back("staffed by Scholars");
    if (q.minimumRequirements.value_or(0)) parts.push_back("with at least " + decimal(*q.minimumRequirements) + " Stock inputs");
    if (any(q.effectOpsAny)) {
        std::vector<std::string> labels;
        for (const auto& op : *q.effectOpsAny) {
            const auto* binding = effectBinding(op);
            labels.push_back(binding ? std::string(binding->label) : op);
        }
        parts.push_back("with " + join(labels, " or ") + " effects" + (q.classId && !q.classId->empty() ? " for " + title(*q.classId) + "s" : ""));
    }
    if (any(q.triggerKindsAny)) {
        std::vector<std::string> names;
        for (const auto& kind : *q.triggerKindsAny) {
            const auto* binding = eventBinding(kind);
            names.push_back(binding ? std::string(binding->name) : kind);
        }
        parts.push_back("triggered by " + join(names, " or ") + (any(q.triggerTraitsAny) ? " (" + join(*q.triggerTraitsAny, " or ") + " Stock)" : ""));
    }
    return "local Practices" + (parts.empty() ? std::string{} : " " + join(parts, ", "));
}

std::string conditions(const std::optional<ModifiersQuery>& maybe)
{
    if (!maybe) return {};
    const auto& q = *maybe;
    std::vector<std::string> lines;
    if (q.minimumSpecialists.value_or(0))
        lines.push_back("with at least " + decimal(*q.minimumSpecialists) + " local " + title(q.specialistClass.value_or("")) + "s");
    if (q.stockedTraitsAny && !q.stockedTraitsAny->empty())
        lines.push_back("while a local Practice holds " + join(*q.stockedTraitsAny, " or ") + " Stock");
    if (q.threatened.value_or(false)) lines.emplace_back("while Chaos is increasing or an adjacent region has a Monster");
    if (q.historicalBurdens.value_or(0)) lines.push_back("with at least " + decimal(*q.historicalBurdens) + " historical burdens");
    if (q.unique.value_or(false)) lines.emplace_back("does not stack with the same modifier and scope");
    return join(lines, "; ");
}

std::string modifierText(const StructureDefinitionModifiersEntry& mod, double amount, std::string_view candidateStat)
{
    const auto n = fmt(amount), percent = fmt(amount * 100), scope = practiceScope(mod.query);
    const auto traitsOnly = [&] {
        if (!mod.query || !mod.query->traitsAny || mod.query->traitsAny->empty()) return false;
        const auto& q = *mod.query;
        return !q.tagsAny && !q.consumesAny && !q.triggerKindsAny && !q.triggerTraitsAny && !q.minimumSpecialists &&
            !q.specialistClass && !q.requiresOrConsumesAny && !q.minimumRequirements && !q.requiresAny && !q.threatened &&
            !q.scholarStaffed && !q.historicalBurdens && !q.effectOpsAny && !q.classId;
    };
    const auto stocked = [&](std::string_view suffix) {
        return mod.query && mod.query->traitsAny && !mod.query->traitsAny->empty() ?
            " with " + join(*mod.query->traitsAny, " or ") + " Stock" : std::string(suffix);
    };
    const auto& k = mod.kind;
    std::string line;
    if (k == "capacity") line = traitsOnly() ? "+" + n + " Capacity Multiplier for " + join(*mod.query->traitsAny, " / ")
                                            : "+" + n + " Capacity Multiplier for " + scope;
    else if (k == "output") line = "+" + n + " Stock output from " + scope;
    else if (k == "outputMultiplier") line = "+" + n + " Output Multiplier for " + scope;
    else if (k == "chargeGain") line = "+" + n + " incoming Charge for " + scope;
    else if (k == "effectBonus") line = "+" + n + " to numeric effects of " + scope;
    else if (k == "requireSubstitution") line = mod.from.value_or("") + " Stock can satisfy " + mod.to.value_or("") + " requirements" +
        (mod.providerTagsAny && !mod.providerTagsAny->empty() ? " from Practices tagged " + join(*mod.providerTagsAny, " or ") : "");
    else if (k == "occupation") line = "+" + n + " supplied occupation Force with " + decimal(mod.warriors.value_or(1)) +
        " loyal adult Warriors and " + decimal(mod.arms.value_or(1)) + " local Arms" +
        (mod.adjacent.value_or(false) ? "; may be assigned to one adjacent road-connected allied holding" : "");
    else if (k == "localDefense") line = "+" + n + " supplied local monster defence with an armed loyal Warrior";
    else if (k == "networkGarrison") line = "This supplied garrison may serve one adjacent road-connected allied holding instead of its source; no duplicated Warriors, Arms or Force";
    else if (k == "garrisonUpkeep") line = "Pay " + n + " additional Edible after civilian meals; missed payment disables supplied Force";
    else if (k == "support") line = "+" + percent + "% to local Martial Support";
    else if (k == "defense") line = "+" + n + " local Defense";
    else if (k == "defenseMultiplier") line = "+" + percent + "% to local defensive Martial Support";
    else if (k == "retinueForce") line = "+" + n + " Warrior Retinue Force";
    else if (k == "lossDefense") line = "+" + n + " Defense per lost settlement, up to 3 losses";
    else if (k == "currencyWildcard") line = "Consume one hosted Currency Stock to replace one missing required or consumed Stock in a recipe";
    else if (k == "consumeReduction") line = scope + " consume " + n + " less Record Stock (at least 1 remains required)";
    else if (k == "flexibleProvider") line = "One missing required or consumed Stock for " + scope +
        " can use any stocked provider, including Currency (required Stock is kept; consumed Stock is spent)";
    else if (k == "scalingCap") line = "+" + n + " to the population-scaling cap of " + scope;
    else if (k == "preview") line = "+" + n + " local preview bonus";
    else if (k == "lossResistance") line = "Reduce population losses by " + percent + "% (combined mitigation capped at 75%)";
    else if (k == "stockDefense") line = "+" + n + " Defense per stocked local Practice" + stocked("") + ", up to 3 Practices";
    else if (k == "networkSupport") line = "Add " + percent + "% of connected player settlements' Martial Support (combined share capped at 50%)";
    else if (k == "stockSupport") line = "+" + percent + "% Martial Support per stocked local Practice" + stocked("") + ", up to 3 Practices";
    else if (k == "evacuationShare") line = "Evacuate " + percent + "% of population when this settlement is lost (combined share capped at 75%)";
    else if (k == "historyCandidate") {
        std::vector<std::string> sources;
        const std::vector<std::string> fallback{"retired", "conquests", "losses"};
        for (const auto& source : mod.sources ? *mod.sources : fallback) {
            sources.push_back(source == "age" ? "civilization age" : source == "records" ? "stocked Record Practices" :
                source == "losses" ? "lost settlements" : source == "retired" ? "retired Vassals of the candidate class" :
                source == "commissions" ? "completed Commissions by retired Vassals of the candidate class" :
                source == "chaos" ? "Chaos Power" : source == "conquests" ? "completed conquests" :
                source == "victories" ? "martial victories" : source == "knowledgeStructures" ? "distinct local Knowledge Structures" : source);
        }
        line = "Extra " + std::string(candidateStat) + " for local candidates from " + join(sources, " and ") +
            " (max +" + decimal(mod.cap.value_or(3)) + ")";
    } else line = "+" + n + " " + k + " for " + scope;
    return line;
}

CardRules structureRules(const StructureDefinition& def, double qualityBonus)
{
    CardRules rules;
    rules.constructionPhase = def.construction.activation.type;
    const double factor = 1 + .25 * std::max(0.0, qualityBonus);
    const std::string candidateStat = def.pool == "scholar" ? "Ingenuity" : "Prowess";
    constexpr std::array<std::string_view, 4> tiers{"bronze", "silver", "gold", "diamond"};
    const auto tier = std::ranges::find(tiers, def.minimumQuality);
    const double baseTier = tier == tiers.end() ? 0 : static_cast<double>(tier - tiers.begin());
    if (def.housing && *def.housing)
        rules.effects.push_back({{}, "+" + decimal(std::floor(*def.housing * factor)) + " Housing Capacity", true});
    if (def.modifiers)
        for (const auto& mod : *def.modifiers) {
            double amount = 0;
            if (mod.amount) amount = mod.kind == "capacity" || mod.kind == "outputMultiplier" ?
                *mod.amount + std::min(3 - baseTier, std::max(0.0, qualityBonus)) : *mod.amount * factor;
            rules.effects.push_back({{}, modifierText(mod, amount, candidateStat), true, conditions(mod.query)});
        }
    if (def.pool != "common" && def.candidateBonus.value_or(0))
        rules.effects.push_back({{}, "+" + decimal(*def.candidateBonus) + " " + candidateStat + " for future local " +
            title(def.pool) + " candidates (institutions: max +5)", true});
    if (def.conversionSupport) {
        const auto& support = *def.conversionSupport;
        if (support.reach && !support.reach->empty())
            rules.effects.push_back({{}, "Local Influence Practices may convert in the first eligible adjacent road-connected region after local targets are exhausted. Copies do not stack.", true});
        else {
            std::vector<std::string> target, qualifications, payments;
            if (support.filter) {
                if (support.filter->kind && !support.filter->kind->empty()) target.push_back(*support.filter->kind);
                if (support.filter->specialty && !support.filter->specialty->empty()) target.push_back(*support.filter->specialty);
            }
            qualifications.push_back(support.query && !support.query->pool.empty() ? title(support.query->pool) + " Influence" : "Influence");
            if (support.activation && !support.activation->empty()) qualifications.push_back("activating at " + title(*support.activation));
            if (support.train && !support.train->empty()) qualifications.push_back("training " + title(*support.train) + "s");
            if (support.consumeTrait && !support.consumeTrait->empty()) qualifications.push_back("consuming " + *support.consumeTrait);
            if (support.consume) for (const auto& c : *support.consume)
                payments.push_back("Consume " + decimal(c.amount) + " " + join(c.traits, " or ") + " Stock");
            if (support.require) for (const auto& c : *support.require)
                payments.push_back("Require " + decimal(c.amount) + " " + join(c.traits, " or ") + " Stock (kept)");
            if (support.minimumPopulation.value_or(0)) payments.push_back("Requires " + decimal(*support.minimumPopulation) + " local residents");
            if (support.populationRequire)
                payments.push_back("Requires " + decimal(support.populationRequire->amount) + " local " + support.populationRequire->filter.kind +
                    " " + support.populationRequire->filter.specialty + " loyal to that Practice");
            const auto who = join(target, " ");
            rules.effects.push_back({{}, "Successful local " + join(qualifications, " ") + " Practices convert " +
                decimal(support.amount.value_or(0)) + " additional eligible " + (who.empty() ? "" : who + " ") +
                "opposing residents to that Practice's allegiance" + (payments.empty() ? "" : "; " + join(payments, "; ")) +
                ". Copies do not stack.", true});
        }
    }
    if (def.mealExtra.value_or(0))
        rules.effects.push_back({{}, "Civilian meals consume " + decimal(*def.mealExtra) + " additional Edible Stock.", true});
    if (def.upkeep) {
        std::vector<std::string> costs;
        for (const auto& c : def.upkeep->consume) costs.push_back(decimal(c.amount) + " " + join(c.traits, " or ") + " Stock");
        rules.effects.push_back({title(def.upkeep->activation), "Consume " + join(costs, " and ") + "; " +
            (def.upkeep->disables ? "missed payment disables this Structure until its next upkeep payment" :
                                    "bonuses remain active after missed payment") + ".", true});
    }
    if (rules.effects.empty() && !def.ui.rule.empty()) rules.effects.push_back({{}, def.ui.rule, true});
    const double gate = def.specialistGate.value_or(0);
    if (gate) rules.requirements.push_back("Requires " + decimal(gate) + " local " + title(def.pool) + (gate == 1 ? "" : "s") + ".");
    rules.type = "Structure";
    rules.classLabel = def.pool == "common" ? "Neutral" : title(def.pool);
    rules.passive = true;
    if (!gate) rules.active = true;
    static const std::array<std::pair<std::string_view, std::string_view>, 7> flavours{{
        {"mudHouses", "A little earth between the hearth and the storm."},
        {"timberHouse", "The forest becomes a roof; the roof becomes a home."},
        {"longhouse", "Many fires, one roof. No neighbour winters alone."},
        {"granary", "What summer leaves behind, winter will ask for."},
        {"storehouse", "Every beam kept dry is a promise of tomorrow."},
        {"archive", "A realm remembers only what someone chooses to keep."},
        {"barracks", "Even in peace, the watch keeps its place."},
    }};
    const auto flavour = std::ranges::find(flavours, def.id, &std::pair<std::string_view, std::string_view>::first);
    rules.flavour = def.flavor ? *def.flavor : flavour != flavours.end() ? std::string(flavour->second) :
        "Stone and timber hold what a settlement hopes to keep.";
    return rules;
}

// gamepieceMechanics: references derived from executable DSL data.
template<class Def>
void addMechanics(CardRules& rules, const Def& def)
{
    for (const auto& effect : def.effects) addMechanic(rules, effectBindings[effect.index()].mechanic);
    if constexpr (requires { def.charge; })
        if (def.charge) for (const auto& clause : def.charge->trigger.any) addMechanic(rules, eventBindings[clause.index()].mechanic);
    if constexpr (requires { def.modifiers; }) {
        if (def.modifiers) {
            for (const auto& mod : *def.modifiers) {
                if (mod.query && mod.query->effectOpsAny)
                    for (const auto& op : *mod.query->effectOpsAny) if (const auto* b = effectBinding(op)) addMechanic(rules, b->mechanic);
                if (mod.query && mod.query->triggerKindsAny)
                    for (const auto& kind : *mod.query->triggerKindsAny) if (const auto* b = eventBinding(kind)) addMechanic(rules, b->mechanic);
            }
            for (const auto& mod : *def.modifiers) {
                if (mod.kind == "capacity") addMechanic(rules, "capacityMultiplier");
                if (mod.kind == "outputMultiplier") addMechanic(rules, "outputMultiplier");
            }
        }
    }
    if constexpr (requires { def.stockMultipliers; })
        if (def.stockMultipliers)
            for (const auto& mod : *def.stockMultipliers)
                addMechanic(rules, std::holds_alternative<PracticeStockMultipliercapacity>(mod) ? "capacityMultiplier" : "outputMultiplier");
}

}

std::optional<CardRules> readCardRules(const sim::RuntimeState& state, std::string_view id, double qualityBonus, bool workerGates)
{
    const auto& defs = state.content->config.gamepieces;
    const auto find = [id](const auto& pool) { return std::ranges::find(pool, id, [](const auto& entry) -> const auto& {
        return entry.first;
    }); };
    if (const auto it = find(defs.practices); it != defs.practices.end()) {
        auto rules = practiceRules(it->second, workerGates && !state.hot.rulesetId);
        // Keyword mechanics come last in the browser's list.
        auto keyword = std::move(rules.mechanics);
        rules.mechanics.clear();
        addMechanics(rules, it->second);
        for (auto& entry : keyword) if (std::ranges::none_of(rules.mechanics, [&](const auto& row) { return row.id == entry.id; }))
            rules.mechanics.push_back(std::move(entry));
        return rules;
    }
    if (const auto it = find(defs.structures); it != defs.structures.end()) {
        auto rules = structureRules(it->second, qualityBonus);
        addMechanics(rules, it->second);
        return rules;
    }
    return {};
}

std::vector<CardSymbol> cardSymbols(const sim::RuntimeState& state, const PieceFace& face, const CardRules& rules,
    double outputMultiplier, double capacityMultiplier)
{
    std::vector<CardSymbol> rows;
    const auto add = [&](std::string name, std::string kind, std::string value, std::string icon = {}) {
        if (name.empty() || std::ranges::any_of(rows, [&](const auto& row) { return row.name == name; })) return;
        rows.push_back({std::move(name), std::move(kind), std::move(value), std::move(icon)});
    };
    const auto times = [](double value) { return "×" + fmt(value); };
    const auto& defs = state.content->config.gamepieces;
    const auto find = [&](const auto& pool) { return std::ranges::find(pool, face.id, [](const auto& entry) -> const auto& {
        return entry.first;
    }); };
    if (face.kind == "structure") {
        if (!face.completedCycles)
            for (const auto& bonus : face.bonuses) {
                for (const auto& trait : bonus.traits) add(trait, "trait", trait);
                if (bonus.kind == "stock") add("Capacity Multiplier", "drawing", "capacity");
                else if (bonus.kind == "outputMultiplier") add("Output Multiplier", "glyph", "↑");
                else add(bonus.kind == "housingCapacity" ? "Housing capacity" : bonus.kind == "population" ? "Martial Support" : bonus.kind,
                    "icon", bonus.kind);
            }
        add("Construction footprint", "glyph", fmt(face.footprint));
        if (face.completedCycles) {
            const auto def = find(defs.structures);
            add("Cycle", "wheel", "moon-wheel", def != defs.structures.end() ? def->second.construction.activation.type : "");
            for (const auto& input : face.inputs) {
                for (const auto& trait : input.traits) add(trait, "trait", trait);
                add("Consume", "glyph", "−");
            }
        }
    } else {
        if (face.stockCapacity > 0) {
            add("Stock", "icon", "stock");
            add("Stock capacity", "glyph", (face.installed ? fmt(face.stock) + "/" : "") + fmt(face.stockCapacity));
            for (const auto& trait : face.stockTraits) add(trait, "trait", trait);
        }
        if (std::ranges::any_of(face.production, &FaceYield::variable)) add("Variable Stock output", "glyph", "X");
        if (face.workerCapacity > 0) {
            add("Worker", "drawing", "worker");
            add("Worker multiplier", "glyph", times(face.workerMultiplier));
        }
        if (rules.type == "Charge") {
            add("Charge", "drawing", "meter");
            for (const auto& trigger : face.triggers) {
                if (!trigger.trait.empty()) add(trigger.trait, "trait", trigger.trait);
                else if (const auto* binding = eventBinding(trigger.event)) add(std::string(binding->name), "icon", trigger.icon);
                else add(trigger.icon, "icon", trigger.icon);
                if (trigger.event == "stockGenerated") add("Produce", "glyph", "↑");
                if (trigger.event == "stockConsumed") add("Consume", "glyph", "↓");
            }
        } else if (face.source == "passive") add("Activation", "icon", "activation");
        else if (face.source == "season") add("Cycle", "wheel", "solar-wheel", "year");
        else add("Cycle", "wheel", "moon-wheel", face.source);
        for (const auto& input : face.inputs) {
            if (input.kind == "monsterPressure") { add(std::string(mechanic("creep").name), "icon", "monster"); continue; }
            if (input.kind == "chaos") { add("Chaos", "icon", "chaos"); continue; }
            if (!input.icon.empty()) add(input.icon, "icon", input.icon);
            for (const auto& trait : input.traits) add(trait, "trait", trait);
            add(input.kind == "consume" ? "Consume" : "Require", "glyph", input.kind == "consume" ? "−" : "◇");
        }
        // Production rows name their effect binding; seasonal rows name the season.
        if (const auto def = find(defs.practices); def != defs.practices.end())
            for (const auto& effect : def->second.effects) {
                const auto& binding = effectBindings[effect.index()];
                if (binding.op == "addChaos" || binding.op == "addMonsterPressure") continue;
                const auto icon = std::string(mechanic(binding.mechanic).icon);
                bool seasonal = false;
                std::visit([&](const auto& entry) {
                    if constexpr (requires { entry.seasonAmounts; })
                        if (entry.seasonAmounts) {
                            const auto& s = *entry.seasonAmounts;
                            const std::array values{s.spring, s.summer, s.autumn, s.winter};
                            constexpr std::array names{"spring", "summer", "autumn", "winter"};
                            for (std::size_t i = 0; i < values.size(); ++i)
                                if (values[i]) add(title(names[i]), "season", names[i]);
                            seasonal = true;
                        }
                }, effect);
                const auto& activation = def->second.activation;
                if (!seasonal && activation.type == "season" && activation.seasonKeys && !activation.seasonKeys->empty()) {
                    for (const auto& season : *activation.seasonKeys) add(title(season), "season", season);
                    seasonal = true;
                }
                if (!seasonal) add(std::string(binding.label), "icon", icon);
            }
    }
    for (const auto& entry : rules.mechanics) add(entry.name, "icon", entry.icon);
    add("Quality", "drawing", "jewel");
    // These fittings live below the installed card. The multiplier beside
    // the pawn sockets on its face always refers to staffing.
    if (face.producesStock) add("Output Multiplier", "fitting", times(outputMultiplier));
    if (face.stockCapacity > 0) add("Capacity Multiplier", "fitting", times(capacityMultiplier));
    std::ranges::stable_sort(rows, [](const auto& a, const auto& b) { return (a.kind == "trait") > (b.kind == "trait"); });
    return rows;
}

std::string_view termAlias(std::string_view word)
{
    if (word == "Activate" || word == "Activates") return "Activation";
    if (word == "Workers") return "Worker";
    if (word == "Scholars") return "Scholar";
    if (word == "Warriors") return "Warrior";
    if (word == "Requires") return "Require";
    return {};
}

CardTerms inspectionTerms(const CardRules& rules, const std::vector<std::string>& tags,
    const std::vector<std::string>& faceTraits, const std::vector<std::string>& symbols)
{
    CardTerms terms{
        {"Stock traits", "Traits describe what Stock can satisfy. A unit can carry several traits at once. Bone, Timber, Fuel and Edible are examples. Inputs and Charge triggers look for matching traits."},
        {"Stock capacity", "The maximum Stock a Practice can hold. Production stops at capacity. Consume can free space for future Activation effects. Structures can increase capacity on the Practices described in their rules."},
        {"Activation", "A Practice’s rules event: its grouped effects resolve when their requirements are met. Cycle provides a timing; Charge provides an event meter. An Activation can Produce Stock, Gain Research, or have other effects."},
        {"Cycle", "A Practice that Activates at its indicated timing, such as a season or Food phase. Its requirements must be met each time. The worker multiplier increases Stock production when the Practice produces Stock."},
        {"Charge", "Qualifying events advance a Practice’s private meter. When filled and legal, it Activates automatically. Charge is not Stock. Workers multiply incoming Charge rather than Activation output. Read the selected Practice’s trigger for its qualifying events."},
        {"Worker", "An occupied socket shows staffing. The worker multiplier affects Stock production on Cycle Practices and incoming Charge on Charge Practices. Specialist staffing can also satisfy requirements."},
        {"Worker multiplier", "The plate shows effective staffing, including worker effectiveness. It increases Stock production on Cycle Practices that produce Stock, or incoming Charge on Charge Practices. It does not multiply every Activation effect."},
        {"Scholar", "A specialist. Scholar workers can meet Practice staffing requirements and add the Knowledge classification. Structure requirements count local Scholars; read the card for the required number."},
        {"Warrior", "A specialist associated with Martial Support and Defense. Read the selected card for its staffing, population, or Support requirement."},
        {"Neutral", "A class-neutral gamepiece. Its rules and requirements describe who can use it."},
        {"Practice", "A settlement gamepiece with a Cycle or Charge mechanic and an Activation outcome. Stock, workers and requirements belong to the individual Practice."},
        {"Structure", "A gamepiece occupying the settlement’s construction strip. Its ongoing bonuses apply while its stated requirements are met. It has no Cycle or Charge meter."},
        {"Knowledge", "A Practice classification used by other rules. A tagged Practice or one staffed by a Scholar can count as Knowledge. Read the referring card’s trigger for the event it watches."},
        {"Ancestral", "A card classification associated with inherited traditions. It is separate from Stock traits. The selected card’s rules explain its effects."},
        {"Produce", "Add Stock to a Practice, up to Stock capacity. Each unit carries its host’s Stock traits. Production can cause another Practice to Charge when its trigger matches."},
        {"Consume", "Spend matching Stock for a recipe. Supply comes from local hosts first, then adjacent connected player settlements. Require checks Stock without spending it."},
        {"Require", "A condition that must be met for Activation. Required Stock is checked and kept; Consume spends it instead. A full Charge meter can wait until requirements are legal."},
        {"Quality", "The jewel and frame identify quality. Quality can improve Practice Stock capacity and worker sockets, or scale numeric Structure bonuses. The enlarged card shows its current values."},
        {"Housing capacity", "Room for population. Structures add ongoing Housing capacity; Practice effects may provide Housing for a stated phase."},
        {"Martial Support", "Strength contributed by Warriors and supplied Practices. Structures may add bonuses. Its use and scope depend on the stated martial action."},
        {"Prestige", "The candidate-development symbol. On these Practice faces it identifies a bonus to a future candidate; the rules name the affected class and amount."},
        {"Construction footprint", "The horizontal cells occupied in the construction strip. This capacity is separate from the settlement’s five Practice slots."},
        {"Capacity Multiplier", "Capacity Multiplier starts at 1. Bronze adds 1, Silver 2, Gold 3, Diamond 4. Contributions add, then multiply capacity once: 1 + 1 + 1 = ×3."},
        {"Output Multiplier", "Starts at ×1; matching contributions add. Multiplies Stock produced, not capacity, recipes, cadence or incoming Charge. Plains increase Grain, mountains Stone and forest Construction, by +1 per contiguous region."},
        {"Monster", "A threat in a region. Practice triggers distinguish Monster activity from destruction; the selected rules give the qualifying event."},
        {"Trade", "A card classification or external Trade event. Read the selected rules for its use; a Trade Stock trait is a separate property of Stock."},
    };
    const auto has = [&](std::string_view term) { return std::ranges::any_of(terms, [&](const auto& row) { return row.first == term; }); };
    const auto add = [&](std::string term, std::string definition) {
        if (!term.empty() && !has(term)) terms.emplace_back(std::move(term), std::move(definition));
    };
    const auto set = [&](std::string term, std::string definition) {
        const auto found = std::ranges::find_if(terms, [&](const auto& row) { return row.first == term; });
        if (found != terms.end()) found->second = std::move(definition);
        else terms.emplace_back(std::move(term), std::move(definition));
    };
    for (const auto& m : mechanics) if (!m.id.empty()) set(std::string(m.name), std::string(m.definition));
    for (const auto& b : effectBindings) add(std::string(b.label), std::string(mechanic(b.mechanic).definition));
    for (const auto& b : eventBindings) add(std::string(b.name), std::string(mechanic(b.mechanic).definition));
    std::vector<std::string> traits;
    for (const auto* id : {"animal", "arms", "bone", "civic", "cloth", "construction", "currency", "edible", "fuel", "glass", "grain",
             "instrument", "knowledge", "loot", "medicine", "metal", "mineral", "mobility", "ore", "paper", "plant", "power",
             "preserved", "protection", "record", "roadwork", "salt", "stone", "storage", "timber", "tool", "trade", "vessel",
             "water", "wild", "work"}) traits.push_back(title(id));
    traits.insert(traits.end(), faceTraits.begin(), faceTraits.end());
    for (const auto& trait : traits)
        add(trait, "A Stock trait. Stock with " + trait + " can satisfy matching inputs or Charge triggers. One unit can carry several Stock traits.");
    if (std::ranges::find(traits, "Knowledge") != traits.end())
        for (auto& [term, definition] : terms)
            if (term == "Knowledge") definition += " Knowledge can also be a Stock trait; Stock carrying it satisfies matching Stock inputs or triggers.";
    for (const auto& tag : tags)
        add(tag, "A card classification. It is separate from Stock traits; the selected card’s rules describe its effects.");
    for (const auto* season : {"Spring", "Summer", "Autumn", "Winter"})
        set(season, std::string("One of the four seasons. A Cycle Practice may Activate in ") + season +
            "; its Activation line gives the outcome at that timing.");
    for (const auto* phase : {"Birth", "Food", "Housing", "Faith", "Migration", "Death"})
        set(std::string(phase) + " phase", std::string("A named moon phase. A Cycle Practice with this timing checks its requirements and Activates here.") +
            (std::string_view(phase) == "Food" ? " The settlement also uses Edible Stock for its meal." : ""));
    for (const auto& symbol : symbols)
        add(symbol, "A symbol on this gamepiece. Read the selected card’s rules for its effect, scope and requirements.");
    if (!rules.keywordName.empty()) set(rules.keywordName, rules.keywordDefinition);
    std::ranges::stable_sort(terms, [](const auto& a, const auto& b) { return a.first.size() > b.first.size(); });
    return terms;
}

}
