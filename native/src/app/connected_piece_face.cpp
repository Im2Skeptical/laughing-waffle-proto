// One physical card face for the board, Shop, Library and inspector. This
// ports the browser's settlement-piece-pixi.js and piece-face-chrome.js.
// Geometry stays in the browser's piece units (a Practice is 170 x 238). The
// fitted wrapper's font-size is ten units, so every length below is unit/10 em.
#include "connected_view.hpp"
#include "connected_markup.hpp"

#include <algorithm>
#include <cmath>
#include <functional>

namespace waffle::connected {
namespace {
using namespace markup;

constexpr double practiceWidth = 170, practiceHeight = 238, cellWidth = 120, structureHeight = 160;
constexpr double fittingGap = 8, fittingHeight = 46;

std::string em(double units) { return number(units / 10, 3) + "em"; }

std::string box(double x, double y, double w, double h)
{
    return "left:" + em(x) + ";top:" + em(y) + ";width:" + em(w) + ";height:" + em(h) + ";";
}

// JavaScript String(number) for the rounded values faces print.
std::string js(double value)
{
    value = std::round(value * 100) / 100;
    auto text = number(value, 2);
    while (text.find('.') != std::string::npos && (text.back() == '0' || text.back() == '.')) {
        const bool dot = text.back() == '.';
        text.pop_back();
        if (dot) break;
    }
    return text == "-0" ? "0" : text;
}

double textWidth(std::string_view text, double size)
{
    double width = 0;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const auto c = static_cast<unsigned char>(text[i]);
        if (c >= 0x80) {
            // One multi-byte symbol (×, −, ◇): count it once.
            while (i + 1 < text.size() && (static_cast<unsigned char>(text[i + 1]) & 0xC0) == 0x80) ++i;
            width += .58;
        } else width += c == '/' || c == '.' ? .36 : c == '+' ? .58 : c >= '0' && c <= '9' ? .58 : .55;
    }
    return width * size;
}

// Print the name on the piece, so it travels with the painting during a
// drag. Measure the actual Book cut at a common size: choosing the line
// break from a thumbnail's rounded pixels would change it in inspection.
struct Inscription {
    double height;
    std::string markup;
};

double bookWidth(const std::string& text)
{
    auto* engine = Rml::GetFontEngineInterface();
    const auto book = engine->GetFontFaceHandle("book", Rml::Style::FontStyle::Normal, Rml::Style::FontWeight::Bold, 48);
    const Rml::String language;
    return book ? engine->GetStringWidth(book, text, {language}) / 48.0 : textWidth(text, 1);
}

Inscription inscription(const std::string& name, double w, double h, bool practice)
{
    const auto width = w - (practice ? 35 : 30);
    auto height = practice ? 36. : 28.;
    auto size = std::min(height * .60, width / std::max(1.0, bookWidth(name)));
    auto text = escape(name);
    if (size < height * .43) {
        const auto doubleHeight = practice ? 46. : 37.;
        for (auto i = name.find(' '); i != name.npos; i = name.find(' ', i + 1)) {
            const auto first = name.substr(0, i), second = name.substr(i + 1);
            const auto split = std::min(doubleHeight * .36, width / std::max({1.0, bookWidth(first), bookWidth(second)}));
            if (split > size) {
                text = escape(first) + "<br/>" + escape(second);
                size = split;
                height = doubleHeight;
            }
        }
    }
    // The last four units belong to the cast rail. The type must clear
    // the rail even when a descender ends the second line.
    return {height, "<div class=\"f-name\" style=\"" + box(2, h - height - 2, w - 4, height) +
        "\"><span style=\"font-size:" + em(size) + ";\">" + text + "</span></div>"};
}

struct Rect {
    double x{}, y{}, w{}, h{};
};

class Face {
public:
    using Icons = std::function<std::string(std::string_view, double, double, double, std::string_view)>;
    Face(Icons icons, std::string& html, std::string pulse = {}) :
        icons_(std::move(icons)), html_(html), pulse_(std::move(pulse)) {}

    // A pulsing plate marks the causal dock of this second's activation.
    void plate(const Rect& r, bool silver = false, bool pulsing = false, std::string_view role = {})
    {
        html_ += "<div class=\"fp" + std::string(silver ? " silver" : "") + (role.empty() ? "" : " " + std::string(role)) +
            (pulsing ? " face-pulse\"" + pulse_ : "\"") +
            " style=\"" + box(r.x, r.y, r.w, r.h) + "\"></div>";
    }

