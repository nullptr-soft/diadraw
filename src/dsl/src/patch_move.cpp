// The source patcher's plans that move an element: changing its id and moving its declaration into
// another element.

#include "patching.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/base/text.hpp"
#include "diadraw/dsl/print.hpp"

namespace dd::dsl::patching {

namespace {

    /// Where a reference at `at` is written: the innermost element body around it (its
    /// declaration's own line is in its parent's), or a view's body (from the view's scope); else
    /// the top level.
    std::vector<std::string> written_in(const ParseResult& parsed, const Span& at)
    {
        const auto& map = parsed.source_map;
        const ElementId* inner = nullptr;
        std::uint32_t size = 0;
        for (const auto& [id, e] : map.elements) {
            if (e.body && e.body->from <= at.from && at.to <= e.body->to
                && (!inner || e.body->to - e.body->from < size)) {
                inner = &id;
                size = e.body->to - e.body->from;
            }
        }
        if (inner) {
            return split_dots(*inner);
        }
        for (const auto& [id, vs] : map.views) {
            if (vs.body.from <= at.from && at.to <= vs.body.to) {
                const View* view = parsed.model.views.find(id);
                const std::string_view scope = view ? view->names_from() : std::string_view();
                return scope.empty() ? std::vector<std::string> { } : split_dots(scope);
            }
        }
        return { };
    }

    /// Whether `at` is in an `in` list after its first group, where a clause's word would end the
    /// list.
    bool after_an_in_lists_first_group(std::string_view src, const SourceMap& map, const Span& at)
    {
        auto after_first = [&](const std::vector<ClauseSource>& clauses) {
            return std::ranges::any_of(clauses, [&](const ClauseSource& c) {
                if (c.kind != ClauseSource::Kind::In
                    || !(c.span.from < at.from && at.to <= c.span.to)) {
                    return false;
                }
                // The clause's span starts at its keyword `in`; the first group follows it and its
                // blanks: anything written before `at` is a group, resolved or not.
                constexpr std::uint32_t kInLength = 2;
                const auto next = src.find_first_not_of(" \t", c.span.from + kInLength);
                return next != std::string_view::npos && next < at.from;
            });
        };
        return std::ranges::any_of(
                   map.elements, [&](const auto& e) { return after_first(e.second.clauses); })
            || std::ranges::any_of(
                map.relationships, [&](const auto& r) { return after_first(r.second.clauses); });
    }

    /// Whether `word`, written alone at `at`, would read as a clause's word: one that ends an `in`
    /// list, after that list's first group.
    bool reads_as_a_clause_word(
        std::string_view src, const SourceMap& map, const Span& at, std::string_view word)
    {
        return ends_a_group_list(word) && after_an_in_lists_first_group(src, map, at);
    }

    /// Whether `at` is in an arrow of a view that has a note, text, box or legend named `written`.
    bool names_a_decoration_where_an_arrow_ends(
        const ParseResult& parsed, const Span& at, std::string_view written)
    {
        auto arrow = arrow_at(parsed, at);
        return arrow && std::ranges::any_of(arrow->view->decorations, [&](const Decoration& d) {
            return d.kind != DecorationKind::Arrow && d.name == written;
        });
    }

    /// `written`, a name reference_to gives for `id` at `at`, unless it is a word that reads
    /// otherwise there: a clause's word after an `in` list's first group (it would end the list)
    /// or `lost`, `found` or `new` in a scenario's steps (a message end's words). Then `id` from
    /// the top level, which reads the same everywhere. So is an arrow's end that a decoration of
    /// its view is named, which a bare name reads as first.
    std::string written_there(const ParseResult& parsed, std::string_view src, const Span& at,
        std::string written, const ElementId& id)
    {
        const auto& map = parsed.source_map;
        if (reads_as_a_clause_word(src, map, at, written)) {
            return anchored_at_root(id);
        }
        if (names_a_decoration_where_an_arrow_ends(parsed, at, written)) {
            return anchored_at_root(id);
        }
        if (written == "lost" || written == "found" || written == "new") {
            const bool in_steps = std::ranges::any_of(map.scenarios, [&](const auto& s) {
                return s.second.body && s.second.body->from <= at.from
                    && at.to <= s.second.body->to;
            });
            return in_steps ? anchored_at_root(id) : written;
        }
        return written;
    }

