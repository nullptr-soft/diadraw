#pragma once

// The DiaDraw document model, a port of `@diadraw/core` (packages/core/src/model.ts).
//
// Elements, relationships and groups are defined once in the model. A view picks a subset of the
// model, styles it and carries layout hints. The model holds no geometry: positions come from the
// layout service, steered by the hints on each view.
//
// Change a model only through operations (operations.hpp). Collections share their values between
// snapshots, so copying a `Model` is cheap.

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

#include "diadraw/base/geometry.hpp"
#include "diadraw/base/ordered_map.hpp"
#include "diadraw/base/rare.hpp"
#include "diadraw/base/result.hpp"
#include "diadraw/base/shared_vector.hpp"
#include "diadraw/base/string_map.hpp"

namespace dd {

using ElementId = std::string;
using RelationshipId = std::string;
using GroupId = std::string;
using ViewId = std::string;

/// Free-form properties attached to model items.
using Properties = StringMap;
/// Visual style as `key → value` (see docs/dsl/freeform.md). Unknown keys are kept.
using Style = StringMap;

/// One compartment of an element's box: the lines written with its word (`attribute "id: UUID"`,
/// `literal "RED"`), free text that DiaDraw draws and does not read. The element's kind declares
/// which compartments it draws and in what order (see KindDef and a library kind's manifest).
struct Compartment {
    /// The word that adds a line to it, which names it: `attribute`, `method`, `literal`, `slot`.
    std::string name;
    std::vector<std::string> lines;
    bool operator==(const Compartment&) const = default;
};

/// An element's name as a compartment's line has it, on one line.
[[nodiscard]] std::string row_text(std::string name);

/// A compartment a document's kind declares or changes (`compartment risk "risks"`), and what it
/// says of it. What it leaves out is as the kind it is built on has it.
struct CompartmentDef {
    /// The word that adds a line to it: `risk`.
    std::string name;
    /// The heading drawn at its top; an empty one takes an inherited heading away.
    std::optional<std::string> title { };
    /// Drawn even with no lines (`keepEmpty true`).
    std::optional<bool> keep_empty { };
    /// Drawn as a dashed box in the top right corner (`placement corner`).
    bool corner = false;

    /// Whether it says anything but its name.
    [[nodiscard]] bool has_options() const { return title || keep_empty || corner; }
    bool operator==(const CompartmentDef&) const = default;
};

/// The style keys DiaDraw reads on elements. Other keys are kept, so draw.io styles pass through.
[[nodiscard]] const std::vector<std::string>& element_style_keys();
/// Whether a word is one of `element_style_keys`.
[[nodiscard]] bool is_element_style_key(std::string_view word);
/// Where a style's `labelAt` puts a label, in a block's words: along a line (start, middle, end),
/// or a port's name inside or outside its owner. draw.io's numbers (`labelAt -0.5, 10`, in a
/// block that names a line) are none of these.
enum class LabelSpot : std::uint8_t { Start, Middle, End, Inside, Outside };
/// The spot `word` names, or nothing.
[[nodiscard]] std::optional<LabelSpot> label_spot_of(std::string_view word);
/// Whether `word` names a LabelSpot.
[[nodiscard]] inline bool is_label_spot(std::string_view word)
{
    return label_spot_of(word).has_value();
}
/// Whether `key` places or marks one item's own label, letters or box (`labelAt`, `labelOffset`,
/// `anchor`, `anchorOffset`, `fontRuns`, `lineFontStyles`), so that an import writes it in a block
/// that names the item.
[[nodiscard]] bool is_item_style_key(std::string_view key);
/// Whether `key` says where one item's label or box is (`labelAt` with numbers, `labelOffset`,
/// `anchor`, `anchorOffset`): only a block that names the item sets it, under any theme. A
/// `labelAt` word (is_label_spot) goes in any block.
[[nodiscard]] bool is_place_key(std::string_view key);
/// The style keys that place a shape's label in or beside it (`labelPosition`, `align`,
/// `spacingLeft`, …). A port's name goes by `labelAt` instead.
inline constexpr std::array<std::string_view, 8> kLabelPositionKeys { "labelPosition",
    "verticalLabelPosition", "align", "verticalAlign", "spacingTop", "spacingLeft", "spacingRight",
    "spacingBottom" };
/// Whether `key` takes numbers joined by commas, written bare (`labelOffset 0, 10`): the place keys
/// and `lineFontStyles`.
[[nodiscard]] bool is_number_list_key(std::string_view key);
/// Whether `value` is a word `align` (left, center, right) or `verticalAlign` (top, middle, bottom)
/// takes.
[[nodiscard]] bool is_align_word(std::string_view key, std::string_view value);
/// The largest number an `anchor` takes (fractions of the container's box), and the largest number
/// of pixels in `anchorOffset`, `labelOffset` and `labelAt`: bounds that keep every box finite.
inline constexpr double kMaxAnchor = 1e3;
inline constexpr double kMaxPlaceOffset = 1e7;
/// Whether a spot is one along a line (start, middle, end) rather than a port's.
[[nodiscard]] constexpr bool is_line_spot(LabelSpot spot)
{
    return spot == LabelSpot::Start || spot == LabelSpot::Middle || spot == LabelSpot::End;
}
/// Whether `word` can name a compartment: a name that is not one of an element's or a line's own
/// clauses (`classifier`, `on`, …), the start of a statement (`group`, `use`, `view`, …),
/// `compartment` or an element style key (`fill`), so a line under a declaration's head reads one
/// way wherever it is written.
[[nodiscard]] bool is_compartment_name(std::string_view word);
/// Whether a word ends an `in` clause's list of groups where it is written after the first group:
/// another clause's word or a line end's fact (`in finance tag "x"`, `in g source "owner"`).
/// Such a group is written first, or by a longer name.
[[nodiscard]] bool ends_a_group_list(std::string_view word);
/// The clause a word that names no compartment most likely meant (`tech` → classifier), or
/// nothing; `near` also takes a clause one edit away.
[[nodiscard]] std::optional<std::string> clause_meant(std::string_view word, bool near = true);
/// Why an element of `kind`, whose compartments are `names`, cannot have a line in `word`: the
/// one message the text, the inspector and `diadraw check` give.
/// What a table or a row holds instead of compartment lines: "its rows are elements inside it".
[[nodiscard]] std::string table_parts(std::string_view drawn);
/// `drawn` is "table" or "row" when the kind's elements are drawn on that base shape: those take
/// no compartment lines at all, whatever the kind declares.
[[nodiscard]] std::string no_compartment_message(std::string_view kind, std::string_view word,
    const std::vector<std::string>& names, std::string_view drawn = { });

/// How a fact's values are written: a word (`trigger timer`, `interrupting false`), a quoted text
/// (`condition "approved"`) or a reference to an element (`initiator buyer`).
enum class FactValueKind { Word, Text, Element };

/// A fact an element or a relationship states with a clause, as its kind declares it in a library
/// (`trigger timer`, `loop standard`, `condition "approved"`). One fact may hold several values
/// when its kind allows it: `participant buyer participant seller` is the fact `participant` with
/// the values `buyer` and `seller`. Element references hold the element's full id.
struct Fact {
    std::string name;
    std::vector<std::string> values;
    FactValueKind value_kind = FactValueKind::Word;
    bool operator==(const Fact&) const = default;
};

/// The facts of an element or a relationship, each name once, in the order first written.
using Facts = std::vector<Fact>;

/// The fact called `name`, or nullptr.
[[nodiscard]] const Fact* find_fact(const Facts& facts, std::string_view name);
/// The same, to change it.
[[nodiscard]] Fact* find_fact(Facts& facts, std::string_view name);

/// Whether a fact is written and holds: its last value is other than `false` (`key true`,
/// `alternate "AK1"`). A notation draws the look a fact adds only then, so a fact left to its
/// kind's default draws nothing.
[[nodiscard]] bool fact_holds(const Facts& facts, std::string_view name);

/// What values a fact a library kind declares takes (its manifest's `facts`).
enum class FactType {
    Values, ///< one of a closed list of words: `"values": ["none", "timer"]`
    Bool, ///< `true` or `false`
    Text, ///< a quoted text
    Element, ///< one element
    Elements, ///< one or more elements, the clause written once for each
};

/// A fact a library kind declares: its name, the values it takes and the value it has when an
/// element or a line does not state it.
struct FactSpec {
    std::string name;
    FactType type = FactType::Values;
    /// The words a `Values` fact takes, in the manifest's order.
    std::vector<std::string> values;
    /// The value it has when not written: one of `values`, `true` or `false`, or a text.
    std::optional<std::string> default_value;
    std::string description;
    bool operator==(const FactSpec&) const = default;
};

/// The fact spec called `name`, or nullptr.
[[nodiscard]] const FactSpec* find_fact_spec(
    std::span<const FactSpec> specs, std::string_view name);

/// The value of the fact `name`: its last written value (lowering leaves a single-valued fact
/// the one that counts), else the spec's default, else nullopt.
[[nodiscard]] std::optional<std::string> fact_value(
    const Facts& facts, std::span<const FactSpec> specs, std::string_view name);

/// `values`, `bool`, `text`, `element` or `elements`, as a manifest writes the type.
[[nodiscard]] std::string_view fact_type_name(FactType type);

/// How the values of a fact of this type are written.
[[nodiscard]] FactValueKind fact_value_kind(FactType type);

/// The compartments a declared kind has, laid out once so that an element finds those that
/// concern it without looking at them all.
struct CompartmentSet {
    explicit CompartmentSet(std::vector<CompartmentDef> defs);

    std::vector<CompartmentDef> list; ///< in their order, each name once
    std::vector<std::size_t> by_name; ///< places in `list`, sorted by name
    /// Places in `list` of those an element draws without a line in them, and of the first in the
    /// corner.
    std::vector<std::size_t> always;
    bool options = false; ///< whether one says more than its name