    void recess(double x, double y, double w, double h)
    {
        html_ += "<div class=\"fr\" style=\"" + box(x, y, w, h) + "\"></div>";
    }

    void icon(std::string_view name, double x, double y, double size, std::string_view extra = {})
    {
        html_ += icons_(name, x, y, size, extra);
    }

    void image(std::string_view source, std::string_view fit, const Rect& r, std::string_view role = {},
        std::string_view extra = {})
    {
        html_ += "<div class=\"fi" + (role.empty() ? std::string() : " " + std::string(role)) + "\" style=\"" +
            box(r.x, r.y, r.w, r.h) + "decorator:image(" + std::string(source) + " " + std::string(fit) + ");" +
            std::string(extra) + "\"></div>";
    }

    // Centred like the browser's anchor .5/.5 numerals. Text shrinks to fit.
    void numeral(std::string_view text, double cx, double cy, double size, double maxWidth = 1e9,
        std::string_view extra = {})
    {
        const auto natural = extra.starts_with(" stock-") ? bookWidth(std::string(text)) * size : textWidth(text, size);
        const auto scale = std::min(1.0, maxWidth / std::max(1.0, natural));
        const auto s = size * scale;
        const auto width = natural * scale + s * .3;
        const auto height = s * 1.25;
        html_ += "<div class=\"fn" + std::string(extra) + "\" style=\"font-size:" + em(s) + ";left:" +
            number((cx - width / 2) / s, 3) + "em;top:" + number((cy - height / 2) / s, 3) + "em;width:" +
            number(width / s, 3) + "em;\">" + cardValue(text) + "</div>";
    }

