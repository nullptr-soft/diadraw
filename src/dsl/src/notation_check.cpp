// The notation check (notation_check.hpp): what a view draws that is not of the notation most of
// it is drawn in.

#include "diadraw/dsl/notation_check.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <map>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "diadraw/library/builtin.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/model/views_dynamic.hpp"

namespace dd::dsl {

namespace {

    /// The built-in kinds that count as C4's (dsl-principles.md, principle 8's exceptions); the
    /// other built-in kinds belong to no notation.
    constexpr std::array<std::string_view, 4> kC4Kinds { "person", "system", "container",
        "component" };
    constexpr std::string_view kC4 = "c4";

    /// The library `qualified` (`alias:name`) is of, by the name its `import` gives it (a view of
    /// it); empty for a name without an alias, and for an alias no `import` declares (lowering
    /// warns about that one).
    std::string_view library_of(const Model& model, std::string_view qualified)
    {
        const auto colon = qualified.find(':');
        if (colon == std::string_view::npos || !model.libraries) {
            return { };
        }
        const std::string_view alias = qualified.substr(0, colon);
        const auto use = std::ranges::find(*model.libraries, alias, &LibraryUse::alias);
        return use == model.libraries->end() ? std::string_view() : std::string_view(use->name);
    }

    /// The notation of a kind whose lineage (the kind, then what it is built on) is `lineage`.
    std::string_view lineage_notation(const Model& model, std::span<const std::string> lineage)
    {
        for (const auto& k : lineage) {
            if (k.find(':') != std::string::npos) {
                return library_of(model, k);
            }
            if (std::ranges::find(kC4Kinds, k) != kC4Kinds.end()) {
                return kC4;
            }
        }
        return { };
    }

    /// The notation a view is drawn in, and how it was found.
    struct ViewNotation {
        std::string_view notation;
        /// Of how many of the elements it draws that belong to a notation (`total`), how many
        /// belong to it.
        std::size_t count = 0;
        std::size_t total = 0;
        /// The view's `notation` statement, when it broke a tie.
        std::optional<std::string> tie_broken_by;
    };

    /// The notation `view` is drawn in: the one most of the elements it draws belong to
    /// (`notations`, one per element, empty for none); at a tie, the library of its `notation`
    /// statement when that is one of the tied. None when it draws no element of a notation, or the
    /// tie stays.
    std::optional<ViewNotation> view_notation(
        const Model& model, const View& view, std::span<const std::string_view> notations)
    {
        std::map<std::string_view, std::size_t> counts;
        std::size_t total = 0;
        for (const auto n : notations) {
            if (!n.empty()) {
                ++counts[n];
                ++total;
            }
        }
        if (counts.empty()) {
            return std::nullopt;
        }
        const std::size_t most = std::ranges::max(counts | std::views::values);
        std::vector<std::string_view> ahead;
        for (const auto& [n, count] : counts) {
            if (count == most) {
                ahead.push_back(n);
            }
        }
        if (ahead.size() == 1) {
            return ViewNotation { ahead.front(), most, total, std::nullopt };
        }
        if (!view.notation) {
            return std::nullopt;
        }
        const std::string_view declared = library_of(model, *view.notation);
        if (declared.empty() || std::ranges::find(ahead, declared) == ahead.end()) {
            return std::nullopt;
        }
        return ViewNotation { declared, most, total, *view.notation };
    }

    /// `"a"`, `"a" and "b"`, `"a", "b" and "c"`.
    std::string quoted_list(std::span<const std::string> words)
    {
        std::string out;
        for (std::size_t i = 0; i < words.size(); ++i) {
            if (i > 0) {
                out += i + 1 == words.size() ? " and " : ", ";
            }
            out += '"' + words[i] + '"';
        }
        return out;
    }

    /// One view an item is off the notation of: its id and its index in the views' notations.
    struct Off {
        std::string view;
        std::size_t notation = 0;
    };

    using Group = std::pair<std::string_view, std::vector<const Off*>>;

    /// `but view "v" draws mostly c4 kinds (3 of 4 counted elements)`, or for several views, those
    /// drawn in each notation in turn.
    std::string off_views(
        const std::vector<Off>& offs, std::span<const std::optional<ViewNotation>> notations)
    {
        // By notation, in the order the views come.
        std::vector<Group> groups;
        for (const auto& off : offs) {
            const std::string_view notation = notations[off.notation]->notation;
            auto it = std::ranges::find(groups, notation, &Group::first);
            if (it == groups.end()) {
                groups.emplace_back(notation, std::vector<const Off*> { });
                it = std::prev(groups.end());
            }
            it->second.push_back(&off);
        }
        std::string out = "but ";
        for (std::size_t g = 0; g < groups.size(); ++g) {
            const auto& [notation, views] = groups[g];
            if (g > 0) {
                out += g + 1 == groups.size() ? " and " : ", ";
            }
            std::vector<std::string> ids;
            ids.reserve(views.size());
            for (const Off* off : views) {
                ids.push_back(off->view);
            }
            out += views.size() == 1 ? "view " : "views ";
            out += quoted_list(ids);
            const ViewNotation& first = *notations[views.front()->notation];
            if (views.size() == 1 && first.tie_broken_by) {
                out += " draws as many ";
                out += notation;
                out += " kinds as any other (its `notation " + *first.tie_broken_by
                    + "` breaks the tie)";
                continue;
            }
            out += views.size() == 1 ? " draws mostly " : " draw mostly ";
            out += notation;
            out += " kinds";
            if (views.size() == 1) {
                out += " (" + std::to_string(first.count) + " of " + std::to_string(first.total)
                    + " counted elements)";
            }
        }
        return out;
    }

