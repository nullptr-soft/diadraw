#pragma once

// Canvas gestures as operations (a port of packages/editor/src/index.ts), and `Session`: the
// document facade every UI drives. A session holds the source text, its parse and the last
// layout of each view; canvas gestures become operations, and operations become minimal text
// patches, so the text stays the source of truth whichever pane made the change.

#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/dsl/patch.hpp"
#include "diadraw/editor/steps.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/render/svg.hpp"

namespace dd::editor {

struct Selection {
    std::vector<ElementId> elements;
    std::vector<RelationshipId> relationships;
    /// `group "…" { }` blocks the view draws as boxes (ResolvedView::groups).
    /// Defaulted, so `{{a}, {b}}` names no groups without a missing-initializer warning.
    std::vector<GroupId> groups { };
    /// The view's notes, texts, boxes and legends, by their index in View::decorations.
    std::vector<std::size_t> decorations { };

    /// Whether nothing is selected.
    [[nodiscard]] bool empty() const
    {
        return elements.empty() && relationships.empty() && groups.empty() && decorations.empty();
    }
};

/// `selection` after an edit named lines for their routes (dsl::SourceUpdate::renamed_lines): each
/// selected line under its id afterwards, so the selection stays on the lines it was on.
[[nodiscard]] Selection follow_line_renames(
    Selection selection, const std::vector<op::RenameRelationships::Rename>& renames);
/// `id` afterwards, as above.
[[nodiscard]] RelationshipId follow_line_renames(
    RelationshipId id, const std::vector<op::RenameRelationships::Rename>& renames);

/// Distance (px) within which a dropped node snaps into alignment with another node.
inline constexpr double kAlignTolerance = 14;

/// True when the hint positions `id` itself (so a new drag of `id` replaces it).
bool hint_places(const LayoutHint& hint, std::string_view id);

/// The layer a dropped node can be reordered in (see `order_for_drop`).
struct DropLayer {
    /// The flow of the box's own level (a container's `layout of`, else the view's): its layers run
    /// across it.
    Direction direction = Direction::Down;
    /// The elements that can share the node's layer: the others drawn in its container.
    std::vector<ElementId> mates;
    /// Whether all of `mates` are in the node's layer wherever the drop is along the flow (a
    /// sequence view's lifelines), rather than those drawn level with where the node was.
    bool one_layer = false;
    /// Whether the layout can put a node in its first or last layer (`pin … first`, layered only).
    bool ends = false;
};

/// An `order` for a node dropped among the others of its layer at another place than it had: the
/// node with the mates it passed and the one it now lies beside across the flow (`order b c a d`
/// for `a` of `a b c d` dropped between `c` and `d`; `order a d b c` for `d` dropped between `a`
/// and `b`). Nothing when the drop leaves its layer (its centre outside the band it had along the
/// flow), when it has no mates, or when it keeps its place among them.
std::optional<OrderHint> order_for_drop(
    const Geometry& geometry, const ElementId& id, const Box& dropped, const DropLayer& layer);

/// A `pin … first` (or `last`) for a node dropped out of the band it covered along the flow, wholly
/// before (or after) every other node its layer is laid out with: past the first or the last
/// layer. Nothing when it has no such mates, stays in its band, or lands among them.
std::optional<PinEndHint> flow_end_for_drop(
    const Geometry& geometry, const ElementId& id, const Box& dropped, const DropLayer& layer);

/// Layout intent for a drop: with `layer`, an `order` when the node moves to another place in its
/// layer (order_for_drop), or a `pin … first` or `last` when it lands past the first or the last
/// layer (flow_end_for_drop); otherwise alignment when the node lines up with another one (written
/// without an axis across the flow, with `layer`), else a pin beside its nearest neighbour on the
/// side it was dropped; with `freeform`, a pin at the spot.
std::optional<LayoutHint> hint_for_drop(const Geometry& geometry, const ElementId& id,
    const Box& dropped, const std::vector<ElementId>& candidates, bool freeform = false,
    const std::optional<DropLayer>& layer = std::nullopt);

/// An adornment (an element anchored on its parent, see `anchor_of`) moved so its box's corner is
/// at `to`, in a fixed view that `geometry` draws.
struct AdornmentMove {
    /// Whether the element is an adornment drawn on its parent there; when not, it moves as usual.
    bool adornment = false;
    /// The change to its `anchorOffset` that keeps it at `to` on its parent; nothing when it is
    /// there already (within half a pixel, so a resize from the far corner keeps its offset).
    std::optional<Operation> change;
};
/// The move of the adornment `id` to `to`. `looks` is made from `model.styles`: the change names a
/// block by its place there.
AdornmentMove adornment_move(const Model& model, const NamedLooks& looks, const Geometry& geometry,
    const ElementId& id, Point to);

/// One end of a relationship, or of an arrow between decorations.
enum class End { Source, Target };

/// A way to move an element among those declared beside it (Session::reorder): past the one before
/// it or after it, or, for a table's row, into the row above it or out of the row it is in.
enum class Reorder { Up, Down, In, Out };

/// What an arrow between decorations is drawn to on the canvas: a decoration of the view (its
/// index in View::decorations), else an element.
struct ArrowTarget {
    std::optional<std::size_t> decoration { };
    ElementId element { };
    bool operator==(const ArrowTarget&) const = default;
};

/// Where the layout is told to put the selected elements.
enum class LayerCommand {
    First, ///< in the first layer (`pin … first`)
    Last, ///< in the last layer (`pin … last`)
    Same, ///< in one layer (`align` without an axis)
    Release, ///< where the layout finds best: no hint places them
};
/// A layer command's change to a view.
struct LayerChange {
    Operation operation;
    /// The line that the change adds, if it adds one.
    std::optional<LayoutHint> hint;
};
/// A layer command as a menu shows it for a selection.
struct LayerChoice {
    LayerCommand command = LayerCommand::First;
    /// For every element of the view with this tag, not only the selected ones.
    std::optional<std::string> tag;
    bool on = false; ///< the view says so
    std::string problem; ///< why it cannot be chosen; empty when it can
};

/// The edits the canvas makes to one view of a model: each builds the operation that places, moves,
/// sizes, routes, fits or turns what the view draws by changing its hints. The view is looked up
/// once, when the edit is made; an operation on a view the model does not have is an error ("View
/// "v" not found"). Holds the model by reference and the view it found by pointer, so the model
/// must outlive it and not change while it lives: make one for the edit at hand, not to keep.
class ViewEdit {
public:
    /// `library` says what the libraries' kinds are built on, for the hints that pick elements by
    /// kind.
    explicit ViewEdit(const Model& model, std::string_view view_id, KindBaseResolver library = { });
    ViewEdit(Model&&, std::string_view, KindBaseResolver = { }) = delete;
    ViewEdit(const Model&&, std::string_view, KindBaseResolver = { }) = delete;

    /// Replaces the hints that place `id` in a view with `hint`, as one undoable batch. When the
    /// last of them is the same sort of hint (a `pin … at` moved or resized), it is rewritten where
    /// it stands; otherwise `hint` is appended. A `pin … at` without a size keeps the size of the
    /// one it replaces. An `order` (order_for_drop's) moves `id` along its layer, so of what places
    /// it, the pins along the flow and the `align`s along the layer stay (`pin c below a`, `align c
    /// d horizontally` in a downward flow); a pin `at` or across the flow goes, and another `align`
    /// loses `id`. The new `order` also takes `id` out of the `order`s that named it, which said
    /// where it was. A list left with fewer than two names goes. When the last `order` that named
    /// `id` already has its new neighbours next to each other, or the one before last or the one
    /// after first, `id` goes into it there instead of a new line, with the other neighbour beside
    /// it when that line does not name it, as long as the line then orders all of the new one:
    /// `order a b c d` with `c` dropped between `a` and `b` (`order a c b`) reads `order a c b d`,
    /// and `order a c b` with `c` dropped after `b`, before `d` (`order b c d`), reads `order a b c
    /// d`.
    Result<Operation> place(const ElementId& id, LayoutHint hint) const;
    /// Removes the hints that place `id` in a view, as one undoable batch, so that the layout
    /// places it: its pins, every pin beside another element between it (or what is inside it) and
    /// the elements outside it, and their names in each `align` and `order` of elements outside it
    /// (a list left with fewer than two names goes). Hints among what is inside it stay, and so do
    /// `size` and `rotate`; in a fixed view a pin's size becomes a `size`, and the bends of the
    /// lines between what is inside it go. Nothing when no hint places it, and in a sequence view,
    /// whose lifelines are in no container. Rewrites come first in the batch, then removals.
    Result<std::optional<Operation>> unplace(const ElementId& id) const;
    /// Sets a view's `order` to `hint` (an OrderHint), as one undoable batch: its first `order`
    /// line is rewritten where it stands and any others are removed; without one, it is appended. A
    /// lifeline dragged in a sequence view writes it.
    Result<Operation> order(LayoutHint hint) const;

    /// Moves several elements of a view together by `offset`, as one undoable batch: each gets a
    /// `pin id at X, Y` (rounded) where `geometry` (the view's last layout) has it plus the offset,
    /// keeping a pinned size (see `place`), measured from its container's corner when it has one
    /// (PinFrames). What is inside an element that moves goes along: its pins stay as they are, and
    /// one of `ids` inside another needs none. In a `layout fixed` view the bend points of the
    /// lines whose two ends both move shift with them. Elements `geometry` does not place are
    /// skipped; nullopt when nothing moves; an error for an offset that is not finite.
    Result<std::optional<Operation>> move(
        const Geometry& geometry, const std::vector<ElementId>& ids, Point offset) const;