    /// The place in `list` of the compartment called `name`.
    [[nodiscard]] std::optional<std::size_t> find(std::string_view name) const;
};

/// The CompartmentSet a view's elements of one kind share, equal when what it holds is.
struct SharedCompartments {
    std::shared_ptr<const CompartmentSet> set; ///< null for none
    bool operator==(const SharedCompartments& other) const;
};

struct InstanceLook;
/// An InstanceLook, shared by the copies of a view's element, equal when what it holds is.
struct InstanceOf {
    std::shared_ptr<const InstanceLook> look;
    bool operator==(const InstanceOf& other) const;
};

struct Element {
    ElementId id;
    /// Open-ended: `person`, `system`, `container`, `process`, `task`, … or a plugin's own kind.
    std::string kind;
    /// Display name; the DSL defaults it to the id.
    std::string name;
    std::optional<ElementId> parent;
    Rare<GroupId> group;
    /// Short classifying lines beside the name: what the element is (`entity`) or is built with
    /// (`Postgres`), in the order written. The kind's notation draws them: `«entity, Java»` above a
    /// class's name, `[Container: React]` under a container's.
    std::vector<std::string> classifiers;
    Rare<std::string> description;
    Rare<std::string> shape;
    std::vector<std::string> tags;
    /// The lines of its compartments, each compartment once, in the order each was first written;
    /// a compartment has at least one line. The kind's order is the drawing's, not this one.
    std::vector<Compartment> compartments;
    /// The element whose edge this one sits on (`on ship`): a BPMN boundary event's activity.
    Rare<ElementId> on;
    /// The groups this element belongs to without being owned by them (`in finance europe`), in
    /// the order written: an activity partition, an interruptible region. Each is an element.
    std::vector<ElementId> member_of;
    /// The relationship this one is attached to instead (`on enrol`): a UML association class's
    /// association. Never set with `on`.
    Rare<RelationshipId> on_relationship { };
    /// The facts its kind declares that it states (`trigger timer`), in the order written.
    Facts facts;
    Properties properties;
    std::optional<Style> style;
    /// Set only in a resolved view, on an element of a kind the document declares: that kind, then
    /// the declared kinds it is a kind of. `kind` then holds the kind they come down to (built in
    /// or a library's), which says how the element is drawn. Never stored in a model.
    std::vector<std::string> declared_kinds;
    /// Set only in a resolved view, with `declared_kinds`: the compartments those kinds declare
    /// (declared_compartment_defs), when they give one a title, `keepEmpty` or the corner; empty
    /// when they only name them. The renderer lays them over the library kind's
    /// (drawn_compartments). Never stored in a model.
    SharedCompartments kind_compartments;
    /// Set only in a resolved view, on a c4 instance drawn as the element its `of` names
    /// (views_c4.cpp): the cascade styles it as that element, then its own blocks over it.
    InstanceOf instance;

    /// The file an `import` brought it from (its path as the host reads it), or nothing for one the
    /// document declares itself. The printer leaves such items out, and edits may not change them.
    Rare<std::string> imported_from { };
    /// The kind the element was declared with: the first declared kind, else `kind`.
    [[nodiscard]] const std::string& written_kind() const
    {
        return declared_kinds.empty() ? kind : declared_kinds.front();
    }

    bool operator==(const Element&) const = default;

    /// The lines of the element's compartment `compartment`, or nullptr when it has none.
    [[nodiscard]] const std::vector<std::string>* compartment_lines(
        std::string_view compartment) const;
    /// Adds a line to the element's compartment `compartment`, which comes last if it is new.
    void add_compartment_line(std::string_view compartment, std::string line);
    /// Sets the lines of the element's compartment `compartment`, keeping its place; no lines
    /// removes it.
    void set_compartment_lines(std::string_view compartment, std::vector<std::string> lines);
    /// Takes the compartments its declared kinds give it: puts its own in their order, any others
    /// after them as they were, and shares `set` when it says more than names.
    void take_compartments(const std::shared_ptr<const CompartmentSet>& set);
    /// Whether an element was written without a name of its own: none, or its id's last part, which
    /// is what an element written without one is named (src/model/src/views_c4.cpp).
    [[nodiscard]] bool written_without_name() const;
    /// Why its compartments cannot be stored: one whose name is not a compartment's, one with
    /// no lines, or one named twice. Adding and updating an element refuse with this message
    /// (src/model/src/operations.cpp).
    [[nodiscard]] std::optional<std::string> compartments_problem() const;
};

/// A c4 instance drawn as another element: its style is that element's (`of`, shared by its
/// instances), with the blocks for the instance as it was written over it from the kind step on,
/// `declared` (the look of the kinds declared on it) first. `written` holds what the cascade reads
/// of the instance: its id, kind, declared kinds and tags.
struct InstanceLook {
    Element written;
    std::shared_ptr<const Element> of;
    Style declared;
    bool operator==(const InstanceLook& other) const;
};

/// A relationship's end: an element, which may be a port (a child of kind `port`, drawn on its
/// owner's edge), or another relationship (a note anchored on a line). A relationship end has
/// its id in `relationship` and an empty `element`.
struct Endpoint {
    ElementId element;
    Rare<RelationshipId> relationship { };
    bool operator==(const Endpoint&) const = default;
};

/// How an end's element is part of the one at the other end: a UML association end's
/// aggregation, drawn as a diamond at the whole's end.
enum class Aggregation { None, Shared, Composite };

/// One end of a line, or neither.
enum class LineEnd { None, Source, Target };

/// What a relationship says about one of its ends (`source "order" multiplicity "1" composite`):
/// the facts UML gives an association end. Each is unsaid by default.
struct RelationshipEnd {
    /// The role the end's element plays (`source "order"`), drawn beside the end.
    Rare<std::string> role;
    /// How many there are at the end (`multiplicity "1..*"`), drawn beside it.
    Rare<std::string> multiplicity;
    /// `navigable` (true) draws an open arrowhead at the end, `not navigable` (false) a cross.
    std::optional<bool> navigable;
    /// `composite` or `shared`, on the whole's end, where the diamond is drawn.
    Aggregation aggregation = Aggregation::None;
    /// `owned`: the ownership dot at the end.
    bool owned = false;
    /// `qualifier "id: UUID"`, in the order written: the box drawn against the end's element.
    std::vector<std::string> qualifiers;

    /// Whether the end says nothing.
    [[nodiscard]] bool empty() const
    {
        return !role && !multiplicity && !navigable && aggregation == Aggregation::None && !owned
            && qualifiers.empty();
    }
    bool operator==(const RelationshipEnd&) const = default;

    /// This end's facts over a preset's: each fact this end says wins, the others come from
    /// `preset` (a kind's ends, such as `uml:composes`'s composite source).
    [[nodiscard]] RelationshipEnd over_preset(const RelationshipEnd& preset) const;
};

struct Relationship {
    RelationshipId id;
    Endpoint source;
    Endpoint target;
    std::optional<std::string> label;
    /// As an element's: drawn `[HTTPS]` under the label.
    std::vector<std::string> classifiers;
    /// What kind of relationship it is: `async` (`->>`), a declared kind (`-[inherits]->`) or a
    /// library's (`-[uml:inherits]->`). The kind brings its notation (see relationship_kind_style).
    std::optional<std::string> kind;
    bool bidirectional = false;
    std::vector<std::string> tags;
    /// What the line says about each end (`source "order" multiplicity "1" composite`, `target …`).
    RelationshipEnd source_end;
    RelationshipEnd target_end;
    /// The groups this line belongs to (`in byMedium`): a generalization set. Each is an element.
    std::vector<ElementId> member_of;
    /// The facts its kind declares that it states (`condition "approved"`), in the order written.
    Facts facts;
    Properties properties;
    std::optional<Style> style;
    /// Set on relationships a view lifted from hidden descendants, and on the numbered lines it
    /// draws from a scenario's messages; never stored in a model.
    bool implied = false;

    /// The file an `import` brought it from (its path as the host reads it), or nothing for one the
    /// document declares itself. The printer leaves such items out, and edits may not change them.
    Rare<std::string> imported_from { };
    bool operator==(const Relationship&) const = default;

