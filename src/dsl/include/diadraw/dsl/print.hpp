#pragma once

// Canonical DiaDraw text from a model, a port of packages/dsl/src/print.ts.

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "diadraw/base/ordered_map.hpp"
#include "diadraw/model/model.hpp"
#include "diadraw/model/operations.hpp"

namespace dd::dsl {

/// `[A-Za-z_][A-Za-z0-9_]*`: an id that can be written as a name (a relationship's `name = …`).
/// The model's `dd::is_name` under the DSL's name; it forwards there.
bool is_identifier(std::string_view s);
/// The identifier an element is declared with inside its parent's body.
std::string local_name(const Element& element);
std::string print_use(const LibraryUse& use);
std::string print_endpoint(const Endpoint& e);
/// An element's declaration without its body. `indent` is the indentation of its line, for a
/// description that spans lines. With `model`, the element its `on` clause names is written as
/// short as it resolves from the element's scope (name_in_scope, NameUse::Reference); without it,
/// whole.
std::string print_element_head(
    const Element& element, std::string_view indent = { }, const Model* model = nullptr);
/// An `in a b` clause for these groups, or nothing for none. With `model`, each is written as
/// short as it resolves from `scope` (name_in_scope: NameUse::Reference first, then
/// NameUse::LaterGroup); without it, whole.
std::optional<std::string> print_in(const std::vector<ElementId>& groups,
    const Model* model = nullptr, std::string_view scope = { });
/// An end clause, `source "order" multiplicity "1" composite` (`keyword` is `source` or
/// `target`), or nothing when the end says nothing.
std::optional<std::string> print_end(std::string_view keyword, const RelationshipEnd& end);
/// A fact's clauses, one for each value, each after a space: ` trigger timer`, ` condition
/// "approved"`, ` participant buyer participant seller`. With `model`, an element is written as
/// short as it resolves from `scope` (name_in_scope); without it, whole.
std::string print_fact(
    const Fact& fact, const Model* model = nullptr, std::string_view scope = { });
/// A relationship's arrow: `->`, `<->`, `->>` for async, `-[kind]->` or `<-[kind]->`.
std::string print_arrow(const Relationship& r);
/// A relationship's declaration: its head, then each end that says something on a line of its own,
/// indented one step under the head (`indent` is the head's).
std::string print_relationship(
    const Relationship& r, std::string_view indent = "", const Model* model = nullptr);
/// How a `route` names its line: the relationship's name (`pay`), or else its ends (`a -> b`). An
/// id the model lacks is written as it is when it is an identifier, else in quotes; neither reads
/// back. A line that shares its ends with another needs a name (name_routed_lines); until it has
/// one, its ends are written with which of those lines it is (`a -> b #2`), which reads as an
/// error: the patcher writes that for a moment, between steps, and names the line after them.
std::string route_reference(const Model& model, const RelationshipId& id);
/// A line of the model as a route finds it by its ends: `a -> b`, or `a -> b #2` for the second
/// of the lines between them (from `a` to `b`, and two-way lines from `b` to `a`, in order). Only
/// the first reads back (see route_reference).
std::string route_ends(const Model& model, const Relationship& r);
/// How many lines a route by the ends of `line` finds: those from its source to its target, and
/// two-way lines from its target to its source. More than one, and the line needs a name.
std::size_t lines_between(const Model& model, const Relationship& line);
/// The renames that let every `route` and `connector` name its line: each unnamed line that a
/// view's hint names, and whose ends another line joins too (as a route by its ends counts
/// them), gets a name made from its label, or else its ends, that no line, element, kind or style
/// block has; the other unnamed lines get the ids reading the text back derives once those are
/// named. Empty when no line needs a name. Print and the patcher both name lines with it, so a
/// patched text reads back as the model printed. So `print` writes such a model with these
/// names, and reading its text back gives those ids, not the model's; a caller that keeps the
/// model beside the text and must match them applies this first. When a line cannot take its
/// name (something names it by an id no text derives), `print` gives the names alone, and the
/// derived ids read back may differ from the model's.
op::RenameRelationships name_routed_lines(const Model& model);
/// Two ends as one key (no id holds a NUL): the lines a route `a -> b` counts are those keyed by
/// `a` and `b`, a line under its source and target, and a two-way line under its target and
/// source too (a loop once).
std::string route_ends_key(const Endpoint& from, const Endpoint& to);
/// The number a route by its ends gives each line (`#2` in `route a -> b #2`), counted from the
/// line's source and, for a two-way line, from its target too. Worked out once, so that printing
/// or patching every route stays linear in the lines.
class RouteNumbers {
public:
    RouteNumbers() = default;
    /// The model's lines, in order.
    explicit RouteNumbers(const Model& model);
    /// Counts one more line, after those added before it.
    void add(const Relationship& line);
    /// The line's number among those from its source to its target; 1 for a line not added.
    [[nodiscard]] int of(std::string_view id) const;
    /// The number of a two-way line among those from its target to its source (a route written
    /// `b -> a` for `a <-> b`); as `of` for any other line.
    [[nodiscard]] int back(std::string_view id) const;

private:
    struct Numbers {
        int forward = 1;
        int back = 1;
    };
    std::unordered_map<std::string, int> count_;
    std::unordered_map<std::string, Numbers, StringHash, std::equal_to<>> number_;
};
/// As route_ends, with the numbers worked out already.
std::string route_ends(const Relationship& r, const RouteNumbers& numbers);
/// As above, with the numbers worked out already.
std::string route_reference(
    const Model& model, const RelationshipId& id, const RouteNumbers& numbers);
/// A layout hint; the model says how a route names its line (route_reference).
std::string print_hint(const LayoutHint& hint, const Model& model);
std::string print_hint(const LayoutHint& hint, const Model& model, const RouteNumbers& numbers);
/// How a step inside a scenario declared in element `scope` names element `id`, so that reading
/// it back (names resolve from the innermost scope outwards) finds `id` again: the shortest such
/// name. When every name is shadowed by an element nearer the scope, the whole id.
std::string step_name(const Model& model, std::string_view scope, const ElementId& id);
/// A scenario's steps. `name` writes each element id (step_name); without it, ids are written
/// whole.
void print_sequence(const std::vector<SequenceItem>& items, int depth,
    std::vector<std::string>& out,
    const std::function<std::string(const std::string&)>& name = { });
/// `login = scenario "Log in" { … }`, indented `depth` levels, without a trailing newline. With
/// the model, steps of a scenario declared in an element name elements as seen from there.
std::string print_scenario(const Scenario& scenario, int depth, const Model* model = nullptr);
std::string print_layout(const View& view);
/// A note, text, box or legend as written inside a view (one indent deep), without the indent.
std::string print_decoration(const Decoration& d);
std::string print_view(const View& view, const Model& model);
/// As above, with the numbers of the model's lines worked out already (RouteNumbers(model)).
std::string print_view(const View& view, const Model& model, const RouteNumbers& numbers);
/// An `include` or `exclude` selector as written: `*`, an element, `container`,
/// `container tag "legacy"` or `tag "legacy"`.
std::string print_selector(const Selector& selector);
/// What a `style` block applies to, as written after `style`: `*`, `container`,
/// `tag "external"`, `container tag "legacy"`, `relationship`, `relationship tag "async"`.
std::string print_style_selector(const StyleRule& rule);
/// A `style` block.
std::string print_style_rule(const StyleRule& rule);
/// A `theme name extends base { … }` declaration.
std::string print_theme_def(const ThemeDef& theme);
/// A `kind name = base { … }` declaration.
std::string print_kind_def(const KindDef& kind);

struct PrintOptions {
    /// Write the style blocks at the end, after the views, instead of before the model: an
    /// import's many blocks then do not stand between the reader and the diagram.
    bool styles_last = false;
};

/// How every importer's text is printed: the diagram first, its style blocks last.
inline constexpr PrintOptions kImportPrintOptions { .styles_last = true };

/// Prints a model in canonical form: elements nested under their parents, groups as blocks,
/// relationships after the elements with absolute references, then one block per view.
std::string print(const Model& model, const PrintOptions& options = { });

} // namespace dd::dsl