    /// Gives an element of a `layout fixed` view `box`, as a corner handle does: a `pin id at X, Y
    /// size W, H` (rounded), measured from its container's corner when it has one. What is pinned
    /// inside it stays where `geometry` (the view's last layout) draws it: its pins are rewritten
    /// when the corner they are measured from moves. Nothing when the view already says so.
    Result<std::optional<Operation>> resize(
        const Geometry& geometry, const ElementId& id, const Box& box) const;

    /// A decoration of the view (its index in View::decorations) dragged so that its top-left
    /// corner is at `at` (diagram units): it is pinned there, `at X, Y` (whole numbers), in place
    /// of the element it was placed by. Its size, if it has one, stays. A box drawn `around`
    /// elements goes with them and is not moved; nothing when it would stay where it is.
    Result<std::optional<Operation>> move_decoration(std::size_t index, Point at) const;

    /// A note, text, box or legend given the size of `box`, as a corner handle does: `size W, H`
    /// (whole numbers, 1 at the least). One written `at` a point has its corner at the box's too;
    /// one placed by an element, or by the view, stays there. A box drawn `around` elements is as
    /// large as they need; nothing when it would stay as it is.
    Result<std::optional<Operation>> resize_decoration(std::size_t index, const Box& box) const;

    /// Takes the size of a note, text or legend out of the view, so it is as large as its content
    /// needs. Nothing when it has none; a box keeps the size it is written with.
    Result<std::optional<Operation>> fit_decoration(std::size_t index) const;

    /// A note, text or legend dropped on `element`: it is placed on that side of it, in place of
    /// where it was. Its size stays. Nothing when it is there already, or for a box or an arrow.
    Result<std::optional<Operation>> attach_decoration(
        std::size_t index, const ElementId& element, Placement side) const;

    /// An arrow drawn on the canvas from `from` to `to`: `a -> b`, added after the view's
    /// decorations. A decoration without a name is given one (`note1`), since an end names it, but
    /// none of `taken`: the names in arrows that the text has an error for
    /// (dsl::ViewSource::names_in_errors). An error when neither end is a decoration, when they are
    /// the same, or when one is an arrow.
    Result<Operation> draw_arrow(const ArrowTarget& from, const ArrowTarget& to,
        const std::vector<std::string>& taken = { }) const;

    /// An end of the arrow at `index` in the view's decorations moved onto `onto` (named as for
    /// draw_arrow); the arrow is rewritten where it stands. Nothing when it stays.
    Result<std::optional<Operation>> reconnect_arrow(std::size_t index, End end,
        const ArrowTarget& onto, const std::vector<std::string>& taken = { }) const;

    /// Sets a relationship's bend points in a view (`route name via …` or `route a -> b via …`,
    /// rounded), keeping the route's `from` and `to`; the route is rewritten where it stands. No
    /// bend points and no `from`/`to` remove the route. Nothing when the route already says so.
    Result<std::optional<Operation>> route(
        const RelationshipId& relationship, const std::vector<Point>& points) const;

    /// Fixes an end of a line at `at`, fractions (0 to 1) of the box it is on, rounded to four
    /// digits (`route name via … from 1, 0.25`, `to` for its target), or lets it go with nullopt;
    /// the route's bend points and its other end stay, and it is rewritten where it stands. A route
    /// with none of them left is removed. Nothing when the route already says so.
    Result<std::optional<Operation>> fix_end(
        const RelationshipId& relationship, End end, const std::optional<Point>& at) const;

    /// Draws a relationship in a view as a pair of connectors labelled `label` (`connector "A" a ->
    /// b`), or with nullopt as a line again. The line's last `connector` is rewritten where it
    /// stands and earlier ones are removed; drawing it as connectors also removes its `route`s,
    /// which the view would not use. An error for an empty label or a sequence view, which draws no
    /// lines; nothing when the view already says so. A label another line's connectors in the view
    /// already have is written as typed: lines that end at the same element share one, and the text
    /// warns about one shared by lines that carry on to different elements.
    Result<std::optional<Operation>> connector(
        const RelationshipId& relationship, const std::optional<std::string>& label) const;

    /// The label the line's connectors have in a view, or nullopt when the view draws it as a line.
    [[nodiscard]] std::optional<std::string> connector_label(
        const RelationshipId& relationship) const;

    /// A label no connector in the view has yet: the first of A to Z, then A1, B1, …
    [[nodiscard]] std::string free_connector_label() const;

    /// Sets an element's size in a view that is laid out automatically (`size id W, H`, rounded),
    /// or with nullopt removes it. The last `size` for the element is rewritten where it stands and
    /// earlier ones are removed. Nothing when the view already says so.
    Result<std::optional<Operation>> size(const ElementId& id, std::optional<Size> wanted) const;

    /// Sizes elements to fit their content in a view: removes their `size` hints and the sizes of
    /// their `pin … at` hints, so a leaf takes the size its name and shape measure and keeps its
    /// position. A container keeps its corner and is as large as what it holds asks for. Nothing
    /// when that is how the view reads already.
    Result<std::optional<Operation>> fit(const std::vector<ElementId>& ids) const;

    /// Turns an element in a view (`rotate id D`, D rounded to a tenth of a degree and brought into
    /// (-180, 180]); 0 removes the turn. As `size`, the last one is rewritten where it
    /// stands.
    Result<std::optional<Operation>> rotate(const ElementId& id, double degrees) const;

    /// What `command` changes for `ids`, or with `tag` for every element of the view that has it,
    /// as one undoable batch: it takes them out of the older lines that say otherwise (a `pin …
    /// at`, the other end) and adds one that names them, or `tag "…"`. What already says it is
    /// switched off instead. Release takes `ids` out of every `pin`, `align` and `order`, and keeps
    /// the pins of others beside them. A line that picks one of them by tag names the others
    /// afterwards. Release takes no notice of `tag`. Nothing when no line would change; an error
    /// for a view without layers (Release: a fixed or sequence view), when the layout places none
    /// of them, and for Same with fewer than two or with elements of different containers.
    Result<std::optional<LayerChange>> layer(LayerCommand command,
        const std::vector<ElementId>& ids, const std::optional<std::string>& tag = { }) const;
    /// What a menu offers for the selected `ids`: the four commands, in the order of LayerCommand,
    /// then First, Last and Same for each tag that all of them have (the first eight).
    [[nodiscard]] std::vector<LayerChoice> layer_choices(const std::vector<ElementId>& ids) const;

private:
    /// The error for a view the model does not have.
    [[nodiscard]] Error missing() const;
    /// The decoration at `index` replaced by what `change` makes of it. Nothing when that is what
    /// it is; an error when the view has none there.
    Result<std::optional<Operation>> change_decoration(
        std::size_t index, const std::function<void(Decoration&)>& change) const;
    /// Rewrites the last hint of `T`'s sort about `id` where it stands (or appends one), and
    /// removes the earlier ones; with nullopt removes them all. Nothing when that is how the view
    /// reads already.
    template <class T>
    Result<std::optional<Operation>> subject(const ElementId& id, std::optional<T> hint) const;
    /// Rewrites the last `route` of a relationship where it stands with what `change` makes of it
    /// (of an empty one when there is none, which is then added), and removes the earlier ones; one
    /// left without points and ends is removed too. Nothing when that is how the view reads
    /// already.
    Result<std::optional<Operation>> change_route(
        const RelationshipId& relationship, const std::function<void(RouteHint&)>& change) const;

    /// The view with every `align` and `pin … first` or `last` whose selectors pick one of `ids`
    /// written with names instead, so that the element can be taken out of it; nothing when there
    /// is none. The indices of the hints are the view's.
    [[nodiscard]] std::optional<View> naming(const std::vector<ElementId>& ids) const;

