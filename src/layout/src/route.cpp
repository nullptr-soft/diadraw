// Port of packages/layout/src/route.ts: orthogonal routing round obstacles, and labels on routes.
// Arithmetic follows the TypeScript expression by expression, so results match to the last bit.

#include "diadraw/layout/layout.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "constants.hpp"
#include "layout_steps.hpp"

namespace dd {

namespace {

    enum class Side { North, South, East, West };

    /// The middle of a side of the box.
    Point port_of(const Box& b, Side side)
    {
        switch (side) {
        case Side::North:
            return { b.x + b.width / 2, b.y };
        case Side::South:
            return { b.x + b.width / 2, b.y + b.height };
        case Side::East:
            return { b.x + b.width, b.y + b.height / 2 };
        default:
            return { b.x, b.y + b.height / 2 };
        }
    }

    /// The point `d` straight out from `p`, which is on that side of a box.
    Point stub(Point p, Side side, double d = kRouteMargin)
    {
        switch (side) {
        case Side::North:
            return { p.x, p.y - d };
        case Side::South:
            return { p.x, p.y + d };
        case Side::East:
            return { p.x + d, p.y };
        default:
            return { p.x - d, p.y };
        }
    }

    /// The binary heap of route.ts, reproduced exactly: ties pop in the same order as in
    /// TypeScript.
    template <class T> class MinHeap {
    public:
        /// How many items are in the heap.
        [[nodiscard]] std::size_t size() const { return items_.size(); }
        /// Empties the heap, and keeps its storage.
        void clear() { items_.clear(); }
        /// How many items the heap's storage has room for.
        [[nodiscard]] std::size_t capacity() const { return items_.capacity(); }
        /// Adds a value, which pop returns in the order of the keys.
        void push(double key, T value)
        {
            items_.push_back({ key, value });
            for (std::size_t i = items_.size() - 1; i > 0;) {
                std::size_t parent = (i - 1) >> 1;
                if (items_[parent].key <= items_[i].key) {
                    break;
                }
                std::swap(items_[parent], items_[i]);
                i = parent;
            }
        }
        /// Takes out the value with the least key. The heap must not be empty.
        T pop()
        {
            T top = items_.front().value;
            Item last = items_.back();
            items_.pop_back();
            if (!items_.empty()) {
                items_[0] = last;
                for (std::size_t i = 0;;) {
                    std::size_t l = 2 * i + 1, r = l + 1, m = i;
                    if (l < items_.size() && items_[l].key < items_[m].key) {
                        m = l;
                    }
                    if (r < items_.size() && items_[r].key < items_[m].key) {
                        m = r;
                    }
                    if (m == i) {
                        break;
                    }
                    std::swap(items_[m], items_[i]);
                    i = m;
                }
            }
            return top;
        }

    private:
        struct Item {
            double key;
            T value;
        };
        std::vector<Item> items_;
    };

    /// The fewest bends a line between the ports `a` and `b` makes: simplify can fold a stub that
    /// turns back, so the sides force nothing, and only ports that share neither x nor y need one.
    int min_bends(Point a, Point b)
    {
        return std::fabs(a.x - b.x) < 0.01 || std::fabs(a.y - b.y) < 0.01 ? 0 : 1;
    }

    /// Sides of `a` that face `b`, best first.
    std::vector<Side> facing(const Box& a, const Box& b)
    {
        double dx = b.x + b.width / 2 - (a.x + a.width / 2);
        double dy = b.y + b.height / 2 - (a.y + a.height / 2);
        Side horizontal = dx >= 0 ? Side::East : Side::West;
        Side vertical = dy >= 0 ? Side::South : Side::North;
        std::vector<Side> out = std::fabs(dx) >= std::fabs(dy)
            ? std::vector<Side> { horizontal, vertical }
            : std::vector<Side> { vertical, horizontal };
        for (Side s : { Side::North, Side::South, Side::East, Side::West }) {
            if (std::find(out.begin(), out.end(), s) == out.end()) {
                out.push_back(s);
            }
        }
        return out;
    }

} // namespace

double path_cost(const std::vector<Point>& p)
{
    double sum = 0;
    for (std::size_t i = 1; i < p.size(); ++i) {
        sum += std::fabs(p[i].x - p[i - 1].x) + std::fabs(p[i].y - p[i - 1].y);
    }
    return sum + kBendCost * std::max(0.0, static_cast<double>(p.size()) - 2);
}

std::vector<Point> simplify(const std::vector<Point>& points)
{
    std::vector<Point> out;
    for (const Point& p : points) {
        const Point* a = out.size() >= 2 ? &out[out.size() - 2] : nullptr;
        const Point* b = out.empty() ? nullptr : &out.back();
        if (b && std::fabs(b->x - p.x) < 0.01 && std::fabs(b->y - p.y) < 0.01) {
            continue;
        }
        if (a && b
            && ((std::fabs(a->x - b->x) < 0.01 && std::fabs(b->x - p.x) < 0.01)
                || (std::fabs(a->y - b->y) < 0.01 && std::fabs(b->y - p.y) < 0.01))) {
            out.back() = p;
        } else {
            out.push_back(p);
        }
    }
    return out;
}

namespace {

