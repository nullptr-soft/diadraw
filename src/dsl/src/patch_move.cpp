// The source patcher's plans that move a declaration: changing an element's id, moving it into
// another element or past another one, and moving a view past another.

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

/// The arrow of a view that the span `at` lies in, or nothing.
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
            after = std::move(*applied);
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

    /// Where the line after the one `at` is on starts (the end of the text after its last), or
    /// nothing when more than blanks and comments follows `at` on it. A comment that ends on
    /// another line has the rest of that line with it.
    std::optional<std::size_t> line_after(
        std::string_view src, const std::vector<Comment>& comments, std::size_t at)
    {
        auto next = std::ranges::lower_bound(comments, at, { }, &Comment::from);
        std::size_t end = line_end(src, at); // once for each line: one can be very long
        while (next != comments.end() && next->from < end
            && trim(src.substr(at, next->from - at)).empty()) {
            at = next->to;
            end = at > end ? line_end(src, at) : end;
            ++next;
        }
        return trim(src.substr(at, end - at)).empty() ? std::optional(std::min(end + 1, src.size()))
                                                      : std::nullopt;
    }

    /// The blanks that a statement right after the group `block` in `body` starts its line with.
    std::string indent_beside(std::string_view src, const Span& block, const Span& body)
    {
        if (body.from < line_start(src, block.from)) {
            return indent_of(src, block.from);
        }
        // It shares its first line with the `{` of the body, so the statements after it say how
        // deep that body stands, or else its own `}`.
        const std::size_t close = block.to - 1;
        const std::size_t line = line_start(src, close);
        const std::string last = trim(src.substr(line, close - line)).empty()
            ? indent_of(src, close)
            : indent_of(src, body.from) + std::string(kBodyIndent);
        return statement_indent(src, { block.to, body.to }, body.to - 1).value_or(last);
    }

    /// The lines of a declaration at `run`: also when a comment beside it ends on a later line.
    Run lines_of(std::string_view src, const std::vector<Comment>& comments, const Span& decl)
    {
        Run run = runs_of(src, { decl }).front();
        const auto end = line_after(src, comments, decl.to);
        if (!run.own_lines && end && blanks_and_comments(start_of_line(src, decl))) {
            run.lines.to = *end;
            run.own_lines = true;
        }
        return run;
    }

    /// Whether a comment shares the first or the last line of `decl` and goes on beyond it.
    bool shares_a_comments_line(
        std::string_view src, const std::vector<Comment>& comments, const Span& decl)
    {
        const std::size_t first = line_start(src, decl.from), last = line_end(src, decl.to);
        return std::ranges::any_of(comments, [&](const Comment& c) {
            return (c.from < first && first < c.to) || (c.from < last && last < c.to);
        });
    }

    /// A declaration that leaves its place for one right beside another.
    struct Leaving {
        TextEdit gone; ///< takes its lines out, with the blank ones that go along
        std::string blank; ///< the blank lines to write between it and the other one
    };

    /// How `run` leaves its place for one beside `other`, the lines of a declaration in the same
    /// body: the blank lines between the two stay between them, and else one beside `run` goes
    /// with it, so the text keeps as many as it had.
    Leaving leaving(std::string_view src, const Run& run, const Lines& other)
    {
        if (!run.own_lines) {
            return { without(src, run), "" };
        }
        const Lines& own = run.lines;
        const auto text
            = [&](std::size_t from, std::size_t to) { return src.substr(from, to - from); };
        if (other.to <= own.from && trim(text(other.to, own.from)).empty()) {
            return { { u32(other.to), u32(own.to), "" }, std::string(text(other.to, own.from)) };
        }
        if (own.to <= other.from && trim(text(own.to, other.from)).empty()) {
            return { { u32(own.from), u32(other.from), "" },
                std::string(text(own.to, other.from)) };
        }
        const TextEdit gone = cut(src, own);
        return { gone, std::string(text(gone.from, own.from)).append(text(own.to, gone.to)) };
    }

    /// Takes `run` out of `body`, the body of the element it is declared in, and with it the body
    /// when there is nothing else in there.
    TextEdit out_of(std::string_view src, const Run& run, const Span& body)
    {
        const Lines own = run.own_lines ? run.lines : Lines { run.first.from, run.first.to };
        const std::size_t open = body.from + 1, close = body.to - 1;
        const bool alone = trim(src.substr(open, own.from - open)).empty()
            && trim(src.substr(own.to, close - own.to)).empty();
        return alone ? TextEdit { u32(trim_end(src.substr(0, body.from)).size()), body.to, "" }
                     : without(src, run);
    }

    /// The length of the line break that `text` ends with; 0 without one.
    std::size_t break_at_end(std::string_view text)
    {
        return text.ends_with("\r\n") ? 2 : text.ends_with('\n') ? 1 : 0;
    }

    /// Writes `lines` at `at`, the start of a line, or the end of the text, whose last line may
    /// have no line break: then that has none again.
    TextEdit insert_at(std::string_view src, std::size_t at, std::string lines)
    {
        if (at > 0 && src[at - 1] != '\n') {
            const auto kept = lines.end() - static_cast<std::ptrdiff_t>(break_at_end(lines));
            std::rotate(lines.begin(), kept, lines.end());
        }
        return { u32(at), u32(at), std::move(lines) };
    }

    /// Whether the body that starts at `open` has its `}`: without it, the text is cut short there.
    bool is_closed(std::string_view src, const Node& root, std::uint32_t open)
    {
        const Node* at = &root;
        while (at && at->from != open) {
            const auto next = std::ranges::upper_bound(at->children, open, { }, &Node::from);
            at = next == at->children.begin() ? nullptr : &*std::prev(next);
        }
        const Node* last = at ? at->last_child() : nullptr;
        // The last thing in it can end with a `}` too, which is inside that one's node.
        return last && last->type == NodeType::Punct && src[last->from] == '}';
    }

    /// Edits that write `run`, as `lines`, right in front of the declaration at `other` or right
    /// after it, and take it out of its place: by `gone` when that is given. Nothing when a line
    /// that one of them is on holds something else.
    Plan put_beside(std::string_view src, const std::vector<Comment>& comments, const Run& run,
        std::string lines, const Span& other, bool in_front,
        const std::optional<TextEdit>& gone = std::nullopt)
    {
        if (!run.own_lines && shares_a_comments_line(src, comments, run.first)) {
            return std::nullopt;
        }
        // The other one with the comment lines that describe it, and those beside it.
        const auto end = line_after(src, comments, other.to);
        const Lines there { comments_above(src, line_start(src, other.from)),
            end.value_or(next_line(src, other.to)) };
        // In front of it there may be comments on its line, but not the `{` of a body, or the end
        // of a comment on several lines.
        if (in_front ? !blanks_and_comments(start_of_line(src, other)) : !end) {
            return std::nullopt;
        }
        Leaving left = gone ? Leaving { *gone, "" } : leaving(src, run, there);
        const bool whole_lines = left.gone.from > 0 && src[left.gone.from - 1] == '\n';
        if (whole_lines && left.gone.to == src.size() && break_at_end(src) == 0) {
            // The line that is the last now has no line break either: the blank ones above it go
            // along.
            const std::size_t rest = trim_end(src.substr(0, left.gone.from)).size();
            const std::size_t after = next_line(src, rest);
            left.blank.insert(0, src.substr(after, left.gone.from - after));
            left.gone.from = u32(after - break_at_end(src.substr(0, after)));
        }
        return std::vector<TextEdit> { left.gone,
            in_front ? insert_at(src, there.from, std::move(lines.append(left.blank)))
                     : insert_at(src, there.to, std::move(lines.insert(0, left.blank))) };
    }

} // namespace

