// The source patcher's plans for lines: updating, renaming and reconnecting one, with the layout
// hints and routes that name it.

#include "patching.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "diadraw/base/text.hpp"
#include "diadraw/dsl/names.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/model/views.hpp"

namespace dd::dsl::patching {

std::string replacement_hint(std::string_view src, Span span, const LayoutHint& before,
    const LayoutHint& after, const Model& model, std::string_view scope,
    std::optional<Span> route_ref)
{
    const auto* route_before = std::get_if<RouteHint>(&before);
    const auto* route_after = std::get_if<RouteHint>(&after);
    if (route_before && route_after && route_before->relationship == route_after->relationship) {
        // The coordinates after the line's name, printed for a stand-in name: no line is looked up.
        RouteHint coordinates = *route_after;
        coordinates.relationship = "x";
        const std::string tail
            = Printer(model).hint(coordinates).substr(std::string_view("route x").size());
        if (route_ref && route_ref->from >= span.from && route_ref->to <= span.to) {
            return std::string(src.substr(span.from, route_ref->to - span.from)) + tail;
        }
        return "route " + Printer(model).route_reference(route_after->relationship, scope) + tail;
    }
    // A connector for the same line keeps the line as written; only its label is new.
    const auto* cut_before = std::get_if<ConnectorHint>(&before);
    const auto* cut_after = std::get_if<ConnectorHint>(&after);
    if (cut_before && cut_after && cut_before->relationship == cut_after->relationship && route_ref
        && route_ref->from >= span.from && route_ref->to <= span.to) {
        return "connector " + quote(cut_after->label) + " "
            + std::string(src.substr(route_ref->from, route_ref->to - route_ref->from))
            + std::string(src.substr(route_ref->to, span.to - route_ref->to));
    }
    std::string text = Printer(model).hint(after, scope);
    std::string_view written = src.substr(span.from, span.to - span.from);
    // An `order`, an `align` or a `pin … first` rewritten (a drag reordered or took out one of its
    // elements) keeps each name it already had as written (`web` in a scoped view, not `shop.web`),
    // and an `align` its axis word, a `pin` its `first` or `last`; a name it did not have is
    // printed.
    auto names_of = [](const LayoutHint& h) -> const std::vector<ElementId>* {
        if (const auto* o = std::get_if<OrderHint>(&h)) {
            return &o->elements;
        }
        if (const auto* a = std::get_if<AlignHint>(&h)) {
            return &a->elements;
        }
        if (const auto* p = std::get_if<PinEndHint>(&h)) {
            return &p->elements;
        }
        return nullptr;
    };
    const auto* names_before = names_of(before);
    const auto* names_after = names_of(after);
    // A selector (`tag "db"`) is more than one word: such a line is printed afresh.
    const bool same_list = names_before && names_after && before.index() == after.index()
        && !has_selectors(before) && !has_selectors(after)
        && (!std::holds_alternative<AlignHint>(before)
            || std::get<AlignHint>(before).axis == std::get<AlignHint>(after).axis)
        && (!std::holds_alternative<PinEndHint>(before)
            || std::get<PinEndHint>(before).end == std::get<PinEndHint>(after).end);
    if (same_list) {
        const std::size_t keyword = written.find_first_of(" \t");
        if (keyword == std::string_view::npos) {
            return text;
        }
        // The words after the keyword, each with where it ends, up to a comment or the line's end.
        std::vector<std::pair<std::string_view, std::size_t>> words;
        for (std::size_t i = keyword; i < written.size();) {
            i = written.find_first_not_of(" \t", i);
            if (i == std::string_view::npos || written[i] == '/' || written[i] == '\n') {
                break;
            }
            const std::size_t end = std::min(written.find_first_of(" \t\n", i), written.size());
            words.emplace_back(written.substr(i, end - i), end);
            i = end;
        }
        if (std::holds_alternative<AlignHint>(before) && !words.empty()
            && (words.back().first == "horizontally" || words.back().first == "vertically")) {
            words.pop_back();
        }
        if (std::holds_alternative<PinEndHint>(before) && !words.empty()
            && (words.back().first == "first" || words.back().first == "last")) {
            words.pop_back();
        }
        // A name written with blanks round its dot or colon is not one word: printed afresh.
        auto split = [](std::string_view w) {
            return w.front() == '.' || w.back() == '.' || w.front() == ':' || w.back() == ':';
        };
        if (words.empty() || words.size() != names_before->size()
            || std::ranges::any_of(words, [&](const auto& w) { return split(w.first); })) {
            return text;
        }
        std::string out(written.substr(0, keyword));
        for (const auto& id : *names_after) {
            auto at = std::ranges::find(*names_before, id);
            out += ' ';
            if (at != names_before->end()) {
                out += words[static_cast<std::size_t>(at - names_before->begin())].first;
            } else {
                out += id;
            }
        }
        out += written.substr(words.back().second);
        return out;
    }
    // The element a `pin … at`, `size` or `rotate` is about, and its keyword.
    auto subject
        = [](const LayoutHint& h) -> std::optional<std::pair<std::string_view, std::string_view>> {
        if (const auto* p = std::get_if<PinAtHint>(&h)) {
            return std::pair { std::string_view("pin"), std::string_view(p->element) };
        }
        if (const auto* p = std::get_if<SizeHint>(&h)) {
            return std::pair { std::string_view("size"), std::string_view(p->element) };
        }
        if (const auto* p = std::get_if<RotateHint>(&h)) {
            return std::pair { std::string_view("rotate"), std::string_view(p->element) };
        }
        if (const auto* p = std::get_if<DirectionHint>(&h)) {
            return std::pair { std::string_view("layout of"), std::string_view(p->element) };
        }
        return std::nullopt;
    };
    auto subject_before = subject(before);
    auto subject_after = subject(after);
    if (!(subject_before && subject_after && *subject_before == *subject_after)) {
        return text;
    }
    std::size_t printed_head = subject_after->first.size() + 1 + subject_after->second.size();
    // The written head: the keyword's words, each after blanks, then the subject's name.
    const auto words = static_cast<std::size_t>(std::count(
                           subject_after->first.begin(), subject_after->first.end(), ' '))
        + 1;
    std::size_t i = 0;
    for (std::size_t w = 0; w <= words; ++w) {
        while (i < written.size() && (written[i] == ' ' || written[i] == '\t')) {
            ++i;
        }
        while (
            i < written.size() && written[i] != ' ' && written[i] != '\t' && written[i] != '\n') {
            ++i;
        }
    }
    return std::string(written.substr(0, i)) + text.substr(printed_head);
}

Plan plan_update_relationship(
    std::string_view src, const ParseResult& parsed, const Relationship& after)
{
    auto found = parsed.source_map.relationships.find(after.id);
    const Relationship* before = parsed.model.relationships.find(after.id);
    if (found == parsed.source_map.relationships.end() || !before) {
        return std::nullopt;
    }
    const RelationshipSource& rs = found->second;
    std::vector<TextEdit> edits;
    std::string appended;

    if (after.kind != before->kind || after.bidirectional != before->bidirectional) {
        edits.push_back({ rs.arrow.from, rs.arrow.to, print_arrow(after) });
    }

    // A new label goes right after the target, before the clauses.
    std::string new_label;
    if (after.label != before->label) {
        if (!after.label) {
            edits.push_back({ rs.target.to, rs.label->to, "" });
        } else if (rs.label) {
            edits.push_back({ rs.label->from, rs.label->to, quote(*after.label) });
        } else {
            new_label = " " + quote(*after.label);
        }
    }

    clause_edits(src, rs.clauses, clause_values(*before), clause_values(after), edits, appended,
        { }); // relationships have no description

    // The ends: a changed one is rewritten where it is written, a new one goes on a line of its
    // own under the head, as the printer writes them, a source before a target. The old
    // `multiplicity "…" "…"` goes once an end changes, so both ends are written then: an unchanged
    // one may be said only by that clause.
    using K = ClauseSource::Kind;
    std::string new_ends;
    const std::string indent = indent_of(src, rs.decl.from);
    const std::string end_indent = indent + std::string(kBodyIndent);
    // The old clause with both ends' values; one with fewer is the reader's to fix (its error asks
    // which end), so it stays.
    const bool old_spelling = std::ranges::any_of(rs.clauses,
        [](const ClauseSource& c) { return c.kind == K::Multiplicity && c.key == "2"; });
    const bool ends_changed
        = before->source_end != after.source_end || before->target_end != after.target_end;
    const ClauseSource* target_clause = nullptr;
    std::optional<std::string> new_source;
    for (const auto& c : rs.clauses) {
        if (c.kind == K::TargetEnd) {
            target_clause = &c;
        }
    }
    for (const auto& [kind, word, was_end, now_end] :
        { std::tuple { K::SourceEnd, "source", &before->source_end, &after.source_end },
            std::tuple { K::TargetEnd, "target", &before->target_end, &after.target_end } }) {
        if (*was_end == *now_end && !(old_spelling && ends_changed)) {
            continue;
        }
        auto now = print_end(word, *now_end);
        std::vector<const ClauseSource*> existing;
        for (const auto& c : rs.clauses) {
            if (c.kind == kind) {
                existing.push_back(&c);
            }
        }
        for (std::size_t i = 0; i < existing.size(); ++i) {
            if (now && i + 1 == existing.size()) {
                edits.push_back({ existing[i]->span.from, existing[i]->span.to, *now });
            } else {
                edits.push_back(clause_deletion(src, existing[i]->span));
            }
        }
        if (!now || !existing.empty()) {
            continue;
        }
        if (kind == K::SourceEnd) {
            new_source = *now; // placed once the target's own edits are known
        } else {
            new_ends += "\n" + end_indent + *now;
        }
    }
    // A new source goes above a target that stays and starts its line, else before a new target.
    if (new_source) {
        if (target_clause && !removed_by(src, edits, target_clause->span)
            && trim(src.substr(line_start(src, target_clause->span.from),
                        target_clause->span.from - line_start(src, target_clause->span.from)))
                .empty()) {
            edits.push_back({ target_clause->span.from, target_clause->span.from,
                *new_source + "\n" + end_indent });
        } else {
            new_ends = "\n" + end_indent + *new_source + new_ends;
        }
    }
    if (ends_changed && old_spelling) {
        for (const auto& c : rs.clauses) {
            if (c.kind == K::Multiplicity && c.key == "2") {
                edits.push_back(clause_deletion(src, c.span));
            }
        }
    }

    // New clauses go after the last clause that stays, except an end's: an end's facts run to the
    // end of its line, so a new clause there would read as part of the end's line. New ends go
    // after every clause that stays.
    // A clause written after an end (an `in` on the end's line) is not the head's: new clauses go
    // on the head, before the first end.
    const std::uint32_t head = rs.label ? rs.label->to : rs.target.to;
    std::uint32_t end = head;
    std::uint32_t ends_at = head;
    std::uint32_t first_end = std::numeric_limits<std::uint32_t>::max();
    for (const auto& c : rs.clauses) {
        if (c.kind == K::SourceEnd || c.kind == K::TargetEnd) {
            first_end = std::min(first_end, c.span.from);
        }
    }
    for (const auto& c : rs.clauses) {
        if (removed_by(src, edits, c.span)) {
            continue;
        }
        ends_at = std::max(ends_at, c.span.to);
        if (c.kind != K::SourceEnd && c.kind != K::TargetEnd && c.span.from < first_end) {
            end = std::max(end, c.span.to);
        }
    }
    if (!new_label.empty() && end == rs.target.to) {
        appended = new_label + appended;
    } else if (!new_label.empty()) {
        edits.push_back({ rs.target.to, rs.target.to, new_label });
    }
    // A comment that ends the line stays on it: a new end line goes after it.
    if (!new_ends.empty()) {
        std::size_t le = line_end(src, ends_at);
        if (le > ends_at && src[le - 1] == '\r') {
            --le;
        }
        if (const Comment* c = comment_ending_line(parsed.tree.comments, le);
            c && c->from >= ends_at && trim(src.substr(ends_at, c->from - ends_at)).empty()) {
            ends_at = u32(le);
        }
    }
    if (ends_at == end) {
        appended += new_ends;
        new_ends.clear();
    }
    if (!appended.empty()) {
        edits.push_back({ end, end, appended });
    }
    if (!new_ends.empty()) {
        edits.push_back({ ends_at, ends_at, new_ends });
    }
    // A line made two-way or one-way counts for routes from its target, or no longer does.
    // An update cannot reconnect a line (the operation refuses new ends), so only the direction
    // counts.
    if (after.bidirectional != before->bidirectional) {
        Relationship turned = *before;
        turned.bidirectional = after.bidirectional;
        if (!SourcePatcher(parsed, edits).renumber_routes_by_ends(&turned, { })) {
            return std::nullopt;
        }
    }
    settle_edits(src, parsed.tree.comments, indent_of(src, rs.decl.from), edits);
    return merge_edits(std::move(edits));
}

bool SourcePatcher::rename_relationships(const op::RenameRelationships& o)
{
    const auto& map = parsed_.source_map;
    std::map<std::string, std::string, std::less<>> renamed;
    for (const auto& r : o.renames) {
        auto found = map.relationships.find(r.from);
        if (found == map.relationships.end()) {
            return false;
        }
        const RelationshipSource& rs = found->second;
        renamed.emplace(r.from, r.to);
        bool named = is_identifier(r.to);
        if (rs.id && named) {
            edits_.push_back({ rs.id->from, rs.id->to, r.to });
        } else if (rs.id) {
            edits_.push_back({ rs.id->from, rs.source.from, "" }); // `name = ` up to the source
        } else if (named) {
            edits_.push_back({ rs.source.from, rs.source.from, r.to + " = " });
        }
    }
    if (!rewrite_routes(renamed, RouteEnds::Kept)) {
        return false;
    }
    // An end or an `on` that names a renamed line names it by its new name, which it can only
    // while the line has one.
    for (const auto& ref : map.references) {
        if (!ref.target.relationship) {
            continue;
        }
        auto it = renamed.find(*ref.target.relationship);
        if (it == renamed.end()) {
            continue;
        }
        if (!is_identifier(it->second) || ref.count != 1) {
            return false;
        }
        const Span& part = map.parts(ref)[0];
        edits_.push_back({ part.from, part.to, it->second });
    }
    // A style block that names a renamed relationship follows it.
    const auto& rules = parsed_.model.styles;
    for (std::size_t i = 0; i < rules.size() && i < map.styles.size(); ++i) {
        const auto& kind = rules[i].kind;
        if (!rules[i].names_by_id() || rules[i].imported_from) {
            continue;
        }
        auto it = renamed.find(*kind);
        if (it == renamed.end() || parsed_.model.elements.contains(*kind)
            || parsed_.model.kind_in_use(*kind)) {
            continue;
        }
        if (!map.styles[i].kind || !is_identifier(it->second)) {
            return false;
        }
        edits_.push_back({ map.styles[i].kind->from, map.styles[i].kind->to, it->second });
    }
    return true;
}

std::optional<Endpoint> resolve_reference(
    const Model& model, const std::vector<std::string>& path, const std::vector<std::string>& scope)
{
    if (is_root_anchored(path)) {
        std::string id = join(std::vector<std::string>(path.begin() + 1, path.end()), ".");
        return model.elements.contains(id) ? std::optional(Endpoint { std::move(id) })
                                           : std::nullopt;
    }
    for (std::size_t i = scope.size() + 1; i-- > 0;) {
        std::vector<std::string> full(
            scope.begin(), scope.begin() + static_cast<std::ptrdiff_t>(i));
        full.insert(full.end(), path.begin(), path.end());
        std::string id = join(full, ".");
        if (model.elements.contains(id)) {
            return Endpoint { std::move(id) };
        }
    }
    return std::nullopt;
}

std::optional<std::string> reference_to(
    const Model& model, const std::vector<std::string>& scope, const Endpoint& end)
{
    if (end.relationship) {
        // By its name alone, unless an element takes that name in the scope.
        const bool written = is_identifier(*end.relationship)
            && model.relationships.contains(*end.relationship)
            && !resolve_reference(model, { *end.relationship }, scope);
        return written ? std::optional(*end.relationship) : std::nullopt;
    }
    std::vector<std::string> parts = split_dots(end.element);
    for (std::size_t k = 1; k <= parts.size(); ++k) {
        std::vector<std::string> path(parts.end() - static_cast<std::ptrdiff_t>(k), parts.end());
        if (resolve_reference(model, path, scope) == end) {
            return join(path, ".");
        }
    }
    // Every name is hidden by an element nearer the scope: from the top level.
    if (model.elements.contains(end.element)) {
        return anchored_at_root(end.element);
    }
    return std::nullopt;
}

bool SourcePatcher::renumber_routes_by_ends(const Relationship* changed, std::string_view removed)
{
    RouteNumbers numbers;
    for (const auto& line : parsed_.model.relationships) {
        if (line.id == removed) {
            continue;
        }
        numbers.add(changed && line.id == changed->id ? *changed : line);
    }
    for (const auto& [view_id, vs] : parsed_.source_map.views) {
        const View* view = parsed_.model.views.find(view_id);
        if (!view) {
            continue;
        }
        std::optional<std::vector<std::string>> scope; // the view's, at the first moved route
        for (std::size_t i = 0; i < view->hints.size() && i < vs.hints.size(); ++i) {
            const RelationshipId* line = hint_line(view->hints[i]);
            if (!line || *line == removed) {
                continue;
            }
            auto ref = vs.routes.find(i);
            if (ref == vs.routes.end()) {
                return false;
            }
            const RouteSource& rs = ref->second;
            if (!rs.ends) {
                continue; // by its name
            }
            const Relationship* before = parsed_.model.relationships.find(*line);
            if (!before) {
                continue;
            }
            const Relationship& now = changed && changed->id == before->id ? *changed : *before;
            // The written ends still find the line when they are its ends, or its far end first on
            // a line that is still two-way.
            const bool kept = now.source == before->source && now.target == before->target
                && (!rs.reversed || (now.bidirectional && !(now.source == now.target)));
            if (kept) {
                const int n = rs.reversed ? numbers.back(now.id) : numbers.of(now.id);
                if (n == rs.written_number) {
                    continue;
                }
                if (n == 1) {
                    edits_.push_back({ rs.ends->to, rs.number ? rs.number->to : rs.ends->to,
                        "" }); // the `#n` goes
                } else if (rs.number) {
                    edits_.push_back({ rs.number->from, rs.number->to, "#" + std::to_string(n) });
                } else {
                    edits_.push_back({ rs.ends->to, rs.ends->to, " #" + std::to_string(n) });
                }
                continue;
            }
            if (is_identifier(now.id)) { // a named line: by its name, as print writes it
                edits_.push_back({ rs.ref.from, rs.ref.to, now.id });
                continue;
            }
            if (!scope) {
                const std::string_view names_from = view->names_from();
                scope = names_from.empty() ? std::vector<std::string> { } : split_dots(names_from);
            }
            auto from = reference_to(parsed_.model, *scope, now.source);
            auto to = reference_to(parsed_.model, *scope, now.target);
            if (!from || !to) {
                return false;
            }
            std::string text = *from + " -> " + *to;
            if (int n = numbers.of(now.id); n > 1) {
                text += " #" + std::to_string(n);
            }
            edits_.push_back({ rs.ref.from, rs.ref.to, std::move(text) });
        }
    }
    return true;
}

bool SourcePatcher::reconnect(const op::ReconnectRelationship& o)
{
    const auto& map = parsed_.source_map;
    auto found = map.relationships.find(o.id);
    const Relationship* before = parsed_.model.relationships.find(o.id);
    if (found == map.relationships.end() || !before) {
        return false;
    }
    const RelationshipSource& rs = found->second;
    for (auto [was, now, span] : { std::tuple { &before->source, &o.source, rs.source },
             std::tuple { &before->target, &o.target, rs.target } }) {
        if (*was == *now) {
            continue;
        }
        auto ref = reference_to(parsed_.model, rs.scope, *now);
        if (!ref) {
            return false;
        }
        edits_.push_back({ span.from, span.to, *ref });
    }
    for (const auto& [from, to] : o.renames) {
        if (from == to) {
            continue;
        }
        auto r = map.relationships.find(from);
        if (r == map.relationships.end()) {
            return false;
        }
        if (r->second.id) {
            if (!is_identifier(to)) {
                return false;
            }
            edits_.push_back({ r->second.id->from, r->second.id->to, to });
        }
    }
    // The routes by their ends: the moved line's, and those whose number the move shifts. A route
    // by a name stays, since reconnecting keeps a name.
    Relationship moved = *before;
    moved.source = o.source;
    moved.target = o.target;
    return renumber_routes_by_ends(&moved, { });
}

bool SourcePatcher::name_lines_by_ends(const op::RenameRelationships& names,
    const std::set<std::string, std::less<>>& routed, std::span<const Span> own)
{
    std::map<std::string_view, std::string_view, std::less<>> name_of;
    for (const auto& r : names.renames) {
        if (is_identifier(r.to)) {
            name_of.emplace(r.from, r.to);
        }
    }
    std::set<std::string_view, std::less<>> declared;
    for (const UnnamedLineRef& ref : parsed_.source_map.unnamed_line_refs) {
        // An error the text had before the edit stays the text's own.
        if (std::binary_search(own.begin(), own.end(), ref.ref, [](const Span& a, const Span& b) {
                return a.from != b.from ? a.from < b.from : a.to < b.to;
            })) {
            continue;
        }
        auto it = name_of.find(ref.line);
        if (it == name_of.end()) {
            if (!routed.contains(ref.line)) {
                continue; // not a line this edit routes: the text's own error
            }
            if (is_identifier(ref.line)) { // a named line, by its name
                edits_.push_back({ ref.ref.from, ref.ref.to, ref.line });
                continue;
            }
            const Relationship* line = parsed_.model.relationships.find(ref.line);
            if (!line || LineNamer(parsed_.model).lines_between(*line) != 1) {
                return false;
            }
            auto from = reference_to(parsed_.model, ref.scope, line->source);
            auto to = reference_to(parsed_.model, ref.scope, line->target);
            if (!from || !to) {
                return false;
            }
            edits_.push_back({ ref.ref.from, ref.ref.to, *from + " -> " + *to });
            continue;
        }
        edits_.push_back({ ref.ref.from, ref.ref.to, std::string(it->second) });
        if (!declared.insert(it->first).second) {
            continue;
        }
        auto decl = parsed_.source_map.relationships.find(it->first);
        if (decl == parsed_.source_map.relationships.end() || decl->second.id) {
            return false;
        }
        edits_.push_back({ decl->second.source.from, decl->second.source.from,
            std::string(it->second) + " = " });
    }
    return true;
}

} // namespace dd::dsl::patching
