// Stability of the layered engine across a small edit: the layout of a view, laid out again with
// its previous layout after one new node and two new lines, keeps the nodes it had in their
// layers, and moves them little.

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace stability_test {

using namespace dd;

namespace {

    /// mulberry32, as the TypeScript benchmark seeded its synthetic graphs and edits.
    class Random {
    public:
        explicit Random(std::uint32_t seed)
            : a_(seed)
        {
        }
        double operator()()
        {
            a_ += 0x6D2B79F5u;
            std::uint32_t t = a_;
            t = (t ^ (t >> 15)) * (t | 1u);
            t ^= t + (t ^ (t >> 7)) * (t | 61u);
            return static_cast<double>(t ^ (t >> 14)) / 4294967296.0;
        }
        std::size_t below(std::size_t n)
        {
            return static_cast<std::size_t>((*this)() * static_cast<double>(n));
        }

    private:
        std::uint32_t a_;
    };

    /// A layered, flowchart-like DAG as the benchmark's synthetic flows: `nodes` steps over about
    /// √n layers, each linked from one or two steps in earlier layers, a fifth of the lines
    /// labelled.
    std::string synthetic_flow(int nodes, std::uint32_t seed)
    {
        Random rnd(seed);
        const int layers = std::max(2, static_cast<int>(std::lround(std::sqrt(nodes))));
        std::vector<int> layer_of;
        std::string text = "model {\n";
        for (int i = 0; i < nodes; ++i) {
            layer_of.push_back(i == 0 ? 0 : 1 + static_cast<int>(rnd() * (layers - 1)));
            const char* kind = rnd() < 0.15 ? "decision" : "process";
            text += "  n" + std::to_string(i) + " = " + kind + " \"Step " + std::to_string(i)
                + "\"\n";
        }
        for (int i = 1; i < nodes; ++i) {
            std::vector<int> earlier;
            for (int j = 0; j < nodes; ++j) {
                if (layer_of[j] < layer_of[i]) {
                    earlier.push_back(j);
                }
            }
            const int links = rnd() < 0.3 ? 2 : 1;
            int last = -1;
            for (int k = 0; k < links && !earlier.empty(); ++k) {
                const int from = earlier[rnd.below(earlier.size())];
                const bool label = rnd() < 0.2;
                if (from == last) {
                    continue; // the same line twice
                }
                last = from;
                text += "  n" + std::to_string(from) + " -> n" + std::to_string(i)
                    + (label ? " \"yes\"" : "") + "\n";
            }
        }
        return text;
    }

    /// The benchmark's small edit: a new step after a random one, and a new line between two
    /// others.
    std::string edited(const std::string& model, int nodes, std::uint32_t seed)
    {
        Random rnd(seed);
        const auto anchor = rnd.below(static_cast<std::size_t>(nodes));
        const auto a = rnd.below(static_cast<std::size_t>(nodes));
        auto b = rnd.below(static_cast<std::size_t>(nodes - 1));
        if (b >= a) {
            ++b;
        }
        return model + "  added = process \"New step\"\n  n" + std::to_string(anchor)
            + " -> added\n  n" + std::to_string(a) + " -> n" + std::to_string(b) + "\n";
    }

    const char* kView = "}\nview all {\n  include *\n  layout layered direction down\n}\n";

    ResolvedView view_of(const std::string& source)
    {
        auto parsed = dsl::parse(source);
        for (const auto& d : parsed.diagnostics) {
            ADD_FAILURE() << d.message;
        }
        return dd::test::ok(resolve_view(parsed.model, "all"));
    }

    double median(std::vector<double> xs)
    {
        if (xs.empty()) {
            return 0;
        }
        std::nth_element(
            xs.begin(), xs.begin() + static_cast<std::ptrdiff_t>(xs.size() / 2), xs.end());
        return xs[xs.size() / 2];
    }

    /// Each node's row from the top: nodes whose boxes overlap down the page share one.
    std::map<std::string, int, std::less<>> rows(const Geometry& g)
    {
        std::vector<std::pair<std::string, Box>> boxes;
        for (const auto& id : g.nodes.keys()) {
            boxes.emplace_back(id, *g.nodes.find(id));
        }
        std::sort(boxes.begin(), boxes.end(),
            [](const auto& p, const auto& q) { return p.second.y < q.second.y; });
        std::map<std::string, int, std::less<>> row;
        int current = -1;
        double bottom = -1e18;
        for (const auto& [id, b] : boxes) {
            if (b.y >= bottom) {
                ++current;
                bottom = b.y + b.height;
            } else {
                bottom = std::max(bottom, b.y + b.height);
            }
            row[id] = current;
        }
        return row;
    }

    struct Change {
        double moved_rows
            = 0; ///< share of the shared nodes in another row, after the overall shift, %
        double drift = 0; ///< mean distance moved, after the overall shift, px
        double flips
            = 0; ///< share of node pairs whose order flipped, % (the benchmark's orderFlips)
        double crossings
            = 0; ///< proper crossings between the routes of different lines, after the edit
    };

    /// Proper crossings between segments of different routes (the benchmark's crossings).
    long crossings(const Geometry& g)
    {
        struct Seg {
            Point a, b;
            std::size_t edge;
        };
        std::vector<Seg> segs;
        std::size_t e = 0;
        for (const auto& r : g.edges) {
            for (std::size_t k = 1; k < r.points.size(); ++k) {
                segs.push_back({ r.points[k - 1], r.points[k], e });
            }
            ++e;
        }
        auto orient = [](Point p, Point q, Point r) {
            const double v = (q.x - p.x) * (r.y - p.y) - (q.y - p.y) * (r.x - p.x);
            return v > 1e-9 ? 1 : v < -1e-9 ? -1 : 0;
        };
        long count = 0;
        for (std::size_t i = 0; i < segs.size(); ++i) {
            for (std::size_t j = i + 1; j < segs.size(); ++j) {
                if (segs[i].edge == segs[j].edge) {
                    continue;
                }
                const auto& s = segs[i];
                const auto& t = segs[j];
                const int o1 = orient(s.a, s.b, t.a), o2 = orient(s.a, s.b, t.b);
                const int o3 = orient(t.a, t.b, s.a), o4 = orient(t.a, t.b, s.b);
                if (o1 * o2 < 0 && o3 * o4 < 0) {
                    ++count;
                }
            }
        }
        return count;
    }

    Change change(const Geometry& before, const Geometry& after)
    {
        std::vector<std::string> shared;
        for (const auto& id : before.nodes.keys()) {
            if (after.nodes.contains(id)) {
                shared.push_back(id);
            }
        }
        Change c;
        if (shared.size() < 2) {
            return c;
        }
        const auto r0 = rows(before), r1 = rows(after);
        std::vector<double> dr, dx, dy;
        for (const auto& id : shared) {
            dr.push_back(r1.at(id) - r0.at(id));
            dx.push_back(after.nodes.find(id)->center().x - before.nodes.find(id)->center().x);
            dy.push_back(after.nodes.find(id)->center().y - before.nodes.find(id)->center().y);
        }
        const double sr = median(dr), sx = median(dx), sy = median(dy);
        int moved = 0;
        double drift = 0;
        for (std::size_t i = 0; i < shared.size(); ++i) {
            if (dr[i] != sr) {
                ++moved;
            }
            drift += std::hypot(dx[i] - sx, dy[i] - sy);
        }
        c.moved_rows = 100.0 * moved / static_cast<double>(shared.size());
        c.drift = drift / static_cast<double>(shared.size());
        long pairs = 0, flips = 0;
        for (std::size_t i = 0; i < shared.size(); ++i) {
            for (std::size_t j = i + 1; j < shared.size(); ++j) {
                const Point a0 = before.nodes.find(shared[i])->center(),
                            b0 = before.nodes.find(shared[j])->center();
                const Point a1 = after.nodes.find(shared[i])->center(),
                            b1 = after.nodes.find(shared[j])->center();
                for (int axis = 0; axis < 2; ++axis) {
                    const double d0 = axis == 0 ? a0.x - b0.x : a0.y - b0.y;
                    const double d1 = axis == 0 ? a1.x - b1.x : a1.y - b1.y;
                    if (std::abs(d0) < 10) {
                        continue;
                    }
                    ++pairs;
                    if ((d0 > 0) != (d1 > 0) && std::abs(d1) >= 10) {
                        ++flips;
                    }
                }
            }
        }
        c.crossings = static_cast<double>(crossings(after));
        c.flips = pairs ? 100.0 * static_cast<double>(flips) / static_cast<double>(pairs) : 0;
        return c;
    }

    struct Run {
        Change change;
        double ms = 0; ///< the layout after the edit
    };

    struct Runs {
        Run incremental; ///< from the previous layout, its layers too
        Run order_only; ///< from the previous layout without its layers: only the order is seeded
        Run fresh; ///< without the previous layout
    };

    Run timed(const ResolvedView& view, const Measure& measure, const Geometry& before,
        const Geometry& previous)
    {
        const auto start = std::chrono::steady_clock::now();
        const Geometry after = layout_nodes(view, measure, &previous);
        const auto stop = std::chrono::steady_clock::now();
        return { change(before, after),
            std::chrono::duration<double, std::milli>(stop - start).count() };
    }

    /// Lays out a synthetic flow, edits it, and lays it out again from its previous layout.
    Runs run(int nodes, std::uint32_t seed)
    {
        const std::string model = synthetic_flow(nodes, seed);
        const Measure measure = create_measure();
        const Geometry before = layout_nodes(view_of(model + kView), measure);
        const ResolvedView after_view = view_of(edited(model, nodes, seed * 7919u + 1u) + kView);
        Geometry without_layers = before;
        without_layers.layers.clear();
        Runs r { timed(after_view, measure, before, before),
            timed(after_view, measure, before, without_layers), { } };
        r.fresh.change = change(before, layout_nodes(after_view, measure));
        return r;
    }

    struct Totals {
        Change change;
        double ms = 0;
        void add(const Run& r)
        {
            change.moved_rows += r.change.moved_rows;
            change.drift += r.change.drift;
            change.flips += r.change.flips;
            change.crossings += r.change.crossings;
            ms += r.ms;
        }
        void print(const char* name, int nodes, int runs, bool timed = true) const
        {
            std::printf("flow-%d %-11s moved rows %5.1f%%, drift %6.1f px, order flips %4.1f%%, "
                        "crossings %5.1f",
                nodes, name, change.moved_rows / runs, change.drift / runs, change.flips / runs,
                change.crossings / runs);
            if (timed) {
                std::printf(", %6.1f ms", ms / runs);
            }
            std::printf("\n");
        }
    };

    const char* kTie = R"(model {
  a = process "A"
  b = process "B"
  c = process "C"
  d = process "D"
  x = process "X"
  a -> b
  b -> c
  c -> d
  a -> x
  x -> d
}
view all {
  include *
  layout layered direction down
}
)";

    /// A previous layout of kTie's view that has only its lines (no routes) and the given layers,
    /// all at the view's top level: no node box seeds the order.
    Geometry previous_layers(std::initializer_list<std::pair<const char*, int>> layers)
    {
        Geometry g;
        for (const auto& line : to_layout_graph(view_of(kTie), create_measure()).edges) {
            g.edges.set(line.id, EdgeRoute { });
        }
        for (const auto& [id, layer] : layers) {
            g.layers[id] = NodeLayer { "", layer, std::nullopt };
        }
        return g;
    }

    int layer_of(const Geometry& g, const char* id)
    {
        auto it = g.layers.find(id);
        if (it == g.layers.end()) {
            ADD_FAILURE() << "no layer for " << id;
            return -1;
        }
        return it->second.layer;
    }

} // namespace