    /// A box the search keeps `clearance` clear of, in place of the common margin.
    struct EndBlock {
        Box box;
        double clearance;
    };

    /// The block a search may not cross to keep `clearance` from `b`: one pixel short of the grid
    /// line it runs on, and the bare box for no clearance (BlockedSteps allows running along
    /// its outline).
    Box block_of(const Box& b, double clearance)
    {
        return clearance >= 1 ? b.inflated(clearance - 1) : b;
    }

    /// Which steps between neighbouring points of a search's grid cross a block, which is
    /// reaching more than half a pixel into it. Worked out for a whole grid line when the search
    /// first asks about it, so that a search that stays on a few lines pays for those lines only; a
    /// bit a step, since a search round thousands of shapes may ask about most of its grid.
    class BlockedSteps {
    public:
        /// Whether each step of a grid line is blocked; empty until it is worked out (a grid line
        /// has a point at least: the search's ends are on the grid).
        using Line = std::vector<bool>;

        /// `rows` and `columns` are where the lines are kept, whatever an earlier search left
        /// there.
        BlockedSteps(const std::vector<Box>& blocks, const std::vector<double>& xs,
            const std::vector<double>& ys, std::vector<Line>& rows, std::vector<Line>& columns)
            : blocks_(blocks)
            , xs_(xs)
            , ys_(ys)
            , rows_(rows)
            , columns_(columns)
        {
            start(rows_, ys.size());
            start(columns_, xs.size());
        }

        /// The step from (xs[i], ys[j]) to (xs[i + 1], ys[j]).
        [[nodiscard]] bool along_x(std::size_t i, std::size_t j)
        {
            Line& row = rows_[j];
            if (row.empty()) {
                row.assign(xs_.size(), false);
                for (const Box& b : blocks_) {
                    if (ys_[j] > b.y + 0.5 && ys_[j] < b.y + b.height - 0.5) {
                        mark(row, xs_, b.x + 0.5, b.x + b.width - 0.5);
                    }
                }
            }
            return row[i];
        }

        /// The step from (xs[i], ys[j]) to (xs[i], ys[j + 1]).
        [[nodiscard]] bool along_y(std::size_t i, std::size_t j)
        {
            Line& column = columns_[i];
            if (column.empty()) {
                column.assign(ys_.size(), false);
                for (const Box& b : blocks_) {
                    if (xs_[i] > b.x + 0.5 && xs_[i] < b.x + b.width - 0.5) {
                        mark(column, ys_, b.y + 0.5, b.y + b.height - 0.5);
                    }
                }
            }
            return column[j];
        }

    private:
        /// Makes the first `count` lines empty; those of an earlier search keep their storage.
        static void start(std::vector<Line>& lines, std::size_t count)
        {
            if (lines.size() < count) {
                lines.resize(count);
            }
            for (std::size_t k = 0; k < count; ++k) {
                lines[k].clear();
            }
        }

        /// Marks the steps of a line that reach into the open interval from `low` to `high`: step k
        /// runs from at[k] to at[k + 1].
        static void mark(Line& line, const std::vector<double>& at, double low, double high)
        {
            // From the first step that ends past `low` to the last that starts before `high`.
            const auto past = std::upper_bound(at.begin(), at.end(), low) - at.begin();
            const auto first = std::max<std::ptrdiff_t>(past - 1, 0);
            const auto last = std::lower_bound(at.begin(), at.end(), high) - at.begin();
            if (first < last) {
                std::fill(line.begin() + first, line.begin() + last, true);
            }
        }

