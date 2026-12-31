#pragma once

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <initializer_list>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "diadraw/base/json.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/model/model.hpp"
#include "diadraw/model/operations.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"

namespace dd::test {

#if !defined(_WIN32)
/// Sets an environment variable for its lifetime, and puts back what it was on any exit.
class ScopedEnv {
public:
    ScopedEnv(std::string name, const std::string& value)
        : name_(std::move(name))
    {
        if (const char* was = std::getenv(name_.c_str())) {
            was_ = was;
        }
        setenv(name_.c_str(), value.c_str(), 1);
    }
    ~ScopedEnv()
    {
        if (was_) {
            setenv(name_.c_str(), was_->c_str(), 1);
        } else {
            unsetenv(name_.c_str());
        }
    }
    ScopedEnv(const ScopedEnv&) = delete;
    ScopedEnv& operator=(const ScopedEnv&) = delete;

private:
    std::string name_;
    std::optional<std::string> was_;
};
#endif

/// The fastest of `runs` calls of `run`, in seconds: what a Cost test compares.
template <class F> double fastest_seconds(F&& run, int runs = 3)
{
    double best = 1e9;
    for (int i = 0; i < runs; ++i) {
        const auto start = std::chrono::steady_clock::now();
        run();
        best = std::min(
            best, std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
    }
    return best;
}

/// Removes a directory and what is in it when it goes out of scope.
struct RemoveDirectory {
    std::filesystem::path path;
    explicit RemoveDirectory(std::filesystem::path p)
        : path(std::move(p))
    {
    }
    RemoveDirectory(const RemoveDirectory&) = delete;
    RemoveDirectory& operator=(const RemoveDirectory&) = delete;
    ~RemoveDirectory()
    {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }
};

/// A parse that must have no diagnostics: each one fails the test.
inline dsl::ParseResult parse_clean(std::string_view source)
{
    auto r = dsl::parse(source);
    for (const auto& d : r.diagnostics) {
        ADD_FAILURE() << d.line << ":" << d.column << " " << d.message;
    }
    return r;
}

/// The text that a `{ from, to }` span of a source map's JSON covers in `text`, where every
/// offset is `shift` less than its byte (the count of bytes before it that UTF-16 does not
/// count). A span that is missing, or that does not lie in the text, gives words that no text
/// under test is, so a regression fails the comparison and does not crash the test.
inline std::string span_text(std::string_view text, const Json* span, std::size_t shift = 0)
{
    const Json* begin = span ? span->get("from") : nullptr;
    const Json* end = span ? span->get("to") : nullptr;
    // An end that is no number is no span either: `as_number` would throw.
    if (!begin || !end || !begin->is_number() || !end->is_number()) {
        return "(no span)";
    }
    const double from = begin->as_number();
    const double to = end->as_number();
    // Written so that a NaN fails each test.
    if (!(from >= 0) || !(to >= from)
        || !(to + static_cast<double>(shift) <= static_cast<double>(text.size()))) {
        return "(out of range)";
    }
    const auto first = static_cast<std::size_t>(from) + shift;
    return std::string(text.substr(first, static_cast<std::size_t>(to) + shift - first));
}

/// The lines of an element's compartment `name`, empty when it has none.
inline std::vector<std::string> compartment_lines_of(const Element& e, std::string_view name)
{
    const std::vector<std::string>* lines = e.compartment_lines(name);
    return lines ? *lines : std::vector<std::string> { };
}

/// The ids of a resolved view's elements, in its order.
inline std::vector<std::string> element_ids(const ResolvedView& view)
{
    std::vector<std::string> out;
    out.reserve(view.elements.size());
    for (const auto& e : view.elements) {
        out.push_back(e.id);
    }
    return out;
}

/// The messages of a parse's diagnostics of one severity.
inline std::vector<std::string> messages(const dsl::ParseResult& r, dsl::Severity severity)
{
    std::vector<std::string> out;
    for (const auto& d : r.diagnostics) {
        if (d.severity == severity) {
            out.push_back(d.message);
        }
    }
    return out;
}
inline std::vector<std::string> errors(const dsl::ParseResult& r)
{
    return messages(r, dsl::Severity::Error);
}
inline std::vector<std::string> warnings(const dsl::ParseResult& r)
{
    return messages(r, dsl::Severity::Warning);
}

/// The model `source` declares, with a default view; any diagnostic fails the test.
inline Model parsed_model(const std::string& source)
{
    auto r = dsl::parse(source);
    for (const auto& d : r.diagnostics) {
        ADD_FAILURE() << d.line << ": " << d.message;
    }
    return with_default_view(r.model);
}

/// The fill, line and text colour a theme's rules give an element of `kind` with `tags`, over the
/// theme's base colours.
inline NodeStyle theme_node(
    const Theme& t, std::string_view kind, const std::vector<std::string>& tags = { })
{
    Element e;
    e.id = "\x01"; // no rule names it
    e.kind = std::string(kind);
    e.tags = tags;
    const Style s = rule_style(RuleIndex(t.rules), e, Style { });
    auto pick = [&](std::string_view key, const std::string& fallback) {
        const std::string* v = s.find(key);
        return v && !v->empty() ? *v : fallback;
    };
    return { pick("fill", t.base.fill), pick("stroke", t.base.stroke),
        pick("fontColor", t.base.text) };
}

/// Fails the current test and stops it. For helpers that return a value, where googletest's
/// ASSERT_* macros cannot be used; the test runner reports the exception as well.
[[noreturn]] inline void stop(const std::string& message)
{
    ADD_FAILURE() << message;
    throw std::runtime_error(message);
}

/// `line:column severity message` for each diagnostic of a parse, to compare them whole.
inline std::vector<std::string> summary(const dsl::ParseResult& r)
{
    std::vector<std::string> out;
    for (const auto& d : r.diagnostics) {
        out.push_back(std::to_string(d.line) + ":" + std::to_string(d.column) + " "
            + (d.severity == dsl::Severity::Error ? "error " : "warning ") + d.message);
    }
    return out;
}

/// The value of a result that must succeed.
template <class T> T ok(Result<T> r)
{
    if (!r.ok()) {
        stop(r.error().message);
    }
    return std::move(*r);
}

/// Applies operations to an empty model; fails the test if any is refused.
inline Model build(std::initializer_list<Operation> ops)
{
    Model m;
    for (const auto& op : ops) {
        m = ok(apply_operation(m, op));
    }
    return m;
}

/// The model after an operation that must succeed.
inline Model apply_ok(const Model& m, const Operation& op) { return ok(apply_operation(m, op)); }

/// The error message of an operation that must fail.
inline std::string apply_error(const Model& m, const Operation& op)
{
    auto r = apply_operation(m, op);
    if (r.ok()) {
        stop("the operation was expected to fail");
    }
    return r.error().message;
}

/// One view of a model, laid out with the renderer's measure and rendered as SVG.
inline std::string render(
    const Model& model, std::string_view view_id, const RenderOptions& options = { })
{
    auto view = ok(resolve_view(model, view_id));
    auto geometry = ok(layout(view, create_measure()));
    return render_svg(view, geometry, options);
}

/// The art of the built-in libraries a model uses (`import "uml"`), as hosts resolve it.
inline LibraryArt builtin_art(const Model& model)
{
    return library::resolve_uses(
        model.libraries.value_or(std::vector<LibraryUse> { }), { library::builtin_source() })
        .set.renderer();
}

/// One view laid out as a host lays it out, with the built-in libraries the model uses.
inline Geometry layout_with_libraries(const Model& model, std::string_view view_id)
{
    LibraryArt library_art = builtin_art(model);
    auto view = ok(resolve_view(model, view_id, kind_bases(library_art.kinds)));
    LibraryArt art = notation_art(library_art, view.view.notation);
    draw_in_notation(view, art);
    return ok(layout(view, create_measure(default_theme(), art.shapes, art.kinds)));
}

/// One view rendered as a host draws it, with `library_art` drawn in the view's notation, and
/// `themes` (a library set's theme_resolver) for the themes the view names.
inline std::string render_with_art(const Model& model, std::string_view view_id,
    const LibraryArt& library_art, const ThemeResolver& themes = { })
{
    auto view = ok(resolve_view(model, view_id, kind_bases(library_art.kinds)));
    LibraryArt art = notation_art(library_art, view.view.notation);
    draw_in_notation(view, art);
    auto geometry = ok(layout(view, create_measure(default_theme(), art.shapes, art.kinds)));
    RenderOptions options;
    options.shapes = art.shapes;
    options.kinds = art.kinds;
    options.relationships = art.relationships;
    options.line_notations = art.line_notations;
    options.kind_facts = art.kind_facts;
    options.relationship_ends = art.relationship_ends;
    options.themes = themes;
    return render_svg(view, geometry, options);
}

/// Manifest issues as `E path: message` and `W path: message` lines.
inline std::vector<std::string> issue_lines(const std::vector<library::ManifestIssue>& issues)
{
    std::vector<std::string> out;
    for (const auto& i : issues) {
        out.push_back((i.error ? "E " : "W ") + (i.path ? *i.path + ": " : "") + i.message);
    }
    return out;
}

/// The built-in library `name` as `import "name@^1" as alias` resolves it.
inline library::LibrarySet builtin_set(const std::string& name, const std::string& alias)
{
    return library::resolve_uses({ { name, "^1", alias } }, { library::builtin_source() }).set;
}

/// The model's references `set` does not know, as `E id: message` and `W id: message` lines.
inline std::vector<std::string> unknown_reference_lines(
    const Model& model, const library::LibrarySet& set)
{
    std::vector<std::string> out;
    for (const auto& u : library::LibraryCheck(model, set).unknown_references()) {
        out.push_back((u.error ? "E " : "W ") + u.element + ": " + u.message());
    }
    return out;
}

/// One view rendered as a host draws it, with the built-in libraries the model uses (and `themes`,
/// as render_with_art takes them).
inline std::string render_with_libraries(
    const Model& model, std::string_view view_id, const ThemeResolver& themes = { })
{
    return render_with_art(model, view_id, builtin_art(model), themes);
}

/// The `<g class="cls" data-id="id" …>…` group of one rendered node or edge (turned or not), up
/// to its first `</g>`; empty when the SVG has none.
inline std::string item_svg(const std::string& svg, const std::string& cls, const std::string& id)
{
    auto at = svg.find("<g class=\"" + cls + "\" data-id=\"" + id + "\"");
    if (at == std::string::npos) {
        return "";
    }
    return svg.substr(at, svg.find("</g>", at) - at);
}

/// The box the first text of `id`'s node (`<g class="dd-node" data-id="id">`) is drawn in,
/// reckoned from its `x`, `y`, `font-size` and `text-anchor`: `letters` wide at 0.7 of the font
/// size each (enough for capitals and a semibold weight), as high as the font size and centred on
/// `y` (the renderer's `dominant-baseline="central"`). Nothing when the node has no text.
inline std::optional<Box> text_box(
    const std::string& svg, const std::string& id, std::size_t letters)
{
    const std::string node = item_svg(svg, "dd-node", id);
    const auto at = node.find("<text");
    if (at == std::string::npos) {
        return std::nullopt;
    }
    const auto end = node.find('>', at);
    auto attr = [&](const std::string& name) -> std::optional<std::string> {
        const auto from = node.find(" " + name + "=\"", at);
        if (from == std::string::npos || from > end) {
            return std::nullopt;
        }
        const auto start = from + name.size() + 3;
        return node.substr(start, node.find('"', start) - start);
    };
    const auto x = attr("x"), y = attr("y"), size_text = attr("font-size"),
               anchor = attr("text-anchor");
    if (!x || !y) {
        return std::nullopt;
    }
    const double size = size_text ? std::stod(*size_text) : 14;
    const double width = static_cast<double>(letters) * size * 0.7, from = std::stod(*x);
    const double left = anchor == "middle" ? from - width / 2
        : anchor == "end"                  ? from - width
                                           : from;
    return Box { left, std::stod(*y) - size / 2, width, size };
}

inline bool contains(const std::string& haystack, const std::string& needle)
{
    return haystack.find(needle) != std::string::npos;
}

/// Whether the node `child` lies within the node `parent` in `g`; false when either has no box.
inline bool inside(const Geometry& g, std::string_view child, std::string_view parent)
{
    const Box* c = g.nodes.find(child);
    const Box* p = g.nodes.find(parent);
    return c && p && c->within(*p);
}

/// A model with what its style blocks say of each item on the item: its draw.io look
/// (ImportedLooks) in its `style`, or for an item without one the keys of the first block that
/// names it, and the shape its blocks give in its `shape` alone, where resolve_view leaves it in
/// the style. What an importer's test reads a cell's look by; no view is drawn from it.
inline Model as_drawn(const Model& model)
{
    Model out = model;
    const RuleIndex rules(model.styles, model.kinds);
    ImportedLooks looks(model.styles, model.kinds);
    const auto look_of = [&](const auto& item) {
        std::optional<Style> look = looks.look(item, item.style);
        for (const StyleRule& rule : model.styles) {
            if (!look && rule.kind == item.id && !rule.tag) {
                look = rule.style;
            }
        }
        if (look) {
            look->erase("shape");
        }
        return look;
    };
    for (const Element& e : model.elements) {
        Element drawn = e;
        apply_rule_shape(rules, drawn);
        drawn.style = look_of(e);
        out.elements.set(e.id, std::move(drawn));
    }
    for (const Relationship& r : model.relationships) {
        Relationship drawn = r;
        drawn.style = look_of(r);
        out.relationships.set(r.id, std::move(drawn));
    }
    return out;
}

} // namespace dd::test
