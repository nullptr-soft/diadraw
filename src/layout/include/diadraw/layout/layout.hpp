#pragma once

// Layout entry points: a port of packages/layout/src (graph.ts, hints.ts, route.ts, fixed.ts and
// sequence.ts, constraints.ts), plus the in-house layered engine that replaces ELK.

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "diadraw/base/result.hpp"
#include "diadraw/layout/types.hpp"
#include "diadraw/model/views.hpp"

namespace dd {

inline constexpr Size kDefaultNodeSize { 160, 60 };

/// Every node 160×60; labels 7 px a character, 16 px high.
Measure default_measure();

/// Layout node id of a group, kept apart from element ids.
std::string group_node_id(std::string_view group_id);

/// The layout id of a connector (`connector "A" a -> b`) at one end of a line: both its node and
/// the short line between it and that end's element have it.
[[nodiscard]] std::string connector_id(std::string_view relationship, ConnectorEnd end);
/// The line a connector's layout id stands for, and the end it is at; nullopt for other ids.
[[nodiscard]] std::optional<std::pair<std::string_view, ConnectorEnd>> connector_of(
    std::string_view layout_id);

/// The engine-neutral graph for a resolved view; visible parents and groups become compound nodes.
/// A line drawn as connectors becomes a node for each connector and a line between it and its end.
LayoutGraph to_layout_graph(const ResolvedView& view, const Measure& measure);
/// What the pins of a resolved view, drawn in its notation, are measured from: the graph's
/// pin_frames, without measuring any text.
[[nodiscard]] PinFrames pin_frames_of(const ResolvedView& view);

/// The side a port's `side` style key names (`north`, `south`, `east`, `west`); nothing for another
/// word.
[[nodiscard]] std::optional<PortSide> port_side_of(std::string_view side);
/// The side of `b` nearest to `p`, west first, then east, north and south on a tie: where a port
/// at `p` sits on `b`.
[[nodiscard]] PortSide nearest_side(const Box& b, Point p);
/// Puts each node's ports across its edge in a finished layout, and ends the edges to a port at
/// it: where the layout ended its first edge, else on its side (west when it names none), or at
/// the point of the edge nearest to its `pin … at` (a drawing's or a canvas drag's). Ports on one
/// side are kept apart, and a port with more lines than it holds kMinParallelLineGap apart grows
/// along its side to hold them, unless its size is written (`size`, or a `pin … at` with a size)
/// or the layout is a tree's, which does not spread lines. `layout` does this already.
void place_ports(
    Geometry& geometry, const LayoutGraph& graph, const std::vector<LayoutHint>& hints);
/// A row a table places: its table and how deep under it (0 for the table's own rows).
struct TableRow {
    std::string table;
    int depth = 0;
};
/// The elements their tables place as rows: drawn as a `row`, under a `table` (through rows) that
/// holds rows only. A table, or a row, with any other child is an ordinary container, and so is
/// the table above it. A port (one of `ports`) sits on its owner's edge, so it is neither a row
/// nor another child. The layout goes by this, and records what it placed in
/// Geometry::row_tables for the renderer and the canvas.
[[nodiscard]] std::map<std::string, TableRow, std::less<>> table_rows(
    const SharedItems<Element>& elements, const std::vector<KindDef>& kinds, const Measure& measure,
    const NameSet& ports = { });

/// An element's anchor on its parent, from the block that names it: `anchor X, Y` (fractions of
/// the parent's box) and `anchorOffset DX, DY` (pixels, 0,0 when missing). Nothing without a
/// parent or a valid anchor.
[[nodiscard]] std::optional<Anchor> anchor_of(const Element& element, const NamedLooks& looks);
/// The box of an adornment anchored on `parent`, `size` big.
Box anchored_box(const Anchor& anchor, const Box& parent, Size size);

/// A relationship's label anchor, from its style: `labelAt=ALONG[,AWAY]`, `labelOffset=DX,DY`,
/// `align` (left, center, right: the side of the point the label starts on) and `verticalAlign`
/// (top, middle, bottom). Nothing when the style sets none of them.
[[nodiscard]] std::optional<LabelAnchor> label_anchor_of(const std::optional<Style>& style);
/// The anchor of a line in a view: from its style, and where that has none, from the `labelAt` and
/// `labelOffset` of the block that names it and the `align` and `verticalAlign` of `ruled`, what
/// all its blocks say, if given.
[[nodiscard]] std::optional<LabelAnchor> label_anchor_of(
    const Relationship& line, const NamedLooks& looks, const Style* ruled = nullptr);
/// The label box for `anchor` on the route through `points`.
[[nodiscard]] Box label_at(const std::vector<Point>& points, Size size, const LabelAnchor& anchor);
/// The label box for a line's `labelAt start`, `middle` or `end` on the route through `points`:
/// centred halfway along it, or on it near that end, past the end's arrowhead, multiplicity and
/// role, and halfway along a route too short for that. The `offset` and `side` of `from` move it
/// from there; its `along` and `away` are not read.
[[nodiscard]] Box label_at_spot(
    const std::vector<Point>& points, Size size, LabelSpot spot, LabelAnchor from = { });

/// The box of a group drawn around its members (Grouping::Around): round their boxes, with room
/// for the group's name above them (or under the `tab` it is drawn in, LayoutNode::tab), down their
/// left side for a ContainerHeader::Side (a swimlane with `horizontal 0`), or for a loop's limits
/// above and below them (ContainerHeader::Limits). `members` must not be empty.
[[nodiscard]] Box around_members(
    const std::vector<Box>& members, ContainerHeader header = ContainerHeader::Top, double tab = 0);
/// The same for the group `node` draws: with its outline's depth (LayoutNode::depth) beyond that
/// room, and at least as wide as its header (LayoutNode::least_width).
[[nodiscard]] Box around_members(const std::vector<Box>& members, const LayoutNode& node);
/// Places the groups of a graph (Grouping) round their members' boxes in `geometry`, innermost
/// first, and grows the containers they are declared in round them, except those in `keep`.
/// Every lane is boxed too, unless `boxed_lanes` (by node index) says which: the layered engine
/// lays the others out as lanes itself. With `only`, just the groups it names are placed. With
/// `corners`, a container keeps its top-left corner as it grows.
void place_groups(Geometry& geometry, const LayoutGraph& graph,
    const std::vector<bool>* boxed_lanes = nullptr,
    const std::unordered_set<std::string_view>* keep = nullptr,
    const std::unordered_set<std::string_view>* only = nullptr, bool corners = false);
/// How layout_around_groups draws what an engine left out.
struct GroupOptions {
    /// Groups and containers the engine places itself (pinned ones), by id.
    const std::unordered_set<std::string_view>* keep = nullptr;
    /// Lines to groups drawn straight, as radial and force draw lines, unless orthogonal or on
    /// ports.
    bool straight = false;
    /// Containers keep their corners as they grow round their groups (place_groups).
    bool corners = false;
    /// When set, routes the lines of a graph of every node but only the lines to groups, with every
    /// box as placed (an engine that routes each line on its own, as fixed does); those lines are
    /// taken from it, so a line keeps its `route`.
    std::function<Geometry(const LayoutGraph&, const Geometry&)> reroute;
};
/// Runs `engine` on the graph without its groups and the lines to them (an engine other than
/// layered places a group as any node), then places each group round its members and draws the
/// lines to it.
[[nodiscard]] Geometry layout_around_groups(const LayoutGraph& graph,
    const std::function<Geometry(const LayoutGraph&)>& engine, const GroupOptions& options = { });

/// The point the `pin … at` of `id` is measured from in a layout: the top-left corner of its frame
/// in `frames`, (0, 0) for one without a frame, or nullopt when its frame has no box in `nodes`.
[[nodiscard]] std::optional<Point> pin_origin(
    const PinFrames& frames, const OrderedMap<Box>& nodes, std::string_view id);

/// The way each level of a layered layout flows: the view's direction, or a container's own
/// (`layout of api direction right`), which its descendants inherit up to one of their own. In a
/// view laid out by another algorithm every level flows the view's way. It keeps views into
/// `graph` and `hints`, which must outlive it.
class FlowDirections {
public:
    FlowDirections(const LayoutGraph& graph, const std::vector<LayoutHint>& hints);
    /// The way the view's top level flows.
    [[nodiscard]] Direction view() const { return view_; }
    /// The way the children of `container` flow: its own direction or the nearest one above it,
    /// else the view's.
    [[nodiscard]] Direction inside(std::string_view container) const;
    /// The way the level that holds `element` flows: its parent's children's.
    [[nodiscard]] Direction around(std::string_view element) const;
    /// The way the level flows in which `a` and `b` are told apart: the children of their nearest
    /// common container, or the view's top level when they share none. An `order` pair is placed
    /// across that level's flow.
    [[nodiscard]] Direction between(std::string_view a, std::string_view b) const;
    /// The container `id` is drawn in, or null at the view's top level. Known only in a view with a
    /// `layout of` or a `pin … first` or `last` (a layered one): elsewhere always null.
    [[nodiscard]] const std::string_view* parent_of(std::string_view id) const;
    /// Whether the layout is the layered one, the only one with layers to put an element first or
    /// last in.
    [[nodiscard]] bool layered() const { return layered_; }
    /// Whether the layout has no direction at all (`radial`, `force`): an `align` with no axis
    /// lines up in a row there.
    [[nodiscard]] bool flowless() const { return flowless_; }
    /// Whether `hint`, one of the hints this was made from (by address), is the last `pin … first`
    /// or `last` to name `id`: an earlier one is overridden (lowering warns), so not judged. A copy
    /// of a hint is always judged. False for an element of a level that crossing lanes split into
    /// rows, each with ends of its own.
    [[nodiscard]] bool decides_end(const LayoutHint& hint, std::string_view id) const;
    /// Whether a `pin … at` puts `id` at a point, in a layered layout.
    [[nodiscard]] bool at_point(std::string_view id) const { return at_points_.contains(id); }

private:
    Direction view_;
    bool layered_ = true;
    bool flowless_ = false;
    /// The hints this was made from, and for each element a `pin … first` or `last` names, the
    /// index of the last one to name it.
    const std::vector<LayoutHint>* hints_ = nullptr;
    std::unordered_map<std::string_view, std::size_t> deciding_end_;
    std::unordered_set<std::string_view> at_points_; ///< into the hints' ids
    /// Levels ("" for the view's own) that crossing lanes split into rows, when ends are pinned.
    std::unordered_set<std::string_view> rowed_levels_;
    std::unordered_map<std::string_view, std::string_view> parent_; ///< into the graph's ids
    std::unordered_map<std::string_view, Direction> own_; ///< into the hints' ids
};

/// The axis an `align` lines its elements up on: its own, or for one across the flow (no axis
/// written) a row when the level its first two elements are told apart in flows down or up, a
/// column when it flows sideways, and a row in a layout with no direction.
[[nodiscard]] Axis align_axis(const AlignHint& align, const FlowDirections& flow);
/// The same in a layout whose every level flows `direction`.
[[nodiscard]] Axis align_axis(const AlignHint& align, Direction direction);

/// The point a `pin … at` of `id` says to have its box drawn at `box` in `geometry`: from the
/// corner of its frame (Geometry::pin_frames) before any turn, or from the view's.
[[nodiscard]] Point pin_point(const Geometry& geometry, std::string_view id, const Box& box);
/// The same from the corner of the box `frame` is drawn in, or the view's without one.
[[nodiscard]] Point pin_point_in(
    const Geometry& geometry, const std::string* frame, const Box& box);
/// A pin's coordinate worked out from two corners, without what subtracting them leaves behind the
/// third place.
[[nodiscard]] double pin_coordinate(double value);

/// Whether a hint holds in a finished layout. Hints naming nodes not in the layout count as unmet.
/// Each `order` pair is judged by the way the level it is placed in flows, a `pin … first` or
/// `last` against the other elements of its level, and a `pin … at` from the box `frames`
/// measures it from.
bool hint_satisfied(const LayoutHint& hint, const OrderedMap<Box>& nodes,
    const FlowDirections& flow, const PinFrames& frames);

/// The gap between lines drawn side by side where their routes would run on one track.
inline constexpr double kParallelLineGap = 4;
/// The closest separate_parallel_lines draws them where they do not fit `gap` apart: half of it.
/// A port grows along its side to hold its lines this far apart (place_ports).
inline constexpr double kMinParallelLineGap = kParallelLineGap / 2;
/// Spreads the lines of a finished layout that run on one track for a stretch across it, `gap`
/// apart and centred on it, ordered so that they cross as little as possible where they leave it.
/// Each run keeps its direction and the runs beside it keep theirs. An end moves only along a
/// side of an unturned box that is not in `outlined` (the nodes drawn smaller than their boxes,
/// whose lines end on the outline), an end at a port along the outer side of its port's box,
/// whatever the port's shape; an end at a table's row stays, and so does a line an exclusive arc
/// crosses. A moved line keeps its points as routed in EdgeRoute::routed.
void separate_parallel_lines(Geometry& geometry, const LayoutGraph& graph,
    const std::set<std::string, std::less<>>& outlined = { }, double gap = kParallelLineGap);
/// Drops points that lie on a straight line between their neighbours.
std::vector<Point> simplify(const std::vector<Point>& points);
/// Shortest orthogonal path between two points avoiding the obstacles; nullopt when none exists.
std::optional<std::vector<Point>> shortest_orthogonal(
    Point from, Point to, const std::vector<Box>& obstacles);
/// Orthogonal route between two boxes around obstacles. It keeps clear of its own two boxes too,
/// closer where they stand within the margin of each other, and runs through one only when no
/// route round them exists.
std::vector<Point> route_edge(
    const Box& source, const Box& target, const std::vector<Box>& obstacles);
/// The same, leaving and entering on the given sides where they are set (ports with a side).
std::vector<Point> route_edge(const Box& source, const Box& target,
    const std::vector<Box>& obstacles, std::optional<PortSide> source_side,
    std::optional<PortSide> target_side);
/// The route of the line `e` between its ends' boxes, round the obstacles, leaving and entering on
/// the given sides where they are set. A line on a loop's limit (is_loop_port) leaves the end limit
/// downwards or enters the begin limit from above, and keeps the full margin from its own ends, so
/// it never crosses the loop. Every engine routes a line it does not route itself through this.
std::vector<Point> route_line(const LayoutEdge& e, const Box& source, const Box& target,
    const std::vector<Box>& obstacles, std::optional<PortSide> source_side = std::nullopt,
    std::optional<PortSide> target_side = std::nullopt);
/// A label box on the longest route segment that keeps it clear of the obstacles.
Box label_on_route(
    const std::vector<Point>& points, Size size, const std::vector<Box>& obstacles = { });
/// The turn of each node of the graph a view rotates (its last `rotate`), leaving out 0° and nodes
/// drawn round others: a container is turned with what is in it (layout_nodes), so it holds nothing
/// in a graph that turns it, and a group (Grouping) is not turned.
std::map<std::string, double, std::less<>> view_rotations(
    const LayoutGraph& graph, const std::vector<LayoutHint>& hints);

/// Where `at`, drawn in `container` or on the page, would be if no container were turned: where the
/// text says a line's bend points are.
[[nodiscard]] Point before_turns(const Geometry& geometry, const std::string* container, Point at);

/// How many turned elements with others in them turn inside each other. Each takes up to 1.41 times
/// the room of what is in it, so without a limit the drawing grows exponentially with the nesting,
/// and everything in it is turned once per level. A deeper `rotate` is reported.
inline constexpr std::size_t kMaxTurnedDepth = 8;

/// `box` as it is beside the element `id` before the element's turn: what is drawn with a turned
/// container is worked out from its children's boxes there, and then turned with it.
[[nodiscard]] Box upright_beside(const Geometry& geometry, std::string_view id, const Box& box);

/// The nodes of `graph` with nothing in them, which lines go round: not a group its members are
/// `in` (a lane), a region lines cross as they cross a container's outline to reach what it holds.
[[nodiscard]] std::vector<std::string> open_boxes(const LayoutGraph& graph);
/// Nodes where `pin … at` puts them, from the corner of the container each is in, and edges along
/// their `route` hints (imported drawings). What has no pin stands in a row under the pinned boxes
/// beside it, and a container without a pinned size grows from its corner round what it holds.
Geometry fixed_layout(const LayoutGraph& graph, const std::vector<LayoutHint>& hints);
/// Participants side by side and the steps of the sequence one below the other.
Geometry sequence_layout(const ResolvedView& view, const Measure& measure);

/// How the layered engine routes the lines it lays out.
enum class LayeredRouting {
    /// In the channels between the layers, one track per line (the default).
    Channels,
    /// Every line by the orthogonal router (route_line) round the placed nodes, one at a time, as
    /// the
    /// engine routes a line no level can. Kept to compare the two routers on one placement; no view
    /// asks for it. The gaps between layers are still sized for the channels' tracks, and lines
    /// routed one at a time may run on top of each other and share an end point.
    AroundNodes,
};

/// The in-house layered engine (replaces ELK). With `constraints`, hints the layering misses are
/// applied by the constraint pass afterwards. With `previous` (the last layout of this view), its
/// nodes keep their layers (Geometry::layers) unless the edges force them out, and their order
/// within the layers unless another order crosses clearly less.
Geometry layered_layout(const LayoutGraph& graph, const std::vector<LayoutHint>& hints,
    bool constraints = true, const Geometry* previous = nullptr,
    LayeredRouting routing = LayeredRouting::Channels);
/// Members of each container as a tidy tree along the view's direction, parents centred over
/// their children; tree edges drawn org-chart style, the rest routed orthogonally.
Geometry tree_layout(const LayoutGraph& graph, const std::vector<LayoutHint>& hints);
/// Members of each container in view order, in rows (`down`, `up`) or columns (`right`, `left`)
/// of ⌈√n⌉; edges routed orthogonally.
Geometry grid_layout(const LayoutGraph& graph, const std::vector<LayoutHint>& hints);
/// Members of each container on rings around the best-connected one; straight edges.
Geometry radial_layout(const LayoutGraph& graph, const std::vector<LayoutHint>& hints);
/// Force-directed placement of each container's members (deterministic); straight edges.
Geometry force_layout(const LayoutGraph& graph, const std::vector<LayoutHint>& hints);
/// Lays out a graph with the engine its options name: `tree`, `grid`, `radial`, `force`, and
/// `layered` (with `previous` and `routing`) for every other name. `fixed` and `sequence` are not
/// graph engines.
Geometry graph_layout(const LayoutGraph& graph, const std::vector<LayoutHint>& hints,
    const Geometry* previous = nullptr, LayeredRouting routing = LayeredRouting::Channels);
/// The constraint pass: applies hints a layout did not honour and reroutes what moved, up to
/// four more times while that leaves fewer unmet.
Geometry apply_constraints(
    const LayoutGraph& graph, const Geometry& geometry, const std::vector<LayoutHint>& hints);

/// Where a node's outline runs: along the edges of its box, or inside them, touching the middle of
/// each side (a circle, of the two shorter ones), so that a line that ends on the box ends in the
/// air beside the shape.
enum class NodeOutline : std::uint8_t { Box, Rhombus, Ellipse, Circle };
/// The outline of a base shape (Measure::outline, base_shape).
[[nodiscard]] NodeOutline node_outline(std::string_view shape);
/// The outline an element is drawn with, as `measure` has it.
[[nodiscard]] NodeOutline element_outline(const Measure& measure, const Element& element);

/// Moves the ends of a layered layout's edges from the nodes' boxes onto their outlines, for
/// shapes smaller than their box (diamonds, ellipses, circles). `layout` does this already.
void clip_to_outlines(
    Geometry& geometry, const LayoutGraph& graph, const ResolvedView& view, const Measure& measure);

/// Places the view's notes, text and boxes around a finished layout: beside the element they are
/// attached to, around the elements they frame, at their coordinates, or (unanchored) notes in a
/// column to the right and text above the diagram. `layout` does this already.
void place_decorations(Geometry& geometry, const ResolvedView& view, const Measure& measure);
/// Takes the turns out of a view (`rotate a 30`), for a drawing that cannot show them: a draw.io or
/// BPMN export.
void drop_turns(View& view);
/// Lays out a view with the algorithm it names.
Result<Geometry> layout(const ResolvedView& view, const Measure& measure);
/// The same without the decorations (`place_decorations` adds them). Sizes and turns are applied
/// here, and a turned element's children, rows, ports and inner lines turn with it as one piece;
/// `previous` is the view's last layout, and `routing` how lines are routed, for the layered
/// engine.
Geometry layout_nodes(const ResolvedView& view, const Measure& measure,
    const Geometry* previous = nullptr, LayeredRouting routing = LayeredRouting::Channels);

} // namespace dd