TEST(LayeredStability, RecordsEachNodesLayerWithinItsContainer)
{
    const Geometry g = layout_nodes(view_of(R"(model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app"
    db = database "Orders DB"
  }
  customer -> shop.web
  shop.web -> shop.db
}
view all {
  include *
  layout layered direction right
}
)"),
        create_measure());
    ASSERT_EQ(g.layers.size(), 4u);
    EXPECT_EQ(g.layers.at("customer").container, "");
    EXPECT_EQ(g.layers.at("shop").container, "");
    EXPECT_EQ(g.layers.at("shop.web").container, "shop");
    EXPECT_EQ(g.layers.at("shop.db").container, "shop");
    EXPECT_EQ(layer_of(g, "shop.web"), 0);
    EXPECT_EQ(layer_of(g, "shop.db"), 1);
    EXPECT_EQ(layer_of(g, "customer") + 1, layer_of(g, "shop"));
}

TEST(LayeredStability, KeepsANodeInItsPreviousLayerWhereEdgesLeaveAChoice)
{
    // x may sit in the layer of b or of c: the edges are as long either way.
    const ResolvedView view = view_of(kTie);
    const Measure measure = create_measure();
    for (int x : { 1, 2 }) {
        const Geometry previous
            = previous_layers({ { "a", 0 }, { "b", 1 }, { "c", 2 }, { "d", 3 }, { "x", x } });
        const Geometry g = layout_nodes(view, measure, &previous);
        EXPECT_EQ(layer_of(g, "x"), x);
        EXPECT_EQ(layer_of(g, "d"), 3);
        // The layer it keeps is where it is drawn: level with the node of that layer.
        ASSERT_NE(g.nodes.find("x"), nullptr);
        EXPECT_EQ(g.nodes.find("x")->y, g.nodes.find(x == 1 ? "b" : "c")->y);
    }
}

