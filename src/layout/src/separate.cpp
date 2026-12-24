// Lines that run along one another are drawn side by side.
//
// Each engine routes a line on its own (fixed, the lines the layered engine routes after its
// channels, and the trunk lines from one box share), so two lines can run on the same track for a
// stretch, and the reader cannot tell which goes where. This pass finds every stretch where the
// straight runs of two or more lines lie on one track, orders those runs so that the lines cross
// each other as little as possible where they leave it, and spreads them across the track a gap
// apart, centred on it. A run keeps its direction, so parallel lines stay parallel: only the
// bends at its two ends move, along the runs before and after it.
//
// It is the nudging step of orthogonal connector routing (Wybrow, Marriott and Stuckey, "Orthogonal
// Connector Routing", Graph Drawing 2009, as libavoid does it), without its solver: each run takes
// the lowest slot across the track clear of the runs it overlaps and on its side of them. Where
// that order makes a long track too wide for the room the runs have, the runs take the lowest
// clear slots along the track instead, as wide as the deepest pile of overlapping runs.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "diadraw/base/json.hpp"
#include "diadraw/layout/layout.hpp"

namespace dd {

namespace {
    // The names of this pass have a namespace of their own: unity builds merge the anonymous
    // namespaces of the sources of one target.
    namespace parallel_lines {

        /// Coordinates closer than this lie on one track.
        constexpr double kSameTrack = 0.5;
        /// Runs that share less than this along the track only touch: they are not drawn on one
        /// another. A run before or after a moved one keeps at least this length.
        constexpr double kMinShared = 1;

        /// The straight, axis-aligned run of one line between two of its points.
        struct TrackRun {
            std::size_t line; ///< index into the lines
            std::size_t first; ///< index of the run's first point; it ends at first + 1
            double at; ///< the constant coordinate (x of a vertical run, y of a horizontal one)
            double lo, hi; ///< its extent along the track

            /// Whether the two runs share at least kMinShared of the track.
            [[nodiscard]] bool overlaps(const TrackRun& b) const;
        };

        /// One line: its points as it is spread, and what may move at its ends.
        struct TrackLine {
            const std::string* id;
            std::vector<Point> points; ///< simplified
            const Box* from
                = nullptr; ///< the box its first point lies on, when that end may move along it
            const Box* to = nullptr; ///< the same for its last point
            bool held = false; ///< a line an exclusive arc crosses stays as routed
            bool changed = false;

            /// Whether run `r` of this line may move across its track by `by`: an end of the line
            /// moves only along a side of its box and stays on it, and the runs before and after it
            /// keep their direction and some length.
            [[nodiscard]] bool may_move(const TrackRun& r, double by, bool vertical) const;
            /// The way a line turns off its run at the run's point `end` (first or first + 1): -1
            /// towards lower coordinates across the track, +1 towards higher, 0 where it ends
            /// there.
            [[nodiscard]] int turn_off(const TrackRun& r, std::size_t end, bool vertical) const;
        };

        double along_track(Point p, bool vertical) { return vertical ? p.y : p.x; }
        double across_track(Point p, bool vertical) { return vertical ? p.x : p.y; }
        double& across_track(Point* p, bool vertical) { return vertical ? p->x : p->y; }

        int TrackLine::turn_off(const TrackRun& r, std::size_t end, bool vertical) const
        {
            std::size_t beyond;
            if (end == r.first) {
                if (r.first == 0) {
                    return 0;
                }
                beyond = r.first - 1;
            } else {
                if (end + 1 >= points.size()) {
                    return 0;
                }
                beyond = end + 1;
            }
            double d = across_track(points[beyond], vertical) - r.at;
            return d > kSameTrack ? 1 : d < -kSameTrack ? -1 : 0;
        }

        /// How many times `a` and `b` would cross where they leave their shared track, with `a`
        /// drawn on the lower side of it and `b` on the higher: a line that turns across the
        /// other's side before the other's run ends crosses it.
        int crossings_below(
            std::span<const TrackLine> lines, const TrackRun& a, const TrackRun& b, bool vertical)
        {
            int n = 0;
            for (std::size_t end : { a.first, a.first + 1 }) {
                double p = along_track(lines[a.line].points[end], vertical);
                if (lines[a.line].turn_off(a, end, vertical) > 0 && p > b.lo + kSameTrack
                    && p < b.hi - kSameTrack) {
                    ++n;
                }
            }
            for (std::size_t end : { b.first, b.first + 1 }) {
                double p = along_track(lines[b.line].points[end], vertical);
                if (lines[b.line].turn_off(b, end, vertical) < 0 && p > a.lo + kSameTrack
                    && p < a.hi - kSameTrack) {
                    ++n;
                }
            }
            return n;
        }

