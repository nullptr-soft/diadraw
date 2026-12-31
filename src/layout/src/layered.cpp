// The in-house layered layout engine (milestone C4), replacing ELK.
//
// A Sugiyama-style pipeline, run per container from the innermost out:
//   1. cycle breaking by depth-first search (break_cycles),
//   2. layering by network simplex (edges with labels span two layers, so the label gets a layer
//      of its own; `pin` hints along the flow become layering constraints),
//   3. dummy nodes for long edges and labels,
//   4. crossing minimisation by layer sweeps with barycenters and transposition, honouring
//      `order` hints and `pin` hints across the flow,
//   5. coordinates across the flow by Brandes and Köpf's method (long edges stay straight),
//   6. layers placed along the flow with room for one routing track per overlapping edge, after
//      bend points and nodes are moved in line with where their lines attach, where there is room,
//   7. orthogonal routing in the channels between layers.
// src/docs/layered.md explains each step.
// Everything runs in an internal orientation where the flow goes down; the result is rotated or
// mirrored into the view's direction at the end. Edges that cross container boundaries, or whose
// ports sit on a side the flow cannot reach, are routed afterwards around the nodes. Hints the
// result still misses go through the constraint pass (constraints.cpp).

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <functional>
#include <iterator>
#include <limits>
#include <map>
#include <numeric>
#include <set>
#include <span>
#include <tuple>
#include <utility>

#include "diadraw/layout/layout.hpp"

#include "constants.hpp"
#include "layout_steps.hpp"

namespace dd {

namespace {

    /// Sides in the internal orientation (flow goes down: along = y, across = x).
    enum class ISide { AlongStart, AlongEnd, AcrossStart, AcrossEnd };

    struct Spacing {
        double node = 20; ///< between nodes in a layer
        double layer = 20; ///< between layers with only straight edges
        double edge_edge = 10; ///< between parallel edge segments
        double edge_node = 10; ///< between an edge and a node in a layer
        double edge_node_layer = 20; ///< between a layer and the first routing track
    };

    struct Orientation {
        Direction dir = Direction::Down;
        /// Whether the flow goes left or right in the final picture.
        [[nodiscard]] bool horizontal() const
        {
            return dir == Direction::Right || dir == Direction::Left;
        }
        /// Whether the flow goes up or left, against the axis it runs along.
        [[nodiscard]] bool mirrored() const
        {
            return dir == Direction::Up || dir == Direction::Left;
        }

        /// The internal side that a side of the final picture becomes.
        [[nodiscard]] ISide side(PortSide s) const
        {
            switch (dir) {
            case Direction::Down:
                return s == PortSide::North ? ISide::AlongStart
                    : s == PortSide::South  ? ISide::AlongEnd
                    : s == PortSide::West   ? ISide::AcrossStart
                                            : ISide::AcrossEnd;
            case Direction::Up:
                return s == PortSide::South ? ISide::AlongStart
                    : s == PortSide::North  ? ISide::AlongEnd
                    : s == PortSide::West   ? ISide::AcrossStart
                                            : ISide::AcrossEnd;
            case Direction::Right:
                return s == PortSide::West ? ISide::AlongStart
                    : s == PortSide::East  ? ISide::AlongEnd
                    : s == PortSide::North ? ISide::AcrossStart
                                           : ISide::AcrossEnd;
            default:
                return s == PortSide::East ? ISide::AlongStart
                    : s == PortSide::West  ? ISide::AlongEnd
                    : s == PortSide::North ? ISide::AcrossStart
                                           : ISide::AcrossEnd;
            }
        }

        /// Internal size (across, along) of a final width and height.
        [[nodiscard]] Size internal(double width, double height) const
        {
            return horizontal() ? Size { height, width } : Size { width, height };
        }

        /// Final box of an internal box, given the total extent along the flow.
        [[nodiscard]] Box to_final(const Box& b, double along_total) const
        {
            double along = mirrored() ? along_total - b.y - b.height : b.y;
            if (horizontal()) {
                return { along, b.x, b.height, b.width };
            }
            return { b.x, along, b.width, b.height };
        }
        /// Final position of an internal point, given the total extent along the flow.
        [[nodiscard]] Point to_final(const Point& p, double along_total) const
        {
            double along = mirrored() ? along_total - p.y : p.y;
            if (horizontal()) {
                return { along, p.x };
            }
            return { p.x, along };
        }
    };

    // ── Network simplex ──────────────────────────────────────────────────────────────────────────

    struct RankEdge {
        int tail, head;
        int minlen; ///< may be negative: a helper node's edge to its anchor
                    ///< (Level::anchor_previous_layers)
        int weight = 1;
    };

    /// Ranks for an acyclic graph minimising total weighted edge length (Gansner et al. 1993), per
    /// connected component, each shifted so that its lowest rank among the first `counted` nodes is
    /// 0 (the nodes after them are helpers, which may end up above it). `counted` < 0 counts all.
    /// With `floors` (one per node), the search starts from the lowest ranks at or below them that
    /// the edges allow, rather than from the sources: from a previous layering.
    std::vector<int> network_simplex(int n, const std::vector<RankEdge>& edges, int counted = -1,
        const std::vector<int>* floors = nullptr)
    {
        if (counted < 0) {
            counted = n;
        }
        std::vector<int> rank(static_cast<std::size_t>(n), 0);
        // Components by union-find.
        std::vector<int> comp(static_cast<std::size_t>(n));
        std::iota(comp.begin(), comp.end(), 0);
        std::function<int(int)> find
            = [&](int x) { return comp[x] == x ? x : comp[x] = find(comp[x]); };
        for (const auto& e : edges) {
            comp[find(e.tail)] = find(e.head);
        }
        std::map<int, std::vector<int>> groups;
        for (int v = 0; v < n; ++v) {
            groups[find(v)].push_back(v);
        }

        for (auto& [_, members] : groups) {
            const int m = static_cast<int>(members.size());
            if (m == 1) {
                continue;
            }
            std::map<int, int> local;
            for (int i = 0; i < m; ++i) {
                local[members[i]] = i;
            }
            std::vector<RankEdge> es;
            for (const auto& e : edges) {
                if (local.count(e.tail) && local.count(e.head)) {
                    es.push_back({ local[e.tail], local[e.head], e.minlen, e.weight });
                }
            }
            const int ne = static_cast<int>(es.size());
            std::vector<int> r(static_cast<std::size_t>(m), 0);
            if (floors) {
                for (int i = 0; i < m; ++i) {
                    r[i] = (*floors)[members[i]];
                }
            }
            std::vector<std::vector<int>> incident(static_cast<std::size_t>(m));
            for (int i = 0; i < ne; ++i) {
                incident[es[i].tail].push_back(i);
                incident[es[i].head].push_back(i);
            }
            // Longest path from the sources (from the floors, when given).
            std::vector<int> indeg(static_cast<std::size_t>(m), 0);
            for (const auto& e : es) {
                ++indeg[e.head];
            }
            std::vector<int> queue;
            for (int v = 0; v < m; ++v) {
                if (!indeg[v]) {
                    queue.push_back(v);
                }
            }
            for (std::size_t qi = 0; qi < queue.size(); ++qi) {
                int v = queue[qi];
                for (int ei : incident[v]) {
                    if (es[ei].tail != v) {
                        continue;
                    }
                    int h = es[ei].head;
                    r[h] = std::max(r[h], r[v] + es[ei].minlen);
                    if (--indeg[h] == 0) {
                        queue.push_back(h);
                    }
                }
            }
            auto slack = [&](int ei) { return r[es[ei].head] - r[es[ei].tail] - es[ei].minlen; };

            // Feasible tight spanning tree.
            std::vector<bool> in_tree(static_cast<std::size_t>(m), false),
                tree_edge(static_cast<std::size_t>(ne), false);
            in_tree[0] = true;
            int size = 1;
            while (true) {
                std::vector<int> stack;
                for (int v = 0; v < m; ++v) {
                    if (in_tree[v]) {
                        stack.push_back(v);
                    }
                }
                while (!stack.empty()) {
                    int v = stack.back();
                    stack.pop_back();
                    for (int ei : incident[v]) {
                        int other = es[ei].tail == v ? es[ei].head : es[ei].tail;
                        if (in_tree[other] || slack(ei) != 0) {
                            continue;
                        }
                        in_tree[other] = true;
                        tree_edge[ei] = true;
                        ++size;
                        stack.push_back(other);
                    }
                }
                if (size == m) {
                    break;
                }
                int best = -1;
                for (int ei = 0; ei < ne; ++ei) {
                    if (in_tree[es[ei].tail] == in_tree[es[ei].head]) {
                        continue;
                    }
                    if (best < 0 || slack(ei) < slack(best)) {
                        best = ei;
                    }
                }
                if (best < 0) {
                    break; // cannot happen for a connected component
                }
                int delta = in_tree[es[best].head] ? -slack(best) : slack(best);
                for (int v = 0; v < m; ++v) {
                    if (in_tree[v]) {
                        r[v] += delta;
                    }
                }
            }

            // Pivot on negative cut values. Each tree edge's cut value comes from its subtree's in
            // one pass in post-order, and the low/lim numbering of that order tells which side of a
            // tree edge a node is on, so a pivot costs O(nodes + edges) (as Gansner et al. and
            // dagre do it).
            std::vector<std::vector<int>> tree_incident(static_cast<std::size_t>(m));
            std::vector<int> low(static_cast<std::size_t>(m)), lim(static_cast<std::size_t>(m));
            std::vector<int> parent_edge(static_cast<std::size_t>(m), -1), postorder;
            std::vector<int> cut(static_cast<std::size_t>(ne), 0);
            postorder.reserve(static_cast<std::size_t>(m));
            std::vector<std::pair<int, std::size_t>> stack; // (node, next tree edge to look at)
            stack.reserve(static_cast<std::size_t>(m));
            std::vector<bool> seen(static_cast<std::size_t>(m));
            auto number = [&] {
                for (auto& list : tree_incident) {
                    list.clear();
                }
                for (int ei = 0; ei < ne; ++ei) {
                    if (tree_edge[ei]) {
                        tree_incident[es[ei].tail].push_back(ei);
                        tree_incident[es[ei].head].push_back(ei);
                    }
                }
                postorder.clear();
                std::fill(parent_edge.begin(), parent_edge.end(), -1);
                // Iterative depth-first search from node 0.
                stack.assign(1, { 0, 0 });
                std::fill(seen.begin(), seen.end(), false);
                seen[0] = true;
                int clock = 0;
                low[0] = clock + 1;
                while (!stack.empty()) {
                    const auto [v, k] = stack.back();
                    if (k < tree_incident[v].size()) {
                        ++stack.back().second;
                        const int ei = tree_incident[v][k];
                        const int other = es[ei].tail == v ? es[ei].head : es[ei].tail;
                        if (seen[other]) {
                            continue;
                        }
                        seen[other] = true;
                        parent_edge[other] = ei;
                        low[other] = clock + 1;
                        stack.emplace_back(other, 0);
                        continue;
                    }
                    lim[v] = ++clock;
                    postorder.push_back(v);
                    stack.pop_back();
                }
            };
            auto cut_values = [&] {
                for (int child : postorder) {
                    const int pe = parent_edge[child];
                    if (pe < 0) {
                        continue; // the root
                    }
                    const bool child_is_tail = es[pe].tail == child;
                    int value = es[pe].weight;
                    for (int ei : incident[child]) {
                        if (ei == pe) {
                            continue;
                        }
                        const bool out = es[ei].tail == child;
                        const bool to_head = out == child_is_tail;
                        value += to_head ? es[ei].weight : -es[ei].weight;
                        if (tree_edge[ei]) {
                            value += to_head ? -cut[ei] : cut[ei];
                        }
                    }
                    cut[pe] = value;
                }
            };
            // Whether `v` is in the subtree under `root`.
            auto under
                = [&](int v, int root) { return low[root] <= lim[v] && lim[v] <= lim[root]; };
            auto rerank = [&] {
                // Pre-order: each node's rank from its parent's along the tree edge between them.
                for (auto it = postorder.rbegin(); it != postorder.rend(); ++it) {
                    const int v = *it, pe = parent_edge[v];
                    if (pe < 0) {
                        continue;
                    }
                    const auto& e = es[pe];
                    r[v] = e.tail == v ? r[e.head] - e.minlen : r[e.tail] + e.minlen;
                }
            };
            number();
            cut_values();
            for (int iteration = 0; iteration < 20 * m + 100; ++iteration) {
                int leave = -1;
                for (int ei = 0; ei < ne; ++ei) {
                    if (tree_edge[ei] && cut[ei] < 0) {
                        leave = ei;
                        break;
                    }
                }
                if (leave < 0) {
                    break;
                }
                // The leaving edge's lower end (in the tree) roots the subtree cut off; the
                // entering edge crosses the cut the other way.
                const int tail = es[leave].tail, head = es[leave].head;
                const bool flip = lim[tail] > lim[head];
                const int sub = flip ? head : tail;
                int enter = -1;
                for (int ei = 0; ei < ne; ++ei) {
                    if (tree_edge[ei]) {
                        continue;
                    }
                    if (flip != under(es[ei].tail, sub) || flip == under(es[ei].head, sub)) {
                        continue;
                    }
                    if (enter < 0 || slack(ei) < slack(enter)) {
                        enter = ei;
                    }
                }
                if (enter < 0) {
                    break;
                }
                tree_edge[leave] = false;
                tree_edge[enter] = true;
                number();
                rerank();
                cut_values();
            }
            int lo = std::numeric_limits<int>::max();
            for (int i = 0; i < m; ++i) {
                if (members[i] < counted) {
                    lo = std::min(lo, r[i]);
                }
            }
            if (lo == std::numeric_limits<int>::max()) {
                lo = 0; // helpers only
            }
            for (int i = 0; i < m; ++i) {
                rank[members[i]] = r[i] - lo;
            }
        }
        return rank;
    }

    // ── One level: the children of one container
    // ──────────────────────────────────────────────────

    struct FNode {
        double w = 0, h = 0; ///< internal size
        int model = 0; ///< position in the input, for stable tie-breaking
        /// Position across the flow in the previous layout, when there was one and it had this
        /// node: where that layout's level placed it before straightening lines (NodeLayer::across,
        /// in the level's own frame), or else the centre of its box in the final picture, never a
        /// mix of the two in one level, so priors compare only within a level (previous_start).
        std::optional<double> prior;
        /// Its layer in the previous layout, when it was laid out in this container then.
        std::optional<int> prior_layer = std::nullopt;
        /// Its place in the text among the nodes of the level then (NodeLayer::place).
        std::optional<int> prior_place = std::nullopt;
        /// How much of the node's sides across the flow, about its middle, lines attach to; 0 for
        /// all of it. A loop's lines attach to its limits, narrower than the loop.
        double attach = 0;
        /// It, or a node inside it, is an end of a line routed after this level, round the nodes.
        bool elsewhere = false;
        /// It, or a node inside it, is named in a hint that places it against other nodes (`pin`,
        /// `align`, `order`): straighten_segments leaves it where the layout put it.
        bool hinted = false;
    };

    struct FEdge {
        int s = 0, t = 0;
        int minlen = 1;
        std::optional<Size> label; ///< internal size
        int id = -1; ///< graph edge index; -1 for a hint edge (layering only)
        bool local = true; ///< routed here, rather than afterwards around the nodes
        std::optional<ISide> s_side, t_side;
        /// Where the edge leaves its source and enters its target across the flow, within the
        /// node's slot: the order of the port it ends at among its node's ports (port_order), 0
        /// for an end at no port and for an edge routed afterwards (run), so that crossing
        /// minimisation puts the lines to a side's ports, and the nodes they lead to, in the order
        /// the ports are declared.
        int s_port = 0, t_port = 0;
    };

    struct FResult {
        std::vector<Box> boxes; ///< per node, relative to the level's content origin
        struct Route {
            int id;
            std::vector<Point> points;
            std::optional<Box> label;
        };
        std::vector<Route> routes;
        std::vector<int> unrouted; ///< graph edges this level wanted routed elsewhere
        std::vector<int> layers; ///< per node, its layer along the flow
        /// Per node, where it was placed across the flow before straighten_segments, in the level's
        /// own frame; NodeLayer::across.
        std::vector<double> across;
        Size size;
        /// The boxes of the lanes its nodes are in (by the lane's id in LevelLanes), relative to
        /// the level's content origin as `boxes` are.
        std::vector<std::pair<int, Box>> lanes;
    };

    /// The lanes the nodes of one level are in: per node, the lane across the flow (a column when
    /// the flow goes down) and the lane along it (a row of a grid), each an id that also orders the
    /// lanes, or -1 for none.
    struct LevelLanes {
        std::vector<int> across, along;
        /// Where a lane across the flow has its name: at the end of the flow rather than its start,
        /// so that it is at the top or the left of the final picture.
        bool header_at_end = false;
        /// Whether any node is in a lane.
        [[nodiscard]] bool any() const
        {
            return std::any_of(across.begin(), across.end(), [](int l) { return l >= 0; })
                || std::any_of(along.begin(), along.end(), [](int l) { return l >= 0; });
        }
    };

    /// The room a lane leaves for its name, and between its sides and its members.
    constexpr double kLaneHeader = 30;
    constexpr double kLanePad = kContainerPadding;