TEST(LayeredStability, MovesANodeOnlyAsFarAsItsEdgesForce)
{
    // x was level with a; the edge a -> x now needs it one layer lower, and only one.
    const Geometry previous
        = previous_layers({ { "a", 0 }, { "b", 1 }, { "c", 2 }, { "d", 3 }, { "x", 0 } });
    const Geometry g = layout_nodes(view_of(kTie), create_measure(), &previous);
    EXPECT_EQ(layer_of(g, "a"), 0);
    EXPECT_EQ(layer_of(g, "x"), 1);
    EXPECT_EQ(layer_of(g, "d"), 3);
}

TEST(LayeredStability, IgnoresTheLayerANodeHadInAnotherContainer)
{
    // x may sit in layer 1 or 2. A layer it had under another container says nothing about this
    // level: it comes out wherever it would without one.
    const ResolvedView view = view_of(kTie);
    const Measure measure = create_measure();
    const Geometry without = previous_layers({ { "a", 0 }, { "b", 1 }, { "c", 2 }, { "d", 3 } });
    const int free = layer_of(layout_nodes(view, measure, &without), "x");
    for (int elsewhere : { 1, 2 }) {
        Geometry previous = without;
        previous.layers["x"] = NodeLayer { "elsewhere", elsewhere, std::nullopt };
        EXPECT_EQ(layer_of(layout_nodes(view, measure, &previous), "x"), free) << elsewhere;
    }
}

