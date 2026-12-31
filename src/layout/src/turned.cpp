// Views that turn an element with others drawn in it (`rotate shop 30` on a container, a table or
// the owner of a port): each is laid out upright on its own, then turned into place as one piece.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <iterator>
#include <map>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

#include "diadraw/layout/layout.hpp"
#include "diadraw/render/svg.hpp"

#include "layout_steps.hpp"

namespace dd {

namespace {

    /// What is laid out together, upright: the view itself, or one turned element and everything
    /// drawn in it. A turned element inside it is one box here, and has a frame of its own.
    struct Frame {
        std::string turned; ///< the element this frame is of; empty for the view's
        double degrees = 0;
        std::size_t parent = 0; ///< the frame the element's box is in
        std::size_t depth = 0;
        SharedItems<Element> elements;
        SharedItems<Relationship> relationships;
        std::vector<ResolvedConnector> connectors;
        std::vector<Group> groups;
        std::vector<LayoutHint> hints;
        /// Lines and connectors with an end inside a turned element of this frame, as the view
        /// draws them, routed again once that element is in place.
        SharedItems<Relationship> crossing;
        std::vector<ResolvedConnector> crossing_connectors;
        /// Lines on lines, and elements attached to lines, of which some part is in another frame.
        SharedItems<Relationship> lines_on_lines;
        SharedItems<Element> attached;
    };

    constexpr std::size_t kView = 0; // the view's own frame

    /// How many boxes a line into a turned element is routed round, those nearest to it: finding a
    /// way takes time with the square of their number, for every such line at every edit.
    constexpr std::size_t kMaxObstacles = 24;

    /// The view split into frames, each element, line and hint in the one it is laid out in.
    class Frames {
    public:
        /// Makes the view's own frame and one for each `turned` element, given with its degrees,
        /// and shares out all of the view between them.
        Frames(const ResolvedView& view, const std::vector<std::pair<ElementId, double>>& turned)
            : view_(view)
        {
            elements_.reserve(view.elements.size());
            for (const auto& e : view.elements) {
                elements_.emplace(e.id, &e);
                if (e.parent) {
                    holders_.insert(*e.parent);
                }
            }
            frames.emplace_back();
            for (const auto& [id, degrees] : turned) {
                own_.emplace(elements_.at(id)->id, frames.size());
                Frame& f = frames.emplace_back();
                f.turned = id;
                f.degrees = degrees;
            }
            find_homes();
            for (std::size_t i = 1; i < frames.size(); ++i) {
                frames[i].parent = home(frames[i].turned);
            }
            find_depths();
            add_elements();
            add_groups();
            add_lines();
            add_hints();
        }

        std::vector<Frame> frames;
        /// Hints that are not honoured: those that tie elements of different frames together, and
        /// turns of elements with others in them that turned_wholes leaves upright.
        std::vector<LayoutHint> unmet;

        /// The frames, each before the one it is in.
        [[nodiscard]] std::vector<std::size_t> innermost_first() const
        {
            std::vector<std::size_t> out(frames.size());
            for (std::size_t i = 0; i < out.size(); ++i) {
                out[i] = i;
            }
            std::ranges::stable_sort(out, std::ranges::greater { },
                [&](std::size_t i) { return i == kView ? 0 : frames[i].depth; });
            return out;
        }

        /// What each frame's layout was in `previous`, a layout of the whole view: its boxes
        /// upright again, its layers and its lines, by which the layered engine keeps the order.
        [[nodiscard]] std::vector<Geometry> split_previous(const Geometry& previous) const
        {
            std::vector<Geometry> out(frames.size());
            auto frame_of = [&](std::string_view node) {
                const auto group = group_nodes_.find(node);
                return group == group_nodes_.end() ? home(node) : group->second;
            };
            for (const auto& id : previous.nodes.keys()) {
                const Box& box = *previous.nodes.find(id);
                const std::size_t at = frame_of(id);
                out[at].nodes.set(
                    id, at == kView ? box : upright_beside(previous, frames[at].turned, box));
                if (const auto own = own_.find(id); own != own_.end()) {
                    out[own->second].nodes.set(id, box);
                    out[own->second].layers.emplace(id, NodeLayer { });
                }
            }
            for (const auto& [id, layer] : previous.layers) {
                const auto own = own_.find(layer.container);
                out[own == own_.end() ? frame_of(layer.container) : own->second]
                    .layers.insert_or_assign(id, layer);
            }
            std::unordered_map<std::string, std::size_t, StringHash, std::equal_to<>> connectors;
            for (std::size_t i = 0; i < frames.size(); ++i) {
                for (const auto& c : frames[i].connectors) {
                    if (c.source) {
                        connectors.emplace(
                            connector_id(c.relationship.id, ConnectorEnd::Source), i);
                    }
                    if (c.target) {
                        connectors.emplace(
                            connector_id(c.relationship.id, ConnectorEnd::Target), i);
                    }
                }
            }
            bool gone = false;
            for (const auto& id : previous.edges.keys()) {
                if (const auto line = line_home_.find(id); line != line_home_.end()) {
                    out[line->second].edges.set(id, previous.edges.get(id));
                } else if (const auto cut = connectors.find(id); cut != connectors.end()) {
                    out[cut->second].edges.set(id, previous.edges.get(id));
                } else if (!gone) {
                    // A line the view no longer has: one in every frame is enough for each to find
                    // its lines changed, as the layout of a whole view would.
                    gone = true;
                    for (Geometry& g : out) {
                        g.edges.set(id, previous.edges.get(id));
                    }
                }
            }
            return out;
        }