    void raw(std::string_view text) { html_ += text; }

private:
    Icons icons_;
    std::string& html_;
    std::string pulse_;
};

void seasonIcon(Face& f, std::string_view season, double cx, double cy, double size)
{
    if (season == "summer") f.icon("year", cx - size / 2, cy - size / 2, size);
    else if (season == "winter") f.icon("winter", cx - size / 2, cy - size / 2, size);
    else f.image(season == "autumn" ? "season-autumn" : "season-spring", "contain",
        {cx - size / 2, cy - size / 2, size, size});
}

void eventIcon(Face& f, std::string_view name, double cx, double cy, double size)
{
    f.icon(name, cx - size / 2, cy - size / 2, size);
}

std::optional<Rect> stockTray(Face& f, const PieceFace& face, double w, bool pulse)
{
    if (!(face.stockCapacity > 0)) return {};
    // Keep Stock inside the upper rim. It never changes the card's silhouette.
    const auto& traits = face.stockTraits;
    constexpr double counterWidth = 61, columns = 3, y = 3;
    const auto rows = std::max(1.0, std::ceil(traits.size() / columns));
    const auto occupiedColumns = std::clamp(static_cast<double>(traits.size()), 1.0, columns);
    const auto size = std::min({36.0, (w - counterWidth - 8) / occupiedColumns, 180 / rows});
    const auto width = std::min(w, std::min(columns, static_cast<double>(traits.size())) * size + counterWidth + 8);
    const auto height = rows * size + 5;
    const auto x = w - width;
    f.plate({x, y, width, height}, false, pulse, "f-stock");
    for (std::size_t i = 0; i < traits.size(); ++i) {
        const auto tx = x + 4 + static_cast<double>(i % 3) * size, ty = y + 3 + std::floor(i / 3.0) * size;
        f.icon("trait:" + traits[i], tx, ty, size - 2);
    }
    const auto cx = w - counterWidth / 2 - 2, cy = y + height / 2;
    if (!face.installed) {
        // The definition has no current inventory. Keep its stored-good
        // symbols in the same place as on the board and print the limit.
        // Leave separate gutters against the crate and the right rail.
        // Two bold figures are noticeably wider than their body-text estimate.
        f.icon("stock", cx - 30, cy - 12, 24, "");
        f.numeral(js(face.stockCapacity), cx + 12, cy, 28, 30, " stock-limit");
        return Rect{x, y, width, height};
    }
    // Current over capacity keeps the browser's large/small hierarchy.
    const auto current = js(face.stock), capacity = "/" + js(face.stockCapacity);
    const auto wc = bookWidth(current) * 34, wcap = bookWidth(capacity) * 24;
    const auto scale = std::min(1.0, (counterWidth - 5) / (wc + 2 + wcap));
    const auto left = cx - (wc + 2 + wcap) * scale / 2;
    f.numeral(current, left + wc * scale / 2, cy, 34 * scale, 1e9, face.stock >= face.stockCapacity ? " stock-full" : " stock-value");
    f.numeral(capacity, left + (wc + 2 + wcap / 2) * scale, cy + 4 * scale, 24 * scale, 1e9, " stock-limit");
    return Rect{x, y, width, height};
}

std::optional<Rect> workerDock(Face& f, const PieceFace& face, double w, double h, bool left = false)
{
    if (!(face.workerCapacity > 0)) return {};
    const auto label = "×" + js(face.workerMultiplier);
    const auto width = std::max(38.0, static_cast<double>(js(face.workerMultiplier).size()) * 6 + 13);
    const auto x = left ? 0 : w - width;
    constexpr double pitch = 21, socketWidth = 24;
    const auto y = h - 35;
    const auto slots = face.workerCapacity;
    const auto height = slots * pitch + 5;
    const auto socketX = x + (width - socketWidth) / 2;
    f.plate({socketX, y - height + 3, socketWidth, height}, true, false, "f-staff");
    for (int i = 0; i < static_cast<int>(slots); ++i) {
        const auto cy = y - 11 - i * pitch, cx = socketX + socketWidth / 2;
        const bool occupied = i < static_cast<int>(face.workers);
        f.image(occupied ? "pawn-assigned" : "pawn-vacant", "contain", {cx - 10, cy - 10, 20, 20}, "f-worker");
    }
    f.plate({x, y, width, 35}, true);
    f.numeral(label, x + width / 2, y + 17.5, 23, width - 5);
    return Rect{x, y - height + 3, width, height + 32};
}

std::optional<Rect> researchTray(Face& f, const std::vector<FaceYield>& rows, double w, double y, bool pulse)
{
    if (rows.empty()) return {};
    const bool seasonal = std::ranges::any_of(rows, [](const auto& row) { return !row.season.empty(); });
    const auto width = seasonal ? 90.0 : 65.0, x = w - width, height = rows.size() * 42.0;
    f.plate({x, y, width, height}, false, pulse, "f-research");
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const auto cy = y + 21 + i * 42.0;
        eventIcon(f, "research", x + 14, cy, 23);
        if (!rows[i].season.empty()) seasonIcon(f, rows[i].season, x + 38, cy, 21);
        f.numeral(js(rows[i].value), x + width - 21, cy, 26, 34);
    }
    return Rect{x, y, width, height};
}

double inputWidth(const FaceInput& input)
{
    const auto symbols = std::max<std::size_t>(1, input.traits.size());
    return symbols * 26.0 + 13 + 10 * js(input.amount).size();
}