namespace {

    /// The layers of `after` laid out from the layout of `before`, and of `after` laid out afresh.
    std::pair<Geometry, Geometry> relaid(const std::string& before, const std::string& after)
    {
        const Measure measure = create_measure();
        const Geometry first = layout_nodes(view_of(before), measure);
        const ResolvedView edited = view_of(after);
        return { layout_nodes(edited, measure, &first), layout_nodes(edited, measure) };
    }

    std::string chain(const std::string& lines)
    {
        return "model {\n  a = process \"A\"\n  b = process \"B\"\n  c = process \"C\"\n  d = "
               "process \"D\"\n  e = process "
               "\"E\"\n"
            + lines + "}\nview all {\n  include *\n  layout layered direction down\n}\n";
    }

} // namespace

TEST(LayeredStability, APartCutOffByAnEditStartsAtTheTopAgain)
{
    // a → b → c → d → e loses c → d: d and e go back to the top, as a fresh layout puts them.
    auto [kept, fresh] = relaid(
        chain("  a -> b\n  b -> c\n  c -> d\n  d -> e\n"), chain("  a -> b\n  b -> c\n  d -> e\n"));
    EXPECT_EQ(layer_of(kept, "d"), 0);
    EXPECT_EQ(layer_of(kept, "e"), 1);
    EXPECT_EQ(kept.height, fresh.height);
}

TEST(LayeredStability, ANodeLeftWithoutLinesStartsAtTheTopAgain)
{
    auto [kept, fresh] = relaid(
        chain("  a -> b\n  b -> c\n  c -> d\n  d -> e\n"), chain("  a -> b\n  b -> c\n  c -> d\n"));
    EXPECT_EQ(layer_of(kept, "e"), 0);
    EXPECT_EQ(kept.height, fresh.height);
}

TEST(LayeredStability, AnEditLeavesNoEmptyLayer)
{
    // c loses its lines in a → b → c → d → e and b is linked to d: the layer c had closes up.
    auto [kept, fresh] = relaid(
        chain("  a -> b\n  b -> c\n  c -> d\n  d -> e\n"), chain("  a -> b\n  b -> d\n  d -> e\n"));
    EXPECT_EQ(layer_of(kept, "d"), 2);
    EXPECT_EQ(layer_of(kept, "e"), 3);
    EXPECT_EQ(kept.height, fresh.height);
}