    /// Whether this is one of the lines in the set or arc `group`: it is `in` it, and does not end
    /// on it.
    [[nodiscard]] bool line_in(std::string_view group) const;
};

/// A named boundary around elements that is not itself part of the model's hierarchy.
struct Group {
    GroupId id;
    std::string name;
    std::optional<GroupId> parent;
    /// The file an `import` brought it from (its path as the host reads it), or nothing for one the
    /// document declares itself. The printer leaves such items out, and edits may not change them.
    std::optional<std::string> imported_from { };
    bool operator==(const Group&) const = default;
};

enum class Direction { Right, Left, Down, Up };
/// Each Direction as the language and the JSON forms spell it, in the enum's order.
inline constexpr std::array<std::string_view, 4> kDirectionNames { "right", "left", "down", "up" };
/// The word for a direction in the language, such as `right`.
[[nodiscard]] constexpr std::string_view direction_name(Direction d)
{
    return kDirectionNames[static_cast<std::size_t>(d)];
}
/// The direction a word names; nothing for another word.
[[nodiscard]] constexpr std::optional<Direction> direction_named(std::string_view word)
{
    for (std::size_t i = 0; i < kDirectionNames.size(); ++i) {
        if (kDirectionNames[i] == word) {
            return static_cast<Direction>(i);
        }
    }
    return std::nullopt;
}

/// Layout algorithms with an engine of their own, in the order docs and completion list them.
/// Any other name runs `layered`; the DSL warns about it.
inline constexpr std::string_view kLayoutAlgorithms[]
    = { "layered", "tree", "grid", "radial", "force", "fixed", "sequence" };

/// Whether `name` is one of `kLayoutAlgorithms`.
inline bool is_layout_algorithm(std::string_view name)
{
    for (std::string_view a : kLayoutAlgorithms) {
        if (a == name) {
            return true;
        }
    }
    return false;
}

/// Whether the layout `name` runs is the layered one (an unknown name runs it too): the only one
/// with layers to put an element first or last in, or a container to flow its own way.
inline bool runs_layered(std::string_view name)
{
    return !is_layout_algorithm(name) || name == "layered";
}

/// Whether the layout `name` has no direction at all (`radial`, `force`).
inline bool is_flowless_layout(std::string_view name)
{
    return name == "radial" || name == "force";
}

struct LayoutOptions {
    /// Layout algorithm: one of `kLayoutAlgorithms`.
    std::string algorithm = "layered";
    Direction direction = Direction::Down;
    /// Minimum spacing between nodes, in px.
    std::optional<double> spacing { };
    bool operator==(const LayoutOptions&) const = default;
};

// ── Layout hints ──────────────────────────────────────────────────────────────────────────────

enum class Placement { Below, Above, LeftOf, RightOf };
/// The line an `align` puts its elements on: a row, a column, or `Across` the flow of the level
/// they sit in (`align a b c`, no axis), which in a layered view is one layer whichever way it
/// flows.
enum class Axis { Horizontal, Vertical, Across };
/// The end of the flow `pin … first` or `pin … last` puts elements at.
enum class FlowEnd { First, Last };

/// `pin a below b`
struct PinHint {
    ElementId element;
    Placement placement = Placement::Below;
    ElementId reference;
    bool operator==(const PinHint&) const = default;
};

/// `*` selects every element in the view's scope. `kind:K`, `tag:T` and `kind:K tag:T` select the
/// elements of that scope with the kind, the tag or both (`include container tag "legacy"`; see
/// KindSelector). Anything else is an element id.
using Selector = std::string;

/// `pin a b first` or `pin a b last`: the elements in the first or the last layer of the level they
/// sit in (a layered view's container, or its top level). Others may share that layer.
struct PinEndHint {
    /// Element ids, or kind and tag selectors (KindSelector::text), as in an AlignHint.
    std::vector<Selector> elements;
    FlowEnd end = FlowEnd::First;
    bool operator==(const PinEndHint&) const = default;
};

/// `pin a at x, y [size w, h]`: the top-left corner of its unturned box, from the corner of the box
/// drawn round it, or from the view's (the layout says which: Geometry::pin_frames).
struct PinAtHint {
    ElementId element;
    double x = 0;
    double y = 0;
    std::optional<double> width;
    std::optional<double> height;
    bool operator==(const PinAtHint&) const = default;
};

/// A fixed route for a relationship: bend points, and where it leaves and enters (0..1 of the box).
struct RouteHint {
    RelationshipId relationship;
    std::vector<Point> points;
    std::optional<Point> exit;
    std::optional<Point> entry;
    bool operator==(const RouteHint&) const = default;
};

struct AlignHint {
    /// Element ids, or kind and tag selectors (KindSelector::text) that pick among what the view
    /// draws; resolve_view gives them as the ids they pick (ViewResolver::named_hint).
    std::vector<Selector> elements;
    Axis axis = Axis::Horizontal;
    bool operator==(const AlignHint&) const = default;
};

struct OrderHint {
    std::vector<ElementId> elements;
    bool operator==(const OrderHint&) const = default;
};

/// `size a 160, 80`: the element's box in this view. Every layout honours it: auto layouts arrange
/// the view around it, and in a fixed view it is the size of a `pin … at` without one.
struct SizeHint {
    ElementId element;
    double width = 0;
    double height = 0;
    bool operator==(const SizeHint&) const = default;
};

/// `rotate a 30`: the element is drawn turned by this many degrees, clockwise, about its centre.
/// Auto layouts make room for the turned shape; lines meet its turned outline.
struct RotateHint {
    ElementId element;
    double degrees = 0;
    bool operator==(const RotateHint&) const = default;
};

/// `connector "A" a -> b`: the view draws the line as connectors labelled `A` rather than as one
/// line. With both ends in the view, a pair: a short line from the source into a circle, and one
/// from a second circle into the target. With one end left out of the view, an off-page connector
/// at the end the view shows. The model keeps the line as it is.
struct ConnectorHint {
    RelationshipId relationship;
    std::string label;
    bool operator==(const ConnectorHint&) const = default;
};

/// `layout of api direction right`: the container's children flow this way, rather than the way
/// the level the container sits in flows. Only the `layered` layout reads it.
struct DirectionHint {
    ElementId element;
    Direction direction = Direction::Down;
    bool operator==(const DirectionHint&) const = default;
};

using LayoutHint = std::variant<PinHint, PinAtHint, RouteHint, AlignHint, OrderHint, SizeHint,
    RotateHint, ConnectorHint, DirectionHint, PinEndHint>;

/// The line a hint names: a route's or a connector's; null for the hints that name elements.
[[nodiscard]] inline const RelationshipId* hint_line(const LayoutHint& hint)
{
    if (const auto* r = std::get_if<RouteHint>(&hint)) {
        return &r->relationship;
    }
    if (const auto* c = std::get_if<ConnectorHint>(&hint)) {
        return &c->relationship;
    }
    return nullptr;
}
/// The line a `route` or `connector` hint is about, to rename it, or nullptr for other hints.
[[nodiscard]] inline RelationshipId* hint_line(LayoutHint& hint)
{
    if (auto* r = std::get_if<RouteHint>(&hint)) {
        return &r->relationship;
    }
    if (auto* c = std::get_if<ConnectorHint>(&hint)) {
        return &c->relationship;
    }
    return nullptr;
}

// ── Scenarios ─────────────────────────────────────────────────────────────────────────────────

enum class MessageStyle { Sync, Async, Reply };
/// Each MessageStyle as the JSON forms spell it, in the enum's order.
inline constexpr std::array<std::string_view, 3> kMessageStyleNames { "sync", "async", "reply" };
static_assert(kMessageStyleNames.size() == static_cast<std::size_t>(MessageStyle::Reply) + 1);
/// UML's interaction operators, in the order of the spec's table: `alt`, `opt`, `loop`, `par`,
/// `critical`, `break`, `group` (DiaDraw's frame with no operator), then `seq`, `strict`, `neg`,
/// `assert`, `ignore` and `consider`.
enum class FrameKind {
    Alt,
    Opt,
    Loop,
    Par,
    Critical,
    Break,
    Group,
    Seq,
    Strict,
    Neg,
    Assert,
    Ignore,
    Consider
};
/// Each FrameKind's operator as the language writes it, in the enum's order.
inline constexpr std::array<std::string_view, 13> kFrameKindNames { "alt", "opt", "loop", "par",
    "critical", "break", "group", "seq", "strict", "neg", "assert", "ignore", "consider" };
static_assert(kFrameKindNames.size() == static_cast<std::size_t>(FrameKind::Consider) + 1);
/// The word for a kind of frame in the language, such as `alt`.
[[nodiscard]] constexpr std::string_view frame_kind_name(FrameKind k)
{
    return kFrameKindNames[static_cast<std::size_t>(k)];
}
/// Whether `word` is a frame's operator.
[[nodiscard]] constexpr bool is_frame_kind_name(std::string_view word)
{
    for (auto name : kFrameKindNames) {
        if (name == word) {
            return true;
        }
    }
    return false;
}
enum class NotePosition { Over, Left, Right };

/// Where a message starts or ends, when not on a participant's lifeline.
enum class MessageEnd {
    Lifeline, ///< the participant `from` or `to` names
    Lost, ///< `web -> lost "ping"`: it never arrives (drawn to a dot)
    Found, ///< `found -> web "tick"`: its sender is unknown (drawn from a dot)
    Gate, ///< `[ -> web "call"`, `web -> ] "reply"`: from or to outside the scenario
};
/// Each MessageEnd as the JSON forms spell it, in the enum's order.
inline constexpr std::array<std::string_view, 4> kMessageEndNames { "lifeline", "lost", "found",
    "gate" };
static_assert(kMessageEndNames.size() == static_cast<std::size_t>(MessageEnd::Gate) + 1);

struct SequenceMessage {
    /// The participants it goes between; empty for an end that is not a lifeline (`from_end`).
    ElementId from;
    ElementId to;
    std::optional<std::string> label = std::nullopt;
    MessageStyle style = MessageStyle::Sync;
    MessageEnd from_end = MessageEnd::Lifeline;
    MessageEnd to_end = MessageEnd::Lifeline;
    /// `web -> new session "open"`: the message creates its target, whose lifeline starts there.
    bool create = false;
    /// `sent = user -> web "Log in"`: a name for the message, unique in its scenario, that time and
    /// duration constraints and general orderings name.
    std::optional<std::string> name = std::nullopt;
    bool operator==(const SequenceMessage&) const = default;
};

/// `destroy session`: the participant's lifeline ends here, with a cross.
struct SequenceDestroy {
    ElementId element;
    bool operator==(const SequenceDestroy&) const = default;
};

/// `continuation "Logged in" over user web`: a label that ties this point to another fragment.
struct SequenceContinuation {
    std::vector<ElementId> over;
    std::string label;
    bool operator==(const SequenceContinuation&) const = default;
};

/// `invariant "{balance >= 0}" over web`: a state invariant on one lifeline.
struct SequenceInvariant {
    ElementId element;
    std::string text;
    bool operator==(const SequenceInvariant&) const = default;
};

/// `time "{t..t+3}" at sent`: a time constraint on when a named message is sent.
struct SequenceTime {
    std::string text;
    std::string message;
    bool operator==(const SequenceTime&) const = default;
};

/// `duration "{0..13}" from sent to got`: a duration constraint between two named messages.
struct SequenceDuration {
    std::string text;
    std::string from;
    std::string to;
    bool operator==(const SequenceDuration&) const = default;
};

/// `sent before got`: a general ordering, one named message before another.
struct SequenceOrder {
    std::string before;
    std::string after;
    bool operator==(const SequenceOrder&) const = default;
};

/// `activate x` (activate = true) or `deactivate x`.
struct SequenceActivation {
    bool activate = true;
    ElementId element;
    bool operator==(const SequenceActivation&) const = default;
};

struct SequenceNote {
    NotePosition position = NotePosition::Over;
    std::vector<ElementId> over;
    std::string text;
    bool operator==(const SequenceNote&) const = default;
};

struct SequenceDivider {
    std::optional<std::string> label;
    bool operator==(const SequenceDivider&) const = default;
};

struct SequenceDelay {
    std::optional<std::string> label;
    bool operator==(const SequenceDelay&) const = default;
};

struct SequenceRef {
    std::vector<ElementId> over;
    std::string label;
    bool operator==(const SequenceRef&) const = default;
};

struct SequenceItem;

struct FrameSection {
    std::optional<std::string> label;
    std::vector<SequenceItem> items;
    bool operator==(const FrameSection&) const;
};

struct SequenceFrame {
    FrameKind frame = FrameKind::Group;
    std::vector<FrameSection> sections;
    bool operator==(const SequenceFrame&) const = default;
};

/// `coregion over web { … }`: steps on one lifeline that may happen in any order.
struct SequenceCoregion {
    ElementId element;
    std::vector<SequenceItem> items;
    bool operator==(const SequenceCoregion&) const;
};

/// One step of a scenario, in order from top to bottom.
struct SequenceItem
    : std::variant<SequenceMessage, SequenceActivation, SequenceNote, SequenceDivider,
          SequenceDelay, SequenceRef, SequenceFrame, SequenceDestroy, SequenceCoregion,
          SequenceContinuation, SequenceInvariant, SequenceTime, SequenceDuration, SequenceOrder> {
    using variant::variant;
    /// Compares the steps the two hold.
    bool operator==(const SequenceItem& o) const
    {
        return static_cast<const variant&>(*this) == static_cast<const variant&>(o);
    }
};

/// The same label and the same items.
inline bool FrameSection::operator==(const FrameSection& o) const
{
    return label == o.label && items == o.items;
}

/// The same element and the same items.
inline bool SequenceCoregion::operator==(const SequenceCoregion& o) const
{
    return element == o.element && items == o.items;
}

/// `login = scenario "Log in" { … }` in the model: the steps of one interaction, from top to
/// bottom. A view `of` it draws them as a sequence diagram (with a box layout, as numbered lines
/// between boxes), and one no view draws gets a view of its own (with_default_view). Its id is in
/// the elements' namespace: no element may have it.
struct Scenario {
    ElementId id;
    std::string name;
    std::vector<SequenceItem> steps { };
    /// The file an `import` brought it from (its path as the host reads it), or nothing for one the
    /// document declares itself. The printer leaves such items out, and edits may not change them.
    std::optional<std::string> imported_from { };
    bool operator==(const Scenario&) const = default;
};

// ── Decorations ───────────────────────────────────────────────────────────────────────────────

enum class DecorationKind { Note, Text, Box, Legend, Arrow };

/// The word that writes a decoration of this kind: `note`, `text`, `box`, `legend`; an arrow's,
/// `arrow`, names its kind in JSON (no word writes one in the text: `memo -> db`).
[[nodiscard]] constexpr std::string_view decoration_word(DecorationKind kind)
{
    switch (kind) {
    case DecorationKind::Note:
        return "note";
    case DecorationKind::Text:
        return "text";
    case DecorationKind::Box:
        return "box";
    case DecorationKind::Legend:
        return "legend";
    case DecorationKind::Arrow:
        return "arrow";
    }
    return "note";
}

/// One end of an arrow between decorations: a decoration of the same view, by its name, or an
/// element, by its id. The two share the view's namespace, so the text writes either as a name.
struct DecorationEnd {
    std::string id;
    /// `id` is a decoration's name in the view, not an element's id.
    bool decoration = false;
    bool operator==(const DecorationEnd&) const = default;
};

/// A view-level item that is not part of the model: a sticky note, a free text label, a box or a
/// legend. It lives in one view only and is placed after the layout, next to what it annotates.
///
/// `note "text" right of web size 200, 80`, `text "Checkout" at 0, -40`, `box "PCI zone" around web
/// db`, `legend below db`. A legend has no text: it lists what its view draws (render's
/// legend.cpp). `memo -> db` in a view is a line between two of them, or between one and an
/// element: it has no text and no anchor, only its two ends. Every member defaulted, so `{kind,
/// name, text}` names only what it sets without a missing-initializer warning.
struct Decoration {
    DecorationKind kind = DecorationKind::Note;
    /// `note memo "…"`: an optional name, unique in the view, so edits and hosts can address it.
    std::optional<std::string> name { };
    std::optional<std::string> text { };
    /// `below|above|left of|right of <reference>`: placed beside an element of the view.
    std::optional<Placement> placement { };
    std::optional<ElementId> reference { };
    /// `box around a b …`: drawn around the boxes of these elements.
    std::vector<ElementId> around { };
    /// `at x, y`: an absolute position, in diagram coordinates.
    std::optional<Point> at { };
    /// `size w, h`: as large as this, both or neither, wherever it is placed. A box `at` a point
    /// has one, a box `around` elements and an arrow none.
    std::optional<double> width { };
    std::optional<double> height { };
    std::optional<Style> style { };
    /// `memo -> db`: where an arrow starts and where it ends, at least one a decoration.
    std::optional<DecorationEnd> from { };
    std::optional<DecorationEnd> to { };

