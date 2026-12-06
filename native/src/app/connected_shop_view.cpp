#include "connected_view.hpp"
#include "connected_markup.hpp"

#include <algorithm>
#include <charconv>
#include <span>

namespace waffle::connected {
namespace {

using namespace markup;
using core::json::Value;
constexpr std::size_t offersPerPage = 3;

struct OfferTicket {
    const ShopItem* offer{};
    const ShopItem* receipt{};
};

// Generated offers share an ID prefix and end in their inventory position.
std::pair<std::string_view, int> inventoryPosition(std::string_view id)
{
    const auto colon = id.rfind(':');
    if (colon == id.npos) return {};
    int index{};
    const auto* end = id.data() + id.size();
    const auto result = std::from_chars(id.data() + colon + 1, end, index);
    if (result.ec != std::errc{} || result.ptr != end) return {};
    return {id.substr(0, colon), index};
}

std::vector<OfferTicket> offerTickets(const ShopReading& shop)
{
    std::vector<OfferTicket> tickets;
    for (const auto& offer : shop.offers)
        if (offer.kind != "practiceSlot") tickets.push_back({&offer});
    for (const auto& receipt : shop.staged) {
        if (receipt.kind == "practiceSlot") continue;
        const auto current = std::ranges::find_if(tickets, [&](const auto& ticket) {
            return ticket.offer && ticket.offer->id == receipt.id && !ticket.receipt;
        });
        if (current != tickets.end()) {
            current->receipt = &receipt;
            continue;
        }
        const auto [series, index] = inventoryPosition(receipt.id);
        const auto position = std::ranges::find_if(tickets, [&](const auto& ticket) {
            const auto [otherSeries, otherIndex] = inventoryPosition((ticket.offer ? ticket.offer : ticket.receipt)->id);
            return !series.empty() && series == otherSeries && index < otherIndex;
        });
        tickets.insert(position, {nullptr, &receipt});
    }
    return tickets;
}

std::string_view offerTitle(const ShopItem& item)
{
    std::string_view label = item.label;
    for (const std::string_view action : {"Build ", "Learn "}) {
        if (!label.starts_with(action)) continue;
        const auto name = label.substr(action.size());
        for (const std::string_view tier : {"Bronze ", "Silver ", "Gold ", "Diamond "})
            if (name.starts_with(tier)) return name.substr(tier.size());
    }
    return label;
}

}

const ShopItem* View::selectedOffer() const
{
    if (!life_.shop || shopSource_.first != "life-offer") return nullptr;
    const auto& offers = life_.shop->offers;
    const auto found = std::ranges::find(offers, shopSource_.second, &ShopItem::id);
    return found == offers.end() ? nullptr : &*found;
}

std::string View::shopArt(std::string_view id, std::string_view fit) const
{
    if (const auto art = sprites_.find(std::string(id)); art != sprites_.end())
        return "<div class=\"shop-art\" style=\"decorator:image(" + art->second + " " + std::string(fit) + ");\"></div>";
    return {};
}

const View::ShopTarget* View::shopTarget(const ShopControl& key) const
{
    const auto found = std::ranges::find(shopTargets_, key, &ShopTarget::control);
    return found == shopTargets_.end() ? nullptr : &*found;
}

std::string View::shopPieceControl(std::string_view op, std::string id, std::string caption,
    const ShopPiece* piece, bool locked, bool disabled, bool continuation) const
{
    const auto* target = shopTarget({std::string(op), id});
    const auto selected = piece && shopSource_.second == piece->id;
    const auto state = selected ? " chosen" : target ? (target->reason.empty() ? " valid-target" : " invalid-target") :
        locked ? " locked" : piece ? " occupied" : "";
    const auto pending = piece && (!piece->receipt.empty() || piece->moved);
    const auto help = target ? (target->reason.empty() ? target->consequence : target->reason) :
        (piece ? caption + " · " + piece->label : caption);
    const bool practice = op == "life-slot";
    return "<button class=\"button shop-cell" + std::string(state) + (pending ? " staged" : "") +
        "\" data-op=\"" + std::string(op) + "\" data-id=\"" + escape(id) + "\" data-help=\"" + escape(help) +
        "\" aria-label=\"" + escape(help) + "\"" +
        (piece ? " data-piece=\"" + escape(piece->id) + "\"" : "") +
        (disabled || (!piece && !target) ? " disabled=\"disabled\"" : "") + ">" +
        (practice && piece ? shopArt(piece->art, "cover") + "<span class=\"shop-cell-label\">" + escape(piece->label) + "</span>" : "") +
        (practice && !piece ? "<span class=\"shop-slot-mark\">" + std::string(locked ? "Locked" : "+") + "</span>" : "") +
        (pending && !continuation ? "<span class=\"shop-pending-mark\">Staged</span>" : "") + "</button>";
}

std::string View::shopOffers(bool disabled) const
{
    const auto& shop = *life_.shop;
    const auto tickets = offerTickets(shop);
    std::string html = "<div class=\"shop-fitting\"><div id=\"shop-market\"><div class=\"shop-rail\">";
    const auto start = shopPage_ * offersPerPage;
    const auto count = std::min(offersPerPage, tickets.size() - start);
    for (const auto& ticket : std::span(tickets).subspan(start, count)) {
        const auto& item = *(ticket.offer ? ticket.offer : ticket.receipt);
        const auto art = shopArt(item.art.empty() ? item.piece : item.art, "cover");
        const auto help = !item.reason.empty() ? item.reason : item.description.empty() ? item.label : item.description;
        const bool chosen = shopSource_ == ShopControl{"life-offer", item.id};
        const bool drag = ticket.offer && !disabled && item.reason.empty() &&
            (item.kind == "structure" || (item.kind == "practice" && item.mode != "remove"));
        const bool reorder = ticket.receipt && item.kind == "practice" && item.mode != "remove";
        std::string inspectId = ticket.offer ? item.id : "";
        if (!ticket.offer && !art.empty()) {
            for (const auto* board : {&shop.practices, &shop.structures, &shop.discarded, &shop.demolished}) {
                const auto piece = std::ranges::find(*board, item.id, &ShopPiece::receipt);
                if (piece != board->end()) {
                    inspectId = piece->id;
                    break;
                }
            }
        }
        const auto op = ticket.offer ? "life-offer" : reorder ? "life-receipt" : "cards-shop";
        const auto& id = !ticket.offer && !reorder ? inspectId : item.id;
        html += "<div class=\"shop-ticket\"><button class=\"button shop-offer" + std::string(chosen ? " chosen" : "") +
            (ticket.receipt ? " staged" : "") + (item.reason.empty() ? "" : " blocked") +
            "\" data-op=\"" + op + "\" data-id=\"" + escape(id) +
            "\" data-card-quick=\"true\" data-help=\"" + escape(help) + "\" aria-label=\"" + escape(item.label) +
            "\" aria-pressed=\"" + (chosen ? "true" : "false") + "\"" + (drag ? " data-shop-drag=\"true\"" : "") +
            (!ticket.offer && (disabled || (!reorder && inspectId.empty())) ? " disabled=\"disabled\"" : "") + ">" +
            "<span class=\"shop-offer-name\">" + escape(offerTitle(item)) + "</span><div class=\"shop-offer-face\">" +
            (art.empty() ? cardIcon(item.kind == "connection" ? "staff" : "prestige") : art) +
            (item.kind == "mandate" ? "<p>" + escape(item.description) + "</p>" : "") + "</div>";
        html += "<div class=\"shop-offer-quote\">" + costMarkup(ticket.receipt ? ticket.receipt->price : item.price,
            !ticket.receipt && !item.reason.empty());
        if (ticket.receipt && !ticket.receipt->description.empty())
            html += "<span class=\"shop-receipt-placement\">" + escape(ticket.receipt->description) + "</span>";
        html += "</div></button><div class=\"shop-ticket-actions\">";
        if (!inspectId.empty() && !art.empty()) html += button("cards-shop", inspectId, "Inspect", "shop-inspect", "Read " + item.label);
        if (ticket.receipt) html += button("life-undo-purchase", ticket.receipt->id, "Undo", "shop-undo", "Return " + item.label, disabled);
        html += "</div></div>";
    }
    html += "</div>";
    const auto pages = (tickets.size() + offersPerPage - 1) / offersPerPage;
    if (tickets.empty()) html += "<p class=\"quiet\">No card offers remain.</p>";
    html += "<div class=\"shop-rail-tools\">";
    if (!shopDraft_.empty()) html += button("life-revert", {}, "Undo last edit", "decision", {}, disabled);
    if (pages > 1) html += "<div class=\"shop-paging\">" +
        button("life-shop-page", "previous", "‹", "decision", "Previous offers", shopPage_ == 0) +
        "<span>" + std::to_string(shopPage_ + 1) + " / " + std::to_string(pages) + "</span>" +
        button("life-shop-page", "next", "›", "decision", "Next offers", shopPage_ + 1 == pages) + "</div>";
    html += "</div>" + shopDetail(disabled) + "</div><div class=\"shop-tableau\">";
    if (shop.realm) {
        html += "<h3>Realm board</h3><p class=\"quiet\">Replacement adds " + escape(shop.replacementPrice) +
            ".</p><div class=\"court-slots\">";
        for (std::size_t i = 0; i < shop.realm->size(); ++i) {
            const auto& slot = (*shop.realm)[i];
            const auto id = std::to_string(i);
            const auto* target = shopTarget({"life-mandate-slot", id});
            const bool staged = shop.stagedMandate == i;
            const auto label = slot.label.empty() ? (slot.active ? "Empty slot" : "Locked slot") : slot.label;
            std::string caption = "<strong>" + escape(label) + "</strong>";
            if (!slot.active && !slot.label.empty()) caption += "<small>Inactive</small>";
            if (staged && !shop.staged.empty())
                caption += "<small class=\"gold\">Staged " + escape(shop.staged.front().label) + "</small>";
            else if (target && slot.active)
                caption += slot.label.empty() ? "<small>Install</small>" :
                    "<small>Replace +" + escape(shop.replacementPrice) + "</small>";
            const auto help = target ? (target->reason.empty() ? target->consequence : target->reason) : slot.rule;
            html += "<button type=\"button\" class=\"button court-slot" +
                std::string(target && target->reason.empty() ? " valid-target" : "") +
                "\" data-op=\"life-mandate-slot\" data-id=\"" + id + "\" data-help=\"" + escape(help) + "\"" +
                (disabled || !target || !slot.active ? " disabled=\"disabled\"" : "") + ">" + caption + "</button>";
        }
        html += "</div>";
    } else html += shopBoard("life-slot", disabled) + shopBoard("life-origin", disabled);
    if (const auto* offer = selectedOffer(); offer && offer->kind == "practice" && offer->mode == "learn" && offer->reason.empty()) {
        html += "<div class=\"shop-tabs shop-placement-mode\">" +
            button("life-insert-mode", "replace", "Replace", shopInsert_ ? "decision" : "decision chosen",
                "Replace the Practice in the chosen slot.", disabled) +
            button("life-insert-mode", "insert", "Insert", shopInsert_ ? "decision chosen" : "decision",
                "Shift the board order. The last Practice is discarded if the board is full.", disabled) + "</div>";
    }
    html += "<p id=\"shop-target-preview\" class=\"shop-target-preview\"></p>";
    if (const auto* offer = selectedOffer(); offer && !offer->reason.empty())
        html += "<p class=\"blocked-reason\">" + escape(offer->reason) + "</p>";
    if (const auto* target = shopTarget({"life-purchase", {}}))
        html += button("life-purchase", {}, target->consequence, "decision", target->reason, disabled);
    else if (!shopTargets_.empty()) html += "<p class=\"quiet\">Choose a destination on the board.</p>";
    if (!shopSource_.first.empty()) html += button("life-clear-selection", {}, "Clear selection");
    html += "</div><div id=\"shop-recovery\" class=\"shop-recovery\">";
    if (const auto* discard = shopTarget({"life-scrap", {}}))
        html += button("life-scrap", {}, discard->consequence,
            discard->reason.empty() ? "decision valid-target" : "decision invalid-target", discard->reason, disabled);
    const auto& removed = shopConstruction_ ? shop.demolished : shop.discarded;
    for (const auto& piece : removed) {
        const auto label = escape("Recover " + piece.label);
        html += "<button class=\"button shop-recover" + std::string(shopSource_.second == piece.id ? " chosen" : "") +
            "\" data-op=\"life-recover\" data-id=\"" + escape(piece.id) + "\" data-help=\"" + label + "\" aria-label=\"" + label +
            (disabled ? "\" disabled=\"disabled" : "") + "\"><div class=\"shop-recovery-face\">" + shopArt(piece.art, "cover") +
            "</div><span>Recover " + escape(piece.label) + "</span></button>";
    }
    return html + "</div></div>";
}

std::string View::shopBoard(std::string_view op, bool disabled) const
{
    const auto& shop = *life_.shop;
    std::string html = op == "life-slot" ? "<div class=\"shop-strip shop-practices\">" :
        "<div class=\"shop-strip shop-construction\">";
    if (op == "life-slot") {
        for (std::size_t i = 0; i < shop.practices.size(); ++i) {
            const auto& piece = shop.practices[i];
            const auto unlockId = "practice-slot:" + std::to_string(i + 1);
            const auto unlock = std::ranges::find(shop.offers, unlockId, &ShopItem::id);
            const auto receipt = std::ranges::find(shop.staged, unlockId, &ShopItem::id);
            html += "<div class=\"shop-slot\">";
            html += shopPieceControl(op, std::to_string(i), "Slot " + std::to_string(i + 1) +
                (i >= shop.capacity ? " · Locked" : piece.id.empty() ? " · Empty" : ""),
                piece.id.empty() ? nullptr : &piece, i >= shop.capacity, disabled);
            if (unlock != shop.offers.end()) {
                html += "<button class=\"button shop-unlock" + std::string(unlock->reason.empty() ? "" : " blocked") +
                    "\" data-op=\"life-offer\" data-id=\"" + unlockId + "\" data-help=\"" +
                    escape(unlock->reason.empty() ? unlock->label : unlock->reason) + "\" aria-label=\"" + escape(unlock->label) +
                    "\">Unlock space<div>" + costMarkup(unlock->price, !unlock->reason.empty()) + "</div></button>";
            } else if (receipt != shop.staged.end()) {
                html += button("life-undo-purchase", receipt->id, "Undo unlock", "shop-unlock", "Relock this Practice slot", disabled);
            }
            html += "</div>";
        }
    } else {
        for (std::size_t i = 0; i < shop.cells.size();) {
            const auto piece = std::ranges::find(shop.structures, i, &ShopPiece::origin);
            const auto occupied = piece != shop.structures.end();
            const auto width = occupied ? std::clamp(piece->width, std::size_t{1}, shop.cells.size() - i) : 1;
            html += "<div class=\"shop-footprint" + std::string(occupied ? " occupied" : "") +
                "\" style=\"flex-grow:" + std::to_string(width) + ";\">";
            if (occupied) html += shopArt(piece->art, "cover") + "<span class=\"shop-cell-label\">" + escape(piece->label) + "</span>";
            for (std::size_t j = 0; j < width; ++j)
                html += shopPieceControl(op, std::to_string(i + j), "Space " + std::to_string(i + j + 1),
                    occupied ? &*piece : nullptr, false, disabled, j != 0);
            html += "</div>";
            i += width;
        }
    }
    html += "</div>";
    return html;
}

std::string View::shopDetail(bool disabled) const
{
    std::string html;
    for (std::size_t i = 0; i < life_.choices.size(); ++i) {
        const auto& choice = life_.choices[i];
        if (choice.command.kind == "vassalConfirmLifeNode") continue;
        html += button("life-choice", std::to_string(i), choice.label,
            "decision", choice.reason.empty() ? choice.detail : choice.reason, disabled);
        if (!choice.reason.empty()) html += "<p class=\"blocked-reason\">" + escape(choice.reason) + "</p>";
        else html += "<p class=\"quiet\">" + escape(choice.detail) + "</p>";
    }
    if (shopSource_.second.starts_with("practice:") || shopSource_.second.starts_with("structure:"))
        html += button("cards-shop", shopSource_.second, "Inspect card", "decision");
    return html + "<div id=\"shop-support\"></div>";
}

void View::refreshShopLayout(bool visible, bool disabled)
{
    if (shopOpen_ != visible) {
        shopOpen_ = visible;
        element("shop-layer").SetProperty("display", visible ? "block" : "none");
        if (!visible) clearDockAction();
    }
    if (!visible) return;

    const auto& shop = *life_.shop;
    element("shop-decision").SetClass("court-shop", shop.realm.has_value());
    const auto ticketCount = offerTickets(shop).size();
    shopPage_ = std::min(shopPage_, ticketCount == 0 ? 0 : (ticketCount - 1) / offersPerPage);
    const auto checkout = std::ranges::find_if(life_.choices, [](const auto& choice) {
        return choice.command.kind == "vassalConfirmLifeNode";
    });
    const bool blocked = checkout != life_.choices.end() && !checkout->reason.empty();
    const auto render = [&](const char* id, std::string& previous, std::string next) {
        if (previous == next) return;
        auto& target = element(id);
        const auto scroll = target.GetScrollTop();
        target.SetInnerRML(previous = std::move(next));
        target.SetScrollTop(scroll);
    };
    const auto tabs = shop.realm ? "" : "<div class=\"shop-tabs\">" +
        button("life-tableau", "practice", "Practices", shopConstruction_ ? "decision" : "decision chosen") +
        button("life-tableau", "structure", "Construction", shopConstruction_ ? "decision chosen" : "decision") + "</div>";
    const auto clear = shopDraft_.empty() ? "" : button("life-cancel-draft", {}, "Clear draft", "shop-clear-draft", {}, disabled);
    render("shop-heading", shopHeadingMarkup_, "<div class=\"shop-heading-copy\"><h2 id=\"shop-title\">" + escape(life_.decision) +
        "</h2><p class=\"quiet\">" + escape(shop.region) + " · " + escape(shop.funds) +
        (shop.stage.empty() ? "" : " · " + escape(shop.stage)) + "</p></div><div class=\"shop-total\">" +
        costMarkup(shop.checkoutPrice, blocked) + "</div>" + clear + tabs + "<div class=\"shop-navigation\">" + button("life-board", {}, "Settlement") +
        button("life-route", {}, "Minimize", "shop-minimize", "Return to the Life Map with this draft.") + "</div>");
    auto composer = shopOffers(disabled);
    if (composer != shopComposerMarkup_) {
        const auto scrollTop = [&](const char* id) {
            auto* rail = document_->GetElementById(id);
            return rail ? rail->GetScrollTop() : 0.f;
        };
        const auto marketScroll = scrollTop("shop-market");
        const auto recoveryScroll = scrollTop("shop-recovery");
        render("shop-composer", shopComposerMarkup_, std::move(composer));
        if (marketScroll) element("shop-market").SetScrollTop(marketScroll);
        if (recoveryScroll) element("shop-recovery").SetScrollTop(recoveryScroll);
    }
    const auto error = !shopError_.empty() ? shopError_ : blocked ? checkout->reason : std::string{};
    render("shop-checkout", shopCheckoutMarkup_, error.empty() ? "" :
        "<p class=\"blocked-reason\" role=\"alert\">" + escape(error) + "</p>");
    setDockAction(DockActionSlot::lowerRight, "Confirm", DockActionIcon::check, "life-shop-confirm",
        !disabled && checkout != life_.choices.end() && !blocked);
}


void View::resetShopSelection()
{
    shopSource_ = {};
    shopTargets_.clear();
    shopPressed_.reset();
    shopHoveredTarget_.reset();
    shopDragStarted_ = false;
    shopInsert_ = false;
    shopFocusBoard_ = false;
    shopSupportDirty_ = true;
    supportHover_.reset();
}

void View::selectShopSource(ShopControl source)
{
    if (!life_.shop || session_.previewing() || session_.busy()) return;
    const auto& shop = *life_.shop;
    shopSource_ = std::move(source);
    shopTargets_.clear();
    shopError_.clear();
    lifeDirty_ = true;
    shopSupportDirty_ = true;

    const auto command = [&](std::string kind, const std::string& id) {
        return LifeCommand{std::move(kind), {{"nodeId", Value(life_.current)}, {"offerId", Value(id)}}, {}};
    };
    const auto add = [&](std::string_view op, std::string id, LifeCommand action, std::string consequence,
                         std::string reason = {}) {
        if (reason.empty()) reason = shopDraft_.check(action);
        shopTargets_.push_back({{std::string(op), std::move(id)}, std::move(action),
            std::move(consequence), std::move(reason)});
    };

    const auto* offer = selectedOffer();
    const auto& [op, id] = shopSource_;
    if (offer && !offer->reason.empty()) return;
    if (offer && offer->kind == "mandate" && shop.realm) {
        for (std::size_t i = 0; i < shop.realm->size(); ++i) {
            const auto& slot = (*shop.realm)[i];
            if (!slot.active) continue;
            auto install = offer->command;
            install.payload.emplace_back("toIndex", Value(double(i)));
            const auto detail = slot.label.empty() ? "Stage " + offer->label + " in slot " + std::to_string(i + 1) :
                "Replace " + slot.label + " with " + offer->label + " · +" + shop.replacementPrice;
            add("life-mandate-slot", std::to_string(i), std::move(install), detail);
        }
        return;
    }
    if (offer && offer->kind != "structure" && (offer->kind != "practice" || offer->mode == "remove")) {
        add("life-purchase", {}, offer->command, "Stage offer");
        return;
    }

    const bool structure = offer ? offer->kind == "structure" : id.starts_with("structure:");
    shopConstruction_ = structure;
    if (structure) {
        const ShopPiece* piece = nullptr;
        if (!offer) {
            for (const auto* list : {&shop.structures, &shop.demolished}) {
                const auto found = std::ranges::find(*list, id, &ShopPiece::id);
                if (found != list->end()) piece = &*found;
            }
            if (!piece) return;
        }
        if (offer && !offer->spans.empty()) {
            const auto& span = offer->spans.front();
            const auto label = "Stage at space " + std::to_string(span.origin + 1);
            add("life-purchase", {}, offer->command,
                span.replacement.empty() ? label : label + " · Replaces " + span.replacement);
        }
        for (std::size_t i = 0; i < shop.cells.size(); ++i) {
            auto place = offer ? offer->command : command("vassalMoveShopStructure",
                piece->receipt.empty() ? piece->id : piece->receipt);
            place.payload.emplace_back("origin", Value(double(i)));
            const auto span = offer ? std::ranges::find(offer->spans, i, &ShopSpan::origin) :
                std::vector<ShopSpan>::const_iterator{};
            const auto width = piece ? piece->width : span == offer->spans.end() ? 1 : span->width;
            auto consequence = (offer ? offer->label + " in " : "Move " + piece->label + " to ") +
                (width == 1 ? "space " : "spaces ") + std::to_string(i + 1);
            if (width > 1) consequence += "–" + std::to_string(i + width);
            for (const auto& other : shop.structures) {
                if (piece && other.id == piece->id) continue;
                if (other.origin < i + width && i < other.origin + other.width)
                    consequence += " · Replaces " + other.label;
            }
            const auto same = piece && op != "life-recover" && i == piece->origin;
            add("life-origin", std::to_string(i), std::move(place), std::move(consequence),
                same ? "Already at this origin." : "");
        }
        if (piece && op != "life-recover") {
            if (!piece->receipt.empty()) {
                add("life-scrap", {}, command("vassalUndoShopPurchase", piece->receipt), "Return " + piece->label);
            } else {
                auto demolish = command("vassalMoveShopStructure", piece->id);
                demolish.payload.emplace_back("origin", Value());
                add("life-scrap", {}, std::move(demolish), "Demolish " + piece->label);
            }
        }
        return;
    }

    const bool receipt = op == "life-receipt";
    const auto card = std::ranges::find_if(shop.practices, [&](const auto& piece) {
        return receipt ? piece.receipt == id : piece.id == id;
    });
    const auto removed = std::ranges::find(shop.discarded, id, &ShopPiece::id);
    const auto order = std::ranges::find(shop.staged, id, &ShopItem::id);
    if (!offer && card == shop.practices.end() && removed == shop.discarded.end() && order == shop.staged.end()) return;
    const auto& label = offer ? offer->label : card != shop.practices.end() ? card->label :
        removed != shop.discarded.end() ? removed->label : order->label;
    for (std::size_t i = 0; i < shop.practices.size(); ++i) {
        auto move = offer ? offer->command : command("vassalReorderShopPurchase", id);
        move.payload.emplace_back("toIndex", Value(double(i)));
        const auto& victim = shop.practices[i];
        auto consequence = std::string(offer ? "Stage " : "Move ") + label + " to slot " + std::to_string(i + 1);
        if (offer && offer->mode == "learn" && !shopInsert_ && !victim.id.empty()) {
            move.payload.emplace_back("replacePracticeId", Value(victim.art));
            consequence += " · Discards " + victim.label;
        } else if (offer && offer->mode == "learn" && shopInsert_ && shop.capacity && i < shop.capacity &&
            std::ranges::all_of(std::span(shop.practices).first(shop.capacity), [](const auto& item) { return !item.id.empty(); })) {
            consequence += " · Discards " + shop.practices[shop.capacity - 1].label;
        } else if (removed != shop.discarded.end() && !victim.id.empty()) {
            consequence += " · Shifts the Practice order";
        }
        const auto same = !receipt && card != shop.practices.end() && i == card->origin;
        add("life-slot", std::to_string(i), std::move(move), std::move(consequence),
            same ? "Already in this slot." : "");
    }
    if (!offer && !receipt && card != shop.practices.end()) {
        if (!card->receipt.empty()) {
            add("life-scrap", {}, command("vassalUndoShopPurchase", card->receipt), "Return " + label);
        } else {
            auto discard = command("vassalReorderShopPurchase", id);
            discard.payload.emplace_back("toIndex", Value(5.0));
            add("life-scrap", {}, std::move(discard), "Discard " + label);
        }
    }
}

void View::stageShop(const LifeCommand& command)
{
    if (session_.previewing() || session_.busy()) return;
    shopError_ = shopDraft_.stage(command);
    lifeDirty_ = true;
    if (!shopError_.empty()) return;
    resetShopSelection();
    life_ = shopDraft_.reading();
    if (command.kind == "vassalSelectLifeOption" && life_.shop)
        shopConstruction_ = std::ranges::any_of(life_.shop->offers, [](const ShopItem& item) {
            return item.kind == "structure";
        });
}

void View::submitShop(const LifeCommand& command)
{
    shopError_ = session_.checkout(shopDraft_, command);
    lifeDirty_ = true;
    if (!shopError_.empty()) return;
    lastError_.clear();
    pendingAction_ = "shop";
    pendingGeneration_ = session_.generation();
    lifeFeedback_ = command.feedback;
    notify("");
}

bool View::activateShop(std::string_view op, const std::string& id)
{
    if (!life_.shop) return false;
    if (op == "life-shop-confirm") {
        const auto& choices = life_.choices;
        const auto checkout = std::ranges::find_if(choices, [](const auto& choice) {
            return choice.command.kind == "vassalConfirmLifeNode";
        });
        if (checkout != choices.end()) activateLife("life-choice", std::to_string(checkout - choices.begin()));
        return true;
    } else if (op == "life-shop-page") {
        if (id == "previous" && shopPage_ > 0) --shopPage_;
        else if (id == "next" && (shopPage_ + 1) * offersPerPage < offerTickets(*life_.shop).size()) ++shopPage_;
        resetShopSelection();
        element("shop-market").SetScrollTop(0);
    } else if (op == "life-tableau") {
        resetShopSelection();
        shopConstruction_ = id == "structure";
    } else if (op == "life-clear-selection") {
        resetShopSelection();
        shopError_.clear();
    } else if (session_.previewing() || session_.busy()) {
        return false;
    } else if (op == "life-insert-mode") {
        shopInsert_ = id == "insert";
        selectShopSource(shopSource_);
    } else if (op == "life-cancel-draft" || op == "life-revert") {
        if (op == "life-cancel-draft") shopDraft_ = session_.shopDraft();
        else shopDraft_.undo();
        resetShopSelection();
        shopError_.clear();
        life_ = shopDraft_.reading();
    } else if (const auto* target = shopTarget({std::string(op), id})) {
        if (!target->reason.empty()) shopError_ = target->reason;
        else {
            const auto command = target->command;
            stageShop(command);
        }
    } else if (op == "life-offer" || op == "life-receipt" || op == "life-recover") {
        shopInsert_ = false;
        selectShopSource({std::string(op), id});
        if (op != "life-recover" && !shopTargets_.empty()) {
            element("shop-market").SetScrollTop(0);
        }
        if (const auto* focus = context_.GetFocusElement())
            shopFocusBoard_ = focus->IsPseudoClassSet("focus-visible");
    } else if (op == "life-slot" || op == "life-origin") {
        const auto index = std::stoul(id);
        if (op == "life-slot" && index < life_.shop->practices.size()) {
            const auto& card = life_.shop->practices[index];
            if (!card.id.empty()) selectShopSource({"life-piece", card.id});
        } else if (op == "life-origin") {
            const auto found = std::ranges::find_if(life_.shop->structures, [&](const auto& card) {
                return index >= card.origin && index < card.origin + card.width;
            });
            if (found != life_.shop->structures.end()) selectShopSource({"life-piece", found->id});
        }
    } else if (op == "life-undo-purchase") {
        const auto item = std::ranges::find(life_.shop->staged, id, &ShopItem::id);
        if (item != life_.shop->staged.end()) {
            const auto command = item->command;
            stageShop(command);
        }
    } else return false;
    lifeDirty_ = true;
    return true;
}

std::optional<View::ShopControl> View::shopControlAtPointer() const
{
    for (auto* el = context_.GetHoverElement(); el; el = el->GetParentNode()) {
        if (el->HasAttribute("data-op"))
            return ShopControl{el->GetAttribute<Rml::String>("data-op", ""), el->GetAttribute<Rml::String>("data-id", "")};
    }
    return {};
}

void View::refreshShopSupport(bool pointerMoved)
{
    if (!shopOpen_) return;
    auto* target = document_->GetElementById("shop-support");
    if (!target || !lifeOpen_ || !life_.shop || lifeRoute_ || session_.previewing()) return;
    // Keep the reading while the offer rail scrolls under a stationary pointer.
    auto hover = supportHover_;
    if (touch_ || cardOverlayOpen() || dialog_) hover.reset();
    else if (pointerMoved) hover = shopControlAtPointer();
    else if (shopSupportDirty_) hover.reset();
    if (hover && hover->first != "life-offer" && hover->first != "life-origin" && hover->first != "life-purchase") hover.reset();
    const bool changed = shopSupportDirty_ || hover != supportHover_;
    if (changed) {
        if (shopSupportDirty_) stagedSupport_ = shopDraft_.supportChanges();
        shopSupportDirty_ = false;
        supportHover_ = hover;
        std::optional<LifeCommand> placement;
        std::string placementDetail;
        const auto* selected = selectedOffer();
        const bool structure = selected ? selected->kind == "structure" : shopSource_.second.starts_with("structure:");
        const auto* hoveredTarget = structure && hover ? shopTarget(*hover) : nullptr;
        if (hoveredTarget && hoveredTarget->reason.empty()) {
            placement = hoveredTarget->command;
            placementDetail = hoveredTarget->consequence;
        }
        if (!placement && hover && hover->first == "life-offer") {
            const auto& offers = life_.shop->offers;
            const auto hovered = std::ranges::find(offers, hover->second, &ShopItem::id);
            if (hovered != offers.end() && hovered->kind == "structure" && hovered->reason.empty() && !hovered->spans.empty())
                placement = hovered->command;
        }
        if (!placement && !hoveredTarget && selected && selected->kind == "structure") {
            const auto* slot = shopTarget({"life-purchase", {}});
            if (slot && slot->reason.empty()) {
                placement = slot->command;
                placementDetail = slot->consequence;
            }
        }
        shopSupportMarkup_.clear();
        if (placement) shopSupportMarkup_ = "<h3>Placement preview</h3>" +
            (placementDetail.empty() ? "" : "<p class=\"quiet\">" + escape(placementDetail) + "</p>") +
            supportMarkup(shopDraft_.supportChanges(&*placement));
        if (!stagedSupport_.empty()) shopSupportMarkup_ += "<h3>Staged changes</h3>" + supportMarkup(stagedSupport_);
    }
    if (changed || shopSupportElement_.get() != target) {
        target->SetInnerRML(shopSupportMarkup_);
        shopSupportElement_ = target->GetObserverPtr();
    }
}

bool View::beginShopDrag()
{
    if (!lifeOpen_ || !life_.shop || lifeRoute_ || dialog_ || session_.busy() || session_.previewing()) return false;
    for (auto* el = context_.GetHoverElement(); el; el = el->GetParentNode()) {
        const auto op = el->GetAttribute<Rml::String>("data-op", "");
        if (op.empty()) continue;
        if (el->HasAttribute("data-piece"))
            shopPressed_ = ShopControl{"life-piece", el->GetAttribute<Rml::String>("data-piece", "")};
        else if (el->HasAttribute("data-shop-drag") || op == "life-recover" || op == "life-receipt")
            shopPressed_ = ShopControl{op, el->GetAttribute<Rml::String>("data-id", "")};
        return shopPressed_.has_value();
    }
    return false;
}

void View::updateShopDrag()
{
    if (!shopPressed_ || !moved_) return;
    if (!shopDragStarted_) {
        shopDragStarted_ = true;
        if (shopSource_ != *shopPressed_) shopInsert_ = false;
        selectShopSource(*shopPressed_);
        element("shop-market").SetScrollTop(0);
    }
    auto* hover = context_.GetHoverElement();
    while (hover && !hover->HasAttribute("data-op")) hover = hover->GetParentNode();
    const auto key = shopControlAtPointer();
    const auto* target = key ? shopTarget(*key) : nullptr;
    if (auto* previous = shopHoveredTarget_.get(); previous && previous != hover)
        previous->SetClass("drop-hover", false);
    shopHoveredTarget_ = target && hover ? hover->GetObserverPtr() : Rml::ObserverPtr<Rml::Element>{};
    if (target && hover) hover->SetClass("drop-hover", true);
    if (auto* readout = document_->GetElementById("shop-target-preview"))
        readout->SetInnerRML(target ? escape(target->reason.empty() ? target->consequence : target->reason) : "");
}

void View::finishShopDrag(std::optional<ShopControl> key)
{
    if (auto* hover = shopHoveredTarget_.get()) hover->SetClass("drop-hover", false);
    shopHoveredTarget_.reset();
    shopPressed_.reset();
    if (shopDragStarted_ && key && shopTarget(*key)) activateShop(key->first, key->second);
    shopDragStarted_ = false;
    lifeDirty_ = true;
}



}