Plan plan_move_view(std::string_view src, const ParseResult& parsed, const op::MoveView& o)
{
    const auto& views = parsed.source_map.views;
    const auto view = views.find(o.id), past = views.find(o.past);
    if (view == views.end() || past == views.end()) {
        return std::nullopt;
    }
    for (const ViewSource* v : { &view->second, &past->second }) {
        if (!is_closed(src, parsed.tree.root, v->body.from)) {
            return std::nullopt; // what follows would become a part of it
        }
    }
    const Span &decl = view->second.decl, &other = past->second.decl;
    const std::vector<Comment>& comments = parsed.tree.comments;
    const Run run = lines_of(src, comments, decl);
    auto edits = put_beside(src, comments, run, lines_at(src, run, indent_of(src, other.from), { }),
        other, other.from < decl.from);
    return edits ? disjoint(std::move(*edits)) : std::nullopt;
}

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
    const Model& after = *applied;
    const ElementId to = o.parent ? *o.parent + "." + local : local;
    const auto moved = parsed.model.renamed_ids(o.id, to);
    const std::vector<std::string> new_parent
        = o.parent ? split_dots(*o.parent) : std::vector<std::string> { };

    auto scope_of = [&](const Span& at) { return written_in(parsed, at); };
    const std::vector<std::string> old_scope_root = split_dots(o.id);

    // The comments right above it (no blank line between) and beside it go with it, as they
    // describe it.
    const std::vector<Comment>& comments = parsed.tree.comments;
    const Run run = lines_of(src, comments, decl.decl);
    std::vector<TextEdit> outer;
    if (!o.before && !o.after) {
        outer.push_back(without(src, run));
    }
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
            inner.push_back({ whole.from, whole.to, std::move(*text) });
        } else {
            outer.push_back({ whole.from, whole.to, std::move(*text) });
        }
    }
    if (!SourcePatcher(parsed, outer).rewrite_routes(o.relationships, RouteEnds::Follow)) {
        return std::nullopt;
    }

    // The declaration as it will read where the lines start with `indent`.
    const auto lines_with
        = [&](const std::string& indent) { return lines_at(src, run, indent, inner); };
    // Last in `body`, with a blank line after a comment that ends it: that one is not about it.
    const auto put_in = [&](Span body) {
        const std::size_t last = line_start(src, body.to - 1);
        const bool after_a_comment = last > body.from && comments_above(src, last) < last
            && trim(src.substr(last, body.to - 1 - last)).empty();
        append(outer,
            insert_lines(
                src, body, (after_a_comment ? "\n" : "") + lines_with(inset_of(src, body))));
    };

    std::optional<Span> body; // the one it goes into, if there is one yet
    if (o.group) {
        // By its id in the text, which the move may change.
        const auto was = std::ranges::find(o.groups, *o.group,
            [](const auto& renamed) -> const GroupId& { return renamed.second; });
        const auto g = map.groups.find(was == o.groups.end() ? *o.group : was->first);
        if (g == map.groups.end()) {
            return std::nullopt;
        }
        body = g->second.body;
    } else if (o.parent) {
        auto p = map.elements.find(*o.parent);
        if (p == map.elements.end()) {
            return std::nullopt;
        }
        const ElementSource& parent = p->second;
        body = parent.body;
        if (!body && !o.before && !o.after) {
            const std::string at = indent_of(src, parent.decl.from);
            outer.push_back({ parent.decl.to, parent.decl.to,
                " {\n" + lines_with(at + std::string(kBodyIndent)) + at + "}" });
            return disjoint(std::move(outer));
        }
    } else {
        body = map.model;
    }
    if (!body && (o.before || o.after)) {
        return std::nullopt; // the element to go beside is not in that place
    }
    if (!body) {
        append(outer, insert_top_level(src, parsed, std::string(trim_end(lines_with("")))));
        return disjoint(std::move(outer));
    }
    if (const auto& beside = o.before ? o.before : o.after) {
        const auto found_beside = map.elements.find(*beside);
        if (found_beside == map.elements.end()) {
            return std::nullopt;
        }
        const ElementSource& other = found_beside->second;
        for (const std::optional<Span>& block : { decl.body, other.body }) {
            if (block && !is_closed(src, parsed.tree.root, block->from)) {
                return std::nullopt; // what follows would become a part of it
            }
        }
        const std::string indent
            = o.before ? indent_of(src, other.decl.from) : indent_beside(src, other.decl, *body);
        const std::optional<TextEdit> gone = other.body && is_within(o.id, *beside)
            ? std::optional(out_of(src, run, *other.body))
            : std::nullopt;
        auto edits = put_beside(
            src, comments, run, lines_with(indent), other.decl, o.before.has_value(), gone);
        if (!edits) {
            return std::nullopt;
        }
        append(outer, std::move(*edits));
        return disjoint(std::move(outer));
    }
    if (o.after_group) {
        const auto left = map.groups.find(*o.after_group);
        if (left == map.groups.end()) {
            return std::nullopt;
        }
        // Another `}` can follow the block on its line: then the block is the last in its body, and
        // so is the element.
        const Span& block = left->second.decl;
        if (const auto line = line_after(src, comments, block.to)) {
            outer.push_back(insert_at(src, *line, lines_with(indent_beside(src, block, *body))));
            return disjoint(std::move(outer));
        }
    }
    put_in(*body);
    return disjoint(std::move(outer));
}

} // namespace dd::dsl::patching