    /// Where the `shape` an element draws with is written: its own `shape` clause, the `shape`
    /// entry of the last style block that applies to it with that shape, or the shape a declared
    /// kind names (its value: a kind's source map keeps no span of the whole entry); nullopt when
    /// the source map has none of them.
    std::optional<Span> shape_span(const ParseResult& parsed, const RuleIndex& rules,
        const Element& element, std::span<const std::string> lineage, const std::string& shape)
    {
        const auto& map = parsed.source_map;
        if (element.shape) {
            if (auto src = map.elements.find(element.id); src != map.elements.end()) {
                for (const auto& clause : src->second.clauses | std::views::reverse) {
                    if (clause.kind == ClauseSource::Kind::Shape) {
                        return clause.span;
                    }
                }
            }
            return std::nullopt;
        }
        std::vector<std::size_t> candidates;
        rules.candidates(lineage, element.id, element.tags, candidates);
        for (const std::size_t i : candidates | std::views::reverse) {
            const StyleRule& rule = rules.rules()[i];
            const std::string* given = rule.style.find("shape");
            if (!given || *given != shape || !rule.applies_to(element, lineage)
                || i >= map.styles.size()) {
                continue;
            }
            for (const auto& entry : map.styles[i].entries | std::views::reverse) {
                if (entry.key == "shape") {
                    return entry.span;
                }
            }
            return map.styles[i].selector;
        }
        const auto& kinds = parsed.model.kinds;
        for (const auto& kind : lineage) {
            for (std::size_t i = 0; i < kinds.size() && i < map.kinds.size(); ++i) {
                if (kinds[i].name == kind && kinds[i].shape == shape) {
                    return map.kinds[i].shape.value_or(map.kinds[i].name);
                }
            }
        }
        return std::nullopt;
    }

    /// The shape `element` draws with when something gives it one: its own, a style block's or its
    /// declared kind's (the nearest).
    std::optional<std::string> given_shape(const Model& model, const RuleIndex& rules,
        const Element& element, std::span<const std::string> lineage)
    {
        if (element.shape) {
            return element.shape;
        }
        const Style style = rule_style(rules, element, Style { });
        if (const std::string* shape = style.find("shape")) {
            return *shape;
        }
        for (const auto& kind : lineage) {
            for (const auto& def : model.kinds) {
                if (def.name == kind && def.shape) {
                    return def.shape;
                }
            }
        }
        return std::nullopt;
    }

    /// How a message names a line: by its name when it is written with one, else by its ends.
    std::string line_name(const ParseResult& parsed, const Relationship& r)
    {
        const auto src = parsed.source_map.relationships.find(r.id);
        if (src != parsed.source_map.relationships.end() && src->second.id) {
            return "The line \"" + r.id + "\"";
        }
        return "The line " + r.source.element + " -> " + r.target.element;
    }

