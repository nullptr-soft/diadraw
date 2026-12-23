// The layout benchmark's metrics, inputs, corpus and reports.

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>

#ifdef _WIN32
#include <process.h>
#define getpid _getpid
#else
#include <unistd.h>
#endif

#include "bench.hpp"
#include "helpers.hpp"

namespace bench_test {

namespace bench = dd::bench;
using dd::Box;
using dd::EdgeRoute;
using dd::Geometry;
using dd::Json;
using dd::test::ok;
using dd::test::parse_clean;

namespace {

    Geometry two_crossing_edges()
    {
        Geometry g;
        g.width = 100;
        g.height = 50;
        g.nodes.set("a", Box { 0, 0, 10, 10 });
        g.nodes.set("b", Box { 90, 40, 10, 10 });
        g.nodes.set("c", Box { 5, 5, 10, 10 }); // overlaps a
        g.edges.set("a->b", EdgeRoute { { { 0, 0 }, { 100, 50 } }, Box { 0, 0, 4, 4 } });
        g.edges.set("c->d", EdgeRoute { { { 0, 50 }, { 50, 50 }, { 100, 0 } }, std::nullopt });
        return g;
    }

    void write(const std::filesystem::path& path, const std::string& text)
    {
        std::filesystem::create_directories(path.parent_path());
        std::ofstream(path, std::ios::binary) << text;
    }

    /// A flowchart of `n` components in a row, as PlantUML.
    std::string plantuml_chain(int n)
    {
        std::string text = "@startuml\n";
        for (int i = 1; i < n; ++i) {
            text += "[S" + std::to_string(i) + "] --> [S" + std::to_string(i + 1) + "]\n";
        }
        return text + "@enduml\n";
    }