    const Model& model_;
    std::string view_id_;
    const View* view_; ///< nullptr when the model has no such view
    KindBaseResolver library_;
};

/// The predefined styles a view offers: the tag looks of the theme it is drawn with (its own, else
/// the document's; see dd::tag_looks), `themes` resolving a library's. None for an unknown view.
std::vector<TagLook> view_tag_looks(
    const Model& model, std::string_view view_id, const ThemeResolver& themes = { });

/// A predefined style as an inspector's swatch shows it: its tag, and the fill, line and text
/// colour its look gives an element (a look only for lines gives its line colour as `stroke`).
/// A colour the look does not set is empty.
struct StyleSwatch {
    std::string tag;
    std::string fill;
    std::string stroke;
    std::string text;
    /// Whether every selected item has the tag, so a click takes it off (see tag_look_operation).
    bool on = false;
    bool operator==(const StyleSwatch&) const = default;
};
/// The swatches for `looks`, in their order, with `on` set for `selection`: only the looks for
/// what is selected (one for elements when an element is, one for lines when a line is), and
/// none when every selected item keeps a draw.io import's own look, which no theme draws.
std::vector<StyleSwatch> style_swatches(
    const Model& model, const Selection& selection, const std::vector<TagLook>& looks);

/// Gives the selected elements and lines the predefined style `tag` of `looks`, as one
/// operation: each gets `tag` after its own tags and loses the other predefined styles whose look
/// sets a key that `tag`'s sets for it (a colour replaces a colour; a tag that only dashes the
/// line stays). When every selected item already has `tag`, it is taken off them instead. Other
/// tags stay. Nothing when nothing changes; an error for a tag not in `looks` or an item that is
/// not in the model.
Result<std::optional<Operation>> tag_look_operation(const Model& model, const Selection& selection,
    const std::vector<TagLook>& looks, const std::string& tag);

/// The name Add gives a new element `id` of a library kind: its id's last part for a kind whose
/// elements draw no name unless one is written (`hide_name`: a UML initial node), so it draws
/// none; otherwise "New " and the kind's label as in a sentence ("New accept event action"), or as
/// written when it is a name or starts with one ("New BigQuery", "New Cloud Run").
std::string new_element_name(const ElementId& id, std::string_view kind_label, bool hide_name);

struct Created {
    ElementId id;
    Operation operation;
};
/// Adds an element of `kind` with an id of its own, which is none of `others`
/// (dsl::names_on_error_lines).
Created create_operation(const Model& model, const std::string& kind,
    const std::optional<ElementId>& parent = { }, const std::optional<std::string>& name = { },
    const std::optional<std::string>& shape = { }, const NameSet& others = { });

/// A relationship from `source` to `target` with the id the text will give it, of the first of
/// `connections` (the libraries' `connects`) that takes the two ends' kinds: `-[er:relates]->`
/// between two entities, `-[fc:annotates]->` to or from a flowchart comment. A connection that
/// takes them only the other way round turns the line round (it runs from the comment). An end that
/// is a line has no kind of element, so only a connection that takes any there takes it; the line
/// needs a name (Session::connect gives it one). `bases` gives the library kinds' bases (the
/// built-in libraries' when empty).
Operation connect_operation(const Model& model, const Endpoint& source, const Endpoint& target,
    const std::optional<std::string>& label = { },
    const std::vector<LineConnection>& connections = { }, const KindBaseResolver& bases = { });

/// The line of `model` that `id` is a part of, for an id only a view's notation draws (drawn_only):
/// `employs` for the box and the two halves a Chen diagram draws of it (`~employs`,
/// `~employs:source`). Nothing for what is no line's part, as the join to an attribute's oval, so
/// that no line can end on it.
[[nodiscard]] std::optional<RelationshipId> written_line(const Model& model, std::string_view id);

/// An inspector's edit of a relationship: `relationship`'s label, classifiers, arrow, tags, style
/// and props (its id says which one), with `name` as its explicit id, or none for an id derived
/// from its endpoints. Naming or unnaming a line can renumber the derived ids of the lines between
/// the same elements after it, as reading the text back would; those move too, with their routes.
/// `renamed` is the relationship's id afterwards. Nullopt when nothing changes; an error when the
/// name is not an identifier or another relationship has it.
Result<std::optional<Operation>> update_relationship_operation(const Model& model,
    const Relationship& relationship, const std::optional<std::string>& name,
    RelationshipId* renamed = nullptr);

/// An element name a rename can start from: in the element's declaration or in a reference to it
/// (the part of a dotted reference under the cursor, so `shop` in `shop.web` is `shop`).
struct RenameTarget {
    /// Empty when the name is a line's.
    ElementId element;
    /// The name as written there.
    dsl::Span span;
    /// A named line (`enrol` in `enrol = a -> b`, `on enrol` or `n -> enrol`) instead of an
    /// element.
    std::optional<RelationshipId> relationship { };
};

/// The operations that give an element or a line a new id, with the ids that follow from it:
/// renaming an element, moving it into another and reconnecting a line (whose derived id follows
/// its ends), and where in the text a rename can start. Each works from the parse: its model, and
/// its source map for what is declared where and which lines the text names. rename_element and
/// rename_line below write a rename into the text. Holds the parse by reference, so the parse must
/// outlive it.
class IdRename {
public:
    explicit IdRename(const dsl::ParseResult& parsed)
        : parsed_(parsed)
    {
    }
    IdRename(dsl::ParseResult&&) = delete;
    IdRename(const dsl::ParseResult&&) = delete;

    /// Moves one end of relationship `id` to `to` (an element, or one of its ports), with the ids
    /// the text gives relationships once it is read back: a named relationship (`calls = a -> b`)
    /// keeps its id; one whose id is derived from its endpoints (`a->b`, `a->b#2`) gets the id of
    /// its new endpoints, and so does any parallel line whose number shifts. `route`s follow the
    /// new ids. nullopt when that end is already at `to`.
    Result<std::optional<Operation>> reconnect(
        const RelationshipId& id, End end, const Endpoint& to) const;

    /// Renames element `id`: `to` replaces the last part of its dotted id (`shop.web` with `store`
    /// becomes `shop.store`), so it stays where it is. Its descendants' ids and every reference to
    /// any of them follow, and so do the ids the text derives from them: relationships without a
    /// name (`shop.web->db`), with their `route`s, and group ids: those declared inside it follow
    /// its path, and any group may renumber (`#2`) as the text numbers repeats. `renamed` is the
    /// element's id afterwards. Nullopt when `to` is its name already; an error when `to` is not an
    /// identifier or a sibling (or a descendant's new id) is taken.
    Result<std::optional<Operation>> change_element_id(
        const ElementId& id, std::string_view to, ElementId* renamed = nullptr) const;

    /// Moves element `id` into `parent`, or with none to the top level, keeping its own name:
    /// `shop.web` moved into `edge` becomes `edge.web`, declared last in `edge`'s body. Its
    /// descendants' ids and every reference to any of them follow, and so do the ids the text
    /// derives from them, as for change_element_id. It leaves the group block it was declared in.
    /// `moved` is its id afterwards. Nullopt when `parent` is its parent already; an error when
    /// either is not found, `parent` is the element or inside it, the element is not declared in
    /// its parent's body (an id that does not follow its parent's), or the new id is taken by an
    /// element, a line or a scenario.
    Result<std::optional<Operation>> move_element(const ElementId& id,
        const std::optional<ElementId>& parent, ElementId* moved = nullptr) const;

    /// Moves element `id` into `group`, declared last in its block, and so into the element that
    /// the group is declared in, as move_element does. With no `group` it leaves those it is in and
    /// keeps its parent. Out of a group and into none, or into one round it, it is declared right
    /// after the block it leaves. Nullopt when `group` is the one it is directly in already; an
    /// error as for move_element, and when there is no such group. A group it leaves empty stays.
    Result<std::optional<Operation>> regroup_element(
        const ElementId& id, const std::optional<GroupId>& group, ElementId* moved = nullptr) const;

    /// Moves element `id` right in front of element `other`, into the same parent and group, as
    /// move_element does. An error as for move_element, and when `other` is not found or is the
    /// element itself or inside it.
    Result<op::MoveElement> move_in_front(const ElementId& id, const ElementId& other) const;
    /// As move_in_front, but right after `other` and what it holds, which may be `id` itself: then
    /// it comes out of it.
    Result<op::MoveElement> move_after(const ElementId& id, const ElementId& other) const;

    /// The element name, or a line's name, at byte `offset` (touching it counts), from the parse's
    /// source map; nothing on anything else, a port included.
    [[nodiscard]] std::optional<RenameTarget> target(std::size_t offset) const;

private:
    /// Where place_element puts an element: in `parent` and there in `group`, in front of `before`
    /// or after `after`, which is in both; else last in one of them that it is not in yet.
    struct Place {
        std::optional<ElementId> parent;
        std::optional<GroupId> group { };
        std::optional<ElementId> before { };
        std::optional<ElementId> after { };
    };
    /// The place beside element `other` for `id`, in its parent and group: see move_in_front.
    [[nodiscard]] Result<Place> beside(const ElementId& id, const ElementId& other) const;
    /// The operation that puts `element` in `place`.
    [[nodiscard]] Result<op::MoveElement> place_element(
        const Element& element, const Place& place) const;

    /// The ids that follow element `id` when it becomes `to`: those of its descendants (an error
    /// when one is taken), the ids of lines without a name that the text derives from their ends,
    /// `lines` being all of them in their order after the change, and group ids, in declaration
    /// order as reading the text back gives them. Groups declared inside the element follow its
    /// path, and any group may renumber (`#2`) as the text numbers repeats.
    [[nodiscard]] std::optional<Error> follow_ids(const ElementId& id, const ElementId& to,
        const std::vector<const Relationship*>& lines,
        std::map<RelationshipId, RelationshipId>& relationships,
        std::map<GroupId, GroupId>& groups_out) const;