    /// Stable topological order: each item keeps its place unless a (before, after) pair moves it.
    std::vector<int> constrained_order(
        const std::vector<int>& items, const std::vector<std::pair<int, int>>& pairs)
    {
        if (pairs.empty()) {
            return items;
        }
        std::map<int, std::set<int>> incoming;
        std::set<int> present(items.begin(), items.end());
        for (const auto& [b, a] : pairs) {
            if (present.count(b) && present.count(a) && b != a) {
                incoming[a].insert(b);
            }
        }
        if (incoming.empty()) {
            return items;
        }
        std::vector<int> result;
        std::set<int> done;
        while (result.size() < items.size()) {
            int pick = -1;
            for (int v : items) {
                if (done.count(v)) {
                    continue;
                }
                bool ready = true;
                for (int b : incoming[v]) {
                    if (!done.count(b)) {
                        ready = false;
                    }
                }
                if (ready) {
                    pick = v;
                    break;
                }
            }
            if (pick < 0) {
                for (int v : items) {
                    if (!done.count(v)) {
                        pick = v;
                        break;
                    }
                }
            }
            done.insert(pick);
            result.push_back(pick);
        }
        return result;
    }

    class Level {
    public:
        /// A level of `nodes` and `edges`. Each pair in `before` puts its first node before its
        /// second across the flow when they share a layer.
        Level(std::vector<FNode> nodes, std::vector<FEdge> edges,
            std::vector<std::pair<int, int>> before, Spacing sp, LevelLanes lanes = { })
            : nodes_(std::move(nodes))
            , edges_(std::move(edges))
            , before_(std::move(before))
            , sp_(sp)
            , lanes_(std::move(lanes))
        {
            lanes_.across.resize(nodes_.size(), -1);
            lanes_.along.resize(nodes_.size(), -1);
        }

        /// Marks a level the edit did not change: its nodes and edges are those of the previous
        /// layout, and every node has a prior_layer.
        void set_unchanged() { unchanged_ = true; }

        /// Pairs of nodes that share a layer: an `align` across the flow. Each pair joins a class
        /// of nodes that are ranked as one node and share its layer. Two nodes in different rows of
        /// a grid stay apart: the rows already decide their layers.
        void set_same_layer(const std::vector<std::pair<int, int>>& pairs)
        {
            const int n = static_cast<int>(nodes_.size());
            layer_class_.resize(static_cast<std::size_t>(n));
            std::iota(layer_class_.begin(), layer_class_.end(), 0);
            auto find = [&](int x) {
                while (layer_class_[x] != x) {
                    x = layer_class_[x] = layer_class_[layer_class_[x]];
                }
                return x;
            };
            for (const auto& [a, b] : pairs) {
                if (a < 0 || b < 0 || a >= n || b >= n || lanes_.along[a] != lanes_.along[b]) {
                    continue;
                }
                int ra = find(a), rb = find(b);
                if (ra == rb) {
                    continue;
                }
                // The class is named by its first node in the input, so the cycle breaking sees it
                // there.
                if (nodes_[rb].model < nodes_[ra].model) {
                    std::swap(ra, rb);
                }
                layer_class_[rb] = ra;
            }
            for (int v = 0; v < n; ++v) {
                layer_class_[v] = find(v);
            }
        }

        /// The nodes a `pin … first` or `last` puts in the first or the last layer: per node, -1
        /// for first, 1 for last, 0 for neither, and where among the view's hints that was said.
        /// Nodes that share a layer (set_same_layer, called before) go together, where the latest
        /// hint says.
        void set_flow_ends(std::vector<int> ends, const std::vector<std::size_t>& said)
        {
            end_ = std::move(ends);
            if (layer_class_.empty()) {
                return;
            }
            std::vector<std::size_t> latest(nodes_.size(), 0);
            std::vector<int> of_class(nodes_.size(), 0);
            for (std::size_t v = 0; v < nodes_.size(); ++v) {
                const auto c = static_cast<std::size_t>(layer_class(static_cast<int>(v)));
                if (end_[v] != 0 && (of_class[c] == 0 || said[v] >= latest[c])) {
                    of_class[c] = end_[v];
                    latest[c] = said[v];
                }
            }
            for (std::size_t v = 0; v < nodes_.size(); ++v) {
                end_[v] = of_class[static_cast<std::size_t>(layer_class(static_cast<int>(v)))];
            }
        }

        /// Lays out the level by the steps this file's head lists. Lines it does not route in the
        /// channels are named in `unrouted`: those not `local`, those whose port is on a side the
        /// flow does not reach, and those between two nodes of one layer.
        FResult run()
        {
            const int n = static_cast<int>(nodes_.size());
            FResult out;
            out.boxes.resize(static_cast<std::size_t>(n));
            if (n == 0) {
                return out;
            }
            break_cycles();
            order_ends();
            order_rows();
            rank_nodes();
            out.layers = rank_;
            for (auto& e : edges_) {
                if (e.id < 0 || !e.local) {
                    continue;
                }
                ISide natural_s = reversed(e) ? ISide::AlongStart : ISide::AlongEnd;
                ISide natural_t = reversed(e) ? ISide::AlongEnd : ISide::AlongStart;
                // A line between two nodes of one layer (an `align` put them there) has no layers
                // to run through: it is routed after the level, round the nodes. It is not
                // `elsewhere`, which would stop straighten_segments for the whole level: that keeps
                // every node in its place in the layer, so a node between the line's ends stays
                // between them however it moves, and the ends themselves are hinted and do not
                // move.
                const bool flat = e.s != e.t && rank_[e.s] == rank_[e.t];
                if ((e.s_side && *e.s_side != natural_s) || (e.t_side && *e.t_side != natural_t)
                    || e.s == e.t || flat) {
                    if (e.s != e.t) {
                        e.local = false;
                        // Routed afterwards (from a side whose ports are not read across the flow,
                        // or within one layer), so its ports do not order the layers.
                        e.s_port = e.t_port = 0;
                        if (!flat) {
                            nodes_[e.s].elsewhere = nodes_[e.t].elsewhere = true;
                        }
                        out.unrouted.push_back(e.id);
                    }
                }
            }
            for (const auto& e : edges_) {
                if (e.id >= 0 && !e.local
                    && std::find(out.unrouted.begin(), out.unrouted.end(), e.id)
                        == out.unrouted.end()) {
                    out.unrouted.push_back(e.id);
                }
            }
            build_proper_graph();
            order_layers();
            drop_ghosts();
            place_across();
            band_lanes();
            place_along_and_route(out);
            finish_lanes(out);
            return out;
        }

    private:
        struct PNode {
            double w = 0, h = 0;
            int layer = 0;
            int real = -1; ///< index into nodes_, or -1 for a dummy
            bool ghost = false;
            bool label = false;
            double key = 0; ///< initial ordering key
        };
        /// The width of a real node's side that lines attach to.
        [[nodiscard]] double attach_width(const PNode& p) const
        {
            const double attach = nodes_[static_cast<std::size_t>(p.real)].attach;
            return attach > 0 ? std::min(attach, p.w) : p.w;
        }
        struct Seg {
            int upper, lower;
            int edge; ///< index into edges_
            int upper_port = 0, lower_port = 0; ///< FEdge::s_port or t_port at each end
        };

        /// Whether the edge points against the flow: its source comes after its target in the order
        /// that break_cycles and order_rows found.
        bool reversed(const FEdge& e) const { return pos_[e.s] > pos_[e.t]; }
        /// The node that stands for `v`'s class of nodes sharing a layer (set_same_layer); `v`
        /// itself when it shares one with none.
        [[nodiscard]] int layer_class(int v) const
        {
            return layer_class_.empty() ? v : layer_class_[v];
        }

        /// Step 1: breaks cycles by depth-first search from the sources, in input order: the edges
        /// that close a cycle are the ones a reader sees as going back (a loop back to the queue),
        /// so they are the ones reversed. Nodes get reverse post-order positions; an edge is
        /// reversed exactly when its source comes after its target. Nodes that share a layer
        /// (set_same_layer) are searched as one, and take consecutive positions, so the edges
        /// between classes point one way.
        void break_cycles()
        {
            const int n = static_cast<int>(nodes_.size());
            std::vector<std::vector<int>> out(static_cast<std::size_t>(n));
            std::vector<int> indegree(static_cast<std::size_t>(n), 0);
            for (const auto& e : edges_) {
                const int s = layer_class(e.s), t = layer_class(e.t);
                if (s == t) {
                    continue;
                }
                out[s].push_back(t);
                ++indegree[t];
            }
            std::vector<int> order(static_cast<std::size_t>(n));
            std::iota(order.begin(), order.end(), 0);
            std::stable_sort(order.begin(), order.end(),
                [&](int a, int b) { return nodes_[a].model < nodes_[b].model; });
            std::vector<int> state(static_cast<std::size_t>(n), 0); // 0 new, 1 on the stack, 2 done
            std::vector<int> postorder;
            std::function<void(int)> dfs = [&](int v) {
                state[v] = 1;
                for (int w : out[v]) {
                    if (state[w] == 0) {
                        dfs(w);
                    }
                }
                state[v] = 2;
                postorder.push_back(v);
            };
            for (int v : order) {
                if (layer_class(v) == v && indegree[v] == 0 && state[v] == 0) {
                    dfs(v);
                }
            }
            for (int v : order) {
                if (layer_class(v) == v && state[v] == 0) {
                    dfs(v);
                }
            }
            pos_.assign(static_cast<std::size_t>(n), 0);
            if (layer_class_.empty()) {
                for (int i = 0; i < n; ++i) {
                    pos_[postorder[static_cast<std::size_t>(n - 1 - i)]] = i;
                }
                return;
            }
            std::vector<std::vector<int>> members(static_cast<std::size_t>(n));
            for (int v : order) {
                members[layer_class(v)].push_back(v);
            }
            int next = 0;
            for (auto it = postorder.rbegin(); it != postorder.rend(); ++it) {
                for (int v : members[*it]) {
                    pos_[v] = next++;
                }
            }
        }

        // The nodes a `pin … first` puts in the first layer come before the others, and those it
        // puts last after them, so that a line into a first node (or out of a last one) is a
        // reversed one. Stable: each part keeps the order the search found, and a class's nodes
        // stay together.
        void order_ends()
        {
            if (end_.empty()) {
                return;
            }
            const int n = static_cast<int>(nodes_.size());
            std::vector<int> by_pos(static_cast<std::size_t>(n));
            for (int v = 0; v < n; ++v) {
                by_pos[pos_[v]] = v;
            }
            std::stable_sort(
                by_pos.begin(), by_pos.end(), [&](int a, int b) { return end_[a] < end_[b]; });
            for (int i = 0; i < n; ++i) {
                pos_[by_pos[i]] = i;
            }
        }

        /// Lanes along the flow (the rows of a grid) come one after the other: each node's row
        /// decides which way its edges point before the order the depth-first search found, so an
        /// edge back to an earlier row is a reversed one. Nodes in no row come after the rows.
        void order_rows()
        {
            const int n = static_cast<int>(nodes_.size());
            std::map<int, int> rows; // lane → its row, in lane order
            bool outside = false;
            for (int l : lanes_.along) {
                if (l >= 0) {
                    rows.emplace(l, 0);
                } else {
                    outside = true;
                }
            }
            if (rows.empty()) {
                return;
            }
            int next = 0;
            for (auto& [_, row] : rows) {
                row = next++;
            }
            row_.assign(static_cast<std::size_t>(n), 0);
            for (int v = 0; v < n; ++v) {
                const int l = lanes_.along[v];
                row_[v] = l < 0 ? static_cast<int>(rows.size()) : rows.at(l);
            }
            rows_ = static_cast<int>(rows.size()) + (outside ? 1 : 0);
            std::vector<int> by_pos(static_cast<std::size_t>(n));
            for (int v = 0; v < n; ++v) {
                by_pos[pos_[v]] = v;
            }
            std::stable_sort(
                by_pos.begin(), by_pos.end(), [&](int a, int b) { return row_[a] < row_[b]; });
            for (int i = 0; i < n; ++i) {
                pos_[by_pos[i]] = i;
            }
        }

        /// Step 2: gives each node its layer (`rank_`), by network simplex unless the previous
        /// layers still do. A grid's rows are kept one below the other by a separator node between
        /// each two, and nodes of a previous layout are held near their layers
        /// (anchor_previous_layers).
        void rank_nodes()
        {
            if (try_keep_previous_layers()) {
                return;
            }
            // Nodes that share a layer are ranked as their class's node (layer_class), and take its
            // rank.
            std::vector<RankEdge> re;
            for (const auto& e : edges_) {
                if (layer_class(e.s) == layer_class(e.t)) {
                    continue;
                }
                int tail = layer_class(reversed(e) ? e.t : e.s);
                int head = layer_class(reversed(e) ? e.s : e.t);
                re.push_back({ tail, head, e.minlen });
            }
            const std::size_t lines
                = re.size(); // the level's own edges, before the row separators'
            const int n = static_cast<int>(nodes_.size());
            // Each row's layers come after the previous row's: a separator node between two rows is
            // below every node of the first and at most level with every node of the second.
            const int separators = rows_ > 1 ? rows_ - 1 : 0;
            // Every node gets its edges. Linking only a row's first and last nodes keeps the same
            // constraints with fewer edges, but measured slower: network simplex then needs more
            // pivots.
            for (int v = 0; v < n && separators > 0; ++v) {
                if (layer_class(v) != v) {
                    continue; // in its class's row, which set_same_layer checked
                }
                if (row_[v] < rows_ - 1) {
                    re.push_back({ v, n + row_[v], 1 });
                }
                if (row_[v] > 0) {
                    re.push_back({ n + row_[v] - 1, v, 0 });
                }
            }
            // A first node is at or above every other node of its row, a last one at or below:
            // edges of no weight, so that they bound the layering without pulling the others
            // towards it.
            if (!end_.empty()) {
                for (int f = 0; f < n; ++f) {
                    if (end_[f] == 0 || layer_class(f) != f) {
                        continue;
                    }
                    for (int v = 0; v < n; ++v) {
                        if (v == f || layer_class(v) != v || end_[v] == end_[f]) {
                            continue;
                        }
                        if (!row_.empty() && row_[v] != row_[f]) {
                            continue;
                        }
                        re.push_back(
                            end_[f] < 0 ? RankEdge { f, v, 0, 0 } : RankEdge { v, f, 0, 0 });
                    }
                }
            }
            const int helpers_from = n + separators;
            const std::size_t own_edges = re.size();
            std::vector<int> floors;
            const int count
                = helpers_from + anchor_previous_layers(re, lines, helpers_from, floors);
            rank_ = network_simplex(count, re, helpers_from, floors.empty() ? nullptr : &floors);
            if (!layer_class_.empty()) {
                for (int v = 0; v < n; ++v) {
                    rank_[v] = rank_[layer_class(v)];
                }
            }
            if (count > helpers_from) {
                close_empty_layers(re, own_edges, helpers_from);
            }
            rank_.resize(static_cast<std::size_t>(n));
        }

        /// An unchanged level keeps its previous layers outright, when every edge still fits them
        /// (a line given other ends, or a label that needs another layer, may not): nothing to
        /// solve, and a layout the hold made stays as it is. A grid's rows are left to the hold,
        /// which places their separators. Fills rank_ and returns true when it keeps them.
        bool try_keep_previous_layers()
        {
            if (!unchanged_ || rows_ > 1) {
                return false;
            }
            // An `align` added since then may want nodes in one layer that the previous layout had
            // apart.
            for (std::size_t v = 0; v < nodes_.size(); ++v) {
                if (*nodes_[v].prior_layer
                    != *nodes_[layer_class(static_cast<int>(v))].prior_layer) {
                    return false;
                }
            }
            // A `pin … first` or `last` added since then may want a node at an end it was not at.
            if (!end_.empty()) {
                int lowest = std::numeric_limits<int>::max(),
                    highest = std::numeric_limits<int>::min();
                for (const auto& f : nodes_) {
                    lowest = std::min(lowest, *f.prior_layer);
                    highest = std::max(highest, *f.prior_layer);
                }
                for (std::size_t v = 0; v < nodes_.size(); ++v) {
                    if ((end_[v] < 0 && *nodes_[v].prior_layer != lowest)
                        || (end_[v] > 0 && *nodes_[v].prior_layer != highest)) {
                        return false;
                    }
                }
            }
            for (const auto& e : edges_) {
                if (layer_class(e.s) == layer_class(e.t)) {
                    continue;
                }
                const int tail = reversed(e) ? e.t : e.s, head = reversed(e) ? e.s : e.t;
                if (*nodes_[head].prior_layer - *nodes_[tail].prior_layer < e.minlen) {
                    return false;
                }
            }
            rank_.resize(nodes_.size());
            for (std::size_t v = 0; v < nodes_.size(); ++v) {
                rank_[v] = *nodes_[v].prior_layer;
            }
            return true;
        }

