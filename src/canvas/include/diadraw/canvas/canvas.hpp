#pragma once

// The diagram canvas as an editor, without a window: what every native shell (AppKit, gtkmm,
// WinUI) shares. It began as a port of the interaction in src/apps/web/src/canvas.ts, which has
// the same gestures (its geometry is in canvas-geometry.ts). Select (Shift adds), drag to move
// (to the exact spot; with snap, placed by its neighbours), drag the handle to connect, drag an
// end of a selected line onto an element or a port to reconnect it, double-click to rename or
// relabel, Delete to remove, Escape to clear. Dropping a node with the pointer over another
// container moves it into that container, and dropping it on no container, outside the one it is
// drawn in, takes it out to the view's scope (the top level in a view of everything); the
// container it goes into is outlined while dragging. Not in sequence views, nor for ports, a
// table's rows, adornments, elements drawn on another one's edge or on a line, boxes a notation
// draws for a line, or several nodes dragged together.
// A `group "…" { }` block drawn as a box is selected by a click inside it on nothing smaller (an
// element in it, a container inside it or a line across it wins), dragging it moves everything
// drawn in it as several selected nodes move, and Delete removes it with what it declares.
// A note, text or legend is drawn over everything and a click on it selects it; a `box` is drawn
// behind the nodes and is selected as a group is, by a click inside it on nothing smaller.
// Dragging a note, text, legend or a box `at` a place pins it where it is let go (`at X, Y`, in
// place of the element it was placed by; on the grid, with one shown); a box drawn `around`
// elements goes with them and stays. Delete removes a decoration.
// Shift-click (or Command-click on macOS, Ctrl-click elsewhere) adds an item to the selection or
// takes it out; dragging over empty canvas selects what the band encloses (with Shift or
// Command/Ctrl, adds it); `select_all` selects everything. Dragging one of several selected nodes
// moves them all by the same offset, as one change (each pinned where it lands); a click on one of
// them without a drag selects it alone. A selected node has corner handles to resize it
// (double-click one to fit the node to its content) and a round handle above it to turn it (in
// any view), and in a `layout fixed` view a selected relationship has handles on its bend points
// (drag one to move it, drag a segment's middle to add one, drag one onto the straight line
// between its neighbours to remove it).
//
// With a grid shown (`set_grid`), what a gesture writes lines up with it: a plain move drops the
// box's top-left corner on the nearest grid point, a resize in a fixed view puts the dragged corner
// on one (elsewhere, and on a turned node, the size becomes a whole number of grid steps), and a
// bend point lands on one. Option/Alt drops still go by the neighbours; turns keep their 15° steps.
// Holding Shift while dragging a corner keeps the node's proportions; that resize ignores the grid.
//
// With guides on (`set_guides`), a plain move lines up with what else is drawn: when the dragged
// box's left, centre or right comes within a few view pixels of another node's or decoration's
// left, centre or right, it snaps onto that line, and likewise for top, middle and bottom. The
// lines it then shares are drawn as guides (see guides.hpp), and on an axis it snapped on the grid
// does not apply. Several nodes or a group line up by the box around them all. Holding
// Command/Ctrl while dragging turns guides and the grid off for that drag.
//
// In a sequence view the scenario's steps are edited on the diagram (their text is the steps
// panel's, see editor::edit_scenario_on_canvas). A click on a step (a message, a note, a frame's
// tag, an activation's end, …) selects it, reported as its steps panel row; Delete removes it.
// Dragging it up or down moves it, with a frame or coregion all its steps, to the gap the line
// marks; dragging a frame's or coregion's bottom edge takes in the steps below it or lets go of
// its last ones, a section's separator moves steps between sections, and an activation's top or
// bottom end moves its `activate` or `deactivate`. A selected message has handles on its ends:
// dropped on another lifeline, that end goes there. Dragging from one lifeline to another adds a
// message there, and dragging a participant's head sideways puts its lifeline where it is let go
// (an `order` of them all, through `dropped`).
//
// A shell forwards pointer and key events in view coordinates (pixels, y down, origin at the
// canvas's top-left), paints `list()` and then `overlay()` with its own painter, and turns the
// callbacks into core calls. Inline editing is the shell's (a native text field): `press` returns
// what to edit and where, and `commit_edit` reports the result.

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/base/geometry.hpp"
#include "diadraw/canvas/guides.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/render/display_list.hpp"