        bool TrackRun::overlaps(const TrackRun& b) const
        {
            return std::min(hi, b.hi) - std::max(lo, b.lo) >= kMinShared;
        }

        bool TrackLine::may_move(const TrackRun& r, double by, bool vertical) const
        {
            if (by == 0) {
                return true;
            }
            if (held) {
                return false;
            }
            const auto& pts = points;
            auto end_stays = [&](const Box* box, Point p) {
                if (!box) {
                    return false;
                }
                // The end's run leaves the box across one of its sides: an end on a side its run
                // lies along would move into the box.
                const double a = along_track(p, vertical), start = vertical ? box->y : box->x,
                             end = start + (vertical ? box->height : box->width);
                if (std::fabs(a - start) > kSameTrack && std::fabs(a - end) > kSameTrack) {
                    return false;
                }
                double v = across_track(p, vertical) + by;
                return vertical ? v > box->x && v < box->x + box->width
                                : v > box->y && v < box->y + box->height;
            };
            if (r.first == 0 && !end_stays(from, pts.front())) {
                return false;
            }
            if (r.first + 2 == pts.size() && !end_stays(to, pts.back())) {
                return false;
            }
            // A neighbour of the run runs across the track (or slantwise): its moved end must stay
            // on the same side of its other end, kMinShared away, or the line would double back.
            auto keeps = [&](std::size_t moved, std::size_t other) {
                double moved_at = across_track(pts[moved], vertical),
                       other_at = across_track(pts[other], vertical);
                return (other_at - moved_at) * (other_at - (moved_at + by)) > 0
                    && std::fabs(other_at - (moved_at + by)) >= kMinShared;
            };
            if (r.first > 0 && !keeps(r.first, r.first - 1)) {
                return false;
            }
            if (r.first + 2 < pts.size() && !keeps(r.first + 1, r.first + 2)) {
                return false;
            }
            return true;
        }

        /// The slots across the track of a bundle's runs, from 0. Runs that overlap take different
        /// slots, each the lowest clear of those already placed; with `ordered`, a run that is
        /// better drawn below another it overlaps (it crosses it less where they part) also takes a
        /// lower slot than that one, so the order can make a bundle wider than its deepest pile.
        std::vector<int> slots_of(std::span<const TrackLine> lines,
            std::span<const TrackRun> bundle,
            const std::vector<std::pair<std::size_t, std::size_t>>& pairs, bool ordered,
            bool vertical)
        {
            const std::size_t n = bundle.size();
            std::vector<std::vector<std::size_t>> others(n),
                above(n); // overlapping runs; those it goes below
            std::vector<int> waiting(n, 0); // runs it must go above, not yet placed
            for (auto [i, j] : pairs) {
                others[i].push_back(j);
                others[j].push_back(i);
                if (!ordered) {
                    continue;
                }
                const int ij = crossings_below(lines, bundle[i], bundle[j], vertical);
                const int ji = crossings_below(lines, bundle[j], bundle[i], vertical);
                if (ij == ji) {
                    continue;
                }
                auto [low, high] = ij < ji ? std::pair { i, j } : std::pair { j, i };
                above[low].push_back(high);
                ++waiting[high];
            }
            // Placed in an order where a run comes after those it must go above: the lowest line
            // first among those ready, so the same drawing always spreads the same way. Unordered,
            // along the track (the bundle is sorted by lo), where first-fit is as narrow as the
            // deepest pile. A cycle of preferences (rare) is broken by placing the first unplaced
            // run along the track, without waiting for those it was to go above.
            auto later = [&](std::size_t x, std::size_t y) {
                if (!ordered) {
                    return x > y;
                }
                return bundle[x].line != bundle[y].line ? bundle[x].line > bundle[y].line
                                                        : bundle[x].lo > bundle[y].lo;
            };
            std::vector<std::size_t> ready;
            std::vector<bool> placed(n, false);
            for (std::size_t i = 0; i < n; ++i) {
                if (waiting[i] == 0) {
                    ready.push_back(i);
                }
            }
            std::make_heap(ready.begin(), ready.end(), later);
            std::vector<int> slot(n, 0),
                lowest(n, 0); // lowest: the slot above those it must go above
            std::vector<char> used;
            for (std::size_t done = 0, next_unplaced = 0; done < n; ++done) {
                std::size_t i;
                if (!ready.empty()) {
                    std::pop_heap(ready.begin(), ready.end(), later);
                    i = ready.back();
                    ready.pop_back();
                } else {
                    while (placed[next_unplaced]) {
                        ++next_unplaced;
                    }
                    i = next_unplaced; // in a cycle: placed without waiting for the rest of it
                }
                placed[i] = true;
                used.assign(others[i].size() + 1, 0);
                for (std::size_t o : others[i]) {
                    if (placed[o] && o != i && slot[o] >= lowest[i]
                        && slot[o] - lowest[i] < static_cast<int>(used.size())) {
                        used[static_cast<std::size_t>(slot[o] - lowest[i])] = 1;
                    }
                }
                slot[i] = lowest[i]
                    + static_cast<int>(std::find(used.begin(), used.end(), 0) - used.begin());
                for (std::size_t h : above[i]) {
                    lowest[h] = std::max(lowest[h], slot[i] + 1);
                    if (!placed[h] && --waiting[h] == 0) {
                        ready.push_back(h);
                        std::push_heap(ready.begin(), ready.end(), later);
                    }
                }
            }
            return slot;
        }