    bool operator==(const Decoration&) const = default;
};

// ── Views and the model ───────────────────────────────────────────────────────────────────────

/// A selector that picks elements by kind, tag or both, as style blocks do.
struct KindSelector {
    std::optional<std::string> kind;
    std::optional<std::string> tag;
    bool operator==(const KindSelector&) const = default;

    /// The selector string for this (`kind:container tag:legacy`).
    [[nodiscard]] Selector text() const;
    /// Whether `e` has this kind and tag (each when it is given). A kind picks the elements of
    /// every kind built on it: `lineage` is the element's (kind_lineage), and empty stands for its
    /// written kind alone.
    [[nodiscard]] bool matches(const Element& e, std::span<const std::string> lineage = { }) const;
};
/// The kind and tag a selector string picks by; nullopt for `*` and element ids.
std::optional<KindSelector> parse_kind_selector(std::string_view selector);

struct View {
    ViewId id;
    /// Diagram type, such as `flowchart` or `component`.
    std::optional<std::string> type;
    /// Element whose children the view shows; none for a view of the whole model.
    std::optional<ElementId> scope;
    std::vector<Selector> include { "*" };
    std::vector<Selector> exclude;
    LayoutOptions layout;
    std::vector<LayoutHint> hints;
    /// `view … of login`: the scenario the view draws, as a sequence diagram or on the boxes. It
    /// shows the elements `include` picks, or, with `include` empty, every element its steps name;
    /// `order` hints set the order of the lifelines.
    std::optional<ElementId> scenario;
    /// Number the messages of a scenario's view.
    std::optional<bool> autonumber;
    /// `theme dark` in the view: overrides the document's theme for this view.
    std::optional<std::string> theme;
    /// `notation er:chen`: draws the kinds of that notation's library the way the notation says
    /// (`alias:name`, a notation the library declares); absent for the library's own drawing.
    std::optional<std::string> notation;
    /// Notes, free text and boxes drawn on this view only, in source order.
    std::vector<Decoration> decorations;

    /// The scope a name written in the view resolves from: its `of` element, or the top level
    /// (empty) for a view of everything or of a scenario.
    [[nodiscard]] std::string_view names_from() const
    {
        return scope && !scenario ? std::string_view(*scope) : std::string_view();
    }

    /// The algorithm of a view with no `layout`, or with one that names none: `sequence` for a
    /// scenario's view, `layered` for the rest.
    [[nodiscard]] std::string_view default_algorithm() const
    {
        return scenario ? "sequence" : "layered";
    }

    bool operator==(const View&) const = default;
};

/// The indices of `view`'s decorations that go with what goes, in view order: each one
/// `goes(index, decoration)` picks, and each arrow that ends at one of those (by its name) or at an
/// element `element_goes(id)` holds for. The model's operations, the text patcher and the editor
/// all remove decorations by this one rule, so the text and the model stay in step.
[[nodiscard]] std::vector<std::size_t> decorations_going(const View& view,
    const std::function<bool(std::size_t, const Decoration&)>& goes,
    const std::function<bool(std::string_view)>& element_goes);

/// `import "aws-icons" as aws`: a shape library the document uses.
struct LibraryUse {
    std::string name;
    /// A semver range, `*` when the spec has none.
    std::string range = "*";
    std::string alias;
    /// The file an `import` brought it from (its path as the host reads it), or nothing for one the
    /// document declares itself. The printer leaves such items out, and edits may not change them.
    std::optional<std::string> imported_from { };
    bool operator==(const LibraryUse&) const = default;

    /// `name@range`, or just `name` for `*`.
    [[nodiscard]] std::string spec() const;
};

/// `alias:id` as its library names it, whatever alias the document gives the library: `uml:class`
/// for `u:class` after `import "uml" as u`. Other names come back as they are. The name is the one
/// the `import` gives, which is the manifest's `name` (KindArt::notation's) for registry and
/// built-in libraries; the exporters only look for built-in ones.
std::string library_named(const std::optional<std::vector<LibraryUse>>& uses, std::string_view ref);

/// The id after `library:` in a library's name (`lambda` for `aws:lambda` and `aws`), or empty
/// when the name is not that library's. The result views `named`, so `named` must outlive it.
[[nodiscard]] inline std::string_view library_local(
    std::string_view named, std::string_view library)
{
    return named.size() > library.size() && named.starts_with(library)
            && named[library.size()] == ':'
        ? named.substr(library.size() + 1)
        : std::string_view();
}

/// What a `style` block applies to.
enum class StyleTarget { Elements, Relationships };

/// A `style` block: a look shared by every element of a kind, every item with a tag, or every
/// relationship, or the look of one element. Inline `style "…"` on an item overrides it.
struct StyleRule {
    StyleTarget target = StyleTarget::Elements;
    /// For elements: an element kind (`style container { … }`), an element's id (`style shop.db
    /// { … }`), which picks that element as `include` does, or a line's name (`style pay { … }`),
    /// which picks that relationship; none for `*`. For relationships: a relationship kind
    /// (`style relationship uml:inherits { … }`), or none for every relationship.
    std::optional<std::string> kind;
    /// Only items with this tag (`style tag "external" { … }`).
    std::optional<std::string> tag;
    /// The look, by key (fill, stroke, …).
    Style style;

    /// The file an `import` brought it from (its path as the host reads it), or nothing for one the
    /// document declares itself. The printer leaves such items out, and edits may not change them.
    std::optional<std::string> imported_from { };
    bool operator==(const StyleRule&) const = default;

    /// Whether the rule's `kind` may be an element's id or a line's name, which follow renames: a
    /// rule for elements that names something. `style relationship <kind>` names a kind only.
    [[nodiscard]] bool names_by_id() const;
    /// Whether a style rule applies to an element or a relationship. A rule for a kind applies to
    /// the items of every kind built on it: `lineage` is the item's kind_lineage, and empty stands
    /// for its written kind alone.
    [[nodiscard]] bool applies_to(
        const Element& element, std::span<const std::string> lineage = { }) const;
    /// The same for a line. A rule for lines without a kind is for each that has its tag, if any.
    [[nodiscard]] bool applies_to(
        const Relationship& relationship, std::span<const std::string> lineage = { }) const;
    /// Why a `style` block cannot be added as it is (a relationship block naming a kind, a kind or
    /// a key that is not a name, an empty tag), or nothing; adding or updating one checks this
    /// (src/model/src/operations.cpp).
    [[nodiscard]] std::optional<Error> problem() const;
};

inline bool StyleRule::names_by_id() const
{
    return target == StyleTarget::Elements && kind.has_value();
}

/// `theme brand extends dark { … }`: a named set of colours a document declares (or a library
/// ships), drawn by picking it with `theme brand`.
struct ThemeDef {
    std::string name;
    /// The theme it starts from: a built-in, another declared theme or `alias:name`; `default`
    /// when absent.
    std::optional<std::string> base;
    /// Theme-wide keys: `background`, `fontFamily`, `boundary`, … (see
    /// docs/dsl/styles-and-themes.md).
    Style values { };
    /// Its style rules, in order (`style person { fill … }`, `style relationship { stroke … }`):
    /// the lowest layer of a drawing's look. A rule names `*`, a kind, `relationship` with or
    /// without a kind, a tag, or a kind and a tag, never an element's id, and sets no `shape`.
    std::vector<StyleRule> rules { };

    /// The file an `import` brought it from (its path as the host reads it), or nothing for one the
    /// document declares itself. The printer leaves such items out, and edits may not change them.
    std::optional<std::string> imported_from { };
    bool operator==(const ThemeDef&) const = default;
};

/// `kind state = process { shape rounded }`: an element kind a document declares. Its elements
/// are drawn as its base is, with its shape and style over the base's. `kind weak = relationship
/// { dashed true }` declares a relationship kind, and so does a kind of one (`kind ping = async`).
struct KindDef {
    std::string name;
    /// The kind it is a kind of: built in, a library's (`alias:kind`), another declared kind, or
    /// `relationship` for a relationship kind of its own.
    std::optional<std::string> base;
    /// What its elements draw as when they set no `shape`: a base shape or `alias:shape`.
    std::optional<std::string> shape;
    /// Its look: style keys, drawn over the theme and under the document's style blocks.
    Style style;
    /// The compartments its elements draw, in order (`compartment risk`), after its base's; one its
    /// base has keeps its place there and changes the options it gives.
    std::vector<CompartmentDef> compartments { };