        /// A layer that the hold leaves empty (its node deleted, or moved by an edit) is closed
        /// where every edge across it is longer than it needs to be, so that edits do not leave
        /// gaps that a fresh layout would not have. Only the first `own` edges are the level's own
        /// (the rest hold nodes in place), and only the first `ranked` nodes have layers (the rest
        /// are helpers). A grid row's separator node is not drawn, so a layer it alone sits in is
        /// empty too.
        void close_empty_layers(const std::vector<RankEdge>& re, std::size_t own, int ranked)
        {
            const int n = static_cast<int>(nodes_.size());
            int top = 0;
            for (int v = 0; v < n; ++v) {
                top = std::max(top, rank_[v]);
            }
            std::vector<bool> used(static_cast<std::size_t>(top) + 1, false);
            for (int v = 0; v < n; ++v) {
                used[rank_[v]] = true;
            }
            for (int layer = top - 1; layer > 0; --layer) {
                if (used[layer]) {
                    continue;
                }
                bool slack = true;
                for (std::size_t i = 0; i < own && slack; ++i) {
                    const int t = rank_[re[i].tail], h = rank_[re[i].head];
                    // A separator in the layer itself has its edges down shortened too.
                    if (t <= layer && layer < h && h - t - 1 < re[i].minlen) {
                        slack = false;
                    }
                }
                if (!slack) {
                    continue;
                }
                for (int v = 0; v < ranked; ++v) {
                    if (rank_[v] > layer) {
                        --rank_[v];
                    }
                }
            }
        }

        /// Incremental layering: each node that had a layer in the previous layout is held there,
        /// so that a small edit does not move the nodes it does not touch to other layers. The hold
        /// is soft: a node leaves its layer when the edges force it to (a new edge that would point
        /// upwards otherwise), or when that shortens its edges by more than it costs: kStay per
        /// layer it moves, as much as one edge made one layer shorter. Network simplex minimises Σ
        /// weight × length, so the hold, kStay × |rank(v) − rank(anchor) − prior|, is written as
        /// edges: a helper h at or above both v and the anchor shifted by prior (h → v with minlen
        /// 0, and h → anchor with minlen −prior), each of weight kStay, costs that once h sinks as
        /// low as it can. Measuring from one anchor per connected part, rather than from the top of
        /// the drawing, lets the solver move the few nodes above an insertion up instead of the
        /// many below it down. `floors` gets each node's starting rank, its previous layer: where
        /// several layerings are as good, the solver then tends to stay with the previous one.
        /// Returns the number of nodes added after `first`.
        int anchor_previous_layers(
            std::vector<RankEdge>& re, std::size_t lines, int first, std::vector<int>& floors) const
        {
            constexpr int kStay = 1;
            const int n = static_cast<int>(nodes_.size());
            if (std::none_of(nodes_.begin(), nodes_.end(),
                    [](const FNode& f) { return f.prior_layer.has_value(); })) {
                return 0;
            }
            // One anchor for each connected part of the level: a part an edit cut off, or a node
            // left without edges, then starts at the top again, as in a fresh layout. A node alone
            // needs none.
            std::vector<int> part(static_cast<std::size_t>(first));
            std::iota(part.begin(), part.end(), 0);
            auto find = [&](int x) {
                while (part[x] != x) {
                    x = part[x] = part[part[x]];
                }
                return x;
            };
            std::vector<int> size(static_cast<std::size_t>(first), 1);
            // Parts by the level's lines only: a grid's row separators join all its nodes, but are
            // no lines.
            for (std::size_t i = 0; i < lines; ++i) {
                const auto& e = re[i];
                const int a = find(e.tail), b = find(e.head);
                if (a == b) {
                    continue;
                }
                part[a] = b;
                size[b] += size[a];
            }
            floors.assign(static_cast<std::size_t>(first), 0);
            std::vector<int> anchor_of(static_cast<std::size_t>(first), -1); // part → its anchor
            int next = first;
            for (int v = 0; v < n; ++v) {
                if (!nodes_[v].prior_layer) {
                    continue;
                }
                const int prior = *nodes_[v].prior_layer;
                floors[v] = prior;
                // A node that shares a layer is held through its class's node, which carries its
                // lines.
                const int held = layer_class(v);
                const int root = find(held);
                if (size[root] == 1) {
                    continue;
                }
                if (anchor_of[root] < 0) {
                    anchor_of[root] = next++;
                    floors.push_back(0);
                }
                re.push_back({ next, held, 0, kStay });
                re.push_back({ next, anchor_of[root], -prior, kStay });
                floors.push_back(
                    prior); // the helper, level with its node: both its edges are tight
                ++next;
            }
            return next - first;
        }

        /// Step 3: builds the graph the next steps work on, in which each segment of a line joins
        /// two neighbouring layers. A line that spans more has a dummy node in every layer between
        /// its ends, one of which holds its label. The dummies of a line that is not `local` are
        /// ghosts, which only take part in the ordering. Each layer starts in the order of the
        /// input.
        void build_proper_graph()
        {
            for (std::size_t v = 0; v < nodes_.size(); ++v) {
                PNode p;
                p.w = nodes_[v].w;
                p.h = nodes_[v].h;
                p.layer = rank_[v];
                p.real = static_cast<int>(v);
                p.key = nodes_[v].model;
                pnodes_.push_back(p);
            }
            chains_.assign(edges_.size(), { });
            for (std::size_t ei = 0; ei < edges_.size(); ++ei) {
                const auto& e = edges_[ei];
                if (e.id < 0 || e.s == e.t) {
                    continue;
                }
                int upper = reversed(e) ? e.t : e.s;
                int lower = reversed(e) ? e.s : e.t;
                int r0 = rank_[upper], r1 = rank_[lower];
                if (r0 == r1) {
                    continue; // a line in one layer, routed after the level (run)
                }
                int label_layer = e.local && e.label ? r0 + (r1 - r0) / 2 : -1;
                std::vector<int> chain { upper };
                for (int r = r0 + 1; r < r1; ++r) {
                    PNode d;
                    d.layer = r;
                    d.ghost = !e.local;
                    d.key = nodes_[upper].model + 0.5;
                    if (r == label_layer) {
                        d.label = true;
                        d.w = e.label->width;
                        d.h = e.label->height;
                    }
                    chain.push_back(static_cast<int>(pnodes_.size()));
                    pnodes_.push_back(d);
                }
                chain.push_back(lower);
                const int upper_port = reversed(e) ? e.t_port : e.s_port;
                const int lower_port = reversed(e) ? e.s_port : e.t_port;
                port_span_ = std::max(
                    port_span_, 2 * std::max(std::abs(upper_port), std::abs(lower_port)) + 1);
                for (std::size_t k = 1; k < chain.size(); ++k) {
                    segs_.push_back({ chain[k - 1], chain[k], static_cast<int>(ei),
                        k == 1 ? upper_port : 0, k + 1 == chain.size() ? lower_port : 0 });
                }
                chains_[ei] = std::move(chain);
            }
            int layers = 0;
            for (const auto& p : pnodes_) {
                layers = std::max(layers, p.layer + 1);
            }
            layers_.assign(static_cast<std::size_t>(layers), { });
            for (std::size_t v = 0; v < pnodes_.size(); ++v) {
                layers_[pnodes_[v].layer].push_back(static_cast<int>(v));
            }
            for (auto& layer : layers_) {
                std::stable_sort(layer.begin(), layer.end(),
                    [&](int a, int b) { return pnodes_[a].key < pnodes_[b].key; });
            }
            link_layers();
            // Order constraints between real nodes.
            for (const auto& [b, a] : before_) {
                order_pairs_.push_back({ b, a });
            }
        }

        /// The neighbours of each node in the layers above and below, from the segments, with
        /// where each segment meets the node and the neighbour across their slots (Seg's ports).
        /// Without a line at a port off the middle the port lists stay empty (weighs_ports), and
        /// ordering runs the port-free arithmetic.
        void link_layers()
        {
            up_.assign(pnodes_.size(), { });
            down_.assign(pnodes_.size(), { });
            const bool ports = weighs_ports();
            up_ports_.assign(ports ? pnodes_.size() : 0, { });
            down_ports_.assign(ports ? pnodes_.size() : 0, { });
            for (const auto& s : segs_) {
                down_[s.upper].push_back(s.lower);
                up_[s.lower].push_back(s.upper);
                if (ports) {
                    down_ports_[s.upper].push_back({ s.upper_port, s.lower_port });
                    up_ports_[s.lower].push_back({ s.lower_port, s.upper_port });
                }
            }
            count_fixed_crossings();
        }

        /// Whether some line ends at a port off the middle of its node's ports, so that the
        /// ordering has to look at where on a node's side lines meet it.
        [[nodiscard]] bool weighs_ports() const { return port_span_ > 1; }

        /// Two lines between the same two nodes whose ports' orders disagree at the two ends cross
        /// at least once in every order, however many layers apart the nodes are: crossing
        /// minimisation counts from them, so it still stops when nothing else is left to remove.
        void count_fixed_crossings()
        {
            fixed_crossings_ = 0;
            if (!weighs_ports()) {
                return;
            }
            // One entry per line, from its segments, which are consecutive (the nodes at its two
            // ends and its ports' orders there).
            struct Ends {
                int upper, lower, upper_port, lower_port;
            };
            std::vector<Ends> ends;
            for (std::size_t k = 0; k < segs_.size(); ++k) {
                const Seg& s = segs_[k];
                if (k == 0 || segs_[k - 1].edge != s.edge) {
                    ends.push_back({ s.upper, s.lower, s.upper_port, s.lower_port });
                } else {
                    ends.back().lower = s.lower;
                    ends.back().lower_port = s.lower_port;
                }
            }
            std::sort(ends.begin(), ends.end(), [](const Ends& a, const Ends& b) {
                return std::tie(a.upper, a.lower) < std::tie(b.upper, b.lower);
            });
            for (std::size_t i = 0; i < ends.size(); ++i) {
                const Ends& a = ends[i];
                for (std::size_t j = i + 1;
                    j < ends.size() && ends[j].upper == a.upper && ends[j].lower == a.lower; ++j) {
                    const Ends& b = ends[j];
                    if ((a.upper_port < b.upper_port && a.lower_port > b.lower_port)
                        || (a.upper_port > b.upper_port && a.lower_port < b.lower_port)) {
                        ++fixed_crossings_;
                    }
                }
            }
        }

        /// Each node's place in its layer, from 0.
        std::vector<int> index_in_layer() const
        {
            std::vector<int> idx(pnodes_.size(), 0);
            for (const auto& layer : layers_) {
                for (std::size_t i = 0; i < layer.size(); ++i) {
                    idx[layer[i]] = static_cast<int>(i);
                }
            }
            return idx;
        }

        /// How often the segments between `layer` and the one below it cross. Sorted by their upper
        /// ends, two segments cross when their lower ends are the other way round, so it counts
        /// inversions with a merge sort, in O(e log e) for e segments. `idx` is index_in_layer().
        long crossings_between(std::size_t layer, const std::vector<int>& idx) const
        {
            // Where each segment leaves the upper layer and meets the lower one: a node's slot, and
            // within it the order of the port it ends at (port_span_ places a slot holds).
            auto& pairs = segments_;
            pairs.clear();
            for (int v : layers_[layer]) {
                if (!weighs_ports()) {
                    for (int w : down_[v]) {
                        pairs.push_back({ idx[v], idx[w] });
                    }
                    continue;
                }
                const int slot = idx[v] * port_span_;
                for (std::size_t k = 0; k < down_[v].size(); ++k) {
                    const auto [own, other] = down_ports_[v][k];
                    pairs.push_back({ slot + own, idx[down_[v][k]] * port_span_ + other });
                }
            }
            std::sort(pairs.begin(), pairs.end());
            // Inversions in the lower positions, by merge sort, bottom up.
            auto& a = lower_;
            auto& tmp = merged_;
            a.clear();
            for (const auto& p : pairs) {
                a.push_back(p.second);
            }
            const std::size_t n = a.size();
            tmp.resize(n);
            long c = 0;
            for (std::size_t width = 1; width < n; width *= 2) {
                for (std::size_t lo = 0; lo < n; lo += 2 * width) {
                    const std::size_t mid = std::min(lo + width, n),
                                      hi = std::min(lo + 2 * width, n);
                    std::size_t i = lo, j = mid, k = lo;
                    while (i < mid && j < hi) {
                        if (a[j] < a[i]) {
                            c += static_cast<long>(mid - i);
                            tmp[k++] = a[j++];
                        } else {
                            tmp[k++] = a[i++];
                        }
                    }
                    while (i < mid) {
                        tmp[k++] = a[i++];
                    }
                    while (j < hi) {
                        tmp[k++] = a[j++];
                    }
                }
                a.swap(tmp);
            }
            return c;
        }

        /// The crossings between all layers, without those that no order removes
        /// (fixed_crossings_).
        long total_crossings() const
        {
            auto idx = index_in_layer();
            long c = 0;
            for (std::size_t i = 0; i + 1 < layers_.size(); ++i) {
                c += crossings_between(i, idx);
            }
            return c - fixed_crossings_;
        }

        /// The order constraints of which both nodes are in `layer`.
        std::vector<std::pair<int, int>> pairs_in(const std::vector<int>& layer) const
        {
            if (order_pairs_.empty()) {
                return { };
            }
            std::set<int> members(layer.begin(), layer.end());
            std::vector<std::pair<int, int>> out;
            for (const auto& [b, a] : order_pairs_) {
                if (members.count(b) && members.count(a)) {
                    out.push_back({ b, a });
                }
            }
            return out;
        }

        /// Whether `pairs` puts `a` before `b`.
        bool must_precede(int a, int b, const std::vector<std::pair<int, int>>& pairs) const
        {
            for (const auto& [x, y] : pairs) {
                if (x == a && y == b) {
                    return true;
                }
            }
            return false;
        }

        /// Crossings between the edges of u and v (u left of v) towards the layer above (`up`)
        /// or below, where each edge meets its neighbour: its slot and, within it, its port's
        /// order, as crossings_between counts them.
        long pair_crossings(int u, int v, bool up, const std::vector<int>& idx) const
        {
            const auto& nu = up ? up_[u] : down_[u];
            const auto& nv = up ? up_[v] : down_[v];
            long c = 0;
            if (!weighs_ports()) {
                for (int a : nu) {
                    for (int b : nv) {
                        if (idx[a] > idx[b]) {
                            ++c;
                        }
                    }
                }
                return c;
            }
            const auto& pu = up ? up_ports_[u] : down_ports_[u];
            const auto& pv = up ? up_ports_[v] : down_ports_[v];
            for (std::size_t i = 0; i < nu.size(); ++i) {
                const int a = idx[nu[i]] * port_span_ + pu[i].second;
                for (std::size_t j = 0; j < nv.size(); ++j) {
                    if (a > idx[nv[j]] * port_span_ + pv[j].second) {
                        ++c;
                    }
                }
            }
            return c;
        }

        /// pair_crossings(v, u) - pair_crossings(u, v): below 0 when swapping removes crossings.
        long swap_gain(int u, int v, bool up, const std::vector<int>& idx) const
        {
            if (weighs_ports()) {
                return pair_crossings(v, u, up, idx) - pair_crossings(u, v, up, idx);
            }
            long c = 0;
            for (int a : up ? up_[u] : down_[u]) {
                for (int b : up ? up_[v] : down_[v]) {
                    c += (idx[b] > idx[a]) - (idx[a] > idx[b]);
                }
            }
            return c;
        }

        /// Sorts layer `i` by barycenters: each node by the average place of its neighbours in the
        /// layer above (`use_up`) or below, scaled to this layer's length. A node without such
        /// neighbours is sorted by the place it has. The order constraints win over the
        /// barycenters. Keeps `idx` up to date.
        void sort_layer(std::size_t i, bool use_up, std::vector<int>& idx)
        {
            auto& layer = layers_[i];
            std::vector<std::pair<double, int>> keyed;
            // A port's order moves a line's end less than a quarter of a slot either way.
            const double per_order = 1.0 / (2.0 * port_span_);
            for (int v : layer) {
                const auto& nb = use_up ? up_[v] : down_[v];
                double bary = idx[v];
                if (!nb.empty()) {
                    double sum = 0;
                    for (int w : nb) {
                        sum += idx[w];
                    }
                    if (weighs_ports()) {
                        for (const auto& ends : use_up ? up_ports_[v] : down_ports_[v]) {
                            sum += ends.second * per_order;
                        }
                    }
                    bary = sum / static_cast<double>(nb.size());
                    // Scale to this layer's index range so nodes without neighbours keep their
                    // slots.
                    const auto& other = layers_[use_up ? i - 1 : i + 1];
                    if (other.size() > 1 && layer.size() > 1) {
                        bary = bary * static_cast<double>(layer.size() - 1)
                            / static_cast<double>(other.size() - 1);
                    }
                }
                keyed.push_back({ bary, v });
            }
            std::stable_sort(keyed.begin(), keyed.end(),
                [](const auto& a, const auto& b) { return a.first < b.first; });
            std::vector<int> sorted;
            for (const auto& [_, v] : keyed) {
                sorted.push_back(v);
            }
            layer = constrained_order(sorted, pairs_in(sorted));
            for (std::size_t k = 0; k < layer.size(); ++k) {
                idx[layer[k]] = static_cast<int>(k);
            }
        }

