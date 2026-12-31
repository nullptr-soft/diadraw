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
/// `import "uml" as u`: the line that imports a library (no `as` for its default alias).
std::string print_use(const LibraryUse& use);
/// An end by its whole name: an element's id, or a line's name.
std::string print_endpoint(const Endpoint& e);
/// An end clause, `source "order" multiplicity "1" composite` (`keyword` is `source` or
/// `target`), or nothing when the end says nothing.
std::optional<std::string> print_end(std::string_view keyword, const RelationshipEnd& end);
/// A relationship's arrow: `->`, `<->`, `->>` for async, `-[kind]->` or `<-[kind]->`.
std::string print_arrow(const Relationship& r);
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

struct PrintOptions {
    /// Write the style blocks at the end, after the views, instead of before the model: an
    /// import's many blocks then do not stand between the reader and the diagram.
    bool styles_last = false;
};

/// How every importer's text is printed: the diagram first, its style blocks last.
inline constexpr PrintOptions kImportPrintOptions { .styles_last = true };

/// Writes the parts of one model as its text. With the model, an element's head, its facts and
/// groups, a scenario's steps and a route name what they refer to as short as that resolves from
/// where they are written (name_in_scope, route_reference). Without one, every id is written
/// whole. The numbers of the lines are worked out when count_lines asks, so one printer serves
/// every part of a print or a patch. Not for use from two threads at once.
class Printer {
public:
    /// Without a model: every id whole.
    Printer() = default;
    /// `model` outlives the printer and does not change while it is in use (the printer keeps
    /// what it works out from it); null is as without one.
    explicit Printer(const Model* model)
        : model_(model)
    {
    }
    /// The same as with a pointer, for a model that is there.
    explicit Printer(const Model& model)
        : model_(&model)
    {
    }
    explicit Printer(Model&&) = delete; // a temporary would dangle

    /// An element's declaration without its body. `indent` is the indentation of its line, for a
    /// description that spans lines. The element its `on` clause names is written as short as it
    /// resolves from the element's scope (NameUse::Reference).
    [[nodiscard]] std::string element_head(const Element& element, std::string_view indent = { });
    /// A relationship's declaration: its head, then each end that says something on a line of its
    /// own, indented one step under the head (`indent` is the head's). Its facts and groups name
    /// elements by their whole ids, with a model or without.
    [[nodiscard]] std::string relationship(const Relationship& r, std::string_view indent = { });
    /// A fact's clauses, one for each value, each after a space: ` trigger timer`, ` condition
    /// "approved"`, ` participant buyer participant seller`. An element is written as short as it
    /// resolves from `scope`.
    [[nodiscard]] std::string fact(const Fact& fact, std::string_view scope = { }) const;
    /// An `in a b` clause for these groups, or nothing for none. Each is written as short as it
    /// resolves from `scope` (NameUse::Reference first, then NameUse::LaterGroup).
    [[nodiscard]] std::optional<std::string> in(
        const std::vector<ElementId>& groups, std::string_view scope = { }) const;
    /// How a route names its line: the relationship's name (`pay`), or else its ends (`a -> b`).
    /// An id the model lacks is written as it is when it is an identifier, else in quotes; neither
    /// reads back. A line that shares its ends with another needs a name
    /// (LineNamer::name_routed_lines); until it has one, its ends are written with which of those
    /// lines it is (`a -> b #2`), which reads as an error: the patcher writes that for a moment,
    /// between steps, and names the line after them. Its ends are written for a view of `scope`
    /// (view_name).
    [[nodiscard]] std::string route_reference(
        const RelationshipId& id, std::string_view scope = { }) const;
    /// A line as a route finds it by its ends: `a -> b`, or `a -> b #2` for the second of the
    /// lines between them (from `a` to `b`, and two-way lines from `b` to `a`, in order). Only the
    /// first reads back (see route_reference). Without a model, never numbered. The ends are
    /// written for a view of `scope` (view_name).
    [[nodiscard]] std::string route_ends(const Relationship& r, std::string_view scope = { }) const;
    /// Counts the model's lines once (RouteNumbers), so that each route by its ends written after
    /// it is a lookup instead of a pass over the lines. For a caller about to write many.
    void count_lines();
    /// A layout hint; a route or connector names its line as route_reference does. Call
    /// count_lines first when writing many routes by their ends. Its elements are written for a
    /// view of `scope` (view_name).
    [[nodiscard]] std::string hint(const LayoutHint& hint, std::string_view scope = { }) const;
    /// How a view of `scope` (empty for a view of everything) names element `id`: by its whole id,
    /// unless that reads as another element there (in a view of `shop`, `db` is `shop.db`), then
    /// from the top level (`.db`). Without a model, the whole id.
    [[nodiscard]] std::string view_name(std::string_view scope, const ElementId& id) const;
    /// How a step inside a scenario declared in element `scope` names element `id`, so that
    /// reading it back (names resolve from the innermost scope outwards) finds `id` again: the
    /// shortest such name. When every name is shadowed by an element nearer the scope, the id
    /// anchored at the top level (`.db`); without a model, the whole id.
    [[nodiscard]] std::string step_name(std::string_view scope, const ElementId& id) const;
    /// `login = scenario "Log in" { … }`, indented `depth` levels, without a trailing newline.
    /// Steps of a scenario declared in an element name elements as seen from there.
    [[nodiscard]] std::string scenario(const Scenario& scenario, int depth) const;
    /// `selectors` as a view of `scope` lists them after `include` or `exclude`: one list, or more,
    /// each for a statement of its own, where a tag would read as the tag of the one before it
    /// (`reads_as_its_tag`). With `after`, the first list goes on after that selector, and is
    /// empty when its first selector cannot.
    [[nodiscard]] std::vector<std::string> selector_lists(const std::vector<Selector>& selectors,
        std::string_view scope = { }, const Selector* after = nullptr) const;
    /// A `view` block, without a trailing newline.
    [[nodiscard]] std::string view(const View& view);

private:
    friend std::string print(const Model& model, const PrintOptions& options);

