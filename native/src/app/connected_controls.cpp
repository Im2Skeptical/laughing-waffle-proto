#include "connected_view.hpp"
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
    if (!pointerDown_ && focus && focus->IsPseudoClassSet("focus-visible")) {
        target = focus;
        focusHelp = true;
    }
    std::string text;
    if (touch_ && pointerDown_ && !moved_ &&
        (drag_ != Drag::graph || (graphPin_ && (eventAt(pressed_) || lifeEventAt(pressed_)))) &&
        now_ - pressedAt_ >= helpDelay)
        longPress_ = true;
    const bool pointerHelp = longPress_ || (!touch_ && !pointerDown_ && now_ - hoveredAt_ >= helpDelay);
    const bool showHelp = helpPage_ == HelpPage::closed && !openingTour_ &&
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
        if (target) text = target->GetAttribute<Rml::String>("data-help", "");
        if (target == &element("map") && !focusHelp && !hoveredRegion_.empty() && session_.displayed()) {
            const auto& regions = session_.displayed()->regions;
            const auto region = std::ranges::find(regions, hoveredRegion_, &Region::id);
            if (region != regions.end()) {
                constexpr std::array labels{"Your holding", "Crown holding", "Unheld", "Creep"};
                text = region->name;
                if (!region->settlement.empty() && region->settlement != region->name) text += " · " + region->settlement;
                text += " · ";
                text += labels[static_cast<std::size_t>(region->holder)];
                if (region->hasSite) text += " · " + std::to_string(std::llround(region->population)) + " residents";
            }
        }
    }
    auto& node = element("help");
    if (node.IsClassSet("crest-help") != crestHelp) node.SetClass("crest-help", crestHelp);
    if (currentHelp_ != text) {
        node.SetInnerRML(Rml::StringUtilities::EncodeRml(currentHelp_ = text));
        show(node, !text.empty());
    }
    if (!text.empty()) {
        const auto safe = bounds("layout-frame");
        const auto at = crestAnchor ? Rml::Vector2f(crestAnchor->x, crestAnchor->y) :
            focusHelp && target ? target->GetAbsoluteOffset(Rml::BoxArea::Border) : Rml::Vector2f(pointer_.x, pointer_.y);
        const auto width = (crestHelp ? 330.f : 254.f) * density_;
        const auto x = std::clamp(at.x - safe.x + 8, 3.f, std::max(3.f, safe.w - width));
        const auto height = std::max(node.GetBox().GetSize(Rml::BoxArea::Border).y, 45.f * density_);
        auto y = at.y - safe.y + (focusHelp ? -40.f : 16.f);
        if (crestHelp) y = std::min(y, safe.h - 140.f * density_);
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
    if (pendingAction_ == "reform" && session_.busy()) return;
    selection_.select(std::move(region));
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

void View::reviewReform()
{
    const auto* snapshot = session_.displayed();
    const auto* site = selection_.selected(snapshot);
    if (!snapshot || !canStage(*snapshot, site) || !selection_.card || !selection_.destination || !snapshot->shopSeconds) {
        notify("Practice Reform is unavailable in this view.", true);
        return;
    }
    const auto& card = site->cards[*selection_.card];
    const auto cost = session_.calendarCost(*snapshot->shopSeconds);
    notify("");
    confirm(Confirmation::reform, "Confirm Practice Reform",
        "Move " + card.name + " to slot " + std::to_string(*selection_.destination + 1) + ".",
        cost, "Spend time and reform");
    element("dialog-cost").SetInnerRML(cardIcon("hourglass") + Rml::StringUtilities::EncodeRml(cost));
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
            "Your current run will be written to Autosave.",
            selection_.destination ? "The staged Reform will be cleared." : "", "Autosave and return");
    } else shell_.returnToTitle();
}

void View::returnLive()
{
    if (const auto* live = session_.liveSnapshot()) focusSecond(live->second);
    hoverSecond_.reset();
    graphPin_.reset();
    if (!session_.previewing()) return;
    selection_.destination.reset();
    session_.live();
    notify(session_.liveSnapshot()->terminal ? "Returned to the end." : "Returned to Live.");
}