    private:
        /// The frame the element's box is laid out in; the view's for an id the view does not draw.
        [[nodiscard]] std::size_t home(std::string_view id) const
        {
            const auto it = home_.find(id);
            return it == home_.end() ? kView : it->second;
        }
        /// The innermost frame an element is in: a turned one's own.
        [[nodiscard]] std::size_t innermost(std::string_view id) const
        {
            const auto it = own_.find(id);
            return it == own_.end() ? home(id) : it->second;
        }

        /// An element is at home in the frame of the nearest turned element around it.
        void find_homes()
        {
            std::vector<std::string_view> chain;
            for (const auto& e : view_.elements) {
                chain.clear();
                std::size_t frame = kView;
                // Up to an element whose frame is known, or the turned one around it. The bound
                // guards a cycle of parents, which a model read from JSON may have.
                for (const Element* at = &e; chain.size() <= view_.elements.size();) {
                    if (const auto known = home_.find(at->id); known != home_.end()) {
                        frame = known->second;
                        break;
                    }
                    chain.push_back(at->id);
                    const auto up = at->parent ? elements_.find(*at->parent) : elements_.end();
                    if (up == elements_.end()) {
                        break;
                    }
                    if (const auto own = own_.find(up->first); own != own_.end()) {
                        frame = own->second;
                        break;
                    }
                    at = up->second;
                }
                for (const std::string_view id : chain) {
                    home_.emplace(id, frame);
                }
            }
        }

        /// Works out how deep each frame is, from the view's at 0.
        void find_depths()
        {
            std::vector<std::size_t> chain;
            for (std::size_t i = 1; i < frames.size(); ++i) {
                chain.clear();
                std::size_t at = i;
                while (at != kView && frames[at].depth == 0 && chain.size() < frames.size()) {
                    chain.push_back(at);
                    at = frames[at].parent;
                }
                std::size_t depth = frames[at].depth;
                for (const std::size_t f : chain | std::views::reverse) {
                    frames[f].depth = ++depth;
                }
            }
        }

        /// The innermost frame that holds both.
        [[nodiscard]] std::size_t common(std::size_t a, std::size_t b) const
        {
            while (a != b) {
                std::size_t& deeper = frames[a].depth >= frames[b].depth ? a : b;
                deeper = frames[deeper].parent;
            }
            return a;
        }

        /// The box that stands for the element in `frame`, which holds it: its own, or the turned
        /// element's it is in.
        [[nodiscard]] std::string_view drawn_in(std::size_t frame, std::string_view id) const
        {
            std::size_t at = innermost(id);
            if (at == frame || home(id) == frame) {
                return id;
            }
            while (frames[at].parent != frame) {
                at = frames[at].parent;
            }
            return frames[at].turned;
        }

        /// Whether one of the groups `member_of` is a turned element with a frame of its own.
        [[nodiscard]] bool in_turned(const std::vector<ElementId>& member_of) const
        {
            return std::ranges::any_of(
                member_of, [&](const ElementId& id) { return own_.contains(id); });
        }
        /// A turned element that contains others is one box in its frame, so nothing is laid out
        /// `in` it there.
        void drop_turned(std::vector<ElementId>& member_of) const
        {
            std::erase_if(member_of, [&](const ElementId& id) { return own_.contains(id); });
        }

        /// Puts each element in the frame its box is in. A turned one is also the root of its own
        /// frame.
        void add_elements()
        {
            for (std::size_t i = 0; i < view_.elements.size(); ++i) {
                const Element& e = view_.elements[i];
                Frame& at = frames[home(e.id)];
                at.elements.push_back(view_.elements.shared(i));
                if (in_turned(e.member_of)) {
                    at.elements.update(at.elements.size() - 1,
                        [&](Element& here) { drop_turned(here.member_of); });
                }
                if (const auto it = own_.find(e.id); it != own_.end()) {
                    // The root of its own frame: what it is in there, it is not in here.
                    Element own = e;
                    own.parent.reset();
                    own.group.reset();
                    own.member_of.clear();
                    own.on_relationship.reset();
                    frames[it->second].elements.push_back(std::move(own));
                }
            }
        }

        /// A `group` block is in the innermost frame that holds all its elements, and drawn round
        /// those at home there.
        void add_groups()
        {
            std::unordered_map<std::string_view, const Group*> by_id;
            for (const auto& g : view_.groups) {
                by_id.emplace(g.id, &g);
            }
            std::unordered_map<std::string_view, std::size_t> at;
            for (const auto& e : view_.elements) {
                if (!e.group) {
                    continue;
                }
                std::size_t frame = home(e.id);
                auto g = by_id.find(*e.group);
                for (std::size_t step = 0; g != by_id.end() && step <= by_id.size(); ++step) {
                    const auto [it, fresh] = at.emplace(g->first, frame);
                    if (!fresh) {
                        const std::size_t both = common(it->second, frame);
                        if (both == it->second) {
                            break; // and so is every group around it
                        }
                        it->second = frame = both;
                    }
                    g = g->second->parent ? by_id.find(*g->second->parent) : by_id.end();
                }
            }
            for (const auto& g : view_.groups) {
                if (const auto it = at.find(g.id); it != at.end()) {
                    frames[it->second].groups.push_back(g);
                    group_nodes_.emplace(group_node_id(g.id), it->second);
                }
            }
        }

