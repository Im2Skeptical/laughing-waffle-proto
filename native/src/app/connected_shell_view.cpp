#include "connected_view.hpp"
#include "game_build_info.hpp"
#include "sdl_rml_renderer.hpp"
#include "connected_markup.hpp"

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
        settlementTab_ = SettlementTab::overview;
        building_.reset();
        settlementDirty_ = true;
        pauseFocus_.reset();
        openingTour_ = toured_ = false;
        openingElapsed_ = 0.;
        openingGoal_.reset();
        show(element("opening-tour"), false);
        setOpeningGuide(false);
        notify("");
    }

    const auto screen = shell_.screen();
    const bool game = screen == Screen::game;
    const bool inRun = game || screen == Screen::pause || screen == Screen::save;
    auto& overlay = element("shell");
    auto& panel = element("shell-panel");
    if (shownScreen_ != screen) {
        if (screen == Screen::pause && shownScreen_ == Screen::game && context_.GetFocusElement())
            pauseFocus_ = context_.GetFocusElement()->GetObserverPtr();
        if (!inRun) {
            if (graphicsOpen_) showGraphics(false);
            showMoonReference(false);
            showSeriesHelp({});
            if (shownScreen_ == Screen::game || shownScreen_ == Screen::pause || shownScreen_ == Screen::save)
                Rml::ReleaseTextures(&bridge_);
        }
        if (shownScreen_ == Screen::title) Rml::ReleaseTexture("connected-title", &bridge_);
        if (dialogClosedAt_) {
            show(element("reform-dialog"), false);
            dialogClosedAt_ = 0;
        }
        hoverSecond_.reset();
        hoveredRegion_.clear();
        refreshMapCursor();
        shownScreen_ = screen;
        show(overlay, !game);
        show(element("play"), inRun);
        overlay.SetClass("over-game", inRun);
        panel.SetClass("front-door", screen == Screen::title);
        panel.SetClass("pause-menu", screen == Screen::pause);
        panel.SetClass("slot-book", screen == Screen::load || screen == Screen::save || screen == Screen::import);
        panel.SetClass("panel", !game);
        const auto* focus = context_.GetFocusElement();
        const bool keyboard = focus && focus != document_ && focus->IsPseudoClassSet("focus-visible");

        std::string html;
        if (screen == Screen::title) {
            html = "<div class=\"title-mural\"><div class=\"mural-border\"></div></div>"
                "<div class=\"title-menu enter\"><h1>Laughing Waffle</h1>"
                "<p class=\"title-motto\">The empire fell. What will you build?</p>"
                "<div class=\"title-rule\"></div>";

            if (const auto latest = shell_.latest()) {
                const auto& meta = *shell_.list().at(static_cast<std::size_t>(*latest)).metadata;
                html += button("continue", {}, "Continue", "primary menu-choice", "Resume the most recent save.");
                html += "<p class=\"continue-note quiet\">" + std::string(*latest == Slot::autosave ? "Autosave" :
                    "Slot " + std::to_string(static_cast<int>(*latest))) + " · Year " + number(meta.year) +
                    " · " + std::to_string(meta.second) + " s</p>";
            } else {
                html += button("continue", {}, "Continue", "menu-choice", {}, true);
                html += "<p class=\"continue-note quiet\">No saved run yet</p>";
            }
            html += "<div class=\"seed-row\"><label for=\"seed\">World seed</label>"
                "<input id=\"seed\" type=\"text\" maxlength=\"10\" placeholder=\"Random\" "
                "data-help=\"Leave blank to start with a random world seed.\" value=\"" +
                escape(shell_.seedInput()) + "\" /></div><div class=\"shell-actions\">";
            html += button("start", {}, "New Game", shell_.latest() ? "menu-choice" : "primary menu-choice",
                        "Start a new world with the seed above.") +
                button("load", {}, "Load", "menu-choice", "Browse Autosave and the manual slots.") + "</div>"
                "<p class=\"title-build quiet\" title=\"" + buildCommit + "\">v" + gameVersion +
                " · " + shortBuildCommit + "</p>";
            if (shell_.diagnosticsAvailable()) {
                html += "<div class=\"shell-actions diagnostics-actions\">" + button("copy-diagnostics", {}, "Copy diagnostics", "slot-action");
#if defined(_WIN32)
                html += button("open-diagnostics", {}, "Open diagnostics folder", "slot-action");
#endif
                html += "</div><p class=\"continue-note quiet\">ZIP includes logs, crash reports and device preferences.</p>";
            }
            html += "<p id=\"shell-status\" class=\"toast\" role=\"status\"></p></div>";
        } else if (screen == Screen::pause) {
            html = "<div class=\"slot-page enter\"><div class=\"slot-head\"><h2>Paused</h2>" +
                button("resume", {}, "Continue", "slot-action primary") + "</div>"
                "<p id=\"pause-reason\" class=\"gold\"></p><p id=\"last-save\" class=\"quiet\"></p>"
                "<div class=\"shell-actions\">"
                "<button id=\"save-game\" class=\"button\" data-op=\"save\">Save to slot</button>"
                "<button id=\"export-game\" class=\"button\" data-op=\"export\">Export backup</button>"
                "<button id=\"title-game\" class=\"button\" data-op=\"title\">Title screen</button></div>"
                "<div id=\"shell-recovery\" class=\"shell-recovery\"></div>"
                "<h3>Field guide</h3><div class=\"shell-actions\">" +
                button("opening-founder", {}, "Founder introduction") +
                button("opening-moon", {}, "Moon reference") + button("help-glossary", {}, "Effect glossary") +
                "</div><p id=\"shell-status\" class=\"toast\" role=\"status\"></p></div>";
        } else if (!game) {
            const bool saving = screen == Screen::save;
            const bool importing = screen == Screen::import;
            html = "<div class=\"slot-page enter\"><div class=\"slot-head\"><h2>" +
                std::string(saving ? "Save Game" : importing ? "Import to a slot" : "Load Game") + "</h2>"
                "<div class=\"shell-actions\">" +
                (screen == Screen::load ? button("import", {}, "Import save", "slot-action") : "") +
                button("back-slots", {}, "Back", "slot-action") + "</div></div><div class=\"slot-list\">";
            for (const auto& row : shell_.list()) {
                const auto index = static_cast<int>(row.slot);
                if ((saving || importing) && row.slot == Slot::autosave) continue;
                const auto name = index ? "Slot " + std::to_string(index) : "Autosave";
                const bool unavailable = screen == Screen::load && !row.metadata;
                const bool recent = screen == Screen::load && shell_.latest() == row.slot;
                const std::string label = screen == Screen::load ? "Load" : row.metadata || !row.error.empty() ?
                    "Replace" : importing ? "Import" : "Save";
                html += "<div class=\"slot " + std::string(recent ? "latest-slot" : "") +
                    "\"><div class=\"slot-info\"><div class=\"slot-name\">" + name +
                    (recent ? " <span class=\"quiet gold\">· Most recent</span>" : "") + "</div>";
                if (const auto& meta = row.metadata) {
                    html += "<p class=\"quiet\">Year " + number(meta->year) + " · " + std::to_string(meta->second) +
                        " s · " + std::to_string(meta->regions) + " regions</p><p class=\"quiet\">" +
                        escape(meta->savedAt) + " · " + escape(meta->version) + "</p>";
                } else html += row.error.empty() ? "<p class=\"quiet\">Empty</p>" :
                    "<p class=\"error\">" + escape(row.error) + "</p>";
                html += "</div>" + button("slot", std::to_string(index), label, "slot-action",
                    unavailable ? "" : label + " " + name + ".", unavailable) + "</div>";
            }
            html += "</div>";
            if (saving) html += "<div id=\"shell-recovery\" class=\"shell-recovery\"></div>";
            html += "<p id=\"shell-status\" class=\"toast\" role=\"status\"></p></div>";
        }
        panel.SetInnerRML(html);
        panel.SetScrollTop(0);
        if (game) {
            if (pauseFocus_) pauseFocus_->Focus(keyboard);
            else if (keyboard) element("map").Focus(true);
            else document_->Focus(false);
            pauseFocus_.reset();
        }
        else if (auto* first = panel.QuerySelector(screen == Screen::title ?
            (shell_.latest() ? "[data-op=continue]" : "[data-op=start]") : ".slot-head button"))
            first->Focus(keyboard);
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
        if (screen == Screen::pause) {
            auto& reason = element("pause-reason");
            reason.SetInnerRML(escape(shell_.pauseReason()));
            show(reason, !shell_.pauseReason().empty());
            element("last-save").SetInnerRML(shell_.lastSave() ?
                "Last saved " + escape(shell_.lastSave()->savedAt) + " · Live " +
                    std::to_string(shell_.lastSave()->second) + " s" : "This run has yet to be saved.");
        }
        if (screen == Screen::pause || screen == Screen::save) {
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
        menu.SetInnerRML((busy ? cardIcon("hourglass") : "") + escape(label) +
            (showTime ? "<span class=\"save-time quiet\">Saved " + escape(savedAt.substr(11, 5)) + "</span>" : ""));
        menu.SetAttribute("aria-label", showTime ? std::string(label) + ". Last saved " + menuSavedAt_ : std::string(label));
        menu.SetClass("has-save-time", showTime);
        menu.SetClass("save-error", failed);
        menu.SetClass("busy-save", busy);
    }
    if (shell_.screen() == Screen::pause) {
        disabled(element("save-game"), session_.busy() || !session_.liveSnapshot());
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

void View::setOpeningGuide(bool visible)
{
    openingGuide_ = visible;
    show(element("opening-guide"), visible);
}

void View::refreshOpening()
{
    const bool preparingAtlas = shell_.guidedOpening() && !toured_ && !terrainReady();
    const bool load = session_.opening() || shell_.openingFailed() || !session_.displayed() || preparingAtlas;
    if (load != loadingVisible_) {
        show(element("opening"), load);
        if (!load) map_.reveal(now_);
        loadingVisible_ = load;
    }
    if (load) {
        const bool failed = shell_.openingFailed();
        const auto title = shell_.cancellingOpening() ? "Closing the opening forecast" :
            failed ? "Could not open the run" : !session_.liveSnapshot() ? "Preparing the world" :
            session_.opening() ? "Foreseeing your civilization" : "Preparing the atlas";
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
    show(element("opening-tour"), false);
    setOpeningGuide(true);
    element("opening-founder").Focus(false);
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
