#pragma once

#include "sim/settlement/regional_stages.hpp"

namespace waffle::sim::regional {

enum class Measure : std::uint8_t {
    loyalResidents, heldRegions, suppliedRegions, faithfulResidents, containment, research, repelledAttacks
};
enum class Pool : std::uint8_t { common, scholar, warrior };

struct Consume {
    std::string_view trait;
    unsigned amount;
};

struct PrestigeIncome {
    Measure measure;
    std::array<unsigned, 4> weights;
    unsigned divisor;
    std::optional<Consume> consume;
};

struct Mandate {
    MandateId key;
    std::string_view id, label;
    Pool pool;
    PrestigeIncome prestigeIncome;
};

inline constexpr std::string_view court_family = "court";
inline constexpr double mandate_price = 30;
inline constexpr double replacement_price = 10;

std::span<const Mandate> mandate_content();
const Mandate& mandate_definition(const RuntimeState& state, MandateId id);
const Mandate* find_mandate(const RuntimeState& state, std::string_view id);
std::size_t mandate_slots(const RuntimeState& state);
unsigned mandate_divisor(const RuntimeState& state, const PrestigeIncome& op);
double measure_income(RuntimeState& state, const PrestigeIncome& op);

} // namespace waffle::sim::regional