        const std::vector<Box>& blocks_;
        const std::vector<double>& xs_;
        const std::vector<double>& ys_;
        std::vector<Line>& rows_;
        std::vector<Line>& columns_;
    };

    /// The best way found to a state of the search: its cost and the state it comes from.
    struct Reached {
        double cost = kInf;
        long previous = -1;
    };

    /// The states a search has reached, by key: an open-addressing table that keeps its storage
    /// from one search to the next (clear() is a new generation, not a sweep).
    class ReachedMap {
    public:
        /// Forgets every state, in constant time but for once each time the generations run out.
        void clear()
        {
            if (++generation_ == 0) {
                for (auto& s : slots_) {
                    s.generation = 0;
                }
                generation_ = 1;
            }
            count_ = 0;
        }
        /// The state at `key`, added as not reached when it is new. The reference holds until the
        /// next call, which may grow the table even for a key it has.
        Reached& operator[](long key)
        {
            if ((count_ + 1) * 4 > slots_.size() * 3) {
                grow();
            }
            Slot& s = slots_[place(slots_, key, generation_)];
            if (s.generation != generation_) {
                s.generation = generation_;
                s.key = key;
                s.value = Reached { };
                ++count_;
            }
            return s.value;
        }
        /// The state `key`, which has been reached.
        [[nodiscard]] const Reached& at(long key) const
        {
            const Slot& s = slots_[place(slots_, key, generation_)];
            assert(s.generation == generation_);
            return s.value;
        }
        /// The slots of the table, taken or not.
        [[nodiscard]] std::size_t capacity() const { return slots_.size(); }

    private:
        struct Slot {
            long key = 0;
            unsigned generation = 0; ///< beside the key: 24 bytes a slot where long has 4
            Reached value;
        };
        /// Where `key` is, or would go: the table always has a free slot.
        static std::size_t place(const std::vector<Slot>& slots, long key, unsigned generation)
        {
            const std::size_t mask = slots.size() - 1; // the size is a power of two
            std::size_t i
                = (static_cast<unsigned long long>(key) * 0x9E3779B97F4A7C15ULL >> 20) & mask;
            while (slots[i].generation == generation && slots[i].key != key) {
                i = (i + 1) & mask;
            }
            return i;
        }
        /// Doubles the table, which starts at 1,024 slots, and keeps this generation's states.
        void grow()
        {
            std::vector<Slot> bigger(std::max<std::size_t>(1024, slots_.size() * 2));
            for (const Slot& s : slots_) {
                if (s.generation == generation_) {
                    bigger[place(bigger, s.key, generation_)] = s;
                }
            }
            slots_ = std::move(bigger);
        }
        std::vector<Slot> slots_;
        unsigned generation_ = 0;
        std::size_t count_ = 0;
    };

    /// What a search works in, kept from one search to the next so that a layout's thousands of
    /// searches do not each allocate it again.
    struct SearchScratch {
        std::vector<Box> blocks;
        std::vector<double> xs, ys;
        std::vector<BlockedSteps::Line> rows, columns;
        ReachedMap reached;
        MinHeap<long> heap;

        /// Gives the memory back after a rare large search. What is kept is 2 MB at most: the
        /// table and the heap are most of it.
        void trim()
        {
            if (reached.capacity() > 32768 || heap.capacity() > 32768
                || rows.size() + columns.size() > 2048 || blocks.capacity() > 4096
                || xs.capacity() + ys.capacity() > 16384) {
                *this = { };
            }
        }
    };