    const dsl::ParseResult& parsed_;
};

/// A rename of an element written into the text.
struct ElementRename {
    /// The element's id afterwards.
    ElementId id;
    op::ChangeElementId operation;
    /// The whole edit: `operation`, then the elements that write the element's name in a
    /// compartment, when that changed (a component's `provided "orders"`).
    Operation written;
    dsl::SourceUpdate update;
};
/// Renames element `id` in `source` (`parsed` is its parse), as IdRename::change_element_id
/// describes, patching the declaration and every reference where they are written, and the
/// compartment lines that name it beside a line to it. An error when
/// the patched text would not read back as the renamed model: a name the grammar reads as a
/// keyword there, or one that a reference elsewhere would then resolve to instead. Nullopt when
/// `to` is the element's name already.
Result<std::optional<ElementRename>> rename_element(std::string_view source,
    const dsl::ParseResult& parsed, const ElementId& id, std::string_view to);

/// Why relationship `existing` cannot be given `name`: not a name, taken by a line or an element,
/// a kind's name or `tag`, or (with no name) a line that something names, or that a view routes or
/// connects and could not tell by its ends. Nor a name that a view would read as an element where
/// it routes or connects a line that ends on this one. Nothing when it can; a missing `name`
/// derives its id from its ends.
std::optional<Error> relationship_name_problem(
    const Model& model, const Relationship& existing, const std::optional<std::string>& name);

/// Why the decoration at `index` of `view` cannot be given `name` (empty: none): not a name, one of
/// another decoration, or the id of an element that the view's text would mean by it; or an arrow
/// ends at the decoration, which then keeps a name. Nothing when it can (op::ReplaceDecoration).
std::optional<Error> decoration_name_problem(
    const Model& model, const View& view, std::size_t index, std::string_view name);

/// Renames the named line `id` to `to` in `source` (`parsed` is its parse), in its declaration and
/// wherever an end or an `on` names it. An error when `to` is not a name, is taken, or the patched
/// text would not read back as the renamed model; nullopt when `to` is its name already.
Result<std::optional<dsl::SourceUpdate>> rename_line(std::string_view source,
    const dsl::ParseResult& parsed, const RelationshipId& id, std::string_view to);

/// A change to a `group` block of a text, and the group's id once it is made: the text derives it
/// from the names and the order of its groups (`Backend`, `Backend/Data`, `Backend#2`).
struct GroupChange {
    GroupId id;
    Operation operation;
};
/// What puts the selected elements and groups of `parsed`'s text in a new group named `name`, where
/// the first of them is declared (op::GroupElements). A selected group goes in the new one, and
/// what is in another selected element or group goes with that. The selection's lines and
/// decorations stay as they are. An error when it holds no element or group, or some that are in
/// different containers or groups: a `group` block is in one body. An error too for a name with
/// nothing in it.
Result<GroupChange> group_operation(
    const dsl::ParseResult& parsed, const Selection& selection, std::string_view name);
/// What dissolves the selected groups: what is in them stays, in the group round them that does, if
/// there is one. One op::Ungroup, or a batch of them when some of the groups are in others: the
/// outer ones first, so the text can be changed in place. An error when the selection holds no
/// group.
Result<Operation> ungroup_operation(const dsl::ParseResult& parsed, const Selection& selection);
/// What changes a group's name (op::RenameGroup); nullopt when it has that name already, and an
/// error for a name with nothing in it.
Result<std::optional<GroupChange>> rename_group_operation(
    const dsl::ParseResult& parsed, const GroupId& id, std::string_view name);

/// An inspector field whose value an edit would refuse, and why.
struct FieldProblem {
    /// The field: `id`, `kind`, `shape`, `style` or `on` of an element, `name`, `kind` or `style`
    /// of a relationship.
    std::string field;
    std::string message;
    bool operator==(const FieldProblem&) const = default;
};

/// Why `kind` cannot be an element's or a line's kind: it is the name of an element (at any level
/// of nesting), a named line or a scenario, and a kind's name is not an id. Nothing when it can.
std::optional<std::string> kind_name_problem(const Model& model, std::string_view kind);

/// What an inspector's edit of an element would refuse, field by field, without changing
/// anything, so a shell can mark those fields while they are typed in. `edited` is the element
/// with the typed fields applied (its id still the one it has), `local_id` the trimmed Id field:
/// `id` when rename_element would refuse it (not a name, a sibling's, or one the text would read
/// differently), and `kind`, `shape`, `style` and `on` when updating the element would (see
/// op::UpdateElement), and `compartments` when a line is in a compartment the kind lacks, which
/// `kinds` (the document's library kinds) tells for a library's kind. Empty when the whole edit
/// applies.
std::vector<FieldProblem> element_problems(std::string_view source, const dsl::ParseResult& parsed,
    const Element& edited, std::string_view local_id, const KindResolver& kinds = { });
/// Why rename_element would refuse to rename element `id` to `local_id`, or nothing: the `id`
/// problem of element_problems. A dry run of the rename (a patch and a parse of the text) when
/// `local_id` is a free name other than the element's own, so a shell typing in the Id field may
/// keep the answer for as long as the text and the field stay the same.
std::optional<std::string> element_id_problem(std::string_view source,
    const dsl::ParseResult& parsed, const ElementId& id, std::string_view local_id);

/// The same for a relationship: `name` when update_relationship_operation would refuse it, and
/// `kind` and `style` when updating the relationship would.
std::vector<FieldProblem> relationship_problems(
    const Model& model, const Relationship& edited, const std::optional<std::string>& name);

/// Deletes a selection: relationships first, then the outermost selected elements. A selected
/// group goes with its elements and the groups inside it (innermost first, and of siblings the
/// later one first, so a `G#2` is not renumbered before its turn); a line written in its block
/// stays. The selected decorations are those of view `view`, removed before anything else (an
/// element's removal takes the decorations attached to it, which would renumber them).
std::optional<Operation> delete_operation(
    const Model& model, const Selection& selection, std::string_view view = { });

/// Adds `view id { include * }` (`of scope` when set) after the other views. `declared` is the
/// model as the text has it: when the text declares no view, the view the document is drawn in
/// (`view default`) is written out first, so it stays. An error when `id` is not a name or is
/// taken.
Result<Operation> add_view_operation(
    const Model& declared, const ViewId& id, const std::optional<ElementId>& scope = { });

/// Annotate: adds a note, text, box or legend to view `view`, where the palette puts it. A note
/// goes beside the one element `selected` holds (`right of`, with its dashed line), else at `at`,
/// the point it was dropped at, else stacks on the right. A box goes around the elements `selected`
/// holds, else at `at` (or 0, 0 without it) with a size of its own. A text and a legend take their
/// default places. A view the text does not write yet (`default`, or a scenario's own view) is
/// written out when the session applies it (Session::apply), in the same change. `at` is where the
/// decoration's top-left corner goes, in diagram units, rounded to whole units as a drag rounds
/// them; elements `selected` names that the model lacks, or names twice, are left out. An error
/// when the view does not exist or `at` is not finite.
Result<Operation> add_decoration_operation(const Model& declared, const ViewId& view,
    DecorationKind kind, const std::vector<ElementId>& selected,
    const std::optional<Point>& at = { });

/// Makes view `view` draw those of `elements` it leaves out, by adding them to its `include`: what
/// Add Shape puts into a view that lists its elements. Nothing when the view draws them all, when
/// its `exclude` takes them (it always wins), or when it is a scenario's view without `include`,
/// which draws the participants its steps name and would stop doing so with a list.
[[nodiscard]] std::optional<Operation> show_in_view_operation(const Model& model,
    std::string_view view, const std::vector<ElementId>& elements,
    const KindBaseResolver& library = { });

/// Remove from This View: leaves the selected elements, those of the selected groups, and what
/// Delete would take with them (what is inside them or on their edges) out of view `view`; the
/// model and the other views keep them. A name goes from the view's `include`, and an element the
/// view still draws (picked by `*`, a kind or a tag) is added to `exclude`, a container without
/// what is inside it, which its name covers. An `include` that would be left empty stays, since
/// without one the view shows everything, and its elements are excluded. What the view says about
/// them only goes too: their pins, sizes and turns, the routes of their lines, their names in an
/// `align` or an `order`, the notes beside them and the boxes around them alone. A line drawn as
/// connectors keeps its `connector` while one end is left, which draws it as an off-page connector.
/// The view's selected decorations, which only it has, are removed. Nullopt when the view draws
/// nothing of the selection; an error when the view does not exist, or when the selection is only
/// boxes its notation draws for lines, which a view cannot leave out.
Result<std::optional<Operation>> remove_from_view_operation(const Model& model,
    std::string_view view, const Selection& selection, const KindBaseResolver& library = { });

/// Removes view `id` from the text; an error when it is the document's only view.
Result<Operation> remove_view_operation(const Model& declared, const ViewId& id);

/// Gives view `id` the id `to`, where it stands. The implied `view default` of a text without
/// views is written out under its new id. Nullopt when the id stays; an error when `to` is not a
/// name or another view has it.
Result<std::optional<Operation>> rename_view_operation(
    const Model& declared, const ViewId& id, const ViewId& to);

/// Elements a drop of `id` can be placed against: those of `visible` in the same box as it in the
/// layout graph (the same container or group, or the top level), containers too, `id` itself
/// not. A pin beside an element in another box would tie two levels together. A port is none
/// (`ports`, as ResolvedView::ports has them).
std::vector<ElementId> drop_candidates(const LayoutGraph& graph,
    const std::vector<ElementId>& visible, const ElementId& id, const NameSet& ports = { });

/// A laid-out, rendered view.
struct ViewRender {
    ResolvedView view;
    Geometry geometry;
    SvgScene scene;
    /// In a `layout fixed` view, the elements drawn smaller than their boxes (diamonds, ellipses,
    /// circles), each with its outline: a line's end dragged along the border follows it. Empty in
    /// the others, where the layout places every end.
    std::vector<std::pair<ElementId, NodeOutline>> outlines;
    /// In a `layout fixed` view, the ends of its lines that cannot be fixed on a box
    /// (Session::fix_end). Empty in the others, where no end can.
    std::vector<std::pair<RelationshipId, End>> placed_ends;
};

/// What a drag can move into or out of a container in a rendered view (Session::reparent), as
/// every canvas reads it.
struct ReparentRoles {
    /// Elements that stay where they are: drawn on another element's edge or on a line (`on`), or
    /// anchored on their parent (an adornment).
    std::set<ElementId, std::less<>> attached;
    /// The containers a node can be dropped into: each parent of a drawn child other than a port,
    /// an adornment or a table's row.
    std::set<ElementId, std::less<>> holders;
};
/// Those roles in a rendered view.
ReparentRoles reparent_roles(const ViewRender& render);

/// The drawn elements a `rotate` does not turn, so no canvas offers to: ports and a table's rows,
/// which go with their owners, boxes a notation draws for lines, boxes drawn only round what is
/// `in` them, arcs drawn across lines, containers inside kMaxTurnedDepth turned ones, and every
/// element of a sequence.
[[nodiscard]] std::vector<ElementId> unturnable(const ViewRender& render);

/// The UML interfaces a rendered view draws as a ball, a socket or both (SvgScene::
/// interface_symbols): one dragged onto another joins them (Session::join_interfaces), as every
/// canvas reads it, unless both are only provided or both only required (joining_connects).
[[nodiscard]] std::set<ElementId, std::less<>> joinable_interfaces(const ViewRender& render);

/// Whether an interface drawn with `dropped`'s lines, joined to one drawn with `onto`'s, connects
/// anything: not when both are only provided (two balls) or both only required (two sockets).
/// UML lets several elements provide one interface, but such a join puts nothing on its other side.
/// The web canvas has a copy, joiningConnects in src/wasm/src/index.ts.
[[nodiscard]] constexpr bool joining_connects(InterfaceSides dropped, InterfaceSides onto)
{
    const bool one_sided = dropped.provided != dropped.required;
    return !one_sided || dropped.provided != onto.provided || dropped.required != onto.required;
}

/// An id for a new scenario that add_scenario_operation accepts (no element, line, scenario,
/// kind, style block, message or view of `declared` has it): `scenario1`, `scenario2`, … None of
/// `others` (dsl::names_on_error_lines).
ElementId fresh_scenario_id(const Model& declared, const NameSet& others = { });

/// Adds `id = scenario { … }` at the end of the model block: a new sequence diagram, which the
/// document draws in a view of the same name (with_default_view). Its first step is a message
/// between two boxes `current` draws that a lifeline can stand for (not a port, an adornment or a
/// table's row), those that hold none of the others first; without `current`, two top-level
/// elements of the model. With fewer than two, it has no steps. An error when `id` is not a name
/// or is taken: by an element, a line, a scenario, a kind, a style block, a message or a view.
Result<Operation> add_scenario_operation(
    const Model& declared, const ElementId& id, const ViewRender* current);

/// A `group "…" { }` block a rendered view draws as a box, as every canvas selects it.
struct DrawnGroup {
    GroupId id;
    /// Its label (Group::name).
    std::string name;
    /// Its box's key in Geometry::nodes (group_node_id).
    std::string node;
    /// The group it is directly in (Group::parent).
    std::optional<GroupId> parent;
    /// The drawn elements declared directly in it, in the view's order.
    std::vector<ElementId> elements;
    /// The elements a drag of the group moves: the drawn elements declared in it or in a group
    /// inside it, and every drawn element inside those, in the view's order.
    std::vector<ElementId> members;
};
/// The groups `render` draws a box for, outermost first.
std::vector<DrawnGroup> drawn_groups(const ViewRender& render);

/// A note, text, box, legend or arrow a rendered view draws, as every canvas selects and moves it.
struct DrawnDecoration {
    std::size_t index = 0; ///< in View::decorations
    DecorationKind kind = DecorationKind::Note;
    Box box;
    /// A note, text or legend, drawn over the nodes; a box is drawn behind them.
    bool front = false;
    /// Not a box drawn `around` elements, which goes with them (ViewEdit::move_decoration).
    bool movable = false;
    /// Written `at` a point, where its corner stays when it is resized; the others are placed
    /// again.
    bool pinned = false;
    /// What a screen reader calls it: its text, else its name, else what it is (`Legend`).
    std::string name;
    /// The elements it is placed by, so it moves when they do: the one it is placed beside
    /// (`right of api`), those a box is drawn `around`, or those an arrow ends at. None for one
    /// placed `at` a point.
    std::vector<ElementId> follows { };
    /// An arrow's line, from its start to its end; empty for the others.
    std::vector<Point> points { };
    /// An arrow's two ends, its start first; empty for the others.
    std::vector<ArrowTarget> ends { };
};
/// The decorations `render` draws, in the view's order.
std::vector<DrawnDecoration> drawn_decorations(const ViewRender& render);

/// Library shapes, kinds and themes for a model: hosts resolve the libraries it uses (built-in,
/// loaded, installed). A provider that returns only a ShapeResolver still works.
using ShapeProvider = std::function<LibraryArt(const Model&)>;

/// What changed in a session, as listeners hear it.
struct SessionEvent {
    enum class Kind {
        /// The text changed: the host set it (`update` is null), or an operation or a gesture
        /// patched it.
        Source,
        /// Library shapes or imported files were read again; views look different, the text did not
        /// change.
        Libraries,
    };
    Kind kind = Kind::Source;
    /// The text before the change (for `Source`).
    std::string_view before;
    const dsl::SourceUpdate* update = nullptr;
};

class Session {
public:
    using Listener = std::function<void(const SessionEvent&)>;

