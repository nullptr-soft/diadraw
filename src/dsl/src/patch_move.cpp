// The source patcher's plans that move an element: changing its id and moving its declaration into
// another element.

#include "patching.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/base/text.hpp"
#include "diadraw/dsl/print.hpp"

namespace dd::dsl::patching {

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
    // Renamed to a clause's word, a group written by that name alone after the first group of an
    // `in` would end the list there: it is written by its full id instead, a path with a `.` as
    // print_in writes one (which writes the shortest that reads back).
    std::vector<Span> in_clauses;
    if (ends_a_group_list(local)) {
        auto collect = [&](const std::vector<ClauseSource>& clauses) {
            for (const auto& c : clauses) {
                if (c.kind == ClauseSource::Kind::In) {
                    in_clauses.push_back(c.span);
                }
            }
        };
        for (const auto& [id, e] : map.elements) {
            collect(e.clauses);
        }
        for (const auto& [id, r] : map.relationships) {
            collect(r.clauses);
        }
    }
    auto after_the_first_group = [&](const Span& part) {
        for (const auto& c : in_clauses) {
            if (c.from < part.from && part.to <= c.to) {
                // The clause's span starts at its keyword `in`; the first group follows it and its
                // blanks: anything written before this part is a group, resolved or not. (A hidden
                // full id is caught by update_source's check.)
                constexpr std::uint32_t kInLength = 2;
                const auto next = src.find_first_not_of(" \t", c.from + kInLength);
                return next != std::string_view::npos && next < part.from;
            }
        }
        return false;
    };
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
        if (seen.insert(part.from).second) {
            edits.push_back(
                { part.from, part.to, alone && after_the_first_group(part) ? o.to : local });
        }
    }
    if (!rewrite_routes(parsed, o.relationships, edits, RouteEnds::Follow)) {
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
    const auto moved = renamed_ids(parsed.model, o.id, to);
    const std::vector<std::string> new_parent
        = o.parent ? split_dots(*o.parent) : std::vector<std::string> { };

    // Where a reference is written: the innermost element body around it (its declaration's own
    // line is in its parent's), or a view's body (from the view's scope); else the top level.
    auto scope_of = [&](const Span& at) -> std::vector<std::string> {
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
                return view && view->scope ? split_dots(*view->scope)
                                           : std::vector<std::string> { };
            }
        }
        return { };
    };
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
        const Span whole { parts.front().from, parts.back().to };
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
        std::vector<std::string> path;
        path.reserve(parts.size());
        for (const auto& part : parts) {
            path.emplace_back(src.substr(part.from, part.to - part.from));
        }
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
        if (inside) {
            inner.push_back(
                { whole.from - decl.decl.from, whole.to - decl.decl.from, std::move(*text) });
        } else {
            outer.push_back({ whole.from, whole.to, std::move(*text) });
        }
    }
    if (!rewrite_routes(parsed, o.relationships, outer, RouteEnds::Follow)) {
        return std::nullopt;
    }

    // The declaration as it will read, flush left: its first line, then the others less its indent.
    std::string text
        = apply_edits(src.substr(decl.decl.from, decl.decl.to - decl.decl.from), std::move(inner));
    // A comment after it on its line goes with it, as the deletion takes the whole line.
    {
        const std::size_t ls = line_start(src, decl.decl.from);
        const std::size_t le = line_end(src, decl.decl.to);
        const auto rest = src.substr(decl.decl.to, le - decl.decl.to);
        if (trim(src.substr(ls, decl.decl.from - ls)).empty() && blank_or_comment(rest)
            && !trim(rest).empty()) {
            text.append(trim_end(rest));
        }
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
        outer.push_back(insert_into_body(src, g->second.body, text));
    } else if (o.parent) {
        auto p = map.elements.find(*o.parent);
        if (p == map.elements.end()) {
            return std::nullopt;
        }
        const ElementSource& parent = p->second;
        if (parent.body) {
            outer.push_back(insert_into_body(src, *parent.body, text));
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
        outer.push_back(insert_top_level(src, parsed, text));
    }
    return disjoint(std::move(outer));
}

} // namespace dd::dsl::patching
