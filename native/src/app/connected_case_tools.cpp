#include "connected_cases.hpp"
#include "connected_markup.hpp"
#include "connected_smoke.hpp"
#include "connected_view.hpp"
#include "game_build_info.hpp"

#include <RmlUi/Core/Elements/ElementFormControl.h>

#include <algorithm>
#include <charconv>
#include <stdexcept>

namespace waffle::connected {

bool Shell::openCase(std::shared_ptr<const CaseFile> file, bool fromLink)
{
    if (session_.busy() || session_.suspended() || (!session_.opening() && !preserveRun())) return false;
    Launch launch;
    launch.caseFile = std::move(file);
    launch.fromCaseLink = fromLink;
    open(launch);
    return true;
}

void Shell::startCaseSeed(std::string_view seed)
{
    if (caseOperationPending() || session_.busy() || session_.suspended()) return;
    auto launch = newLaunch(seed.empty() ? "42" : seed);
    if (!launch || (!session_.opening() && !preserveRun())) return;
    launch->caseSandbox = true;
    open(*launch);
}

void Shell::loadDeveloperCase(std::function<CaseFile()> read)
{
    if (caseLoading_.valid() || session_.busy() || session_.suspended()) return;
    ignoreCaseLoad_ = false;
    message("Preparing case…");
    caseLoading_ = std::async(std::launch::async, [read = std::move(read)] {
        return std::make_shared<const CaseFile>(read());
    });
}

void Shell::openStarterCase(std::string id)
{
    if (caseOperationPending()) return;
    loadDeveloperCase([id = std::move(id)] { return loadStarterCase(id); });
}

void Shell::openLinkedCase(std::size_t index)
{
    if (caseOperationPending() || index >= linkedCases_.size()) return;
    openCase(linkedCases_[index]);
}

void Shell::pickCaseFile(SDL_Window* window)
{
    if (caseOperationPending() || choosingFile() || importing_.valid() || session_.busy()) return;
    pickingCase_ = true;
    pickFile(window, false);
}

void Shell::cancelCaseLoad()
{
    ignoreCaseLoad_ = true;
    message({});
}

void Shell::pollCaseTools()
{
    if (launch_.fromCaseLink && session_.liveSnapshot() && !session_.opening()) {
        launch_.fromCaseLink = false;
        const auto& candidate = launch_.caseFile;
        const auto digest = core::json::sha256_value(candidate->snapshot);
        std::erase_if(linkedCases_, [&](const auto& existing) {
            return existing->label == candidate->label && existing->intent == candidate->intent &&
                core::json::sha256_value(existing->snapshot) == digest;
        });
        linkedCases_.insert(linkedCases_.begin(), candidate);
        if (linkedCases_.size() > 5) linkedCases_.pop_back();
    }
    if (!caseLoading_.valid() || caseLoading_.wait_for(std::chrono::seconds(0)) != std::future_status::ready ||
        session_.suspended() || session_.busy()) return;
    try {
        auto file = caseLoading_.get();
        if (!ignoreCaseLoad_) openCase(std::move(file));
    } catch (const std::exception& error) {
        if (!ignoreCaseLoad_) message(error.what(), true);
    }
}

void Shell::copyCaseDetails()
{
    using core::json::Value;
    Value::Object details{{"version", Value(gameVersion)}, {"commit", Value(buildCommit)},
        {"gameStateSchema", Value(caseStateSchema)}};
    if (const auto* file = caseFile()) {
        details.emplace_back("case", Value(file->label));
        details.emplace_back("second", *file->snapshot.find("tSec"));
        details.emplace_back("seed", *file->snapshot.find("rng")->find("baseSeed"));
        details.emplace_back("panel", Value(std::string(casePanelName(file->intent.panel))));
        details.emplace_back("region", Value(file->intent.region));
        details.emplace_back("site", Value(file->intent.site));
        details.emplace_back("node", Value(file->intent.node));
        details.emplace_back("tab", Value(file->intent.tab));
        details.emplace_back("contentDigest", Value(core::json::sha256_value(*file->snapshot.find("gameConfig"))));
        details.emplace_back("stateDigest", Value(core::json::sha256_value(file->snapshot)));
    } else if (launch_.caseSandbox && session_.displayed()) {
        details.emplace_back("seed", Value(static_cast<double>(launch_.seed)));
        details.emplace_back("second", Value(static_cast<double>(session_.displayed()->second)));
    }
    const auto copied = SDL_SetClipboardText(core::json::stringify(Value(std::move(details))).c_str());
    message(copied ? "Details copied." : "Could not copy details.", !copied);
}

std::string View::caseToolsMarkup() const
{
    using namespace markup;
    auto html = "<div class=\"slot-head\"><h2>Developer tools</h2>" +
        button("dev-back", {}, "Back", "slot-action") + "</div><div class=\"shell-home\">";
    for (const auto& starter : starterCases)
        html += button("dev-starter", starter.id, starter.label, "menu-choice");
    if (!shell_.linkedCases().empty()) {
        html += "<h3>Opened from a link</h3>";
        for (std::size_t i = 0; i < shell_.linkedCases().size(); ++i)
            html += button("dev-linked", std::to_string(i), shell_.linkedCases()[i]->label, "menu-choice");
    }
    html += "<div class=\"shell-secondary\" role=\"group\" aria-label=\"Case tools\">" +
        button("dev-open", {}, "Open case") +
        button("dev-copy", {}, "Copy case/build details") + "</div>"
        "<div class=\"shell-secondary\" role=\"group\" aria-label=\"Seeded run\">"
        "<div class=\"seed-row\"><label for=\"seed\">World seed</label>"
        "<input id=\"seed\" type=\"text\" maxlength=\"10\" value=\"42\" /></div>" +
        button("dev-seed", {}, "Start seeded run") +
        button("dev-other-ruleset", {}, shell_.newGameRuleset() == NewGameRuleset::regionalStages
            ? "New game · Standard rules" : "New game · Regional Stages") + "</div></div>";
    return html;
}

void View::showCaseTools(bool open)
{
    if (open == caseToolsOpen_) return;
    if (!open) shell_.cancelCaseLoad();
    caseToolsOpen_ = open;
    caseToolsChanged_ = true;
    shellRevision_ = ~std::uint64_t{};
}

bool View::activateCaseTools(std::string_view op, const std::string& id)
{
    if (op == "dev-tools" && (shell_.screen() == Screen::title || shell_.screen() == Screen::pause)) {
        showCaseTools(true);
        return true;
    }
    if (!caseToolsOpen_) return false;
    if (op == "dev-back") showCaseTools(false);
    else if (op == "dev-open") shell_.pickCaseFile(SDL_GetRenderWindow(renderer_));
    else if (op == "dev-starter") shell_.openStarterCase(id);
    else if (op == "dev-linked") {
        std::size_t index{};
        const auto parsed = std::from_chars(id.data(), id.data() + id.size(), index);
        if (parsed.ec == std::errc{} && parsed.ptr == id.data() + id.size()) shell_.openLinkedCase(index);
    } else if (op == "dev-seed") startFromSeed();
    else if (op == "dev-copy") shell_.copyCaseDetails();
    else if (op == "dev-other-ruleset") {
        const auto& seed = static_cast<Rml::ElementFormControl&>(element("seed"));
        shell_.chooseNewGame(seed.GetValue(), shell_.newGameRuleset() == NewGameRuleset::regionalStages
            ? NewGameRuleset::standard : NewGameRuleset::regionalStages);
        if (shell_.screen() == Screen::newGame) showCaseTools(false);
    }
    return true;
}

void View::caseToolsSmoke(const std::function<void(const char*)>& frame)
{
    const auto require = [](bool condition, const char* error) {
        if (!condition) throw std::runtime_error(error);
    };
    const auto control = [&](const char* selector) {
        auto* item = element("shell-panel").QuerySelector(selector);
        require(item && !item->HasAttribute("disabled"), "Missing enabled Developer tools control");
        return item;
    };
    const auto press = [&](const char* selector) {
        control(selector)->Focus(true);
        SDL_Event event{};
        event.type = SDL_EVENT_KEY_DOWN;
        event.key.key = SDLK_RETURN;
        require(input(event), "Developer tools did not accept keyboard press");
        event.type = SDL_EVENT_KEY_UP;
        require(input(event), "Developer tools did not accept keyboard release");
    };
    const auto step = [&](const char* name) {
        shell_.update();
        frame(name);
    };
    const auto clipboard = [] {
        const std::unique_ptr<char, decltype(&SDL_free)> data(SDL_GetClipboardText(), SDL_free);
        if (!data) throw std::runtime_error("Developer details were unavailable from the clipboard");
        return core::json::parse(data.get());
    };

    require(shell_.screen() == Screen::title, "Developer tools smoke must start at the title");
    step("01-title");
    press("[data-op=dev-tools]");
    step("02-title-developer-tools");
    require(caseToolsOpen_ && control("[data-op=dev-open]"), "Developer tools did not open from the title");
    press("[data-op=dev-copy]");
    require(clipboard().find("commit")->as_string() == buildCommit, "Developer details have the wrong build");
    press("[data-op=dev-back]");
    step(nullptr);
    require(!caseToolsOpen_ && shell_.screen() == Screen::title &&
        context_.GetFocusElement() == control("[data-op=dev-tools]"), "Back did not restore focus to the title opener");

    press("[data-op=dev-tools]");
    step(nullptr);
    press("[data-op=dev-starter][data-id='settlement']");
    waitFor(session_, [&] { return shell_.screen() == Screen::game && caseVisualReady(); }, step);
    require(shell_.caseFile() && caseIntent().panel == CasePanel::settlement &&
        session_.displayed()->second == 0, "The curated case did not open at the Capital Census");
    const auto state = session_.displayedDigest();
    shell_.pause();
    step("03-pause");
    press("[data-op=dev-tools]");
    step("04-pause-developer-tools");
    press("[data-op=dev-copy]");
    const auto details = clipboard();
    require(details.find("panel") && details.find("panel")->as_string() == "settlement" &&
        details.find("tab")->as_string() == "census", "Copied details lost the open case panel");
    SDL_Event back{};
    back.type = SDL_EVENT_KEY_DOWN;
    back.key.key = SDLK_ESCAPE;
    require(input(back), "Developer tools did not handle Escape");
    step(nullptr);
    require(!caseToolsOpen_ && shell_.screen() == Screen::pause &&
        session_.displayedDigest() == state && context_.GetFocusElement() == control("[data-op=dev-tools]"),
        "Closing Developer tools changed the paused case or its opener");

    press("[data-op=dev-tools]");
    step(nullptr);
    static_cast<Rml::ElementFormControl&>(element("seed")).SetValue("8");
    press("#seed");
    waitFor(session_, [&] { return shell_.screen() == Screen::game && caseVisualReady() && !session_.opening(); }, step);
    const auto seeded = session_.caseSnapshot();
    require(seeded.find("rng")->find("baseSeed")->as_number() == 8 && shell_.disposableCase() &&
        session_.liveSnapshot()->second == 0 && session_.playbackRate() == 0 && shell_.autosave(),
        "The seeded developer run did not open paused and disposable");
    step("05-seeded-run");
    require(shell_.returnToTitle(), "The disposable seeded run could not return to the title");
    SDL_Log("Developer tools smoke passed: title, pause, Back focus, curated case, clipboard and disposable seed");
}

}