        /// Puts each line in the innermost frame that holds both its ends. An end inside a turned
        /// element meets that element's box there, and the line is routed again later. An element
        /// on a line of another frame, or on one routed later, is kept to be placed after it.
        void add_lines()
        {
            line_home_.reserve(view_.relationships.size() + view_.connectors.size());
            // Lines drawn as connectors first: a line on a line may end on one of them.
            for (const auto& c : view_.connectors) {
                const Relationship& r = c.relationship;
                const std::size_t at = !c.source ? innermost(r.target.element)
                    : !c.target ? innermost(r.source.element)
                                : common(innermost(r.source.element), innermost(r.target.element));
                line_home_.emplace(r.id, at);
                ResolvedConnector line = c;
                if (stand_in(line.relationship, at, c.source, c.target)) {
                    frames[at].crossing_connectors.push_back(c);
                    routed_later_.insert(r.id);
                }
                frames[at].connectors.push_back(std::move(line));
            }
            // The view lists a line on a line after the line it ends on (resolve_view).
            for (std::size_t i = 0; i < view_.relationships.size(); ++i) {
                const Relationship& r = view_.relationships[i];
                if (r.source.relationship || r.target.relationship) {
                    add_line_on_line(view_.relationships.shared(i));
                    continue;
                }
                const std::size_t at
                    = common(innermost(r.source.element), innermost(r.target.element));
                line_home_.emplace(r.id, at);
                if (!in_turned(r.member_of) && drawn_in(at, r.source.element) == r.source.element
                    && drawn_in(at, r.target.element) == r.target.element) {
                    frames[at].relationships.push_back(view_.relationships.shared(i));
                    continue; // as the view draws it
                }
                Relationship line = r;
                if (stand_in(line, at, true, true)) {
                    frames[at].crossing.push_back(view_.relationships.shared(i));
                    routed_later_.insert(r.id);
                }
                frames[at].relationships.push_back(std::move(line));
            }
            for (std::size_t i = 0; i < view_.elements.size(); ++i) {
                const Element& e = view_.elements[i];
                if (!e.on_relationship) {
                    continue;
                }
                const auto line = line_home_.find(*e.on_relationship);
                if (line != line_home_.end()
                    && (line->second != home(e.id) || routed_later_.contains(line->first))) {
                    frames[common(line->second, home(e.id))].attached.push_back(
                        view_.elements.shared(i));
                }
            }
        }

        /// Ends a line of `frame` at the boxes that stand for its elements there; whether that
        /// changed an end.
        bool stand_in(Relationship& line, std::size_t frame, bool source, bool target) const
        {
            drop_turned(line.member_of);
            bool changed = false;
            auto end = [&](Endpoint& at) {
                if (const std::string_view box = drawn_in(frame, at.element); box != at.element) {
                    at.element = std::string(box);
                    changed = true;
                }
            };
            if (source) {
                end(line.source);
            }
            if (target) {
                end(line.target);
            }
            return changed;
        }

        /// Puts a line that ends on another line in the frame that holds all it joins, or keeps it
        /// to be routed once the frames are in place when some part of it is further in or is
        /// itself routed later.
        void add_line_on_line(const SharedItems<Relationship>::Ptr& shared)
        {
            const Relationship& r = *shared;
            auto frame_of = [&](const Endpoint& end) {
                if (!end.relationship) {
                    return innermost(end.element);
                }
                const auto it = line_home_.find(*end.relationship);
                return it == line_home_.end() ? kView : it->second;
            };
            const std::size_t s = frame_of(r.source), t = frame_of(r.target), at = common(s, t);
            line_home_.emplace(r.id, at);
            auto waits = [&](const Endpoint& end) {
                return end.relationship && routed_later_.contains(*end.relationship);
            };
            // An end at a turned element itself, at home here, meets its turned outline.
            if (s == at && t == at && !waits(r.source) && !waits(r.target)) {
                frames[at].relationships.push_back(shared);
            } else {
                frames[at].lines_on_lines.push_back(shared);
                routed_later_.insert(r.id);
            }
        }

        /// Puts each hint in the frame it is about: a line's with the line, the size and direction
        /// of a turned element (and its place in a fixed view) in its own frame, and any other
        /// where its elements are. One that no frame can take is `unmet`, and so is the turn of an
        /// element that turned_wholes leaves upright.
        void add_hints()
        {
            const bool fixed = view_.view.layout.algorithm == "fixed";
            for (const auto& h : view_.view.hints) {
                if (const RelationshipId* line = hint_line(h)) {
                    const auto it = line_home_.find(*line);
                    frames[it == line_home_.end() ? kView : it->second].hints.push_back(h);
                    continue;
                }
                // Left upright by turned_wholes, for all that is in it to stay with it.
                if (const auto* turn = std::get_if<RotateHint>(&h); turn
                    && holders_.contains(turn->element) && !own_.contains(turn->element)
                    && std::fmod(turn->degrees, 360) != 0) {
                    unmet.push_back(h);
                    continue;
                }
                // What is said of a turned element's inside goes with it; in a fixed view, its pin
                // too, which can say its size.
                if (const ElementId* inside = std::visit(
                        [&](const auto& hint) -> const ElementId* {
                            using H = std::decay_t<decltype(hint)>;
                            if constexpr (std::is_same_v<H, SizeHint>
                                || std::is_same_v<H, DirectionHint>) {
                                return &hint.element;
                            } else if constexpr (std::is_same_v<H, PinAtHint>) {
                                return fixed ? &hint.element : nullptr;
                            } else {
                                return nullptr;
                            }
                        },
                        h);
                    inside && own_.contains(*inside)) {
                    frames[own_.at(*inside)].hints.push_back(h);
                    continue;
                }
                const std::optional<std::size_t> at = frame_of_elements(h);
                (at ? frames[*at].hints : unmet).push_back(h);
            }
        }

