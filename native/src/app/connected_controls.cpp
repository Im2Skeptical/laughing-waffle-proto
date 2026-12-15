#include "connected_view.hpp"
#if defined(__ANDROID__) && WAFFLE_DEV_CASES
#include "connected_android_cases.hpp"
#endif
#include "connected_layout.hpp"
#if WAFFLE_DEVELOPMENT
#include "connected_dev.hpp"
#endif

#include <RmlUi/Core/StringUtilities.h>
#include <RmlUi/Core/Elements/ElementFormControl.h>
#include <algorithm>
#include <cmath>
#include <utility>

namespace waffle::connected {
namespace {

bool contains(SDL_FRect rect, SDL_FPoint point)
{
    return SDL_PointInRectFloat(&point, &rect);
}

void show(Rml::Element& element, bool visible)
{
    element.SetProperty("display", visible ? "block" : "none");
}

bool isControl(Rml::Element* element)
{
    return element && element->HasAttribute("data-op") && !element->HasAttribute("disabled") &&
        !element->IsClassSet("disabled");
}

constexpr Uint64 helpDelay = 450;

}

void View::notify(std::string text, bool error)
{
    if (text == notice_ && error == noticeError_) return;
    notice_ = std::move(text);
    noticeError_ = error;
    noticeUntil_ = SDL_GetTicks() + 3000;
    auto& node = element("notice");
    node.SetClass("error", error);
    node.SetClass("success", !error);
    node.SetInnerRML(Rml::StringUtilities::EncodeRml(notice_));
    show(node, !notice_.empty());
}

void View::refreshHelp()
{
    if (helpPage_ != HelpPage::closed && currentHelp_.empty() && !pointerDown_) return;
    bool focusHelp = false;
    bool crestHelp = false;
    std::optional<SDL_FPoint> crestAnchor;
    auto* target = context_.GetHoverElement();
    auto* focus = context_.GetFocusElement();
    if (keyboardHelp_ && !pointerDown_ && focus && focus->IsPseudoClassSet("focus-visible")) {
        target = focus;
        focusHelp = true;
    }
    std::string text;
    if (touch_ && pointerDown_ && !moved_ &&
        (drag_ != Drag::graph || (graphPin_ && (eventAt(pressed_) || lifeEventAt(pressed_)))) &&
        now_ - pressedAt_ >= helpDelay)
        longPress_ = true;
    const bool pointerHelp = longPress_ || (!touch_ && !pointerDown_ && now_ - hoveredAt_ >= helpDelay);
    const bool showHelp = helpPage_ == HelpPage::closed && !openingTour_ && !glanceOpen_ &&
        (drag_ == Drag::none || !moved_) && (focusHelp || pointerHelp);
    if (showHelp && drag_ != Drag::graph && !overGraphInspector(pointer_) &&
        (!lifeOpen_ || lifeAtlas_) && !dialog_ && shell_.screen() == Screen::game) {
        const auto position = longPress_ ? pressed_ : pointer_;
        const auto* crest = pointerHelp && !hoveredRegion_.empty() ? crests_.hit(position) : nullptr;
        if (crest) focusHelp = false;
        else if (focusHelp && focus == &element("map")) crest = crests_.focus();
        if (crest && session_.displayed()) {
            text = crests_.help(*session_.displayed(), *crest);
            crestHelp = !text.empty();
            if (focusHelp) crestAnchor = SDL_FPoint{crest->box.x + crest->box.w, crest->box.y + crest->box.h / 2};
        }
    }
    if (!crestHelp && showHelp && drag_ != Drag::graph && currentReadout_.empty()) {
        while (target && !target->HasAttribute("data-help")) target = target->GetParentNode();
        if (target) text = target->HasAttribute("data-card") ? "card:" + target->GetAttribute<Rml::String>("data-card", "") :
            target->GetAttribute<Rml::String>("data-help", "");
        // The Crossroads reading already supplies the targeting instruction.
        if (target == &element("map") && lifeModal_ == "world" && !focusHelp) text.clear();
        else if (target == &element("map") && !focusHelp && !hoveredRegion_.empty() && session_.displayed()) {
            const auto& regions = session_.displayed()->regions;
            const auto region = std::ranges::find(regions, hoveredRegion_, &Region::id);
            if (region != regions.end()) {
                constexpr std::array labels{"Your holding", "Crown holding", "Unheld", "Creep"};
                text = region->name;
                if (!region->settlement.empty() && region->settlement != region->name) text += " · " + region->settlement;
                text += " · ";
                text += labels[static_cast<std::size_t>(region->holder)];
                if (region->hasSite) text += " · " + std::to_string(std::llround(region->population)) + " residents";
                if (region->stage) text += " · " + region->stage->destination();
            }
        }
    }
    auto& node = element("help");
    if (node.IsClassSet("crest-help") != crestHelp) node.SetClass("crest-help", crestHelp);
    const bool relicHelp = target && target->IsClassSet("relic-row") && !text.empty();
    if (node.IsClassSet("relic-help") != relicHelp) node.SetClass("relic-help", relicHelp);
    const bool cardHelp = text.starts_with("card:");
    const auto counters = cardHelp && target ? target->GetAttribute<Rml::String>("data-counters", "") : "";
    if (currentHelp_ != text || node.GetAttribute<Rml::String>("data-counters", "") != counters) {
        node.SetAttribute("data-counters", counters);
        currentHelp_ = text;
        node.SetClass("card-quick", cardHelp);
        node.SetClass("with-counters", !counters.empty());
        node.RemoveProperty("font-size");
        auto markup = cardHelp ? cardQuickRead(std::string_view(text).substr(5)) : Rml::StringUtilities::EncodeRml(text);
        if (relicHelp) {
            for (auto line = markup.find('\n'); line != std::string::npos; line = markup.find('\n', line + 5))
                markup.replace(line, 1, "<br/>");
        }
        if (cardHelp && markup.empty()) {
            // A card without a rules reading keeps its plain help line.
            node.SetClass("card-quick", false);
            markup = target ? Rml::StringUtilities::EncodeRml(target->GetAttribute<Rml::String>("data-help", "")) : "";
        }
        if (!counters.empty()) markup += "<p class=\"rr-counters\">" + Rml::StringUtilities::EncodeRml(counters) + "</p>";
        node.SetInnerRML(markup);
        show(node, !text.empty());
    }
    if (!text.empty()) {
        const auto safe = bounds("layout-frame");
        const auto op = target ? target->GetAttribute<Rml::String>("data-op", "") : "";
        const bool settlementHint = op == "settlement-practice" || op == "settlement-building" ||
            op == "settlement-stock" || op == "settlement-measure";
        const bool cardQuick = relicHelp || (target && target->HasAttribute("data-card-quick"));
        const auto at = crestAnchor ? Rml::Vector2f(crestAnchor->x, crestAnchor->y) :
            (focusHelp || cardQuick) && target ? target->GetAbsoluteOffset(Rml::BoxArea::Border) : Rml::Vector2f(pointer_.x, pointer_.y);
        const auto width = cardHelp ? (counters.empty() ? 340.f : 296.f) * density_ :
            (crestHelp || relicHelp ? 330.f : 254.f) * density_;
        const auto origin = at.x - safe.x;
        auto left = origin + 8.f;
        if (cardQuick) {
            const auto right = origin + target->GetBox().GetSize(Rml::BoxArea::Border).x;
            left = safe.w - right >= origin ? right + 5.f : origin - width - 5.f;
        }
        auto x = std::clamp(left, 3.f, std::max(3.f, safe.w - width));
        const auto height = std::max(node.GetBox().GetSize(Rml::BoxArea::Border).y, 45.f * density_);
        auto y = at.y - safe.y + (cardQuick ? 0.f : focusHelp ? -40.f : 16.f);
        if (cardHelp) {
            // Keep long quick reads on screen, including installed cards.
            const auto room = safe.h - 6.f * density_;
            if (height > room) {
                const auto size = node.GetComputedValues().font_size();
                node.SetProperty(Rml::PropertyId::FontSize, Rml::Property(size * room / height * .98f, Rml::Unit::PX));
            }
        }
        if (settlementHint) {
            const auto box = bounds(*target);
            const auto right = box.x + box.w - safe.x + 5.f;
            // Open toward the nearer edge if there is space. This keeps the
            // other installed cards visible when reading an outer slot.
            const auto leftSpace = box.x - safe.x;
            const auto gap = 6.f * density_;
            const bool useLeft = leftSpace >= width + gap && (leftSpace < safe.w / 2 || right + width > safe.w);
            x = useLeft ? leftSpace - width - gap : std::min(right, safe.w - width);
            y = std::min(box.y - safe.y, safe.h * .765f - height);
        } else if (crestHelp) y = std::min(y, safe.h - 140.f * density_);
        else if (cardHelp || relicHelp) {
            y = std::clamp(y, 3.f, std::max(3.f, safe.h - height - 3.f));
        }
        else if (contains(bounds("timegraph"), {at.x, at.y}))
            y = bounds("timegraph").y - safe.y - height - 5.f;
        else if (y > safe.h - 55.f * density_) y = at.y - safe.y - 45.f;
        if (!notice_.empty()) {
            const auto notice = bounds("notice");
            const SDL_FRect help{x + safe.x, y + safe.y, width, height};
            if (SDL_HasRectIntersectionFloat(&help, &notice)) y = notice.y - safe.y - height - 5.f;
        }
        const Rml::Vector2i position{static_cast<int>(x), static_cast<int>(std::max(3.f, y))};
        if (helpPosition_.x != position.x)
            node.SetProperty(Rml::PropertyId::Left, Rml::Property(static_cast<float>(position.x), Rml::Unit::PX));
        if (helpPosition_.y != position.y)
            node.SetProperty(Rml::PropertyId::Top, Rml::Property(static_cast<float>(position.y), Rml::Unit::PX));
        helpPosition_ = position;
    }
}

void View::selectRegion(std::string region)
{
    if (region == selection_.region) return;
    selection_.select(std::move(region));
}

void View::frameSelectedRegion(const Snapshot& snapshot)
{
    const auto* site = selection_.selected(&snapshot);
    if (!site) return;
    const auto i = static_cast<std::size_t>(site - snapshot.regions.data());
    const auto& selected = session_.shapes()[i];
    double radius = 0, north = 1, south = 0;
    const auto measure = [&](const RegionShape& shape) {
        for (const auto& point : shape.outline) {
            radius = std::max(radius, std::abs(point[0] - selected.label[0]));
            north = std::min(north, point[1]);
            south = std::max(south, point[1]);
        }
    };
    const auto& shapes = session_.shapes();
    measure(selected);
    for (const auto& [from, to] : snapshot.roads) {
        const auto other = from == i ? to : to == i ? from : snapshot.regions.size();
        if (other < snapshot.regions.size() && snapshot.regions[other].holder == Holder::player &&
            snapshot.regions[other].detailed)
            measure(shapes[other]);
    }
    const auto zoom = std::clamp(std::min(.36 / std::max(.01, 2 * radius * .94),
        .67 / std::max(.01, (south - north) * .84)), 1.03, 2.5);
    map_.focus(selected.label, static_cast<float>(zoom), layout::regionalReadingOffset);
}

void View::navigateMap(SDL_Keycode key)
{
    const auto* snapshot = session_.displayed();
    if (!snapshot || session_.opening()) return;
    const auto selected = std::ranges::find(snapshot->regions, selection_.region, &Region::id);
    if (selected == snapshot->regions.end()) {
        selectRegion(snapshot->capital);
        return;
    }
    const auto& shapes = session_.shapes();
    const auto& origin = shapes[static_cast<std::size_t>(selected - snapshot->regions.begin())].label;
    double best = 2;
    for (std::size_t i = 0; i < shapes.size(); ++i) {
        const auto dx = shapes[i].label[0] - origin[0];
        const auto dy = shapes[i].label[1] - origin[1];
        const bool horizontal = key == SDLK_LEFT || key == SDLK_RIGHT;
        const auto forward = (horizontal ? dx : dy) * (key == SDLK_LEFT || key == SDLK_UP ? -1 : 1);
        const auto distance = std::hypot(dx, dy) + 1.6 * std::abs(horizontal ? dy : dx);
        if (forward > .01 && distance < best) {
            best = distance;
            selectRegion(snapshot->regions[i].id);
        }
    }
}

void View::confirm(Confirmation action, std::string_view title, std::string_view copy,
                   std::string_view detail, std::string_view label)
{
    confirmation_ = action;
    element("dialog-title").SetInnerRML(Rml::StringUtilities::EncodeRml(std::string(title)));
    element("dialog-copy").SetInnerRML(Rml::StringUtilities::EncodeRml(std::string(copy)));
    auto& cost = element("dialog-cost");
    cost.SetInnerRML(Rml::StringUtilities::EncodeRml(std::string(detail)));
    show(cost, !detail.empty());
    element("dialog-confirm").SetInnerRML(Rml::StringUtilities::EncodeRml(std::string(label)));
    auto* focus = context_.GetFocusElement();
    dialogOpener_ = focus ? focus->GetObserverPtr() : Rml::ObserverPtr<Rml::Element>{};
    const bool keyboard = focus && focus->IsPseudoClassSet("focus-visible");
    auto& dialog = element("reform-dialog");
    dialog.SetClass("life-confirmation", action == Confirmation::life);
    dialog.SetClass("path-confirmation", false);
    dialog.SetClass("leave", false);
    dialog.SetClass("enter", true);
    show(element("modal-dimmer"), true);
    show(dialog, true);
    dialog_ = true;
    dialogClosedAt_ = 0;
    element("dialog-back").Focus(keyboard);
}

void View::closeConfirmation()
{
    if (!dialog_) return;
    const auto* focus = context_.GetFocusElement();
    const bool keyboard = focus && focus->IsPseudoClassSet("focus-visible");
    dialog_ = false;
    show(element("modal-dimmer"), false);
    auto& dialog = element("reform-dialog");
    dialog.SetClass("enter", false);
    dialog.SetClass("leave", true);
    if (reduced_) show(dialog, false);
    else dialogClosedAt_ = SDL_GetTicks();
    if (auto* opener = dialogOpener_.get()) opener->Focus(keyboard);
    dialogOpener_.reset();
}

void View::returnToTitle()
{
    if (session_.busy()) return;
    if (shell_.hasUnsavedProgress() || selection_.destination) {
        confirm(Confirmation::title, "Return to title?",
            "Your current run will be saved before returning.",
            selection_.destination ? "The staged Reform will be cleared." : "", "Autosave and return");
    } else shell_.returnToTitle();
}

void View::returnLive()
{
    if (outcomeProjected_) {
        auto& present = element("live");
        const bool keyboard = present.IsPseudoClassSet("focus-visible") ||
            element("outcome-return").IsPseudoClassSet("focus-visible");
        hideRunOutcome();
        present.Focus(keyboard);
    }
    if (const auto* live = session_.liveSnapshot()) focusSecond(live->second);
    hoverSecond_.reset();
    graphPin_.reset();
    if (!session_.previewing()) return;
    selection_.destination.reset();
    session_.live();
    // The persistent Present control and time state acknowledge the return.
}

bool View::back()
{
    if (pointerDown_) {
        if (drag_ == Drag::graph) returnLive();
        cancelInput();
    } else if (dialog_) {
        shell_.cancelOverwrite();
        closeConfirmation();
    } else if (helpPage_ != HelpPage::closed) {
        if (inspectedCard_) activateHelp("help-back", element("help-pin-close"));
        else closeHelp();
    }
#if WAFFLE_DEV_CASES
    else if (caseToolsOpen_) showCaseTools(false);
#endif
    else if (shell_.screen() == Screen::pause) shell_.resume();
    else if (slotBook(shell_.screen()))
        shell_.backFromSlots();
    else if (shell_.screen() == Screen::game && loadingVisible_) shell_.cancelOpening();
    else if (openingTour_) shell_.pause();
    else if (backCards()) return true;
    else if (realmOpen_) showRealmBoard(false);
    else if (settlementReadingOpen_) closeSettlementReading();
    else if (shownOutcome_) hideRunOutcome(true);
    else if (moonReport_) showMoonReference(false);
    else if (seriesHelp_) showSeriesHelp({});
    else if (chaosOpen_) showComingDark(false);
    else if (graphicsOpen_) showGraphics(false);
    else if (shell_.screen() == Screen::title) return false;
    else if (noticeError_) notify("");
    else if (session_.previewing()) returnLive();
    else if (lifeOpen_) {
        const auto* recap = session_.lifeResolution();
        if (recap && recap->ready && dismissedLifeRecap_ != session_.generation() && !session_.previewing())
            continueLife();
        else if (prestigeLedger_ || !inspectedHeirloom_.empty()) activateLife("life-close-inspection", {});
        else if (life_.choosingFounder && (candidateAtlas_ || founderDossier_)) activateLife("life-candidate-back", {});
        else if (shopOpen_) activateLife("life-route", {});
        else if (lifeModal_ == "decision" && (relicEquipSlot_ || relicDestination_)) activateLife("life-relic-back", {});
        else if (lifeModal_ == "decision" && lifeReadingChoice_) activateLife("life-close-choice-reading", {});
        else if (!lifeModal_.empty()) activateLife("life-tableau-close", {});
        else setLifeOpen(false);
    }
    else if (backSettlement()) return true;
    else if (!selection_.region.empty()) {
        activateLife("life-atlas", {});
    } else shell_.pause();
    return true;
}

bool View::key(SDL_Event event)
{
    const auto key = event.key.key;
    const bool down = event.type == SDL_EVENT_KEY_DOWN;
    if (down) keyboardHelp_ = true;
#if WAFFLE_DEVELOPMENT
    if (key == SDLK_F5 || key == SDLK_F8) {
        if (down && !event.key.repeat) {
            if (key == SDLK_F5) development_->reloadRequested = true;
            else development_->overlay = !development_->overlay;
        }
        return true;
    }
#endif
    auto* focus = context_.GetFocusElement();
    if ((key == SDLK_ESCAPE || key == SDLK_AC_BACK) && down) return event.key.repeat || back();
    if (key == SDLK_TAB && down) {
        if (dialog_) {
            auto& other = element(focus == &element("dialog-back") ? "dialog-confirm" : "dialog-back");
            other.Focus(true);
        } else if (realmOpen_) {
            element("realm-close").Focus(true);
        } else if (helpPage_ != HelpPage::closed || cardOverlayOpen() || settlementReadingOpen_ ||
            shopOpen_ || (shell_.screen() == Screen::game && (!lifeModal_.empty() || choosingVassal()))) {
            Rml::ElementList controls;
            const bool lifeTableau = helpPage_ == HelpPage::closed && !cardOverlayOpen() &&
                !settlementReadingOpen_ && !shopOpen_ && (!lifeModal_.empty() || choosingVassal());
            element(helpPage_ != HelpPage::closed ? "help-pin-panel" :
                glanceOpen_ ? "card-glance" : inspectedCard_ ? "card-window" : libraryOpen_ ? "research-library" :
                settlementReadingOpen_ ? "settlement-reading" : shopOpen_ ? "shop-decision" :
                lifeModal_.empty() ? "life-candidate-rail" : "life-tableau")
                .QuerySelectorAll(controls, "button, input, select");
            if (lifeTableau && lifeModal_ == "world") controls.push_back(&element("map"));
            if ((lifeTableau || (shopOpen_ && helpPage_ == HelpPage::closed && !cardOverlayOpen())) && dockActionSlot_)
                controls.push_back(&element("dock-action"));
            std::erase_if(controls, [](auto* control) {
                return control->HasAttribute("disabled") || !control->IsVisible(true);
            });
            if (!controls.empty()) {
                const auto found = std::ranges::find(controls, focus);
                const auto index = found == controls.end() ? (event.key.mod & SDL_KMOD_SHIFT ? 0 : controls.size() - 1) :
                    static_cast<std::size_t>(found - controls.begin());
                const auto step = event.key.mod & SDL_KMOD_SHIFT ? controls.size() - 1 : 1;
                auto* next = controls[(index + step) % controls.size()];
                next->Focus(true);
                next->ScrollIntoView(Rml::ScrollAlignment::Nearest);
            }
        } else if (shownOutcome_ && shell_.screen() == Screen::game) {
            element(focus == &element("outcome-browse") ?
                (outcomeProjected_ ? "outcome-return" : "outcome-new") : "outcome-browse").Focus(true);
        } else if (shell_.screen() != Screen::game || loadingVisible_ || openingTour_) {
            Rml::ElementList controls;
            const bool game = shell_.screen() == Screen::game;
            if (game && openingTour_) {
                controls = {&element("game-menu"), &element("opening-skip")};
            } else {
                element(game ? "opening" : "shell-panel").QuerySelectorAll(controls, "button, input, #slot-scroll");
            }
            std::erase_if(controls, [&](auto* button) {
                return button->HasAttribute("disabled") || (button->GetId() == "opening-retry" && !loadingFailed_);
            });
            if (!controls.empty()) {
                const auto found = std::ranges::find(controls, focus);
                const bool reverse = event.key.mod & SDL_KMOD_SHIFT;
                const auto index = found == controls.end() ? (reverse ? 0 : controls.size() - 1) :
                    static_cast<std::size_t>(found - controls.begin());
                const auto step = reverse ? controls.size() - 1 : 1;
                auto* next = controls[(index + step) % controls.size()];
                next->Focus(true);
                next->ScrollIntoView(Rml::ScrollAlignment::Nearest);
            }
        } else {
            context_.ProcessKeyDown(Rml::Input::KI_TAB, event.key.mod & SDL_KMOD_SHIFT ? Rml::Input::KM_SHIFT : 0);
        }
        return true;
    }
    if (down && !dialog_ && helpPage_ == HelpPage::closed && slotBook(shell_.screen())) {
        const auto height = bounds("slot-scroll").h;
        switch (key) {
        case SDLK_DOWN: scrollSlotBook(45 * density_); return true;
        case SDLK_UP: scrollSlotBook(-45 * density_); return true;
        case SDLK_PAGEDOWN: scrollSlotBook(height); return true;
        case SDLK_PAGEUP: scrollSlotBook(-height); return true;
        case SDLK_HOME: scrollSlotBook(-element("slot-scroll").GetScrollHeight()); return true;
        case SDLK_END: scrollSlotBook(element("slot-scroll").GetScrollHeight()); return true;
        default: break;
        }
    }
    if (focus && (focus->GetId() == "seed" || focus->GetId() == "research-search")) {
        if (down && key == SDLK_RETURN && focus->GetId() == "seed") startFromSeed();
        if (!down) return true;
        const auto flags = (event.key.mod & SDL_KMOD_SHIFT ? Rml::Input::KM_SHIFT : 0) |
            (event.key.mod & SDL_KMOD_CTRL ? Rml::Input::KM_CTRL : 0);
        constexpr std::pair<SDL_Keycode, Rml::Input::KeyIdentifier> editing[] = {
            {SDLK_BACKSPACE, Rml::Input::KI_BACK}, {SDLK_DELETE, Rml::Input::KI_DELETE},
            {SDLK_LEFT, Rml::Input::KI_LEFT}, {SDLK_RIGHT, Rml::Input::KI_RIGHT},
            {SDLK_HOME, Rml::Input::KI_HOME}, {SDLK_END, Rml::Input::KI_END},
            {SDLK_A, Rml::Input::KI_A}, {SDLK_C, Rml::Input::KI_C},
            {SDLK_V, Rml::Input::KI_V}, {SDLK_X, Rml::Input::KI_X}
        };
        const auto match = std::ranges::find(editing, key, &std::pair<SDL_Keycode, Rml::Input::KeyIdentifier>::first);
        if (match != std::end(editing)) context_.ProcessKeyDown(match->second, flags);
        return true;
    }
    if (cardOverlayOpen() && focus && focus->GetTagName() == "select") {
        constexpr std::pair<SDL_Keycode, Rml::Input::KeyIdentifier> controls[] = {
            {SDLK_UP, Rml::Input::KI_UP}, {SDLK_DOWN, Rml::Input::KI_DOWN},
            {SDLK_RETURN, Rml::Input::KI_RETURN}, {SDLK_SPACE, Rml::Input::KI_SPACE}
        };
        const auto match = std::ranges::find_if(controls, [key](const auto& entry) { return entry.first == key; });
        if (match != std::end(controls)) {
            if (down) context_.ProcessKeyDown(match->second, 0);
            else context_.ProcessKeyUp(match->second, 0);
        }
        return true;
    }
    if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE) {
        if (down && !event.key.repeat && isControl(focus)) {
            keyDown_ = key;
            keyControl_ = focus->GetObserverPtr();
            focus->SetClass("key-down", true);
        } else if (!down && keyDown_ == key) {
            if (auto* control = keyControl_.get()) {
                control->SetClass("key-down", false);
                if (control == focus && isControl(control)) activate(*control);
            }
            keyControl_.reset();
            keyDown_ = 0;
        }
    }
    if (down && settlementReadingOpen_ && helpPage_ == HelpPage::closed) {
        auto& reading = element("settlement-reading-scroll");
        if (key == SDLK_DOWN || key == SDLK_UP || key == SDLK_PAGEDOWN || key == SDLK_PAGEUP) {
            const auto step = key == SDLK_PAGEDOWN || key == SDLK_PAGEUP ? reading.GetClientHeight() * .85f : 30 * density_;
            reading.SetScrollTop(reading.GetScrollTop() + (key == SDLK_DOWN || key == SDLK_PAGEDOWN ? step : -step));
        }
        return true;
    }
    if (down && !dialog_ && (cardOverlayOpen() || helpPage_ != HelpPage::closed || shopOpen_)) {
        auto* shopRail = "shop-market";
        if (shopOpen_) {
            for (auto* node = focus; node; node = node->GetParentNode()) {
                if (node->GetId() != "shop-recovery") continue;
                shopRail = "shop-recovery";
                break;
            }
        }
        auto& scrollable = element(helpPage_ != HelpPage::closed ? "help-pin-scroll" :
            cardOverlayOpen() ? cardScrollTarget() : shopRail);
        const auto scroll = scrollable.GetScrollTop();
        const auto page = scrollable.GetClientHeight() * .85f;
        if (key == SDLK_PAGEUP) scrollable.SetScrollTop(scroll - page);
        else if (key == SDLK_PAGEDOWN) scrollable.SetScrollTop(scroll + page);
        else if (key == SDLK_HOME) scrollable.SetScrollTop(0);
        else if (key == SDLK_END) scrollable.SetScrollTop(scrollable.GetScrollHeight());
        return true;
    }
    if (!down || dialog_ || shownOutcome_ || cardOverlayOpen() || helpPage_ != HelpPage::closed ||
        shell_.screen() != Screen::game || loadingVisible_ || openingTour_) return true;
    if (chaosOpen_ && focus == &element("chaos-panel")) {
        const auto scroll = focus->GetScrollTop();
        const auto page = focus->GetClientHeight() * .85f;
        switch (key) {
            case SDLK_UP: focus->SetScrollTop(scroll - 32 * density_); return true;
            case SDLK_DOWN: focus->SetScrollTop(scroll + 32 * density_); return true;
            case SDLK_PAGEUP: focus->SetScrollTop(scroll - page); return true;
            case SDLK_PAGEDOWN: focus->SetScrollTop(scroll + page); return true;
            case SDLK_HOME: focus->SetScrollTop(0); return true;
            case SDLK_END: focus->SetScrollTop(focus->GetScrollHeight()); return true;
            default: break;
        }
    }
    if (document_->IsClassSet("full-decision")) return true;
    if (keySettlement(key, focus)) return true;
    if (keySeries(key, focus)) return true;
    if (focus == &element("map")) {
        const bool backward = key == SDLK_LEFT || key == SDLK_UP;
        const bool forward = key == SDLK_RIGHT || key == SDLK_DOWN;
        if (lifeModal_ == "world" && !lifeTargets_.empty() && (backward || forward || key == SDLK_RETURN)) {
            const auto& regions = session_.displayed()->regions;
            const auto target = std::ranges::find_if(lifeTargets_, [&](std::size_t index) {
                return regions[index].id == lifeTarget_;
            });
            const auto count = lifeTargets_.size();
            const auto index = target == lifeTargets_.end() ? 0 : static_cast<std::size_t>(target - lifeTargets_.begin());
            const auto next = target == lifeTargets_.end() ? 0 : (index + (backward ? count - 1 : forward ? 1 : 0)) % count;
            chooseLifeRegion(regions[lifeTargets_[next]].id);
        } else if (!lifeOpen_ && (backward || forward)) navigateMap(key);
        if (!event.key.repeat && (key == SDLK_RETURN || key == SDLK_SPACE)) {
            if (!lifeOpen_ && selection_.selected(session_.displayed())) setSettlementScreen(true);
        }
        if (key == SDLK_PLUS || key == SDLK_EQUALS || key == SDLK_MINUS) {
            const auto area = bounds("map");
            map_.zoom(key == SDLK_MINUS ? -1.f : 1.f, {area.x + area.w / 2, area.y + area.h / 2}, area);
        }
    } else if (focus == &element("run-controls")) {
        if (key == SDLK_UP || key == SDLK_RIGHT) stepLever(1);
        else if (key == SDLK_DOWN || key == SDLK_LEFT) stepLever(-1);
        else if (key == SDLK_SPACE && !event.key.repeat) {
            session_.setPlayback(0);
            runHudKey_.reset();
        } else if (key == SDLK_HOME) returnLive();
    } else if (focus == &element("graph-sun") || focus == &element("graph-moon")) {
        if (key == SDLK_LEFT || key == SDLK_RIGHT)
            stepCalendar(focus == &element("graph-moon"), key == SDLK_RIGHT ? 1 : -1);
        if (key == SDLK_HOME) returnLive();
    } else if (focus == &element("plot") || focus == &element("graph-overview")) {
        graphKey(key, event.key.mod);
    }
    return true;
}