namespace {

    /// Two columns and two rows of lanes; `lines` are added to the model.
    std::string grid(const std::string& nodes, const std::string& lines)
    {
        return "kind partition = group { shape swimlane }\nmodel {\n  finance = partition "
               "\"Finance\"\n  logistics = "
               "partition \"Logistics\"\n  europe = partition \"Europe\"\n  asia = partition "
               "\"Asia\"\n"
            + nodes + lines + "}\nview all {\n  include *\n  layout layered direction down\n}\n";
    }

} // namespace

TEST(LayeredStability, NodesLeftWithoutLinesInAGridStartAtTheTopOfTheirRow)
{
    const std::string nodes = "  a = process \"A\" in finance europe\n  b = process \"B\" in "
                              "finance europe\n  x = process \"X\" in "
                              "logistics asia\n  c = process \"C\" in logistics asia\n  e = "
                              "process \"E\" in logistics asia\n  a -> b\n";
    auto [kept, fresh] = relaid(grid(nodes, "  x -> c\n  c -> e\n"), grid(nodes, ""));
    EXPECT_EQ(layer_of(kept, "c"), layer_of(fresh, "c"));
    EXPECT_EQ(layer_of(kept, "e"), layer_of(fresh, "e"));
    EXPECT_EQ(kept.height, fresh.height);
}

TEST(LayeredStability, ALayerOnlyAGridRowsBorderSitsInClosesUp)
{
    const std::string nodes = "  a = process \"A\" in finance europe\n  b = process \"B\" in "
                              "finance europe\n  d = process \"D\" in "
                              "finance europe\n  c = process \"C\" in logistics asia\n  e = "
                              "process \"E\" in logistics asia\n  a -> b\n  a "
                              "-> d\n  c -> e\n";
    auto [kept, fresh] = relaid(
        grid(nodes + "  x = process \"X\" in logistics asia\n", "  x -> c\n"), grid(nodes, ""));
    EXPECT_EQ(layer_of(kept, "c"), layer_of(fresh, "c"));
    EXPECT_EQ(layer_of(kept, "e"), layer_of(fresh, "e"));
    EXPECT_EQ(kept.height, fresh.height);
}

TEST(LayeredStability, KeepsTheLayerALabelNeedsWhenANodeIsDeleted)
{
    // a -> b "yes" spans two layers for its label, also once c, between a and b, is gone.
    const std::string tail = "  a -> b \"yes\"\n  b -> e\n}\nview all {\n  include *\n  layout "
                             "layered direction down\n}\n";
    const std::string nodes
        = "model {\n  a = process \"A\"\n  b = process \"B\"\n  e = process \"E\"\n";
    auto [kept, fresh]
        = relaid(nodes + "  c = process \"C\"\n  a -> c\n  c -> b\n" + tail, nodes + tail);
    EXPECT_EQ(layer_of(kept, "b") - layer_of(kept, "a"), 2);
    EXPECT_EQ(kept.height, fresh.height);
}

// Laid out again from its own layout, a view the edit did not change keeps its layers and takes
// the previous order as the first start: a typical view comes out as it was.
TEST(LayeredStability, AnUnchangedViewComesOutAsItWas)
{
    const Measure measure = create_measure();
    for (const std::string& source : { std::string(kTie),
             chain("  a -> b\n  a -> c\n  b -> d\n  c -> d\n  d -> e \"done\"\n  a -> e\n"),
             grid("  a = process \"A\" in finance europe\n  b = process \"B\" in logistics "
                  "europe\n  c = process \"C\" in "
                  "finance asia\n",
                 "  a -> b\n  b -> c\n  a -> c\n") }) {
        const ResolvedView view = view_of(source);
        const Geometry first = layout_nodes(view, measure);
        const Geometry again = layout_nodes(view, measure, &first);
        for (const auto& id : first.nodes.keys()) {
            const Box* a = first.nodes.find(id);
            const Box* b = again.nodes.find(id);
            ASSERT_NE(b, nullptr) << id;
            EXPECT_EQ(a->x, b->x) << id;
            EXPECT_EQ(a->y, b->y) << id;
        }
    }
}