        /// The one frame all the elements a hint names are at home in, if there is one.
        [[nodiscard]] std::optional<std::size_t> frame_of_elements(const LayoutHint& hint) const
        {
            return std::visit(
                [&](const auto& h) -> std::optional<std::size_t> {
                    if constexpr (requires { h.elements; }) {
                        std::optional<std::size_t> at;
                        for (const auto& id : h.elements) {
                            if (at && *at != home(id)) {
                                return std::nullopt;
                            }
                            at = home(id);
                        }
                        return at.value_or(kView);
                    } else if constexpr (requires { h.reference; }) {
                        return home(h.element) == home(h.reference) ? std::optional(home(h.element))
                                                                    : std::nullopt;
                    } else if constexpr (requires { h.element; }) {
                        return home(h.element);
                    } else {
                        return kView;
                    }
                },
                hint);
        }

        const ResolvedView& view_;
        // Keyed by the view's ids.
        std::unordered_map<std::string_view, const Element*> elements_;
        std::unordered_set<std::string_view> holders_; ///< with others in them or on their edge
        std::unordered_map<std::string_view, std::size_t> own_; ///< a turned element → its frame
        std::unordered_map<std::string_view, std::size_t> home_;
        std::unordered_map<std::string_view, std::size_t> line_home_;
        /// The groups' node ids → their frames.
        std::unordered_map<std::string, std::size_t, StringHash, std::equal_to<>> group_nodes_;
        /// Lines the layout of their frame does not route as drawn: what is on them waits too.
        std::unordered_set<std::string_view> routed_later_;
    };

    /// `degrees` in (-180, 180].
    double normalised(double degrees)
    {
        double d = std::fmod(degrees, 360);
        if (d > 180) {
            d -= 360;
        } else if (d <= -180) {
            d += 360;
        }
        // Turns that add up to a whole one leave a rounding error, which is no turn.
        return std::abs(d) < 1e-9 ? 0 : d;
    }

    /// Puts what `inner` laid out in the upright element `id` into `g`, which has the element's box
    /// where the drawing has it, turned with it as one piece. The text on lines stays upright,
    /// about the same middle.
    void put_turned(Geometry& g, Geometry inner, const std::string& id, double degrees)
    {
        const Box* outer = g.nodes.find(id);
        const Box* upright = inner.nodes.find(id);
        if (!outer || !upright) {
            return;
        }
        const Point to = outer->center(), from = upright->center();
        auto turned = [&](Point p) {
            return Point { p.x + to.x - from.x, p.y + to.y - from.y }.rotated(to, degrees);
        };
        auto moved = [&](const Box& b) {
            const Point c = turned(b.center());
            return Box { c.x - b.width / 2, c.y - b.height / 2, b.width, b.height };
        };
        auto turn_all = [&](std::vector<Point>& points) {
            for (Point& p : points) {
                p = turned(p);
            }
        };
        auto turned_route = [&](EdgeRoute route) {
            turn_all(route.points);
            turn_all(route.routed);
            if (route.label) {
                route.label = moved(*route.label);
            }
            return route;
        };
        for (const auto& node : inner.nodes.keys()) {
            if (node == id) {
                continue;
            }
            g.nodes.set(node, moved(*inner.nodes.find(node)));
            const double* own = inner.rotations.find(node);
            if (const double all = normalised(degrees + (own ? *own : 0)); all != 0) {
                g.rotations.set(node, all);
            }
        }
        for (const auto& line : inner.edges.keys()) {
            g.edges.set(line, turned_route(*inner.edges.find(line)));
        }
        for (const auto& set : inner.stems.keys()) {
            g.stems.set(set, turned_route(*inner.stems.find(set)));
        }
        for (const auto& arc : inner.arcs.keys()) {
            ArcGeometry a = *inner.arcs.find(arc);
            turn_all(a.points);
            turn_all(a.crossings);
            g.arcs.set(arc, std::move(a));
        }
        for (const auto& element : inner.attachments.keys()) {
            std::vector<Point> line = *inner.attachments.find(element);
            turn_all(line);
            g.attachments.set(element, std::move(line));
        }
        // What `g` has of the element itself stays: it is a box of that layout too.
        g.lanes.merge(inner.lanes);
        g.row_tables.merge(inner.row_tables);
        g.layers.merge(inner.layers);
        g.pin_frames.merge(inner.pin_frames);
        g.ignored_hints.insert(g.ignored_hints.end(),
            std::make_move_iterator(inner.ignored_hints.begin()),
            std::make_move_iterator(inner.ignored_hints.end()));
    }

    /// The pin a fixed view places `id` by: the last of `hints` at a point.
    const PinAtHint* pin_of(const std::vector<LayoutHint>& hints, std::string_view id)
    {
        for (const LayoutHint& h : hints | std::views::reverse) {
            if (const auto* pin = std::get_if<PinAtHint>(&h); pin && pin->element == id) {
                return pin;
            }
        }
        return nullptr;
    }

    /// Whether bends are said for a line in `frame` whose own layout has the box elsewhere than
    /// the page has it before any turn: a box in another one, or one the page places.
    bool bends_from_the_page(const Frame& frame, bool in_another)
    {
        const bool bends = std::ranges::any_of(frame.hints, [](const LayoutHint& h) {
            const auto* route = std::get_if<RouteHint>(&h);
            return route && !route->points.empty();
        });
        return bends && (in_another || !pin_of(frame.hints, frame.turned));
    }

    /// Widens `g` to everything in it, turned boxes included.
    void take_in_all(Geometry& g)
    {
        for (const auto& id : g.nodes.keys()) {
            const double* turn = g.rotations.find(id);
            const Box b = g.nodes.find(id)->rotated(turn ? *turn : 0);
            g.width = std::max(g.width, b.x + b.width);
            g.height = std::max(g.height, b.y + b.height);
        }
        for (const auto& r : g.edges) {
            for (const Point& p : r.points) {
                g.width = std::max(g.width, p.x);
                g.height = std::max(g.height, p.y);
            }
        }
    }