bool View::input(SDL_Event event)
{
    if (event.type == SDL_EVENT_AUDIO_DEVICE_REMOVED || event.type == SDL_EVENT_AUDIO_DEVICE_ADDED) {
        if (!event.adevice.recording) {
            if (event.type == SDL_EVENT_AUDIO_DEVICE_REMOVED) audio_.removed(event.adevice.which);
            else audio_.added();
        }
        return true;
    }
    if (testWindowHidden_ && (event.type == SDL_EVENT_WINDOW_HIDDEN || event.type == SDL_EVENT_WINDOW_FOCUS_LOST))
        return true;
    if (event.type == SDL_EVENT_WINDOW_HIDDEN) silenceTimeline();
    if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) return false;
    if (event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_KEY_UP) return key(event);
    if (event.type == SDL_EVENT_TEXT_INPUT) context_.ProcessTextInput(event.text.text);
    if (event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED || event.type == SDL_EVENT_WINDOW_SAFE_AREA_CHANGED ||
        event.type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED) syncWindow();
    if (event.type == SDL_EVENT_RENDER_DEVICE_RESET || event.type == SDL_EVENT_RENDER_TARGETS_RESET) releaseTerrain();
    if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST || event.type == SDL_EVENT_WINDOW_MOUSE_LEAVE) {
        if (!pointerDown_ || event.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
            cancelInput();
        }
    }
    SDL_ConvertEventToRenderCoordinates(renderer_, &event);
    switch (event.type) {
        case SDL_EVENT_FINGER_DOWN:
        case SDL_EVENT_FINGER_MOTION:
        case SDL_EVENT_FINGER_UP:
        case SDL_EVENT_FINGER_CANCELED: touch(event.tfinger); break;
        case SDL_EVENT_MOUSE_MOTION:
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
        case SDL_EVENT_MOUSE_WHEEL:
            if (!primary_) pointer(event);
            break;
    }
    return true;
}