    /// An empty folder of its own for this process (test runs of two builds can overlap); the
    /// caller removes it.
    std::filesystem::path fresh_dir(const std::string& name)
    {
        const auto dir
            = std::filesystem::temp_directory_path() / (name + "-" + std::to_string(::getpid()));
        std::filesystem::remove_all(dir);
        std::filesystem::create_directories(dir);
        return dir;
    }

} // namespace

TEST(Bench, CountsProperCrossingsOnly)
{
    EXPECT_TRUE(bench::properly_intersect({ 0, 0 }, { 10, 10 }, { 0, 10 }, { 10, 0 }));
    // Touching at an end, or running along each other, is no crossing.
    EXPECT_FALSE(bench::properly_intersect({ 0, 0 }, { 10, 10 }, { 10, 10 }, { 20, 0 }));
    EXPECT_FALSE(bench::properly_intersect({ 0, 0 }, { 10, 0 }, { 5, 0 }, { 15, 0 }));
}

TEST(Bench, MeasuresALayout)
{
    const bench::Metrics m = bench::measure_layout(two_crossing_edges(), { "a", "b", "c" });
    EXPECT_EQ(m.crossings, 1);
    EXPECT_EQ(m.bends, 1);
    EXPECT_EQ(m.area, 5000);
    EXPECT_EQ(m.edge_length, 233); // √12500 + 50 + √5000 ≈ 232.5, rounded once
    EXPECT_EQ(m.node_overlaps, 1);
    EXPECT_EQ(m.label_overlaps, 1);
    EXPECT_EQ(m.unmet_hints, 0);
}

TEST(Bench, DriftLeavesOutAShiftOfTheWholeLayout)
{
    Geometry before;
    Geometry after;
    for (int i = 0; i < 3; ++i) {
        before.nodes.set("n" + std::to_string(i), Box { i * 100.0, 0, 10, 10 });
        after.nodes.set("n" + std::to_string(i), Box { i * 100.0 + 40, 30, 10, 10 });
    }
    const bench::Drift moved = bench::measure_drift(before, after, { "n0", "n1", "n2" });
    EXPECT_EQ(moved.drift, 0);
    EXPECT_EQ(moved.order_flips, 0);
}

TEST(Bench, CountsOrderFlips)
{
    Geometry before;
    Geometry after;
    before.nodes.set("a", Box { 0, 0, 10, 10 });
    before.nodes.set("b", Box { 100, 0, 10, 10 });
    after.nodes.set("a", Box { 100, 0, 10, 10 });
    after.nodes.set("b", Box { 0, 0, 10, 10 });
    const bench::Drift swapped = bench::measure_drift(before, after, { "a", "b" });
    EXPECT_EQ(swapped.order_flips, 100); // the one pair that is apart (along x) flipped
    // The median shift of two is the upper one, +100: a moved with it, b 200 against it.
    EXPECT_EQ(swapped.drift, 100);
}

TEST(Bench, RandomMatchesTheTypeScriptBenchmark)
{
    // mulberry32(50) in @diadraw/bench's synthetic.ts.
    bench::Random rnd(50);
    EXPECT_DOUBLE_EQ(rnd(), 0.5425962486770004);
    EXPECT_DOUBLE_EQ(rnd(), 0.1095753195695579);
    EXPECT_DOUBLE_EQ(rnd(), 0.33616879442706704);
}

TEST(Bench, SyntheticFlowsAreTheOnesSavedResultsWereMeasuredOn)
{
    // Node and edge counts of synthetic/flow-50, -100 and -200 in c4-vs-elk.json.
    for (const auto& [nodes, edges] :
        { std::pair { 50, 58 }, std::pair { 100, 127 }, std::pair { 200, 239 } }) {
        const auto parsed
            = parse_clean(bench::synthetic_flow(nodes, static_cast<std::uint32_t>(nodes)));
        EXPECT_EQ(static_cast<int>(parsed.model.elements.size()), nodes);
        EXPECT_EQ(static_cast<int>(parsed.model.relationships.size()), edges) << nodes;
    }
}

TEST(Bench, EditForStabilityAddsANodeAndTwoLines)
{
    const auto parsed = parse_clean("model {\n  shop = system {\n    a = container\n    b = "
                                    "container\n    c = container\n  }\n}\n"
                                    "view v {\n  include shop shop.a shop.b shop.c\n}\n");
    const auto view = ok(dd::resolve_view(parsed.model, "v"));
    const auto edit = ok(bench::edit_for_stability(parsed.model, view, "case/v"));
    EXPECT_EQ(edit.added, "shop.bench_new");
    EXPECT_TRUE(edit.model.elements.contains("shop.bench_new"));
    EXPECT_TRUE(edit.model.relationships.contains("bench_new_1"));
    EXPECT_TRUE(edit.model.relationships.contains("bench_new_2"));
    // The view lists its elements, so it lists the new one too.
    const auto* v = edit.model.views.find("v");
    ASSERT_NE(v, nullptr);
    EXPECT_NE(std::ranges::find(v->include, "shop.bench_new"), v->include.end())
        << testing::PrintToString(v->include);
    // The same name makes the same edit.
    EXPECT_EQ(edit.model, ok(bench::edit_for_stability(parsed.model, view, "case/v")).model);
}

TEST(Bench, EditForStabilityNeedsALeaf)
{
    const auto parsed = parse_clean("view v {\n  include *\n}\n");
    const auto view = ok(dd::resolve_view(parsed.model, "v"));
    EXPECT_FALSE(bench::edit_for_stability(parsed.model, view, "case/v"));
}

TEST(Bench, LoadsTheCorpusAndItsImportedDiagrams)
{
    const auto dir = fresh_dir("diadraw-bench-corpus");
    const dd::test::RemoveDirectory cleanup(dir);
    write(dir / "flow.draw",
        "model {\n  a = process\n  b = process\n  a -> b\n}\nview v {\n  include *\n}\n");
    write(dir / "broken.draw", "model {\n  a = \n");
    write(dir / "plantuml" / "one" / "chain.puml", plantuml_chain(7));
    write(dir / "plantuml" / "two" / "chain.puml", plantuml_chain(7)); // a copy: counted once
    write(dir / "plantuml" / "small.puml", plantuml_chain(3)); // 2 lines: too small
    write(dir / "plantuml" / "notes.txt", "not a diagram"); // not imported

    const auto corpus = ok(bench::load_corpus(dir.string(), true, { 50 }, 5));
    std::vector<std::string> names;
    for (const auto& c : corpus.cases) {
        names.push_back(c.name + " " + c.set);
    }
    EXPECT_EQ(names,
        (std::vector<std::string> { "flow/v corpus", "synthetic/flow-50 synthetic",
            "plantuml/one/chain.puml/component plantuml" }));
    ASSERT_EQ(corpus.skipped.size(), 1U);
    EXPECT_EQ(corpus.skipped[0].file, "broken.draw");
    EXPECT_EQ(corpus.duplicates, 1);
    EXPECT_EQ(corpus.small_views, 1);

    // Without --large, only the hand-written files and the synthetic flows.
    EXPECT_EQ(ok(bench::load_corpus(dir.string(), false, { }, 5)).cases.size(), 1U);
}

TEST(Bench, RefusesAMissingCorpus)
{
    EXPECT_FALSE(bench::load_corpus("/no/such/corpus", false, { }));
}

TEST(Bench, RunsEveryCaseWithAnEngine)
{
    const auto dir = fresh_dir("diadraw-bench-run");
    const dd::test::RemoveDirectory cleanup(dir);
    const auto corpus = ok(bench::load_corpus(dir.string(), false, { 50 }));
    const auto report = bench::run(corpus.cases, bench::engines().front(), 1);
    ASSERT_EQ(report.cases.size(), 1U);
    const auto& flow = report.cases[0];
    EXPECT_EQ(flow.name, "synthetic/flow-50");
    // The numbers are the layout's, which changes, so they are not pinned here (MeasuresALayout
    // pins the metrics). Both engines lay the view out afresh the same way: a check that the run is
    // deterministic.
    const auto* fresh_engine = bench::engine_named("layered-fresh");
    ASSERT_NE(fresh_engine, nullptr);
    const auto fresh = bench::run(corpus.cases, *fresh_engine, 0);
    ASSERT_EQ(fresh.cases.size(), 1U);
    EXPECT_EQ(flow.metrics.crossings, fresh.cases[0].metrics.crossings);
    EXPECT_EQ(flow.metrics.bends, fresh.cases[0].metrics.bends);
    EXPECT_GT(flow.metrics.edge_length, 0);
    ASSERT_TRUE(flow.drift);
    EXPECT_GE(flow.drift->drift, 0);
    EXPECT_FALSE(fresh.cases[0].time_ms); // no timed runs
    EXPECT_FALSE(fresh.cases[0].time_edit_ms);
    EXPECT_TRUE(flow.time_ms);
    EXPECT_TRUE(flow.time_edit_ms);
    EXPECT_TRUE(report.failed.empty());
    EXPECT_TRUE(report.no_edit.empty());
}

TEST(Bench, ReportsRoundTripAndCompare)
{
    bench::CaseResult r;
    r.name = "flow/v";
    r.set = "corpus";
    r.nodes = 3;
    r.metrics.bends = 4;
    r.drift = bench::Drift { 1.5, 0 };
    r.time_ms = 0.125;
    bench::Report report { "layered", "2026-12-18T00:00:00Z", "release, gcc 13.2, 4 threads", { r },
        { }, { } };
    const auto back = ok(bench::report_from_json(bench::to_json(report)));
    ASSERT_EQ(back.cases.size(), 1U);
    EXPECT_EQ(back.cases[0].metrics.bends, 4);
    ASSERT_TRUE(back.cases[0].drift);
    EXPECT_EQ(back.cases[0].drift->drift, 1.5);
    EXPECT_EQ(back.cases[0].time_ms, 0.125);
    EXPECT_FALSE(back.cases[0].time_edit_ms);
    EXPECT_EQ(back.cases[0].set, "corpus");
    EXPECT_EQ(back.build, report.build);

    bench::Report before = back;
    before.cases[0].metrics.bends = 6;
    before.cases[0].time_ms = 0.25;
    bench::CaseResult added = r;
    added.name = "new/v";
    report.cases.push_back(added);
    const std::string table = bench::format_report(report, &before, false);
    EXPECT_NE(table.find("| flow/v | 3 | 0 | 0 | 4 (-2) |"), std::string::npos) << table;
    // The totals compare the cases both reports have.
    EXPECT_NE(table.find("| **total** (2 cases, the 1 in the baseline) | 3 | 0 | 0 | 4 (-2) |"),
        std::string::npos)
        << table;
    EXPECT_NE(table.find("geometric mean of the cases' ratios: ×0.5 for a fresh layout (1 case)"),
        std::string::npos)
        << table;
}

TEST(Bench, TotalsCompareOnlyTheCasesBothSidesMeasured)
{
    bench::CaseResult a;
    a.name = "a/v";
    bench::CaseResult b = a;
    b.name = "b/v";
    b.drift = bench::Drift { 50, 0 };
    const bench::Report report { "layered", "", "", { a, b }, { }, { } }; // a has no drift now
    bench::Report before = report;
    before.cases[0].drift = bench::Drift { 100, 0 };
    const std::string table = bench::format_report(report, &before, true);
    // The drift total is b's alone on both sides: no change, not a false -100.
    EXPECT_EQ(table.find("(-100)"), std::string::npos) << table;
    EXPECT_NE(table.find("| 50 | 0 |"), std::string::npos) << table;
}

TEST(Bench, ComparesTimesOnlyWithALikeBuild)
{
    bench::CaseResult r;
    r.name = "flow/v";
    r.time_ms = 1;
    const bench::Report report { "layered", "", "release, gcc 13.2, 4 threads", { r }, { }, { } };
    bench::Report elk = report;
    elk.build.clear(); // saved by @diadraw/bench
    elk.cases[0].time_ms = 10;
    const std::string table = bench::format_report(report, &elk, true);
    EXPECT_EQ(table.find("(-9)"), std::string::npos) << table;
    EXPECT_NE(table.find("Times are not compared"), std::string::npos) << table;
}

TEST(Bench, ReadsReportsSavedByTheTypeScriptBenchmark)
{
    const auto json
        = ok(Json::parse(R"({"engine":"elk","cases":[{"name":"synthetic/flow-50","bends":78}]})"));
    const auto report = ok(bench::report_from_json(json));
    EXPECT_EQ(report.engine, "elk");
    EXPECT_EQ(report.cases[0].set, "synthetic");
    EXPECT_EQ(report.cases[0].metrics.bends, 78);
}

TEST(Bench, RefusesCountsOutOfRange)
{
    for (const char* text :
        { R"({"cases":[{"name":"a","bends":1e300}]})", R"({"cases":[{"name":"a","nodes":-1}]})",
            R"({"cases":[{"name":"a","crossings":1.5}]})" }) {
        EXPECT_FALSE(bench::report_from_json(ok(Json::parse(text)))) << text;
    }
}

} // namespace bench_test