    /// shortest_orthogonal, keeping `margin` clear of the obstacles and each of `ends` its own
    /// clearance.
    std::optional<std::vector<Point>> shortest_orthogonal_by(Point from, Point to,
        const std::vector<Box>& obstacles, double margin, std::span<const EndBlock> ends = { })
    {
        thread_local SearchScratch scratch;
        struct Trim {
            SearchScratch& scratch;
            ~Trim() { scratch.trim(); }
        } const trim { scratch };
        if (std::isnan(from.x) || std::isnan(from.y) || std::isnan(to.x) || std::isnan(to.y)) {
            return std::nullopt;
        }
        std::vector<Box>& blocks = scratch.blocks;
        blocks.clear();
        blocks.reserve(obstacles.size() + ends.size());
        for (const auto& o : obstacles) {
            blocks.push_back(o.inflated(margin - 1));
        }
        for (const auto& e : ends) {
            blocks.push_back(block_of(e.box, e.clearance));
        }
        // A goal inside an obstacle cannot be reached (the last step into it would cross it);
        // without this the search walks the whole grid before it gives up. From the goal itself it
        // is found at once, so that is kept.
        auto holds_goal = [&](const Box& o) {
            return to.x > o.x + 0.5 && to.x < o.x + o.width - 0.5 && to.y > o.y + 0.5
                && to.y < o.y + o.height - 0.5;
        };
        if ((from.x != to.x || from.y != to.y)
            && std::any_of(blocks.begin(), blocks.end(), holds_goal)) {
            return std::nullopt;
        }
        std::vector<double>& X = scratch.xs;
        std::vector<double>& Y = scratch.ys;
        X.clear();
        Y.clear();
        // A grid line at each side of what is in the way. A NaN would leave the lines unsorted, so
        // it gives none; -0 is 0, as which of the two is kept would be the sort's choice.
        auto add = [](std::vector<double>& lines, double at) {
            if (!std::isnan(at)) {
                lines.push_back(at + 0.0);
            }
        };
        auto add_sides = [&](const Box& b) {
            add(X, b.x);
            add(X, b.x + b.width);
            add(Y, b.y);
            add(Y, b.y + b.height);
        };
        for (const Point p : { from, to }) {
            add(X, p.x);
            add(Y, p.y);
        }
        for (const auto& o : obstacles) {
            add_sides(o.inflated(margin));
        }
        for (const auto& e : ends) {
            add_sides(e.box.inflated(e.clearance));
        }
        for (auto* lines : { &X, &Y }) {
            std::sort(lines->begin(), lines->end());
            lines->erase(std::unique(lines->begin(), lines->end()), lines->end());
        }
        auto index_of = [](const std::vector<double>& v, double value) {
            return static_cast<long>(std::lower_bound(v.begin(), v.end(), value) - v.begin());
        };
        BlockedSteps blocked(blocks, X, Y, scratch.rows, scratch.columns);

        // State: grid cell plus the direction we arrived in (0 = none, 1 = horizontal, 2 =
        // vertical).
        const long ny = static_cast<long>(Y.size());
        auto key = [&](long i, long j, long d) { return (i * ny + j) * 3 + d; };
        long start = key(index_of(X, from.x), index_of(Y, from.y), 0);
        long goal_i = index_of(X, to.x), goal_j = index_of(Y, to.y);
        // The states reached: the cost of the best way to each and the state it comes from.
        ReachedMap& reached = scratch.reached;
        reached.clear();
        reached[start] = { 0, -1 };
        MinHeap<long>& heap = scratch.heap;
        heap.clear();
        auto h = [&](long i, long j) { return std::fabs(X[i] - to.x) + std::fabs(Y[j] - to.y); };
        heap.push(h(goal_i, goal_j), start);

        static constexpr long kMoves[4][3]
            = { { 1, 0, 1 }, { -1, 0, 1 }, { 0, 1, 2 }, { 0, -1, 2 } };
        while (heap.size() > 0) {
            long s = heap.pop();
            long d = s % 3;
            long cell = (s - d) / 3;
            long j = cell % ny;
            long i = (cell - j) / ny;
            const double cost = reached.at(s).cost;
            if (i == goal_i && j == goal_j) {
                std::vector<Point> path;
                for (long cur = s; cur >= 0; cur = reached.at(cur).previous) {
                    long c = (cur - cur % 3) / 3;
                    long cj = c % ny;
                    path.push_back({ X[(c - cj) / ny], Y[cj] });
                }
                std::reverse(path.begin(), path.end());
                return simplify(path);
            }
            Point here { X[i], Y[j] };
            for (const auto& move : kMoves) {
                long ni = i + move[0], nj = j + move[1], dir = move[2];
                if (ni < 0 || nj < 0 || ni >= static_cast<long>(X.size()) || nj >= ny) {
                    continue;
                }
                Point there { X[ni], Y[nj] };
                const auto low_i = static_cast<std::size_t>(std::min(i, ni));
                const auto low_j = static_cast<std::size_t>(std::min(j, nj));
                if (dir == 1 ? blocked.along_x(low_i, low_j) : blocked.along_y(low_i, low_j)) {
                    continue;
                }
                double step = std::fabs(there.x - here.x) + std::fabs(there.y - here.y)
                    + (d != 0 && d != dir ? kBendCost : 0);
                long next = key(ni, nj, dir);
                double nc = cost + step;
                Reached& best = reached[next];
                if (nc < best.cost) {
                    best = { nc, s };
                    heap.push(nc + h(ni, nj), next);
                }
            }
        }
        return std::nullopt;
    }

} // namespace

std::optional<std::vector<Point>> shortest_orthogonal(
    Point from, Point to, const std::vector<Box>& obstacles)
{
    return shortest_orthogonal_by(from, to, obstacles, kRouteMargin);
}

std::vector<Point> route_edge(
    const Box& source, const Box& target, const std::vector<Box>& obstacles)
{
    return route_edge(source, target, obstacles, std::nullopt, std::nullopt);
}

namespace {