        /// Swaps neighbours in layer `i` where that removes crossings with the layers on both
        /// sides, in at most four rounds and never against an order constraint. Keeps `idx` up to
        /// date.
        void transpose(std::size_t i, std::vector<int>& idx)
        {
            auto& layer = layers_[i];
            auto pairs = pairs_in(layer);
            bool improved = true;
            for (int round = 0; round < 4 && improved; ++round) {
                improved = false;
                for (std::size_t k = 0; k + 1 < layer.size(); ++k) {
                    int u = layer[k], v = layer[k + 1];
                    if (must_precede(u, v, pairs)) {
                        continue;
                    }
                    if (swap_gain(u, v, true, idx) + swap_gain(u, v, false, idx) < 0) {
                        std::swap(layer[k], layer[k + 1]);
                        idx[u] = static_cast<int>(k + 1);
                        idx[v] = static_cast<int>(k);
                        improved = true;
                    }
                }
            }
        }

        /// Layer sweeps from the current order until they stop improving; returns the best
        /// crossings.
        long sweep(std::vector<std::vector<int>>& best_layers)
        {
            for (auto& layer : layers_) {
                layer = constrained_order(layer, pairs_in(layer));
            }
            auto idx = index_in_layer();
            best_layers = layers_;
            long best_c = total_crossings();
            int stale = 0;
            for (int it = 0; it < 32 && best_c > 0 && stale < 6; ++it) {
                if (it % 2 == 0) {
                    for (std::size_t i = 1; i < layers_.size(); ++i) {
                        sort_layer(i, true, idx);
                    }
                } else {
                    for (std::size_t i = layers_.size() - 1; i-- > 0;) {
                        sort_layer(i, false, idx);
                    }
                }
                for (std::size_t i = 0; i < layers_.size(); ++i) {
                    transpose(i, idx);
                }
                long c = total_crossings();
                if (c < best_c) {
                    best_c = c;
                    best_layers = layers_;
                    stale = 0;
                } else {
                    ++stale;
                }
            }
            return best_c;
        }

        /// Step 4: crossing minimisation from several starting orders: input order, depth-first
        /// order from the sources, and seeded shuffles. The best result wins; ties keep the earlier
        /// start. With a previous layout, its order (still_order) wins unless it crosses clearly
        /// more.
        void order_layers()
        {
            const auto initial = layers_;
            // A level the edit did not change is laid out as it was: the previous order is the
            // first start and wins unless another removes crossings, so that the layout comes out
            // as before.
            std::optional<StillOrder> still;
            std::optional<std::vector<std::vector<int>>> previous;
            if (unchanged_) {
                previous = previous_start(initial);
            } else {
                still = still_order(initial);
            }
            // Kept whatever the fresh starts find: they need not run.
            if (still && static_cast<double>(still->crossings) <= kStillSlack) {
                layers_ = std::move(still->kept);
                return;
            }
            std::vector<std::vector<std::vector<int>>> starts { initial };
            if (previous) {
                starts.insert(starts.begin(), std::move(*previous));
            }
            // Depth-first order along the flow.
            {
                std::vector<int> visit(pnodes_.size(), -1);
                int clock = 0;
                std::function<void(int)> dfs = [&](int v) {
                    visit[v] = clock++;
                    for (int w : down_[v]) {
                        if (visit[w] < 0) {
                            dfs(w);
                        }
                    }
                };
                for (const auto& layer : initial) {
                    for (int v : layer) {
                        if (visit[v] < 0) {
                            dfs(v);
                        }
                    }
                }
                auto dfs_layers = initial;
                for (auto& layer : dfs_layers) {
                    std::stable_sort(layer.begin(), layer.end(),
                        [&](int a, int b) { return visit[a] < visit[b]; });
                }
                starts.push_back(std::move(dfs_layers));
            }
            std::uint32_t seed = 0x9E3779B9u;
            auto next = [&] {
                seed ^= seed << 13;
                seed ^= seed >> 17;
                seed ^= seed << 5;
                return seed;
            };
            for (int k = 0; k < 6; ++k) {
                auto shuffled = initial;
                for (auto& layer : shuffled) {
                    for (std::size_t i = layer.size(); i > 1; --i) {
                        std::swap(layer[i - 1], layer[next() % i]);
                    }
                }
                starts.push_back(std::move(shuffled));
            }
            std::vector<std::vector<int>> best = initial;
            long best_c = std::numeric_limits<long>::max();
            for (const auto& start : starts) {
                layers_ = start;
                std::vector<std::vector<int>> result;
                long c = sweep(result);
                if (c < best_c) {
                    best_c = c;
                    best = std::move(result);
                }
                if (best_c == 0) {
                    break;
                }
            }
            // Stability: the stillest order that crosses at most kStillCrossings more than the
            // best.
            auto close_enough = [&](long c) {
                return static_cast<double>(c)
                    <= static_cast<double>(best_c) * (1 + kStillCrossings) + kStillSlack;
            };
            if (still) {
                if (close_enough(still->crossings)) {
                    best = std::move(still->kept);
                } else {
                    // Sweeps from the previous order reorder more, but less than a fresh start.
                    layers_ = std::move(still->start);
                    std::vector<std::vector<int>> swept;
                    if (close_enough(sweep(swept))) {
                        best = std::move(swept);
                    }
                }
            }
            layers_ = std::move(best);
        }

        /// How many more crossings than the best order found an order kept from the previous layout
        /// may have, as a share of the best and in crossings: within that, keeping the reader's
        /// picture wins over a reshuffled one. On the 200-node synthetic flows after an edit, that
        /// crosses up to about 13% more than a fresh layout (tests/stability_test.cpp) and drifts a
        /// quarter as far (docs/decisions/laying-a-view-out-again-keeps-its-layers.md).
        static constexpr double kStillCrossings = 0.10;
        static constexpr double kStillSlack = 2;

        /// The order of the previous layout.
        struct StillOrder {
            std::vector<std::vector<int>>
                start; ///< as it was, with the new nodes and dummies slotted in
            std::vector<std::vector<int>>
                kept; ///< `start` with neighbours swapped where that removes crossings
            long crossings = 0; ///< of `kept`
        };
        /// The order of the previous layout, nothing without one. Its nodes keep their order; a new
        /// node goes between its neighbours, and a long edge's dummy on the straight line between
        /// the nodes at its ends. Then neighbours are swapped only where that removes crossings
        /// (transposition).
        std::optional<StillOrder> still_order(const std::vector<std::vector<int>>& initial)
        {
            auto start = previous_start(initial);
            if (!start) {
                return std::nullopt;
            }
            layers_ = *start;
            for (auto& layer : layers_) {
                layer = constrained_order(layer, pairs_in(layer));
            }
            auto idx = index_in_layer();
            long c = total_crossings();
            for (int round = 0; round < 8 && c > 0; ++round) {
                for (std::size_t i = 0; i < layers_.size(); ++i) {
                    transpose(i, idx);
                }
                const long now = total_crossings();
                if (now >= c) {
                    break;
                }
                c = now;
            }
            return StillOrder { std::move(*start), layers_, c };
        }

        /// Marks the nodes that have been moved in the text since the previous layout: as few as
        /// leave the others in the order they had then. Empty when that is so for all of them.
        std::vector<bool> moved_in_text() const
        {
            auto prior = [&](std::size_t v) { return *nodes_[v].prior_place; };
            bool rises = true;
            std::optional<int> previous;
            for (const FNode& f : nodes_) {
                if (f.prior_place) {
                    rises = rises && (!previous || *previous < *f.prior_place);
                    previous = f.prior_place;
                }
            }
            if (rises) {
                return { };
            }
            // The longest run of them whose places then rise: `last[k]` ends the one of k + 1 nodes
            // that ends lowest, and `before` leads back through each.
            std::vector<bool> moved(nodes_.size(), false);
            std::vector<std::size_t> last;
            std::vector<std::optional<std::size_t>> before(nodes_.size());
            for (std::size_t v = 0; v < nodes_.size(); ++v) {
                if (!nodes_[v].prior_place) {
                    continue;
                }
                moved[v] = true;
                const auto at
                    = std::ranges::lower_bound(last, prior(v), std::ranges::less { }, prior);
                if (at != last.begin()) {
                    before[v] = *std::prev(at);
                }
                if (at == last.end()) {
                    last.push_back(v);
                } else {
                    *at = v;
                }
            }
            for (std::optional<std::size_t> v = last.back(); v; v = before[*v]) {
                moved[*v] = false;
            }
            return moved;
        }

        /// Puts each node of `layer` that is `moved` on the side of the others that the text now
        /// says, of those it has changed places with there, and on the side it was on of the rest.
        /// Where both cannot be, the first counts. The others keep their order. `moved` no longer
        /// marks the nodes of the layer afterwards.
        void follow_the_text(std::vector<int>& layer, std::vector<bool>& moved) const
        {
            auto is_moved = [&](int v) {
                const int real = pnodes_[v].real;
                return real >= 0 && moved[static_cast<std::size_t>(real)];
            };
            std::vector<int> movers;
            std::ranges::copy_if(layer, std::back_inserter(movers), is_moved);
            if (movers.empty()) {
                return;
            }
            // In the order of the text, each among those that have their places by then.
            std::ranges::sort(movers, { }, [&](int v) { return pnodes_[v].real; });
            struct Slot {
                int node;
                std::size_t was; // its place in the layer before any of them moves
            };
            std::vector<Slot> slots;
            slots.reserve(layer.size());
            for (const int v : layer) {
                slots.push_back({ v, slots.size() });
            }
            for (const int mover : movers) {
                const auto own = std::ranges::find(slots, mover, &Slot::node);
                const Slot moving = *own;
                const auto here = std::distance(slots.begin(), own);
                slots.erase(own);
                const int m = pnodes_[mover].real;
                // How many would be on the wrong side of it in the place looked at: of those it has
                // changed places with in the text, and of the rest. In the first place all are
                // after it.
                int changed = 0, kept = 0;
                auto count = [&](const Slot& s, bool before) {
                    const int n = pnodes_[s.node].real;
                    if (n < 0 || !nodes_[n].prior_place || is_moved(s.node)) {
                        return;
                    }
                    const bool passed
                        = (n < m) != (*nodes_[n].prior_place < *nodes_[m].prior_place);
                    const bool belongs_before = passed ? n < m : s.was < moving.was;
                    if (before) {
                        (passed ? changed : kept) += belongs_before ? -1 : 1;
                    } else {
                        (passed ? changed : kept) += belongs_before ? 1 : 0;
                    }
                };
                for (const Slot& s : slots) {
                    count(s, false);
                }
                // The best place, and of several as good the nearest to where it is.
                auto cost_at = [&](std::ptrdiff_t place) {
                    return std::tuple(changed, kept, std::abs(place - here));
                };
                std::ptrdiff_t best = 0;
                auto lowest = cost_at(0);
                for (std::ptrdiff_t place = 1; place <= std::ssize(slots); ++place) {
                    count(slots[static_cast<std::size_t>(place - 1)], true);
                    if (const auto cost = cost_at(place); cost < lowest) {
                        lowest = cost;
                        best = place;
                    }
                }
                slots.insert(slots.begin() + best, moving);
                moved[static_cast<std::size_t>(m)] = false;
            }
            std::ranges::transform(slots, layer.begin(), &Slot::node);
        }

        /// The layers in the previous layout's order, nothing without one: see still_order. Nodes
        /// that changed places in the text since do so here (follow_the_text). In an unchanged
        /// level a long edge's dummies take the position of the node at its upper end, as
        /// the previous layout's start did, so that the same sweeps find the same order.
        std::optional<std::vector<std::vector<int>>> previous_start(
            const std::vector<std::vector<int>>& initial) const
        {
            if (std::none_of(nodes_.begin(), nodes_.end(),
                    [](const FNode& f) { return f.prior.has_value(); })) {
                return std::nullopt;
            }
            // The previous position of the real node a dummy chain leads to, upwards or downwards,
            // and how many steps away it is.
            auto end_of = [&](int v, bool up, int& steps) -> std::optional<double> {
                steps = 0;
                while (pnodes_[v].real < 0) {
                    const auto& next = up ? up_[v] : down_[v];
                    if (next.empty()) {
                        return std::nullopt;
                    }
                    v = next.front();
                    ++steps;
                }
                return nodes_[pnodes_[v].real].prior;
            };
            std::vector<double> key(pnodes_.size(), kInf);
            for (std::size_t v = 0; v < pnodes_.size(); ++v) {
                const int real = pnodes_[v].real;
                if (real >= 0 && nodes_[real].prior) {
                    key[v] = *nodes_[real].prior;
                } else if (real < 0 && unchanged_) {
                    int a = 0;
                    if (const auto above = end_of(static_cast<int>(v), true, a)) {
                        key[v] = *above;
                    }
                } else if (real < 0) {
                    int a = 0, b = 0;
                    const auto above = end_of(static_cast<int>(v), true, a),
                               below = end_of(static_cast<int>(v), false, b);
                    if (above && below) {
                        key[v] = (*above * b + *below * a) / (a + b);
                    } else if (above) {
                        key[v] = *above;
                    } else if (below) {
                        key[v] = *below;
                    }
                } else {
                    double sum = 0;
                    int count = 0;
                    for (const bool up : { true, false }) {
                        for (int w : up ? up_[v] : down_[v]) {
                            int steps = 0;
                            if (auto k = end_of(w, up, steps)) {
                                sum += *k;
                                ++count;
                            }
                        }
                    }
                    if (count) {
                        key[v] = sum / count;
                    }
                }
            }
            std::vector<bool> moved = moved_in_text();
            auto prior_layers = initial;
            for (auto& layer : prior_layers) {
                std::stable_sort(
                    layer.begin(), layer.end(), [&](int a, int b) { return key[a] < key[b]; });
                if (!moved.empty()) {
                    follow_the_text(layer, moved);
                }
            }
            return prior_layers;
        }

        /// Takes the ghosts out of the layers, and with them the segments of the lines that are
        /// routed after the level.
        void drop_ghosts()
        {
            for (auto& layer : layers_) {
                layer.erase(std::remove_if(layer.begin(), layer.end(),
                                [&](int v) { return pnodes_[v].ghost; }),
                    layer.end());
            }
            std::vector<Seg> kept;
            for (const auto& s : segs_) {
                if (edges_[s.edge].local) {
                    kept.push_back(s);
                }
            }
            segs_ = std::move(kept);
            link_layers();
        }

        /// How far apart two neighbours of a layer are kept: more between nodes and labels than
        /// between the dummies of long edges.
        double gap(int a, int b) const
        {
            bool ra = pnodes_[a].real >= 0 || pnodes_[a].label;
            bool rb = pnodes_[b].real >= 0 || pnodes_[b].label;
            if (ra && rb) {
                return sp_.node;
            }
            if (ra || rb) {
                return sp_.edge_node;
            }
            return sp_.edge_edge;
        }
        /// The least distance between the middles of two neighbours of a layer.
        double sep(int a, int b) const { return pnodes_[a].w / 2 + pnodes_[b].w / 2 + gap(a, b); }

        /// One of the four Brandes–Köpf passes: vertical alignment to median neighbours (above when
        /// `downward`, else below), then horizontal compaction from the left (or the right).
        std::vector<double> bk_pass(
            bool downward, bool from_left, const std::set<std::pair<int, int>>& marked) const
        {
            auto L = layers_;
            if (!from_left) {
                for (auto& layer : L) {
                    std::reverse(layer.begin(), layer.end());
                }
            }
            if (!downward) {
                std::reverse(L.begin(), L.end());
            }
            const std::size_t n = pnodes_.size();
            std::vector<int> pos(n, 0), layer_of(n, -1);
            for (std::size_t li = 0; li < L.size(); ++li) {
                for (std::size_t k = 0; k < L[li].size(); ++k) {
                    pos[L[li][k]] = static_cast<int>(k);
                    layer_of[L[li][k]] = static_cast<int>(li);
                }
            }
            const auto& towards = downward ? up_ : down_;
            std::vector<int> root(n), align(n);
            std::iota(root.begin(), root.end(), 0);
            std::iota(align.begin(), align.end(), 0);
            for (const auto& layer : L) {
                int r = -1;
                for (int v : layer) {
                    std::vector<int> nb = towards[v];
                    if (nb.empty()) {
                        continue;
                    }
                    std::sort(nb.begin(), nb.end(), [&](int a, int b) { return pos[a] < pos[b]; });
                    const int d = static_cast<int>(nb.size());
                    for (int m : { (d - 1) / 2, d / 2 }) {
                        if (align[v] != v) {
                            break;
                        }
                        int u = nb[m];
                        if (marked.count({ std::min(u, v), std::max(u, v) }) || r >= pos[u]) {
                            continue;
                        }
                        align[u] = v;
                        root[v] = root[u];
                        align[v] = root[v];
                        r = pos[u];
                    }
                }
            }
            std::vector<int> sink(n);
            std::iota(sink.begin(), sink.end(), 0);
            std::vector<double> shift(n, kInf), x(n, 0);
            std::vector<bool> placed(n, false);
            std::function<void(int)> place_block = [&](int v) {
                if (placed[v]) {
                    return;
                }
                placed[v] = true;
                x[v] = 0;
                int w = v;
                do {
                    if (pos[w] > 0) {
                        int u = L[layer_of[w]][pos[w] - 1];
                        int ru = root[u];
                        place_block(ru);
                        if (sink[v] == v) {
                            sink[v] = sink[ru];
                        }
                        if (sink[v] != sink[ru]) {
                            shift[sink[ru]] = std::min(shift[sink[ru]], x[v] - x[ru] - sep(u, w));
                        } else {
                            x[v] = std::max(x[v], x[ru] + sep(u, w));
                        }
                    }
                    w = align[w];
                } while (w != v);
            };
            for (const auto& layer : L) {
                for (int v : layer) {
                    if (root[v] == v) {
                        place_block(v);
                    }
                }
            }
            std::vector<double> out(n, 0);
            for (const auto& layer : L) {
                for (int v : layer) {
                    out[v] = x[root[v]];
                    double s = shift[sink[root[v]]];
                    if (s < kInf) {
                        out[v] += s;
                    }
                }
            }
            if (!from_left) {
                for (auto& value : out) {
                    value = -value;
                }
            }
            return out;
        }

