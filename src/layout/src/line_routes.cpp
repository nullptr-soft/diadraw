// Lines routed after the layout: a fixed layout's connectors, lines that end on lines, and lines
// drawn by their edge style.
// Arithmetic follows the TypeScript expression by expression, so results match to the last bit.

#include "diadraw/layout/layout.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include "diadraw/render/svg.hpp"

#include "layout_steps.hpp"

namespace dd {

namespace {

    constexpr double kConnectorGap = 40;

} // namespace

/// Places the connectors of a fixed layout, which has no `pin` for them: each just off a side of
/// its end, out of the source along the view's direction and into the target against it, out of
/// a port's side for a line at a port, or off another side where that one is taken (but at a loop,
/// always off the limit the line is at, whether or not it is free). A straight line
/// joins them, long enough for the label. Containers and lanes stay as the fixed layout drew them.
void LayoutFinish::place_fixed_connectors(
    const std::vector<LayoutNode>& connectors, const std::vector<LayoutEdge>& stubs)
{
    if (connectors.empty()) {
        return;
    }
    Point along { 0, 1 };
    switch (view.view.layout.direction) {
    case Direction::Down:
        break;
    case Direction::Up:
        along = { 0, -1 };
        break;
    case Direction::Right:
        along = { 1, 0 };
        break;
    case Direction::Left:
        along = { -1, 0 };
        break;
    }
    std::unordered_map<std::string_view, const ResolvedConnector*> lines;
    for (const auto& c : view.connectors) {
        lines.emplace(c.relationship.id, &c);
    }
    std::unordered_map<std::string_view, const LayoutEdge*> stub_of;
    for (const auto& s : stubs) {
        stub_of.emplace(s.id, &s);
    }
    for (const auto& n : connectors) {
        auto of = connector_of(n.id);
        if (!of) {
            continue;
        }
        auto line = lines.find(of->first);
        if (line == lines.end()) {
            continue;
        }
        const Relationship& r = line->second->relationship;
        const bool source = of->second == ConnectorEnd::Source;
        const Box* found = g.nodes.find(source ? r.source.element : r.target.element);
        if (!found) {
            continue;
        }
        Box end = *found;
        auto stub = stub_of.find(n.id);
        const std::optional<Size> label
            = stub != stub_of.end() ? stub->second->label : std::nullopt;
        Point mid_end = end.center();
        Point first = source ? along : Point { -along.x, -along.y };
        // At a row (place_rows placed it), the short line leaves its table from the row's side,
        // east first, then west: never through the table's other rows.
        bool at_row = false;
        if (stub != stub_of.end()
            && (source ? stub->second->source_row : stub->second->target_row)) {
            if (const Box* table
                = g.nodes.find(source ? stub->second->source : stub->second->target)) {
                mid_end = { table->x + table->width / 2, found->y + found->height / 2 };
                end = *table; // east and west only, so the side's middle is the row's
                first = { 1, 0 };
                at_row = true;
            }
        }
        // At a port, the short line leaves outward from the side of its owner the port is on; at a
        // loop's limit, from that limit, and only there.
        bool on_limit = false;
        if (stub != stub_of.end()) {
            if (const auto& port = source ? stub->second->source_port : stub->second->target_port;
                is_loop_port(port)) {
                on_limit = true;
                first = loop_port_side(*port) == PortSide::North ? Point { 0, -1 } : Point { 0, 1 };
            } else if (port) {
                if (const Box* owner
                    = g.nodes.find(source ? stub->second->source : stub->second->target)) {
                    first = outward(nearest_side(*owner, mid_end));
                }
            }
        }
        const Point turned { -first.y, first.x };
        Box box { };
        Point side { }, near { };
        bool placed = false;
        // At a row, east and west only (the opposite of `first`, then the turns, are skipped).
        const std::array<Point, 4> sides { first, Point { -first.x, -first.y }, turned,
            Point { -turned.x, -turned.y } };
        for (std::size_t k = 0; k < (at_row ? 2U : 4U); ++k) {
            const Point u = sides[k];
            const bool vertical = u.x == 0;
            // The middle of the end's side, and room for the label beside the line.
            const Point at { mid_end.x + u.x * end.width / 2, mid_end.y + u.y * end.height / 2 };
            const double gap = std::max(
                kConnectorGap, label ? (vertical ? label->height : label->width) + 24 : 0.0);
            const double half = vertical ? n.height / 2 : n.width / 2;
            const Point c { at.x + u.x * (gap + half), at.y + u.y * (gap + half) };
            const Box b { c.x - n.width / 2, c.y - n.height / 2, n.width, n.height };
            const Box room { b.x - 8, b.y - 8, b.width + 16, b.height + 16 };
            // Clear of every box but the containers the end is in.
            bool clear = true;
            for (const auto& other : g.nodes) {
                if (!end.within(other) && room.overlaps(other)) {
                    clear = false;
                }
            }
            if (!placed || clear) {
                box = b;
                side = at;
                near = { c.x - u.x * half, c.y - u.y * half };
                placed = true;
            }
            if (clear || on_limit) {
                break;
            }
        }
        g.nodes.set(n.id, box);
        EdgeRoute route;
        route.points
            = source ? std::vector<Point> { side, near } : std::vector<Point> { near, side };
        if (label) {
            route.label = label_on_route(route.points, *label, { box, end });
        }
        g.edges.set(n.id, std::move(route));
        g.width = std::max(g.width, box.x + box.width);
        g.height = std::max(g.height, box.y + box.height);
    }
}

namespace {