bool View::back()
{
    if (pointerDown_) {
        if (drag_ == Drag::graph) returnLive();
        cancelInput();
    } else if (dialog_) {
        shell_.cancelOverwrite();
        closeConfirmation();
    } else if (helpPage_ != HelpPage::closed) closeHelp();
    else if (shell_.screen() == Screen::pause) shell_.resume();
    else if (shell_.screen() == Screen::save || shell_.screen() == Screen::load || shell_.screen() == Screen::import)
        shell_.backFromSlots();
    else if (shell_.screen() == Screen::game && loadingVisible_) shell_.cancelOpening();
    else if (openingTour_) finishOpeningTour();
    else if (backCards()) return true;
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
        else if (founderDossier_) activateLife("life-candidate-back", {});
        else if (lifeModal_ == "decision" && lifeReadingChoice_) activateLife("life-close-choice-reading", {});
        else if (!lifeModal_.empty()) activateLife("life-tableau-close", {});
        else setLifeOpen(false);
    }
    else if (selection_.destination && pendingAction_ != "reform") selection_.destination.reset();
    else if (pendingAction_ == "reform") return true;
    else if (backSettlement()) return true;
    else if (!selection_.region.empty()) {
        selectRegion({});
        map_.overview();
        markersDirty_ = true;
    } else shell_.pause();
    return true;
}