        /// The offset of each run across the track for its slot, centred on the track, or held
        /// round the one run that may not move; nothing when two runs are held or a run may not
        /// move that far.
        std::optional<std::vector<double>> offsets_of(std::span<const TrackLine> lines,
            std::span<const TrackRun> bundle, const std::vector<int>& slot, double gap,
            bool vertical)
        {
            const std::size_t n = bundle.size();
            const int top = *std::max_element(slot.begin(), slot.end());
            std::vector<double> offset(n);
            for (std::size_t i = 0; i < n; ++i) {
                offset[i] = (slot[i] - top / 2.0) * gap;
            }
            std::optional<double> shift;
            for (std::size_t i = 0; i < n; ++i) {
                if (!lines[bundle[i].line].may_move(
                        bundle[i], offset[i] + shift.value_or(0), vertical)) {
                    if (shift) {
                        return std::nullopt; // held at two places
                    }
                    shift = -offset[i];
                }
            }
            if (shift) {
                for (std::size_t i = 0; i < n; ++i) {
                    offset[i] += *shift;
                    if (!lines[bundle[i].line].may_move(bundle[i], offset[i], vertical)) {
                        return std::nullopt;
                    }
                }
            }
            return offset;
        }

        /// Spreads one bundle (runs on one track, sorted by `lo`, each overlapping one before it)
        /// across the track: in the order that crosses least where it fits, else as narrow as it
        /// can be, else not at all.
        void spread_bundle(
            std::span<TrackLine> lines, std::span<const TrackRun> bundle, double gap, bool vertical)
        {
            const std::size_t n = bundle.size();
            // The pairs that overlap. Sorted by lo, the runs after i that overlap it come first.
            std::vector<std::pair<std::size_t, std::size_t>> pairs;
            for (std::size_t i = 0; i < n; ++i) {
                for (std::size_t j = i + 1; j < n && bundle[j].lo <= bundle[i].hi - kMinShared;
                    ++j) {
                    if (bundle[i].overlaps(bundle[j])) {
                        pairs.emplace_back(i, j);
                    }
                }
            }
            if (pairs.empty()) {
                return;
            }
            std::optional<std::vector<double>> offset;
            for (bool ordered : { true, false }) {
                offset = offsets_of(lines, bundle,
                    slots_of(lines, bundle, pairs, ordered, vertical), gap, vertical);
                if (offset) {
                    break;
                }
            }
            if (!offset) {
                return;
            }
            for (std::size_t i = 0; i < n; ++i) {
                const double by = (*offset)[i];
                if (by == 0) {
                    continue;
                }
                TrackLine& line = lines[bundle[i].line];
                for (std::size_t p : { bundle[i].first, bundle[i].first + 1 }) {
                    double& v = across_track(&line.points[p], vertical);
                    v = round2(v + by);
                }
                line.changed = true;
            }
        }