    /// Gives each port without a `side` whose line leaves its frame the side an upright layout
    /// tends to, as the turned port is drawn: out along the flow for a line that starts at it,
    /// against the flow for one that ends at it. `flows` says each frame's. Its owner is laid out
    /// without that line, which would else say it.
    void face_ports(Frames& split, const std::vector<Direction>& flows, const ResolvedView& view,
        const Measure& measure)
    {
        if (view.ports.empty()) {
            return;
        }
        std::vector<Frame>& frames = split.frames;
        struct Faced {
            bool ahead = true; ///< a line starts at the port, else one ends at it
            std::size_t frame = kView; ///< the frame that line is drawn in
        };
        std::unordered_map<std::string_view, Faced> faced;
        for (std::size_t i = 0; i < frames.size(); ++i) {
            for (const auto& r : frames[i].crossing) {
                faced.emplace(r.source.element, Faced { true, i });
                faced.emplace(r.target.element, Faced { false, i });
            }
        }
        // The sides clockwise, as a turn goes.
        constexpr std::array<std::string_view, 4> kSides { "north", "east", "south", "west" };
        auto side_along = [](Direction flow) {
            switch (flow) {
            case Direction::Up:
                return 0;
            case Direction::Right:
                return 1;
            case Direction::Left:
                return 3;
            case Direction::Down:
                break;
            }
            return 2;
        };
        std::optional<RuleIndex> rules;
        for (std::size_t i = 0; i < frames.size(); ++i) {
            for (std::size_t n = 0; n < frames[i].elements.size(); ++n) {
                const Element& e = frames[i].elements[n];
                const auto line = view.is_port(e.id) ? faced.find(e.id) : faced.end();
                if (line == faced.end() || (e.style && e.style->find("side"))) {
                    continue;
                }
                if (!rules) {
                    rules.emplace(view.styles, view.kinds, measure.kind_bases);
                }
                if (rule_style(*rules, e, kind_style(view.kinds, e)).find("side")) {
                    continue;
                }
                double turn = 0; // of the port, in the frame its line is drawn in
                for (std::size_t at = i; at != line->second.frame && at != kView;
                    at = frames[at].parent) {
                    turn += frames[at].degrees;
                }
                const int quarters = static_cast<int>(std::lround(normalised(turn) / 90));
                const int side = side_along(flows[line->second.frame])
                    + (line->second.ahead ? 0 : 2) - quarters;
                const std::string_view name = kSides[static_cast<std::size_t>((side + 8) % 4)];
                frames[i].elements.update(n, [&](Element& port) {
                    if (!port.style) {
                        port.style.emplace();
                    }
                    port.style->set("side", std::string(name));
                });
            }
        }
    }

    /// A line's end on a row of a table: it leaves the table straight out of the row's side, as in
    /// an upright table (place_rows), so it never runs over the other rows.
    struct RowEnd {
        std::size_t edge = 0;
        bool source = true;
        std::string id; ///< the row
        Point side; ///< the middle of the row's side
    };

    /// Ends the lines of `graph` that are written on rows of a table in `g` at a point just off the
    /// row's side nearer to their other end, a node of its own.
    std::vector<RowEnd> leave_rows(Geometry& g, LayoutGraph& graph)
    {
        std::vector<RowEnd> out;
        std::size_t number = 0;
        for (std::size_t i = 0; i < graph.edges.size(); ++i) {
            LayoutEdge& e = graph.edges[i];
            const Box* from = g.nodes.find(e.source);
            const Box* to = g.nodes.find(e.target);
            if (!from || !to) {
                continue;
            }
            const Point middles[] { from->center(), to->center() };
            for (const bool source : { true, false }) {
                std::string& end = source ? e.source : e.target;
                const auto table = g.row_tables.find(end);
                const Box* drawn
                    = table == g.row_tables.end() ? nullptr : g.nodes.find(table->second);
                if (!drawn) {
                    continue;
                }
                const Box row = *g.nodes.find(end), box = upright_beside(g, end, *drawn);
                const double* turn = g.rotations.find(end);
                const Point c = row.center(), other = middles[source ? 1 : 0];
                auto at = [&](double x) { return Point { x, c.y }.rotated(c, turn ? *turn : 0); };
                const Point west = at(box.x), east = at(box.x + box.width);
                const bool to_east = std::hypot(east.x - other.x, east.y - other.y)
                    < std::hypot(west.x - other.x, west.y - other.y);
                const Point tip = to_east ? at(box.x + box.width + kRowStub) : at(box.x - kRowStub);
                out.push_back({ i, source, end, to_east ? east : west });
                do {
                    end = "row end " + std::to_string(++number);
                } while (g.nodes.contains(end)); // a model read from JSON may have any id
                g.nodes.set(end, Box { tip.x, tip.y, 0, 0 });
            }
        }
        return out;
    }

    /// Carries the lines leave_rows ended off their rows on to them.
    void reach_rows(Geometry& g, LayoutGraph& graph, const std::vector<RowEnd>& rows)
    {
        for (const RowEnd& row : rows) {
            LayoutEdge& e = graph.edges[row.edge];
            std::string& end = row.source ? e.source : e.target;
            g.nodes.erase(end);
            end = row.id;
            if (const EdgeRoute* found = g.edges.find(e.id)) {
                EdgeRoute route = *found;
                route.points.insert(
                    row.source ? route.points.begin() : route.points.end(), row.side);
                if (!route.routed.empty()) {
                    route.routed.insert(
                        row.source ? route.routed.begin() : route.routed.end(), row.side);
                }
                g.edges.set(e.id, std::move(route));
            }
        }
    }