void View::hoverMap(SDL_FPoint point)
{
    auto next = shownOutcome_ ? "" :
        drag_ == Drag::map && !moved_ ? pressedRegion_ : drag_ == Drag::none ? hit(point).value_or("") : "";
    if (next == hoveredRegion_) return;
    hoveredRegion_ = std::move(next);
    markersDirty_ = true;
}

void View::refreshMapCursor()
{
    SDL_Cursor* next = nullptr;
    if (!touch_ && !dialog_ && !shownOutcome_ && (!lifeOpen_ || lifeAtlas_) && !cardOverlayOpen() && shell_.screen() == Screen::game) {
        if (drag_ == Drag::map && moved_) next = mapPan_.get();
        else if (!hoveredRegion_.empty()) next = mapHand_.get();
    }
    if (mapCursor_ == next) return;
    SDL_SetCursor(next ? next : SDL_GetDefaultCursor());
    mapCursor_ = next;
}

void View::pointer(const SDL_Event& event)
{
    const bool game = shell_.screen() == Screen::game && !shownOutcome_ && !cardOverlayOpen() &&
        helpPage_ == HelpPage::closed && !loadingVisible_ && !openingTour_;
    const bool chooser = game && !dialog_ && !realmOpen_ && choosingVassal();
    const auto outsideChooser = [&](SDL_FPoint point) {
        return chooser && !overDockAction(point) &&
            !contains(bounds(lifeModal_.empty() ? "life-candidate-rail" : "life-tableau"), point);
    };
    if (event.type == SDL_EVENT_MOUSE_MOTION) {
        if (!pointerDown_) touch_ = event.motion.which == SDL_TOUCH_MOUSEID;
        pointer_ = {event.motion.x, event.motion.y};
        keyboardHelp_ = false;
        hoveredAt_ = SDL_GetTicks();
        const auto map = bounds("map");
        hoverSecond_ = game && !chooser && !document_->IsClassSet("full-decision") && !touch_ && session_.browseThrough() && contains(plot(), pointer_) &&
            graphWindow_.at((pointer_.x - plot().x) / std::max(1.f, plot().w)) <= *session_.browseThrough()
            ? std::optional(secondAt(pointer_.x)) : std::nullopt;
        if (hoverSecond_ && !pointerDown_ && !eventAt(pointer_) && !lifeEventAt(pointer_))
            pickSeries(pointer_, false);
        if (drag_ == Drag::graph) {
            moved_ |= std::hypot(pointer_.x - pressed_.x, pointer_.y - pressed_.y) > 5.f * density_;
            if (moved_ || !graphPin_) scrubAt(pointer_.x);
            else session_.noteScrubInput();
        } else if (drag_ == Drag::wheel) {
            session_.noteScrubInput();
            dragCalendar(pointer_);
        } else if (drag_ == Drag::lever) {
            moved_ |= std::hypot(pointer_.x - pressed_.x, pointer_.y - pressed_.y) > 3.f * density_;
            dragLever(pointer_);
        } else if (drag_ == Drag::overview) panGraph(pointer_.x);
        else if (drag_ == Drag::map) {
            moved_ |= std::hypot(pointer_.x - pressed_.x, pointer_.y - pressed_.y) > 4.f * density_;
            if (moved_) {
                map_.pan({pointer_.x - last_.x, pointer_.y - last_.y}, map);
                markersDirty_ = true;
            }
            last_ = pointer_;
        } else {
            if (pointerDown_) moved_ |= std::hypot(pointer_.x - pressed_.x, pointer_.y - pressed_.y) > 5.f * density_;
            if ((drag_ == Drag::panel || drag_ == Drag::shell || drag_ == Drag::lifePanel) && moved_) {
                auto* panel = drag_ == Drag::panel ? settlementDragScroll_.get() :
                    &element(drag_ == Drag::lifePanel ? "life-inspector" :
                        slotBook(shell_.screen()) ? "slot-scroll" : "shell-panel");
                if (panel) panel->SetScrollTop(panel->GetScrollTop() + last_.y - pointer_.y);
            }
            if (drag_ == Drag::lifeOffers && moved_) {
                auto& rail = element(contains(bounds("shop-recovery"), pressed_) ? "shop-recovery" : "shop-market");
                rail.SetScrollTop(rail.GetScrollTop() + last_.y - pointer_.y);
            }
            if (drag_ == Drag::cards && moved_) {
                auto& panel = element(cardScrollTarget());
                panel.SetScrollTop(panel.GetScrollTop() + last_.y - pointer_.y);
            }
            if (drag_ == Drag::help && moved_) {
                auto& panel = element("help-pin-scroll");
                panel.SetScrollTop(panel.GetScrollTop() + last_.y - pointer_.y);
            }
            if (drag_ == Drag::lifeTableau && moved_) {
                const auto reading = lifeModal_ == "world" ? "life-world-reading" : "life-option-reading";
                auto& panel = element(contains(bounds(reading), pressed_) ? reading : "life-tableau-body");
                panel.SetScrollTop(panel.GetScrollTop() + last_.y - pointer_.y);
            }
            if (drag_ == Drag::lifeRoute && moved_) {
                const auto route = bounds("life-route");
                lifeRoutePan_.x += (pointer_.x - last_.x) * 100.f / std::max(1.f, route.w);
                lifeRoutePan_.y += (pointer_.y - last_.y) * 100.f / std::max(1.f, route.h);
                syncLifeRouteCamera();
            }
            if (drag_ == Drag::settlementReading && moved_) {
                auto& panel = element("settlement-reading-scroll");
                panel.SetScrollTop(panel.GetScrollTop() + last_.y - pointer_.y);
            }
            if (drag_ == Drag::chaos && moved_) {
                auto& panel = element("chaos-panel");
                panel.SetScrollTop(panel.GetScrollTop() + last_.y - pointer_.y);
            }
            last_ = pointer_;
            context_.ProcessMouseMove(static_cast<int>(pointer_.x), static_cast<int>(pointer_.y), 0);
            if (drag_ == Drag::shop) updateShopDrag();
            if (game && shopOpen_ && !touch_) refreshShopSupport(true);
        }
    }
    if ((event.type == SDL_EVENT_MOUSE_BUTTON_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_UP) &&
        event.button.button == SDL_BUTTON_LEFT) {
        pointer_ = {event.button.x, event.button.y};
        const auto eventTime = event.button.timestamp ? SDL_NS_TO_MS(event.button.timestamp) : SDL_GetTicks();
        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
            keyboardHelp_ = false;
            const bool worldInput = game && !realmOpen_ && !overDockAction(pointer_) && (!chooser || overMap(pointer_)) &&
                !document_->IsClassSet("full-decision");
            touch_ = event.button.which == SDL_TOUCH_MOUSEID;
            if (touch_ || !contains(plot(), pointer_)) hoverSecond_.reset();
            pointerDown_ = true;
            moved_ = longPress_ = false;
            hoveredAt_ = pressedAt_ = SDL_GetTicks();
            pressed_ = last_ = pointer_;
            pressedRegion_.clear();
            pressedCrest_ = false;
            graphPin_.reset();
            context_.ProcessMouseMove(static_cast<int>(pointer_.x), static_cast<int>(pointer_.y), 0);
            const auto* selected = selection_.selected(session_.displayed());
            const bool secondCrestTap = worldInput && !lifeOpen_ && !settlementScreen_ && !dialog_ &&
                !cardOverlayOpen() && helpPage_ == HelpPage::closed && !settlementReadingOpen_ &&
                selected && selected->id == lastMapTapRegion_ && selected->detailed && !selected->ruin &&
                eventTime >= lastMapTapAt_ && eventTime - lastMapTapAt_ <= 500 &&
                std::hypot(pointer_.x - lastMapTapPoint_.x, pointer_.y - lastMapTapPoint_.y) <= 24.f * density_;
            if (secondCrestTap) {
                lastMapTapRegion_.clear();
                setSettlementScreen(true);
                return;
            }
            lastMapTapRegion_.clear();
            // Capture the whole gesture before the graph, lever or RmlUi can
            // act on it. Leave Atlas drags and pinch zoom available behind
            // the successor rail, but never select a region on dismissal.
            if (outsideChooser(pointer_) && !overMap(pointer_)) {
                drag_ = Drag::chooserBackdrop;
            } else if (worldInput && !dialog_ &&
                contains(plot(), pointer_) && !session_.opening() && !session_.busy() && session_.browseThrough()) {
                session_.setPlayback(0);
                element("plot").Focus();
                drag_ = Drag::graph;
                session_.noteScrubInput();
                if (const auto* marker = lifeEventAt(pointer_)) graphPin_ = marker->second;
                else if (const auto* marker = eventAt(pointer_)) graphPin_ = marker->second;
                const auto* live = session_.liveSnapshot();
                const auto area = plot();
                if (!graphPin_ && live && live->second >= graphWindow_.first && live->second <= graphWindow_.last &&
                    std::abs(xAt(live->second) - pointer_.x) <= 5.f &&
                    pointer_.y >= area.y + area.h - std::min(13.f * density_, area.h * .25f)) graphPin_ = live->second;
                if (!graphPin_) scrubAt(pointer_.x);
            } else if (worldInput && dockActionSlot_ != DockActionSlot::lowerRight &&
                       !document_->IsClassSet("life-dock-covered") && !dialog_ && !overGraphInspector(pointer_) &&
                       beginLever(pointer_)) {
                drag_ = Drag::lever;
                session_.noteScrubInput();
            } else if (worldInput && dockActionSlot_ != DockActionSlot::lowerRight &&
                       !document_->IsClassSet("life-dock-covered") && !dialog_ && !overGraphInspector(pointer_) &&
                       !contains(bounds("graph-moon-reference"), pointer_) && beginCalendar(pointer_)) {
                drag_ = Drag::wheel;
                session_.noteScrubInput();
            } else if (worldInput && !dialog_ && !session_.opening() && contains(bounds("graph-overview"), pointer_)) {
                drag_ = Drag::overview;
                element("graph-overview").Focus();
                panGraph(pointer_.x);
            } else if (worldInput && !dialog_ && !session_.opening() && overMap(pointer_)) {
                element("map").Focus();
                drag_ = Drag::map;
                map_.beginPan();
                pressedRegion_ = hit(pointer_).value_or("");
                const auto* crest = crests_.hit(pointer_);
                const auto* snapshot = session_.displayed();
                if (snapshot && !pressedRegion_.empty()) {
                    const auto glyph = map_.hit(pointer_, bounds("map"), *snapshot, session_.shapes());
                    pressedCrest_ = (crest && snapshot->regions[crest->region].id == pressedRegion_ &&
                        crest->part != CrestLayer::Part::monster) ||
                        (glyph && glyph->settlement && snapshot->regions[glyph->region].id == pressedRegion_);
                }
            } else {
                if (touch_ && helpPage_ != HelpPage::closed &&
                    contains(bounds("help-pin-scroll"), pointer_)) drag_ = Drag::help;
                else if (touch_ && chaosOpen_ && contains(bounds("chaos-panel"), pointer_)) drag_ = Drag::chaos;
                else if (touch_ && settlementReadingOpen_ &&
                    contains(bounds("settlement-reading-scroll"), pointer_)) drag_ = Drag::settlementReading;
                else if (touch_ && cardOverlayOpen() &&
                    contains(bounds(cardScrollTarget()), pointer_)) drag_ = Drag::cards;
                if (!dialog_ && !realmOpen_ && touch_ && drag_ == Drag::none && !overGraphInspector(pointer_) &&
                    !(graphicsOpen_ && contains(bounds("map-graphics"), pointer_))) {
                    if (game && !lifeOpen_ && contains(bounds("settlement-scroll"), pointer_)) {
                        drag_ = Drag::panel;
                        settlementDragScroll_ = settlementScrollTarget(context_.GetHoverElement()).GetObserverPtr();
                    }
                    if (game && lifeOpen_ && contains(bounds("life-inspector"), pointer_)) drag_ = Drag::lifePanel;
                    if (game && !lifeModal_.empty() && (contains(bounds("life-tableau-body"), pointer_) ||
                            (lifeModal_ == "world" && contains(bounds("life-world-reading"), pointer_)) ||
                            (!lifeReadingMarkup_.empty() && contains(bounds("life-option-reading"), pointer_))))
                        drag_ = Drag::lifeTableau;
                    if (game && shopOpen_ && (contains(bounds("shop-market"), pointer_) ||
                            contains(bounds("shop-recovery"), pointer_))) {
                        auto* hovered = context_.GetHoverElement();
                        while (hovered && hovered->GetTagName() != "scrollbarvertical")
                            hovered = hovered->GetParentNode();
                        if (!hovered) drag_ = Drag::lifeOffers;
                    }
                    if (helpPage_ == HelpPage::closed && shell_.screen() != Screen::game &&
                        contains(bounds(slotBook(shell_.screen()) ? "slot-scroll" : "shell-panel"), pointer_)) drag_ = Drag::shell;
                }
                if (game && !overGraphInspector(pointer_) && beginShopDrag()) drag_ = Drag::shop;
                if (game && !dialog_ && !shopOpen_ && lifeModal_.empty() && lifeRouteZoom_ > 1.f && drag_ == Drag::none &&
                    contains(bounds("life-route"), pointer_) && !contains(bounds("life-route-tools"), pointer_) &&
                    !(element("life-inspector").IsClassSet("shown") &&
                        contains(bounds("life-inspector"), pointer_))) drag_ = Drag::lifeRoute;
                context_.ProcessMouseButtonDown(0, 0);
            }
        } else if (pointerDown_) {
            pointerDown_ = false;
            if (drag_ == Drag::chooserBackdrop || (drag_ == Drag::map && chooser)) {
                if (!moved_ && !longPress_ && outsideChooser(pointer_) &&
                    std::hypot(pointer_.x - pressed_.x, pointer_.y - pressed_.y) <= 4.f * density_)
                    setLifeOpen(false);
                pressedRegion_.clear();
            } else if (drag_ == Drag::map) {
                const auto distance = std::hypot(pointer_.x - pressed_.x, pointer_.y - pressed_.y);
                if (!moved_ && !longPress_ && distance <= 4.f * density_ &&
                    !chooseLifeRegion(pressedRegion_) && !chooseGarrison(pressedRegion_)) {
                    if (pressedRegion_.empty() || pressedRegion_ == selection_.region) {
                        if (!lifeOpen_) selectRegion({});
                    } else {
                        selectRegion(pressedRegion_);
                        if (pressedCrest_ && !lifeOpen_) {
                            lastMapTapRegion_ = pressedRegion_;
                            lastMapTapPoint_ = pointer_;
                            lastMapTapAt_ = eventTime;
                        }
                    }
                }
                pressedRegion_.clear();
            } else if (drag_ == Drag::graph) {
                releaseGraph();
            } else if (drag_ == Drag::wheel) {
                if (moved_) dragCalendar(pointer_);
                releaseCalendar();
            } else if (drag_ == Drag::lever) {
                dragLever(pointer_);
                releaseLever();
            } else if (drag_ == Drag::overview) {
                panGraph(pointer_.x);
            } else {
                if (drag_ == Drag::shop) {
                    moved_ |= std::hypot(pointer_.x - pressed_.x, pointer_.y - pressed_.y) > 5.f * density_;
                    updateShopDrag(true);
                }
                if (longPress_ || (moved_ && drag_ != Drag::none) || outsideChooser(pointer_)) context_.ProcessMouseLeave();
                context_.ProcessMouseButtonUp(0, 0);
                if (drag_ == Drag::shop) finishShopDrag(true);
            }
            drag_ = Drag::none;
        }
    }
    if (event.type == SDL_EVENT_MOUSE_WHEEL && drag_ == Drag::none && !dialog_) {
        const SDL_FPoint at{event.wheel.mouse_x, event.wheel.mouse_y};
        const auto area = bounds("map");
        const bool worldInput = game && !overDockAction(at) && !document_->IsClassSet("full-decision");
        if (slotBook(shell_.screen()) && contains(bounds("slot-scroll"), at))
            scrollSlotBook(-event.wheel.y * 45.f * density_);
        else if (worldInput && !chooser && contains(plot(), at) && !session_.opening() && event.wheel.y != 0)
            zoomGraph(std::pow(1.65, -event.wheel.y), graphWindow_.at((at.x - plot().x) / plot().w));
        else if (worldInput && !session_.opening() && overMap(at))
            map_.zoom(event.wheel.y, at, area);
        else context_.ProcessMouseWheel({-event.wheel.x, -event.wheel.y}, 0);
    }
    if (!pointerDown_ && event.type == SDL_EVENT_MOUSE_MOTION) {
        touch_ = event.motion.which == SDL_TOUCH_MOUSEID;
        longPress_ = false;
    }
    if (touch_ && !pointerDown_) {
        // Dispatch the tap first. A lifted finger must not hover the new
        // control that replaces it, such as Equip under Review choice.
        if (event.type == SDL_EVENT_MOUSE_BUTTON_UP) context_.ProcessMouseLeave();
        markersDirty_ |= !hoveredRegion_.empty();
        hoveredRegion_.clear();
        longPress_ = false;
    } else hoverMap(pointer_);
    refreshMapCursor();
}