        /// Step 5: finds each node's middle across the flow (`x_`) by Brandes and Köpf's method
        /// (2001). Four passes each align nodes with their median neighbours from one corner of the
        /// drawing, and a node gets the average of the two middle results. Then neighbours that
        /// came too close are pushed apart, long edges are straightened, and everything moves so
        /// that the leftmost side is at 0.
        void place_across()
        {
            // Type 1 conflicts: a segment between two dummies wins over a segment it crosses.
            std::set<std::pair<int, int>> marked;
            auto idx = index_in_layer();
            auto inner = [&](int u, int v) {
                return pnodes_[u].real < 0 && pnodes_[v].real < 0 && !pnodes_[u].label
                    && !pnodes_[v].label;
            };
            for (std::size_t i = 0; i + 1 < layers_.size(); ++i) {
                std::vector<std::pair<int, int>> segs, inner_segs;
                for (int u : layers_[i]) {
                    for (int v : down_[u]) {
                        (inner(u, v) ? inner_segs : segs).push_back({ u, v });
                    }
                }
                for (const auto& [a, b] : segs) {
                    for (const auto& [c, d] : inner_segs) {
                        if ((idx[a] < idx[c] && idx[b] > idx[d])
                            || (idx[a] > idx[c] && idx[b] < idx[d])) {
                            marked.insert({ std::min(a, b), std::max(a, b) });
                        }
                    }
                }
            }
            std::vector<std::vector<double>> runs;
            for (bool downward : { true, false }) {
                for (bool from_left : { true, false }) {
                    runs.push_back(bk_pass(downward, from_left, marked));
                }
            }
            // Align the four results to the narrowest one, then take the average of the two
            // medians.
            auto extent = [&](const std::vector<double>& xs) {
                double lo = kInf, hi = -kInf;
                for (const auto& layer : layers_) {
                    for (int v : layer) {
                        lo = std::min(lo, xs[v] - pnodes_[v].w / 2);
                        hi = std::max(hi, xs[v] + pnodes_[v].w / 2);
                    }
                }
                return std::pair { lo, hi };
            };
            std::size_t narrowest = 0;
            double best_width = kInf;
            for (std::size_t k = 0; k < runs.size(); ++k) {
                auto [lo, hi] = extent(runs[k]);
                if (hi - lo < best_width) {
                    best_width = hi - lo;
                    narrowest = k;
                }
            }
            auto [ref_lo, ref_hi] = extent(runs[narrowest]);
            for (std::size_t k = 0; k < runs.size(); ++k) {
                auto [lo, hi] = extent(runs[k]);
                double delta
                    = k % 2 == 0 ? ref_lo - lo : ref_hi - hi; // even runs compact from the left
                for (auto& value : runs[k]) {
                    value += delta;
                }
            }
            x_.assign(pnodes_.size(), 0);
            for (const auto& layer : layers_) {
                for (int v : layer) {
                    std::array<double, 4> xs { runs[0][v], runs[1][v], runs[2][v], runs[3][v] };
                    std::sort(xs.begin(), xs.end());
                    x_[v] = (xs[1] + xs[2]) / 2;
                }
            }
            // Averaging can bring neighbours closer than they may be; push them apart again.
            for (const auto& layer : layers_) {
                for (std::size_t k = 1; k < layer.size(); ++k) {
                    x_[layer[k]]
                        = std::max(x_[layer[k]], x_[layer[k - 1]] + sep(layer[k - 1], layer[k]));
                }
            }
            straighten_chains();
            double lo = kInf;
            for (const auto& layer : layers_) {
                for (int v : layer) {
                    lo = std::min(lo, x_[v] - pnodes_[v].w / 2);
                }
            }
            if (std::isfinite(lo)) {
                for (auto& x : x_) {
                    x -= lo;
                }
            }
        }

        /// How much closer than `sep` two neighbours may come in room_for and the moves that use
        /// it.
        static constexpr double kRoomSlack = 1e-6;

        /// Whether node `v` can sit at `c` across the flow without coming closer to its neighbours
        /// in its layer than they may be, so nothing changes order. `slot` is index_in_layer().
        [[nodiscard]] bool room_for(int v, double c, const std::vector<int>& slot) const
        {
            const auto& layer = layers_[pnodes_[v].layer];
            const int k = slot[v];
            if (k > 0 && x_[layer[k - 1]] + sep(layer[k - 1], v) > c + kRoomSlack) {
                return false;
            }
            return k + 1 >= static_cast<int>(layer.size())
                || c <= x_[layer[k + 1]] - sep(v, layer[k + 1]) + kRoomSlack;
        }

        /// Puts the dummies of each long edge in one column wherever their neighbours leave room,
        /// so long edges run straight instead of stepping sideways at every layer.
        void straighten_chains()
        {
            const std::vector<int> slot = index_in_layer();
            for (std::size_t ei = 0; ei < chains_.size(); ++ei) {
                const auto& chain = chains_[ei];
                if (chain.size() < 3 || !edges_[ei].local) {
                    continue;
                }
                std::vector<int> dummies(chain.begin() + 1, chain.end() - 1);
                std::vector<double> candidates;
                for (int d : dummies) {
                    candidates.push_back(x_[d]);
                }
                candidates.push_back(x_[chain.front()]);
                candidates.push_back(x_[chain.back()]);
                auto cost = [&](double c) {
                    double sum = 0;
                    for (int d : dummies) {
                        sum += std::fabs(x_[d] - c);
                    }
                    return sum;
                };
                std::stable_sort(candidates.begin(), candidates.end(),
                    [&](double a, double b) { return cost(a) < cost(b); });
                for (double c : candidates) {
                    if (std::all_of(dummies.begin(), dummies.end(),
                            [&](int d) { return room_for(d, c, slot); })) {
                        for (int d : dummies) {
                            x_[d] = c;
                        }
                        break;
                    }
                }
            }
        }

        /// Lanes across the flow: the nodes of each lane are moved, together, into a band of their
        /// own, the lanes side by side in the order of their ids and the nodes in no lane after
        /// them. Within a band the nodes keep their order and their places relative to each other,
        /// with wide gaps closed up, so nothing in a layer changes order and nothing overlaps. A
        /// dummy (a long edge's bend, or its label) goes with its edge's source.
        void band_lanes()
        {
            if (std::none_of(
                    lanes_.across.begin(), lanes_.across.end(), [](int l) { return l >= 0; })) {
                return;
            }
            constexpr int kUnset = -2;
            std::vector<int> band(pnodes_.size(), kUnset);
            for (std::size_t v = 0; v < pnodes_.size(); ++v) {
                if (pnodes_[v].real >= 0) {
                    band[v] = lanes_.across[pnodes_[v].real];
                }
            }
            for (const auto& seg : segs_) {
                const int lane = lanes_.across[edges_[seg.edge].s];
                for (int v : { seg.upper, seg.lower }) {
                    if (band[v] == kUnset) {
                        band[v] = lane;
                    }
                }
            }
            std::vector<int> visible; // ghosts were dropped from the layers
            for (const auto& layer : layers_) {
                visible.insert(visible.end(), layer.begin(), layer.end());
            }
            std::set<int> ids;
            bool outside = false;
            for (int v : visible) {
                if (band[v] == kUnset) {
                    band[v] = -1;
                }
                if (band[v] >= 0) {
                    ids.insert(band[v]);
                } else {
                    outside = true;
                }
            }
            std::vector<int> order(ids.begin(), ids.end());
            if (outside) {
                order.push_back(-1);
            }
            // A grid's rows have their names at the start of every band.
            double cursor = rows_ > 0 && row_has_lane() ? kLaneHeader : 0;
            std::map<int, std::vector<int>> by_band; // in visible order
            for (int v : visible) {
                by_band[band[v]].push_back(v);
            }
            for (std::size_t bi = 0; bi < order.size(); ++bi) {
                const int b = order[bi];
                std::vector<int>& items = by_band[b];
                std::stable_sort(items.begin(), items.end(), [&](int a, int c) {
                    return x_[a] - pnodes_[a].w / 2 < x_[c] - pnodes_[c].w / 2;
                });
                const double start = cursor;
                if (b < 0 && bi > 0) {
                    cursor += sp_.node; // nodes in no lane keep clear of the last lane
                }
                double next
                    = b >= 0 ? cursor + kLanePad : cursor; // where the next run of nodes starts
                double shift = 0, reach = -kInf, end = next;
                for (int v : items) {
                    const double left = x_[v] - pnodes_[v].w / 2;
                    const double right = x_[v] + pnodes_[v].w / 2;
                    // A node clear of everything before it starts a new run, closed up to the last
                    // one.
                    if (left >= reach) {
                        shift = next - left;
                    }
                    reach = std::max(reach, right);
                    x_[v] += shift;
                    end = std::max(end, right + shift);
                    next = end + sp_.node;
                }
                if (b >= 0) {
                    end += kLanePad;
                    bands_.push_back({ b, start, end });
                }
                cursor = end;
            }
            for (auto& layer : layers_) {
                std::stable_sort(
                    layer.begin(), layer.end(), [&](int a, int c) { return x_[a] < x_[c]; });
            }
        }

        /// Whether some node of this level is in a lane along the flow.
        [[nodiscard]] bool row_has_lane() const
        {
            return std::any_of(
                lanes_.along.begin(), lanes_.along.end(), [](int l) { return l >= 0; });
        }

        /// Where each segment leaves its upper node (`ax`) and enters its lower one (`bx`), across
        /// the flow, with each node's segments leaving it downwards (`out`) and coming in from
        /// above (`in`).
        struct Attach {
            std::vector<double> ax, bx;
            std::vector<std::vector<std::size_t>> out, in;
        };

        /// The width of the gap between attach points on a real node's side with `n` of them, and
        /// how far the outer ones keep from its corners.
        [[nodiscard]] std::pair<double, double> attach_gap(const PNode& p, std::size_t n) const
        {
            const double w = attach_width(p);
            const double d = std::min(sp_.edge_edge, w / (static_cast<double>(n) + 1));
            return { d, std::min(d, w / 2) };
        }

        /// Spreads the attach points of node `v`'s segments below it (`downward`) or above it over
        /// its side, ordered by where their other ends are, so they do not cross at the node; each
        /// aims at its other end (so aligned edges run straight), at least the gap apart. A dummy's
        /// are its x.
        void spread(int v, bool downward, Attach& a) const
        {
            auto& list = downward ? a.out[v] : a.in[v];
            auto& at = downward ? a.ax : a.bx;
            if (list.empty()) {
                return;
            }
            const auto& p = pnodes_[v];
            if (p.real < 0) {
                for (std::size_t k : list) {
                    at[k] = x_[v];
                }
                return;
            }
            auto other = [&](std::size_t k) { return downward ? segs_[k].lower : segs_[k].upper; };
            std::stable_sort(list.begin(), list.end(),
                [&](std::size_t l, std::size_t r) { return x_[other(l)] < x_[other(r)]; });
            const double w = attach_width(p);
            const double left = x_[v] - w / 2, right = x_[v] + w / 2;
            const auto [d, inset] = attach_gap(p, list.size());
            if (list.size() == 1) {
                at[list[0]] = std::clamp(x_[other(list[0])], left + inset, right - inset);
                if (std::fabs(at[list[0]] - x_[other(list[0])]) > 0.5) {
                    at[list[0]] = x_[v];
                }
                return;
            }
            std::vector<double> xs;
            xs.reserve(list.size());
            for (std::size_t k : list) {
                xs.push_back(std::clamp(x_[other(k)], left + inset, right - inset));
            }
            for (std::size_t i = 1; i < xs.size(); ++i) {
                xs[i] = std::max(xs[i], xs[i - 1] + d);
            }
            if (xs.back() > right - inset) {
                xs.back() = right - inset;
            }
            for (std::size_t i = xs.size() - 1; i-- > 0;) {
                xs[i] = std::min(xs[i], xs[i + 1] - d);
            }
            for (std::size_t i = 0; i < list.size(); ++i) {
                at[list[i]] = xs[i];
            }
        }

        /// A bent segment whose other end lies within its upper (`downward`) or lower node's side
        /// runs straight if its attach point there can slide in line without passing or crowding
        /// the node's other attach points.
        [[nodiscard]] bool try_slide(std::size_t k, bool downward, Attach& a) const
        {
            const int v = downward ? segs_[k].upper : segs_[k].lower;
            const auto& p = pnodes_[v];
            if (p.real < 0) {
                return false;
            }
            const auto& list = downward ? a.out[v] : a.in[v];
            auto& at = downward ? a.ax : a.bx;
            const double target = downward ? a.bx[k] : a.ax[k];
            const double w = attach_width(p);
            const auto [d, inset] = attach_gap(p, list.size());
            if (target < x_[v] - w / 2 + inset || target > x_[v] + w / 2 - inset) {
                return false;
            }
            for (std::size_t other : list) {
                if (other == k) {
                    continue;
                }
                bool was_left = at[other] < at[k];
                if (was_left ? at[other] > target - d : at[other] < target + d) {
                    return false;
                }
            }
            at[k] = target;
            return true;
        }

        /// Makes the bent segment `k` straight by moving its upper end over its lower one, or else
        /// its lower end under its upper one, where the lines beside it leave room.
        void slide(std::size_t k, Attach& a) const
        {
            if (std::fabs(a.ax[k] - a.bx[k]) > 0.5 && !try_slide(k, true, a)) {
                (void)try_slide(k, false, a);
            }
        }

        /// Every segment's attach points.
        [[nodiscard]] Attach attach_points() const
        {
            Attach a { std::vector<double>(segs_.size()), std::vector<double>(segs_.size()),
                std::vector<std::vector<std::size_t>>(pnodes_.size()),
                std::vector<std::vector<std::size_t>>(pnodes_.size()) };
            for (std::size_t k = 0; k < segs_.size(); ++k) {
                a.out[segs_[k].upper].push_back(k);
                a.in[segs_[k].lower].push_back(k);
            }
            for (std::size_t v = 0; v < pnodes_.size(); ++v) {
                spread(static_cast<int>(v), true, a);
                spread(static_cast<int>(v), false, a);
            }
            for (std::size_t k = 0; k < segs_.size(); ++k) {
                slide(k, a);
            }
            return a;
        }

        /// How often segments `k` and `j` of one channel cross when routed there: a straight one
        /// crosses a bent one whose run across the flow passes it; two bent ones cross as often as
        /// the better of their two track orders makes them (see place_along_and_route). An estimate
        /// for comparing two placements: pairs whose ends come in opposite orders cross whatever
        /// happens, and since no move changes an order they add the same before and after.
        [[nodiscard]] int channel_crossings(std::size_t k, std::size_t j, const Attach& a) const
        {
            auto inside
                = [](double x, double lo, double hi) { return x > lo + 0.5 && x < hi - 0.5; };
            const double klo = std::min(a.ax[k], a.bx[k]), khi = std::max(a.ax[k], a.bx[k]);
            const double jlo = std::min(a.ax[j], a.bx[j]), jhi = std::max(a.ax[j], a.bx[j]);
            const bool k_bent = khi - klo > 0.5, j_bent = jhi - jlo > 0.5;
            if (!k_bent && !j_bent) {
                return 0;
            }
            if (!k_bent) {
                return inside(a.ax[k], jlo, jhi) ? 1 : 0;
            }
            if (!j_bent) {
                return inside(a.ax[j], klo, khi) ? 1 : 0;
            }
            const int k_above
                = (inside(a.ax[j], klo, khi) ? 1 : 0) + (inside(a.bx[k], jlo, jhi) ? 1 : 0);
            const int j_above
                = (inside(a.ax[k], jlo, jhi) ? 1 : 0) + (inside(a.bx[j], klo, khi) ? 1 : 0);
            return std::min(k_above, j_above);
        }

