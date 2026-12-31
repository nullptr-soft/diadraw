#pragma once

// What the files of the source patcher (patch.cpp and patch_*.cpp) share: the plan type, the
// text helpers every plan uses, the clause edits of elements and lines, the SourcePatcher that
// keeps routes and names following the lines, and each kind of operation's plan, which
// patch.cpp's plan dispatches to. Private to them.

#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <map>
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

/// An offset as the tree keeps it, in 32 bits. This does not check that the source is under 4 GB.
[[nodiscard]] DD_HIDDEN inline std::uint32_t u32(std::size_t n)
{
    return static_cast<std::uint32_t>(n);
}

[[nodiscard]] DD_HIDDEN std::size_t line_start(std::string_view src, std::size_t pos);

[[nodiscard]] DD_HIDDEN std::size_t line_end(std::string_view src, std::size_t pos);

[[nodiscard]] DD_HIDDEN std::string indent_of(std::string_view src, std::size_t pos);

/// Whether `s` is blank or a comment alone: ``/^\s*(\/\/.*)?$/``.
[[nodiscard]] DD_HIDDEN bool blank_or_comment(std::string_view s);

/// Whether `s` holds nothing but blanks, `// line` and `/* block */` comments.
[[nodiscard]] DD_HIDDEN bool blanks_and_comments(std::string_view s);

/// The blanks of the least indented line of a body that starts with a token, after the line
/// of its `{` and before `to`: no statement of the body starts shallower, so a new statement there
/// goes on with none of them (the line rules). The body is lexed as the parser lexes it, so
/// comments and strings are read as they are. Nothing when no line starts with a token other than a
/// brace.
[[nodiscard]] DD_HIDDEN std::optional<std::string> statement_indent(
    std::string_view src, Span body, std::size_t to);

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

/// Inserts `lines`, whole lines that stand at inset_of the body, after its last statement: a body
/// on one line becomes one on several.
[[nodiscard]] DD_HIDDEN std::vector<TextEdit> insert_lines(
    std::string_view src, Span body, const std::string& lines);

/// The blanks that a new last statement of `body` starts its line with: those of the body's least
/// indented statement, else one step in from its `}`.
[[nodiscard]] DD_HIDDEN std::string inset_of(std::string_view src, Span body);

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
    const ParseResult& parsed, const std::set<std::string, std::less<>>& ids);

/// Whether `op` removes an element or a line: only such an operation can have cascade_steps.
[[nodiscard]] DD_HIDDEN bool removes(const Operation& op);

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

/// Removes `picked`, none of which goes with another of them, and what goes with each.
[[nodiscard]] DD_HIDDEN Plan plan_remove_elements(
    std::string_view src, const ParseResult& parsed, const std::vector<ElementId>& picked);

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

/// Edits that write scenario `after`: its title alone when only that changes, no lines but those of
/// the steps that are gone, or the whole declaration printed again. Nothing when it would be
/// printed and holds steps the model does not, which that would delete: some with an error or
/// nested too deep.
[[nodiscard]] DD_HIDDEN Plan plan_replace_scenario(
    std::string_view src, const ParseResult& parsed, const Scenario& after);

/// Edits that turn an element's declaration into `after`'s, clause by clause (see clause_edits).
[[nodiscard]] DD_HIDDEN Plan plan_update_element(
    std::string_view src, const ParseResult& parsed, const Element& after);

/// Whether the body of `block`, a view, a theme or a kind, has its `{` but not its `}`: it takes in
/// the statements after it then. A block in it that is not closed takes its own `}`.
[[nodiscard]] DD_HIDDEN bool is_left_open(const Node& block);

/// Edits that delete these statements, each with the blank line it would leave (see cut). Those
/// with only blank lines between them go as one.
[[nodiscard]] DD_HIDDEN std::vector<TextEdit> cut_statements(
    std::string_view src, const std::vector<Span>& decls);