    /// A session on this text, which is parsed at once. `shapes` finds the drawings of a model's
    /// libraries.
    explicit Session(std::string source = "", ShapeProvider shapes = { });

    /// Hears every change after it is made (the session is already in its new state). One listener;
    /// pass {} to stop.
    void set_listener(Listener listener) { listener_ = std::move(listener); }

    /// Re-resolves library shapes (after the host made more libraries available).
    void refresh_libraries();

    /// What the text is parsed with for a model's libraries (library::parse_options of the
    /// libraries the host resolves for it), asked again when the library imports change: the facts
    /// of a library on disk are then read and checked as a built-in library's are. Asks now, and
    /// parses again only when the text gets options or was parsed with others; an empty provider
    /// stops asking, and the text is read without options.
    using ParseOptionsProvider = std::function<std::optional<dsl::ParseOptions>(const Model&)>;
    void set_parse_options(ParseOptionsProvider provider);

    /// Where the text lives and how the files its `import` lines name are read (ParseOptions::file
    /// and ParseOptions::imports): reads the text again with them. Without a reader, an import is
    /// an error. Imported files are read and lowered once, and kept for later edits until
    /// reload_imports (or new libraries) reads them again.
    void set_imports(std::string file, dsl::ImportReader reader);
    /// Reads the text again, and its imported files from the reader: after one of them changed on
    /// disk (dsl::ParseResult::imported_files).
    void reload_imports();
    /// Whether the text's diagnostics include the notation check's warnings
    /// (dsl::notation_warnings): the apps' Check Notation setting, off by default. Setting it
    /// changes `parsed().diagnostics` at once, without parsing again or telling the listener: the
    /// host shows the diagnostics again.
    void set_check_notation(bool on);
    /// Whether the notation check's warnings are among the diagnostics.
    [[nodiscard]] bool check_notation() const { return check_notation_; }

    /// How many times the session parsed its text: once per edit, which tests guard.
    [[nodiscard]] std::size_t parse_count() const { return parses_; }
    /// How many times the session has laid a view out, for tests of what a gesture costs.
    [[nodiscard]] std::size_t layout_count() const { return layouts_; }
    /// The document's text as it stands.
    [[nodiscard]] const std::string& source() const { return source_; }
    /// What the text was last read as.
    [[nodiscard]] const dsl::ParseResult& parsed() const { return parsed_; }
    /// The model with an implicit view of everything when the text declares none.
    [[nodiscard]] const Model& model() const { return model_; }
    /// What the model's libraries give the renderer, as of the last change.
    [[nodiscard]] const LibraryArt& art() const { return art_; }

    /// Replaces the text (typing in the editor); layouts are kept as starting points.
    void set_source(std::string source);

    /// Lays out and renders a view, starting from its last layout so small edits stay put.
    /// Without `in_notation`, the view is drawn in its libraries' own drawing, whatever its
    /// `notation` (the draw.io export of a notation that changes which elements and lines there
    /// are). Without `turned`, its elements are drawn upright, whatever it rotates (drop_turns).
    Result<ViewRender> render(
        std::string_view view_id, bool in_notation = true, bool turned = true);

    /// Applies an operation to the text; the session moves to the new text. When it gives an
    /// element another name, a component's compartment line that names it beside a line to it
    /// (`provided "IOrders"`) follows, in the same edit.
    Result<dsl::SourceUpdate> apply(const Operation& op);

    /// Applies `op`, which adds elements, and makes view `view_id` draw those of `elements` it
    /// would leave out (show_in_view_operation), as one change.
    Result<dsl::SourceUpdate> apply_shown(
        Operation op, std::string_view view_id, const std::vector<ElementId>& elements);

    /// The hint a drop would write, without writing it (for a preview while dragging).
    Result<std::optional<LayoutHint>> drop_hint(
        std::string_view view_id, const ElementId& id, const Box& dropped, bool freeform = false);
    /// A standalone SVG document of a view as last rendered (rendering it first if needed).
    Result<std::string> export_svg(std::string_view view_id);