std::optional<Rect> inputTray(Face& f, const std::vector<FaceInput>& inputs, double right, double h, double left = 0)
{
    if (inputs.empty()) return {};
    // Alternative traits share one socket: A / B is not two separate costs.
    struct Group { const FaceInput* input; double width; };
    std::vector<std::vector<Group>> rows(1);
    const auto maxWidth = std::max(1.0, right - left - 2);
    double used = 0;
    for (const auto& input : inputs) {
        const auto width = inputWidth(input);
        if (used && used + width > maxWidth) { rows.emplace_back(); used = 0; }
        rows.back().push_back({&input, width});
        used += width;
    }
    double widest = 0;
    for (const auto& row : rows) {
        double sum = 0;
        for (const auto& g : row) sum += g.width;
        widest = std::max(widest, sum);
    }
    const auto width = std::min(maxWidth, widest) + 2, height = rows.size() * 31.0 + 4;
    const auto x = std::max(left, right - width), y = h - height;
    f.plate({x, y, width, height}, false, false, "f-inputs");
    for (std::size_t r = 0; r < rows.size(); ++r) {
        double natural = 0;
        for (const auto& g : rows[r]) natural += g.width;
        const auto s = std::min(1.0, (width - 2) / natural);
        const auto ox = x + (width - natural * s) / 2, cy = y + 17.5 + r * 31.0;
        double cursor = 0;
        for (const auto& [input, groupWidth] : rows[r]) {
            // Amounts sit beside, never on top of, their symbol. Alternative
            // traits share a single signed amount in the same socket.
            const auto sx = ox + cursor * s;
            f.recess(sx + s, cy - 14, (groupWidth - 2) * s, 28);
            if (!input->icon.empty()) eventIcon(f, input->icon, sx + 14 * s, cy, 24 * s);
            for (std::size_t i = 0; i < input->traits.size(); ++i) {
                f.icon("trait:" + input->traits[i], sx + (2 + i * 26.0) * s, cy - 12 * s, 24 * s);
                if (i) f.numeral("/", sx + (1 + i * 26.0) * s, cy, 15 * s);
            }
            const auto marker = input->kind == "chaos" || input->kind == "monsterPressure" ? "+" :
                input->kind == "consume" ? "−" : "◇";
            const auto digits = 13 + 10 * js(input->amount).size();
            f.numeral(marker + js(input->amount), sx + (groupWidth - digits / 2 - 1) * s, cy, 18 * s,
                (digits - 3) * s, input->kind == "require" ? "" : " fn-down");
            cursor += groupWidth;
        }
    }
    return Rect{x, y, width, height};
}

void yieldsPlate(Face& f, const std::vector<FaceYield>& rows, double x, double y, double width, bool showIcons,
    double iconX, double numberAt, double iconSize, double numberSize, bool pulse, bool recessed)
{
    f.plate({x, y, width, rows.size() * 27.0 + 4}, false, pulse, "f-yields");
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const auto cy = y + 2 + 27 * (i + .5);
        if (showIcons) {
            if (!rows[i].season.empty()) seasonIcon(f, rows[i].season, iconX, cy, iconSize);
            else eventIcon(f, rows[i].icon, iconX, cy, iconSize);
        }
        if (recessed) f.recess(x + (showIcons ? 24 : 5), cy - 11, width - (showIcons ? 28 : 10), 22);
        f.numeral(rows[i].variable ? "X" : js(rows[i].value), numberAt, cy, numberSize, width - (showIcons ? 25 : 5));
    }
}

