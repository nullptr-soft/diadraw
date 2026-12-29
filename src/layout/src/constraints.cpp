// Port of packages/layout/src/constraints.ts: hints the engine did not honour are applied after
// layout. `pin … at` moves a node to its coordinates, `align` lines nodes up on the first node's
// centre line, `pin` puts a node beside its reference and `order` swaps nodes into the listed
// order. Nodes the moves land on are pushed aside across the flow, containers are refitted and
// every edge touching a moved node is rerouted around the others, off the held sides of its
// container; then containers grow round the lines rerouted inside them.

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "diadraw/layout/layout.hpp"

#include "constants.hpp"
#include "layout_steps.hpp"

namespace dd {

namespace {

    constexpr std::array kSides { PortSide::North, PortSide::East, PortSide::South,
        PortSide::West };

    constexpr double kPinGap
        = 40; // between a pinned node and its reference, and pushed-apart nodes

    Box place_beside(Box el, const Box& ref, Placement placement)
    {
        Point c = ref.center();
        switch (placement) {
        case Placement::Below:
            el.x = c.x - el.width / 2;
            el.y = ref.y + ref.height + kPinGap;
            break;
        case Placement::Above:
            el.x = c.x - el.width / 2;
            el.y = ref.y - kPinGap - el.height;
            break;
        case Placement::RightOf:
            el.x = ref.x + ref.width + kPinGap;
            el.y = c.y - el.height / 2;
            break;
        case Placement::LeftOf:
            el.x = ref.x - kPinGap - el.width;
            el.y = c.y - el.height / 2;
            break;
        }
        return el;
    }

} // namespace

Geometry apply_constraints(
    const LayoutGraph& graph, const Geometry& geometry, const std::vector<LayoutHint>& hints)
{
    const FlowDirections flow(graph, hints);
    std::vector<const LayoutHint*> unmet;
    for (const auto& h : hints) {
        if (!hint_satisfied(h, geometry.nodes, flow)) {
            unmet.push_back(&h);
        }
    }
    if (unmet.empty()) {
        return geometry;
    }

    Geometry out = geometry;
    auto& nodes = out.nodes;
    std::map<std::string, std::vector<std::string>, std::less<>> children;
    std::vector<std::string> parent_order;
    std::map<std::string, std::string, std::less<>> parent_of;
    std::map<std::string, ContainerPadding, std::less<>>
        pads; // where a container's differs from Top's
    std::map<std::string_view, const LayoutNode*, std::less<>>
        sized; // the nodes the view writes a `size` for, or whose header sets a least width
    for (const auto& n : graph.nodes) {
        if (n.header != ContainerHeader::Top || n.tab > 0) {
            pads.emplace(n.id, container_padding(n));
        }
        if (n.sized || n.least_width > 0) {
            sized.emplace(n.id, &n);
        }
        if (!n.parent) {
            continue;
        }
        parent_of[n.id] = *n.parent;
        if (!children.count(*n.parent)) {
            parent_order.push_back(*n.parent);
        }
        children[*n.parent].push_back(n.id);
    }
    auto is_leaf = [&](const std::string& id) { return !children.count(id); };
    std::function<void(const std::string&, std::vector<std::string>&)> descendants
        = [&](const std::string& id, std::vector<std::string>& acc) {
              auto it = children.find(id);
              if (it == children.end()) {
                  return;
              }
              for (const auto& c : it->second) {
                  acc.push_back(c);
                  descendants(c, acc);
              }
          };
    std::set<std::string, std::less<>> moved, fixed;

    // Smaller moves than this are none.
    constexpr double kMoved = 0.01;
    auto move_to = [&](const std::string& id, const Box& box) {
        const Box* old = nodes.find(id);
        if (!old) {
            return;
        }
        double dx = box.x - old->x, dy = box.y - old->y;
        if (std::fabs(dx) < kMoved && std::fabs(dy) < kMoved) {
            return;
        }
        std::vector<std::string> all { id };
        descendants(id, all);
        for (const auto& n : all) {
            const Box* b = nodes.find(n);
            if (!b) {
                continue;
            }
            nodes.set(n, Box { b->x + dx, b->y + dy, b->width, b->height });
            moved.insert(n);
        }
    };

    // How deep a node sits, and whether it is inside `container`: bounded walks up the parents.
    auto depth = [&](std::string_view id) {
        std::size_t n = 0;
        for (auto it = parent_of.find(id); it != parent_of.end() && n <= parent_of.size();
            it = parent_of.find(it->second)) {
            ++n;
        }
        return n;
    };
    auto inside = [&](std::string_view id, std::string_view container) {
        std::size_t steps = 0;
        for (auto it = parent_of.find(id); it != parent_of.end() && steps++ <= parent_of.size();
            it = parent_of.find(it->second)) {
            if (it->second == container) {
                return true;
            }
        }
        return false;
    };

    // `pin … at` first, every one (one the layout met moves nothing), outer boxes before what they
    // hold: moving a container carries its children along, so a child's own pin is applied after
    // it and stays where it is written.
    std::vector<std::pair<std::size_t, const PinAtHint*>> pins_at;
    std::set<std::string_view, std::less<>> at_points;
    for (const auto& h : hints) {
        if (const auto* at = std::get_if<PinAtHint>(&h)) {
            pins_at.emplace_back(depth(at->element), at);
            at_points.insert(at->element);
        }
    }
    std::stable_sort(pins_at.begin(), pins_at.end(),
        [](const auto& a, const auto& b) { return a.first < b.first; });
    const std::set<const LayoutHint*> unmet_set(unmet.begin(), unmet.end());
    for (const auto& [_, h] : pins_at) {
        if (const Box* b = nodes.find(h->element)) {
            move_to(h->element, Box { h->x, h->y, b->width, b->height });
        }
        fixed.insert(h->element);
    }

    // Then `pin a below b`, against where its reference now is: one the layout did not honour, or
    // whose reference a pin at a point took away from it, goes beside its reference. Each element
    // is placed once, after its reference and what holds the reference, so a chain of pins
    // follows its first link; a cycle of pins is cut where it closes.
    std::map<std::string_view, std::vector<const LayoutHint*>, std::less<>> pins_of;
    for (const auto& h : hints) {
        if (const auto* pin = std::get_if<PinHint>(&h)) {
            pins_of[pin->element].push_back(&h);
        }
    }
    // Whether a pin at a point holds a box the pin's element is in and its reference is outside
    // it, where following the reference would take the box off its point.
    auto held_apart = [&](const PinHint& pin) {
        std::size_t steps = 0;
        for (auto it = parent_of.find(pin.element);
            it != parent_of.end() && steps++ <= parent_of.size(); it = parent_of.find(it->second)) {
            if (at_points.contains(it->second) && !inside(pin.reference, it->second)) {
                return true;
            }
        }
        return false;
    };
    // Whether a pin the layout met stays where the layout put it: its element and reference were
    // moved together (or not at all), or a pin at a point holds the box its element is in and the
    // reference is outside it, where following the reference would take the box off its point.
    auto stays = [&](const PinHint& pin, const Box& el, const Box& ref) {
        const Box* laid_el = geometry.nodes.find(pin.element);
        const Box* laid_ref = geometry.nodes.find(pin.reference);
        if (!laid_el || !laid_ref
            || (std::fabs((ref.x - laid_ref->x) - (el.x - laid_el->x)) < kMoved
                && std::fabs((ref.y - laid_ref->y) - (el.y - laid_el->y)) < kMoved)) {
            return true;
        }
        return held_apart(pin);
    };
    // Which pins to place on a walk: on the first, those the layout did not honour or whose
    // reference was taken away from them; on the second, those whose reference an align or order
    // moved away from them.
    std::function<bool(const LayoutHint*, const PinHint&, const Box&, const Box&)> wants
        = [&](const LayoutHint* hint, const PinHint& pin, const Box& el, const Box& ref) {
              return unmet_set.contains(hint) || !stays(pin, el, ref);
          };
    std::set<std::string_view, std::less<>> seen;
    std::function<void(std::string_view)> place = [&](std::string_view id) {
        if (!seen.insert(id).second) {
            return; // placed already, or a cycle closing here
        }
        // What holds it first: a container pinned beside another element carries it.
        if (auto up = parent_of.find(id); up != parent_of.end()) {
            place(up->second);
        }
        const auto ps = pins_of.find(id);
        if (ps == pins_of.end()) {
            return;
        }
        for (const LayoutHint* hint : ps->second) {
            const auto& pin = std::get<PinHint>(*hint);
            if (pin.reference == pin.element || inside(pin.reference, pin.element)) {
                continue; // beside what it holds: no place it can go
            }
            place(pin.reference);
            const Box* el = nodes.find(pin.element);
            const Box* ref = nodes.find(pin.reference);
            if (!el || !ref || at_points.contains(pin.element)) {
                continue; // a pin at a point wins over a pin beside another element
            }
            if (!wants(hint, pin, *el, *ref)) {
                continue;
            }
            const Box target = place_beside(*el, *ref, pin.placement);
            move_to(pin.element, target);
            fixed.insert(pin.element);
        }
    };
    for (const auto& h : hints) {
        if (const auto* pin = std::get_if<PinHint>(&h)) {
            place(pin->element);
        }
    }

    // Then `align` and `order`, in the order written: those the layout did not honour, and an
    // align that a pin's move left out of line, lined up on the element the pin moved.
    // What the pins at a point and beside another element moved, with what those carried.
    const std::set<std::string, std::less<>> pin_moved = moved;
    auto pinned_in = [&](const std::vector<ElementId>& ids) -> const ElementId* {
        const auto it
            = std::ranges::find_if(ids, [&](const ElementId& i) { return pin_moved.contains(i); });
        return it == ids.end() ? nullptr : &*it;
    };
    std::vector<const LayoutHint*> lined_up;
    for (const auto& h : hints) {
        const auto* align = std::get_if<AlignHint>(&h);
        if ((align || std::holds_alternative<OrderHint>(h))
            && (unmet_set.contains(&h)
                || (align && pinned_in(align->elements) && !hint_satisfied(h, nodes, flow)))) {
            lined_up.push_back(&h);
        }
    }
    const OrderedMap<Box> before_lining = lined_up.empty() ? OrderedMap<Box> { } : nodes;
    for (const LayoutHint* hint : lined_up) {
        if (const auto* align = std::get_if<AlignHint>(hint)) {
            if (align->elements.empty()) {
                continue;
            }
            // On the first element, or on one a pin moved, which the others follow.
            const ElementId* pinned = pinned_in(align->elements);
            const ElementId& first = pinned ? *pinned : align->elements.front();
            const Box* anchor = nodes.find(first);
            if (!anchor) {
                continue;
            }
            Point c = anchor->center();
            for (const auto& id : align->elements) {
                const Box* b = nodes.find(id);
                if (!b || id == first || (pinned && pin_moved.contains(id))) {
                    continue;
                }
                Box target = *b;
                if (align->axis == Axis::Horizontal) {
                    target.y = c.y - b->height / 2;
                } else {
                    target.x = c.x - b->width / 2;
                }
                move_to(id, target);
                fixed.insert(id);
            }
        } else if (const auto* order = std::get_if<OrderHint>(hint)) {
            // Reuse the nodes' own slots across the flow, assigned in the listed order.
            std::vector<Box> boxes;
            for (const auto& id : order->elements) {
                if (const Box* b = nodes.find(id)) {
                    boxes.push_back(*b);
                }
            }
            if (boxes.size() != order->elements.size() || boxes.empty()) {
                continue;
            }
            // Across the flow of the level each pair is placed in. Pairs in levels that flow
            // different ways have no one axis to share slots on, so such an order stays reported.
            const Direction direction = order->elements.size() > 1
                ? flow.between(order->elements[0], order->elements[1])
                : flow.around(order->elements[0]);
            bool one_axis = true;
            for (std::size_t i = 1; i < order->elements.size() && one_axis; ++i) {
                const Direction d = flow.between(order->elements[i - 1], order->elements[i]);
                one_axis = (d == Direction::Down || d == Direction::Up)
                    == (direction == Direction::Down || direction == Direction::Up);
            }
            if (!one_axis) {
                continue;
            }
            const bool across_x = direction == Direction::Down || direction == Direction::Up;
            std::vector<double> slots;
            for (const auto& b : boxes) {
                slots.push_back(across_x ? b.center().x : b.center().y);
            }
            std::stable_sort(slots.begin(), slots.end());
            for (std::size_t i = 0; i < order->elements.size(); ++i) {
                const std::string& id = order->elements[i];
                Box b = *nodes.find(id);
                if (across_x) {
                    b.x = slots[i] - b.width / 2;
                } else {
                    b.y = slots[i] - b.height / 2;
                }
                move_to(id, b);
                fixed.insert(id);
            }
        }
    }

    // Once more for the pins whose reference an align or order moved away from them.
    if (!lined_up.empty()) {
        wants = [&](const LayoutHint*, const PinHint& pin, const Box& el, const Box& ref) {
            const Box* was_el = before_lining.find(pin.element);
            const Box* was_ref = before_lining.find(pin.reference);
            auto same = [](const Box& a, const Box& b) {
                return std::fabs(a.x - b.x) < kMoved && std::fabs(a.y - b.y) < kMoved;
            };
            // The reference moved and the element did not: an align or order that moved the
            // element itself is written about it, and stays. Of two pins on one element, the
            // first written that moves it wins here.
            return was_el && was_ref && !same(ref, *was_ref) && same(el, *was_el)
                && !held_apart(pin);
        };
        seen.clear();
        for (const auto& h : hints) {
            if (const auto* pin = std::get_if<PinHint>(&h)) {
                place(pin->element);
            }
        }
    }

    // Push nodes that a move landed on out of the way, across the flow.
    std::vector<std::string> leaves;
    for (const auto& n : graph.nodes) {
        if (is_leaf(n.id) && nodes.contains(n.id)) {
            leaves.push_back(n.id);
        }
    }
    for (int pass = 0; pass < 8; ++pass) {
        bool changed = false;
        for (const auto& a : leaves) {
            if (!moved.count(a)) {
                continue;
            }
            for (const auto& b : leaves) {
                if (a == b) {
                    continue;
                }
                Box A = *nodes.find(a), B = *nodes.find(b);
                if (!A.overlaps(B, kPinGap / 4)) {
                    continue;
                }
                // Move whichever node is not pinned; prefer moving the one that was not dragged.
                const std::string& victim = fixed.count(b) && !fixed.count(a) ? a : b;
                const Box& other = victim == a ? B : A;
                Box v = *nodes.find(victim);
                // Across the flow of the level the node sits in.
                const Direction direction = flow.around(victim);
                const bool across_x = direction == Direction::Down || direction == Direction::Up;
                double vc = across_x ? v.center().x : v.center().y;
                double oc = across_x ? other.center().x : other.center().y;
                double v_pos = across_x ? v.x : v.y;
                double shift = vc >= oc
                    ? (across_x ? other.x + other.width : other.y + other.height) + kPinGap / 2
                        - v_pos
                    : (across_x ? other.x - v.width : other.y - v.height) - kPinGap / 2 - v_pos;
                if (across_x) {
                    v.x += shift;
                } else {
                    v.y += shift;
                }
                move_to(victim, v);
                changed = true;
            }
        }
        if (!changed) {
            break;
        }
    }

    // Refit containers around their children, innermost first.
    std::vector<std::string> containers = parent_order;
    std::stable_sort(containers.begin(), containers.end(),
        [&](const std::string& a, const std::string& b) { return depth(b) < depth(a); });
    for (const auto& id : containers) {
        std::vector<Box> kids;
        bool any_moved = false;
        for (const auto& k : children[id]) {
            if (const Box* b = nodes.find(k)) {
                kids.push_back(*b);
                if (moved.count(k)) {
                    any_moved = true;
                }
            }
        }
        if (kids.empty() || !any_moved) {
            continue;
        }
        double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
        for (const auto& k : kids) {
            x0 = std::min(x0, k.x);
            y0 = std::min(y0, k.y);
            x1 = std::max(x1, k.x + k.width);
            y1 = std::max(y1, k.y + k.height);
        }
        const auto padded = pads.find(id);
        const ContainerPadding pad
            = padded == pads.end() ? container_padding(ContainerHeader::Top) : padded->second;
        x0 -= pad.left;
        y0 -= pad.top;
        x1 += pad.right;
        y1 += pad.bottom;
        Size size { x1 - x0, y1 - y0 };
        if (auto written = sized.find(id); written != sized.end()) {
            size = container_size(*written->second, size);
        }
        nodes.set(id, Box { x0, y0, size.width, size.height });
        moved.insert(id);
    }

    // Reroute edges that touch anything that moved. A line inside a container keeps off the
    // sides of its border that cannot move out (see below) as it keeps off boxes, where it can.
    auto within = [&](std::string_view id, std::string_view container) {
        for (auto it = parent_of.find(id); it != parent_of.end(); it = parent_of.find(it->second)) {
            if (it->second == container) {
                return true;
            }
        }
        return false;
    };
    // Where a container is held: pinned, moved beside or in line with another, or inside one that
    // is. It keeps its left and top where they are.
    std::set<std::string, std::less<>> pinned = fixed;
    for (const auto& h : hints) {
        if (const auto* at = std::get_if<PinAtHint>(&h)) {
            pinned.insert(at->element);
        } else if (const auto* pin = std::get_if<PinHint>(&h)) {
            pinned.insert(pin->element);
        }
    }
    // A container in an `align` is lined up by its centre, which growing would move.
    std::set<std::string, std::less<>> aligned;
    for (const auto& h : hints) {
        if (const auto* align = std::get_if<AlignHint>(&h)) {
            aligned.insert(align->elements.begin(), align->elements.end());
        }
    }
    auto held = [&](const std::string& id) {
        if (pinned.count(id)) {
            return true;
        }
        for (auto it = parent_of.find(id); it != parent_of.end(); it = parent_of.find(it->second)) {
            if (pinned.count(it->second)) {
                return true;
            }
        }
        return false;
    };
    // The innermost container round both ends of a line, if any.
    auto home_of = [&](const LayoutEdge& e) -> const std::string* {
        for (auto it = parent_of.find(e.source); it != parent_of.end();
            it = parent_of.find(it->second)) {
            if (it->second == e.target || within(e.target, it->second)) {
                return it->second == e.target ? nullptr : &it->second;
            }
        }
        return nullptr;
    };
    const ContainerPadding top_pad = container_padding(ContainerHeader::Top);
    auto pad_of = [&](std::string_view id) {
        const auto padded = pads.find(id);
        return padded == pads.end() ? top_pad : padded->second;
    };
    // Where a line inside a container keeps its margin from: its outline, less the room of a
    // header or tab on a side (whatever its padding holds beyond kContainerPadding).
    auto beyond = [&](std::string_view id) {
        const ContainerPadding pad = pad_of(id);
        return ContainerPadding { pad.top - kContainerPadding, pad.left - kContainerPadding,
            pad.bottom - kContainerPadding, pad.right - kContainerPadding };
    };
    // The held sides of a line's container, as one-pixel strips just outside them.
    auto walls_of = [&](const LayoutEdge& e) {
        std::vector<Box> walls;
        if (const std::string* c = home_of(e); c && held(*c)) {
            if (const Box* found = nodes.find(*c)) {
                const ContainerPadding d = beyond(*c);
                const Box b { found->x + d.left, found->y + d.top, found->width - d.left - d.right,
                    found->height - d.top - d.bottom };
                walls.push_back(Box { b.x - 1, b.y, 1, b.height });
                walls.push_back(Box { b.x, b.y - 1, b.width, 1 });
            }
        }
        return walls;
    };
    auto crosses = [](const std::vector<Point>& points, const Box& wall) {
        for (std::size_t i = 1; i < points.size(); ++i) {
            const Point& a = points[i - 1];
            const Point& p = points[i];
            if (std::max(a.x, p.x) >= wall.x && std::min(a.x, p.x) <= wall.x + wall.width
                && std::max(a.y, p.y) >= wall.y && std::min(a.y, p.y) <= wall.y + wall.height) {
                return true;
            }
        }
        return false;
    };
    // Whether a route runs through the inside of `b` (along or onto its border is not through).
    auto through = [](const std::vector<Point>& points, const Box& b) {
        for (std::size_t i = 1; i < points.size(); ++i) {
            const Point& a = points[i - 1];
            const Point& p = points[i];
            if (std::max(a.x, p.x) > b.x + 0.5 && std::min(a.x, p.x) < b.x + b.width - 0.5
                && std::max(a.y, p.y) > b.y + 0.5 && std::min(a.y, p.y) < b.y + b.height - 0.5) {
                return true;
            }
        }
        return false;
    };
    // The middle of a side, where the router starts a line out of it (route.cpp's port_of, which
    // takes the router's own side type).
    auto side_middle = [](const Box& b, PortSide side) {
        const Point c = b.center();
        const Point u = outward(side);
        return Point { c.x + u.x * b.width / 2, c.y + u.y * b.height / 2 };
    };
    std::set<std::string, std::less<>> rerouted;
    auto reroute = [&](const LayoutEdge& e) {
        const Box* s = nodes.find(e.source);
        const Box* t = nodes.find(e.target);
        if (!s || !t) {
            return;
        }
        std::set<std::string, std::less<>> skip { e.source, e.target };
        for (const std::string* id : { &e.source, &e.target }) {
            for (auto it = parent_of.find(*id); it != parent_of.end();
                it = parent_of.find(it->second)) {
                skip.insert(it->second);
            }
        }
        std::vector<Box> obstacles;
        for (const auto& id : leaves) {
            if (!skip.count(id)) {
                obstacles.push_back(*nodes.find(id));
            }
        }
        EdgeRoute route;
        // Where no way round keeps the margin off the walls too, the router falls back to a line
        // through them or through a box. The ends' other sides are tried then (the router tries
        // only the two that face each other; a loop's limit has one), and the shortest clean
        // route is kept; with none, the line is routed as if the walls were not there.
        const std::vector<Box> walls = walls_of(e);
        if (!walls.empty()) {
            auto walled = obstacles;
            walled.insert(walled.end(), walls.begin(), walls.end());
            // Inside its container, too: a long way round outside it is no better than today's.
            const Box home = *nodes.find(*home_of(e));
            auto clean = [&](const std::vector<Point>& points) {
                return std::all_of(points.begin(), points.end(),
                           [&](const Point& p) { return home.contains(p); })
                    && std::none_of(walls.begin(), walls.end(),
                        [&](const Box& w) { return crosses(points, w); })
                    && std::none_of(obstacles.begin(), obstacles.end(),
                        [&](const Box& o) { return through(points, o); })
                    && !through(points, *s) && !through(points, *t);
            };
            std::vector<Point> points = route_line(e, *s, *t, walled);
            if (!clean(points)) {
                points.clear();
                if (!is_loop_port(e.source_port) && !is_loop_port(e.target_port)) {
                    // Cheapest bound first, so the first clean route prunes the rest: no route is
                    // shorter than the distance between its sides' middles, nor has fewer than
                    // one bend when they are not in line. Ties keep the first pair in N/E/S/W
                    // order.
                    struct Pair {
                        double bound;
                        int index;
                        PortSide from, to;
                    };
                    std::array<Pair, 16> pairs { };
                    for (int i = 0; i < 16; ++i) {
                        const PortSide from = kSides[static_cast<std::size_t>(i / 4)],
                                       to = kSides[static_cast<std::size_t>(i % 4)];
                        const Point a = side_middle(*s, from), z = side_middle(*t, to);
                        const bool in_line
                            = std::fabs(a.x - z.x) < 0.01 || std::fabs(a.y - z.y) < 0.01;
                        pairs[static_cast<std::size_t>(i)] = { std::fabs(a.x - z.x)
                                + std::fabs(a.y - z.y) + (in_line ? 0 : kBendCost),
                            i, from, to };
                    }
                    std::sort(pairs.begin(), pairs.end(), [](const Pair& p, const Pair& q) {
                        return p.bound < q.bound || (p.bound == q.bound && p.index < q.index);
                    });
                    double best = kInf;
                    int best_index = 16;
                    for (const Pair& pair : pairs) {
                        if (pair.bound > best) {
                            break;
                        }
                        if (pair.bound == best && pair.index > best_index) {
                            continue;
                        }
                        auto tried = route_line(e, *s, *t, walled, pair.from, pair.to);
                        if (const double c = path_cost(tried);
                            (c < best || (c == best && pair.index < best_index)) && clean(tried)) {
                            best = c;
                            best_index = pair.index;
                            points = std::move(tried);
                        }
                    }
                }
            }
            route.points = std::move(points);
        }
        if (route.points.empty()) {
            route.points = route_line(e, *s, *t, obstacles);
        }
        const EdgeRoute* old = geometry.edges.find(e.id);
        if (old && old->label) {
            auto around = obstacles;
            around.push_back(*s);
            around.push_back(*t);
            around.insert(around.end(), walls.begin(), walls.end());
            route.label
                = label_on_route(route.points, { old->label->width, old->label->height }, around);
        }
        out.edges.set(e.id, std::move(route));
        rerouted.insert(e.id);
    };
    for (const auto& e : graph.edges) {
        if (moved.count(e.source) || moved.count(e.target)) {
            reroute(e);
        }
    }

    // A rerouted line inside a container keeps as far off its border as off the boxes it passes
    // (kRouteMargin), and so does its label: the container grows round them, and round a child
    // container that grew, innermost first. A held one grows only to the right and down, so it
    // stays where it was put; one in an `align` does not grow (an align lines up centres). None
    // grows past what its parent holds or over a box outside it, and a line that left its
    // container to go round one is not pulled back in. Lines to a container that grew are
    // rerouted, and the containers round them grow again, a few rounds at most.
    std::map<std::string, std::vector<const LayoutEdge*>, std::less<>> lines_in;
    for (const auto& e : graph.edges) {
        if (const std::string* c = home_of(e)) {
            lines_in[*c].push_back(&e);
        }
    }
    // Two passes a round. Innermost first, the box each container would take: round its lines,
    // labels and the boxes its children would take, on the sides it may grow to. Then outermost
    // first, the box it gets: that, short of the boxes outside it and within what its parent got,
    // less the parent's padding, so a child never ends up outside its parent or in its padding.
    // Neither is ever smaller than the box it has.
    for (int round = 0; round < 3; ++round) {
        std::map<std::string, Box, std::less<>> wanted;
        for (const auto& id : containers) {
            const Box* found = nodes.find(id);
            if (!found) {
                continue;
            }
            const Box b = *found;
            double x0 = b.x, y0 = b.y, x1 = b.x + b.width, y1 = b.y + b.height;
            const ContainerPadding pad = pad_of(id);
            // Round the boxes its children would take, before they are settled: room a child does
            // not get in the end stays empty, which is no harm.
            for (const auto& k : children[id]) {
                if (auto w = wanted.find(k); w != wanted.end()) {
                    const Box& kb = w->second;
                    x0 = std::min(x0, kb.x - pad.left);
                    y0 = std::min(y0, kb.y - pad.top);
                    x1 = std::max(x1, kb.x + kb.width + pad.right);
                    y1 = std::max(y1, kb.y + kb.height + pad.bottom);
                }
            }
            const ContainerPadding d = beyond(id);
            const Box reach = b.inflated(kRouteMargin);
            auto take = [&](Point p, bool near = false) {
                if (near || reach.contains(p)) {
                    x0 = std::min(x0, p.x - kRouteMargin - d.left);
                    y0 = std::min(y0, p.y - kRouteMargin - d.top);
                    x1 = std::max(x1, p.x + kRouteMargin + d.right);
                    y1 = std::max(y1, p.y + kRouteMargin + d.bottom);
                }
            };
            if (auto lines = lines_in.find(id); lines != lines_in.end()) {
                for (const LayoutEdge* e : lines->second) {
                    if (!rerouted.count(e->id)) {
                        continue;
                    }
                    const EdgeRoute& r = *out.edges.find(e->id);
                    for (const auto& p : r.points) {
                        take(p);
                    }
                    // A label on a line inside is inside too: all of it, when its middle is.
                    if (r.label && reach.contains(r.label->center())) {
                        const Box& l = *r.label;
                        take({ l.x, l.y }, true);
                        take({ l.x + l.width, l.y + l.height }, true);
                    }
                }
            }
            if (held(id) || aligned.count(id)) {
                x0 = b.x;
                y0 = b.y;
            }
            if (aligned.count(id)) {
                x1 = b.x + b.width;
                y1 = b.y + b.height;
            }
            if (x0 < b.x || y0 < b.y || x1 > b.x + b.width || y1 > b.y + b.height) {
                wanted[id] = Box { x0, y0, x1 - x0, y1 - y0 };
            }
        }
        if (wanted.empty()) {
            break;
        }
        std::set<std::string, std::less<>> grown;
        for (auto c = containers.rbegin(); c != containers.rend(); ++c) {
            const std::string& id = *c;
            auto w = wanted.find(id);
            if (w == wanted.end()) {
                continue;
            }
            const Box b = *nodes.find(id);
            double x0 = w->second.x, y0 = w->second.y, x1 = w->second.x + w->second.width,
                   y1 = w->second.y + w->second.height;
            if (auto parent = parent_of.find(id); parent != parent_of.end()) {
                if (const Box* found = nodes.find(parent->second)) {
                    const Box& pb = *found; // already settled
                    const ContainerPadding pad = pad_of(parent->second);
                    x0 = std::max(x0, pb.x + pad.left);
                    y0 = std::max(y0, pb.y + pad.top);
                    x1 = std::min(x1, pb.x + pb.width - pad.right);
                    y1 = std::min(y1, pb.y + pb.height - pad.bottom);
                }
            }
            // Short of every box outside it on the sides it grows to, by kGap. A box it already
            // overlaps is left as it was.
            constexpr double kGap = kPinGap / 4;
            for (const auto& n : graph.nodes) {
                const Box* found_o = nodes.find(n.id);
                if (!found_o) {
                    continue;
                }
                const Box& o = *found_o;
                if (!Box { x0, y0, x1 - x0, y1 - y0 }.overlaps(o, kGap) || b.overlaps(o)
                    || n.id == id || within(n.id, id) || within(id, n.id)) {
                    continue;
                }
                if (o.x >= b.x + b.width) {
                    x1 = std::min(x1, o.x - kGap);
                } else if (o.x + o.width <= b.x) {
                    x0 = std::max(x0, o.x + o.width + kGap);
                } else if (o.y >= b.y + b.height) {
                    y1 = std::min(y1, o.y - kGap);
                } else if (o.y + o.height <= b.y) {
                    y0 = std::max(y0, o.y + o.height + kGap);
                }
            }
            x0 = std::min(x0, b.x);
            y0 = std::min(y0, b.y);
            x1 = std::max(x1, b.x + b.width);
            y1 = std::max(y1, b.y + b.height);
            if (x0 < b.x || y0 < b.y || x1 > b.x + b.width || y1 > b.y + b.height) {
                nodes.set(id, Box { x0, y0, x1 - x0, y1 - y0 });
                grown.insert(id);
            }
        }
        if (grown.empty()) {
            break;
        }
        // Lines to a container that grew start at its new border.
        for (const auto& e : graph.edges) {
            if (grown.count(e.source) || grown.count(e.target)) {
                reroute(e);
            }
        }
    }

    for (const auto& b : nodes) {
        out.width = std::max(out.width, b.x + b.width);
        out.height = std::max(out.height, b.y + b.height);
    }
    for (const auto& r : out.edges) {
        for (const auto& p : r.points) {
            out.width = std::max(out.width, p.x);
            out.height = std::max(out.height, p.y);
        }
    }
    out.ignored_hints.clear();
    for (const auto& h : hints) {
        if (!hint_satisfied(h, nodes, flow)) {
            out.ignored_hints.push_back(h);
        }
    }
    return out;
}

} // namespace dd