[[nodiscard]] DD_HIDDEN Plan plan_add_style(std::string_view src, const ParseResult& parsed,
    const StyleRule& rule, std::optional<std::size_t> index);

[[nodiscard]] DD_HIDDEN Plan plan_update_style(
    std::string_view src, const ParseResult& parsed, std::size_t index, const StyleRule& rule);

/// Edits that turn a decoration's look from `before` into `after` entry by entry, so that its
/// layout, its comments, the entries that stay and those the decoration does not take do not
/// change. The look goes when nothing is left in it. `indent` is that of the decoration's line.
[[nodiscard]] DD_HIDDEN std::vector<TextEdit> look_edits(std::string_view src,
    const LookSource& look, const Style& before, const Style& after, std::string_view indent);

/// Edits that turn a view's decoration into another: of its line, only the parts that change (its
/// name, its text, where it goes, the entries of its look), and the names of the arrows that end at
/// it when it is renamed.
[[nodiscard]] DD_HIDDEN Plan plan_replace_decoration(
    std::string_view src, const ParseResult& parsed, const op::ReplaceDecoration& o);

[[nodiscard]] DD_HIDDEN Plan plan_set_theme(
    std::string_view src, const ParseResult& parsed, const op::SetTheme& o);

[[nodiscard]] DD_HIDDEN Plan plan_set_layout(
    std::string_view src, const ParseResult& parsed, const op::SetLayout& o);

/// A view's `of`, and in its body only what reads otherwise from there: the names that would find
/// another element or none, and the lines op::SetViewOf changes.
[[nodiscard]] DD_HIDDEN Plan plan_set_view_of(
    std::string_view src, const ParseResult& parsed, const op::SetViewOf& o);

/// The view whose text can say more once `op` is written than the model `op` gives: what it had an
/// error for can read well then. A name in it can find an element from where the view is now, an
/// `autonumber` can count in a scenario's view, and an arrow can find the decoration that gets the
/// name it ends at. Null for the other operations.
[[nodiscard]] DD_HIDDEN const ViewId* view_that_can_grow(const Operation& op);

/// Whether `read`, the model of the text after such an operation, is `expected` with nothing but
/// more in view `id`. `before` is the text before it, `expected_text` is `expected` printed.
[[nodiscard]] DD_HIDDEN bool only_adds_to_view(const Model& read, const Model& expected,
    std::string_view expected_text, const ViewId& id, const ParseResult& before);

/// Whether `read`, the model of a text that lost an error by an edit, is `expected` with nothing
/// but more: what a statement says that had the error (`zed -> b`, once there is a `zed`).
/// Something the edit removes or renames that is still there, because the text declares it again,
/// is not more. `before` is the text before the edit, `expected_text` is `expected` printed.
[[nodiscard]] DD_HIDDEN bool only_adds(const Model& read, const Model& expected,
    std::string_view expected_text, const ParseResult& before);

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

/// Where the text names the kind `name` first, as a base, an element's or a line's kind, or in a
/// style block or a view; nothing when it does not.
[[nodiscard]] DD_HIDDEN std::optional<std::size_t> kind_named_at(
    std::string_view src, const ParseResult& parsed, std::string_view name);

/// Where the text names the theme `name` first, in a `theme` statement or an `extends`; nothing
/// when it does not.
[[nodiscard]] DD_HIDDEN std::optional<std::size_t> theme_named_at(
    std::string_view src, const ParseResult& parsed, std::string_view name);

/// Takes a theme's declaration out, and puts the theme it extends where it was named.
[[nodiscard]] DD_HIDDEN Plan plan_remove_theme(
    std::string_view src, const ParseResult& parsed, const std::string& name);

/// Writes a theme's new name where it is declared and where it is named.
[[nodiscard]] DD_HIDDEN Plan plan_rename_theme(
    std::string_view src, const ParseResult& parsed, const op::RenameTheme& o);

