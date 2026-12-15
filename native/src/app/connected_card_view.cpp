#include "connected_view.hpp"
#include "connected_development.hpp"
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
    // A price, a rule and its key must all point at the same inlay.
    const auto path = faceSprite(icon == "pressure" ? "monster" : icon);
    return path.empty() ? "" : "<span class=\"card-icon\" style=\"decorator:image(" + path + " contain);\"></span>";
}

std::string View::cardFace(const CardReading& card) const
{
    const auto face = session_.pieceFace(card.id, card.tier);
    return "<div class=\"library-face\">" + (face ? pieceFace(*face) : shopArt(card.id, "cover")) +
        "</div>" + (face ? "" : "<p class=\"library-card-name\">" + escape(card.name) + "</p>") +
        "<p class=\"library-card-type\">" +
        (card.pool == "common" ? "Generic" : title(card.pool)) + " · " + title(card.type) + "</p>";
}

namespace {

bool wordChar(char c)
{
    const auto u = static_cast<unsigned char>(c);
    return u < 0x80 && (std::isalnum(u) || c == '_');
}

bool sameText(std::string_view text, std::size_t at, std::string_view term)
{
    if (at + term.size() > text.size()) return false;
    for (std::size_t i = 0; i < term.size(); ++i)
        if (std::tolower(static_cast<unsigned char>(text[at + i])) != std::tolower(static_cast<unsigned char>(term[i]))) return false;
    return true;
}

std::string upper(std::string_view value)
{
    std::string result(value);
    for (auto& c : result) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return result;
}

std::size_t glyphs(std::string_view text)
{
    return static_cast<std::size_t>(std::ranges::count_if(text, [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }));
}

}

// inspection-keywords-pixi.js linkText: whole-word, case-insensitive matches,
// longest names first, with the browser's aliases.
std::string View::linkTerms(std::string_view text, const CardTerms& terms, std::string_view exclude) const
{
    static constexpr std::array<std::string_view, 6> aliases{"Activate", "Activates", "Workers", "Scholars", "Warriors", "Requires"};
    std::vector<std::pair<std::string_view, std::string_view>> names;
    for (const auto& [term, definition] : terms) names.emplace_back(term, term);
    for (const auto alias : aliases) names.emplace_back(alias, termAlias(alias));
    std::ranges::stable_sort(names, [](const auto& a, const auto& b) { return a.first.size() > b.first.size(); });
    std::string html;
    std::size_t plain = 0;
    for (std::size_t at = 0; at < text.size();) {
        if (at > 0 && wordChar(text[at - 1])) { ++at; continue; }
        const auto match = std::ranges::find_if(names, [&](const auto& name) {
            return !name.first.empty() && sameText(text, at, name.first) &&
                (at + name.first.size() == text.size() || !wordChar(text[at + name.first.size()]));
        });
        if (match == names.end() || match->second == exclude) { ++at; continue; }
        // RmlUi drops the whitespace-only node between neighbouring links.
        // Keep e.g. "Water Stock" distinct without changing either target.
        const auto gap = text.substr(plain, at - plain);
        html += (plain && gap == " " ? "\xc2\xa0" : escape(gap)) +
            "<span class=\"term-link\" data-op=\"cards-term\" data-id=\"" +
            escape(match->second) + "\">" + escape(text.substr(at, match->first.size())) + "</span>";
        at += match->first.size();
        plain = at;
    }
    return html + escape(text.substr(plain));
}