namespace dd::canvas {

struct Modifiers {
    bool shift = false; ///< add to / remove from the selection; on a resize, keep the proportions
    /// Place a drop by its neighbours, not at the exact spot (Option on macOS, Alt elsewhere).
    bool snap = false;
    /// On a press, add to / remove from the selection only (Command on macOS, Ctrl elsewhere); held
    /// during a move, the drop lines up with neither the guides nor the grid.
    bool toggle = false;
};

/// What either holds: `a` with the keys of `b` held as well.
[[nodiscard]] constexpr Modifiers operator|(Modifiers a, Modifiers b)
{
    return {
        .shift = a.shift || b.shift, .snap = a.snap || b.snap, .toggle = a.toggle || b.toggle
    };
}

/// What the canvas asks of its host. Unset callbacks are skipped.
struct Callbacks {
    std::function<void(const editor::Selection&)> selected;
    std::function<void(const std::string& element, const Box& box, bool freeform)> dropped;
    /// Several selected nodes dragged together: each moves by `offset` (diagram units) and is
    /// pinned where it lands. One node dragged alone is `dropped`.
    std::function<void(const std::vector<std::string>& elements, const Point& offset)> moved;
    /// A note, text, box or legend dragged: its index in View::decorations and where its top-left
    /// corner lands (diagram units).
    std::function<void(std::size_t decoration, const Point& at)> decoration_moved;
    /// A node dropped into another container, or out of the one it is in: `parent` is the element
    /// it goes into, empty for the top level. `box` and `freeform` are as for `dropped`, which is
    /// not reported then.
    std::function<void(
        const std::string& element, const std::string& parent, const Box& box, bool freeform)>
        reparented;
    /// An interface drawn as a ball or a socket dropped on another: join them (editor::Session::
    /// join_interfaces). Neither `dropped` nor `reparented` is called for that drop.
    std::function<void(const std::string& dropped, const std::string& onto)> joined;
    std::function<void(const std::string& source, const std::string& target)> connected;
    /// An end of a relationship was dropped on another element.
    std::function<void(
        const std::string& relationship, editor::End end, const std::string& element)>
        reconnected;
    /// An element's name was edited in place; `name` is empty when it was cleared
    /// (an empty label).
    std::function<void(const std::string& element, const std::string& name)> renamed;
    std::function<void(const std::string& relationship, const std::optional<std::string>& label)>
        relabelled;
    std::function<void(const editor::Selection&)> deleted;
    /// A node resized: its new box (diagram units, unturned). Fixed views pin it there; others keep
    /// only the size.
    std::function<void(const std::string& element, const Box& box)> resized;
    /// A resize handle double-clicked: size the node to fit its content.
    std::function<void(const std::string& element)> fitted;
    /// A node turned with its rotate handle: degrees clockwise (0 is upright).
    std::function<void(const std::string& element, double degrees)> rotated;
    /// A relationship's bend points dragged in a fixed view: all of them, in order (none: a
    /// straight line).
    std::function<void(const std::string& relationship, const std::vector<Point>& points)> rerouted;
    /// The hint a drop would write, for the preview while dragging.
    std::function<std::optional<LayoutHint>(
        const std::string& element, const Box& box, bool freeform)>
        preview_drop;
    /// Sequence views: a step selected on the canvas (its steps panel row), or none.
    std::function<void(std::optional<std::size_t> row)> step_selected;
    /// Sequence views: an edit of the scenario's steps made on the canvas.
    std::function<void(const editor::StepGesture& gesture)> stepped;
    std::function<std::string(const std::string& element)> name_of;
    std::function<std::string(const std::string& relationship)> label_of;
};

/// An inline edit the host should open: a text field over `area` (view coordinates).
struct Edit {
    std::string id;
    bool relationship = false;
    std::string value;
    double x = 0, y = 0, width = 0, height = 0;