void View::cancelInput()
{
    primary_.reset();
    secondary_.reset();
    context_.ProcessMouseLeave();
    if (pointerDown_) context_.ProcessMouseButtonUp(0, 0);
    pointerDown_ = longPress_ = moved_ = false;
    if (drag_ == Drag::wheel) element(moonDrag_ ? "graph-moon" : "graph-sun").SetClass("dragging", false);
    if (drag_ == Drag::lever) releaseLever();
    drag_ = Drag::none;
    if (shopPressed_) finishShopDrag(false);
    markersDirty_ |= !hoveredRegion_.empty();
    hoveredRegion_.clear();
    pressedRegion_.clear();
    refreshMapCursor();
    hoverSecond_.reset();
    if (auto* control = keyControl_.get()) control->SetClass("key-down", false);
    keyControl_.reset();
    keyDown_ = 0;
}

void View::touch(const SDL_TouchFingerEvent& event)
{
    const SDL_FPoint point{event.x, event.y};
    // Route a single finger through the same press, drag and help states as the mouse.
    const auto send = [&](Uint32 type) {
        SDL_Event mouse{};
        mouse.type = type;
        mouse.common.timestamp = event.timestamp;
        if (type == SDL_EVENT_MOUSE_MOTION) {
            mouse.motion.x = point.x;
            mouse.motion.y = point.y;
            mouse.motion.which = SDL_TOUCH_MOUSEID;
        } else {
            mouse.button.button = SDL_BUTTON_LEFT;
            mouse.button.x = point.x;
            mouse.button.y = point.y;
            mouse.button.which = SDL_TOUCH_MOUSEID;
        }
        pointer(mouse);
    };
    const auto map = bounds("map");
    if (event.type == SDL_EVENT_FINGER_DOWN) {
        if (!primary_) {
            primary_ = Finger{event.fingerID, point};
            send(SDL_EVENT_MOUSE_BUTTON_DOWN);
        } else if (!secondary_ && drag_ == Drag::map && overMap(point)) {
            secondary_ = Finger{event.fingerID, point};
            drag_ = Drag::pinch;
            moved_ = true;
            longPress_ = false;
            hoverMap(point);
        }
        return;
    }
    auto* finger = primary_ && primary_->id == event.fingerID ? &primary_ :
        secondary_ && secondary_->id == event.fingerID ? &secondary_ : nullptr;
    if (!finger) return;
    if (event.type == SDL_EVENT_FINGER_CANCELED) {
        cancelInput();
    } else if (event.type == SDL_EVENT_FINGER_UP) {
        if (drag_ == Drag::pinch) {
            finger->reset();
            if (secondary_) primary_ = std::exchange(secondary_, {});
            last_ = pointer_ = primary_->point;
            drag_ = Drag::map;
        } else {
            primary_.reset();
            send(SDL_EVENT_MOUSE_BUTTON_UP);
        }
    } else if (drag_ == Drag::pinch) {
        const auto midpoint = [&] {
            return SDL_FPoint{(primary_->point.x + secondary_->point.x) / 2,
                (primary_->point.y + secondary_->point.y) / 2};
        };
        const auto distance = [&] {
            return std::hypot(primary_->point.x - secondary_->point.x, primary_->point.y - secondary_->point.y);
        };
        const auto from = midpoint();
        const auto before = distance();
        (*finger)->point = point;
        if (before > 1) {
            map_.pinch(distance() / before, from, midpoint(), map);
            markersDirty_ = true;
        }
    } else {
        primary_->point = point;
        send(SDL_EVENT_MOUSE_MOTION);
    }
}