std::string View::cardReadingMarkup(const CardRules& rules, std::string_view label, const std::vector<std::string>& tags,
    const PieceFace* face, const CardTerms* terms) const
{
    const auto copy = [&](std::string_view text) { return terms ? linkTerms(text, *terms) : escape(text); };
    std::string html = "<div class=\"rr\"><div class=\"rr-chips\">";
    if (!terms && face && !face->tier.empty())
        html += "<span class=\"rr-chip rr-quality\"><span class=\"rr-stud\" style=\"decorator:image(stud-" +
            face->tier + " contain);\"></span>" + upper(face->tier) + "</span>";
    std::vector<std::string> chips{rules.classLabel, rules.type};
    chips.insert(chips.end(), tags.begin(), tags.end());
    for (std::size_t i = 0; i < chips.size(); ++i) {
        if (chips[i].empty() || std::find(chips.begin(), chips.begin() + static_cast<std::ptrdiff_t>(i), chips[i]) !=
            chips.begin() + static_cast<std::ptrdiff_t>(i)) continue;
        html += "<span class=\"rr-chip" + std::string(chips[i] == "Knowledge" ? " knowledge" : "") + "\">" + copy(upper(chips[i])) + "</span>";
    }
    html += "</div><div class=\"rr-plaque\"><div class=\"rr-title\">" + escape(label) + "</div>";
    if (face && face->tier != "bronze") {
        const auto base = session_.pieceFace(face->id);
        if (base && base->tier != face->tier) {
            // Compare printed values only. A live capacity may also include
            // terrain and local support, which are explained on the board.
            const auto printed = face->installed ? session_.pieceFace(face->id, face->tier) : std::nullopt;
            const auto& quality = printed ? *printed : *face;
            auto gain = title(base->tier) + " › " + title(face->tier);
            if (quality.stockCapacity > base->stockCapacity)
                gain += " · +" + number(quality.stockCapacity - base->stockCapacity) + " Stock capacity";
            if (quality.workerCapacity > base->workerCapacity) {
                const auto extra = quality.workerCapacity - base->workerCapacity;
                gain += " · +" + number(extra) + (extra == 1 ? " worker slot" : " worker slots");
            }
            html += "<p class=\"rr-upgrade\">" + escape(gain) + "</p>";
        }
    }
    if (face && face->stockCapacity > 0 && !face->stockTraits.empty()) {
        // These are traits of one Stock, not separate stacks or payments.
        html += "<div class=\"rr-stock\"><span>" + copy("Stock traits") + "</span>";
        for (const auto& trait : face->stockTraits) {
            html += "<span class=\"rr-good\"><span class=\"rr-icon\" style=\"decorator:image(" +
                faceSprite("trait:" + trait) + " contain);\"></span>" + copy(trait) + "</span>";
        }
        html += "</div>";
    }
    if (face && face->completedCycles) {
        html += "<div class=\"rr-construction\"><p class=\"rr-construction-head\">CONSTRUCTION · " + number(*face->completedCycles) + "/" +
            number(face->requiredCycles) + " paid " + title(rules.constructionPhase) + " phases</p>";
        for (const auto& input : face->inputs) {
            if (input.kind != "consume") continue;
            std::string names;
            html += "<p class=\"rr-cost-line\">";
            for (const auto& trait : input.traits) {
                html += "<span class=\"rr-icon\" style=\"decorator:image(" + faceSprite("trait:" + trait) + " contain);\"></span>";
                names += (names.empty() ? "" : " / ") + trait;
            }
            html += "<span>" + copy("−" + number(input.amount, 2) + " " + names + " Stock per phase") + "</span></p>";
        }
        html += "</div>";
    }
    html += "<div class=\"rr-effects" + std::string(rules.type == "Charge" ? " charge" : "") + "\">";
    for (std::size_t i = 0; i < rules.effects.size(); ++i) {
        const auto& effect = rules.effects[i];
        const auto& when = effect.condition;
        const bool previous = !when.empty() && i && rules.effects[i - 1].condition == when;
        const bool next = !when.empty() && i + 1 < rules.effects.size() && rules.effects[i + 1].condition == when;
        if (next && !previous)
            html += "<div class=\"rr-group\"><p class=\"rr-timing\">" + copy(title(when)) + "</p>";
        const bool passive = rules.passive || effect.passive;
        html += "<p class=\"rr-line" + std::string(passive ? " passive" : "") + "\">";
        if (!passive) {
            const bool stacked = !terms && effect.timing.size() >= 20;
            if (!effect.timing.empty()) html += "<span class=\"rr-timing\">" + copy(effect.timing) + "</span>";
            html += stacked ? "<br/>" : "<span class=\"rr-arrow\">›</span>";
        }
        html += "<span class=\"rr-text\">" + copy(previous || next ? effect.text : effect.fullText()) + "</span></p>";
        if (previous && !next) html += "</div>";
    }
    if (rules.effects.empty())
        html += "<p class=\"rr-line passive\"><span class=\"rr-text\">" +
            copy(rules.passive ? "No ongoing effect." : "No Activation effect.") + "</span></p>";
    html += "</div>";
    auto active = rules.active;
    if (face && face->kind == "structure" && face->inactive) active = false;
    if (!rules.trigger.empty() || !rules.requirements.empty() || rules.chaosCost || rules.monsterPressureCost) {
        html += "<div class=\"rr-conditions\">";
        if (rules.monsterPressureCost)
            html += "<p class=\"rr-cost-line\"><span class=\"rr-icon\" style=\"decorator:image(" + faceSprite("monster") +
                " contain);\"></span><span>" + copy("+" + number(rules.monsterPressureCost, 2) + " Creep") + "</span></p>";
        if (rules.chaosCost)
            html += "<p class=\"rr-cost-line\"><span class=\"rr-icon\" style=\"decorator:image(" + faceSprite("chaos") +
                " contain);\"></span><span>+" + number(rules.chaosCost, 2) + "</span></p>";
        if (!rules.trigger.empty()) html += "<p class=\"rr-trigger\">" + copy(rules.trigger) + "</p>";
        if (!rules.requirements.empty()) {
            std::string joined;
            for (const auto& line : rules.requirements) joined += (joined.empty() ? "" : " ") + line;
            html += "<p class=\"rr-requirements\">" + copy(joined) + "</p>";
        }
        if (face && face->kind == "structure" && !rules.requirements.empty() && active)
            html += *active ? "<p class=\"rr-small\">Requirement met. Bonuses active.</p>" :
                "<p class=\"rr-small rr-inactive\">Inactive: requirements not met. Bonuses do not apply.</p>";
        html += "</div>";
    }
    if (!rules.flavour.empty()) html += "<div class=\"rr-flavour\">" + escape(rules.flavour) + "</div>";
    return html + "</div></div>";
}