    /// An element's name may span lines (it is drawn with its line breaks), so its field takes
    /// several: Enter starts a new line and Ctrl/⌘+Enter commits. A relationship's label is one
    /// line.
    [[nodiscard]] bool multiline() const { return !relationship; }
};

/// Something on the canvas that the accessibility API shows as a child of the canvas, so that a
/// screen reader can name it and the end-to-end tests can find where to press: each element,
/// line, group and decoration drawn, then the selection's handles. Each shell wraps these in its
/// toolkit's accessible type and gives each its automation id (`item.<id>`, `group.<id>`,
/// `decoration.<index>`, `connect-handle`, `corner.<n>`, `source-end`, `target-end`,
/// `rotate-handle`).
struct AccessibleItem {
    enum class Kind {
        Element,
        Line,
        ConnectHandle,
        Corner,
        SourceEnd,
        TargetEnd,
        RotateHandle,
        Group,
        Decoration
    };
    Kind kind = Kind::Element;
    /// The element's, the line's or the group's id, or the decoration's index in View::decorations
    /// (`3`); empty for a handle.
    std::string id;
    /// A corner's number, from 0 at the top left clockwise (as `resize_points`); 0 otherwise.
    std::size_t corner = 0;
    /// The element's or the group's name or the line's label, else its id; a decoration's text,
    /// else its name, else what it is (`Legend`); empty for a handle, which the shell names.
    std::string name;
    /// Where it is, in view coordinates. A press in the middle takes it, as the scripted gestures
    /// press: an element's middle (`center_of`; the box is the turned box's bounds), a line's
    /// `label_point` (a small square there, not the whole route), a group's `group_point` (a small
    /// square there, not its whole box), a note's, text's or legend's box (when its middle takes
    /// it), else a decoration's `decoration_point` (a small square there), a handle's middle.
    Box bounds;
    bool selected = false;

    bool operator==(const AccessibleItem&) const = default;
};

/// Build only the painted page for a slide, without hit testing or selection state.
[[nodiscard]] std::optional<draw::DisplayList> render_page(const editor::ViewRender& render);

class Canvas {
public:
    Callbacks callbacks;

    /// Shows a newly rendered view; the selection keeps what still exists (reported if it shrank).
    void show(const editor::ViewRender& render);
    void clear();
    /// The rendered view. With the grid shown its background is left out: `backdrop()` paints it,
    /// under the grid.
    [[nodiscard]] const std::optional<draw::DisplayList>& list() const
    {
        return bare_ ? bare_ : list_;
    }

    /// The original page, including its background even when the editor draws a grid.
    [[nodiscard]] const std::optional<draw::DisplayList>& page() const { return list_; }

    static constexpr double kMinZoom = 0.1; ///< the least zoom, 10%
    static constexpr double kMaxZoom = 8; ///< the most zoom, 800%

    [[nodiscard]] double zoom() const { return zoom_; }
    void set_zoom(double zoom);
    /// View › Zoom to Fit: the zoom at which the whole drawing fits, with a view pixel to spare, in
    /// a scroll view of `width` × `height` view pixels, kept between the least and the most zoom;
    /// the current zoom when nothing is drawn or there is no room.
    [[nodiscard]] double fit_zoom(double width, double height) const;
    /// The drawing's size in view pixels at the current zoom (0 × 0 when empty).
    [[nodiscard]] double width() const;
    [[nodiscard]] double height() const;