    // Gestures. Each returns the text update, or nullopt when the gesture changes nothing.
    /// Writes what dropping an element on `dropped` means: in an automatic layout a hint
    /// (drop_hint), and in a fixed one a pin where it now is.
    Result<std::optional<dsl::SourceUpdate>> drop(
        std::string_view view_id, const ElementId& id, const Box& dropped, bool freeform = false);
    /// Draws a line from one element, port or line to another. A line at an end that has no name is
    /// given one, from its label or else its ends, since the text says such an end by its name
    /// (`calls = a -> b`, `c -> calls`); SourceUpdate::renamed_lines has its id before and after.
    /// An error for a line another file declares (the text names only its own lines at an end), for
    /// one whose name is an element's too, and for one line at both ends. The box and the halves a
    /// view's notation draws for a line (Chen's diamond) are that line (written_line).
    Result<dsl::SourceUpdate> connect(const Endpoint& source, const Endpoint& target,
        const std::optional<std::string>& label = { });
    /// The same between two elements or ports.
    Result<dsl::SourceUpdate> connect(const ElementId& source, const ElementId& target,
        const std::optional<std::string>& label = { })
    {
        return connect(Endpoint { source }, Endpoint { target }, label);
    }
    /// Where Add puts a new element of `kind` in view `view_id` while `selected` is the one element
    /// selected, when the kind is drawn as a row (an ER attribute): into `selected` when the view
    /// draws it as a table (an entity), beside it (in its parent) when it is a row. A port (a kind
    /// built on `port`, such as a UML pin) goes on `selected`, or beside it when it is a port;
    /// nothing otherwise, and Add uses the view's scope. Whether the new element is drawn as a row
    /// is the session's libraries' to say, so Add writes the `import` of a library the document
    /// does not use yet before it asks. Style rules on the new element's kind are not looked at.
    [[nodiscard]] std::optional<ElementId> row_parent(std::string_view view_id,
        const std::string& kind, const std::optional<ElementId>& selected) const;
    /// Whether element `id` is a port: its kind is `port`, or built on it in the document or in a
    /// library it uses.
    [[nodiscard]] bool is_port(const ElementId& id) const;
    /// Whether element `id` can contain other elements (dd::can_contain); false for an unknown id.
    [[nodiscard]] bool can_contain(const ElementId& id) const;
    /// The elements a rendered view draws that can't contain others, ports among them: no drop
    /// goes into one, as every canvas reads it.
    [[nodiscard]] std::vector<ElementId> closed_to_drops(const ViewRender& render) const;
    /// Whether element `id` is drawn with a body apart from its header or tab, which its `bodyFill`
    /// colours (render::takes_body_fill): a frame, a swimlane, or a UML container, or an
    /// element with compartment lines, that holds elements other than its ports. What it holds is
    /// the model's, not one view's: a style applies in every view, so a package whose children a
    /// view leaves out still offers it.
    [[nodiscard]] bool takes_body_fill(const ElementId& id) const;
    /// A new element of `kind` (in `parent`, named `name`, drawn as `shape`), which view `view_id`,
    /// when given, draws unless its `exclude` takes it (apply_shown). An error for a parent that is
    /// a port, which holds nothing.
    Result<std::pair<ElementId, dsl::SourceUpdate>> create(const std::string& kind,
        const std::optional<ElementId>& parent = { }, const std::optional<std::string>& name = { },
        const std::optional<std::string>& shape = { }, std::string_view view_id = { });
    /// Add Provided Interface and Add Required Interface: a new `uml:interface` beside `owner` (a
    /// port's beside the port's owner, since a port holds nothing) and a line from `owner` to it,
    /// `uml:provides` (drawn as a ball) or `uml:requires` (a socket), in the alias the document
    /// gives the uml library; with `import "uml"` first when it uses none. View `view_id`, when
    /// given, draws the interface, as `create` has it. One change; the id is the interface's.
    Result<std::pair<ElementId, dsl::SourceUpdate>> add_interface(
        const ElementId& owner, bool provided, std::string_view view_id = { });
    /// Whether `relationship` is a `uml:provides` or `uml:requires` line, which
    /// switch_interface_line takes.
    [[nodiscard]] bool is_interface_line(const RelationshipId& relationship) const;
    /// Provided ⇄ Required: a `uml:provides` line becomes `uml:requires`, or back. Any other line
    /// is refused.
    Result<dsl::SourceUpdate> switch_interface_line(const RelationshipId& relationship);
    /// An interface view `view_id` draws as a ball or a socket (joinable_interfaces) dropped on
    /// another: every line that ends at `dropped` and comes down to `uml:provides` or
    /// `uml:requires` moves to `onto`, except one that repeats a line already there word for word,
    /// with no name and nothing on it, which goes. Then `dropped` goes too when that takes nothing
    /// else with it: only its own `pin` and `size`, and its `include` in `view_id` (see
    /// stands_alone in the source). One change. An error when either is not drawn so, when they are
    /// the same, when the view draws both only provided or both only required (joining_connects:
    /// the join would connect nothing), or when no such line ends at `dropped`.
    Result<dsl::SourceUpdate> join_interfaces(
        std::string_view view_id, const ElementId& dropped, const ElementId& onto);
    /// Deletes a selection (delete_operation); its decorations are view `view`'s.
    Result<std::optional<dsl::SourceUpdate>> remove(
        const Selection& selection, std::string_view view = { });
    /// Remove from This View: leaves the selection out of view `view_id`, and in the model and the
    /// other views (remove_from_view_operation); nullopt when the view draws none of it.
    Result<std::optional<dsl::SourceUpdate>> remove_from_view(
        std::string_view view_id, const Selection& selection);
    /// Several elements dragged together by `offset`, one change (see ViewEdit::move).
    Result<std::optional<dsl::SourceUpdate>> move(
        std::string_view view_id, const std::vector<ElementId>& ids, Point offset);
    /// An arrow drawn on the canvas between decorations (ViewEdit::draw_arrow).
    Result<dsl::SourceUpdate> draw_arrow(
        std::string_view view_id, const ArrowTarget& from, const ArrowTarget& to);
    /// An end of an arrow moved onto another element or decoration (ViewEdit::reconnect_arrow).
    Result<std::optional<dsl::SourceUpdate>> reconnect_arrow(
        std::string_view view_id, std::size_t index, End end, const ArrowTarget& onto);
    /// A note, text, box or legend dragged on the canvas (ViewEdit::move_decoration).
    Result<std::optional<dsl::SourceUpdate>> move_decoration(
        std::string_view view_id, std::size_t index, Point at);
    /// One resized by a corner handle (ViewEdit::resize_decoration).
    Result<std::optional<dsl::SourceUpdate>> resize_decoration(
        std::string_view view_id, std::size_t index, const Box& box);
    /// One sized to fit its content (ViewEdit::fit_decoration).
    Result<std::optional<dsl::SourceUpdate>> fit_decoration(
        std::string_view view_id, std::size_t index);
    /// One dropped on an element (ViewEdit::attach_decoration).
    Result<std::optional<dsl::SourceUpdate>> attach_decoration(
        std::string_view view_id, std::size_t index, const ElementId& element, Placement side);
    /// A resize. In a `layout fixed` view it pins `id` at `box`, size included
    /// (`pin id at X, Y size W, H`); in a view laid out automatically it sets the size the layout
    /// gives the element (`size id W, H`) and the layout places it.
    Result<std::optional<dsl::SourceUpdate>> resize(
        std::string_view view_id, const ElementId& id, const Box& box);
    /// Sizes elements to fit their content (see `ViewEdit::fit`).
    Result<std::optional<dsl::SourceUpdate>> fit(
        std::string_view view_id, const std::vector<ElementId>& ids);
    /// Turns `id` by `degrees` clockwise in any view (`rotate id D`; 0 removes it).
    Result<std::optional<dsl::SourceUpdate>> rotate(
        std::string_view view_id, const ElementId& id, double degrees);
    /// Dragged bend points in a `layout fixed` view: `route name via …` or `route a -> b via …`
    /// (see `ViewEdit::route`).
    Result<std::optional<dsl::SourceUpdate>> reroute(std::string_view view_id,
        const RelationshipId& relationship, const std::vector<Point>& points);
    /// Where an end of a line meets the border of its box in a `layout fixed` view, dragged along
    /// it: `route name from 1, 0.25`, or without it when `at` is nullopt (see `ViewEdit::fix_end`).
    /// Nothing for an end that has no place of its own on a box (`ViewRender::placed_ends`): at a
    /// port (a `from` there would move the port), at the circle of a category set the line is in,
    /// of a line of a table's row, of a line that ends on a line, or of a line from an element to
    /// itself.
    Result<std::optional<dsl::SourceUpdate>> fix_end(std::string_view view_id,
        const RelationshipId& relationship, End end, const std::optional<Point>& at);
    /// Draws a line as connectors labelled `label`, or as a line again (see `ViewEdit::connector`).
    Result<std::optional<dsl::SourceUpdate>> set_connector(std::string_view view_id,
        const RelationshipId& relationship, const std::optional<std::string>& label);
    struct Reconnected {
        /// The relationship's id afterwards, which differs when it was derived from its endpoints.
        RelationshipId id;
        dsl::SourceUpdate update;
    };
    /// Moves one end of a relationship to another element, port or line (see IdRename::reconnect),
    /// which takes a name when it is a line without one, as in `connect`. Where a view's route
    /// fixes that end, it lets it go: the place was chosen on the box it leaves. Nothing for a line
    /// dropped on itself, or for what only the view's notation draws. An error for a line whose
    /// name is an element's where the moved line is declared, and for the line its other end is on.
    Result<std::optional<Reconnected>> reconnect(
        const RelationshipId& id, End end, const Endpoint& to);
    struct Reparented {
        /// The element's id afterwards (`edge.web` for `shop.web` moved into `edge`).
        ElementId id;
        dsl::SourceUpdate update;
    };
    /// Moves an element into another one, or with no `parent` to the top level (see
    /// IdRename::move_element), as one change. The layout places it in its new container: the hints
    /// that placed it (see ViewEdit::unplace) go from this view, and from every other view that now
    /// draws it in another container. A `layout fixed` view pins it where it was `dropped` in it
    /// (diagram units). A group that is left with nothing in it is dissolved. When the text cannot
    /// write those hints in place, the move alone is written. Last layouts follow the new ids. A
    /// box a notation draws for a line, an adornment, and an element in `parent` already (a
    /// notation can draw it elsewhere) are dropped instead (`drop`, with `freeform`), and `id` is
    /// theirs. An error for an element that is not in the model, a port, which stays on its
    /// element, a port as the parent, and a move the text cannot write in place (a reference the
    /// moved name would hide, a scenario inside it that a view names), which is refused as such a
    /// rename is rather than printing the whole file.
    Result<std::optional<Reparented>> reparent(std::string_view view_id, const ElementId& id,
        const std::optional<ElementId>& parent, const std::optional<Box>& dropped = { },
        bool freeform = true);
    /// Moves an element into `group`, and so into the element that group is declared in, or with
    /// none out of the groups it is in (see IdRename::regroup_element), as one change. It is placed
    /// as `reparent` places it, in this view: another one that draws it in the same element keeps
    /// its hints. Refuses and drops what `reparent` does, and refuses a table's row. Like
    /// `reparent`, it dissolves a group that is left with nothing in it.
    Result<std::optional<Reparented>> regroup(std::string_view view_id, const ElementId& id,
        const std::optional<GroupId>& group, const std::optional<Box>& dropped = { },
        bool freeform = true);
    /// The ways `reorder` can move an element of view `view_id` now: `Up` and `Down` when another
    /// one is there to pass, `In` when a row has a row above it that can hold it, and `Out` for a
    /// row set in under another. None for an element the view does not draw, or draws only for a
    /// line or as another one's adornment, for one that an imported file declares, and in a
    /// sequence, whose steps order the lifelines.
    [[nodiscard]] std::vector<Reorder> reorders(std::string_view view_id, const ElementId& id);
    /// Moves an element in the text by one place, as one change. `Up` and `Down` pass the nearest
    /// one before or after it in the same body and group that the view draws as it draws this one:
    /// a table's row passes a row, a port one on the same side of its element, a lane a lane, and a
    /// box one in the same lanes. `In` puts a row last in the row above it, and `Out` puts it right
    /// after the one it is in. The hints of view `view_id` that the drawing no longer keeps go
    /// with the move. Nullopt when `reorders` does not offer `way`; an error when the text cannot
    /// write it in place.
    Result<std::optional<Reparented>> reorder(
        std::string_view view_id, const ElementId& id, Reorder way);
    /// Moves view `id` in the text past view `past`, another one, as one change: right after it
    /// when `id` comes first of the two, else right in front of it. An error for a view that the
    /// text does not write, and when the text cannot write it in place.
    Result<dsl::SourceUpdate> move_view(const ViewId& id, const ViewId& past);
    /// Gives scenario `id` the title `title`, without the space around it, as one change; nullopt
    /// when it has it already. An empty one gives it its own name as its title, which an edit
    /// does not write. An error when there is no such scenario or another file declares
    /// it.
    Result<std::optional<dsl::SourceUpdate>> set_scenario_title(
        const ElementId& id, std::string_view title);
    /// Removes scenario `id` and the views that draw it, as one change. An error when there is no
    /// such scenario, when another file declares it, and when the text cannot write it in place.
    Result<dsl::SourceUpdate> remove_scenario(const ElementId& id);
    struct Regrouped {
        /// The group's id afterwards.
        GroupId id;
        dsl::SourceUpdate update;
    };
    /// Puts the selected elements and groups in a new group named `name` (see group_operation), as
    /// one change. An error also for a port, a table's row in view `view_id` and what only its
    /// notation draws, which cannot be in a group of their own, and for a text that cannot be
    /// changed in place: the whole file would be printed again. Last layouts follow the ids that
    /// change.
    Result<Regrouped> group(
        std::string_view view_id, const Selection& selection, std::string_view name);
    /// Dissolves the selected groups (see ungroup_operation), as one change; errors as for `group`.
    Result<dsl::SourceUpdate> ungroup(const Selection& selection);
    /// Changes a group's name (see rename_group_operation); nullopt when it has it already.
    Result<std::optional<Regrouped>> rename_group(const GroupId& id, std::string_view name);
    /// Tells the layout where to put the selected elements (see ViewEdit::layer), as one change
    /// that leaves out the older hints in its way. Nothing when no line would change. An error,
    /// changing nothing, also when the layout cannot do what the new line says.
    Result<std::optional<dsl::SourceUpdate>> layer(std::string_view view_id, LayerCommand command,
        const std::vector<ElementId>& ids, const std::optional<std::string>& tag = { });
    /// What the layer menu offers for the selected elements (see ViewEdit::layer_choices).
    [[nodiscard]] std::vector<LayerChoice> layer_choices(
        std::string_view view_id, const std::vector<ElementId>& ids) const;
    /// The predefined styles view `view_id` offers (see view_tag_looks).
    [[nodiscard]] std::vector<TagLook> tag_looks(std::string_view view_id) const;
    /// Gives the selection the predefined style `tag` of view `view_id` (see tag_look_operation);
    /// nullopt when nothing changes.
    Result<std::optional<dsl::SourceUpdate>> set_tag_look(
        std::string_view view_id, const Selection& selection, const std::string& tag);
    /// Sets an element's kind, name, classifiers, shape, tags, description, style and props to
    /// `element`'s (an inspector's edit); nullopt when they are already so. What `apply` says of
    /// names holds here too.
    Result<std::optional<dsl::SourceUpdate>> update_element(const Element& element);
    /// Renames an element, every reference to it and the ids derived from it (see rename_element);
    /// on an error nothing changes. Last layouts follow the new ids, so the diagram stays as it was
    /// drawn.
    Result<std::optional<ElementRename>> rename_element(const ElementId& id, std::string_view to);
    /// A steps panel's edit of scenario `id` (see edit_scenario_steps); nullopt when it changes
    /// nothing.
    Result<std::optional<StepChange>> edit_steps(std::string_view id, StepEdit edit,
        std::optional<std::size_t> row, std::string_view text = { });
    /// A sequence view's canvas edit of scenario `id` (see edit_scenario_on_canvas); nullopt when
    /// it changes nothing.
    Result<std::optional<StepChange>> edit_steps_on_canvas(
        std::string_view id, const StepGesture& gesture);
    /// Sets a relationship's label, classifiers, arrow, tags, style, props and name (see
    /// update_relationship_operation); `renamed` is its id afterwards.
    Result<std::optional<dsl::SourceUpdate>> update_relationship(const Relationship& relationship,
        const std::optional<std::string>& name, RelationshipId* renamed = nullptr);

private:
    /// Applies what a gesture came to, or passes on its error; nothing when it changes nothing.
    Result<std::optional<dsl::SourceUpdate>> apply_change(
        const Result<std::optional<Operation>>& change);
    /// Why an element of `kind` cannot be inside `parent`: a port, or a kind that can't contain
    /// others (a port still sits on its edge). Nothing when it can, or `parent` is unknown.
    [[nodiscard]] std::optional<Error> containment_problem(
        const ElementId& parent, const std::string& kind) const;
    /// Reads the text again, and works out what follows from it: the model, the warnings and the
    /// drawings.
    void reparse();
    /// Adds the notation check's warnings to `parsed_` when the setting is on.
    void check_notation_now();
    /// Asks the provider for the options of `model`'s libraries; true when the text must be parsed
    /// again (it had options before or has them now).
    bool ask_parse_options(const Model& model);
    /// Empties the imported files kept between parses (dsl::ParseOptions::keep_imports).
    void forget_imports();
    /// Keeps only the imported files `parsed` read.
    void keep_imports_of(const dsl::ParseResult& parsed);
    /// `source_` parsed once, with the options of its library imports (set_parse_options): those
    /// last asked for when the lines are the same, else the provider's. Counted in `parses_`.
    dsl::ParseResult parse_with_options();
    /// What `apply` would make of `requested`, changing nothing: the operation as written (with any
    /// implied view written out first, and the written names that follow an element's new name) and
    /// its update of the text.
    Result<std::pair<Operation, dsl::SourceUpdate>> prepare(const Operation& requested) const;
    /// Renames, in every last layout, element `id` (as it becomes `to`) and its descendants, and
    /// the lines and groups whose ids follow it, so the next layout starts from where everything
    /// was.
    void follow_in_layouts(const ElementId& id, const ElementId& to,
        const std::map<RelationshipId, RelationshipId>& relationships,
        const std::map<GroupId, GroupId>& groups);
    /// The same for the lines and groups alone.
    void follow_in_layouts(const std::map<RelationshipId, RelationshipId>& relationships,
        const std::map<GroupId, GroupId>& groups);
    /// Writes a change to groups, which `op` is or holds. An error when the text cannot be changed
    /// in place.
    Result<dsl::SourceUpdate> apply_to_groups(const Operation& op);
    /// The view's last layout, laying it out first if it has none yet.
    Result<const Geometry*> last_geometry(std::string_view view_id);
    /// Library shapes for the current model, resolved again when its library imports change.
    void update_shapes(bool force = false);
    /// Whether the view's last layout placed `id` as a table's row (Geometry::row_tables): no
    /// gesture moves, sizes or turns one, and a line from one takes no bend points.
    [[nodiscard]] bool placed_row(std::string_view view_id, const ElementId& id);
    /// Those that `reorder` moves an element past: the nearest before it and after it in the text.
    struct TextNeighbours {
        std::optional<ElementId> before, after;
    };
    /// The neighbours of `id`: neither when the view does not place it by the text's order.
    [[nodiscard]] TextNeighbours neighbours_in_text(std::string_view view_id, const ElementId& id);
    /// What `reorder` can do with element `id` between `neighbours`: see reorders.
    [[nodiscard]] std::vector<Reorder> reorders_between(
        std::string_view view_id, const ElementId& id, const TextNeighbours& neighbours);
    /// A view laid out from where its last layout has its boxes.
    struct LaidOut {
        ResolvedView view;
        /// The view's own art, when its notation draws the library's kinds its own way, sizes too.
        std::optional<LibraryArt> art;
        Theme theme;
        Geometry geometry;
        bool lines = true; ///< LayOutOptions::lines
        std::vector<std::pair<ElementId, NodeOutline>> outlines; ///< ViewRender::outlines
    };
    struct LayOutOptions {
        bool in_notation = true; ///< as for `render`
        bool turned = true; ///< as for `render`
        bool lines = true; ///< without them, only where a fixed view puts its boxes
    };
    Result<LaidOut> lay_out(
        const Model& model, std::string_view view_id, const LayOutOptions& options);
    /// Corrects the pins `op` writes in a view of `model` so that each element of `wanted` is drawn
    /// there, or as near as it finds. A pin is measured from the element's container, and the
    /// layout can put that elsewhere than it was drawn once the change is made. Returns the view
    /// laid out with the change, without its lines in `layout fixed`.
    std::optional<LaidOut> land(Operation& op, const Model& model, std::string_view view_id,
        const std::map<ElementId, Box, std::less<>>& wanted);
    /// A view laid out before the render that draws it.
    struct Ahead {
        std::string view;
        LaidOut laid_out;
    };
    /// Writes what `edit` says about line `id` in view `view_id`, a hint that names it. An unnamed
    /// line takes a name first where the view's text could not name it by its ends: it ends on a
    /// line whose name an element has where the view's names resolve from. `edit` then gets the
    /// view and the line as that leaves them. Nothing when it says nothing; an error for such a
    /// line of an imported file, which cannot take a name from here.
    Result<std::optional<dsl::SourceUpdate>> write_line_hint(std::string_view view_id,
        const RelationshipId& id,
        const std::function<Result<std::optional<Operation>>(
            const ViewEdit&, const RelationshipId&)>& edit);
    /// The view an operation is made in: the one its hints are in, or the one on the canvas for an
    /// edit of the model.
    [[nodiscard]] std::string edited_view(const Operation& op) const;
    /// Changes `update`, the text as `op` leaves it, so that no hint of view `view_id` goes unmet
    /// that was met before, where the edit contradicts an older hint:
    /// - a container's `size` that its children outgrow goes, and so does the route of a line
    ///   that no longer takes one and what is said about an element the view no longer draws;
    /// - an `align`, an `order` or a `pin` beside a box loses what the edit places or turns, when
    ///   that leaves fewer hints unmet;
    /// - an `order` loses a box dropped at a point past the others, which would follow it;
    /// - a `pin … at` goes when it keeps the edit's place beside that box from being met.
    /// A hint unmet before stays, and so does every one when `op` changes how the view is laid out
    /// or its notation. One no such change helps stays too: the layout could not follow it.
    /// With `still_unmet`, an older hint that is unmet all the same goes too, if it was met before,
    /// and `still_unmet` is set when that leaves one (the edit's own, for example) or when it is
    /// not known. It is left alone otherwise, so it starts false. A line that the edit rewrites
    /// counts as unmet before when it was. `ahead` is that view laid out with the update, when it
    /// already is; returns the layout for its next drawing, or nothing when there is none to share.
    std::optional<Ahead> settle_hints(const Operation& op, dsl::SourceUpdate& update,
        std::optional<Ahead> ahead, const std::string& view_id, bool* still_unmet = nullptr);
    /// `apply` for a resize in a view. Nothing when that leaves the view's hints as they were: the
    /// size does nothing, and the text had none.
    Result<std::optional<dsl::SourceUpdate>> apply_size(
        std::string_view view_id, const Operation& op);
    /// Moves the session to an update of `op` that dsl::update_source made, without the older
    /// hints it contradicts (settle_hints), and tells the listener.
    /// `ahead` is a view laid out with that update.
    dsl::SourceUpdate adopt(const Operation& op, dsl::SourceUpdate update,
        std::optional<Ahead> ahead = std::nullopt, std::string_view in_view = { });
    /// `adopt`, for an update that went through settle_hints already.
    dsl::SourceUpdate adopt_checked(
        const Operation& op, dsl::SourceUpdate update, std::optional<Ahead> ahead);
    /// `apply`, for an `op` that `land` corrected in the text's own model: the next render of the
    /// view takes the layout it was corrected with.
    Result<dsl::SourceUpdate> apply_landed(
        const Operation& op, std::string_view view_id, std::optional<LaidOut> laid_out);
    /// What `reparent` and `regroup` do with a box that is not theirs to move: a drop of it, or
    /// why it stays. Nothing for any other element.
    std::optional<Result<std::optional<Reparented>>> stays_in_place(std::string_view view_id,
        const ElementId& id, const std::optional<Box>& dropped, bool freeform);
    /// `drop`, as the outcome of `reparent` or `regroup`; nothing without a box.
    Result<std::optional<Reparented>> dropped_there(std::string_view view_id, const ElementId& id,
        const std::optional<Box>& dropped, bool freeform);
    /// The change `move`, which puts an element in another container or group, as `reparent` and
    /// `regroup` make it: with the groups it leaves empty dissolved and the hints of the views.
    Result<std::optional<Reparented>> put_in(
        std::string_view view_id, const op::MoveElement& move, const std::optional<Box>& dropped);
    /// Makes the last layouts follow the ids that one step of a change to groups gives.
    void follow_groups(const Operation& step);
    /// The change to a `layout fixed` view that pins the element at `dropped` once it has moved
    /// into another container. `moved` is the model with the element moved and named `to` (its
    /// hints are left as they were).
    Result<Operation> reparented_pin(const Model& moved, std::string_view view_id,
        const ElementId& id, const ElementId& to, const Box& dropped);

