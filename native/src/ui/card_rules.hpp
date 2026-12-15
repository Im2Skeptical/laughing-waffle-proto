#pragma once

#include "card_model.hpp"
#include "sim/state/runtime_state.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace waffle::connected {

// The browser's shared rules surface for a gamepiece (getPracticeReading,
// getStructureReading and mechanic-readings.js). Read-only presentation text:
// the simulation's evaluators remain authoritative.
struct RuleLine {
    std::string timing, text;
    bool passive{};
    // Keep a shared condition distinct for grouped reading. A line exported
    // on its own must still state when its modifier applies.
    std::string condition{};
    std::string fullText() const { return condition.empty() ? text : text + "; " + condition; }
};

struct CardMechanic {
    std::string id, name, icon, definition;
};

struct CardRules {
    std::string type, classLabel, trigger, flavour, keywordName, keywordDefinition, constructionPhase;
    bool passive{};
    std::optional<bool> active;
    std::vector<RuleLine> effects;
    std::vector<std::string> requirements;
    std::vector<CardMechanic> mechanics;
    double chaosCost{}, monsterPressureCost{};
};

// qualityBonus scales Structure modifiers as on a placed slot. workerGates
// matches the browser's ordinary ruleset, which states worker requirements.
std::optional<CardRules> readCardRules(const sim::RuntimeState&, std::string_view id, double qualityBonus = 0,
    bool workerGates = true);

// inspection-symbols-pixi.js getPracticeSymbols: the symbols on this face,
// Stock traits first. kind is trait, icon, glyph, drawing, season or wheel;
// value holds the trait, icon, glyph text, drawing or wheel image.
struct CardSymbol {
    std::string name, kind, value, icon;
};
std::vector<CardSymbol> cardSymbols(const sim::RuntimeState&, const PieceFace&, const CardRules&,
    double outputMultiplier = 1, double capacityMultiplier = 1);

// inspection-terms.js: definitions for the vocabulary a reading uses, in the
// order they should be matched (longest names first).
using CardTerms = std::vector<std::pair<std::string, std::string>>;
CardTerms inspectionTerms(const CardRules&, const std::vector<std::string>& tags,
    const std::vector<std::string>& traits, const std::vector<std::string>& symbols);
// Activate -> Activation and the browser's other aliases.
std::string_view termAlias(std::string_view word);

}
