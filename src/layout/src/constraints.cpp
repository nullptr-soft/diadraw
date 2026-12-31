// Port of packages/layout/src/constraints.ts: hints the engine did not honour are applied after
// layout. `pin … at` moves a node to its coordinates (a nested one from its container's corner),
// `align` lines nodes up on the first node's centre line, `pin` puts a node beside its reference
// and `order` swaps nodes into the listed order. Nodes the moves land on are pushed aside across
// the flow, containers are refitted and every edge touching a moved node is rerouted around the
// others, off the held sides of its container; then containers grow round the lines rerouted inside
// them. Making room for one hint can undo another, so all of this repeats while that helps.

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <optional>
#include <ranges>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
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

    /// `el` moved to that side of `ref`, kPinGap away and with their middles in line.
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

    /// Sets `out.ignored_hints` to what is unmet of `hints` with the boxes of `out` where they are.
    void judge(Geometry& out, const LayoutGraph& graph, const std::vector<LayoutHint>& hints,
        const FlowDirections& flow)
    {
        out.ignored_hints.clear();
        for (const auto& h : hints) {
            if (!hint_satisfied(h, out.nodes, flow, graph.pin_frames)) {
                out.ignored_hints.push_back(h);
            }
        }
    }

} // namespace

/// One pass over the hints. Without `lines` it only places the boxes, which costs a fraction of
/// routing them, to tell what a pass leaves unmet.
static Geometry apply_round(const LayoutGraph& graph, const Geometry& geometry,
    const std::vector<LayoutHint>& hints, bool lines)
{
    const FlowDirections flow(graph, hints);
    std::vector<const LayoutHint*> unmet;
    for (const auto& h : hints) {
        if (!hint_satisfied(h, geometry.nodes, flow, graph.pin_frames)) {
            unmet.push_back(&h);
        }
    }
    if (unmet.empty()) {
        return geometry;
    }

    Geometry out = geometry;
    auto& nodes = out.nodes;
    // The nodes by number: a hint may name an element that is no node (-1), which no box is drawn
    // for.
    const NodeIndex index(graph.nodes);
    using Marks = std::vector<bool>; // by node
    const Marks none(graph.nodes.size(), false);
    auto id_of = [&](int v) -> const std::string& { return graph.nodes[v].id; };
    auto box_of = [&](int v) -> const Box* { return v < 0 ? nullptr : nodes.find(id_of(v)); };
    auto marked = [](const Marks& marks, int v) { return v >= 0 && marks[v]; };
    auto mark = [](Marks& marks, int v) {
        if (v >= 0) {
            marks[v] = true;
        }
    };
    Marks moved = none, fixed = none;

    // Smaller moves than this are none.
    constexpr double kMoved = 0.01;
    auto move_to = [&](int v, const Box& box) {
        const Box* old = box_of(v);
        if (!old) {
            return;
        }
        double dx = box.x - old->x, dy = box.y - old->y;
        if (std::fabs(dx) < kMoved && std::fabs(dy) < kMoved) {
            return;
        }
        std::vector<int> all { v }; // with what is inside it
        for (std::size_t at = 0; at < all.size(); ++at) {
            for (const int inside : index.children(all[at])) { // GCC 13 warns about an insert
                all.push_back(inside);
            }
        }
        for (const int n : all) {
            if (const Box* b = box_of(n)) {
                nodes.set(id_of(n), Box { b->x + dx, b->y + dy, b->width, b->height });
                moved[n] = true;
            }
        }
    };

    // `pin … at` first, every one (one the layout met moves nothing), outer boxes before what they
    // hold: a child's own pin is measured from its container's corner, so it is applied where that
    // now is, and moving the container carries it along.
    auto pinned_place = [&](const PinAtHint& at) -> std::optional<Box> {
        const Box* b = nodes.find(at.element);
        const std::optional<Point> from = pin_origin(graph.pin_frames, nodes, at.element);
        if (!b || !from) {
            return std::nullopt;
        }
        return Box { from->x + at.x, from->y + at.y, b->width, b->height };
    };
    std::vector<std::pair<std::size_t, const PinAtHint*>> pins_at;
    Marks at_points = none;
    std::vector<const PinAtHint*> pin_at(graph.nodes.size(), nullptr); // the last in `pins_at`
    for (const auto& h : hints) {
        if (const auto* at = std::get_if<PinAtHint>(&h)) {
            const int v = index.find(at->element);
            pins_at.emplace_back(index.depth(v), at);
            mark(at_points, v);
        }
    }
    std::stable_sort(pins_at.begin(), pins_at.end(),
        [](const auto& a, const auto& b) { return a.first < b.first; });
    const std::set<const LayoutHint*> unmet_set(unmet.begin(), unmet.end());
    for (const auto& [_, h] : pins_at) {
        const int v = index.find(h->element);
        if (v < 0) {
            continue;
        }
        if (const std::optional<Box> spot = pinned_place(*h)) {
            move_to(v, *spot);
        }
        fixed[v] = true;
        pin_at[v] = h;
    }
    // The containers pins inside are measured from, and in each the children those pins hold: the
    // pinned ones themselves, or the group blocks they are in.
    Marks frames = none, pinned_children = none;
    for (const auto& [_, h] : pins_at) {
        const auto frame = graph.pin_frames.find(h->element);
        if (frame == graph.pin_frames.end()) {
            continue;
        }
        const int holder = index.find(frame->second);
        int child = index.find(h->element);
        for (int up = index.parent(child); up >= 0 && up != holder; up = index.parent(child)) {
            child = up;
        }
        mark(frames, holder);
        mark(pinned_children, child);
    }
    auto pad_of = [&](int v) { return container_padding(graph.nodes[v]); };

    // Then `pin a below b`, against where its reference now is: one the layout did not honour, or
    // whose reference a pin at a point took away from it, goes beside its reference. Each element
    // is placed once, after its reference and what holds the reference, so a chain of pins
    // follows its first link; a cycle of pins is cut where it closes.
    // A pin on what is no node (a port) moves nothing, but its reference is placed in its turn, so
    // such elements have numbers too, after the nodes'.
    std::unordered_map<std::string_view, int> no_nodes;
    auto pin_end = [&](const ElementId& id) {
        const int v = index.find(id);
        return v >= 0
            ? v
            : no_nodes.emplace(id, index.size() + static_cast<int>(no_nodes.size())).first->second;
    };
    struct PinEnds {
        const LayoutHint* hint;
        int reference;
    };
    std::vector<std::vector<PinEnds>> pins_of(graph.nodes.size());
    std::vector<int> pinned_first; // the pins' elements, in the order written
    for (const auto& h : hints) {
        if (const auto* pin = std::get_if<PinHint>(&h)) {
            const int element = pin_end(pin->element), reference = pin_end(pin->reference);
            pins_of.resize(graph.nodes.size() + no_nodes.size());
            pins_of[element].push_back({ &h, reference });
            pinned_first.push_back(element);
        }
    }
    // Whether a pin at a point holds a box the pin's element is in and its reference is outside
    // it, where following the reference would take the box off its point.
    auto held_apart = [&](const PinHint& pin) {
        const int reference = index.find(pin.reference);
        for (int up = index.parent(index.find(pin.element)); up >= 0; up = index.parent(up)) {
            if (at_points[up] && !index.inside(reference, up)) {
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
    // Whether the element has no room at `target`, left of or above a reference that a pin at a
    // point holds in the same container: past the container's left or top, it would take the corner
    // out there, and the reference along, over itself. Beside it the other ways, the two stay
    // apart.
    auto no_room = [&](const PinHint& pin, const Box& target) {
        const bool left_of = pin.placement == Placement::LeftOf;
        if (!left_of && pin.placement != Placement::Above) {
            return false;
        }
        double left = target.x, top = target.y;
        int up = index.parent(index.find(pin.element));
        for (; up >= 0; up = index.parent(up)) {
            const ContainerPadding pad = pad_of(up);
            left -= pad.left;
            top -= pad.top;
            if (frames[up]) {
                break;
            }
        }
        const Box* frame = box_of(up);
        if (!frame || (left_of ? left >= frame->x - kMoved : top >= frame->y - kMoved)) {
            return false;
        }
        const int child = index.child_holding(up, index.find(pin.reference));
        return marked(pinned_children, child);
    };
    // Which pins to place on a walk: on the first, those the layout did not honour or whose
    // reference was taken away from them; on the second, those whose reference an align or order
    // moved away from them.
    std::function<bool(const LayoutHint*, const PinHint&, const Box&, const Box&)> wants
        = [&](const LayoutHint* hint, const PinHint& pin, const Box& el, const Box& ref) {
              return unmet_set.contains(hint) || !stays(pin, el, ref);
          };
    std::vector<bool> seen(pins_of.size(), false); // the nodes, then the pins' other elements
    std::function<void(int)> place = [&](int v) {
        if (v < 0 || seen[v]) {
            return; // at the top level, placed already, or a cycle closing here
        }
        seen[v] = true;
        const bool is_node = v < index.size();
        if (is_node) {
            // What holds it first: a container pinned beside another element carries it.
            place(index.parent(v));
        }
        for (const auto& [hint, reference] : pins_of[v]) {
            const auto& pin = std::get<PinHint>(*hint);
            const bool known = reference < index.size();
            if (reference == v || (is_node && known && index.inside(reference, v))) {
                continue; // beside what it holds: no place it can go
            }
            place(reference);
            const Box* el = is_node ? box_of(v) : nullptr;
            const Box* ref = known ? box_of(reference) : nullptr;
            if (!el || !ref || at_points[v]) {
                continue; // a pin at a point wins over a pin beside another element
            }
            if (!wants(hint, pin, *el, *ref)) {
                continue;
            }
            const Box target = place_beside(*el, *ref, pin.placement);
            if (no_room(pin, target)) {
                continue; // reported as a hint the layout could not meet
            }
            move_to(v, target);
            fixed[v] = true;
        }
    };
    for (const int element : pinned_first) {
        place(element);
    }

    // Then `align` and `order`, in the order written: those the layout did not honour, and an
    // align that a pin's move left out of line, lined up on the element the pin moved.
    // What the pins at a point and beside another element moved, with what those carried.
    const Marks pin_moved = moved;
    // The first of `ids` that a pin moved, or -1.
    auto pinned_in = [&](const std::vector<ElementId>& ids) {
        for (const ElementId& id : ids) {
            if (const int v = index.find(id); marked(pin_moved, v)) {
                return v;
            }
        }
        return -1;
    };
    std::vector<const LayoutHint*> lined_up;
    for (const auto& h : hints) {
        const auto* align = std::get_if<AlignHint>(&h);
        if ((align || std::holds_alternative<OrderHint>(h))
            && (unmet_set.contains(&h)
                || (align && pinned_in(align->elements) >= 0
                    && !hint_satisfied(h, nodes, flow, graph.pin_frames)))) {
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
            const int pinned = pinned_in(align->elements);
            const int first = pinned >= 0 ? pinned : index.find(align->elements.front());
            const Box* anchor = box_of(first);
            if (!anchor) {
                continue;
            }
            Point c = anchor->center();
            const Axis axis = align_axis(*align, flow);
            fixed[first] = true; // the others are lined up on it, so it is not pushed away
            for (const auto& id : align->elements) {
                const int v = index.find(id);
                const Box* b = box_of(v);
                if (!b || v == first || (pinned >= 0 && pin_moved[v])) {
                    continue;
                }
                Box target = *b;
                if (axis == Axis::Horizontal) {
                    target.y = c.y - b->height / 2;
                } else {
                    target.x = c.x - b->width / 2;
                }
                move_to(v, target);
                fixed[v] = true;
            }
        } else if (const auto* order = std::get_if<OrderHint>(hint)) {
            // Reuse the nodes' own slots across the flow, assigned in the listed order.
            std::vector<Box> boxes;
            std::vector<int> listed;
            for (const auto& id : order->elements) {
                const int v = index.find(id);
                if (const Box* b = box_of(v)) {
                    boxes.push_back(*b);
                    listed.push_back(v);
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
            for (std::size_t i = 1; i < slots.size(); ++i) {
                if (slots[i] - slots[i - 1] < kMoved) {
                    slots[i] = slots[i - 1] + kPinGap; // two at one slot have no order
                }
            }
            // One pinned at a point keeps its place: those before it go before it, and the others
            // after it.
            for (std::size_t p = 0; p < slots.size(); ++p) {
                if (!at_points[listed[p]]) {
                    continue;
                }
                auto half = [&](std::size_t i) {
                    return (across_x ? boxes[i].width : boxes[i].height) / 2;
                };
                slots[p] = across_x ? boxes[p].center().x : boxes[p].center().y;
                for (std::size_t i = p; i-- > 0 && !at_points[listed[i]];) {
                    if (slots[i] > slots[i + 1] - kMoved) {
                        slots[i] = slots[i + 1] - half(i + 1) - half(i) - kPinGap;
                    }
                }
                for (std::size_t i = p + 1; i < slots.size() && !at_points[listed[i]]; ++i) {
                    if (slots[i] < slots[i - 1] + kMoved) {
                        slots[i] = slots[i - 1] + half(i - 1) + half(i) + kPinGap;
                    }
                }
            }
            for (std::size_t i = 0; i < listed.size(); ++i) {
                Box b = *box_of(listed[i]);
                if (across_x) {
                    b.x = slots[i] - b.width / 2;
                } else {
                    b.y = slots[i] - b.height / 2;
                }
                move_to(listed[i], b);
                fixed[listed[i]] = true;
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
        seen.assign(seen.size(), false);
        for (const int element : pinned_first) {
            place(element);
        }
    }

    // Push nodes that a move landed on out of the way, across the flow.
    std::vector<int> leaves;
    for (int v = 0; v < index.size(); ++v) {
        if (index.is_leaf(v) && box_of(v)) {
            leaves.push_back(v);
        }
    }
    // The elements an `align` or a pin beside another places, by the way each is not to be pushed:
    // that would take it (or the container it is in) out of the line, or past the other.
    Marks keeps_x = none, keeps_y = none;
    for (const auto& h : hints) {
        if (const auto* align = std::get_if<AlignHint>(&h)) {
            // One with no axis keeps the row or column it makes in its level (in a layout with
            // no direction, a row): pushed along it, the node stays in line.
            auto& keeps = align_axis(*align, flow) == Axis::Vertical ? keeps_x : keeps_y;
            for (const auto& id : align->elements) {
                mark(keeps, index.find(id));
            }
        } else if (const auto* pin = std::get_if<PinHint>(&h)) {
            const bool level
                = pin->placement == Placement::LeftOf || pin->placement == Placement::RightOf;
            auto& keeps = level ? keeps_x : keeps_y;
            mark(keeps, index.find(pin->element));
            mark(keeps, index.find(pin->reference));
        }
    }
    // Most views keep nothing, and then no node's containers need a look.
    const bool any_x = std::ranges::find(keeps_x, true) != keeps_x.end(),
               any_y = std::ranges::find(keeps_y, true) != keeps_y.end();
    // Whether `marks` has the node or a container that holds it and not `other`.
    auto held_in = [&](const Marks& marks, int v, int other) {
        while (!marks[v]) {
            v = index.parent(v);
            if (v < 0 || index.inside(other, v)) {
                return false;
            }
        }
        return true;
    };
    for (int pass = 0; pass < 8; ++pass) {
        bool changed = false;
        for (const int a : leaves) {
            if (!moved[a]) {
                continue;
            }
            for (const int b : leaves) {
                if (a == b) {
                    continue;
                }
                Box A = *box_of(a), B = *box_of(b);
                if (!A.overlaps(B, kPinGap / 4)) {
                    continue;
                }
                // A pin at a point is met where it is written, so two boxes that each have one stay
                // there, over each other or not. Of the others, move whichever node no hint placed;
                // prefer moving the one that was not dragged. A container's pin does not hold what
                // is in it: the container goes back to its point below, whatever moved inside.
                const bool a_pinned = at_points[a], b_pinned = at_points[b];
                if (a_pinned && b_pinned) {
                    continue;
                }
                const bool keep_b
                    = b_pinned || (!a_pinned && held_in(fixed, b, a) && !held_in(fixed, a, b));
                const int victim = keep_b ? a : b;
                const Box& other = victim == a ? B : A;
                Box v = *box_of(victim);
                // Across the flow of the level the node sits in, or along it where a hint keeps the
                // node where it is across.
                const Direction direction = flow.around(id_of(victim));
                bool across_x = direction == Direction::Down || direction == Direction::Up;
                const int stayer = keep_b ? b : a;
                const bool x_kept = any_x && held_in(keeps_x, victim, stayer);
                if (const bool y_kept = any_y && held_in(keeps_y, victim, stayer);
                    x_kept != y_kept) {
                    across_x = y_kept;
                }
                double vc = across_x ? v.center().x : v.center().y;
                double oc = across_x ? other.center().x : other.center().y;
                double v_pos = across_x ? v.x : v.y;
                // Not over the left or top of a container that pins inside are measured from: they
                // would go along with its corner, onto what is pushed.
                bool forward = vc >= oc;
                if (const int up = index.parent(victim); !forward && marked(frames, up)) {
                    const Box& frame = *box_of(up);
                    const ContainerPadding pad = pad_of(up);
                    forward = across_x ? other.x - v.width - kPinGap / 2 < frame.x + pad.left
                                       : other.y - v.height - kPinGap / 2 < frame.y + pad.top;
                }
                double shift = forward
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
    std::vector<int> containers; // in the order of their first children
    for (int v = 0; v < index.size(); ++v) {
        if (index.place(v) == 0 && index.parent(v) >= 0) {
            containers.push_back(index.parent(v));
        }
    }
    std::ranges::stable_sort(containers, std::greater { }, [&](int v) { return index.depth(v); });
    for (const int c : containers) {
        const std::vector<int>& kids = index.children(c);
        const Box* laid = box_of(c);
        if (std::ranges::none_of(kids, [&](int k) { return moved[k] && box_of(k); })) {
            continue;
        }
        const ContainerPadding pad = pad_of(c);
        double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
        if (laid && frames[c]) {
            // Pins inside are measured from its corner, so it keeps it. It goes out only for a
            // child without a pin, and then what is pinned goes along; a pin over its edge is drawn
            // over it, as written.
            const Point corner { laid->x, laid->y };
            x0 = corner.x + pad.left;
            y0 = corner.y + pad.top;
            for (const int k : kids) {
                if (const Box* b = box_of(k); b && !pinned_children[k]) {
                    x0 = std::min(x0, b->x);
                    y0 = std::min(y0, b->y);
                }
            }
            const double dx = x0 - pad.left - corner.x, dy = y0 - pad.top - corner.y;
            x1 = x0;
            y1 = y0;
            for (const int k : kids) {
                if (const Box* b = box_of(k); b && pinned_children[k]) {
                    move_to(k, Box { b->x + dx, b->y + dy, b->width, b->height });
                }
            }
        }
        const bool keeps_corner = laid && frames[c];
        for (const int k : kids) {
            if (const Box* b = box_of(k)) {
                if (!keeps_corner) {
                    x0 = std::min(x0, b->x);
                    y0 = std::min(y0, b->y);
                }
                x1 = std::max(x1, b->x + b->width);
                y1 = std::max(y1, b->y + b->height);
            }
        }
        x0 -= pad.left;
        y0 -= pad.top;
        x1 += pad.right;
        y1 += pad.bottom;
        const Size size = container_size(graph.nodes[c], { x1 - x0, y1 - y0 });
        nodes.set(id_of(c), Box { x0, y0, size.width, size.height });
        moved[c] = true;
        // One pinned at a point goes back to it with what it holds: what stuck out of its left or
        // its top makes it larger, and does not move it.
        if (pin_at[c]) {
            if (const std::optional<Box> spot = pinned_place(*pin_at[c])) {
                move_to(c, *spot);
            }
        }
    }

    if (!lines) {
        judge(out, graph, hints, flow);
        return out;
    }

    // Reroute edges that touch anything that moved. A line inside a container keeps off the
    // sides of its border that cannot move out (see below) as it keeps off boxes, where it can.
    // Where a container is held: pinned, moved beside or in line with another, or inside one that
    // is. It keeps its left and top where they are, and so does one that pins inside are measured
    // from.
    Marks pinned = fixed;
    for (const auto& h : hints) {
        if (const auto* at = std::get_if<PinAtHint>(&h)) {
            mark(pinned, index.find(at->element));
        } else if (const auto* pin = std::get_if<PinHint>(&h)) {
            mark(pinned, index.find(pin->element));
        }
    }
    // A container in an `align` is lined up by its centre, which growing would move.
    Marks aligned = none;
    for (const auto& h : hints) {
        if (const auto* align = std::get_if<AlignHint>(&h)) {
            for (const auto& id : align->elements) {
                mark(aligned, index.find(id));
            }
        }
    }
    auto held = [&](int v) {
        bool holds = frames[v];
        for (int at = v; at >= 0 && !holds; at = index.parent(at)) {
            holds = pinned[at];
        }
        return holds;
    };
    // The innermost container round both ends of a line, or -1.
    auto home_of = [&](const LayoutEdge& e) {
        const auto [s, t] = index.ends(e);
        for (int up = index.parent(s); up >= 0; up = index.parent(up)) {
            if (up == t) {
                return -1;
            }
            if (index.inside(t, up)) {
                return up;
            }
        }
        return -1;
    };
    // Where a line inside a container keeps its margin from: its outline, less the room of a
    // header or tab on a side (whatever its padding holds beyond kContainerPadding).
    auto beyond = [&](int v) {
        const ContainerPadding pad = pad_of(v);
        return ContainerPadding { pad.top - kContainerPadding, pad.left - kContainerPadding,
            pad.bottom - kContainerPadding, pad.right - kContainerPadding };
    };
    // The held sides of a line's container, as one-pixel strips just outside them.
    auto walls_of = [&](const LayoutEdge& e) {
        std::vector<Box> walls;
        if (const int c = home_of(e); c >= 0 && held(c)) {
            if (const Box* found = box_of(c)) {
                const ContainerPadding d = beyond(c);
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
    std::vector<bool> rerouted(graph.edges.size(), false);
    auto reroute = [&](std::size_t line) {
        const LayoutEdge& e = graph.edges[line];
        const auto [source, target] = index.ends(e);
        const Box* s = box_of(source);
        const Box* t = box_of(target);
        if (!s || !t) {
            return;
        }
        std::vector<Box> obstacles;
        for (const int v : leaves) {
            if (v != source && v != target) {
                obstacles.push_back(*box_of(v));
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
            const Box home = *box_of(home_of(e));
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
        rerouted[line] = true;
    };
    auto reroute_touching = [&](const Marks& marks) {
        for (std::size_t line = 0; line < graph.edges.size(); ++line) {
            const auto [source, target] = index.ends(graph.edges[line]);
            if (marked(marks, source) || marked(marks, target)) {
                reroute(line);
            }
        }
    };
    reroute_touching(moved);

    // A rerouted line inside a container keeps as far off its border as off the boxes it passes
    // (kRouteMargin), and so does its label: the container grows round them, and round a child
    // container that grew, innermost first. A held one grows only to the right and down, so it
    // stays where it was put; one in an `align` does not grow (an align lines up centres). None
    // grows past what its parent holds or over a box outside it, and a line that left its
    // container to go round one is not pulled back in. Lines to a container that grew are
    // rerouted, and the containers round them grow again, a few rounds at most.
    std::vector<std::vector<std::size_t>> lines_in(graph.nodes.size());
    for (std::size_t line = 0; line < graph.edges.size(); ++line) {
        if (const int c = home_of(graph.edges[line]); c >= 0) {
            lines_in[c].push_back(line);
        }
    }
    // Two passes a round. Innermost first, the box each container would take: round its lines,
    // labels and the boxes its children would take, on the sides it may grow to. Then outermost
    // first, the box it gets: that, short of the boxes outside it and within what its parent got,
    // less the parent's padding, so a child never ends up outside its parent or in its padding.
    // Neither is ever smaller than the box it has.
    for (int round = 0; round < 3; ++round) {
        std::vector<std::optional<Box>> wanted(graph.nodes.size());
        bool any_wanted = false;
        for (const int c : containers) {
            const Box* found = box_of(c);
            if (!found) {
                continue;
            }
            const Box b = *found;
            double x0 = b.x, y0 = b.y, x1 = b.x + b.width, y1 = b.y + b.height;
            const ContainerPadding pad = pad_of(c);
            // Round the boxes its children would take, before they are settled: room a child does
            // not get in the end stays empty, which is no harm.
            for (const int k : index.children(c)) {
                if (wanted[k]) {
                    const Box& kb = *wanted[k];
                    x0 = std::min(x0, kb.x - pad.left);
                    y0 = std::min(y0, kb.y - pad.top);
                    x1 = std::max(x1, kb.x + kb.width + pad.right);
                    y1 = std::max(y1, kb.y + kb.height + pad.bottom);
                }
            }
            const ContainerPadding d = beyond(c);
            const Box reach = b.inflated(kRouteMargin);
            auto take = [&](Point p, bool near = false) {
                if (near || reach.contains(p)) {
                    x0 = std::min(x0, p.x - kRouteMargin - d.left);
                    y0 = std::min(y0, p.y - kRouteMargin - d.top);
                    x1 = std::max(x1, p.x + kRouteMargin + d.right);
                    y1 = std::max(y1, p.y + kRouteMargin + d.bottom);
                }
            };
            for (const std::size_t line : lines_in[c]) {
                if (!rerouted[line]) {
                    continue;
                }
                const EdgeRoute& r = *out.edges.find(graph.edges[line].id);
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
            if (held(c) || aligned[c]) {
                x0 = b.x;
                y0 = b.y;
            }
            if (aligned[c]) {
                x1 = b.x + b.width;
                y1 = b.y + b.height;
            }
            if (x0 < b.x || y0 < b.y || x1 > b.x + b.width || y1 > b.y + b.height) {
                wanted[c] = Box { x0, y0, x1 - x0, y1 - y0 };
                any_wanted = true;
            }
        }
        if (!any_wanted) {
            break;
        }
        Marks grown = none;
        bool any_grown = false;
        for (const int c : containers | std::views::reverse) {
            if (!wanted[c]) {
                continue;
            }
            const Box b = *box_of(c);
            double x0 = wanted[c]->x, y0 = wanted[c]->y, x1 = wanted[c]->x + wanted[c]->width,
                   y1 = wanted[c]->y + wanted[c]->height;
            const int parent = index.parent(c);
            if (const Box* found = box_of(parent)) {
                const Box& pb = *found; // already settled
                const ContainerPadding pad = pad_of(parent);
                x0 = std::max(x0, pb.x + pad.left);
                y0 = std::max(y0, pb.y + pad.top);
                x1 = std::min(x1, pb.x + pb.width - pad.right);
                y1 = std::min(y1, pb.y + pb.height - pad.bottom);
            }
            // Short of every box outside it on the sides it grows to, by kApart. A box it already
            // overlaps is left as it was.
            constexpr double kApart = kPinGap / 4;
            for (int v = 0; v < index.size(); ++v) {
                const Box* found_o = box_of(v);
                if (!found_o) {
                    continue;
                }
                const Box& o = *found_o;
                if (!Box { x0, y0, x1 - x0, y1 - y0 }.overlaps(o, kApart) || b.overlaps(o) || v == c
                    || index.inside(v, c) || index.inside(c, v)) {
                    continue;
                }
                if (o.x >= b.x + b.width) {
                    x1 = std::min(x1, o.x - kApart);
                } else if (o.x + o.width <= b.x) {
                    x0 = std::max(x0, o.x + o.width + kApart);
                } else if (o.y >= b.y + b.height) {
                    y1 = std::min(y1, o.y - kApart);
                } else if (o.y + o.height <= b.y) {
                    y0 = std::max(y0, o.y + o.height + kApart);
                }
            }
            x0 = std::min(x0, b.x);
            y0 = std::min(y0, b.y);
            x1 = std::max(x1, b.x + b.width);
            y1 = std::max(y1, b.y + b.height);
            if (x0 < b.x || y0 < b.y || x1 > b.x + b.width || y1 > b.y + b.height) {
                nodes.set(id_of(c), Box { x0, y0, x1 - x0, y1 - y0 });
                grown[c] = true;
                any_grown = true;
            }
        }
        if (!any_grown) {
            break;
        }
        // Lines to a container that grew start at its new border.
        reroute_touching(grown);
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
    judge(out, graph, hints, flow);
    return out;
}

Geometry apply_constraints(
    const LayoutGraph& graph, const Geometry& geometry, const std::vector<LayoutHint>& hints)
{
    constexpr int kRepeats = 4;
    Geometry best = apply_round(graph, geometry, hints, true);
    for (int round = 0; round < kRepeats && !best.ignored_hints.empty(); ++round) {
        // A hint that cannot be met stays unmet however often it is applied: the lines are routed
        // again only once placing the boxes alone is seen to help. (Containers grow round their
        // lines after that, so a pass that helps only by it is missed.)
        const std::size_t unmet = best.ignored_hints.size();
        if (apply_round(graph, best, hints, false).ignored_hints.size() >= unmet) {
            break;
        }
        Geometry next = apply_round(graph, best, hints, true);
        if (next.ignored_hints.size() >= unmet) {
            break;
        }
        best = std::move(next);
    }
    return best;
}

} // namespace dd