        /// Spreads every bundle of runs in one direction.
        void spread_tracks(std::span<TrackLine> lines, double gap, bool vertical)
        {
            std::vector<TrackRun> runs;
            for (std::size_t l = 0; l < lines.size(); ++l) {
                const auto& pts = lines[l].points;
                for (std::size_t i = 0; i + 1 < pts.size(); ++i) {
                    Point a = pts[i], b = pts[i + 1];
                    if (std::fabs(across_track(a, vertical) - across_track(b, vertical)) >= 0.01) {
                        continue; // across or slanted
                    }
                    double from = along_track(a, vertical), to = along_track(b, vertical);
                    runs.push_back({ l, i, across_track(a, vertical), std::min(from, to),
                        std::max(from, to) });
                }
            }
            std::sort(runs.begin(), runs.end(),
                [](const TrackRun& a, const TrackRun& b) { return a.at < b.at; });
            std::vector<std::size_t> seen(
                lines.size(), 0); // the bundle a line was last seen in, plus one
            std::size_t bundles = 0;
            for (std::size_t i = 0; i < runs.size();) {
                // One track: runs within kSameTrack of its first.
                std::size_t j = i;
                while (j < runs.size() && runs[j].at - runs[i].at <= kSameTrack) {
                    ++j;
                }
                auto track = std::span(runs).subspan(i, j - i);
                std::sort(track.begin(), track.end(),
                    [](const TrackRun& a, const TrackRun& b) { return a.lo < b.lo; });
                // Bundles: runs chained by overlaps along the track.
                for (std::size_t k = 0; k < track.size();) {
                    std::size_t m = k + 1;
                    double reach = track[k].hi;
                    while (m < track.size() && track[m].lo <= reach - kMinShared) {
                        reach = std::max(reach, track[m].hi);
                        ++m;
                    }
                    if (m - k > 1) {
                        // A line that doubles back on itself along the track stays as it is.
                        ++bundles;
                        bool distinct = true;
                        for (std::size_t r = k; r < m && distinct; ++r) {
                            distinct = seen[track[r].line] != bundles;
                            seen[track[r].line] = bundles;
                        }
                        if (distinct) {
                            spread_bundle(lines, track.subspan(k, m - k), gap, vertical);
                        }
                    }
                    k = m;
                }
                i = j;
            }
        }

        /// Puts back the tips of a `perpendicular` line's stubs (EdgeRoute::stubs) that `simplify`
        /// dropped where a stub ran on in line with the run after it: `routed` is the line as
        /// routed, with its stubs as its first and last segments, `kept` its points as simplified,
        /// and `points` the line as spread, point for point with `kept`. A tip `simplify` kept is a
        /// point of the line already, wherever the spread moved it.
        void restore_stubs(std::vector<Point>& points, const std::vector<Point>& routed,
            const std::vector<Point>& kept)
        {
            if (routed.size() < 4 || points.size() < 2 || kept.size() != points.size()) {
                return;
            }
            auto tip = [](Point end, Point toward, double length) {
                double dx = toward.x - end.x, dy = toward.y - end.y, d = std::hypot(dx, dy);
                return Point { round2(end.x + dx / d * length), round2(end.y + dy / d * length) };
            };
            auto length_of = [](Point a, Point b) { return std::hypot(b.x - a.x, b.y - a.y); };
            const double first = length_of(routed[0], routed[1]);
            const double last = length_of(routed[routed.size() - 2], routed.back());
            const bool first_dropped = kept[1] != routed[1];
            const bool last_dropped = kept[kept.size() - 2] != routed[routed.size() - 2];
            if (first_dropped && first > 0
                && length_of(points[0], points[1]) > first + kSameTrack) {
                points.insert(points.begin() + 1, tip(points[0], points[1], first));
            }
            const std::size_t n = points.size();
            if (last_dropped && last > 0
                && length_of(points[n - 1], points[n - 2]) > last + kSameTrack) {
                points.insert(points.end() - 1, tip(points[n - 1], points[n - 2], last));
            }
        }