void chargeDock(Face& f, const PieceFace& face, double w, double h, const std::vector<FaceYield>& rows,
    bool yieldPulse, bool chargePulse)
{
    const auto workers = workerDock(f, face, w, h, true);
    const auto start = (workers ? workers->w : 0) + (face.inputs.empty() ? 0 : 44);
    inputTray(f, face.inputs, start, h, workers ? workers->w : 0);
    const bool showIcons = rows.size() > 1 || std::ranges::any_of(rows, [](const auto& row) { return row.icon != "stock"; });
    double yieldWidth = 0;
    for (const auto& row : rows)
        yieldWidth = std::max({yieldWidth, showIcons ? 45.0 : 34.0, js(row.value).size() * 12.0 + (showIcons ? 23 : 10)});
    const auto end = w - yieldWidth, y = h - 31, height = 28.0;
    if (!rows.empty()) yieldsPlate(f, rows, end, h - rows.size() * 27.0 - 4, yieldWidth, showIcons, end + 12,
        end + (showIcons ? yieldWidth * .75 : yieldWidth / 2), 20, 25, yieldPulse, true);
    // One chamber per Charge point; large thresholds group points to stay legible.
    const auto x = start, width = end - start, threshold = std::max(1.0, face.chargeThreshold);
    const auto inset = 6.0;
    const auto segments = std::clamp(std::floor((width - inset * 2) / 7), 1., std::min(12., threshold));
    const auto pitch = (width - inset * 2) / segments;
    f.plate({x, y, width, height}, false, chargePulse, "f-charge");
    const auto fill = std::clamp(face.fill, 0.0, 1.0);
    for (int i = 0; i < static_cast<int>(segments); ++i) {
        const auto sx = x + inset + i * pitch, sw = pitch - 2, sy = y + 5, sh = height - 10;
        f.raw("<div class=\"fc\" style=\"" + box(sx, sy, sw, sh) + "\"></div>");
        const auto lit = std::clamp(fill * segments - i, 0.0, 1.0);
        if (lit > 0) f.raw("<div class=\"fc-lit" + std::string(face.inactive ? " blocked" : "") + "\" style=\"" +
            box(sx, sy, sw * lit, sh) + "\"></div>");
    }
    for (const auto ry : {y + 2, y + height - 3})
        f.raw("<div class=\"fc-rail\" style=\"" + box(x + 2, ry - 1, width - 4, 2) + "\"></div>");
    for (int i = 0; i <= static_cast<int>(segments); ++i) {
        const auto px = x + inset - 1 + i * pitch;
        f.raw("<div class=\"fc-jewel\" style=\"" + box(px - 2.2, y + height / 2 - 2.2, 4.4, 4.4) + "\"></div>");
    }
    if (threshold > segments) f.numeral(js(face.charge) + "/" + js(threshold), x + width / 2, y + height / 2, 15, width - 12);
    // Triggers sit above the reservoir and wrap upward, never over sockets or output.
    if (face.triggers.empty()) return;
    constexpr double cell = 27;
    const auto columns = std::max(1.0, std::floor(width / cell));
    const auto count = static_cast<double>(face.triggers.size());
    const auto tw = std::min(columns, count) * cell + 2, th = std::ceil(count / columns) * cell + 3;
    const Rect tray{x, y - th - 2, tw, th};
    f.plate(tray);
    for (std::size_t i = 0; i < face.triggers.size(); ++i) {
        const auto& symbol = face.triggers[i];
        const auto tx = x + 2 + std::fmod(static_cast<double>(i), columns) * cell;
        const auto ty = tray.y + 2 + std::floor(i / columns) * cell;
        if (!symbol.trait.empty()) f.icon("trait:" + symbol.trait, tx, ty, 24);
        else eventIcon(f, symbol.icon, tx + 12, ty + 12, 24);
        if (symbol.event == "stockGenerated" || symbol.event == "stockConsumed") {
            const bool down = symbol.event == "stockConsumed";
            f.numeral(down ? "↓" : "↑", tx + 21, ty + 19, 13, 1e9, down ? " fn-down" : " fn-up");
        }
    }
}

void structureTray(Face& f, const PieceFace& face, double w, double h)
{
    if (face.bonuses.empty()) return;
    constexpr double height = 34, inset = 4, iconSize = 26;
    struct Cell { const FaceBonus* bonus; double x, symbols, valueWidth; std::string value; };
    std::vector<Cell> cells;
    double width = inset;
    for (const auto& bonus : face.bonuses) {
        const bool output = bonus.kind == "outputMultiplier";
        const auto symbolCount = (bonus.kind == "stock" || output) && !bonus.traits.empty() ? bonus.traits.size() : 1;
        const auto symbols = symbolCount * iconSize + (output ? 18 : 0);
        auto value = "+" + js(bonus.amount) + bonus.unit;
        const auto valueWidth = textWidth(value, 23);
        cells.push_back({&bonus, width, symbols, valueWidth, std::move(value)});
        width += symbols + 9 + valueWidth + inset;
    }
    const auto scale = std::min(1.0, (w - 8) / width);
    const auto ox = w - width * scale - 3, oy = h - height * scale - 2;
    f.raw("<div class=\"f-group" + std::string(face.inactive ? " inactive" : "") + "\">");
    f.plate({ox, oy, width * scale, height * scale});
    for (const auto& cell : cells) {
        const auto& bonus = *cell.bonus;
        const bool output = bonus.kind == "outputMultiplier";
        const auto cx = ox + cell.x * scale;
        f.recess(cx, oy + inset * scale, (cell.symbols + 9 + cell.valueWidth) * scale, (height - inset * 2) * scale);
        if ((bonus.kind == "stock" || output) && !bonus.traits.empty()) {
            for (std::size_t i = 0; i < bonus.traits.size(); ++i)
                f.icon("trait:" + bonus.traits[i], cx + (i * iconSize + 2) * scale, oy + (height - iconSize + 3) / 2 * scale,
                    (iconSize - 3) * scale);
        } else f.icon(output ? "stock" : bonus.kind, cx + 2 * scale, oy + (height - iconSize + 3) / 2 * scale, (iconSize - 3) * scale);
        if (output) f.numeral("↑", cx + (cell.symbols - 8) * scale, oy + 17 * scale, 20 * scale);
        f.numeral(cell.value, cx + (cell.symbols + 5 + cell.valueWidth / 2) * scale, oy + height / 2 * scale, 23 * scale);
    }
    f.raw("</div>");
}