void View::startFromSeed()
{
    auto& seed = static_cast<Rml::ElementFormControl&>(element("seed"));
#if WAFFLE_DEV_CASES
    if (caseToolsOpen_) {
        shell_.startCaseSeed(seed.GetValue());
        return;
    }
#endif
    shell_.chooseNewGame(seed.GetValue());
}

void View::ProcessEvent(Rml::Event& event)
{
    auto* target = event.GetTargetElement();
    if (event.GetId() == Rml::EventId::Change) {
        if (target) changeLibraryFilter(*target);
        return;
    }
    while (target && !target->HasAttribute("data-op")) target = target->GetParentNode();
    if (isControl(target)) activate(*target);
}

void View::showGraphics(bool open)
{
    graphicsOpen_ = open;
    show(element("map-graphics"), open);
    auto& button = element("graphics");
    button.SetClass("on", open);
    button.SetAttribute("aria-expanded", open ? "true" : "false");
    if (!open) button.Focus();
}

void View::activate(Rml::Element& control)
{
    const auto op = control.GetAttribute<Rml::String>("data-op", "");
    const auto id = control.GetAttribute<Rml::String>("data-id", "");
    if (dialog_ && op != "back" && op != "confirm") return;
    if (shell_.screen() != Screen::game && shownScreen_ != shell_.screen() && !dialog_) return;
    if (op.starts_with("help-")) {
        activateHelp(op, control);
        return;
    }
    if (helpPage_ != HelpPage::closed) return;
    if (realmOpen_ && op != "realm-close") return;
#if WAFFLE_DEV_CASES
    if (activateCaseTools(op, id)) return;
#endif
    if (shell_.screen() == Screen::game && loadingVisible_) {
        if (op == "opening-cancel") shell_.cancelOpening();
        else if (op == "opening-retry") shell_.retryOpening();
        return;
    }
    if (op == "pause" && shell_.screen() == Screen::game) {
        if (realmOpen_) showRealmBoard(false);
        shell_.pause();
        return;
    }
    if (shell_.screen() == Screen::game && openingTour_) {
        if (op == "opening-skip") finishOpeningTour();
        return;
    }
    if (op == "resume") {
        shell_.resume();
        return;
    }
    if (op == "opening-founder" || op == "opening-moon") {
        if (op == "opening-founder") {
            shell_.resume();
            returnLive();
            setLifeOpen(true);
        } else if (op == "opening-moon") {
            shell_.resume();
            showMoonReference(true);
        }
        return;
    }
    // The projected outcome exposes the Life pad and explicitly directs
    // the player there. Treat it as a shortcut through Return to Present,
    // even when the forecast was opened directly from the live header.
    if (shownOutcome_ && outcomeProjected_ && shell_.screen() == Screen::game && op == "life-toggle") {
        const auto* live = session_.liveSnapshot();
        if (live && !live->terminal) {
            returnLive();
            if (!lifeOpen_) setLifeOpen(true);
        }
        return;
    }
    if (shownOutcome_ && shell_.screen() == Screen::game && op != "run-browse" && op != "run-new" &&
        op != "back" && op != "confirm" && !(outcomeProjected_ && op == "live")) return;
    if (glanceOpen_ && op != "cards-close" && op != "cards-expand" && op != "cards-move") return;
    if (canReadCard(control) && openCardGlance(control)) return;
    if (op.starts_with("cards-")) {
        activateCards(op, id, control);
        return;
    }
    if (cardOverlayOpen()) return;
    if (op.starts_with("run-")) {
        activateRun(op, id);
        return;
    }
    if (op == "realm-close" || op == "realm-toggle") {
        showRealmBoard(op == "realm-toggle" && !realmOpen_);
    } else if (op == "atlas-growth") {
        if (!lifeOpen_ && !id.empty() && !session_.opening()) {
            selectRegion(id);
            settlementTab_ = SettlementTab::overview;
            settlementDirty_ = restoreStageAdvance_ = true;
        }
    } else if (op == "coming-dark") {
        if (session_.displayed() && !session_.opening()) {
            if (element("coming-dark").IsClassSet("summary-collapsed")) toggleComingDarkSummary();
            else showComingDark(!chaosOpen_);
        }
    } else if (op == "coming-dark-summary") {
        if (session_.displayed() && !session_.opening()) toggleComingDarkSummary();
    } else if (op == "graphics") showGraphics(!graphicsOpen_);
    else if (op.starts_with("graphics-")) toggleGraphic(op);
    else if (op.starts_with("life-")) activateLife(op, id);
    else if (op.starts_with("settlement-")) {
        if (!settlementReadingOpen_ || op == "settlement-reading-close" || (stageAdvanceOpen_ && (op == "settlement-tier" || op == "settlement-supplier")))
            activateSettlement(op, id, control);
    }
    else if (op == "start" && shell_.screen() == Screen::title) startFromSeed();
    else if (op == "start" && shell_.screen() == Screen::pause) shell_.chooseNewGame();
#if defined(__ANDROID__) && WAFFLE_DEV_CASES
    else if (op == "dev-builds" && shell_.screen() == Screen::title) {
        if (!openAndroidBuilds()) notify("Could not open Builds.");
    }
#endif
    else if (op == "continue" && shell_.screen() == Screen::title) shell_.continueGame();
    else if (op == "load" && (shell_.screen() == Screen::title || shell_.screen() == Screen::pause)) shell_.chooseLoad();
    else if (op == "save" && !session_.busy() && session_.liveSnapshot()) shell_.show(Screen::save);
    else if (op == "title") returnToTitle();
    else if (op == "back-slots") shell_.backFromSlots();
    else if (op == "retry-save") shell_.retrySave();
    else if (op == "title-setup" && shell_.screen() == Screen::title) {
        auto& setup = element("title-setup");
        const bool opened = !setup.IsClassSet("expanded");
        setup.SetClass("expanded", opened);
        control.SetAttribute("aria-expanded", opened ? "true" : "false");
    }
    else if (op == "copy-diagnostics") shell_.copyDiagnostics();
    else if (op == "open-diagnostics") shell_.openDiagnosticsFolder();
    else if (op == "import" || op == "export") shell_.pickFile(SDL_GetRenderWindow(renderer_), op == "export");
    else if (op == "slot") {
        shell_.selectSlot(static_cast<Slot>(std::stoi(id)));
        if (const auto slot = shell_.overwrite()) {
            const auto& row = shell_.list().at(static_cast<std::size_t>(*slot));
            const bool fresh = shell_.screen() == Screen::newGame;
            confirm(Confirmation::overwrite, "Replace slot " + std::to_string(static_cast<int>(*slot)) + "?",
                fresh ? "Starting a new game will replace this save." :
                shell_.screen() == Screen::import ? "The imported run will replace this save." :
                    "The current run will replace this save.",
                row.metadata ? "Saved " + row.metadata->savedAt : row.error,
                fresh ? "Replace and start" : "Replace save");
        }
    } else if (op == "motion") {
        reduced_ = !reduced_;
        persistPreferences();
    } else if (op == "zoom-reset") {
        if (const auto* snapshot = session_.displayed(); selection_.selected(snapshot) && !lifeOpen_)
            frameSelectedRegion(*snapshot);
        else map_.overview();
        markersDirty_ = true;
    } else if (op == "zoom-in" || op == "zoom-out") {
        const auto area = bounds("map");
        map_.zoom(op == "zoom-in" ? 1.f : -1.f, {area.x + area.w / 2, area.y + area.h / 2}, area);
    } else if (op == "graph-audio") {
        audio_.toggle();
        refreshAudio();
    } else if (op.starts_with("graph-")) {
        activateGraph(op, id);
    } else if (op == "live") {
        returnLive();
    } else if (op == "back") {
        shell_.cancelOverwrite();
        closeConfirmation();
    } else if (op == "confirm" && dialog_) {
        closeConfirmation();
        if (confirmation_ == Confirmation::overwrite) shell_.confirmOverwrite();
        else if (confirmation_ == Confirmation::title) shell_.returnToTitle();
        else if (confirmation_ == Confirmation::newRun) {
            if (const auto* live = session_.liveSnapshot(); live && live->outcome) {
                shell_.chooseNewGame();
            }
        }
        else if (confirmation_ == Confirmation::garrison) confirmGarrison();
        else if (confirmation_ == Confirmation::life) {
            if (lifeConfirm_) submitLife(*lifeConfirm_);
            lifeConfirm_.reset();
        }
    }
}

}