    /// `hints` without the places a route fixes for an end of a line of `graph` at a port, or for
    /// either end of a line to a row: the layout places those itself, as in an upright element. A
    /// row's route that says nothing else is reported.
    std::vector<LayoutHint> without_placed_ends(Geometry& g, const LayoutGraph& graph,
        const std::vector<LayoutHint>& hints, const NameSet& ports)
    {
        std::unordered_map<std::string_view, const LayoutEdge*> edges;
        for (const LayoutEdge& e : graph.edges) {
            edges.emplace(e.id, &e);
        }
        std::vector<LayoutHint> out;
        out.reserve(hints.size());
        for (const LayoutHint& h : hints) {
            const auto* route = std::get_if<RouteHint>(&h);
            const auto line = route ? edges.find(route->relationship) : edges.end();
            if (line == edges.end()) {
                out.push_back(h);
                continue;
            }
            const LayoutEdge& e = *line->second;
            const bool on_row = g.row_tables.contains(e.source) || g.row_tables.contains(e.target);
            RouteHint kept = *route;
            if (on_row || ports.contains(e.source)) {
                kept.exit.reset();
            }
            if (on_row || ports.contains(e.target)) {
                kept.entry.reset();
            }
            if (on_row && kept.points.empty()) {
                // place_rows has reported it when the row's table is upright.
                if (std::ranges::find(g.ignored_hints, h) == g.ignored_hints.end()) {
                    g.ignored_hints.push_back(h);
                }
            } else {
                out.emplace_back(std::move(kept));
            }
        }
        return out;
    }

    /// Routes the lines of `frame` that end inside a turned element of it, now that `g` has what is
    /// in there: from the outline of the element each is written on, turned as it is.
    /// `shell` is the view without its elements, lines and hints.
    void route_crossing(Geometry& g, const Frame& frame, ResolvedView& shell,
        const std::unordered_map<std::string_view, const Element*>& elements,
        const std::unordered_set<std::string_view>& holders, const Measure& measure)
    {
        // Their graph holds only their ends, each a box of its own: a port or a row too, which is
        // where the drawing has it.
        NameSet ports = std::exchange(shell.ports, { });
        std::unordered_set<std::string_view> ends;
        auto add_end = [&](const ElementId& id) {
            const auto it = elements.find(id);
            if (it == elements.end() || !ends.insert(it->first).second) {
                return;
            }
            Element end = *it->second;
            end.parent.reset();
            end.group.reset();
            end.member_of.clear();
            shell.elements.push_back(std::move(end));
        };
        shell.relationships = frame.crossing;
        shell.connectors = frame.crossing_connectors;
        for (std::size_t i = 0; i < shell.relationships.size(); ++i) {
            if (!shell.relationships[i].member_of.empty()) {
                shell.relationships.update(i, [](Relationship& r) { r.member_of.clear(); });
            }
            const Relationship& r = shell.relationships[i];
            add_end(r.source.element);
            add_end(r.target.element);
        }
        for (auto& c : shell.connectors) {
            c.relationship.member_of.clear();
            if (c.source) {
                add_end(c.relationship.source.element);
            }
            if (c.target) {
                add_end(c.relationship.target.element);
            }
        }
        LayoutGraph graph = to_layout_graph(shell, measure);
        const std::string& algorithm = shell.view.layout.algorithm;
        if (algorithm != "fixed" && algorithm != "radial" && algorithm != "force") {
            for (auto& e : graph.edges) {
                // As these engines draw every line whose style does not say.
                if (e.routing == EdgeRouting::Default) {
                    e.routing = EdgeRouting::Orthogonal;
                }
            }
        }
        std::vector<std::string> leaves;
        for (const auto& id : g.nodes.keys()) {
            if (!holders.contains(id) && !ports.contains(id) && !g.row_tables.contains(id)
                && (elements.contains(id) || connector_of(id))) {
                leaves.push_back(id);
            }
        }
        const std::vector<LayoutHint> hints = algorithm == "fixed"
            ? without_placed_ends(g, graph, frame.hints, ports)
            : std::vector<LayoutHint> { };
        const std::vector<RowEnd> rows = leave_rows(g, graph);
        if (algorithm == "fixed") {
            route_fixed_lines(g, graph, hints, leaves);
        } else {
            route_fixed_lines(g, graph, hints, leaves, kMaxObstacles);
        }
        LayoutFinish finish { .g = g, .graph = graph, .view = shell, .measure = measure };
        finish.clip_to_outlines();
        if (spreads_parallel_lines(algorithm)) {
            finish.separate_parallel_lines();
        }
        reach_rows(g, graph, rows);
        finish.turn_lines_back();
        finish.place_label_spots();
        shell.ports = std::move(ports);
        shell.elements.clear();
        shell.relationships.clear();
        shell.connectors.clear();
    }