    /// The point halfway along a route, by length: where a label with no spot of its own sits.
    Point midpoint(const std::vector<Point>& points)
    {
        const Box at = label_at(points, Size { 0, 0 }, LabelAnchor { });
        return { at.x, at.y };
    }

} // namespace

void LayoutFinish::place_label_spots()
{
    for (const auto& e : graph.edges) {
        if (!e.label_spot) {
            continue;
        }
        const EdgeRoute* found = g.edges.find(e.id);
        if (!found || !found->label || found->points.size() < 2) {
            continue;
        }
        EdgeRoute route = *found;
        // In a fixed view `labelOffset` and `align` move it from the word's spot.
        route.label = label_at_spot(route.points, { found->label->width, found->label->height },
            *e.label_spot, e.label_anchor.value_or(LabelAnchor { }));
        g.edges.set(e.id, std::move(route));
    }
}

/// Routes each line that ends on a line, once the line it ends on has its route: from its
/// element's outline, or the middle of a line, to the middle of the line it ends on, through the
/// waypoints its route hint gives. Then the dashed line of each element attached to a line.
void LayoutFinish::route_lines_on_lines()
{
    std::map<std::string, const RouteHint*, std::less<>> hints;
    bool any = false;
    for (const auto& r : view.relationships) {
        any = any || r.source.relationship || r.target.relationship;
    }
    for (const auto& e : view.elements) {
        any = any || e.on_relationship;
    }
    if (!any) {
        return;
    }
    for (const auto& h : view.view.hints) {
        if (const auto* route = std::get_if<RouteHint>(&h)) {
            hints[route->relationship] = route;
        }
    }
    auto turn = [&](const std::string& id) {
        const double* degrees = g.rotations.find(id);
        return degrees ? *degrees : 0.0;
    };
    // The view lists a line on a line after the line it ends on (resolve_view).
    for (const auto& r : view.relationships) {
        if (!r.source.relationship && !r.target.relationship) {
            continue;
        }
        auto line_point = [&](const Endpoint& end) -> std::optional<Point> {
            if (!end.relationship) {
                return std::nullopt;
            }
            const EdgeRoute* on = g.edges.find(*end.relationship);
            // A line drawn as connectors: the short line at its source, else at its target.
            if (!on) {
                on = g.edges.find(connector_id(*end.relationship, ConnectorEnd::Source));
            }
            if (!on) {
                on = g.edges.find(connector_id(*end.relationship, ConnectorEnd::Target));
            }
            if (!on || on->points.empty()) {
                return std::nullopt;
            }
            return midpoint(on->points);
        };
        const std::optional<Point> source_at = line_point(r.source);
        const std::optional<Point> target_at = line_point(r.target);
        const Box* source_box = r.source.relationship ? nullptr : g.nodes.find(r.source.element);
        const Box* target_box = r.target.relationship ? nullptr : g.nodes.find(r.target.element);
        if ((!source_at && !source_box) || (!target_at && !target_box)) {
            continue;
        }
        std::vector<Point> waypoints;
        if (auto it = hints.find(r.id); it != hints.end()) {
            for (const auto& p : it->second->points) {
                waypoints.push_back({ p.x, p.y });
            }
        }
        // An element's end leaves its outline toward the next point of the route.
        const Point toward_source = !waypoints.empty() ? waypoints.front()
            : target_at                                ? *target_at
                                                       : target_box->center();
        const Point toward_target = !waypoints.empty() ? waypoints.back()
            : source_at                                ? *source_at
                                                       : source_box->center();
        EdgeRoute route;
        route.points.push_back(source_at
                ? *source_at
                : source_box->boundary_point(toward_source, turn(r.source.element)));
        route.points.insert(route.points.end(), waypoints.begin(), waypoints.end());
        route.points.push_back(target_at
                ? *target_at
                : target_box->boundary_point(toward_target, turn(r.target.element)));
        if (measure.edge_label) {
            if (auto size = measure.edge_label(
                    r, relationship_classifier_line(r, view.kinds, view.libraries))) {
                route.label = label_on_route(route.points, *size, { });
            }
        }
        g.edges.set(r.id, std::move(route));
    }
    for (const auto& e : view.elements) {
        if (!e.on_relationship) {
            continue;
        }
        const EdgeRoute* on = g.edges.find(*e.on_relationship);
        // A line drawn as connectors: what is on it hangs from the short line at its source.
        if (!on) {
            on = g.edges.find(connector_id(*e.on_relationship, ConnectorEnd::Source));
        }
        if (!on) {
            on = g.edges.find(connector_id(*e.on_relationship, ConnectorEnd::Target));
        }
        const Box* box = g.nodes.find(e.id);
        if (!on || on->points.empty() || !box) {
            continue;
        }
        const Point to = midpoint(on->points);
        g.attachments.set(e.id, std::vector<Point> { box->boundary_point(to, turn(e.id)), to });
    }
}

std::vector<Box> leaf_boxes(const Geometry& g, const LayoutGraph& graph)
{
    const NodeIndex index(graph.nodes);
    std::vector<Box> out;
    for (int v = 0; v < index.size(); ++v) {
        if (index.is_leaf(v)) {
            if (const Box* b = g.nodes.find(graph.nodes[v].id)) {
                out.push_back(*b);
            }
        }
    }
    return out;
}

/// In an automatic layout a straight or `perpendicular` line is drawn from where the engine put
/// its ends, not along the engine's route: the engine still ranks and places by it. Linear in the
/// lines; no line goes round another box, as in a fixed view.
void LayoutFinish::route_by_edge_style()
{
    auto drawn_by_style = [](const LayoutEdge& e) {
        return (e.routing == EdgeRouting::Straight || e.routing == EdgeRouting::Perpendicular)
            && !e.stem && e.source != e.target;
    };
    if (std::none_of(graph.edges.begin(), graph.edges.end(), drawn_by_style)) {
        return;
    }
    auto turn = [&](const std::string& id) {
        const double* d = g.rotations.find(id);
        return d ? *d : 0.0;
    };
    // A label keeps clear of the boxes, its ends' too, as the engines place it: the leaves, worked
    // out once.
    const std::vector<Box> leaves = leaf_boxes(g, graph);
    for (const auto& e : graph.edges) {
        if (!drawn_by_style(e)) {
            continue;
        }
        const EdgeRoute* found = g.edges.find(e.id);
        const Box* s = g.nodes.find(e.source);
        const Box* t = g.nodes.find(e.target);
        if (!found || !s || !t) {
            continue;
        }
        const double ts = turn(e.source), tt = turn(e.target);
        EdgeRoute r;
        if (e.routing == EdgeRouting::Straight) {
            r.points = { s->boundary_point(t->center(), ts), t->boundary_point(s->center(), tt) };
        } else {
            r.points = perpendicular_route(*s, ts, *t, tt, std::nullopt, std::nullopt, { });
            r.stubs = true;
        }
        if (found->label) {
            r.label
                = label_on_route(r.points, { found->label->width, found->label->height }, leaves);
        }
        g.edges.set(e.id, std::move(r));
    }
}

} // namespace dd