// A node keeps its place in its layer across an edit, except that two which have changed places in
// the text change places in the layer: the drawing follows an edit of the order at once.
TEST(LayeredStability, NodesThatChangePlacesInTheTextDoSoInTheirLayer)
{
    const Measure measure = create_measure();
    // The nodes under `top` in this order, laid out from `previous`, and theirs from the left.
    auto laid_out = [&](const std::vector<std::string>& order, const Geometry* previous) {
        std::string text = "model {\n  top = process\n";
        for (const auto& id : order) {
            text += "  " + id + " = process\n";
        }
        for (const char* id : { "a", "b", "c", "d", "e" }) {
            text += "  top -> " + std::string(id) + "\n";
        }
        return layout_nodes(view_of(text + "}\nview all {\n  include *\n}\n"), measure, previous);
    };
    auto across = [](const Geometry& g) {
        std::vector<std::string> ids { "a", "b", "c", "d", "e" };
        std::ranges::sort(ids, { }, [&](const auto& id) { return g.nodes.find(id)->x; });
        return ids;
    };
    const std::vector<std::string> start { "a", "b", "c", "d", "e" };
    const Geometry first = laid_out(start, nullptr);
    ASSERT_EQ(across(first), start);
    std::vector<std::string> order = start;
    do {
        const Geometry again = laid_out(order, &first);
        EXPECT_EQ(across(again), order);
        // From there back to the first order, as an undo goes.
        EXPECT_EQ(across(laid_out(start, &again)), start);
    } while (std::ranges::next_permutation(order).found);
}

// Only what has moved in the text gives way: the others stay in the order the crossings gave them,
// whatever theirs is in the text.
TEST(LayeredStability, ANodeMovedInTheTextLeavesTheOthersInTheirOrder)
{
    const Measure measure = create_measure();
    // The lines cross unless the lower layer reads c b a.
    const std::string lines = "  x -> c\n  y -> b\n  z -> a\n";
    const std::string uppers = "  x = process\n  y = process\n  z = process\n";
    auto laid_out = [&](const std::string& lowers, const Geometry* previous) {
        return layout_nodes(
            view_of("model {\n" + uppers + lowers + lines + "}\nview all {\n  include *\n}\n"),
            measure, previous);
    };
    const Geometry first
        = laid_out("  a = process\n  b = process\n  c = process\n  d = process\n", nullptr);
    ASSERT_LT(first.nodes.find("c")->x, first.nodes.find("b")->x);
    ASSERT_LT(first.nodes.find("b")->x, first.nodes.find("a")->x);
    const Geometry again
        = laid_out("  d = process\n  a = process\n  b = process\n  c = process\n", &first);
    EXPECT_LT(again.nodes.find("c")->x, again.nodes.find("b")->x);
    EXPECT_LT(again.nodes.find("b")->x, again.nodes.find("a")->x);
}

// Positions from two frames are never sorted together: when the previous layout does not say
// where one node of a level was placed before straightening (here, as though it came from another
// version), the whole level orders by the boxes, as with no such positions at all.
TEST(LayeredStability, ALevelOrdersByOneKindOfPreviousPosition)
{
    const Measure measure = create_measure();
    const ResolvedView view
        = view_of(chain("  a -> b\n  a -> c\n  b -> d\n  c -> d\n  d -> e \"done\"\n  a -> e\n"));
    const Geometry first = layout_nodes(view, measure);
    Geometry boxes_only = first, one_missing = first;
    for (auto& [id, layer] : boxes_only.layers) {
        layer.across.reset();
    }
    one_missing.layers.at("c").across.reset();
    const Geometry by_boxes = layout_nodes(view, measure, &boxes_only);
    const Geometry mixed = layout_nodes(view, measure, &one_missing);
    for (const auto& id : by_boxes.nodes.keys()) {
        ASSERT_NE(mixed.nodes.find(id), nullptr) << id;
        EXPECT_EQ(by_boxes.nodes.find(id)->x, mixed.nodes.find(id)->x) << id;
        EXPECT_EQ(by_boxes.nodes.find(id)->y, mixed.nodes.find(id)->y) << id;
    }
}