        /// Moves things across the flow, within the room their neighbours leave, where that makes
        /// bent segments straight: first the bend points (and the label) of each edge that spans
        /// layers, as one column where the edge leaves or enters its ends; then each real node, in
        /// line with one of its bent segments. A move stays when it takes bent segments away
        /// without lengthening the runs across the flow or adding crossings in the channels; the
        /// attach points of the nodes it touches are worked out again. Nothing changes order in a
        /// layer, and nothing moves out of the drawing's current width. Lanes across the flow are
        /// left as they are, and so are nodes that hints place (`hinted`).
        void straighten_segments(Attach& a)
        {
            if (lanes_.any() || segs_.empty()) {
                return;
            }
            const std::vector<int> slot = index_in_layer();
            // The drawing's width, with the loops beside nodes (place_along_and_route draws each 20
            // to the right of its node, its label 4 beyond).
            double lo = kInf, hi = -kInf;
            for (const auto& layer : layers_) {
                for (int v : layer) {
                    lo = std::min(lo, x_[v] - pnodes_[v].w / 2);
                    hi = std::max(hi, x_[v] + pnodes_[v].w / 2);
                }
            }
            for (const auto& e : edges_) {
                if (e.id >= 0 && e.local && e.s == e.t) {
                    const int v = e.s; // build_proper_graph puts the real nodes first, in order
                    hi = std::max(
                        hi, x_[v] + pnodes_[v].w / 2 + 24 + (e.label ? e.label->width : 0));
                }
            }
            auto fits = [&](int v, double c) {
                const double half = pnodes_[v].w / 2;
                return c - half >= lo - kRoomSlack && c + half <= hi + kRoomSlack
                    && room_for(v, c, slot);
            };
            // Each chain's first and last segment: build_proper_graph adds an edge's segments
            // together, in chain order, and drop_ghosts keeps that order.
            constexpr std::size_t kNone = std::numeric_limits<std::size_t>::max();
            constexpr std::size_t kMaxTouched = 64;
            std::vector<std::size_t> first(edges_.size(), kNone), last(edges_.size(), kNone);
            for (std::size_t k = 0; k < segs_.size(); ++k) {
                const auto e = static_cast<std::size_t>(segs_[k].edge);
                if (first[e] == kNone) {
                    first[e] = k;
                }
                last[e] = k;
            }
            std::vector<std::vector<std::size_t>> channel(layers_.size());
            for (std::size_t k = 0; k < segs_.size(); ++k) {
                channel[static_cast<std::size_t>(pnodes_[segs_[k].upper].layer)].push_back(k);
            }
            std::vector<int> nodes;
            std::vector<std::size_t> touched, changed;
            std::vector<std::pair<double, double>> saved_at;
            std::vector<double> saved_x;
            std::vector<char> mark(pnodes_.size(), 0), is_changed(segs_.size(), 0);
            // Crossings in the channels between a changed segment and any other; pairs of unchanged
            // segments add the same before and after a move, so they are left out.
            auto crossings = [&] {
                int n = 0;
                for (std::size_t k : changed) {
                    for (std::size_t j :
                        channel[static_cast<std::size_t>(pnodes_[segs_[k].upper].layer)]) {
                        if (j != k && !(is_changed[j] && j < k)) {
                            n += channel_crossings(k, j, a);
                        }
                    }
                }
                return n;
            };
            // Moves `moved` to `c` and works out the attach points of every node they touch again;
            // keeps the move if it is better, and otherwise puts everything back.
            auto try_move = [&](std::span<const int> moved, double c) {
                nodes.clear();
                auto add = [&](int v) {
                    if (!mark[v]) {
                        mark[v] = 1;
                        nodes.push_back(v);
                    }
                };
                for (int v : moved) {
                    // Checked before adding its neighbours, so that a hub's own trials stay cheap
                    // too.
                    if (a.out[v].size() + a.in[v].size() > kMaxTouched) {
                        for (int u : nodes) {
                            mark[u] = 0;
                        }
                        return false;
                    }
                    add(v);
                    for (std::size_t k : a.out[v]) {
                        add(segs_[k].lower);
                    }
                    for (std::size_t k : a.in[v]) {
                        add(segs_[k].upper);
                    }
                }
                touched.clear();
                for (int v : nodes) {
                    mark[v] = 0;
                }
                // A move next to a node with very many lines would spread them all again, for every
                // one of its neighbours; leaving those alone keeps each trial small and the pass
                // linear in the number of segments.
                for (int v : nodes) {
                    if (a.out[v].size() + a.in[v].size() > kMaxTouched) {
                        return false;
                    }
                }
                for (int v : nodes) {
                    touched.insert(touched.end(), a.out[v].begin(), a.out[v].end());
                    touched.insert(touched.end(), a.in[v].begin(), a.in[v].end());
                }
                std::sort(touched.begin(), touched.end());
                touched.erase(std::unique(touched.begin(), touched.end()), touched.end());
                auto bends = [&] {
                    std::pair<int, double> sc { 0,
                        0.0 }; // bent segments, and their runs across the flow
                    for (std::size_t k : touched) {
                        const double dx = std::fabs(a.ax[k] - a.bx[k]);
                        if (dx > 0.5) {
                            ++sc.first;
                            sc.second += dx;
                        }
                    }
                    return sc;
                };
                const auto before = bends();
                saved_at.clear();
                for (std::size_t k : touched) {
                    saved_at.emplace_back(a.ax[k], a.bx[k]);
                }
                saved_x.clear();
                for (int v : moved) {
                    saved_x.push_back(x_[v]);
                    x_[v] = c;
                }
                for (int v : nodes) {
                    spread(v, true, a);
                    spread(v, false, a);
                }
                for (std::size_t k : touched) {
                    slide(k, a);
                }
                const auto after = bends();
                bool keep = after.first < before.first && after.second <= before.second + 0.5;
                if (keep) {
                    changed.clear();
                    for (std::size_t i = 0; i < touched.size(); ++i) {
                        if (std::pair { a.ax[touched[i]], a.bx[touched[i]] } != saved_at[i]) {
                            changed.push_back(touched[i]);
                            is_changed[touched[i]] = 1;
                        }
                    }
                    const int crossings_after = crossings();
                    for (std::size_t i = 0; i < touched.size(); ++i) {
                        std::swap(a.ax[touched[i]], saved_at[i].first);
                        std::swap(a.bx[touched[i]], saved_at[i].second);
                    }
                    keep = crossings_after <= crossings();
                    for (std::size_t i = 0; i < touched.size(); ++i) {
                        std::swap(a.ax[touched[i]], saved_at[i].first);
                        std::swap(a.bx[touched[i]], saved_at[i].second);
                    }
                    for (std::size_t k : changed) {
                        is_changed[k] = 0;
                    }
                }
                if (keep) {
                    return true;
                }
                for (std::size_t i = 0; i < moved.size(); ++i) {
                    x_[moved[i]] = saved_x[i];
                }
                for (std::size_t i = 0; i < touched.size(); ++i) {
                    std::tie(a.ax[touched[i]], a.bx[touched[i]]) = saved_at[i];
                }
                return false;
            };
            auto straight = [&](std::size_t k) { return std::fabs(a.ax[k] - a.bx[k]) <= 0.5; };
            for (std::size_t ei = 0; ei < chains_.size(); ++ei) {
                const auto& chain = chains_[ei];
                if (chain.size() < 3 || !edges_[ei].local || first[ei] == kNone
                    || (straight(first[ei]) && straight(last[ei]))) {
                    continue;
                }
                const std::span<const int> inner(chain.begin() + 1, chain.end() - 1);
                for (double c : { a.ax[first[ei]], a.bx[last[ei]] }) {
                    if (std::all_of(inner.begin(), inner.end(),
                            [&](int d) { return std::fabs(x_[d] - c) <= 0.5; })) {
                        continue;
                    }
                    if (std::all_of(inner.begin(), inner.end(), [&](int d) { return fits(d, c); })
                        && try_move(inner, c)) {
                        break;
                    }
                }
            }
            // Lines that end in this level and are routed after it go round its nodes as they end
            // up, so a level with any keeps its real nodes where they are: a moved node could send
            // such a line a longer way. (A line routed later between two other containers can still
            // pass by.)
            if (std::any_of(
                    nodes_.begin(), nodes_.end(), [](const FNode& f) { return f.elsewhere; })) {
                return;
            }
            std::vector<double> targets;
            for (const auto& layer : layers_) {
                for (int v : layer) {
                    if (pnodes_[v].real < 0
                        || nodes_[static_cast<std::size_t>(pnodes_[v].real)].hinted) {
                        continue;
                    }
                    targets.clear();
                    for (std::size_t k : a.out[v]) {
                        if (!straight(k)) {
                            targets.push_back(x_[v] + a.bx[k] - a.ax[k]);
                        }
                    }
                    for (std::size_t k : a.in[v]) {
                        if (!straight(k)) {
                            targets.push_back(x_[v] + a.ax[k] - a.bx[k]);
                        }
                    }
                    for (std::size_t i = 0; i < targets.size(); ++i) {
                        const double c = targets[i];
                        if (std::find(targets.begin(),
                                targets.begin() + static_cast<std::ptrdiff_t>(i), c)
                            != targets.begin() + static_cast<std::ptrdiff_t>(i)) {
                            continue;
                        }
                        if (fits(v, c) && try_move(std::span<const int>(&v, 1), c)) {
                            break;
                        }
                    }
                }
            }
        }

        /// Steps 6 and 7: moves bend points and nodes in line with their lines where there is room
        /// (straighten_segments), places the layers along the flow, and routes the lines in the
        /// channels between them. Of two bent segments of a channel that overlap, the one that
        /// crosses fewer of the other's pieces gets the track above, and a channel is as wide as
        /// its tracks need. Fills in the boxes, `across`, the routes (loops included) with their
        /// labels, and the size.
        void place_along_and_route(FResult& out)
        {
            const std::size_t L = layers_.size();
            std::vector<double> thickness(L, 0);
            for (std::size_t i = 0; i < L; ++i) {
                for (int v : layers_[i]) {
                    thickness[i] = std::max(thickness[i], pnodes_[v].h);
                }
            }

            out.across.assign(x_.begin(), x_.begin() + static_cast<std::ptrdiff_t>(nodes_.size()));
            Attach attach = attach_points();
            straighten_segments(attach);
            const std::vector<double>& ax = attach.ax;
            const std::vector<double>& bx = attach.bx;

            // Tracks per channel. Where two bent segments overlap, the one whose horizontal run
            // crosses fewer of the other's vertical pieces goes above; tracks then follow that
            // order, and segments that do not overlap share a track.
            std::vector<int> track(segs_.size(), -1);
            std::vector<int> tracks_in(L, 0);
            for (std::size_t i = 0; i + 1 < L; ++i) {
                std::vector<std::size_t> bent;
                for (std::size_t k = 0; k < segs_.size(); ++k) {
                    if (pnodes_[segs_[k].upper].layer == static_cast<int>(i)
                        && std::fabs(ax[k] - bx[k]) > 0.5) {
                        bent.push_back(k);
                    }
                }
                const std::size_t m = bent.size();
                if (m == 0) {
                    continue;
                }
                auto lo = [&](std::size_t k) { return std::min(ax[k], bx[k]); };
                auto hi = [&](std::size_t k) { return std::max(ax[k], bx[k]); };
                auto inside
                    = [](double x, double a, double b) { return x > a + 0.5 && x < b - 0.5; };
                auto overlap = [&](std::size_t a, std::size_t b) {
                    return lo(a) < hi(b) + sp_.edge_edge && lo(b) < hi(a) + sp_.edge_edge;
                };
                // prefer[p] holds q when q should go below p.
                std::vector<std::vector<int>> prefer(m);
                std::vector<int> indegree(m, 0);
                for (std::size_t p = 0; p < m; ++p) {
                    for (std::size_t q = p + 1; q < m; ++q) {
                        std::size_t a = bent[p], b = bent[q];
                        if (!overlap(a, b)) {
                            continue;
                        }
                        int a_above = (inside(ax[b], lo(a), hi(a)) ? 1 : 0)
                            + (inside(bx[a], lo(b), hi(b)) ? 1 : 0);
                        int b_above = (inside(ax[a], lo(b), hi(b)) ? 1 : 0)
                            + (inside(bx[b], lo(a), hi(a)) ? 1 : 0);
                        // Ties: the segment that turns earlier (further left when going right) goes
                        // above.
                        bool p_first = a_above < b_above || (a_above == b_above && lo(a) <= lo(b));
                        if (p_first) {
                            prefer[p].push_back(static_cast<int>(q));
                        } else {
                            prefer[q].push_back(static_cast<int>(p));
                        }
                    }
                }
                for (std::size_t p = 0; p < m; ++p) {
                    for (int q : prefer[p]) {
                        ++indegree[q];
                    }
                }
                // Topological order; on a cycle take the waiting segment with the fewest
                // predecessors left.
                std::vector<std::size_t> order;
                std::vector<bool> done(m, false);
                while (order.size() < m) {
                    std::size_t pick = m;
                    for (std::size_t p = 0; p < m; ++p) {
                        if (!done[p] && (pick == m || indegree[p] < indegree[pick])) {
                            pick = p;
                        }
                    }
                    done[pick] = true;
                    order.push_back(pick);
                    for (int q : prefer[pick]) {
                        --indegree[q];
                    }
                }
                int used = 0;
                for (std::size_t oi = 0; oi < m; ++oi) {
                    std::size_t k = bent[order[oi]];
                    int t = 0;
                    for (std::size_t oj = 0; oj < oi; ++oj) {
                        std::size_t other = bent[order[oj]];
                        if (overlap(k, other)) {
                            t = std::max(t, track[other] + 1);
                        }
                    }
                    track[k] = t;
                    used = std::max(used, t + 1);
                }
                tracks_in[i] = used;
            }

            std::vector<double> top(L, 0);
            for (std::size_t i = 1; i < L; ++i) {
                int k = tracks_in[i - 1];
                double channel = k > 0
                    ? std::max(sp_.layer, 2 * sp_.edge_node_layer + (k - 1) * sp_.edge_edge)
                    : sp_.layer;
                top[i] = top[i - 1] + thickness[i - 1] + channel;
            }
            auto node_top = [&](int v) {
                return top[pnodes_[v].layer] + (thickness[pnodes_[v].layer] - pnodes_[v].h) / 2;
            };

            double width = 0, height = L ? top[L - 1] + thickness[L - 1] : 0;
            for (std::size_t v = 0; v < pnodes_.size(); ++v) {
                const auto& p = pnodes_[v];
                if (p.ghost) {
                    continue;
                }
                width = std::max(width, x_[v] + p.w / 2);
                if (p.real >= 0) {
                    out.boxes[p.real]
                        = Box { x_[v] - p.w / 2, node_top(static_cast<int>(v)), p.w, p.h };
                }
            }

            // Segment points, then whole routes along each chain.
            std::vector<std::vector<Point>> seg_points(segs_.size());
            for (std::size_t k = 0; k < segs_.size(); ++k) {
                int u = segs_[k].upper, w = segs_[k].lower;
                double ya = node_top(u) + pnodes_[u].h;
                double yb = node_top(w);
                if (track[k] < 0) {
                    seg_points[k] = { { ax[k], ya }, { bx[k], yb } };
                } else {
                    std::size_t i = static_cast<std::size_t>(pnodes_[u].layer);
                    double ty
                        = top[i] + thickness[i] + sp_.edge_node_layer + track[k] * sp_.edge_edge;
                    seg_points[k] = { { ax[k], ya }, { ax[k], ty }, { bx[k], ty }, { bx[k], yb } };
                }
            }
            std::map<std::pair<int, int>, std::size_t> seg_of;
            for (std::size_t k = 0; k < segs_.size(); ++k) {
                seg_of[{ segs_[k].upper, segs_[k].lower }] = k;
            }
            for (std::size_t ei = 0; ei < edges_.size(); ++ei) {
                const auto& e = edges_[ei];
                if (e.id < 0 || !e.local) {
                    continue;
                }
                FResult::Route route { e.id, { }, std::nullopt };
                if (e.s == e.t) {
                    const Box& b = out.boxes[e.s];
                    double q = b.height / 4, cy = b.y + b.height / 2, x = b.x + b.width;
                    route.points
                        = { { x, cy - q }, { x + 20, cy - q }, { x + 20, cy + q }, { x, cy + q } };
                    width = std::max(width, x + 20);
                    if (e.label) {
                        route.label = Box { x + 24, cy - e.label->height / 2, e.label->width,
                            e.label->height };
                    }
                    if (route.label) {
                        width = std::max(width, route.label->x + route.label->width);
                    }
                    out.routes.push_back(std::move(route));
                    continue;
                }
                const auto& chain = chains_[ei];
                std::vector<Point> pts;
                for (std::size_t k = 1; k < chain.size(); ++k) {
                    const auto& sp = seg_points[seg_of.at({ chain[k - 1], chain[k] })];
                    pts.insert(pts.end(), sp.begin(), sp.end());
                    int mid = chain[k];
                    if (k + 1 < chain.size() && pnodes_[mid].label) {
                        route.label = Box { x_[mid] - pnodes_[mid].w / 2, node_top(mid),
                            pnodes_[mid].w, pnodes_[mid].h };
                    }
                }
                pts = simplify(pts);
                if (reversed(e)) {
                    std::reverse(pts.begin(), pts.end());
                }
                route.points = std::move(pts);
                out.routes.push_back(std::move(route));
            }
            out.size = { width, height };
        }

