#include "connected_view.hpp"
#include "connected_development.hpp"

#include <algorithm>
#include <charconv>
#include <cctype>
#include <cmath>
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
        if (shop.realm && shop.stagedOfferIndex && *shop.stagedOfferIndex <= tickets.size()) {
            tickets.insert(tickets.begin() + *shop.stagedOfferIndex, {nullptr, &receipt});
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

// A staged piece lives in exactly one place. Its receipt follows the draft
// order (including moves), not the position originally requested at purchase.
std::string receiptLocation(const ShopReading& shop, const ShopItem& receipt)
{
    if (shop.stagedMandate && receipt.kind == "mandate")
        return "Seat " + std::to_string(*shop.stagedMandate + 1);
    const auto slot = std::ranges::find(shop.practices, receipt.id, &ShopPiece::receipt);
    if (slot != shop.practices.end()) return "Slot " + std::to_string(slot - shop.practices.begin() + 1);
    const auto building = std::ranges::find(shop.structures, receipt.id, &ShopPiece::receipt);
    if (building != shop.structures.end()) {
        const auto first = std::to_string(building->origin + 1);
        return building->width == 1 ? "Space " + first :
            "Spaces " + first + "–" + std::to_string(building->origin + building->width);
    }
    if (std::ranges::find(shop.discarded, receipt.id, &ShopPiece::receipt) != shop.discarded.end())
        return "Discarded";
    return {};
}

// The full, spoken price stays on the accessible label and at checkout.
// Keep a three-part calendar together on a single detachable price plate.
std::string ticketTime(const ShopCost& price)
{
    if (price.time.size() < 16) return price.time;
    const auto [years, moons, phases] = price.parts;
    std::string time;
    const auto part = [&](double count, std::string_view unit) {
        if (!count) return;
        if (!time.empty()) time += "  ";
        time += number(count) + " " + std::string(unit);
    };
    part(years, "yr");
    part(moons, "mo");
    part(phases, phases == 1 ? "phase" : "phases");
    return time.empty() ? price.time : time;
}

std::string pixels(float n) { return std::to_string(n) + "px"; }

SDL_FRect borderBox(Rml::Element& element)
{
    const auto position = element.GetAbsoluteOffset(Rml::BoxArea::Border);
    const auto size = element.GetBox().GetSize(Rml::BoxArea::Border);
    return {position.x, position.y, size.x, size.y};
}

std::string previewBox(SDL_FRect area, SDL_FRect layer, std::string_view classes, std::string content = {})
{
    return "<div class=\"" + std::string(classes) + "\" style=\"left:" + pixels(area.x - layer.x) +
        ";top:" + pixels(area.y - layer.y) + ";width:" + pixels(area.w) + ";height:" + pixels(area.h) +
        ";\">" + std::move(content) + "</div>";
}

bool sameShopPiece(const ShopPiece& a, const ShopPiece& b)
{
    return a.id == b.id && a.receipt == b.receipt && a.origin == b.origin && a.width == b.width &&
        a.tier == b.tier && a.moved == b.moved;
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

std::string View::shopFace(std::string_view id, std::string_view tier) const
{
    if (const auto face = session_.pieceFace(id, tier)) return pieceFace(*face);
    return shopArt(id, "cover");
}

const View::ShopTarget* View::shopTarget(const ShopControl& key) const
{
    const auto found = std::ranges::find(shopTargets_, key, &ShopTarget::control);
    return found == shopTargets_.end() ? nullptr : &*found;
}

std::string View::shopPieceControl(std::string_view op, std::string id, std::string caption,
    const ShopPiece* piece, bool locked, bool disabled, const DevelopmentStep* unlock) const
{
    if (unlock) {
        const auto title = "Practice slot " + std::to_string(unlock->slots);
        return "<button class=\"button shop-cell locked growth-slot\" data-op=\"help-pin\" data-id=\"" +
            title + "\" data-unlock=\"" + id + "\" data-help=\"" + escape(unlockHelp(*unlock)) +
            "\" aria-label=\"" + escape(unlockHelp(*unlock)) + "\"" +
            (disabled ? " disabled=\"disabled\"" : "") + ">" + foundation(*unlock, true) + "</button>";
    }
    const auto* target = locked ? nullptr : shopTarget({std::string(op), id});
    const auto selected = piece && shopSource_.second == piece->id;
    const auto state = selected ? " chosen" : target ? (target->reason.empty() ? " valid-target" : " invalid-target") :
        locked ? " locked" : piece ? " occupied" : "";
    const auto pending = piece && (!piece->receipt.empty() || piece->moved);
    const auto help = target ? (target->reason.empty() ? target->consequence : target->reason) :
        (piece ? caption + " · " + piece->label : caption);
    const bool practice = op == "life-slot";
    const bool open = practice && !piece && !locked && life_.shop && life_.shop->stage;
    return "<button class=\"button shop-cell" + std::string(state) + (pending ? " staged" : "") +
        (practice && piece ? " shop-practice-card" : open ? " open-practice" : "") +
        "\" data-op=\"" + std::string(op) + "\" data-id=\"" + escape(id) + "\" data-help=\"" + escape(help) +
        "\" aria-label=\"" + escape(help) + "\"" +
        (piece ? " data-piece=\"" + escape(piece->id) + "\" data-card=\"" + escape(piece->art + "|" + piece->tier) + "\"" : "") +
        (disabled || (!piece && !target) ? " disabled=\"disabled\"" : "") + ">" +
        (practice && piece ? "<div class=\"shop-practice-pose\">" + shopFace(piece->art, piece->tier) + "</div>" : "") +
        (open ? "<div class=\"open-inscription\"><strong>" + escape(caption) +
            "</strong><span>" + (target && target->reason.empty() ? "Place here" : "Open") + "</span></div>" :
            practice && !piece ? "<span class=\"shop-slot-mark\">" +
            std::string(locked ? "Locked" : "+") + "</span>" :
            !practice && !piece && !locked ? "<span class=\"plot-mark\"></span>" : "") +
        (practice && pending && !(target && target->reason.empty() && life_.shop->stage) ? "<span class=\"shop-pending-mark\">" +
            std::string(piece->receipt.empty() ? "Moved" : "New") + "</span>" : "") + "</button>";
}

std::string View::shopOffers(bool disabled) const
{
    const auto& shop = *life_.shop;
    const auto tickets = offerTickets(shop);
    const bool openSeat = shop.realm && std::ranges::any_of(*shop.realm, [](const auto& slot) {
        return slot.active && slot.id.empty();
    });
    std::string html = "<div class=\"shop-fitting\"><div id=\"shop-market\">";
    if (shop.realm && !shop.offers.empty()) {
        const auto* offer = selectedOffer();
        const auto prompt = shop.stagedMandate ? "Mandate placed" :
            offer && offer->reason.empty() ? "Choose a seat on the Realm board" : "Choose one Mandate";
        html += "<p class=\"court-invitation\">" + std::string(prompt) + "</p>";
    }
    const auto start = std::min(shopPage_ * offersPerPage, tickets.size());
    const auto count = std::min(offersPerPage, tickets.size() - start);
    const auto page = std::span(tickets).subspan(start, count);
    // Count printed lines, not just resources. Monster pressure needs two
    // lines on a phone. Fit the whole shelf to its deepest price tag.
    int priceRows = 2;
    for (const auto& ticket : page) {
        const auto& price = (ticket.receipt ? ticket.receipt : ticket.offer)->price;
        priceRows = std::max(priceRows, (price.prestige != 0) + (price.currency != 0) +
            (price.pressure != 0 ? 2 : 0) + !price.time.empty());
    }
    html += "<div class=\"shop-rail\" data-price-rows=\"" + std::to_string(priceRows) + "\">";
    for (const auto& ticket : page) {
        const auto& item = *(ticket.offer ? ticket.offer : ticket.receipt);
        const auto& piece = item.art.empty() ? item.piece : item.art;
        // The card travels to the board. Only the comparison and price
        // belong to the market. Never substitute a crop of the painting.
        const auto location = ticket.receipt ? receiptLocation(shop, *ticket.receipt) : std::string{};
        const bool issued = !location.empty();
        const auto art = issued ? std::string{} : shopFace(piece, item.tier);
        const bool physical = !shop.realm && (issued || (!art.empty() && (item.kind == "practice" || item.kind == "structure")));
        const auto picture = issued ?
            "<div class=\"shop-receipt\"><span class=\"receipt-seal\"></span><strong>" +
                escape(location) + "</strong><span>" + escape(offerTitle(item)) + "</span></div>" :
            item.kind == "mandate" && item.id.starts_with("court:") ?
            "<div class=\"mandate-art\" data-mandate=\"" + escape(item.id.substr(6)) + "\"></div>" :
            item.kind == "connection" ? "<div class=\"shop-art path-travel\"></div>" :
            art.empty() ? cardIcon("prestige") : art;
        const auto help = !item.reason.empty() ? item.reason : item.description.empty() ? item.label : item.description;
        const bool chosen = shopSource_ == ShopControl{"life-offer", item.id};
        const bool drag = ticket.offer && !disabled && item.reason.empty() &&
            (item.kind == "structure" || item.kind == "practice");
        const bool reorder = ticket.receipt && item.kind == "practice" && item.mode != "remove";
        std::string inspectId = ticket.offer ? item.id : "";
        if (!ticket.offer && (issued || !art.empty())) {
            for (const auto* board : {&shop.practices, &shop.structures, &shop.discarded, &shop.demolished}) {
                const auto piece = std::ranges::find(*board, item.id, &ShopPiece::receipt);
                if (piece != board->end()) {
                    inspectId = piece->id;
                    break;
                }
            }
        }
        // Tap the painting to inspect, drag it to place, or use the price below.
        const bool inspectable = !inspectId.empty() && (issued || !art.empty());
        const auto op = ticket.offer ? (inspectable ? "cards-shop" : "life-offer") : reorder ? "life-receipt" : "cards-shop";
        const auto& id = ticket.offer ? (inspectable ? inspectId : item.id) : !reorder ? inspectId : item.id;
        html += "<div class=\"shop-ticket" + std::string(physical ? " piece-ticket" : "") + (issued ? " issued" : "") +
            "\" data-shop-ticket=\"" + escape(item.id) +
            "\"><button class=\"button shop-offer" + std::string(chosen ? " chosen" : "") +
            (ticket.receipt ? " staged" : "") + (item.reason.empty() ? "" : " blocked") +
            "\" data-op=\"" + op + "\" data-id=\"" + escape(id) +
            "\" data-card-quick=\"true\" data-help=\"" + escape(help) + "\" aria-label=\"" +
            escape((inspectable && ticket.offer ? "Inspect " : "") + item.label) +
            (physical && inspectable ? "\" data-card=\"" + escape(piece + "|" + item.tier) : std::string{}) +
            "\" aria-pressed=\"" + (chosen ? "true" : "false") + "\"" +
            (drag ? " data-shop-drag=\"true\" data-drag-op=\"life-offer\" data-drag-id=\"" + escape(item.id) + "\"" : "") +
            (!ticket.offer && (disabled || (!reorder && inspectId.empty())) ? " disabled=\"disabled\"" : "") + ">" +
            "<div class=\"shop-offer-face\">" + picture + "</div><div class=\"shop-caption\">";
        if (issued && shop.realm) {
            html += "<strong>In draft</strong><span>" + escape(ticket.receipt->description) + "</span>";
        } else if (issued) {
            html += "<strong>In draft</strong><span>" + std::string(reorder ? "Move on board" : "View rules") + "</span>";
        } else if (physical) {
            if (!item.tier.empty())
                html += "<span class=\"shop-tier " + escape(item.tier) + "\">" + escape(item.tier) + "</span>";
            html += "<span class=\"shop-benefit\">" + escape(item.benefit) + "</span><span class=\"shop-timing\">" +
                escape(item.timing) + "</span>";
            if (!item.condition.empty()) html += "<span class=\"shop-condition\">" + escape(item.condition) + "</span>";
        } else {
            html += "<span class=\"shop-offer-name\">" + escape(offerTitle(item)) + "</span>";
            if (!item.description.empty()) html += "<span class=\"shop-rule\">" + escape(item.description) + "</span>";
        }
        html += "</div></button>";
        const auto& price = ticket.receipt ? ticket.receipt->price : item.price;
        // Keep the quote an independent touch target. The illustration still
        // inspects or drags, even if today's funds cannot cover the price.
        const bool unavailable = !ticket.receipt && !item.reason.empty();
        const auto& cost = ticket.receipt ? ticket.receipt->cost : item.cost;
        auto quote = shop.realm ? (openSeat && !ticket.receipt ? "From " : "") +
            number(price.prestige) + " Prestige" : cost;
        if (physical && !price.time.empty() && quote.ends_with(price.time))
            quote.replace(quote.size() - price.time.size(), price.time.size(), ticketTime(price));
        // Keep each number with its unit. Stack currencies and time on
        // separate lines so a wrapped divider never looks like a decimal.
        for (std::size_t i = 1; i < quote.size(); ++i)
            if (quote[i] == ' ' && std::isdigit(static_cast<unsigned char>(quote[i - 1])))
                quote.replace(i, 1, "\u00a0");
        auto quoteHtml = escape(quote);
        if (physical) {
            constexpr std::string_view separator = " · ";
            for (auto pos = quoteHtml.find(separator); pos != std::string::npos; pos = quoteHtml.find(separator, pos))
                quoteHtml.replace(pos, separator.size(), "<br/>");
        }
        const std::string action = ticket.receipt ? "Undo purchase" : unavailable ? item.blockedLabel : chosen ? "Selected" : "Choose";
        const auto operation = ticket.receipt ? "life-undo-purchase" : "life-offer";
        const auto helpText = unavailable ? item.reason : (ticket.receipt ? "Undo " + item.label + " · " + cost : cost);
        html += "<div class=\"shop-cost" + std::string(ticket.receipt ? " shop-ticket-actions" : "") +
            "\"><button class=\"button offer-price" +
            std::string(ticket.receipt ? " shop-undo selected" : unavailable ? " unaffordable" : chosen ? " selected" : "") +
            "\" data-op=\"" + operation + "\" data-id=\"" + escape(item.id) + "\" aria-label=\"" +
            escape(action + " " + item.label + " · " + cost) + "\" data-help=\"" + escape(helpText) + "\"" +
            (disabled ? " disabled=\"disabled\"" : "") + "><strong>" + action + "</strong><span>" +
            quoteHtml + "</span></button></div>";
        if (ticket.receipt && !issued && !shop.realm && !ticket.receipt->description.empty())
            html += "<span class=\"shop-receipt-placement\">" + escape(ticket.receipt->description) + "</span>";
        html += "</div>";
    }
    html += "</div>";
    const auto pages = (tickets.size() + offersPerPage - 1) / offersPerPage;
    if (tickets.empty()) html += "<p class=\"quiet\">No card offers remain.</p>";
    html += "<div class=\"shop-rail-tools\">";
    if (pages > 1) html += "<div class=\"shop-paging\">" +
        button("life-shop-page", "previous", "‹", "decision", "Previous offers", shopPage_ == 0) +
        "<span>" + std::to_string(shopPage_ + 1) + " / " + std::to_string(pages) + "</span>" +
        button("life-shop-page", "next", "›", "decision", "Next offers", shopPage_ + 1 == pages) + "</div>";
    html += "</div><div id=\"shop-support\"></div></div><div class=\"shop-tableau\">";
    if (shop.realm) {
        const auto seats = static_cast<std::size_t>(std::ranges::count(*shop.realm, true, &MandateCard::active));
        const auto price = openSeat ? "Install for " + shop.installation + " Prestige · Replace for " :
            "All seats filled · Replace for ";
        html += "<h3>Realm board · " + std::to_string(seats) + " active seats</h3><p class=\"court-price\">" +
            price + shop.replacement + " Prestige</p><div class=\"court-slots" +
            std::string(shop.realm->size() > 3 ? " court-list" : "") + "\">";
        for (std::size_t i = 0; i < shop.realm->size(); ++i) {
            const auto& slot = (*shop.realm)[i];
            const auto id = std::to_string(i);
            const auto* target = shopTarget({"life-mandate-slot", id});
            const bool staged = shop.stagedMandate == i && !shop.staged.empty();
            const auto seat = "Seat " + std::to_string(i + 1);
            auto name = slot.label.empty() ? seat : slot.label;
            auto art = slot.id;
            auto detail = slot.rule;
            std::string status;
            if (!slot.active) {
                status = "Inactive";
                const auto missing = i + 1 - seats;
                detail = missing == 1 ? "Hold one more Town or City." :
                    "Hold " + std::to_string(missing) + " more Towns or Cities.";
            } else if (staged) {
                const auto& draft = shop.staged.front();
                name = draft.label;
                art = draft.id.substr(6);
                status = "Staged";
                detail = slot.label.empty() ? "Install in " + seat : "Replaces " + slot.label;
            } else {
                if (!slot.id.empty()) status = "+" + std::to_string(slot.income) + " last Moon";
                if (target) {
                    detail = slot.id.empty() ? "Install · " + shop.installation + " Prestige" :
                        "Replace · " + shop.replacement + " Prestige";
                    if (!target->reason.empty()) detail += " · " + target->reason;
                } else if (slot.id.empty()) detail = "Available";
            }
            const auto picture = art.empty() ? "<span class=\"vacant-banner\"></span>" :
                "<div class=\"mandate-art\" data-mandate=\"" + escape(art) + "\"></div>";
            auto caption = picture + "<div class=\"seat-name\"><strong>" + escape(name) + "</strong>";
            if (!status.empty()) caption += "<span class=\"seat-income\">" + escape(status) + "</span>";
            caption += "</div><small>" + escape(detail) + "</small>";
            const auto help = staged ? shop.staged.front().description :
                target ? (target->reason.empty() ? target->consequence : target->reason) : slot.rule;
            html += "<button type=\"button\" class=\"button court-slot" +
                std::string(!art.empty() && slot.active ? " occupied" : "") +
                std::string(staged ? " staged" : !target ? "" : target->reason.empty() ? " valid-target" : " invalid-target") +
                "\" data-op=\"life-mandate-slot\" data-id=\"" + id + "\" data-help=\"" + escape(help) + "\"" +
                (disabled || !target || !slot.active ? " disabled=\"disabled\"" : "") + ">" + caption + "</button>";
        }
        html += "</div>";
    } else html += shopBoard("life-slot", disabled) + shopBoard("life-origin", disabled);
    html += "<p id=\"shop-target-preview\" class=\"shop-target-preview\"></p><div class=\"shop-commands\">";
    if (const auto* offer = selectedOffer(); offer && offer->kind == "practice" && offer->mode == "learn" && offer->reason.empty()) {
        html += "<div class=\"shop-tabs shop-placement-mode\">" +
            button("life-insert-mode", "replace", "Replace", shopInsert_ ? "decision" : "decision chosen",
                "Replace the Practice in the chosen slot.", disabled) +
            button("life-insert-mode", "insert", "Insert", shopInsert_ ? "decision chosen" : "decision",
                "Shift the board order. The last Practice is discarded if the board is full.", disabled) + "</div>";
    }
    if (shop.stage && !shop.realm && shopSource_.first.empty()) {
        std::string added, removed;
        for (std::size_t i = 0; i < shop.practices.size(); ++i) {
            const auto& card = shop.practices[i];
            if (card.receipt.empty()) continue;
            if (!added.empty()) added += " · ";
            added += card.label + " in slot " + std::to_string(i + 1);
        }
        for (const auto& card : shop.discarded) {
            if (!removed.empty()) removed += " · ";
            removed += card.label;
        }
        html += "<div class=\"draft-ledger\">";
        if (!added.empty()) html += "<p><strong>Install</strong>" + escape(added) + "</p>";
        if (!removed.empty()) html += "<p><strong>Remove</strong>" + escape(removed) + "</p>";
        if (added.empty() && removed.empty()) {
            html += "<p><strong>" + escape(shop.stage->name) + "</strong>" + std::to_string(shop.stage->slots) +
                " Practice slots · " + escape(shop.stage->tier) + " offers</p>";
            if (const auto* step = practiceUnlock(shop.capacity))
                html += "<p>Reach " + escape(step->name) + " for slot " + std::to_string(step->slots) +
                    " and " + escape(step->tier) + " offers.</p>";
        }
        html += "</div>";
    }
    if (const auto* offer = selectedOffer(); offer && !offer->reason.empty())
        html += "<p class=\"blocked-reason\">" + escape(offer->reason) + "</p>";
    if (const auto* target = shopTarget({"life-purchase", {}}))
        html += button("life-purchase", {}, target->consequence, "decision", target->reason, disabled);
    else if (!shopTargets_.empty()) {
        auto guidance = shop.realm && selectedOffer() ? "Place " + selectedOffer()->label + "." :
            std::string("Choose a destination on the board.");
        if (const auto* offer = selectedOffer(); offer && offer->kind == "practice" && offer->mode == "learn") {
            const auto unlocked = std::span(shop.practices).first(std::min(shop.capacity, shop.practices.size()));
            const bool full = !unlocked.empty() && std::ranges::none_of(unlocked, [](const auto& p) { return p.id.empty(); });
            if (shopInsert_) {
                guidance = "Choose where to insert.";
                if (full) guidance += " Discards " + unlocked.back().label + ".";
            } else guidance = full ? "Tap the Practice to replace." : "Tap a slot to place or replace.";
        }
        html += "<p class=\"quiet\">" + escape(guidance) + "</p>";
    }
    if (shopSource_.second.starts_with("practice:") || shopSource_.second.starts_with("structure:"))
        html += button("cards-shop", shopSource_.second, "Full details", "decision");
    if (!shopSource_.first.empty()) html += button("life-clear-selection", {}, "Cancel", "decision", "Clear the selected card. Keep other draft changes.");
    html += "</div></div><div id=\"shop-recovery\" class=\"shop-recovery\">";
    const auto* discard = shopTarget({"life-scrap", {}});
    if (discard)
        html += button("life-scrap", {}, discard->consequence,
            discard->reason.empty() ? "decision valid-target" : "decision invalid-target", discard->reason, disabled);
    const auto& removed = shopConstruction_ ? shop.demolished : shop.discarded;
    if (removed.empty() && !discard) {
        html += "<div class=\"shop-recovery-empty\"><span>" +
            std::string(shopConstruction_ ? "Drag a building here to demolish" : "Drag a Practice here to discard") + "</span></div>";
    }
    for (const auto& piece : removed) {
        const auto label = escape("Recover " + piece.label);
        html += "<button class=\"button shop-recover" + std::string(shopSource_.second == piece.id ? " chosen" : "") +
            "\" data-op=\"life-recover\" data-id=\"" + escape(piece.id) + "\" data-help=\"" + label + "\" aria-label=\"" + label +
            (disabled ? "\" disabled=\"disabled" : "") + "\"><div class=\"shop-recovery-face\">" + shopFace(piece.art, piece.tier) +
            "</div><span>Recover</span></button>";
    }
    return html + "</div></div>";
}

std::string View::shopSpecialties(const Snapshot& snapshot, bool disabled) const
{
    std::string html = "<div class=\"shop-fitting shop-specialty-preview\"><div class=\"shop-specialty-rail\">";
    for (std::size_t i = 0; i < life_.choices.size(); ++i) {
        const auto& choice = life_.choices[i];
        const auto field = std::ranges::find(choice.command.payload, "optionId", &Value::Property::key);
        const auto id = field == choice.command.payload.end() ? "" : field->value.as_string();
        auto icon = id;
        for (char& ch : icon) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        icon = id == "Housing" ? "housing" : id == "Stock" ? "stock-construction" :
            id == "Special" ? "phase" : id == "Food" ? "stock-edible" : "stock-" + icon;
        const auto detail = choice.reason.empty() ? choice.detail : choice.reason;
        html += "<button class=\"button\" data-op=\"life-choice\" data-id=\"" + std::to_string(i) +
            "\" data-help=\"" + escape(detail) + "\"" + (disabled || !choice.reason.empty() ? " disabled=\"disabled\"" : "") +
            "><span class=\"shop-specialty-name\">" + escape(choice.label) + "</span>" +
            (id == "random" ? "<span class=\"shop-specialty-random\">?</span>" : cardIcon(icon)) +
            "<span class=\"quiet\">" + escape(detail) + "</span></button>";
    }
    html += "</div>";
    const auto region = std::ranges::find(snapshot.regions, life_.region, &Region::id);
    if (region != snapshot.regions.end() && region->detailed) {
        const auto board = session_.settlement(*region, SettlementTab::board, {});
        html += "<div class=\"shop-tableau\"><div class=\"shop-strip shop-practices\">";
        for (std::size_t i = 0; i < region->cards.size(); ++i) {
            const auto& card = region->cards[i];
            const auto& face = board.faces[i].piece;
            html += "<div class=\"shop-slot\"><div class=\"shop-cell" + std::string(card.locked ? " locked" : "") + "\">";
            if (face) html += pieceFace(*face);
            else if (region->stage && card.locked) {
                if (const auto* step = practiceUnlock(i)) html += foundation(*step, false);
            }
            html += "</div></div>";
        }
        html += "</div><div class=\"shop-strip shop-construction\">";
        if (board.structures) {
            const auto& strip = *board.structures;
            for (std::size_t cell = 0; cell < strip.capacity;) {
                const auto piece = std::ranges::find(strip.buildings, cell, &Building::origin);
                const auto width = piece == strip.buildings.end() ? 1 : std::max(std::size_t{1}, piece->width);
                html += "<div class=\"shop-footprint piece-slot\" style=\"flex-grow:" + std::to_string(width) + ";\">";
                if (piece != strip.buildings.end()) html += pieceFace(piece->face);
                html += "</div>";
                cell += width;
            }
        }
        html += "</div></div><div class=\"shop-specialty-recovery\"><div class=\"shop-recovery-empty\"></div></div>";
    }
    return html + "</div>";
}

std::string View::shopBoard(std::string_view op, bool disabled) const
{
    const auto& shop = *life_.shop;
    std::string html;
    if (op == "life-slot") {
        html = "<div id=\"shop-practices\" class=\"shop-strip shop-practices\">";
        for (std::size_t i = 0; i < shop.practices.size(); ++i) {
            const auto& piece = shop.practices[i];
            const auto unlockId = "practice-slot:" + std::to_string(i + 1);
            const auto unlock = std::ranges::find(shop.offers, unlockId, &ShopItem::id);
            const auto receipt = std::ranges::find(shop.staged, unlockId, &ShopItem::id);
            html += "<div class=\"shop-slot" + std::string(i % 2 ? " shop-pose-right" : "") +
                "\" data-shop-slot=\"" + std::to_string(i) + "\">";
            html += shopPieceControl(op, std::to_string(i), "Slot " + std::to_string(i + 1) +
                (i >= shop.capacity ? " · Locked" : piece.id.empty() && !shop.stage ? " · Empty" : ""),
                piece.id.empty() ? nullptr : &piece, i >= shop.capacity, disabled,
                shop.stage && i >= shop.capacity && piece.id.empty() ? practiceUnlock(i) : nullptr);
            if (shop.stage && !piece.id.empty()) {
                const auto* target = shopTarget({std::string(op), std::to_string(i)});
                const auto valid = target && target->reason.empty() && i < shop.capacity;
                if (valid) {
                    const auto* offer = selectedOffer();
                    const auto placement = offer && offer->mode == "learn" ? (shopInsert_ ? "Insert here" : "Replace") :
                        offer ? "Place here" : "Move here";
                    html += "<span class=\"shop-board-name valid-destination\">" +
                        std::string(placement) + "</span>";
                }
            }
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
        const bool pending = std::ranges::any_of(shop.structures, [](const auto& piece) {
            return !piece.receipt.empty() || piece.moved;
        });
        html = "<div id=\"shop-construction\" class=\"shop-strip shop-construction" +
            std::string(pending ? " has-markers" : "") + "\">";
        for (std::size_t i = 0; i < shop.cells.size();) {
            const auto piece = std::ranges::find(shop.structures, i, &ShopPiece::origin);
            const auto occupied = piece != shop.structures.end();
            const auto width = occupied ? std::clamp(piece->width, std::size_t{1}, shop.cells.size() - i) : 1;
            html += "<div class=\"shop-footprint" + std::string(occupied ? " occupied" : "") +
                "\" style=\"flex-grow:" + std::to_string(width) + ";\">";
            if (occupied) html += shopFace(piece->art, piece->tier);
            for (std::size_t j = 0; j < width; ++j)
                html += shopPieceControl(op, std::to_string(i + j), "Space " + std::to_string(i + j + 1),
                    occupied ? &*piece : nullptr, false, disabled);
            if (occupied && (!piece->receipt.empty() || piece->moved))
                html += "<span class=\"shop-pending-mark\">" +
            std::string(piece->receipt.empty() ? "Moved" : "New") + "</span>";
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
        html += "<div class=\"shop-alternative\">" + button("life-choice", std::to_string(i), choice.label,
            "decision", choice.reason.empty() ? choice.detail : choice.reason, disabled || !choice.reason.empty());
        if (!choice.reason.empty()) html += "<p class=\"blocked-reason\">" + escape(choice.reason) + "</p>";
        else html += "<p class=\"quiet\">" + escape(choice.detail) + "</p>";
        html += "</div>";
    }
    return html;
}

void View::refreshShopLayout(bool visible, bool disabled)
{
    if (shopOpen_ != visible) {
        shopOpen_ = visible;
        if (!visible && (shopPressed_ || drag_ == Drag::lifeOffers)) cancelInput();
        element("shop-layer").SetProperty("display", visible ? "block" : "none");
        if (!visible) clearDockAction();
    }
    if (!visible || shopDragStarted_) return;

    const auto& shop = *life_.shop;
    element("shop-decision").SetClass("court-shop", shop.realm.has_value());
    element("shop-decision").SetClass("regional-market", shop.stage && !shop.realm);
    if (const auto* world = session_.displayed()) {
        const auto region = std::ranges::find(world->regions, life_.region, &Region::id);
        const auto place = region == world->regions.end() ? std::string{} : country(*region);
        auto& composer = element("shop-composer");
        if (composer.GetAttribute<Rml::String>("data-land", "") != place)
            composer.SetAttribute("data-land", place);
    }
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
    const auto edits = shopDraft_.empty() ? "" :
        button("life-revert", {}, "Undo", "shop-clear-draft", "Undo the last edit.", disabled) +
        button("life-cancel-draft", {}, "Clear draft", "shop-clear-draft", "Undo every edit.", disabled);
    render("shop-heading", shopHeadingMarkup_, "<div class=\"shop-heading-copy\"><h2 id=\"shop-title\">" + escape(life_.decision) +
        "</h2><p class=\"quiet\">" + escape(shop.region) + " · " + escape(shop.funds) +
        (!shop.stage || shop.realm ? "" : " · " + escape(shop.stage->name)) + "</p></div>" +
        edits + tabs + "<div class=\"shop-navigation\">" + button("life-board", {}, "Settlement") +
        button("life-route", {}, "Minimize", "shop-minimize", "Return to the Life Map with this draft.") + "</div>");
    auto composer = shopOffers(disabled);
    const auto practiceSettling = std::exchange(shopPracticeSettling_, false);
    if (composer != shopComposerMarkup_) {
        const auto scrollTop = [&](const char* id) {
            auto* rail = document_->GetElementById(id);
            return rail ? rail->GetScrollTop() : 0.f;
        };
        const auto marketScroll = scrollTop("shop-market");
        const auto recoveryScroll = scrollTop("shop-recovery");
        render("shop-composer", shopComposerMarkup_, std::move(composer));
        if (practiceSettling) element("shop-practices").SetClass("shop-practice-settling", true);
        if (marketScroll) element("shop-market").SetScrollTop(marketScroll);
        if (recoveryScroll) element("shop-recovery").SetScrollTop(recoveryScroll);
    }
    const bool placing = !shopSource_.first.empty() && !shopTargets_.empty();
    const auto error = !shopError_.empty() ? shopError_ : blocked ? checkout->reason : std::string{};
    auto hint = shopDetail(disabled || placing);
    if (shop.realm && placing && selectedOffer()) {
        hint = "<p class=\"shop-hint\">" + escape(selectedOffer()->label + " · " + selectedOffer()->description) + "</p>";
    }
    if (!error.empty()) hint = "<p class=\"blocked-reason\" role=\"alert\">" + escape(error) + "</p>";
    else if (hint.empty()) {
        const auto message = placing ? "Place the selection or cancel it to continue." :
            shop.realm ? "Choose a Mandate, then its place on the Realm board." :
            !shop.staged.empty() ? "Tap a card for its rules. Undo a purchase to change the draft." :
            "Tap a card for its rules. Drag it to the board or tap Choose.";
        hint = "<p class=\"shop-hint\">" + std::string(message) + "</p>";
    }
    // An empty checkout has its own time cost. While choosing a slot that
    // quote would disagree with the price attached to the selected card.
    const auto* pending = placing && !shop.realm ? selectedOffer() : nullptr;
    const auto* costLabel = pending ? "Selected price" : placing && shop.realm ? "Time at Court" :
        shop.changed ? "Draft total" : shop.realm ? "Court visit" : "Leave without buying";
    render("shop-checkout", shopCheckoutMarkup_, hint +
        "<div class=\"shop-total\"><span class=\"shop-total-label\">" +
        costLabel + "</span>" + (pending ? costMarkup(pending->price) : costMarkup(shop.checkoutPrice, blocked)) +
        "</div>");
    const auto label = placing ? (shop.realm ? "Choose seat" : selectedOffer() ? "Place first" : "Move or cancel") :
        shop.changed ? "Confirm draft" : shop.realm ? "Leave Court" : "Leave shop";
    setDockAction(DockActionSlot::lowerRight, label, shop.changed ? DockActionIcon::check : DockActionIcon::enter,
        "life-shop-confirm",
        !disabled && !placing && checkout != life_.choices.end() && !blocked);
}


void View::resetShopSelection()
{
    shopSource_ = {};
    shopTargets_.clear();
    if (shopPressed_) cancelInput();
    ++shopDraftRevision_;
    shopInsert_ = false;
    shopFocusBoard_ = false;
    shopSupportDirty_ = true;
    supportHover_.reset();
}

void View::selectShopSource(ShopControl source)
{
    if (!life_.shop || session_.previewing() || session_.busy()) return;
    shopSource_ = std::move(source);
    shopError_.clear();
    lifeDirty_ = true;
    shopSupportDirty_ = true;
    shopTargets_ = shopDestinations(shopSource_, shopInsert_);
    const auto* offer = selectedOffer();
    if (offer && (!offer->reason.empty() || (offer->kind != "structure" &&
            (offer->kind != "practice" || offer->mode == "remove")))) return;
    shopConstruction_ = offer ? offer->kind == "structure" : shopSource_.second.starts_with("structure:");
}

std::vector<View::ShopTarget> View::shopDestinations(const ShopControl& source, bool insert,
    const ShopControl* dragTarget) const
{
    const auto& shop = *life_.shop;
    std::vector<ShopTarget> targets;

    const auto command = [&](std::string kind, const std::string& id) {
        return LifeCommand{std::move(kind), {{"nodeId", Value(life_.current)}, {"offerId", Value(id)}}, {}};
    };
    const auto add = [&](std::string_view op, std::string id, LifeCommand action, std::string consequence,
                         std::string reason = {}) {
        if (!dragTarget && reason.empty()) reason = shopDraft_.check(action);
        targets.push_back({{std::string(op), std::move(id)}, std::move(action),
            std::move(consequence), std::move(reason)});
    };
    const auto wants = [&](std::string_view op, std::string_view id = {}) {
        return !dragTarget || (dragTarget->first == op && dragTarget->second == id);
    };

    const auto& [op, id] = source;
    const auto item = std::ranges::find(shop.offers, op == "life-offer" ? id : "", &ShopItem::id);
    const auto* offer = item == shop.offers.end() ? nullptr : &*item;
    if (offer && !offer->reason.empty()) return targets;
    if (offer && offer->kind == "mandate" && shop.realm) {
        for (std::size_t i = 0; i < shop.realm->size(); ++i) {
            const auto& slot = (*shop.realm)[i];
            if (!slot.active || !wants("life-mandate-slot", std::to_string(i))) continue;
            auto install = offer->command;
            install.payload.emplace_back("toIndex", Value(double(i)));
            const auto detail = slot.label.empty() ? "Stage " + offer->label + " in slot " + std::to_string(i + 1) :
                "Replace " + slot.label + " with " + offer->label + " · +" + shop.replacementPrice;
            add("life-mandate-slot", std::to_string(i), std::move(install), detail);
        }
        return targets;
    }
    if (offer && !dragTarget && offer->kind != "structure" && (offer->kind != "practice" || offer->mode == "remove")) {
        add("life-purchase", {}, offer->command, "Stage offer");
        return targets;
    }

    const bool structure = offer ? offer->kind == "structure" : id.starts_with("structure:");
    if (structure) {
        const ShopPiece* piece = nullptr;
        if (!offer) {
            for (const auto* list : {&shop.structures, &shop.demolished}) {
                const auto found = std::ranges::find(*list, id, &ShopPiece::id);
                if (found != list->end()) piece = &*found;
            }
            if (!piece) return targets;
        }
        if (offer && !offer->spans.empty() && wants("life-purchase")) {
            const auto& span = offer->spans.front();
            const auto label = "Stage at space " + std::to_string(span.origin + 1);
            add("life-purchase", {}, offer->command,
                span.replacement.empty() ? label : label + " · Replaces " + span.replacement);
        }
        for (std::size_t i = 0; i < shop.cells.size(); ++i) {
            if (!wants("life-origin", std::to_string(i))) continue;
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
        if (piece && !piece->receipt.empty() && dragTarget && dragTarget->first == "shop-ticket") {
            add("shop-ticket", dragTarget->second, command("vassalUndoShopPurchase", piece->receipt), "Return " + piece->label);
        } else if (piece && op != "life-recover" && wants("life-scrap")) {
            if (!piece->receipt.empty()) {
                add("life-scrap", {}, command("vassalUndoShopPurchase", piece->receipt), "Return " + piece->label);
            } else {
                auto demolish = command("vassalMoveShopStructure", piece->id);
                demolish.payload.emplace_back("origin", Value());
                add("life-scrap", {}, std::move(demolish), "Demolish " + piece->label);
            }
        }
        return targets;
    }

    const bool receipt = op == "life-receipt";
    const auto card = std::ranges::find_if(shop.practices, [&](const auto& piece) {
        return receipt ? piece.receipt == id : piece.id == id;
    });
    const auto removed = std::ranges::find(shop.discarded, id, &ShopPiece::id);
    const auto order = std::ranges::find(shop.staged, id, &ShopItem::id);
    if (!offer && card == shop.practices.end() && removed == shop.discarded.end() &&
        order == shop.staged.end()) return targets;
    const auto& label = offer ? offer->label : card != shop.practices.end() ? card->label :
        removed != shop.discarded.end() ? removed->label : order->label;
    for (std::size_t i = 0; i < shop.practices.size(); ++i) {
        if (!wants("life-slot", std::to_string(i))) continue;
        auto move = offer ? offer->command : command("vassalReorderShopPurchase", id);
        move.payload.emplace_back("toIndex", Value(double(i)));
        const auto& victim = shop.practices[i];
        auto consequence = std::string(offer ? "Stage " : "Move ") + label + " to slot " + std::to_string(i + 1);
        if (offer && offer->mode == "remove") {
            consequence = offer->label;
        } else if (offer && offer->mode == "learn" && !insert && !victim.id.empty()) {
            move.payload.emplace_back("replacePracticeId", Value(victim.art));
            consequence += " · Discards " + victim.label;
        } else if (offer && offer->mode == "learn" && insert && shop.capacity && i < shop.capacity &&
            std::ranges::all_of(std::span(shop.practices).first(shop.capacity), [](const auto& item) { return !item.id.empty(); })) {
            consequence += " · Discards " + shop.practices[shop.capacity - 1].label;
        } else if (removed != shop.discarded.end() && !victim.id.empty()) {
            consequence += " · Shifts the Practice order";
        }
        const auto same = !receipt && card != shop.practices.end() && i == card->origin;
        std::string reason;
        if (same) reason = "Already in this slot.";
        else if (dragTarget && i >= shop.capacity) {
            const auto* step = shop.stage ? practiceUnlock(i) : nullptr;
            reason = step ? "Reach " + step->name + " to open Practice slot " + std::to_string(step->slots) + "." :
                actionReason("invalidPurchaseOrder");
        }
        add("life-slot", std::to_string(i), std::move(move), std::move(consequence), std::move(reason));
    }
    const auto* practice = card != shop.practices.end() ? &*card : removed != shop.discarded.end() ? &*removed : nullptr;
    if (dragTarget && practice && !practice->receipt.empty() && wants("shop-return")) {
        add("shop-return", {}, command("vassalUndoShopPurchase", practice->receipt), "Return " + label);
    } else if (!offer && card != shop.practices.end() && wants("life-scrap")) {
        if (!dragTarget && !receipt && !card->receipt.empty()) {
            add("life-scrap", {}, command("vassalUndoShopPurchase", card->receipt), "Return " + label);
        } else if (dragTarget || !receipt) {
            auto discard = command("vassalReorderShopPurchase", card->id);
            discard.payload.emplace_back("toIndex", Value(5.0));
            add("life-scrap", {}, std::move(discard), "Discard " + label);
        }
    }
    return targets;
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
        if (!shopSource_.first.empty() && !shopTargets_.empty()) return true;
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
    if (!shopOpen_ || shopDragStarted_) return;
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
    if (!shopOpen_ || !life_.shop || lifeRoute_ || dialog_ || session_.busy() || session_.previewing()) return false;
    for (auto* el = context_.GetHoverElement(); el; el = el->GetParentNode()) {
        const auto op = el->GetAttribute<Rml::String>("data-op", "");
        if (op.empty()) continue;
        ShopPress press;
        const auto id = el->GetAttribute<Rml::String>("data-id", "");
        if (el->HasAttribute("data-piece"))
            press.source = {"life-piece", el->GetAttribute<Rml::String>("data-piece", "")};
        else if (el->HasAttribute("data-shop-drag"))
            press.source = {el->GetAttribute<Rml::String>("data-drag-op", op),
                el->GetAttribute<Rml::String>("data-drag-id", id)};
        else if (op == "life-recover" || (op == "life-receipt" && (!touch_ || el->IsClassSet("shop-offer"))))
            press.source = {op, id};
        else return false;
        if (el->HasAttribute("disabled")) return false;
        const auto& shop = *life_.shop;
        const auto& [sourceOp, sourceId] = press.source;
        auto* holder = el;
        if (sourceOp == "life-offer") {
            const auto offer = std::ranges::find(shop.offers, sourceId, &ShopItem::id);
            if (offer == shop.offers.end()) return false;
            press.art = offer->art.empty() ? offer->piece : offer->art;
            press.tier = offer->tier;
            press.structure = offer->kind == "structure";
            if (!offer->spans.empty()) press.width = offer->spans.front().width;
        } else {
            const ShopPiece* piece = nullptr;
            for (const auto* board : {&shop.practices, &shop.structures, &shop.discarded, &shop.demolished}) {
                const auto found = std::ranges::find_if(*board, [&](const auto& card) {
                    return sourceOp == "life-receipt" ? card.receipt == sourceId : card.id == sourceId;
                });
                if (found != board->end()) {
                    piece = &*found;
                    break;
                }
            }
            if (!piece) return false;
            press.art = piece->art;
            press.tier = piece->tier;
            press.width = piece->width;
            press.structure = piece->id.starts_with("structure:");
            press.returnable = !piece->receipt.empty();
            // Construction cells share one painted footprint. A receipt is
            // a handle for the card already on the board or in Recovery.
            if (sourceOp == "life-piece" && press.structure) holder = el->GetParentNode();
            if (sourceOp == "life-receipt" && el->QuerySelector(".shop-receipt")) {
                holder = element("shop-practices").QuerySelector("[data-piece='" + piece->id + "']");
                if (!holder) holder = element("shop-recovery").QuerySelector("[data-id='" + piece->id + "']");
            }
        }
        if (holder) press.holder = holder->GetObserverPtr();
        for (auto* parent = el; parent; parent = parent->GetParentNode()) {
            if (parent->GetId() == "shop-market") press.rail = "shop-market";
            if (parent->GetId() == "shop-recovery") press.rail = "shop-recovery";
        }
        press.revision = shopDraftRevision_;
        shopPressed_ = std::move(press);
        return true;
    }
    return false;
}

void View::updateShopDrag(bool releasing)
{
    if (!shopPressed_ || !moved_) return;
    if (!session_.currentDraft(shopDraft_) || shopPressed_->revision != shopDraftRevision_) {
        cancelInput();
        if (releasing) {
            shopError_ = "The shop is no longer available.";
            lifeDirty_ = true;
        }
        return;
    }
    const auto layer = borderBox(element("shop-layer"));
    auto& ghost = element("shop-drag-ghost");
    if (!shopDragStarted_) {
        const auto& press = *shopPressed_;
        if (touch_ && press.rail) {
            auto& rail = element(press.rail);
            const auto dx = pointer_.x - pressed_.x;
            const auto dy = pointer_.y - pressed_.y;
            const bool towardBoard = rail.GetId() == "shop-market" ? dx > 0 : dx < 0;
            if (rail.GetScrollHeight() > rail.GetClientHeight() + 1.f &&
                (std::abs(dy) > std::abs(dx) || !towardBoard)) {
                rail.SetScrollTop(rail.GetScrollTop() - dy);
                shopPressed_.reset();
                drag_ = Drag::lifeOffers;
                return;
            }
        }
        shopDragStarted_ = true;
        longPress_ = false;
        shopError_.clear();
        element("shop-layer").SetClass("shop-lifting", true);
        // Picking up the painting and selecting its ticket quote the same
        // purchase. Keep the price of leaving the shop out of this gesture.
        if (press.source.first == "life-offer") {
            const auto& offers = life_.shop->offers;
            const auto offer = std::ranges::find(offers, press.source.second, &ShopItem::id);
            if (auto* total = element("shop-checkout").QuerySelector(".shop-total"); total && offer != offers.end()) {
                total->SetInnerRML("<span class=\"shop-total-label\">Selected price</span>" + costMarkup(offer->price));
                shopCheckoutMarkup_.clear(); // Rebuild even when cancelled.
            }
        }
        if (auto* holder = press.holder.get()) holder->SetClass("shop-lifted", true);
        element("shop-practices").SetClass("shop-practice-settling", false);
        element("shop-layer").SetClass("shop-practice-held", !press.structure);
        const auto faceArea = borderBox(*element("shop-practices").QuerySelector(".shop-cell"));
        const auto strip = borderBox(element("shop-construction"));
        const auto structures = std::max<std::size_t>(1, life_.shop->cells.size());
        ghost.SetProperty("width", pixels(press.structure ? strip.w * float(press.width) / float(structures) : faceArea.w));
        ghost.SetProperty("height", pixels(press.structure ? strip.h : faceArea.h));
        ghost.SetInnerRML(shopFace(press.art, press.tier) + "<div class=\"shop-ghost-wash\"></div>");
        ghost.SetProperty("display", "block");
    }
    ghost.SetProperty(Rml::PropertyId::Transform, Rml::Transform::MakeProperty({
        Rml::Transforms::Translate2D(pointer_.x - layer.x - 30 * density_, pointer_.y - layer.y - 40 * density_)}));
    auto* hit = releasing ? context_.GetElementAtPoint({pointer_.x, pointer_.y}) : context_.GetHoverElement();
    refreshShopDrop(shopDropAt(hit));
}

View::ShopDrop View::shopDropAt(Rml::Element* hit) const
{
    const auto& press = *shopPressed_;
    for (auto* el = hit; el; el = el->GetParentNode()) {
        if (!press.structure && el->HasAttribute("data-shop-slot"))
            return {{"life-slot", el->GetAttribute<Rml::String>("data-shop-slot", "")}, el->QuerySelector(".shop-cell")};
        if (press.structure && el->GetAttribute<Rml::String>("data-op", "") == "life-origin")
            return {{"life-origin", el->GetAttribute<Rml::String>("data-id", "")}, el};
        if (press.structure && press.returnable && el->HasAttribute("data-shop-ticket"))
            return {{"shop-ticket", el->GetAttribute<Rml::String>("data-shop-ticket", "")}, el};
        if (!press.structure && press.returnable && el->GetId() == "shop-market")
            return {{"shop-return", {}}, el};
        if (el->GetId() == "shop-recovery" && press.source.first != "life-offer" && press.source.first != "life-recover")
            return {{"life-scrap", {}}, el};
    }
    return {};
}

std::string View::shopCandidateMarkup(const ShopReading& next, const ShopDrop& drop) const
{
    const auto& old = *life_.shop;
    const auto layer = borderBox(element("shop-layer"));
    const auto structure = shopPressed_->structure;
    std::string html;
    if (structure && !std::ranges::equal(old.structures, next.structures, sameShopPiece)) {
        const auto strip = borderBox(element("shop-construction"));
        const auto cellWidth = strip.w / float(old.cells.size());
        html += previewBox(strip, layer, "shop-projected-strip");
        for (const auto& piece : next.structures) {
            const SDL_FRect footprint{strip.x + cellWidth * float(piece.origin), strip.y,
                cellWidth * float(piece.width), strip.h};
            const bool changed = std::ranges::none_of(old.structures, [&](const auto& before) {
                return sameShopPiece(piece, before);
            });
            html += previewBox(footprint, layer, changed ? "shop-projected-card shop-projected-footprint staged" :
                "shop-projected-card shop-projected-footprint", shopFace(piece.art, piece.tier));
        }
    } else if (!structure) {
        Rml::ElementList slots;
        element("shop-practices").GetElementsByClassName(slots, "shop-cell");
        for (std::size_t i = 0; i < next.practices.size(); ++i) {
            const auto& piece = next.practices[i];
            if (sameShopPiece(old.practices[i], piece)) continue;
            const auto face = piece.id.empty() ? "<span class=\"shop-slot-mark\">+</span>" :
                "<div class=\"shop-practice-pose\">" + shopFace(piece.art, piece.tier) + "</div>";
            auto classes = std::string("shop-projected-card");
            if (!piece.id.empty()) classes += i % 2 ? " shop-pose-right" : " shop-pose-left";
            if (!piece.receipt.empty() || piece.moved) classes += " staged";
            html += previewBox(borderBox(*slots.at(i)), layer, classes, face);
        }
    }
    const auto& before = structure ? old.demolished : old.discarded;
    const auto& after = structure ? next.demolished : next.discarded;
    if (!std::ranges::equal(before, after, sameShopPiece)) {
        std::string pile;
        // Show the newly displaced card first, even if the real rail is scrolled.
        for (bool newPiece : {true, false}) {
            for (const auto& piece : after) {
                const auto existed = std::ranges::find(before, piece.id, &ShopPiece::id) != before.end();
                if (newPiece == existed) continue;
                pile += "<div class=\"shop-recovery-face\">" + shopFace(piece.art, piece.tier) +
                    "</div><div class=\"shop-projected-label\">" + escape(piece.label) + "</div>";
            }
        }
        html += previewBox(borderBox(element("shop-recovery")), layer, "shop-projected-pile", std::move(pile));
    }
    auto guide = borderBox(*drop.element);
    if (drop.control.first == "shop-ticket") {
        SDL_FRect visible{};
        const auto market = borderBox(element("shop-market"));
        if (SDL_GetRectIntersectionFloat(&guide, &market, &visible)) guide = visible;
    }
    if (drop.control.first != "shop-return") html += previewBox(guide, layer, "shop-drop-guide");
    return html;
}

void View::refreshShopDrop(const ShopDrop& drop)
{
    if (shopDropControl_ == drop.control) return;
    shopDropControl_ = drop.control;
    if (auto* previous = shopHoveredTarget_.get()) previous->SetClass("drop-hover", false);
    shopHoveredTarget_.reset();
    shopDropPreview_.reset();
    std::string preview, detail;
    bool snapped = false;
    if (drop.element) {
        const auto& source = shopPressed_->source;
        const bool structure = shopPressed_->structure;
        auto targets = shopDestinations(source, shopSource_ == source && shopInsert_, &drop.control);
        if (!targets.empty()) {
            auto& target = shopDropPreview_.emplace(std::move(targets.front()));
            auto candidate = shopDraft_;
            if (target.reason.empty()) target.reason = candidate.stage(target.command);
            detail = target.reason.empty() ? target.consequence : target.reason;
            if (target.reason.empty()) {
                const auto next = candidate.board();
                preview = shopCandidateMarkup(next, drop);
                // The projection now owns the lifted face. Leave it under
                // the pointer on returns and unchanged receipt positions.
                const auto& current = *life_.shop;
                if (source.first == "life-recover" && !structure) {
                    const auto displaced = std::ranges::find_if(next.discarded, [&](const ShopPiece& card) {
                        return std::ranges::find(current.discarded, card.id, &ShopPiece::id) == current.discarded.end();
                    });
                    const auto recovered = std::ranges::find(current.discarded, source.second, &ShopPiece::id);
                    if (displaced != next.discarded.end() && recovered != current.discarded.end())
                        detail = "Recover " + recovered->label + " · Displaces " + displaced->label;
                }
                if (drop.control.first == "life-slot")
                    snapped = !std::ranges::equal(current.practices, next.practices, sameShopPiece);
                else if (drop.control.first == "life-origin")
                    snapped = !std::ranges::equal(current.structures, next.structures, sameShopPiece);
                else if (drop.control.first == "life-scrap")
                    snapped = next.discarded.size() > current.discarded.size() || next.demolished.size() > current.demolished.size();
                if (structure) {
                    const auto support = candidate.supportChanges();
                    element("shop-support").SetInnerRML(support.empty() ? "" :
                        "<h3>Placement preview</h3>" + supportMarkup(support));
                }
            } else {
                const auto layer = borderBox(element("shop-layer"));
                const auto strip = borderBox(element(structure ? "shop-construction" : "shop-practices"));
                preview = previewBox(strip, layer, "shop-drop-guide rejected");
            }
            drop.element->SetClass("drop-hover", true);
            shopHoveredTarget_ = drop.element->GetObserverPtr();
        }
    }
    if (shopPressed_->structure && (!shopDropPreview_ || !shopDropPreview_->reason.empty()))
        element("shop-support").SetInnerRML(shopSupportMarkup_);
    element("shop-drag-ghost").SetClass("shop-snapped", snapped);
    element("shop-candidate-layer").SetInnerRML(preview);
    element("shop-layer").SetClass("target-preview", !detail.empty());
    element("shop-target-preview").SetInnerRML(escape(detail));
}

void View::finishShopDrag(bool release)
{
    auto target = std::move(shopDropPreview_);
    const auto press = std::exchange(shopPressed_, {});
    shopDropControl_.reset();
    shopDropPreview_.reset();
    if (!std::exchange(shopDragStarted_, false)) return;
    element("shop-layer").SetClass("shop-lifting", false);
    if (press) {
        if (auto* holder = press->holder.get()) holder->SetClass("shop-lifted", false);
    }
    if (auto* hover = shopHoveredTarget_.get()) hover->SetClass("drop-hover", false);
    shopHoveredTarget_.reset();
    element("shop-layer").SetClass("shop-practice-held", false);
    auto& ghost = element("shop-drag-ghost");
    ghost.SetClass("shop-snapped", false);
    ghost.SetProperty("display", "none");
    ghost.SetInnerRML("");
    element("shop-candidate-layer").SetInnerRML("");
    element("shop-layer").SetClass("target-preview", false);
    element("shop-target-preview").SetInnerRML("");
    shopSupportDirty_ = true;
    if (release && target && press) {
        if (press->revision != shopDraftRevision_ || !session_.currentDraft(shopDraft_))
            shopError_ = "The shop is no longer available.";
        else if (!target->reason.empty()) shopError_ = target->reason;
        else {
            stageShop(target->command);
            if (shopError_.empty()) {
                shopConstruction_ = press->structure;
                shopPracticeSettling_ = !press->structure && !reduced_;
            }
        }
    }
    lifeDirty_ = true;
}



}