// A layout the hold made keeps its layers when it is laid out again: the next keystroke that
// changes no node or line does not undo the hold.
TEST(LayeredStability, ALayoutTheHoldMadeKeepsItsLayers)
{
    const Measure measure = create_measure();
    for (std::uint32_t seed = 1; seed <= 2; ++seed) {
        const std::string model = synthetic_flow(100, seed);
        const Geometry first = layout_nodes(view_of(model + kView), measure);
        const ResolvedView changed = view_of(edited(model, 100, seed * 7919u + 1u) + kView);
        const Geometry held = layout_nodes(changed, measure, &first);
        const Geometry again = layout_nodes(changed, measure, &held);
        for (const auto& [id, layer] : held.layers) {
            EXPECT_EQ(layer_of(again, id.c_str()), layer.layer) << seed << " " << id;
        }
    }
}

TEST(LayeredStability, ALayerALabelNoLongerNeedsCloses)
{
    // Without its label, a -> b no longer needs two layers: b and d move up, as afresh.
    const std::string head = "model {\n  a = process \"A\"\n  b = process \"B\"\n  c = process "
                             "\"C\"\n  d = process \"D\"\n";
    const std::string tail = "  a -> c\n  c -> d\n  b -> d\n}\nview all {\n  include *\n  layout "
                             "layered direction down\n}\n";
    auto [kept, fresh]
        = relaid(head + "  a -> b \"a long label\"\n" + tail, head + "  a -> b\n" + tail);
    EXPECT_EQ(layer_of(kept, "b"), layer_of(fresh, "b"));
    EXPECT_EQ(layer_of(kept, "d"), layer_of(fresh, "d"));
    EXPECT_EQ(kept.height, fresh.height);
}

TEST(LayeredStability, AViewWithACategorySetKeepsItsLayers)
{
    // A category set's stem is not among the layout's lines, yet the view counts as unchanged: it
    // keeps the previous layers as they are (shifted here, which a ranking would undo).
    auto parsed = dsl::parse(R"(import "er"
model {
  human = er:entity "Person"
  kinds = er:category "kind" complete true
  student = er:entity "Student"
  staff = er:entity "Staff"
  student -[er:subtype]-> human in kinds
  staff -[er:subtype]-> human in kinds
}
view all {
  include *
  layout layered direction down
}
)");
    ASSERT_TRUE(parsed.diagnostics.empty());
    const LibraryArt library_art = dd::test::builtin_art(parsed.model);
    ResolvedView view
        = dd::test::ok(resolve_view(parsed.model, "all", kind_bases(library_art.kinds)));
    const LibraryArt art = notation_art(library_art, view.view.notation);
    draw_in_notation(view, art);
    const Measure measure = create_measure(default_theme(), art.shapes, art.kinds);
    const Geometry first = layout_nodes(view, measure);
    ASSERT_FALSE(first.stems.empty());
    Geometry shifted = first;
    for (auto& [id, layer] : shifted.layers) {
        layer.layer += 1;
    }
    const Geometry again = layout_nodes(view, measure, &shifted);
    for (const auto& [id, layer] : shifted.layers) {
        EXPECT_EQ(layer_of(again, id.c_str()), layer.layer) << id;
    }
}

// Seeded flows, each edited once: the nodes the edit does not touch keep their layers far more
// often than when only the order within layers is seeded, move far less than in a fresh layout,
// and cross about as much as it. Prints the means; times are only indicative in a debug build.
TEST(LayeredStability, SyntheticFlowsKeepTheirLayersAfterASmallEdit)
{
    for (int nodes : { 50, 200 }) {
        Totals incremental, order_only, fresh;
        constexpr int kSeeds = 3;
        for (int s = 1; s <= kSeeds; ++s) {
            const Runs r = run(nodes, static_cast<std::uint32_t>(s));
            incremental.add(r.incremental);
            order_only.add(r.order_only);
            fresh.add(r.fresh);
        }
        incremental.print("layers", nodes, kSeeds);
        order_only.print("order only", nodes, kSeeds);
        fresh.print("fresh", nodes, kSeeds, false);
        EXPECT_LE(incremental.change.moved_rows, order_only.change.moved_rows) << nodes << " nodes";
        EXPECT_LT(incremental.change.moved_rows / kSeeds, 5) << nodes << " nodes";
        EXPECT_LT(incremental.change.drift, fresh.change.drift / 2) << nodes << " nodes";
        EXPECT_LE(incremental.change.crossings, fresh.change.crossings * 1.15) << nodes << " nodes";
    }
}

} // namespace stability_test
