#pragma once

#include "core/json.hpp"

#include <array>
#include <filesystem>

namespace waffle::connected {

class Session;
class View;

enum class CasePanel { atlas, settlement, lifeMap, lifeDecision, regionalAdvance, settlementAdvance, realm, moon };

struct CaseIntent {
    CasePanel panel{CasePanel::atlas};
    std::string region, site, node, tab;
    friend bool operator==(const CaseIntent&, const CaseIntent&) = default;
};

struct CaseFile {
    std::string label, note;
    CaseIntent intent;
    core::json::Value snapshot;
};

inline constexpr std::size_t maxCaseBytes = 8 * 1024 * 1024;
inline constexpr double caseStateSchema = 53;
struct StarterCase {
    std::string_view id, label, note;
};
inline constexpr std::array starterCases{
    StarterCase{"seeded-opening", "Seeded opening", "Seed 42 at the opening atlas."},
    StarterCase{"settlement", "Capital Census", "Inspect the opening capital's Demographics."},
    StarterCase{"life-decision", "Practice Reform decision",
        "A founder has staged their first Practice reorder. The decision is ready to confirm."},
};
struct Snapshot;
struct LifeReading;
enum class SettlementTab;

CasePanel parseCasePanel(std::string_view name);
std::string_view casePanelName(CasePanel panel);
std::string_view caseTabName(SettlementTab tab);
SettlementTab parseCaseTab(std::string_view name);
CaseFile readCase(std::string_view path);
CaseFile parseCase(std::string_view bytes);
void writeCase(const std::filesystem::path& path, const CaseFile& file);
void validateCaseIntent(const CaseIntent& intent, const Snapshot& view, const LifeReading& life);
CaseFile loadStarterCase(std::string_view id);
void makeStarterCases(const std::filesystem::path& directory);
void checkCaseOrigin(const Session& session, const View& view, const CaseFile& file);
void checkCaseReplay(Session& session, View& view, const CaseFile& file);

}