        /// The lanes' boxes, around their members' bands: a lane across the flow runs the whole
        /// length of the lanes along it, with its name at the top; a row runs the whole width of
        /// the lanes, with its name at its start. Then everything moves so that the lanes start at
        /// the origin.
        void finish_lanes(FResult& out)
        {
            if (!lanes_.any()) {
                return;
            }
            const int n = static_cast<int>(nodes_.size());
            double top = kInf, bottom = -kInf, left = kInf, right = -kInf;
            for (int v = 0; v < n; ++v) {
                const Box& b = out.boxes[v];
                top = std::min(top, b.y);
                bottom = std::max(bottom, b.y + b.height);
                left = std::min(left, b.x);
                right = std::max(right, b.x + b.width);
            }
            // Rows: the layers of each, from halfway to the row before to halfway to the row after.
            std::vector<std::pair<int, std::pair<double, double>>> rows; // lane id, along range
            if (row_has_lane()) {
                std::map<int, std::pair<double, double>>
                    extent; // row index → top, bottom of its nodes
                for (int v = 0; v < n; ++v) {
                    if (lanes_.along[v] < 0) {
                        continue;
                    }
                    const Box& b = out.boxes[v];
                    auto [it, fresh] = extent.try_emplace(row_[v], b.y, b.y + b.height);
                    if (!fresh) {
                        it->second = { std::min(it->second.first, b.y),
                            std::max(it->second.second, b.y + b.height) };
                    }
                }
                std::map<int, int> lane_of_row;
                for (int v = 0; v < n; ++v) {
                    if (lanes_.along[v] >= 0) {
                        lane_of_row[row_[v]] = lanes_.along[v];
                    }
                }
                std::vector<std::pair<int, std::pair<double, double>>> spans(
                    extent.begin(), extent.end());
                for (std::size_t i = 0; i < spans.size(); ++i) {
                    const double from = i == 0
                        ? spans[i].second.first - kLanePad
                        : (spans[i - 1].second.second + spans[i].second.first) / 2;
                    const double to = i + 1 == spans.size()
                        ? spans[i].second.second + kLanePad
                        : (spans[i].second.second + spans[i + 1].second.first) / 2;
                    rows.push_back({ lane_of_row[spans[i].first], { from, to } });
                }
            }
            // A column runs the length of the picture: its members outside every row sit after
            // them.
            const double along_from = rows.empty()
                ? top - kLanePad
                : std::min(rows.front().second.first, top - kLanePad);
            const double along_to = rows.empty()
                ? bottom + kLanePad
                : std::max(rows.back().second.second, bottom + kLanePad);
            std::vector<std::pair<int, Box>> boxes;
            for (const auto& [lane, from, to] : bands_) {
                const double y = lanes_.header_at_end ? along_from : along_from - kLaneHeader;
                boxes.push_back(
                    { lane, Box { from, y, to - from, along_to - along_from + kLaneHeader } });
            }
            if (!rows.empty()) {
                const double from = bands_.empty() ? left - kLanePad - kLaneHeader : 0;
                // A row runs the width of the picture: its members outside every column sit after
                // them.
                const double to = bands_.empty()
                    ? right + kLanePad
                    : std::max(std::get<2>(bands_.back()), right + kLanePad);
                for (const auto& [lane, range] : rows) {
                    boxes.push_back(
                        { lane, Box { from, range.first, to - from, range.second - range.first } });
                }
            }
            double dx = 0, dy = 0;
            for (const auto& [_, b] : boxes) {
                dx = std::max(dx, -b.x);
                dy = std::max(dy, -b.y);
            }
            auto move = [&](Box& b) {
                b.x += dx;
                b.y += dy;
            };
            for (auto& b : out.boxes) {
                move(b);
            }
            for (auto& route : out.routes) {
                for (auto& p : route.points) {
                    p = { p.x + dx, p.y + dy };
                }
                if (route.label) {
                    move(*route.label);
                }
            }
            out.size.width += dx;
            out.size.height += dy;
            for (auto& [_, b] : boxes) {
                move(b);
                out.size.width = std::max(out.size.width, b.x + b.width);
                out.size.height = std::max(out.size.height, b.y + b.height);
            }
            out.lanes = std::move(boxes);
        }

        std::vector<FNode> nodes_;
        std::vector<FEdge> edges_;
        std::vector<std::pair<int, int>> before_;
        Spacing sp_;
        std::vector<int> pos_, rank_;
        std::vector<int> layer_class_; ///< set_same_layer: each node's class, empty when none share
        /// set_flow_ends: per node, -1 for the first layer, 1 for the last, 0 for either; empty for
        /// none.
        std::vector<int> end_;
        std::vector<PNode> pnodes_;
        std::vector<Seg> segs_;
        std::vector<std::vector<int>> chains_;
        std::vector<std::vector<int>> layers_;
        std::vector<std::vector<int>> up_, down_;
        /// Per entry of up_ and down_, where the segment meets the node and the neighbour across
        /// their slots (Seg::upper_port and lower_port).
        std::vector<std::vector<std::pair<int, int>>> up_ports_, down_ports_;
        /// The crossings no order removes (count_fixed_crossings), which total_crossings leaves
        /// out.
        long fixed_crossings_ = 0;
        /// How many places across a node's slot the ports' orders take: odd, above twice the
        /// largest order either way; 1 when no line ends at a port off the middle.
        int port_span_ = 1;
        std::vector<std::pair<int, int>> order_pairs_;
        /// What crossings_between works in, kept from one count to the next.
        mutable std::vector<std::pair<int, int>> segments_;
        mutable std::vector<int> lower_, merged_;
        std::vector<double> x_;
        LevelLanes lanes_;
        /// Each node's row (its lane along the flow, by order; nodes in none after the rows), and
        /// how many rows there are; no rows when no node is in a lane along the flow.
        std::vector<int> row_;
        int rows_ = 0;
        bool unchanged_ = false;
        /// Each lane across the flow: its id and the band it spans.
        std::vector<std::tuple<int, double, double>> bands_;
    };

    // ── The whole graph: containers from the innermost out
    // ────────────────────────────────────────

    /// Whether the placement puts a node before or after its reference along a flow in direction
    /// `d`, rather than beside it.
    bool along_flow(Placement p, Direction d)
    {
        bool vertical = p == Placement::Below || p == Placement::Above;
        return vertical == (d == Direction::Down || d == Direction::Up);
    }

    /// Whether the placement puts a node after its reference along a flow in direction `d`.
    bool comes_after(Placement p, Direction d)
    {
        switch (d) {
        case Direction::Down:
            return p == Placement::Below;
        case Direction::Up:
            return p == Placement::Above;
        case Direction::Right:
            return p == Placement::RightOf;
        default:
            return p == Placement::LeftOf;
        }
    }

    class Engine {
    public:
        /// Numbers the nodes and the ends of the lines, finds the lanes, and turns the hints into
        /// pins and alignments between node numbers. An `order` hint becomes a pin without a
        /// placement for each two neighbours in it.
        Engine(const LayoutGraph& graph, const std::vector<LayoutHint>& hints,
            const Geometry* previous, LayeredRouting routing)
            : g_(graph)
            , hints_(hints)
            , previous_(previous)
            , routing_(routing)
            , index_(graph.nodes, NodeIndex::Groups::LeftOut)
            , flow_(graph, hints)
        {
            if (graph.options.spacing) {
                sp_.node = *graph.options.spacing;
                sp_.layer = *graph.options.spacing;
            }
            const int n = index_.size();
            ends_.reserve(g_.edges.size());
            for (const auto& e : g_.edges) {
                ends_.push_back(index_.ends(e));
            }
            // A group of other nodes is not laid out in a level: it is placed round its members
            // after.
            group_.assign(static_cast<std::size_t>(n), false);
            for (int i = 0; i < n; ++i) {
                group_[i] = g_.nodes[i].grouping != Grouping::None;
            }
            size_.resize(static_cast<std::size_t>(n));
            for (int i = 0; i < n; ++i) {
                size_[i] = { g_.nodes[i].width, g_.nodes[i].height };
            }
            assign_lanes();
            rel_.resize(static_cast<std::size_t>(n));
            // Nodes a hint places against others keep the place the layout gives them across the
            // flow.
            auto hint_on = [&](const std::string& id) {
                if (const int v = index_.find(id); v >= 0) {
                    hinted_.push_back(v);
                }
            };
            for (const auto& h : hints_) {
                if (const auto* pin = std::get_if<PinHint>(&h)) {
                    hint_on(pin->element);
                    hint_on(pin->reference);
                    const int element = index_.find(pin->element),
                              reference = index_.find(pin->reference);
                    if (element >= 0 && reference >= 0) {
                        pins_.push_back({ element, pin->placement, reference });
                    }
                } else if (const auto* order = std::get_if<OrderHint>(&h)) {
                    for (const auto& id : order->elements) {
                        hint_on(id);
                    }
                    for (std::size_t k = 1; k < order->elements.size(); ++k) {
                        const int before = index_.find(order->elements[k - 1]),
                                  after = index_.find(order->elements[k]);
                        if (before >= 0 && after >= 0) {
                            pins_.push_back({ before, std::nullopt, after });
                        }
                    }
                } else if (const auto* end = std::get_if<PinEndHint>(&h)) {
                    // The last `pin … first` or `last` to name a node decides (lowering warns about
                    // the others).
                    const auto said = static_cast<std::size_t>(&h - hints_.data());
                    for (const auto& id : end->elements) {
                        hint_on(id);
                        if (const int v = index_.find(id); v >= 0) {
                            if (flow_ends_.empty()) {
                                flow_ends_.assign(g_.nodes.size(), { 0, 0 });
                            }
                            flow_ends_[static_cast<std::size_t>(v)]
                                = { end->end == FlowEnd::First ? -1 : 1, said };
                        }
                    }
                } else if (const auto* align = std::get_if<AlignHint>(&h)) {
                    for (const auto& id : align->elements) {
                        hint_on(id);
                    }
                    Align a { { }, align->axis };
                    for (const auto& id : align->elements) {
                        if (const int v = index_.find(id); v >= 0) {
                            a.nodes.push_back(v);
                        }
                    }
                    if (a.nodes.size() > 1) {
                        aligns_.push_back(std::move(a));
                    }
                }
            }
        }

        /// Each node's lane across the flow and along it. Two lanes that share a member cross: they
        /// are a grid's column and row. The lanes are split into the two directions so that
        /// crossing lanes go different ways, the first lane of each connected set across the flow.
        /// Where that cannot be done (an odd cycle of crossing lanes), the later of two crossing
        /// lanes of one direction is boxed instead (boxed_), so a node is in at most one lane each
        /// way.
        void assign_lanes()
        {
            const int n = static_cast<int>(g_.nodes.size());
            across_.assign(static_cast<std::size_t>(n), -1);
            along_lane_.assign(static_cast<std::size_t>(n), -1);
            boxed_.assign(static_cast<std::size_t>(n), false);
            lane_side_.assign(static_cast<std::size_t>(n), -1);
            if (std::none_of(g_.nodes.begin(), g_.nodes.end(),
                    [](const LayoutNode& v) { return !v.in.empty(); })) {
                return;
            }
            std::vector<std::vector<int>> lanes_of(static_cast<std::size_t>(n));
            std::vector<std::set<int>> crossing(static_cast<std::size_t>(n));
            for (int v = 0; v < n; ++v) {
                if (group_[v]) {
                    continue;
                }
                for (const auto& g : g_.nodes[v].in) {
                    const int lane = index_.find(g);
                    if (lane >= 0 && g_.nodes[lane].grouping == Grouping::Lane) {
                        lanes_of[v].push_back(lane);
                    }
                }
                for (int a : lanes_of[v]) {
                    for (int b : lanes_of[v]) {
                        if (a != b) {
                            crossing[a].insert(b);
                        }
                    }
                }
            }
            std::vector<int> side(static_cast<std::size_t>(n), -1); // 0 across the flow, 1 along it
            for (int start = 0; start < n; ++start) {
                if (g_.nodes[start].grouping != Grouping::Lane || side[start] >= 0) {
                    continue;
                }
                side[start] = 0;
                std::vector<int> stack { start };
                while (!stack.empty()) {
                    int a = stack.back();
                    stack.pop_back();
                    for (int b : crossing[a]) {
                        if (side[b] < 0) {
                            side[b] = 1 - side[a];
                            stack.push_back(b);
                        }
                    }
                }
            }
            // Lanes that cannot be 2-coloured (three that each share a member with the other two):
            // the later declared of two crossing lanes of one colour is drawn as a box around its
            // members, so every member still sits in its lanes or inside its box.
            for (int a = 0; a < n; ++a) {
                if (side[a] < 0 || boxed_[a]) {
                    continue;
                }
                for (int b : crossing[a]) {
                    if (b > a && side[b] == side[a]) {
                        boxed_[b] = true;
                    }
                }
            }
            for (int a = 0; a < n; ++a) {
                if (boxed_[a]) {
                    side[a] = -1;
                }
            }
            for (int v = 0; v < n; ++v) {
                for (int lane : lanes_of[v]) {
                    if (boxed_[lane]) {
                        continue;
                    }
                    int& slot = side[lane] == 0 ? across_[v] : along_lane_[v];
                    if (slot < 0) {
                        slot = lane;
                    }
                }
            }
            lane_side_ = std::move(side);
        }

        /// Lays out the containers from the innermost out, each as large as its content needs, and
        /// then puts them in place from the outside in. Lanes and groups are drawn round their
        /// members. The lines that no level routed, or all of them unless `routing_` is Channels,
        /// are routed round the nodes.
        Geometry run()
        {
            Size root;
            for (int container : containers_inside_out()) {
                const Size content = layout_level(container);
                if (container < 0) {
                    root = content;
                    continue;
                }
                const ContainerPadding pad = container_padding(g_.nodes[container]);
                size_[container] = container_size(g_.nodes[container],
                    { content.width + pad.left + pad.right,
                        content.height + pad.top + pad.bottom });
            }
            // Absolute boxes in the final picture: each level is turned into its own direction
            // already.
            std::vector<Box> abs(g_.nodes.size());
            // Where a container's children start: inside its padding (the root has the picture's).
            auto content_origin = [&](int container) {
                if (container < 0) {
                    return Point { kRootPadding, kRootPadding };
                }
                const ContainerPadding pad = container_padding(g_.nodes[container]);
                return Point { abs[container].x + pad.left, abs[container].y + pad.top };
            };
            std::function<void(int, Point)> place = [&](int v, Point origin) {
                abs[v] = Box { origin.x + rel_[v].x, origin.y + rel_[v].y, rel_[v].width,
                    rel_[v].height };
                if (index_.is_leaf(v)) {
                    return;
                }
                const Point inner = content_origin(v);
                for (int k : index_.children(v)) {
                    place(k, inner);
                }
            };
            for (int r : index_.children(-1)) {
                place(r, content_origin(-1));
            }
            // Lanes sit where their level put them, relative to its container's content as its
            // nodes are. A lane with members in several containers spans its part in each.
            for (const auto& [lane, parts] : lane_level_) {
                double x0 = kInf, y0 = kInf, x1 = -kInf, y1 = -kInf;
                for (const auto& [container, box] : parts) {
                    const Point origin = content_origin(container);
                    x0 = std::min(x0, origin.x + box.x);
                    y0 = std::min(y0, origin.y + box.y);
                    x1 = std::max(x1, origin.x + box.x + box.width);
                    y1 = std::max(y1, origin.y + box.y + box.height);
                }
                abs[lane] = Box { x0, y0, x1 - x0, y1 - y0 };
            }

            Geometry g;
            for (std::size_t v = 0; v < g_.nodes.size(); ++v) {
                if (group_[v] && !lane_level_.count(static_cast<int>(v))) {
                    continue; // placed below
                }
                g.nodes.set(g_.nodes[v].id, abs[v]);
            }
            for (const auto& [lane, parts] : lane_level_) {
                // A row is a band across the picture when the flow goes down; a lane across the
                // flow is one when it goes right. A lane in containers that flow different ways
                // goes by the first.
                const Orientation o { level_direction(parts.front().first) };
                g.lanes[g_.nodes[lane].id] = (lane_side_[lane] == 1) != o.horizontal();
            }
            // Groups drawn round their members, and lanes that cross a lane of their own colour.
            place_groups(g, g_, &boxed_);
            std::map<int, EdgeRoute> routes;
            // Routed round the nodes instead, every line goes through the loop below, and the
            // routes the levels made in their channels are left unused.
            const std::span<const std::pair<int, FResult::Route>> channel_routes(
                level_routes_.data(),
                routing_ == LayeredRouting::Channels ? level_routes_.size() : 0);
            for (const auto& [level, route] : channel_routes) {
                const Point origin = content_origin(level);
                EdgeRoute r;
                r.points.reserve(route.points.size());
                for (const auto& p : route.points) {
                    r.points.push_back({ p.x + origin.x, p.y + origin.y });
                }
                if (route.label) {
                    const Box& b = *route.label;
                    r.label = Box { b.x + origin.x, b.y + origin.y, b.width, b.height };
                }
                routes[route.id] = std::move(r);
            }
            // Edges no level could route (every edge, routed round the nodes): around the leaves,
            // from and to the sides their ports name.
            std::vector<int> leaves;
            for (int v = 0; v < index_.size(); ++v) {
                if (index_.is_leaf(v) && !group_[v]) {
                    leaves.push_back(v);
                }
            }
            for (std::size_t ei = 0; ei < g_.edges.size(); ++ei) {
                if (routes.count(static_cast<int>(ei))) {
                    continue;
                }
                const auto& e = g_.edges[ei];
                const auto [s, t] = ends_[ei];
                if (s < 0 || t < 0) {
                    continue;
                }
                if (!g.nodes.contains(e.source) || !g.nodes.contains(e.target)) {
                    continue; // a group with no box
                }
                std::vector<Box> obstacles;
                for (int v : leaves) {
                    if (v != s && v != t) {
                        obstacles.push_back(*g.nodes.find(g_.nodes[v].id));
                    }
                }
                const Box& sb = *g.nodes.find(e.source);
                const Box& tb = *g.nodes.find(e.target);
                EdgeRoute r;
                r.points = s == t
                    ? self_loop(sb)
                    : route_line(e, sb, tb, obstacles, side_of_port(g_.nodes[s], e.source_port),
                          side_of_port(g_.nodes[t], e.target_port));
                if (e.label) {
                    auto around = obstacles;
                    around.push_back(sb);
                    around.push_back(tb);
                    r.label = label_on_route(r.points, *e.label, around);
                }
                routes[static_cast<int>(ei)] = std::move(r);
            }
            for (std::size_t ei = 0; ei < g_.edges.size(); ++ei) {
                if (routes.count(static_cast<int>(ei))) {
                    g.edges.set(g_.edges[ei].id, std::move(routes[static_cast<int>(ei)]));
                }
            }

            g.layers = std::move(node_layers_);
            g.width = root.width + 2 * kRootPadding;
            g.height = root.height + 2 * kRootPadding;
            for (const auto& b : g.nodes) {
                g.width = std::max(g.width, b.x + b.width);
                g.height = std::max(g.height, b.y + b.height);
            }
            for (const auto& r : g.edges) {
                for (const auto& p : r.points) {
                    g.width = std::max(g.width, p.x);
                    g.height = std::max(g.height, p.y);
                }
                if (r.label) {
                    g.width = std::max(g.width, r.label->x + r.label->width);
                    g.height = std::max(g.height, r.label->y + r.label->height);
                }
            }
            return g;
        }

