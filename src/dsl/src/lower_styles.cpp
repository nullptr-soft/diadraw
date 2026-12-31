// The lowering of a text (lowering.hpp), phase by phase. Styles and themes: `style` blocks, theme
// definitions and declarations, and the checks on their keys and values.

#include "lowering.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_set>
#include <utility>
#include <vector>

#include "diadraw/base/color.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/dsl/print.hpp"

namespace dd::dsl::lowering {

namespace {

    /// What a colour key's value says when it is not a colour as the document should write it,
    /// and whether the value is kept all the same.
    struct ColorProblem {
        std::string message;
        bool kept = false;
    };

    /// The problem with a colour key's value, or nothing for a colour: hex (`#dae8fc`, `#abc`,
    /// with or without alpha), a web colour name (`forestgreen`), `rgb(…)` or `rgba(…)`, draw.io's
    /// `light-dark(…)`, with only colour functions inside (is_plain_paint), or a word that is no
    /// colour but that the renderers or draw.io read (`none`, `transparent`, `currentColor`,
    /// `inherit`, and draw.io's `default`, `swimlane`, `fillColor` and `strokeColor`). A name is
    /// read in any case, as CSS reads it; one not in lower case is kept with a warning that shows
    /// it so.
    std::optional<ColorProblem> color_problem(std::string_view value)
    {
        value = trim(value);
        if (value.empty()) {
            return std::nullopt;
        }
        const std::string folded = ascii_lowered(value);
        if ((folded.starts_with("rgb(") || folded.starts_with("rgba(")
                || folded.starts_with("light-dark("))
            && folded.ends_with(')') && is_plain_paint(value)) {
            return std::nullopt;
        }
        if (named_color(value)) {
            if (folded != value) {
                return ColorProblem { "A colour name is written in lower case: write " + folded
                        + ", not " + std::string(value),
                    true };
            }
            return std::nullopt;
        }
        if (color_rgb(value)) {
            return std::nullopt;
        }
        for (std::string_view word : { "none", "transparent", "currentcolor", "inherit", "default",
                 "swimlane", "fillcolor", "strokecolor" }) {
            if (folded == word) {
                return std::nullopt;
            }
        }
        const std::string example = " such as \"#dae8fc\"";
        if (value.front() == '#') {
            if (named_color(value.substr(1))) {
                return ColorProblem { "A colour name takes no #: write " + folded.substr(1) };
            }
            return ColorProblem { "\"" + std::string(value)
                + "\" is not a hex colour: write 3 or 6 digits after # (4 or 8 with alpha),"
                + example };
        }
        if (color_rgb("#" + std::string(value))) {
            return ColorProblem { "A hex colour starts with #; did you mean \"#"
                + std::string(value) + "\"?" };
        }
        if (auto near = closest(value, named_colors() | std::views::transform(&NamedColor::name))) {
            return ColorProblem { "Unknown colour \"" + std::string(value) + "\"; did you mean "
                + *near + "?" };
        }
        return ColorProblem { "Unknown colour \"" + std::string(value) + "\": write a hex colour,"
            + example + ", or a web colour name, such as forestgreen" };
    }

    /// Whether `v` is made of digits and dots, with a minus sign or not.
    bool is_number_text(std::string_view v)
    {
        std::size_t i = !v.empty() && v[0] == '-' ? 1 : 0;
        std::size_t digits = 0;
        while (i < v.size() && ((v[i] >= '0' && v[i] <= '9') || v[i] == '.')) {
            ++i, ++digits;
        }
        return digits > 0 && i == v.size();
    }

    struct Numbers {
        std::size_t count = 0; ///< 0 when a part of the value is no number
        double first = 0;
        double largest = 0; ///< without its sign
    };

    /// The numbers a value such as `-0.5,10` holds.
    Numbers numbers_in(std::string_view value)
    {
        Numbers out;
        for (;;) {
            const std::size_t comma = value.find(',');
            const std::string_view part = js_trim(value.substr(0, comma));
            const double number = part.empty() ? std::nan("") : js_to_number(part);
            if (!std::isfinite(number)) {
                return { };
            }
            if (out.count++ == 0) {
                out.first = number;
            }
            out.largest = std::max(out.largest, std::fabs(number));
            if (comma == std::string_view::npos) {
                return out;
            }
            value.remove_prefix(comma + 1);
        }
    }

