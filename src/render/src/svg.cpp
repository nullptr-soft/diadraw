// Port of packages/render/src/index.ts and shapes.ts. Every string is built the way the TypeScript
// template literals build it, and every number goes through `num`, so the output is identical.

#include "diadraw/render/svg.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <numbers>
#include <ranges>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "c4.hpp"
#include "corner_icon.hpp"
#include "diadraw/base/color.hpp"
#include "diadraw/base/json.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/library/builtin.hpp"
#include "kind_label.hpp"
#include "legend.hpp"

namespace dd {

namespace {

    // ── JavaScript semantics
    // ──────────────────────────────────────────────────────────────────────

    /// `String(Math.round(v * 100) / 100)`
    std::string num(double v) { return coordinate_string(v); }

    /// The parts of `s` between the separators, empty ones too.
    std::vector<std::string> split(std::string_view s, char sep)
    {
        std::vector<std::string> out;
        std::size_t start = 0;
        while (true) {
            auto at = s.find(sep, start);
            out.emplace_back(s.substr(
                start, at == std::string_view::npos ? std::string_view::npos : at - start));
            if (at == std::string_view::npos) {
                break;
            }
            start = at + 1;
        }
        return out;
    }

    /// `s.replace(/fill="[^"]*"/, with)`: the first fill attribute only.
    std::string replace_fill(const std::string& s, const std::string& with)
    {
        auto at = s.find("fill=\"");
        if (at == std::string::npos) {
            return s;
        }
        auto close = s.find('"', at + 6);
        if (close == std::string::npos) {
            return s;
        }
        return s.substr(0, at) + with + s.substr(close + 1);
    }

    /// `s` with every `from` in it replaced by `to`.
    std::string replace_all(std::string s, const std::string& from, const std::string& to)
    {
        if (from.empty()) {
            return s;
        }
        std::string out;
        std::size_t start = 0;
        while (true) {
            auto at = s.find(from, start);
            if (at == std::string::npos) {
                break;
            }
            out.append(s, start, at - start);
            out += to;
            start = at + from.size();
        }
        out.append(s, start);
        return out;
    }

    /// What a style says for a key, or nullptr when there is no style or it does not say.
    const std::string* style_value(const std::optional<Style>& style, std::string_view key)
    {
        return style ? style->find(key) : nullptr;
    }

    /// Whether an element writes its kind's text beside its name: a kind's label (`kindLabel` in a
    /// manifest), C4's type (`Container`) and a kind's stereotype («dataType»). Its own style, else
    /// `rules` (its style blocks, when known), turns it off with `kindText false`.
    bool draws_kind_text(const std::optional<Style>& own, const Style* rules)
    {
        const std::string* v = style_value(own, "kindText");
        if (!v && rules) {
            v = rules->find("kindText");
        }
        return !v || *v != "0";
    }

    /// `color(v, fallback)`: a colour from a style, escaped for an attribute value (a document can
    /// put anything in one), or, without one or for a value that is no plain paint, `fallback`,
    /// which must be safe there already: a literal or a colour of the theme render_scene draws with
    /// (see attribute_safe).
    std::string color(const std::string* v, const std::string& fallback)
    {
        if (!v || v->empty() || *v == "default" || !is_plain_paint(*v)) {
            return fallback;
        }
        return escape_xml(*v);
    }

} // namespace

// ── shapes.ts ──────────────────────────────────────────────────────────────────────────────────

namespace {

    /// Functions, so other translation units' static initialisers can use them.
    const std::vector<std::string>& base_shape_list()
    {
        // One shape per line, so that pull requests adding shapes to different groups do not
        // conflict. The order is the order users see them in (the inspector, completions, the MCP
        // reference).
        static const std::vector<std::string> list {
            "rect",
            "rounded",
            "ellipse",
            "circle",
            "rhombus",
            "triangle",
            "hexagon",
            "octagon",
            "cylinder",
            "parallelogram",
            "trapezoid",
            "document",
            "cloud",
            "actor",
            "person",
            "note",
            "card",
            "step",
            "arrow",
            "process",
            "stadium",
            "cube",
            "swimlane",
            "folder",
            "queue",
            "interface",
            "text",
            "image",
            "invisible",
            "bar",
            "frame",
            "module",
            "lifeline",
            "port",
            // Flowchart outlines, named as the flowchart library's kinds that draw them.
            "delay",
            "display",
            "stored",
            "internal",
            "tape",
            "drum",
            "documents",
            "papertape",
            "manualinput",
            "manual",
            "merge",
            "extract",
            "collate",
            "sort",
            "offline",
            "parallel",
            "bracket",
            "cardfile",
            "looplimit",
            // A table of rows (an ER entity and its attributes).
            "table",
            "row",
            // Drawn from the lines `in` them: a category set's circle and an exclusive arc.
            "category",
            "arc",
            // A push pin: a round head on a needle.
            "pushpin",
        };
        return list;
    }
    /// The base shapes as a set, to look a name up in.
    const std::set<std::string, std::less<>>& base_shape_set()
    {
        static const std::set<std::string, std::less<>> set(
            base_shape_list().begin(), base_shape_list().end());
        return set;
    }

    /// Shape names that are kind names too: `shape database` draws the database's cylinder.
    const std::map<std::string, std::string, std::less<>>& aliases()
    {
        static const std::map<std::string, std::string, std::less<>> table {
            { "decision", "rhombus" }, { "start", "stadium" }, { "end", "stadium" },
            { "database", "cylinder" }, { "container", "rounded" }, { "component", "rounded" },
            { "system", "rounded" }, { "process", "rounded" }
        };
        return table;
    }

    /// Every built-in kind with the base shape it draws (docs/dsl/semantics.md has the same table),
    /// and `note`, which no element is but a kind can be built on (uml:comment). A function, so
    /// other translation units' static initialisers can use it.
    const std::vector<std::pair<std::string, std::string>>& kind_shapes()
    {
        static const std::vector<std::pair<std::string, std::string>> table {
            { "person", "person" }, { "system", "rounded" }, { "container", "rounded" },
            { "component", "rounded" }, { "database", "cylinder" }, { "queue", "queue" },
            { "process", "rounded" }, { "decision", "rhombus" }, { "start", "stadium" },
            { "end", "stadium" }, { "note", "note" }, { "group", "rect" }, { "port", "port" }
        };
        return table;
    }

} // namespace

const std::vector<std::string>& builtin_kinds()
{
    static const std::vector<std::string> kinds = [] {
        std::vector<std::string> out;
        for (const auto& [kind, shape] : kind_shapes()) {
            if (kind != kNoteBase) {
                out.push_back(kind);
            }
        }
        return out;
    }();
    return kinds;
}

std::optional<std::string> kind_shape(std::string_view kind)
{
    for (const auto& [k, shape] : kind_shapes()) {
        if (k == kind) {
            return shape;
        }
    }
    return std::nullopt;
}

bool is_base_shape(std::string_view name) { return base_shape_set().count(name) > 0; }

KindBaseResolver kind_bases(const KindResolver& library)
{
    if (!library) {
        return { };
    }
    return { [library](const std::string& kind) -> std::optional<std::string> {
                auto art = library(kind);
                return art ? art->base : std::nullopt;
            },
        [library](const std::string& kind) {
            auto art = library(kind);
            return art && art->closed;
        },
        [library](const std::string& kind) {
            auto art = library(kind);
            return art ? art->can_contain : std::nullopt;
        } };
}

std::string marks_text(const Facts& facts, std::span<const KindArt::Mark> marks)
{
    std::string out;
    std::vector<std::string_view> shown;
    for (const auto& mark : marks) {
        if (!fact_holds(facts, mark.fact)) {
            continue;
        }
        const std::string& value = find_fact(facts, mark.fact)->values.back();
        const std::string_view text
            = value == "true" && !mark.text.empty() ? std::string_view(mark.text) : value;
        if (std::find(shown.begin(), shown.end(), text) != shown.end()) {
            continue;
        }
        shown.push_back(text);
        if (!out.empty()) {
            out += ',';
        }
        out += text;
    }
    return out;
}

namespace {

    /// drawn_compartments of the declared ones `each` passes on, in their order.
    std::vector<DrawnCompartment> lay_over(
        std::span<const KindCompartment> library, std::size_t count, const auto& each)
    {
        std::vector<DrawnCompartment> out;
        out.reserve(library.size() + count);
        bool taken = false; // the corner holds one: lowering reports another, drawn with the rest
        auto corner = [&](bool wanted) { return wanted && !std::exchange(taken, true); };
        for (const auto& c : library) {
            out.push_back({ c.name, c.title ? std::string_view(*c.title) : std::string_view { },
                c.keep_empty, corner(c.corner) });
        }
        each([&](const CompartmentDef& c) {
            // Each name comes once, so only the library's can be there already.
            const auto end = out.begin() + static_cast<std::ptrdiff_t>(library.size());
            const auto had = std::find_if(
                out.begin(), end, [&](const DrawnCompartment& d) { return d.name == c.name; });
            DrawnCompartment& d = had != end
                ? *had
                : out.emplace_back(DrawnCompartment { c.name, { }, false, false });
            if (c.title) {
                d.title = *c.title;
            }
            d.keep_empty = c.keep_empty.value_or(d.keep_empty);
            d.corner = d.corner || corner(c.corner);
        });
        return out;
    }

} // namespace

std::vector<DrawnCompartment> drawn_compartments(
    std::span<const KindCompartment> library, std::span<const CompartmentDef> declared)
{
    return lay_over(library, declared.size(), [&](const auto& take) {
        for (const auto& c : declared) {
            take(c);
        }
    });
}

std::vector<DrawnCompartment> drawn_compartments(
    std::span<const KindCompartment> library, const Element& element)
{
    const CompartmentSet* set = element.kind_compartments.set.get();
    if (!set) {
        return lay_over(library, 0, [](const auto&) { });
    }
    std::vector<std::size_t> places = set->always;
    auto add = [&](std::string_view name) {
        if (const auto place = set->find(name)) {
            places.push_back(*place);
        }
    };
    for (const auto& c : library) {
        add(c.name);
    }
    for (const auto& c : element.compartments) {
        add(c.name);
    }
    std::ranges::sort(places);
    places.erase(std::ranges::unique(places).begin(), places.end());
    return lay_over(library, places.size(), [&](const auto& take) {
        for (const std::size_t place : places) {
            take(set->list[place]);
        }
    });
}

std::optional<KindArt> library_kind(const Element& element, const KindResolver& library)
{
    if (!library || element.kind.find(':') == std::string::npos) {
        return std::nullopt;
    }
    return library(element.kind);
}

bool shows_name(const Element& element, const KindArt* kind)
{
    return !kind || !kind->hide_name || element.name != last_name(element.id);
}

ShapeArt draw_kind(const KindDrawing& drawing, const FactLookup& fact, const Style& style)
{
    auto value_of = [&](std::string_view name) -> std::optional<std::string> {
        if (fact) {
            if (auto v = fact(name)) {
                return v;
            }
        }
        for (const auto& [n, v] : drawing.defaults) {
            if (n == name) {
                return v;
            }
        }
        return std::nullopt;
    };
    std::string body;
    std::vector<const std::string*> row;
    for (const auto& layer : drawing.layers) {
        const bool drawn = std::ranges::all_of(layer.when, [&](const auto& w) {
            auto v = value_of(w.first);
            return v && std::ranges::find(w.second, *v) != w.second.end();
        });
        if (!drawn) {
            continue;
        }
        if (std::ranges::any_of(layer.unless_style, [&](const auto& u) {
                const std::string* v = style.find(u.first);
                return v && *v == u.second;
            })) {
            continue;
        }
        const std::string* part = nullptr;
        if (layer.fact.empty()) {
            if (!layer.bodies.empty()) {
                part = &layer.bodies.front().second;
            }
        } else if (auto v = value_of(layer.fact)) {
            auto found = std::ranges::find(
                layer.bodies, *v, [](const auto& vb) -> const std::string& { return vb.first; });
            if (found != layer.bodies.end()) {
                part = &found->second;
            }
        }
        if (!part) {
            continue; // a value with no part of its own draws nothing (`trigger none`)
        }
        if (layer.row) {
            row.push_back(part);
        } else {
            body += *part;
        }
    }
    // The row's markers side by side, centred under the label.
    double x = drawing.row_x
        - static_cast<double>(row.empty() ? 0 : row.size() - 1) * drawing.row_step / 2;
    for (const std::string* part : row) {
        body += "<g transform=\"translate(";
        body += num(x);
        body += ' ';
        body += num(drawing.row_y);
        body += ")\">";
        body += *part;
        body += "</g>";
        x += drawing.row_step;
    }
    ShapeArt out = drawing_frame(drawing);
    out.body = std::move(body);
    return out;
}

ShapeArt drawing_frame(const KindDrawing& drawing)
{
    ShapeArt out;
    // Not its parts: what is sized and laid out is the drawing's box.
    out.body = "<g/>";
    out.view_box = "0 0 " + num(drawing.width) + " " + num(drawing.height);
    out.width = drawing.width;
    out.height = drawing.height;
    out.label_inside = drawing.label_inside;
    return out;
}

namespace {

    /// The value of each fact in `facts` (the last one written, as for any clause written twice),
    /// for draw_kind; empty when none is stated, so the kind's defaults draw it. `facts` outlives
    /// the lookup.
    FactLookup lookup_in(const Facts& facts)
    {
        if (facts.empty()) {
            return { };
        }
        return [&facts](std::string_view name) -> std::optional<std::string> {
            if (const Fact* f = find_fact(facts, name); f && !f->values.empty()) {
                return f->values.back();
            }
            return std::nullopt;
        };
    }

    /// The facts an element states, for draw_kind.
    FactLookup facts_of(const Element& element) { return lookup_in(element.facts); }

    bool draws_compartments(const Element& element, const KindArt* kind); // under Classes

    /// Names the element as its kind's notation does: a BPMN data object's, input's or output's
    /// state under its name, and a kind's label (add_kind_label) or else a C4 kind's type
    /// (add_c4_type) before its classifiers, unless it is drawn as a box with compartments, which
    /// says its classifiers as a class does. Without `kind_text` (draws_kind_text) neither type is
    /// written; a name that is not written is still the kind's label.
    void name_as_notation(Element& element, const KindArt* kind, bool kind_text)
    {
        if (!draws_compartments(element, kind) && !add_kind_label(element, kind, kind_text)
            && kind_text) {
            add_c4_type(element, kind);
        }
        if (!kind
            || (kind->notation != "bpmn:dataobject" && kind->notation != "bpmn:datainput"
                && kind->notation != "bpmn:dataoutput")) {
            return;
        }
        if (auto lookup = facts_of(element)) {
            if (auto state = lookup("state"); state && !state->empty()) {
                element.name += "\n[" + *state + "]";
            }
        }
    }

} // namespace

const std::string& notation_of(const Element& element, const KindArt* kind)
{
    return kind && !kind->notation.empty() ? kind->notation : element.kind;
}

const std::string& notation_of(const Element& element, const std::optional<KindArt>& kind)
{
    return notation_of(element, kind ? &*kind : nullptr);
}

std::string notation_of(const Element& element, const KindResolver& library)
{
    const std::optional<KindArt> kind = library_kind(element, library);
    return notation_of(element, kind);
}

std::string outline_of(
    const Element& element, const std::optional<KindArt>& kind, const KindResolver& library)
{
    const std::optional<std::string>& shape = element.shape || !kind ? element.shape : kind->shape;
    if (!shape || is_base_shape(*shape)) {
        return base_shape(shape, element.kind);
    }
    // The kind's library shape: the kind's outline (a shape kind's is that of the kind it draws).
    if (!element.shape) {
        return kind->outline ? *kind->outline : base_shape(shape, element.kind);
    }
    // The element's own library shape: the outline of the kind it names (`team.store` is a
    // database), else the element's kind's.
    if (library) {
        if (auto art = library(*shape); art && art->outline) {
            return *art->outline;
        }
    }
    if (kind) {
        return kind->outline ? *kind->outline : base_shape(shape, element.kind);
    }
    const std::optional<KindArt> own = library_kind(element, library);
    return own && own->outline ? *own->outline : base_shape(shape, element.kind);
}

Style kind_style(
    const std::vector<KindDef>& kinds, const Element& element, const KindResolver& library)
{
    return kind_style(kinds, element, library_kind(element, library));
}

Style kind_style(const std::vector<KindDef>& kinds, const Element& element,
    const std::optional<KindArt>& library)
{
    // A library kind's notation (a UML interface's plain name, a final node's ring) goes first.
    Style out = library ? library->style : Style { };
    // The base's look first, so a kind's own keys win over its base's.
    for (const auto& [k, v] : declared_kind_style(kinds, element.declared_kinds)) {
        out.set(k, v);
    }
    return out;
}

const std::vector<std::string>& base_shapes() { return base_shape_list(); }

const std::vector<std::string>& decoration_style_keys()
{
    static const std::vector<std::string> keys { "fill", "stroke", "strokeWidth", "dashed",
        "dashPattern", "rounded", "opacity", "fontColor", "fontSize", "fontStyle", "bold", "italic",
        "align", "verticalAlign" };
    return keys;
}

const std::vector<std::string>& arrow_style_keys()
{
    static const std::vector<std::string> keys { "stroke", "strokeWidth", "dashed", "dashPattern",
        "opacity", "startArrow", "endArrow" };
    return keys;
}

const std::vector<std::string>& legend_style_keys()
{
    static const std::vector<std::string> keys { "fill", "stroke", "strokeWidth", "dashed",
        "dashPattern", "rounded", "opacity", "fontColor", "fontSize", "fontStyle", "italic" };
    return keys;
}

const std::vector<std::string>& relationship_style_keys()
{
    static const std::vector<std::string> keys { "stroke", "strokeWidth", "dashed", "dashPattern",
        "double", "curved", "rounded", "edgeStyle", "startArrow", "endArrow", "startFill",
        "endFill", "fontColor", "fontSize", "fontStyle", "labelAt", "labelOffset", "align",
        "verticalAlign", "opacity", "fontFamily" };
    return keys;
}

bool boolean_style_key(std::string_view key)
{
    return key == "dashed" || key == "rounded" || key == "bold" || key == "italic"
        || key == "startFill" || key == "endFill" || key == "double" || key == "curved"
        || key == "boundedLbl" || key == "lifelineDashed" || key == "horizontal"
        || key == "abstract" || key == "gatewayMarker" || key == "kindText";
}

bool color_style_key(std::string_view key)
{
    static constexpr auto kKeys = std::to_array<std::string_view>(
        { "fill", "stroke", "fontColor", "bodyFill", "iconBackground", "background", "boundary",
            "boundaryText", "surface", "dividerFill", "labelText" });
    return std::ranges::find(kKeys, key) != kKeys.end();
}

namespace {
    constexpr auto kEdgeStyles
        = std::to_array<std::string_view>({ "none", "perpendicular", "orthogonalEdgeStyle" });
    constexpr auto kRightAngledEdgeStyles = std::to_array<std::string_view>({ "orthogonalEdgeStyle",
        "elbowEdgeStyle", "isometricEdgeStyle", "entityRelationEdgeStyle", "segmentEdgeStyle",
        "sideToSideEdgeStyle", "topToBottomEdgeStyle", "manhattanEdgeStyle" });
} // namespace

std::span<const std::string_view> edge_styles() { return kEdgeStyles; }

bool right_angled_edge_style(std::string_view value)
{
    return std::ranges::find(kRightAngledEdgeStyles, value) != kRightAngledEdgeStyles.end();
}

bool known_edge_style(std::string_view value)
{
    return std::ranges::find(kEdgeStyles, value) != kEdgeStyles.end()
        || right_angled_edge_style(value) || value == "sequenceEdgeStyle"
        || value == "loopEdgeStyle";
}

bool numeric_style_key(std::string_view key)
{
    return boolean_style_key(key) || key == "strokeWidth" || key == "opacity" || key == "fontSize"
        || key == "fontStyle" || key == "spacingTop" || key == "spacingLeft"
        || key == "spacingRight" || key == "spacingBottom" || key == "size" || key == "tabWidth"
        || key == "tabHeight" || key == "jettyWidth" || key == "jettyHeight";
}

std::string base_shape(const std::optional<std::string>& shape, const std::string& kind)
{
    if (shape) {
        if (base_shape_set().count(*shape)) {
            return *shape;
        }
        if (auto it = aliases().find(*shape); it != aliases().end()) {
            return it->second;
        }
    }
    return kind_shape(kind).value_or("rect");
}

namespace {

    // A UML frame (draw.io's umlFrame): an outline with the name in a filled tab at its top left,
    // whose bottom right corner is cut off. Its body is unfilled unless it has a `bodyFill`.
    // Without `tabWidth` and `tabHeight` the tab fits the name and is at least draw.io's 60 × 30;
    // with them it has that size, at least draw.io's 10 × 15.
    constexpr double kFrameTabWidth = 60;
    constexpr double kFrameTabHeight = 30;
    constexpr double kFrameTabCut = 10;
    constexpr double kFrameTabMinHeight = 1.5 * kFrameTabCut;
    /// The width of a swimlane's header down its left side (draw.io's horizontal=0) without a
    /// `size`.
    constexpr double kSwimlaneSideHead = 30;

    /// The tab of a frame on `b`: `tabWidth` × `tabHeight` where `params` sets them, else `width` ×
    /// `height` at the least; never larger than the frame.
    Box frame_tab(const Box& b, double width, double height, const ShapeParams& params)
    {
        const double w = params.tab_width ? std::max(kFrameTabCut, *params.tab_width)
                                          : std::max(kFrameTabWidth, width);
        const double h = params.tab_height ? std::max(kFrameTabMinHeight, *params.tab_height)
                                           : std::max(kFrameTabHeight, height);
        return { b.x, b.y, std::min(b.width, w), std::min(b.height, h) };
    }

    /// The outline and tab of a frame, its body filled with `body_fill` (none when empty). An
    /// unfilled outline still takes pointer events, so the web canvas, which hit-tests the DOM,
    /// picks the frame in the empty parts of its box as the native canvases do; frames are drawn
    /// behind the other nodes and the edges, so what is inside wins.
    std::string frame_svg(const Box& b, const Box& tab, const std::string& paint,
        bool tab_takes_clicks = true, const std::string& body_fill = { })
    {
        const double x = tab.x, y = tab.y, w = tab.width, h = tab.height;
        const std::string_view body
            = body_fill.empty() ? std::string_view("none") : std::string_view(body_fill);
        std::string fill = "fill=\"";
        fill.append(body).push_back('"');
        return "<rect x=\"" + num(b.x) + "\" y=\"" + num(b.y) + "\" width=\"" + num(b.width)
            + "\" height=\"" + num(b.height) + "\" " + replace_fill(paint, fill)
            + " pointer-events=\"all\"/>" + "<path d=\"M" + num(x) + "," + num(y) + " H"
            + num(x + w) + " V" + num(y + std::max(0.0, h - kFrameTabMinHeight)) + " L"
            + num(x + std::max(0.0, w - kFrameTabCut)) + "," + num(y + h) + " H" + num(x) + " Z\" "
            + paint + (tab_takes_clicks ? "" : " pointer-events=\"none\"") + "/>";
    }

    /// A finite number for a style value, or nothing; `get` looks a key up.
    template <class Get> std::optional<double> style_number_of(const Get& get, std::string_view key)
    {
        const std::string* v = get(key);
        if (!v || v->empty()) {
            return std::nullopt;
        }
        double d = js_to_number(*v);
        return std::isfinite(d) ? std::optional<double>(d) : std::nullopt;
    }

    /// A cube's corners flipped for its direction: draw.io's default (east) has its depth at the
    /// top left; the other directions turn it a quarter at a time, which for a cube is a mirror
    /// image.
    struct CubeFlip {
        bool x = false, y = false;
    };
    /// The flip of a cube drawn draw.io's way: a size without a direction keeps DiaDraw's own
    /// corner, the top right (draw.io's south).
    CubeFlip cube_flip(const ShapeParams& params)
    {
        std::string_view direction
            = params.direction.empty() ? "south" : std::string_view(params.direction);
        return { direction == "south" || direction == "west",
            direction == "west" || direction == "north" };
    }

    /// A flowchart loop limit (draw.io's loopLimit): a box with its top corners cut off, or for the
    /// limit that ends a loop its bottom corners (draw.io's flipV).
    std::string loop_limit_svg(const Box& b, const std::string& paint, bool end)
    {
        const double x = b.x, y = b.y, w = b.width, h = b.height;
        const double d = std::min({ 12.0, w / 4, h / 2 });
        const double top = end ? y + h : y, step = end ? -d : d, base = end ? y : y + h;
        return "<polygon points=\"" + num(x + d) + "," + num(top) + " " + num(x + w - d) + ","
            + num(top) + " " + num(x + w) + "," + num(top + step) + " " + num(x + w) + ","
            + num(base) + " " + num(x) + "," + num(base) + " " + num(x) + "," + num(top + step)
            + "\" " + paint + "/>";
    }

    /// Whether a cube is drawn draw.io's way, with its size and direction.
    bool drawio_cube(const ShapeParams& params) { return params.size || !params.direction.empty(); }

    // A UML lifeline (draw.io's umlLifeline): a head `size` deep (40 by default) at the top of its
    // box and a dashed line down the middle from there to the bottom.
    constexpr double kLifelineHead = 40;

    /// The head of a lifeline on `b`: the top `size` of it, never deeper than the box.
    Box lifeline_head(const Box& b, const ShapeParams& params)
    {
        return { b.x, b.y, b.width,
            std::clamp(params.size.value_or(kLifelineHead), 0.0, b.height) };
    }

    /// draw.io's UML stick figure; its `actor` is another shape (mxActor), drawn as a box here.
    bool actor_participant(const ShapeParams& params) { return params.participant == "umlActor"; }

    /// The head (a box, or a stick figure for an actor) and the line. The rest of the box is
    /// unpainted but takes pointer events, so the web canvas picks the lifeline anywhere in its box
    /// as the native canvases do; the activation bars and messages on it are drawn in front and
    /// win.
    std::string lifeline_svg(const Box& b, const std::string& paint, const ShapeParams& params)
    {
        const Box head = lifeline_head(b, params);
        std::string out = "<rect x=\"" + num(b.x) + "\" y=\"" + num(b.y) + "\" width=\""
            + num(b.width) + "\" height=\"" + num(b.height)
            + "\" fill=\"none\" stroke=\"none\" pointer-events=\"all\"/>";
        if (head.height < b.height) {
            // A dashed style (dashed=1) already gives the paint its dashes.
            const bool dashed_paint = paint.find("stroke-dasharray=") != std::string::npos;
            out += "<path d=\"M" + num(b.x + b.width / 2) + "," + num(head.y + head.height) + " V"
                + num(b.y + b.height) + "\" " + replace_fill(paint, "fill=\"none\"")
                + (params.lifeline_dashed && !dashed_paint ? " stroke-dasharray=\"3 3\"" : "")
                + "/>";
        }
        if (actor_participant(params)) {
            out += shape_svg("actor", head, paint);
            return out;
        }
        out += "<rect x=\"" + num(head.x) + "\" y=\"" + num(head.y) + "\" width=\""
            + num(head.width) + "\" height=\"" + num(head.height) + "\" " + paint + "/>";
        return out;
    }

    /// The shape keys of a style (`size`, `direction`, the tab of a frame and so on), as `get`
    /// finds them. A value that makes no sense, such as a negative size, is as if it were not
    /// written.
    template <class Get> ShapeParams shape_params_from(const Get& get)
    {
        ShapeParams p;
        auto non_negative = [&](std::string_view key) {
            auto v = style_number_of(get, key);
            return v && *v >= 0 ? v : std::nullopt;
        };
        p.size = non_negative("size");
        if (const std::string* d = get("direction");
            d && (*d == "east" || *d == "south" || *d == "west" || *d == "north")) {
            p.direction = *d;
        }
        p.tab_width = non_negative("tabWidth");
        p.tab_height = non_negative("tabHeight");
        if (const std::string* tp = get("tabPosition")) {
            p.tab_position = *tp;
        }
        if (auto v = non_negative("jettyWidth")) {
            p.jetty_width = *v;
        }
        if (auto v = non_negative("jettyHeight")) {
            p.jetty_height = *v;
        }
        if (const std::string* v = get("participant")) {
            p.participant = *v;
        }
        if (const std::string* v = get("lifelineDashed")) {
            p.lifeline_dashed = *v != "0";
        }
        if (const std::string* v = get("horizontal")) {
            p.sideways = *v == "0";
        }
        // A colour; `default`, as for every colour key, is the same as leaving it out (a frame's
        // body then is unfilled, a swimlane's takes the fill); `none` is unfilled.
        if (const std::string* v = get("bodyFill");
            v && !v->empty() && *v != "default" && is_plain_paint(*v)) {
            p.body_fill_set = true;
            if (*v != "none") {
                p.body_fill = escape_xml(*v);
            }
        }
        return p;
    }

} // namespace

ContainerPadding cube_face_inset(const Style& style)
{
    const ShapeParams params = shape_params(style);
    if (!drawio_cube(params)) {
        return { };
    }
    const double depth = params.size.value_or(20.0);
    const CubeFlip flip = cube_flip(params);
    ContainerPadding inset;
    (flip.x ? inset.right : inset.left) = depth;
    (flip.y ? inset.bottom : inset.top) = depth;
    return inset;
}

ShapeParams shape_params(const Style& style)
{
    return shape_params_from([&](std::string_view key) { return style.find(key); });
}

namespace {

    /// Path data of a sheet with a wavy bottom edge (`document`, and each of `documents`' sheets).
    std::string sheet_d(double x, double y, double w, double h)
    {
        const double wave = h * 0.12;
        return "M" + num(x) + "," + num(y) + " h" + num(w) + " v" + num(h - wave) + " q"
            + num(-w / 4) + "," + num(-wave * 1.6) + " " + num(-w / 2) + ",0 t" + num(-w / 2)
            + ",0 z";
    }

    /// Path data of a card, its top left corner cut by `f` (`card`, and `cardfile`'s card).
    std::string card_d(double x, double y, double w, double h, double f)
    {
        return "M" + num(x + f) + "," + num(y) + " h" + num(w - f) + " v" + num(h) + " h" + num(-w)
            + " v" + num(-(h - f)) + " z";
    }

    /// A cylinder on its side, its ends `rx` deep, with the right end's rim (a wide `queue`, a
    /// `drum`).
    std::string sideways_cylinder(
        double x, double y, double w, double h, double rx, const std::string& paint)
    {
        return "<path d=\"M" + num(x + rx) + "," + num(y) + " h" + num(w - 2 * rx) + " a" + num(rx)
            + "," + num(h / 2) + " 0 0 1 0," + num(h) + " h" + num(-(w - 2 * rx)) + " a" + num(rx)
            + "," + num(h / 2) + " 0 0 1 0," + num(-h) + " z\" " + paint + "/>" + "<path d=\"M"
            + num(x + w - rx) + "," + num(y) + " a" + num(rx) + "," + num(h / 2) + " 0 0 0 0,"
            + num(h) + "\" fill=\"none\" " + replace_fill(paint, "") + "/>";
    }

    /// The flowchart outlines (Ecma-4 and ISO 5807, in draw.io's proportions), or "" for any other
    /// shape. Open outlines (the parallel bars, the comment's bracket) put an unpainted box under
    /// their lines, so the whole box takes the pointer on the web canvas.
    std::string flowchart_svg(std::string_view shape, const Box& b, const std::string& paint)
    {
        const double x = b.x, y = b.y, w = b.width, h = b.height;
        auto at = [](double px, double py) { return num(px) + "," + num(py); };
        auto path = [&](const std::string& d) { return "<path d=\"" + d + "\" " + paint + "/>"; };
        auto lines = [&](const std::string& d) {
            return "<path d=\"" + d + "\" " + replace_fill(paint, "fill=\"none\"") + "/>";
        };
        auto hit_box = [&] {
            return "<rect x=\"" + num(x) + "\" y=\"" + num(y) + "\" width=\"" + num(w)
                + "\" height=\"" + num(h)
                + "\" fill=\"none\" stroke=\"none\" pointer-events=\"all\"/>";
        };
        auto sheet = [&](double sx, double sy, double sw, double sh) {
            return path(sheet_d(sx, sy, sw, sh));
        };
        if (shape == "delay") {
            // A box whose right side is a half ellipse.
            const double r = std::min(w / 2, h / 2);
            return path("M" + at(x, y) + " H" + num(x + w - r) + " A" + num(r) + "," + num(h / 2)
                + " 0 0 1 " + at(x + w - r, y + h) + " H" + num(x) + " Z");
        }
        if (shape == "display") {
            // A point on the left, an arc on the right.
            const double d = std::min(w * 0.2, h / 2), r = std::min(w * 0.15, h / 2);
            return path("M" + at(x, y + h / 2) + " L" + at(x + d, y) + " H" + num(x + w - r) + " A"
                + num(r) + "," + num(h / 2) + " 0 0 1 " + at(x + w - r, y + h) + " H" + num(x + d)
                + " Z");
        }
        if (shape == "stored") {
            // Rounded on the left, hollowed on the right.
            const double r = std::min(w * 0.2, h / 2);
            return path("M" + at(x + r, y) + " H" + num(x + w) + " A" + num(r) + "," + num(h / 2)
                + " 0 0 0 " + at(x + w, y + h) + " H" + num(x + r) + " A" + num(r) + ","
                + num(h / 2) + " 0 0 1 " + at(x + r, y) + " Z");
        }
        if (shape == "internal") {
            const double d = std::min({ 10.0, w / 5, h / 5 });
            return path("M" + at(x, y) + " H" + num(x + w) + " V" + num(y + h) + " H" + num(x)
                       + " Z")
                + lines("M" + at(x + d, y) + " V" + num(y + h) + " M" + at(x, y + d) + " H"
                    + num(x + w));
        }
        if (shape == "tape") {
            // A circle with its tail along the bottom to the right.
            const double r = std::min(w, h) / 2, cx = x + w / 2, cy = y + h / 2;
            return "<circle cx=\"" + num(cx) + "\" cy=\"" + num(cy) + "\" r=\"" + num(r) + "\" "
                + paint + "/>" + lines("M" + at(cx, cy + r) + " H" + num(std::min(x + w, cx + r)));
        }
        if (shape == "drum") {
            return sideways_cylinder(x, y, w, h, std::min({ w / 6, h / 4, 14.0 }), paint);
        }
        if (shape == "documents") {
            // Three sheets, each a step down and to the left of the one behind it.
            const double o = std::min({ 6.0, w / 10, h / 10 });
            return sheet(x + 2 * o, y, w - 2 * o, h - 2 * o)
                + sheet(x + o, y + o, w - 2 * o, h - 2 * o)
                + sheet(x, y + 2 * o, w - 2 * o, h - 2 * o);
        }
        if (shape == "papertape") {
            // Punched paper tape: a strip with wavy top and bottom edges.
            const double a = h * 0.1;
            return path("M" + at(x, y + a) + " q" + num(w / 4) + "," + num(-2 * a) + " "
                + num(w / 2) + ",0 t" + num(w / 2) + ",0 V" + num(y + h - a) + " q" + num(-w / 4)
                + "," + num(2 * a) + " " + num(-w / 2) + ",0 t" + num(-w / 2) + ",0 Z");
        }
        if (shape == "manualinput") {
            return path("M" + at(x, y + std::min(h * 0.3, w)) + " L" + at(x + w, y) + " V"
                + num(y + h) + " H" + num(x) + " Z");
        }
        if (shape == "manual") {
            const double d = std::min(w * 0.2, h);
            return path("M" + at(x, y) + " H" + num(x + w) + " L" + at(x + w - d, y + h) + " H"
                + num(x + d) + " Z");
        }
        if (shape == "merge" || shape == "offline") {
            std::string out
                = path("M" + at(x, y) + " H" + num(x + w) + " L" + at(x + w / 2, y + h) + " Z");
            // Offline storage: a bar across the point.
            if (shape == "offline") {
                out += lines("M" + at(x + w * 3 / 8, y + h * 0.75) + " H" + num(x + w * 5 / 8));
            }
            return out;
        }
        if (shape == "extract") {
            return path("M" + at(x + w / 2, y) + " L" + at(x + w, y + h) + " H" + num(x) + " Z");
        }
        if (shape == "collate") {
            return path("M" + at(x, y) + " H" + num(x + w) + " L" + at(x + w / 2, y + h / 2)
                + " Z M" + at(x + w / 2, y + h / 2) + " L" + at(x + w, y + h) + " H" + num(x)
                + " Z");
        }
        if (shape == "sort") {
            return path("M" + at(x + w / 2, y) + " L" + at(x + w, y + h / 2) + " L"
                       + at(x + w / 2, y + h) + " L" + at(x, y + h / 2) + " Z")
                + lines("M" + at(x, y + h / 2) + " H" + num(x + w));
        }
        if (shape == "parallel") {
            return hit_box()
                + lines(
                    "M" + at(x, y) + " H" + num(x + w) + " M" + at(x, y + h) + " H" + num(x + w));
        }
        if (shape == "bracket") {
            // A comment's open bracket down its left side.
            const double d = std::min(12.0, w / 4);
            return hit_box()
                + lines("M" + at(x + d, y) + " H" + num(x) + " V" + num(y + h) + " H" + num(x + d));
        }
        if (shape == "cardfile") {
            // A card, and a corner of the file behind it at the top right.
            const double o = std::min({ 6.0, w / 8, h / 8 });
            const double cw = w - o, ch = h - o, cy = y + o;
            const double f = std::min({ 12.0, cw / 4, ch / 4 });
            return path(card_d(x, cy, cw, ch, f))
                + lines("M" + at(x + w - 3 * o, y) + " H" + num(x + w) + " V" + num(y + 3 * o));
        }
        return "";
    }

} // namespace

/// A polygon through `pts`, painted with `paint` (its fill and stroke attributes).
std::string polygon_svg(
    std::initializer_list<std::pair<double, double>> pts, const std::string& paint)
{
    std::string s = "<polygon points=\"";
    bool first = true;
    for (const auto& [px, py] : pts) {
        if (!first) {
            s += " ";
        }
        first = false;
        s += num(px) + "," + num(py);
    }
    return s + "\" " + paint + "/>";
}

/// Whether the element's shape is the one its kind gives it, by value: the first of its document
/// kinds that names one, else its library kind's (`library`, whose shape draw_scene copies onto
/// an element that has none). A shape a style block restates is the kind's all the same.
bool kind_gives_shape(
    std::span<const KindDef> kinds, const Element& declared, const KindArt* library)
{
    if (!declared.shape) {
        return library != nullptr;
    }
    for (const std::string& name : declared.declared_kinds) {
        for (const KindDef& kind : kinds) {
            if (kind.name == name && kind.shape) {
                return *kind.shape == *declared.shape;
            }
        }
    }
    return library && library->shape == declared.shape;
}

/// How far down a folder's body starts under its tab when no `tabWidth` or `tabHeight` sets it.
constexpr double kFolderOutlineTab = 8;

/// A folder's tab (draw.io's, a CMMN case plan model's): `tabWidth` by `tabHeight` on the top
/// edge, left or right, kept in the box.
Box folder_tab(const Box& b, const ShapeParams& sp)
{
    const double tw = std::min(b.width, sp.tab_width.value_or(60.0));
    const double th = std::min(b.height, sp.tab_height.value_or(20.0));
    return { sp.tab_position == "left" ? b.x : b.x + b.width - tw, b.y, tw, th };
}

/// The radius of the corners of a box shape drawn `height` high; 0 for square ones and other
/// shapes.
static double outline_radius(std::string_view shape, bool rounded, double height)
{
    if (shape == "rounded") {
        return std::min(8.0, height / 4);
    }
    return rounded && (shape == "rect" || shape == "table") ? std::min(10.0, height / 4) : 0;
}

std::string shape_svg(const std::string& shape, const Box& b, const std::string& paint,
    bool rounded, const ShapeParams& params)
{
    const double x = b.x, y = b.y, w = b.width, h = b.height;
    auto poly = [&](std::initializer_list<std::pair<double, double>> pts) {
        return polygon_svg(pts, paint);
    };
    auto rect = [&](double rx) {
        return "<rect x=\"" + num(x) + "\" y=\"" + num(y) + "\" width=\"" + num(w) + "\" height=\""
            + num(h) + "\" rx=\"" + num(rx) + "\" " + paint + "/>";
    };
    auto path = [&](const std::string& d) { return "<path d=\"" + d + "\" " + paint + "/>"; };
    auto fill_none = [&] { return replace_fill(paint, "fill=\"none\""); };

    if (shape == "rect" || shape == "port" || shape == "table") {
        return rect(outline_radius(shape, rounded, h));
    }
    // A row is drawn by its table (table_row); on its own it is its text.
    if (shape == "row") {
        return "<rect x=\"" + num(x) + "\" y=\"" + num(y) + "\" width=\"" + num(w) + "\" height=\""
            + num(h) + "\" fill=\"none\"/>";
    }
    if (shape == "rounded") {
        return rect(outline_radius(shape, rounded, h));
    }
    if (shape == "stadium") {
        return rect(h / 2);
    }
    if (shape == "ellipse") {
        return "<ellipse cx=\"" + num(x + w / 2) + "\" cy=\"" + num(y + h / 2) + "\" rx=\""
            + num(w / 2) + "\" ry=\"" + num(h / 2) + "\" " + paint + "/>";
    }
    if (shape == "circle" || shape == "interface") {
        double r = std::min(w, h) / 2;
        return "<circle cx=\"" + num(x + w / 2) + "\" cy=\"" + num(y + h / 2) + "\" r=\"" + num(r)
            + "\" " + paint + "/>";
    }
    if (shape == "rhombus") {
        return poly(
            { { x + w / 2, y }, { x + w, y + h / 2 }, { x + w / 2, y + h }, { x, y + h / 2 } });
    }
    if (shape == "triangle") {
        return poly({ { x, y }, { x + w, y + h / 2 }, { x, y + h } });
    }
    if (shape == "hexagon") {
        double d = std::min(w / 4, h / 2);
        return poly({ { x + d, y }, { x + w - d, y }, { x + w, y + h / 2 }, { x + w - d, y + h },
            { x + d, y + h }, { x, y + h / 2 } });
    }
    if (shape == "octagon") {
        // `size` cuts the corners that far in (a CMMN stage's), else in proportion to the box.
        double d = params.size ? std::min({ *params.size, w / 2, h / 2 }) : std::min(w, h) * 0.29;
        return poly({ { x + d, y }, { x + w - d, y }, { x + w, y + d }, { x + w, y + h - d },
            { x + w - d, y + h }, { x + d, y + h }, { x, y + h - d }, { x, y + d } });
    }
    if (shape == "parallelogram") {
        double d = std::min(w * 0.2, h);
        return poly({ { x + d, y }, { x + w, y }, { x + w - d, y + h }, { x, y + h } });
    }
    if (shape == "trapezoid") {
        double d = std::min(w * 0.2, h);
        return poly({ { x + d, y }, { x + w - d, y }, { x + w, y + h }, { x, y + h } });
    }
    if (shape == "step" || shape == "arrow") {
        double d = std::min(w * 0.25, h / 2);
        if (shape == "step") {
            return poly({ { x, y }, { x + w - d, y }, { x + w, y + h / 2 }, { x + w - d, y + h },
                { x, y + h }, { x + d, y + h / 2 } });
        }
        return poly({ { x, y + h * 0.25 }, { x + w - d, y + h * 0.25 }, { x + w - d, y },
            { x + w, y + h / 2 }, { x + w - d, y + h }, { x + w - d, y + h * 0.75 },
            { x, y + h * 0.75 } });
    }
    if (shape == "cylinder" || shape == "queue") {
        if (shape == "queue" && w > h) {
            return sideways_cylinder(x, y, w, h, std::min(10.0, w / 6), paint);
        }
        double ry = std::min(10.0, h / 6);
        return path("M" + num(x) + "," + num(y + ry) + " v" + num(h - 2 * ry) + " a" + num(w / 2)
                   + "," + num(ry) + " 0 0 0 " + num(w) + ",0 v" + num(-(h - 2 * ry)) + " a"
                   + num(w / 2) + "," + num(ry) + " 0 0 0 " + num(-w) + ",0 z")
            + "<path d=\"M" + num(x) + "," + num(y + ry) + " a" + num(w / 2) + "," + num(ry)
            + " 0 0 0 " + num(w) + ",0\" " + fill_none() + "/>";
    }
    if (shape == "document") {
        return path(sheet_d(x, y, w, h));
    }
    if (shape == "cloud") {
        return path("M" + num(x + w * 0.25) + "," + num(y + h * 0.8) + " a" + num(w * 0.2) + ","
            + num(h * 0.25) + " 0 0 1 " + num(-w * 0.05) + "," + num(-h * 0.45) + " " + "a"
            + num(w * 0.25) + "," + num(h * 0.3) + " 0 0 1 " + num(w * 0.35) + "," + num(-h * 0.2)
            + " a" + num(w * 0.22) + "," + num(h * 0.28) + " 0 0 1 " + num(w * 0.35) + ","
            + num(h * 0.15) + " " + "a" + num(w * 0.18) + "," + num(h * 0.25) + " 0 0 1 "
            + num(-w * 0.02) + "," + num(h * 0.5) + " z");
    }
    // A stick figure across [fx, fx + fw] and the full height: the head takes the top quarter
    // (draw.io's umlActor proportions), narrowed to half the width for slim boxes; the arms at
    // 0.35h always clear it.
    auto stick_figure = [&](double fx, double fw, const std::string& head) {
        double r = std::min(fw / 4, h / 8);
        double cx = fx + fw / 2;
        return "<circle cx=\"" + num(cx) + "\" cy=\"" + num(y + r) + "\" r=\"" + num(r) + "\" "
            + head + "/>" + "<path d=\"M" + num(cx) + "," + num(y + 2 * r) + " V"
            + num(y + h * 0.65) + " M" + num(fx) + "," + num(y + h * 0.35) + " H" + num(fx + fw)
            + " M" + num(cx) + "," + num(y + h * 0.65) + " L" + num(fx) + "," + num(y + h) + " M"
            + num(cx) + "," + num(y + h * 0.65) + " L" + num(fx + fw) + "," + num(y + h) + "\" "
            + fill_none() + "/>";
    };
    // An actor stretches to its box and has a hollow head; pointer-events keeps the head clickable
    // on the web canvas, which hit-tests the DOM.
    if (shape == "actor") {
        return stick_figure(x, w, fill_none() + " pointer-events=\"all\"");
    }
    // A person stays upright, at most 0.6 as wide as tall, centred in its box; its head takes the
    // fill so the theme's person colour still shows.
    if (shape == "person") {
        double fw = std::min(w, h * 0.6);
        return stick_figure(x + (w - fw) / 2, fw, paint);
    }
    // A push pin, drawn flat: a filled head over the top two fifths of its box, on a needle down to
    // the middle of the bottom. The gap beside the needle is clickable too.
    if (shape == "pushpin") {
        const double cx = x + w / 2, head = h * 0.4;
        return "<rect x=\"" + num(x) + "\" y=\"" + num(y) + "\" width=\"" + num(w) + "\" height=\""
            + num(h) + "\" fill=\"none\" stroke=\"none\" pointer-events=\"all\"/><path d=\"M"
            + num(cx) + "," + num(y + head) + " V" + num(y + h) + "\" " + fill_none()
            + "/><ellipse cx=\"" + num(cx) + "\" cy=\"" + num(y + head / 2) + "\" rx=\""
            + num(w / 2) + "\" ry=\"" + num(head / 2) + "\" " + paint + "/>";
    }
    if (shape == "note" && params.size) {
        // draw.io's note: the corner folded down by `size`, the fold drawn over it.
        double f = std::min({ *params.size, w, h });
        return path("M" + num(x) + "," + num(y) + " H" + num(x + w - f) + " L" + num(x + w) + ","
                   + num(y + f) + " V" + num(y + h) + " H" + num(x) + " Z")
            + "<path d=\"M" + num(x + w - f) + "," + num(y) + " V" + num(y + f) + " H" + num(x + w)
            + "\" " + fill_none() + "/>";
    }
    if (shape == "note" || shape == "card") {
        double f = std::min({ 12.0, w / 4, h / 4 });
        if (shape == "note") {
            return path("M" + num(x) + "," + num(y) + " h" + num(w - f) + " l" + num(f) + ","
                + num(f) + " v" + num(h - f) + " h" + num(-w) + " z");
        }
        return path(card_d(x, y, w, h, f));
    }
    if (shape == "looplimit") {
        return loop_limit_svg(b, paint, false);
    }
    if (shape == "process") {
        double d = std::min(w * 0.1, 12.0);
        return rect(0) + "<path d=\"M" + num(x + d) + "," + num(y) + " V" + num(y + h) + " M"
            + num(x + w - d) + "," + num(y) + " V" + num(y + h) + "\" " + fill_none() + "/>";
    }
    if (shape == "cube" && drawio_cube(params)) {
        // draw.io's cube: the front face and, `size` deep, the top and one side; east (its default)
        // puts the depth at the top left.
        const double s = std::min({ params.size.value_or(20.0), w, h });
        const CubeFlip flip = cube_flip(params);
        auto px = [&](double u) { return num(flip.x ? x + w - u : x + u); };
        auto py = [&](double v) { return num(flip.y ? y + h - v : y + v); };
        auto pt = [&](double u, double v) { return px(u) + "," + py(v); };
        return "<path d=\"M" + pt(0, 0) + " L" + pt(w - s, 0) + " L" + pt(w, s) + " L" + pt(w, h)
            + " L" + pt(s, h) + " L" + pt(0, h - s) + " Z\" " + paint + "/>" + "<path d=\"M"
            + pt(s, h) + " L" + pt(s, s) + " L" + pt(0, 0) + " M" + pt(s, s) + " L" + pt(w, s)
            + "\" " + fill_none() + "/>";
    }
    if (shape == "cube") {
        double d = std::min(w, h) * 0.15;
        return poly({ { x, y + d }, { x + d, y }, { x + w, y }, { x + w, y + h - d },
                   { x + w - d, y + h }, { x, y + h } })
            + "<path d=\"M" + num(x) + "," + num(y + d) + " H" + num(x + w - d) + " V" + num(y + h)
            + " M" + num(x + w - d) + "," + num(y + d) + " L" + num(x + w) + "," + num(y) + "\" "
            + fill_none() + "/>";
    }
    if (shape == "swimlane") {
        if (params.size || params.body_fill_set) {
            // As draw.io draws a swimlane: a header `size` deep (26 without one) in the fill, over
            // a body in `bodyFill` (`none`: unfilled), each outlined; the header runs down the left
            // side when `horizontal=0` (params.sideways).
            const double head = std::min(params.size.value_or(26.0), params.sideways ? w : h);
            const std::string body_paint = !params.body_fill_set ? paint
                : params.body_fill.empty()
                ? fill_none()
                : replace_fill(paint, "fill=\"" + params.body_fill + "\"");
            auto box = [&](double bx, double by, double bw, double bh, const std::string& with) {
                return "<rect x=\"" + num(bx) + "\" y=\"" + num(by) + "\" width=\"" + num(bw)
                    + "\" height=\"" + num(bh) + "\" " + with + "/>";
            };
            if (params.sideways) {
                return (head < w ? box(x + head, y, w - head, h, body_paint) : "")
                    + box(x, y, head, h, paint);
            }
            return (head < h ? box(x, y + head, w, h - head, body_paint) : "")
                + box(x, y, w, head, paint);
        }
        double head = std::min(26.0, h);
        return rect(0) + "<path d=\"M" + num(x) + "," + num(y + head) + " H" + num(x + w) + "\" "
            + fill_none() + "/>";
    }
    if (shape == "folder" && (params.tab_width || params.tab_height)) {
        // draw.io's folder: a square tab on the top edge, left or right, over the body.
        const Box tab = folder_tab(b, params);
        const double tw = tab.width, th = tab.height, tx = tab.x;
        return path("M" + num(x) + "," + num(y + th) + " H" + num(tx) + " V" + num(y) + " H"
                   + num(tx + tw) + " V" + num(y + th) + " H" + num(x + w) + " V" + num(y + h)
                   + " H" + num(x) + " Z")
            + "<path d=\"M" + num(tx) + "," + num(y + th) + " H" + num(tx + tw) + "\" "
            + fill_none() + "/>";
    }
    if (shape == "module") {
        // draw.io's module (a UML component): two jetties stick out of its left edge, the body
        // starts half a jetty in.
        const double jw = std::min(params.jetty_width, w), jh = std::min(params.jetty_height, h);
        const double x0 = jw / 2;
        const double y0 = std::max(0.0, std::min(jh, h - jh));
        const double y1 = std::max(0.0, std::min(y0 + 2 * jh, h - jh));
        auto at = [&](double u, double v) { return num(x + u) + "," + num(y + v); };
        return path("M" + at(x0, 0) + " L" + at(w, 0) + " L" + at(w, h) + " L" + at(x0, h) + " L"
                   + at(x0, y1 + jh) + " L" + at(0, y1 + jh) + " L" + at(0, y1) + " L" + at(x0, y1)
                   + " L" + at(x0, y0 + jh) + " L" + at(0, y0 + jh) + " L" + at(0, y0) + " L"
                   + at(x0, y0) + " Z")
            + "<path d=\"M" + at(x0, y0) + " L" + at(jw, y0) + " L" + at(jw, y0 + jh) + " L"
            + at(x0, y0 + jh) + " M" + at(x0, y1) + " L" + at(jw, y1) + " L" + at(jw, y1 + jh)
            + " L" + at(x0, y1 + jh) + "\" " + fill_none() + "/>";
    }
    if (shape == "folder") {
        double tab = std::min(w * 0.35, 40.0);
        const double d = kFolderOutlineTab;
        return path("M" + num(x) + "," + num(y + d) + " v" + num(h - d) + " h" + num(w) + " v"
            + num(-(h - d)) + " h" + num(-(w - tab)) + " l-6," + num(-d) + " h" + num(-(tab - 6))
            + " z");
    }
    if (shape == "frame") {
        return frame_svg(b, frame_tab(b, 0, 0, params), paint, true, params.body_fill);
    }
    if (shape == "lifeline") {
        return lifeline_svg(b, paint, params);
    }
    if (shape == "image") {
        // A filled icon box stands for the icon; an unfilled one shows an image placeholder.
        if (paint.find("fill=\"none\"") == std::string::npos
            && paint.find("fill=\"#ffffff\"") == std::string::npos) {
            return rect(std::min(4.0, h / 8));
        }
        return rect(0) + "<path d=\"M" + num(x) + "," + num(y) + " L" + num(x + w) + ","
            + num(y + h) + " M" + num(x + w) + "," + num(y) + " L" + num(x) + "," + num(y + h)
            + "\" " + fill_none() + " stroke-opacity=\"0.3\"/>";
    }
    if (std::string flowchart = flowchart_svg(shape, b, paint); !flowchart.empty()) {
        return flowchart;
    }
    if (shape == "bar") {
        // Solid in its line colour, so a fork or join follows the theme.
        std::string ink = "#1f2937";
        if (auto at = paint.find("stroke=\""); at != std::string::npos) {
            auto end = paint.find('"', at + 8);
            if (end != std::string::npos && end > at + 8
                && paint.compare(at + 8, end - at - 8, "none") != 0) {
                ink = paint.substr(at + 8, end - at - 8);
            }
        }
        return "<rect x=\"" + num(x) + "\" y=\"" + num(y) + "\" width=\"" + num(w) + "\" height=\""
            + num(h) + "\" rx=\"2\" fill=\"" + ink + "\" stroke=\"" + ink + "\"/>";
    }
    return ""; // text, invisible
}

// ── Text ───────────────────────────────────────────────────────────────────────────────────────

namespace {

    /// Escapes a text for XML where it stands. Most have nothing to escape and are left alone.
    void escape_in_place(std::string& s)
    {
        if (s.find_first_of("&<>\"") != std::string::npos) {
            s = escape_xml(s);
        }
    }

    /// A theme's colour, escaped for an attribute value; `fallback` for one that is no plain paint.
    void make_paint(std::string& s, const std::string& fallback)
    {
        if (!is_plain_paint(s)) {
            s = fallback;
        }
        escape_in_place(s);
    }

    /// `t` with every colour and the font family escaped for an attribute value, and the default
    /// theme's colour for one that is no plain paint. Themes come from
    /// documents, libraries and hosts, and the renderer writes their values into attributes as they
    /// are, so it draws with this copy only.
    Theme attribute_safe(Theme t)
    {
        const Theme& d = default_theme();
        escape_in_place(t.font_family);
        for (std::string Theme::* key : { &Theme::background, &Theme::edge, &Theme::edge_text,
                 &Theme::boundary, &Theme::boundary_text, &Theme::surface, &Theme::divider_fill,
                 &Theme::label_text }) {
            make_paint(t.*key, d.*key);
        }
        for (NodeStyle Theme::* node : { &Theme::base, &Theme::note }) {
            for (std::string NodeStyle::* key :
                { &NodeStyle::fill, &NodeStyle::stroke, &NodeStyle::text }) {
                make_paint(t.*node.*key, d.*node.*key);
            }
        }
        // The rules' values reach an attribute through color() and the other style readers, which
        // escape them there.
        return t;
    }

} // namespace

namespace {

    /// draw.io's dashes on a line or outline `width` wide: 3px on and 3px off, times the width.
    std::string drawio_dashes(double width)
    {
        const std::string d = num(3 * width);
        return d + " " + d;
    }

} // namespace

double text_width(std::string_view text, double font_size, Face face)
{
    return text_ems(text, face) * font_size;
}

LoopLimits loop_limits(const Box& box, std::string_view name, double font_size)
{
    // The widest line of the name: a long name wraps in the limit.
    const double widest = text_lines(name, Face::Inter).widest_ems * font_size;
    const double width = std::min(box.width, std::max(kLoopLimitWidth, std::ceil(widest) + 40));
    const double height = std::min(kLoopLimitHeight, box.height / 2);
    const Box begin { box.x + (box.width - width) / 2, box.y, width, height };
    return { begin, Box { begin.x, box.y + box.height - height, width, height } };
}

std::vector<std::string> wrap_text(
    std::string_view content, double width, double font_size, Face face)
{
    std::vector<std::string> lines;
    for (const auto& paragraph : split(content, '\n')) {
        // paragraph.split(/\s+/).filter(Boolean)
        std::vector<std::string> words;
        std::string word;
        for (std::size_t i = 0; i < paragraph.size();) {
            std::size_t start = i;
            std::uint32_t cp = next_code_point(paragraph, i);
            if (is_js_whitespace(cp)) {
                if (!word.empty()) {
                    words.push_back(std::move(word));
                }
                word.clear();
            } else {
                word.append(paragraph, start, i - start);
            }
        }
        if (!word.empty()) {
            words.push_back(std::move(word));
        }
        // The line's width is kept as it grows, in the same order text_width(line) adds it up, so
        // each word costs its own length rather than the line's. Not `word`: GCC's -Wshadow flags a
        // parameter that hides the loop's local.
        auto add = [face](double ems, std::string_view text) {
            for (std::size_t i = 0; i < text.size();) {
                ems += advance_ems(next_code_point(text, i), face);
            }
            return ems;
        };
        const double space = advance_ems(' ', face);
        std::string line;
        double units = 0;
        for (auto& w : words) {
            if (line.empty()) {
                units = add(0, w);
                line = std::move(w);
                continue;
            }
            double next = add(units + space, w);
            if (next * font_size > width) {
                lines.push_back(std::move(line));
                units = add(0, w);
                line = std::move(w);
            } else {
                units = next;
                line += ' ';
                line += w;
            }
        }
        lines.push_back(std::move(line));
    }
    return lines;
}

namespace {

    /// draw.io's font, which an imported item's label is drawn and wrapped in.
    constexpr std::string_view kDrawioFontFamily = "Helvetica, Arial, sans-serif";

    /// The font family a `fontFamily` value names, escaped for an attribute, with the fonts to fall
    /// back on after it: draw.io's for an imported (styled) item, else the theme's. Empty without
    /// one.
    std::string font_family_of(const std::string* family, bool drawio, const Theme& t)
    {
        if (!family || trim(*family).empty()) {
            return { };
        }
        return escape_xml(std::string(trim(*family))) + ", "
            + (drawio ? std::string(kDrawioFontFamily) : t.font_family);
    }

    struct TextOpts {
        std::string anchor = "middle";
        /// The font family, when not the theme's.
        std::string_view family = { };
        std::string weight;
        bool italic = false;
        bool underline = false;
        bool strike = false;
    };

    /// The font-style and text-decoration attributes of italic, underlined or struck-through text.
    std::string slant_and_decoration(bool italic, bool underline, bool strike)
    {
        std::string out = italic ? " font-style=\"italic\"" : "";
        if (underline || strike) {
            out += std::string(" text-decoration=\"") + (underline ? "underline" : "")
                + (underline && strike ? " " : "") + (strike ? "line-through" : "") + "\"";
        }
        return out;
    }

    /// The opening tag of a `<text>`, without its weight, slant and decoration. `t` is
    /// attribute-safe.
    std::string text_open(Point at, double size, const Theme& t, const std::string& anchor,
        std::string_view family = { })
    {
        return "<text x=\"" + num(at.x) + "\" y=\"" + num(at.y) + "\" text-anchor=\"" + anchor
            + "\" dominant-baseline=\"central\" " + "font-family=\""
            + (family.empty() ? t.font_family : std::string(family)) + "\" font-size=\"" + num(size)
            + "\"";
    }

    /// A `<text>` element with one line of text in one style.
    std::string text(const std::string& content, Point at, const std::string& fill, double size,
        const Theme& t, const TextOpts& o = { })
    {
        return text_open(at, size, t, o.anchor, o.family)
            + (o.weight.empty() ? "" : " font-weight=\"" + o.weight + "\"")
            + slant_and_decoration(o.italic, o.underline, o.strike) + " fill=\"" + fill + "\">"
            + escape_xml(content) + "</text>";
    }

    /// The drawing of an element that has a library's shape, or nothing for a base shape.
    std::optional<ShapeArt> art_of(const Element& e, const ShapeResolver& shapes)
    {
        if (!e.shape || e.shape->find(':') == std::string::npos || !shapes) {
            return std::nullopt;
        }
        return shapes(*e.shape);
    }

    /// The size of a library's icon: its own, made smaller to fit 96 by 64 but never larger, and 48
    /// by 48 when it says none.
    Size icon_size(const ShapeArt& art)
    {
        double w = art.width.value_or(48);
        double h = art.height.value_or(48);
        double scale = std::min({ 1.0, 96 / w, 64 / h });
        return { w * scale, h * scale };
    }

    /// Classifiers on one line, between `open` and `close`: `[React, TypeScript]`, `«entity»`.
    /// `first` (a kind's keyword, when not empty) and the classifiers, comma-separated between
    /// `open` and `close`; nullopt when there is neither.
    std::optional<std::string> classifier_line(std::string_view first,
        const std::vector<std::string>& classifiers, std::string_view open, std::string_view close)
    {
        if (first.empty() && classifiers.empty()) {
            return std::nullopt;
        }
        std::string out(open);
        out += first;
        for (std::size_t i = 0; i < classifiers.size(); ++i) {
            if (i || !first.empty()) {
                out += ", ";
            }
            out += classifiers[i];
        }
        out += close;
        return out;
    }
    /// The same without a keyword before the classifiers.
    std::optional<std::string> classifier_line(
        const std::vector<std::string>& classifiers, std::string_view open, std::string_view close)
    {
        return classifier_line({ }, classifiers, open, close);
    }

    /// The classifiers in brackets, as C4 draws a technology under the name.
    std::optional<std::string> tech_line(const Element& e)
    {
        return classifier_line(e.classifiers, "[", "]");
    }

    struct Paint {
        std::string fill;
        std::string stroke;
        double stroke_width = 1.5;
        bool dashed = false;
        /// The `stroke-dasharray` of a dashed outline: its `dashPattern`, or plain dashes.
        std::string dash_pattern = "6 4";
        double opacity = 1;
        bool rounded = false;
        /// A second outline inside the first (`double 1`): Chen's weak entity, a multivalued
        /// attribute.
        bool double_border = false;
        /// Drawn by an imported draw.io style: its label is in Helvetica and wraps as draw.io wraps
        /// it, 2px in from each side.
        bool drawio = false;
        /// The label's font family (`fontFamily`, with draw.io's own after it); empty for the
        /// default.
        std::string font_family;
        std::string text;
        /// The colour of a label drawn outside the shape, on the canvas: the theme's labelText,
        /// since `text` is picked for the fill, unless the element's style or the document's rules
        /// set fontColor. Empty: `text`.
        std::string canvas_text;
        double font_size = 13;
        bool bold = false;
        bool italic = false;
        bool underline = false;
        bool strike = false;
        std::string align = "center";
        std::string vertical_align = "middle";
        /// The outline's shape keys (cube depth, folder tab, …).
        ShapeParams shape;
        /// draw.io's spacingTop, spacingLeft, spacingRight and spacingBottom: room kept clear
        /// around the label inside the shape.
        double spacing_top = 0, spacing_left = 0, spacing_right = 0, spacing_bottom = 0;
        /// draw.io's boundedLbl: the label stays inside the shape's face (off a cube's depth, below
        /// a note's fold or a folder's tab).
        bool bounded_label = false;
        /// lineFontStyles: the fontStyle bits of each line of the name, when the lines differ.
        std::vector<int> line_font_styles;
        /// fontRuns, read when the name is laid out (name_lines).
        std::string font_runs;
        /// draw.io's verticalLabelPosition and labelPosition, from the element's style or its style
        /// blocks: a UML entry point's or a pin's name goes under it. Empty when neither sets one.
        std::string vertical_label_position;
        std::string label_position;
        /// `labelAt inside`: a port's name goes inside its owner (outside by default).
        bool label_inside = false;

        /// The face the label is measured in: Inter, or draw.io's Helvetica for an imported look,
        /// in its weight.
        [[nodiscard]] Face label_face() const;
        /// The paint as SVG attributes: fill, stroke, its width, dashes and opacity.
        [[nodiscard]] std::string attrs() const;
        /// The font family the label is drawn in: its own, draw.io's for an imported look, else
        /// the theme's (empty).
        [[nodiscard]] std::string_view label_family() const;
    };

    Face Paint::label_face() const { return face_of(bold, drawio); }

    /// An item's inline style over the style its `style` blocks give it.
    struct Look {
        const std::optional<Style>& inline_style;
        const Style& rules;
        /// What the element's own style says for a key, or else the rules, or nullptr.
        [[nodiscard]] const std::string* get(std::string_view key) const
        {
            const std::string* v = style_value(inline_style, key);
            return v ? v : rules.find(key);
        }
        /// Whether the value of a key is `value`.
        [[nodiscard]] bool is(std::string_view key, std::string_view value) const
        {
            const std::string* v = get(key);
            return v && *v == value;
        }
        /// The value of a key as a number, or `fallback` when nothing says it.
        [[nodiscard]] double number(std::string_view key, double fallback) const
        {
            const std::string* v = get(key);
            return v ? js_to_number(*v) : fallback;
        }

        /// Whether a name in this look is drawn bold: a model element's is unless its style says
        /// otherwise (`bold`, or fontStyle's bit 1); one with an inline style (`styled`) only when
        /// it says so. element_paint draws by it and create_measure measures by it.
        [[nodiscard]] bool draws_bold(bool styled) const;
    };

} // namespace

std::vector<int> font_run_bits(std::string_view runs, std::string_view name)
{
    std::size_t points = 0;
    for (std::size_t i = 0; i < name.size(); ++points) {
        next_code_point(name, i);
    }
    std::vector<int> out;
    out.reserve(points);
    for (const auto& run : split(runs, ',')) {
        const auto colon = run.find(':');
        if (colon == std::string::npos) {
            return { };
        }
        const double count = js_to_number(run.substr(0, colon));
        // Also rejects NaN; a count past the name is caught before it is used.
        if (!(count >= 0 && count <= static_cast<double>(points - out.size()))
            || count != std::floor(count)) {
            return { };
        }
        out.insert(out.end(), static_cast<std::size_t>(count),
            js_to_int32(js_to_number(run.substr(colon + 1))) & 15);
    }
    if (out.size() != points) {
        return { };
    }
    return out;
}

std::vector<int> line_font_styles(std::string_view styles)
{
    std::vector<int> out;
    for (const auto& part : split(styles, ',')) {
        out.push_back(js_to_int32(js_to_number(part)) & 15);
    }
    return out;
}

namespace {

    /// An empty style, for a Look with no rules.
    const Style& no_rules()
    {
        static const Style none;
        return none;
    }

    bool Look::draws_bold(bool styled) const
    {
        const bool font_set = get("bold") || get("fontStyle");
        return font_set ? is("bold", "1") || (js_to_int32(number("fontStyle", 0)) & 1) == 1
                        : !styled;
    }

    /// The text colour of a label drawn on the canvas (a person's name under the figure), when it
    /// is not the element's `fontColor`: a predefined style's text colour is for text on its fill,
    /// so draw_scene puts here what the document gives the element without the theme's predefined
    /// styles, "" for the theme's labelText. The leading space keeps it from any key a document
    /// writes.
    constexpr std::string_view kCanvasText = " canvasText";

    /// The colour a label on the canvas takes from the rules (kCanvasText, else `fontColor`), or
    /// none.
    const std::string* canvas_text_of(const Style& rules)
    {
        if (const std::string* c = rules.find(kCanvasText)) {
            return c->empty() ? nullptr : c;
        }
        return rules.find("fontColor");
    }

    /// `theme` is the fill, line and text colour the theme's rules give the element (theme_paint),
    /// which only an inline style or the document's rules override; `t.base` without it.
    Paint element_paint(const Element& e, const Theme& t, const Style& rules = no_rules(),
        const NodeStyle* palette = nullptr)
    {
        const NodeStyle& theme = palette ? *palette : t.base;
        // Only an inline style switches to draw.io's defaults; `style` blocks restyle the theme's
        // look.
        bool styled = e.style.has_value();
        Look st { e.style, rules };
        auto is = [&](std::string_view key, std::string_view value) { return st.is(key, value); };
        auto font_style = js_to_int32(st.number("fontStyle", 0));
        Paint p;
        // A styled element without a fill is drawn the way draw.io draws it: white.
        p.fill = color(st.get("fill"), styled ? "#ffffff" : theme.fill);
        p.stroke = color(st.get("stroke"), styled ? "#000000" : theme.stroke);
        // draw.io draws an outline 1px wide, its dashes 3px on and 3px off times the width.
        p.stroke_width = st.number("strokeWidth", styled ? 1 : 1.5);
        p.dashed = is("dashed", "1");
        if (const std::string* pattern = st.get("dashPattern"); pattern && !pattern->empty()) {
            p.dash_pattern = *pattern;
        } else if (styled && p.dashed) {
            p.dash_pattern = drawio_dashes(p.stroke_width);
        }
        const std::string* opacity = st.get("opacity");
        p.opacity = opacity ? js_to_number(*opacity) / 100 : 1;
        p.rounded = is("rounded", "1");
        p.double_border = is("double", "1");
        p.drawio = styled;
        p.font_family = font_family_of(st.get("fontFamily"), styled, t);
        p.text = color(st.get("fontColor"), styled ? "#000000" : theme.text);
        // An inline style keeps draw.io's colours (black unless it sets one).
        if (styled) {
            p.canvas_text = p.text;
        } else if (const std::string* c = rules.find(kCanvasText)) {
            p.canvas_text = color(c->empty() ? nullptr : c, t.label_text);
        } else {
            p.canvas_text = st.get("fontColor") ? p.text : t.label_text;
        }
        // draw.io's text is 12px unless its style says otherwise.
        p.font_size = st.number("fontSize", styled ? 12 : t.font_size);
        p.bold = st.draws_bold(styled);
        p.italic = is("italic", "1") || (font_style & 2) == 2;
        p.underline = (font_style & 4) == 4;
        p.strike = (font_style & 8) == 8;
        p.align = is("align", "left") ? "left" : is("align", "right") ? "right" : "center";
        p.vertical_align = is("verticalAlign", "top") ? "top"
            : is("verticalAlign", "bottom")           ? "bottom"
                                                      : "middle";
        auto get = [&](std::string_view key) { return st.get(key); };
        p.shape = shape_params_from(get);
        auto spacing = [&](std::string_view key) {
            auto v = style_number_of(get, key);
            // A negative one counts only for a label off a corner (node_label).
            return v ? std::max(-kMaxOutdent, *v) : 0.0;
        };
        p.spacing_top = spacing("spacingTop");
        p.spacing_left = spacing("spacingLeft");
        p.spacing_right = spacing("spacingRight");
        p.spacing_bottom = spacing("spacingBottom");
        p.bounded_label = is("boundedLbl", "1");
        if (const std::string* lines = st.get("lineFontStyles")) {
            p.line_font_styles = line_font_styles(*lines);
        }
        if (const std::string* runs = st.get("fontRuns")) {
            p.font_runs = *runs;
        }
        if (const std::string* v = st.get("verticalLabelPosition")) {
            p.vertical_label_position = *v;
        }
        if (const std::string* v = st.get("labelPosition")) {
            p.label_position = *v;
        }
        p.label_inside = is("labelAt", "inside");
        return p;
    }

    std::string Paint::attrs() const
    {
        std::string out = "fill=\"" + fill + "\" stroke=\"" + stroke + "\" stroke-width=\""
            + num(stroke_width) + "\"";
        if (dashed) {
            out += " stroke-dasharray=\"" + escape_xml(dash_pattern) + "\"";
        }
        if (opacity < 1) {
            out += " opacity=\"" + num(opacity) + "\"";
        }
        return out;
    }

    /// A run of a line in its own fontStyle bits.
    struct Span {
        std::string text;
        int font_style = 0;
    };

    struct Line {
        /// One line of text. `font_style_in` is draw.io's bits for bold, italic and so on, when it
        /// has a style of its own.
        Line(std::string text_in, double size_in, bool bold_in = false,
            std::optional<int> font_style_in = std::nullopt)
            : text(std::move(text_in))
            , size(size_in)
            , bold(bold_in)
            , font_style(font_style_in)
        {
        }
        std::string text;
        double size;
        bool bold = false;
        /// The line's own fontStyle bits (lineFontStyles), over the paint's bold, italic, underline
        /// and strike-through.
        std::optional<int> font_style;
        /// The runs of `text` when they differ in fontStyle (fontRuns): their bits stand for the
        /// line's and the paint's.
        std::vector<Span> spans;

        /// The width of the line as text_block draws it: each run in its own weight, in Inter or,
        /// for an imported look (`drawio`), in Helvetica.
        [[nodiscard]] double width(bool drawio = false) const;
    };

    double Line::width(bool drawio) const
    {
        if (spans.empty()) {
            return text_width(
                text, size, face_of(font_style ? (*font_style & 1) != 0 : bold, drawio));
        }
        double w = 0;
        for (const auto& sp : spans) {
            w += text_width(sp.text, size, face_of((sp.font_style & 1) != 0, drawio));
        }
        return w;
    }

    /// The height text_block gives `lines`.
    double lines_height(const std::vector<Line>& lines)
    {
        double total = 0;
        for (const auto& l : lines) {
            total += l.size * kLineHeight;
        }
        return total;
    }

    std::string_view Paint::label_family() const
    {
        if (!font_family.empty()) {
            return font_family;
        }
        return drawio ? kDrawioFontFamily : std::string_view { };
    }

    /// text_block's inset on each side of its text.
    constexpr double kTextInset = 4;

    /// Draws lines of text in a box, by the paint's alignment. `offset_y` moves a block in the
    /// middle of the box down.
    std::string text_block(const std::vector<Line>& lines, const Box& b, const Paint& p,
        const Theme& t, double offset_y = 0)
    {
        auto line_height = [](double size) { return size * 1.25; };
        double total = lines_height(lines);
        const double inset = kTextInset;
        double y = p.vertical_align == "top" ? b.y + inset
            : p.vertical_align == "bottom"   ? b.y + b.height - inset - total
                                             : b.y + b.height / 2 - total / 2 + offset_y;
        double x = p.align == "left" ? b.x + inset
            : p.align == "right"     ? b.x + b.width - inset
                                     : b.x + b.width / 2;
        std::string anchor = p.align == "left" ? "start" : p.align == "right" ? "end" : "middle";
        std::string out;
        for (const auto& l : lines) {
            double h = line_height(l.size);
            if (!l.spans.empty()) {
                out += text_open({ x, y + h / 2 }, l.size, t, anchor, p.label_family()) + " fill=\""
                    + p.text + "\">";
                for (const auto& sp : l.spans) {
                    const int bits = sp.font_style;
                    out += std::string("<tspan") + ((bits & 1) != 0 ? " font-weight=\"600\"" : "")
                        + slant_and_decoration((bits & 2) != 0, (bits & 4) != 0, (bits & 8) != 0)
                        + ">" + escape_xml(sp.text) + "</tspan>";
                }
                out += "</text>";
            } else if (!l.text.empty()) {
                TextOpts o;
                o.anchor = anchor;
                o.family = p.label_family();
                const bool bold = l.font_style ? (*l.font_style & 1) != 0 : l.bold;
                if (bold) {
                    o.weight = "600";
                }
                o.italic = l.font_style ? (*l.font_style & 2) != 0 : p.italic;
                o.underline = l.font_style ? (*l.font_style & 4) != 0 : p.underline;
                o.strike = l.font_style ? (*l.font_style & 8) != 0 : p.strike;
                out += text(l.text, { x, y + h / 2 }, p.text, l.size, t, o);
            }
            y += h;
        }
        return out;
    }

    /// Each text as a line of one size and weight.
    std::vector<Line> lines_of(const std::vector<std::string>& texts, double size, bool bold)
    {
        std::vector<Line> out;
        for (const auto& s : texts) {
            out.push_back({ s, size, bold });
        }
        return out;
    }

    /// `name` wrapped to `width` as wrap_text wraps it, each line in runs of the fontStyle bits
    /// `bits` gives its code points (one per code point of the name). A line all in one style takes
    /// it as its font_style; a space wrap_text puts between two words takes the style of the first
    /// blank between them.
    std::vector<Line> wrap_styled_name(std::string_view name, const std::vector<int>& bits,
        double width, double size, bool bold, Face face)
    {
        struct Word {
            std::vector<Span> chars; // one per code point
            int gap = 0; // the style of the blank before it
        };
        std::vector<Line> out;
        std::size_t i = 0, k = 0;
        while (true) {
            // One paragraph: up to the next line break.
            const std::size_t start = i;
            std::vector<Word> words;
            std::optional<int> gap;
            bool in_word = false;
            while (i < name.size() && name[i] != '\n') {
                const std::size_t at = i;
                const std::uint32_t cp = next_code_point(name, i);
                const int b = k < bits.size() ? bits[k] : 0;
                ++k;
                if (is_js_whitespace(cp)) {
                    in_word = false;
                    if (!gap) {
                        gap = b;
                    }
                    continue;
                }
                if (!in_word) {
                    words.push_back({ { }, gap.value_or(0) });
                }
                in_word = true;
                gap.reset();
                words.back().chars.push_back({ std::string(name.substr(at, i - at)), b });
            }
            const std::string_view paragraph = name.substr(start, i - start);
            std::size_t next = 0;
            for (auto& text : wrap_text(paragraph, width, size, face)) {
                std::vector<Span> spans;
                auto add = [&](const Span& c) {
                    if (!spans.empty() && spans.back().font_style == c.font_style) {
                        spans.back().text += c.text;
                    } else {
                        spans.push_back(c);
                    }
                };
                const std::size_t count = text.empty()
                    ? 0
                    : static_cast<std::size_t>(std::count(text.begin(), text.end(), ' ')) + 1;
                for (std::size_t w = 0; w < count && next < words.size(); ++w, ++next) {
                    if (w > 0) {
                        add({ " ", words[next].gap });
                    }
                    for (const auto& c : words[next].chars) {
                        add(c);
                    }
                }
                Line line(std::move(text), size, bold);
                if (spans.size() == 1) {
                    line.font_style = spans.front().font_style;
                } else if (spans.size() > 1) {
                    line.spans = std::move(spans);
                }
                out.push_back(std::move(line));
            }
            if (i >= name.size()) {
                break;
            }
            ++i; // the line break
            ++k;
        }
        return out;
    }

    /// The widest box a description widens an element to; longer lines wrap.
    constexpr double kDescriptionWidth = 240;
    /// The space between the name (and technology) and the description, as an empty line of this
    /// size.
    constexpr double kDescriptionGap = 4;

    /// The description as drawn: without trailing blanks and line breaks, and empty when it is
    /// blank.
    std::string_view drawn_description(const Element& e)
    {
        // Whitespace as wrap_text drops it, so a blank last line takes no room.
        return e.description ? trim_end(*e.description) : std::string_view();
    }

    /// An element's description under its label: a small gap, then its lines in the theme's small
    /// type, wrapped to `width`. Line breaks in the description are kept; so are blank lines inside
    /// it.
    void append_description(
        std::vector<Line>& lines, const Element& e, double width, const Theme& t)
    {
        std::string_view d = drawn_description(e);
        if (d.empty()) {
            return;
        }
        lines.push_back({ "", kDescriptionGap, false });
        for (auto& s : wrap_text(d, width, t.small_font_size)) {
            lines.push_back({ std::move(s), t.small_font_size, false });
        }
    }

    /// The height append_description adds for a description wrapped to `width`, as lines_height
    /// adds it up.
    double description_height(const Element& e, double width, const Theme& t)
    {
        std::string_view d = drawn_description(e);
        if (d.empty()) {
            return 0;
        }
        double h = kDescriptionGap * 1.25;
        for (std::size_t n = wrap_text(d, width, t.small_font_size).size(); n > 0; --n) {
            h += t.small_font_size * 1.25;
        }
        return h;
    }

    /// The width a description asks of its element's box (with `padding` beside the text): its
    /// widest line, up to kDescriptionWidth.
    double description_width(const Element& e, double padding, const Theme& t)
    {
        std::string_view d = drawn_description(e);
        if (d.empty()) {
            return 0;
        }
        double widest = 0;
        for (std::size_t start = 0; start <= d.size();) {
            std::size_t nl = std::min(d.find('\n', start), d.size());
            widest = std::max(widest, text_width(d.substr(start, nl - start), t.small_font_size));
            start = nl + 1;
        }
        return std::min(std::ceil(widest + padding), kDescriptionWidth);
    }

    /// How much of a node's width its label wraps to: less in a diamond or an ellipse, whose sides
    /// close in. `shape` is the base shape.
    double label_width_factor(std::string_view shape)
    {
        if (shape == "merge" || shape == "offline" || shape == "extract") {
            return 0.65;
        }
        return shape == "rhombus" || shape == "ellipse" || shape == "sort" ? 0.75 : 1;
    }

    /// Whether a node of this base shape shows its description. A circle keeps its size from its
    /// short side, so it shows the name only.
    bool shows_description(std::string_view shape)
    {
        return shape != "circle" && shape != "interface";
    }

    // ── Classes ──

    /// The compartments an element's box draws, as its library kind and its declared kinds have
    /// them.
    std::vector<DrawnCompartment> element_compartments(const Element& element, const KindArt* kind)
    {
        return drawn_compartments(kind ? std::span<const KindCompartment>(kind->compartments)
                                       : std::span<const KindCompartment> { },
            element);
    }

    /// Whether an element is drawn as a box of compartments: it has a line in one, or its kind
    /// draws one even empty (a class's attributes, an object's slots).
    bool draws_compartments(const Element& element, const KindArt* kind)
    {
        if (!element.compartments.empty()) {
            return true;
        }
        if (element.kind_compartments.set) {
            return std::ranges::any_of(element_compartments(element, kind),
                [](const DrawnCompartment& c) { return c.keep_empty && !c.corner; });
        }
        return kind
            && std::any_of(kind->compartments.begin(), kind->compartments.end(),
                [](const KindCompartment& c) { return c.keep_empty && !c.corner; });
    }

    // ── UML notation ──

    constexpr std::string_view kOpenQuote = "\xC2\xAB", kCloseQuote = "\xC2\xBB";
    const std::string kNoNotation;
    const std::optional<std::string> kNoStereotype;

    /// Whether `notation` is one of the uml library's kinds, element or relationship.
    bool is_uml(std::string_view notation) { return notation.starts_with("uml:"); }

    /// The line in angle quotes over a UML element's name: its kind's stereotype (a data type's
    /// «dataType», from the library), then its classifiers («dataType, serializable»). Nullopt for
    /// an element of another library's kind, and when there is neither.
    std::optional<std::string> uml_keyword_line(
        const Element& e, std::string_view notation, const std::optional<std::string>& stereotype)
    {
        if (!is_uml(notation)) {
            return std::nullopt;
        }
        return classifier_line(stereotype ? std::string_view(*stereotype) : std::string_view { },
            e.classifiers, kOpenQuote, kCloseQuote);
    }

    /// The UML relationship kinds whose notation writes a keyword on the line: an import's
    /// «import».
    std::string_view uml_relationship_keyword(std::string_view notation)
    {
        return notation.starts_with("uml:") ? library::uml_line_keyword(notation.substr(4))
                                            : std::string_view { };
    }

    /// The side of the icon a UML kind draws in its top right corner (a component's, an
    /// artifact's), and how far in from the corner's two sides it and the other corner marks (a
    /// model's triangle) sit.
    constexpr double kCornerMark = 16;
    constexpr double kCornerMarkInset = 6;
    /// The room a corner icon takes beside a header's text: the icon, and its inset on each side.
    constexpr double kCornerMarkRoom = kCornerMark + 2 * kCornerMarkInset;
    /// How far in from its left side a UML container's title starts (uml_container_node): in a
    /// folder's tab and elsewhere, before text_block's own inset.
    constexpr double kFolderTitleIndent = 8;
    constexpr double kUmlTitleIndent = 10;

    /// The box a container drawn as a dashed boundary shows a miniature of its own shape in, in
    /// its top right corner as far in as a component's icon, so that a database still reads as one
    /// once it holds others. It starts this far right of the boundary's title.
    constexpr double kMiniatureWidth = 22, kMiniatureHeight = 14, kMiniatureGap = 8;
    /// Where a boundary's title starts, from its left side, and the depth of the header row it
    /// is drawn in (boundary).
    constexpr double kBoundaryTitleIndent = 10, kBoundaryHeader = 22;
    /// The room a miniature takes beside a boundary's title: the gap before it, the miniature, and
    /// its inset from the right side.
    constexpr double kMiniatureRoom = kMiniatureGap + kMiniatureWidth + kCornerMarkInset;

    /// Whether a container of the base shape `base` drawn as a dashed boundary shows a miniature
    /// of it: not a plain box, which the boundary is already, unless it draws compartments (a UML
    /// class), and not the shapes that frame, annotate or stand in for others. (A kind with a
    /// drawing of its own shows that in the boundary's top left corner instead.)
    bool shows_miniature(std::string_view base, bool compartments)
    {
        static constexpr auto kNone = std::to_array<std::string_view>(
            { "text", "image", "invisible", "frame", "lifeline", "port", "swimlane", "looplimit",
                "table", "row", "category", "arc", "bar", "person", "actor", "pushpin" });
        if (std::ranges::find(kNone, base) != kNone.end()) {
            return false;
        }
        return compartments || (base != "rect" && base != "rounded");
    }

    /// The miniature of a container's shape (shows_miniature) in the `kMiniatureWidth` by
    /// `kMiniatureHeight` box at `at`, in its paint `p` with a thin solid outline: the shape alone,
    /// with the line under a name compartment when it draws compartments.
    std::string miniature_svg(const std::string& base, bool compartments, Point at, Paint p)
    {
        p.stroke_width = 1;
        p.dashed = false;
        const Box b { at.x, at.y, kMiniatureWidth, kMiniatureHeight };
        std::string out = shape_svg(base, b, p.attrs(), false, ShapeParams { });
        if (compartments) {
            const double y = b.y + b.height * 0.45;
            out += "<path d=\"M" + num(b.x) + "," + num(y) + " H" + num(b.x + b.width)
                + "\" stroke=\"" + p.stroke + "\" stroke-width=\"1\"/>";
        }
        return "<g class=\"dd-miniature\" pointer-events=\"none\">" + out + "</g>";
    }

    /// The UML kinds that hold other elements in a drawing of their own (a package's folder, an
    /// activity's rounded box) rather than in a plain dashed boundary.
    bool uml_container(std::string_view notation)
    {
        static constexpr auto kContainers
            = std::to_array<std::string_view>({ "uml:package", "uml:model", "uml:profile",
                "uml:component", "uml:node", "uml:device", "uml:executionenvironment", "uml:state",
                "uml:region", "uml:activity", "uml:interruptible", "uml:structured",
                "uml:expansionregion", "uml:collaboration", "uml:part", "uml:artifact" });
        return std::ranges::find(kContainers, notation) != kContainers.end();
    }

    /// How an element that holds others is drawn: the one place that says so, for the scene
    /// (SceneBuilder::draw_container), the layout's room for it (Measure::container) and what its
    /// `bodyFill` colours (takes_body_fill). A table that draws its rows is told apart before it.
    enum class ContainerDrawing : std::uint8_t {
        Frame, ///< a `frame`
        LoopLimits, ///< a loop's limits over and under its body
        Styled, ///< a look of its own (an import's), a lifeline or a swimlane
        Uml, ///< a UML kind's container drawing (uml_container_node)
        KindOutline, ///< an octagon or a folder one of its kinds gives it
        Compartments, ///< its name and compartments in a frame (NodePainter::class_box)
        Boundary, ///< a dashed boundary, with its shape in miniature or its kind's icon
    };

    /// `base` is the base shape `e` is drawn with, its library kind's when it has none of its own.
    ContainerDrawing container_drawing(const Element& e, const KindArt* kind,
        const std::vector<KindDef>& declared_kinds, std::string_view base)
    {
        if (base == "frame") {
            return ContainerDrawing::Frame;
        }
        if (base == "looplimit") {
            return ContainerDrawing::LoopLimits;
        }
        if (e.style || base == "lifeline" || base == "swimlane") {
            return ContainerDrawing::Styled;
        }
        if (uml_container(notation_of(e, kind))) {
            return ContainerDrawing::Uml;
        }
        // A kind drawn as one of these outlines keeps it round its children, with its name at the
        // top (a CMMN stage's cut corners) or in its tab (a CMMN case plan model's), whether a
        // library's kind or a document's. A shape a style block or the element itself gives draws
        // the boundary, as any other shape does on a container.
        if ((base == "octagon" || base == "folder") && kind_gives_shape(declared_kinds, e, kind)) {
            return ContainerDrawing::KindOutline;
        }
        return e.compartments.empty() || base == "table" ? ContainerDrawing::Boundary
                                                         : ContainerDrawing::Compartments;
    }

    /// Whether a UML container shows its compartments under its name: not as a table, whose place
    /// under its name is its rows'.
    bool uml_container_lists(const Element& e, std::string_view base)
    {
        return !e.compartments.empty() && base != "table";
    }

    /// The marks a UML kind's notation draws over its outline in `ink`: the H of a history state, a
    /// component's icon, a call behavior action's rake. `surface` fills the parts of a mark that
    /// are hollow. Empty for the kinds whose outline says it all.
    std::string uml_marks(std::string_view notation, const Box& b, const std::string& ink,
        const std::string& surface, const Theme& t)
    {
        const double x = b.x, y = b.y, w = b.width, h = b.height;
        auto stroke = [&](const std::string& d, double width = 1.25) {
            return "<path d=\"" + d + "\" fill=\"none\" stroke=\"" + ink + "\" stroke-width=\""
                + num(width) + "\"/>";
        };
        auto cross = [&](double inset) {
            // A cross from corner to corner of the circle's square, `inset` in from the box.
            const double r = std::min(w, h) / 2, cx = x + w / 2, cy = y + h / 2,
                         d = (r - inset) * std::numbers::sqrt2 / 2;
            return stroke("M" + num(cx - d) + "," + num(cy - d) + " L" + num(cx + d) + ","
                + num(cy + d) + " M" + num(cx + d) + "," + num(cy - d) + " L" + num(cx - d) + ","
                + num(cy + d));
        };
        if (notation == "uml:shallowhistory" || notation == "uml:deephistory") {
            TextOpts o;
            o.weight = "600";
            const double size = std::max(6.0, std::min(w, h) * 0.5);
            return text(notation == "uml:deephistory" ? "H*" : "H", { x + w / 2, y + h / 2 }, ink,
                size, t, o);
        }
        if (notation == "uml:exitpoint" || notation == "uml:flowfinal") {
            return cross(0);
        }
        if (notation == "uml:component" || notation == "uml:artifact") {
            // An icon in the top right corner: a component's box with two tabs, or an artifact's
            // page.
            const double s = std::min({ kCornerMark, w / 4, h / 3 });
            if (s < 6) {
                return "";
            }
            const double ix = x + w - s - kCornerMarkInset, iy = y + kCornerMarkInset;
            if (notation == "uml:artifact") {
                const double f = s * 0.3, iw = s * 0.75;
                return stroke("M" + num(ix) + "," + num(iy) + " H" + num(ix + iw - f) + " L"
                        + num(ix + iw) + "," + num(iy + f) + " V" + num(iy + s) + " H" + num(ix)
                        + " Z M" + num(ix + iw - f) + "," + num(iy) + " V" + num(iy + f) + " H"
                        + num(ix + iw),
                    1);
            }
            const double tw = s * 0.4, th = s * 0.2;
            auto tab = [&](double ty) {
                return "<rect x=\"" + num(ix - tw / 2) + "\" y=\"" + num(ty) + "\" width=\""
                    + num(tw) + "\" height=\"" + num(th) + "\" fill=\"" + surface + "\" stroke=\""
                    + ink + "\" stroke-width=\"1\"/>";
            };
            return "<rect x=\"" + num(ix) + "\" y=\"" + num(iy) + "\" width=\"" + num(s)
                + "\" height=\"" + num(s * 0.85) + "\" fill=\"" + surface + "\" stroke=\"" + ink
                + "\" stroke-width=\"1\"/>" + tab(iy + s * 0.15) + tab(iy + s * 0.5);
        }
        if (notation == "uml:model") {
            // A small triangle in the body's top right corner, as far in as a component's icon.
            const double s = std::min({ 12.0, w / 4, h / 3 });
            if (s < 4) {
                return "";
            }
            const double ix = x + w - s - kCornerMarkInset, iy = y + kCornerMarkInset;
            return stroke("M" + num(ix + s / 2) + "," + num(iy) + " L" + num(ix + s) + ","
                + num(iy + s * 0.87) + " H" + num(ix) + " Z");
        }
        if (notation == "uml:callbehavior") {
            // The rake: a fork with three tines in the bottom right corner.
            const double s = std::min({ 14.0, w / 5, h / 2.5 });
            if (s < 5) {
                return "";
            }
            const double ix = x + w - s - 8, iy = y + h - s - 6, m = ix + s / 2;
            return stroke("M" + num(m) + "," + num(iy) + " V" + num(iy + s) + " M" + num(ix) + ","
                + num(iy + s) + " V" + num(iy + s / 2) + " H" + num(ix + s) + " V" + num(iy + s));
        }
        if (notation == "uml:expansionnode") {
            // A strip of three boxes.
            return stroke("M" + num(x + w / 3) + "," + num(y) + " V" + num(y + h) + " M"
                + num(x + 2 * w / 3) + "," + num(y) + " V" + num(y + h));
        }
        if (notation == "uml:outputpin") {
            // A small arrow pointing out of the pin.
            return stroke("M" + num(x + w * 0.25) + "," + num(y + h / 2) + " H" + num(x + w * 0.75)
                    + " M" + num(x + w * 0.55) + "," + num(y + h * 0.3) + " L" + num(x + w * 0.75)
                    + "," + num(y + h / 2) + " L" + num(x + w * 0.55) + "," + num(y + h * 0.7),
                1);
        }
        return "";
    }

    /// The outline of the UML kinds whose notation is not a base shape, in `paint`; empty for the
    /// others, which draw their base shape.
    std::string uml_outline(
        std::string_view notation, const Box& b, const std::string& paint, const std::string& ink)
    {
        const double x = b.x, y = b.y, w = b.width, h = b.height;
        auto poly = [&](std::initializer_list<std::pair<double, double>> pts) {
            return polygon_svg(pts, paint);
        };
        if (notation == "uml:sendsignal") {
            const double d = std::min(w * 0.25, h / 2);
            return poly({ { x, y }, { x + w - d, y }, { x + w, y + h / 2 }, { x + w - d, y + h },
                { x, y + h } });
        }
        if (notation == "uml:acceptevent") {
            const double d = std::min(w * 0.25, h / 2);
            return poly(
                { { x, y }, { x + w, y }, { x + w, y + h }, { x, y + h }, { x + d, y + h / 2 } });
        }
        if (notation == "uml:accepttime") {
            return poly({ { x, y }, { x + w, y }, { x, y + h }, { x + w, y + h } });
        }
        if (notation == "uml:terminate") {
            // A cross, with an unpainted box under it so the whole of it takes clicks on the web
            // canvas.
            return "<rect x=\"" + num(x) + "\" y=\"" + num(y) + "\" width=\"" + num(w)
                + "\" height=\"" + num(h)
                + "\" fill=\"none\" stroke=\"none\" pointer-events=\"all\"/><path d=\"M" + num(x)
                + "," + num(y) + " L" + num(x + w) + "," + num(y + h) + " M" + num(x + w) + ","
                + num(y) + " L" + num(x) + "," + num(y + h) + "\" fill=\"none\" stroke=\"" + ink
                + "\" stroke-width=\"2\"/>";
        }
        return "";
    }

    /// One compartment of a box as drawn: its heading, if its kind gives one, and its lines.
    struct Section {
        std::string_view title;
        std::span<const std::string> lines;
        bool keep_empty = false;

        /// Whether the section has a title line.
        [[nodiscard]] bool titled() const;
        /// Its height: the title line, then one line per row (one when empty and kept), and room.
        [[nodiscard]] double height() const;
    };

    /// A compartment box's text. The lines are the element's own, and the headings its kind's: both
    /// outlive the content.
    struct ClassContent {
        const std::string& title;
        std::optional<std::string> stereotype;
        /// Under the name, in the kind's order, then the element's other compartments as written.
        std::vector<Section> sections;
        /// The lines drawn in a dashed box over the top right corner (a template's parameters).
        std::span<const std::string> corner;

        /// The name's compartment: its stereotype line and name, under the template's parameters'
        /// box when there is one.
        [[nodiscard]] double head_height() const;
        /// The whole box's height: its head and every section.
        [[nodiscard]] double height() const;
        /// The height of the sections, without the head.
        [[nodiscard]] double sections_height() const;
        /// The width the sections' lines and headings need, with their insets.
        [[nodiscard]] double sections_width(const Theme& t) const;
        /// The size of the box that holds the head and every section (NodePainter::class_box).
        [[nodiscard]] Size box_size(const Theme& t) const;
        /// The height of the dashed box of a template's parameters, 0 without any.
        [[nodiscard]] double corner_height() const;
        /// The size of that box.
        [[nodiscard]] Size corner_size(const Theme& t) const;
        /// The least width of a box with that one over its corner, 0 without any.
        [[nodiscard]] double corner_room(const Theme& t) const;
    };

    /// `notation` is the element's, from notation_of, and `stereotype` its kind's, from the library
    /// (a data type's «dataType»).
    ClassContent class_content(const Element& e, const KindArt* kind, std::string_view notation,
        const std::optional<std::string>& stereotype)
    {
        // A box of another kind (one with compartments) draws its classifiers as a class does.
        ClassContent c { e.name,
            is_uml(notation) ? uml_keyword_line(e, notation, stereotype)
                             : classifier_line(e.classifiers, kOpenQuote, kCloseQuote),
            { }, { } };
        static const std::vector<std::string> kNone;
        // The element's compartments by name, to find each once however many there are.
        struct Own {
            const Compartment* compartment;
            bool drawn = false;
        };
        std::vector<Own> owns;
        owns.reserve(e.compartments.size());
        for (const auto& own : e.compartments) {
            owns.push_back({ &own });
        }
        auto name_of = [](const Own& own) -> std::string_view { return own.compartment->name; };
        std::ranges::sort(owns, { }, name_of);
        auto find_own = [&](std::string_view name) -> Own* {
            const auto it = std::ranges::lower_bound(owns, name, { }, name_of);
            return it != owns.end() && name_of(*it) == name ? &*it : nullptr;
        };
        const std::vector<DrawnCompartment> declared = element_compartments(e, kind);
        c.sections.reserve(declared.size() + e.compartments.size());
        for (const auto& k : declared) {
            Own* own = find_own(k.name);
            if (own) {
                own->drawn = true;
            }
            const std::vector<std::string>& lines = own ? own->compartment->lines : kNone;
            if (k.corner) {
                if (own) {
                    c.corner = lines;
                }
            } else if (own || k.keep_empty) {
                c.sections.push_back({ k.title, lines, k.keep_empty });
            }
        }
        // Those its kinds do not have, or only name.
        for (const auto& own : e.compartments) {
            if (!find_own(own.name)->drawn) {
                c.sections.push_back({ { }, own.lines, false });
            }
        }
        return c;
    }

    constexpr double kLine = 16;
    /// What the keyword line («dataType») adds to the height of a compartment box's name.
    constexpr double kClassKeywordLine = 12;

    bool Section::titled() const { return !title.empty(); }

    double Section::height() const
    {
        const double rows
            = static_cast<double>(std::max<std::size_t>(keep_empty ? 1 : 0, lines.size()));
        return (titled() ? kLine : 0) + rows * kLine + 8;
    }

    double ClassContent::head_height() const
    {
        return 28 + (stereotype ? kClassKeywordLine : 0) + corner_height();
    }

    double ClassContent::corner_height() const
    {
        return corner.empty() ? 0 : static_cast<double>(corner.size()) * kLine + 8;
    }

    double ClassContent::sections_height() const
    {
        double total = 0;
        for (const auto& s : sections) {
            total += s.height();
        }
        return total;
    }

    double ClassContent::height() const { return head_height() + sections_height(); }

    /// What a compartment box keeps beside its widest line, both sides together.
    constexpr double kClassInsets = 24;

    double ClassContent::sections_width(const Theme& t) const
    {
        double widest = 0;
        for (const auto& section : sections) {
            if (section.titled()) {
                widest = std::max(widest, text_width(section.title, t.small_font_size));
            }
            for (const auto& l : section.lines) {
                widest = std::max(widest, text_width(l, t.font_size));
            }
        }
        return widest + kClassInsets;
    }

    Size ClassContent::box_size(const Theme& t) const
    {
        double head = text_width(title, t.font_size, Face::InterSemiBold);
        if (stereotype) {
            head = std::max(head, text_width(*stereotype, t.font_size));
        }
        const double width
            = std::max(100.0, std::ceil(std::max(head + kClassInsets, sections_width(t))));
        return { std::max(width, corner_room(t)), height() };
    }

    Size ClassContent::corner_size(const Theme& t) const
    {
        double widest = 0;
        for (const auto& l : corner) {
            widest = std::max(widest, text_width(l, t.small_font_size + 1));
        }
        return { std::ceil(widest + 16), corner_height() };
    }

    double ClassContent::corner_room(const Theme& t) const
    {
        return corner.empty() ? 0 : corner_size(t).width + 40;
    }

    /// No children's boxes to ask for: a header with nothing placed in it.
    struct NoKids {
        /// Always empty.
        std::span<const Box> operator()() const { return { }; }
    };

    /// Draws one element as the scene styles it: `rules` is what the view's style rules say of it,
    /// and `palette` its theme's paint for its kind. Each member draws one way of showing it, in
    /// the box it is given.
    struct NodePainter {
        const Element& e;
        const Theme& t;
        const Style& rules;
        const NodeStyle& palette;

        /// The element's paint: its style over the rules and the palette (element_paint).
        [[nodiscard]] Paint paint() const { return element_paint(e, t, rules, &palette); }
        [[nodiscard]] std::string class_box(const KindArt* kind, const Box& b,
            std::string_view notation, const std::optional<std::string>& stereotype, const Paint& p,
            bool holds = false) const;
        [[nodiscard]] std::string corner_svg(
            const ClassContent& c, const Box& b, const Paint& p, double radius) const;
        [[nodiscard]] std::string sections_svg(std::span<const Section> sections, const Box& b,
            double y, const Paint& p, bool headed = false) const;
        [[nodiscard]] std::string table_box(const Box& b) const;
        [[nodiscard]] std::string table_row(const KindArt* kind, double column, const Box& b) const;
        [[nodiscard]] std::string library_node(const Box& b, const ShapeArt& art) const;
        template <class Kids = NoKids>
        [[nodiscard]] std::string styled_container(const Box& b,
            std::optional<bool> side_header = std::nullopt, const Kids& kids = { }) const;
        [[nodiscard]] std::string uml_container_node(std::string_view notation, const KindArt* kind,
            const std::string& base, const Box& b, const std::optional<std::string>& keyword) const;
    };

    /// The line across `b` at `y` that parts two compartments.
    std::string rule_svg(const Box& b, double y, const Paint& p)
    {
        return "<path d=\"M" + num(b.x) + "," + num(y) + " H" + num(b.x + b.width) + "\" stroke=\""
            + p.stroke + "\" stroke-width=\"1\"/>";
    }

    /// Compartments one under the other from `y` in `b`, each under a line: its heading centred,
    /// then its lines. Under a header `headed` by a line already, the first draws none.
    std::string NodePainter::sections_svg(std::span<const Section> sections, const Box& b, double y,
        const Paint& p, bool headed) const
    {
        TextOpts start;
        start.anchor = "start";
        std::string out;
        for (const auto& s : sections) {
            if (!headed) {
                out += rule_svg(b, y, p);
            }
            headed = false;
            double first = y + 12;
            if (s.titled()) {
                TextOpts heading;
                heading.italic = true;
                out += text(std::string(s.title), { b.x + b.width / 2, first }, p.text,
                    t.small_font_size, t, heading);
                first += kLine;
            }
            for (std::size_t i = 0; i < s.lines.size(); ++i) {
                out += text(s.lines[i], { b.x + 8, first + static_cast<double>(i) * kLine }, p.text,
                    t.small_font_size + 1, t, start);
            }
            y += s.height();
        }
        return out;
    }

    /// An object's name is underlined, a class's is not. A kind drawn as a rounded box keeps its
    /// corners (a UML state). `notation` and `stereotype` are as for class_content. An element that
    /// `holds` others fills only its name and compartments: its children are under them, in a body
    /// filled by `bodyFill` alone, so that nothing behind the frame is hidden.
    std::string NodePainter::class_box(const KindArt* kind, const Box& b, std::string_view notation,
        const std::optional<std::string>& stereotype, const Paint& p, bool holds) const
    {
        const bool object = notation == "uml:object";
        ClassContent c = class_content(e, kind, notation, stereotype);
        const bool rounded = base_shape(e.shape ? e.shape
                                     : kind     ? kind->outline
                                                : std::nullopt,
                                 e.kind)
            == "rounded";
        auto rect = [&](const std::string& paint) {
            return "<rect x=\"" + num(b.x) + "\" y=\"" + num(b.y) + "\" width=\"" + num(b.width)
                + "\" height=\"" + num(b.height) + "\"" + (rounded ? " rx=\"10\"" : "") + " "
                + paint + "/>";
        };
        const std::string attrs = p.attrs();
        std::string out;
        if (holds) {
            const double h = std::min(c.height(), b.height);
            const double r = rounded ? std::min(10.0, h) : 0;
            out = rect(replace_fill(attrs,
                      "fill=\"" + (p.shape.body_fill.empty() ? "none" : p.shape.body_fill) + "\""))
                + "<path d=\"M" + num(b.x) + "," + num(b.y + h) + " V" + num(b.y + r) + " Q"
                + num(b.x) + "," + num(b.y) + " " + num(b.x + r) + "," + num(b.y) + " H"
                + num(b.x + b.width - r) + " Q" + num(b.x + b.width) + "," + num(b.y) + " "
                + num(b.x + b.width) + "," + num(b.y + r) + " V" + num(b.y + h) + " Z\" " + attrs
                + "/>";
        } else {
            out = rect(attrs);
        }
        double cx = b.x + b.width / 2;
        const double head = c.head_height();
        if (c.stereotype) {
            TextOpts o;
            o.italic = true;
            out += text(*c.stereotype, { cx, b.y + head - 28 }, p.text, t.small_font_size, t, o);
        }
        TextOpts title;
        title.weight = "600";
        const std::string st = c.stereotype.value_or("");
        title.italic
            = st.find("abstract") != std::string::npos || st.find("interface") != std::string::npos;
        title.underline = object;
        out += text(c.title, { cx, b.y + head - 13 }, p.text, t.font_size, t, title);
        out += sections_svg(c.sections, b, b.y + head, p);
        // A component's icon goes in the corner of what is left under the template's parameters.
        const double under = c.corner_height();
        const Box marked { b.x, b.y + under, b.width, b.height - under };
        return out + corner_svg(c, b, p, rounded ? 10 : 0)
            + uml_marks(notation, marked, p.stroke, p.fill, t);
    }

    /// The lines of the compartment in the corner, in a dashed box in the top right corner of `b`,
    /// as UML draws a template's parameters: inside it, so that the scene's bounds, clipping and
    /// hit-testing hold it. `radius` rounds the corner it shares with `b`. Nothing without lines.
    std::string NodePainter::corner_svg(
        const ClassContent& c, const Box& b, const Paint& p, double radius) const
    {
        if (c.corner.empty() || b.width <= 0 || b.height <= 0) {
            return "";
        }
        const Size whole = c.corner_size(t);
        const Size size { std::min(whole.width, b.width), std::min(whole.height, b.height) };
        const double right = b.x + b.width, x = right - size.width, top = b.y;
        const std::string paint
            = "\" fill=\"" + p.fill + "\" stroke=\"" + p.stroke + "\" stroke-dasharray=\"4 3\"/>";
        std::string out;
        if (radius > 0) {
            const double r = std::min({ radius, size.width, size.height });
            out = "<path d=\"M" + num(x) + "," + num(top) + " H" + num(right - r) + " Q"
                + num(right) + "," + num(top) + " " + num(right) + "," + num(top + r) + " V"
                + num(top + size.height) + " H" + num(x) + " Z" + paint;
        } else {
            out = "<rect x=\"" + num(x) + "\" y=\"" + num(top) + "\" width=\"" + num(size.width)
                + "\" height=\"" + num(size.height) + paint;
        }
        TextOpts start;
        start.anchor = "start";
        for (std::size_t i = 0; i < c.corner.size(); ++i) {
            out += text(c.corner[i], { x + 8, top + 12 + static_cast<double>(i) * kLine }, p.text,
                t.small_font_size + 1, t, start);
        }
        return out;
    }

    // ── Tables ──

    /// What a row shows for its facts in its marks column: `PK,FK`, each mark once.
    struct RowMarks {
        std::string text;

        /// The width of a row's marks column: none when its kind marks nothing, else room for every
        /// mark its kind draws at once (`PK,FK`) or for this row's, whichever is wider. Its table
        /// draws all its rows with the widest of them (render_scene), so their names line up.
        [[nodiscard]] double mark_column(const KindArt* kind, double font_size) const;
    };

    /// The marks of an element's facts by its kind, or none without a library kind.
    RowMarks row_marks(const Element& e, const KindArt* kind)
    {
        return kind ? RowMarks { marks_text(e.facts, kind->marks) } : RowMarks { };
    }

    constexpr double kMarkColumn = 34;

    double RowMarks::mark_column(const KindArt* kind, double font_size) const
    {
        if (!kind || kind->marks.empty()) {
            return 0;
        }
        std::vector<std::string_view> texts;
        std::string all;
        for (const auto& mark : kind->marks) {
            if (mark.text.empty()
                || std::find(texts.begin(), texts.end(), mark.text) != texts.end()) {
                continue;
            }
            texts.push_back(mark.text);
            if (!all.empty()) {
                all += ',';
            }
            all += mark.text;
        }
        return std::ceil(
            std::max({ kMarkColumn, text_width(all, font_size, Face::InterSemiBold) + 12,
                text_width(text, font_size, Face::InterSemiBold) + 12 }));
    }

    /// The size a row asks of its table: its marks, its name and its classifiers on one line.
    Size row_size(const Element& e, const KindArt* kind, const Theme& t)
    {
        const RowMarks marks = row_marks(e, kind);
        double width = marks.mark_column(kind, t.small_font_size)
            + text_width(e.name, t.small_font_size + 1) + 16;
        if (auto types = classifier_line(e.classifiers, "", "")) {
            width += text_width(*types, t.small_font_size) + 16;
        }
        return { std::max(80.0, std::ceil(width)), kRowHeight };
    }

    /// A table's box: its name in a header, a line under it; its rows draw themselves (table_row).
    std::string NodePainter::table_box(const Box& b) const
    {
        Paint p = paint();
        std::string out = shape_svg("rect", b, p.attrs(), p.rounded, p.shape);
        const double head = std::min(kTableHeader, b.height);
        TextOpts title;
        title.weight = "600";
        title.italic = p.italic;
        out += text(
            e.name, { b.x + b.width / 2, b.y + head / 2 + 4 }, p.text, p.font_size, t, title);
        out += "<path d=\"M" + num(b.x) + "," + num(b.y + head) + " H" + num(b.x + b.width)
            + "\" stroke=\"" + p.stroke + "\" stroke-width=\"1\"/>";
        return out;
    }

    /// A row of a table: its marks, its name (underlined for a key) and its classifiers on the
    /// right.
    std::string NodePainter::table_row(const KindArt* kind, double column, const Box& b) const
    {
        Paint p = paint();
        const RowMarks marks = row_marks(e, kind);
        const double y = b.y + b.height / 2 + 4;
        // A clear box, so the row takes clicks.
        std::string out = "<rect x=\"" + num(b.x) + "\" y=\"" + num(b.y) + "\" width=\""
            + num(b.width) + "\" height=\"" + num(b.height) + "\" fill=\"transparent\"/>";
        TextOpts start;
        start.anchor = "start";
        if (!marks.text.empty()) {
            TextOpts mark = start;
            mark.weight = "600";
            out += text(marks.text, { b.x + 6, y }, p.text, t.small_font_size, t, mark);
        }
        TextOpts name = start;
        name.underline = p.underline;
        name.italic = p.italic;
        name.weight = "400";
        out += text(e.name, { b.x + column + 8, y }, p.text, t.small_font_size + 1, t, name);
        if (auto types = classifier_line(e.classifiers, "", "")) {
            TextOpts end;
            end.anchor = "end";
            end.italic = true;
            out += text(*types, { b.x + b.width - 8, y }, p.text, t.small_font_size, t, end);
        }
        return out;
    }

    // ── Library drawings ──

    /// The body of a library's drawing with the colours it lets change replaced by those of the
    /// element's style.
    std::string recolor(const ShapeArt& art, const std::optional<Style>& style)
    {
        std::string body = art.body.value_or("");
        auto swap = [&](const std::vector<std::string>& from, const std::string* to) {
            if (from.empty() || !to || to->empty() || *to == "default" || !is_plain_paint(*to)) {
                return;
            }
            for (const auto& c : from) {
                body = replace_all(body, "\"" + c + "\"", "\"" + escape_xml(*to) + "\"");
            }
        };
        auto pick = [&](std::string_view a, std::string_view b) {
            const std::string* v = style_value(style, a);
            return v ? v : style_value(style, b);
        };
        swap(art.fill_colors, pick("fill", "fillColor"));
        swap(art.stroke_colors, pick("stroke", "strokeColor"));
        return body;
    }

    /// Where a style puts the label outside the shape (draw.io's labelPosition /
    /// verticalLabelPosition); actors, interface lollipops and push pins default to below.
    struct LabelPlacement {
        bool below = false;
        bool above = false;
        std::string side; // "left", "right" or empty
        /// Whether the label is anywhere but inside the shape.
        [[nodiscard]] bool outside() const { return below || above || !side.empty(); }
    };

    /// Where the label goes, by the values of `verticalLabelPosition` (`vlp`) and `labelPosition`
    /// (`lp`) and by the shape.
    LabelPlacement label_placement(
        std::string_view vlp, std::string_view lp, std::string_view shape)
    {
        LabelPlacement out;
        out.below = vlp == "bottom"
            || ((shape == "actor" || shape == "interface" || shape == "pushpin") && vlp.empty());
        out.above = vlp == "top";
        if (lp == "left" || lp == "right") {
            out.side = lp;
        }
        return out;
    }

    /// Where the element's style, over `rules` (its style blocks or its kind's look), puts its
    /// label.
    LabelPlacement label_placement(
        const Element& e, std::string_view shape, const Style& rules = no_rules())
    {
        const Look st { e.style, rules };
        const std::string* vlp = st.get("verticalLabelPosition");
        const std::string* lp = st.get("labelPosition");
        return label_placement(vlp ? std::string_view(*vlp) : std::string_view { },
            lp ? std::string_view(*lp) : std::string_view { }, shape);
    }

    /// Where a paint, which read the element's style over its rules, puts the label.
    LabelPlacement label_placement(const Paint& p, std::string_view shape)
    {
        return label_placement(p.vertical_label_position, p.label_position, shape);
    }

    // A person is a stick figure with its name (and technology) underneath, both inside its box.
    // Measure sizes the box for the figure's natural height plus the label.
    constexpr double kPersonFigureHeight = 56;
    // A port is a small square across its owner's edge.
    constexpr double kPortSize = 14;
    /// A category set's circle (category_node).
    constexpr double kCategoryDiameter = 30;
    /// Between a category set's circle and its name, which is drawn beside it, outside its box.
    constexpr double kCategoryNameGap = 6;

    /// What is written under a person's figure: the name, the technology and the description,
    /// wrapped to the width.
    std::vector<Line> person_lines(
        const Element& e, double width, double font_size, bool bold, const Theme& t)
    {
        auto lines
            = lines_of(wrap_text(e.name, std::max(20.0, width - 10), font_size, face_of(bold)),
                font_size, bold);
        if (auto tech = tech_line(e)) {
            lines.push_back({ *tech, t.small_font_size, false });
        }
        append_description(lines, e, std::max(20.0, width - 10), t);
        return lines;
    }

    /// The label's height as text_block lays it out from the top (4 px inset each side).
    double person_label_height(const std::vector<Line>& lines) { return 8 + lines_height(lines); }

    /// The figure fills the top of the box down to the label. When the box is too short for both,
    /// it keeps half the box, or its natural height when that is less, and the label runs past the
    /// bottom.
    std::string person_node(const Element& e, const Box& b, const Paint& p, const Theme& t)
    {
        auto lines = person_lines(e, b.width, p.font_size, p.bold, t);
        double figure_h = std::max(
            b.height - person_label_height(lines), std::min(b.height / 2, kPersonFigureHeight));
        Paint label = p;
        // The label sits on the canvas, not on a fill (Paint::canvas_text). A theme's fontColor for
        // a person is the text on a filled person's shape.
        if (!p.canvas_text.empty()) {
            label.text = p.canvas_text;
        }
        label.align = "center";
        label.vertical_align = "top";
        // An invisible box keeps the whole element, label included, clickable on the web canvas.
        return "<rect x=\"" + num(b.x) + "\" y=\"" + num(b.y) + "\" width=\"" + num(b.width)
            + "\" height=\"" + num(b.height)
            + "\" fill=\"none\" stroke=\"none\" pointer-events=\"all\"/>"
            + shape_svg("person", Box { b.x, b.y, b.width, figure_h }, p.attrs())
            + text_block(
                lines, Box { b.x, b.y + figure_h, b.width, b.height - figure_h }, label, t);
    }

    /// The label inside a node: the keyword line, if any, then the name, technology and (unless
    /// `description` is false) description.
    std::string node_label(const Element& e, const Box& b, const Paint& p, const Theme& t,
        const std::string& shape, bool description = true,
        const std::optional<std::string>& keyword = std::nullopt);

    /// A library drawing's viewBox: its own, else its size's (48 × 48 without one).
    std::string art_view_box(const ShapeArt& art)
    {
        return art.view_box.value_or("0 0 " + js_number_string(art.width.value_or(48)) + " "
            + js_number_string(art.height.value_or(48)));
    }

    /// Draws a node by its library's drawing, scaled into the box, with the name in it, over it or
    /// below it.
    std::string NodePainter::library_node(const Box& b, const ShapeArt& art) const
    {
        const std::string view_box_of = art_view_box(art);
        if (e.style) {
            const std::string* tile_color = style_value(e.style, "iconBackground");
            bool tile_on = tile_color && !tile_color->empty() && is_plain_paint(*tile_color);
            double inset = tile_on ? std::min(b.width, b.height) * 0.15 : 0;
            std::string tile = tile_on ? "<rect x=\"" + num(b.x) + "\" y=\"" + num(b.y)
                    + "\" width=\"" + num(b.width) + "\" height=\"" + num(b.height) + "\" fill=\""
                    + escape_xml(*tile_color) + "\"/>"
                                       : "";
            const std::string* aspect_style = style_value(e.style, "aspect");
            std::string aspect
                = (aspect_style && *aspect_style == "fixed") || tile_on ? "xMidYMid meet" : "none";
            return tile + "<svg x=\"" + num(b.x + inset) + "\" y=\"" + num(b.y + inset)
                + "\" width=\"" + num(b.width - 2 * inset) + "\" height=\""
                + num(b.height - 2 * inset) + "\" viewBox=\"" + escape_xml(view_box_of)
                + "\" preserveAspectRatio=\"" + aspect + "\" overflow=\"visible\">"
                + recolor(art, e.style) + "</svg>" +
                // The name sits over the drawing; a description there would cover it.
                node_label(e, b, paint(), t, "rect", false);
        }
        if (art.label_inside) {
            Paint p = paint();
            p.text = t.label_text;
            auto lines = lines_of(
                wrap_text(e.name, b.width - 12, p.font_size, p.label_face()), p.font_size, p.bold);
            Paint centred = p;
            centred.vertical_align = "middle";
            centred.align = "center";
            return "<svg x=\"" + num(b.x) + "\" y=\"" + num(b.y) + "\" width=\"" + num(b.width)
                + "\" height=\"" + num(b.height) + "\" viewBox=\"" + escape_xml(view_box_of)
                + "\" preserveAspectRatio=\"none\" overflow=\"visible\">"
                + art.body.value_or("undefined") + "</svg>" + text_block(lines, b, centred, t);
        }
        Size natural = icon_size(art);
        double line_h = paint().font_size * 1.25;
        // A box sized to the drawing alone gets the drawing filling it and the label underneath.
        bool outside = b.height < natural.height + 8 + line_h;
        double scale = outside ? std::min(b.width / natural.width, b.height / natural.height) : 1;
        Size icon { natural.width * scale, natural.height * scale };
        double x = b.x + (b.width - icon.width) / 2;
        double y = outside ? b.y + (b.height - icon.height) / 2 : b.y + 4;
        Paint p = paint();
        p.fill = "none";
        p.stroke = "none";
        p.vertical_align = "top";
        auto tech = tech_line(e);
        double wrap_width = outside ? std::max(b.width + 60, 100.0) : b.width - 8;
        auto lines = lines_of(
            wrap_text(e.name, wrap_width, p.font_size, p.label_face()), p.font_size, p.bold);
        if (tech) {
            lines.push_back({ *tech, t.small_font_size, false });
        }
        append_description(lines, e, wrap_width, t);
        Box label_box = outside
            ? Box { b.x + b.width / 2 - wrap_width / 2, b.y + b.height + 4, wrap_width,
                  lines_height(lines) }
            : Box { b.x, y + icon.height + 4, b.width, b.y + b.height - (y + icon.height + 4) };
        Paint label_paint = p;
        label_paint.text = color(canvas_text_of(rules), t.label_text);
        return "<rect x=\"" + num(b.x) + "\" y=\"" + num(b.y) + "\" width=\"" + num(b.width)
            + "\" height=\"" + num(b.height) + "\" fill=\"none\" stroke=\"none\"/>" + "<svg x=\""
            + num(x) + "\" y=\"" + num(y) + "\" width=\"" + num(icon.width) + "\" height=\""
            + num(icon.height) + "\" viewBox=\"" + escape_xml(view_box_of)
            + "\" preserveAspectRatio=\"xMidYMid meet\">" + art.body.value_or("undefined")
            + "</svg>" + text_block(lines, label_box, label_paint, t);
    }

    /// The facts a relationship states, for with_line_facts.
    FactLookup line_facts_of(const Relationship& r) { return lookup_in(r.facts); }

    /// A line's look with what BPMN draws from its facts, under its style blocks: an association's
    /// arrowheads by `towards`, a sequence flow's slash at its source when it is the `default`, and
    /// its small diamond there when it has a `condition` and leaves an activity (from a gateway the
    /// gateway says it). `kind` is the line's kind as its library names it, empty for a plain line;
    /// `source` the notation of the element it leaves, and `from_activity` whether that is a BPMN
    /// activity (a kind built on `bpmn:task` or `bpmn:subprocess`, a call activity or a
    /// choreography activity).
    Style with_line_facts(Style look, const Relationship& r, std::string_view kind,
        std::string_view source, bool from_activity)
    {
        const FactLookup facts = line_facts_of(r);
        if (kind == "bpmn:association") {
            // `<-[bpmn:association]->`, which warns to write the fact, is drawn as `towards both`.
            const std::optional<std::string> towards = r.bidirectional
                ? std::optional<std::string>("both")
                : facts ? facts("towards")
                        : std::nullopt;
            if (towards && (*towards == "target" || *towards == "both")) {
                look.set("endArrow", "open");
            }
            if (towards && *towards == "both") {
                look.set("startArrow", "open");
            }
            return look;
        }
        if (!facts || !kind.empty() || !source.starts_with("bpmn:")) {
            return look;
        }
        if (auto is_default = facts("default"); is_default && *is_default == "true") {
            look.set("startArrow", "dash");
            return look;
        }
        if (from_activity && facts("condition")) {
            look.set("startArrow", "diamond");
            look.set("startFill", "0");
        }
        return look;
    }

    /// What BPMN draws over a kind's drawing from its facts, which no part can: the participants'
    /// names in a choreography activity's bands, the bands of those that do not initiate shaded,
    /// and a multi-instance pool's three bars. Another notation's are C4's (c4_extras).
    std::string bpmn_extras(const Element& e, std::string_view notation, const Box& b,
        const ResolvedView& view, const Theme& t)
    {
        if (!notation.starts_with("bpmn:")) {
            return c4_extras(e, notation, b, t);
        }
        const FactLookup facts = facts_of(e);
        const std::string& ink = t.base.text;
        if (notation == "bpmn:pool") {
            if (!facts) {
                return { };
            }
            auto multiple = facts("multiple");
            if (!multiple || *multiple != "true") {
                return { };
            }
            const double x = b.x + b.width / 2, y = b.y + b.height - 16;
            return "<path d=\"M" + num(x - 4.5) + " " + num(y) + " V" + num(y + 11) + " M" + num(x)
                + " " + num(y) + " V" + num(y + 11) + " M" + num(x + 4.5) + " " + num(y) + " V"
                + num(y + 11) + "\" stroke=\"" + ink + "\" stroke-width=\"1.8\"/>";
        }
        if (notation != "bpmn:choreographytask" && notation != "bpmn:subchoreography"
            && notation != "bpmn:callchoreography") {
            return { };
        }
        std::vector<std::string> names;
        const Fact* participants = find_fact(e.facts, "party");
        if (!participants) {
            return { };
        }
        const std::vector<std::string>& ids = participants->values;
        const std::optional<std::string> initiator = facts ? facts("initiator") : std::nullopt;
        // Two bands, the first participant's at the top and the second's at the bottom.
        for (const auto& id : ids | std::views::take(2)) {
            auto other = std::ranges::find(view.elements, id, &Element::id);
            auto unshown = view.named_by_facts.find(id);
            names.emplace_back(other != view.elements.end() ? std::string_view(other->name)
                    : unshown != view.named_by_facts.end()  ? std::string_view(unshown->second)
                                                            : last_name(id));
        }
        if (names.empty()) {
            return { };
        }
        // The bands, in the drawing's 100 × 80 units: 1 to 18 at the top, 62 to 79 at the bottom.
        const double sx = b.width / 100, sy = b.height / 80;
        const double rx = 10 * sx, ry = 10 * sy;
        std::string out;
        for (std::size_t i = 0; i < names.size() && i < 2; ++i) {
            const bool top = i == 0;
            const double y0 = b.y + (top ? 1 : 62) * sy, y1 = b.y + (top ? 18 : 79) * sy;
            if (initiator && *initiator != ids[i]) {
                const double l = b.x + sx, r = b.x + b.width - sx;
                const std::string d = top ? "M" + num(l) + " " + num(y1) + " V" + num(y0 + ry)
                        + " A" + num(rx) + " " + num(ry) + " 0 0 1 " + num(l + rx) + " " + num(y0)
                        + " H" + num(r - rx) + " A" + num(rx) + " " + num(ry) + " 0 0 1 " + num(r)
                        + " " + num(y0 + ry) + " V" + num(y1) + " Z"
                                          : "M" + num(l) + " " + num(y0) + " V" + num(y1 - ry)
                        + " A" + num(rx) + " " + num(ry) + " 0 0 0 " + num(l + rx) + " " + num(y1)
                        + " H" + num(r - rx) + " A" + num(rx) + " " + num(ry) + " 0 0 0 " + num(r)
                        + " " + num(y1 - ry) + " V" + num(y0) + " Z";
                out += "<path d=\"" + d + "\" fill=\"" + ink
                    + "\" fill-opacity=\"0.15\" stroke=\"none\"/>";
            }
            out += "<text x=\"" + num(b.x + b.width / 2) + "\" y=\"" + num((y0 + y1) / 2)
                + "\" text-anchor=\"middle\" dominant-baseline=\"central\" font-family=\""
                + t.font_family + "\" font-size=\"" + num(t.small_font_size) + "\" fill=\"" + ink
                + "\">" + escape_xml(names[i]) + "</text>";
        }
        return out;
    }

    /// The name wrapped to `width`, each line in its own font style where lineFontStyles gives one
    /// per line of the name (an edited name with another number of lines takes the element's).
    std::vector<Line> name_lines(const Element& e, double width, const Paint& p)
    {
        if (!p.font_runs.empty()) {
            if (auto bits = font_run_bits(p.font_runs, e.name); !bits.empty()) {
                return wrap_styled_name(e.name, bits, width, p.font_size, p.bold, p.label_face());
            }
        }
        const Face face = p.label_face();
        if (p.line_font_styles.empty()) {
            return lines_of(wrap_text(e.name, width, p.font_size, face), p.font_size, p.bold);
        }
        const auto source = split(e.name, '\n');
        if (p.line_font_styles.size() != source.size()) {
            return lines_of(wrap_text(e.name, width, p.font_size, face), p.font_size, p.bold);
        }
        std::vector<Line> out;
        for (std::size_t i = 0; i < source.size(); ++i) {
            for (auto& part : wrap_text(source[i], width, p.font_size,
                     face_of((p.line_font_styles[i] & 1) != 0, p.drawio))) {
                out.push_back({ std::move(part), p.font_size, p.bold, p.line_font_styles[i] });
            }
        }
        return out;
    }

    /// The part of a node's box its label goes in: less the style's spacing and, with boundedLbl,
    /// the parts of the outline that are not its face (a cube's depth, a note's fold, a folder's
    /// tab).
    Box label_area(const Box& b, const Paint& p, std::string_view shape)
    {
        double top = std::max(0.0, p.spacing_top), left = std::max(0.0, p.spacing_left),
               right = std::max(0.0, p.spacing_right), bottom = std::max(0.0, p.spacing_bottom);
        const ShapeParams& sp = p.shape;
        if (p.bounded_label) {
            if (shape == "note" && sp.size) {
                top += std::min({ *sp.size, b.width, b.height });
            }
            if (shape == "cube" && drawio_cube(sp)) {
                const double depth = std::min({ sp.size.value_or(20.0), b.width, b.height });
                const CubeFlip flip = cube_flip(sp);
                (flip.x ? right : left) += depth;
                (flip.y ? bottom : top) += depth;
            }
            if (shape == "folder" && (sp.tab_width || sp.tab_height)) {
                top += folder_tab(b, sp).height;
            }
        }
        // A flowchart triangle's label sits in its wide half, clear of the point and of offline
        // storage's bar.
        if (shape == "merge" || shape == "offline") {
            bottom += b.height * 0.4;
        }
        if (shape == "extract") {
            top += b.height * 0.4;
        }
        return { b.x + left, b.y + top, std::max(0.0, b.width - left - right),
            std::max(0.0, b.height - top - bottom) };
    }

    /// Where a port's name goes: outside its owner and beside the port, clear of the lines that
    /// come straight in. Above it on the west and east sides, to its right on the north and south
    /// sides, or across from where its first line turns (`turn`, from port_turns). With `labelAt
    /// inside` it goes inside the owner instead, next to the port and level with it, where no line
    /// comes in.
    struct PortLabel {
        std::vector<Line> lines;
        Box at; // the block text_block fills
        Box ink; // the part the text covers, for the drawing's frame
        bool right = false, below = false;
        bool centre = false, middle = false; // inside: centred on the port, level with it
        bool inside = false; // inside its owner (`labelAt inside`)
        std::string owner_text { }; // inside: the text colour for the owner's fill
    };

    /// Works out where a port's name goes: inside its owner when the paint says so, else outside,
    /// beside the port on the side of the owner it is on. `turn` is where the port's line first
    /// turns, which the name keeps clear of.
    PortLabel place_port_label(const Element& e, const Box& port, const Box& owner, const Paint& p,
        std::optional<Point> turn)
    {
        PortLabel out { name_lines(e, 200, p), { }, { } };
        const double h = lines_height(out.lines) + 8; // text_block's insets
        double w = 0;
        for (const auto& line : out.lines) {
            w = std::max(w, line.width(p.drawio));
        }
        w = std::min(200.0, w + 8);
        const double cx = port.x + port.width / 2, cy = port.y + port.height / 2;
        const PortSide side = nearest_side(owner, { cx, cy });
        const bool across = side == PortSide::West || side == PortSide::East;
        if (p.label_inside) {
            out.inside = true;
            // The text block's 4 px inset leaves 2 px between the port and its name.
            switch (side) {
            case PortSide::West:
                out.at = { port.x + port.width - 2, cy - h / 2, 200, h };
                break;
            case PortSide::East:
                out.at = { port.x + 2 - 200, cy - h / 2, 200, h };
                out.right = true;
                break;
            case PortSide::North:
                out.at = { cx - 100, port.y + port.height - 2, 200, h };
                out.centre = true;
                out.below = true;
                break;
            case PortSide::South:
                out.at = { cx - 100, port.y + 2 - h, 200, h };
                out.centre = true;
                break;
            }
            out.middle = across;
            const double x = out.centre ? cx - w / 2
                : out.right             ? out.at.x + out.at.width - w
                                        : out.at.x;
            out.ink = { x, out.at.y, w, h };
            return out;
        }
        // Below or left instead when the line turns up or right.
        const bool flip = turn && (across ? turn->y < cy - 1 : turn->x > cx + 1);
        out.right = side == PortSide::West || (!across && flip);
        out.below = side == PortSide::South || (across && flip);
        const double left = port.x + 4 - 200; // the text ends at the port's left edge
        const double right = port.x + port.width - 4; // or starts at its right edge
        out.at = across ? Box { side == PortSide::West ? left : right,
            flip ? port.y + port.height : port.y - h, 200, h }
            : side == PortSide::North
            ? Box { flip ? left : right, owner.y + 2 - h, 200, h }
            : Box { flip ? left : right, owner.y + owner.height - 2, 200, h };
        out.ink = { out.right ? out.at.x + out.at.width - w : out.at.x, out.at.y, w, h };
        return out;
    }

    /// Draws a port's name where place_port_label put it.
    std::string port_label(const PortLabel& label, const Paint& p, const Theme& t)
    {
        Paint q = p;
        // A name inside the owner is on its fill, so it takes the owner's text colour.
        if (label.inside) {
            if (!label.owner_text.empty()) {
                q.text = label.owner_text;
            }
        } else if (!p.canvas_text.empty()) {
            q.text = p.canvas_text;
        }
        q.align = label.centre ? "center" : label.right ? "right" : "left";
        q.vertical_align = label.middle ? "middle" : label.below ? "top" : "bottom";
        return text_block(label.lines, label.at, q, t);
    }

    /// Where the first line that ends at each port turns: its first point off the straight run out
    /// of the port, moved as if the line left from the port's middle. One pass over the view's
    /// lines, so a render costs O(lines), not O(ports × lines).
    std::unordered_map<std::string_view, Point> port_turns(
        const ResolvedView& view, const Geometry& geometry)
    {
        std::unordered_map<std::string_view, Point> out;
        auto note = [&](std::string_view port, auto first, auto last) {
            if (out.contains(port) || !view.is_port(port)) {
                return;
            }
            const Box* box = geometry.nodes.find(port);
            if (!box) {
                return;
            }
            // Measured from the line's own end, which is level with its run out of the port
            // wherever separate_parallel_lines moved it along the port's side.
            const Point end = *first;
            for (auto it = first; it != last; ++it) {
                if (std::fabs(it->x - end.x) > 1 && std::fabs(it->y - end.y) > 1) {
                    // As seen from the port's middle, which place_port_label compares it with.
                    const double cx = box->x + box->width / 2, cy = box->y + box->height / 2;
                    out.emplace(port, Point { it->x - (end.x - cx), it->y - (end.y - cy) });
                    return;
                }
            }
        };
        for (const auto& r : view.relationships) {
            const EdgeRoute* route = geometry.edges.find(r.id);
            if (!route || route->points.size() < 2) {
                continue;
            }
            const auto& pts = route->points;
            note(r.source.element, pts.begin(), pts.end());
            note(r.target.element, pts.rbegin(), pts.rend());
        }
        return out;
    }

    std::string node_label(const Element& e, const Box& box, const Paint& p, const Theme& t,
        const std::string& shape, bool description, const std::optional<std::string>& keyword)
    {
        // A keyword line stands for the classifiers, which it lists after the keyword.
        auto tech = keyword ? std::nullopt : tech_line(e);
        const Box b = label_area(box, p, shape);
        // An imported label wraps where draw.io wraps it: 2px in from each side, in Helvetica
        // (which text_block draws it in and name_lines measures it in).
        double width = p.drawio ? std::max(20.0, label_width_factor(shape) * b.width - 4)
                                : std::max(20.0, label_width_factor(shape) * b.width - 10);
        auto lines = name_lines(e, width, p);
        if (keyword) {
            lines.insert(lines.begin(), Line { *keyword, t.small_font_size, false });
        }
        if (tech) {
            lines.push_back({ *tech, t.small_font_size, false });
        }
        if (description && shows_description(shape)) {
            append_description(lines, e, width, t);
        }
        double offset = shape == "cylinder" ? 4 : 0;
        const LabelPlacement place = label_placement(p, shape);
        const bool below = place.below;
        const std::string& side = place.side;
        if (place.outside()) {
            double line_h = p.font_size * 1.25;
            // Outside the shape, the label goes by the whole box.
            const Box& n = box;
            auto outside = name_lines(e, std::max(n.width + 80, 120.0), p);
            double h = line_h * static_cast<double>(outside.size());
            Box at = !side.empty()
                ? Box { side == "left" ? n.x - 4 - 200 : n.x + n.width + 4, n.y, 200, n.height }
                : Box { n.x - 40, below ? n.y + n.height + 2 : n.y - 2 - h, n.width + 80, h };
            Paint q = p;
            // On the canvas, not on the fill: a theme's colour for text on a fill would not show.
            if (!p.canvas_text.empty()) {
                q.text = p.canvas_text;
            }
            // Beside a corner (a side and above or below, both said), it is aligned in a box of the
            // shape's size there, as in draw.io.
            const std::string& vertical = p.vertical_label_position;
            if (!side.empty() && (vertical == "top" || vertical == "bottom")) {
                const double w = n.width - p.spacing_left - p.spacing_right,
                             tall = n.height - p.spacing_top - p.spacing_bottom;
                at = { n.x + (side == "left" ? -n.width : n.width) + p.spacing_left,
                    n.y + (below ? n.height : -n.height) + p.spacing_top, std::max(w, 0.0),
                    std::max(tall, 0.0) };
                return text_block(outside, at, q, t);
            }
            q.align = side == "left" ? "right" : side == "right" ? "left" : "center";
            q.vertical_align = !side.empty() ? p.vertical_align : "top";
            return text_block(outside, at, q, t);
        }
        return text_block(lines, b, p, t, offset);
    }

    /// The width a frame's tab takes for `name`: its widest line with room for the cut corner.
    double frame_tab_width(std::string_view name, double font_size, Face face)
    {
        double widest = 0;
        for (const auto& line : split(name, '\n')) {
            widest = std::max(widest, text_width(line, font_size, face));
        }
        return std::ceil(widest + kFrameTabCut + 10);
    }

    /// A container frame's name, on one line.
    std::string frame_container_name(const Element& e)
    {
        std::string name = e.name;
        std::replace(name.begin(), name.end(), '\n', ' ');
        return name;
    }

    /// A container frame's tab: one line of the default height, the room layout leaves above its
    /// children, as wide as the name even where the children leave the frame narrower (clamped, the
    /// centred name would spill over both edges of the frame). A `tabWidth` or `tabHeight` sets
    /// that side, as on any frame.
    Box frame_container_tab(
        const Box& b, std::string_view name, double font_size, Face face, const ShapeParams& params)
    {
        const double natural = params.tab_width ? 0 : frame_tab_width(name, font_size, face);
        Box tab { b.x, b.y, std::max(kFrameTabWidth, natural),
            std::min(b.height, kFrameTabHeight) };
        if (params.tab_width || params.tab_height) {
            const Box set = frame_tab(b, tab.width, tab.height, params);
            if (params.tab_width) {
                tab.width = set.width;
            }
            if (params.tab_height) {
                tab.height = set.height;
            }
        }
        return tab;
    }

    /// A frame with its name in the tab, which widens and deepens to fit the name. Like a boundary,
    /// a frame shows its name only. A container's tab may reach past the frame's right edge; that
    /// part takes no clicks, as the native canvases pick nodes by their boxes.
    std::string frame_node(
        const Element& e, const Box& b, const Paint& p, const Theme& t, bool container)
    {
        std::vector<Line> lines;
        Box tab;
        if (container) {
            std::string name = frame_container_name(e);
            tab = frame_container_tab(b, name, p.font_size, p.label_face(), p.shape);
            lines.push_back({ std::move(name), p.font_size, p.bold });
        } else {
            // The name is measured only when the tab fits it.
            const double natural
                = p.shape.tab_width ? 0 : frame_tab_width(e.name, p.font_size, p.label_face());
            const double width = frame_tab(b, natural, 0, p.shape).width;
            // A tab of a set width wraps the name to all of it, as draw.io does; one that fits the
            // name keeps room for the cut corner.
            const double wrap = p.shape.tab_width ? width - 4 : width - kFrameTabCut - 10;
            lines = lines_of(wrap_text(e.name, std::max(20.0, wrap), p.font_size, p.label_face()),
                p.font_size, p.bold);
            tab = frame_tab(b, width, std::ceil(lines_height(lines) + 8), p.shape);
        }
        // The label stays clear of the cut corner; in a tab wider than the frame it takes no
        // clicks.
        const bool inside = tab.width <= b.width;
        const std::string label = text_block(lines,
            Box { tab.x, tab.y, std::max(0.0, tab.width - kFrameTabCut / 2), tab.height }, p, t);
        return frame_svg(b, tab, p.attrs(), inside, p.shape.body_fill)
            + (inside ? label : "<g pointer-events=\"none\">" + label + "</g>");
    }

    /// A lifeline with its name in the head, which shows the name only (as draw.io draws it).
    std::string lifeline_node(const Element& e, const Box& b, const Paint& p, const Theme& t)
    {
        return lifeline_svg(b, p.attrs(), p.shape)
            + node_label(e, lifeline_head(b, p.shape), p, t, "rect", false);
    }

    /// Whether any of `kids` reaches into the header row `header`: only then is the name measured
    /// and header_clear_of asked.
    bool reaches_into(const Box& header, std::span<const Box> kids)
    {
        return std::ranges::any_of(kids, [&](const Box& k) { return header.overlaps(k); });
    }

    /// Where a container's one-line name goes when children placed inside it cover the text
    /// (`text`, the box it is drawn in now, in the header row `header`): elsewhere in the header
    /// row, in the gap between children nearest where it was that holds `room` (the text with its
    /// padding and some slack); failing that, at the top of the room below the children, if it
    /// holds it. (Room beside them that held the name would leave a gap in the header row that
    /// does.) Nothing when no child covers the text, or nowhere holds it. The layouts leave the
    /// header clear, so only children placed by hand or by an import (pins) can reach into it.
    std::optional<Box> header_clear_of(
        const Box& b, const Box& header, std::span<const Box> kids, const Box& text, double room)
    {
        if (std::ranges::none_of(kids, [&](const Box& k) { return text.overlaps(k); })) {
            return std::nullopt;
        }
        // The gaps the children leave in the header row.
        std::vector<std::pair<double, double>> taken;
        for (const Box& k : kids) {
            if (header.overlaps(k)) {
                taken.emplace_back(k.x, k.x + k.width);
            }
        }
        std::ranges::sort(taken);
        std::optional<Box> best;
        double from = header.x;
        auto gap = [&](double to) {
            if (to - from < room) {
                return;
            }
            const Box g { from, header.y, to - from, header.height };
            // The one nearest where the name was.
            auto distance = [&](const Box& c) {
                return std::abs(c.x + c.width / 2 - (text.x + text.width / 2));
            };
            if (!best || distance(g) < distance(*best)) {
                best = g;
            }
        };
        for (const auto& [left, right] : taken) {
            gap(left);
            from = std::max(from, right);
        }
        gap(header.x + header.width);
        if (best) {
            return best;
        }
        // Below them, at the top of that room.
        double bottom = b.y;
        for (const Box& k : kids) {
            bottom = std::max(bottom, k.y + k.height);
        }
        if (b.width >= room && b.y + b.height - bottom >= header.height) {
            return Box { b.x, bottom, b.width, header.height };
        }
        return std::nullopt;
    }

    /// A container drawn as its own shape (styled imports): the label sits at the top, or where its
    /// style's verticalAlign puts it (no description: it would cover the children). A lane the
    /// layout placed (`side_header`) has its name where the layout left room for it, whatever its
    /// style says. A one-line header its children (`kids()`, their boxes as placed, asked for only
    /// then) reach into moves beside them (header_clear_of).
    template <class Kids>
    std::string NodePainter::styled_container(
        const Box& b, std::optional<bool> side_header, const Kids& kids) const
    {
        Paint p = paint();
        std::string shape = base_shape(e.shape, e.kind);
        if (shape == "invisible") {
            return "";
        }
        if (shape == "frame") {
            return frame_node(e, b, p, t, true);
        }
        if (shape == "lifeline") {
            return lifeline_node(e, b, p, t);
        }
        // draw.io's horizontal=0 (inline or in a style block) runs the name down the left side.
        const std::string* horizontal = style_value(e.style, "horizontal");
        if (!horizontal) {
            horizontal = rules.find("horizontal");
        }
        static const std::string kVertical = "0", kHorizontal = "1";
        if (side_header) {
            horizontal = *side_header ? &kVertical : &kHorizontal;
        }
        p.shape.sideways = horizontal && *horizontal == "0";
        // A swimlane with a `size` is drawn as draw.io draws it: the header that deep alone takes
        // the fill, and the name sits in it where its verticalAlign and spacing put it.
        if (shape == "swimlane" && p.shape.size && !p.shape.sideways) {
            const double head = std::min(*p.shape.size, b.height);
            const double left = std::max(0.0, p.spacing_left), top = std::max(0.0, p.spacing_top);
            const Box header { b.x + left, b.y + top,
                b.width - left - std::max(0.0, p.spacing_right),
                head - top - std::max(0.0, p.spacing_bottom) };
            std::vector<Line> lines;
            for (const auto& l : split_lines(e.name)) {
                lines.push_back({ l, p.font_size, p.bold });
            }
            return shape_svg(shape, b, p.attrs(), p.rounded, p.shape)
                + text_block(lines, header, p, t);
        }
        if (shape == "swimlane" && horizontal && *horizontal == "0") {
            // A lane or pool with its header down the left side and the name turned up.
            double head = std::min(p.shape.size.value_or(kSwimlaneSideHead), b.width);
            double cx = b.x + head / 2;
            double cy = b.y + b.height / 2;
            TextOpts o;
            if (p.bold) {
                o.weight = "600";
            }
            o.family = p.label_family();
            if (p.shape.size) {
                return shape_svg(shape, b, p.attrs(), p.rounded, p.shape)
                    + "<g transform=\"rotate(-90 " + num(cx) + " " + num(cy) + ")\">"
                    + text(e.name, { cx, cy }, p.text, p.font_size, t, o) + "</g>";
            }
            return "<rect x=\"" + num(b.x) + "\" y=\"" + num(b.y) + "\" width=\"" + num(b.width)
                + "\" height=\"" + num(b.height) + "\" " + p.attrs() + "/>" + "<path d=\"M"
                + num(b.x + head) + "," + num(b.y) + " V" + num(b.y + b.height) + "\" "
                + replace_fill(p.attrs(), "fill=\"none\"") + "/>" + "<g transform=\"rotate(-90 "
                + num(cx) + " " + num(cy) + ")\">"
                + text(e.name, { cx, cy }, p.text, p.font_size, t, o) + "</g>";
        }
        // A container whose style places its label (draw.io imports: in the middle by default) puts
        // it there, as a leaf would; otherwise the label sits in a header at the top.
        if (shape != "swimlane"
            && (style_value(e.style, "verticalAlign") || rules.find("verticalAlign"))) {
            return shape_svg(shape, b, p.attrs(), p.rounded, p.shape)
                + node_label(e, b, p, t, shape, false);
        }
        Paint q = p;
        q.vertical_align = "middle";
        if (shape == "swimlane") {
            return shape_svg(shape, b, p.attrs(), p.rounded, p.shape)
                + text_block({ { e.name, p.font_size, p.bold } },
                    Box { b.x, b.y, b.width, std::min(26.0, b.height) }, q, t);
        }
        // The header is one line, as draw.io draws a container's label, unless its style wraps it
        // (`whiteSpace=wrap`): then the name wraps to the box and the header deepens to hold it.
        const std::string* white_space = style_value(e.style, "whiteSpace");
        if (!white_space) {
            white_space = rules.find("whiteSpace");
        }
        std::vector<Line> lines = white_space && *white_space == "wrap"
            ? lines_of(wrap_text(e.name, std::max(20.0, b.width - 12), p.font_size, p.label_face()),
                  p.font_size, p.bold)
            : std::vector<Line> { { e.name, p.font_size, p.bold } };
        const double need = std::max(24.0, std::ceil(lines_height(lines) + 8));
        // In a box too shallow for it, the name starts at the top rather than spilling above.
        if (need > b.height) {
            q.vertical_align = "top";
        }
        const double head = std::min(b.height, need);
        Box header { b.x, b.y, b.width, head };
        // A folder with a tab of its own (a CMMN case plan model) has its name in the tab.
        if (shape == "folder" && (p.shape.tab_width || p.shape.tab_height)) {
            header = folder_tab(b, p.shape);
            return shape_svg(shape, b, p.attrs(), p.rounded, p.shape)
                + text_block(lines, header, q, t);
        }
        if (lines.size() == 1 && !e.name.empty()) {
            if (const std::span<const Box> placed = kids(); reaches_into(header, placed)) {
                // The box the name is drawn in, as measured in its weight (text_block's: 4 in from
                // a side it is aligned to), and the room a gap must hold for it.
                const double width = text_width(e.name, p.font_size, p.label_face()),
                             height = p.font_size * 1.25;
                const double x = q.align == "left" ? header.x + 4
                    : q.align == "right"           ? header.x + header.width - 4 - width
                                                   : header.x + (header.width - width) / 2;
                const double y = q.vertical_align == "top"
                    ? header.y + 4
                    : header.y + (header.height - height) / 2;
                if (auto clear
                    = header_clear_of(b, header, placed, Box { x, y, width, height }, width + 12)) {
                    header = *clear;
                }
            }
        }
        return shape_svg(shape, b, p.attrs(), p.rounded, p.shape) + text_block(lines, header, q, t);
    }

    /// The steps of a loop's body the flow enters and leaves by: the boxes of the loop's children
    /// in the view that no line from inside the loop (or from the loop itself) reaches, and of
    /// those no line leaves for inside it (or for the loop).
    struct LoopBody {
        std::vector<Box> entries, exits;
    };

    /// Which children of each container the view's lines reach from elsewhere inside it, and leave
    /// for elsewhere inside it, worked out once per render (in O(lines * depth^2)) for every loop.
    class LoopFlows {
    public:
        /// Goes through the view's lines and notes, for every container above both ends of a line,
        /// which of its children the line leaves and which it reaches.
        explicit LoopFlows(const ResolvedView& view)
        {
            std::unordered_map<std::string_view, const Element*> by_id;
            by_id.reserve(view.elements.size());
            for (const auto& e : view.elements) {
                by_id.emplace(e.id, &e);
                if (e.parent) {
                    children_[*e.parent].push_back(&e);
                }
            }
            // The element's ancestors in the view, each with its child that holds the element; a
            // view's parents form a tree no deeper than its elements, and the bound guards a cycle.
            using Chain = std::vector<std::pair<std::string_view, std::string_view>>;
            auto chain = [&](std::string_view id, Chain& out) {
                out.clear();
                std::string_view at = id;
                for (std::size_t step = 0; step <= view.elements.size(); ++step) {
                    auto found = by_id.find(at);
                    if (found == by_id.end() || !found->second->parent) {
                        return;
                    }
                    out.emplace_back(*found->second->parent, at);
                    at = *found->second->parent;
                }
            };
            Chain from, to;
            for (const auto& r : view.relationships) {
                chain(r.source.element, from);
                chain(r.target.element, to);
                for (const auto& [above, child_to] : to) {
                    // A line written from the loop into its body stands for the flow line into it.
                    if (above == r.source.element) {
                        entered_[above].insert(child_to);
                    }
                    for (const auto& [shared, child_from] : from) {
                        if (shared == above && child_from != child_to) {
                            entered_[above].insert(child_to);
                            left_[above].insert(child_from);
                        }
                    }
                }
                // And one from the body to the loop (which the language warns about) for the flow
                // out.
                for (const auto& [above, child_from] : from) {
                    if (above == r.target.element) {
                        left_[above].insert(child_from);
                    }
                }
            }
        }

        /// The boxes of the steps where the flow enters the loop's body and where it leaves it.
        [[nodiscard]] LoopBody body(const ElementId& loop, const Geometry& geometry) const
        {
            LoopBody out;
            const auto children = children_.find(loop);
            if (children == children_.end()) {
                return out;
            }
            const auto entered = entered_.find(loop), left = left_.find(loop);
            for (const Element* e : children->second) {
                const Box* box = geometry.nodes.find(e->id);
                if (!box) {
                    continue;
                }
                const Box upright = upright_beside(geometry, loop, *box);
                if (entered == entered_.end() || !entered->second.contains(e->id)) {
                    out.entries.push_back(upright);
                }
                if (left == left_.end() || !left->second.contains(e->id)) {
                    out.exits.push_back(upright);
                }
            }
            return out;
        }

    private:
        using Children = std::unordered_set<std::string_view>;
        std::unordered_map<std::string_view, Children> entered_, left_;
        std::unordered_map<std::string_view, std::vector<const Element*>> children_;
    };

    /// A flowchart loop round its body: the begin limit above it and the end limit, its corners cut
    /// at the bottom, below it, each with the loop's name, as wide as the name needs and no wider
    /// than the loop, and the flow lines from the begin limit into the body and from the body to
    /// the end limit. The body between them is unpainted but takes pointer events, so the web
    /// canvas picks the loop there as the native canvases do; what is inside is drawn in front and
    /// wins.
    std::string loop_container(
        const Element& e, const Box& b, const LoopBody& body, const Paint& p, const Theme& t)
    {
        const auto [begin, end] = loop_limits(b, e.name, p.font_size);
        const std::string paint = p.attrs();
        std::string flow;
        // A line down from (x0, y0) to (x1, y1), bending halfway.
        auto line = [&](double x0, double y0, double x1, double y1) {
            if (y1 <= y0) {
                return;
            }
            const double mid = (y0 + y1) / 2;
            flow += "M" + num(x0) + "," + num(y0)
                + (x0 == x1 ? "" : " V" + num(mid) + " H" + num(x1)) + " V" + num(y1) + " ";
        };
        const double begin_x = begin.x + begin.width / 2, end_x = end.x + end.width / 2;
        for (const Box& entry : body.entries) {
            line(begin_x, begin.y + begin.height, entry.x + entry.width / 2, entry.y);
        }
        for (const Box& exit : body.exits) {
            line(exit.x + exit.width / 2, exit.y + exit.height, end_x, end.y);
        }
        if (!flow.empty()) {
            flow.pop_back();
        }
        return "<rect x=\"" + num(b.x) + "\" y=\"" + num(b.y) + "\" width=\"" + num(b.width)
            + "\" height=\"" + num(b.height)
            + "\" fill=\"none\" stroke=\"none\" pointer-events=\"all\"/>"
            + (flow.empty()
                    ? std::string()
                    : "<path class=\"dd-loop-flow\" d=\"" + flow + "\" fill=\"none\" stroke=\""
                        + t.edge + "\" stroke-width=\"1.25\" pointer-events=\"none\"/>")
            + loop_limit_svg(begin, paint, false) + node_label(e, begin, p, t, "looplimit", false)
            + loop_limit_svg(end, paint, true) + node_label(e, end, p, t, "looplimit", false);
    }

    /// A dashed frame around a container's children or a group; `style` blocks can recolour it.
    /// `icon` (a kind's drawing, as draw_kind made it) is drawn at its top left with the name after
    /// it, both moved together when children cover the corner. `rounded` in `rules` rounds its
    /// corners; without it, a frame with an icon has square corners, as AWS draws its groups, and
    /// others round ones.
    template <class Kids = NoKids>
    std::string boundary(const std::string& title, const std::optional<std::string>& subtitle,
        const Box& b, const Theme& t, const std::string& dash, const Style& rules = no_rules(),
        const Kids& kids = { }, const ShapeArt* icon = nullptr)
    {
        TextOpts o;
        o.anchor = "start";
        o.weight = "600";
        const std::string family = font_family_of(rules.find("fontFamily"), false, t);
        o.family = family;
        const std::string name = subtitle && !subtitle->empty() ? title + " " + *subtitle : title;
        const bool with_icon = icon && icon->body && !icon->body->empty() && icon->view_box;
        // Its name sits at the top left, after the icon if it has one, unless children placed there
        // cover it (header_clear_of): then both move to the gap it finds.
        const double indent = with_icon ? kCornerIconSize + 6 : kBoundaryTitleIndent;
        const double mid = with_icon ? kCornerIconSize / 2 : 14;
        Point corner { b.x, b.y };
        const Box header { b.x, b.y, b.width, with_icon ? kCornerIconSize : kBoundaryHeader };
        if (!name.empty() || with_icon) {
            if (const std::span<const Box> placed = kids(); reaches_into(header, placed)) {
                // What a child must not cover: the name as measured, and the icon before it if
                // there is one. The room a gap must hold for them: from `indent` in, with 10 more
                // to the name's right.
                const double width = text_width(name, t.small_font_size, Face::InterSemiBold),
                             height = t.small_font_size * 1.25;
                const Box label = with_icon
                    ? Box { b.x, b.y, indent + width, std::max(height, kCornerIconSize) }
                    : Box { b.x + indent, b.y + mid - height / 2, width, height };
                if (auto clear = header_clear_of(b, header, placed, label, width + indent + 10)) {
                    corner = { clear->x, clear->y };
                }
            }
        }
        const Point at { corner.x + indent, corner.y + mid };
        const std::string* dashed = rules.find("dashed");
        const std::string* width = rules.find("strokeWidth");
        const std::string* rounded = rules.find("rounded");
        const bool round = rounded ? *rounded != "0" : !with_icon;
        return "<rect x=\"" + num(b.x) + "\" y=\"" + num(b.y) + "\" width=\"" + num(b.width)
            + "\" height=\"" + num(b.height) + "\" rx=\"" + (round ? "8" : "0") + "\" fill=\""
            + color(rules.find("fill"), "none") + "\" stroke=\""
            + color(rules.find("stroke"), t.boundary) + "\" stroke-width=\""
            + (width ? num(js_to_number(*width)) : "1.25") + "\""
            + (dashed && *dashed == "0" ? "" : " stroke-dasharray=\"" + dash + "\"") + "/>"
            + (with_icon ? corner_icon(*icon, corner) : std::string())
            + text(
                name, at, color(rules.find("fontColor"), t.boundary_text), t.small_font_size, t, o);
    }

    /// The height of the tab a UML folder (a package's) draws `lines`, its keyword line and name,
    /// in.
    double uml_folder_tab(const std::vector<Line>& lines)
    {
        return std::max(kFolderTabMin, lines_height(lines) + 2 * kTextInset);
    }

    /// A UML element that holds others, drawn in its kind's notation (`base` is its outline) with
    /// its keyword line (`keyword`, from uml_keyword_line) and name at the top: a package's folder
    /// with them in its tab, a node's box in three dimensions with them on its face, a state's
    /// rounded box with a line under them. A folder's tab takes the fill; the rest is unfilled, as
    /// a boundary is, so what it holds shows, unless its `bodyFill` gives it a colour. A
    /// compartment in the corner is a box of its own there, with the fill.
    std::string NodePainter::uml_container_node(std::string_view notation, const KindArt* kind,
        const std::string& base, const Box& b, const std::optional<std::string>& keyword) const
    {
        Paint p = paint();
        const std::string_view body_fill
            = p.shape.body_fill.empty() ? std::string_view("none") : p.shape.body_fill;
        const std::string body = replace_fill(p.attrs(), "fill=\"" + std::string(body_fill) + "\"");
        std::vector<Line> lines;
        if (keyword) {
            lines.emplace_back(*keyword, t.small_font_size, false);
        }
        lines.emplace_back(e.name, p.font_size, p.bold);
        const double text_h = lines_height(lines) + 2 * kTextInset;
        Paint head = p;
        head.vertical_align = "middle";
        std::optional<ClassContent> listed;
        if (uml_container_lists(e, base)) {
            listed.emplace(class_content(e, kind, notation, kNoStereotype));
        }
        // An outline without a square corner (a collaboration's ellipse, a hexagon a style block
        // gives) has no place for a compartment there: it is the first under the name, as high.
        const bool cornered
            = base == "rect" || base == "rounded" || base == "folder" || base == "cube";
        if (listed && !cornered && !listed->corner.empty()) {
            listed->sections.insert(
                listed->sections.begin(), Section { { }, std::exchange(listed->corner, { }) });
        }
        // The others from `y` in `in`, with a line under the last: its children come below.
        // `headed` is as for sections_svg.
        auto compartments = [&](const Box& in, double y, bool headed) {
            if (!listed || (headed && listed->sections.empty())) {
                return std::string();
            }
            return sections_svg(listed->sections, in, y, p, headed)
                + rule_svg(in, y + listed->sections_height(), p);
        };
        // A state's name is centred over the line under it; the others' sit at the top left, as a
        // frame's do.
        const bool state = notation == "uml:state";
        if (!state) {
            head.align = "left";
            head.spacing_left = base == "folder" ? kFolderTitleIndent : kUmlTitleIndent;
        }
        if (base == "folder") {
            // The tab fits the title; the body starts under it.
            double widest = 0;
            for (const auto& l : lines) {
                widest = std::max(widest, l.width(head.drawio));
            }
            const double th = std::min(b.height, uml_folder_tab(lines));
            const double tw = std::min(b.width, std::max(60.0, widest + 16));
            const Box tab { b.x, b.y, tw, th };
            // The corner is the body's.
            const Box under { b.x, b.y + th, b.width, std::max(0.0, b.height - th) };
            const double corner = listed ? std::min(listed->corner_height(), under.height) : 0;
            // A model's triangle goes beside it.
            const Box marked { b.x, under.y,
                corner > 0 ? std::max(0.0, b.width - listed->corner_size(t).width) : b.width,
                under.height };
            return "<rect x=\"" + num(tab.x) + "\" y=\"" + num(tab.y) + "\" width=\""
                + num(tab.width) + "\" height=\"" + num(tab.height) + "\" " + p.attrs() + "/>"
                + "<rect x=\"" + num(b.x) + "\" y=\"" + num(b.y + th) + "\" width=\"" + num(b.width)
                + "\" height=\"" + num(std::max(0.0, b.height - th)) + "\" " + body + "/>"
                + text_block(lines, label_area(tab, head, "rect"), head, t)
                + (listed ? corner_svg(*listed, under, p, 0) : std::string())
                + uml_marks(notation, marked, p.stroke, p.fill, t)
                + compartments(b, under.y + corner, corner == 0);
        }
        // The title goes on the outline's face: off a cube's depth (its kind's `size`), wherever
        // its `direction` puts it.
        Box face = b;
        if (base == "cube") {
            Paint face_paint = p;
            face_paint.bounded_label = true;
            // The spacing is kept clear once, by the header's label_area below.
            face_paint.spacing_top = face_paint.spacing_left = face_paint.spacing_right
                = face_paint.spacing_bottom = 0;
            face = label_area(b, face_paint, "cube");
        }
        const double radius = outline_radius(base, p.rounded, b.height);
        const std::string in_corner = listed ? corner_svg(*listed, face, p, radius) : std::string();
        // None in a box pinned with a negative size.
        const double corner
            = listed ? std::min(listed->corner_height(), std::max(0.0, face.height)) : 0;
        face.y += corner;
        face.height -= corner;
        // Only a state's line keeps a least depth; the others' title sits at the top of the face,
        // as the layout measures it (create_measure).
        const double h = std::min(state ? std::max(kStateHeaderMin, text_h) : text_h, face.height);
        const Box header { face.x, face.y, face.width, h };
        std::string out = shape_svg(base, b, body, p.rounded, p.shape) + in_corner
            + text_block(lines, label_area(header, head, "rect"), head, t)
            + uml_marks(notation, face, p.stroke, p.fill, t);
        if (state) {
            out += "<path d=\"M" + num(b.x) + "," + num(face.y + h) + " H" + num(b.x + b.width)
                + "\" " + replace_fill(p.attrs(), "fill=\"none\"") + "/>";
        }
        return out + compartments(face, face.y + h, state);
    }

    // ── Edges ──

    /// The arrowhead a value of `startArrow` or `endArrow` is drawn as. draw.io has more names than
    /// DiaDraw draws: those of notations stay, and others take the nearest shape or `classic`.
    std::string arrow_kind(const std::string& v)
    {
        std::string_view base = v;
        if (base.ends_with("Thin")) {
            base.remove_suffix(4);
        }
        if (base == "blockThin" || base == "classicThin") {
            return "classic";
        }
        // Ends with a shape of their own: draw.io's names, so imported files keep them.
        static constexpr std::array<std::string_view, 14> kShaped { "ERone", "ERmandOne", "ERmany",
            "ERoneToMany", "ERzeroToOne", "ERzeroToMany", "async", "openAsync", "halfCircle",
            "baseDash", "circlePlus", "cross", "box", "doubleBlock" };
        if (std::ranges::find(kShaped, v) != kShaped.end()) {
            return v;
        }
        if (v.starts_with("ER")) {
            return "open";
        }
        if (base == "circle") {
            return "oval";
        }
        static constexpr std::array<std::string_view, 7> kArrows { "classic", "block", "open",
            "diamond", "oval", "dash", "none" };
        return std::ranges::find(kArrows, base) != kArrows.end() ? std::string(base) : "classic";
    }

    struct MarkerSpec {
        std::string kind;
        std::string color;
        bool filled = true;

        /// The marker's id: its kind, filled or open, its colour, and whether it is a start marker.
        [[nodiscard]] std::string id(bool start) const;
        /// The shape of an end in its box: the line comes in from the left along y=5 and ends at
        /// x=9 (x=19 in a wide box).
        [[nodiscard]] std::string shape(const Theme& t) const;
        /// The `<marker>` element that draws this end.
        [[nodiscard]] std::string def(bool start, const Theme& t) const;
    };

    std::string MarkerSpec::id(bool start) const
    {
        std::string safe;
        for (char c : color) {
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) {
                safe.push_back(c);
            }
        }
        return "dd-m-" + kind + "-" + (filled ? "f" : "o") + "-" + safe + (start ? "-s" : "");
    }

    /// The ends that take two symbols (a minimum and a maximum) get a box twice as long.
    bool wide_marker(std::string_view kind)
    {
        return kind == "ERoneToMany" || kind == "ERzeroToOne" || kind == "ERzeroToMany";
    }

    std::string MarkerSpec::shape(const Theme& t) const
    {
        std::string fill = filled ? color : t.surface;
        auto lines = [&](const std::string& d) {
            return "<path d=\"" + d + "\" fill=\"none\" stroke=\"" + color
                + "\" stroke-width=\"1.4\"/>";
        };
        auto shape = [&](const std::string& d, const std::string& paint) {
            return "<path d=\"" + d + "\" fill=\"" + paint + "\" stroke=\"" + color + "\"/>";
        };
        auto ring = [&](double cx, double r) {
            return "<circle cx=\"" + num(cx) + "\" cy=\"5\" r=\"" + num(r) + "\" fill=\""
                + t.surface + "\" stroke=\"" + color + "\" stroke-width=\"1.4\"/>";
        };
        const std::string& k = kind;
        if (k == "open") {
            return "<path d=\"M1,1 L9,5 L1,9\" fill=\"none\" stroke=\"" + color
                + "\" stroke-width=\"1.4\"/>";
        }
        if (k == "dash") {
            return "<path d=\"M2,9 L6,1\" fill=\"none\" stroke=\"" + color
                + "\" stroke-width=\"1.4\"/>";
        }
        if (k == "diamond") {
            return "<path d=\"M0,5 L5,1 L10,5 L5,9 z\" fill=\"" + fill + "\" stroke=\"" + color
                + "\"/>";
        }
        if (k == "oval") {
            return "<circle cx=\"5\" cy=\"5\" r=\"4\" fill=\"" + fill + "\" stroke=\"" + color
                + "\"/>";
        }
        if (k == "async") {
            return shape("M0,0 L10,5 L0,5 z", fill);
        }
        if (k == "openAsync") {
            return lines("M1,1 L9,5");
        }
        if (k == "halfCircle") {
            return lines("M9,1 A4,4 0 0 0 9,9");
        }
        if (k == "baseDash") {
            return lines("M6,0 V10");
        }
        if (k == "cross") {
            return lines("M3,1 L9,9 M3,9 L9,1");
        }
        if (k == "box") {
            return shape("M1,1 H9 V9 H1 z", fill);
        }
        if (k == "doubleBlock") {
            return shape("M0,1 L5,5 L0,9 z M5,1 L10,5 L5,9 z", fill);
        }
        if (k == "circlePlus") {
            return ring(5, 4) + lines("M5,1 V9 M1,5 H9");
        }
        if (k == "ERone") {
            return lines("M6,0 V10");
        }
        if (k == "ERmandOne") {
            return lines("M4,0 V10 M7,0 V10");
        }
        if (k == "ERmany") {
            return lines("M9,0 L2,5 L9,10");
        }
        if (k == "ERoneToMany") {
            return lines("M19,0 L12,5 L19,10 M9,0 V10");
        }
        if (k == "ERzeroToOne") {
            return ring(6, 3.5) + lines("M14,0 V10");
        }
        if (k == "ERzeroToMany") {
            return ring(6, 3.5) + lines("M19,0 L12,5 L19,10");
        }
        return "<path d=\"M0,0 L10,5 L0,10 z\" fill=\""
            + (kind == "block" && !filled ? t.surface : color) + "\" stroke=\"" + color + "\"/>";
    }

    std::string MarkerSpec::def(bool start, const Theme& t) const
    {
        bool wide = wide_marker(kind);
        return "<marker id=\"" + id(start) + "\" viewBox=\"0 0 " + (wide ? "20" : "10")
            + " 10\" refX=\"" + (wide ? "19" : "9") + "\" refY=\"5\" markerWidth=\""
            + (wide ? "14" : "7") + "\" markerHeight=\"7\" orient=\""
            + (start ? "auto-start-reverse" : "auto") + "\">" + shape(t) + "</marker>";
    }

    /// Markers in first-use order, as a JavaScript Map keeps them.
    struct Markers {
        std::vector<std::pair<std::string, std::string>> items;
        /// Adds a definition under its id once. `def` is called only for a new id.
        void add(const std::string& id, const std::function<std::string()>& def)
        {
            for (const auto& [k, _] : items) {
                if (k == id) {
                    return;
                }
            }
            items.emplace_back(id, def());
        }
    };

    /// A box of `size` round the middle of a line's middle segment, for a label that layout gave no
    /// place.
    Box midpoint_box(const std::vector<Point>& points, Size size)
    {
        auto i = static_cast<std::size_t>(std::floor((static_cast<double>(points.size()) - 1) / 2));
        const Point& a = points[i];
        const Point& b = points[i + 1];
        return { (a.x + b.x) / 2 - size.width / 2, (a.y + b.y) / 2 - size.height / 2, size.width,
            size.height };
    }

    /// Appends `op` and the point `p` to path data, as ` Lx,y` (`op` carries its leading space).
    void add_point(std::string& d, std::string_view op, Point p)
    {
        d += op;
        d += num(p.x);
        d += ',';
        d += num(p.y);
    }

    /// Room for path data with `points` points: a command, two numbers and their separators come to
    /// about ten characters for the coordinates diagrams have.
    std::string path_buffer(std::size_t points)
    {
        std::string d;
        d.reserve(points * 12);
        return d;
    }

    /// A line through the points, as the `d` of an SVG path.
    std::string path_d(const std::vector<Point>& points)
    {
        std::string d = path_buffer(points.size());
        for (std::size_t i = 0; i < points.size(); ++i) {
            add_point(d, i == 0 ? "M" : " L", points[i]);
        }
        return d;
    }

    /// A line through `points` that bends smoothly: each corner is the control point of a quadratic
    /// curve between the midpoints of its two segments, as draw.io draws `curved=1`.
    std::string curved_d(const std::vector<Point>& points)
    {
        std::string d = path_buffer(2 * points.size());
        add_point(d, "M", points[0]);
        for (std::size_t i = 1; i + 1 < points.size(); ++i) {
            const Point& c = points[i];
            Point to = i + 2 == points.size()
                ? points[i + 1]
                : Point { (c.x + points[i + 1].x) / 2, (c.y + points[i + 1].y) / 2 };
            add_point(d, " Q", c);
            add_point(d, " ", to);
        }
        return d;
    }

    /// A polyline whose corners are rounded off with a radius of up to `radius` (draw.io's
    /// `rounded=1`).
    std::string rounded_d(const std::vector<Point>& points, double radius)
    {
        std::string d = path_buffer(3 * points.size());
        add_point(d, "M", points[0]);
        for (std::size_t i = 1; i + 1 < points.size(); ++i) {
            const Point& a = points[i - 1];
            const Point& c = points[i];
            const Point& b = points[i + 1];
            double in = std::hypot(c.x - a.x, c.y - a.y);
            double out = std::hypot(b.x - c.x, b.y - c.y);
            double r = std::min({ radius, in / 2, out / 2 });
            if (r <= 0) {
                add_point(d, " L", c);
                continue;
            }
            add_point(d, " L", { c.x - (c.x - a.x) / in * r, c.y - (c.y - a.y) / in * r });
            add_point(d, " Q", c);
            add_point(d, " ", { c.x + (b.x - c.x) / out * r, c.y + (b.y - c.y) / out * r });
        }
        add_point(d, " L", points.back());
        return d;
    }

    /// What a category set's facts say about its subtypes, as category_node and category_stem draw
    /// it.
    struct CategoryLook {
        bool complete = false; ///< every instance of the supertype is one of the subtypes
        bool overlapping = false; ///< an instance can be more than one of them
        bool is_union = false; ///< a union of several supertypes: its lines share their source
    };

    /// Reads a category set's look from the facts `complete` and `overlap` its kind declares
    /// (`specs`, as the er library's `er:category` does): `complete true` and `overlap
    /// overlapping`, written or the kind's defaults. A fact its kind does not declare draws nothing
    /// (the check warns), so a set of a kind declaring neither is drawn disjoint and partial.
    /// Whether it is a union comes from its lines (render_scene).
    CategoryLook category_look(const Element& set, std::span<const FactSpec> specs)
    {
        auto is = [&](std::string_view name, std::string_view value) {
            if (!find_fact_spec(specs, name)) {
                return false;
            }
            const auto v = fact_value(set.facts, specs, name);
            return v && *v == value;
        };
        return { .complete = is("complete", "true"), .overlapping = is("overlap", "overlapping") };
    }

    /// A category set: a circle with d (disjoint), o (overlapping) or a cup (a union) in it, its
    /// name (the discriminator) beside it, to the right.
    std::string category_node(
        const Element& e, const Box& b, const Paint& p, const Theme& t, const CategoryLook& look)
    {
        const double r = std::min(b.width, b.height) / 2;
        const Point c = b.center();
        std::string out = "<circle cx=\"" + num(c.x) + "\" cy=\"" + num(c.y) + "\" r=\"" + num(r)
            + "\" " + p.attrs() + "/>";
        if (look.is_union) {
            // A cup, drawn rather than written: not every font a PNG or a PDF is drawn with has the
            // sign.
            const double w = r * 0.36;
            out += "<path d=\"M" + num(c.x - w) + "," + num(c.y - w) + " V" + num(c.y) + " A"
                + num(w) + "," + num(w) + " 0 0 0 " + num(c.x + w) + "," + num(c.y) + " V"
                + num(c.y - w) + "\" fill=\"none\" stroke=\"" + p.text + "\" stroke-width=\"2\"/>";
        } else {
            out += text(
                look.overlapping ? "o" : "d", c, p.text, p.font_size, t, { .weight = "bold" });
        }
        if (!e.name.empty()) {
            const std::string& ink = p.canvas_text.empty() ? p.text : p.canvas_text;
            out += text(e.name, { c.x + r + kCategoryNameGap, c.y }, ink, t.small_font_size, t,
                { .anchor = "start", .weight = { } });
        }
        return out;
    }

    /// A category set's stem, from its circle to the supertype: a double line when the set is
    /// complete (total specialization), else a single one.
    std::string category_stem(const std::string& id, const std::vector<Point>& points,
        const Theme& t, const CategoryLook& look)
    {
        if (points.size() < 2) {
            return "";
        }
        const std::string d = path_d(points);
        std::string out = "<g class=\"dd-category-stem\" data-id=\"" + escape_xml(id) + "\">";
        if (look.complete) {
            // Two lines: a wide stroke with the background drawn down its middle.
            out += "<path d=\"" + d + "\" fill=\"none\" stroke=\"" + t.edge
                + "\" stroke-width=\"5\"/><path d=\"" + d + "\" fill=\"none\" stroke=\""
                + t.background + "\" stroke-width=\"2\"/>";
        } else {
            out += "<path d=\"" + d + "\" fill=\"none\" stroke=\"" + t.edge
                + "\" stroke-width=\"1.5\"/>";
        }
        return out + "</g>";
    }

    /// An exclusive arc, with a dot where it crosses each of its lines.
    std::string arc_node(const ArcGeometry& arc, const Paint& p)
    {
        const std::string& ink = p.stroke.empty() || p.stroke == "none" ? p.text : p.stroke;
        std::string out = "<path d=\"" + path_d(arc.points) + "\" fill=\"none\" stroke=\"" + ink
            + "\" stroke-width=\"" + num(p.stroke_width) + "\"/>";
        for (const auto& c : arc.crossings) {
            out += "<circle cx=\"" + num(c.x) + "\" cy=\"" + num(c.y) + "\" r=\"3\" fill=\"" + ink
                + "\"/>";
        }
        return out;
    }

    // ── A UML interface's ball and socket ──

    /// The gap between a ball and the socket round it.
    constexpr double kSocketGap = 5;

    /// The side of a ball a line ends from, where its socket opens away from. Lines that end from
    /// one side share that side's socket (UML's channeled form).
    enum class SocketSide { Below, Right, Left, Above };

    /// The side of `centre` the line along `route` ends from.
    SocketSide socket_side(Point centre, const std::vector<Point>& route)
    {
        // The end is on the ball's outline; the point before it says where the line comes from when
        // the end sits on the centre (a route the layout could not clip).
        Point from = route.back();
        if (std::hypot(from.x - centre.x, from.y - centre.y) < 1e-6 && route.size() >= 2) {
            from = route[route.size() - 2];
        }
        const double dx = from.x - centre.x, dy = from.y - centre.y;
        if (std::abs(dx) >= std::abs(dy)) {
            return dx < 0 ? SocketSide::Left : SocketSide::Right;
        }
        return dy < 0 ? SocketSide::Above : SocketSide::Below;
    }

    /// A socket: the half circle of radius `r` about `centre` that bulges towards `side` and opens
    /// away from it.
    std::string socket_svg(Point centre, double r, SocketSide at, const std::string& paint)
    {
        const Point side = at == SocketSide::Left ? Point { -1, 0 }
            : at == SocketSide::Right             ? Point { 1, 0 }
            : at == SocketSide::Above             ? Point { 0, -1 }
                                                  : Point { 0, 1 };
        // From a quarter turn back from `side` to a quarter turn on, clockwise on the page, through
        // it.
        const Point from { centre.x + side.y * r, centre.y - side.x * r };
        const Point to { centre.x - side.y * r, centre.y + side.x * r };
        return "<path class=\"dd-socket\" d=\"M" + num(from.x) + "," + num(from.y) + " A" + num(r)
            + "," + num(r) + " 0 0 1 " + num(to.x) + "," + num(to.y) + "\" "
            + replace_fill(paint, "fill=\"none\"") + "/>";
    }

    /// `route` with its last segment cut where it reaches the circle of radius `r` about `centre`,
    /// so that a line to a ball in a socket ends on the socket. Unchanged when the segment starts
    /// inside the circle or misses it.
    std::vector<Point> to_socket(std::vector<Point> route, Point centre, double r)
    {
        if (route.size() < 2) {
            return route;
        }
        const Point a = route[route.size() - 2], b = route.back();
        const double dx = b.x - a.x, dy = b.y - a.y, fx = a.x - centre.x, fy = a.y - centre.y;
        const double qa = dx * dx + dy * dy, qb = 2 * (fx * dx + fy * dy),
                     qc = fx * fx + fy * fy - r * r;
        const double disc = qb * qb - 4 * qa * qc;
        if (qa <= 0 || qc <= 0 || disc < 0) {
            return route;
        }
        const double t
            = (-qb - std::sqrt(disc)) / (2 * qa); // where the segment first meets the circle
        if (t < 0 || t > 1) {
            return route;
        }
        route.back() = { a.x + t * dx, a.y + t * dy };
        return route;
    }

    /// A route cut for a zig-zag in the middle of its longest segment, as a flowchart draws a
    /// communication link: the route up to the zig-zag, its two corners, and the route after it.
    struct Zigzag {
        std::vector<Point> before;
        std::array<Point, 2> corners;
        std::vector<Point> after;
    };

    /// The zig-zag a route takes, scaled down on a short line; none when its longest segment is
    /// too short for one or a point is not a number.
    std::optional<Zigzag> zigzag_of(const std::vector<Point>& points)
    {
        std::size_t longest = 0;
        double length = 0;
        for (std::size_t i = 0; i + 1 < points.size(); ++i) {
            const double l
                = std::hypot(points[i + 1].x - points[i].x, points[i + 1].y - points[i].y);
            if (l > length) {
                length = l;
                longest = i;
            }
        }
        const double half = std::min(8.0, length / 4); // half its length along the line
        if (!(half >= 3)) {
            return std::nullopt; // also when a point is NaN
        }
        const double side = std::min(7.0, half); // its swing across the line
        const Point& a = points[longest];
        const Point& b = points[longest + 1];
        const double ux = (b.x - a.x) / length, uy = (b.y - a.y) / length; // along the segment
        const double nx = -uy, ny = ux; // across it
        const double mx = (a.x + b.x) / 2, my = (a.y + b.y) / 2;
        const auto cut = points.begin() + static_cast<std::ptrdiff_t>(longest) + 1;
        Zigzag z { { points.begin(), cut },
            { Point { mx + ux * half / 2 + nx * side, my + uy * half / 2 + ny * side },
                Point { mx - ux * half / 2 - nx * side, my - uy * half / 2 - ny * side } },
            { cut, points.end() } };
        z.before.push_back({ mx - ux * half, my - uy * half });
        z.after.insert(z.after.begin(), { mx + ux * half, my + uy * half });
        return z;
    }

    /// A mark a line's notation draws in its middle: UML's interrupting edge's lightning bolt, or
    /// the flowchart communication link's zig-zag in the line itself.
    enum class LineMark { None, Lightning, Zigzag };

    /// The mark a line whose notation is `notation` draws.
    [[nodiscard]] constexpr LineMark line_mark(std::string_view notation)
    {
        if (notation == "uml:interrupts") {
            return LineMark::Lightning;
        }
        if (notation == "flowchart:link") {
            return LineMark::Zigzag;
        }
        return LineMark::None;
    }

    /// A multiplicity as Chen's (min,max) pair: `1` → `(1,1)`, `4..*` → `(4,N)`, `0..1` → `(0,1)`;
    /// text that is no multiplicity stays as written.
    std::string chen_pair(std::string_view m)
    {
        auto many = [](std::string_view b) { return b == "*" || b == "n" || b == "N" || b == "M"; };
        auto bound = [&](std::string_view b) -> std::optional<std::string> {
            if (many(b)) {
                return std::string("N");
            }
            if (b.empty() || !std::ranges::all_of(b, [](char c) { return c >= '0' && c <= '9'; })) {
                return std::nullopt;
            }
            return std::string(b);
        };
        const auto dots = m.find("..");
        const std::string_view low = dots == std::string_view::npos ? m : m.substr(0, dots);
        const std::string_view high = dots == std::string_view::npos ? m : m.substr(dots + 2);
        auto a = many(low) && dots == std::string_view::npos ? std::optional<std::string>("0")
                                                             : bound(low);
        auto b = bound(high);
        if (!a || !b) {
            return std::string(m);
        }
        return "(" + *a + "," + *b + ")";
    }

    /// Draws a line with its ends, its label and its classifiers. `rules` is what the style rules
    /// say of it. The arrowheads it needs are added to `markers`.
    std::string edge(const Relationship& r, const std::vector<Point>& route,
        const std::optional<Box>& label, const Theme& t, Markers& markers, const Style& rules,
        const RelationshipEnd& source_end, const RelationshipEnd& target_end,
        const std::optional<std::string>& classifiers = std::nullopt,
        LineMark mark = LineMark::None, const LineNotation* notation = nullptr)
    {
        if (route.size() < 2) {
            return "";
        }
        Look st { r.style, rules };
        // Styled (imported) edges default to black, as in draw.io; model edges use the theme.
        std::string stroke_color = color(st.get("stroke"), r.style ? "#000000" : t.edge);
        std::string end_fg = color(st.get("fontColor"), t.edge_text);
        // An end's qualifiers go in a box against its element, and the line starts at the box's far
        // side.
        std::vector<Point> moved;
        if (!source_end.qualifiers.empty() || !target_end.qualifiers.empty()) {
            moved = route;
        }
        const std::vector<Point>& points = moved.empty() ? route : moved;
        std::string qualifiers;
        auto qualify = [&](bool source, const RelationshipEnd& end) {
            if (end.qualifiers.empty()) {
                return;
            }
            Point& p = source ? moved.front() : moved.back();
            const Point& toward = source ? moved[1] : moved[moved.size() - 2];
            const double size = t.small_font_size;
            double w = 0;
            for (const auto& q : end.qualifiers) {
                w = std::max(w, text_width(q, size) + 10);
            }
            const double h = static_cast<double>(end.qualifiers.size()) * (size + 4) + 4;
            const double dx = toward.x - p.x;
            const double dy = toward.y - p.y;
            Box box;
            Point far;
            if (std::abs(dx) >= std::abs(dy)) {
                box = { dx >= 0 ? p.x : p.x - w, p.y - h / 2, w, h };
                far = { dx >= 0 ? p.x + w : p.x - w, p.y };
            } else {
                box = { p.x - w / 2, dy >= 0 ? p.y : p.y - h, w, h };
                far = { p.x, dy >= 0 ? p.y + h : p.y - h };
            }
            qualifiers += "<rect x=\"" + num(box.x) + "\" y=\"" + num(box.y) + "\" width=\""
                + num(box.width) + "\" height=\"" + num(box.height) + "\" fill=\"" + t.surface
                + "\" stroke=\"" + stroke_color + "\" stroke-width=\"1\"/>";
            for (std::size_t i = 0; i < end.qualifiers.size(); ++i) {
                qualifiers += text(end.qualifiers[i],
                    { box.x + w / 2, box.y + 2 + (size + 4) * (static_cast<double>(i) + 0.5) },
                    end_fg, size, t);
            }
            p = far;
        };
        qualify(true, source_end);
        qualify(false, target_end);
        auto line_d = [&](const std::vector<Point>& at) {
            return at.size() > 2 && st.is("curved", "1") ? curved_d(at)
                : at.size() > 2 && st.is("rounded", "1") ? rounded_d(at, 10)
                                                         : path_d(at);
        };
        std::string d;
        if (const std::optional<Zigzag> z
            = mark == LineMark::Zigzag ? zigzag_of(points) : std::nullopt) {
            // Each side as the line is drawn (curved, rounded or straight), the zig-zag straight
            // between.
            d = line_d(z->before);
            add_point(d, " L", z->corners[0]);
            add_point(d, " L", z->corners[1]);
            std::string rest = line_d(z->after);
            rest[0] = 'L'; // it goes on from the zig-zag
            d += " " + rest;
        } else {
            d = line_d(points);
        }
        const std::string* dashed_style = st.get("dashed");
        bool dashed = dashed_style && *dashed_style == "1";
        const std::string* pattern = st.get("dashPattern");
        // draw.io draws a line 1px wide, its dashes 3px on and 3px off times the width.
        const double width = st.number("strokeWidth", r.style ? 1 : 1.25);
        std::string dash;
        if (dashed) {
            dash = " stroke-dasharray=\""
                + (pattern && !pattern->empty() ? escape_xml(*pattern)
                        : r.style               ? drawio_dashes(width)
                                                : std::string("6 4"))
                + "\"";
        }
        // An end whose multiplicity is drawn as its arrowhead (a crow's foot) is not written as
        // text too, unless a style block drew another arrowhead there.
        auto drawn_as_arrow = [&](const RelationshipEnd& end, bool source) {
            // The end's own symbol (the diamond of `composite`) wins over the crow's foot; keep the
            // text.
            if (!notation || !end.multiplicity || end.aggregation != Aggregation::None
                || end.navigable) {
                return false;
            }
            const std::string* mapped
                = source ? notation->source_arrows.find(*end.multiplicity) : nullptr;
            if (!mapped) {
                mapped = notation->end_arrows.find(*end.multiplicity);
            }
            const std::string* drawn = st.get(source ? "startArrow" : "endArrow");
            return mapped && drawn && *drawn == *mapped;
        };
        const bool source_arrow = drawn_as_arrow(source_end, true);
        const bool target_arrow = drawn_as_arrow(target_end, false);
        // What is written at an end for its multiplicity: the notation's text for it (IDEF1X's P,
        // an empty one writes nothing), the participation end as Chen writes it, nothing when its
        // arrowhead says it, else the multiplicity as written.
        bool participation_double = false;
        auto end_text = [&](const RelationshipEnd& end, bool source,
                            bool arrow) -> std::optional<std::string> {
            if (!end.multiplicity) {
                return std::nullopt;
            }
            const std::string& m = *end.multiplicity;
            if (notation && end.aggregation == Aggregation::None && !end.navigable) {
                const std::string* text = source ? notation->source_texts.find(m) : nullptr;
                if (!text) {
                    text = notation->end_texts.find(m);
                }
                if (text) {
                    return text->empty() ? std::nullopt : std::optional<std::string>(*text);
                }
                if (notation->participation
                    && notation->participation_end
                        == (source ? LineEnd::Source : LineEnd::Target)) {
                    // Total participation is a double line, partial a single one; any other count a
                    // pair.
                    if (m == "1..*" || m == "1..n" || m == "1..N") {
                        participation_double = true;
                        return std::nullopt;
                    }
                    if (m == "0..*" || m == "*" || m == "0..n" || m == "0..N") {
                        return std::nullopt;
                    }
                    return chen_pair(m);
                }
            }
            if (arrow) {
                return std::nullopt;
            }
            return m;
        };
        const std::optional<std::string> source_text = end_text(source_end, true, source_arrow);
        const std::optional<std::string> target_text = end_text(target_end, false, target_arrow);
        auto marker
            = [&](const std::string* kind_in, const std::string* fill, bool start) -> std::string {
            std::string kind;
            if (!kind_in) {
                if (start && !r.bidirectional) {
                    return "";
                }
                kind = "classic";
            } else {
                kind = *kind_in;
            }
            std::string k = arrow_kind(kind);
            if (k == "none" || kind == "none") {
                return "";
            }
            MarkerSpec spec { k, stroke_color, !(fill && *fill == "0") };
            std::string id = spec.id(start);
            markers.add(id, [&] { return spec.def(start, t); });
            return std::string(" marker-") + (start ? "start" : "end") + "=\"url(#" + id + ")\"";
        };
        std::string start_marker = marker(st.get("startArrow"), st.get("startFill"), true);
        std::string end_marker = marker(st.get("endArrow"), st.get("endFill"), false);
        std::string out;
        if (st.is("double", "1") || participation_double) {
            // Two lines: a wide one with the background drawn down its middle. The ends go on a
            // third, unpainted path of the plain width, so they are the size they would be on a
            // single line.
            out = "<path d=\"" + d + "\" fill=\"none\" stroke=\"" + stroke_color
                + "\" stroke-width=\"" + num(width * 3) + "\"" + dash + "/>" + "<path d=\"" + d
                + "\" fill=\"none\" stroke=\"" + t.background + "\" stroke-width=\"" + num(width)
                + "\"" + dash + "/>";
            if (!start_marker.empty() || !end_marker.empty()) {
                out += "<path d=\"" + d + "\" fill=\"none\" stroke=\"none\" stroke-width=\""
                    + num(width) + "\"" + start_marker + end_marker + "/>";
            }
        } else {
            out = "<path d=\"" + d + "\" fill=\"none\" stroke=\"" + stroke_color
                + "\" stroke-width=\"" + num(width) + "\"" + dash + start_marker + end_marker
                + "/>";
        }
        out += qualifiers;
        // An end's multiplicity sits just beside it on one side of the line, its role on the other,
        // and its ownership dot on the line, past an arrowhead or a diamond.
        auto near = [&](const Point& a, const Point& b, const std::optional<std::string>& v,
                        double side) -> std::string {
            if (!v || v->empty()) {
                return "";
            }
            double len = std::hypot(b.x - a.x, b.y - a.y);
            if (len == 0 || std::isnan(len)) {
                len = 1;
            }
            double x = a.x + ((b.x - a.x) / len) * 14 + ((b.y - a.y) / len) * 8 * side;
            double y = a.y + ((b.y - a.y) / len) * 14 - ((b.x - a.x) / len) * 8 * side;
            return text(*v, { x, y }, end_fg, t.small_font_size, t);
        };
        if (mark == LineMark::Lightning) {
            // A lightning bolt across the middle of the middle segment, turned with it.
            const auto i = (points.size() - 1) / 2;
            const Point& a = points[i];
            const Point& b = points[i + 1];
            const double len = std::hypot(b.x - a.x, b.y - a.y);
            if (len > 0) {
                const double ux = (b.x - a.x) / len, uy = (b.y - a.y) / len; // along the line
                const double mx = (a.x + b.x) / 2, my = (a.y + b.y) / 2;
                // In the line's frame: u along it, v across it.
                auto at = [&](double u, double v) {
                    return num(mx + u * ux - v * uy) + "," + num(my + u * uy + v * ux);
                };
                out += "<path d=\"M" + at(-5, -9) + " L" + at(3, -1) + " L" + at(-3, 1) + " L"
                    + at(5, 9) + "\" fill=\"none\" stroke=\"" + stroke_color + "\" stroke-width=\""
                    + num(width) + "\"/>";
            }
        }
        auto dot = [&](const Point& a, const Point& b, const RelationshipEnd& end,
                       bool marked) -> std::string {
            if (!end.owned) {
                return "";
            }
            double len = std::hypot(b.x - a.x, b.y - a.y);
            if (len == 0 || std::isnan(len)) {
                len = 1;
            }
            const double at = marked ? 13 : 4;
            return "<circle cx=\"" + num(a.x + (b.x - a.x) / len * at) + "\" cy=\""
                + num(a.y + (b.y - a.y) / len * at) + "\" r=\"3\" fill=\"" + stroke_color + "\"/>";
        };
        const std::size_t last = points.size() - 1;
        out += near(points[0], points[1], source_text, 1);
        out += near(points[0], points[1], source_end.role, -1);
        out += dot(points[0], points[1], source_end, !start_marker.empty());
        out += near(points[last], points[last - 1], target_text, -1);
        out += near(points[last], points[last - 1], target_end.role, 1);
        out += dot(points[last], points[last - 1], target_end, !end_marker.empty());
        // The label, with the classifiers under it; the classifiers alone when there is no label.
        const bool labelled = r.label && !r.label->empty();
        if (labelled || classifiers) {
            double size = st.number("fontSize", t.small_font_size);
            const std::string& first = labelled ? *r.label : *classifiers;
            const bool two = labelled && classifiers;
            // A label written over several lines (`"a\nb"`, as imported draw.io labels are) keeps
            // them.
            const std::vector<std::string> label_lines = split_lines(first);
            const double extra = static_cast<double>(label_lines.size() - 1) * size * 1.25;
            const double wanted_height = (two ? 30.0 : 16.0) + extra;
            auto wanted_width = [&] {
                double widest = 0;
                for (const auto& l : label_lines) {
                    widest = std::max(widest, text_width(l, size));
                }
                return std::max(widest, two ? text_width(*classifiers, size) : 0.0) + 8;
            };
            Box box = label ? *label : midpoint_box(points, { wanted_width(), wanted_height });
            // A measure that leaves the classifier line out (default_measure, or a host's own)
            // sizes the box for the label alone: it grows about its middle to take the line too.
            if (label && box.height < wanted_height) {
                const double w = std::max(box.width, wanted_width());
                box = { box.x + box.width / 2 - w / 2, box.y + box.height / 2 - wanted_height / 2,
                    w, wanted_height };
            }
            double cx = box.x + box.width / 2;
            // A styled (imported) line's label is black by default too, as in draw.io.
            std::string fg = color(st.get("fontColor"), r.style ? "#000000" : t.edge_text);
            // Its box is draw.io's white under the black, so a dark theme does not hide it.
            out += "<rect x=\"" + num(box.x) + "\" y=\"" + num(box.y) + "\" width=\""
                + num(box.width) + "\" height=\"" + num(box.height) + "\" fill=\""
                + (r.style ? std::string("#ffffff") : t.background) + "\" fill-opacity=\"0.85\"/>";
            const double first_size = two || labelled ? size : size - 1;
            // The lines of the label (and the classifiers under them) stand centred in the box.
            const double block = extra + (two ? 30.0 : 16.0);
            double y = box.y + box.height / 2 - block / 2 + 8;
            const std::string family = font_family_of(st.get("fontFamily"), r.style.has_value(), t);
            TextOpts lo;
            lo.family = family;
            for (const auto& l : label_lines) {
                out += text(l, { cx, y }, fg, first_size, t, lo);
                y += size * 1.25;
            }
            if (two) {
                out += text(*classifiers, { cx, y - size * 1.25 + 14 }, fg, size - 1, t);
            }
        }
        return out;
    }

    /// A connector (`connector "A" a -> b`): a circle with its label in it, or for an off-page one
    /// a pentagon pointing down, outlined in the line's colour on the page's background.
    std::string connector_shape(
        const ResolvedConnector& c, const Box& b, const Theme& t, const Style& rules)
    {
        const Relationship& r = c.relationship;
        Look st { r.style, rules };
        const std::string stroke = color(st.get("stroke"), r.style ? "#000000" : t.edge);
        const std::string paint = "fill=\"" + t.background + "\" stroke=\"" + stroke
            + "\" stroke-width=\"" + num(st.number("strokeWidth", 1.25)) + "\"";
        const double cx = b.x + b.width / 2;
        std::string out;
        double label_y = b.y + b.height / 2;
        if (c.off_page()) {
            const double shoulder = b.y + b.height * 0.6;
            out = "<path d=\"M" + num(b.x) + " " + num(b.y) + " L" + num(b.x + b.width) + " "
                + num(b.y) + " L" + num(b.x + b.width) + " " + num(shoulder) + " L" + num(cx) + " "
                + num(b.y + b.height) + " L" + num(b.x) + " " + num(shoulder) + " Z\" " + paint
                + "/>";
            label_y = b.y + b.height * 0.36;
        } else {
            out = "<circle cx=\"" + num(cx) + "\" cy=\"" + num(label_y) + "\" r=\""
                + num(b.width / 2) + "\" " + paint + "/>";
        }
        // The layout sizes the shape for the label at the theme's small size; a larger `fontSize`
        // from the line's look is kept only as far as the label still fits inside the shape.
        double size = st.number("fontSize", t.small_font_size);
        const double room = b.width - (c.off_page() ? 16 : 12);
        if (const double wide = text_width(c.label, size); wide > room && room > 0) {
            size = std::max(
                std::min(size, t.small_font_size), size * room / wide); // never larger than asked
        }
        return out
            + text(c.label, { cx, label_y }, color(st.get("fontColor"), t.edge_text), size, t);
    }

    /// The word in the corner of a frame of a sequence diagram.
    std::string_view frame_name(FrameKind k)
    {
        switch (k) {
        case FrameKind::Alt:
            return "alt";
        case FrameKind::Opt:
            return "opt";
        case FrameKind::Loop:
            return "loop";
        case FrameKind::Par:
            return "par";
        case FrameKind::Critical:
            return "critical";
        case FrameKind::Break:
            return "break";
        case FrameKind::Seq:
            return "seq";
        case FrameKind::Strict:
            return "strict";
        case FrameKind::Neg:
            return "neg";
        case FrameKind::Assert:
            return "assert";
        case FrameKind::Ignore:
            return "ignore";
        case FrameKind::Consider:
            return "consider";
        default:
            return "group";
        }
    }

    /// Draws a sequence diagram's own parts, each as its own piece of SVG, from back to front: the
    /// lifelines, delays, frames, activations, coregions and messages, then the notes and the other
    /// marks.
    std::vector<std::string> sequence_svg(
        const SequenceGeometry& seq, const Theme& t, Markers& markers)
    {
        std::vector<std::string> out;
        const std::string& ink = t.edge;
        double small = t.small_font_size;
        TextOpts start;
        start.anchor = "start";
        TextOpts start_bold = start;
        start_bold.weight = "600";
        for (const auto& id : seq.lifelines.keys()) {
            const Lifeline& l = *seq.lifelines.find(id);
            out.push_back("<path class=\"dd-lifeline\" data-id=\"" + escape_xml(id) + "\" d=\"M"
                + num(l.x) + "," + num(l.top) + " V" + num(l.bottom) + "\" stroke=\"" + t.boundary
                + "\" stroke-width=\"1\" stroke-dasharray=\"5 4\"/>");
        }
        for (const auto& d : seq.delays) {
            out.push_back("<rect x=\"" + num(seq.left) + "\" y=\"" + num(d.y) + "\" width=\""
                + num(seq.right - seq.left) + "\" height=\"" + num(d.height) + "\" fill=\""
                + t.background + "\"/>");
            if (d.label && !d.label->empty()) {
                TextOpts o;
                o.italic = true;
                out.push_back(text(*d.label, { (seq.left + seq.right) / 2, d.y + d.height / 2 },
                    t.boundary_text, small, t, o));
            }
        }
        for (const auto& f : seq.frames) {
            const Box& b = f.box;
            std::string tag(frame_name(f.frame));
            double tag_w = text_width(tag, small, Face::InterSemiBold) + 18;
            std::string s = "<g class=\"dd-frame\"><rect x=\"" + num(b.x) + "\" y=\"" + num(b.y)
                + "\" width=\"" + num(b.width) + "\" height=\"" + num(b.height)
                + "\" fill=\"none\" stroke=\"" + ink + "\" stroke-width=\"1\"/>" + "<path d=\"M"
                + num(b.x) + "," + num(b.y + 20) + " H" + num(b.x + tag_w - 6) + " L"
                + num(b.x + tag_w) + "," + num(b.y + 14) + " V" + num(b.y) + "\" fill=\""
                + t.background + "\" stroke=\"" + ink + "\" stroke-width=\"1\"/>"
                + text(tag, { b.x + 6, b.y + 10 }, ink, small, t, start_bold);
            if (f.label && !f.label->empty()) {
                s += "<rect x=\"" + num(b.x + tag_w + 4) + "\" y=\"" + num(b.y + 2) + "\" width=\""
                    + num(text_width("[" + *f.label + "]", small) + 8) + "\" height=\"16\" fill=\""
                    + t.background + "\"/>"
                    + text(
                        "[" + *f.label + "]", { b.x + tag_w + 8, b.y + 10 }, ink, small, t, start);
            }
            for (const auto& sep : f.separators) {
                s += "<path d=\"M" + num(b.x) + "," + num(sep.y) + " H" + num(b.x + b.width)
                    + "\" stroke=\"" + ink + "\" stroke-dasharray=\"4 3\"/>";
                if (sep.label && !sep.label->empty()) {
                    s += text(
                        "[" + *sep.label + "]", { b.x + 8, sep.y + 10 }, ink, small, t, start);
                }
            }
            out.push_back(s + "</g>");
        }
        for (const auto& [element, box] : seq.activations) {
            out.push_back("<rect class=\"dd-activation\" x=\"" + num(box.x) + "\" y=\"" + num(box.y)
                + "\" width=\"" + num(box.width) + "\" height=\"" + num(box.height) + "\" fill=\""
                + t.surface + "\" stroke=\"" + ink + "\" stroke-width=\"1\"/>");
        }
        for (const auto& c : seq.coregions) {
            // Brackets that open towards each other, across the lifeline.
            const double w = 8, h = 6;
            out.push_back("<path class=\"dd-coregion\" d=\"M" + num(c.x - w) + "," + num(c.top + h)
                + " V" + num(c.top) + " H" + num(c.x + w) + " V" + num(c.top + h) + " M"
                + num(c.x - w) + "," + num(c.bottom - h) + " V" + num(c.bottom) + " H"
                + num(c.x + w) + " V" + num(c.bottom - h) + "\" fill=\"none\" stroke=\"" + ink
                + "\" stroke-width=\"1.4\"/>");
        }
        for (const auto& m : seq.messages) {
            // A create message is dashed with an open head, as a reply is.
            const bool open = m.style != MessageStyle::Sync || m.create;
            MarkerSpec spec { open ? "open" : "classic", ink, true };
            std::string id = spec.id(false);
            markers.add(id, [&] { return spec.def(false, t); });
            std::string dash
                = m.style == MessageStyle::Reply || m.create ? " stroke-dasharray=\"6 4\"" : "";
            out.push_back("<path class=\"dd-message\" d=\"" + path_d(m.points)
                + "\" fill=\"none\" stroke=\"" + ink + "\" stroke-width=\"1.2\"" + dash
                + " marker-end=\"url(#" + id + ")\"/>");
            // A lost message ends in a dot past its head; a found one starts from a dot.
            auto dot = [&](Point p) {
                return "<circle class=\"dd-message-end\" cx=\"" + num(p.x) + "\" cy=\"" + num(p.y)
                    + "\" r=\"4\" fill=\"" + ink + "\"/>";
            };
            if (m.points.size() >= 2) {
                const Point& a = m.points.front();
                const Point& b = m.points.back();
                const double dir = b.x >= a.x ? 1 : -1;
                if (m.to_end == MessageEnd::Lost) {
                    out.push_back(dot({ b.x + dir * 5, b.y }));
                }
                if (m.from_end == MessageEnd::Found) {
                    out.push_back(dot(a));
                }
            }
            if (m.text && !m.text->empty() && m.label) {
                auto lines = split(*m.text, '\n');
                for (std::size_t i = 0; i < lines.size(); ++i) {
                    out.push_back(
                        text(lines[i], { m.label->x, m.label->y + 8 + static_cast<double>(i) * 16 },
                            t.edge_text, small, t, start));
                }
            }
        }
        const NodeStyle& note = t.note;
        for (const auto& [b, body] : seq.notes) {
            out.push_back(shape_svg("note", b,
                "fill=\"" + note.fill + "\" stroke=\"" + note.stroke + "\" stroke-width=\"1\""));
            auto lines = split(body, '\n');
            for (std::size_t i = 0; i < lines.size(); ++i) {
                out.push_back(text(lines[i], { b.x + 8, b.y + 12 + static_cast<double>(i) * 16 },
                    note.text, small, t, start));
            }
        }
        for (const auto& [b, label] : seq.refs) {
            out.push_back("<rect x=\"" + num(b.x) + "\" y=\"" + num(b.y) + "\" width=\""
                + num(b.width) + "\" height=\"" + num(b.height) + "\" fill=\"" + t.background
                + "\" stroke=\"" + ink + "\"/>" + "<path d=\"M" + num(b.x) + "," + num(b.y + 18)
                + " H" + num(b.x + 30) + " L" + num(b.x + 36) + "," + num(b.y + 12) + " V"
                + num(b.y) + "\" fill=\"none\" stroke=\"" + ink + "\"/>"
                + text("ref", { b.x + 6, b.y + 9 }, ink, small, t, start_bold)
                + text(label, { b.x + b.width / 2, b.y + b.height / 2 + 4 }, ink, t.font_size, t));
        }
        for (const auto& [b, label] : seq.continuations) {
            out.push_back("<rect class=\"dd-continuation\" x=\"" + num(b.x) + "\" y=\"" + num(b.y)
                + "\" width=\"" + num(b.width) + "\" height=\"" + num(b.height) + "\" rx=\""
                + num(b.height / 2) + "\" fill=\"" + t.background + "\" stroke=\"" + ink + "\"/>"
                + text(label, b.center(), ink, t.font_size, t));
        }
        for (const auto& [b, body] : seq.invariants) {
            std::string s = "<rect class=\"dd-invariant\" x=\"" + num(b.x) + "\" y=\"" + num(b.y)
                + "\" width=\"" + num(b.width) + "\" height=\"" + num(b.height)
                + "\" rx=\"8\" fill=\"" + t.background + "\" stroke=\"" + ink + "\"/>";
            auto lines = split(body, '\n');
            for (std::size_t i = 0; i < lines.size(); ++i) {
                s += text(lines[i], { b.x + b.width / 2, b.y + 14 + static_cast<double>(i) * 16 },
                    ink, small, t);
            }
            out.push_back(s);
        }
        for (const auto& p : seq.destroys) {
            out.push_back("<path class=\"dd-destroy\" d=\"M" + num(p.x - 9) + "," + num(p.y - 9)
                + " L" + num(p.x + 9) + "," + num(p.y + 9) + " M" + num(p.x - 9) + ","
                + num(p.y + 9) + " L" + num(p.x + 9) + "," + num(p.y - 9) + "\" stroke=\"" + ink
                + "\" stroke-width=\"2\"/>");
        }
        TextOpts end;
        end.anchor = "end";
        for (const auto& c : seq.times) {
            out.push_back("<g class=\"dd-time\"><path d=\"" + path_d(c.tick) + "\" stroke=\"" + ink
                + "\" stroke-width=\"1\"/>"
                + text(c.text, { c.label.x + c.label.width, c.label.y + c.label.height / 2 },
                    t.edge_text, small, t, end)
                + "</g>");
        }
        for (const auto& c : seq.durations) {
            out.push_back("<g class=\"dd-duration\"><path d=\"" + path_d(c.bracket)
                + "\" fill=\"none\" stroke=\"" + ink + "\" stroke-width=\"1\"/>"
                + text(c.text, { c.label.x + c.label.width, c.label.y + c.label.height / 2 },
                    t.edge_text, small, t, end)
                + "</g>");
        }
        if (!seq.orderings.empty()) {
            MarkerSpec spec { "classic", ink, true };
            std::string id = spec.id(false);
            markers.add(id, [&] { return spec.def(false, t); });
            for (const auto& o : seq.orderings) {
                if (o.size() < 2) {
                    continue;
                }
                // The arrow sits halfway along the dotted line, pointing to what comes after.
                const Point mid { (o.front().x + o.back().x) / 2, (o.front().y + o.back().y) / 2 };
                out.push_back("<path class=\"dd-ordering\" d=\"" + path_d({ o.front(), mid })
                    + "\" fill=\"none\" stroke=\"" + ink
                    + "\" stroke-width=\"1\" stroke-dasharray=\"2 3\" marker-end=\"url(#" + id
                    + ")\"/>" + "<path d=\"" + path_d({ mid, o.back() })
                    + "\" fill=\"none\" stroke=\"" + ink
                    + "\" stroke-width=\"1\" stroke-dasharray=\"2 3\"/>");
            }
        }
        for (const auto& d : seq.dividers) {
            std::string label = d.label.value_or("");
            double w = text_width(label, small, Face::InterSemiBold) + 20;
            double cx = (seq.left + seq.right) / 2;
            std::string s = "<path d=\"M" + num(seq.left) + "," + num(d.y - 2) + " H"
                + num(seq.right) + " M" + num(seq.left) + "," + num(d.y + 2) + " H" + num(seq.right)
                + "\" stroke=\"" + ink + "\" stroke-width=\"1\"/>";
            if (!label.empty()) {
                TextOpts o;
                o.weight = "600";
                s += "<rect x=\"" + num(cx - w / 2) + "\" y=\"" + num(d.y - 10) + "\" width=\""
                    + num(w) + "\" height=\"20\" fill=\"" + t.divider_fill + "\" stroke=\"" + ink
                    + "\"/>" + text(label, { cx, d.y }, ink, small, t, o);
            }
            out.push_back(s);
        }
        return out;
    }

    // ── Decorations ──

    /// A style's value as a number, or `fallback` when it does not say.
    double style_number(const std::optional<Style>& style, std::string_view key, double fallback)
    {
        return Look { style, no_rules() }.number(key, fallback);
    }

    struct DecorationText {
        std::vector<std::string> lines;
        double size = 13;
    };

    /// A note's text wraps at 200 px; free text breaks only at newlines unless it has a width.
    DecorationText decoration_text(const Decoration& d, const Theme& t, std::optional<double> width)
    {
        bool note = d.kind == DecorationKind::Note;
        DecorationText out;
        out.size = style_number(d.style, "fontSize", note ? t.small_font_size : t.font_size);
        std::string body = d.text.value_or("");
        if (note || width) {
            out.lines = wrap_text(body, width.value_or(200), out.size);
        } else {
            out.lines = split(body, '\n');
        }
        return out;
    }

    /// The paint of a note, a box or a free text: what its style says over the defaults for its
    /// kind.
    Paint decoration_paint(const Decoration& d, const Theme& t)
    {
        const auto& st = d.style;
        auto is = [&](std::string_view key, std::string_view value) {
            const std::string* v = style_value(st, key);
            return v && *v == value;
        };
        auto font_style = js_to_int32(style_number(st, "fontStyle", 0));
        const NodeStyle& note = t.note;
        Paint p;
        switch (d.kind) {
        case DecorationKind::Note:
            p.fill = color(style_value(st, "fill"), note.fill);
            p.stroke = color(style_value(st, "stroke"), note.stroke);
            p.stroke_width = style_number(st, "strokeWidth", 1);
            p.text = color(style_value(st, "fontColor"), note.text);
            p.font_size = style_number(st, "fontSize", t.small_font_size);
            p.align = "left";
            p.vertical_align = "top";
            break;
        case DecorationKind::Text:
            p.fill = color(style_value(st, "fill"), "none");
            p.stroke = color(style_value(st, "stroke"), "none");
            p.stroke_width = style_number(st, "strokeWidth", 1);
            p.text = color(style_value(st, "fontColor"), t.edge_text);
            p.font_size = style_number(st, "fontSize", t.font_size);
            break;
        case DecorationKind::Box:
        case DecorationKind::Legend: // legend.cpp draws its frame as a box
            p.fill = color(style_value(st, "fill"), "none");
            p.stroke = color(style_value(st, "stroke"), t.boundary);
            p.stroke_width = style_number(st, "strokeWidth", 1.25);
            p.text = color(style_value(st, "fontColor"), t.boundary_text);
            p.font_size = style_number(st, "fontSize", t.small_font_size);
            p.bold = true;
            break;
        case DecorationKind::Arrow: // drawn by SceneBuilder::arrow_svg, never painted as a shape
            break;
        }
        // Boxes are dashed and rounded unless the style says otherwise.
        p.dashed = d.kind == DecorationKind::Box ? !is("dashed", "0") : is("dashed", "1");
        if (const std::string* pattern = style_value(st, "dashPattern");
            pattern && !pattern->empty()) {
            p.dash_pattern = *pattern;
        }
        p.rounded = d.kind == DecorationKind::Box ? !is("rounded", "0") : is("rounded", "1");
        const std::string* opacity = style_value(st, "opacity");
        p.opacity = opacity ? js_to_number(*opacity) / 100 : 1;
        p.bold = p.bold || is("bold", "1") || (font_style & 1) == 1;
        p.italic = is("italic", "1") || (font_style & 2) == 2;
        p.underline = (font_style & 4) == 4;
        p.strike = (font_style & 8) == 8;
        if (is("align", "left")) {
            p.align = "left";
        }
        if (is("align", "right")) {
            p.align = "right";
        }
        if (is("align", "center")) {
            p.align = "center";
        }
        if (is("verticalAlign", "top")) {
            p.vertical_align = "top";
        }
        if (is("verticalAlign", "middle")) {
            p.vertical_align = "middle";
        }
        if (is("verticalAlign", "bottom")) {
            p.vertical_align = "bottom";
        }
        return p;
    }

    /// The attributes of a decoration's group: its classes, its place in the view's list and its
    /// name.
    std::string decoration_attrs(const Decoration& d, std::size_t index)
    {
        std::string out = "class=\"dd-decoration dd-" + std::string(decoration_word(d.kind))
            + "\" data-decoration=\"" + std::to_string(index) + "\"";
        if (d.name) {
            out += " data-name=\"" + escape_xml(*d.name) + "\"";
        }
        return out;
    }

    /// Draws a box, a note or a free text.
    std::string decoration_svg(const Decoration& d, const DecorationGeometry& g, const Theme& t)
    {
        const Box& b = g.box;
        Paint p = decoration_paint(d, t);
        std::string out;
        if (d.kind == DecorationKind::Box) {
            out = "<rect x=\"" + num(b.x) + "\" y=\"" + num(b.y) + "\" width=\"" + num(b.width)
                + "\" height=\"" + num(b.height) + "\"" + (p.rounded ? " rx=\"8\"" : "") + " "
                + p.attrs() + "/>";
            if (d.text && !d.text->empty()) {
                TextOpts o;
                o.anchor = "start";
                o.weight = "600";
                o.italic = p.italic;
                o.underline = p.underline;
                o.strike = p.strike;
                out += text(*d.text, { b.x + 10, b.y + 14 }, p.text, p.font_size, t, o);
            }
            return out;
        }
        if (d.kind == DecorationKind::Note) {
            out = shape_svg("note", b, p.attrs());
        } else if (p.fill != "none" || p.stroke != "none") {
            out = "<rect x=\"" + num(b.x) + "\" y=\"" + num(b.y) + "\" width=\"" + num(b.width)
                + "\" height=\"" + num(b.height) + "\"" + (p.rounded ? " rx=\"6\"" : "") + " "
                + p.attrs() + "/>";
        }
        bool note = d.kind == DecorationKind::Note;
        std::optional<double> wrap = note ? std::optional<double>(b.width - 16)
            : d.width                     ? std::optional<double>(b.width - 8)
                                          : std::nullopt;
        DecorationText content = decoration_text(d, t, wrap);
        Box inner = note ? Box { b.x + 4, b.y + 4, b.width - 8, b.height - 8 } : b;
        return out + text_block(lines_of(content.lines, p.font_size, p.bold), inner, p, t);
    }

    const std::set<std::string, std::less<>> kC4Kinds { "person", "system", "container",
        "component" };

    /// The line a boundary writes after its name (SceneBuilder::stereotype), for `e` of the
    /// library kind `kind` (null for none): a UML kind's keyword line, else its classifiers, else
    /// with its kind's text a C4 kind's type or its kind's stereotype in brackets.
    std::optional<std::string> boundary_subtitle(
        const Element& e, const KindArt* kind, bool kind_text)
    {
        if (const std::string& n = notation_of(e, kind); is_uml(n)) {
            return uml_keyword_line(e, n, kind_text && kind ? kind->stereotype : kNoStereotype);
        }
        if (auto own = tech_line(e)) {
            return own;
        }
        if (!kind_text) {
            return std::nullopt;
        }
        if (kC4Kinds.count(e.kind)) {
            return "[" + e.kind + "]";
        }
        if (kind && kind->stereotype) {
            return "[" + *kind->stereotype + "]";
        }
        if (kind && kind->base && kC4Kinds.count(*kind->base)) {
            return "[" + *kind->base + "]";
        }
        return std::nullopt;
    }

    /// The title a container drawn as a boundary writes on one line, as render_scene names it:
    /// its kind's shape and hidden name (draw_nodes), its name as its notation gives it
    /// (name_as_notation), and its boundary_subtitle after it.
    std::string boundary_title(const Element& declared, const KindArt* kind, bool kind_text)
    {
        Element e = declared;
        if (kind) {
            if (kind->shape && !e.shape) {
                e.shape = kind->shape;
            }
            if (!declared.shape && !shows_name(e, kind)) {
                e.name.clear();
            }
        }
        name_as_notation(e, kind, kind_text);
        const std::optional<std::string> subtitle = boundary_subtitle(e, kind, kind_text);
        return subtitle && !subtitle->empty() ? e.name + " " + *subtitle : e.name;
    }

} // namespace

std::string relationship_notation(const Relationship& r, const std::vector<KindDef>& kinds,
    const std::optional<std::vector<LibraryUse>>& libraries)
{
    return r.kind ? library_named(libraries, relationship_kind_root(kinds, *r.kind))
                  : std::string();
}

std::optional<std::string> relationship_classifier_line(
    const Relationship& r, std::string_view notation)
{
    if (!is_uml(notation)) {
        return classifier_line(r.classifiers, "[", "]");
    }
    // A keyword dependency writes its keyword, then the line's classifiers.
    return classifier_line(
        uml_relationship_keyword(notation), r.classifiers, kOpenQuote, kCloseQuote);
}

std::optional<std::string> relationship_classifier_line(const Relationship& r,
    const std::vector<KindDef>& kinds, const std::optional<std::vector<LibraryUse>>& libraries)
{
    if (r.classifiers.empty() && !r.kind) {
        return std::nullopt;
    }
    return relationship_classifier_line(r, relationship_notation(r, kinds, libraries));
}

bool takes_body_fill(const Element& element, bool holds, const std::vector<KindDef>& declared_kinds,
    const KindResolver& library)
{
    const std::optional<KindArt> kind = library_kind(element, library);
    const KindArt* art = kind ? &*kind : nullptr;
    const std::string base
        = base_shape(element.shape || !kind ? element.shape : kind->shape, element.kind);
    if (base == "frame" || base == "swimlane") {
        return true; // with children or without
    }
    // A table has no body once the layout places rows in it, which this cannot tell: its row stays
    // hidden.
    if (!holds || base == "table") {
        return false;
    }
    const ContainerDrawing drawing = container_drawing(element, art, declared_kinds, base);
    return drawing == ContainerDrawing::Uml || drawing == ContainerDrawing::Compartments;
}

bool shows_compartment_lines(const Element& element, bool holds,
    const std::vector<KindDef>& declared_kinds, const KindResolver& library)
{
    if (!holds) {
        return true; // class_box draws them whatever the shape
    }
    const std::optional<KindArt> kind = library_kind(element, library);
    const KindArt* art = kind ? &*kind : nullptr;
    const std::string base
        = base_shape(element.shape || !kind ? element.shape : kind->shape, element.kind);
    if (base == "table") {
        return false;
    }
    // A boundary is a box of compartments once it has a line in one.
    const ContainerDrawing drawing = container_drawing(element, art, declared_kinds, base);
    return drawing == ContainerDrawing::Uml || drawing == ContainerDrawing::Compartments
        || drawing == ContainerDrawing::Boundary;
}

// ── Measure ────────────────────────────────────────────────────────────────────────────────────

Element with_kind(const Element& element, const std::optional<KindArt>& kind)
{
    if (element.shape || !kind || !kind->shape) {
        return element;
    }
    Element out = element;
    out.shape = kind->shape;
    return out;
}

Element with_kind(const Element& element, const KindResolver& kinds)
{
    if (element.shape) {
        return element;
    }
    return with_kind(element, library_kind(element, kinds));
}

LibraryArt notation_art(const LibraryArt& art, const std::optional<std::string>& notation)
{
    if (!notation || !art.notations) {
        return art;
    }
    auto drawn = art.notations(*notation);
    if (!drawn) {
        return art;
    }
    LibraryArt out = art;
    if (drawn->kinds) {
        out.kinds = std::move(drawn->kinds);
    }
    if (drawn->relationships) {
        out.relationships = std::move(drawn->relationships);
    }
    if (drawn->line_notations) {
        out.line_notations = std::move(drawn->line_notations);
    }
    return out;
}

/// The face render_scene draws `e`'s name in, as element_paint picks it from the element's inline
/// style (style blocks, which restyle it when drawn, are not known here): semibold Inter, or for
/// a styled element draw.io's Helvetica, bold when its style says so.
Face name_face(const Element& e)
{
    if (!e.style) {
        return Face::InterSemiBold;
    }
    return face_of(Look { e.style, no_rules() }.draws_bold(true), true);
}

Measure create_measure(
    const Theme& theme_in, const ShapeResolver& shapes, const KindResolver& kinds)
{
    const Theme theme = theme_in;
    Measure m;
    m.kind_bases = kind_bases(kinds);
    // As render_scene draws a container: its kind's shape unless it has its own, and the look of
    // its library kind and declared kinds, from one look-up of the library kind.
    // The theme is shared with the legend's measure, and by every copy of the Measure.
    const auto shared = std::make_shared<const Theme>(theme);
    m.container = [kinds, shared, font = theme.font_size, small = theme.small_font_size](
                      const Element& e, const std::vector<KindDef>& declared_kinds) {
        const std::optional<KindArt> kind = library_kind(e, kinds);
        const std::optional<std::string>& shape = e.shape || !kind ? e.shape : kind->shape;
        ContainerLook look { base_shape(shape, e.kind), kind_style(declared_kinds, e, kind) };
        // A UML element that holds others draws its keyword line and name in a header at its top
        // (uml_container_node), which its children keep their padding below: a package's in the
        // tab over its body, a state's over the line under it, the others' down to the name's last
        // line (a node's under its depth, which the layout adds from its look). The layout sizes
        // the name again in the font size its style blocks give it. Those that render_scene draws
        // otherwise (an inline style keeps an imported look) are left out.
        const KindArt* art = kind ? &*kind : nullptr;
        const std::string& notation = notation_of(e, art);
        const std::optional<std::string>& stereotype = kind ? kind->stereotype : kNoStereotype;
        const ContainerDrawing drawing = container_drawing(e, art, declared_kinds, look.shape);
        if (drawing == ContainerDrawing::Uml && look.shape != "table") {
            const bool folder = look.shape == "folder";
            const bool state = notation == "uml:state";
            const std::optional<std::string> keyword = uml_keyword_line(e, notation, stereotype);
            // Without its kind's stereotype (`kindText false`, which the layout reads from the
            // style blocks), its classifiers alone.
            const std::optional<std::string> plain
                = stereotype ? uml_keyword_line(e, notation, kNoStereotype) : keyword;
            // One line each, as lines_height counts them.
            const double name = font * kLineHeight;
            // Text_block's insets on both sides of the text, down to the tab's bottom, the state's
            // or its compartments; down to the text alone over the children.
            const bool lines = uml_container_lists(e, look.shape);
            const double insets = folder || state || lines ? 2 * kTextInset : kTextInset;
            auto tab = [&](const std::optional<std::string>& line) {
                return name + (line ? small * kLineHeight : 0) + insets;
            };
            look.tab = tab(keyword);
            look.tab_kind_text = look.tab - tab(plain);
            look.tab_name_size = font;
            // A tab or a state's line keeps its least depth; a title alone, none.
            look.tab_least = folder ? kFolderTabMin : state ? kStateHeaderMin : 0;
            // As wide as uml_container_node draws them: a folder's tab fits them with its indent
            // on each side; the others' start at its indent and keep as far from the right side,
            // or from a corner icon (uml_marks), and a state's are centred.
            look.head_name = text_width(e.name, font, face_of(true));
            look.head_keyword = keyword ? text_width(*keyword, small, face_of(false)) : 0;
            look.head_keyword_plain = plain ? text_width(*plain, small, face_of(false)) : 0;
            const bool icon = notation == "uml:component" || notation == "uml:artifact";
            const double indent = (folder ? kFolderTitleIndent : kUmlTitleIndent) + kTextInset;
            look.head_room = icon ? indent + kCornerMarkRoom : 2 * indent;
            if (lines) {
                const ClassContent c = class_content(e, art, notation, kNoStereotype);
                look.sections_height = c.corner_height() + c.sections_height();
                look.sections_width = std::max(c.sections_width(*shared), c.corner_room(*shared));
            }
        } else if (drawing == ContainerDrawing::Compartments) {
            // Its name and compartments as a class box draws them, in type no style block resizes:
            // `tab_name_size` 0.
            const ClassContent c = class_content(e, art, notation, stereotype);
            look.shape = "rect";
            look.tab = c.head_height();
            // What the keyword line takes when its kind's stereotype is all it says.
            look.tab_kind_text
                = stereotype && c.stereotype && e.classifiers.empty() ? kClassKeywordLine : 0;
            look.tab_least = 0;
            look.sections_height = c.sections_height();
            look.sections_width = c.box_size(*shared).width;
        } else if (drawing == ContainerDrawing::Boundary && look.shape != "table"
            && !(kind && kind->drawing && !kind->drawing->label_inside && !e.shape)) {
            // A dashed boundary without its kind's icon in the corner has its title on one line in
            // the theme's small type, and its shape in miniature after it when it shows one: as
            // wide as both. Its type is counted as its kind's text draws it, and without it for
            // `kindText false` (head_keyword_plain), which the layout reads.
            const bool miniature = shows_miniature(look.shape, draws_compartments(e, art));
            auto title = [&](bool kind_text) {
                return text_width(boundary_title(e, art, kind_text), small, Face::InterSemiBold);
            };
            look.head_name = title(true);
            look.head_keyword_plain = title(false);
            look.head_room
                = kBoundaryTitleIndent + (miniature ? kMiniatureRoom : kBoundaryTitleIndent);
        }
        return look;
    };
    // Neither lambda below copies the element through with_kind or looks its library kind up
    // twice: they run for every element on every re-layout.
    // An element with its own shape needs its library kind only when that shape names none.
    m.outline = [kinds](const Element& e) {
        return outline_of(e, e.shape ? std::nullopt : library_kind(e, kinds), kinds);
    };
    // `rules` is the element's style blocks' look, when the layout knows it (node_in_look).
    auto node_impl = [theme, shapes, kinds](const Element& element_in, const Style* rules) -> Size {
        // The library kind, once: its compartments and its notation are drawn whatever the
        // element's shape, as render_scene draws them.
        const std::optional<KindArt> kind = library_kind(element_in, kinds);
        // Its kind's text, unless its style turns it off (`kindText false`), as draw_nodes reads
        // it.
        const bool kind_text = draws_kind_text(element_in.style, rules);
        const std::optional<std::string>& kind_stereotype
            = kind && kind_text ? kind->stereotype : kNoStereotype;
        {
            const KindArt* art = kind ? &*kind : nullptr;
            if (draws_compartments(element_in, art)) {
                return class_content(element_in, art, notation_of(element_in, art), kind_stereotype)
                    .box_size(theme);
            }
        }
        // The kind's own size and hidden name, unless the element draws as a shape of its own (as
        // render_scene draws it).
        if (!element_in.shape && kind && kind->width && kind->height) {
            return { *kind->width, *kind->height };
        }
        Element element = with_kind(element_in, kind);
        if (!element_in.shape && !shows_name(element_in, kind ? &*kind : nullptr)) {
            element.name.clear();
        }
        name_as_notation(element, kind ? &*kind : nullptr, kind_text); // as render_scene does
        // A kind's drawing is sized as a library shape is; its layers do not change its size.
        auto art = !element_in.shape && kind && kind->drawing
            ? std::optional<ShapeArt>(drawing_frame(*kind->drawing))
            : art_of(element, shapes);
        const bool drawing = art && art->body && !art->body->empty(); // `art?.body` is truthy
        const Face face = name_face(element);
        // A name written over several lines is as wide as its widest line, as node_label draws it.
        const TextLines name = text_lines(element.name, face);
        const double name_w = name.widest_ems * theme.font_size;
        if (drawing && art->label_inside) {
            auto lines = wrap_text(
                element.name, std::max(80.0, art->width.value_or(100) - 16), theme.font_size, face);
            return { std::max(art->width.value_or(100), std::min(std::ceil(name_w + 24), 160.0)),
                std::max(art->height.value_or(80),
                    std::ceil(static_cast<double>(lines.size()) * theme.font_size * 1.25 + 24)) };
        }
        if (drawing) {
            // A drawing with its label underneath.
            Size icon = icon_size(*art);
            auto tech = tech_line(element);
            double text_w = std::max(name_w, tech ? text_width(*tech, theme.small_font_size) : 0);
            // A styled drawing has its name over it and no description (see library_node).
            const bool described = !element.style;
            double width = std::max(
                { 80.0, std::ceil(icon.width + 16), std::ceil(std::min(text_w, 200.0) + 16),
                    described ? description_width(element, 16, theme) : 0.0 });
            double lines = static_cast<double>(
                wrap_text(element.name, width - 16, theme.font_size, face).size());
            double height = std::ceil(icon.height + 12 + lines * theme.font_size * 1.25
                + (tech ? theme.small_font_size * 1.3 : 0)
                + (described ? description_height(element, width - 8, theme) : 0));
            return { width, height };
        }
        if (art && art->base && !art->base->empty()) {
            element.shape = art->base;
        }
        const std::string& notation = notation_of(element_in, kind);
        const std::string shape = element.shape.value_or(element.kind);
        const std::string base = base_shape(element.shape, element.kind);
        // A row's table makes room for it (to_layout_graph).
        if (base == "row") {
            return row_size(element, kind ? &*kind : nullptr, theme);
        }
        // The kind's look places the label as the element's style does (a pin's name below it).
        const Style& kind_look = kind ? kind->style : no_rules();
        if (base == "person" && !label_placement(element, "person", kind_look).outside()) {
            // A stick figure with the label underneath, as wide as the wider of the two. At the
            // theme's font the wrap width in render (width - 10) exceeds every line, so the name
            // breaks only at newlines.
            auto tech = tech_line(element);
            const double text_w
                = std::max(name_w, tech ? text_width(*tech, theme.small_font_size) : 0);
            const auto name_lines = static_cast<double>(name.count);
            double width
                = std::max({ 60.0, std::ceil(text_w + 16), description_width(element, 16, theme) });
            // As person_label_height(person_lines(…)) adds it up, without building the lines.
            double label = 8 + std::max(name_lines, 1.0) * theme.font_size * 1.25
                + (tech ? theme.small_font_size * 1.25 : 0)
                + description_height(element, std::max(20.0, width - 10), theme);
            return { width, std::ceil(kPersonFigureHeight + label) };
        }
        // Flow markers: start/end dots and fork/join bars are small; so is a port on an edge.
        if (base == "bar") {
            return { 120, 8 };
        }
        if (base == "port") {
            return { kPortSize, kPortSize };
        }
        // A push pin is small, as UML's lollipop is, its name below it.
        if (base == "pushpin") {
            return { 16, 40 };
        }
        // A frame holds other things: room for them under its name tab.
        if (base == "frame") {
            return { std::max(200.0, frame_tab_width(element.name, theme.font_size, face) + 20),
                120 };
        }
        // A lifeline: its name in the head and room below for the line.
        if (base == "lifeline") {
            return { std::max(100.0, std::ceil(name_w + 24)), 300 };
        }
        if (base == "circle" && element.name.empty()) {
            return { 28, 28 };
        }
        // A category set's circle; its name is written beside it (category_node), so its lines all
        // meet the circle itself.
        if (base == "category") {
            return { kCategoryDiameter, kCategoryDiameter };
        }
        // An exclusive arc is placed across its lines after layout (place_sets).
        if (base == "arc") {
            return { 0, 0 };
        }
        // A UML kind's keyword line («artifact») takes the place of the classifiers' line, over the
        // name.
        auto tech = is_uml(notation) ? uml_keyword_line(element, notation, kind_stereotype)
                                     : tech_line(element);
        // A lane draws its name in a header of its own depth (styled_container): on one line, at
        // the top or turned up its side, unless it has a header `size` at the top, which stacks the
        // lines. Read as element_paint reads them: the element's style over its kind's look.
        const bool lane = base == "swimlane";
        bool sideways = false;
        bool one_line = false;
        if (lane) {
            const Look look { element.style, kind_look };
            const ShapeParams params
                = shape_params_from([&](std::string_view k) { return look.get(k); });
            sideways = params.sideways;
            one_line = !params.size || params.sideways;
        }
        const double drawn_name_w
            = one_line && name.count > 1 ? text_width(element.name, theme.font_size, face) : name_w;
        double text_w = std::max(drawn_name_w, tech ? text_width(*tech, theme.small_font_size) : 0);
        double width = std::max(120.0, std::ceil(text_w + 32));
        // Each line of the name after the first adds a line's height, as text_block stacks them,
        // unless the name is drawn outside the shape or in a lane's header, which keeps its depth.
        // Where the label goes matters only to a name over several lines or a description.
        const bool described = !drawn_description(element).empty() && shows_description(base);
        const bool outside = (name.count > 1 || !drawn_description(element).empty())
            && label_placement(element, base, kind_look).outside();
        const double extra_lines = outside || lane
            ? 0
            : std::ceil(static_cast<double>(name.count - 1) * theme.font_size * 1.25);
        double height = (tech ? 64 : 52) + extra_lines;
        if (shape == "decision") {
            width = std::max(140.0, std::ceil(text_w * 1.6 + 24));
            height = 80 + extra_lines;
        } else if (shape == "person") {
            height += 18; // room for the figure above a label placed outside
        } else if (shape == "database" || shape == "cylinder") {
            height += 14;
        } else if (shape == "start" || shape == "end") {
            height = 44 + extra_lines;
        }
        // A lane or pool with its header down the left side (draw.io's horizontal=0) turns its name
        // up that side, so it is made tall enough to hold it there (styled_container); its
        // description goes in the body to the right of that header (draw_scene).
        double side_head = 0;
        if (sideways) {
            height = std::max(height, std::ceil(text_w + 24));
            side_head = kSwimlaneSideHead;
        }
        // Only the name is drawn outside a shape,
        if (outside) {
            return { width, height };
        }
        // or in a circle (`described`).
        const double factor = label_width_factor(base);
        // A diamond or an ellipse is fitted to a name over several lines below, as to a
        // description.
        if (!described && (factor == 1 || name.count == 1)) {
            return { width, height };
        }
        // Wrapped as node_label wraps it, in a box widened for it.
        if (factor == 1) {
            width = std::max(width, description_width(element, 32 + side_head, theme));
            return { width,
                height
                    + std::ceil(description_height(
                        element, std::max(20.0, width - 10 - side_head), theme)) };
        }
        // A diamond or an ellipse gives its text 3/4 of its width and narrows towards its top and
        // bottom, so it is made tall enough for the whole text block to fit inside its outline.
        if (described) {
            width = std::max(width, std::ceil(description_width(element, 10, theme) / factor));
        }
        const double wrap = std::max(20.0, factor * width - 10);
        auto lines = lines_of(
            wrap_text(element.name, wrap, theme.font_size, face), theme.font_size, is_bold(face));
        if (tech) {
            lines.push_back({ *tech, theme.small_font_size, false });
        }
        if (described) {
            append_description(lines, element, wrap, theme);
        }
        double widest = 0;
        for (const auto& l : lines) {
            widest = std::max(widest, l.width(element.style.has_value()));
        }
        const double text_h = lines_height(lines) + 8; // text_block's insets
        // The text's width, with a margin. Capped, so a word too long to wrap still runs past the
        // outline, as it runs past a box: the fit is for text that wraps.
        const double room = std::min(widest + 10, 0.9 * width);
        const double fit = base == "rhombus"
            ? text_h * width / (width - room) // |x|/W + |y|/H <= 1/2
            : text_h / std::sqrt(1 - (room / width) * (room / width));
        return { width, std::max(height, std::ceil(fit)) };
    };
    // One copy of the closure (and of the theme it holds), shared by both entry points and every
    // copy of the Measure; it has no state, so sharing it is safe.
    auto node = std::make_shared<const decltype(node_impl)>(std::move(node_impl));
    m.node = [node](const Element& e) { return (*node)(e, nullptr); };
    m.node_in_look = [node](const Element& e, const Style& rules) { return (*node)(e, &rules); };
    m.decoration = [theme](const Decoration& d) -> Size {
        DecorationText content = decoration_text(d, theme, std::nullopt);
        double widest = 0;
        for (const auto& l : content.lines) {
            widest = std::max(widest, text_width(l, content.size));
        }
        double lines = static_cast<double>(std::max<std::size_t>(content.lines.size(), 1));
        if (d.kind == DecorationKind::Note) {
            return { std::max(60.0, std::ceil(widest + 24)),
                std::ceil(lines * content.size * 1.25 + 16) };
        }
        return { std::ceil(widest + 8), std::ceil(lines * content.size * 1.25 + 8) };
    };
    m.legend = [shared, shapes, kinds](const Decoration& d, const ResolvedView& view) {
        return legend_size(d, view, *shared, shapes, kinds);
    };
    m.edge_label = [theme](const Relationship& r,
                       const std::optional<std::string>& line) -> std::optional<Size> {
        // The classifiers (or a kind's keyword) are drawn alone when there is no label.
        const bool labelled = r.label && !r.label->empty();
        if (!labelled && !line) {
            return r.label ? std::optional<Size>(Size { 8, 16 }) : std::nullopt;
        }
        double tech = line ? text_width(*line, theme.small_font_size) : 0;
        double name = 0;
        std::size_t lines = 1;
        if (labelled) {
            // Each line of the label alone, read in place (this runs on every layout).
            const TextLines label = text_lines(*r.label, Face::Inter);
            name = label.widest_ems * theme.small_font_size;
            lines = label.count;
        }
        const double extra = static_cast<double>(lines - 1) * theme.small_font_size * 1.25;
        return Size { std::ceil(std::max(name, tech) + 8),
            (labelled && line ? 30.0 : 16.0) + extra };
    };
    return m;
}

// ── Scene ──────────────────────────────────────────────────────────────────────────────────────

namespace {

    /// The library kinds a view's elements are written with, and the colours of those that have
    /// their own: part of the kind's look, over the theme as a declared kind's look is.
    struct SceneKinds {
        std::map<std::string, KindArt, std::less<>> art;
        std::map<std::string, Style, std::less<>> colours;
    };

    /// A style of just these colours, each when given.
    Style colour_style(const std::optional<std::string>& fill,
        const std::optional<std::string>& stroke, const std::optional<std::string>& text)
    {
        Style s;
        if (fill) {
            s.set("fill", *fill);
        }
        if (stroke) {
            s.set("stroke", *stroke);
        }
        if (text) {
            s.set("fontColor", *text);
        }
        return s;
    }

    /// Looks up each library kind the view uses once: its drawing and its colours. A kind built on
    /// another takes that one's colours when it sets none itself, and its stereotype when it has
    /// none.
    SceneKinds scene_kinds(const ResolvedView& view, const RenderOptions& options)
    {
        SceneKinds out;
        if (!options.kinds) {
            return out;
        }
        for (const auto& e : view.elements) {
            if (e.kind.find(':') == std::string::npos || out.art.count(e.kind)) {
                continue;
            }
            auto kind = options.kinds(e.kind);
            if (!kind) {
                continue;
            }
            // A shape used as a kind, or a kind built on another of its library's, is drawn as the
            // kind it names: that kind's colours and stereotype when it has none of its own.
            if (kind->base && kind->base->find(':') != std::string::npos) {
                if (auto base = options.kinds(*kind->base)) {
                    if (!kind->fill && !kind->stroke && !kind->text) {
                        kind->fill = base->fill;
                        kind->stroke = base->stroke;
                        kind->text = base->text;
                    }
                    if (!kind->stereotype) {
                        kind->stereotype = base->stereotype;
                    }
                }
            }
            if (kind->fill || kind->stroke || kind->text) {
                out.colours.emplace(e.kind, colour_style(kind->fill, kind->stroke, kind->text));
            }
            out.art.emplace(e.kind, std::move(*kind));
        }
        return out;
    }

    /// The kind each element's notation is drawn by (`uml:class` whatever the library's alias).
    const std::string& notation_in(
        const std::map<std::string, KindArt, std::less<>>& kinds, const Element& e)
    {
        auto it = kinds.find(e.kind);
        return it != kinds.end() && !it->second.notation.empty() ? it->second.notation : e.kind;
    }

    /// The theme a view is drawn in, with the rules the renderer adds under the theme's own, from
    /// the theme's colours (a rule the theme has for the kind itself wins, as the later of two as
    /// specific), made safe to write in attributes.
    Theme scene_theme(Theme theme, const ResolvedView& view,
        const std::map<std::string, KindArt, std::less<>>& kinds)
    {
        // Whether the theme has a rule of its own for exactly this kind.
        auto theme_has_kind_rule = [&](std::string_view kind) {
            return std::ranges::any_of(theme.rules, [&](const StyleRule& r) {
                return r.target == StyleTarget::Elements && !r.tag && r.kind && *r.kind == kind;
            });
        };
        std::vector<StyleRule> under;
        // UML's initial node, fork and join are solid in the text colour, its final node a ring.
        // BPMN's pools and lanes are drawn on the page, in the text colour, so the tasks in them
        // stand out.
        const NodeStyle ink = theme.base;
        std::set<std::string, std::less<>> done;
        for (const auto& e : view.elements) {
            if (!done.insert(e.kind).second || theme_has_kind_rule(e.kind)) {
                continue;
            }
            const std::string& n = notation_in(kinds, e);
            if (n == "uml:initial" || n == "uml:fork" || n == "uml:join" || n == "uml:junction") {
                under.push_back({ StyleTarget::Elements, e.kind, std::nullopt,
                    colour_style(ink.text, ink.text, ink.text) });
            } else if (n == "uml:final" || n == "uml:flowfinal" || n == "uml:shallowhistory"
                || n == "uml:deephistory" || n == "uml:entrypoint" || n == "uml:exitpoint"
                || n == "uml:terminate" || n == "bpmn:pool" || n == "bpmn:lane") {
                under.push_back({ StyleTarget::Elements, e.kind, std::nullopt,
                    colour_style(theme.background, ink.text, ink.text) });
            }
        }
        theme.rules.insert(theme.rules.begin(), std::make_move_iterator(under.begin()),
            std::make_move_iterator(under.end()));
        return attribute_safe(std::move(theme));
    }

    /// The kinds a view is drawn with and its theme. The theme is chosen before the kinds are
    /// looked up, so the host's resolvers are called theme first.
    struct SceneStyle {
        SceneKinds kinds;
        Theme theme;
    };

    /// The kinds and the theme a scene is drawn with. The theme is the one in the options, or else
    /// the view's.
    SceneStyle scene_style(const ResolvedView& view, const RenderOptions& options)
    {
        Theme theme = options.theme ? *options.theme : theme_for(view, options.themes);
        SceneKinds kinds = scene_kinds(view, options);
        Theme styled = scene_theme(std::move(theme), view, kinds.art);
        return { std::move(kinds), std::move(styled) };
    }

    /// The theme's tag rules but `external`'s (its predefined styles, and its kind-and-tag rules),
    /// which take the tag step of the document's order.
    std::vector<StyleRule> tag_step_rules_of(const Theme& t)
    {
        std::vector<StyleRule> out;
        std::ranges::copy_if(t.rules, std::back_inserter(out), takes_tag_step);
        return out;
    }

    /// The tags the theme's tag-step rules name, and those of them whose rules give an element a
    /// text colour.
    struct StepTags {
        std::set<std::string, std::less<>> all, text;
    };

    /// Collects those tags from the rules.
    StepTags step_tags_of(const std::vector<StyleRule>& rules)
    {
        StepTags out;
        for (const StyleRule& r : rules) {
            out.all.insert(*r.tag);
            if (r.target == StyleTarget::Elements && r.style.find("fontColor")) {
                out.text.insert(*r.tag);
            }
        }
        return out;
    }

    /// An item of the back layer, with the box it covers when it is a node's or a box's.
    struct BackItem {
        std::string svg;
        std::optional<Box> box;
    };

    /// The frame round everything a scene draws, padding included.
    struct SceneFrame {
        double min_x = 0, min_y = 0, width = 0, height = 0;
    };

    /// render_scene's work, for one view: its styling, then its nodes, lines and decorations in
    /// their layers, then the scene. With `sample_markers` (a legend's samples), no background is
    /// drawn, no item carries the class and id by which hosts pick the diagram's elements, lines
    /// and decorations, and the markers the lines use go to `sample_markers` (once by id) in place
    /// of a `<defs>` of the scene's own.
    class SceneBuilder {
    public:
        SceneBuilder(const ResolvedView& view, const Geometry& geometry,
            const RenderOptions& options, MarkerDefs* sample_markers);
        SceneBuilder(const SceneBuilder&) = delete; // the rule indexes point into its members
        SceneBuilder& operator=(const SceneBuilder&) = delete;

        /// The scene, once: building moves the layers out.
        [[nodiscard]] SvgScene build() &&;

    private:
        // ── Styling ──
        [[nodiscard]] const KindArt* kind_art(const Element& e) const;
        /// The notation the element is drawn by, as notation_in finds it.
        [[nodiscard]] const std::string& notation(const Element& e) const
        {
            return notation_in(kinds_, e);
        }
        [[nodiscard]] const RuleIndex* between(std::span<const std::string> tags) const;
        [[nodiscard]] bool theme_sets_text(const Element& e) const;
        [[nodiscard]] Style rules_for(const Element& e);
        [[nodiscard]] NodeStyle theme_paint(const Element& e) const;
        // `kind_text`: whether the element writes its kind's text (draws_kind_text).
        [[nodiscard]] const std::optional<std::string>& kind_stereotype(
            const Element& e, bool kind_text) const;
        [[nodiscard]] const Style& kind_look(const Element& e) const;
        [[nodiscard]] bool side_alone(const Element& e, const Paint& p) const;
        [[nodiscard]] std::optional<std::string> stereotype(const Element& e, bool kind_text) const;
        [[nodiscard]] std::string drawn_base(const Element& e);

        // ── What the nodes need from each other ──
        void find_structure();
        [[nodiscard]] std::string row_svg(
            const Element& e, const Box& b, const Style& rules, const NodeStyle& palette);
        [[nodiscard]] std::span<const Box> kids_of(std::string_view id);
        [[nodiscard]] std::string turn_attr(std::string_view id, const Box& box) const;
        [[nodiscard]] Box drawn_bounds(std::string_view id, const Box& part) const;
        [[nodiscard]] const LoopFlows& loop_flows();
        void mark_under_frames();

        // ── Frame ──
        [[nodiscard]] SceneFrame measure_frame();

        // ── Layers ──
        /// Adds a drawing to the back layer. `b` is the room it takes, which place_filled_frames
        /// goes by. Without one, no frame is taken to hold it or be held by it.
        void add_back(std::string svg, std::optional<Box> b = std::nullopt)
        {
            back_.push_back({ std::move(svg), b });
        }
        void add_node(std::size_t i, std::string svg, const Box& b);
        void push_frame(const Element& e, const Box& b, const Paint& p, std::string svg);
        void place_filled_frames();

        // ── Nodes ──
        void draw_back_decorations();
        void draw_groups();
        void draw_nodes();
        void draw_container(const Element& declared, const Element& element, const KindArt* library,
            const Box& box, const std::string& attrs, const Style& rules, const NodeStyle& palette,
            bool kind_text);
        // `kind_text`: whether the element writes its kind's text (draws_kind_text).
        void draw_node(std::size_t index, const Element& declared, const Element& element,
            const KindArt* library, const Box& box, const std::string& attrs, const Style& rules,
            const NodeStyle& palette, bool kind_text);
        void draw_front_decorations();
        /// An arrow between decorations along `points`, its heads' markers added.
        std::string arrow_svg(const Decoration& d, const std::vector<Point>& points);

        // ── UML interfaces ──
        void find_interfaces();
        [[nodiscard]] std::optional<std::string> interface_outline(
            const Element& e, const Box& b, std::string ball, const std::string& paint);
        void interface_label_side(const Element& e, const Box& b, Paint& p) const;

        // ── Lines ──
        [[nodiscard]] const Element* source_of(const ElementId& id);
        [[nodiscard]] bool is_activity(const Element& e) const;
        [[nodiscard]] const LineNotation* line_notation_for(const Relationship& r);
        [[nodiscard]] Style line_rules(const Relationship& r, const RelationshipEnd& source_end,
            const RelationshipEnd& target_end);
        [[nodiscard]] const std::string& line_notation(const Relationship& r);
        [[nodiscard]] const std::pair<RelationshipEnd, RelationshipEnd>* end_preset(
            const Relationship& r);
        void draw_sequence();
        void draw_relationships();
        void draw_attachments();
        void draw_connectors();

        [[nodiscard]] SvgScene assemble(const SceneFrame& frame);

        const ResolvedView& view_;
        const Geometry& geometry_;
        const RenderOptions& options_;
        MarkerDefs* sample_markers_;
        const bool sample_;
        // A legend's samples add the markers they draw with to this scene's.
        MarkerDefs legend_markers_;

        // Styling.
        const SceneStyle style_;
        const std::map<std::string, KindArt, std::less<>>& kinds_ = style_.kinds.art;
        const std::map<std::string, Style, std::less<>>& kind_colours_ = style_.kinds.colours;
        const Theme& t_ = style_.theme;
        // An element's style blocks over its kind's own look (a declared kind's style, or a
        // built-in kind's notation). The look is the same for every element written with that kind,
        // so it is worked out once per kind.
        std::map<std::string, Style, std::less<>> kind_looks_;
        const KindBaseResolver bases_;
        const RuleIndex rule_index_;
        // The theme's rules, the lowest layer but for its predefined styles (below): under a
        // declared kind's look and the document's rules. An item with an inline style (an import's)
        // is drawn as draw.io draws it, without them.
        const RuleIndex theme_index_;
        // The theme's tag rules but `external`'s (its predefined styles, and its kind-and-tag
        // rules) take the tag step of the document's order: after the kind's look and the
        // document's `*` and kind blocks, before its tag blocks, in the theme's own order among
        // themselves.
        const std::vector<StyleRule> tag_step_rules_;
        const RuleIndex tag_step_index_;
        // The tags those rules name, and those whose rules give an element a text colour: that
        // colour is for text on the style's fill, as every theme rule's is, so a label drawn on the
        // canvas does not take it (kCanvasText).
        const StepTags step_tags_;
        const bool document_sets_text_;

        // What the nodes need from each other.
        std::set<std::string, std::less<>> parents_;
        // A library shape's base is looked up once per shape, not once per element drawn with it.
        std::map<std::string, std::optional<std::string>, std::less<>> art_bases_;
        // Each element's drawn base, worked out once for find_structure, measure_frame and
        // mark_under_frames, which walk view.elements in order.
        std::vector<std::string> drawn_bases_;
        // The rows the layout placed in their tables (place_rows); a table with none is drawn as
        // any container, and a row outside one as its text.
        std::set<std::string_view, std::less<>> tables_;
        // A table draws all its rows (parts of a composite row too) with one marks column, its
        // widest.
        std::unordered_map<std::string_view, double> columns_;
        // A table's key area (its kind's keyArea): a line above its first row out of it, under the
        // rows that state the fact (draw_in_notation put them first).
        std::set<std::string_view, std::less<>> key_lines_;
        // A port drawn as one has its name outside its owner, which may reach past everything else.
        // Placed once while measuring the frame, and drawn with the nodes.
        std::unordered_map<std::string_view, PortLabel> port_labels_;
        // The flow round every loop's body, worked out on the first loop drawn.
        std::optional<LoopFlows> flows_;
        // Each container's children's boxes, gathered the first time a header asks for them.
        std::optional<std::unordered_map<std::string_view, std::vector<Box>>> kid_boxes_;
        // A UML interface drawn as a ball is a ball where the lines that provide it end and a
        // socket where the lines that require it end, a ball in a socket when both do
        // (UML 2.5.1, 10.4.4 and 11.2.4). Its lines are plain then. One drawn as a box of its
        // members takes a provided line as a realization instead. Worked out once, before the
        // nodes, which draw the balls and sockets, and only when the view has an interface
        // (find_interfaces).
        struct InterfaceLines {
            std::vector<const Relationship*> provided, required;
        };
        std::unordered_map<std::string_view, InterfaceLines> interface_lines_;
        // What an interface does to a line to it: the look it gives it, over its library kind's
        // look and under its declared kinds' (line_rules), and the socket round a ball that the
        // line ends on.
        struct SocketEnd {
            Point centre;
            double r = 0;
            std::string svg; // the socket, drawn by the first line from its side
        };
        struct ToInterface {
            std::span<const std::pair<std::string_view, std::string_view>> look;
            std::optional<SocketEnd> socket;
        };
        // The looks an interface gives a line to it: plain to a ball or a socket, a realization to
        // a box.
        static constexpr std::array<std::pair<std::string_view, std::string_view>, 2> kPlainLine {
            { { "dashed", "0" }, { "endArrow", "none" } }
        };
        static constexpr std::array<std::pair<std::string_view, std::string_view>, 3> kRealization {
            { { "dashed", "1" }, { "endArrow", "block" }, { "endFill", "0" } }
        };
        std::unordered_map<std::string_view, ToInterface> to_interface_;
        // Only a pin places a child where the layout left the header: without one there is nothing
        // to gather.
        std::optional<bool> pinned_;
        // Whether each element goes into the back layer under a frame that encloses it.
        std::vector<bool> under_frame_;
        // A library kind's facts, asked for once a kind and only for its sets.
        std::map<std::string, std::vector<FactSpec>, std::less<>> kind_facts_;
        const std::vector<FactSpec> no_facts_;

        // Layers. Note connectors get a layer of their own over `back`, so no filled container or
        // frame hides them.
        std::vector<std::string> connectors_, front_, edges_;
        std::vector<BackItem> back_;
        // Frames written in the DSL with a filled body, placed once every boxed back-layer item is
        // in.
        std::vector<BackItem> filled_frames_;
        Markers markers_;

        // Lines.
        // A relationship's style blocks over its kind's look, which is the same for every
        // relationship of that kind and so is worked out once per kind, as for elements.
        std::map<std::string, Style, std::less<>> line_looks_;
        // The elements by id, built on the first line that states facts: only those read their
        // source.
        std::unordered_map<std::string_view, const Element*> by_id_;
        // What a library kind draws from a line's ends and facts, once per kind as well.
        std::map<std::string, std::optional<LineNotation>, std::less<>> kind_notations_;
        // The notation each relationship kind comes down to, and the ends a kind presets, worked
        // out once per kind.
        std::map<std::string, std::string, std::less<>> line_notations_;
        std::map<std::string, std::optional<std::pair<RelationshipEnd, RelationshipEnd>>,
            std::less<>>
            end_presets_;
    };

    /// Works out what the whole scene shares: the kinds, the theme and the indexes of the style
    /// rules.
    SceneBuilder::SceneBuilder(const ResolvedView& view, const Geometry& geometry,
        const RenderOptions& options, MarkerDefs* sample_markers)
        : view_(view)
        , geometry_(geometry)
        , options_(options)
        , sample_markers_(sample_markers)
        , sample_(sample_markers != nullptr)
        , style_(scene_style(view, options))
        , bases_(kind_bases(options.kinds))
        , rule_index_(view.styles, view.kinds, bases_)
        , theme_index_(t_.rules, view.kinds, bases_)
        , tag_step_rules_(tag_step_rules_of(t_))
        , tag_step_index_(tag_step_rules_, view.kinds, bases_)
        , step_tags_(step_tags_of(tag_step_rules_))
        , document_sets_text_(std::ranges::any_of(
              view.styles, [](const StyleRule& r) { return r.style.find("fontColor") != nullptr; }))
    {
    }

    // ── Styling ──

    /// The library kind of an element, if it has one.
    const KindArt* SceneBuilder::kind_art(const Element& e) const
    {
        auto it = kinds_.find(e.kind);
        return it == kinds_.end() ? nullptr : &it->second;
    }

    /// Only an item with a tag the theme's tag-step rules name reads them (an instance's tags hold
    /// those of what it is an instance of too, views_c4); the others are styled by the document's
    /// rules alone.
    const RuleIndex* SceneBuilder::between(std::span<const std::string> tags) const
    {
        if (std::ranges::none_of(
                tags, [&](const std::string& g) { return step_tags_.all.contains(g); })) {
            return nullptr;
        }
        return &tag_step_index_;
    }

    /// Whether a tag of the element has a tag-step rule of the theme that gives it a text colour.
    /// An instance's tags hold those of what it is an instance of too (views_c4).
    bool SceneBuilder::theme_sets_text(const Element& e) const
    {
        return std::ranges::any_of(
            e.tags, [&](const std::string& tag) { return step_tags_.text.contains(tag); });
    }

    /// What the style rules say of an element, from the weakest to the strongest: the theme's rules
    /// without their colours (theme_paint gives those), its library kind's colours, the look of its
    /// kind, what its facts add, and the document's style blocks. The theme's tag-step rules come
    /// after the document's `*` and kind blocks and before its tag blocks. An element with a style
    /// of its own (an imported one) skips the theme's rules and the kind's colours.
    Style SceneBuilder::rules_for(const Element& e)
    {
        auto look = kind_looks_.find(e.written_kind());
        if (look == kind_looks_.end()) {
            look = kind_looks_.emplace(e.written_kind(), kind_style(view_.kinds, e, options_.kinds))
                       .first;
        }
        // The look the element's facts add to its library kind's (a key attribute's underline),
        // over the kind's and under the style blocks.
        std::optional<Style> with_facts;
        if (!e.facts.empty()) {
            if (auto kind = kinds_.find(e.kind); kind != kinds_.end()) {
                for (const auto& [fact, style] : kind->second.fact_styles) {
                    if (fact_holds(e.facts, fact)) {
                        if (!with_facts) {
                            with_facts = look->second;
                        }
                        for (const auto& [k, v] : style) {
                            with_facts->set(k, v);
                        }
                    }
                }
            }
        }
        const Style& look_of_kind = with_facts ? *with_facts : look->second;
        if (e.style) {
            return rule_style(rule_index_, e, look_of_kind);
        }
        // The theme's other keys (a line width, dashes) lie under the kind's look; its colours are
        // the element's palette (theme_paint), which a rule's colour overrides.
        Style base = rule_style(theme_index_, e, Style { });
        for (const char* key : { "fill", "stroke", "fontColor" }) {
            base.erase(key);
        }
        if (auto own = kind_colours_.find(e.kind); own != kind_colours_.end()) {
            for (const auto& [k, v] : own->second) {
                base.set(k, v);
            }
        }
        for (const auto& [k, v] : look_of_kind) {
            base.set(k, v);
        }
        const RuleIndex* theme_tags = between(e.tags);
        if (!theme_sets_text(e)) {
            return rule_style(rule_index_, e, std::move(base), theme_tags);
        }
        // A label on the canvas takes the text colour the document gives the element without the
        // theme's predefined styles (a `*` block's, a tag block's), or labelText.
        std::string canvas; // "" for labelText
        if (document_sets_text_) {
            const Style without = rule_style(rule_index_, e, base);
            if (const std::string* c = without.find("fontColor")) {
                canvas = *c;
            }
        } else if (const std::string* c = base.find("fontColor")) {
            canvas = *c;
        }
        Style out = rule_style(rule_index_, e, std::move(base), theme_tags);
        out.set(std::string(kCanvasText), std::move(canvas));
        return out;
    }

    /// The fill, line and text colour the theme's rules give an element.
    NodeStyle SceneBuilder::theme_paint(const Element& e) const
    {
        const Style s = rule_style(theme_index_, e, Style { });
        // A rule's value is escaped here; the fallback is `t_.base`, which attribute_safe escaped.
        auto pick = [&](std::string_view key, const std::string& fallback) {
            const std::string* v = s.find(key);
            if (!v || v->empty() || !is_plain_paint(*v)) {
                return fallback;
            }
            std::string out = *v;
            escape_in_place(out);
            return out;
        };
        return NodeStyle { pick("fill", t_.base.fill), pick("stroke", t_.base.stroke),
            pick("fontColor", t_.base.text) };
    }

    /// A uml kind's own stereotype, from its library («dataType»).
    const std::optional<std::string>& SceneBuilder::kind_stereotype(
        const Element& e, bool kind_text) const
    {
        if (!kind_text) {
            return kNoStereotype;
        }
        auto it = kinds_.find(e.kind);
        return it != kinds_.end() ? it->second.stereotype : kNoStereotype;
    }

    /// Whether `p`, the element's paint, puts its label at a side that is said over an above or
    /// below from further down: a UML accept time's name is below it, and `labelPosition right` in
    /// a style block, or in a kind declared on it, still means beside it. What says both, or says
    /// its above or below over the side, means the corner.
    bool SceneBuilder::side_alone(const Element& e, const Paint& p) const
    {
        if ((p.label_position != "left" && p.label_position != "right")
            || (p.vertical_label_position != "top" && p.vertical_label_position != "bottom")) {
            return false;
        }
        bool vertical = false; // said from the top layer down to this one
        auto says_side = [&](const Style& layer) {
            vertical = vertical || layer.find("verticalLabelPosition");
            return layer.find("labelPosition") != nullptr;
        };
        if (e.style && says_side(*e.style)) {
            return !vertical;
        }
        if (says_side(rule_style(rule_index_, e, Style { }, e.style ? nullptr : between(e.tags)))) {
            return !vertical;
        }
        for (const std::string& name : e.declared_kinds) { // the nearest first
            const auto kind = std::ranges::find(view_.kinds, name, &KindDef::name);
            if (kind != view_.kinds.end() && says_side(kind->style)) {
                return !vertical;
            }
        }
        // The library kind's look, which says both when it says a side; under it the theme's `*`
        // and kind blocks, which an inline style leaves out.
        return !vertical && !e.style && !kind_look(e).find("labelPosition")
            && !rule_style(theme_index_, e, Style { }).find("verticalLabelPosition");
    }

    /// A library kind's look (a pin's label below it), as measure reads it.
    const Style& SceneBuilder::kind_look(const Element& e) const
    {
        auto it = kinds_.find(e.kind);
        return it != kinds_.end() ? it->second.style : no_rules();
    }

    /// The line at an element's name that says what it is (boundary_subtitle): its UML keywords, or
    /// its technology or C4 kind in brackets. Nothing when it has none.
    std::optional<std::string> SceneBuilder::stereotype(const Element& e, bool kind_text) const
    {
        auto it = kinds_.find(e.kind);
        return boundary_subtitle(e, it != kinds_.end() ? &it->second : nullptr, kind_text);
    }

    /// The base shape an element is drawn as, as draw_nodes works it out: its library kind's shape
    /// when it has none, a library shape by the base it is drawn on.
    std::string SceneBuilder::drawn_base(const Element& e)
    {
        auto kind = kinds_.find(e.kind);
        const auto& shape = !e.shape && kind != kinds_.end() ? kind->second.shape : e.shape;
        if (shape && shape->find(':') != std::string::npos && options_.shapes) {
            auto it = art_bases_.find(*shape);
            if (it == art_bases_.end()) {
                auto art = options_.shapes(*shape);
                it = art_bases_.emplace(*shape, art ? art->base : std::nullopt).first;
            }
            if (it->second) {
                return base_shape(it->second, e.kind);
            }
        }
        return base_shape(shape, e.kind);
    }

    // ── What the nodes need from each other ──

    /// Works out what drawing needs to know of all elements before the first is drawn: which ones
    /// hold others, the base shape of each, and the tables with the width of their marks column and
    /// the line under their key area.
    void SceneBuilder::find_structure()
    {
        for (const auto& e : view_.elements) {
            if (e.parent && !view_.is_port(e.id)) {
                parents_.insert(*e.parent);
            }
        }
        drawn_bases_.reserve(view_.elements.size());
        for (const auto& e : view_.elements) {
            drawn_bases_.push_back(drawn_base(e));
        }
        // A group the view draws round its members (`in`) is drawn as a container is; a category
        // set and an arc hold lines, and an element in one leaves it as it is (the check warns).
        {
            std::set<std::string_view, std::less<>>
                held; // ids something is `in`, each looked at once
            for (const auto& e : view_.elements) {
                if (!view_.is_port(e.id)) {
                    for (const auto& g : e.member_of) {
                        if (!view_.is_port(g) && geometry_.nodes.contains(g)) {
                            held.insert(g);
                        }
                    }
                }
            }
            for (std::size_t i = 0; i < view_.elements.size(); ++i) {
                if (const auto& e = view_.elements[i]; held.count(e.id) && !parents_.count(e.id)) {
                    if (const std::string& base = drawn_bases_[i];
                        base != "category" && base != "arc") {
                        parents_.insert(e.id);
                    }
                }
            }
        }
        for (const auto& [row, table] : geometry_.row_tables) {
            tables_.insert(table);
        }
        for (const auto& e : view_.elements) {
            if (auto table = geometry_.row_tables.find(e.id); table != geometry_.row_tables.end()) {
                double& column = columns_[table->second];
                column = std::max(
                    column, row_marks(e, kind_art(e)).mark_column(kind_art(e), t_.small_font_size));
            }
        }
        if (!tables_.empty()) {
            std::set<std::string_view, std::less<>> keyed; // tables whose key area has a row so far
            std::unordered_map<std::string_view, const Element*> tables_by_id;
            for (const auto& e : view_.elements) {
                if (tables_.count(e.id)) {
                    tables_by_id.emplace(e.id, &e);
                }
            }
            auto by_id = [&](std::string_view id) -> const Element* {
                auto it = tables_by_id.find(id);
                return it == tables_by_id.end() ? nullptr : it->second;
            };
            for (const auto& e : view_.elements) {
                auto table = geometry_.row_tables.find(e.id);
                if (table == geometry_.row_tables.end() || !e.parent
                    || *e.parent != table->second) {
                    continue;
                }
                const Element* owner = by_id(table->second);
                const KindArt* kind = owner ? kind_art(*owner) : nullptr;
                if (!kind || !kind->key_area) {
                    continue;
                }
                if (fact_holds(e.facts, *kind->key_area)) {
                    keyed.insert(table->second);
                } else if (keyed.erase(table->second)) {
                    key_lines_.insert(e.id);
                }
            }
        }
    }

    /// Draws a row of a table, with the line that ends the key area when the row is the first after
    /// it.
    std::string SceneBuilder::row_svg(
        const Element& e, const Box& b, const Style& rules, const NodeStyle& palette)
    {
        const KindArt* kind = kind_art(e);
        auto table = geometry_.row_tables.find(e.id);
        const double column = table != geometry_.row_tables.end()
            ? columns_[table->second]
            : row_marks(e, kind).mark_column(kind, t_.small_font_size);
        std::string out
            = NodePainter { .e = e, .t = t_, .rules = rules, .palette = palette }.table_row(
                kind, column, b);
        if (key_lines_.count(e.id)) {
            if (const Box* drawn = geometry_.nodes.find(table->second)) {
                const Box box = upright_beside(geometry_, e.id, *drawn);
                const Paint p = element_paint(e, t_, rules, &palette);
                out += "<path d=\"M" + num(box.x) + "," + num(b.y) + " H" + num(box.x + box.width)
                    + "\" fill=\"none\" stroke=\"" + p.stroke + "\" stroke-width=\"1\"/>";
            }
        }
        return out;
    }

    /// The boxes of a container's children, for a header that keeps clear of them. Empty when
    /// nothing in the view is pinned, since layout then left the room.
    std::span<const Box> SceneBuilder::kids_of(std::string_view id)
    {
        if (!pinned_) {
            pinned_ = std::ranges::any_of(view_.view.hints,
                [](const LayoutHint& h) { return std::holds_alternative<PinAtHint>(h); });
        }
        if (!*pinned_) {
            return { };
        }
        if (!kid_boxes_) {
            kid_boxes_.emplace();
            kid_boxes_->reserve(parents_.size());
            for (const auto& kid : view_.elements) {
                if (kid.parent && !view_.is_port(kid.id)) {
                    if (const Box* k = geometry_.nodes.find(kid.id)) {
                        (*kid_boxes_)[*kid.parent].push_back(
                            upright_beside(geometry_, *kid.parent, *k));
                    }
                }
            }
        }
        auto it = kid_boxes_->find(id);
        return it == kid_boxes_->end() ? std::span<const Box> { }
                                       : std::span<const Box> { it->second };
    }

    /// The flows of the view's loops, worked out when the first loop is drawn.
    const LoopFlows& SceneBuilder::loop_flows()
    {
        if (!flows_) {
            flows_.emplace(view_);
        }
        return *flows_;
    }

    /// Frames go behind the nodes, so a node drawn before a frame and round it (a draw.io rectangle
    /// with a umlFrame stacked on it) would hide it from the front layer. Such a node goes into the
    /// back layer instead, in its place there, under the frame: draw.io's stacking for an import,
    /// and the same for a pinned frame written in the DSL. A frame is told by its drawn base, so
    /// one that a library kind draws as its own art is not one here.
    void SceneBuilder::mark_under_frames()
    {
        under_frame_.assign(view_.elements.size(), false);
        if (std::ranges::find(drawn_bases_, "frame") == drawn_bases_.end()) {
            return;
        }
        std::vector<Box> later_frames; // the frames after the element looked at, walking back
        for (std::size_t i = view_.elements.size(); i-- > 0;) {
            const auto& e = view_.elements[i];
            const Box* b = geometry_.nodes.find(e.id);
            if (!b) {
                continue;
            }
            if (drawn_bases_[i] == "frame") {
                if (const double* turn = geometry_.rotations.find(e.id)) {
                    later_frames.push_back(b->rotated(*turn));
                } else {
                    later_frames.push_back(*b);
                }
                continue;
            }
            // A set and an arc are drawn as lines round what they hold, a turned node is left as it
            // is.
            if (later_frames.empty() || drawn_bases_[i] == "category" || drawn_bases_[i] == "arc"
                || parents_.count(e.id) || view_.is_port(e.id) || geometry_.row_tables.count(e.id)
                || geometry_.rotations.find(e.id)) {
                continue;
            }
            under_frame_[i]
                = std::ranges::any_of(later_frames, [&](const Box& f) { return f.within(*b); });
        }
    }

    // ── Frame ──

    /// The attribute that turns a node with its label about the middle of its box, or nothing when
    /// it is not turned.
    std::string SceneBuilder::turn_attr(std::string_view id, const Box& box) const
    {
        const double* turn = geometry_.rotations.find(id);
        return turn ? " transform=\"rotate(" + num(*turn) + " " + num(box.x + box.width / 2) + " "
                + num(box.y + box.height / 2) + ")\""
                    : std::string();
    }

    /// The room `part`, drawn with the node `id` before its turn, takes once turned with it.
    Box SceneBuilder::drawn_bounds(std::string_view id, const Box& part) const
    {
        const double* turn = geometry_.rotations.find(id);
        const Box* about = geometry_.nodes.find(id);
        if (!turn || !about) {
            return part;
        }
        const Point c = part.center().rotated(about->center(), *turn);
        return Box { c.x - part.width / 2, c.y - part.height / 2, part.width, part.height }.rotated(
            *turn);
    }

    /// Measures what the scene covers: everything drawn, with turned nodes, tabs and names that
    /// reach past their boxes. Pinned nodes can sit at negative coordinates, so this is not only
    /// the layout's size.
    SceneFrame SceneBuilder::measure_frame()
    {
        std::vector<Box> boxes { { 0, 0, geometry_.width, geometry_.height } };
        for (const auto& id : geometry_.nodes.keys()) {
            const double* turn = geometry_.rotations.find(id);
            boxes.push_back(
                turn ? geometry_.nodes.find(id)->rotated(*turn) : *geometry_.nodes.find(id));
        }
        // A container frame's tab can reach past its box, and a category set's name is beside its
        // box.
        for (std::size_t i = 0; i < view_.elements.size(); ++i) {
            const auto& e = view_.elements[i];
            const std::string& base = drawn_bases_[i];
            // Its name as draw_nodes draws it: none when its kind hides one not written.
            const KindArt* drawn_kind = base == "category" ? kind_art(e) : nullptr;
            // One with children is drawn as their container, its name inside.
            if (!e.name.empty() && base == "category" && !parents_.count(e.id)
                && (e.shape || !drawn_kind || shows_name(e, drawn_kind))) {
                if (const Box* b = geometry_.nodes.find(e.id)) {
                    boxes.push_back({ b->x + b->width + kCategoryNameGap, b->y,
                        text_width(e.name, t_.small_font_size) + 2, b->height });
                }
            }
            if (!parents_.count(e.id)) {
                continue;
            }
            auto kind = kinds_.find(e.kind);
            if (base_shape(!e.shape && kind != kinds_.end() ? kind->second.shape : e.shape, e.kind)
                != "frame") {
                continue;
            }
            if (const Box* frame = geometry_.nodes.find(e.id)) {
                const Paint p = element_paint(e, t_, rules_for(e));
                boxes.push_back(drawn_bounds(e.id,
                    frame_container_tab(
                        *frame, frame_container_name(e), p.font_size, p.label_face(), p.shape)));
            }
        }
        for (const auto& r : geometry_.edges) {
            for (const auto& p : r.points) {
                boxes.push_back({ p.x, p.y, 0, 0 });
            }
            if (r.label) {
                boxes.push_back(*r.label);
            }
        }
        const auto turns = view_.ports.empty() ? std::unordered_map<std::string_view, Point> { }
                                               : port_turns(view_, geometry_);
        for (const auto& e : view_.elements) {
            if (!e.parent || !view_.is_port(e.id)) {
                continue;
            }
            const Box* port = geometry_.nodes.find(e.id);
            const Box* owner = geometry_.nodes.find(*e.parent);
            if (!port || !owner) {
                continue;
            }
            // Beside a port drawn as one, and beside a symbol whose kind sets its size (a UML pin),
            // whatever shape the document draws it as: that shape keeps the port's size
            // (to_layout_graph), too small for its name. A library kind built on `port` without a
            // size, drawn as another shape, is that shape holding its name.
            if (e.kind != kPortKind) {
                const KindArt* kind = kind_art(e);
                if (!kind
                    || (!(kind->width && kind->height)
                        && base_shape(kind->shape, kind->base.value_or(e.kind)) != "port")) {
                    continue;
                }
            }
            const auto turn = turns.find(e.id);
            // Beside the port before it turns with its owner, as the port's own transform turns it.
            std::optional<Point> bend;
            if (turn != turns.end()) {
                const double* degrees = geometry_.rotations.find(e.id);
                bend = turn->second.rotated(port->center(), degrees ? -*degrees : 0);
            }
            PortLabel label = place_port_label(e, *port, upright_beside(geometry_, e.id, *owner),
                element_paint(e, t_, rules_for(e)), bend);
            if (label.inside) {
                if (const Element* holder = source_of(*e.parent)) {
                    label.owner_text = element_paint(*holder, t_, rules_for(*holder)).text;
                }
            }
            boxes.push_back(drawn_bounds(e.id, label.ink));
            port_labels_.emplace(e.id, std::move(label));
        }
        if (const auto& seq = geometry_.sequence) {
            for (const auto& f : seq->frames) {
                boxes.push_back(f.box);
            }
            for (const auto& n : seq->notes) {
                boxes.push_back(n.first);
            }
            for (const auto& r : seq->refs) {
                boxes.push_back(r.first);
            }
            for (const auto& c : seq->continuations) {
                boxes.push_back(c.first);
            }
            for (const auto& i : seq->invariants) {
                boxes.push_back(i.first);
            }
            for (const auto& c : seq->times) {
                boxes.push_back(c.label);
            }
            for (const auto& c : seq->durations) {
                boxes.push_back(c.label);
            }
            for (const auto& m : seq->messages) {
                for (const auto& p : m.points) {
                    boxes.push_back({ p.x, p.y, 0, 0 });
                }
                if (m.label) {
                    boxes.push_back(*m.label);
                }
            }
            boxes.push_back({ seq->left, 0, seq->right - seq->left, geometry_.height });
        }
        for (const auto& d : geometry_.decorations) {
            boxes.push_back(d.box);
            for (const auto& p : d.connector) {
                boxes.push_back({ p.x, p.y, 0, 0 });
            }
        }
        for (const auto& line : geometry_.attachments) {
            for (const auto& p : line) {
                boxes.push_back({ p.x, p.y, 0, 0 });
            }
        }
        constexpr double inf = std::numeric_limits<double>::infinity();
        double min_x = inf, min_y = inf, max_x = -inf, max_y = -inf;
        for (const auto& b : boxes) {
            min_x = std::min(min_x, b.x);
            min_y = std::min(min_y, b.y);
            max_x = std::max(max_x, b.x + b.width);
            max_y = std::max(max_y, b.y + b.height);
        }
        const double pad = options_.padding;
        min_x -= pad;
        min_y -= pad;
        return { min_x, min_y, max_x + pad - min_x, max_y + pad - min_y };
    }

    // ── Layers ──

    /// A node's drawing, in the front layer unless it goes under a frame.
    void SceneBuilder::add_node(std::size_t i, std::string svg, const Box& b)
    {
        if (under_frame_[i]) {
            add_back(std::move(svg), b);
        } else {
            front_.push_back(std::move(svg));
        }
    }

    /// Puts a container frame in the back layer. One written in the DSL with a filled body waits in
    /// filled_frames_ for place_filled_frames. An imported (styled) one, or one without a filled
    /// body, goes to the back at once, as draw.io stacks it.
    void SceneBuilder::push_frame(const Element& e, const Box& b, const Paint& p, std::string svg)
    {
        const Box room = drawn_bounds(e.id, b);
        if (e.style || p.shape.body_fill.empty()) {
            add_back(std::move(svg),
                room); // a styled (imported) frame keeps its place, as draw.io stacks it
        } else {
            filled_frames_.push_back({ std::move(svg), room });
        }
    }

    /// A filled frame goes just after the last back-layer item that encloses it, and the items it
    /// encloses that were before that move to just after it, in their order: its body hides nothing
    /// it holds and nothing around it hides the frame. Every other item keeps its place.
    void SceneBuilder::place_filled_frames()
    {
        for (auto& frame : filled_frames_) {
            const Box& b = *frame.box;
            std::size_t after = 0; // one past the last encloser
            for (std::size_t i = 0; i < back_.size(); ++i) {
                if (back_[i].box && b.within(*back_[i].box)) {
                    after = i + 1;
                }
            }
            const auto at = back_.begin() + static_cast<std::ptrdiff_t>(after);
            // Before `at`: the others, then what the frame encloses, which then follows the frame.
            // An item with exactly the frame's box counts as enclosing it, so it stays under the
            // frame.
            const auto held = std::stable_partition(back_.begin(), at, [&](const BackItem& item) {
                return !(item.box && item.box->within(b) && !b.within(*item.box));
            });
            back_.insert(held, std::move(frame));
        }
    }

    // ── Nodes ──

    /// Boxes sit behind the nodes, note connectors over that back layer; notes and text in front.
    void SceneBuilder::draw_back_decorations()
    {
        const auto& decorations = view_.view.decorations;
        for (const auto& g : geometry_.decorations) {
            if (g.index >= decorations.size()) {
                continue;
            }
            const Decoration& d = decorations[g.index];
            if (d.kind == DecorationKind::Box) {
                add_back("<g " + (sample_ ? "class=\"dd-sample\"" : decoration_attrs(d, g.index))
                        + ">" + decoration_svg(d, g, t_) + "</g>",
                    g.box);
            } else if (g.connector.size() >= 2 && d.kind != DecorationKind::Arrow) {
                connectors_.push_back("<path class=\"dd-note-connector\" d=\"" + path_d(g.connector)
                    + "\" fill=\"none\" stroke=\"" + t_.boundary
                    + "\" stroke-width=\"1\" stroke-dasharray=\"4 3\"/>");
            }
        }
    }

    /// Draws the view's groups as dashed boundaries with their names.
    void SceneBuilder::draw_groups()
    {
        for (const auto& group : view_.groups) {
            const std::string id = group_node_id(group.id);
            if (const Box* box = geometry_.nodes.find(id)) {
                add_back("<g class=\"dd-group\" data-id=\"" + escape_xml(group.id) + "\""
                        + turn_attr(id, *box) + ">"
                        + boundary(group.name, std::nullopt, *box, t_, "2 3") + "</g>",
                    drawn_bounds(id, *box));
            }
        }
    }

    /// Draws the elements, each with the style, palette and kind it ends up with, as a port, a
    /// container or a node.
    void SceneBuilder::draw_nodes()
    {
        for (std::size_t index = 0; index < view_.elements.size(); ++index) {
            const Element& declared = view_.elements[index];
            const Box* box = geometry_.nodes.find(declared.id);
            if (!box) {
                continue;
            }
            Element element = declared;
            const KindArt* library = nullptr;
            if (auto kind = kinds_.find(element.kind); kind != kinds_.end()) {
                library = &kind->second;
                if (kind->second.shape && !element.shape) {
                    element.shape = kind->second.shape;
                }
                if (!declared.shape && !shows_name(element, &kind->second)) {
                    element.name.clear();
                }
            }
            const Style rules = rules_for(element);
            const bool kind_text = draws_kind_text(element.style, &rules);
            if (!sample_) {
                // A legend's sample has no name or type of its own.
                name_as_notation(element, library, kind_text);
            }
            const NodeStyle palette = theme_paint(element);
            std::string attrs = sample_
                ? "class=\"dd-sample\""
                : "class=\"dd-node\" data-id=\"" + escape_xml(element.id) + "\"";
            attrs += turn_attr(element.id, *box);
            if (parents_.count(element.id)) {
                draw_container(declared, element, library, *box, attrs, rules, palette, kind_text);
            } else {
                draw_node(
                    index, declared, element, library, *box, attrs, rules, palette, kind_text);
            }
        }
    }

    /// A table with its rows and a row in one first; container_drawing says how any other is drawn.
    void SceneBuilder::draw_container(const Element& declared, const Element& element,
        const KindArt* library, const Box& box, const std::string& attrs, const Style& rules,
        const NodeStyle& palette, bool kind_text)
    {
        const Box room = drawn_bounds(element.id, box);
        const NodePainter painter { .e = element, .t = t_, .rules = rules, .palette = palette };
        const std::string base = base_shape(element.shape, element.kind);
        if (base == "table" && tables_.count(element.id)) {
            add_back("<g " + attrs + ">" + painter.table_box(box) + "</g>", room);
            return;
        }
        if (geometry_.row_tables.count(element.id)) {
            front_.push_back("<g " + attrs + ">" + row_svg(element, box, rules, palette) + "</g>");
            return;
        }
        const KindArt* kind = library;
        switch (container_drawing(declared, kind, view_.kinds, base)) {
        case ContainerDrawing::Frame: {
            const Paint p = painter.paint();
            push_frame(element, box, p,
                "<g " + attrs + ">" + frame_node(element, box, p, t_, true) + "</g>");
            return;
        }
        case ContainerDrawing::LoopLimits: {
            const Paint p = painter.paint();
            add_back("<g " + attrs + ">"
                    + loop_container(element, box, loop_flows().body(element.id, geometry_), p, t_)
                    + "</g>",
                room);
            return;
        }
        case ContainerDrawing::Styled: {
            std::optional<bool> side_header;
            if (auto lane = geometry_.lanes.find(element.id); lane != geometry_.lanes.end()) {
                side_header = lane->second;
            }
            add_back("<g " + attrs + ">"
                    + painter.styled_container(
                        box, side_header, [&] { return kids_of(element.id); })
                    + (library ? bpmn_extras(declared, library->notation, box, view_, t_)
                               : std::string())
                    + "</g>",
                room);
            return;
        }
        case ContainerDrawing::Uml: {
            const std::string& n = notation_of(element, kind);
            add_back("<g " + attrs + ">"
                    + painter.uml_container_node(n, kind, base, box,
                        uml_keyword_line(element, n, kind_stereotype(element, kind_text)))
                    + "</g>",
                room);
            return;
        }
        case ContainerDrawing::KindOutline:
            add_back("<g " + attrs + ">"
                    + painter.styled_container(
                        box, std::nullopt, [&] { return kids_of(element.id); })
                    + "</g>",
                room);
            return;
        case ContainerDrawing::Compartments: {
            const Paint p = painter.paint();
            push_frame(element, box, p,
                "<g " + attrs + ">"
                    + painter.class_box(kind, box, notation_of(element, kind),
                        kind_stereotype(element, kind_text), p, true)
                    + (library ? c4_extras(declared, library->notation, box, t_) : std::string())
                    + "</g>");
            return;
        }
        case ContainerDrawing::Boundary:
            break;
        }
        // A kind with a drawing of its own draws it in the frame's corner (AWS's groups and a
        // service with children, a Google Cloud product with children), unless its label goes
        // inside the drawing or a style block gives the element a shape (resolve_view copies a
        // style block's shape onto the element).
        std::optional<ShapeArt> icon;
        if (!declared.shape && library && library->drawing && !library->drawing->label_inside) {
            icon = draw_kind(*library->drawing, facts_of(declared), rules);
        }
        const std::optional<std::string> subtitle = stereotype(element, kind_text);
        // Without a drawing of its own, the outline it would have on its own, in miniature in
        // the top right corner, where the title leaves room for it and no child covers it.
        std::string miniature;
        const bool compartments = draws_compartments(element, kind);
        if (!icon && shows_miniature(base, compartments)) {
            const std::string title
                = subtitle && !subtitle->empty() ? element.name + " " + *subtitle : element.name;
            const Point at { box.x + box.width - kCornerMarkInset - kMiniatureWidth,
                box.y + kCornerMarkInset };
            const double title_end = box.x + kBoundaryTitleIndent
                + text_width(title, t_.small_font_size, Face::InterSemiBold);
            // boundary moves the title along its header row when a child covers it, and the
            // corner is in that row: a child in it leaves no miniature.
            const Box header_row { box.x, box.y, box.width, kBoundaryHeader };
            if (title_end + kMiniatureGap <= at.x && box.height >= 2 * kMiniatureHeight
                && !reaches_into(header_row, kids_of(element.id))) {
                miniature = miniature_svg(base, compartments, at, painter.paint());
            }
        }
        add_back("<g " + attrs + ">"
                + boundary(
                    element.name, subtitle, box, t_, "6 4", rules,
                    [&] { return kids_of(element.id); }, icon ? &*icon : nullptr)
                + miniature
                + (library ? c4_extras(declared, library->notation, box, t_) : std::string())
                + "</g>",
            room);
    }

    /// A node that holds nothing: by its kind's drawing, its shape, or its notation's outline.
    void SceneBuilder::draw_node(std::size_t index, const Element& declared, const Element& element,
        const KindArt* library, const Box& box, const std::string& attrs, const Style& rules,
        const NodeStyle& palette, bool kind_text)
    {
        // A row in its table is one line of it, whatever compartments its kind declares.
        if (geometry_.row_tables.count(element.id)) {
            front_.push_back("<g " + attrs + ">" + row_svg(element, box, rules, palette) + "</g>");
            return;
        }
        const NodePainter painter { .e = element, .t = t_, .rules = rules, .palette = palette };
        if (const KindArt* kind = kind_art(element); draws_compartments(element, kind)) {
            add_node(index,
                "<g " + attrs + ">"
                    + painter.class_box(kind, box, notation_of(element, kind),
                        kind_stereotype(element, kind_text), painter.paint())
                    + (library ? c4_extras(declared, library->notation, box, t_) : std::string())
                    + "</g>",
                box);
            return;
        }
        // A kind with a drawing of its own is drawn from it, by the element's facts and style: the
        // rules', and its own (what the blocks of a draw.io import make), which wins.
        std::optional<ShapeArt> art;
        if (!declared.shape && library && library->drawing) {
            if (element.style && !element.style->empty()) {
                Style looks = rules;
                for (const auto& [k, v] : *element.style) {
                    looks.set(k, v);
                }
                art = draw_kind(*library->drawing, facts_of(declared), looks);
            } else {
                art = draw_kind(*library->drawing, facts_of(declared), rules);
            }
        } else {
            art = art_of(element, options_.shapes);
        }
        const auto port_label_of = port_labels_.find(element.id);
        if (art && art->body && !art->body->empty() && port_label_of != port_labels_.end()) {
            // A port drawn as a library drawing: the drawing fills the port, its name beside it.
            // No `iconBackground` tile or stretched `aspect`: at a port's size only the drawing
            // reads.
            front_.push_back("<g " + attrs + "><svg x=\"" + num(box.x) + "\" y=\"" + num(box.y)
                + "\" width=\"" + num(box.width) + "\" height=\"" + num(box.height)
                + "\" viewBox=\"" + escape_xml(art_view_box(*art))
                + "\" preserveAspectRatio=\"xMidYMid meet\" overflow=\"visible\">"
                + recolor(*art, element.style) + "</svg>"
                + port_label(port_label_of->second, painter.paint(), t_) + "</g>");
            return;
        }
        if (art && art->body && !art->body->empty()) {
            add_node(index,
                "<g " + attrs + ">" + painter.library_node(box, *art)
                    + (library ? bpmn_extras(declared, library->notation, box, view_, t_)
                               : std::string())
                    + "</g>",
                box);
            return;
        }
        Paint p = painter.paint();
        std::string shape = base_shape(art && art->base ? art->base : element.shape, element.kind);
        // A port, whatever shape draws it (a stick figure or a frame included), is its shape at the
        // port's size with its name beside it.
        if (port_label_of != port_labels_.end()) {
            front_.push_back("<g " + attrs + ">"
                + shape_svg(shape, box, p.attrs(), p.rounded, p.shape)
                + (declared.shape ? std::string()
                                  : uml_marks(notation(element), box, p.stroke, p.fill, t_))
                + port_label(port_label_of->second, p, t_) + "</g>");
            return;
        }
        // Whether a person is a stick figure changes its size, so it is decided as layout measured
        // it: by the element's own style and its kind's look, not by style blocks, which measure
        // cannot see.
        if (shape == "person" && !label_placement(element, shape, kind_look(element)).outside()) {
            add_node(index, "<g " + attrs + ">" + person_node(element, box, p, t_) + "</g>", box);
            return;
        }
        if (shape == "frame") {
            // A frame encloses other nodes, so it goes behind them and the edges.
            push_frame(element, box, p,
                "<g " + attrs + ">" + frame_node(element, box, p, t_, false) + "</g>");
            return;
        }
        if (shape == "row") {
            add_node(
                index, "<g " + attrs + ">" + row_svg(element, box, rules, palette) + "</g>", box);
            return;
        }
        if (shape == "category") {
            const std::vector<FactSpec>* specs = &no_facts_;
            if (options_.kind_facts && element.kind.find(':') != std::string::npos) {
                auto it = kind_facts_.find(element.kind);
                if (it == kind_facts_.end()) {
                    it = kind_facts_.emplace(element.kind, options_.kind_facts(element.kind)).first;
                }
                specs = &it->second;
            }
            CategoryLook look = category_look(declared, *specs);
            // A union's lines share their source, its subtype.
            if (auto end = view_.shared_ends.find(element.id); end != view_.shared_ends.end()) {
                look.is_union = !end->second.target;
            }
            if (const EdgeRoute* stem = geometry_.stems.find(element.id)) {
                edges_.push_back(category_stem(element.id, stem->points, t_, look));
            }
            front_.push_back(
                "<g " + attrs + ">" + category_node(element, box, p, t_, look) + "</g>");
            return;
        }
        if (shape == "arc") {
            if (const ArcGeometry* arc = geometry_.arcs.find(element.id)) {
                front_.push_back("<g " + attrs + ">" + arc_node(*arc, p) + "</g>");
            }
            return;
        }
        if (shape == "swimlane") {
            // An empty swimlane (a lane or a column with nothing in it yet) has its name in its
            // header band, as one that holds some does, not in the middle of the box; its
            // classifiers and description, which nothing covers, go in the body. When the box is
            // too short for the name turned up a left-hand header (a style block's horizontal=0,
            // which measure cannot see), the name goes in a header at the top instead. A draw.io
            // swimlane (one with a `size`) keeps the header its drawing gives it: its box is the
            // drawing's, not one measure chose.
            Element lane = element;
            lane.shape = shape;
            std::optional<bool> side_header;
            if (p.shape.sideways && !p.shape.size
                && box.height < text_width(element.name, p.font_size, p.label_face()) + 8) {
                side_header = false;
            }
            const bool sideways = p.shape.sideways && !side_header;
            const double head = sideways
                ? std::min(p.shape.size.value_or(kSwimlaneSideHead), box.width)
                : std::min(p.shape.size.value_or(26.0), box.height);
            const Box body = sideways ? Box { box.x + head, box.y, box.width - head, box.height }
                                      : Box { box.x, box.y + head, box.width, box.height - head };
            std::vector<Line> lines;
            if (auto tech = tech_line(element)) {
                lines.push_back({ *tech, t_.small_font_size, false });
            }
            append_description(lines, element, std::max(20.0, body.width - 10), t_);
            Paint q = p;
            q.vertical_align = "top";
            add_node(index,
                "<g " + attrs + ">"
                    + NodePainter { .e = lane, .t = t_, .rules = rules, .palette = palette }
                        .styled_container(box, side_header)
                    + (lines.empty() || body.width <= 0 || body.height <= 0
                            ? std::string()
                            : text_block(lines, body, q, t_))
                    + (library ? bpmn_extras(declared, library->notation, box, view_, t_)
                               : std::string())
                    + "</g>",
                box);
            return;
        }
        if (shape == "lifeline") {
            // Activation bars and messages sit on the lifeline, so it goes behind them.
            add_back("<g " + attrs + ">" + lifeline_node(element, box, p, t_) + "</g>", box);
            return;
        }
        if (side_alone(declared, p)) {
            p.vertical_label_position = "middle";
        }
        const std::string& n = notation(element);
        const std::string paint = p.attrs();
        std::string outline = declared.shape ? std::string() : uml_outline(n, box, paint, p.stroke);
        if (outline.empty()) {
            outline = shape_svg(shape, box, paint, p.rounded, p.shape);
        }
        Box named = box; // what a name whose place the style says keeps clear of
        if (shape == "interface") {
            const bool placed = !p.vertical_label_position.empty() || !p.label_position.empty();
            if (auto drawn = interface_outline(declared, box, outline, paint)) {
                outline = std::move(*drawn);
                if (const auto lines = interface_lines_.find(declared.id);
                    placed && lines != interface_lines_.end() && !lines->second.provided.empty()) {
                    named = Box { box.x - kSocketGap, box.y - kSocketGap,
                        box.width + 2 * kSocketGap, box.height + 2 * kSocketGap };
                }
            }
            // The name goes under the ball, or beside it when a line or a socket is under it.
            if (!placed) {
                interface_label_side(declared, box, p);
            }
        }
        if (p.double_border && box.width > 12 && box.height > 12) {
            // The inner outline 4 apart, the same shape and unfilled.
            const Box inner { box.x + 4, box.y + 4, box.width - 8, box.height - 8 };
            outline += shape_svg(
                shape, inner, replace_fill(paint, "fill=\"none\""), p.rounded, p.shape);
        }
        // A folder's marks go on its body, under its tab, as uml_container_node puts them.
        Box marked = box;
        if (shape == "folder") {
            const double tab = p.shape.tab_width || p.shape.tab_height
                ? folder_tab(box, p.shape).height
                : std::min(kFolderOutlineTab, box.height);
            marked = Box { box.x, box.y + tab, box.width, box.height - tab };
        }
        const std::string marks
            = declared.shape ? std::string() : uml_marks(n, marked, p.stroke, p.fill, t_);
        add_node(index,
            "<g " + attrs + ">" + outline + marks
                + node_label(element, named, p, t_, shape, true,
                    uml_keyword_line(element, n, kind_stereotype(element, kind_text)))
                + (library ? bpmn_extras(declared, library->notation, box, view_, t_)
                           : std::string())
                + "</g>",
            box);
    }

    /// Draws what lies in front of the nodes: legends, arrows, notes and free text.
    void SceneBuilder::draw_front_decorations()
    {
        const auto& decorations = view_.view.decorations;
        for (const auto& g : geometry_.decorations) {
            if (g.index >= decorations.size()) {
                continue;
            }
            const Decoration& d = decorations[g.index];
            if (d.kind == DecorationKind::Legend) {
                front_.push_back("<g " + decoration_attrs(d, g.index) + ">"
                    + legend_svg(d, g.box, view_, options_, legend_markers_) + "</g>");
            } else if (d.kind == DecorationKind::Arrow) {
                if (g.connector.size() >= 2) {
                    front_.push_back("<g " + decoration_attrs(d, g.index) + ">"
                        + arrow_svg(d, g.connector) + "</g>");
                }
            } else if (d.kind != DecorationKind::Box) {
                front_.push_back("<g "
                    + (sample_ ? "class=\"dd-sample\"" : decoration_attrs(d, g.index)) + ">"
                    + decoration_svg(d, g, t_) + "</g>");
            }
        }
    }

    // An arrow between decorations: the theme's boundary colour, dashed as a note's line is, with
    // a classic head at its end unless its look names others (`startArrow` for one at its start).
    std::string SceneBuilder::arrow_svg(const Decoration& d, const std::vector<Point>& points)
    {
        const std::optional<Style>& st = d.style;
        auto is = [&](std::string_view key, std::string_view value) {
            const std::string* v = style_value(st, key);
            return v && *v == value;
        };
        const std::string stroke = color(style_value(st, "stroke"), t_.boundary);
        const double width = style_number(st, "strokeWidth", 1);
        std::string out = "<path d=\"" + path_d(points) + "\" fill=\"none\" stroke=\"" + stroke
            + "\" stroke-width=\"" + num(width) + "\"";
        if (!is("dashed", "0")) {
            const std::string* pattern = style_value(st, "dashPattern");
            out += " stroke-dasharray=\""
                + (pattern && !pattern->empty() ? escape_xml(*pattern) : std::string("4 3")) + "\"";
        }
        if (const std::string* opacity = style_value(st, "opacity")) {
            out += " opacity=\"" + num(js_to_number(*opacity) / 100) + "\"";
        }
        auto head = [&](const char* key, bool drawn, bool start) -> std::string {
            static const std::string classic = "classic";
            static const std::string none = "none";
            const std::string* named = style_value(st, key);
            const std::string kind = arrow_kind(named ? *named : drawn ? classic : none);
            if (kind == "none") {
                return "";
            }
            MarkerSpec spec { kind, stroke, true };
            const std::string id = spec.id(start);
            markers_.add(id, [&] { return spec.def(start, t_); });
            return std::string(" marker-") + (start ? "start" : "end") + "=\"url(#" + id + ")\"";
        };
        out += head("startArrow", false, true) + head("endArrow", true, false) + "/>";
        return out;
    }

    // ── Lines ──

    /// The element with this id, by an index made at the first call.
    const Element* SceneBuilder::source_of(const ElementId& id)
    {
        if (by_id_.empty()) {
            by_id_.reserve(view_.elements.size());
            for (const auto& e : view_.elements) {
                by_id_.emplace(e.id, &e);
            }
        }
        auto it = by_id_.find(id);
        return it == by_id_.end() ? nullptr : it->second;
    }

    /// A BPMN activity: built on a task or a sub-process, or a call or choreography activity.
    bool SceneBuilder::is_activity(const Element& e) const
    {
        static constexpr std::array<std::string_view, 4> kOthers { "bpmn:callactivity",
            "bpmn:choreographytask", "bpmn:subchoreography", "bpmn:callchoreography" };
        if (std::ranges::find(kOthers, std::string_view(notation(e))) != kOthers.end()) {
            return true;
        }
        auto it = kinds_.find(e.kind);
        std::optional<KindArt> next;
        std::set<std::string, std::less<>>
            seen; // a library loaded without validation may be cyclic
        for (const KindArt* k = it == kinds_.end() ? nullptr : &it->second; k;) {
            if (k->notation == "bpmn:task" || k->notation == "bpmn:subprocess") {
                return true;
            }
            if (!k->base || !options_.kinds || !seen.insert(*k->base).second) {
                break;
            }
            next = options_.kinds(*k->base);
            k = next ? &*next : nullptr;
        }
        return false;
    }

    /// How the line's kind draws multiplicities and facts, or nullptr when it says nothing of them.
    /// Each kind is looked up once.
    const LineNotation* SceneBuilder::line_notation_for(const Relationship& r)
    {
        if (!r.kind || !options_.line_notations) {
            return nullptr;
        }
        auto found = kind_notations_.find(*r.kind);
        if (found == kind_notations_.end()) {
            found = kind_notations_
                        .emplace(*r.kind,
                            kind_line_notation(view_.kinds, *r.kind, options_.line_notations))
                        .first;
        }
        return found->second ? &*found->second : nullptr;
    }

    /// What the style rules say of a line, from the weakest to the strongest: the theme's rules,
    /// the document's plain `relationship` blocks, the look of its kind with what the kind draws
    /// from the multiplicities and facts, what BPMN draws from its facts, the look an interface it
    /// ends on gives it, its ends' own arrowheads, then the document's kind and tag blocks, with
    /// the theme's tag-step rules between those two. A line with a style of its own (an imported
    /// one) skips the theme's rules.
    Style SceneBuilder::line_rules(
        const Relationship& r, const RelationshipEnd& source_end, const RelationshipEnd& target_end)
    {
        static const Style kNoLook;
        const Style* look = &kNoLook;
        if (r.kind) {
            auto found = line_looks_.find(*r.kind);
            if (found == line_looks_.end()) {
                found
                    = line_looks_
                          .emplace(*r.kind,
                              relationship_kind_style(view_.kinds, r.kind, options_.relationships))
                          .first;
            }
            look = &found->second;
        }
        // What the kind draws from this line's ends and facts goes over the kind's look and under
        // the ends' own arrowheads and the style blocks: each end's multiplicity as an arrowhead (a
        // crow's foot), and the look a fact adds when it holds (`identifying true` draws the line
        // solid).
        std::optional<Style> drawn_look;
        if (const LineNotation* drawn = line_notation_for(r)) {
            drawn_look = *look;
            auto arrow = [&](const RelationshipEnd& end, bool source) {
                if (!end.multiplicity) {
                    return;
                }
                const std::string& m = *end.multiplicity;
                const std::string* a = source ? drawn->source_arrows.find(m) : nullptr;
                const bool own = a != nullptr; // the source end's own, over both ends'
                if (!a) {
                    a = drawn->end_arrows.find(m);
                }
                if (!a) {
                    return;
                }
                drawn_look->set(source ? "startArrow" : "endArrow", *a);
                const auto& hollow = own ? drawn->hollow_sources : drawn->hollow_ends;
                if (std::ranges::find(hollow, m) != hollow.end()) {
                    drawn_look->set(source ? "startFill" : "endFill", "0");
                }
            };
            arrow(source_end, true);
            arrow(target_end, false);
            for (const auto& [fact, style] : drawn->fact_styles) {
                if (fact_holds(r.facts, fact)) {
                    for (const auto& [k, v] : style) {
                        drawn_look->set(k, v);
                    }
                }
            }
            look = &*drawn_look;
        }
        // What BPMN draws from the line's facts, under the ends' own arrowheads
        // and the style blocks. A plain `<->` has nothing
        // more to draw; only a kind can make two ends a fact (`twoWay`).
        std::optional<Style> with_facts;
        if (!r.facts.empty() || (r.bidirectional && r.kind)) {
            const std::string kind = r.kind
                ? library_named(view_.libraries, relationship_kind_root(view_.kinds, *r.kind))
                : "";
            // Only a line with facts reads its source (a two-ended association reads none).
            const Element* source = r.facts.empty() ? nullptr : source_of(r.source.element);
            // Only a conditional flow asks whether its source is an activity.
            const bool from_activity
                = source && find_fact(r.facts, "condition") && is_activity(*source);
            with_facts = with_line_facts(*look, r, kind,
                source ? std::string_view(notation(*source)) : std::string_view(), from_activity);
            look = &*with_facts;
        }
        // A line to an interface drawn as a ball or a socket is plain, and one to an interface
        // drawn as a box a realization: over the library kind's look, under the document's own
        // kinds' keys, the ends' arrowheads and the style blocks.
        std::optional<Style> with_interface;
        if (!to_interface_.empty()) {
            if (const auto it = to_interface_.find(r.id);
                it != to_interface_.end() && !it->second.look.empty()) {
                with_interface = *look;
                for (const auto& [k, v] : it->second.look) {
                    with_interface->set(std::string(k), std::string(v));
                }
                for (const auto& [k, v] : relationship_kind_style(view_.kinds, r.kind, { })) {
                    with_interface->set(k, v);
                }
                look = &*with_interface;
            }
        }
        // Copied only when an end draws an arrowhead of its own.
        auto draws = [](const RelationshipEnd& e) {
            return e.aggregation != Aggregation::None || e.navigable;
        };
        std::optional<Style> with_ends;
        if (draws(source_end) || draws(target_end)) {
            with_ends = *look;
            put_end_arrows(*with_ends, source_end, target_end);
            look = &*with_ends;
        }
        // As for an element, the theme's predefined styles take the tag step of the document's.
        Style out = rule_style(rule_index_, r, *look, r.style ? nullptr : between(r.tags));
        if (r.style) {
            return out;
        }
        // The theme's rules under all of that.
        Style theme_look = rule_style(theme_index_, r, Style { });
        for (const auto& [k, v] : out) {
            theme_look.set(k, v);
        }
        return theme_look;
    }

    /// The notation a relationship's kind comes down to, none without a kind.
    const std::string& SceneBuilder::line_notation(const Relationship& r)
    {
        if (!r.kind) {
            return kNoNotation;
        }
        auto it = line_notations_.find(*r.kind);
        if (it == line_notations_.end()) {
            it = line_notations_
                     .emplace(*r.kind, relationship_notation(r, view_.kinds, view_.libraries))
                     .first;
        }
        return it->second;
    }

    /// The ends a relationship's kind presets (`uml:composes`), if it does.
    const std::pair<RelationshipEnd, RelationshipEnd>* SceneBuilder::end_preset(
        const Relationship& r)
    {
        if (!r.kind || !options_.relationship_ends) {
            return nullptr;
        }
        auto found = end_presets_.find(*r.kind);
        if (found == end_presets_.end()) {
            found
                = end_presets_
                      .emplace(*r.kind, kind_ends(view_.kinds, *r.kind, options_.relationship_ends))
                      .first;
        }
        return found->second ? &*found->second : nullptr;
    }

    /// Finds the interfaces drawn as balls or sockets, with the lines that provide and require
    /// each, and what those lines look like.
    void SceneBuilder::find_interfaces()
    {
        if (!std::ranges::any_of(
                kinds_, [](const auto& k) { return k.second.notation == "uml:interface"; })) {
            return;
        }
        // Each interface, and whether it is drawn as a ball: the shape it is drawn as is the uml
        // library's interface, and it has no members to draw as a box.
        std::unordered_map<std::string_view, bool> ball_of;
        for (const auto& e : view_.elements) {
            if (notation(e) != "uml:interface") {
                continue;
            }
            const KindArt* art = kind_art(e);
            const std::optional<std::string>& shape = e.shape || !art ? e.shape : art->shape;
            ball_of.emplace(
                e.id, !draws_compartments(e, art) && base_shape(shape, e.kind) == "interface");
        }
        for (const auto& r : view_.relationships) {
            if (!r.kind || r.target.relationship) {
                continue;
            }
            const auto target = ball_of.find(r.target.element);
            if (target == ball_of.end()) {
                continue;
            }
            const std::string& n = line_notation(r);
            const bool provides = n == "uml:provides", requires_it = n == "uml:requires";
            if (!provides && !requires_it) {
                continue;
            }
            if (target->second) {
                InterfaceLines& lines = interface_lines_[target->first];
                (provides ? lines.provided : lines.required).push_back(&r);
                if (requires_it) {
                    to_interface_[r.id].look = kPlainLine;
                }
            } else if (provides) {
                to_interface_[r.id].look = kRealization;
            }
        }
    }

    /// An interface's ball and sockets, drawn in place of its outline: the ball unless only lines
    /// that require it end on it, and a socket for each side such lines end from. Round a ball the
    /// sockets go to the lines (to_interface_); alone they are the interface's.
    std::optional<std::string> SceneBuilder::interface_outline(
        const Element& e, const Box& b, std::string ball, const std::string& paint)
    {
        const auto found = interface_lines_.find(e.id);
        if (found == interface_lines_.end() || found->second.required.empty()) {
            return std::nullopt;
        }
        const InterfaceLines& lines = found->second;
        const bool provided = !lines.provided.empty();
        const Point centre { b.x + b.width / 2, b.y + b.height / 2 };
        const double ball_r = std::min(b.width, b.height) / 2;
        const double r = provided ? ball_r + kSocketGap : ball_r;
        std::string out = provided ? std::move(ball) : std::string();
        std::array<bool, 4> drawn { }; // a socket on that side already
        for (const Relationship* line : lines.required) {
            const EdgeRoute* route = geometry_.edges.find(line->id);
            if (!route || route->points.empty()) {
                continue;
            }
            const SocketSide side = socket_side(centre, route->points);
            const bool first = !std::exchange(drawn[static_cast<std::size_t>(side)], true);
            std::string socket = first ? socket_svg(centre, r, side, paint) : std::string();
            if (provided) {
                to_interface_[line->id].socket = SocketEnd { centre, r, std::move(socket) };
            } else {
                out += socket;
            }
        }
        if (out.empty()) {
            return std::nullopt; // no line has a route: drawn as a ball
        }
        return out;
    }

    /// Where an interface's name goes when lines end on it from below: above it, or else beside it,
    /// on the right or the left, on a side no line ends from. Under it when every side is taken.
    /// Layout leaves room for it underneath only, so beside it, it may reach a neighbour.
    void SceneBuilder::interface_label_side(const Element& e, const Box& b, Paint& p) const
    {
        const auto found = interface_lines_.find(e.id);
        if (found == interface_lines_.end()) {
            return;
        }
        const Point centre { b.x + b.width / 2, b.y + b.height / 2 };
        std::array<bool, 4> taken { };
        for (const auto* lines : { &found->second.provided, &found->second.required }) {
            for (const Relationship* line : *lines) {
                if (const EdgeRoute* route = geometry_.edges.find(line->id);
                    route && !route->points.empty()) {
                    taken[static_cast<std::size_t>(socket_side(centre, route->points))] = true;
                }
            }
        }
        auto is_taken = [&](SocketSide s) { return taken[static_cast<std::size_t>(s)]; };
        if (!is_taken(SocketSide::Below)) {
            return;
        }
        if (!is_taken(SocketSide::Above)) {
            p.vertical_label_position = "top";
        } else if (!is_taken(SocketSide::Right) || !is_taken(SocketSide::Left)) {
            p.vertical_label_position = "middle";
            p.label_position = !is_taken(SocketSide::Right) ? "right" : "left";
        }
    }

    /// Draws the lifelines, frames and messages of a sequence view, in the back layer.
    void SceneBuilder::draw_sequence()
    {
        if (!geometry_.sequence) {
            return;
        }
        auto parts = sequence_svg(*geometry_.sequence, t_, markers_);
        for (auto& part : parts) {
            add_back(std::move(part));
        }
    }

    /// Draws the lines, each along its route.
    void SceneBuilder::draw_relationships()
    {
        for (const auto& r : view_.relationships) {
            const EdgeRoute* route = geometry_.edges.find(r.id);
            if (!route) {
                continue;
            }
            const std::string& kind_notation = line_notation(r);
            // The ends as the line's kind presets them under what the line says (`uml:composes`).
            std::optional<std::pair<RelationshipEnd, RelationshipEnd>> merged;
            if (const auto* preset = end_preset(r)) {
                merged.emplace(r.source_end.over_preset(preset->first),
                    r.target_end.over_preset(preset->second));
            }
            const RelationshipEnd& source_end = merged ? merged->first : r.source_end;
            const RelationshipEnd& target_end = merged ? merged->second : r.target_end;
            // A line that requires an interface drawn as a ball ends on the socket round it, which
            // it draws when it is the first from its side.
            const SocketEnd* socket = nullptr;
            if (!to_interface_.empty()) {
                if (const auto it = to_interface_.find(r.id);
                    it != to_interface_.end() && it->second.socket) {
                    socket = &*it->second.socket;
                }
            }
            std::optional<std::vector<Point>> to_socket_route;
            if (socket) {
                to_socket_route = to_socket(route->points, socket->centre, socket->r);
            }
            edges_.push_back(
                (sample_ ? std::string("<g class=\"dd-sample\">")
                         : "<g class=\"dd-edge\" data-id=\"" + escape_xml(r.id) + "\">")
                + edge(r, to_socket_route ? *to_socket_route : route->points, route->label, t_,
                    markers_, line_rules(r, source_end, target_end), source_end, target_end,
                    relationship_classifier_line(r, kind_notation), line_mark(kind_notation),
                    line_notation_for(r))
                + (socket ? socket->svg : std::string()) + "</g>");
        }
    }

    /// An element attached to a line (an association class) hangs from its middle by a dashed line.
    void SceneBuilder::draw_attachments()
    {
        for (const auto& e : view_.elements) {
            const std::vector<Point>* line
                = e.on_relationship ? geometry_.attachments.find(e.id) : nullptr;
            if (!line || line->size() < 2) {
                continue;
            }
            edges_.push_back("<path class=\"dd-attachment\" data-id=\"" + escape_xml(e.id)
                + "\" d=\"" + path_d(*line) + "\" fill=\"none\" stroke=\"" + t_.edge
                + "\" stroke-width=\"1\" stroke-dasharray=\"6 4\"/>");
        }
    }

    /// A line drawn as connectors: at each end it has, a short line between the end and a
    /// connector. Both are the line's (its data-id), so picking either picks the line. The label,
    /// classifiers and multiplicities go on the part at their end; the source's part has the label,
    /// unless the connector is off-page at the target.
    void SceneBuilder::draw_connectors()
    {
        for (const auto& c : view_.connectors) {
            const Relationship& r = c.relationship;
            // The notation and the ends as the line's kind presets them, as for any line (and from
            // the same per-kind caches).
            const std::string& kind_notation = line_notation(r);
            std::optional<std::pair<RelationshipEnd, RelationshipEnd>> merged;
            if (const auto* preset = end_preset(r)) {
                merged.emplace(r.source_end.over_preset(preset->first),
                    r.target_end.over_preset(preset->second));
            }
            const RelationshipEnd& source_end = merged ? merged->first : r.source_end;
            const RelationshipEnd& target_end = merged ? merged->second : r.target_end;
            // The arrowhead the whole line has at each end, with its fill, or none where that end
            // has a mark of its own or nothing: an end with no arrow named draws a classic one, a
            // start draws one only on a two-way line.
            const Style whole = line_rules(r, source_end, target_end);
            const Look whole_look { r.style, whole };
            auto head
                = [&](const char* arrow_key, const char* fill_key,
                      bool drawn_unnamed) -> std::optional<std::pair<std::string, std::string>> {
                const std::string* arrow = whole_look.get(arrow_key);
                const std::string* fill = whole_look.get(fill_key);
                std::string kind = arrow ? *arrow : drawn_unnamed ? "classic" : "none";
                if (!is_arrowhead(
                        kind, fill ? std::optional<std::string_view>(*fill) : std::nullopt)) {
                    return std::nullopt;
                }
                return std::pair { std::move(kind), fill ? *fill : std::string("1") };
            };
            const auto end_head = head("endArrow", "endFill", true);
            const auto start_head = head("startArrow", "startFill", r.bidirectional);
            std::string svg;
            for (ConnectorEnd end : { ConnectorEnd::Source, ConnectorEnd::Target }) {
                const std::string id = connector_id(r.id, end);
                const Box* box = geometry_.nodes.find(id);
                if (!box) {
                    continue;
                }
                const bool source = end == ConnectorEnd::Source;
                // Each part draws the end it touches (its role, multiplicity and marks) and none of
                // the other end's, whichever layer gives that mark: the ends, the kind, the style
                // rules or the line's own style, which wins over the rules. At its connector a part
                // repeats the line's arrowhead at the other end, so the way the line goes still
                // shows there; any other mark is cleared ("none" also stops a two-way line's start
                // arrowhead).
                const RelationshipEnd none;
                const auto& repeat = source ? end_head : start_head;
                const char* at_connector = source ? "endArrow" : "startArrow";
                const char* fill_at_connector = source ? "endFill" : "startFill";
                Style rules
                    = source ? line_rules(r, source_end, none) : line_rules(r, none, target_end);
                rules.set(at_connector, repeat ? repeat->first : "none");
                if (repeat) {
                    rules.set(fill_at_connector, repeat->second);
                }
                const bool labelled = source || c.off_page();
                Relationship part = r;
                if (part.style) {
                    part.style->set(at_connector, repeat ? repeat->first : "none");
                    if (repeat) {
                        part.style->set(fill_at_connector, repeat->second);
                    }
                }
                if (!labelled) {
                    part.label.reset();
                }
                if (const EdgeRoute* route = geometry_.edges.find(id)) {
                    svg += edge(part, route->points, labelled ? route->label : std::nullopt, t_,
                        markers_, rules, source ? source_end : none, source ? none : target_end,
                        labelled ? relationship_classifier_line(r, kind_notation) : std::nullopt,
                        line_mark(kind_notation), line_notation_for(r));
                }
                svg += connector_shape(c, *box, t_, rules);
            }
            if (!svg.empty()) {
                edges_.push_back("<g class=\"dd-edge dd-connector\" data-id=\"" + escape_xml(r.id)
                    + "\">" + svg + "</g>");
            }
        }
    }

    // ── Scene ──

    /// Puts the layers together, from back to front, after the definitions of the arrowheads and
    /// the background. A legend's sample has neither of those: its arrowheads go to the legend's
    /// own list.
    SvgScene SceneBuilder::assemble(const SceneFrame& frame)
    {
        for (const auto& marker : legend_markers_) {
            markers_.add(marker.first, [&marker] { return marker.second; });
        }
        std::vector<std::string> content;
        if (sample_) {
            for (auto& item : markers_.items) {
                if (std::ranges::none_of(
                        *sample_markers_, [&](const auto& m) { return m.first == item.first; })) {
                    sample_markers_->push_back(std::move(item));
                }
            }
        } else {
            std::string defs = "<defs>";
            for (const auto& [_, def] : markers_.items) {
                defs += def;
            }
            defs += "</defs>";
            content.push_back(std::move(defs));
            content.push_back("<rect class=\"dd-background\" x=\"" + num(frame.min_x) + "\" y=\""
                + num(frame.min_y) + "\" width=\"" + num(frame.width) + "\" height=\""
                + num(frame.height) + "\" fill=\"" + t_.background + "\"/>");
        }
        for (auto& item : back_) {
            content.push_back(std::move(item.svg));
        }
        content.insert(content.end(), connectors_.begin(), connectors_.end());
        content.insert(content.end(), edges_.begin(), edges_.end());
        content.insert(content.end(), front_.begin(), front_.end());
        SvgScene scene;
        scene.width = frame.width;
        scene.height = frame.height;
        scene.view_box = num(frame.min_x) + " " + num(frame.min_y) + " " + num(frame.width) + " "
            + num(frame.height);
        for (const auto& [id, lines] : interface_lines_) {
            scene.interface_symbols.emplace(
                id, InterfaceSides { !lines.provided.empty(), !lines.required.empty() });
        }
        for (std::size_t i = 0; i < content.size(); ++i) {
            if (i) {
                scene.content += "\n";
            }
            scene.content += content[i];
        }
        return scene;
    }

    SvgScene SceneBuilder::build() &&
    {
        find_structure();
        const SceneFrame frame = measure_frame();
        draw_back_decorations();
        draw_groups();
        mark_under_frames();
        find_interfaces();
        draw_nodes();
        draw_front_decorations();
        place_filled_frames();
        draw_sequence();
        draw_relationships();
        draw_attachments();
        draw_connectors();
        return assemble(frame);
    }

    /// Draws a view, or with `sample_markers` a sample for a legend, whose arrowheads go there.
    SvgScene draw_scene(const ResolvedView& view, const Geometry& geometry,
        const RenderOptions& options, MarkerDefs* sample_markers)
    {
        return SceneBuilder(view, geometry, options, sample_markers).build();
    }

} // namespace

SvgScene render_scene(
    const ResolvedView& view, const Geometry& geometry, const RenderOptions& options)
{
    return draw_scene(view, geometry, options, nullptr);
}

std::string render_samples(const ResolvedView& view, const Geometry& geometry,
    const RenderOptions& options, MarkerDefs& markers)
{
    return draw_scene(view, geometry, options, &markers).content;
}

std::string render_svg(
    const ResolvedView& view, const Geometry& geometry, const RenderOptions& options)
{
    SvgScene scene = render_scene(view, geometry, options);
    return "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" + num(scene.width) + "\" height=\""
        + num(scene.height) + "\" viewBox=\"" + scene.view_box + "\">\n" + scene.content
        + "\n</svg>";
}

std::string line_sample_svg(const Style& style, double width, double height, const Theme& theme)
{
    Relationship r;
    r.style = style;
    Markers markers;
    std::string line = edge(r, { { 4, height / 2 }, { width - 4, height / 2 } }, std::nullopt,
        attribute_safe(theme), markers, no_rules(), r.source_end, r.target_end);
    std::string defs;
    for (const auto& [_, def] : markers.items) {
        defs += def;
    }
    return "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" + num(width) + "\" height=\""
        + num(height) + "\" viewBox=\"0 0 " + num(width) + " " + num(height) + "\">"
        + (defs.empty() ? "" : "<defs>" + defs + "</defs>") + line + "</svg>";
}

} // namespace dd