    /// The grid's step in diagram units; 0 hides it and stops snapping.
    [[nodiscard]] double grid() const { return grid_; }
    /// Shows the grid with a step in diagram units; 0, a negative step or one that is not finite
    /// hides it.
    void set_grid(double step);
    /// What to paint before `list()`: with the grid shown, the drawing's background and the grid,
    /// both over an area of `width` × `height` view pixels from the canvas's top-left (the shell's
    /// whole canvas, which can be larger than the drawing); empty with the grid hidden. Its root is
    /// the list's root, as with `overlay()`.
    [[nodiscard]] draw::DisplayList backdrop(double width, double height) const;

    /// Whether a plain move lines up with what else is drawn (alignment guides); off at first.
    [[nodiscard]] bool guides() const { return guides_; }
    void set_guides(bool on) { guides_ = on; }
    /// The guides the move being dragged shares with other boxes (diagram units); none otherwise.
    /// For tests: shells paint them from `overlay()`.
    [[nodiscard]] const std::vector<Guide>& active_guides() const
    {
        return gesture_.aligned.guides;
    }

    [[nodiscard]] const editor::Selection& selection() const { return selection_; }
    /// Sets the selection without reporting it (the host already knows).
    void set_selection(editor::Selection selection) { selection_ = std::move(selection); }
    /// Sequence views: the step selected on the canvas, as its steps panel row.
    [[nodiscard]] std::optional<std::size_t> selected_step() const { return step_; }
    /// Selects a step (the steps panel's row) without reporting it through `step_selected`. In a
    /// sequence view it takes the place of any element or relationship selected, and reports that
    /// cleared selection through `selected`; in any other view no step is selected. Nothing selects
    /// no step.
    void set_selected_step(std::optional<std::size_t> row);

    /// How the shell reports a double-click. By default (AppKit) each physical press is one `press`
    /// carrying its click count. Toolkits whose double-click event comes on top of the second
    /// press's own single `press` (WinUI) set this, so the canvas knows which press began the
    /// double-click; gtkmm sends that press only sometimes, so the GTK shell sets it at each
    /// double-click from whether a press came since the last release.
    void set_double_click_repeats_press(bool repeats) { double_click_repeats_press_ = repeats; }

    // Events, in view coordinates. Each returns true when the canvas must be repainted.
    /// A button press; `clicks` 2 asks for an inline edit, returned in `edit`. A double-click on a
    /// resize handle whose first click took that handle reports `fitted` instead.
    bool press(
        double x, double y, int clicks, Modifiers modifiers, std::optional<Edit>* edit = nullptr);
    bool drag(double x, double y, Modifiers modifiers);
    bool release(double x, double y, Modifiers modifiers);
    bool escape();
    bool delete_selection();
    /// Selects every node, every relationship (implied lines excepted), every group and every
    /// decoration drawn in the view; reported.
    bool select_all();
    /// Finishes an inline edit with the text the person typed. Line breaks may be `\r\n` or `\r`
    /// (as native multi-line fields give them); they become `\n`.
    void commit_edit(const Edit& edit, const std::string& text);

    /// Selection, drag ghost and hint, connector and handle: to paint over `list()`. Its root is
    /// the list's root, so it paints in the same space.
    [[nodiscard]] draw::DisplayList overlay() const;

