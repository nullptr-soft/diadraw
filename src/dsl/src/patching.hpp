#pragma once

// What the files of the source patcher (patch.cpp and patch_*.cpp) share: the plan type, the
// text helpers every plan uses, the clause edits of elements and lines, the SourcePatcher that
// keeps routes and names following the lines, and each kind of operation's plan, which
// patch.cpp's plan dispatches to. Private to them.

#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/base/hidden.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/dsl/syntax.hpp"
#include "diadraw/model/model.hpp"
#include "diadraw/model/operations.hpp"

namespace dd::dsl::patching {

inline constexpr std::string_view kBodyIndent = "  ";

/// Plans return no edits when the operation cannot be expressed as a local patch.
using Plan = std::optional<std::vector<TextEdit>>;

[[nodiscard]] DD_HIDDEN inline std::uint32_t u32(std::size_t n)
{
    return static_cast<std::uint32_t>(n);
}

[[nodiscard]] DD_HIDDEN std::size_t line_start(std::string_view src, std::size_t pos);

[[nodiscard]] DD_HIDDEN std::size_t line_end(std::string_view src, std::size_t pos);

[[nodiscard]] DD_HIDDEN std::string indent_of(std::string_view src, std::size_t pos);

/// /^\s*(\/\/.*)?$/
[[nodiscard]] DD_HIDDEN bool blank_or_comment(std::string_view s);

/// What follows a statement that nothing else shares a line with, as its line goes whole: blanks
/// and a `//` comment, without a stray `;` before them. Nothing when something does.
[[nodiscard]] DD_HIDDEN std::optional<std::string_view> after_on_its_line(
    std::string_view src, Span span);

/// Deleting a statement removes its whole line when nothing else is on it (a trailing `//`
/// comment goes with it); otherwise just the statement and one neighbouring space, but not of the
/// line's indentation. A `;` that ends the line, which no statement has, counts as nothing.
[[nodiscard]] DD_HIDDEN TextEdit deletion(std::string_view src, Span span);

/// Merges overlapping or touching deletions; drops ones inside others.
[[nodiscard]] DD_HIDDEN std::vector<TextEdit> merge_edits(std::vector<TextEdit> edits);

/// How a body holds its items: one statement to a line (a model, a view, a scenario), or a look's
/// `key value` entries, which may share a line.
enum class Entries : std::uint8_t { OnePerLine, SideBySide };

/// Inserts a statement as the last item of a `{ … }` body. Multi-line bodies get a new line at
/// the body's indentation. An empty one-line body gets the statement before the closing brace,
/// and so does a one-line look; any other one-line body becomes a multi-line one.
[[nodiscard]] DD_HIDDEN std::vector<TextEdit> insert_into_body(std::string_view src, Span body,
    const std::string& statement, Entries entries = Entries::OnePerLine);

/// Moves `more` to the end of `to`.
DD_HIDDEN inline void append(std::vector<TextEdit>& to, std::vector<TextEdit> more)
{
    to.insert(to.end(), std::make_move_iterator(more.begin()), std::make_move_iterator(more.end()));
}

/// Where top-level model statements go: the first model block, created when there is none.
[[nodiscard]] DD_HIDDEN std::vector<TextEdit> insert_top_level(
    std::string_view src, const ParseResult& parsed, const std::string& statement);

/// The `style` blocks that name one of these elements or relationships by id (not a kind in use,
/// which the block styles instead), as RemoveElement and RemoveRelationship drop them.
[[nodiscard]] DD_HIDDEN std::vector<Span> rules_naming(
    const ParseResult& parsed, const std::vector<std::string>& ids);

/// Whether `op` ends a line on a line or puts an element on one, in a batch too.
[[nodiscard]] DD_HIDDEN bool puts_on_a_line(const Operation& op);

/// Whether every element is on the same element or line in `a` as in `b`.
[[nodiscard]] DD_HIDDEN bool same_attachments(const Model& a, const Model& b);

/// Why an element of `b` is not on the same element or line in `a`, which read `b`'s text back: the
/// name its `on` is written by can read as another element there. Nothing when all are.
[[nodiscard]] DD_HIDDEN std::optional<std::string> other_attachments(
    const Model& a, const Model& b);

/// Why an element of `b` is not in the same groups in `a`, which read `b`'s text back: a group's
/// printed name can read as another element in the scope it is written from. Nothing when all are.
[[nodiscard]] DD_HIDDEN std::optional<std::string> other_memberships(
    const Model& a, const Model& b);

/// A removal that takes lines on lines with it, in steps the patcher writes one at a time: each
/// element on a removed line is taken off it, the lines on removed lines are removed, the lines
/// on them first, then the removal itself. Nothing when the removal takes no line on a line.
[[nodiscard]] DD_HIDDEN std::optional<std::vector<Operation>> cascade_steps(
    const Model& model, const Operation& op);

/// Edits that declare a new element: in its group, in its parent (opening a body), or in the model.
[[nodiscard]] DD_HIDDEN Plan plan_add_element(
    std::string_view src, const ParseResult& parsed, const Element& element);

[[nodiscard]] DD_HIDDEN Plan plan_remove_element(
    std::string_view src, const ParseResult& parsed, const ElementId& id);

/// The line comment that runs up to `line_break`, the end of its line, or null (comments are
/// the parse's, in source order).
[[nodiscard]] DD_HIDDEN const Comment* comment_ending_line(
    const std::vector<Comment>& comments, std::size_t line_break);

/// Whether a clause span lies in one of `edits`' deletions or brace moves: the clause goes.
[[nodiscard]] DD_HIDDEN bool removed_by(
    std::string_view src, const std::vector<TextEdit>& edits, Span s);

/// A deletion of one clause of a declaration and the blanks before it (or after it, when it
/// starts a line). A clause alone on its line goes with its line; when a body's `{` follows it,
/// the `{` moves up to the end of the line before (a brace move; settle_edits keeps it on its own
/// line when a comment ends that line).
[[nodiscard]] DD_HIDDEN TextEdit clause_deletion(std::string_view src, Span span);

/// Makes a declaration's edits disjoint, as an editor transaction needs them: brace moves take
/// the member lines deleted above them, and an insertion where an edit starts goes into it,
/// before its text. A `{` that would move onto a line a comment ends stays on a line of its own,
/// at `indent` (the declaration's).
DD_HIDDEN void settle_edits(std::string_view src, const std::vector<Comment>& comments,
    std::string_view indent, std::vector<TextEdit>& edits);

/// What a declaration's clauses say: the parts of an element or a relationship the clause edits
/// below work on. Relationships have no shape or description.
struct DD_HIDDEN ClauseValues {
    std::vector<std::string> classifiers;
    std::optional<std::string> shape;
    std::optional<std::string> description;
    std::optional<Style> style;
    std::vector<std::string> tags;
    Properties properties;
    std::vector<Compartment> compartments;
    /// The id of the element an element is attached to (or `\1` and a line's name), and how its
    /// clause is written.
    std::optional<std::string> on;
    std::string on_text;
    /// The whole `in a b` clause of an element or a relationship.
    std::optional<std::string> in;
    /// The facts, and where element values are written from (Printer::fact).
    Facts facts;
    const Model* model = nullptr;
    std::string scope;
};

[[nodiscard]] DD_HIDDEN ClauseValues clause_values(const Element& e, const Model& model);

[[nodiscard]] DD_HIDDEN ClauseValues clause_values(const Relationship& r);

/// Edits that turn a declaration's clauses from `before`'s into `after`'s: changed clauses are
/// rewritten in place, removed ones deleted, and new ones added to `appended` (the caller puts it
/// after the last clause), so the rest of the line (comments, the order the person wrote things
/// in, a body) stays as it was. `indent` is the declaration line's, for a description that spans
/// lines.
DD_HIDDEN void clause_edits(std::string_view src, const std::vector<ClauseSource>& clauses,
    const ClauseValues& before, const ClauseValues& after, std::vector<TextEdit>& edits,
    std::string& appended, std::string_view indent, std::string* appended_members = nullptr);

/// Edits that give the `model` block's head the title and description `o` sets; none (the printer
/// writes the document) when there is no `model` block, or more than one gives them.
[[nodiscard]] DD_HIDDEN Plan plan_describe_model(
    std::string_view src, const ParseResult& parsed, const op::DescribeModel& o);

/// Edits that turn an element's declaration into `after`'s, clause by clause (see clause_edits).
[[nodiscard]] DD_HIDDEN Plan plan_update_element(
    std::string_view src, const ParseResult& parsed, const Element& after);

/// Deletes a top-level statement with its lines, and one of the blank lines around it when it
/// sat between two, so the statements around it keep one blank line apart.
[[nodiscard]] DD_HIDDEN TextEdit statement_deletion(std::string_view src, Span span);

[[nodiscard]] DD_HIDDEN Plan plan_add_style(std::string_view src, const ParseResult& parsed,
    const StyleRule& rule, std::optional<std::size_t> index);

[[nodiscard]] DD_HIDDEN Plan plan_update_style(
    std::string_view src, const ParseResult& parsed, std::size_t index, const StyleRule& rule);

[[nodiscard]] DD_HIDDEN Plan plan_set_theme(
    std::string_view src, const ParseResult& parsed, const op::SetTheme& o);

[[nodiscard]] DD_HIDDEN Plan plan_set_layout(
    std::string_view src, const ParseResult& parsed, const op::SetLayout& o);

/// A view's `of`, and in its body only what reads otherwise from there: the names that would find
/// another element or none, and the lines op::SetViewOf changes.
[[nodiscard]] DD_HIDDEN Plan plan_set_view_of(
    std::string_view src, const ParseResult& parsed, const op::SetViewOf& o);

/// Whether `read`, the model of the text after plan_set_view_of, is `expected` with nothing but
/// more in view `id`, whose source was `before`: a name in it that found nothing can find an
/// element from where the view is now, and an `autonumber` that said nothing counts in a scenario's
/// view.
/// `expected_text` is `expected` printed.
[[nodiscard]] DD_HIDDEN bool only_adds_to_view(const Model& read, const Model& expected,
    std::string_view expected_text, const ViewId& id, const ViewSource& before);

[[nodiscard]] DD_HIDDEN Plan plan_set_autonumber(
    std::string_view src, const ParseResult& parsed, const op::SetAutonumber& o);

/// `include` and `exclude` set to these lists: the selectors that go are taken out where they
/// stand and new ones go on after the last kept one, so that the other statements, their comments
/// and how the names are spelled stay.
[[nodiscard]] DD_HIDDEN Plan plan_set_selectors(
    std::string_view src, const ParseResult& parsed, const op::SetSelectors& o);

[[nodiscard]] DD_HIDDEN Plan plan_set_notation(
    std::string_view src, const ParseResult& parsed, const op::SetNotation& o);

[[nodiscard]] DD_HIDDEN std::optional<std::size_t> theme_index(
    const ParseResult& parsed, std::string_view name);

[[nodiscard]] DD_HIDDEN Plan plan_add_theme(std::string_view src, const ParseResult& parsed,
    const ThemeDef& theme, std::optional<std::size_t> index);

[[nodiscard]] DD_HIDDEN Plan plan_update_theme(
    std::string_view src, const ParseResult& parsed, const ThemeDef& after);

/// The text of a hint that replaces `before`, written as `src[span]`. When both pin or route the
/// same thing, the head is kept as written (`pin db` in a scoped view, a route by name or by its
/// ends, which `route_ref` spans) and only the coordinates after it are new. A name it writes is
/// written for a view of `scope` (Printer::view_name).
[[nodiscard]] DD_HIDDEN std::string replacement_hint(std::string_view src, Span span,
    const LayoutHint& before, const LayoutHint& after, const Model& model,
    std::string_view scope = { }, std::optional<Span> route_ref = std::nullopt);

/// Edits that turn a relationship's declaration into `after`'s: the arrow and the label where
/// they are written, the clauses as for elements (see clause_edits).
[[nodiscard]] DD_HIDDEN Plan plan_update_relationship(
    std::string_view src, const ParseResult& parsed, const Relationship& after);

/// What became of the ends of the lines SourcePatcher::rewrite_routes renames.
enum class RouteEnds {
    Kept, ///< the same ends, in the same order: a route by its ends still names its line
    Follow, ///< the caller rewrites the ends where they are written, routes' included
};

/// What a dotted reference written in `scope` names, resolved as the lowering does: from the
/// innermost scope outwards, or (`.db`) from the top level.
[[nodiscard]] DD_HIDDEN std::optional<Endpoint> resolve_reference(const Model& model,
    const std::vector<std::string>& path, const std::vector<std::string>& scope);

/// Whether a reference written in `src` (not anchored at the top level) has a part spelled

/// The view and the index of the arrow whose written span holds `at`, if one does.
struct ArrowAt {
    const View* view = nullptr;
    std::size_t index = 0;
};
[[nodiscard]] DD_HIDDEN std::optional<ArrowAt> arrow_at(const ParseResult& parsed, const Span& at);
/// `local`, which an element of that name could hide.
[[nodiscard]] DD_HIDDEN bool writes_word(
    std::string_view src, const SourceMap& map, std::string_view local);

/// The edits that write again, as one that still reaches what it names (reference_to), each
/// reference of `parsed` that a name `local` would hide once the model is `after`: inside `shop`, a
/// top-level `db` becomes `.db` when `shop` gets a `db` of its own. References to `skip` and inside
/// it are left to the caller. Nothing when one cannot be written.
[[nodiscard]] DD_HIDDEN std::optional<std::vector<TextEdit>> hidden_references(std::string_view src,
    const ParseResult& parsed, const Model& after, std::string_view local,
    std::string_view skip = { });

/// The edits that write again, as they read from `scope`, the names of elements in the body of
/// `view`, whose source is `vs`, that find something else or nothing from there. Nothing when one
/// cannot be written.
[[nodiscard]] DD_HIDDEN std::optional<std::vector<TextEdit>> references_from(std::string_view src,
    const ParseResult& parsed, const ViewSource& vs, const View& view,
    const std::vector<std::string>& scope);

/// Why a view of `parsed` cannot name a line in `after` as its text does: an element has the line's
/// name there, and an end of a route reads as an element first. Nothing when none does.
[[nodiscard]] DD_HIDDEN std::optional<std::string> hidden_line(
    std::string_view src, const ParseResult& parsed, const Model& after);

/// How a declaration in `scope` refers to `end`: the shortest tail of its dotted id
/// that resolves to it from there, so `api` inside `shop { … }` and `shop.api` outside it; when an
/// element nearer the scope hides every tail, the id anchored at the top level (`.db`).
/// Nothing only for an element the model lacks.
[[nodiscard]] DD_HIDDEN std::optional<std::string> reference_to(
    const Model& model, const std::vector<std::string>& scope, const Endpoint& end);

/// The edits that keep a parsed text's routes and names following its lines when the lines are
/// renamed, reconnected, made one-way or two-way, or removed: each member reads the one parse and
/// appends to the one list of edits (unmerged; the caller merges them). A member that returns false
/// could not write its part here, so the caller prints the document; what it appended before then
/// is to be dropped.
class DD_HIDDEN SourcePatcher {
public:
    /// `parsed` and `edits` outlive the patcher.
    SourcePatcher(const ParseResult& parsed, std::vector<TextEdit>& edits)
        : parsed_(parsed)
        , edits_(edits)
    {
    }

