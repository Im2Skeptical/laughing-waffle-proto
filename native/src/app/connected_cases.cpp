#include "connected_cases.hpp"
#include "connected_smoke.hpp"
#include "connected_view.hpp"
#include "game_build_info.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <stdexcept>

namespace waffle::connected {
namespace {

using core::json::Value;
constexpr double caseVersion = 1;
constexpr std::array<std::string_view, 8> panels{"atlas", "settlement", "life-map", "life-decision",
    "regional-advance", "settlement-advance", "realm", "moon"};

const Value& field(const Value& value, const char* key)
{
    if (const auto* result = value.find(key)) return *result;
    throw std::invalid_argument("Case is missing " + std::string(key));
}

void require(bool valid, const char* reason)
{
    if (!valid) throw std::invalid_argument(reason);
}

std::string readBounded(std::string_view path)
{
    const std::unique_ptr<SDL_IOStream, decltype(&SDL_CloseIO)> stream(
        SDL_IOFromFile(std::string(path).c_str(), "rb"), SDL_CloseIO);
    if (!stream) throw std::runtime_error("Could not open case file: " + std::string(SDL_GetError()));
    require(SDL_GetIOSize(stream.get()) <= static_cast<Sint64>(maxCaseBytes), "Case exceeds the 8 MiB size limit");
    std::array<char, 16384> buffer;
    std::string result;
    for (;;) {
        const auto count = SDL_ReadIO(stream.get(), buffer.data(), buffer.size());
        require(count <= maxCaseBytes - result.size(), "Case exceeds the 8 MiB size limit");
        result.append(buffer.data(), count);
        if (count != 0) continue;
        require(SDL_GetIOStatus(stream.get()) == SDL_IO_STATUS_EOF, "Could not finish reading case file");
        return result;
    }
}

// Limit recursion before passing an external document to the general JSON codec.
void checkNesting(std::string_view json)
{
    unsigned depth = 0;
    bool quoted = false, escaped = false;
    for (const char c : json) {
        if (quoted) {
            if (escaped) escaped = false;
            else if (c == '\\') escaped = true;
            else if (c == '"') quoted = false;
        } else if (c == '"') quoted = true;
        else if (c == '{' || c == '[') require(++depth <= 96, "Case JSON is nested too deeply");
        else if (c == '}' || c == ']') {
            require(depth > 0, "Invalid case JSON");
            --depth;
        }
    }
}

Value intentJson(const CaseIntent& intent)
{
    return Value(Value::Object{{"screen", Value("game")},
        {"panel", Value(std::string(casePanelName(intent.panel)))}, {"region", Value(intent.region)},
        {"site", Value(intent.site)}, {"node", Value(intent.node)}, {"tab", Value(intent.tab)}});
}

CaseIntent readIntent(const Value& value)
{
    require(field(value, "screen").as_string() == "game", "Unknown case screen");
    return {parseCasePanel(field(value, "panel").as_string()), field(value, "region").as_string(),
        field(value, "site").as_string(), field(value, "node").as_string(), field(value, "tab").as_string()};
}

void validateText(const CaseFile& file)
{
    require(!file.label.empty() && file.label.size() <= 96, "Case label must contain 1 to 96 bytes");
    require(file.note.size() <= 512, "Case note exceeds 512 bytes");
}

const Value& caseRng(const Value& snapshot) { return field(snapshot, "rng"); }
const Value& caseSeed(const Value& snapshot) { return field(caseRng(snapshot), "baseSeed"); }
std::string contentDigest(const Value& snapshot) { return core::json::sha256_value(field(snapshot, "gameConfig")); }

CaseFile captureStarter(Session& session, const StarterCase& starter, CaseIntent intent)
{
    validateCaseIntent(intent, *session.displayed(), session.lifeMap(true));
    return {std::string(starter.label), std::string(starter.note), std::move(intent), session.caseSnapshot()};
}

}

CaseIntent View::caseIntent() const
{
    CaseIntent intent;
    if (const auto* region = selection_.selected(session_.displayed())) {
        intent.region = region->id;
        intent.site = region->siteId;
    }
    if (realmOpen_) intent.panel = CasePanel::realm;
    else if (stageAdvanceOpen_) intent.panel = settlementScreen_ ? CasePanel::settlementAdvance : CasePanel::regionalAdvance;
    else if (moonReport_ && session_.displayed()->realm && !lifeOpen_ && !settlementScreen_) intent.panel = CasePanel::moon;
    else if (lifeOpen_) {
        intent.panel = !life_.decision.empty() && !life_.current.empty() && life_.current == lifeNode_ ?
            CasePanel::lifeDecision : CasePanel::lifeMap;
        intent.node = lifeNode_;
    } else if (settlementScreen_) {
        intent.panel = CasePanel::settlement;
        intent.tab = caseTabName(settlementTab_);
    }
    return intent;
}

void View::restoreCase()
{
    const auto* file = shell_.caseFile();
    if (!file) {
        caseRevision_ = shell_.runRevision();
        return;
    }
    if (session_.opening() || !session_.displayed() || shell_.openingFailed()) return;

    const auto& intent = file->intent;
    selection_.select(intent.region);
    setSettlementScreen(intent.panel == CasePanel::settlement || intent.panel == CasePanel::settlementAdvance);
    settlementTab_ = intent.tab.empty() ? SettlementTab::overview : parseCaseTab(intent.tab);
    settlementDirty_ = true;
    restoreStageAdvance_ = intent.panel == CasePanel::regionalAdvance || intent.panel == CasePanel::settlementAdvance;
    if (intent.panel == CasePanel::realm) showRealmBoard(true);
    if (intent.panel == CasePanel::moon) showMoonReference(true);
    if (intent.panel == CasePanel::lifeMap || intent.panel == CasePanel::lifeDecision) {
        setLifeOpen(true);
        refreshLife(*session_.displayed());
        if (!intent.node.empty()) {
            lifeNode_ = intent.node;
            lifeDirty_ = true;
        }
    }
    caseRevision_ = shell_.runRevision();
    SDL_Log("WaffleCase opened %s second=%llu panel=%s region=%s node=%s digest=%llu",
        file->label.c_str(), static_cast<unsigned long long>(session_.displayed()->second),
        casePanelName(intent.panel).data(), intent.region.c_str(), intent.node.c_str(),
        static_cast<unsigned long long>(session_.displayedDigest()));
}

void View::captureCase(const std::filesystem::path& directory)
{
    try {
        require(shell_.screen() == Screen::game && !dialog_ && !cardOverlayOpen() && !shownOutcome_,
            "Open the Atlas, Settlement or Life Map before capturing a case");
        auto intent = caseIntent();
        const auto state = session_.caseSnapshot();
        validateCaseIntent(intent, *session_.displayed(), session_.lifeMap(true));
        const auto label = "Second " + std::to_string(session_.displayed()->second) + " " + std::string(casePanelName(intent.panel));
        const auto path = directory / ("capture-" + std::to_string(SDL_GetPerformanceCounter()) + ".waffle-case.json");
        writeCase(path, {label, {}, std::move(intent), state});
        notify("Case saved in artifacts/native-cases as " + path.filename().string());
        SDL_Log("WaffleCase saved %s", reinterpret_cast<const char*>(path.u8string().c_str()));
    } catch (const std::exception& error) {
        notify(error.what(), true);
        SDL_Log("WaffleCase could not capture: %s", error.what());
    }
}

void checkCaseOrigin(const Session& session, const View& view, const CaseFile& file)
{
    const auto state = session.caseSnapshot();
    const auto second = session.displayed()->second;
    require(view.caseRestored() && session.playbackRate() == 0 && !session.followingForecast() &&
        second == field(file.snapshot, "tSec").as_number(), "Case did not open paused at its saved second");
    const auto actualPanel = view.caseIntent();
    require(actualPanel.panel == file.intent.panel && actualPanel.region == file.intent.region &&
        (file.intent.site.empty() || actualPanel.site == file.intent.site) &&
        (file.intent.node.empty() || actualPanel.node == file.intent.node) &&
        actualPanel.tab == file.intent.tab, "Case panel did not restore");
    require(core::json::canonical_json(caseRng(state)) == core::json::canonical_json(caseRng(file.snapshot)),
        "Reopened case RNG differs");
    require(contentDigest(state) == contentDigest(file.snapshot), "Reopened case content digest differs");
    require(core::json::sha256_value(state) == core::json::sha256_value(file.snapshot),
        "Reopened case snapshot digest differs");
    require(session.liveDigest() == session.replayDigest(second), "Case origin differs from replay");
}

void checkCaseReplay(Session& session, View& view, const CaseFile& file)
{
    checkCaseOrigin(session, view, file);
    const auto second = session.displayed()->second;
    if (file.intent.panel == CasePanel::lifeDecision) {
        const auto life = session.lifeMap(true);
        std::optional<std::string> installedMandate;
        if (life.shop && life.shop->realm && !life.shop->offers.empty() && !life.shop->stagedMandate) {
            const auto& slots = *life.shop->realm;
            auto slot = std::ranges::find_if(slots, [](const auto& card) { return card.active && card.label.empty(); });
            if (slot == slots.end()) slot = std::ranges::find_if(slots, &MandateCard::active);
            const auto& offer = life.shop->offers.front();
            if (slot != slots.end() && offer.reason.empty()) {
                auto purchase = offer.command;
                purchase.payload.emplace_back("toIndex", Value(double(slot - slots.begin())));
                require(session.submit(purchase), "Could not stage a Mandate in the Court case");
                waitFor(session, [&] { return !session.busy(); }, {});
                installedMandate = offer.label;
            }
        }
        const auto choice = std::ranges::find_if(life.choices, [](const LifeChoice& choice) {
            return choice.reason.empty() && choice.command.kind == "vassalSelectLifeOption";
        });
        if (choice != life.choices.end()) {
            require(session.submit(choice->command), "Could not stage the case decision");
            waitFor(session, [&] { return !session.busy(); }, {});
        }
        const auto staged = session.lifeMap(true);
        const auto confirm = std::ranges::find_if(staged.choices, [](const LifeChoice& choice) {
            return choice.reason.empty() && choice.command.kind == "vassalConfirmLifeNode";
        });
        if (confirm != staged.choices.end()) {
            require(session.submit(confirm->command), "Could not confirm the case decision");
            waitFor(session, [&] { return !session.busy(); }, {});
        }
        if (installedMandate) {
            const auto& board = *session.liveSnapshot()->realm;
            require(std::ranges::find(board, *installedMandate, &MandateCard::label) != board.end(),
                "Court checkout did not install the staged Mandate");
        }
        if (session.lifePending()) {
            require(session.submit({{}, {}, {}, true}), "Could not continue the case decision");
            waitFor(session, [&] { return !session.busy(); }, {});
        }
    } else if (!session.displayed()->terminal && session.lifeMap(false).actor.empty()) {
        waitFor(session, [&] {
            const auto coverage = session.coverage();
            return session.advanceTarget().has_value() ||
                (coverage && coverage->completion != timegraph::Completion::running);
        }, {});
        if (const auto target = session.advanceTarget()) {
            require(session.advanceLive(std::min(*target, second + 1)), "Could not advance the case");
            waitFor(session, [&] { return !session.busy(); }, {});
        }
    }
    require(session.liveDigest() == session.replayDigest(session.liveSnapshot()->second),
        "Case continuation differs from replay");
    std::printf("Case check passed second=%llu panel=%s replaySecond=%llu\n", static_cast<unsigned long long>(second),
        casePanelName(file.intent.panel).data(), static_cast<unsigned long long>(session.liveSnapshot()->second));
}

CasePanel parseCasePanel(std::string_view name)
{
    const auto found = std::ranges::find(panels, name);
    require(found != panels.end(),
        "Unknown case panel. Use atlas, settlement, life-map, life-decision, regional-advance, settlement-advance, realm or moon");
    return static_cast<CasePanel>(found - panels.begin());
}

std::string_view casePanelName(CasePanel panel) { return panels.at(static_cast<std::size_t>(panel)); }

std::string_view caseTabName(SettlementTab tab)
{
    if (tab == SettlementTab::overview) return "overview";
    if (tab == SettlementTab::census) return "census";
    throw std::invalid_argument("Unknown case settlement tab");
}

SettlementTab parseCaseTab(std::string_view name)
{
    if (name == "overview") return SettlementTab::overview;
    if (name == "census") return SettlementTab::census;
    throw std::invalid_argument("Unknown case settlement tab");
}

CaseFile readCase(std::string_view path)
{
    return parseCase(readBounded(path));
}

CaseFile parseCase(std::string_view bytes)
{
    require(bytes.size() <= maxCaseBytes, "Case exceeds the 8 MiB size limit");
    checkNesting(bytes);
    const auto document = core::json::parse(bytes);
    require(field(document, "format").as_string() == "waffle-case" &&
        field(document, "caseVersion").as_number() == caseVersion, "Unsupported case format or version");
    const auto& build = field(document, "sourceBuild");
    require(field(build, "version").as_string() == gameVersion && field(build, "commit").as_string() == buildCommit,
        "Incompatible case build. Open the case with its source version and commit");
    require(field(document, "gameStateSchema").as_number() == caseStateSchema, "Incompatible case GameState schema");

    CaseFile result{field(document, "label").as_string(), field(document, "note").as_string(),
        readIntent(field(document, "panelIntent")), field(document, "state")};
    validateText(result);
    const auto& state = result.snapshot;
    require(!state.find("timeline"), "Case state must be a raw GameState snapshot");
    require(field(state, "gameStateSchemaVersion").as_number() == caseStateSchema, "Incompatible case snapshot schema");
    require(field(document, "seed").as_number() == caseSeed(state).as_number(), "Case seed does not match its snapshot");
    const auto second = field(document, "second").as_number();
    require(second >= 0 && second <= 0x1p53 - 1 && second == std::floor(second), "Invalid case second");
    require(second == field(state, "tSec").as_number(), "Case second does not match its snapshot");
    require(core::json::canonical_json(field(document, "rng")) == core::json::canonical_json(caseRng(state)),
        "Case RNG does not match its snapshot");
    require(field(document, "contentDigest").as_string() == contentDigest(state),
        "Incompatible case content. The captured configuration does not match its digest");
    require(field(document, "stateDigest").as_string() == core::json::sha256_value(state),
        "The case snapshot does not match its digest");
    return result;
}

void validateCaseIntent(const CaseIntent& intent, const Snapshot& view, const LifeReading& life)
{
    const auto region = std::ranges::find(view.regions, intent.region, &Region::id);
    require(intent.region.empty() || region != view.regions.end(), "Unknown case region");
    require(intent.site.empty() || (region != view.regions.end() && region->hasSite && region->siteId == intent.site),
        "Unknown case site for the selected region");
    if (intent.panel == CasePanel::settlement) {
        require(region != view.regions.end() && region->hasSite && !view.terminal, "Case settlement panel needs an inspectable site");
        parseCaseTab(intent.tab);
    } else require(intent.tab.empty(), "A case tab requires the settlement panel");

    if (intent.panel == CasePanel::regionalAdvance || intent.panel == CasePanel::settlementAdvance)
        require(region != view.regions.end() && region->stage && region->detailed && !region->ruin && !view.terminal,
            "Case advancement panel needs an active Regional Stages settlement");
    if (intent.panel == CasePanel::realm || intent.panel == CasePanel::moon)
        require(view.realm && !view.terminal, "Case panel needs an active Regional Stages run");

    if (intent.panel == CasePanel::lifeMap || intent.panel == CasePanel::lifeDecision) {
        require(!view.terminal, "Case Life Map needs an active run");
        require(intent.node.empty() || std::ranges::find(life.nodes, intent.node, &LifeNode::id) != life.nodes.end(),
            "Unknown case Life Map node");
        if (intent.panel == CasePanel::lifeDecision)
            require(!intent.node.empty() && intent.node == life.current && !life.decision.empty(),
                "The requested Life Map decision is not open in the case snapshot");
    } else require(intent.node.empty(), "A case node requires the Life Map");
}

void writeCase(const std::filesystem::path& path, const CaseFile& file)
{
    validateText(file);
    const auto& state = file.snapshot;
    const auto document = Value(Value::Object{
        {"format", Value("waffle-case")}, {"caseVersion", Value(caseVersion)},
        {"sourceBuild", Value(Value::Object{{"version", Value(gameVersion)}, {"commit", Value(buildCommit)}})},
        {"gameStateSchema", field(state, "gameStateSchemaVersion")}, {"seed", caseSeed(state)},
        {"second", field(state, "tSec")}, {"rng", caseRng(state)}, {"contentDigest", Value(contentDigest(state))},
        {"stateDigest", Value(core::json::sha256_value(state))},
        {"label", Value(file.label)}, {"note", Value(file.note)}, {"panelIntent", intentJson(file.intent)},
        {"state", state}});
    const auto bytes = core::json::stringify(document) + '\n';
    require(bytes.size() <= maxCaseBytes, "Case exceeds the 8 MiB size limit");
    writeCaseBytes(path, bytes);
}

namespace {

CaseFile makeStarterCase(const StarterCase& starter)
{
    Session session;
    const Launch launch;
    session.open(launch);
    waitFor(session, [&] { return !session.opening(); }, {});
    if (starter.id == "seeded-opening") return captureStarter(session, starter, {});
    const auto regionId = session.displayed()->capital;
    const auto region = std::ranges::find(session.displayed()->regions, regionId, &Region::id);
    require(region != session.displayed()->regions.end() && region->hasSite, "The starter seed has no capital site");
    if (starter.id == "settlement")
        return captureStarter(session, starter, {CasePanel::settlement, regionId, region->siteId, {}, "census"});
    const auto candidates = session.lifeMap(true).candidates;
    require(!candidates.empty() && session.submit(candidates.front().command), "Could not appoint a founder for the starter case");
    waitFor(session, [&] { return !session.busy(); }, {});
    const auto life = session.lifeMap(true);
    const auto node = std::ranges::find(life.nodes, NodeStatus::available, &LifeNode::status);
    require(node != life.nodes.end() && session.submit({"vassalEnterLifeNode",
        {{"nodeId", Value(node->id)}}, {}}), "Could not enter a Life Map node for the starter case");
    waitFor(session, [&] { return !session.busy(); }, {});
    require(session.lifeMap(true).shopSpecialty && session.submit({"vassalSelectLifeOption",
        {{"nodeId", Value(node->id)}, {"optionId", Value("random")}}, {}}),
        "Could not open the general Practice Reform offers");
    waitFor(session, [&] { return !session.busy(); }, {});
    const auto* opened = session.displayed();
    const auto site = std::ranges::find(opened->regions, opened->vassalRegion, &Region::id);
    require(site != opened->regions.end() && !site->cards.front().id.empty() &&
        session.submit({"vassalReorderShopPurchase", {{"nodeId", Value(node->id)},
            {"offerId", Value("practice:" + site->cards.front().id)}, {"toIndex", Value(1.)}}, {}}),
        "Could not stage Practice Reform for the starter case");
    waitFor(session, [&] { return !session.busy(); }, {});
    const auto staged = session.lifeMap(true);
    require(staged.shop && staged.shop->changed, "Practice Reform stage is missing from the starter case");
    return captureStarter(session, starter, {CasePanel::lifeDecision, regionId, {}, node->id, {}});
}

}

CaseFile loadStarterCase(std::string_view id)
{
    const auto starter = std::ranges::find(starterCases, id, &StarterCase::id);
    require(starter != starterCases.end(), "Unknown starter case");
#if defined(__ANDROID__)
    return readCase("cases/" + std::string(starter->id) + ".waffle-case.json");
#else
    return makeStarterCase(*starter);
#endif
}

void makeStarterCases(const std::filesystem::path& directory)
{
    for (const auto& starter : starterCases)
        writeCase(directory / (std::string(starter.id) + ".waffle-case.json"), makeStarterCase(starter));
}

}