    /// The way the children of each turned element flow, where a container around it says one
    /// (`layout of shop direction right`): the container is not in the element's own frame.
    Direction flow_around(const ResolvedView& view, const std::string& id,
        const std::unordered_map<std::string_view, const Element*>& elements,
        const std::unordered_map<std::string_view, Direction>& directions)
    {
        if (!directions.empty()) {
            const Element* at = elements.at(id);
            for (std::size_t step = 0; at->parent && step <= elements.size(); ++step) {
                if (const auto own = directions.find(*at->parent); own != directions.end()) {
                    return own->second;
                }
                const auto up = elements.find(*at->parent);
                if (up == elements.end()) {
                    break;
                }
                at = up->second;
            }
        }
        return view.view.layout.direction;
    }

} // namespace

Box upright_beside(const Geometry& geometry, std::string_view id, const Box& box)
{
    const double* degrees = geometry.rotations.find(id);
    const Box* about = geometry.nodes.find(id);
    if (!degrees || !about) {
        return box;
    }
    const Point c = box.center().rotated(about->center(), -*degrees);
    return { c.x - box.width / 2, c.y - box.height / 2, box.width, box.height };
}

Point before_turns(const Geometry& geometry, const std::string* container, Point at)
{
    Point out;
    // No more steps than elements: parents read from JSON may form a cycle.
    for (std::size_t steps = 0; container && steps <= geometry.pin_frames.size(); ++steps) {
        if (const Box* box = geometry.nodes.find(*container)) {
            // Turned back about its middle, which the containers round it turned in their turn.
            const Point c = box->center();
            const double* turn = geometry.rotations.find(*container);
            const Point back = turn ? at.rotated(c, -*turn) : at;
            out = { out.x + back.x - c.x, out.y + back.y - c.y };
            at = c;
        }
        const auto up = geometry.pin_frames.find(*container);
        container = up == geometry.pin_frames.end() ? nullptr : &up->second;
    }
    return { out.x + at.x, out.y + at.y };
}

void drop_turns(View& view)
{
    std::erase_if(
        view.hints, [](const LayoutHint& h) { return std::holds_alternative<RotateHint>(h); });
}

std::vector<std::pair<ElementId, double>> turned_wholes(
    const ResolvedView& view, const Measure& measure)
{
    std::vector<std::pair<ElementId, double>> out;
    std::unordered_map<std::string_view, double> turns;
    for (const auto& h : view.view.hints) {
        if (const auto* turn = std::get_if<RotateHint>(&h)) {
            turns.insert_or_assign(turn->element, normalised(turn->degrees));
        }
    }
    std::erase_if(turns, [](const auto& turn) { return turn.second == 0; });
    if (turns.empty() || view.view.layout.algorithm == "sequence") {
        return out;
    }
    std::unordered_set<std::string_view> holders;
    for (const auto& e : view.elements) {
        if (e.parent && turns.contains(*e.parent)) {
            holders.insert(*e.parent);
        }
    }
    if (holders.empty()) {
        return out;
    }
    // Parents read from JSON may form a cycle, which has no innermost frame.
    std::unordered_map<std::string_view, const Element*> by_id;
    by_id.reserve(view.elements.size());
    for (const auto& e : view.elements) {
        by_id.emplace(e.id, &e);
    }
    // A row is placed by its table, and a port by its owner: neither turns by itself.
    const auto rows = table_rows(view.elements, view.kinds, measure, view.ports);
    std::erase_if(holders, [&](std::string_view id) {
        return view.is_port(std::string(id)) || rows.contains(std::string(id));
    });
    // Left upright: one in a cycle of parents, and one in kMaxTurnedDepth turned ones already.
    auto too_deep = [&](const Element& e) {
        const Element* at = &e;
        std::size_t around = 0;
        for (std::size_t step = 0; at->parent; ++step) {
            const auto up = by_id.find(*at->parent);
            if (up == by_id.end()) {
                break;
            }
            around += holders.contains(up->first) ? 1 : 0;
            if (around >= kMaxTurnedDepth || step > by_id.size()) {
                return true;
            }
            at = up->second;
        }
        return false;
    };
    for (const auto& e : view.elements) {
        if (holders.contains(e.id) && !too_deep(e)) {
            out.emplace_back(e.id, turns.at(e.id));
        }
    }
    return out;
}

Geometry layout_turned(const ResolvedView& view, const Measure& measure,
    const std::vector<std::pair<ElementId, double>>& turned, const Geometry* previous,
    const std::function<Geometry(const ResolvedView&, const Geometry*)>& upright)
{
    Frames split(view, turned);
    std::vector<Geometry> before; // each frame's
    if (previous && runs_layered(view.view.layout.algorithm)) {
        before = split.split_previous(*previous);
    }
    std::unordered_map<std::string_view, const Element*> elements;
    elements.reserve(view.elements.size());
    std::unordered_set<std::string_view> holders;
    for (const auto& e : view.elements) {
        elements.emplace(e.id, &e);
        if (e.parent && !view.is_port(e.id)) {
            holders.insert(*e.parent);
        }
    }
    const std::string& algorithm = view.view.layout.algorithm;
    const bool fixed = algorithm == "fixed";
    std::unordered_map<std::string_view, Direction> directions;
    if (runs_layered(algorithm)) {
        for (const auto& h : view.view.hints) {
            if (const auto* own = std::get_if<DirectionHint>(&h)) {
                directions.insert_or_assign(own->element, own->direction);
            }
        }
    }
    std::vector<Direction> flows; // each frame's
    flows.reserve(split.frames.size());
    for (const Frame& f : split.frames) {
        flows.push_back(f.turned.empty() ? view.view.layout.direction
                                         : flow_around(view, f.turned, elements, directions));
    }
    face_ports(split, flows, view, measure);
    // The view without what is laid out, which each frame fills in turn.
    ResolvedView shell;
    shell.view = view.view;
    shell.view.hints.clear();
    shell.view.decorations.clear();
    shell.theme = view.theme;
    shell.styles = view.styles;
    shell.themes = view.themes;
    shell.kinds = view.kinds;
    shell.libraries = view.libraries;
    shell.ports = view.ports;
    shell.shared_ends = view.shared_ends;
    shell.named_by_facts = view.named_by_facts;

    // The bends of a line are points of the page before any turn, so a frame with some has its box
    // where that is: what the pins from there out add up to, or where the layout without the bends
    // has it when something there has no pin.
    std::vector<std::optional<Point>> corners(split.frames.size());
    if (fixed) {
        std::optional<Geometry> placed;
        std::optional<std::unordered_map<std::string_view, const PinAtHint*>> pins;
        const NamedLooks looks(view.styles);
        auto pinned_corner = [&](const Element& turned_one) -> std::optional<Point> {
            // A `group` block may be drawn round what holds it, and is not in the pins.
            if (!view.groups.empty()) {
                return std::nullopt;
            }
            if (!pins) {
                pins.emplace();
                for (const auto& h : view.view.hints) {
                    if (const auto* p = std::get_if<PinAtHint>(&h)) {
                        pins->insert_or_assign(p->element, p);
                    }
                }
            }
            Point sum;
            // turned_wholes leaves out what is in a cycle of parents, so this ends.
            for (const Element* at = &turned_one; at;) {
                const auto own = pins->find(at->id);
                const auto up = at->parent ? elements.find(*at->parent) : elements.end();
                if (own == pins->end() || (up != elements.end() && anchor_of(*at, looks))) {
                    return std::nullopt; // a pin does not place an adornment
                }
                sum = { sum.x + own->second->x, sum.y + own->second->y };
                at = up == elements.end() ? nullptr : up->second;
            }
            return sum;
        };
        for (std::size_t i = 1; i < split.frames.size(); ++i) {
            const Frame& f = split.frames[i];
            const Element& e = *elements.at(f.turned);
            if (!bends_from_the_page(f, e.parent && elements.contains(*e.parent))) {
                continue;
            }
            corners[i] = pinned_corner(e);
            if (corners[i]) {
                continue;
            }
            if (!placed) {
                ResolvedView unbent = view;
                std::erase_if(unbent.view.hints,
                    [](const LayoutHint& h) { return std::holds_alternative<RouteHint>(h); });
                placed = layout_turned(unbent, measure, turned, nullptr, upright);
            }
            if (const Box* box = placed->nodes.find(f.turned)) {
                const auto up = placed->pin_frames.find(f.turned);
                const Point c = before_turns(
                    *placed, up == placed->pin_frames.end() ? nullptr : &up->second, box->center());
                corners[i] = Point { c.x - box->width / 2, c.y - box->height / 2 };
            }
        }
    }

    std::vector<std::vector<std::size_t>> inside(split.frames.size()); // the frames in each
    std::vector<Geometry> done(split.frames.size());
    for (const std::size_t at : split.innermost_first()) {
        Frame& frame = split.frames[at];
        shell.elements = std::move(frame.elements);
        shell.relationships = std::move(frame.relationships);
        shell.connectors = std::move(frame.connectors);
        shell.groups = std::move(frame.groups);
        shell.view.hints = std::move(frame.hints);
        shell.view.layout.direction = flows[at];
        // Where the frame around has it, which its own layout may not.
        std::optional<PinAtHint> pin;
        if (const PinAtHint* own = fixed ? pin_of(shell.view.hints, frame.turned) : nullptr) {
            pin = *own;
        }
        if (corners[at]) {
            PinAtHint here = pin.value_or(PinAtHint { });
            here.element = frame.turned; // width and height stay those of its own pin, if any
            here.x = corners[at]->x;
            here.y = corners[at]->y;
            shell.view.hints.emplace_back(std::move(here));
        }
        Geometry g = upright(shell, before.empty() ? nullptr : &before[at]);
        frame.hints = std::move(shell.view.hints);
        for (const std::size_t in : inside[at]) {
            put_turned(g, std::move(done[in]), split.frames[in].turned, split.frames[in].degrees);
            done[in] = { };
        }
        shell.elements.clear();
        shell.groups.clear();
        shell.connectors.clear();
        shell.relationships.clear();
        if (!frame.crossing.empty() || !frame.crossing_connectors.empty()) {
            route_crossing(g, frame, shell, elements, holders, measure);
        }
        if (!frame.lines_on_lines.empty() || !frame.attached.empty()) {
            shell.relationships = std::move(frame.lines_on_lines);
            shell.elements = std::move(frame.attached);
            shell.view.hints = frame.hints;
            const LayoutGraph none;
            LayoutFinish { .g = g, .graph = none, .view = shell, .measure = measure }
                .route_lines_on_lines();
        }
        if (!inside[at].empty()) {
            take_in_all(g);
        }
        if (at != kView) {
            // Its box, as large as its own layout made it, takes its place in the frame around it.
            Frame& around = split.frames[frame.parent];
            inside[frame.parent].push_back(at);
            if (const Box* box = g.nodes.find(frame.turned)) {
                around.hints.push_back(SizeHint { frame.turned, box->width, box->height });
                if (pin) {
                    around.hints.push_back(
                        PinAtHint { frame.turned, pin->x, pin->y, box->width, box->height });
                }
            }
        }
        done[at] = std::move(g);
    }
    Geometry g = std::move(done[kView]);
    g.ignored_hints.insert(g.ignored_hints.end(), split.unmet.begin(), split.unmet.end());
    // Only what the view says: not the sizes and pins the frames pass on.
    std::unordered_set<std::string_view> wholes;
    for (const auto& [id, _] : turned) {
        wholes.insert(id);
    }
    std::erase_if(g.ignored_hints, [&](const LayoutHint& h) {
        const auto* size = std::get_if<SizeHint>(&h);
        const auto* pin = std::get_if<PinAtHint>(&h);
        return ((size && wholes.contains(size->element)) || (pin && wholes.contains(pin->element)))
            && std::ranges::find(view.view.hints, h) == view.view.hints.end();
    });
    return g;
}

} // namespace dd