std::string View::cardSymbolsMarkup(const std::vector<CardSymbol>& rows, const PieceFace& face, const CardTerms& terms) const
{
    const auto image = [&](std::string_view sprite, std::string_view extra = {}) {
        return "<span class=\"sym-icon\" style=\"decorator:image(" + std::string(sprite) + " contain);" + std::string(extra) + "\"></span>";
    };
    std::string html = "<div class=\"symbols\"><p class=\"symbols-head\">SYMBOLS</p>";
    bool fittings = false;
    for (const auto& row : rows) {
        if (row.kind == "fitting" && !fittings) {
            fittings = true;
            html += "<p class=\"symbols-head fitting-head\">BOARD MODIFIERS</p>";
        }
        std::string mark;
        if (row.kind == "trait") mark = image(faceSprite("trait:" + row.value));
        else if (row.kind == "icon") mark = image(faceSprite(row.value));
        else if (row.kind == "season") mark = row.value == "summer" ? image(faceSprite("year")) : row.value == "winter" ?
            image(faceSprite("winter")) : image(row.value == "autumn" ? "season-autumn" : "season-spring");
        else if (row.kind == "wheel")
            mark = "<span class=\"sym-wheel\" style=\"decorator:image(/images/dark-fantasy/resource-language-v1/" + row.value +
                ".png contain);\">" + image(faceSprite(row.icon)) + "</span>";
        else if (row.kind == "glyph" || row.kind == "fitting") mark = "<span class=\"sym-glyph" + std::string(glyphs(row.value) > 3 ? " small" : "") + "\">" +
            cardValue(row.value) + "</span>";
        else if (row.value == "worker") mark = image(face.workers > 0 ? "pawn-assigned" : "pawn-vacant");
        else if (row.value == "jewel") mark = image("stud-" + face.tier);
        else if (row.value == "capacity") mark = "<span class=\"sym-capacity\"></span>";
        else if (row.value == "meter") {
            const auto steps = static_cast<int>(std::clamp(face.chargeThreshold > 0 ? face.chargeThreshold : 1., 1., 12.));
            mark = "<span class=\"sym-meter\">";
            for (int i = 0; i < steps; ++i) mark += "<span></span>";
            mark += "</span>";
        }
        const bool known = std::ranges::any_of(terms, [&](const auto& term) { return term.first == row.name; });
        const auto detail = row.value == "worker" ? " · " + (face.installed ?
            number(face.workers) + "/" + number(face.workerCapacity) + " assigned" :
            number(face.workerCapacity) + (face.workerCapacity == 1 ? " slot" : " slots")) :
            row.value == "jewel" ? " · " + title(face.tier) : std::string{};
        const auto label = "<span class=\"sym-mark\">" + mark + "</span><span>" + escape(row.name + detail) + "</span>";
        if (known)
            html += "<button class=\"sym-row term-link\" data-op=\"cards-term\" data-id=\"" + escape(row.name) +
                "\">" + label + "<span class=\"sym-open\">›</span></button>";
        else html += "<div class=\"sym-row\">" + label + "</div>";
    }
    return html + "</div>";
}