    /// An edit for each `route` or `connector` that names a relationship `renamed` gives a new
    /// id, where it needs one. A new id that is a name is written as the route's name. A route by
    /// its ends (`a -> b`) keeps its ends while they still name the line; a route by a name that
    /// goes, its line's ends (when they are kept).
    template <class Renames>
    [[nodiscard]] bool rewrite_routes(const Renames& renamed, RouteEnds ends)
    {
        if (renamed.empty()) {
            return true;
        }
        Printer printer(parsed_.model);
        for (const auto& [view_id, vs] : parsed_.source_map.views) {
            const View* view = parsed_.model.views.find(view_id);
            if (!view) {
                continue;
            }
            for (std::size_t i = 0; i < view->hints.size() && i < vs.hints.size(); ++i) {
                const RelationshipId* line = hint_line(view->hints[i]);
                if (!line) {
                    continue;
                }
                auto it = renamed.find(*line);
                if (it == renamed.end() || it->second == *line) {
                    continue;
                }
                auto ref = vs.routes.find(i);
                if (ref == vs.routes.end()) {
                    return false;
                }
                const Span& written = ref->second.ref;
                const bool by_ends = ref->second.ends.has_value();
                if (is_identifier(it->second)) {
                    if (!(by_ends && ends == RouteEnds::Follow)) {
                        edits_.push_back({ written.from, written.to, it->second });
                    }
                } else if (!by_ends) {
                    const Relationship* named = parsed_.model.relationships.find(*line);
                    if (ends != RouteEnds::Kept || !named) {
                        return false;
                    }
                    printer.count_lines(); // once, for every route rewritten after it
                    // Its ends as the view reads them, from its scope.
                    edits_.push_back({ written.from, written.to,
                        printer.route_ends(*named, view->names_from()) });
                }
            }
        }
        return true;
    }