    /// A reference's path as written, an empty part first when it is anchored at the top level.
    std::vector<std::string> written_path(
        std::string_view src, const ReferenceSource& ref, std::span<const Span> parts)
    {
        std::vector<std::string> path;
        path.reserve(parts.size() + 1);
        if (ref.anchor) {
            path.emplace_back(); // the `.` before the name
        }
        for (const auto& part : parts) {
            path.emplace_back(src.substr(part.from, part.to - part.from));
        }
        return path;
    }

} // namespace

std::optional<ArrowAt> arrow_at(const ParseResult& parsed, const Span& at)
{
    for (const auto& [id, source] : parsed.source_map.views) {
        if (at.from < source.body.from || source.body.to < at.to) {
            continue;
        }
        // Lowering keeps one span per decoration, in order (ViewSource::decorations).
        const View* view = parsed.model.views.find(id);
        if (!view || source.decorations.size() != view->decorations.size()) {
            return std::nullopt;
        }
        for (std::size_t i = 0; i < source.decorations.size(); ++i) {
            const Span& span = source.decorations[i];
            if (view->decorations[i].kind == DecorationKind::Arrow && span.from <= at.from
                && at.to <= span.to) {
                return ArrowAt { view, i };
            }
        }
        return std::nullopt;
    }
    return std::nullopt;
}

bool writes_word(std::string_view src, const SourceMap& map, std::string_view local)
{
    return std::ranges::any_of(map.references, [&](const ReferenceSource& ref) {
        return !ref.anchor && !ref.target.relationship
            && std::ranges::any_of(map.parts(ref),
                [&](const Span& p) { return src.substr(p.from, p.to - p.from) == local; });
    });
}

std::optional<std::vector<TextEdit>> hidden_references(std::string_view src,
    const ParseResult& parsed, const Model& after, std::string_view local, std::string_view skip)
{
    const auto& map = parsed.source_map;
    std::vector<TextEdit> edits;
    for (const auto& ref : map.references) {
        if (ref.target.relationship || ref.anchor
            || (!skip.empty() && is_within(ref.target.element, skip))) {
            continue;
        }
        auto parts = map.parts(ref);
        if (parts.empty() || std::ranges::none_of(parts, [&](const Span& p) {
                return src.substr(p.from, p.to - p.from) == local;
            })) {
            continue;
        }
        if (!after.elements.contains(ref.target.element)) {
            continue; // a scenario, written from where it is: update_source's check tells
        }
        const Span whole = ref.whole(parts);
        const auto scope = written_in(parsed, whole);
        if (resolve_reference(after, written_path(src, ref, parts), scope) == ref.target) {
            continue;
        }
        auto text = reference_to(after, scope, ref.target);
        if (!text) {
            return std::nullopt;
        }
        edits.push_back({ whole.from, whole.to,
            written_there(parsed, src, whole, std::move(*text), ref.target.element) });
    }
    return edits;
}

std::optional<std::vector<TextEdit>> references_from(std::string_view src,
    const ParseResult& parsed, const ViewSource& vs, const View& view,
    const std::vector<std::string>& scope)
{
    // An arrow's end reads a decoration's name first, as in written_there, whose other cases are
    // not in a view's body. Lowering keeps one span per decoration, in the text's order.
    std::set<std::string_view> decorations;
    std::vector<Span> arrows;
    if (vs.decorations.size() == view.decorations.size()) {
        for (std::size_t i = 0; i < vs.decorations.size(); ++i) {
            const Decoration& d = view.decorations[i];
            if (d.kind == DecorationKind::Arrow) {
                arrows.push_back(vs.decorations[i]);
            } else if (d.name) {
                decorations.insert(*d.name);
            }
        }
    }
    auto in_an_arrow = [&](const Span& at) {
        auto next = std::ranges::upper_bound(arrows, at.from, { }, &Span::from);
        return next != arrows.begin() && at.to <= std::prev(next)->to;
    };
    std::vector<TextEdit> edits;
    for (const auto& ref : parsed.source_map.references) {
        const auto parts = parsed.source_map.parts(ref);
        if (parts.empty() || ref.anchor || ref.target.relationship) {
            continue;
        }
        const Span whole = ref.whole(parts);
        if (whole.from < vs.body.from || vs.body.to < whole.to
            || resolve_reference(parsed.model, written_path(src, ref, parts), scope)
                == ref.target) {
            continue;
        }
        auto text = reference_to(parsed.model, scope, ref.target);
        if (!text) {
            return std::nullopt;
        }
        if (decorations.contains(*text) && in_an_arrow(whole)) {
            text = anchored_at_root(ref.target.element);
        }
        edits.push_back({ whole.from, whole.to, std::move(*text) });
    }
    return edits;
}

std::optional<std::string> hidden_line(
    std::string_view src, const ParseResult& parsed, const Model& after)
{
    std::map<std::uint32_t, const std::pair<const ViewId, ViewSource>*> bodies;
    for (const auto& view : parsed.source_map.views) {
        bodies.emplace(view.second.body.from, &view);
    }
    auto finds = [](const Model& model, const View* view, const std::vector<std::string>& path) {
        const std::string_view of = view ? view->names_from() : std::string_view();
        return resolve_reference(
            model, path, of.empty() ? std::vector<std::string> { } : split_dots(of));
    };
    for (const auto& ref : parsed.source_map.references) {
        const auto parts = parsed.source_map.parts(ref);
        if (!ref.target.relationship || parts.empty()) {
            continue;
        }
        const Span whole = ref.whole(parts);
        const auto next = bodies.upper_bound(whole.from);
        if (next == bodies.begin() || std::prev(next)->second->second.body.to < whole.to) {
            continue;
        }
        const ViewId& id = std::prev(next)->second->first;
        const auto path = written_path(src, ref, parts);
        const auto found = finds(after, after.views.find(id), path);
        if (found && !finds(parsed.model, parsed.model.views.find(id), path)) {
            return "in view \"" + id + "\", \"" + join(path, ".") + "\" would be the element "
                + found->element
                + " and not the line of that name; give one of them another name first";
        }
    }
    return std::nullopt;
}

Plan plan_change_element_id(
    std::string_view src, const ParseResult& parsed, const op::ChangeElementId& o)
{
    const auto& map = parsed.source_map;
    auto decl = map.elements.find(o.id);
    if (decl == map.elements.end()) {
        return std::nullopt;
    }
    auto dot = o.to.rfind('.');
    std::string local = dot == std::string::npos ? o.to : o.to.substr(dot + 1);
    if (!is_identifier(local)) {
        return std::nullopt;
    }
    // The renamed part's index in a dotted id.
    auto depth = static_cast<std::size_t>(std::count(o.id.begin(), o.id.end(), '.'));
    std::vector<TextEdit> edits { { decl->second.name.from, decl->second.name.to, local } };
    std::set<std::uint32_t> seen { decl->second.name.from };
    // The model as the rename leaves it, worked out when a reference needs it.
    std::optional<Model> after;
    auto renamed_model = [&]() -> const Model* {
        if (!after) {
            auto applied = apply_operation(parsed.model, o);
            if (!applied) {
                return nullptr;
            }
            after = std::move(applied->model);
        }
        return &*after;
    };
    // Renamed to a clause's word, a group written by that name alone after the first group of an
    // `in` would end the list there: it is written by its full id instead, a path with a `.` as
    // Printer::in writes one, or from the top level (`.source`) when it is top-level or an
    // element nearer the reference takes that path.
    for (const auto& ref : map.references) {
        if (!is_within(ref.target.element, o.id)) {
            continue;
        }
        if (ref.count > ref.path_length()) {
            return std::nullopt;
        }
        // The renamed part is path part `depth`; written from inside the element, it is not
        // written.
        if (ref.path_index(0) > depth) {
            continue;
        }
        const Span& part = map.parts(ref)[depth - ref.path_index(0)];
        const bool alone = ref.count == 1 && ref.target.element == o.id;
        if (!seen.insert(part.from).second) {
            continue;
        }
        // An anchored name (`.x`) is a whole path, which never reads as a clause's word.
        if (!alone || ref.anchor || !reads_as_a_clause_word(src, map, part, local)) {
            edits.push_back({ part.from, part.to, local });
            continue;
        }
        const Model* renamed = renamed_model();
        if (!renamed) {
            return std::nullopt;
        }
        const bool whole_reads = o.to.find('.') != std::string::npos
            && resolve_reference(*renamed, split_dots(o.to), written_in(parsed, part))
                == Endpoint { o.to };
        edits.push_back({ part.from, part.to, whole_reads ? o.to : anchored_at_root(o.to) });
    }
    // A reference the new name would hide (inside `shop`, the top-level `db` once `shop.cart` is
    // `shop.db`) is written again as one that still reaches what it names. (A hidden full id is
    // caught by update_source's check.)
    if (writes_word(src, map, local)) {
        const Model* renamed = renamed_model();
        if (!renamed) {
            return std::nullopt;
        }
        auto hidden = hidden_references(src, parsed, *renamed, local, o.id);
        if (!hidden) {
            return std::nullopt;
        }
        for (auto& e : *hidden) {
            if (!seen.insert(e.from).second) {
                return std::nullopt;
            }
            edits.push_back(std::move(e));
        }
    }
    if (!SourcePatcher(parsed, edits).rewrite_routes(o.relationships, RouteEnds::Follow)) {
        return std::nullopt;
    }
    return merge_edits(std::move(edits));
}

namespace {