    /// The file an `import` brought it from (its path as the host reads it), or nothing for one the
    /// document declares itself. The printer leaves such items out, and edits may not change them.
    std::optional<std::string> imported_from { };
    bool operator==(const KindDef&) const = default;
};

/// The element the lines in a category set (an element of the base shape `category`) have in
/// common: their target (a specialization's supertype) or their source (a union's subtype).
struct SharedEnd {
    ElementId element;
    bool target = true; ///< whether it is the lines' target
};
/// The end most of `lines` share, a target before a source when as many share each, the first
/// written before a later one; nothing for no lines. Lines that do not end on it are drawn on
/// their own.
[[nodiscard]] std::optional<SharedEnd> shared_end(const std::vector<const Relationship*>& lines);
/// The element every one of `lines` ends on (an exclusive arc's), the first line's source before
/// its target; nothing for no lines or when they have none in common.
[[nodiscard]] const ElementId* common_end(const std::vector<const Relationship*>& lines);

/// `[A-Za-z_][A-Za-z0-9_]*`: one name, as an element's or a view's is written.
bool is_name(std::string_view s);
/// `name` or `a.b.c`: names joined by dots, as an element's id or a scenario's is written.
bool is_dotted_name(std::string_view s);
/// Whether `name` is a clause keyword of a declaration (`on`, `tag`, `classifier`, …) or a word
/// kept back for one: the parser reads it as that clause, so no fact may be called so.
bool is_clause_keyword(std::string_view name);

/// The declared kind of that name, or nullptr.
const KindDef* find_kind(const std::vector<KindDef>& kinds, std::string_view name);
/// The look of an element's declared kinds (Element::declared_kinds): each kind's style over its
/// base's.
[[nodiscard]] Style declared_kind_style(
    const std::vector<KindDef>& kinds, std::span<const std::string> declared);

/// The kinds a document declares by name, the first of a name. Points into `kinds`.
using KindIndex = std::unordered_map<std::string_view, const KindDef*>;
[[nodiscard]] KindIndex index_kinds(const std::vector<KindDef>& kinds);

/// The compartments the declared kind `kind` and the declared kinds it is built on add, the
/// furthest base's first, each once with what the nearest kind says of it. Empty for a kind the
/// document does not declare.
[[nodiscard]] std::vector<CompartmentDef> declared_compartment_defs(
    const std::vector<KindDef>& kinds, std::string_view kind);
[[nodiscard]] std::vector<CompartmentDef> declared_compartment_defs(
    const KindIndex& kinds, std::string_view kind);
/// Their names alone.
[[nodiscard]] std::vector<std::string> declared_compartments(
    const std::vector<KindDef>& kinds, std::string_view kind);

/// An element as its declared kind draws it: `declared_kinds` lists the kind and the declared
/// kinds it comes from, `kind` becomes the built-in or library kind at the end of that chain (if
/// any), and an element without a `shape` takes the nearest one the chain declares. Its
/// compartments are left to resolve_view (Element::take_compartments). Elements of other kinds
/// stay as they are. A cycle of bases stops at the first repeat.
void apply_declared_kind(const std::vector<KindDef>& kinds, Element& element);

/// What the libraries say about their kinds, for the model: the kind each is built on, whether it
/// is closed, and whether its elements can contain others.
///
/// Called, it gives the kind a library's kind is built on: `bpmn:task` for the shape
/// `bpmn:user_task`, which names the kind it draws. Nothing for a kind built on none, or one the
/// libraries do not have. A function alone converts to one that knows only the bases.
struct KindBaseResolver {
    using Base = std::function<std::optional<std::string>(const std::string&)>;
    using Closed = std::function<bool(const std::string&)>;
    using CanContain = std::function<std::optional<bool>(const std::string&)>;

    KindBaseResolver() = default;
    /// A resolver that only knows what each kind is built on.
    template <class F>
        requires(!std::same_as<std::remove_cvref_t<F>, KindBaseResolver>
            && std::is_constructible_v<Base, F>)
    KindBaseResolver(F&& base_in) // NOLINT(google-explicit-constructor): a function is a resolver
        : base(std::forward<F>(base_in))
    {
    }
    /// A resolver that also knows which kinds are closed and what may be put into what.
    KindBaseResolver(Base base_in, Closed closed_in, CanContain can_contain_in = { })
        : base(std::move(base_in))
        , closed(std::move(closed_in))
        , can_contain(std::move(can_contain_in))
    {
    }

    /// The kind that `kind` is built on, or nothing for one it does not know.
    [[nodiscard]] std::optional<std::string> operator()(const std::string& kind) const
    {
        return base ? base(kind) : std::nullopt;
    }
    /// Whether it knows anything at all.
    [[nodiscard]] explicit operator bool() const
    {
        return static_cast<bool>(base) || static_cast<bool>(closed)
            || static_cast<bool>(can_contain);
    }
    /// Whether the library kind `kind` is closed (its manifest's `closed`): its children are its
    /// definition, which a view shows only when it is the view's scope or names them.
    [[nodiscard]] bool is_closed(const std::string& kind) const { return closed && closed(kind); }

    Base base;
    Closed closed;
    /// What the library kind itself says of its `canContain`: nothing for one that leaves it to
    /// the kind it is built on (can_contain asks the whole lineage).
    CanContain can_contain;
};

/// What `first` says of a kind, or what `then` does where it says nothing: the libraries a host
/// read, then the built-in ones. A kind is closed when either says so.
[[nodiscard]] KindBaseResolver first_of(KindBaseResolver first, KindBaseResolver then);

/// `kind` and every kind it is built on, nearest first: `store`, `container` for `kind store =
/// container`, and `bpmn:user_task`, `bpmn:task` through the library. A declared relationship
/// kind comes down to `async` or to its library's kind; `relationship`, the base every line has,
/// is left out. A selector word that names a kind picks the items of every kind whose lineage
/// holds it. Stops at a repeat, so a cycle of bases ends.
std::vector<std::string> kind_lineage(const std::vector<KindDef>& kinds, std::string_view kind,
    const KindBaseResolver& library = { });

/// The base a relationship kind of its own declares: `kind weak = relationship { … }`.
inline constexpr std::string_view kRelationshipBase = "relationship";
/// The word that starts a tag in a selector (`style tag "x"`), so nothing may be called it.
inline constexpr std::string_view kTagKeyword = "tag";
/// The built-in relationship kind: an asynchronous flow, written `->>`, drawn dashed.
inline constexpr std::string_view kAsyncKind = "async";

/// Whether `name` is a relationship kind the document knows: `async`, or a declared kind whose
/// bases come down to `relationship` or `async`. A library's kind (`uml:inherits`) is the
/// host's to check, so false here; so is a declared kind of one (`kind mine = uml:inherits`).
bool is_relationship_kind(const std::vector<KindDef>& kinds, std::string_view name);
bool is_relationship_kind(const KindIndex& kinds, std::string_view name);

/// The kind an element or relationship kind comes down to through the declared kinds' bases: the
/// first that the document does not declare (`uml:object` for `kind instance = uml:object`), the
/// last declared one when it is built on nothing, or the kind itself when its bases are a cycle.
std::string kind_root(const std::vector<KindDef>& kinds, std::string_view kind);

/// The kind a relationship kind comes down to through the declared kinds: `uml:inherits` for
/// `kind mine = uml:inherits`, `async`, `relationship`, or the kind itself when it is not declared.
std::string relationship_kind_root(const std::vector<KindDef>& kinds, std::string_view kind);

/// What an element of a declared kind takes from it and the declared kinds it is built on.
struct DeclaredKind {
    std::vector<std::string> kinds; ///< the kind and those it comes from (Element::declared_kinds)
    /// The built-in or library kind at the end of them, if any.
    std::optional<std::string> kind;
    std::optional<std::string> shape; ///< the nearest one they declare
};
/// What an element of `kind` takes from it; nothing for a kind the document does not declare.
[[nodiscard]] std::optional<DeclaredKind> declared_kind(
    const std::vector<KindDef>& kinds, std::string_view kind);
/// Puts it on an element of that kind, whatever declared kinds the element has already.
void apply_declared_kind(DeclaredKind declared, Element& element);

/// What a document's kinds are and are built on, each kind worked out the first time it is asked
/// about and kept: for code that asks about many elements. The functions above and below that take
/// the kinds as a list answer the same for one kind. Holds a reference to `kinds`, which must
/// outlive it and stay as they are. Not for use from two threads at once.
class KindTable {
public:
    /// The kinds of `kinds`, on those `library` knows.
    explicit KindTable(const std::vector<KindDef>& kinds, KindBaseResolver library = { });
    explicit KindTable(std::vector<KindDef>&&, KindBaseResolver = { }) = delete; // it would dangle

    /// The kinds it was made from.
    [[nodiscard]] const std::vector<KindDef>& kinds() const { return *kinds_; }
    /// What it knows of library kinds.
    [[nodiscard]] const KindBaseResolver& library() const { return library_; }
    /// The kind and every kind it is built on (kind_lineage). Stays where it is.
    [[nodiscard]] const std::vector<std::string>& lineage(std::string_view kind) const;
    /// Whether an element of the kind is a port (is_port_kind).
    [[nodiscard]] bool is_port(std::string_view kind) const;
    /// Whether an element of the kind can contain others (can_contain).
    [[nodiscard]] bool can_contain(std::string_view kind) const;
    /// Whether the kind, or one it is built on, is a closed kind of the library
    /// (KindBaseResolver::is_closed).
    [[nodiscard]] bool is_closed(std::string_view kind) const;
    /// What an element of the kind takes from it; nullptr when the document does not declare it.
    /// Stays where it is.
    [[nodiscard]] const DeclaredKind* declared(std::string_view kind) const;
    /// The compartments it and the declared kinds it is built on add (declared_compartment_defs),
    /// one set for every element of the kind. Null when the document declares no kinds.
    [[nodiscard]] std::shared_ptr<const CompartmentSet> compartments(std::string_view kind) const;

private:
    /// What is known of one kind; what is empty is not worked out yet. The lineage is kept only
    /// for a kind it was asked of, since those of a long chain of kinds add up.
    struct Entry {
        std::optional<bool> port;
        std::optional<bool> can_contain;
        std::optional<bool> closed;
        std::optional<std::vector<std::string>> lineage;
        std::optional<std::shared_ptr<const DeclaredKind>> declared; ///< null when not declared
        std::shared_ptr<const CompartmentSet> compartments;
    };
    /// What is known of `kind`, with the index made.
    Entry& entry(std::string_view kind) const;

