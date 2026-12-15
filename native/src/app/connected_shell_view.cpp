#include "connected_view.hpp"
#include "build_identity.hpp"
#include "game_build_info.hpp"
#include "sdl_rml_renderer.hpp"
#include "connected_markup.hpp"
#include "connected_development.hpp"

#include <RmlUi/Core/ElementText.h>

#include <algorithm>

namespace waffle::connected {
namespace {
using namespace markup;

void show(Rml::Element& element, bool visible)
{
    element.SetProperty("display", visible ? "block" : "none");
}

void disabled(Rml::Element& element, bool value)
{
    if (element.HasAttribute("disabled") == value) return;
    if (value) element.SetAttribute("disabled", "");
    else element.RemoveAttribute("disabled");
}

}

void View::refreshShell()
{
    if (shellRevision_ == shell_.revision()) return;
    shellRevision_ = shell_.revision();
    if (runRevision_ != shell_.runRevision()) {
        runRevision_ = shell_.runRevision();
        map_.reset();
        atlasCamera_.reset();
        lastMapTapRegion_.clear();
        crests_.reset();
        resetGraph();
        resetRun();
        setLifeOpen(false);
        lifePins_.clear();
        lifePlan_.clear();
        lifePinActor_.clear();
        refreshMarkers(nullptr);
        hoveredRegion_.clear();
        hoverSecond_.reset();
        pendingAction_.clear();
        setSettlementScreen(false);
        closeSettlementReading();
        settlementTab_ = SettlementTab::overview;
        building_.reset();
        settlementDirty_ = true;
        pauseFocus_.reset();
        initialViewPending_ = true;
        openingTour_ = toured_ = false;
        document_->SetClass("opening-tour-active", false);
        openingElapsed_ = 0.;
        openingGoal_.reset();
        show(element("opening-tour"), false);
        notify("");
    }

    const auto screen = shell_.screen();
    const bool game = screen == Screen::game;
    auto& panel = element("shell-panel");
    const bool newScreen = shownScreen_ != screen;
#if WAFFLE_DEV_CASES
    if (newScreen) caseToolsOpen_ = caseToolsChanged_ = false;
    const bool caseToolsChanged = std::exchange(caseToolsChanged_, false);
    const bool developerPane = caseToolsOpen_;
#else
    constexpr bool caseToolsChanged = false, developerPane = false;
#endif
    if (newScreen || caseToolsChanged) {
        const auto previousScreen = shownScreen_;
        if ((screen == Screen::pause || screen == Screen::newGame) && shownScreen_ == Screen::game && context_.GetFocusElement())
            pauseFocus_ = context_.GetFocusElement()->GetObserverPtr();
        if (screen == Screen::title) {
            if (graphicsOpen_) showGraphics(false);
            showMoonReference(false);
            showSeriesHelp({});
            if (shownScreen_ == Screen::game || shownScreen_ == Screen::pause || shownScreen_ == Screen::save)
                Rml::ReleaseTextures(&bridge_);
        }
        if (dialogClosedAt_) {
            show(element("reform-dialog"), false);
            dialogClosedAt_ = 0;
        }
        hoverSecond_.reset();
        hoveredRegion_.clear();
        refreshMapCursor();
        shownScreen_ = screen;
        syncShellVisibility();
        if (auto* prototype = document_->GetElementById("title-prototype")) {
            const bool visible = screen == Screen::title && profileNewGameRuleset() != NewGameRuleset::standard;
            show(*prototype, visible);
            if (visible) prototype->SetInnerRML("Regional Stages");
        }
        element("shell").SetClass("at-gate", screen == Screen::title && !developerPane);
        element("shell").SetClass("at-rest", screen == Screen::pause && !developerPane);
        panel.SetClass("slot-book", slotBook(screen));
        const auto* focus = context_.GetFocusElement();
        const bool keyboard = focus && focus != document_ && focus->IsPseudoClassSet("focus-visible");

        constexpr auto statusMarkup = "<p id=\"shell-status\" class=\"toast\" role=\"status\"></p>";
        std::string html;
#if WAFFLE_DEV_CASES
        if (developerPane) html = caseToolsMarkup();
        else
#endif
        if (screen == Screen::title) {
            html = "<div class=\"shell-home\">";
            if (const auto latest = shell_.latest()) {
                const auto& meta = *shell_.list().at(static_cast<std::size_t>(*latest)).metadata;
                const auto label = *latest == Slot::autosave ? "Autosave" : "Slot " + std::to_string(static_cast<int>(*latest));
                html += button("continue", {}, "Continue", "primary menu-choice", "Resume the most recent save.") +
                    "<p class=\"continue-note quiet\">" + label + " · Year " + number(meta.year) +
                    " · " + std::to_string(meta.second) + " s</p>";
            }
            html += button("start", {}, "New game", shell_.latest() ? "menu-choice" : "primary menu-choice") +
                button("load", {}, "Load game", "menu-choice");
            html += "<div class=\"shell-secondary title-utilities\"><button class=\"button\" data-op=\"title-setup\" "
                "aria-expanded=\"false\" aria-controls=\"title-setup\">Setup &amp; diagnostics</button>";
#if WAFFLE_DEV_CASES
            html += button("dev-tools", {}, "Developer tools");
#endif
            html += "</div><div id=\"title-setup\"><div class=\"shell-secondary\" role=\"group\" aria-label=\"Setup and diagnostics\">"
                "<div class=\"seed-row\"><label for=\"seed\">Seed</label>"
                "<input id=\"seed\" type=\"text\" maxlength=\"10\" placeholder=\"Random\" "
                "data-help=\"Leave blank to start with a random world seed.\" value=\"" +
                escape(shell_.seedInput()) + "\" /></div>";
#if defined(__ANDROID__) && WAFFLE_DEV_CASES
            html += button("dev-builds", {}, "Builds");
#endif
            if (shell_.diagnosticsAvailable()) {
                html += button("copy-diagnostics", {}, "Copy diagnostics");
#if defined(_WIN32)
                html += button("open-diagnostics", {}, "Open folder");
#endif
            }
            const auto& build = buildLabel();
            html += std::string("</div><p class=\"title-build gold\" title=\"") + buildCommit + "\">" +
                escape(build.title) + " · v" + gameVersion + "</p><p class=\"title-build-detail quiet\">" +
                escape(build.detail) + "</p></div></div>";
        } else if (screen == Screen::pause) {
            html = "<div class=\"shell-home\">";
            if (const auto* world = session_.displayed()) {
                const auto* region = selection_.selected(world);
                if (!region) {
                    auto capital = std::ranges::find(world->regions, world->capital, &Region::id);
                    if (capital != world->regions.end()) region = &*capital;
                }
                html += std::string("<p class=\"run-clock\">") + (session_.previewing() ? "Preview" : "Paused") +
                    "    ·    " + escape(world->season) + "    ·    Year " + number(world->year) + "</p>";
                html += "<h1>" + (region ? escape(region->name) : std::string("The realm")) + "</h1>";
                if (region && region->stage)
                    html += "<p class=\"run-stage\">" + escape(region->stage->destination()) + "</p>";
            }
            html += button("resume", {}, "Continue", "primary menu-choice") +
                "<p id=\"last-save\" class=\"quiet\"></p><p id=\"pause-reason\"></p>"
                "<div id=\"shell-recovery\" class=\"shell-recovery\"></div>"
                "<div class=\"run-options\">"
                "<button id=\"save-game\" class=\"button\" data-op=\"save\">Save to slot</button>"
                "<button id=\"export-game\" class=\"button\" data-op=\"export\">Export backup</button></div>"
                "<div class=\"run-options\">" +
                button("start", {}, "New game") + button("load", {}, "Load game") +
                "</div><div class=\"run-options\">"
                "<button id=\"title-game\" class=\"button\" data-op=\"title\">Title screen</button>";
#if WAFFLE_DEV_CASES
            html += button("dev-tools", {}, "Developer tools");
#endif
            html += "</div>";
            if (!loadingVisible_ && !openingTour_) {
                html += "<div class=\"shell-secondary\" role=\"group\" aria-label=\"Field guide\">" +
                    button("opening-founder", {}, "Founder introduction") +
                    button("opening-moon", {}, "Moon reference") + button("help-glossary", {}, "Effect glossary") + "</div>";
            }
            html += "</div>";
        } else if (slotBook(screen)) {
            const bool saving = screen == Screen::save;
            const bool loading = screen == Screen::load;
            const auto heading = saving ? "Save game" : loading ? "Load game" : screen == Screen::import ?
                "Import to a slot" : shell_.newGameRegionalStages() ? "New game · Regional Stages" : "New game";
            html = "<div class=\"slot-head\"><h2>" + std::string(heading) + "</h2>" +
                (loading ? button("import", {}, "Import save file", "slot-action") : "") +
                "</div><div id=\"slot-scroll\" tabindex=\"0\" role=\"group\" aria-label=\"Save slots\">"
                "<div class=\"slot-cards\">";
            const auto appendSlot = [&](const SlotInfo& row) {
                const auto index = static_cast<int>(row.slot);
                const auto name = index ? "Slot " + std::to_string(index) : "Autosave";
                const bool unavailable = loading && !row.metadata;
                const bool recent = loading && shell_.latest() == row.slot;
                const std::string label = unavailable ? "Unavailable" : loading ? "Continue" : row.metadata || !row.error.empty() ?
                    "Replace" : saving ? "Save" : screen == Screen::import ? "Import" : "Start here";
                html += "<div class=\"slot" + std::string(index ? "" : " slot-extra") +
                    (recent ? " latest-slot" : "") +
                    "\"><div class=\"slot-info\"><h3 class=\"slot-name\">" + name +
                    "</h3>";
                if (const auto& meta = row.metadata) {
                    html += "<p class=\"quiet\">Year " + number(meta->year) + " · " + std::to_string(meta->second) +
                        " s · " + std::to_string(meta->regions) + " regions</p><p class=\"quiet\">" +
                        escape(meta->savedAt) + " · " + escape(meta->version) + "</p>";
                    if (recent) html += "<p class=\"gold\">Most recent</p>";
                } else html += row.error.empty() ? "<p class=\"quiet\">Empty slot</p>" :
                    "<p class=\"error\">" + escape(row.error) + "</p>";
                html += "</div>" + button("slot", std::to_string(index), label, "slot-action",
                    unavailable ? "" : label + " " + name + ".", unavailable) + "</div>";
            };
            for (const auto& row : shell_.list()) if (row.slot != Slot::autosave) appendSlot(row);
            html += "</div>";
            if (loading && shell_.list().front().metadata) appendSlot(shell_.list().front());
            if (saving) html += "<div id=\"shell-recovery\" class=\"shell-recovery\"></div>";
            html += statusMarkup;
            html += "</div><div class=\"slot-footer\">"
                "<div id=\"slot-scroll-cue\" class=\"quiet\">Scroll for more slots</div>" +
                button("back-slots", {}, "Back", "slot-action slot-back") + "</div>";
        }
        if (!game && !slotBook(screen)) html += statusMarkup;
        panel.SetInnerRML(html);
        panel.SetScrollTop(0);
        if (game) {
            if (pauseFocus_) pauseFocus_->Focus(keyboard);
            else if (keyboard) element("map").Focus(true);
            else document_->Focus(false);
            pauseFocus_.reset();
        }
        else {
            const char* focusTarget = slotBook(screen) ? "#slot-scroll" : "button";
            if (caseToolsChanged && !slotBook(screen))
                focusTarget = developerPane ? "[data-op=dev-back]" : "[data-op=dev-tools]";
            else if (screen == Screen::pause || screen == Screen::title) {
                if (previousScreen == Screen::newGame) focusTarget = "[data-op=start]";
                if (previousScreen == Screen::load) focusTarget = "[data-op=load]";
                if (previousScreen == Screen::save) focusTarget = "#save-game";
            } else if (screen == Screen::load && previousScreen == Screen::import) {
                focusTarget = "[data-op=import]";
            }
            if (auto* first = panel.QuerySelector(focusTarget)) first->Focus(keyboard);
        }
        markersDirty_ = true;
    }

    if (game) {
        if (!shell_.message().empty()) notify(shell_.message(), shell_.messageError());
    } else {
        auto& status = element("shell-status");
        if (screen == Screen::title && shell_.diagnosticsAvailable()) {
            if (auto* copy = panel.QuerySelector("[data-op=copy-diagnostics]")) disabled(*copy, shell_.copyingDiagnostics());
        }
        status.SetClass("error", shell_.messageError());
        status.SetInnerRML(escape(shell_.message()));
        show(status, !shell_.message().empty());
        if (screen == Screen::pause && !developerPane) {
            auto& reason = element("pause-reason");
            reason.SetInnerRML(escape(shell_.pauseReason()));
            show(reason, !shell_.pauseReason().empty());
#if WAFFLE_DEV_CASES
            if (shell_.disposableCase()) element("last-save").SetInnerRML("Disposable developer session");
            else
#endif
            element("last-save").SetInnerRML(shell_.lastSave() ?
                "Last saved " + escape(shell_.lastSave()->savedAt) + " · Live " +
                    std::to_string(shell_.lastSave()->second) + " s" : "This run has yet to be saved.");
        }
        if ((screen == Screen::pause || screen == Screen::save) && !developerPane) {
            auto& recovery = element("shell-recovery");
            const auto& error = shell_.saveFailure();
            const bool failed = !error.empty();
            if (error != recovery.GetAttribute<Rml::String>("data-save-error", "")) {
                recovery.SetAttribute("data-save-error", error);
                if (failed) {
                    recovery.SetInnerRML("<p>" + escape(error) + "</p><div class=\"shell-actions\">" +
                        button("retry-save", {}, "Retry save", "primary slot-action") +
                        (screen == Screen::save ? button("export", {}, "Export backup", "slot-action") : "") + "</div>");
                } else recovery.SetInnerRML("");
            }
            show(recovery, failed);
            if (failed) {
                if (shell_.message() == error) show(status, false);
            }
        }
        notify("");
    }
}

void View::refreshUtility(const Snapshot* snapshot)
{
    if (snapshot) {
        const auto totals = std::pair{snapshot->settlementCount, snapshot->souls};
        if (atlasTotals_ != totals) {
            const auto write = [&](const char* id, const std::string& value) {
                auto& node = element(id);
                if (auto* child = node.GetChild(0)) static_cast<Rml::ElementText*>(child)->SetText(value);
                else node.SetInnerRML(value);
            };
            if (!atlasTotals_ || atlasTotals_->first != totals.first)
                write("atlas-settlements", std::to_string(totals.first));
            if (!atlasTotals_ || atlasTotals_->second != totals.second)
                write("atlas-souls", number(totals.second));
            atlasTotals_ = totals;
        }
    }
    const bool failed = !shell_.saveFailure().empty();
    const bool saving = shell_.saving();
    const bool working = session_.busy() || graphWorking_ || (session_.previewing() && !session_.previewReady());
    const std::string_view label = failed ? "Save failed" : saving ? "Saving" : "Save & menu";
    const std::string_view savedAt = shell_.lastSave() ? shell_.lastSave()->savedAt : std::string_view{};
    const bool busy = working || saving;
    if (label != menuLabel_ || savedAt != menuSavedAt_ || busy != menuBusy_) {
        menuLabel_ = label;
        menuSavedAt_ = savedAt;
        menuBusy_ = busy;
        auto& menu = element("game-menu");
        const bool showTime = savedAt.size() > 15;
        menu.SetInnerRML("<span class=\"menu-label\">" + (busy ? cardIcon("hourglass") : "") + escape(label) + "</span>" +
            (showTime ? "<span class=\"save-time quiet\">Saved " + escape(savedAt.substr(11, 5)) + "</span>" : ""));
        menu.SetAttribute("aria-label", showTime ? std::string(label) + ". Last saved " + menuSavedAt_ : std::string(label));
        menu.SetAttribute("data-help", (showTime ? "Last saved " + escape(savedAt.substr(11, 5)) + ". " : "") +
            std::string("Pause here, manage saves and change device preferences."));
        menu.SetClass("has-save-time", showTime);
        menu.SetClass("save-error", failed);
        menu.SetClass("busy-save", busy);
    }
#if WAFFLE_DEV_CASES
    if (caseToolsOpen_) return;
    const bool disposable = shell_.disposableCase();
#else
    constexpr bool disposable = false;
#endif
    if (shell_.screen() == Screen::pause) {
        disabled(element("save-game"), disposable || session_.busy() || !session_.liveSnapshot());
        disabled(element("export-game"), session_.busy() || !session_.liveSnapshot());
        disabled(element("title-game"), session_.busy());
    }
}

void View::recoverDisplay(std::string reason)
{
    cancelInput();
    silenceTimeline();
    if (shell_.screen() == Screen::game && (dialog_ || shownOutcome_ || cardOverlayOpen() || helpPage_ != HelpPage::closed)) {
        session_.setPlayback(0);
        notify(reason + " Your place was preserved.");
    } else if (shell_.screen() == Screen::game || shell_.screen() == Screen::pause) {
        shell_.pause(std::move(reason));
    }
}

void View::syncShellVisibility()
{
    const bool game = shell_.screen() == Screen::game;
    const bool covered = !game || loadingVisible_;
    show(element("shell"), covered);
    element("shell-panel").SetProperty("display", game ? "none" : slotBook(shell_.screen()) ? "flex" : "block");
    show(element("opening"), game && loadingVisible_);
    // The renderer uploads prepared terrain through the map before the shell
    // reveals it. Keep the game geometry available behind the loading screen.
    show(element("play"), game);
    element("layout-frame").SetClass("shell-cover", covered);
    element("shell").SetClass("unfolding", game && loadingVisible_);
}

void View::drawShellGate()
{
    if (!shellGate_) {
        Rml::Vector2i size;
        shellGate_ = bridge_.LoadTexture(size, "/ui/folio-horizon.png");
    }
    const auto area = bounds("safe-content");
    bridge_.DrawTextureCover(*shellGate_, area);
    bridge_.DrawReadingShade(area);
}

void View::scrollSlotBook(float delta)
{
    if (!slotBook(shell_.screen())) return;
    auto& book = element("slot-scroll");
    book.SetScrollTop(book.GetScrollTop() + delta);
}

void View::refreshOpening()
{
    // Loading a save or a case can finish the forecast before the first
    // terrain bake. Only wait for work actually in flight on an Atlas start.
    // Other panels, later resizes and device restores keep their current view.
    const bool preparingAtlas = initialViewPending_ && showsAtlas() &&
        !terrainReady() && map_.pendingTerrain_.valid();
    const bool load = session_.opening() || shell_.openingFailed() || !session_.displayed() || preparingAtlas;
    if (!load) initialViewPending_ = false;
    if (load != loadingVisible_) {
        loadingVisible_ = load;
        syncShellVisibility();
        if (load && shell_.screen() == Screen::game) element("opening-cancel").Focus(false);
    }
    if (load) {
        const bool failed = shell_.openingFailed();
        const auto title = shell_.cancellingOpening() ? "Closing the opening forecast" :
            failed ? "Could not open the run" : !session_.liveSnapshot() ? "Opening the chronicle" :
            session_.opening() ? "Reading your fate" : "Preparing the atlas";
        element("opening").SetClass("mapping", preparingAtlas && !session_.opening() &&
            !failed && !shell_.cancellingOpening() && session_.displayed());
        auto& heading = element("loading-title");
        if (heading.GetInnerRML() != title) heading.SetInnerRML(title);
        auto& retry = element("opening-retry");
        if (failed != loadingFailed_) show(retry, failed);
        disabled(element("opening-cancel"), shell_.cancellingOpening());
        loadingFailed_ = failed;
    }
    if (load || !shell_.guidedOpening() || toured_ || shell_.screen() != Screen::game) return;
    if (!openingTour_) {
        openingGoal_ = session_.chart().through;
        if (!openingGoal_) return;
        openingTour_ = true;
        document_->SetClass("opening-tour-active", true);
        show(element("opening-tour"), true);
        element("opening-skip").Focus(false);
    }
    if (reduced_ || openingElapsed_ >= 5.) finishOpeningTour();
    else if (!session_.requested() || session_.previewReady()) {
        const auto start = session_.liveSnapshot()->second;
        const auto target = start + static_cast<Second>((*openingGoal_ - start) * openingElapsed_ / 5.);
        session_.scrub(target);
    }
}

void View::finishOpeningTour()
{
    if (!openingTour_) return;
    const auto goal = *openingGoal_;
    session_.scrub(goal);
    focusSecond(goal);
    openingTour_ = false;
    toured_ = true;
    document_->SetClass("opening-tour-active", false);
    markersDirty_ = true;
    show(element("opening-tour"), false);
    element("live").Focus(false);
}

namespace {
struct GraphicSetting { const char* id; const char* label; bool MapGraphics::*value; };
constexpr GraphicSetting graphicSettings[]{
    {"graphics-fog", "Fog", &MapGraphics::fog},
    {"graphics-clouds", "Clouds", &MapGraphics::clouds},
    {"graphics-shadows", "Cloud shadows", &MapGraphics::shadows},
    {"graphics-wisps", "Wisps", &MapGraphics::wisps},
    {"graphics-water", "Water animation", &MapGraphics::water},
};

void updateToggle(Rml::Element& control, std::string_view label, bool active)
{
    control.SetClass("on", active);
    control.SetAttribute("aria-pressed", active ? "true" : "false");
    control.SetInnerRML(escape(label));
}
}

void View::refreshPreferences()
{
    const auto& prefs = shell_.preferences();
    graphics_ = {prefs.fog, prefs.clouds, prefs.shadows, prefs.wisps, prefs.water};
    reduced_ = prefs.reducedMotion;
    updatePreferenceControls();
}

void View::updatePreferenceControls()
{
    document_->SetClass("reduce-motion", reduced_);
    auto& motion = element("motion");
    updateToggle(motion, reduced_ ? "Motion Reduced" : "Motion On", reduced_);
    motion.SetAttribute("data-help", reduced_ ? "Restore camera, interface and map motion." :
        "Reduce camera, interface and map motion.");
    for (const auto& setting : graphicSettings) {
        const bool enabled = graphics_.*setting.value;
        updateToggle(element(setting.id), std::string(setting.label) + (enabled ? " On" : " Off"), enabled);
    }
}

void View::toggleGraphic(std::string_view op)
{
    const auto setting = std::ranges::find(graphicSettings, op, &GraphicSetting::id);
    if (setting == std::end(graphicSettings)) return;
    auto& value = graphics_.*setting->value;
    value = !value;
    persistPreferences();
}

void View::persistPreferences()
{
    shell_.savePreferences({reduced_, graphics_.fog, graphics_.clouds, graphics_.shadows, graphics_.wisps, graphics_.water});
    updatePreferenceControls();
}

void View::closeHelp()
{
    if (helpPage_ == HelpPage::closed) return;
    helpPage_ = HelpPage::closed;
    show(element("help-overlay"), false);
    if (helpOpener_) helpOpener_->Focus(true);
    helpOpener_.reset();
}

void View::activateHelp(std::string_view op, Rml::Element& control)
{
    if (op == "help-close") {
        closeHelp();
        return;
    }
    if (helpPage_ == HelpPage::closed) {
        helpOpener_ = control.GetObserverPtr();
        helpFromGlossary_ = op == "help-glossary";
        helpTitle_.clear();
        helpBody_.clear();
        helpGlossaryScroll_ = 0;
        auto& layer = element("help-overlay");
        layer.SetClass("card-linked", inspectedCard_.has_value());
        if (inspectedCard_) {
            const auto frame = bounds("layout-frame");
            const auto card = bounds("card-window");
            layer.SetClass("definition-left", card.x + card.w * .5f > frame.x + frame.w * .5f);
        }
        show(layer, true);
    }
    if (op == "help-pin") {
        helpTitle_ = control.GetAttribute<Rml::String>("data-id", "Help");
        helpBody_ = control.GetAttribute<Rml::String>("data-help", "");
        if (inspectedCard_) helpBody_ = inspectedCard_->rule.empty() ? helpBody_ : inspectedCard_->rule;
        helpPage_ = HelpPage::topic;
    } else if (op == "help-term") {
        if (helpPage_ == HelpPage::glossary) helpGlossaryScroll_ = element("help-pin-scroll").GetScrollTop();
        helpTerm_ = control.GetAttribute<Rml::String>("data-id", "");
        helpPage_ = HelpPage::term;
    } else if (op == "help-glossary") helpPage_ = HelpPage::glossary;
    else if (op == "help-back") {
        if (helpPage_ == HelpPage::term && (helpFromGlossary_ || !helpTitle_.empty()))
            helpPage_ = HelpPage::glossary;
        else if (!helpTitle_.empty()) helpPage_ = HelpPage::topic;
        else {
            closeHelp();
            return;
        }
    }
    renderHelpPage();
    element("help-pin-scroll").SetScrollTop(helpPage_ == HelpPage::glossary && op == "help-back" ? helpGlossaryScroll_ : 0);
    element("help-pin-close").Focus(true);
}

void View::renderHelpPage()
{
    auto& title = element("help-pin-title");
    auto& body = element("help-pin-scroll");
    if (helpPage_ == HelpPage::topic) {
        title.SetInnerRML(escape(helpTitle_));
        const auto* opener = helpOpener_.get();
        if (opener && opener->HasAttribute("data-unlock") && life_.shop && life_.shop->stage) {
            const auto* step = practiceUnlock(opener->GetAttribute<unsigned>("data-unlock", 0));
            const auto* world = session_.displayed();
            if (step && world) {
                const auto site = std::ranges::find(world->regions, life_.region, &Region::id);
                const auto painting = site != world->regions.end() ? landscape(*site, step->rank) : "";
                body.SetInnerRML("<div class=\"unlock-guide\"><div class=\"growth-region\">" + painting +
                    "</div><div class=\"growth-proof\">" + tierGuide(*step) +
                    "<p class=\"growth-instruction\">" + escape(life_.shop->stage->destination()) +
                    "</p></div></div>");
                return;
            }
        }
        body.SetInnerRML("<p>" + escape(helpCopy(helpTitle_, helpBody_)) + "</p>" + button("help-glossary", {}, "Effect glossary"));
    } else if (helpPage_ == HelpPage::glossary) {
        title.SetInnerRML("Effect glossary");
        body.SetInnerRML((helpTitle_.empty() ? "" : button("help-back", {}, "‹ " + helpTitle_)) + cardGlossary());
    } else {
        title.SetInnerRML(escape(helpTerm_));
        body.SetInnerRML(button("help-back", {}, helpFromGlossary_ || !helpTitle_.empty() ? "‹ Glossary" :
            inspectedCard_ ? "‹ Card" : "Back") + cardGlossary(helpTerm_));
    }
}

}