    // Geometry, also for scripted tests.
    [[nodiscard]] Point to_user(double x, double y) const;
    [[nodiscard]] Point to_view(double x, double y) const;
    [[nodiscard]] std::optional<Point> center_of(const std::string& element) const;
    [[nodiscard]] std::optional<Point> handle_point() const;
    /// Where the handle on an end of the selected relationship is (one relationship selected).
    [[nodiscard]] std::optional<Point> end_point(editor::End end) const;
    [[nodiscard]] std::optional<Point> label_point(const std::string& relationship) const;
    /// Diagram units per view pixel.
    [[nodiscard]] double units_per_pixel() const;
    [[nodiscard]] std::optional<std::string> node_at(Point user, bool leaves_only) const;
    [[nodiscard]] std::optional<std::string> edge_at(Point user) const;
    /// Where a node dragged with the pointer at `user` would go: the container under the pointer
    /// (empty for the top level) when that is not the container it is in; nothing when it stays.
    /// See the class comment for the nodes that never move into another container.
    [[nodiscard]] std::optional<std::string> reparent_target(
        const std::string& element, Point user) const;
    /// The interface drawn as a ball or a socket that `element`, one too, dragged with the pointer
    /// at `user` would join: the smallest under the pointer other than itself; nothing for none.
    [[nodiscard]] std::optional<std::string> joinable_at(
        const std::string& element, Point user) const;
    /// True when the view is laid out `fixed`, so nodes move exactly and bend points move.
    [[nodiscard]] bool fixed() const { return fixed_; }
    /// Resize handles of the one selected node: top-left, top-right, bottom-right, bottom-left of
    /// its (possibly turned) box, in view coordinates. In views laid out automatically only leaf
    /// nodes resize, and not in sequence views' frames.
    [[nodiscard]] std::vector<Point> resize_points() const;
    /// The rotate handle of the one selected leaf node, above its top edge (view coordinates); none
    /// in sequence views, which do not turn nodes.
    [[nodiscard]] std::optional<Point> rotate_point() const;
    /// The selected node's turn, in degrees (0 when it is upright).
    [[nodiscard]] double rotation_of(const std::string& element) const;
    /// What a band dragged from `a` to `b` (diagram units, any two opposite corners) selects: the
    /// nodes whose (turned) boxes lie wholly inside it, the relationships, implied ones excepted,
    /// whose whole lines do, and the groups and decorations whose boxes do.
    [[nodiscard]] editor::Selection enclosed(Point a, Point b) const;
    /// Bend handles of the one selected relationship in a fixed view (view coordinates): its bend
    /// points, then the middle of each segment, where dragging adds a bend point.
    [[nodiscard]] std::vector<Point> bend_points() const;
    /// Sequence views: a point where line `line` of the scenario (SequenceGeometry::lines) is drawn
    /// that picks it, in view coordinates; nothing when it is not drawn.
    [[nodiscard]] std::optional<Point> step_point(std::size_t line) const;
    /// Sequence views: the point on `element`'s lifeline (with an empty `element`, the first
    /// lifeline's) at the height of gap `gap`, in view coordinates.
    [[nodiscard]] std::optional<Point> lifeline_point(
        const std::string& element, std::size_t gap) const;
    /// Sequence views: the step line a click at `user` picks (the smallest part drawn there).
    [[nodiscard]] std::optional<std::size_t> step_at(Point user) const;
    /// Sequence views: the lifeline at `user` (on its line or its head), the nearest one.
    [[nodiscard]] std::optional<std::string> lifeline_at(Point user) const;
    /// The elements, the lines, the groups and then the decorations drawn, each in the view's
    /// order, then the handles of the selection: what the accessibility API shows on the canvas
    /// (see AccessibleItem). Empty when nothing is shown.
    [[nodiscard]] std::vector<AccessibleItem> accessible_items() const;
    /// What a click is on: a node, a line, a group or a decoration, at most one of them.
    /// Each member defaulted, so a designated initializer names only the one it sets.
    struct Hit {
        std::optional<std::string> node { };
        std::optional<std::string> edge { };
        std::optional<std::string> group { }; ///< a group's id (editor::DrawnGroup::id)
        std::optional<std::size_t> decoration { }; ///< a decoration's index in View::decorations
    };
    /// What a click at `user` is on. A note, text or legend wins over everything (it is drawn on
    /// top; the smallest of several), leaf nodes over lines, lines over the containers, groups and
    /// boxes they cross, and of a container, a group and a box the smallest one wins.
    [[nodiscard]] Hit hit(Point user) const;
    /// Where the group's box is drawn (diagram units); null when it is not.
    [[nodiscard]] const Box* group_box(const std::string& group) const;
    /// Where to press the group, in view coordinates: just inside a corner of its box that nothing
    /// drawn over it takes (its middle is usually on a member), the top-left one first; the
    /// top-left one when lines cross all four, though a press there then takes the line. Nothing
    /// when the group is not drawn.
    [[nodiscard]] std::optional<Point> group_point(const std::string& group) const;
    /// Where the decoration (its index in View::decorations) is drawn (diagram units); null when
    /// it is not.
    [[nodiscard]] const Box* decoration_box(std::size_t decoration) const;
    /// Where to press the decoration, in view coordinates: a note's, text's or legend's middle
    /// unless a smaller one covers it there, else (and for a `box`) a point just inside a corner
    /// that takes it, as `group_point` finds one. Nothing when it is not drawn.
    [[nodiscard]] std::optional<Point> decoration_point(std::size_t decoration) const;

private:
    enum class GestureKind {
        Idle,
        Press,
        Move,
        Connect,
        Resize,
        Rotate,
        Bend,
        Reconnect,
        Band,
        StepMove, ///< a step's line dragged up or down (`line`); `gap` where it would go
        /// a message drawn from lifeline `id` at gap `gap`; `target` the lifeline it would go to
        StepAdd,
        /// an end (`end`) of the message on line `line` dragged; `target` the lifeline it would
        /// go to
        StepEnd,
    };
    struct Gesture {
        GestureKind kind = GestureKind::Idle;
        std::string id;
        Point start, current;
        bool freeform = false;
        /// Connect, Reconnect: the element the line would go to. Move: the container the node would
        /// go into (empty for the top level), when it leaves its own; with `join`, the interface it
        /// joins.
        std::optional<std::string> target;
        /// Resize: the corner held (0 top-left, clockwise). Bend: the route point held, or with
        /// `insert`, the segment whose middle was held.
        std::size_t handle = 0;
        bool insert = false;
        bool moved = false; ///< a resize, bend, reconnect or band drag passed the drag threshold
        /// Band, and a Press on a box drawn around elements (which turns into a band when dragged):
        /// Shift or Command/Ctrl was held, so the band adds to the selection.
        bool extend = false;
        /// Press: a plain press on one of several selected items; let go without a drag, it selects
        /// that node alone (a drag moves them all).
        bool narrow = false;
        /// Press, Move: the group pressed (`id` is its box's key in the geometry), whose drag moves
        /// what is drawn in it.
        std::optional<std::string> group = std::nullopt;
        /// Move, when grouped: the nodes it carries (`carried()`), worked out once as the drag
        /// starts.
        std::vector<std::string> carried = { };
        /// Press, Move: the decoration pressed (its index in View::decorations; `id` is empty).
        std::optional<std::size_t> decoration = std::nullopt;
        /// Press on a decoration with Shift or Command/Ctrl: the selection before the press toggled
        /// it, given back when a box drawn around elements turns the press into a band.
        std::optional<editor::Selection> before = std::nullopt;
        bool keep_aspect = false; ///< Resize: Shift is held, so the width and height scale together
        editor::End end = editor::End::Target; ///< the end a Reconnect or StepEnd moves
        std::size_t line = 0; ///< StepMove, StepEnd: the scenario's line
        std::optional<std::size_t> gap = std::nullopt; ///< StepMove, StepAdd: where it would go
        std::vector<bool> movable
            = { }; ///< StepMove: the gaps the line can go to (movable_step_gaps)
        /// Move with guides: what the dragged boxes can line up with, built as the move starts.
        std::optional<GuideIndex> guide_index = std::nullopt;
        /// Move with guides: where the drag snaps now, and the guides it shows.
        GuideSnap aligned = { };
        /// Move: Command/Ctrl was held at the last drag, so the drop lines up with nothing.
        bool loose = false;
        bool join
            = false; ///< Move: an interface dragged onto another, which `target` is (it joins it)
    };