    /// route_edge; `keep_ends` false routes as if the line's own boxes were not in its way (a
    /// caller that has put them among the obstacles already).
    std::vector<Point> route_between(const Box& source, const Box& target,
        const std::vector<Box>& obstacles, std::optional<PortSide> source_side,
        std::optional<PortSide> target_side, bool keep_ends)
    {
        auto to_side = [](PortSide p) {
            return p == PortSide::North ? Side::North
                : p == PortSide::South  ? Side::South
                : p == PortSide::East   ? Side::East
                                        : Side::West;
        };
        std::optional<std::vector<Point>> best;
        auto fs = facing(source, target);
        auto ft = facing(target, source);
        std::vector<Side> ss = source_side ? std::vector<Side> { to_side(*source_side) }
                                           : std::vector<Side> { fs[0], fs[1] };
        std::vector<Side> ts = target_side ? std::vector<Side> { to_side(*target_side) }
                                           : std::vector<Side> { ft[0], ft[1] };
        // A line held to a side (a port's) where shapes stand closer than the margin, so that a
        // stub of its falls in another shape's margin, also tries narrower ones, each at a bend's
        // cost, rather than going a long way round or straight through them. Any other line keeps
        // the full margin.
        const Box source_margin = source.inflated(kRouteMargin - 1),
                  target_margin = target.inflated(kRouteMargin - 1);
        auto boxed_in = [&] {
            for (Side s : ss) {
                for (Side t : ts) {
                    for (Point p : { stub(port_of(source, s), s), stub(port_of(target, t), t) }) {
                        // The other end boxes a stub in as much as any shape does, when the line
                        // keeps clear of it (at the cost of searching the narrower margins too).
                        if (keep_ends
                            && (source_margin.contains_strictly(p)
                                || target_margin.contains_strictly(p))) {
                            return true;
                        }
                        for (const auto& o : obstacles) {
                            if (o.inflated(kRouteMargin - 1).contains_strictly(p)) {
                                return true;
                            }
                        }
                    }
                }
            }
            return false;
        };
        const bool narrower = (source_side || target_side) && boxed_in();
        double best_cost = kInf;
        // The line's own ends are in its way too: without them it could run through the target to a
        // port on its far side, or out of the source's back. Each end keeps the widest clearance up
        // to the margin that leaves the other end's stub outside it; an end that holds the stub
        // (the boxes overlap, or one holds the other) is no obstacle. Only a line with no way round
        // its ends at all, through every pair of sides, is routed as if they were not there.
        auto search = [&](bool keep_ends_clear, bool last_resort) {
            double penalty = 0;
            for (double margin : { kRouteMargin, kRouteMargin / 2, kRouteMargin / 4 }) {
                for (Side s : ss) {
                    for (Side t : ts) {
                        Point a = port_of(source, s);
                        Point b = port_of(target, t);
                        // No path beats its length and the bends its sides force; one that cannot
                        // beat the best is not searched.
                        if (std::fabs(a.x - b.x) + std::fabs(a.y - b.y)
                                + kBendCost * min_bends(a, b) + penalty
                            >= best_cost) {
                            continue;
                        }
                        const Point from = stub(a, s, margin), to = stub(b, t, margin);
                        std::array<EndBlock, 2> ends { };
                        std::size_t n = 0;
                        auto keep_clear = [&](const Box& end, Point other_stub) {
                            for (double c : { margin, margin / 2, margin / 4, 0.0 }) {
                                if (!block_of(end, c).contains_strictly(other_stub)) {
                                    ends[n++] = { end, c };
                                    return;
                                }
                            }
                        };
                        if (keep_ends_clear) {
                            keep_clear(source, to);
                            keep_clear(target, from);
                            // A pair whose stub lies in the other end can only cross it: it is left
                            // to the search without the ends, so that it does not beat a pair that
                            // keeps both clear.
                            if (n < 2) {
                                continue;
                            }
                        }
                        auto middle = shortest_orthogonal_by(
                            from, to, obstacles, margin, std::span(ends.data(), n));
                        if (!middle) {
                            continue;
                        }
                        std::vector<Point> joined { a };
                        joined.insert(joined.end(), middle->begin(), middle->end());
                        joined.push_back(b);
                        auto path = simplify(joined);
                        const double cost = path_cost(path) + penalty;
                        if (cost < best_cost) {
                            best_cost = cost;
                            best = std::move(path);
                        }
                    }
                }
                // The search through the ends is a last resort: the full margin only.
                if (!narrower || last_resort) {
                    break;
                }
                penalty += kBendCost;
            }
        };
        search(keep_ends, false);
        if (!best && keep_ends) {
            search(false, true);
        }
        if (best) {
            return *best;
        }
        Point a = port_of(source, ss.front());
        Point b = port_of(target, ts.front());
        return simplify({ a, { a.x, b.y }, b });
    }

} // namespace

std::vector<Point> route_edge(const Box& source, const Box& target,
    const std::vector<Box>& obstacles, std::optional<PortSide> source_side,
    std::optional<PortSide> target_side)
{
    return route_between(source, target, obstacles, source_side, target_side, true);
}

std::vector<Point> route_line(const LayoutEdge& e, const Box& source, const Box& target,
    const std::vector<Box>& obstacles, std::optional<PortSide> source_side,
    std::optional<PortSide> target_side)
{
    const bool source_limit = is_loop_port(e.source_port),
               target_limit = is_loop_port(e.target_port);
    if (!source_limit && !target_limit) {
        return route_edge(source, target, obstacles, source_side, target_side);
    }
    if (source_limit) {
        source_side = loop_port_side(*e.source_port);
    }
    if (target_limit) {
        target_side = loop_port_side(*e.target_port);
    }
    std::vector<Box> around = obstacles;
    around.push_back(source);
    around.push_back(target);
    return route_between(source, target, around, source_side, target_side, false);
}

Box label_on_route(const std::vector<Point>& points, Size size, const std::vector<Box>& obstacles)
{
    struct Segment {
        Point a, b;
        double len;
    };
    std::vector<Segment> segments;
    for (std::size_t i = 1; i < points.size(); ++i) {
        segments.push_back({ points[i - 1], points[i],
            std::hypot(points[i].x - points[i - 1].x, points[i].y - points[i - 1].y) });
    }
    std::stable_sort(segments.begin(), segments.end(),
        [](const Segment& p, const Segment& q) { return q.len < p.len; });
    auto box_for = [&](const Segment& s) {
        return Box { (s.a.x + s.b.x) / 2 - size.width / 2, (s.a.y + s.b.y) / 2 - size.height / 2,
            size.width, size.height };
    };
    auto clear = [&](const Box& l) {
        return std::none_of(
            obstacles.begin(), obstacles.end(), [&](const Box& o) { return l.overlaps(o); });
    };
    if (segments.empty()) {
        double px = points.empty() ? 0 : points[0].x;
        double py = points.empty() ? 0 : points[0].y;
        return { px - size.width / 2, py - size.height / 2, size.width, size.height };
    }
    for (const auto& s : segments) {
        Box b = box_for(s);
        if (clear(b)) {
            return b;
        }
    }
    return box_for(segments.front());
}

} // namespace dd
