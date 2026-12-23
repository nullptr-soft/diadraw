#pragma once

// The layout benchmark (`diadraw-bench`): lays out views of real diagrams and seeded synthetic
// flowcharts with a layout engine and scores each layout. A port of the removed TypeScript
// package @diadraw/bench (metrics.ts, stability.ts, synthetic.ts, index.ts), so its saved results
// (c4-vs-elk.json, docs/benchmarks.md) stay comparable. See docs/benchmarks.md.

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/base/json.hpp"
#include "diadraw/base/result.hpp"
#include "diadraw/layout/types.hpp"
#include "diadraw/model/model.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"

namespace dd::bench {

// ── Metrics ─────────────────────────────────────────────────────────────────────────────────────

struct Metrics {
    /// Proper crossings between segments of different edges.
    int crossings = 0;
    /// Bend points over all edges.
    int bends = 0;
    /// Bounding box area of the drawing, in px².
    double area = 0;
    /// Total length of all edge routes, in px.
    double edge_length = 0;
    /// Pairs of leaf nodes whose boxes overlap.
    int node_overlaps = 0;
    /// Edge labels that overlap a leaf node.
    int label_overlaps = 0;
    /// Hints the layout did not satisfy.
    int unmet_hints = 0;
};

/// Whether segments ab and cd intersect at a point interior to both.
[[nodiscard]] bool properly_intersect(Point a, Point b, Point c, Point d);

/// Scores a layout. `leaves` are the ids of the nodes that contain no other node of the view
/// (containers hold their children, so they would always "overlap"): leaves_of.
[[nodiscard]] Metrics measure_layout(
    const Geometry& geometry, const std::vector<std::string>& leaves);

struct Drift {
    /// Mean distance (px) the shared nodes moved, after removing the overall shift (the median).
    double drift = 0;
    /// Share of node pairs (in %) whose left/right or above/below order flipped.
    double order_flips = 0;
};

/// How much a layout changed for the nodes of `ids` both layouts place.
[[nodiscard]] Drift measure_drift(
    const Geometry& before, const Geometry& after, const std::vector<std::string>& ids);

// ── Inputs ──────────────────────────────────────────────────────────────────────────────────────

/// mulberry32, as @diadraw/bench seeded it, so the synthetic graphs and edits are the same ones.
class Random {
public:
    explicit Random(std::uint32_t seed)
        : state_(seed)
    {
    }
    /// The next number in [0, 1).
    double operator()();

private:
    std::uint32_t state_;
};

/// A layered, flowchart-like DAG as DiaDraw text: `nodes` processes spread over about √n layers,
/// each linked from one or two nodes in earlier layers, in one view `all` laid out downwards.
[[nodiscard]] std::string synthetic_flow(int nodes, std::uint32_t seed);

/// The ids of a resolved view's elements that contain no other element of the view, leaving out
/// ports: they sit on their owner's edge by design, so they would always "overlap" it.
[[nodiscard]] std::vector<std::string> leaves_of(const ResolvedView& view);

/// The edit the stability metrics measure: the model with a new element (`added`) and a line to
/// it from a visible leaf, and with three leaves or more a line between two of them.
struct Edit {
    Model model;
    std::string added;
};

/// A small, typical edit for the stability metrics: a new node hanging off a visible leaf, plus one
/// new line between two existing leaves (with three or more). Seeded by `seed` (the case name), so
/// every run makes the same edit. It picks from the leaves_of the view that the model has (not
/// those a notation draws). An error when the view has no such leaf, or the model refuses the edit.
[[nodiscard]] Result<Edit> edit_for_stability(
    const Model& model, const ResolvedView& view, std::string_view seed);

// ── Engines ─────────────────────────────────────────────────────────────────────────────────────

/// A layout engine the benchmark can run: lays out a resolved view, measured with `measure`,
/// starting from `previous` (the view's layout before an edit) when it is set.
struct Engine {
    std::string name;
    std::string description;
    std::function<Geometry(
        const ResolvedView& view, const Measure& measure, const Geometry* previous)>
        layout;
};

/// Every engine `--engine` can name; the first is the default. Add a variant as one more entry in
/// engines.cpp.
[[nodiscard]] const std::vector<Engine>& engines();
[[nodiscard]] const Engine* engine_named(std::string_view name);

// ── Cases and reports ───────────────────────────────────────────────────────────────────────────

/// One view of one diagram.
struct Case {
    /// `<file>/<view>`, the file relative to the corpus folder without `.draw`; `synthetic/flow-N`.
    std::string name;
    /// Where it comes from: `corpus` (the hand-written `.draw` files), `synthetic`, or the
    /// importer's folder (`plantuml`, `structurizr`, `drawio`, `bpmn`, `fixtures`).
    std::string set;
    /// Shared by the cases of one file.
    std::shared_ptr<const Model> model;
    std::shared_ptr<const LibraryArt> art;
    std::string view;
};

struct Skipped {
    std::string file;
    std::string reason;
};

struct Corpus {
    std::vector<Case> cases;
    /// Files that gave no case: import or parse errors, unreadable files.
    std::vector<Skipped> skipped;
    /// Views left out because they are not laid out by the layered engine (sequence, fixed, …).
    int other_views = 0;
    /// Imported views left out for drawing fewer lines than `min_lines`.
    int small_views = 0;
    /// Imported files left out because an earlier file imports to the same text (copies of one
    /// fixture in several projects).
    int duplicates = 0;
};

/// The hand-written `.draw` files at the top of `corpus_dir`, every view laid out `layered`, and
/// synthetic flows of `synthetic_sizes` nodes. With `imported`, also every diagram under its
/// `plantuml`, `structurizr`, `drawio`, `bpmn` and `fixtures` folders, imported without the
/// positions they have (so the layout places them), whose view draws at least `min_lines` lines:
/// most of the smaller ones are test fragments with nothing for a layout to get wrong. An error
/// when `corpus_dir` cannot be read.
[[nodiscard]] Result<Corpus> load_corpus(const std::string& corpus_dir, bool imported,
    const std::vector<int>& synthetic_sizes = { 50, 100, 200 }, int min_lines = 5);

struct CaseResult {
    std::string name;
    std::string set;
    int nodes = 0;
    int edges = 0;
    Metrics metrics;
    /// Nothing when the stability edit could not be measured (Report::no_edit says why).
    std::optional<Drift> drift;
    /// Median time of a fresh layout, and of the layout after the edit from the one before it (the
    /// editor's path, on every keystroke), in ms; nothing without timed runs.
    std::optional<double> time_ms;
    std::optional<double> time_edit_ms;
};

struct Report {
    std::string engine;
    std::string date;
    /// How the benchmark was built and where it ran (build_description), so that times are compared
    /// only with times of a like build. Empty in the reports @diadraw/bench saved.
    std::string build;
    std::vector<CaseResult> cases;
    /// Cases that could not be laid out, with why.
    std::vector<Skipped> failed;
    /// Cases scored without drift, with why: the edit could not be made, or the view does not show
    /// the new element.
    std::vector<Skipped> no_edit;
};

/// The build this benchmark runs in: `release` or `debug`, sanitizers, the compiler and the
/// hardware threads.
[[nodiscard]] std::string build_description();
/// Whether this is an optimized build without sanitizers, whose times mean something.
[[nodiscard]] bool optimized_build();

/// Lays out every case with `engine`: once to score it, and once more after edit_for_stability,
/// from that layout, for the drift. With `runs` above 0 it also times both, each the median of
/// `runs` samples, a sample being a batch of layouts about a millisecond long at least. `progress`
/// is told each case's name before it runs.
[[nodiscard]] Report run(const std::vector<Case>& cases, const Engine& engine, int runs,
    const std::function<void(const std::string&)>& progress = { });

/// The report as JSON, in @diadraw/bench's shape (`engine`, `date`, `cases`, `totals`).
[[nodiscard]] Json to_json(const Report& report);
/// A report from that JSON. Cases without `set` (saved by @diadraw/bench) get the set their name
/// says. Counts must be whole numbers in range, and metrics finite.
[[nodiscard]] Result<Report> report_from_json(const Json& json);

/// A Markdown table of a report, one row per case, then a total for each set and an overall
/// total; with `summary`, the totals only. With a baseline, each cell that differs shows the delta,
/// and the totals add up, column by column, the cases both reports have a value for, so a larger
/// corpus still compares. Times are compared only with a baseline from the same build
/// (Report::build), and then also as the geometric mean of the cases' time ratios, which one slow
/// case cannot dominate.
[[nodiscard]] std::string format_report(const Report& report, const Report* baseline, bool summary);

} // namespace dd::bench