    /// Rewrites every route written by its ends (`route a -> b`) whose ends, or the `#n` that picks
    /// its line among others, change when the model's lines change (a `#n` reads as an error, but
    /// a step may write one for a moment: update_source names the line after the steps): `changed`
    /// takes the place of the line with its id (reconnected, or made one-way or two-way), and the
    /// line `removed` goes. Either shifts the number of the lines between the same ends, named or
    /// not. Ends that still find the line are kept as written, short in a scoped view and in the
    /// order written; others are written by the line's name, or from its source as the view's scope
    /// reaches them. The routes of `removed` are the caller's.
    [[nodiscard]] bool renumber_routes_by_ends(
        const Relationship* changed, std::string_view removed);

    /// Gives relationships new ids: the `name =` in front of each line (written, rewritten or
    /// deleted; a derived id that only renumbers needs none), the `route` hints that name them, and
    /// the ends, `on`s and style blocks that name them.
    [[nodiscard]] bool rename_relationships(const op::RenameRelationships& o);

    /// Rewrites the ends that moved, where they are written, and the ids that change: a name in
    /// `name = a -> b` in place, and every `route` naming a renamed relationship. Ids derived from
    /// endpoints are not written anywhere but in routes; reading the text back derives them anew.
    /// The routes by their ends follow too: the moved line's, and those whose `#n` the move
    /// shifts (renumber_routes_by_ends).
    [[nodiscard]] bool reconnect(const op::ReconnectRelationship& o);

