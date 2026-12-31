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
#include <tuple>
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
        /// A bundle that does not fit is tried this many times closer, the last at the gap
        /// kMinParallelLineGap is of kParallelLineGap.
        constexpr int kSqueezeSteps = 4;
        /// How much further from a fan's end a line turns than a slanted line of the fan that
        /// reaches further out to the same side.
        constexpr double kFanStep = kPerpendicularStub / 2;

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
            bool stubs = false; ///< a `perpendicular` line's: its first and last runs keep a stub
            bool from_port = false,
                 to_port = false; ///< whether its first or last point is at a port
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

        /// Where a point is along a track: its y on a vertical one, its x on a horizontal one.
        double along_track(Point p, bool vertical) { return vertical ? p.y : p.x; }
        /// Where a point is across a track: its x on a vertical one, its y on a horizontal one.
        double across_track(Point p, bool vertical) { return vertical ? p.x : p.y; }
        /// The same, to change.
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
        /// other's side before the other's run ends crosses it, and so do two that turn toward
        /// each other's side at the same place, or toward the same side there with the outer one
        /// going on more steeply than the inner one, further along the track for each pixel across
        /// it (a slanted segment outside a right-angled turn).
        int crossings_below(
            std::span<const TrackLine> lines, const TrackRun& a, const TrackRun& b, bool vertical)
        {
            // How `r` turns off where it ends at `p`, if it does: which way across the track, and
            // how steeply it goes on (how far on along the track per pixel across).
            struct Turn {
                int way;
                double steep;
            };
            auto turn_at = [&](const TrackRun& r, double p) -> std::optional<Turn> {
                const TrackLine& line = lines[r.line];
                for (std::size_t end : { r.first, r.first + 1 }) {
                    const Point at = line.points[end];
                    if (std::fabs(along_track(at, vertical) - p) > kSameTrack) {
                        continue;
                    }
                    const int way = line.turn_off(r, end, vertical);
                    if (way == 0) {
                        continue;
                    }
                    const Point next = line.points[end == r.first ? end - 1 : end + 1];
                    const double on
                        = (along_track(next, vertical) - p) * (p >= (r.lo + r.hi) / 2 ? 1 : -1);
                    return Turn { way, on / std::fabs(across_track(next, vertical) - r.at) };
                }
                return std::nullopt;
            };
            auto inside = [](const TrackRun& r, double p) {
                return p > r.lo + kSameTrack && p < r.hi - kSameTrack;
            };
            int n = 0;
            for (std::size_t end : { a.first, a.first + 1 }) {
                const double p = along_track(lines[a.line].points[end], vertical);
                if (lines[a.line].turn_off(a, end, vertical) <= 0) {
                    continue;
                }
                if (inside(b, p)) {
                    ++n;
                } else if (auto other = turn_at(b, p)) {
                    const auto own = turn_at(a, p);
                    if (other->way < 0 || (own && own->steep < other->steep)) {
                        ++n;
                    }
                }
            }
            for (std::size_t end : { b.first, b.first + 1 }) {
                const double p = along_track(lines[b.line].points[end], vertical);
                if (lines[b.line].turn_off(b, end, vertical) >= 0) {
                    continue;
                }
                if (inside(a, p)) {
                    ++n;
                } else if (auto other = turn_at(a, p); other && other->way < 0) {
                    const auto own = turn_at(b, p);
                    if (own && own->steep < other->steep) {
                        ++n;
                    }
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
            // A bundle too wide for the side its ends move along (most often a port's, which holds
            // four lines kParallelLineGap apart) is drawn closer, down to kMinParallelLineGap for
            // the default gap. The slots depend on the order only, not on the gap.
            // The ordered slots fit at the full gap in nearly every bundle: the unordered ones are
            // built only once a step needs them.
            const std::vector<int> ordered = slots_of(lines, bundle, pairs, true, vertical);
            std::optional<std::vector<int>> unordered;
            constexpr double kClosest = kMinParallelLineGap / kParallelLineGap;
            std::optional<std::vector<double>> offset;
            for (int step = 0; step <= kSqueezeSteps && !offset; ++step) {
                const double closer = gap * (1 - step * (1 - kClosest) / kSqueezeSteps);
                offset = offsets_of(lines, bundle, ordered, closer, vertical);
                if (!offset) {
                    if (!unordered) {
                        unordered = slots_of(lines, bundle, pairs, false, vertical);
                    }
                    offset = offsets_of(lines, bundle, *unordered, closer, vertical);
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

        /// One end of a line in a fan: the lines that leave one point (a port's middle, a side's)
        /// the same way, then turn to one side or the other.
        struct FanEnd {
            Point at; ///< the fan's point
            Point way; ///< a unit vector along an axis, the way out of it
            std::size_t line;
            bool front; ///< the line's first point is the fan's; else its last
            double out; ///< how far from the fan's point the line turns
            double reach; ///< how far to the side it then goes, on its next segment
            int side; ///< which side it turns to: -1 or +1
            bool slanted; ///< its next segment slants, as one out of a `perpendicular` stub does
            bool port; ///< the fan's point is a port's
            /// The furthest out its turn may move: a line whose next segment runs square to the
            /// way out and then on out may turn anywhere along its first run, as long as the run
            /// after the turn keeps kPerpendicularStub; 0 for one whose turn may not move.
            double furthest = 0;
        };

        /// The points of `line` from the end `front` names, by index from that end.
        Point& from_end(TrackLine& line, bool front, std::size_t k)
        {
            return line.points[front ? k : line.points.size() - 1 - k];
        }

        /// The end of `line` that `front` names as an end of a fan, if it leaves its first point
        /// along an axis and then turns to a side.
        std::optional<FanEnd> fan_end(TrackLine& line, std::size_t index, bool front)
        {
            const std::size_t n = line.points.size();
            if (n < 3) {
                return std::nullopt;
            }
            const Point p0 = from_end(line, front, 0), p1 = from_end(line, front, 1),
                        p2 = from_end(line, front, 2);
            const double dx = p1.x - p0.x, dy = p1.y - p0.y;
            if ((std::fabs(dx) > kSameTrack) == (std::fabs(dy) > kSameTrack)) {
                return std::nullopt; // slanted, or no first run
            }
            const Point way = std::fabs(dx) > kSameTrack ? Point { dx > 0 ? 1.0 : -1.0, 0 }
                                                         : Point { 0, dy > 0 ? 1.0 : -1.0 };
            // The next segment, along the way out and to the side (the way turned a quarter).
            const double along = (p2.x - p1.x) * way.x + (p2.y - p1.y) * way.y;
            const double across = (p2.x - p1.x) * -way.y + (p2.y - p1.y) * way.x;
            if (std::fabs(across) <= kSameTrack) {
                return std::nullopt;
            }
            FanEnd end { p0, way, index, front, std::fabs(dx) + std::fabs(dy), std::fabs(across),
                across > 0 ? 1 : -1, std::fabs(along) > kSameTrack,
                front ? line.from_port : line.to_port };
            // A `perpendicular` line's turn moves only where it runs on past its stub's tip.
            const bool past_stub = !line.stubs || end.out > kPerpendicularStub + kSameTrack;
            if (!end.slanted && n >= 4 && !line.held && past_stub) {
                const Point p3 = from_end(line, front, 3);
                const double on = (p3.x - p2.x) * way.x + (p3.y - p2.y) * way.y;
                const double aside = (p3.x - p2.x) * -way.y + (p3.y - p2.y) * way.x;
                if (on > kSameTrack && std::fabs(aside) <= kSameTrack) {
                    end.furthest = end.out + on - kPerpendicularStub;
                }
            }
            return end;
        }

        /// Lines that leave one point and turn to the same side cross unless the one that reaches
        /// further turns first. A slanted segment out of a `perpendicular` stub turns where its
        /// stub ends, but a right-angled line can turn anywhere along its first run. In a fan out
        /// of a port or with a slanted line, a right-angled turn moves out to the furthest turn of
        /// the lines that reach further, kFanStep past a slanted one's, or kFanStep before the
        /// turn of a slanted line that reaches less far, while that keeps it clear of the boxes.
        /// Right-angled turns at the same place are left to the spread, which orders them.
        void stagger_fans(std::span<TrackLine> lines, const OrderedMap<Box>& boxes)
        {
            std::vector<FanEnd> ends;
            for (std::size_t l = 0; l < lines.size(); ++l) {
                for (bool front : { true, false }) {
                    if (auto end = fan_end(lines[l], l, front)) {
                        ends.push_back(*end);
                    }
                }
            }
            // Fans: ends the same way out of one point, found by sorting on kSameTrack cells (the
            // ends at one port or side share their point exactly). The line and the end break
            // ties, so the same drawing always gives the same order.
            auto key = [](const FanEnd& e) {
                return std::tuple { e.way.x, e.way.y, std::round(e.at.x / kSameTrack),
                    std::round(e.at.y / kSameTrack), e.line, e.front };
            };
            std::sort(ends.begin(), ends.end(),
                [&](const FanEnd& a, const FanEnd& b) { return key(a) < key(b); });
            std::vector<bool> moved(lines.size(), false);
            std::vector<double> before;
            for (std::size_t first = 0; first < ends.size();) {
                std::size_t last = first + 1;
                while (last < ends.size() && ends[last].way == ends[first].way
                    && std::fabs(ends[last].at.x - ends[first].at.x) <= kSameTrack
                    && std::fabs(ends[last].at.y - ends[first].at.y) <= kSameTrack) {
                    ++last;
                }
                const auto fan = std::span(ends).subspan(first, last - first);
                first = last;
                // Only fans out of a port, or with a slanted line: the engines order the turns of
                // the right-angled lines they route out of one side themselves.
                if (fan.size() < 2 || std::none_of(fan.begin(), fan.end(), [](const FanEnd& e) {
                        return e.slanted || e.port;
                    })) {
                    continue;
                }
                // Furthest reach first.
                std::stable_sort(fan.begin(), fan.end(),
                    [](const FanEnd& a, const FanEnd& b) { return a.reach > b.reach; });
                const Point way = fan.front().way;
                for (int side : { -1, 1 }) {
                    // The furthest out each may turn and still turn before the slanted lines that
                    // reach less far: kFanStep before the nearest of their turns.
                    before.assign(fan.size(), std::numeric_limits<double>::infinity());
                    for (std::size_t i = fan.size() - 1; i-- > 0;) {
                        const FanEnd& next = fan[i + 1];
                        before[i] = before[i + 1];
                        if (next.side == side && next.slanted) {
                            before[i] = std::min(before[i], next.out - kFanStep);
                        }
                    }
                    double past = 0; // the nearest a line may turn without crossing those before
                    for (std::size_t i = 0; i < fan.size(); ++i) {
                        FanEnd& end = fan[i];
                        if (end.side != side) {
                            continue;
                        }
                        TrackLine& line = lines[end.line];
                        const double nearest = line.stubs ? kPerpendicularStub : kFanStep;
                        double want = end.out;
                        if (want > before[i] && before[i] >= nearest) {
                            want = before[i];
                        }
                        want = std::max(want, past);
                        if (want != end.out && end.furthest > 0 && want <= end.furthest
                            && !moved[end.line]) {
                            // The turn moves along the first run, as long as no new piece of the
                            // line runs into a box the line did not already cross there.
                            const Point p0 = from_end(line, end.front, 0);
                            const Point p1 = from_end(line, end.front, 1);
                            const Point p2 = from_end(line, end.front, 2);
                            const Point p3 = from_end(line, end.front, 3);
                            const double by = want - end.out;
                            const Point q1 { p1.x + way.x * by, p1.y + way.y * by };
                            const Point q2 { p2.x + way.x * by, p2.y + way.y * by };
                            const Box reach = Box { p1.x, p1.y, 0, 0 }
                                                  .united({ q1.x, q1.y, 0, 0 })
                                                  .united({ q2.x, q2.y, 0, 0 })
                                                  .united({ p2.x, p2.y, 0, 0 });
                            const Box around_turn = reach.inflated(1);
                            const bool clear
                                = std::none_of(boxes.begin(), boxes.end(), [&](const Box& b) {
                                      return b.overlaps(around_turn) && !b.crossed_by(p0, p1)
                                          && !b.crossed_by(p1, p2) && !b.crossed_by(p2, p3)
                                          && (b.crossed_by(p1, q1) || b.crossed_by(q1, q2)
                                              || b.crossed_by(q2, p2));
                                  });
                            if (clear) {
                                from_end(line, end.front, 1) = { round2(q1.x), round2(q1.y) };
                                from_end(line, end.front, 2) = { round2(q2.x), round2(q2.y) };
                                end.out = want;
                                moved[end.line] = true;
                                line.changed = true;
                            }
                        }
                        // A right-angled turn may share a place with the next (the spread orders
                        // them); a slanted one leaves room for the next to turn past it.
                        past = std::max(past, end.out + (end.slanted ? kFanStep : 0));
                    }
                }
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
    // The box of `id`, when `end` lies on one of its sides.
    auto box_at = [&](const std::string& id, Point end) -> const Box* {
        const Box* b = geometry.nodes.find(id);
        if (!b) {
            return nullptr;
        }
        const bool on_side = std::fabs(end.x - b->x) <= kSameTrack
            || std::fabs(end.x - b->x - b->width) <= kSameTrack
            || std::fabs(end.y - b->y) <= kSameTrack
            || std::fabs(end.y - b->y - b->height) <= kSameTrack;
        return on_side ? b : nullptr;
    };
    // A round or turned element's lines end on its outline, which a sideways move would leave. A
    // port's lines end on its box whatever its shape (place_ports), so they move along that.
    auto end_box = [&](const std::optional<std::string>& port, const std::string& element,
                       Point end) -> const Box* {
        if (port) {
            return box_at(*port, end);
        }
        return outlined.contains(element) || geometry.rotations.contains(element)
            ? nullptr
            : box_at(element, end);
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
        line.stubs = route->stubs;
        line.from_port = e.source_port.has_value();
        line.to_port = e.target_port.has_value();
        if (line.points.size() < 2) {
            continue;
        }
        // An end at a port moves along the port's own outer side (its box, not its owner's), as
        // an end at a box does along the box's. An end at a table's row stays level with the
        // row's middle.
        if (!e.source_row) {
            line.from = end_box(e.source_port, e.source, line.points.front());
        }
        if (!e.target_row) {
            line.to = end_box(e.target_port, e.target, line.points.back());
        }
        for (const Point& p : crossings) {
            for (std::size_t i = 0; i + 1 < line.points.size() && !line.held; ++i) {
                line.held = p.distance_to_segment(line.points[i], line.points[i + 1]) <= kSameTrack;
            }
        }
        lines.push_back(std::move(line));
    }
    stagger_fans(lines, geometry.nodes);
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