bool View::key(SDL_Event event)
{
    const auto key = event.key.key;
    const bool down = event.type == SDL_EVENT_KEY_DOWN;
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
        } else if (helpPage_ != HelpPage::closed || cardOverlayOpen() ||
            (shell_.screen() == Screen::game && !lifeModal_.empty())) {
            Rml::ElementList controls;
            element(helpPage_ != HelpPage::closed ? "help-pin-panel" :
                inspectedCard_ ? "card-window" : cardOverlayOpen() ? "research-library" :
                "life-tableau").QuerySelectorAll(controls, "button, input, select");
            std::erase_if(controls, [](auto* control) { return control->HasAttribute("disabled"); });
            if (lifeModal_ == "world" && helpPage_ == HelpPage::closed && !cardOverlayOpen())
                controls.push_back(&element("map"));
            if (!controls.empty()) {
                const auto found = std::ranges::find(controls, focus);
                const auto index = found == controls.end() ? controls.size() - 1 :
                    static_cast<std::size_t>(found - controls.begin());
                const auto step = event.key.mod & SDL_KMOD_SHIFT ? controls.size() - 1 : 1;
                controls[(index + step) % controls.size()]->Focus(true);
            }
        } else if (shownOutcome_) {
            element(!outcomeProjected_ && focus == &element("outcome-browse") ?
                "outcome-new" : "outcome-browse").Focus(true);
        } else if (shell_.screen() == Screen::pause || shell_.screen() == Screen::save || shell_.screen() == Screen::import ||
                   (shell_.screen() == Screen::game && (loadingVisible_ || openingTour_))) {
            Rml::ElementList controls;
            element(loadingVisible_ && shell_.screen() == Screen::game ? "opening-dialog" :
                openingTour_ && shell_.screen() == Screen::game ? "opening-tour" : "shell-panel").QuerySelectorAll(controls, "button");
            std::erase_if(controls, [&](auto* button) {
                return button->HasAttribute("disabled") || (button->GetId() == "opening-retry" && !loadingFailed_);
            });
            if (!controls.empty()) {
                const auto found = std::ranges::find(controls, focus);
                const auto index = found == controls.end() ? 0 : found - controls.begin();
                const auto step = event.key.mod & SDL_KMOD_SHIFT ? controls.size() - 1 : 1;
                controls[(index + step) % controls.size()]->Focus(true);
            }
        } else {
            context_.ProcessKeyDown(Rml::Input::KI_TAB, event.key.mod & SDL_KMOD_SHIFT ? Rml::Input::KM_SHIFT : 0);
        }
        return true;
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
    if (keySettlement(key, focus)) return true;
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
    if (event.type == SDL_EVENT_MOUSE_MOTION) {
        pointer_ = {event.motion.x, event.motion.y};
        hoveredAt_ = SDL_GetTicks();
        const auto map = bounds("map");
        hoverSecond_ = game && !touch_ && session_.browseThrough() && contains(plot(), pointer_) &&
            graphWindow_.at((pointer_.x - plot().x) / std::max(1.f, plot().w)) <= *session_.browseThrough()
            ? std::optional(secondAt(pointer_.x)) : std::nullopt;
        if (drag_ == Drag::graph) {
            moved_ |= std::hypot(pointer_.x - pressed_.x, pointer_.y - pressed_.y) > 5;
            if (moved_ || !graphPin_) scrubAt(pointer_.x);
            else session_.noteScrubInput();
        } else if (drag_ == Drag::wheel) {
            session_.noteScrubInput();
            dragCalendar(pointer_);
        } else if (drag_ == Drag::overview) panGraph(pointer_.x);
        else if (drag_ == Drag::map) {
            moved_ |= std::hypot(pointer_.x - pressed_.x, pointer_.y - pressed_.y) > 4;
            if (moved_) {
                map_.pan({pointer_.x - last_.x, pointer_.y - last_.y}, map);
                markersDirty_ = true;
            }
            last_ = pointer_;
        } else {
            if (pointerDown_) moved_ |= std::hypot(pointer_.x - pressed_.x, pointer_.y - pressed_.y) > 5;
            if (drag_ == Drag::card && touch_ && moved_ &&
                !dropTarget_ && std::abs(pointer_.y - pressed_.y) > 1.4f * std::abs(pointer_.x - pressed_.x))
                drag_ = Drag::panel;
            if ((drag_ == Drag::panel || drag_ == Drag::shell || drag_ == Drag::lifePanel || drag_ == Drag::lifeOffers) && moved_) {
                auto& panel = element(drag_ == Drag::panel ? "settlement-scroll" : drag_ == Drag::lifePanel ? "life-inspector" : drag_ == Drag::lifeOffers ? "life-chart" : "shell-panel");
                panel.SetScrollTop(panel.GetScrollTop() + last_.y - pointer_.y);
            }
            if (drag_ == Drag::cards && moved_) {
                auto& panel = element(inspectedCard_ ? "card-window-scroll" : "research-scroll");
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
            if (drag_ == Drag::chaos && moved_) {
                auto& panel = element("chaos-panel");
                panel.SetScrollTop(panel.GetScrollTop() + last_.y - pointer_.y);
            }
            last_ = pointer_;
            context_.ProcessMouseMove(static_cast<int>(pointer_.x), static_cast<int>(pointer_.y), 0);
            if (drag_ == Drag::shop) updateShopDrag();
            if (game && lifeOpen_ && life_.shop && drag_ != Drag::lifePanel && !touch_) refreshShopSupport();
        }
    }
    if ((event.type == SDL_EVENT_MOUSE_BUTTON_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_UP) &&
        event.button.button == SDL_BUTTON_LEFT) {
        pointer_ = {event.button.x, event.button.y};
        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
            touch_ = event.button.which == SDL_TOUCH_MOUSEID;
            if (touch_ || !contains(plot(), pointer_)) hoverSecond_.reset();
            pointerDown_ = true;
            moved_ = longPress_ = false;
            pressedAt_ = SDL_GetTicks();
            pressed_ = last_ = pointer_;
            pressedRegion_.clear();
            graphPin_.reset();
            context_.ProcessMouseMove(static_cast<int>(pointer_.x), static_cast<int>(pointer_.y), 0);
            const bool lifeControl = (element("life-dock-action").IsClassSet("shown") &&
                contains(bounds("life-dock-action"), pointer_)) ||
                (!lifeModal_.empty() && lifeModal_ != "world" && contains(bounds("life-tableau"), pointer_));
            if (game && !lifeControl && (!dialog_ || confirmation_ == Confirmation::reform) &&
                contains(plot(), pointer_) && !session_.opening() && !session_.busy() && session_.browseThrough()) {
                if (dialog_) closeConfirmation();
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
            } else if (game && !lifeControl && !document_->IsClassSet("life-dock-covered") &&
                       !dialog_ && !overGraphInspector(pointer_) &&
                       !contains(bounds("graph-moon-reference"), pointer_) && beginCalendar(pointer_)) {
                drag_ = Drag::wheel;
                session_.noteScrubInput();
            } else if (game && !lifeControl && !dialog_ && !session_.opening() && contains(bounds("graph-overview"), pointer_)) {
                drag_ = Drag::overview;
                element("graph-overview").Focus();
                panGraph(pointer_.x);
            } else if (game && !dialog_ && !session_.opening() && overMap(pointer_)) {
                element("map").Focus();
                drag_ = Drag::map;
                map_.beginPan();
                pressedRegion_ = hit(pointer_).value_or("");
            } else {
                const auto* snapshot = session_.displayed();
                const auto* site = selection_.selected(snapshot);
                if (touch_ && helpPage_ != HelpPage::closed &&
                    contains(bounds("help-pin-scroll"), pointer_)) drag_ = Drag::help;
                else if (touch_ && chaosOpen_ && contains(bounds("chaos-panel"), pointer_)) drag_ = Drag::chaos;
                else if (touch_ && cardOverlayOpen() &&
                    contains(bounds(inspectedCard_ ? "card-window-scroll" : "research-scroll"), pointer_)) drag_ = Drag::cards;
                if (!dialog_ && touch_ && !overGraphInspector(pointer_) &&
                    !(graphicsOpen_ && contains(bounds("map-graphics"), pointer_))) {
                    if (game && !lifeOpen_ && contains(bounds("settlement-scroll"), pointer_)) drag_ = Drag::panel;
                    if (game && lifeOpen_ && contains(bounds("life-inspector"), pointer_)) drag_ = Drag::lifePanel;
                    if (game && !lifeModal_.empty() && (contains(bounds("life-tableau-body"), pointer_) ||
                            (lifeModal_ == "world" && contains(bounds("life-world-reading"), pointer_)) ||
                            (!lifeReadingMarkup_.empty() && contains(bounds("life-option-reading"), pointer_))))
                        drag_ = Drag::lifeTableau;
                    if (game && lifeOpen_ && life_.shop && !lifeRoute_ && contains(bounds("life-chart"), pointer_))
                        drag_ = Drag::lifeOffers;
                    if (helpPage_ == HelpPage::closed && shell_.screen() != Screen::game &&
                        contains(bounds("shell-panel"), pointer_)) drag_ = Drag::shell;
                }
                if (game && !touch_ && !overGraphInspector(pointer_) && beginShopDrag()) drag_ = Drag::shop;
                if (game && !dialog_ && lifeModal_.empty() && lifeRouteZoom_ > 1.f && drag_ == Drag::none &&
                    contains(bounds("life-route"), pointer_) && !contains(bounds("life-route-tools"), pointer_) &&
                    !(element("life-inspector").IsClassSet("shown") &&
                        contains(bounds("life-inspector"), pointer_))) drag_ = Drag::lifeRoute;
                if (const auto slot = game && !lifeOpen_ ? cardAt(pointer_) : std::nullopt;
                    !dialog_ && slot && snapshot && !selection_.destination && canStage(*snapshot, site) &&
                    !overGraphInspector(pointer_) && !(graphicsOpen_ && contains(bounds("map-graphics"), pointer_))) {
                    auto* card = element("board").GetChild(static_cast<int>(*slot));
                    draggedCard_ = card->GetAttribute<int>("data-id", static_cast<int>(*slot));
                    if (!site->cards[draggedCard_].id.empty()) drag_ = Drag::card;
                }
                context_.ProcessMouseButtonDown(0, 0);
            }
        } else if (pointerDown_) {
            pointerDown_ = false;
            if (drag_ == Drag::map) {
                const auto distance = std::hypot(pointer_.x - pressed_.x, pointer_.y - pressed_.y);
                if (!moved_ && !longPress_ && distance <= 4.f && !pressedRegion_.empty() &&
                    !chooseLifeRegion(pressedRegion_) && !chooseGarrison(pressedRegion_)) {
                    const bool doubleTap = touch_ && lastMapTapRegion_ == pressedRegion_ &&
                        SDL_GetTicks() - lastMapTapAt_ <= 330;
                    if ((event.button.clicks > 1 || doubleTap) && selection_.region == pressedRegion_ &&
                        selection_.selected(session_.displayed()) && !lifeOpen_) {
                        setSettlementScreen(true);
                        lastMapTapRegion_.clear();
                    } else {
                        selectRegion(pressedRegion_);
                        if (touch_) {
                            lastMapTapRegion_ = pressedRegion_;
                            lastMapTapAt_ = SDL_GetTicks();
                        }
                    }
                }
                pressedRegion_.clear();
            } else if (drag_ == Drag::graph) {
                releaseGraph();
            } else if (drag_ == Drag::wheel) {
                if (moved_) dragCalendar(pointer_);
                releaseCalendar();
            } else if (drag_ == Drag::overview) {
                panGraph(pointer_.x);
            } else {
                const auto shopDrop = drag_ == Drag::shop && moved_ ? shopControlAtPointer() : std::nullopt;
                if (longPress_ || (moved_ && drag_ != Drag::none)) context_.ProcessMouseLeave();
                context_.ProcessMouseButtonUp(0, 0);
                if (drag_ == Drag::shop) finishShopDrag(shopDrop);
                if (drag_ == Drag::card && moved_) {
                    const auto* snapshot = session_.displayed();
                    if (const auto target = cardAt(pointer_); target && snapshot && canStage(*snapshot, selection_.selected(snapshot))) {
                        auto staged = selection_;
                        if (staged.inspect(snapshot, draggedCard_) && staged.stage(snapshot, *target)) {
                            selection_ = std::move(staged);
                            notify("");
                        } else if (*target != draggedCard_) {
                            notify("This Practice cannot move to that slot. The slot is locked.", true);
                        }
                    }
                }
            }
            drag_ = Drag::none;
        }
    }
    if (event.type == SDL_EVENT_MOUSE_WHEEL && drag_ == Drag::none && !dialog_) {
        const SDL_FPoint at{event.wheel.mouse_x, event.wheel.mouse_y};
        const auto area = bounds("map");
        if (game && contains(plot(), at) && !session_.opening() && event.wheel.y != 0)
            zoomGraph(std::pow(1.65, -event.wheel.y), graphWindow_.at((at.x - plot().x) / plot().w));
        else if (game && !session_.opening() && overMap(at))
            map_.zoom(event.wheel.y, at, area);
        else context_.ProcessMouseWheel({-event.wheel.x, -event.wheel.y}, 0);
    }
    if (!pointerDown_ && event.type == SDL_EVENT_MOUSE_MOTION) {
        touch_ = event.motion.which == SDL_TOUCH_MOUSEID;
        longPress_ = false;
    }
    if (touch_ && !pointerDown_) {
        markersDirty_ |= !hoveredRegion_.empty();
        hoveredRegion_.clear();
        longPress_ = false;
    } else hoverMap(pointer_);
    refreshMapCursor();
    const auto target = drag_ == Drag::card && moved_ ? cardAt(pointer_) : std::nullopt;
    if (target != dropTarget_ || event.type == SDL_EVENT_MOUSE_BUTTON_UP) {
        dropTarget_ = target;
        if (auto* board = document_->GetElementById("board")) {
            for (int i = 0; i < board->GetNumChildren(); ++i) {
                auto& card = *board->GetChild(i);
                card.SetClass("dragging", drag_ == Drag::card && moved_ && static_cast<std::size_t>(i) == draggedCard_);
                card.SetClass("drop", dropTarget_ == static_cast<std::size_t>(i) &&
                    draggedCard_ != static_cast<std::size_t>(i) && !card.GetAttribute<bool>("data-locked", false));
            }
        }
    }
}