    const std::vector<KindDef>* kinds_;
    KindBaseResolver library_;
    mutable std::optional<KindIndex> index_; // made with the first entry
    mutable std::unordered_map<std::string, Entry, StringHash, std::equal_to<>> entries_;
};

/// A library's relationship kinds by `alias:name`: the style its notation draws with.
using RelationshipKindResolver = std::function<std::optional<Style>(const std::string&)>;

/// A library's relationship kinds by `alias:name`: the ends the kind presets, source then target
/// (`uml:composes` is `uml:associates` with a composite source).
using RelationshipEndsResolver
    = std::function<std::optional<std::pair<RelationshipEnd, RelationshipEnd>>(const std::string&)>;

/// Sets the arrowheads the ends' facts draw on `look`, the look a relationship's kind gives it,
/// before its style rules apply over it: a diamond for an aggregation (filled when composite),
/// an open arrowhead or a cross for navigability. A style key that names the line still wins.
void put_end_arrows(Style& look, const RelationshipEnd& source, const RelationshipEnd& target);

/// Whether the arrow a style names at one end of a line (`endArrow` with `endFill`, or the start's)
/// is an arrowhead, which says which way the line goes: classic, open or a filled block, thin or
/// not. A hollow block (UML's triangle), a diamond, a crow's foot or a bar is a mark of its own.
[[nodiscard]] bool is_arrowhead(std::string_view arrow, std::optional<std::string_view> fill);

/// The ends a kind presets, through the declared kinds to a library's kind; none when it presets
/// none. The same for every line of the kind, so a caller drawing many lines can keep it.
std::optional<std::pair<RelationshipEnd, RelationshipEnd>> kind_ends(
    const std::vector<KindDef>& kinds, std::string_view kind,
    const RelationshipEndsResolver& library);
/// What a library's relationship kind draws from what a line says, besides its style: the
/// arrowhead each end's multiplicity draws (`"1..*"` → `ERoneToMany`, crow's foot), in place of
/// the multiplicity as text, and the look a fact gives the line when it holds (`identifying` draws
/// it solid).
struct LineNotation {
    /// The arrowhead each end's multiplicity draws (`endArrows`), at both ends.
    StringMap end_arrows;
    /// The same at the source end only, over `end_arrows` (`sourceArrows`): IDEF1X's parent end.
    StringMap source_arrows;
    /// Text written in place of an end's multiplicity (`{ "text": "P" }` in `endArrows`, or in
    /// `sourceArrows` for the source end): IDEF1X's P and Z, Chen's N. Empty writes nothing.
    StringMap end_texts;
    StringMap source_texts;
    /// Multiplicities whose arrowhead is drawn hollow (`{ "arrow": "diamond", "fill": false }`).
    std::vector<std::string> hollow_ends;
    std::vector<std::string> hollow_sources;
    std::vector<std::pair<std::string, Style>> fact_styles;
    /// The end that counts the relationship an entity takes part in (`participationEnd`,
    /// er:participates' relationship end): Chen's notation writes its multiplicity as a (min,max)
    /// pair, and a double line draws its lower bound of 1 or more.
    LineEnd participation_end = LineEnd::None;
    /// Draws the participation end as Chen does (`participation: true` in a drawing): a double
    /// line for `1..*`, nothing for `0..*`, and any other multiplicity as a (min,max) pair.
    bool participation = false;
    /// A fact a line's target is drawn as stating when the line's fact holds (`targetFacts`,
    /// `identifying` → `weak`): what a line says about the element it reaches.
    std::vector<std::pair<std::string, std::string>> target_facts;
    /// The line drawn as a node between its ends (`node` in a drawing: Chen's diamond), joined to
    /// each end by a line that keeps that end; the node is an element of this library kind
    /// (`alias:kind`), labelled with the line's label and stating its facts.
    std::optional<std::string> node;
    /// The source drawn inside the target, and the line not drawn (`nest: true`: Barker's
    /// subtypes).
    bool nest = false;
    /// The compartment of its source that can name the line's target too (`row` of its kind: a
    /// component's `provided`). A view draws the name or the line, never both; the line is a row
    /// there when a notation draws its target's kind as rows (KindArt::listed).
    std::optional<std::string> row;
    bool operator==(const LineNotation&) const = default;
};
using LineNotationResolver = std::function<std::optional<LineNotation>(const std::string&)>;
/// The notation a kind draws, through the declared kinds to a library's kind, as kind_ends; none
/// when it draws none. The same for every line of the kind.
[[nodiscard]] std::optional<LineNotation> kind_line_notation(
    const std::vector<KindDef>& kinds, std::string_view kind, const LineNotationResolver& library);

/// A line kind the canvas draws between elements of given kinds (a relationship kind's `connects`
/// in its library's manifest): `er:participates` from an `er:entity` to an `er:relationship`,
/// `fc:annotates` from an `fc:comment` to anything. Each kind is `alias:kind`, or a built-in kind
/// (`port`) as it is; an empty side takes any element.
struct LineConnection {
    std::string kind;
    std::vector<std::string> source;
    std::vector<std::string> target;
    bool operator==(const LineConnection&) const = default;
};

/// The ends a relationship says, over those its kind presets (through the declared kinds to a
/// library's kind): what the line means at each end, source then target.
std::pair<RelationshipEnd, RelationshipEnd> effective_ends(const std::vector<KindDef>& kinds,
    const Relationship& r, const RelationshipEndsResolver& library = { });

/// The look a relationship's kind gives it, under its style blocks: async's dash, a library
/// kind's notation, then each declared kind's style over its base's. Empty without a kind.
Style relationship_kind_style(const std::vector<KindDef>& kinds,
    const std::optional<std::string>& kind, const RelationshipKindResolver& library = { });

/// Where a name is written, which decides the bare words it cannot be: a scenario step keeps
/// `lost`, `found` and `new` longer (a message end reads the first two as its keywords, and `new`
/// before a name); an `in` list after its first group ends at a clause's word
/// (`ends_a_group_list`); any other reference (`on`, an `in` list's first group) can be any name.
enum class NameUse { Step, Reference, LaterGroup };

/// A set of names, looked up by std::string_view without a copy.
using NameSet = std::unordered_set<std::string, StringHash, std::equal_to<>>;

struct Model {
    /// `model "Order system"`: what the model is called, as a document title; none when the
    /// `model` statement gives no label.
    std::optional<std::string> title;
    /// `model … description "…"`: what the model is about, in a sentence or a few paragraphs.
    std::optional<std::string> description;
    OrderedMap<Element> elements;
    OrderedMap<Relationship> relationships;
    OrderedMap<Group> groups;
    OrderedMap<View> views;
    /// Scenarios in declaration order.
    OrderedMap<Scenario> scenarios;
    /// Libraries in `import` order; absent when the document uses none.
    std::optional<std::vector<LibraryUse>> libraries;
    /// `theme dark`: the built-in theme every view is drawn with; the default theme when absent.
    std::optional<std::string> theme;
    /// `style` blocks in document order.
    SharedVector<StyleRule> styles;
    /// Themes the document declares, in order.
    SharedVector<ThemeDef> themes;
    /// Element kinds the document declares, in order.
    SharedVector<KindDef> kinds;
    /// `import "people.draw"`: the files the document imports, as written, in order. What they
    /// bring is in the lists above, each item with its `imported_from`.
    std::vector<std::string> imports;

    bool operator==(const Model&) const = default;