    /// Joins an insertion to the edit it touches (an insertion where a deletion starts or ends), so
    /// the edits are disjoint, as an editor transaction needs them; nothing when two edits overlap.
    Plan disjoint(std::vector<TextEdit> edits)
    {
        std::stable_sort(edits.begin(), edits.end(), [](const TextEdit& a, const TextEdit& b) {
            return a.from != b.from ? a.from < b.from : a.to < b.to;
        });
        std::vector<TextEdit> out;
        for (auto& e : edits) {
            if (!out.empty()) {
                TextEdit& last = out.back();
                if (e.from == last.to && (e.from == e.to || last.from == last.to)) {
                    last.to = e.to;
                    last.insert += e.insert;
                    continue;
                }
                if (e.from < last.to) {
                    return std::nullopt;
                }
            }
            out.push_back(std::move(e));
        }
        return out;
    }

} // namespace

Plan plan_move_element(std::string_view src, const ParseResult& parsed, const op::MoveElement& o)
{
    const auto& map = parsed.source_map;
    auto found = map.elements.find(o.id);
    if (found == map.elements.end()) {
        return std::nullopt;
    }
    const ElementSource& decl = found->second;
    auto dot = o.id.rfind('.');
    const std::string local = dot == std::string::npos ? o.id : o.id.substr(dot + 1);
    // Its name as written is its own last part (a model read from JSON may say otherwise).
    if (src.substr(decl.name.from, decl.name.to - decl.name.from) != local) {
        return std::nullopt;
    }
    auto applied = apply_operation(parsed.model, o);
    if (!applied) {
        return std::nullopt;
    }
    const Model& after = applied->model;
    const ElementId to = o.parent ? *o.parent + "." + local : local;
    const auto moved = parsed.model.renamed_ids(o.id, to);
    const std::vector<std::string> new_parent
        = o.parent ? split_dots(*o.parent) : std::vector<std::string> { };

    auto scope_of = [&](const Span& at) { return written_in(parsed, at); };
    const std::vector<std::string> old_scope_root = split_dots(o.id);

    // The comment lines right above it (no blank line between) go with it, as they describe it.
    const std::size_t decl_line = line_start(src, decl.decl.from);
    const bool own_line = trim(src.substr(decl_line, decl.decl.from - decl_line)).empty();
    std::size_t first_line = decl_line;
    if (own_line) {
        first_line = comments_above(src, decl_line);
    }
    TextEdit cut = deletion(src, decl.decl);
    if (cut.from != decl_line) {
        first_line = decl_line; // not a line of its own: the comments stay
    } else {
        cut.from = u32(first_line);
    }
    std::vector<TextEdit> outer { cut };
    std::vector<TextEdit> inner;
    for (const auto& ref : map.references) {
        if (ref.target.relationship) {
            continue; // a line by its name: names are not scoped
        }
        auto parts = map.parts(ref);
        if (parts.empty()) {
            continue;
        }
        const Span whole = ref.whole(parts);
        const bool inside = decl.decl.from <= whole.from && whole.to <= decl.decl.to;
        auto now = moved.find(ref.target.element);
        const bool target_moved = now != moved.end();
        // Others keep resolving as before, unless the moved name now hides what they name: a path
        // is looked up whole under each scope around it, so any of its names can be the moved one.
        const bool names_local = std::ranges::any_of(
            parts, [&](const Span& p) { return src.substr(p.from, p.to - p.from) == local; });
        if (!inside && !target_moved && !names_local) {
            continue;
        }
        const std::vector<std::string> path = written_path(src, ref, parts);
        const ElementId& target = target_moved ? now->second : ref.target.element;
        if (!after.elements.contains(target)) {
            if (inside || target_moved) {
                return std::nullopt; // a scenario, written from where it is
            }
            continue;
        }
        std::vector<std::string> scope = scope_of(whole);
        if (inside) {
            // Inside the moved element its path follows it; on its own line it is in the new
            // parent.
            const bool within = scope.size() >= old_scope_root.size()
                && std::equal(old_scope_root.begin(), old_scope_root.end(), scope.begin());
            if (within) {
                std::vector<std::string> rebased = split_dots(to);
                rebased.insert(rebased.end(),
                    scope.begin() + static_cast<std::ptrdiff_t>(old_scope_root.size()),
                    scope.end());
                scope = std::move(rebased);
            } else {
                scope = new_parent;
            }
        }
        auto resolved = resolve_reference(after, path, scope);
        if (resolved && resolved->element == target) {
            continue;
        }
        if (ref.count > ref.path_length()) {
            return std::nullopt;
        }
        auto text = reference_to(after, scope, Endpoint { target });
        if (!text) {
            return std::nullopt;
        }
        *text = written_there(parsed, src, whole, std::move(*text), target);
        if (inside) {
            inner.push_back(
                { whole.from - decl.decl.from, whole.to - decl.decl.from, std::move(*text) });
        } else {
            outer.push_back({ whole.from, whole.to, std::move(*text) });
        }
    }
    if (!SourcePatcher(parsed, outer).rewrite_routes(o.relationships, RouteEnds::Follow)) {
        return std::nullopt;
    }

    // The declaration as it will read, flush left: its first line, then the others less its indent.
    std::string text
        = apply_edits(src.substr(decl.decl.from, decl.decl.to - decl.decl.from), std::move(inner));
    // A comment after it on its line goes with it, as the deletion takes the whole line.
    if (const auto rest = after_on_its_line(src, decl.decl); rest && !trim(*rest).empty()) {
        text.append(trim_end(*rest));
    }
    if (first_line < decl_line) {
        std::string above(src.substr(first_line, decl_line - first_line));
        text = above.substr(indent_of(src, first_line).size())
            + std::string(indent_of(src, decl.decl.from)) + text;
    }
    const std::string indent = indent_of(src, decl.decl.from);
    auto lines = split_lines(text);
    for (std::size_t i = 1; i < lines.size(); ++i) {
        if (lines[i].starts_with(indent)) {
            lines[i].erase(0, indent.size());
        }
    }
    text = join(lines, "\n");

    if (o.before) {
        auto next = map.elements.find(*o.before);
        if (next == map.elements.end()) {
            return std::nullopt;
        }
        std::size_t ls = line_start(src, next->second.decl.from);
        if (!trim(src.substr(ls, next->second.decl.from - ls)).empty()) {
            return std::nullopt;
        }
        // Above the comment lines that describe the element it goes in front of.
        ls = comments_above(src, ls);
        const std::string at = indent_of(src, next->second.decl.from);
        for (auto& l : lines) {
            if (!l.empty()) {
                l = at + l;
            }
        }
        outer.push_back({ u32(ls), u32(ls), join(lines, "\n") + "\n" });
    } else if (o.group) {
        auto g = map.groups.find(*o.group);
        if (g == map.groups.end()) {
            return std::nullopt;
        }
        append(outer, insert_into_body(src, g->second.body, text));
    } else if (o.parent) {
        auto p = map.elements.find(*o.parent);
        if (p == map.elements.end()) {
            return std::nullopt;
        }
        const ElementSource& parent = p->second;
        if (parent.body) {
            append(outer, insert_into_body(src, *parent.body, text));
        } else {
            const std::string at = indent_of(src, parent.decl.from);
            for (auto& l : lines) {
                if (!l.empty()) {
                    l = at + std::string(kBodyIndent) + l;
                }
            }
            outer.push_back(
                { parent.decl.to, parent.decl.to, " {\n" + join(lines, "\n") + "\n" + at + "}" });
        }
    } else {
        append(outer, insert_top_level(src, parsed, text));
    }
    return disjoint(std::move(outer));
}

} // namespace dd::dsl::patching