    /// The whole model, its lines named as they are (print names them first).
    std::string document(const PrintOptions& options);

    const Model* model_ = nullptr;
    std::optional<RouteNumbers> numbers_; // counted by count_lines
};

/// A scenario's steps. `name` writes each element id (Printer::step_name); without it, ids are
/// written whole.
void print_sequence(const std::vector<SequenceItem>& items, int depth,
    std::vector<std::string>& out,
    const std::function<std::string(const std::string&)>& name = { });
/// The view's `layout` line, without the indent. It leaves out what is the default: the view's
/// default algorithm (View::default_algorithm), `direction down` and the spacing when unset. A
/// layout that is all defaults is the empty string: the view writes no `layout`.
std::string print_layout(const View& view);
/// A note, text, box or legend as written inside a view (one indent deep), without the indent.
/// `name` writes each element it names (Printer::view_name); without it, ids are written whole.
/// An arrow's element end that would read as one of the view's decorations (`decorations`, its
/// names) is written from the top level (`.memo`).
std::string print_decoration(const Decoration& d,
    const std::function<std::string(const std::string&)>& name = { },
    const std::vector<Decoration>* decorations = nullptr);
/// Where a note, text, box or legend goes, as written after its name and its text: `below api`,
/// `around api db`, `at 40, 60`; empty when the view places it.
std::string print_decoration_place(
    const Decoration& d, const std::function<std::string(const std::string&)>& name = { });
/// A decoration's own size as written after its place, `size 200, 80`; empty when it has none.
std::string print_decoration_size(const Decoration& d);
/// An end of a view's arrow as written (see print_decoration).
std::string print_decoration_end(const DecorationEnd& end,
    const std::function<std::string(const std::string&)>& name = { },
    const std::vector<Decoration>* decorations = nullptr);
/// How long a line may get that ends with a decoration's look.
inline constexpr std::size_t kLookLineWidth = 100;
/// A decoration's look, `{ key value … }`, not empty: on its line when that stays short with the
/// look at `column`, else one key to a line under a line indented by `indent`.
std::string print_decoration_look(const Style& look, std::size_t column, std::string_view indent);
/// An `include` or `exclude` selector as written: `*`, an element, `container`,
/// `container tag "legacy"` or `tag "legacy"`.
std::string print_selector(const Selector& selector);
/// Whether `selector`, a tag, written right after `before` would read as the tag of that name or
/// kind: `mail tag "x"`.
[[nodiscard]] bool reads_as_its_tag(const Selector& before, const Selector& selector);
/// What a `style` block applies to, as written after `style`: `*`, `container`,
/// `tag "external"`, `container tag "legacy"`, `relationship`, `relationship tag "async"`.
std::string print_style_selector(const StyleRule& rule);
/// A `style` block.
std::string print_style_rule(const StyleRule& rule);
/// A `theme name extends base { … }` declaration.
std::string print_theme_def(const ThemeDef& theme);
/// A `kind name = base { … }` declaration.
std::string print_kind_def(const KindDef& kind);
/// One compartment of a kind's body: `compartment risk "risks" { keepEmpty true }`.
std::string print_compartment_def(const CompartmentDef& compartment);

/// Prints a model in canonical form: elements nested under their parents, groups as blocks,
/// relationships after the elements with absolute references, then one block per view.
std::string print(const Model& model, const PrintOptions& options = { });

} // namespace dd::dsl