    Listener listener_;
    ShapeProvider provider_;
    ParseOptionsProvider options_provider_;
    /// The text's file and its import reader, which every parse is made with.
    dsl::ParseOptions base_;
    /// The options for the library imports they were asked for (library_uses_key): the text's own
    /// and each imported file's, as the last parse asked for them.
    std::map<std::string, std::optional<dsl::ParseOptions>, std::less<>> options_;
    std::size_t parses_ = 0;
    std::size_t layouts_ = 0;
    bool check_notation_ = false;
    /// The parse's own diagnostics while the check's warnings are in `parsed_`, to put back when it
    /// is turned off.
    std::vector<dsl::Diagnostic> unchecked_;
    LibraryArt art_;
    std::optional<std::vector<LibraryUse>> uses_;
    bool resolved_ = false;
    std::string source_;
    dsl::ParseResult parsed_;
    Model model_;
    Measure measure_;
    std::map<std::string, Geometry, std::less<>> last_;
    /// The view on the canvas: the last one `render` drew, other than for an export. A
    /// gesture in a view not drawn yet draws it, and so counts as showing it.
    std::string shown_;
    bool shown_current_ = false; ///< Whether that was drawn from the text as it is now.
    /// The layer `drop_hint` reorders a dragged element in (layer_of), kept for the moves of one
    /// drag: reset whenever the model or a view's last layout changes.
    struct DropLayerCache {
        std::string view;
        ElementId id;
        std::optional<DropLayer> layer;
        std::vector<ElementId> candidates; ///< drop_candidates
    };
    std::optional<DropLayerCache> drop_layer_;
    /// The next drawing of `Ahead::view` on the canvas: `adopt` puts it here with the text it was
    /// laid out for, and `update_shapes`, called after every change of the model, drops it.
    std::optional<Ahead> ahead_;
    /// The layer of `id` in the layout: the direction it runs in, and the nodes that may share it,
    /// which are those with the same parent and lanes. Nothing for a lane or a box drawn round its
    /// members.
    std::optional<DropLayer> layer_of(const LayoutGraph& graph, const ResolvedView& view,
        const Geometry& last, const ElementId& id) const;
};

} // namespace dd::editor