void scheduleDial(Face& f, const PieceFace& face, double sourceX, double h, double size, bool pulse = false,
    std::optional<double> nextRow = {})
{
    const auto cy = nextRow.value_or(h - 19), radius = size / 2;
    const auto fill = std::clamp(face.fill, 0.0, 1.0);
    const auto wheel = face.source == "season" ? "solar-wheel" : "moon-wheel";
    f.image("/images/dark-fantasy/resource-language-v1/" + std::string(wheel) + ".png", "contain",
        {sourceX - radius, cy - radius, size, size}, "f-wheel", "transform:rotate(" + number(360 * fill, 1) + "deg);");
    f.plate({sourceX - radius + 5, cy - radius + 5, size - 10, size - 10}, false, pulse, "f-dial");
    const auto& source = face.source;
    const std::string icon = source == "season" ? "year" : source == "passive" ? "activation" :
        source == "crisis" ? "danger" : source;
    if (nextRow) f.numeral("›", sourceX, cy - 1, 29);
    else if (!face.nextSeason.empty()) seasonIcon(f, face.nextSeason, sourceX, cy, 23);
    else eventIcon(f, icon, sourceX, cy, 23);
}

void practiceChrome(Face& f, const PieceFace& face, double w, double h, unsigned pulses)
{
    const auto pulse = [&](unsigned kinds) { return (pulses & kinds) != 0; };
    std::optional<Rect> stock;
    if (face.category == "influence") {
        const Rect tray{w - 65, 2, 65, 42};
        f.plate(tray, true, pulse(faceAllegiance), "f-influence");
        if (face.politicalIcon == "population")
            f.icon(face.allegiance == "crown" ? "crown" : "freeAllegiance", tray.x + tray.w / 2 - 15, tray.y + 5, 30);
        else {
            eventIcon(f, face.politicalIcon.empty() ? "support" : face.politicalIcon, tray.x + 14, tray.y + 20, 23);
            f.numeral(js(face.politicalOutput), tray.x + 44, tray.y + 20, 26, 34);
        }
        stock = tray;
    } else stock = stockTray(f, face, w, pulse(faceStock));
    std::vector<FaceYield> research, rows;
    const bool stockOutput = std::ranges::any_of(face.production, [](const auto& row) { return row.icon == "stock"; });
    for (const auto& row : face.production)
        (!(face.stockCapacity > 0) && !stockOutput && row.icon == "research" ? research : rows).push_back(row);
    // Research is immediate, never retained Stock: it takes allegiance's upper-right address.
    researchTray(f, research, w, stock ? stock->y + stock->h + 2 : 2, pulse(faceResearch));
    if (face.lane == "charge") {
        chargeDock(f, face, w, h, rows, pulse(faceStock | faceActivation), pulse(faceCharge | faceActivation));
        return;
    }
    const auto workers = workerDock(f, face, w, h);
    const auto end = workers ? workers->x : w;
    // One seasonal harvest already has its season on the dial. Print
    // separate season marks only when comparing different harvests.
    const bool showIcons = rows.size() > 1 || face.lane.empty() ||
        (!rows.empty() && rows[0].icon != "stock");
    double widest = 0;
    for (const auto& row : rows) widest = std::max(widest, static_cast<double>(js(row.value).size()));
    const auto yieldWidth = rows.empty() ? 0 : std::max(showIcons ? 48.0 : 38.0, widest * 12 + (showIcons ? 24 : 8));
    const auto yieldHeight = rows.size() * 27.0 + 4;
    const auto sourceSize = face.lane.empty() ? 0.0 : 38.0;
    const auto sourceX = end - yieldWidth - sourceSize / 2;
    if (!rows.empty()) yieldsPlate(f, rows, end - yieldWidth, h - yieldHeight, yieldWidth, showIcons,
        end - yieldWidth + 13, end - yieldWidth + (showIcons ? yieldWidth * .72 : yieldWidth / 2), 21, 24,
        pulse(faceStock | faceActivation | faceResearch), false);
    inputTray(f, face.inputs, sourceX - sourceSize / 2, h);
    if (!face.lane.empty()) {
        // On a seasonal table the wheel points to the next harvest instead
        // of repeating the season icon already printed beside its yield.
        std::optional<double> nextRow;
        if (rows.size() > 1 && !face.nextSeason.empty()) {
            const auto next = std::ranges::find(rows, face.nextSeason, &FaceYield::season);
            if (next != rows.end())
                nextRow = std::min(h - 19, h - yieldHeight + 2 + 27 * (std::distance(rows.begin(), next) + .5));
        }
        scheduleDial(f, face, sourceX, h, sourceSize, pulse(faceActivation), nextRow);
    }
}