// data-card="id|tier|inactive": hover, long press and pinned tap share the same rules.
std::string View::cardQuickRead(std::string_view key, bool* longReading) const
{
    const auto bar = key.find('|');
    const auto id = key.substr(0, bar);
    const auto rest = bar == std::string_view::npos ? std::string_view{} : key.substr(bar + 1);
    const auto tier = rest.substr(0, rest.find('|'));
    const bool inactive = rest.ends_with("|inactive");
    const auto rules = session_.cardRulesAt(id, tier);
    const auto card = session_.card(id, tier);
    if (!rules || !card) return {};
    if (longReading) {
        // Short effects sit beside the card. Long rules need a longer line
        // measure on landscape phones, especially with a construction bill.
        auto length = rules->trigger.size();
        for (const auto& line : rules->requirements) length += line.size();
        for (const auto& line : rules->effects) length += line.timing.size() + line.text.size() + line.condition.size();
        *longReading = length > 165 || rules->effects.size() >= 5;
    }
    auto face = session_.pieceFace(id, tier);
    if (face) face->inactive = inactive;
    return cardReadingMarkup(*rules, card->name, card->tags, face ? &*face : nullptr, nullptr);
}

const char* View::cardScrollTarget() const
{
    return glanceOpen_ ? "card-glance-rules" : inspectedCard_ ? "card-window-scroll" : "research-scroll";
}

bool View::canReadCard(const Rml::Element& source) const
{
    if (!source.HasAttribute("data-card") || source.HasAttribute("disabled") ||
        inspectedCard_ || settlementReadingOpen_) return false;
    const auto op = source.GetAttribute<Rml::String>("data-op", "");
    if (libraryOpen_) return op == "cards-card";
    if (shopOpen_) return op == "cards-shop" ||
        (shopSource_.first.empty() && (op == "life-slot" || op == "life-origin"));
    return op == "settlement-practice" || op == "settlement-building";
}

// Construction spaces are separate drop targets over a single printed face.
static void markReading(Rml::Element& source, bool reading)
{
    auto* frame = source.GetAttribute<Rml::String>("data-op", "") == "life-origin" ?
        source.GetParentNode() : &source;
    if (frame) frame->SetClass("reading-card", reading);
}

bool View::openCardGlance(Rml::Element& source)
{
    bool longReading = false;
    auto markup = cardQuickRead(source.GetAttribute<Rml::String>("data-card", ""), &longReading);
    if (markup.empty()) return false;
    const auto counters = source.GetAttribute<Rml::String>("data-counters", "");
    if (!counters.empty()) markup += "<p class=\"rr-counters\">" + escape(counters) + "</p>";

    // Keep the original piece and its price in view. The compact reading owns
    // the next tap so dismissing it over a ticket cannot also buy the card.
    const auto safe = bounds("layout-frame");
    const bool market = shopOpen_ && source.IsClassSet("shop-offer");
    // Keep the reading in one place while comparing neighbours. A panel
    // beside a single piece can put Full details on top of the next one.
    const auto op = source.GetAttribute<Rml::String>("data-op", "");
    const bool settlement = op == "settlement-practice" || op == "settlement-building";
    const auto at = market ? bounds("shop-market") :
        shopOpen_ && source.HasAttribute("data-piece") ? bounds("shop-practices") :
        settlement ? bounds("settlement-practices") : bounds(source);
    const auto gap = 7.f * density_;
    const auto left = at.x - safe.x;
    const auto right = left + at.w;
    const auto room = std::max(safe.w - right, left) - 2 * gap;
    const auto width = std::min((longReading ? 500.f : 346.f) * density_,
        std::clamp(room, .3f * safe.w, .43f * safe.w));
    const bool placeRight = safe.w - right >= left;
    // In a scrolling catalogue the adjacent column is usually the next
    // comparison. Keep that column clear by using the far edge.
    const auto x = libraryOpen_ ? (placeRight ? safe.w - width - gap : gap) :
        (placeRight ? right + gap : left - width - gap);
    auto& panel = element("card-glance");
    panel.SetClass("long-reading", longReading);
    panel.SetClass("offer-glance", market);
    panel.SetClass("movable", shopOpen_ && source.HasAttribute("data-piece"));
    if (auto* previous = glanceOpener_.get()) markReading(*previous, false);
    markReading(source, true);
    const auto percent = [&](float value) { return number(value * 100 / std::max(1.f, safe.w), 2) + "%"; };
    panel.SetProperty("width", percent(width));
    panel.SetProperty("left", percent(std::clamp(x, gap, std::max(gap, safe.w - width - gap))));
    auto& rules = element("card-glance-rules");
    rules.SetInnerRML(markup);
    rules.SetScrollTop(0);
    glanceOpener_ = source.GetObserverPtr();
    glanceOpen_ = true;
    show(element("cards-layer"), true);
    show(element("card-glance-dismiss"), true);
    show(panel, true);
    element("card-expand").Focus(true);
    return true;
}

