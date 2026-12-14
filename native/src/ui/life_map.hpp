#pragma once

#include "connected_model.hpp"
#include "core/json.hpp"
#include "settlement_model.hpp"

#include <array>
#include <memory>

namespace waffle::sim { struct RuntimeState; }

namespace waffle::connected {

struct LifeCommand {
    std::string kind;
    core::json::Value::Object payload;
    std::string feedback;
    bool advance{};
};

struct LifeMoment {
    Second second{};
    double age{}, prestige{}, exp{};
    std::string calendar;
};

struct LifeEffect {
    std::string label, before, after;
};

struct HeirloomReading {
    std::string id, label, rarity, effect, inheritance, condition;
};

struct LifeCost {
    std::string icon, text;
};

struct LifePreview {
    std::string settlement, duration, note;
    // Years, moons and phases, as the browser's time coins count them.
    std::array<double, 3> time{};
    double prestigeCost{}, prestigeGain{};
    // The browser's card copy: a short reward line, or a stat's effect after the choice.
    std::string summary, power, monsterPressure, levelUpReward;
    // optionEffect's parts: the outcome lines of a simple personal choice.
    std::vector<std::string> outcomes;
    std::vector<LifeEffect> effects;
    std::vector<LifeCost> costs;
    struct Risk { std::string label; bool danger; };
    std::vector<Risk> risks;
    std::vector<std::string> consequences;
    std::optional<HeirloomReading> incoming, displaced;
};

struct LifeChoice {
    std::string label, detail, reason, art;
    LifeCommand command;
    bool selected{};
    std::string target, routeOrigin;
    std::optional<LifePreview> preview;
    struct RelicBagSwap {
        std::size_t equippedSlot;
        HeirloomReading equipped;
        bool discardEquipped{};
    };
    std::optional<RelicBagSwap> relicBagSwap;
    enum class Destination { none, equip, carry, decline };
    Destination destination{Destination::none};
};

struct VassalStatus {
    std::string portrait, identity, commission, commissionDetail, commissionHelp, retinue;
    double age{}, level{}, exp{}, prestige{}, prestigeIncome{}, pendingLevels{};
    std::vector<std::pair<std::string, double>> stats;
    std::vector<std::pair<std::string, double>> prestigeSources;
    std::array<HeirloomReading, 3> equipped, carry;
    std::array<HeirloomReading, 6> vault;
};

struct LifeResolution {
    std::string actor, title, result, region;
    LifeMoment before, after;
    bool delve{}, ended{}, resumed{}, atlas{}, ready{};
    Second start{};
    std::string node;
    std::vector<std::string> events;
    std::optional<HeirloomReading> acquired;
};

enum class NodeStatus { locked, available, current, completed };

struct LifeNode {
    std::string id, label, icon, detail, description;
    double x{}, y{};
    NodeStatus status{};
    bool reachable{}, signature{}, risky{};
};

struct LifeCandidate {
    std::string id, name, art, location, region, identity, signature, signatureDetail;
    double age{}, prestige{};
    std::vector<std::pair<std::string, double>> stats;
    LifeCommand command;
};

struct ShopSpan {
    std::size_t origin{}, width{};
    std::string replacement;
};

struct ShopCost {
    double prestige{}, currency{}, pressure{};
    std::string time;
    // Years, moons and phases for the time coins.
    std::array<double, 3> parts{};
};

struct ShopItem {
    std::string id, label, art, description, cost, reason;
    std::vector<ShopSpan> spans;
    LifeCommand command;
    std::string kind, mode, piece;
    std::string tier;
    ShopCost price;
    std::string blockedLabel;
    std::string benefit, timing, condition;
};

struct ShopPiece {
    std::string id, art, label, receipt;
    std::size_t origin{}, width{1};
    bool moved{};
    std::string tier;
};

struct ShopReading {
    std::string region, funds, total;
    std::optional<RegionalStage> stage;
    std::vector<ShopItem> offers, staged;
    std::vector<std::string> cells;
    std::vector<ShopPiece> practices, discarded, structures, demolished;
    std::size_t capacity{};
    bool changed{};
    std::optional<RealmBoard> realm;
    std::optional<std::size_t> stagedMandate, stagedOfferIndex;
    std::string replacementPrice, installation, replacement;
    ShopCost checkoutPrice;
};

struct LifeReading {
    std::string actor, name, location, succession, region;
    std::string current, decision, decisionDetail;
    double tenures{}, rerolls{};
    std::vector<LifeCandidate> candidates;
    std::vector<LifeNode> nodes;
    std::vector<std::pair<std::size_t, std::size_t>> paths;
    double graphMinY{1}, graphMaxY{};
    std::vector<LifeChoice> choices;
    std::vector<std::pair<Second, std::string>> events;
    std::optional<std::pair<Second, Second>> progress;
    std::optional<ShopReading> shop;
    bool canReroll{};
    bool choosingFounder{};
    bool shopSpecialty{};
    bool atlasDecision{};
    bool nextChoicesOnly{};
    std::optional<VassalStatus> status;
};

LifeReading readLifeMap(const sim::RuntimeState& state, bool actionable, bool detail);
std::string readActiveVassalPortrait(const sim::RuntimeState& state);
std::optional<std::vector<std::size_t>> plannedLifeRoute(const LifeReading&, std::vector<std::size_t> pins);
LifeResolution readLifeResolution(const sim::RuntimeState& before, const sim::RuntimeState& accepted,
    std::string_view command, bool resumed = false);
void finishLifeResolution(LifeResolution&, const sim::RuntimeState&);
std::string actionReason(std::string_view code);

// Every edit is checked on a disposable copy. Failed commands can partially
// update their input, so only a successful copy becomes the next reading.
class ShopDraft {
public:
    ShopDraft() = default;
    explicit ShopDraft(std::shared_ptr<const sim::RuntimeState> baseline);
    bool belongsTo(const std::shared_ptr<const sim::RuntimeState>& live) const { return base_ == live; }
    bool empty() const { return commands_.empty(); }
    const std::vector<LifeCommand>& commands() const { return commands_; }
    std::string check(const LifeCommand&) const;
    std::string stage(const LifeCommand&);
    bool undo();
    LifeReading reading() const;
    ShopReading board() const;
    std::vector<SupportChange> supportChanges(const LifeCommand* placement = nullptr) const;

private:
    std::shared_ptr<const sim::RuntimeState> base_, projected_;
    std::vector<LifeCommand> commands_;
};

}