    /// Ids of the element and all its descendants, parents first.
    [[nodiscard]] std::vector<ElementId> descendants_of(std::string_view id) const;
    /// What removing the element `id` removes: it and its descendants, then each element attached
    /// to one of them (`on`) with its own, and so on. Parents come before their children.
    [[nodiscard]] std::vector<ElementId> removed_with(std::string_view id) const;
    /// The relationships that end on one of `ids` (`note -[uml:annotates]-> enrol`), and those that
    /// end on them in turn, in the model's order: what removing those relationships takes with it.
    [[nodiscard]] std::vector<RelationshipId> lines_on(
        const std::set<std::string, std::less<>>& ids) const;
    /// Whether the relationship `id` ends, directly or through the lines it ends on, on `target`:
    /// a line cannot end on itself, or on a line that ends on it.
    [[nodiscard]] bool ends_on(std::string_view id, std::string_view target) const;
    /// Whether the element `inner` is inside `outer` at any depth, by its parents (which an
    /// imported model sets without dotted ids). The walk is bounded, as parents read from JSON may
    /// form a cycle.
    [[nodiscard]] bool is_inside(std::string_view inner, std::string_view outer) const;
    /// The new id of the element `id` and of each of its descendants when `id` becomes `to`: the
    /// renamed part of a dotted id is swapped, an id that does not start with the element's stays.
    [[nodiscard]] std::map<ElementId, ElementId, std::less<>> renamed_ids(
        std::string_view id, std::string_view to) const;
    /// The shortest name that `id` is written by from a scope with these prefixes: the one a
    /// reference there resolves back to `id`, and not a word `use` reads otherwise. When no name
    /// relative to the scope does (an element nearer the scope takes each, or the only one is such
    /// a word), the id anchored at the top level, `.` and the full id (root_anchored), which
    /// always does.
    [[nodiscard]] std::string name_in_scope(
        const std::vector<std::string_view>& prefixes, const ElementId& id, NameUse use) const;
    /// The element `written` reads as from a scope with these prefixes, as a reference resolves:
    /// innermost prefix first, first match wins; one anchored at the top level (`.shop.db`)
    /// is the element with that full id wherever it is written. Nothing when no element has that
    /// name.
    [[nodiscard]] std::optional<ElementId> resolve_in_scope(
        const std::vector<std::string_view>& prefixes, std::string_view written) const;
    /// Whether `name` is a kind's name, which no element, line or scenario may take, at any level
    /// of nesting: a built-in kind, `relationship`, `async`, `tag`, a kind the document declares,
    /// the alias of a library it uses, or a kind some element or line is written with. Then a
    /// selector word means one thing (docs/decisions/a-kinds-name-is-not-an-id.md).
    [[nodiscard]] bool is_kind_name(std::string_view name) const;
    /// The same, with the model's kinds_in_use worked out once by a caller that asks about many
    /// names.
    [[nodiscard]] bool is_kind_name(std::string_view name, const NameSet& in_use) const;
    /// Whether some element or relationship is written with kind `name`, or the document declares
    /// it. A style block that names an element only follows the element's renames while this is
    /// false: otherwise the block styles that kind too, and renaming the element must not take it
    /// away from the kind.
    [[nodiscard]] bool kind_in_use(std::string_view name) const;
    /// Every name kind_in_use is true for, worked out once, for callers that ask about many names.
    [[nodiscard]] NameSet kinds_in_use() const;
    /// The element that `on line`, written in the block where element `id` is declared, names
    /// instead of the line `line`: a name resolves from the innermost block outwards, and an
    /// element's name wins over a line's. Nothing when the name reaches the line.
    [[nodiscard]] std::optional<ElementId> element_named_instead(
        std::string_view id, std::string_view line) const;
    /// The id of a line that ends on a line `picked(id)` picks, or of an element on one: what names
    /// it. Nothing when nothing does.
    template <class Picks>
        requires std::predicate<const Picks&, std::string_view>
    [[nodiscard]] std::optional<std::string> named_by(const Picks& picked) const;
    /// The same for one line.
    [[nodiscard]] std::optional<std::string> named_by(std::string_view id) const;
    /// The lines `picked(id)` picks, in the model's order, each after the picked lines it ends on,
    /// so that adding them back in this order finds each end. A ring, which no operation makes,
    /// comes last as it is.
    template <class Picks>
        requires std::predicate<const Picks&, std::string_view>
    [[nodiscard]] std::vector<const Relationship*> ends_first(const Picks& picked) const;
    /// Whether the document uses the c4 library, so that its instances need looking at.
    [[nodiscard]] bool uses_c4() const;
    /// Whether `kind` comes down to the c4 library's `instance`, whatever alias the library has
    /// (src/model/src/views_c4.cpp).
    [[nodiscard]] bool is_c4_instance(std::string_view kind) const;
    /// What a c4 instance is drawn as: the element its first `of` names, when that is not an
    /// instance itself; nothing for anything else.
    [[nodiscard]] const Element* c4_instance_target(const Element& instance) const;
    /// Whether a new element or scenario may not take `id`: an element, a scenario or a line has
    /// it, it names a kind or a style block (whose block would start naming the new one too), or a
    /// message of a scenario has its last name (a constraint naming the message would read as it).
    [[nodiscard]] bool id_taken(std::string_view id) const;
    /// An id for a new child of `parent` (or a top-level element) that is not taken yet, numbered
    /// across the whole model: its last name (`person2`) is no element's, scenario's or line's
    /// last name anywhere, so the element can move into any container later, nor one of `others`.
    [[nodiscard]] ElementId fresh_element_id(std::string_view base,
        const std::optional<ElementId>& parent = { }, const NameSet& others = { }) const;
    /// An id for a new view that no view has yet: `view1`, `view2`, …
    [[nodiscard]] ViewId fresh_view_id() const;
};

/// The full id a reference anchored at the top level names (`.shop.db` → `shop.db`), or nothing
/// for one that is not anchored. A reference that starts with a dot names an element by its full id
/// from the top level, wherever it is written: inside `shop { … }`, `.db` is the top-level `db`
/// even when `shop` has a `db` of its own
/// (docs/decisions/a-reference-can-start-at-the-top-level.md).
[[nodiscard]] std::optional<std::string_view> root_anchored(std::string_view written);
/// Whether a reference's parts, as the lowering reads them, are anchored at the top level: an empty
/// first part (the dot before the name) and at least one more.
[[nodiscard]] bool is_root_anchored(const std::vector<std::string>& path);
/// `id` anchored at the top level: a dot and the id.
[[nodiscard]] std::string anchored_at_root(std::string_view id);

/// A scope's prefixes, innermost first, as names resolve from it (`a.b` → `a.b`, `a`, ``).
[[nodiscard]] std::vector<std::string_view> scope_prefixes(std::string_view scope);

// ── Helpers ───────────────────────────────────────────────────────────────────────────────────

struct LibrarySpec {
    std::string name;
    std::string range;
};

/// `aws-icons@^1` → name and range; `@scope/name@1.2` keeps the scope.
LibrarySpec parse_library_spec(std::string_view spec);
/// The alias an `import` gets without `as`: the last name segment, as an identifier.
std::string default_library_alias(std::string_view name);
/// The alias `model` gives library `name` in its first `import` of it; none when it uses none.
[[nodiscard]] std::optional<std::string> library_alias(const Model& model, std::string_view name);
/// The same for a list of library imports (a resolved view's).
[[nodiscard]] std::optional<std::string> library_alias(
    const std::optional<std::vector<LibraryUse>>& uses, std::string_view name);
/// A key that changes exactly when the library imports do (`spec as alias`, one per line): what a
/// host caches its resolved libraries by.
std::string library_uses_key(const std::optional<std::vector<LibraryUse>>& uses);

inline std::optional<ElementId> Model::element_named_instead(
    std::string_view id, std::string_view line) const
{
    for (auto dot = id.rfind('.'); dot != std::string_view::npos && dot > 0;
        dot = id.rfind('.', dot - 1)) {
        std::string candidate(id.substr(0, dot));
        candidate.append(".").append(line);
        if (elements.contains(candidate)) {
            return candidate;
        }
    }
    return std::nullopt;
}

template <class Picks>
    requires std::predicate<const Picks&, std::string_view>
inline std::optional<std::string> Model::named_by(const Picks& picked) const
{
    for (const auto& r : relationships) {
        if ((r.source.relationship && picked(*r.source.relationship))
            || (r.target.relationship && picked(*r.target.relationship))) {
            return r.id;
        }
    }
    for (const auto& e : elements) {
        if (e.on_relationship && picked(*e.on_relationship)) {
            return e.id;
        }
    }
    return std::nullopt;
}
inline std::optional<std::string> Model::named_by(std::string_view id) const
{
    return named_by([id](std::string_view line) { return line == id; });
}

template <class Picks>
    requires std::predicate<const Picks&, std::string_view>
inline std::vector<const Relationship*> Model::ends_first(const Picks& picked) const
{
    std::vector<const Relationship*> waiting;
    bool on_lines = false;
    for (const auto& r : relationships) {
        if (picked(r.id)) {
            waiting.push_back(&r);
            on_lines = on_lines || r.source.relationship || r.target.relationship;
        }
    }
    if (!on_lines) {
        return waiting; // most models: the model's order already
    }
    std::vector<const Relationship*> out;
    std::set<std::string_view> placed;
    while (!waiting.empty()) {
        std::vector<const Relationship*> later;
        for (const Relationship* r : waiting) {
            auto pending = [&](const Endpoint& e) {
                return e.relationship && picked(*e.relationship)
                    && !placed.contains(*e.relationship);
            };
            if (pending(r->source) || pending(r->target)) {
                later.push_back(r);
                continue;
            }
            out.push_back(r);
            placed.insert(r->id);
        }
        if (later.size() == waiting.size()) {
            out.insert(out.end(), later.begin(), later.end());
            break;
        }
        waiting = std::move(later);
    }
    return out;
}
/// Whether `id` is `ancestor` or, by its dotted path, inside it (`shop.web` is inside `shop`).
bool is_within(std::string_view id, std::string_view ancestor);

/// The element with its defaults filled in (name = id).
Element make_element(ElementId id, std::string kind, std::optional<std::string> name = { },
    std::optional<ElementId> parent = { });
/// A line with its ends and text, and nothing else said.
Relationship make_relationship(
    RelationshipId id, Endpoint source, Endpoint target, std::optional<std::string> label = { });
/// A view of `scope`, or of the whole model without one, with the defaults: `include *`, the usual
/// layout, no hints and no decorations.
View make_view(ViewId id, std::optional<ElementId> scope = { });

/// The property the draw.io importer gives every element and line it writes: the id of its cell,
/// which the draw.io export gives the cell back. It changes nothing in how the item is drawn.
inline constexpr std::string_view kDrawioIdProperty = "drawio.id";
/// The property the Structurizr importer keeps an item's styles in, as its workspace wrote them.
inline constexpr std::string_view kStructurizrStyleProperty = "structurizr.style";
/// Whether a property is one the draw.io importer keeps for the draw.io export: any `drawio.*`.
[[nodiscard]] constexpr bool is_drawio_property(std::string_view key)
{
    return key.starts_with("drawio.");
}
/// Whether a property only records what draw.io or Structurizr wrote: a `drawio.*` one or
/// `structurizr.style`. The other importers' are not: `bpmn.*` holds BPMN's own content, which the
/// BPMN export writes, `dmn.id` and `cmmn.id` the ids of the file's elements, and C4-PlantUML's
/// `sprite`, `type`, `order` and `tags` look like the person's own.
[[nodiscard]] constexpr bool is_import_property(std::string_view key)
{
    return is_drawio_property(key) || key == kStructurizrStyleProperty;
}
/// The built-in theme a draw.io import is drawn with (`theme drawio`): draw.io's own defaults.
inline constexpr std::string_view kDrawioTheme = "drawio";
/// How many `extends` a theme is followed through before it counts as a cycle (resolve_theme and
/// is_drawio_theme).
inline constexpr int kMaxThemeExtends = 16;
/// Whether the theme a document picks (`theme`, with the themes it declares) is `drawio` or
/// extends it. A library's theme (`alias:name`) is not known here and is not. Under that theme
/// an item that a tag block or a kind-and-tag block styles is drawn as draw.io draws it
/// (ImportedLooks), in every view, whatever theme the view picks. An item's properties do not
/// count (`drawio.id` is only its cell's id), so it draws the same with them or without.
[[nodiscard]] bool is_drawio_theme(
    const std::optional<std::string>& theme, const std::vector<ThemeDef>& declared);

/// The style an item gets from the rules: `*` rules first, then kind rules, then tag rules, then
/// rules that name the element (later rules win within each step; of two kind rules, the one
/// for the nearer kind in `lineage` wins). Inline styles are not included. Empty when no rule
/// applies.
Style rule_style(const std::vector<StyleRule>& rules, const Element& element,
    std::span<const std::string> lineage = { });
/// The rules' style drawn over `base` (an element's declared kind's look, say).
Style rule_style(const std::vector<StyleRule>& rules, const Element& element, Style base,
    std::span<const std::string> lineage = { });
/// The style a relationship gets from its kind's notation (relationship_kind_style) and the rules:
/// `style relationship` blocks, then the notation, then kind and tag blocks.
Style rule_style(const std::vector<StyleRule>& rules, const Relationship& relationship,
    const Style& kind, std::span<const std::string> lineage = { });
/// The `shape` the rules give an element that has none of its own (`style container { shape
/// cylinder }`), set on it; a rule's shape wins over its kind's. Call it before
/// apply_declared_kind, which matches rules by the kind as written.
void apply_rule_shape(const std::vector<StyleRule>& rules, Element& element,
    std::span<const std::string> lineage = { });

/// The rules by the name in their selector, so that matching an item visits only the rules that
/// can apply to it (`*` and `relationship` blocks, the blocks of its own tags, and those of its
/// kind or its id) rather than every block: a document gives each item with a look a block of
/// its own, and a draw.io import a tag block for every few items, so there are about as many
/// blocks as items. Holds a reference to `rules`, which must outlive it.
///
/// A rule for a kind applies to the kinds built on it, so the index works out each kind's
/// lineage from `kinds` and `library` once, the first time an item of it is matched, so it is
/// not safe to match through one index from two threads. It holds a reference to `kinds` too.
class RuleIndex {
public:
    /// The kinds an index without declared kinds refers to.
    static const std::vector<KindDef>& no_kinds();
    /// Files `rules` by what they name. Refers to them and to `kinds`, which must outlive it.
    explicit RuleIndex(const std::vector<StyleRule>& rules,
        const std::vector<KindDef>& kinds = no_kinds(), KindBaseResolver library = { });
    /// Files `rules` for items of the kinds of `kinds`, sharing what it finds. Refers to both,
    /// which must outlive it.
    explicit RuleIndex(const std::vector<StyleRule>& rules, const KindTable& kinds);
    explicit RuleIndex(std::vector<StyleRule>&&, const KindTable&) = delete; // it would dangle
    explicit RuleIndex(const std::vector<StyleRule>&, KindTable&&) = delete;
    explicit RuleIndex(std::vector<StyleRule>&&, const std::vector<KindDef>& = no_kinds(),
        KindBaseResolver = { }) = delete; // it would dangle
    explicit RuleIndex(
        const std::vector<StyleRule>&, std::vector<KindDef>&&, KindBaseResolver = { }) = delete;
    /// The rules it was made from.
    [[nodiscard]] const std::vector<StyleRule>& rules() const { return *rules_; }
    /// The kinds it was made from.
    [[nodiscard]] const std::vector<KindDef>& kinds() const { return table().kinds(); }
    /// The indices of the rules that may apply to an item whose kind has `lineage` and that is
    /// named `id` with `tags`, ascending, so the rules apply in document order.
    void candidates(std::span<const std::string> lineage, std::string_view id,
        std::span<const std::string> tags, std::vector<std::size_t>& out) const;
    /// The indices of the rules whose selector is the word `name` (a kind, or an item's id), or
    /// none.
    [[nodiscard]] const std::vector<std::size_t>* named(std::string_view name) const;
    /// `kind`'s lineage (kind_lineage), worked out once; empty for no kind.
    [[nodiscard]] const std::vector<std::string>& lineage(std::string_view kind) const;

private:
    /// Files the rules by what they name.
    void file_rules();
    /// The kinds, its own or the shared ones.
    [[nodiscard]] const KindTable& table() const
    {
        return shared_table_ ? *shared_table_ : *own_table_;
    }