void constructionChrome(Face& f, const PieceFace& face, double w, double h)
{
    // Timber braces leave the eventual building visible; the recipe is enlarged.
    f.raw("<div class=\"f-scaffold\"><span style=\"left:18%;\"></span><span style=\"left:70%;\"></span>"
        "<span class=\"cross\" style=\"top:35%;\"></span><span class=\"cross\" style=\"top:62%;\"></span></div>");
    double natural = 4;
    for (const auto& input : face.inputs) natural += inputWidth(input);
    const auto costWidth = std::min(w - 40, natural);
    PieceFace cycle = face;
    cycle.workerCapacity = 0;
    f.raw("<div class=\"f-construction-inputs\">");
    inputTray(f, face.inputs, costWidth, h);
    f.raw("</div>");
    cycle.lane = "scheduled";
    scheduleDial(f, cycle, costWidth + 18, h, 36);
    const auto x = w - 68, y = 5.0;
    f.raw("<div class=\"f-tally\" style=\"" + box(x, y, 65, 32) + "\"><span></span></div>");
    f.numeral(js(face.completedCycles.value_or(0)) + "/" + js(face.requiredCycles), x + 43, y + 16, 22, 40);
}

}

std::string View::faceSprite(std::string_view icon) const
{
    static constexpr std::array<std::string_view, 19> vector{"freeAllegiance", "crown", "monster", "chaos", "population",
        "hourglass", "trade", "knowledge", "research", "housingCapacity", "foodCapacity", "activation", "defense",
        "support", "danger", "campaign", "challenge", "development", "winter"};
    std::string sprite;
    if (icon.starts_with("trait:")) {
        std::string trait(icon.substr(6));
        for (auto& c : trait) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        const auto found = sprites_.find("resource:stock-" + trait);
        sprite = found != sprites_.end() ? found->second : sprites_.at("resource:stock");
    } else if (std::ranges::find(vector, icon) != vector.end()) sprite = "face-" + std::string(icon);
    else if (icon == "year") sprite = "/images/dark-fantasy/resource-language-v1/year.png";
    else {
        const auto found = sprites_.find("resource:" + std::string(icon == "staff" ? "housing" : icon));
        sprite = found != sprites_.end() ? found->second : sprites_.at("resource:stock");
    }
    return sprite;
}

std::string View::faceIcon(std::string_view icon, double x, double y, double size, std::string_view extra) const
{
    return "<span class=\"fi\" style=\"" + box(x, y, size, size) + "decorator:image(" + faceSprite(icon) + " contain);" +
        std::string(extra) + "\"></span>";
}