    /// What an element draws as, worked out the first time a view draws it in its own notation.
    struct ShapeOf {
        std::optional<std::string>
            shape; ///< the shape it is given (own, by a style rule or by its kind), if any
        std::string_view library; ///< that shape's library
    };

} // namespace

std::vector<Diagnostic> notation_warnings(const ParseResult& parsed, std::string_view source)
{
    const Model& written = parsed.model;
    const KindBaseResolver bases = parsed.options.kind_bases
        ? parsed.options.kind_bases
        : library::builtin_kind_bases(written.libraries);
    const Model model = with_default_view(written);
    const RuleIndex rules(model.styles, model.kinds, bases);
    // A document drawn with the drawio theme draws its shapes as draw.io draws them.
    const bool drawio_looks = is_drawio_theme(model.theme, model.themes);

    // What does not depend on the view, worked out once: each kind's notation (a document has few
    // kinds), each element's, and each line's that has a kind of a library.
    std::unordered_map<std::string_view, std::string_view> by_kind;
    std::unordered_map<std::string_view, std::string_view> notations; // by element id
    notations.reserve(model.elements.size());
    for (const auto& e : model.elements) {
        auto [it, added] = by_kind.try_emplace(e.kind);
        if (added) {
            it->second = lineage_notation(model, rules.lineage(e.kind));
        }
        notations.emplace(e.id, it->second);
    }
    auto notation_of = [&](std::string_view id) -> std::string_view {
        const auto it = notations.find(id);
        return it == notations.end() ? std::string_view() : it->second;
    };
    std::unordered_map<const Relationship*, std::string_view> line_notations;
    for (const auto& r : model.relationships) {
        if (r.kind) {
            if (const std::string_view of
                = library_of(model, relationship_kind_root(model.kinds, *r.kind));
                !of.empty()) {
                line_notations.emplace(&r, of);
            }
        }
    }
    std::unordered_map<std::string_view, ShapeOf> shapes_of; // by element id, as views need them

    std::vector<std::optional<ViewNotation>> drawn_in; // in the views' order
    drawn_in.reserve(model.views.size());
    std::map<std::string, std::vector<Off>, std::less<>> elements; // by element id
    std::map<std::string, std::vector<Off>, std::less<>> lines; // by relationship id
    std::map<std::string, std::vector<Off>, std::less<>> shapes; // by element id
    std::vector<std::string_view> ids;
    std::vector<std::string_view> drawn;
    for (const auto& view : model.views) {
        // A sequence view draws lifelines and messages, whatever their kinds: it is not checked.
        if (view.scenario && !draws_scenario_on_boxes(model, view)) {
            drawn_in.emplace_back();
            continue;
        }
        const ViewMembers members = ViewResolver(model, view, bases).members();
        // The boxes it draws, outlines left out: an outline is a neighbour's parent, drawn round
        // it.
        ids.clear();
        for (const auto& id : members.shown) {
            if (!members.outlines.contains(id)) {
                ids.emplace_back(id);
            }
        }
        std::ranges::sort(ids); // NameSet's order is not the model's: keep the result stable
        drawn.clear();
        for (const auto id : ids) {
            drawn.push_back(notation_of(id));
        }
        drawn_in.push_back(view_notation(model, view, drawn));
        if (!drawn_in.back()) {
            continue;
        }
        const std::size_t index = drawn_in.size() - 1;
        const std::string_view notation = drawn_in.back()->notation;
        for (std::size_t i = 0; i < ids.size(); ++i) {
            if (!drawn[i].empty() && drawn[i] != notation) {
                elements[std::string(ids[i])].push_back(Off { view.id, index });
                continue;
            }
            const Element* element = model.elements.find(ids[i]);
            if (!element || drawio_looks) {
                continue; // a draw.io import's look is draw.io's
            }
            auto [it, added] = shapes_of.try_emplace(element->id);
            if (added) {
                it->second.shape
                    = given_shape(model, rules, *element, rules.lineage(element->kind));
                if (it->second.shape) {
                    it->second.library = library_of(model, *it->second.shape);
                }
            }
            if (it->second.library.empty() || it->second.library == notation) {
                continue;
            }
            shapes[element->id].push_back(Off { view.id, index });
        }
        // The lines it draws, at their ends or lifted, when any line has a kind of another library;
        // a scenario drawn on the boxes draws its messages instead.
        if (view.scenario || std::ranges::all_of(line_notations, [&](const auto& l) {
                return l.second == notation;
            })) {
            continue;
        }
        for (const auto& line : drawn_lines(model, members)) {
            const auto of = line_notations.find(line.relationship);
            if (of != line_notations.end() && of->second != notation) {
                lines[line.relationship->id].push_back(Off { view.id, index });
            }
        }
    }

    std::vector<Diagnostic> out;
    const auto& map = parsed.source_map;
    for (const auto& [id, offs] : elements) {
        const auto src = map.elements.find(id);
        if (src == map.elements.end()) {
            continue;
        }
        const Element* element = model.elements.find(id);
        out.push_back(Diagnostic { src->second.kind, Severity::Warning,
            '"' + id + "\" is of kind " + element->kind + ", " + off_views(offs, drawn_in) });
    }
    for (const auto& [id, offs] : shapes) {
        const Element* element = model.elements.find(id);
        const std::string& shape = *shapes_of.at(element->id).shape;
        std::optional<Span> at
            = shape_span(parsed, rules, *element, rules.lineage(element->kind), shape);
        if (!at) {
            if (const auto src = map.elements.find(id); src != map.elements.end()) {
                at = src->second.kind;
            }
        }
        if (!at) {
            continue;
        }
        out.push_back(Diagnostic { *at, Severity::Warning,
            '"' + id + "\" is drawn as " + shape + ", " + off_views(offs, drawn_in) });
    }
    for (const auto& [id, offs] : lines) {
        const auto src = map.relationships.find(id);
        if (src == map.relationships.end()) {
            continue;
        }
        const Relationship* r = model.relationships.find(id);
        out.push_back(Diagnostic { src->second.arrow, Severity::Warning,
            line_name(parsed, *r) + " is of kind " + *r->kind + ", " + off_views(offs, drawn_in) });
    }
    std::ranges::stable_sort(out, { }, [](const Diagnostic& d) { return d.span.from; });
    place_diagnostics(out, source);
    return out;
}

void add_notation_warnings(ParseResult& parsed, std::string_view source)
{
    merge_diagnostics(parsed, notation_warnings(parsed, source));
}

} // namespace dd::dsl