    /// Whether a value is whole numbers joined by commas: `lineFontStyles 0, 1`, and with `runs`
    /// pairs of them, `fontRuns "5:0,4:8"`.
    bool is_number_list(std::string_view value, bool runs)
    {
        const auto digits = [](std::string_view part) {
            part = js_trim(part);
            return !part.empty()
                && std::ranges::all_of(part, [](char c) { return c >= '0' && c <= '9'; });
        };
        for (;;) {
            const std::size_t comma = value.find(',');
            const std::string_view part = value.substr(0, comma);
            const std::size_t colon = runs ? part.find(':') : std::string_view::npos;
            if (runs ? colon == std::string_view::npos || !digits(part.substr(0, colon))
                        || !digits(part.substr(colon + 1))
                     : !digits(part)) {
                return false;
            }
            if (comma == std::string_view::npos) {
                return true;
            }
            value.remove_prefix(comma + 1);
        }
    }

} // namespace

/// Whether the document declares a theme of that name.
bool Lowering::declared_theme(std::string_view name) const
{
    return std::any_of(result_.model.themes.begin(), result_.model.themes.end(),
        [&](const ThemeDef& t) { return t.name == name; });
}

bool Lowering::library_has(
    std::string_view alias, std::string_view section, std::string_view name) const
{
    const Json* manifest = known_manifest(alias);
    if (!manifest) {
        return true;
    }
    const Json* entries = manifest->get(section);
    const Json* entry = entries && entries->is_object() ? entries->get(name) : nullptr;
    return entry && entry->is_object();
}

void Lowering::report_not_in_library(
    const Node& clause, std::string_view what, std::string_view section)
{
    const Node* at = clause.child(NodeType::QualifiedName);
    if (!at) {
        return;
    }
    const std::string value = written(*at);
    const auto dot = value.find(':');
    if (dot == std::string::npos || !used_alias(value.substr(0, dot))
        || !known_manifest(value.substr(0, dot))
        || library_has(value.substr(0, dot), section, value.substr(dot + 1))) {
        return;
    }
    report(Severity::Warning, span(*at),
        "No " + std::string(what) + " \"" + value + "\" in its library");
}

bool Lowering::check_theme_ref(const std::string& value, Span at)
{
    if (find_theme(value) || declared_theme(value)) {
        return true;
    }
    auto dot = value.find(':');
    if (dot != std::string::npos && used_alias(value.substr(0, dot))) {
        return library_has(value.substr(0, dot), "themes", value.substr(dot + 1));
    }
    std::string known;
    for (const auto& n : theme_names()) {
        known += (known.empty() ? "" : ", ") + n;
    }
    for (const auto& t : result_.model.themes) {
        known += ", " + t.name;
    }
    report(Severity::Warning, at, "Unknown theme \"" + value + "\" (themes: " + known + ")");
    return false;
}

std::optional<std::string> Lowering::theme_name(const Node& node, bool& known)
{
    auto path = qualified(node.child(NodeType::QualifiedName));
    if (!path || path->empty()) {
        return std::nullopt;
    }
    std::string value = written(*node.child(NodeType::QualifiedName));
    known = check_theme_ref(value, span(*node.child(NodeType::QualifiedName)));
    return value;
}

std::optional<std::string> Lowering::notation_name(const Node& node, bool& known)
{
    const Node* at = node.child(NodeType::QualifiedName);
    auto path = qualified(at);
    if (!path || path->empty()) {
        return std::nullopt;
    }
    std::string value = written(*at);
    if (path->size() != 2) {
        // Suggest the document's own alias when it uses one library.
        const auto& uses = result_.source_map.libraries;
        std::string example
            = uses.size() == 1 ? uses.begin()->first + ':' + path->back() : "er:chen";
        report(Severity::Error, span(*at),
            "A notation is a library's: write alias:name, such as " + example + ", for \""
                + std::string(text(*at)) + "\"");
        return std::nullopt;
    }
    known = used_alias(path->front());
    if (known) {
        known = library_has(path->front(), "notations", path->back());
    } else {
        report(Severity::Warning, span(*at), unimported_alias(path->front()));
    }
    return value;
}

Style Lowering::block_values(const Node& body, const std::vector<std::string>& keys,
    std::string_view what, std::initializer_list<std::string_view> reported)
{
    check_repeated_keys(body, reported);
    Style out;
    for (const Node* decl : body.all(NodeType::StyleDecl)) {
        const Node* key = decl->child(NodeType::Name);
        auto value = decl_value(*decl);
        if (!key || !value) {
            continue;
        }
        std::string k(text(*key));
        if (std::ranges::find(reported, k) != reported.end()) {
            continue; // an error already
        }
        if (std::find(keys.begin(), keys.end(), k) == keys.end()) {
            std::string message = "Unknown " + std::string(what) + " key \"" + k + "\"";
            const auto& style_keys = element_style_keys();
            if (auto near = closest(k, keys)) {
                message += "; did you mean " + *near + "?";
            } else if (what == "theme" && std::ranges::find(style_keys, k) != style_keys.end()) {
                message
                    += ": a theme colours elements with a rule, such as style * { " + k + " … }";
            }
            report(Severity::Warning, span(*key), message);
        } else if (color_style_key(k)) {
            if (auto problem = color_problem(*value)) {
                report(Severity::Warning, span(*key), problem->message);
            }
        }
        out.set(std::move(k), std::move(*value));
    }
    return out;
}

const std::optional<std::string>& Lowering::near_style_key(
    const std::string& key, const std::vector<std::string>& known)
{
    auto it = near_style_key_.find(key);
    if (it == near_style_key_.end()) {
        it = near_style_key_.emplace(key, closest(key, known)).first;
    }
    return it->second;
}

bool Lowering::check_style_entry(const std::string& key, const std::string& value, Span at)
{
    static const std::vector<std::string> known = [] {
        std::vector<std::string> keys = element_style_keys();
        for (const auto& k : relationship_style_keys()) {
            if (std::find(keys.begin(), keys.end(), k) == keys.end()) {
                keys.push_back(k);
            }
        }
        return keys;
    }();
    static const std::unordered_set<std::string_view> lookup(known.begin(), known.end());
    static constexpr std::array<std::string_view, 1> kManifestKey { "canContain" };
    if (!lookup.contains(key)) {
        if (auto synonym = style_key_synonym(key)) {
            report(Severity::Warning, at,
                "Unknown style key \"" + key + "\": the key is " + std::string(*synonym));
        } else if (const auto& near = near_style_key(key, known)) {
            report(Severity::Warning, at,
                "Unknown style key \"" + key + "\"; did you mean " + *near + "?");
        } else if (key == "canContain" || closest(key, kManifestKey)) {
            report(Severity::Warning, at,
                "canContain is a key of a library's kinds, not of a block: a kind declared here "
                "takes it from the kind it is built on");
        }
        return true;
    }
    if (color_style_key(key)) {
        if (auto problem = color_problem(value)) {
            report(Severity::Warning, at, problem->message);
            return problem->kept;
        }
        return true;
    }
    if (key == "side" && value != "north" && value != "south" && value != "east"
        && value != "west") {
        report(Severity::Warning, at,
            "A port's side is north, south, east or west, not \"" + value + "\"");
        return false;
    }
    if (key == "edgeStyle" && !value.empty() && !known_edge_style(value)) {
        report(Severity::Warning, at,
            "A line's edgeStyle is none (straight), perpendicular (straight, with square ends) or "
            "orthogonalEdgeStyle (right angles), not \""
                + value + "\"");
        return false;
    }
    if ((key == "align" || key == "verticalAlign") && !value.empty()
        && !is_align_word(key, value)) {
        report(Severity::Warning, at,
            key + (key == "align" ? " is left, center or right" : " is top, middle or bottom")
                + ", not \"" + value + "\"");
        return false;
    }
    if (key == "lineFontStyles" && !is_number_list(value, false)) {
        report(Severity::Warning, at,
            "lineFontStyles takes a fontStyle for each line of the label, such as `lineFontStyles "
            "0, 1`, not \""
                + value + "\"");
        return false;
    }
    if (key == "fontRuns" && !is_number_list(value, true)) {
        report(Severity::Warning, at,
            "fontRuns takes a count and a fontStyle for each run of the label, such as "
            "\"5:0,4:8\", not \""
                + value + "\"");
        return false;
    }
    if (value.empty() || !numeric_style_key(key) || is_number_text(value)) {
        return true;
    }
    if (boolean_style_key(key)) {
        if (value == "true" || value == "false") {
            return true;
        }
        report(Severity::Warning, at,
            "\"" + key + "\" is on or off: write true or false, not \"" + value + "\"");
    } else if (key == "fontStyle") {
        report(Severity::Warning, at,
            "fontStyle takes a number, not \"" + value
                + "\": 1 bold, 2 italic, 4 underline, 8 strike-through, added up (or bold true, "
                  "italic true)");
    } else {
        report(Severity::Warning, at, "\"" + key + "\" takes a number, not \"" + value + "\"");
    }
    return false;
}

bool Lowering::check_place(
    const std::string& key, const std::string& value, Span at, bool names_item)
{
    const Numbers n = numbers_in(value);
    const std::string not_this = ", not \"" + value + "\"";
    const std::string pixels
        = "no more than " + js_number_string(kMaxPlaceOffset / 1e6) + " million pixels";
    std::string message;
    if (key == "labelAt") {
        if (!names_item || n.count < 1 || n.count > 2) {
            message = "labelAt is start, middle or end on a line, and inside or outside on a port"
                + not_this
                + (n.count == 0 ? ""
                        : names_item
                        ? "; draw.io's numbers are one or two, such as `labelAt -0.5, 10`"
                        : "; draw.io's numbers go in the block that names the line");
        } else if (std::fabs(n.first) > 1) {
            message = "labelAt's first number is how far along the line the label is, from -1 (its "
                      "start) to 1 (its end)"
                + not_this;
        } else if (n.largest > kMaxPlaceOffset) {
            message = "labelAt puts a label " + pixels + " off its line" + not_this;
        }
    } else if (!names_item) {
        message = key
            + (key == "labelOffset" ? " places one line's label" : " places one element's box")
            + ", so it goes in the block that names it: `style name { " + key + " … }`";
    } else if (n.count != 2) {
        message = key + " takes two numbers, "
            + (key == "anchor" ? "the fractions of its container's box, such as `anchor 1, 0` (its "
                                 "top right corner)"
                               : "the pixels right and down, such as `" + key + " 0, 10`")
            + not_this;
    } else if (key == "anchor" && n.largest > kMaxAnchor) {
        message = "anchor takes fractions of its container's box, no more than "
            + js_number_string(kMaxAnchor) + not_this + "; pixels go in anchorOffset";
    } else if (n.largest > kMaxPlaceOffset) {
        message = key + " takes " + pixels + not_this;
    }
    if (message.empty()) {
        return true;
    }
    report(Severity::Warning, at, message);
    return false;
}

bool Lowering::quoted_numbers(
    const std::string& key, const std::string& value, Span at, const Node& decl, bool taken)
{
    if (!is_number_list_key(key) || !decl.child(NodeType::String) || numbers_in(value).count == 0) {
        return false;
    }
    if (taken) { // or else what is wrong with the numbers is said already
        report(Severity::Error, at,
            key + " takes numbers without quotes: write `" + print_style_entry(key, value) + "`");
    }
    return true;
}

bool Lowering::check_block_entry(
    const std::string& key, const std::string& value, Span at, const Node& decl, bool names_item)
{
    if (key == "text") {
        report(Severity::Warning, at, "Unknown style key \"text\": the key is fontColor");
        return true;
    }
    if (is_place_key(key) && !(key == "labelAt" && is_label_spot(value))) {
        return check_place(key, value, at, names_item);
    }
    if (boolean_style_key(key) && !decl.child(NodeType::Identifier)) {
        // A block is written by hand or by the printer, which writes true and false.
        report(Severity::Warning, at,
            "\"" + key + "\" is on or off: write "
                + (value == "1"        ? "true"
                        : value == "0" ? "false"
                                       : "true or false")
                + ", not " + std::string(text(*decl.last_child())));
        return false;
    }
    return check_style_entry(key, value, at);
}

bool Lowering::split_font_style(std::string_view value, Style& look)
{
    long bits = 0;
    const char* const end = value.data() + value.size();
    const auto [ptr, ec] = std::from_chars(value.data(), end, bits);
    if (ec != std::errc { } || ptr != end || bits < 0) {
        return false;
    }
    if (bits & 1) {
        look.set("bold", "1");
    }
    if (bits & 2) {
        look.set("italic", "1");
    }
    if (bits == 0 || (bits & ~3L)) {
        look.set("fontStyle", std::to_string(bits & ~3L));
    }
    return true;
}

Style Lowering::suggested_look(std::string_view text, std::vector<std::string>* left_out)
{
    Style look;
    auto leave = [&](std::string_view part) {
        if (left_out) {
            left_out->emplace_back(part);
        }
    };
    auto drawn = [](std::string_view key) {
        const auto& nodes = element_style_keys();
        const auto& lines = relationship_style_keys();
        return std::find(nodes.begin(), nodes.end(), key) != nodes.end()
            || std::find(lines.begin(), lines.end(), key) != lines.end();
    };
    auto set_shape = [&](std::string_view part, std::string_view name) {
        if (is_base_shape(name) && !look.find("shape")) {
            look.set("shape", std::string(name));
        } else {
            leave(part);
        }
    };
    std::size_t start = 0;
    while (start <= text.size()) {
        auto end = text.find(';', start);
        if (end == std::string_view::npos) {
            end = text.size();
        }
        const auto part = trim(text.substr(start, end - start));
        start = end + 1;
        if (part.empty()) {
            continue;
        }
        auto at = part.find('=');
        if (at == std::string_view::npos) {
            at = part.find(':');
        }
        if (at == std::string_view::npos) {
            if (boolean_style_key(part)) {
                look.set(std::string(part), "true");
            } else if (is_base_shape(part)) {
                set_shape(part, part);
            } else {
                leave(part);
            }
            continue;
        }
        std::string key(trim(part.substr(0, at)));
        const auto value = trim(part.substr(at + 1));
        if (key.empty() || value.empty() || !is_identifier(key)) {
            leave(part);
            continue;
        }
        if (key == "fillColor") {
            key = "fill";
        }
        if (key == "strokeColor") {
            key = "stroke";
        }
        if (key == "shape") {
            set_shape(part, value);
        } else if (left_out && !drawn(key)) {
            leave(key); // draw.io's own (`html`) do nothing in a block
        } else {
            look.set(std::move(key), style_truth(std::string(value)));
        }
    }
    return look;
}

void Lowering::keep_keys(Style& look, const std::vector<std::string>& keys)
{
    std::vector<std::string> gone;
    for (const auto& [k, _] : look) {
        if (std::find(keys.begin(), keys.end(), k) == keys.end()) {
            gone.push_back(k);
        }
    }
    for (const auto& k : gone) {
        look.erase(k);
    }
}

void Lowering::look_string_on_decoration(
    const Node& clause, const Node& literal, const std::vector<std::string>& keys, bool legend)
{
    Style look;
    for (const auto& [k, v] : suggested_look(unquote(text(literal)))) {
        // Only what a decoration draws.
        if (std::find(keys.begin(), keys.end(), k) == keys.end()) {
            continue;
        }
        if (k != "fontStyle" || !split_font_style(v, look)) {
            look.set(k, v);
        }
    }
    // fontStyle's bits come out as `bold` and `italic`; a legend draws no bold, and of a
    // fontStyle only its italic.
    keep_keys(look, keys);
    if (legend) {
        look.erase("fontStyle");
    }
    if (look.empty()) {
        report(Severity::Error, span(clause),
            "A decoration's look is a block of style keys, and this one sets none it draws: delete "
            "the style string");
        return;
    }
    report(Severity::Error, span(clause),
        "A decoration's look is a block of style keys: write `{ " + print_style_entries(look)
            + " }`");
}

void Lowering::looks_on_declaration(const Node& first, const std::string& id,
    const std::optional<std::string>& shape, const Node* style)
{
    std::string rule = "style " + id + " {";
    if (shape) {
        rule += " shape " + *shape;
    }
    std::vector<std::string> left_out;
    if (style) {
        for (const auto& [k, v] : suggested_look(unquote(text(*style)), &left_out)) {
            if (k != "shape") {
                rule += " " + print_style_entry(k, v);
            } else if (!shape) {
                // A shape clause written as well wins, as it is already in the rule.
                rule += " shape " + v;
            }
        }
    }
    rule += " }";
    std::string message
        = "A look goes in a style rule, not on the declaration: write `" + rule + "`";
    if (!left_out.empty()) {
        message += "; DiaDraw draws nothing for " + join(left_out, ", ") + ", so the rule leaves "
            + (left_out.size() == 1 ? "it" : "them") + " out";
    }
    // Once, on the first of them.
    report(Severity::Error, span(first), message);
}

bool Lowering::old_drawio_import(const Node& look, const Properties& properties)
{
    // Under the drawio theme the file came after looks went into blocks: this one was typed since.
    if (!properties.find(kDrawioIdProperty) || is_drawio_theme(model().theme, model().themes)) {
        return false;
    }
    if (!old_import_reported_) {
        old_import_reported_ = true;
        report(Severity::Error, span(look),
            "This file was imported from draw.io before looks went into style blocks: import the "
            "diagram again, or write `theme drawio` at the top and move each `shape` "
            "and what items share into the block of their tag (`style tag \"…\" { … }`), and what "
            "one item has into the block that names it");
    }
    return true;
}

void Lowering::check_repeated(const Node& clause, NodeTypeSet& seen, NodeType as)
{
    auto type = static_cast<std::size_t>(as);
    if (seen.test(type)) {
        report(Severity::Warning, span(clause),
            "`" + std::string(text(*clause.first_child()))
                + "` is already set here; the last one wins");
    } else {
        seen.set(type);
    }
}

void Lowering::check_repeated_keys(const Node& body, std::initializer_list<std::string_view> skip)
{
    std::vector<std::string_view> seen; // a block sets a few keys
    for (const auto& decl : body.children) {
        if (decl.type != NodeType::StyleDecl) {
            continue;
        }
        const Node* key = decl.child(NodeType::Name);
        if (!key || !decl_value(decl)) {
            continue;
        }
        const std::string_view k = text(*key);
        if (std::ranges::find(skip, k) != skip.end()) {
            continue;
        }
        if (std::ranges::find(seen, k) != seen.end()) {
            report(Severity::Warning, span(decl),
                "`" + std::string(k) + "` is already set in this block; the last one wins");
        } else {
            seen.push_back(k);
        }
    }
}

bool Lowering::key_wins(BlockKeys& keys, const std::string& key, bool taken, const Node& decl)
{
    auto it = std::ranges::find(keys, key, &BlockKeys::value_type::first);
    if (it == keys.end()) {
        keys.emplace_back(key, taken);
        return true;
    }
    const bool wins = taken || !it->second;
    report(Severity::Warning, span(decl),
        "`" + key + "` is already set in this block"
            + (wins ? "; the last one wins" : " above; remove one"));
    if (wins) {
        it->second = taken;
    }
    return wins;
}

std::vector<EntrySource> Lowering::entries(const Node& body)
{
    std::vector<EntrySource> out;
    for (const Node* decl : body.all(NodeType::StyleDecl)) {
        const Node* key = decl->child(NodeType::Name);
        if (!key || !decl_value(*decl)) {
            continue;
        }
        out.push_back({ std::string(text(*key)), span(*decl) });
    }
    return out;
}

/// The value of a `key value` entry as text, without its quotes. Several numbers are joined by
/// commas, and `true` and `false` become 1 and 0.
std::optional<std::string> Lowering::decl_value(const Node& decl)
{
    const Node* str = decl.child(NodeType::String);
    const Node* number = decl.child(NodeType::Number);
    const Node* word = decl.child(NodeType::Identifier);
    if (str) {
        return unquote(text(*str));
    }
    if (number) {
        std::string numbers;
        for (const Node* part : decl.all(NodeType::Number)) {
            numbers += (numbers.empty() ? "" : ",") + std::string(text(*part));
        }
        return numbers;
    }
    if (word) {
        return text(*word) == "true" ? "1"
            : text(*word) == "false" ? "0"
                                     : std::string(text(*word));
    }
    if (const Node* name = decl.child(NodeType::QualifiedName)) {
        return written(*name);
    }
    return std::nullopt;
}

/// A theme's declaration: what it extends, its keys and its rules. The old spellings are reported
/// with what to write now.
void Lowering::theme_def(const Node& node)
{
    const Node* name_node = node.child(NodeType::Name);
    const Node* body = node.child(NodeType::ThemeBody);
    if (!name_node || !body) {
        return;
    }
    ThemeDef def;
    def.name = std::string(text(*name_node));
    if (find_theme(def.name)) {
        report(Severity::Error, span(*name_node),
            "\"" + def.name + "\" is a built-in theme; give yours another name");
        return;
    }
    if (auto had = std::ranges::find(model().themes, def.name, &ThemeDef::name);
        had != model().themes.end()) {
        report(Severity::Error, span(*name_node),
            had->imported_from ? declared_in_import("Theme", def.name, *had->imported_from)
                               : "Theme \"" + def.name + "\" is already declared");
        return;
    }
    ThemeSource src;
    src.decl = span(node);
    src.name = span(*name_node);
    src.body = span(*body);
    src.entries = entries(*body);
    if (const Node* base = node.child(NodeType::ThemeBase)) {
        src.base = span(*base);
        if (auto path = qualified(base->child(NodeType::QualifiedName)); path && !path->empty()) {
            def.base = written(*base->child(NodeType::QualifiedName));
        }
    }
    // The keys a theme no longer takes, with the rule that says it now.
    for (const Node* decl : body->all(NodeType::StyleDecl)) {
        const Node* key = decl->child(NodeType::Name);
        if (!key) {
            continue;
        }
        const std::string_view k = text(*key);
        if (k == "edge" || k == "edgeText") {
            report(Severity::Error, span(*key),
                "A theme colours lines with a rule: write `style relationship { "
                    + std::string(k == "edge" ? "stroke" : "fontColor") + " … }`");
        }
    }
    def.values = block_values(*body, theme_keys(), "theme", { "edge", "edgeText" });
    for (const auto& child : body->children) {
        if (child.type == NodeType::ThemeNode) {
            // The old spelling of a rule.
            const Node* kind = child.child(NodeType::Name);
            if (!kind) {
                continue;
            }
            const std::string_view k = text(*kind);
            const std::string selector = k == "default" ? "*"
                : k == "external"                       ? "tag \"external\""
                                                        : std::string(k);
            report(Severity::Error, span(*kind),
                "A theme's look for a kind is a style rule: write `style " + selector + " { … }`");
            continue;
        }
        if (child.type != NodeType::StyleBlock) {
            continue;
        }
        const Node* selector = child.child(NodeType::StyleSelector);
        const Node* block = child.child(NodeType::StyleBody);
        if (!selector || !block) {
            continue;
        }
        def.rules.push_back(style_rule(*selector, *block, true));
        if (const Node* kind = selector->child(NodeType::ElementKind)) {
            theme_selector_kinds_.push_back({ kind, def.rules.back().target });
        }
        src.rules.push_back(style_source(child, *selector, *block));
    }
    model().themes.push_back(std::move(def));
    result_.source_map.themes.push_back(std::move(src));
}

void Lowering::theme_cycles()
{
    const auto& themes = result_.model.themes;
    for (std::size_t i = 0; i < themes.size(); ++i) {
        const ThemeDef& t = themes[i];
        if (!t.base || t.imported_from) {
            continue; // an imported one is checked in its file
        }
        const Node* base_node = nullptr;
        walk(result_.tree.root, [&](const Node& n) {
            if (base_node) {
                return false;
            }
            if (n.type == NodeType::ThemeBase && n.from >= result_.source_map.themes[i].decl.from
                && n.to <= result_.source_map.themes[i].decl.to) {
                base_node = &n;
            }
            return true;
        });
        Span at = base_node ? span(*base_node) : result_.source_map.themes[i].name;
        check_theme_ref(*t.base, at);
        std::string current = *t.base;
        for (int step = 0; step <= static_cast<int>(themes.size()); ++step) {
            if (current == t.name) {
                report(Severity::Error, at, "Theme \"" + t.name + "\" extends itself");
                break;
            }
            auto next = std::find_if(
                themes.begin(), themes.end(), [&](const ThemeDef& d) { return d.name == current; });
            if (next == themes.end() || !next->base) {
                break;
            }
            current = *next->base;
        }
    }
}

/// The document's `theme name`. It is written once; of several the last wins, but an unknown theme
/// does not replace a known one.
void Lowering::theme_decl(const Node& node)
{
    bool known = false;
    auto name = theme_name(node, known);
    if (!name) {
        return;
    }
    // The last theme the document knows wins (a later unknown one does not replace it).
    const bool wins = known || !theme_known_;
    if (result_.source_map.theme) {
        report(Severity::Warning, span(node),
            wins ? "The theme is already set; the last `theme` wins"
                 : "The theme is already set above; remove one");
    }
    // The one that does not count: a library's theme the library does not have says so here.
    if (const Node* lost = wins ? theme_clause_ : &node) {
        report_not_in_library(*lost, "theme", "themes");
    }
    if (!wins) {
        return;
    }
    theme_clause_ = &node;
    model().theme = std::move(name);
    result_.source_map.theme = span(node);
    theme_known_ = known;
}

/// A `style` block, added to the model as a rule.
void Lowering::style_block(const Node& node)
{
    const Node* selector = node.child(NodeType::StyleSelector);
    const Node* body = node.child(NodeType::StyleBody);
    if (!selector || !body) {
        return;
    }
    StyleRule rule = style_rule(*selector, *body, false);
    if (const Node* kind = selector->child(NodeType::ElementKind)) {
        (rule.target == StyleTarget::Relationships ? relationship_selector_kinds_ : selector_kinds_)
            .push_back(kind);
    }
    model().styles.push_back(std::move(rule));
    result_.source_map.styles.push_back(style_source(node, *selector, *body));
}

/// Where the parts of a `style` block are in the text.
StyleSource Lowering::style_source(const Node& node, const Node& selector, const Node& body)
{
    const Node* kind = selector.child(NodeType::ElementKind);
    return { span(node), span(selector), span(body), entries(body),
        kind ? std::optional(span(*kind)) : std::nullopt };
}

StyleRule Lowering::style_rule(const Node& selector, const Node& body, bool in_theme)
{
    StyleRule rule;
    if (selector.child(NodeType::Keyword)) {
        rule.target = StyleTarget::Relationships;
    }
    if (const Node* kind = selector.child(NodeType::ElementKind)) {
        rule.kind = kind_text(*kind);
    }
    if (const Node* tag = selector.child(NodeType::Tag)) {
        if (const Node* value = tag->child(NodeType::String)) {
            rule.tag = unquote(text(*value));
        }
    }
    BlockKeys said_keys;
    for (const Node* decl : body.all(NodeType::StyleDecl)) {
        const Node* key = decl->child(NodeType::Name);
        if (!key) {
            continue;
        }
        std::string value;
        const Node* str = decl->child(NodeType::String);
        const Node* number = decl->child(NodeType::Number);
        const Node* word = decl->child(NodeType::Identifier);
        const Node* dotted = decl->child(NodeType::QualifiedName);
        if (str) {
            value = unquote(text(*str));
        } else if (number) {
            value = *decl_value(*decl);
        } else if (word) {
            value = std::string(text(*word));
        } else if (dotted) {
            value = text(*key) == "shape" ? written(*dotted) : std::string(text(*dotted));
        } else {
            continue;
        }
        std::string k(text(*key));
        bool taken = true;
        if (k == "shape" && in_theme && rule.target != StyleTarget::Relationships) {
            report(Severity::Error, span(*key),
                "A theme colours what the document draws and cannot set a shape: give the kind its "
                "shape in "
                "`kind` or in the document's `style` block");
            continue;
        }
        if (in_theme
            && (k == "labelAt"
                || (rule.target == StyleTarget::Relationships
                    && (k == "align" || k == "verticalAlign")))) {
            // Layout reads where labels go from the document, so a theme's would draw a port's
            // name inside an owner that has no room for it, and move no line's label.
            report(Severity::Warning, span(*key),
                "A theme colours what the document draws and does not place labels: write " + k
                    + " in the document's style block");
            continue;
        }
        if (k == "kindText" && (in_theme || rule.target == StyleTarget::Relationships)) {
            // Layout sizes a box by the document's blocks and kinds alone, so a theme's would leave
            // room for text it hides; a line's keyword («include») is its meaning, not its kind's
            // label.
            report(Severity::Warning, span(*key),
                in_theme ? "A theme colours what the document draws and does not hide text: write "
                           "kindText in the document's style block"
                         : "kindText hides an element's kind text and does nothing on a line");
            continue;
        }
        if (k == "shape" && rule.target == StyleTarget::Relationships) {
            report(Severity::Warning, span(*key), "\"shape\" is ignored on relationships");
        } else if (k == "shape") {
            if (!number && is_qualified_name(value)) {
                check_shape(rule.kind.value_or(""), value, span(*decl->last_child()));
                // A block that names an element is checked against its kind once the model is read.
                if (rule.kind) {
                    rule_shapes_.push_back(
                        { model().styles.size(), value, span(*decl->last_child()) });
                }
            } else {
                report(Severity::Error, span(*decl->last_child()),
                    "A shape is a name, such as cylinder or alias:shape");
                continue;
            }
        } else if (decl->child(NodeType::Error)) {
            continue; // an error already
        } else {
            taken = check_block_entry(k, value, span(*key), *decl,
                rule.kind && rule.target == StyleTarget::Elements && !in_theme);
            if (quoted_numbers(k, value, span(*key), *decl, taken)) {
                continue;
            }
            // A side moves only a port: a block that names something else is checked once the model
            // is read.
            if (taken && k == "side" && rule.kind && !in_theme
                && rule.target != StyleTarget::Relationships) {
                rule_sides_.push_back({ model().styles.size(), value, span(*key) });
            }
            // A port's name goes by `labelAt` alone, checked once the model is read too.
            if (taken && is_label_position(k) && rule.kind
                && rule.target != StyleTarget::Relationships) {
                label_positions_.push_back({ *rule.kind, k, span(*key) });
            }
            if (taken && k == "labelAt") {
                rule_label_ats_.push_back({ model().styles.size(), value, span(*key) });
            } else if (taken && is_place_key(k)) {
                rule_places_.push_back({ model().styles.size(), k, span(*key) });
            }
        }
        if (word) {
            value = style_truth(std::move(value));
        }
        if (key_wins(said_keys, k, taken, *decl)) {
            rule.style.set(std::move(k), std::move(value));
        }
    }
    return rule;
}

} // namespace dd::dsl::lowering
