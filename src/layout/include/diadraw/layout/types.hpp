#pragma once

// Layout input and output, a port of packages/layout/src/types.ts and the sequence geometry of
// sequence.ts. All coordinates are absolute, with the origin at the top-left of the diagram.

#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "diadraw/base/geometry.hpp"
#include "diadraw/base/ordered_map.hpp"
#include "diadraw/model/model.hpp"

namespace dd {

/// Where an adornment sits on its parent (draw.io's relative geometry): at `at`, a fraction of the
/// parent's box (1, 0 is its top right corner), moved by `offset` pixels.
struct Anchor {
    Point at;
    Point offset;
    bool operator==(const Anchor&) const = default;
};

/// How a node is laid out when other nodes are `in` it (`pay = action "Pay" in finance`).
enum class Grouping : std::uint8_t {
    None, ///< not a group: laid out as any node
    Lane, ///< a lane (its shape is a swimlane): its members side by side across the flow, or a grid
    Around, ///< a box drawn around its members, which are laid out as if it were not there
};

enum class PortSide { North, South, East, West };

/// A port of a node: a point on its edge where lines end, `width` × `height` big. Lines to it
/// leave and enter on its side, where it has one (a `side` style key); the layout places its box
/// across the node's edge once the node is placed (place_ports). A loop's limits (kLoopBeginPort,
/// kLoopEndPort) are ports too, but every loop names them alike and the layout ends their lines
/// itself, so place_ports leaves them be.
struct Port {
    std::string id;
    std::optional<PortSide> side;
    double width = 0;
    double height = 0;
    bool operator==(const Port&) const = default;
};

/// Where a container draws its name, round its children.
enum class ContainerHeader {
    /// Above them: a boundary, a frame, a swimlane.
    Top,
    /// Down its left side: a BPMN pool or lane.
    Side,
    /// In a loop limit above them, with the closing limit below them: a flowchart loop.
    Limits,
};

/// The height of a flowchart loop's limits, the begin limit above its body and the end limit
/// below it.
inline constexpr double kLoopLimitHeight = 36;
/// The narrowest a loop limit is drawn, unless the loop itself is narrower (render's loop_limits).
inline constexpr double kLoopLimitWidth = 120;
/// The ports the layout gives a loop for the lines into and out of it: its begin limit, on its
/// top, and its end limit, on its bottom.
inline constexpr std::string_view kLoopBeginPort = "#begin";
inline constexpr std::string_view kLoopEndPort = "#end";

/// Whether a port is one of a loop's limits.
[[nodiscard]] constexpr bool is_loop_port(std::string_view port)
{
    return port == kLoopBeginPort || port == kLoopEndPort;
}
/// The same for a port id in a `std::string`.
[[nodiscard]] constexpr bool is_loop_port(const std::string& port)
{
    return is_loop_port(std::string_view(port));
}
/// The same for a line's end, which may name no port: then it is none of them.
[[nodiscard]] inline bool is_loop_port(const std::optional<std::string>& port)
{
    return port && is_loop_port(std::string_view(*port));
}

/// The side of a loop a limit's port is on: the begin limit's on the north, the end limit's on
/// the south.
[[nodiscard]] constexpr PortSide loop_port_side(std::string_view port)
{
    return port == kLoopBeginPort ? PortSide::North : PortSide::South;
}

/// The room a container leaves round its children: its name above them, down its left side, or
/// in a loop's limits above and below them.
struct ContainerPadding {
    double top = 0, left = 0, bottom = 0, right = 0;
};

struct LayoutNode {
    std::string id;
    double width = 0;
    double height = 0;
    /// Containing node, when the parent is also in the view.
    std::optional<std::string> parent = std::nullopt;
    /// The ports on its edge, which are not nodes of their own: an edge to one has this node as its
    /// end and the port's id as its `source_port` or `target_port`.
    std::vector<Port> ports = { };
    /// An adornment of `parent`: a fixed layout keeps it on that spot of the parent's box.
    std::optional<Anchor> anchor = std::nullopt;
    /// Where a container's name goes, which its children keep clear of.
    ContainerHeader header = ContainerHeader::Top;
    /// The height of the header a container draws its name in at its top (a UML package's folder
    /// tab, a state's name over its line, a node's keyword line and name): its children keep the
    /// container's padding below it, not below its top. 0 for none.
    double tab = 0;
    /// Room its outline takes beyond that on each side (a UML node's depth, at its top and on one
    /// side), which its children keep their padding inside of.
    ContainerPadding depth = { };
    /// The least width that holds the header's text and marks (and its depth), however narrow its
    /// children are.
    double least_width = 0;
    /// The groups this node is `in` that are nodes of the graph and lay out their members (see
    /// Grouping), in the order written.
    std::vector<std::string> in = { };
    /// How the node lays out the nodes `in` it.
    Grouping grouping = Grouping::None;
    /// `width` and `height` come from a `size` the view writes for it: a container is at least that
    /// large, however little room its children take (container_size).
    bool sized = false;
    /// A `group` block of the model, not an element: a frame drawn round some of the children of
    /// the container it is in, which are not placed from its corner (PinFrames).
    bool block = false;
    /// What the groups it is `in` take up at its left and top where they go round it once it is
    /// placed: a fixed layout keeps that much free beside its container's name.
    Point room = { };
};

/// The least height of a folder's tab that holds a container's name (a UML package's).
inline constexpr double kFolderTabMin = 22;
/// The least height of the header over the line under a UML state's name.
inline constexpr double kStateHeaderMin = 24;
/// The height of a line of text, per pixel of its font size.
inline constexpr double kLineHeight = 1.25;

/// A container as the renderer draws it, for Measure::container.
struct ContainerLook {
    std::string shape;
    Style look;
    /// The height of the header its name is drawn in at its top (LayoutNode::tab): a folder's tab,
    /// a state's header down to its line, or down to the name's last line (a node's, under its
    /// depth), with the name at `tab_name_size`. The layout sizes it again for a `fontSize` its
    /// style sets, and keeps it at least `tab_least`. 0 for no tab.
    double tab = 0;
    double tab_least = kFolderTabMin;
    /// The widths of the header's name (at `tab_name_size`) and of its keyword line, and the room
    /// beside them (its insets, and a mark in the corner such as a component's icon), from which
    /// the layout makes LayoutNode::least_width. A container drawn as a dashed boundary has no tab
    /// (`tab` 0, `head_room` above 0): `head_name` is its whole title on one line in the theme's
    /// small type, and `head_keyword_plain` the same without its kind's text.
    double head_name = 0;
    double head_keyword = 0;
    /// The keyword line's width without its kind's stereotype (`kindText false`): its classifiers.
    double head_keyword_plain = 0;
    double head_room = 0;
    /// The font size of the header's name; 0 for a header whose type no `fontSize` changes.
    double tab_name_size = 0;
    /// How much of `tab` its kind's stereotype takes (a UML profile's «profile»), which the layout
    /// takes off when its look (its declared kinds' under the style blocks) says `kindText false`.
    double tab_kind_text = 0;
    /// The height its compartments take under the header, over its children, and the width their
    /// lines need: the layout adds the one to LayoutNode::tab and holds the other. 0 for none.
    double sections_height = 0;
    double sections_width = 0;
};

/// The room on a container's sides that hold no name. It stays wider than the margin lines keep
/// from shapes (16 px), so a line round a member at the container's edge runs inside the outline,
/// not on it.
inline constexpr double kContainerPadding = 20;
/// The room a container leaves on each side of its children, with more where `header` puts its
/// name.
[[nodiscard]] constexpr ContainerPadding container_padding(ContainerHeader header)
{
    constexpr double kLimits = kLoopLimitHeight + 20;
    switch (header) {
    case ContainerHeader::Side:
        return { kContainerPadding, 46, kContainerPadding, kContainerPadding };
    case ContainerHeader::Limits:
        return { kLimits, kContainerPadding, kLimits, kContainerPadding };
    case ContainerHeader::Top:
        break;
    }
    return { 32, kContainerPadding, kContainerPadding, kContainerPadding };
}
/// The room a container leaves round its children: its header's, and the padding under a `tab`
/// (LayoutNode::tab) that is taller than the header's room.
[[nodiscard]] constexpr ContainerPadding container_padding(ContainerHeader header, double tab)
{
    ContainerPadding pad = container_padding(header);
    if (tab > 0) {
        pad.top = std::max(pad.top, tab + kContainerPadding);
    }
    return pad;
}
/// The room `node` leaves round its children.
[[nodiscard]] constexpr ContainerPadding container_padding(const LayoutNode& node)
{
    ContainerPadding pad = container_padding(node.header, node.tab);
    pad.top += node.depth.top;
    pad.left += node.depth.left;
    pad.bottom += node.depth.bottom;
    pad.right += node.depth.right;
    return pad;
}

/// The size of a container whose children, with its padding, take `wrapped`: that, or the `size`
/// the view writes for it where that is larger. The room it adds is on the right and at the bottom,
/// so the children keep their place under its name; so is the room its header needs
/// (`least_width`).
[[nodiscard]] constexpr Size container_size(const LayoutNode& node, Size wrapped)
{
    const double width = std::max(wrapped.width, node.least_width);
    if (!node.sized) {
        return { width, wrapped.height };
    }
    return { std::max(width, node.width), std::max(wrapped.height, node.height) };
}

/// How a line runs between its ends (a relationship's `edgeStyle`): as the engine routes it, in one
/// straight segment through its bend points (`none`), at right angles (`orthogonalEdgeStyle` and
/// draw.io's other right-angled styles), or straight between two short stubs that leave each end
/// square to its side (`perpendicular`).
enum class EdgeRouting { Default, Straight, Orthogonal, Perpendicular };

/// How far a `perpendicular` line runs straight out of each end's side before it turns.
inline constexpr double kPerpendicularStub = 16;

/// Where an edge's label sits on its route, as draw.io places it: at `along` (-1 the route's
/// start, 0 halfway along its length, 1 its end), `away` pixels off the line (to the left of its
/// direction), moved by `offset` pixels; `side` is how much of the label's width and height lie
/// before that point (0.5, 0.5 centres it; 0.5, 1 puts it above the point).
struct LabelAnchor {
    double along = 0;
    double away = 0;
    Point offset { 0, 0 };
    Point side { 0.5, 0.5 };
    bool operator==(const LabelAnchor&) const = default;
};

struct LayoutEdge {
    std::string id;
    std::string source;
    std::string target;
    std::optional<std::string> source_port;
    std::optional<std::string> target_port;
    /// Size of the edge label, so the engine leaves room for it.
    std::optional<Size> label;
    /// How the edge should be drawn where the engine has a choice (fixed layouts).
    EdgeRouting routing = EdgeRouting::Default;
    /// Where a fixed layout puts the label; elsewhere the engine picks a clear spot.
    std::optional<LabelAnchor> label_anchor = std::nullopt;
    /// Where a `labelAt` in the user's words puts the label along the line (start, middle or end),
    /// from its own style or a style block, in every layout. It wins over label_anchor.
    std::optional<LabelSpot> label_spot = std::nullopt;
    /// A line drawn by its imported draw.io style: at right angles, a fixed layout bends it through
    /// its waypoints as draw.io does (each waypoint sets one segment) rather than through each
    /// point.
    bool drawio_bends = false;
    /// The row an end was written on, when `source` or `target` is the table that row is drawn in:
    /// the engine routes to the table, and the line is then carried on to the row's side.
    std::optional<std::string> source_row = std::nullopt;
    std::optional<std::string> target_row = std::nullopt;
    /// A category set's stem (see Geometry::stems): between the set's node and the element its
    /// lines share. Not a relationship of the model; its route is moved to Geometry::stems after
    /// layout.
    bool stem = false;
    /// Laid out from `target` to `source`, so the engine ranks the target first (a category set's
    /// supertypes above it); layout turns the route back round to run from source to target.
    bool reversed = false;
};

/// A table's rows (a base shape `table` container and its children, an ER entity and its
/// attributes) are drawn in its box, one under the other, and are not laid out as nodes.
inline constexpr double kTableHeader = 30;
inline constexpr double kRowHeight = 22;
/// The room under a table's last row, so the row does not sit on the box's bottom edge. Part of a
/// table's least height in layout; the renderer draws no band for it.
inline constexpr double kTableFooter = 6;
/// How far a row's own rows (a composite attribute's parts) are set in from it.
inline constexpr double kRowIndent = 14;
/// How far a line written on a row leaves the table straight out from the row's side.
inline constexpr double kRowStub = 24;

/// Where a row sits in its table's box.
struct RowSlot {
    std::string id;
    std::string table;
    /// From the top of the table's box.
    double y = 0;
    /// From the left of the table's box.
    double indent = 0;
    double height = kRowHeight;
    /// The room the row asks for across, its indent included: the table is at least this wide.
    double width = 0;
};

/// Nested element → the box whose top-left corner its `pin … at` is measured from, before any turn:
/// its parent's, when the view draws that (not a `group` block's), and so a port's owner's. An
/// element that is not in it is measured from the view's own corner.
using PinFrames = std::unordered_map<std::string, std::string, StringHash, std::equal_to<>>;

/// Engine-neutral input: what to lay out, without any model semantics.
struct LayoutGraph {
    std::vector<LayoutNode> nodes;
    std::vector<LayoutEdge> edges;
    /// The rows of the tables among `nodes`, which are not nodes themselves (place_rows).
    std::vector<RowSlot> rows;
    /// Exclusive arcs to draw across their lines after layout (place_sets), by id: elements of the
    /// view that are not nodes of the graph.
    std::vector<std::string> arcs;
    LayoutOptions options;
    /// What a `pin … at` is measured from (Geometry::pin_frames).
    PinFrames pin_frames;
};

struct EdgeRoute {
    /// Start point, bend points and end point.
    std::vector<Point> points;
    std::optional<Box> label;
    /// The first and the last segments are stubs the layout adds (a `perpendicular` line's), not
    /// segments through bend points: editing the line's bends leaves them out.
    bool stubs = false;
    /// The points as the line was routed, when it was then moved aside from lines on its track
    /// (separate_parallel_lines); empty when `points` are as routed. Bend points are edited on
    /// these, so a drag writes the bends the line was given, not where it is drawn.
    std::vector<Point> routed = { };
};

// ── Sequence views ────────────────────────────────────────────────────────────────────────────

struct SequenceMessageGeometry {
    ElementId from;
    ElementId to;
    MessageStyle style = MessageStyle::Sync;
    std::vector<Point> points;
    std::optional<std::string> text = std::nullopt;
    /// Where the label sits (above the arrow).
    std::optional<Box> label = std::nullopt;
    /// A lost message ends in a dot, a found one starts from one; a gate end is on the edge.
    MessageEnd from_end = MessageEnd::Lifeline;
    MessageEnd to_end = MessageEnd::Lifeline;
    /// A create message, drawn dashed to the head of the participant it creates.
    bool create = false;
};

/// A time constraint (`time "{t..t+3}" at sent`): a tick at the message's start and its text.
struct TimeGeometry {
    std::vector<Point> tick;
    Box label;
    std::string text;
};

/// A duration constraint between two messages: a bracket beside them and its text.
struct DurationGeometry {
    std::vector<Point> bracket;
    Box label;
    std::string text;
};

/// A coregion on a lifeline: brackets at its top and bottom.
struct CoregionGeometry {
    double x = 0;
    double top = 0;
    double bottom = 0;
};

struct Lifeline {
    double x = 0;
    double top = 0;
    double bottom = 0;
};

struct LabelledY {
    double y = 0;
    std::optional<std::string> label;
};

struct FrameGeometry {
    FrameKind frame = FrameKind::Group;
    Box box;
    std::optional<std::string> label;
    /// Section separators after the first section.
    std::vector<LabelledY> separators;
};

struct DelayGeometry {
    double y = 0;
    double height = 0;
    std::optional<std::string> label;
};

/// One line of a scenario's steps as print writes them (dsl::Printer::scenario), without the
/// scenario's own head and closing brace: a step, the head of a frame or coregion, a frame's
/// further section (`} else "x" {`) or a closing brace. A canvas moves steps by these lines.
struct StepLine {
    enum class Kind : std::uint8_t {
        Step, ///< one step on its line
        Open, ///< a frame's head with its first section, or a coregion's head
        Section, ///< `} else "x" {`: a frame's further section
        Close, ///< the closing brace of a frame or coregion
    };
    Kind kind = Kind::Step;
    /// How deep the line is: 0 for the scenario's own steps; a section and a closing brace are as
    /// deep as their frame's head.
    int depth = 0;
    /// The steps panel's row it is (editor::scenario_steps): every line but a closing brace is a
    /// row; a closing brace gives its frame's or coregion's.
    std::size_t row = 0;
    /// Open: the line of its closing brace. Any other line: itself.
    std::size_t end = 0;
    bool operator==(const StepLine&) const = default;
};

/// Whether line `line` of `lines` can move to gap `gap` (the place before line `gap`;
/// `lines.size()` is after the last), so that the steps still nest as they did and something
/// changes:
/// - a step, or a frame or coregion with all its lines, goes to any gap outside itself;
/// - a section's line moves between the lines of its own frame, past steps of its frame's
///   sections, so the steps it passes change section;
/// - a closing brace moves up past its block's last steps, which leave it, or down past steps
///   that follow its block, which join its last section.
/// In both of the last two it passes no line of a block nested deeper, and no gap inside one.
[[nodiscard]] bool can_move_step_line(
    const std::vector<StepLine>& lines, std::size_t line, std::size_t gap);
/// Every gap line `line` can move to, by `can_move_step_line`, found in one pass: entry g is
/// whether it can go to gap g. A drag works it out once and looks up each gap as the pointer moves.
[[nodiscard]] std::vector<bool> movable_step_gaps(
    const std::vector<StepLine>& lines, std::size_t line);

/// Where a drawn part of a step is, for a canvas to pick it: the line it stands for and, for a
/// message, its index in SequenceGeometry::messages.
struct StepHit {
    Box box;
    std::size_t line = 0;
    std::optional<std::size_t> message = std::nullopt;
};

struct SequenceGeometry {
    /// The scenario's lines (StepLine), where each gap between them is drawn (`gaps[i]`, the y of
    /// the place before line i; one more, after the last) and where the steps are drawn, for a
    /// canvas that edits them by dragging. Not drawn, and not in the JSON (to_json).
    std::vector<StepLine> lines;
    std::vector<double> gaps;
    std::vector<StepHit> hits;
    OrderedMap<Lifeline> lifelines;
    std::vector<SequenceMessageGeometry> messages;
    std::vector<std::pair<ElementId, Box>> activations;
    std::vector<FrameGeometry> frames;
    std::vector<std::pair<Box, std::string>> notes; ///< box, text
    std::vector<LabelledY> dividers;
    std::vector<DelayGeometry> delays;
    std::vector<std::pair<Box, std::string>> refs; ///< box, label
    /// Where a destroyed participant's lifeline ends, with a cross.
    std::vector<Point> destroys;
    std::vector<CoregionGeometry> coregions;
    std::vector<std::pair<Box, std::string>> continuations; ///< box, label
    std::vector<std::pair<Box, std::string>> invariants; ///< box, text
    std::vector<TimeGeometry> times;
    std::vector<DurationGeometry> durations;
    /// General orderings: a dotted line from one message to the other, an arrow halfway.
    std::vector<std::vector<Point>> orderings;
    /// Horizontal extent of the diagram, for dividers.
    double left = 0;
    double right = 0;
};

/// Where a view's note, text, box or legend landed.
struct DecorationGeometry {
    /// Index into `view.decorations`.
    std::size_t index = 0;
    Box box;
    /// For a note attached to an element: a line from the note to the element's outline.
    std::vector<Point> connector;
};

/// An exclusive arc: part of a circle round the element its lines share, crossing each of its
/// lines, with a dot there.
struct ArcGeometry {
    /// The arc as a polyline, from one end to the other.
    std::vector<Point> points;
    /// Where it crosses each member line, in the order of `points`.
    std::vector<Point> crossings;
};

/// The layer the layered engine put a node in, counted along the flow within its container.
struct NodeLayer {
    /// The container's node id; empty for the view's top level.
    std::string container;
    int layer = 0;
    /// Where the node was placed across the flow before its lines were straightened, in the
    /// level's own frame (the flow going down, across on the level's own axis): what the next
    /// layout orders the layer by, so that an unchanged view comes out as it was.
    std::optional<double> across;
    /// Its place among the nodes of its level, in the order the text declares them: two that have
    /// changed places there since do so in their layer too.
    int place = 0;
};

/// Layout output.
struct Geometry {
    double width = 0;
    double height = 0;
    /// Boxes for elements (by element id) and groups (by `group_node_id(id)`).
    OrderedMap<Box> nodes;
    OrderedMap<EdgeRoute> edges;
    /// Hints the result does not satisfy, so callers can tell the user.
    std::vector<LayoutHint> ignored_hints;
    /// Lifelines, messages and the rest of a sequence view (`layout sequence`).
    std::optional<SequenceGeometry> sequence;
    /// The view's notes, text and boxes, in view order (decorations that cannot be placed are left
    /// out).
    std::vector<DecorationGeometry> decorations;
    /// Turned nodes (`rotate a 30`): degrees clockwise about the centre of the node's box, which is
    /// the unturned shape. What is drawn in a turned element has that turn added to its own. Nodes
    /// that are not turned are left out.
    OrderedMap<double> rotations;
    /// The nodes laid out as lanes (Grouping::Lane), each with whether its name runs down its left
    /// side (a lane that is a band across the picture), as a swimlane with `horizontal 0` draws it.
    std::map<std::string, bool, std::less<>> lanes;
    /// For each element attached to a line (`on enrol`, an association class): the dashed line from
    /// its outline to the middle of that line's route, by element id.
    OrderedMap<std::vector<Point>> attachments;
    /// Each row a table placed (place_rows) → its table: the renderer draws those as the table's.
    std::map<std::string, std::string, std::less<>> row_tables;
    /// What each nested element's `pin … at` is measured from, for what writes one (pin_point).
    /// Empty in a sequence view, which has no pins.
    PinFrames pin_frames;
    /// Category sets (an element of the base shape `category`, such as an ER specialization), by
    /// id: the one line from the circle to the element its member lines (`in`) share, the
    /// supertype of a specialization or the subtype of a union. Each member line runs between its
    /// other end and the circle, in `edges` under its own id, in the direction it is written.
    OrderedMap<EdgeRoute> stems;
    /// Exclusive arcs (an element of the base shape `arc`), by id: the arc across its member lines
    /// near the element they share. Its box in `nodes` is round the arc.
    OrderedMap<ArcGeometry> arcs;
    /// The layered engine's layer of each node it laid out, by node id: the next layout of the view
    /// (its `previous`) keeps the nodes in these layers where it can. Empty for the other engines.
    std::map<std::string, NodeLayer, std::less<>> layers;
};

struct ResolvedView; // diadraw/model/views.hpp

/// Sizes elements and edge labels before layout. The renderer supplies one that matches its theme.
struct Measure {
    std::function<Size(const Element&)> node;
    /// As `node`, with the look the view's style blocks give the element over its declared kinds'
    /// (rule_style), for the keys that change its size: `kindText false` drops its kind's text.
    /// When it is set and a block or a declared kind sets such a key, the layout calls it in place
    /// of `node` (with_style_blocks), so a `node` replaced after create_measure is not called then;
    /// unset means `node`.
    std::function<Size(const Element&, const Style&)> node_in_look;
    /// The label's size, from the line and the classifier line drawn under its label (its kind's
    /// keyword and its classifiers: relationship_classifier_line).
    std::function<std::optional<Size>(const Relationship&, const std::optional<std::string>& line)>
        edge_label;
    /// Size of a note or text decoration without an explicit size; unset falls back to an estimate.
    std::function<Size(const Decoration&)> decoration;
    /// Size of a legend without an explicit size, from what its view draws (render's legend.cpp);
    /// unset falls back to an estimate.
    std::function<Size(const Decoration&, const ResolvedView&)> legend;
    /// The base shape a node is drawn as (a library kind's outline, say), for carrying edges on to
    /// ellipses and diamonds; unset falls back to the element's shape and built-in kind.
    std::function<std::string(const Element&)> outline;
    /// How a container is drawn: its base shape (a swimlane) and the look its library kind and its
    /// declared kinds give it (a BPMN pool's `horizontal 0`), under the view's style blocks. Unset
    /// falls back to the element's shape and its declared kinds' look.
    std::function<ContainerLook(const Element&, const std::vector<KindDef>&)> container;
    /// What each library kind is built on, so that a style block for a kind reaches the kinds built
    /// on it (kind_lineage); unset means the declared kinds only.
    KindBaseResolver kind_bases;
};

} // namespace dd