        /// Moves a label that sits by one of a line's runs across with it: `was` and `now` are the
        /// line's points before and after, point for point.
        void carry_label(Box& label, const std::vector<Point>& was, const std::vector<Point>& now)
        {
            Point c = label.center();
            std::size_t best = 0;
            double nearest = std::numeric_limits<double>::infinity();
            for (std::size_t i = 0; i + 1 < was.size(); ++i) {
                if (double d = c.distance_to_segment(was[i], was[i + 1]); d < nearest) {
                    nearest = d;
                    best = i;
                }
            }
            if (best + 1 >= now.size()) {
                return;
            }
            const double dx0 = now[best].x - was[best].x, dx1 = now[best + 1].x - was[best + 1].x;
            const double dy0 = now[best].y - was[best].y, dy1 = now[best + 1].y - was[best + 1].y;
            if (dx0 == dx1 && dx0 != 0) {
                label.x = round2(label.x + dx0);
            }
            if (dy0 == dy1 && dy0 != 0) {
                label.y = round2(label.y + dy0);
            }
        }

    } // namespace parallel_lines
} // namespace

void separate_parallel_lines(Geometry& geometry, const LayoutGraph& graph,
    const std::set<std::string, std::less<>>& outlined, double gap)
{
    using namespace parallel_lines;
    if (gap <= 0) {
        return;
    }
    // An end may move along a side of an unturned box whose outline is the box: a round or
    // turned shape's end lies on its outline, which a sideways move would leave.
    auto square_box = [&](const std::string& id, Point end) -> const Box* {
        const Box* b = geometry.nodes.find(id);
        if (!b || outlined.contains(id) || geometry.rotations.contains(id)) {
            return nullptr;
        }
        const bool on_side = std::fabs(end.x - b->x) <= kSameTrack
            || std::fabs(end.x - b->x - b->width) <= kSameTrack
            || std::fabs(end.y - b->y) <= kSameTrack
            || std::fabs(end.y - b->y - b->height) <= kSameTrack;
        return on_side ? b : nullptr;
    };
    std::vector<Point> crossings; // where exclusive arcs cross their lines
    for (const auto& id : geometry.arcs.keys()) {
        for (const Point& p : geometry.arcs.find(id)->crossings) {
            crossings.push_back(p);
        }
    }

    std::vector<TrackLine> lines;
    lines.reserve(graph.edges.size());
    for (const auto& e : graph.edges) {
        const EdgeRoute* route = geometry.edges.find(e.id);
        if (!route || route->points.size() < 2) {
            continue;
        }
        TrackLine line { &e.id, simplify(route->points) };
        if (line.points.size() < 2) {
            continue;
        }
        // An end at a port moves along the port's own outer side (its box, not its owner's), as
        // an end at a box does along the box's. An end at a table's row stays level with the
        // row's middle.
        if (!e.source_row) {
            line.from = square_box(e.source_port ? *e.source_port : e.source, line.points.front());
        }
        if (!e.target_row) {
            line.to = square_box(e.target_port ? *e.target_port : e.target, line.points.back());
        }
        for (const Point& p : crossings) {
            for (std::size_t i = 0; i + 1 < line.points.size() && !line.held; ++i) {
                line.held = p.distance_to_segment(line.points[i], line.points[i + 1]) <= kSameTrack;
            }
        }
        lines.push_back(std::move(line));
    }
    // Horizontal runs first, then vertical ones from the points as the first pass left them.
    spread_tracks(lines, gap, false);
    spread_tracks(lines, gap, true);

    for (auto& line : lines) {
        if (!line.changed) {
            continue;
        }
        const EdgeRoute& route = *geometry.edges.find(*line.id);
        EdgeRoute spread { std::move(line.points), route.label, route.stubs, route.points };
        if (spread.label || spread.stubs) {
            const std::vector<Point> kept = simplify(route.points);
            if (spread.label) {
                carry_label(*spread.label, kept, spread.points);
            }
            if (spread.stubs) {
                restore_stubs(spread.points, route.points, kept);
            }
        }
        geometry.edges.set(*line.id, std::move(spread));
    }
}

} // namespace dd