    /// Lets every route and connector of a line `routed` find it, where a step left its ends
    /// joining other lines too (`a -> b #2`, as a step writes it, or `a -> b` that another line
    /// joined): a line `names` gives a name gets it in front of its declaration and in each such
    /// route; another, which its ends from its source single out, gets those (a two-way line's
    /// route written from its far end). Routes of lines the edit does not route are the text's own
    /// errors and stay, as do those at `own` (sorted). False when a line to name has no
    /// declaration in the text, or its ends cannot be written from the view.
    [[nodiscard]] bool name_lines_by_ends(const op::RenameRelationships& names,
        const std::set<std::string, std::less<>>& routed, std::span<const Span> own);

private:
    const ParseResult& parsed_;
    std::vector<TextEdit>& edits_;
};

/// Edits that give an element a new id: its declaration's name, the part of every reference that
/// names it or (in a descendant's dotted reference) its place, and every `route` naming a
/// relationship whose derived id changes with it. Groups are written by their labels, so the
/// group ids that change need no edit.
[[nodiscard]] DD_HIDDEN Plan plan_change_element_id(
    std::string_view src, const ParseResult& parsed, const op::ChangeElementId& o);

/// The start of the comment lines right above the line at `ls` (no blank line between): `//`
/// lines, and `/* … */` blocks that begin on a line of their own; `ls` when there are none.
[[nodiscard]] DD_HIDDEN std::size_t comments_above(std::string_view src, std::size_t ls);

/// Edits that move an element's declaration into another element's body (or a group's, or the
/// model block): the declaration is cut where it stands and written again, re-indented, last in
/// its new body or in front of `before`. Every reference that names a moved element, or that is
/// written in the moved declaration, is written again as it resolves from where it now stands,
/// and so is any other that the moved name would now hide; references that still resolve are kept
/// as written. Routes follow the derived ids that change.
[[nodiscard]] DD_HIDDEN Plan plan_move_element(
    std::string_view src, const ParseResult& parsed, const op::MoveElement& o);

} // namespace dd::dsl::patching