std::string View::pieceFace(const PieceFace& face, const FaceOptions& options) const
{
    pieceFacesDirty_ = true;
    const bool practice = face.kind == "practice";
    const auto w = practice ? practiceWidth : cellWidth * face.footprint;
    const auto h = practice ? practiceHeight : structureHeight;
    const auto total = h + (options.fittings ? fittingGap + fittingHeight : 0);
    const auto name = inscription(face.name, w, h, practice);
    const auto nameHeight = name.height;
    const auto printHeight = h - nameHeight - 2;
    std::string html = "<div class=\"piece-fit\" data-w=\"" + js(w) + "\" data-h=\"" + js(total) + "\" style=\"width:" +
        em(w) + ";height:" + em(total) + ";\"><div class=\"piece-face " + face.kind + " " + face.tier +
        (face.category == "influence" ? " influence" : "") + (options.state.empty() ? "" : " " + options.state) +
        (face.completedCycles ? " underway" : "") + "\" style=\"width:" + em(w) + ";height:" + em(h) + ";\">";
    if (const auto art = sprites_.find(face.id); art != sprites_.end())
        html += "<div class=\"piece-art\" style=\"bottom:" + em(nameHeight) + ";decorator:image(" + art->second + " cover);\"></div>";
    else html += "<div class=\"piece-art blank\"></div>";
    html += name.markup;
    html += "<div class=\"piece-rim\"></div><div class=\"piece-print\">";
    Face f([this](std::string_view icon, double x, double y, double size, std::string_view extra) {
        return faceIcon(icon, x, y, size, extra);
    }, html, options.pulseSecond ? " data-pulse-second=\"" + std::to_string(*options.pulseSecond) + "\"" : "");
    const auto innerWidth = w - 8, innerHeight = printHeight - 4;
    if (face.completedCycles) constructionChrome(f, face, innerWidth, innerHeight);
    else if (practice) practiceChrome(f, face, innerWidth, innerHeight, options.pulses);
    else structureTray(f, face, innerWidth, innerHeight);
    const bool allegiance = face.allegiance == "crown" || (face.category == "influence" && !face.allegiance.empty());
    if (allegiance) {
        f.plate({2, 2, 80, 29}, false, false, "f-loyalty");
        f.numeral(face.allegiance == "crown" ? "CROWN" : "FREE", 51, 16, 15, 56, " f-allegiance");
    }
    // Match the inspector's quality key. Three traits occupy the entire
    // top edge, so pin the jewel just under that row instead.
    const auto jewelTop = !allegiance && face.stockTraits.size() >= 3 ? 44.0 : 3.0;
    f.image("stud-" + face.tier, "contain", {1, jewelTop, 20, 20}, "f-jewel");
    html += "</div></div>";
    if (options.fittings) {
        // Keep the space even when unmodified so equal pieces keep the
        // same scale. Only print local changes below the card. The worker
        // multiplier on the face itself belongs to a different calculation.
        const auto [output, capacity] = *options.fittings;
        const bool showOutput = std::abs(output - 1) > 1e-9;
        const bool showCapacity = std::abs(capacity - 1) > 1e-9;
        const auto top = h + fittingGap;
        if (showOutput && showCapacity) {
            for (int i = 0; i < 2; ++i) {
                const auto x = i * w / 2;
                f.plate({x, top, w / 2, fittingHeight - 5}, false, false, i ? "pf capacity" : "pf output");
                f.icon(i ? "stock" : "activation", x + 3, top + 7, 27);
                f.numeral("×" + js(i ? capacity : output), x + 56, top + 20, 26, 52);
            }
        } else if (showOutput || showCapacity) {
            f.plate({0, top, w, fittingHeight - 5}, false, false, showOutput ? "pf output" : "pf capacity");
            f.numeral((showOutput ? "Output ×" : "Capacity ×") + js(showOutput ? output : capacity),
                w / 2, top + 20, 24, w - 8);
        }
    }
    return html + "</div>";
}

void View::fitPieceFaces()
{
    if (pieceFacesDirty_) {
        pieceFacesDirty_ = false;
        pieceFits_.clear();
        Rml::ElementList list;
        document_->GetElementsByClassName(list, "piece-fit");
        for (auto* fit : list) pieceFits_.emplace_back(fit->GetObserverPtr(), Rml::Vector2f{-1, -1});
    }
    bool changed = false;
    for (auto& [pointer, size] : pieceFits_) {
        auto* fit = pointer.get();
        auto* parent = fit ? fit->GetParentNode() : nullptr;
        if (!parent) continue;
        const auto area = parent->GetBox().GetSize(Rml::BoxArea::Content);
        if (area.x <= 0 || area.y <= 0 || area == size) continue;
        size = area;
        const auto w = fit->GetAttribute<float>("data-w", practiceWidth);
        const auto h = fit->GetAttribute<float>("data-h", practiceHeight);
        const auto scale = std::min(area.x / w, area.y / h);
        fit->SetProperty("font-size", number(scale * 10, 3) + "px");
        fit->SetProperty("left", number((area.x - w * scale) / 2, 1) + "px");
        fit->SetProperty("top", number((area.y - h * scale) / 2, 1) + "px");
        changed = true;
    }
    if (changed) updateLayout();
}

}