[[nodiscard]] DD_HIDDEN Plan plan_update_theme(
    std::string_view src, const ParseResult& parsed, const ThemeDef& after);

/// Where the kind of that name is among the document's, or nothing.
[[nodiscard]] DD_HIDDEN std::optional<std::size_t> kind_index(
    const ParseResult& parsed, std::string_view name);

/// Puts a new kind among the others, or above the style blocks when there is none.
[[nodiscard]] DD_HIDDEN Plan plan_add_kind(std::string_view src, const ParseResult& parsed,
    const KindDef& kind, std::optional<std::size_t> index);

/// Takes a kind's declaration and its style blocks out, and puts the kind it is built on where
/// elements, lines and other kinds name it.
[[nodiscard]] DD_HIDDEN Plan plan_remove_kind(
    std::string_view src, const ParseResult& parsed, const std::string& name);

/// Writes a kind's new name where it is declared and wherever the text names it.
[[nodiscard]] DD_HIDDEN Plan plan_rename_kind(
    std::string_view src, const ParseResult& parsed, const op::RenameKind& o);

/// Rewrites what a kind is built on, its shape, and those of its compartments and keys that
/// changed. Nothing when its compartments change places.
[[nodiscard]] DD_HIDDEN Plan plan_update_kind(
    std::string_view src, const ParseResult& parsed, const KindDef& after);

/// Where the text first names something of the library known as `alias` (`uml:class`): the whole
/// name.
[[nodiscard]] DD_HIDDEN std::optional<Span> library_named_at(
    std::string_view src, const ParseResult& parsed, std::string_view alias);

/// Each alias under which the text names something of a library, with the first such name.
[[nodiscard]] DD_HIDDEN std::map<std::string, Span, std::less<>> libraries_named(
    std::string_view src, const ParseResult& parsed);

/// Puts the `import` of a library after the last one, or before one at an index; the first goes
/// after the imported files, or at the top.
[[nodiscard]] DD_HIDDEN Plan plan_use_library(
    std::string_view src, const ParseResult& parsed, const op::UseLibrary& o);

/// Takes the `import` of a library out.
[[nodiscard]] DD_HIDDEN Plan plan_unuse_library(
    std::string_view src, const ParseResult& parsed, std::string_view alias);

/// Writes a library's new alias in its `import` and in each of the library's names.
[[nodiscard]] DD_HIDDEN Plan plan_rename_library(
    std::string_view src, const ParseResult& parsed, const op::RenameLibrary& o);

/// Writes the versions of a library that will do in its `import`.
[[nodiscard]] DD_HIDDEN Plan plan_set_library_range(
    std::string_view src, const ParseResult& parsed, const op::SetLibraryRange& o);

/// The edits of `op`, an AddImport or a RemoveImport, in the text of `file`.
[[nodiscard]] DD_HIDDEN Result<std::vector<TextEdit>> plan_import(
    std::string_view src, const ParseResult& parsed, const Operation& op, std::string_view file);

/// The first error in `after`, or the first diagnostic at least as severe as `least`, that was not
/// where it is in `before`, whose text became `after`'s by `edits` (in order); null when each was.
[[nodiscard]] DD_HIDDEN const Diagnostic* added_problem(const ParseResult& before,
    const ParseResult& after, const std::vector<TextEdit>& edits, Severity least);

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
/// element nearer the scope hides every tail, the id anchored at the top level (`.db`). A line is
/// written by its name. Nothing for an element or a line the model lacks, or a line whose name an
/// element takes in the scope.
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

/// Whole lines of a text, their line breaks included.
struct DD_HIDDEN Lines {
    std::size_t from = 0;
    std::size_t to = 0;
};

/// Where the line after the one `at` is on starts, or the end of the text.
[[nodiscard]] DD_HIDDEN std::size_t next_line(std::string_view src, std::size_t at);

/// What follows a declaration on the line it ends on, when that is blanks and comments.
[[nodiscard]] DD_HIDDEN std::optional<std::string_view> rest_of_line(
    std::string_view src, const Span& decl);

