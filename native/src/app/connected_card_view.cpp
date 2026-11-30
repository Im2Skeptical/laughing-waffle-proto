#include "connected_view.hpp"
#include "connected_markup.hpp"
#include "sdl_asset_file.hpp"

#include <RmlUi/Core/Elements/ElementFormControl.h>

#include <algorithm>
#include <cmath>
#include <set>

namespace waffle::connected {
namespace {
using namespace markup;
using Option = std::pair<std::string, std::string>;

std::string title(std::string_view value)
{
    std::string result(value);
    if (!result.empty() && result.front() >= 'a' && result.front() <= 'z') result.front() -= 'a' - 'A';
    return result;
}

void show(Rml::Element& element, bool visible)
{
    element.SetClass("card-open", visible);
}

std::string select(std::string_view key, std::string_view label, std::span<const Option> options, std::string_view current)
{
    auto html = "<select id=\"research-" + std::string(key) + "\" data-filter=\"" + std::string(key) +
        "\" aria-label=\"" + std::string(label) + "\">";
    for (const auto& [value, text] : options)
        html += "<option value=\"" + escape(value) + "\"" + (current == value ? " selected=\"selected\"" : "") +
            ">" + escape(text) + "</option>";
    return html + "</select>";
}

std::string segmented(double current, double limit)
{
    const auto columns = static_cast<int>(std::clamp(std::ceil(limit), 1., 14.));
    const auto filled = limit > 0 ? current / limit * columns : 0.;
    std::string html = "<div class=\"card-segments\" role=\"progressbar\" aria-valuenow=\"" + number(current, 1) +
        "\" aria-valuemax=\"" + number(limit, 1) + "\">";
    for (int i = 0; i < columns; ++i) {
        html += "<span><span style=\"width:" + number(100 * std::clamp(filled - i, 0., 1.)) + "%\"></span></span>";
    }
    return html + "</div>";
}

}

void View::loadPresentationText(const std::string& path)
{
    const auto data = core::json::parse(readAsset(path.c_str()));
    const auto* glossary = data.find("glossary");
    const auto* help = data.find("help");
    if (!glossary || !help) throw std::runtime_error("Presentation text requires glossary and help objects");
    decltype(glossary_) terms;
    decltype(helpCopy_) topics;
    for (const auto& entry : glossary->as_object()) terms.emplace_back(entry.key, entry.value.as_string());
    for (const auto& entry : help->as_object()) topics.emplace(entry.key, entry.value.as_string());
    glossary_ = std::move(terms);
    helpCopy_ = std::move(topics);
}

std::string View::helpCopy(std::string_view topic, std::string fallback) const
{
    const auto found = helpCopy_.find(topic);
    return found == helpCopy_.end() ? std::move(fallback) : found->second;
}

std::string View::cardGlossary(std::string_view selected) const
{
    if (!selected.empty()) {
        const auto it = std::ranges::find_if(glossary_, [&](const auto& item) { return item.first == selected; });
        return it == glossary_.end() ? "" : "<p>" + escape(it->second) + "</p>";
    }
    std::string html = "<div class=\"card-glossary\">";
    for (const auto& [term, detail] : glossary_) {
        html += "<p>" + button("help-term", term, term, "help-term", detail) +
            "<span class=\"quiet\"> " + escape(detail) + "</span></p>";
    }
    return html + "</div>";
}

std::string View::cardIcon(std::string_view icon) const
{
    if (icon == "freeAllegiance") return "<span class=\"allegiance-symbol free-symbol\"><span></span></span>";
    if (icon == "crown") return "<span class=\"allegiance-symbol crown-symbol\"><span></span><span></span><span></span></span>";
    if (icon == "population") icon = "staff";
    if (icon == "research") icon = "stock-knowledge";
    if (icon == "staff") icon = "housing";
    if (icon == "activation") icon = "phase";
    if (icon == "pressure") icon = "death";
    std::string path;
    if (icon == "hourglass") path = "/images/dark-fantasy/heirlooms-v1/hourglass.png";
    else if (const auto art = sprites_.find("resource:" + std::string(icon)); art != sprites_.end()) path = art->second;
    else if (const auto stock = sprites_.find("resource:stock"); stock != sprites_.end()) path = stock->second;
    return path.empty() ? "" : "<span class=\"card-icon\" style=\"decorator:image(" + path + " contain);\"></span>";
}

std::string View::cardFace(const CardReading& card) const
{
    std::string html = "<div class=\"library-face\">" + shopArt(card.id, "cover") +
        "<p class=\"library-card-name\">" + escape(card.name) + "</p>";
    const auto stock = std::ranges::find_if(card.figures, [](const auto& figure) { return figure.icon.starts_with("stock"); });
    const auto research = std::ranges::find(card.figures, "research", &CardFigure::icon);
    const auto output = stock != card.figures.end() ? stock : research;
    if (output != card.figures.end()) html += "<span class=\"face-symbol\">" + cardIcon(output->icon) + "</span>";
    html += "</div><p class=\"library-card-type\">" + (card.pool == "common" ? "Generic" : title(card.pool)) +
        " · " + title(card.type) + "</p>";
    return html;
}

std::string View::cardInspector(const CardReading& card) const
{
    auto html = "<div class=\"inspected-face\">" + shopArt(card.id, "contain") + "<div class=\"inspected-rules\"><p class=\"gold\">" +
        title(card.tier) + " · " + title(card.pool) + " · " +
        (card.kind == "practice" ? title(card.type) + " Practice" : "Structure") + "</p>";
    if (!card.tags.empty()) {
        html += "<p class=\"card-traits quiet\">";
        for (std::size_t i = 0; i < card.tags.size(); ++i) html += (i == 0 ? "" : " · ") + escape(card.tags[i]);
        html += "</p>";
    }
    html += "<p class=\"rule\">" + escape(card.rule) + "</p>";
    if (!card.flavor.empty()) html += "<p class=\"quiet card-flavor\">" + escape(card.flavor) + "</p>";
    const auto symbol = [&](const CardFigure& figure) {
        html += "<p class=\"card-figure\">" + cardIcon(figure.icon) + "<span><strong>" +
            escape(figure.label) + "</strong> · " + escape(figure.value) + "</span></p>";
    };
    for (const auto& figure : card.figures) symbol(figure);
    if (card.chargeThreshold > 0) {
        symbol({"activation", "Charge", "+" + number(card.chargeGain, 1) + " / " + number(card.chargeThreshold, 1) + " · " + card.trigger});
        html += segmented(card.chargeGain, card.chargeThreshold) + "<p class=\"quiet rule\">" + escape(card.discharge) + "</p>";
    } else if (card.cycles > 0) html += segmented(0, card.cycles);
    for (const auto& input : card.inputs) symbol(input);
    return html + "</div></div>";
}

std::string View::cardProgress(double current, double limit) const
{
    return segmented(current, limit);
}

std::string View::multiplierFittings(double output, double capacity) const
{
    const auto fitting = [](std::string_view name, std::string_view side, std::string_view seal, double value) {
        const auto state = value == 1 ? "dormant" : "active";
        constexpr std::string_view base = "/images/dark-fantasy/chronicle-hud-frames-v1/mult-";
        return "<div class=\"multiplier-fitting\" style=\"decorator:image(" + std::string(base) + "twin-" +
            std::string(side) + "-" + state + ".png fill);\"><span class=\"card-icon\" style=\"decorator:image(" +
            std::string(base) + "seal-" + std::string(seal) + "-" + state + ".png contain);\"></span><span>" +
            std::string(name) + " <strong>×" + number(value, 2) + "</strong></span></div>";
    };
    return "<div class=\"multiplier-pair\">" + fitting("Output", "left", "output", output) +
        fitting("Capacity", "right", "capacity", capacity) + "</div>";
}

std::string View::multiplierLedger(std::span<const Reading> readings) const
{
    std::string html = "<div class=\"multiplier-ledger\"><h3>Multiplier sources</h3>";
    if (readings.empty()) html += "<p class=\"quiet\">Base multipliers only.</p>";
    for (const auto& row : readings) html += "<div class=\"ledger-line\"><span>" + escape(row.label) +
        "</span><span>" + escape(row.value + " " + row.detail) + "</span></div>";
    return html + "</div>";
}

std::string View::costMarkup(const ShopCost& price, bool blocked) const
{
    std::string html = blocked ? "<span class=\"card-cost blocked-reason\">" : "<span class=\"card-cost gold\">";
    const auto add = [&](std::string_view icon, std::string value) {
        html += "<span class=\"card-price\">" + cardIcon(icon) + escape(value) + "</span>";
    };
    if (!price.time.empty()) add("hourglass", price.time);
    if (price.prestige) add("prestige", number(price.prestige) + " Prestige");
    if (price.currency) add("stock-currency", number(price.currency, 1) + " Currency");
    if (price.pressure) add("pressure", number(price.pressure) + " Monster pressure");
    if (price.time.empty() && !price.prestige && !price.currency && !price.pressure) html += "Free";
    return html + "</span>";
}

std::string View::supportMarkup(std::span<const SupportChange> changes) const
{
    if (changes.empty()) return "<p class=\"quiet\">No change to installed Practice multipliers.</p>";
    std::string html;
    for (const auto& row : changes) {
        html += "<div class=\"support-change\"><p class=\"gold\">" + escape(row.name) + "</p>";
        const auto change = [&](std::string_view label, const std::array<double, 3>& values) {
            const auto [before, checkout, after] = values;
            if (before == checkout && checkout == after) return;
            html += "<p class=\"support-value changed" + std::string(after < before ? " loss" : "") + "\">" +
                std::string(label) + " ×" + number(before, 2);
            if (checkout != before) html += " to ×" + number(checkout, 2) + " at checkout";
            if (after != checkout) html += " to ×" + number(after, 2) + " when built " + cardIcon("hourglass");
            html += "</p>";
        };
        change("Output", row.output);
        change("Capacity", row.capacity);
        html += multiplierLedger(row.sources) + "</div>";
    }
    return html;
}

void View::refreshResearch()
{
    if (!session_.displayed() || researchRevision_ == session_.viewRevision()) return;
    const bool force = researchRevision_ == ~std::uint64_t{};
    researchRevision_ = session_.viewRevision();
    const auto progression = session_.research();
    if (!force && progression == research_) return;
    bool accessChanged = force;
    for (std::size_t i = 0; i < progression.tiers.size(); ++i)
        accessChanged |= progression.tiers[i].unlocked != research_.tiers[i].unlocked;
    research_ = progression;
    const auto current = title(research_.tiers[research_.tier].id);
    const auto total = number(research_.total, research_.total != std::floor(research_.total) ? 1 : 0);
    const auto hud = "<span class=\"research-label\">Research ›</span><span class=\"research-value\">" +
        total + " · " + current + "</span>";
    auto& button = element("research-hud");
    if (hud != researchHud_) {
        button.SetInnerRML(researchHud_ = hud);
        button.SetAttribute("aria-label", "Research " + total + ", " + current + ". Open Research Library.");
        const auto next = nextMilestone(research_);
        button.SetAttribute("data-help", "Research " + total + " · " + current + (next ? " · " +
            next->label + " at " + number(next->threshold) : " · All tiers unlocked"));
    }
    if (!libraryOpen_) return;
    const auto next = nextMilestone(research_);
    std::string html = "<div class=\"research-summary\"><strong>" + cardIcon("research") + total + " Research · " +
        current + "</strong><span class=\"quiet\">" + (next ? escape(next->label) + " at " + number(next->threshold) +
        " (" + number(next->threshold - research_.total, 1) + " to go)" : "All tiers unlocked") + "</span></div>";
    html += "<div class=\"research-tiers\">";
    for (const auto& tier : research_.tiers) {
        const auto chance = tier.chance * 100;
        html += "<div class=\"research-tier " + std::string(tier.id) + (tier.unlocked ? "" : " tier-locked") +
            "\"><strong>" + title(tier.id) + "</strong><p>" + (tier.threshold ? number(tier.threshold) + " Research" : "Starting tier") +
            "</p><p>" + (tier.unlocked ? number(chance, std::abs(chance - std::round(chance)) > 0.0001 ? 1 : 0) +
                "% offer chance" : "Locked · 0% offers") + "</p></div>";
    }
    element("research-progress").SetInnerRML(html + "</div>");
    if (accessChanged) refreshLibraryCards();
}

void View::refreshLibraryCards()
{
    const auto matching = [&](const CardReading& card) { return matchesResearchFilters(card, researchFilters_, research_); };
    std::string html;
    std::size_t count = 0;
    for (const auto& tier : research_.tiers) {
        std::string group;
        for (const auto& card : library_.cards) {
            if (card.tier != tier.id || !matching(card)) continue;
            ++count;
            group += "<button class=\"button library-card " + card.kind + " " + card.tier + (tier.unlocked ? "" : " tier-locked") +
                "\" data-op=\"cards-card\" data-id=\"" + escape(card.id) + "\" aria-label=\"Inspect " + escape(card.name) +
                "\" data-card-quick=\"true\" data-help=\"" + escape(card.rule) + "\">" + cardFace(card) + "</button>";
        }
        if (!group.empty()) {
            const auto unlock = tier.threshold ? number(tier.threshold) + " Research" : "Starting tier";
            html += "<div class=\"library-tier " + std::string(tier.id) + "\"><h3>" + title(tier.id) +
                "</h3><span>" + unlock + (tier.unlocked ? " · Unlocked" : " · Locked") + "</span></div>" +
                "<div class=\"library-grid\">" + group + "</div>";
        }
    }
    element("research-results").SetInnerRML(std::to_string(count) + " of " + std::to_string(library_.cards.size()) +
        " cards <span class=\"quiet\">· Natural Practice offer chances</span>");
    auto& body = element("research-scroll");
    const auto scroll = body.GetScrollTop();
    body.SetInnerRML(count ? html : "<p class=\"empty-reading\">No cards match these filters.</p>");
    body.SetScrollTop(scroll);
}

void View::changeLibraryFilter(Rml::Element& control)
{
    const auto field = control.GetAttribute<Rml::String>("data-filter", "");
    const auto* input = rmlui_dynamic_cast<Rml::ElementFormControl*>(&control);
    if (!libraryOpen_ || field.empty() || !input) return;
    if (field == "search") researchFilters_.search = input->GetValue();
    else if (field == "pool") researchFilters_.pool = input->GetValue();
    else if (field == "type") researchFilters_.type = input->GetValue();
    else if (field == "trait") researchFilters_.trait = input->GetValue();
    else if (field == "availability") researchFilters_.availability = input->GetValue();
    element("research-scroll").SetScrollTop(0);
    refreshLibraryCards();
}

void View::renderLibraryFilters()
{
    const std::vector<Option> pools{{"", "All pools"}, {"common", "Generic"}, {"scholar", "Scholar"},
        {"warrior", "Warrior"}, {"scholar+common", "Scholar + Generic"}, {"warrior+common", "Warrior + Generic"}};
    std::set<std::string> traits;
    for (const auto& card : library_.cards) traits.insert(card.traits.begin(), card.traits.end());
    std::vector<Option> traitOptions{{"", "All traits"}};
    for (const auto& trait : traits) traitOptions.emplace_back(trait, trait);
    const Option kinds[] = {{"", "All cards"}, {"practice", "Practices"}, {"structure", "Structures"},
        {"cycle", "Cycle Practices"}, {"charge", "Charge Practices"}};
    const Option access[] = {{"", "All tiers"}, {"unlocked", "Unlocked"}, {"locked", "Locked"}};
    const auto labeled = [](std::string_view label, std::string field) {
        return "<div class=\"research-filter\"><span>" + std::string(label) + "</span>" + std::move(field) + "</div>";
    };
    element("research-filters").SetInnerRML(labeled("Search", "<input type=\"text\" id=\"research-search\" "
        "data-filter=\"search\" aria-label=\"Search Library\" placeholder=\"Search cards\" maxlength=\"100\"/>") +
        labeled("Pool", select("pool", "Pool", pools, researchFilters_.pool)) +
        labeled("Kind", select("type", "Kind", kinds, researchFilters_.type)) +
        labeled("Availability", select("availability", "Availability", access, researchFilters_.availability)) +
        labeled("Trait", select("trait", "Trait", traitOptions, researchFilters_.trait)) +
        button("cards-clear", {}, "Clear", "research-clear", "Reset the Library filters."));
}

void View::placeCardInspector(Rml::Element& origin)
{
    const auto area = bounds("layout-frame");
    if (area.w <= 0) return;
    const auto box = origin.GetBox().GetSize(Rml::BoxArea::Border);
    const auto at = origin.GetAbsoluteOffset(Rml::BoxArea::Border);
    const auto left = 100 * (at.x - area.x) / area.w;
    const auto right = left + 100 * box.x / area.w;
    constexpr float width = 40;
    constexpr float gap = 1;
    auto& panel = element("card-window");
    const bool placeRight = 100 - right >= left;
    const auto x = placeRight ? right + gap : left - width - gap;
    panel.SetProperty("left", number(std::clamp(x, gap, 100 - width - gap), 2) + "%");
}

void View::openCard(CardReading card, std::string detail)
{
    if (auto* focus = context_.GetFocusElement()) {
        cardOpener_ = focus->GetObserverPtr();
        placeCardInspector(*focus);
    }
    inspectedCard_ = std::move(card);
    show(element("cards-layer"), true);
    show(element("card-window"), true);
    show(element("card-scrim"), true);
    element("card-window-title").SetInnerRML(escape(inspectedCard_->name));
    auto& body = element("card-window-scroll");
    const auto& reading = *inspectedCard_;
    const bool usesStock = !reading.inputs.empty() || std::ranges::any_of(reading.figures,
        [](const auto& figure) { return figure.icon.starts_with("stock"); });
    const auto linked = [&](std::string_view term) {
        if (term == "Activation") return reading.kind == "practice";
        if (term == "Construction cycle") return reading.kind == "structure";
        if (term == "Charge & Discharge") return reading.chargeThreshold > 0;
        if (term == "Stock & Trait" || term == "Output & Capacity") return usesStock;
        if (term == "Research") return std::ranges::find(reading.figures, "research", &CardFigure::icon) != reading.figures.end();
        return reading.rule.find(term) != std::string::npos || std::ranges::any_of(reading.tags,
            [term](const auto& tag) { return tag.find(term) != std::string::npos; });
    };
    std::string links;
    for (const auto& [term, definition] : glossary_)
        if (linked(term)) links += button("help-term", term, term, "help-term", definition);
    body.SetInnerRML(cardInspector(reading) + std::move(detail) +
        button("help-pin", reading.name, "Pin card help", "card-help-link",
            "Read this card's rule and open definitions for its effects.") +
        "<h3>Linked effects</h3><div class=\"card-glossary\">" + links + "</div>");
    body.SetScrollTop(0);
    element("card-close").Focus(true);
}

bool View::backCards()
{
    if (inspectedCard_) {
        inspectedCard_.reset();
        auto& window = element("card-window");
        show(window, false);
        show(element("card-scrim"), false);
        if (window.IsClassSet("settlement-anchored")) {
            window.SetClass("settlement-anchored", false);
            selection_.card.reset();
            building_.reset();
            window.RemoveProperty("left");
            window.RemoveProperty("top");
            element("cards-layer").SetClass("settlement-anchored", false);
        }
        element("research-library").SetClass("card-covered", false);
        if (auto* opener = cardOpener_.get()) opener->Focus(true);
        else if (libraryOpen_) element("library-close").Focus(true);
        cardOpener_.reset();
    } else if (libraryOpen_) {
        libraryOpen_ = false;
        show(element("research-library"), false);
        show(element("research-scrim"), false);
        if (auto* opener = libraryOpener_.get()) opener->Focus(true);
        libraryOpener_.reset();
    } else return false;
    show(element("cards-layer"), cardOverlayOpen());
    return true;
}

void View::activateCards(std::string_view op, const std::string& id, Rml::Element& control)
{
    if (op == "cards-close") backCards();
    else if (op == "cards-clear" && libraryOpen_) {
        researchFilters_ = {.pool = library_.lineagePool.empty() ? "common" : library_.lineagePool + "+common"};
        renderLibraryFilters();
        refreshLibraryCards();
        element("research-scroll").SetScrollTop(0);
        element("research-search").Focus(true);
    }
    else if (op == "cards-settlement") {
        openSettlementCard();
        if (!inspectedCard_) return;
        cardOpener_ = control.GetObserverPtr();
        if (selection_.card) {
            if (auto* board = document_->GetElementById("board")) {
                if (auto* origin = board->GetChild(static_cast<int>(*selection_.card))) placeCardInspector(*origin);
            }
        }
    }
    else if (op == "cards-card") {
        const auto found = std::ranges::find(library_.cards, id, &CardReading::id);
        if (found != library_.cards.end()) {
            openCard(*found);
            cardOpener_ = control.GetObserverPtr();
            placeCardInspector(control);
        }
    } else if (op == "cards-shop") {
        const auto* shop = life_.shop ? &*life_.shop : nullptr;
        if (!shop) return;
        const auto offer = std::ranges::find(shop->offers, id, &ShopItem::id);
        if (offer != shop->offers.end()) {
            if (auto card = session_.card(offer->art, offer->tier)) openCard(std::move(*card),
                costMarkup(offer->price, !offer->reason.empty()) + (offer->reason.empty() ? "" :
                    "<p class=\"blocked-reason\">" + escape(offer->reason) + "</p>"));
            if (inspectedCard_) placeCardInspector(*control.GetParentNode());
        } else {
            for (const auto* board : {&shop->practices, &shop->structures, &shop->discarded, &shop->demolished}) {
                const auto piece = std::ranges::find(*board, id, &ShopPiece::id);
                if (piece == board->end()) continue;
                if (auto card = session_.card(piece->art, piece->tier)) openCard(std::move(*card));
                break;
            }
        }
    } else if (op == "cards-library" && session_.displayed()) {
        libraryOpener_ = element("research-hud").GetObserverPtr();
        library_ = session_.researchLibrary();
        libraryOpen_ = true;
        researchFilters_ = {.pool = library_.lineagePool.empty() ? "common" : library_.lineagePool + "+common"};
        renderLibraryFilters();
        show(element("cards-layer"), true);
        show(element("research-scrim"), true);
        show(element("research-library"), true);
        researchRevision_ = ~std::uint64_t{};
        refreshResearch();
        element("research-scroll").SetScrollTop(0);
        element("library-close").Focus(true);
    }
}

}