    const std::vector<StyleRule>* rules_;
    std::optional<KindTable> own_table_; // unless it shares one
    const KindTable* shared_table_ = nullptr;
    std::vector<std::size_t> unnamed_; // `*` and `relationship` blocks, with no tag
    std::unordered_map<std::string, std::vector<std::size_t>, StringHash, std::equal_to<>>
        tagged_; // by tag
    std::unordered_map<std::string, std::vector<std::size_t>, StringHash, std::equal_to<>> named_;
};
/// As the functions above, visiting only the rules the index says may apply; same results, except
/// that only these style an element drawn as a c4 instance (`instance`) as its InstanceLook says.
/// Its declared kinds' look is part of that, in every index (a theme's too).
/// With `between`, its tag and kind-and-tag rules (a theme's predefined styles) come after the
/// rules' kind step and before their tag step; its rules that name an item are not applied.
Style rule_style(
    const RuleIndex& rules, const Element& element, Style base, const RuleIndex* between = nullptr);
/// The same for a line: `kind` is the look its kind's notation gives it, applied over plain `style
/// relationship` blocks.
Style rule_style(const RuleIndex& rules, const Relationship& relationship, const Style& kind,
    const RuleIndex* between = nullptr);
/// `from` leaves out the blocks under that level of the cascade (1: the `*` blocks).
void apply_rule_shape(const RuleIndex& rules, Element& element, int from = 0);
/// The shape that sets, one of the rules' strings; nullptr when it sets none.
[[nodiscard]] const std::string* rule_shape(
    const RuleIndex& rules, const Element& element, int from = 0);

/// The draw.io style an item of a document drawn with the drawio theme (is_drawio_theme) is drawn
/// with. The importer writes each look once, as a `style tag "…"` block (`style relationship tag
/// "…"` for a line), and tags the items that have it; for such an item the blocks from the tag step
/// of the cascade on are its own style, in cascade order: tag blocks, kind-and-tag blocks, the
/// blocks that name it (those with a tag of its too after), then a style the model gives it. An
/// item no tag or kind-and-tag block styles (one added by hand, one read as a library's kind) has
/// none: a block that names it restyles the theme's look, as under any theme. The first two steps
/// are merged once for each kind and tag list, so a view's items cost a lookup each. Not for use
/// from two threads at once.
class ImportedLooks {
public:
    /// `rules` and `kinds` are the document's, and outlive this; `library` gives library kinds'
    /// bases, as for RuleIndex.
    ImportedLooks(const std::vector<StyleRule>& rules, const std::vector<KindDef>& kinds,
        KindBaseResolver library = { });
    // A temporary would dangle.
    ImportedLooks(std::vector<StyleRule>&&, const std::vector<KindDef>&, KindBaseResolver = { })
        = delete;
    ImportedLooks(const std::vector<StyleRule>&, std::vector<KindDef>&&, KindBaseResolver = { })
        = delete;

    /// The item's style: `own` when no tag or kind-and-tag block applies, else those and the
    /// blocks that name it, with `own` over them. None
    /// when all they say is a library's shape, which is drawn as the library draws it.
    [[nodiscard]] std::optional<Style> look(const Element& element, std::optional<Style> own);
    /// The same for a line.
    [[nodiscard]] std::optional<Style> look(
        const Relationship& relationship, std::optional<Style> own);

private:
    template <class Item>
    std::optional<Style> fold(const Item& item, std::string_view kind, std::optional<Style> own);

    using Cache = std::map<std::string,
        std::map<std::vector<std::string>, std::optional<Style>, std::less<>>,
        std::less<>>; // by written kind, then tag list
    RuleIndex index_;
    std::array<Cache, 2> cache_; // elements, lines
};

/// The blocks that name one item (`style shop.db { … }`), by the name, for what only such a block
/// says (is_place_key) or an import writes there (is_item_style_key). Refers to `rules`, which must
/// outlive it.
class NamedLooks {
public:
    /// Files the blocks among `rules` that name something by that name.
    explicit NamedLooks(const std::vector<StyleRule>& rules);
    explicit NamedLooks(std::vector<StyleRule>&&) = delete; // a temporary would dangle

    /// The item's value for `key`: its own style's, else that of the blocks naming it (one with a
    /// tag it has over one without, then the later), or null.
    [[nodiscard]] const std::string* find(const Element& element, std::string_view key) const;
    [[nodiscard]] const std::string* find(
        const Relationship& relationship, std::string_view key) const;
    /// The block find reads `key` from, as its index in `rules`; none when the element's own style
    /// or nothing says it.
    [[nodiscard]] std::optional<std::size_t> block(
        const Element& element, std::string_view key) const;

private:
    template <class Item>
    [[nodiscard]] const StyleRule* saying(const Item& item, std::string_view key) const;
    template <class Item>
    [[nodiscard]] const std::string* value(const Item& item, std::string_view key) const;

    const std::vector<StyleRule>& rules_;

    /// Only the blocks that set such a key: usually none.
    std::unordered_map<std::string_view, std::vector<const StyleRule*>> by_name_;
};

/// The twelve kinds every document has, in the order of the reference's table (svg's
/// kind_shapes gives each its shape).
inline constexpr std::string_view kBuiltinKinds[] = { "person", "system", "container", "component",
    "database", "queue", "process", "decision", "start", "end", "group", "port" };
/// The base of the kinds drawn as a note (UML's comment, BPMN's annotation), and the kind a
/// theme's `style note` names: no element's own kind, since a note belongs to a view.
inline constexpr std::string_view kNoteBase = "note";
/// The built-in kind of a connection point: a child drawn on its owner's edge, where lines to it
/// end (`http = port` in `api`, and `client -> api.http`).
inline constexpr std::string_view kPortKind = "port";

/// Whether an element of `kind` is a port: its lineage (kind_lineage) holds `port`, so a declared
/// kind or a library's kind built on it is one too.
bool is_port_kind(const std::vector<KindDef>& kinds, std::string_view kind,
    const KindBaseResolver& library = { });

/// Whether an element of `kind` can contain other elements. The nearest kind of its lineage
/// (kind_lineage) that says so decides: a library's kind by its manifest's `canContain`, and
/// `person`, `decision`, `start` and `end` cannot. A port never can, whatever its kind says. A kind
/// none of whose lineage says can. A port in an element is not contained in it: it sits on the
/// element's edge, so an element of any kind but a port can have ports.
bool can_contain(const std::vector<KindDef>& kinds, std::string_view kind,
    const KindBaseResolver& library = { });

/// Whether some element of `model` is of a kind the document declares on `note`, which a
/// document's `style note` styles. A library's kinds are not followed: a library's comment keeps
/// its library's look.
bool has_element_drawn_as_note(const Model& model);

/// The part of a dotted id after its last dot: `database` for `shop.database`.
[[nodiscard]] inline std::string_view last_name(std::string_view id)
{
    auto dot = id.rfind('.');
    return dot == std::string_view::npos ? id : id.substr(dot + 1);
}

/// Whether `name` is a kind the language has, for elements or lines, or one that kinds are built
/// on.
[[nodiscard]] bool is_builtin_kind_name(std::string_view name);

/// Something of a model that has a name, which no kind can have
/// (docs/decisions/a-kinds-name-is-not-an-id.md).
struct NamedItem {
    std::string_view what; ///< `an element`, `a line` or `a scenario`
    const std::string* id;
};

/// The element or scenario whose id ends in `name`, at any level of nesting, or the line named it.
/// Points into `model`.
[[nodiscard]] std::optional<NamedItem> item_named(const Model& model, std::string_view name);

/// Why the library `library` cannot take the name `alias` as its alias in `model`, whose library
/// imports are `uses`: it is a word of selectors, or the name of another library, of a kind or of
/// an item. The document can give a library the alias that an imported file gives it.
[[nodiscard]] std::optional<std::string> library_alias_taken(const Model& model,
    std::span<const LibraryUse> uses, std::string_view alias, std::string_view library);
/// The same with the model's own library imports.
[[nodiscard]] std::optional<std::string> library_alias_taken(
    const Model& model, std::string_view alias, std::string_view library);

/// The id of element `id` once it is moved into `parent`, or to the top level: its own last part
/// under the new parent. `shop.web` into `edge` is `edge.web`.
[[nodiscard]] inline ElementId moved_id(std::string_view id, const std::optional<ElementId>& parent)
{
    std::string to = parent ? *parent + "." : std::string();
    to += last_name(id);
    return to;
}

/// A kind's name without its library's alias: `node` for `c4:node`, `container` for `container`.
[[nodiscard]] inline std::string_view kind_name(std::string_view kind)
{
    auto colon = kind.find(':');
    return colon == std::string_view::npos ? kind : kind.substr(colon + 1);
}

} // namespace dd
