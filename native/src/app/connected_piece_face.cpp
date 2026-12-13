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
        const auto natural = textWidth(text, size);
        const auto scale = std::min(1.0, maxWidth / std::max(1.0, natural));
        const auto s = size * scale;
        const auto width = natural * scale + s * .3;
        const auto height = s * 1.25;
        html_ += "<div class=\"fn" + std::string(extra) + "\" style=\"font-size:" + em(s) + ";left:" +
            number((cx - width / 2) / s, 3) + "em;top:" + number((cy - height / 2) / s, 3) + "em;width:" +
            number(width / s, 3) + "em;\">" + escape(text) + "</div>";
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
    else f.icon("trait:Plant", cx - size / 2, cy - size / 2, size,
        season == "autumn" ? "image-color:#e0a05a;" : "image-color:#bde897;");
}

void eventIcon(Face& f, std::string_view name, double cx, double cy, double size)
{
    f.icon(name, cx - size / 2, cy - size / 2, size);
}

std::optional<Rect> stockTray(Face& f, const PieceFace& face, double w, bool pulse)
{
    if (!(face.stockCapacity > 0)) return {};
    // Three tags plus the counter span a Practice card; extra rows rise above the rim.
    const auto& traits = face.stockTraits;
    constexpr double counterWidth = 60, columns = 3, y = -12;
    const auto rows = std::max(1.0, std::ceil(traits.size() / columns));
    const auto size = std::min((std::min(w, 170.0) - counterWidth - 8) / columns, 180 / rows);
    const auto width = std::min(w, std::min(columns, static_cast<double>(traits.size())) * size + counterWidth + 8);
    const auto height = rows * size + 5;
    const auto x = w - width;
    f.plate({x, y, width, height}, false, pulse, "f-stock");
    for (std::size_t i = 0; i < traits.size(); ++i) {
        const auto tx = x + 4 + static_cast<double>(i % 3) * size, ty = y + 3 + std::floor(i / 3.0) * size;
        f.recess(tx, ty, size - 2, size - 2);
        f.icon("trait:" + traits[i], tx + 1, ty + 1, size - 4);
    }
    const auto cx = w - counterWidth / 2 - 2, cy = y + height / 2;
    const auto crate = std::min(counterWidth, height);
    f.icon("stock", cx - crate / 2, y + (height - crate) / 2, crate, "opacity:.28;");
    // Current over capacity keeps the browser's large/small hierarchy.
    const auto current = js(face.stock), capacity = "/" + js(face.stockCapacity);
    const auto wc = textWidth(current, 36), wcap = textWidth(capacity, 20);
    const auto scale = std::min(1.0, (counterWidth - 3) / (wc + 2 + wcap));
    const auto left = cx - (wc + 2 + wcap) * scale / 2;
    f.numeral(current, left + wc * scale / 2, cy, 36 * scale, 1e9, face.stock >= face.stockCapacity ? " stock-full" : " stock-value");
    f.numeral(capacity, left + (wc + 2 + wcap / 2) * scale, cy + 6 * scale, 20 * scale, 1e9, " stock-limit");
    return Rect{x, y, width, height};
}