    private:
        /// Where a line to `port` of node `v` meets the node across the flow, around the middle
        /// of its slot: of n ports, the k-th declared (from 1) at 2k - (n + 1), from 1 - n to
        /// n - 1; 0 for no port. Across the flow is left to right, or top to bottom, as a side's
        /// ports are read.
        int port_order(int v, const std::optional<std::string>& port) const
        {
            if (!port) {
                return 0;
            }
            const auto& ports = g_.nodes[v].ports;
            const auto at = std::find_if(
                ports.begin(), ports.end(), [&](const Port& p) { return p.id == *port; });
            if (at == ports.end()) {
                return 0;
            }
            const auto k = static_cast<int>(at - ports.begin()) + 1;
            return 2 * k - static_cast<int>(ports.size() + 1);
        }

        /// The internal side of node `v` that `port` is on; nothing when the line names no port, or
        /// one the node does not have or that has no side.
        std::optional<ISide> internal_side(
            const Orientation& o, int v, const std::optional<std::string>& port) const
        {
            auto s = side_of_port(g_.nodes[v], port);
            if (!s) {
                return std::nullopt;
            }
            return o.side(*s);
        }

        /// The way the children of `container` (-1 for the root) flow: its own `layout of …
        /// direction`, else the way the level it sits in flows, up to the view's direction.
        Direction level_direction(int container) const
        {
            return container < 0 ? flow_.view() : flow_.inside(g_.nodes[container].id);
        }

        /// A level's container as Geometry::layers names it: its node id, empty for the top level.
        [[nodiscard]] std::string container_id(int container) const
        {
            return container < 0 ? std::string() : g_.nodes[container].id;
        }

        /// How many nodes the previous layout laid out in the level named `level_id`.
        std::size_t previous_layers_in(const std::string& level_id)
        {
            if (!previous_counts_) {
                previous_counts_.emplace();
                for (const auto& [_, layer] : previous_->layers) {
                    ++(*previous_counts_)[layer.container];
                }
            }
            auto it = previous_counts_->find(level_id);
            return it == previous_counts_->end() ? 0 : it->second;
        }

        /// Whether a line was in the previous layout, with a label where it had one (a label needs
        /// a layer of its own). A category set's stem counts as before: the layout keeps it in
        /// Geometry::stems, and the member lines it follows from are checked themselves.
        bool line_as_before(const LayoutEdge& line) const
        {
            if (line.stem) {
                return true;
            }
            const EdgeRoute* before = previous_->edges.find(line.id);
            return before && before->label.has_value() == line.label.has_value();
        }

        /// Whether the view's lines are those of the previous layout: as many, each one there, with
        /// a label where it had one (a label needs a layer of its own). A category set's stem is
        /// left out: the layout keeps it in Geometry::stems, not among the lines.
        bool lines_kept()
        {
            if (!lines_kept_) {
                std::size_t count = 0;
                bool all = true;
                for (const auto& e : g_.edges) {
                    if (e.stem) {
                        continue;
                    }
                    ++count;
                    if (!line_as_before(e)) {
                        all = false;
                        break;
                    }
                }
                lines_kept_ = all && count == previous_->edges.size();
            }
            return *lines_kept_;
        }

        /// Every container that has children, and the root (-1), each after the containers in it.
        std::vector<int> containers_inside_out() const
        {
            std::vector<int> out;
            std::vector<int> open { -1 };
            while (!open.empty()) {
                const int container = open.back();
                open.pop_back();
                out.push_back(container);
                for (int v : index_.children(container)) {
                    if (!index_.is_leaf(v)) {
                        open.push_back(v);
                    }
                }
            }
            std::ranges::reverse(out);
            return out;
        }

        /// Lays out the children of `container` (-1 for the root) in its direction; its child
        /// containers are laid out already, each in its own. Sets rel_ for each child, in the final
        /// picture's terms relative to the container's content origin, and returns the size of that
        /// content.
        Size layout_level(int container)
        {
            const std::vector<int>& members = index_.children(container);
            const std::string level_id = container_id(container);
            const Orientation o { level_direction(container) };
            std::vector<FNode> nodes;
            std::vector<std::optional<double>> previous_across(
                members.size()); ///< NodeLayer::across
            for (std::size_t k = 0; k < members.size(); ++k) {
                const Size inner = o.internal(size_[members[k]].width, size_[members[k]].height);
                FNode f { inner.width, inner.height, members[k], std::nullopt };
                // A loop's lines attach to its limits, at least kLoopLimitWidth wide about its
                // middle.
                if (g_.nodes[members[k]].header == ContainerHeader::Limits && !o.horizontal()) {
                    f.attach = kLoopLimitWidth;
                }
                if (previous_) {
                    const std::string& id = g_.nodes[members[k]].id;
                    if (const Box* b = previous_->nodes.find(id)) {
                        f.prior = o.horizontal() ? b->y + b->height / 2 : b->x + b->width / 2;
                    }
                    if (auto it = previous_->layers.find(id);
                        it != previous_->layers.end() && it->second.container == level_id) {
                        f.prior_layer = it->second.layer;
                        f.prior_place = it->second.place;
                        previous_across[k] = it->second.across;
                    }
                }
                nodes.push_back(f);
            }
            // Where the previous layout placed this level's nodes before it straightened their
            // lines, when it says so for every node it had: the order that placement gave is the
            // one to find again. When it does not for some (one moved in from another container),
            // the whole level keeps the boxes' centres, since the two are in different frames.
            bool all_across = true;
            for (std::size_t k = 0; k < members.size(); ++k) {
                all_across = all_across && (!nodes[k].prior || previous_across[k]);
            }
            if (all_across) {
                for (std::size_t k = 0; k < members.size(); ++k) {
                    if (nodes[k].prior) {
                        nodes[k].prior = previous_across[k];
                    }
                }
            }
            for (int h : hinted_) {
                const int a = index_.child_holding(container, h);
                if (a >= 0) {
                    nodes[index_.place(a)].hinted = true;
                }
            }
            std::vector<FEdge> edges;
            for (std::size_t ei = 0; ei < g_.edges.size(); ++ei) {
                const auto& e = g_.edges[ei];
                const auto [s, t] = ends_[ei];
                if (s < 0 || t < 0) {
                    continue;
                }
                int a = index_.child_holding(container, s), b = index_.child_holding(container, t);
                // A line out of the container, or between nodes inside two of its children, is
                // routed after this level; one inside a single child was routed with that child.
                const bool elsewhere
                    = (a < 0) != (b < 0) || (a >= 0 && a != b && (a != s || b != t));
                if (elsewhere && a >= 0) {
                    nodes[index_.place(a)].elsewhere = true;
                }
                if (elsewhere && b >= 0) {
                    nodes[index_.place(b)].elsewhere = true;
                }
                if (a < 0 || b < 0) {
                    continue;
                }
                if (a == b && !(s == t && a == s)) {
                    continue;
                }
                FEdge fe;
                fe.s = index_.place(a);
                fe.t = index_.place(b);
                fe.id = static_cast<int>(ei);
                fe.local = a == s && b == t;
                if (fe.local) {
                    if (e.label) {
                        fe.label = o.internal(e.label->width, e.label->height);
                    }
                    fe.minlen = e.label ? 2 : 1;
                    fe.s_side = internal_side(o, s, e.source_port);
                    fe.t_side = internal_side(o, t, e.target_port);
                    fe.s_port = port_order(s, e.source_port);
                    fe.t_port = port_order(t, e.target_port);
                }
                edges.push_back(fe);
            }
            // `pin` hints: along the flow they constrain the layers, across it the order in a
            // layer. Which one depends on the way this level flows. `order` hints order a layer.
            std::vector<std::pair<int, int>> along, before;
            for (const auto& pin : pins_) {
                const int el = pin.element, ref = pin.reference;
                if (!pin.placement) {
                    before.push_back({ el, ref });
                } else if (along_flow(*pin.placement, o.dir)) {
                    along.push_back(comes_after(*pin.placement, o.dir) ? std::pair { ref, el }
                                                                       : std::pair { el, ref });
                } else {
                    const bool after = *pin.placement == Placement::Below
                        || *pin.placement == Placement::RightOf;
                    before.push_back(after ? std::pair { ref, el } : std::pair { el, ref });
                }
            }
            for (const auto& [from, to] : along) {
                int a = index_.child_holding(container, from),
                    b = index_.child_holding(container, to);
                if (a < 0 || b < 0 || a == b) {
                    continue;
                }
                FEdge fe;
                fe.s = index_.place(a);
                fe.t = index_.place(b);
                fe.id = -1;
                fe.local = false;
                edges.push_back(fe);
            }
            // A node at the end of a new line, or of one that gained or lost its label, is not
            // held: the edit is about it, and a label taken away leaves no layer behind.
            if (previous_) {
                for (const auto& e : edges) {
                    // A line drawn between nested nodes needs no layer for its label at this level.
                    if (e.id < 0 || !e.local
                        || line_as_before(g_.edges[static_cast<std::size_t>(e.id)])) {
                        continue;
                    }
                    nodes[static_cast<std::size_t>(e.s)].prior_layer.reset();
                    nodes[static_cast<std::size_t>(e.t)].prior_layer.reset();
                }
            }
            // Unchanged: every node and line of the level was in the previous layout, and no node
            // of it and no line of the view is gone.
            bool unchanged = previous_ && lines_kept()
                && previous_layers_in(level_id) == nodes.size()
                && std::all_of(nodes.begin(), nodes.end(),
                    [](const FNode& f) { return f.prior_layer.has_value(); });
            std::vector<std::pair<int, int>> level_before;
            for (const auto& [x, y] : before) {
                int a = index_.child_holding(container, x), b = index_.child_holding(container, y);
                if (a < 0 || b < 0 || a == b) {
                    continue;
                }
                level_before.push_back({ index_.place(a), index_.place(b) });
            }
            LevelLanes lanes;
            lanes.header_at_end = o.mirrored();
            lanes.across.reserve(members.size());
            lanes.along.reserve(members.size());
            for (int v : members) {
                lanes.across.push_back(across_[v]);
                lanes.along.push_back(along_lane_[v]);
            }
            // `align` across the flow: its nodes share a layer, when they are this level's own
            // children. One along the flow (a column) is left to the order and to
            // apply_constraints.
            std::vector<std::pair<int, int>> same_layer;
            for (const auto& a : aligns_) {
                if (a.axis != Axis::Across && (a.axis == Axis::Horizontal) == o.horizontal()) {
                    continue;
                }
                int first = -1;
                for (int v : a.nodes) {
                    if (group_[v] || index_.parent(v) != container) {
                        continue; // only this level's own children
                    }
                    if (first < 0) {
                        first = v;
                    } else {
                        same_layer.push_back({ index_.place(first), index_.place(v) });
                    }
                }
            }
            Level level(
                std::move(nodes), std::move(edges), std::move(level_before), sp_, std::move(lanes));
            // `pin … first` and `last`: this level's own children only, as for `align`. The nodes
            // at one end share its layer, so a line between two of them runs within it. In a grid,
            // each row has its own first and last layers (Level::rank_nodes).
            std::vector<int> ends;
            std::vector<std::size_t> said;
            if (!flow_ends_.empty()) {
                std::map<std::pair<int, int>, int>
                    at_end; // (row, end) → the first node found there
                for (std::size_t k = 0; k < members.size(); ++k) {
                    const auto& [end, hint] = flow_ends_[static_cast<std::size_t>(members[k])];
                    if (end == 0 || group_[members[k]]) {
                        continue;
                    }
                    if (ends.empty()) {
                        ends.assign(members.size(), 0);
                        said.assign(members.size(), 0);
                    }
                    ends[k] = end;
                    said[k] = hint;
                    auto [at, fresh]
                        = at_end.try_emplace({ along_lane_[members[k]], end }, static_cast<int>(k));
                    if (!fresh) {
                        same_layer.push_back({ at->second, static_cast<int>(k) });
                    }
                }
            }
            if (!same_layer.empty()) {
                level.set_same_layer(same_layer);
            }
            if (!ends.empty()) {
                level.set_flow_ends(std::move(ends), said);
            }
            if (unchanged) {
                level.set_unchanged();
            }
            FResult r = level.run();
            // Into the final picture's terms, relative to the content origin: the level's own turn.
            const double along_total = r.size.height;
            for (std::size_t k = 0; k < members.size(); ++k) {
                rel_[members[k]] = o.to_final(r.boxes[k], along_total);
                node_layers_[g_.nodes[members[k]].id]
                    = NodeLayer { level_id, r.layers[k], r.across.at(k), static_cast<int>(k) };
            }
            for (const auto& [lane, box] : r.lanes) {
                lane_level_[lane].emplace_back(container, o.to_final(box, along_total));
            }
            for (auto& route : r.routes) {
                for (auto& p : route.points) {
                    p = o.to_final(p, along_total);
                }
                if (route.label) {
                    route.label = o.to_final(*route.label, along_total);
                }
                level_routes_.push_back({ container, std::move(route) });
            }
            return o.horizontal() ? Size { r.size.height, r.size.width } : r.size;
        }

        const LayoutGraph& g_;
        const std::vector<LayoutHint>& hints_;
        const Geometry* previous_;
        const LayeredRouting routing_;
        std::optional<std::map<std::string, std::size_t, std::less<>>>
            previous_counts_; ///< previous_layers_in
        std::optional<bool> lines_kept_; ///< lines_kept
        std::map<std::string, NodeLayer, std::less<>>
            node_layers_; ///< Geometry::layers, as the levels are laid out
        Spacing sp_;
        const NodeIndex index_; ///< without the groups, which no level lays out
        std::vector<std::pair<int, int>> ends_; ///< each line's ends by number
        std::vector<Size> size_; ///< each node's size in the final picture
        std::vector<Box> rel_; ///< each node's box, relative to its level's content origin
        /// `pin a below b` (element, placement, reference), or a pair of an `order` hint (before,
        /// no placement, after), by node index and in the order written.
        struct Pin {
            int element;
            std::optional<Placement> placement;
            int reference;
        };
        std::vector<Pin> pins_;
        /// An `align` hint's nodes (those in the graph, at least two), by node index, and its axis.
        struct Align {
            std::vector<int> nodes;
            Axis axis;
        };
        std::vector<Align> aligns_;
        /// Per node, -1 when a `pin … first` puts it at the start of its level's flow, 1 when a
        /// `pin … last` puts it at the end, 0 for neither, and the index of the hint that says so;
        /// empty when no hint does.
        std::vector<std::pair<int, std::size_t>> flow_ends_;
        FlowDirections flow_; ///< the way each container's children flow
        /// Nodes named in a `pin`, `align` or `order` hint.
        std::vector<int> hinted_;
        std::vector<std::pair<int, FResult::Route>> level_routes_;
        /// Nodes that are groups of others (Grouping), which no level lays out.
        std::vector<bool> group_;
        /// Each node's lane across the flow and along it (a node index, -1 for none), and each
        /// lane's direction (0 across, 1 along).
        std::vector<int> across_, along_lane_, lane_side_;
        std::vector<bool>
            boxed_; ///< a lane drawn as a box, since it crosses a lane of its own colour
        /// The level (its container, -1 for the root) that placed each lane.
        std::map<int, std::vector<std::pair<int, Box>>>
            lane_level_; ///< lane → (container, box in it)
    };

} // namespace

Geometry layered_layout(const LayoutGraph& graph, const std::vector<LayoutHint>& hints,
    bool constraints, const Geometry* previous, LayeredRouting routing)
{
    Geometry g = Engine(graph, hints, previous, routing).run();
    const FlowDirections flow(graph, hints);
    // A `pin … first` or `last` is judged by the elements no later one names (decides_end).
    for (const auto& h : hints) {
        if (!hint_satisfied(h, g.nodes, flow, graph.pin_frames)) {
            g.ignored_hints.push_back(h);
        }
    }
    if (constraints && !g.ignored_hints.empty()) {
        return apply_constraints(graph, g, hints);
    }
    return g;
}

} // namespace dd