    [[nodiscard]] const SequenceGeometry* sequence() const;
    /// The selected step's message: its index in SequenceGeometry::messages and its line.
    [[nodiscard]] std::optional<std::pair<std::size_t, std::size_t>> selected_message() const;
    /// The handle on an end of the selected message.
    [[nodiscard]] std::optional<Box> message_end_box(editor::End end) const;
    /// The gap nearest `y` that the dragged line (`gesture_.line`) can move to, by
    /// `gesture_.movable`, or nothing when the nearest is where it is.
    [[nodiscard]] std::optional<std::size_t> move_gap(double y) const;
    /// The gap nearest `y`.
    [[nodiscard]] std::optional<std::size_t> nearest_gap(double y) const;
    void pick_step(std::optional<std::size_t> row);

    void select(editor::Selection selection);
    /// The route a line is drawn by: its own, or for a line drawn as connectors the short line at
    /// its source (else at its target, for an off-page connector at the target). Null when none.
    [[nodiscard]] const EdgeRoute* route_of(const std::string& relationship) const;
    [[nodiscard]] std::optional<Box> handle_box() const;
    /// The relationship whose ends can be dragged: the only selected item, drawn, not implied.
    [[nodiscard]] const EdgeRoute* reconnectable() const;
    [[nodiscard]] std::optional<Box> end_box(editor::End end) const;
    /// The port at `p`, or within a few view pixels of it (a port is small): the nearest one.
    [[nodiscard]] std::optional<std::string> port_at(Point p) const;
    /// The element or port an end may be dropped on at `p`: a port near `p` first, over whatever
    /// else is drawn there. Not the one the end is on, nor the element whose port it is on (that
    /// keeps the port), nor the other end's element or any of its ports (no line to itself).
    [[nodiscard]] std::optional<std::string> reconnect_target(Point p) const;
    [[nodiscard]] std::optional<Box> moved_box() const;
    /// Whether a Move carries several nodes along: a group's, or the grabbed node is one of several
    /// selected items (otherwise it moves alone).
    [[nodiscard]] bool grouped() const;
    /// The nodes a grouped Move carries, each once: when the grabbed item is selected, the selected
    /// elements and what is drawn in the selected groups; and the grabbed group's.
    [[nodiscard]] std::vector<std::string> carried() const;
    [[nodiscard]] const editor::DrawnGroup* drawn_group(std::string_view id) const;
    /// The smallest group drawn at `user`.
    [[nodiscard]] const editor::DrawnGroup* group_at(Point user) const;
    [[nodiscard]] const editor::DrawnDecoration* drawn_decoration(std::size_t index) const;
    /// The smallest decoration drawn at `user` of those in front (`front`) or of the boxes behind.
    [[nodiscard]] const editor::DrawnDecoration* decoration_at(Point user, bool front) const;
    /// Fills `group_points_` and `decoration_points_`.
    void place_group_points();
    /// The band's rectangle while one is dragged (diagram units).
    [[nodiscard]] std::optional<Box> band() const;
    [[nodiscard]] std::optional<std::string> resizable() const;
    [[nodiscard]] std::optional<std::string> rotatable() const;
    [[nodiscard]] std::optional<Point> rotate_handle() const;
    /// The turn a rotate drag gives, snapped to 15° steps within 5°.
    [[nodiscard]] std::optional<double> turned() const;
    [[nodiscard]] std::optional<std::string> bendable() const;
    [[nodiscard]] std::optional<Box> resized_box() const;
    [[nodiscard]] std::optional<std::vector<Point>> bent_route() const;
    [[nodiscard]] std::optional<Edit> edit_at(Point user) const;