std::optional<Rect> workerDock(Face& f, const PieceFace& face, double w, double h, bool left = false)
{
    if (!(face.workerCapacity > 0)) return {};
    const auto label = "×" + js(face.workerMultiplier);
    const auto width = std::max(34.0, static_cast<double>(js(face.workerMultiplier).size()) * 6 + 13);
    const auto x = left ? 0 : w - width;
    constexpr double y0 = 0, pitch = 18, socketWidth = 20;
    const auto y = h - 31 + y0;
    const auto slots = face.workerCapacity;
    const auto height = slots * pitch + 5;
    const auto socketX = left ? 5 : w - socketWidth - 5;
    f.plate({socketX, y - height + 3, socketWidth, height}, true);
    for (int i = 0; i < static_cast<int>(slots); ++i) {
        const auto cy = y - 7 - i * pitch, cx = socketX + socketWidth / 2;
        const bool occupied = i < static_cast<int>(face.workers);
        const std::string kind = occupied ? " on" : "";
        f.raw("<div class=\"fw-head" + kind + "\" style=\"" + box(cx - 3.1, cy - 7.1, 6.2, 6.2) + "\"></div>");
        f.raw("<div class=\"fw-body" + kind + "\" style=\"" + box(cx - 4.5, cy - .5, 9, 8) + "\"></div>");
    }
    f.plate({x, y, width, 31}, true);
    f.numeral(label, x + width / 2, y + 16, 21, width - 5);
    return Rect{x, y - height + 3, width, height + 28};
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

std::optional<Rect> inputTray(Face& f, const std::vector<FaceInput>& inputs, double right, double h)
{
    if (inputs.empty()) return {};
    // Alternative traits share one socket: A / B is not two separate costs.
    struct Group { const FaceInput* input; double width; };
    std::vector<std::vector<Group>> rows(1);
    const auto maxWidth = std::max(28.0, right - 3);
    double used = 0;
    for (const auto& input : inputs) {
        const auto width = std::max(25.0, !input.icon.empty() ?
            std::max(38.0, 18 + js(input.amount).size() * 8.0) : input.traits.size() * 21.0 + 4);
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
    const auto width = std::min(maxWidth, widest) + 2, height = rows.size() * 29.0 + 3;
    const auto x = std::max(0.0, right - width), y = h - height;
    f.plate({x, y, width, height}, false, false, "f-inputs");
    for (std::size_t r = 0; r < rows.size(); ++r) {
        double natural = 0;
        for (const auto& g : rows[r]) natural += g.width;
        const auto s = std::min(1.0, (width - 2) / natural);
        const auto ox = x + 1, oy = y + 2 + r * 29.0;
        double cursor = 0;
        for (const auto& [input, groupWidth] : rows[r]) {
            f.recess(ox + (cursor + 1) * s, oy, (groupWidth - 2) * s, 26 * s);
            if (!input->icon.empty()) eventIcon(f, input->icon, ox + (cursor + 13) * s, oy + 12 * s, 22 * s);
            for (std::size_t i = 0; i < input->traits.size(); ++i) {
                f.icon("trait:" + input->traits[i], ox + (cursor + 3 + i * 21.0) * s, oy + s, 22 * s);
                if (i) f.numeral("/", ox + (cursor + 2 + i * 21.0) * s, oy + 12 * s, 10 * s);
            }
            const auto marker = input->kind == "chaos" || input->kind == "monsterPressure" ? "+" :
                input->kind == "consume" ? "−" : "◇";
            f.numeral(marker + js(input->amount), ox + (cursor + groupWidth - 7) * s, oy + 19 * s, 11 * s,
                (groupWidth - 3) * s);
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
        f.numeral(js(rows[i].value), numberAt, cy, numberSize, width - (showIcons ? 25 : 5));
    }
}

void chargeDock(Face& f, const PieceFace& face, double w, double h, const std::vector<FaceYield>& rows,
    bool yieldPulse, bool chargePulse)
{
    const auto workers = workerDock(f, face, w, h, true);
    const auto start = (workers ? workers->w : 0) + (face.inputs.empty() ? 0 : 44);
    inputTray(f, face.inputs, start, h);
    const bool showIcons = rows.size() > 1 || std::ranges::any_of(rows, [](const auto& row) { return row.icon != "stock"; });
    double yieldWidth = 0;
    for (const auto& row : rows)
        yieldWidth = std::max({yieldWidth, showIcons ? 45.0 : 34.0, js(row.value).size() * 12.0 + (showIcons ? 23 : 10)});
    const auto end = w - yieldWidth, y = h - 31, height = 28.0;
    if (!rows.empty()) yieldsPlate(f, rows, end, h - rows.size() * 27.0 - 4, yieldWidth, showIcons, end + 12,
        end + (showIcons ? yieldWidth * .75 : yieldWidth / 2), 20, 25, yieldPulse, true);
    // One chamber per Charge point; large thresholds group points to stay legible.
    const auto x = start, width = end - start, threshold = std::max(1.0, face.chargeThreshold);
    const auto segments = std::min(12.0, threshold), inset = 6.0, pitch = (width - inset * 2) / segments;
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
    if (threshold > 12) f.numeral(js(face.charge) + "/" + js(threshold), x + width / 2, y + height / 2, 15, width - 12);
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

void scheduleDial(Face& f, const PieceFace& face, double sourceX, double h, double size, bool pulse = false)
{
    const auto cy = h - 19, radius = size / 2;
    const auto fill = std::clamp(face.fill, 0.0, 1.0);
    const auto wheel = face.source == "season" ? "solar-wheel" : "moon-wheel";
    f.image("/images/dark-fantasy/resource-language-v1/" + std::string(wheel) + ".png", "contain",
        {sourceX - radius, cy - radius, size, size}, "f-wheel", "transform:rotate(" + number(360 * fill, 1) + "deg);");
    f.plate({sourceX - radius + 5, cy - radius + 5, size - 10, size - 10}, false, pulse, "f-dial");
    const auto& source = face.source;
    const std::string icon = source == "season" ? "year" : source == "passive" ? "activation" :
        source == "crisis" ? "danger" : source;
    if (!face.nextSeason.empty()) seasonIcon(f, face.nextSeason, sourceX, cy, 23);
    else eventIcon(f, icon, sourceX, cy, 23);
}

void practiceChrome(Face& f, const PieceFace& face, double w, double h, unsigned pulses)
{
    const auto pulse = [&](unsigned kinds) { return (pulses & kinds) != 0; };
    std::optional<Rect> stock;
    if (face.category == "influence") {
        const Rect tray{w - 65, -8, 65, 42};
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
    researchTray(f, research, w, stock ? stock->y + stock->h + 2 : -8, pulse(faceResearch));
    if (face.lane == "charge") {
        chargeDock(f, face, w, h, rows, pulse(faceStock | faceActivation), pulse(faceCharge | faceActivation));
        return;
    }
    const auto workers = workerDock(f, face, w, h);
    const auto end = workers ? workers->x : w;
    const bool showIcons = rows.size() > 1 || (!rows.empty() && !rows[0].season.empty()) || face.lane.empty() ||
        (!rows.empty() && rows[0].icon != "stock");
    double widest = 0;
    for (const auto& row : rows) widest = std::max(widest, static_cast<double>(js(row.value).size()));
    const auto yieldWidth = rows.empty() ? 0 : std::max(showIcons ? 44.0 : 29.0, widest * 12 + (showIcons ? 24 : 8));
    const auto yieldHeight = rows.size() * 27.0 + 4;
    const auto sourceSize = face.lane.empty() ? 0.0 : 36.0;
    const auto sourceX = end - yieldWidth - sourceSize / 2;
    if (!rows.empty()) yieldsPlate(f, rows, end - yieldWidth, h - yieldHeight, yieldWidth, showIcons,
        end - yieldWidth + 13, end - yieldWidth + (showIcons ? yieldWidth * .72 : yieldWidth / 2), 21, 24,
        pulse(faceStock | faceActivation | faceResearch), false);
    inputTray(f, face.inputs, std::max(30.0, sourceX - sourceSize / 2 + 3), h);
    if (!face.lane.empty()) scheduleDial(f, face, sourceX, h, sourceSize, pulse(faceActivation));
}

void constructionChrome(Face& f, const PieceFace& face, double w, double h)
{
    // Timber braces leave the eventual building visible; the recipe is enlarged.
    f.raw("<div class=\"f-scaffold\"><span style=\"left:18%;\"></span><span style=\"left:70%;\"></span>"
        "<span class=\"cross\" style=\"top:35%;\"></span><span class=\"cross\" style=\"top:62%;\"></span></div>");
    constexpr double scale = 1.45;
    double natural = 4;
    for (const auto& input : face.inputs) natural += std::max(25.0, input.traits.size() * 21.0 + 4);
    const auto costWidth = std::min(w - 40, natural * scale);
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
    // Stock, Research and allegiance trays rise above the rim; the fit keeps them in the slot.
    const auto headroom = practice && !face.completedCycles ? 12.0 : 0.0;
    const auto total = headroom + h + (options.fittings ? fittingGap + fittingHeight : 0);
    std::string html = "<div class=\"piece-fit\" data-w=\"" + js(w) + "\" data-h=\"" + js(total) + "\" style=\"width:" +
        em(w) + ";height:" + em(total) + ";\"><div class=\"piece-face " + face.kind + " " + face.tier +
        (face.category == "influence" ? " influence" : "") + (options.state.empty() ? "" : " " + options.state) +
        (face.completedCycles ? " underway" : "") + "\" style=\"top:" + em(headroom) + ";width:" + em(w) + ";height:" + em(h) + ";\">";
    if (const auto art = sprites_.find(face.id); art != sprites_.end())
        html += "<div class=\"piece-art\" style=\"decorator:image(" + art->second + " cover);\"></div>";
    else html += "<div class=\"piece-art blank\"></div>";
    html += "<div class=\"piece-rim\"></div>";
    Face f([this](std::string_view icon, double x, double y, double size, std::string_view extra) {
        return faceIcon(icon, x, y, size, extra);
    }, html, options.pulseSecond ? " data-pulse-second=\"" + std::to_string(*options.pulseSecond) + "\"" : "");
    if (face.completedCycles) constructionChrome(f, face, w, h);
    else if (practice) practiceChrome(f, face, w, h, options.pulses);
    else structureTray(f, face, w, h);
    if (face.allegiance == "crown" || (face.category == "influence" && !face.allegiance.empty()))
        f.numeral(face.allegiance == "crown" ? "CROWN" : "FREE", w / 2, 18, 13, 1e9, " f-allegiance");
    // A small inset jewel names quality without widening the rim.
    html += "<div class=\"f-jewel\" style=\"" + box(7, 9, 8, 8) + "\"></div></div>";
    if (options.fittings) {
        // The carved twin sockets under a board Practice (multiplier-fitting.js).
        constexpr std::string_view base = "/images/dark-fantasy/chronicle-hud-frames-v1/mult-";
        const auto half = w / 2, k = fittingHeight / 50, top = headroom + h + fittingGap;
        const auto iconSize = std::min(50 * .8, half / k * .36) * k;
        for (int i = 0; i < 2; ++i) {
            const bool output = i == 0;
            const auto value = output ? options.fittings->first : options.fittings->second;
            const bool boosted = std::abs(value - 1) > 1e-9;
            const std::string state = boosted ? "active" : "dormant";
            const auto x = i * half, iconCx = x + (14 + iconSize / k * .5) * k;
            f.image(std::string(base) + "twin-" + (output ? "left-" : "right-") + state + ".png", "fill",
                {x, top, half, fittingHeight}, output ? "pf output" : "pf capacity", boosted ? "" : "opacity:.88;");
            f.image(std::string(base) + "seal-" + (output ? "output-" : "capacity-") + state + ".png", "contain",
                {iconCx - iconSize / 2, top + (fittingHeight - iconSize) / 2, iconSize, iconSize}, {},
                boosted ? "" : "opacity:.78;");
            const auto left = iconCx + iconSize * .46, right = x + half - 10 * k;
            f.numeral("×" + js(value), (left + right) / 2, top + fittingHeight / 2, (boosted ? 31 : 26) * k,
                std::max(18 * k, right - left), boosted ? (output ? " pf-output" : " pf-capacity") : " pf-dormant");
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