void View::renderCardReference(Rml::Element* anchor)
{
    auto& panel = element("card-reference");
    if (cardTermPath_.empty()) {
        panel.SetClass("card-open", false);
        return;
    }
    const auto& term = cardTermPath_.back();
    const auto found = std::ranges::find_if(cardTerms_, [&](const auto& row) { return row.first == term; });
    const auto definition = found == cardTerms_.end() ? std::string{} : found->second;
    panel.SetInnerRML("<div id=\"card-reference-dismiss\" data-op=\"cards-term-close\"></div><div id=\"card-reference-panel\" role=\"dialog\" "
        "aria-label=\"" + escape(term) + "\"><div class=\"card-reference-head\">" +
        button("cards-term-back", {}, "‹ Back", "card-reference-back", "Return to the previous reading.") +
        "<button class=\"button card-reference-close\" data-op=\"cards-term-close\" data-id=\"\" aria-label=\"Close reference\">×</button></div>"
        "<div id=\"card-reference-scroll\"><h3>" + escape(term) + "</h3><p>" + linkTerms(definition, cardTerms_, term) + "</p></div></div>");
    panel.SetClass("card-open", true);
    if (anchor) {
        // Below the tapped term when it fits, otherwise above it.
        const auto window = bounds("card-window");
        const auto at = bounds(*anchor);
        const auto width = window.w * .4f, height = window.h * .78f;
        const auto x = std::clamp(at.x - window.x, 12 * density_, std::max(12 * density_, window.w - width - 12 * density_));
        const auto below = at.y - window.y + at.h + 10 * density_;
        const auto y = std::clamp(below + height <= window.h - 12 * density_ ? below : at.y - window.y - height - 10 * density_,
            12 * density_, std::max(12 * density_, window.h - height - 12 * density_));
        cardReferenceAt_ = {x, y};
    }
    auto& box = element("card-reference-panel");
    box.SetProperty("left", number(cardReferenceAt_.x) + "px");
    box.SetProperty("top", number(cardReferenceAt_.y) + "px");
    element("card-reference-scroll").SetScrollTop(0);
    if (auto* back = panel.QuerySelector(".card-reference-back")) back->Focus(true);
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
    const auto* snapshot = session_.displayed();
    if (!snapshot || researchRevision_ == session_.viewRevision()) return;
    const bool regional = snapshot->realm.has_value();
    const bool force = researchRevision_ == ~std::uint64_t{} || regional != regionalLibrary_;
    regionalLibrary_ = regional;
    researchRevision_ = session_.viewRevision();
    const auto progression = session_.research();
    auto& button = element("research-hud");
    // A new appointment (or move to another Hamlet) may leave the numerical
    // odds unchanged. This is the Vassal's location, independent of map focus.
    const auto location = regional ? session_.viewedVassalRegion() : std::string{};
    const bool moved = regional && button.GetAttribute<Rml::String>("data-library-region", "") != location;
    if (!force && !moved && progression == research_) return;
    bool accessChanged = force;
    for (std::size_t i = 0; i < progression.tiers.size(); ++i)
        accessChanged |= progression.tiers[i].unlocked != research_.tiers[i].unlocked;
    research_ = progression;
    const auto current = title(research_.tiers[research_.tier].id);
    const auto total = number(research_.total, research_.total != std::floor(research_.total) ? 1 : 0);
    const auto stages = developmentSteps();
    const auto& stage = stages[research_.tier];
    const auto here = std::ranges::find(snapshot->regions, location, &Region::id);
    const bool stationed = !location.empty() && here != snapshot->regions.end();
    std::string hud;
    if (regional) {
        button.SetAttribute("data-library-region", location);
        hud = stationed ? "<span>Library</span><span class=\"library-stud\" style=\"decorator:image(stud-" +
            std::string(research_.tiers[research_.tier].id) + " contain);\"></span><strong>" + stage.name + "</strong>" :
            cardIcon("research") + "<span>Library</span>";
        const auto context = stationed ? "Vassal in " + here->name + " · " + stage.name + ". Offers up to " + current + "." :
            "Your Vassal’s location determines which tiers can appear.";
        button.SetAttribute("aria-label", "Open Card Library. " + context);
        button.SetAttribute("data-help", "Browse cards. " + context);
    } else {
        hud = "<span class=\"research-label\">Research ›</span><span class=\"research-value\">" +
            total + " · " + current + "</span>";
    }
    if (hud != researchHud_) {
        button.SetInnerRML(researchHud_ = hud);
        if (!regional) {
            button.SetAttribute("aria-label", "Research " + total + ", " + current + ". Open Research Library.");
            const auto next = nextMilestone(research_);
            button.SetAttribute("data-help", "Research " + total + " · " + current + (next ? " · " +
                next->label + " at " + number(next->threshold) : " · All tiers unlocked"));
        }
    }
    if (!libraryOpen_) return;
    std::string html = "<div class=\"research-summary\"><strong>";
    if (regional) {
        html += (stationed ? "Vassal in " + escape(here->name) + " · " + stage.name + " · Up to " + current :
            "No Vassal · Showing Hamlet odds") + "</strong>";
        element("research-notes").SetInnerRML("Local development unlocks tiers. Research" +
            (research_.total > 0 ? " (" + total + ")" : std::string{}) +
            " improves the odds of the highest tier. Ingenuity can raise the final quality.");
    } else {
        const auto next = nextMilestone(research_);
        html += cardIcon("research") + total + " Research · " + current + "</strong><span class=\"quiet\">" +
            (next ? escape(next->label) + " at " + number(next->threshold) + " (" +
                number(next->threshold - research_.total, 1) + " to go)" : "All tiers unlocked") + "</span>";
    }
    html += "</div><div class=\"research-tiers\">";
    for (std::size_t i = 0; i < research_.tiers.size(); ++i) {
        const auto& tier = research_.tiers[i];
        const auto chance = tier.chance * 100;
        const auto percent = number(chance, std::abs(chance - std::round(chance)) > 0.0001 ? 1 : 0) + "%";
        html += "<div class=\"research-tier " + std::string(tier.id) + (tier.unlocked ? "" : " tier-locked") +
            (i == research_.tier ? " tier-current" : "") + "\">";
        if (regional) {
            html += skyline(stages[i].rank) + "<div class=\"library-stage\"><span>" + stages[i].name +
                "</span><strong><span class=\"library-stud\" style=\"decorator:image(stud-" + std::string(tier.id) +
                " contain);\"></span>" + title(tier.id) + "</strong></div><div class=\"library-odds\">" +
                (tier.unlocked ? "<span class=\"tier-chance\">" + percent + "</span><span>Practice odds</span>" :
                    "<span>Locked</span>") + "</div></div>";
            continue;
        }
        html += "<p class=\"tier-access\">" + std::string(tier.unlocked ? "Unlocked" : "Locked") +
            "</p><strong>" + title(tier.id) + "</strong><p class=\"tier-requirement\">" +
            (tier.threshold ? number(tier.threshold) + " Research" : "Starting tier") +
            "</p><p class=\"tier-chance\">" + (tier.unlocked ? percent : "0%") +
            "</p><p class=\"tier-chance-label\">Offer chance</p></div>";
    }
    element("research-progress").SetInnerRML(html + "</div>");
    if (accessChanged) refreshLibraryCards();
}