void View::cancelInput()
{
    primary_.reset();
    secondary_.reset();
    context_.ProcessMouseLeave();
    if (pointerDown_) context_.ProcessMouseButtonUp(0, 0);
    pointerDown_ = longPress_ = moved_ = false;
    if (drag_ == Drag::wheel) element(moonDrag_ ? "graph-moon" : "graph-sun").SetClass("dragging", false);
    drag_ = Drag::none;
    if (shopPressed_) finishShopDrag({});
    markersDirty_ |= !hoveredRegion_.empty();
    hoveredRegion_.clear();
    pressedRegion_.clear();
    refreshMapCursor();
    hoverSecond_.reset();
    dropTarget_.reset();
    if (auto* board = document_->GetElementById("board")) {
        for (int i = 0; i < board->GetNumChildren(); ++i) {
            board->GetChild(i)->SetClass("dragging", false);
            board->GetChild(i)->SetClass("drop", false);
        }
    }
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
    shell_.start(seed.GetValue());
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
    if (shell_.screen() == Screen::game && loadingVisible_) {
        if (op == "opening-cancel") shell_.cancelOpening();
        else if (op == "opening-retry") shell_.retryOpening();
        return;
    }
    if (shell_.screen() == Screen::game && openingTour_) {
        if (op == "opening-skip") finishOpeningTour();
        return;
    }
    if (op == "pause" && shell_.screen() == Screen::game) {
        shell_.pause();
        return;
    }
    if (op == "resume") {
        shell_.resume();
        return;
    }
    if (op == "opening-founder" || op == "opening-moon" || op == "opening-dismiss") {
        setOpeningGuide(false);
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
    if (shownOutcome_ && op != "run-browse" && op != "run-new" && op != "back" && op != "confirm") return;
    if (op.starts_with("cards-")) {
        activateCards(op, id);
        return;
    }
    if (cardOverlayOpen()) return;
    if (op.starts_with("run-")) {
        activateRun(op, id);
        return;
    }
    if (op == "coming-dark") {
        if (session_.displayed() && !session_.opening()) showComingDark(!chaosOpen_);
    } else if (op == "graphics") showGraphics(!graphicsOpen_);
    else if (op.starts_with("graphics-")) toggleGraphic(op);
    else if (op.starts_with("life-")) activateLife(op, id);
    else if (op.starts_with("settlement-")) activateSettlement(op, id);
    else if (op == "start" && shell_.screen() == Screen::title) startFromSeed();
    else if (op == "continue" && shell_.screen() == Screen::title) shell_.continueGame();
    else if (op == "load" && shell_.screen() == Screen::title) shell_.show(Screen::load);
    else if (op == "save" && !session_.busy() && session_.liveSnapshot()) shell_.show(Screen::save);
    else if (op == "title") returnToTitle();
    else if (op == "back-slots") shell_.backFromSlots();
    else if (op == "retry-save") shell_.retrySave();
    else if (op == "copy-diagnostics") shell_.copyDiagnostics();
    else if (op == "open-diagnostics") shell_.openDiagnosticsFolder();
    else if (op == "import" || op == "export") shell_.pickFile(SDL_GetRenderWindow(renderer_), op == "export");
    else if (op == "slot") {
        shell_.selectSlot(static_cast<Slot>(std::stoi(id)));
        if (const auto slot = shell_.overwrite()) {
            const auto& row = shell_.list().at(static_cast<std::size_t>(*slot));
            confirm(Confirmation::overwrite, "Overwrite slot " + std::to_string(static_cast<int>(*slot)) + "?",
                shell_.screen() == Screen::import ? "The imported run will replace this save." :
                    "The current run will replace this save.",
                row.metadata ? "Saved " + row.metadata->savedAt : row.error, "Overwrite save");
        }
    } else if (op == "motion") {
        reduced_ = !reduced_;
        persistPreferences();
    } else if (op == "zoom-reset") {
        map_.overview();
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
    } else if (op == "card") {
        if (pendingAction_ != "reform" && !selection_.inspect(session_.displayed(), std::stoul(id)))
            notify("There is no Practice in that slot.", true);
    } else if (op == "stage") {
        const auto* snapshot = session_.displayed();
        if (snapshot && canStage(*snapshot, selection_.selected(snapshot)) && selection_.stage(snapshot, std::stoul(id)))
            notify("");
        else notify(session_.previewing() ? "Return to Live to stage a Practice Reform." : "This Practice cannot move to that slot.", true);
    } else if (op == "undo") {
        if (pendingAction_ != "reform") selection_.destination.reset();
    } else if (op == "review") {
        reviewReform();
    } else if (op == "back") {
        shell_.cancelOverwrite();
        closeConfirmation();
    } else if (op == "confirm" && dialog_) {
        closeConfirmation();
        if (confirmation_ == Confirmation::overwrite) shell_.confirmOverwrite();
        else if (confirmation_ == Confirmation::title) shell_.returnToTitle();
        else if (confirmation_ == Confirmation::advanceRun) {
            if (confirmedAdvance_ && session_.advanceLive(*confirmedAdvance_)) {
                pendingAction_ = "run-advance";
                pendingGeneration_ = session_.generation();
            } else notify("The Live advance is no longer available.", true);
            confirmedAdvance_.reset();
        } else if (confirmation_ == Confirmation::newRun) {
            if (const auto* live = session_.liveSnapshot(); live && live->outcome) {
                hideRunOutcome();
                shell_.start("");
            }
        }
        else if (confirmation_ == Confirmation::garrison) confirmGarrison();
        else if (confirmation_ == Confirmation::life) {
            if (lifeConfirm_) submitLife(*lifeConfirm_);
            lifeConfirm_.reset();
        }
        else if (confirmation_ == Confirmation::shop) {
            if (lifeConfirm_) submitShop(*lifeConfirm_);
            lifeConfirm_.reset();
        }
        else if (selection_.card && selection_.destination &&
            session_.reorder(selection_.region, *selection_.card, *selection_.destination)) {
            pendingAction_ = "reform";
            pendingGeneration_ = session_.generation();
        } else {
            const auto reason = session_.previewing() ? "Return to Live to commit the staged order." :
                session_.busy() ? "A decision is already being applied." : "The staged order is no longer available.";
            notify(reason, true);
        }
    }
}

}