/// What is before a declaration on the line it starts on.
[[nodiscard]] DD_HIDDEN std::string_view start_of_line(std::string_view src, const Span& decl);

/// What `lines` read once `edits` of them are made.
[[nodiscard]] DD_HIDDEN std::string read_with(
    std::string_view src, const Lines& lines, std::vector<TextEdit> edits);

/// Edits that move `lines` from `was`, the blanks their statements start with, to `now`. Every line
/// goes by as much, so what it says of the line above it stays, blank lines stay blank, and a
/// string says the same. `lines` go on with what starts at `start`, no place in a string or a
/// comment.
[[nodiscard]] DD_HIDDEN std::vector<TextEdit> reindented(
    std::string_view src, const Lines& lines, std::size_t start, std::string was, std::string now);

/// Declarations one after another, with only blanks and comments between them: their lines, with
/// the comments right above the first; or one that shares a line with something else.
struct DD_HIDDEN Run {
    Lines lines;
    Span first; ///< the first declaration
    bool own_lines = true;
};

/// The declarations at `spans`, in source order, in as few runs as they make.
[[nodiscard]] DD_HIDDEN std::vector<Run> runs_of(
    std::string_view src, const std::vector<Span>& spans);

/// `run` on lines of its own whose statements start with `now`, once `edits` in it are made, which
/// leave the blanks its lines start with alone.
[[nodiscard]] DD_HIDDEN std::string lines_at(std::string_view src, const Run& run,
    const std::string& now, std::vector<TextEdit> edits = { });

/// Deletes `lines`, with one blank line where they stood between two, or next to one at the start
/// or the end of their body, or at the start of the text.
[[nodiscard]] DD_HIDDEN TextEdit cut(std::string_view src, const Lines& lines);

/// Takes a run away from where it stands.
[[nodiscard]] DD_HIDDEN TextEdit without(std::string_view src, const Run& run);

/// Edits that move an element's declaration into another element's body (or a group's, or the
/// model block): the declaration is cut where it stands and written again, re-indented, last in
/// its new body, in front of `before` or right after the block of a group it leaves. The comments
/// right above it and beside it go with it. Every reference that names a moved element, or that is
/// written in the moved declaration, is written again as it resolves from where it now stands,
/// and so is any other that the moved name would now hide; references that still resolve are kept
/// as written. Routes follow the derived ids that change.
[[nodiscard]] DD_HIDDEN Plan plan_move_element(
    std::string_view src, const ParseResult& parsed, const op::MoveElement& o);

/// Edits that move a view's block past another view's, with the comment lines right above it and
/// those beside it. What stands between the two stays, and so do the blank lines between them.
[[nodiscard]] DD_HIDDEN Plan plan_move_view(
    std::string_view src, const ParseResult& parsed, const op::MoveView& o);

/// Edits that put a `group` block round the declarations of what goes in it, with the comments
/// right above each and beside it: where the first of them stands, and the others come to it. Its
/// lines are indented one step more, by as much as the statements round them are. Nothing when one
/// of the declarations is in another.
[[nodiscard]] DD_HIDDEN Plan plan_group_elements(
    std::string_view src, const ParseResult& parsed, const op::GroupElements& o);

/// Edits that take away the two lines of each of these `group` blocks, and leave what is between
/// them where it is, one step to the left. Comments on the lines that go stay, on lines of their
/// own. When the blocks are `emptied`, a comment that ends what one leaves gets a blank line after
/// it. Nothing when one of the blocks is in another.
[[nodiscard]] DD_HIDDEN Plan plan_ungroup(
    std::string_view src, const ParseResult& parsed, const op::Ungroup& o);

/// The edit that writes another label for a `group` block.
[[nodiscard]] DD_HIDDEN Plan plan_rename_group(const ParseResult& parsed, const op::RenameGroup& o);

} // namespace dd::dsl::patching