void View::refreshLibraryCards()
{
    const auto matching = [&](const CardReading& card) { return matchesResearchFilters(card, researchFilters_, research_); };
    std::string html;
    std::size_t count = 0;
    for (std::size_t i = 0; i < research_.tiers.size(); ++i) {
        const auto& tier = research_.tiers[i];
        std::string group;
        for (const auto& card : library_.cards) {
            if (card.tier != tier.id || !matching(card)) continue;
            ++count;
            group += "<button class=\"button library-card " + card.kind + " " + card.tier + (tier.unlocked ? "" : " tier-locked") +
                "\" data-op=\"cards-card\" data-id=\"" + escape(card.id) + "\" aria-label=\"Inspect " + escape(card.name) +
                "\" data-card-quick=\"true\" data-card=\"" + escape(card.id + "|" + card.tier) + "\" data-help=\"" +
                escape(card.rule) + "\">" + cardFace(card) + "</button>";
        }
        if (!group.empty()) {
            const auto unlock = regionalLibrary_ ? developmentSteps()[i].name :
                tier.threshold ? number(tier.threshold) + " Research" : "Starting tier";
            html += "<div class=\"library-tier " + std::string(tier.id) + "\"><h3>" + title(tier.id) +
                "</h3><span>" + unlock + (tier.unlocked ? " · Unlocked" : " · Locked") + "</span></div>" +
                "<div class=\"library-grid\">" + group + "</div>";
        }
    }
    element("research-results").SetInnerRML(std::to_string(count) + " of " + std::to_string(library_.cards.size()) +
        " cards <span class=\"quiet\">· " + (regionalLibrary_ ? "Base quality shown" : "Practice offer chances before Ingenuity") + "</span>");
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

// chronicle-inspection.js addPracticeInspection: the face (and any cost) on
// the left, the shared rules reading in the middle and the Symbols key on the
// right. The inspection is centred over the screen like the browser's.
void View::openCard(CardReading card, std::string detail, std::optional<PieceFace> face, std::string footer)
{
    if (auto* focus = context_.GetFocusElement()) cardOpener_ = focus->GetObserverPtr();
    inspectedCard_ = std::move(card);
    cardTermPath_.clear();
    renderCardReference(nullptr);
    show(element("cards-layer"), true);
    show(element("card-window"), true);
    show(element("card-scrim"), true);
    const auto& reading = *inspectedCard_;
    const auto printed = session_.pieceFace(reading.id, reading.tier);
    const auto* shown = face ? &*face : printed ? &*printed : nullptr;
    const auto tier = shown ? shown->tier : reading.tier;
    element("card-window-title").SetInnerRML(escape(upper(tier) + " · " + upper(reading.kind)));
    element("card-close").SetAttribute("aria-label", "Close " + reading.name);
    element("card-window-face").SetInnerRML("<div class=\"inspection-piece " + reading.kind + "\">" +
        (shown ? pieceFace(*shown) : shopArt(reading.id, "contain")) + "</div>" +
        (footer.empty() ? "" : "<div class=\"inspection-cost\">" + footer + "</div>"));
    auto& body = element("card-window-scroll");
    auto& symbols = element("card-window-symbols");
    const auto rules = session_.cardRulesAt(reading.id, tier);
    if (rules && shown) {
        std::vector<std::string> traits = shown->stockTraits;
        for (const auto& input : shown->inputs) traits.insert(traits.end(), input.traits.begin(), input.traits.end());
        for (const auto& trigger : shown->triggers) if (!trigger.trait.empty()) traits.push_back(trigger.trait);
        for (const auto& bonus : shown->bonuses) traits.insert(traits.end(), bonus.traits.begin(), bonus.traits.end());
        const auto rows = session_.cardSymbols(*shown, *rules, inspectedMultipliers_.first, inspectedMultipliers_.second);
        std::vector<std::string> names;
        for (const auto& row : rows) names.push_back(row.name);
        cardTerms_ = inspectionTerms(*rules, reading.tags, traits, names);
        body.SetInnerRML(cardReadingMarkup(*rules, reading.name, reading.tags, shown, &cardTerms_) +
            (detail.empty() ? "" : "<div class=\"inspection-detail\">" + detail + "</div>"));
        symbols.SetInnerRML(cardSymbolsMarkup(rows, *shown, cardTerms_));
    } else {
        cardTerms_.clear();
        body.SetInnerRML("<p class=\"rule\">" + escape(reading.rule) + "</p>" + detail);
        symbols.SetInnerRML({});
    }
    inspectedMultipliers_ = {1, 1};
    body.SetScrollTop(0);
    symbols.SetScrollTop(0);
    element("card-close").Focus(true);
}

bool View::backCards()
{
    if (glanceOpen_) {
        glanceOpen_ = false;
        show(element("card-glance"), false);
        show(element("card-glance-dismiss"), false);
        show(element("cards-layer"), cardOverlayOpen());
        if (auto* opener = glanceOpener_.get()) {
            markReading(*opener, false);
            opener->Focus(true);
        }
        else if (libraryOpen_) element("library-close").Focus(true);
        glanceOpener_.reset();
        return true;
    }
    if (inspectedCard_ && !cardTermPath_.empty()) {
        cardTermPath_.pop_back();
        renderCardReference(nullptr);
        if (cardTermPath_.empty()) element("card-close").Focus(true);
        return true;
    }
    if (inspectedCard_) {
        inspectedCard_.reset();
        auto& window = element("card-window");
        show(window, false);
        show(element("card-scrim"), false);
        if (window.IsClassSet("settlement-anchored")) {
            window.SetClass("settlement-anchored", false);
            selection_.card.reset();
            building_.reset();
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
    if ((op == "cards-expand" || op == "cards-move") && glanceOpen_) {
        const auto source = glanceOpener_;
        backCards();
        if (auto* opener = source.get()) {
            const auto action = opener->GetAttribute<Rml::String>("data-op", "");
            const auto key = opener->GetAttribute<Rml::String>("data-id", "");
            if (action == "life-slot" || action == "life-origin") {
                if (!shopOpen_ || !shopSource_.first.empty() || opener->HasAttribute("disabled")) return;
                if (op == "cards-move") activateShop(action, key);
                else activateCards("cards-shop", opener->GetAttribute<Rml::String>("data-piece", ""), *opener);
            } else if (op == "cards-move") return;
            else if (action == "cards-card" || action == "cards-shop") activateCards(action, key, *opener);
            else if (action == "settlement-practice" || action == "settlement-building")
                activateSettlement(action, key, *opener);
        }
    } else if (op == "cards-close") {
        // Hit-test visible paint, including clipped Library rows. The scrim
        // consumes the tap. Never dispatch it to a price or placement.
        if (glanceOpen_ && control.GetId() == "card-glance-dismiss") {
            const auto* ignore = libraryOpen_ ? &control : &element("cards-layer");
            auto* target = context_.GetElementAtPoint({pointer_.x, pointer_.y}, ignore);
            while (target && !target->HasAttribute("data-op")) target = target->GetParentNode();
            if (target && target != glanceOpener_.get() && canReadCard(*target) &&
                openCardGlance(*target)) return;
        }
        cardTermPath_.clear();
        backCards();
    } else if (op == "cards-term" && inspectedCard_) {
        const bool first = cardTermPath_.empty();
        if (std::ranges::none_of(cardTerms_, [&](const auto& row) { return row.first == id; })) return;
        if (first || cardTermPath_.back() != id) cardTermPath_.push_back(id);
        renderCardReference(first ? &control : nullptr);
    } else if (op == "cards-term-back") backCards();
    else if (op == "cards-term-close") {
        cardTermPath_.clear();
        renderCardReference(nullptr);
        element("card-close").Focus(true);
    }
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
    }
    else if (op == "cards-card") {
        const auto found = std::ranges::find(library_.cards, id, &CardReading::id);
        if (found != library_.cards.end()) {
            openCard(*found);
            cardOpener_ = control.GetObserverPtr();
        }
    } else if (op == "cards-shop") {
        const auto* shop = life_.shop ? &*life_.shop : nullptr;
        if (!shop) return;
        const auto offer = std::ranges::find(shop->offers, id, &ShopItem::id);
        if (offer != shop->offers.end()) {
            if (auto card = session_.card(offer->art, offer->tier)) openCard(std::move(*card),
                offer->reason.empty() ? "" : "<p class=\"blocked-reason\">" + escape(offer->reason) + "</p>", {},
                costMarkup(offer->price, !offer->reason.empty()));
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
        const bool regional = session_.displayed()->realm.has_value();
        const auto* heading = regional ? "Card Library" : "Research Library";
        element("library-title").SetInnerRML(heading);
        element("research-library").SetAttribute("aria-label", heading);
        if (!regional) element("research-notes").SetInnerRML("Structures keep their printed tier.");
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