    /// `v` on the nearest grid line (unchanged without a grid).
    [[nodiscard]] double snap(double v) const;
    /// The box of the decoration or node a Move grabbed, where the pointer puts it before any snap
    /// (`moved_box` is where it lands).
    [[nodiscard]] std::optional<Box> dragged_anchor() const;
    /// The box a Move drags before any snap (diagram units): the decoration's, the grabbed node's
    /// turned box, or the box around everything a grouped move carries; nothing otherwise.
    [[nodiscard]] std::optional<Box> dragged_bounds() const;
    /// What a Move's boxes can line up with: the other nodes drawn (not those it carries or
    /// anything inside them, ports, adornments, elements on an edge or a line, a table's rows) and
    /// the other decorations (not one placed by what it carries).
    [[nodiscard]] GuideIndex guide_index() const;
    /// Fills `bare_` from `list_` while the grid shows and the list has a background; clears it
    /// otherwise, so a render without the grid copies nothing.
    void split_background();

    std::optional<draw::DisplayList> list_;
    /// The list's background (none when it has none), and with the grid shown, `list_` without it.
    std::optional<draw::Item> background_;
    std::optional<draw::DisplayList> bare_;
    double grid_ = 0;
    bool guides_ = false;
    Geometry geometry_;
    std::vector<std::string> elements_;
    std::vector<std::string> containers_;
    /// The `group` blocks drawn as boxes, outermost first.
    std::vector<editor::DrawnGroup> groups_;
    /// Where each of `groups_` is pressed (diagram units; none when its box is not drawn), worked
    /// out by `place_group_points` at each render and zoom, not at each repaint.
    std::vector<std::optional<Point>> group_points_;
    /// The decorations drawn, in the view's order, and the view they are in (an index means
    /// something only in its own view).
    std::vector<editor::DrawnDecoration> decorations_;
    std::string view_id_;
    /// Where each of `decorations_` is pressed (diagram units; see decoration_point), worked out
    /// with the groups' points.
    std::vector<Point> decoration_points_;
    /// Each drawn element's parent in the model (none at the top level), and the view's scope.
    std::map<std::string, std::optional<std::string>, std::less<>> parent_;
    std::optional<std::string> scope_;
    /// Elements that stay where they are: drawn on another element's edge or on a line (`on`), or
    /// anchored on their parent (an adornment).
    std::set<std::string, std::less<>> attached_;
    /// The containers a node can be dropped into: each parent of a drawn child other than a port,
    /// an adornment or a table's row.
    std::set<std::string, std::less<>> holders_;
    /// The interfaces drawn as a ball, a socket or both: one dragged onto another joins them.
    std::set<std::string, std::less<>> joinable_;
    /// Each port of the view with its owner.
    std::map<std::string, std::string, std::less<>> port_owner_;
    bool fixed_ = false;
    bool sequence_ = false;
    /// Sequence views: the selected step, as its steps panel row.
    std::optional<std::size_t> step_;
    /// Relationships of the view, lines drawn as connectors among them, with their ends; implied
    /// ones are left out (they are not in the text). Only those with a route of their own can be
    /// reconnected.
    std::map<std::string, std::pair<std::string, std::string>, std::less<>> ends_;
    /// The keys of `ends_` in the view's order.
    std::vector<std::string> lines_;
    editor::Selection selection_;
    Gesture gesture_;
    /// The node and resize handle the last single press took (none when it took none), and the one
    /// before it, so that only a double-click whose first click took a handle fits the node.
    using CornerPress = std::optional<std::pair<std::string, std::size_t>>;
    CornerPress corner_press_;
    CornerPress previous_corner_press_;
    bool double_click_repeats_press_ = false;
    double zoom_ = 1;
};

/// A short phrase for a hint, shown while dragging ("below Shop", "align with row of API").
std::string describe_hint(
    const LayoutHint& hint, const std::function<std::string(const std::string&)>& name);

} // namespace dd::canvas
