// The layout benchmark: metrics, synthetic flows, the stability edit, the corpus, runs and
// reports. A port of @diadraw/bench; see bench.hpp.

#include "bench.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <ctime>
#include <exception>
#include <filesystem>
#include <iterator>
#include <limits>
#include <map>
#include <system_error>
#include <thread>
#include <unordered_set>
#include <utility>

#include "diadraw/base/text.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/model/operations.hpp"
#include "host/diagram.hpp"
#include "host/files.hpp"

namespace dd::bench {

namespace fs = std::filesystem;

namespace {

    constexpr double kEps = 1e-6;

    double cross(Point o, Point a, Point b)
    {
        return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x);
    }

    /// Rounded to `decimals` decimals, as @diadraw/bench rounded (JavaScript's Math.round).
    double round_to(double v, int decimals)
    {
        const double scale = std::pow(10.0, decimals);
        return js_round(v * scale) / scale;
    }
    double round1(double v) { return round_to(v, 1); }

    /// The upper of the two middle values for an even count, as @diadraw/bench's median.
    double upper_median(std::vector<double> xs)
    {
        if (xs.empty()) {
            return 0;
        }
        const auto mid = xs.begin() + static_cast<std::ptrdiff_t>(xs.size() / 2);
        std::nth_element(xs.begin(), mid, xs.end());
        return *mid;
    }

    /// The median, the mean of the two middle values for an even count.
    double median(std::vector<double> xs)
    {
        if (xs.empty()) {
            return 0;
        }
        std::ranges::sort(xs);
        const std::size_t n = xs.size();
        return n % 2 ? xs[n / 2] : (xs[n / 2 - 1] + xs[n / 2]) / 2;
    }

    std::string plural(std::size_t n, std::string_view word)
    {
        return std::to_string(n) + " " + std::string(word) + (n == 1 ? "" : "s");
    }

} // namespace

// ── Metrics ─────────────────────────────────────────────────────────────────────────────────────

bool properly_intersect(Point a, Point b, Point c, Point d)
{
    const double d1 = cross(c, d, a);
    const double d2 = cross(c, d, b);
    const double d3 = cross(a, b, c);
    const double d4 = cross(a, b, d);
    return ((d1 > kEps && d2 < -kEps) || (d1 < -kEps && d2 > kEps))
        && ((d3 > kEps && d4 < -kEps) || (d3 < -kEps && d4 > kEps));
}

Metrics measure_layout(const Geometry& geometry, const std::vector<std::string>& leaves)
{
    Metrics m;
    std::vector<const EdgeRoute*> routes;
    routes.reserve(geometry.edges.size());
    for (const auto& route : geometry.edges) {
        routes.push_back(&route);
    }
    for (std::size_t i = 0; i < routes.size(); ++i) {
        const auto& p = routes[i]->points;
        for (std::size_t j = i + 1; j < routes.size(); ++j) {
            const auto& q = routes[j]->points;
            for (std::size_t s = 1; s < p.size(); ++s) {
                for (std::size_t t = 1; t < q.size(); ++t) {
                    if (properly_intersect(p[s - 1], p[s], q[t - 1], q[t])) {
                        ++m.crossings;
                    }
                }
            }
        }
    }
    double length = 0;
    for (const auto* route : routes) {
        const auto& p = route->points;
        m.bends += p.size() > 2 ? static_cast<int>(p.size() - 2) : 0;
        for (std::size_t s = 1; s < p.size(); ++s) {
            length += std::hypot(p[s].x - p[s - 1].x, p[s].y - p[s - 1].y);
        }
    }
    std::vector<const Box*> boxes;
    boxes.reserve(leaves.size());
    for (const auto& id : leaves) {
        if (const auto* b = geometry.nodes.find(id)) {
            boxes.push_back(b);
        }
    }
    for (std::size_t i = 0; i < boxes.size(); ++i) {
        for (std::size_t j = i + 1; j < boxes.size(); ++j) {
            if (boxes[i]->overlaps(*boxes[j], -kEps)) {
                ++m.node_overlaps;
            }
        }
    }
    for (const auto* route : routes) {
        if (route->label && std::ranges::any_of(boxes, [&](const Box* b) {
                return route->label->overlaps(*b, -kEps);
            })) {
            ++m.label_overlaps;
        }
    }
    m.area = js_round(geometry.width * geometry.height);
    m.edge_length = js_round(length);
    m.unmet_hints = static_cast<int>(geometry.ignored_hints.size());
    return m;
}

Drift measure_drift(
    const Geometry& before, const Geometry& after, const std::vector<std::string>& ids)
{
    std::vector<std::pair<Point, Point>> shared; // centre before, centre after
    for (const auto& id : ids) {
        const auto* b = before.nodes.find(id);
        const auto* a = after.nodes.find(id);
        if (b && a) {
            shared.emplace_back(b->center(), a->center());
        }
    }
    if (shared.size() < 2) {
        return { };
    }
    std::vector<double> xs;
    std::vector<double> ys;
    xs.reserve(shared.size());
    ys.reserve(shared.size());
    for (const auto& [b, a] : shared) {
        xs.push_back(a.x - b.x);
        ys.push_back(a.y - b.y);
    }
    const double dx = upper_median(std::move(xs));
    const double dy = upper_median(std::move(ys));
    double sum = 0;
    for (const auto& [b, a] : shared) {
        sum += std::hypot(a.x - b.x - dx, a.y - b.y - dy);
    }
    int flips = 0;
    int pairs = 0;
    for (std::size_t i = 0; i < shared.size(); ++i) {
        for (std::size_t j = i + 1; j < shared.size(); ++j) {
            const auto& [a0, a1] = shared[i];
            const auto& [b0, b1] = shared[j];
            for (const auto axis : { &Point::x, &Point::y }) {
                const double d0 = a0.*axis - b0.*axis;
                const double d1 = a1.*axis - b1.*axis;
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
    return { round1(sum / static_cast<double>(shared.size())),
        pairs ? js_round(static_cast<double>(flips) / pairs * 1000) / 10 : 0 };
}

// ── Inputs ──────────────────────────────────────────────────────────────────────────────────────

double Random::operator()()
{
    state_ += 0x6d2b79f5U;
    std::uint32_t t = state_;
    t = (t ^ (t >> 15)) * (t | 1U);
    t ^= t + (t ^ (t >> 7)) * (t | 61U);
    return static_cast<double>(t ^ (t >> 14)) / 4294967296.0;
}

std::string synthetic_flow(int nodes, std::uint32_t seed)
{
    Random rnd(seed);
    const int layers
        = std::max(2, static_cast<int>(js_round(std::sqrt(static_cast<double>(nodes)))));
    std::vector<int> layer_of;
    layer_of.reserve(static_cast<std::size_t>(nodes));
    std::string text = "model {\n";
    for (int i = 0; i < nodes; ++i) {
        layer_of.push_back(i == 0 ? 0 : 1 + static_cast<int>(std::floor(rnd() * (layers - 1))));
        const bool decision = rnd() < 0.15;
        text += "  n" + std::to_string(i) + (decision ? " = decision" : " = process") + " \"Step "
            + std::to_string(i) + "\"\n";
    }
    // @diadraw/bench kept its lines in an object by id: a line drawn twice keeps its first place
    // and its last label.
    std::vector<std::pair<std::string, bool>> lines; // "nA -> nB", labelled
    std::map<std::string, std::size_t, std::less<>> line_at;
    std::vector<int> earlier;
    for (int i = 1; i < nodes; ++i) {
        earlier.clear();
        for (int j = 0; j < nodes; ++j) {
            if (layer_of[static_cast<std::size_t>(j)] < layer_of[static_cast<std::size_t>(i)]) {
                earlier.push_back(j);
            }
        }
        const int links = rnd() < 0.3 ? 2 : 1;
        for (int k = 0; k < links && !earlier.empty(); ++k) {
            const int from = earlier[static_cast<std::size_t>(
                std::floor(rnd() * static_cast<double>(earlier.size())))];
            std::string line = "n" + std::to_string(from) + " -> n" + std::to_string(i);
            const bool label = rnd() < 0.2;
            if (auto it = line_at.find(line); it != line_at.end()) {
                lines[it->second].second = label;
            } else {
                line_at.emplace(line, lines.size());
                lines.emplace_back(std::move(line), label);
            }
        }
    }
    for (const auto& [line, label] : lines) {
        text += "  " + line + (label ? " \"yes\"\n" : "\n");
    }
    text += "}\n\nview all {\n  include *\n  layout layered direction down\n}\n";
    return text;
}

std::vector<std::string> leaves_of(const ResolvedView& view)
{
    std::unordered_set<std::string_view> parents;
    for (const auto& e : view.elements) {
        if (e.parent) {
            parents.insert(*e.parent);
        }
    }
    std::vector<std::string> out;
    for (const auto& e : view.elements) {
        if (!parents.contains(e.id) && !view.is_port(e.id)) {
            out.push_back(e.id);
        }
    }
    return out;
}

Result<Edit> edit_for_stability(const Model& model, const ResolvedView& view, std::string_view seed)
{
    // FNV-1a over the bytes of the name, as @diadraw/bench hashed its (ASCII) case names.
    std::uint32_t h = 2166136261U;
    for (const char ch : seed) {
        h = (h ^ static_cast<unsigned char>(ch)) * 16777619U;
    }
    Random rnd(h);
    std::vector<const Element*> leaves;
    for (const auto& id : leaves_of(view)) {
        if (!drawn_only(id)) {
            if (const auto* e = model.elements.find(id)) {
                leaves.push_back(e);
            }
        }
    }
    if (leaves.empty()) {
        return Error { "no leaf to add an element beside" };
    }
    const auto pick = [&](std::size_t n) {
        return static_cast<std::size_t>(std::floor(rnd() * static_cast<double>(n)));
    };
    const Element& anchor = *leaves[pick(leaves.size())];
    Element added;
    added.id = anchor.parent ? *anchor.parent + ".bench_new" : "bench_new";
    added.kind = "process";
    added.name = "New step";
    added.parent = anchor.parent;
    added.group = anchor.group;
    Edit edit { model, added.id };
    const auto apply = [&](const Operation& op) -> std::optional<Error> {
        auto applied = apply_in_place(edit.model, op, Inverse::Discarded);
        if (!applied) {
            return applied.error();
        }
        return std::nullopt;
    };
    const auto line = [](std::string id, const std::string& from, const std::string& to) {
        Relationship r;
        r.id = std::move(id);
        r.source.element = from;
        r.target.element = to;
        return Operation { op::AddRelationship { std::move(r) } };
    };
    if (auto e = apply(Operation { op::AddElement { std::move(added) } })) {
        return *e;
    }
    if (auto e = apply(line("bench_new_1", anchor.id, edit.added))) {
        return *e;
    }
    if (leaves.size() >= 3) {
        const Element* a = leaves[pick(leaves.size())];
        std::vector<const Element*> others;
        for (const auto* e : leaves) {
            if (e != a) {
                others.push_back(e);
            }
        }
        const Element* b = others[pick(others.size())];
        if (auto e = apply(line("bench_new_2", a->id, b->id))) {
            return *e;
        }
    }
    // A view that lists its elements has to list the new one too.
    if (const auto* v = edit.model.views.find(view.view.id);
        v && std::ranges::find(v->include, "*") == v->include.end()) {
        View listed = *v;
        listed.include.push_back(edit.added);
        if (auto e = apply(Operation { op::ReplaceView { std::move(listed) } })) {
            return *e;
        }
    }
    return edit;
}

// ── Engines ─────────────────────────────────────────────────────────────────────────────────────
// engines() is in engines.cpp.

const Engine* engine_named(std::string_view name)
{
    for (const auto& e : engines()) {
        if (e.name == name) {
            return &e;
        }
    }
    return nullptr;
}

// ── Corpus ──────────────────────────────────────────────────────────────────────────────────────

namespace {

    /// The importer for a file, by its name, as tools/import-coverage.mjs tells them apart.
    std::optional<io::Format> format_of(std::string name)
    {
        for (auto& c : name) {
            c = ascii_lower(c);
        }
        const auto ends = [&](std::string_view suffix) { return name.ends_with(suffix); };
        if (ends(".mmd") || ends(".mermaid")) {
            return io::Format::Mermaid;
        }
        if (ends(".puml") || ends(".plantuml") || ends(".pu") || ends(".wsd")) {
            return io::Format::PlantUml;
        }
        if (ends(".dsl") || ends(".json")) {
            return io::Format::Structurizr;
        }
        if (ends(".drawio") || ends(".dio") || ends(".xml") || ends(".drawio.png")
            || ends(".drawio.svg")) {
            return io::Format::Drawio;
        }
        if (ends(".bpmn") || ends(".bpmn2")) {
            return io::Format::Bpmn;
        }
        return std::nullopt;
    }

    /// Adds a case for each view of `model` the layered engine lays out, and that draws at least
    /// `min_lines` lines; counts the others.
    void add_views(Corpus& corpus, const Model& parsed, LibraryArt art, const std::string& name,
        const std::string& set, int min_lines)
    {
        auto model = std::make_shared<const Model>(with_default_view(parsed));
        auto shared_art = std::make_shared<const LibraryArt>(std::move(art));
        for (const auto& view : model->views) {
            if (view.layout.algorithm != "layered" || view.scenario) {
                ++corpus.other_views;
                continue;
            }
            if (min_lines > 0) {
                auto resolved = resolve_view(*model, view.id, kind_bases(shared_art->kinds));
                if (resolved && static_cast<int>(resolved->relationships.size()) < min_lines) {
                    ++corpus.small_views;
                    continue;
                }
            }
            corpus.cases.push_back({ name + "/" + view.id, set, model, shared_art, view.id });
        }
    }

    /// Parses DiaDraw text as the apps do, with its libraries resolved for `file` (none: built-in
    /// libraries only), and adds its views; the first error when it has any.
    std::optional<std::string> add_source(Corpus& corpus, std::string_view source,
        const std::optional<std::string>& file, const std::string& name, const std::string& set,
        int min_lines = 0)
    {
        auto analysis = file ? host::analyze(source, *file) : host::analyze(source);
        if (analysis.errors > 0) {
            for (const auto& d : analysis.parse.diagnostics) {
                if (d.severity == dsl::Severity::Error) {
                    return host::format_diagnostic(d);
                }
            }
        }
        add_views(
            corpus, analysis.parse.model, analysis.libraries.set.renderer(), name, set, min_lines);
        return std::nullopt;
    }

    /// The regular files in `dir` (with `recursive`, in its folders too) that `keep` accepts,
    /// sorted; a problem reading the folder goes to `skipped`.
    template <class Iterator, class Keep>
    std::vector<fs::path> files_in(const fs::path& dir, Keep keep, std::vector<Skipped>& skipped)
    {
        std::vector<fs::path> files;
        std::error_code ec;
        for (Iterator it(dir, ec); !ec && it != Iterator { }; it.increment(ec)) {
            std::error_code type_ec;
            if (it->is_regular_file(type_ec) && keep(it->path())) {
                files.push_back(it->path());
            }
        }
        if (ec) {
            skipped.push_back({ host::path_utf8(dir), ec.message() });
        }
        std::ranges::sort(files);
        return files;
    }

    /// A path under `root` as the case names write it: relative, with `/`.
    std::string relative_name(const fs::path& path, const fs::path& root)
    {
        std::string out = host::path_utf8(path.lexically_relative(root));
        std::ranges::replace(out, '\\', '/');
        return out;
    }

    bool importable(const fs::path& path)
    {
        return format_of(host::path_utf8(path.filename())).has_value();
    }

} // namespace

Result<Corpus> load_corpus(const std::string& corpus_dir, bool imported,
    const std::vector<int>& synthetic_sizes, int min_lines)
{
    const fs::path root = host::utf8_path(corpus_dir);
    std::error_code ec;
    if (!fs::is_directory(root, ec)) {
        return Error { "cannot read the corpus folder " + corpus_dir };
    }
    Corpus corpus;
    const auto drawn = files_in<fs::directory_iterator>(
        root, [](const fs::path& p) { return p.extension() == ".draw"; }, corpus.skipped);
    for (const auto& path : drawn) {
        const std::string file = host::path_utf8(path);
        const std::string rel = relative_name(path, root);
        const auto source = host::read_file(file);
        if (!source) {
            corpus.skipped.push_back({ rel, "cannot read it" });
            continue;
        }
        if (auto error
            = add_source(corpus, *source, file, rel.substr(0, rel.size() - 5), "corpus")) {
            corpus.skipped.push_back({ rel, *error });
        }
    }
    for (const int size : synthetic_sizes) {
        // Named after the flow alone, as @diadraw/bench named them (no "/all").
        const std::string name = "synthetic/flow-" + std::to_string(size);
        const std::size_t before = corpus.cases.size();
        if (auto error = add_source(corpus, synthetic_flow(size, static_cast<std::uint32_t>(size)),
                std::nullopt, name, "synthetic")) {
            corpus.skipped.push_back({ name, *error });
        }
        for (std::size_t i = before; i < corpus.cases.size(); ++i) {
            corpus.cases[i].name = name;
        }
    }
    if (!imported) {
        return corpus;
    }
    std::unordered_set<std::string> seen;
    for (const std::string set : { "bpmn", "drawio", "fixtures", "plantuml", "structurizr" }) {
        const fs::path dir = root / set;
        if (!fs::is_directory(dir, ec)) {
            continue;
        }
        for (const auto& path :
            files_in<fs::recursive_directory_iterator>(dir, importable, corpus.skipped)) {
            const std::string file = host::path_utf8(path);
            const std::string rel = relative_name(path, root);
            const auto data = host::read_file(file);
            if (!data) {
                corpus.skipped.push_back({ rel, "cannot read it" });
                continue;
            }
            // Without positions, so that the layout places every diagram.
            auto result = host::import_text(
                *data, *format_of(host::path_utf8(path.filename())), file, /*keep_geometry=*/false);
            if (!result) {
                corpus.skipped.push_back({ rel, result.error().message });
                continue;
            }
            std::string text = host::print_imported(result->model);
            Corpus one;
            if (auto error = add_source(one, text, file, rel, set, min_lines)) {
                corpus.skipped.push_back({ rel, *error });
                continue;
            }
            // A copy of a diagram already in (one fixture in several projects) would count it
            // twice.
            if (!one.cases.empty() && !seen.insert(std::move(text)).second) {
                ++corpus.duplicates;
                continue;
            }
            std::ranges::move(one.cases, std::back_inserter(corpus.cases));
            corpus.other_views += one.other_views;
            corpus.small_views += one.small_views;
        }
    }
    return corpus;
}

// ── Runs ────────────────────────────────────────────────────────────────────────────────────────

namespace {

    constexpr bool kSanitized =
#if defined(__SANITIZE_ADDRESS__)
        true;
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
        true;
#else
        false;
#endif
#else
        false;
#endif

    constexpr bool kOptimized =
#ifdef NDEBUG
        !kSanitized;
#else
        false;
#endif

} // namespace

std::string build_description()
{
#ifdef NDEBUG
    std::string out = "release";
#else
    std::string out = "debug";
#endif
    if (kSanitized) {
        out += ", ASan";
    }
#if defined(__clang__)
    out += ", clang " + std::to_string(__clang_major__) + "." + std::to_string(__clang_minor__);
#elif defined(__GNUC__)
    out += ", gcc " + std::to_string(__GNUC__) + "." + std::to_string(__GNUC_MINOR__);
#elif defined(_MSC_VER)
    out += ", msvc " + std::to_string(_MSC_VER);
#endif
    out += ", " + std::to_string(std::thread::hardware_concurrency()) + " threads";
    return out;
}

bool optimized_build() { return kOptimized; }

namespace {

    std::string now_iso()
    {
        const std::time_t t
            = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
        std::tm tm { };
#ifdef _WIN32
        gmtime_s(&tm, &t);
#else
        gmtime_r(&t, &tm);
#endif
        char buf[32];
        std::strftime(buf, sizeof buf, "%Y-%m-%dT%H:%M:%SZ", &tm);
        return buf;
    }

    using Clock = std::chrono::steady_clock;
    double ms_since(Clock::time_point start)
    {
        return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    }

    /// The median time of `layout`, in ms, over `runs` samples. A sample is a batch of layouts
    /// about a millisecond long at least (sized from one more, warm layout), so that layouts of a
    /// few microseconds still time well. The layouts of a batch are freed after it, outside the
    /// timer: the time is the layout's alone, though the editor frees the previous layout on each
    /// keystroke too.
    template <class F> double time_layouts(const F& layout, int runs)
    {
        auto start = Clock::now();
        (void)layout();
        const double once = ms_since(start);
        const int batch
            = std::clamp(static_cast<int>(std::ceil(1.0 / std::max(once, 1e-3))), 1, 1000);
        std::vector<Geometry> kept;
        kept.reserve(static_cast<std::size_t>(batch));
        std::vector<double> samples;
        samples.reserve(static_cast<std::size_t>(runs));
        for (int r = 0; r < runs; ++r) {
            start = Clock::now();
            for (int k = 0; k < batch; ++k) {
                kept.push_back(layout());
            }
            samples.push_back(ms_since(start) / batch);
            kept.clear();
        }
        return median(std::move(samples));
    }

    /// Kept to the microsecond.
    double round_ms(double ms) { return round_to(ms, 3); }

} // namespace

Report run(const std::vector<Case>& cases, const Engine& engine, int runs,
    const std::function<void(const std::string&)>& progress)
{
    Report report { engine.name, now_iso(), build_description(), { }, { }, { } };
    for (const auto& c : cases) {
        if (progress) {
            progress(c.name);
        }
        try {
            auto prepared = host::prepare_view(*c.model, c.view, *c.art);
            if (!prepared) {
                report.failed.push_back({ c.name, prepared.error().message });
                continue;
            }
            const auto& view = prepared->view;
            const auto& measure = prepared->measure;
            const Geometry geometry
                = engine.layout(view, measure, nullptr); // warm-up, and the layout scored
            const auto leaves = leaves_of(view);
            CaseResult r;
            r.name = c.name;
            r.set = c.set;
            r.nodes = static_cast<int>(view.elements.size());
            r.edges = static_cast<int>(view.relationships.size());
            r.metrics = measure_layout(geometry, leaves);
            if (runs > 0) {
                r.time_ms = round_ms(
                    time_layouts([&] { return engine.layout(view, measure, nullptr); }, runs));
            }
            // Stability: the view again after a small edit, starting from this layout.
            auto edit = edit_for_stability(*c.model, view, c.name);
            if (!edit) {
                report.no_edit.push_back({ c.name, edit.error().message });
                report.cases.push_back(std::move(r));
                continue;
            }
            auto after = host::prepare_view(edit->model, c.view, *c.art);
            if (!after) {
                report.no_edit.push_back({ c.name, after.error().message });
            } else if (std::ranges::none_of(after->view.elements,
                           [&](const Element& e) { return e.id == edit->added; })) {
                report.no_edit.push_back(
                    { c.name, "the view does not show the element the edit adds" });
            } else {
                const auto& edited = after->view;
                const auto& edited_measure = after->measure;
                const Geometry moved = engine.layout(edited, edited_measure, &geometry);
                r.drift = measure_drift(geometry, moved, leaves);
                if (runs > 0) {
                    r.time_edit_ms = round_ms(time_layouts(
                        [&] { return engine.layout(edited, edited_measure, &geometry); }, runs));
                }
            }
            report.cases.push_back(std::move(r));
        } catch (const std::exception& e) {
            report.failed.push_back({ c.name, e.what() });
        }
    }
    return report;
}

// ── Reports ─────────────────────────────────────────────────────────────────────────────────────

namespace {

    /// The columns of a case, in @diadraw/bench's JSON names.
    struct Column {
        const char* key;
        std::optional<double> (*get)(const CaseResult&);
        bool shown; ///< in the Markdown table (nodeOverlaps is saved, not shown)
        bool time; ///< compared only between like builds
        int decimals; ///< how totals and deltas are rounded
    };

    constexpr Column kColumns[] = {
        { "nodes", [](const CaseResult& r) -> std::optional<double> { return r.nodes; }, true,
            false, 0 },
        { "edges", [](const CaseResult& r) -> std::optional<double> { return r.edges; }, true,
            false, 0 },
        { "crossings",
            [](const CaseResult& r) -> std::optional<double> { return r.metrics.crossings; }, true,
            false, 0 },
        { "bends", [](const CaseResult& r) -> std::optional<double> { return r.metrics.bends; },
            true, false, 0 },
        { "area", [](const CaseResult& r) -> std::optional<double> { return r.metrics.area; }, true,
            false, 0 },
        { "edgeLength",
            [](const CaseResult& r) -> std::optional<double> { return r.metrics.edge_length; },
            true, false, 0 },
        { "nodeOverlaps",
            [](const CaseResult& r) -> std::optional<double> { return r.metrics.node_overlaps; },
            false, false, 0 },
        { "labelOverlaps",
            [](const CaseResult& r) -> std::optional<double> { return r.metrics.label_overlaps; },
            true, false, 0 },
        { "unmetHints",
            [](const CaseResult& r) -> std::optional<double> { return r.metrics.unmet_hints; },
            true, false, 0 },
        { "drift",
            [](const CaseResult& r) {
                return r.drift ? std::optional(r.drift->drift) : std::nullopt;
            },
            true, false, 1 },
        { "orderFlips",
            [](const CaseResult& r) {
                return r.drift ? std::optional(r.drift->order_flips) : std::nullopt;
            },
            true, false, 1 },
        { "timeMs", [](const CaseResult& r) { return r.time_ms; }, true, true, 2 },
        { "timeEditMs", [](const CaseResult& r) { return r.time_edit_ms; }, true, true, 2 },
    };
    constexpr std::size_t kColumnCount = std::size(kColumns);
    using Row = std::array<std::optional<double>, kColumnCount>;

    Row row_of(const CaseResult& r)
    {
        Row row { };
        for (std::size_t i = 0; i < kColumnCount; ++i) {
            row[i] = kColumns[i].get(r);
        }
        return row;
    }

    /// Adds `row` and its baseline `base` to `shared` and `before`, each column only where both
    /// have it, so that the two sums are over the same cases.
    void add_pair(Row& shared, Row& before, const Row& row, const Row& base)
    {
        for (std::size_t i = 0; i < kColumnCount; ++i) {
            if (row[i] && base[i]) {
                shared[i] = shared[i].value_or(0) + *row[i];
                before[i] = before[i].value_or(0) + *base[i];
            }
        }
    }

    /// Adds `row` to `sum`: a column is in the sum once any row has it.
    void add_to(Row& sum, const Row& row)
    {
        for (std::size_t i = 0; i < kColumnCount; ++i) {
            if (row[i]) {
                sum[i] = sum[i].value_or(0) + *row[i];
            }
        }
    }

    Row rounded(Row row)
    {
        for (std::size_t i = 0; i < kColumnCount; ++i) {
            if (row[i]) {
                row[i] = round_to(*row[i], kColumns[i].decimals);
            }
        }
        return row;
    }

    /// The set @diadraw/bench's names imply: `synthetic/…` or a hand-written file's.
    std::string set_of_name(std::string_view name)
    {
        if (name.starts_with("synthetic/")) {
            return "synthetic";
        }
        return "corpus";
    }

    Json skipped_json(const std::vector<Skipped>& list)
    {
        Json out = Json::array();
        for (const auto& f : list) {
            Json j = Json::object();
            j.add("name", f.file);
            j.add("reason", f.reason);
            out.push(std::move(j));
        }
        return out;
    }

} // namespace

Json to_json(const Report& report)
{
    Json cases = Json::array();
    Row total { };
    for (const auto& c : report.cases) {
        Json j = Json::object();
        j.add("name", c.name);
        j.add("set", c.set);
        const Row row = row_of(c);
        add_to(total, row);
        for (std::size_t i = 0; i < kColumnCount; ++i) {
            if (row[i]) {
                j.add(kColumns[i].key, *row[i]);
            }
        }
        cases.push(std::move(j));
    }
    Json totals = Json::object();
    total = rounded(total);
    for (std::size_t i = 0; i < kColumnCount; ++i) {
        if (total[i]) {
            totals.add(kColumns[i].key, *total[i]);
        }
    }
    Json out = Json::object();
    out.add("engine", report.engine);
    out.add("date", report.date);
    out.add("build", report.build);
    out.add("cases", std::move(cases));
    out.add("totals", std::move(totals));
    if (!report.failed.empty()) {
        out.add("failed", skipped_json(report.failed));
    }
    if (!report.no_edit.empty()) {
        out.add("noEdit", skipped_json(report.no_edit));
    }
    return out;
}

Result<Report> report_from_json(const Json& json)
{
    const auto* cases = json.get("cases");
    if (!cases || !cases->is_array()) {
        return Error { "not a benchmark report: no \"cases\"" };
    }
    const auto text = [&](const char* key) {
        const auto* v = json.get(key);
        return v && v->is_string() ? v->as_string() : std::string();
    };
    Report report;
    report.engine = text("engine");
    report.date = text("date");
    report.build = text("build");
    for (const auto& c : cases->as_array()) {
        const auto* name = c.get("name");
        if (!name || !name->is_string()) {
            return Error { "a case has no name" };
        }
        std::optional<std::string> problem;
        const auto num = [&](const char* key) -> std::optional<double> {
            const auto* v = c.get(key);
            if (!v || !v->is_number()) {
                return std::nullopt;
            }
            if (!std::isfinite(v->as_number())) {
                problem = std::string(key) + " is not a finite number";
                return std::nullopt;
            }
            return v->as_number();
        };
        const auto count = [&](const char* key) {
            const double v = num(key).value_or(0);
            if (v != std::floor(v) || v < 0 || v > std::numeric_limits<int>::max()) {
                problem = std::string(key) + " is not a count";
                return 0;
            }
            return static_cast<int>(v);
        };
        CaseResult r;
        r.name = name->as_string();
        const auto* set = c.get("set");
        r.set = set && set->is_string() ? set->as_string() : set_of_name(r.name);
        r.nodes = count("nodes");
        r.edges = count("edges");
        r.metrics.crossings = count("crossings");
        r.metrics.bends = count("bends");
        r.metrics.area = num("area").value_or(0);
        r.metrics.edge_length = num("edgeLength").value_or(0);
        r.metrics.node_overlaps = count("nodeOverlaps");
        r.metrics.label_overlaps = count("labelOverlaps");
        r.metrics.unmet_hints = count("unmetHints");
        const auto drift = num("drift");
        const auto flips = num("orderFlips");
        if (drift || flips) {
            r.drift = Drift { drift.value_or(0), flips.value_or(0) };
        }
        r.time_ms = num("timeMs");
        r.time_edit_ms = num("timeEditMs");
        if (problem) {
            return Error { "case \"" + r.name + "\": " + *problem };
        }
        report.cases.push_back(std::move(r));
    }
    return report;
}

std::string format_report(const Report& report, const Report* baseline, bool summary)
{
    std::map<std::string_view, const CaseResult*, std::less<>> base;
    if (baseline) {
        for (const auto& c : baseline->cases) {
            base.emplace(c.name, &c);
        }
    }
    // Times compare only with a report diadraw-bench saved from the same build (type, sanitizers,
    // compiler, threads): not with ELK in JavaScript, the engine in WebAssembly, or a debug build.
    // Whether it ran on the same machine is still the reader's to check.
    const bool times_compare
        = baseline && !baseline->build.empty() && baseline->build == report.build;
    const auto cell
        = [&](std::size_t column, std::optional<double> value, std::optional<double> before) {
              if (!value) {
                  return std::string("–");
              }
              std::string out = js_number_string(*value);
              if (!before || (kColumns[column].time && !times_compare)) {
                  return out;
              }
              const double delta = round_to(*value - *before, kColumns[column].decimals);
              if (delta == 0) {
                  return out;
              }
              return out + " (" + (delta > 0 ? "+" : "") + js_number_string(delta) + ")";
          };
    const auto line = [&](const std::string& label, const Row& row, const Row* before) {
        std::string out = "| " + label + " |";
        for (std::size_t i = 0; i < kColumnCount; ++i) {
            if (kColumns[i].shown) {
                out += " " + cell(i, row[i], before ? before->at(i) : std::nullopt) + " |";
            }
        }
        return out + "\n";
    };
    std::string out = "| case |";
    std::string rule = "| --- |";
    for (const auto& col : kColumns) {
        if (col.shown) {
            out += std::string(" ") + col.key + " |";
            rule += " ---: |";
        }
    }
    out += "\n" + rule + "\n";
    // Totals per set, in the order the sets first come, and overall. With a baseline they add up
    // the cases both reports have, so the deltas compare like with like.
    struct Sum {
        Row row { }; ///< every case
        Row shared { }; ///< the cases the baseline has too
        Row before { }; ///< those cases in the baseline
        std::size_t cases = 0;
        std::size_t in_both = 0;
    };
    std::vector<std::pair<std::string, Sum>> sets;
    Sum all;
    // The logarithms of the time ratios against the baseline (fresh, after the edit), for their
    // geometric mean.
    std::array<std::vector<double>, 2> log_ratios;
    for (const auto& c : report.cases) {
        const Row row = row_of(c);
        const auto it = base.find(c.name);
        const std::optional<Row> before
            = it == base.end() ? std::nullopt : std::optional(row_of(*it->second));
        if (!summary) {
            out += line(c.name, row, before ? &*before : nullptr);
        }
        auto set = std::ranges::find(sets, c.set, &std::pair<std::string, Sum>::first);
        if (set == sets.end()) {
            set = sets.insert(sets.end(), { c.set, Sum { } });
        }
        for (Sum* s : { &set->second, &all }) {
            ++s->cases;
            add_to(s->row, row);
            if (!before) {
                continue;
            }
            ++s->in_both;
            add_pair(s->shared, s->before, row, *before);
        }
        if (times_compare && it != base.end()) {
            const std::array<std::pair<std::optional<double>, std::optional<double>>, 2> times {
                std::pair { c.time_ms, it->second->time_ms },
                std::pair { c.time_edit_ms, it->second->time_edit_ms }
            };
            for (std::size_t k = 0; k < times.size(); ++k) {
                if (times[k].first.value_or(0) > 0 && times[k].second.value_or(0) > 0) {
                    log_ratios[k].push_back(std::log(*times[k].first / *times[k].second));
                }
            }
        }
    }
    const auto total = [&](const std::string& name, const Sum& s) {
        const std::string label = "**" + name + "** (" + plural(s.cases, "case");
        if (s.in_both == 0) {
            out += line(
                label + (baseline ? ", none in the baseline)" : ")"), rounded(s.row), nullptr);
            return;
        }
        const Row before = rounded(s.before);
        if (s.in_both == s.cases) {
            out += line(label + ")", rounded(s.row), &before);
        } else {
            out += line(label + ", the " + std::to_string(s.in_both) + " in the baseline)",
                rounded(s.shared), &before);
        }
    };
    for (const auto& [name, s] : sets) {
        total(name, s);
    }
    total("total", all);
    if (baseline && !times_compare) {
        out += "\nTimes are not compared: the baseline was not saved by diadraw-bench in this "
               "build ("
            + report.build + (baseline->build.empty() ? "" : "; the baseline's: " + baseline->build)
            + ").\n";
    } else if (!log_ratios[0].empty() || !log_ratios[1].empty()) {
        const auto mean_ratio = [](const std::vector<double>& logs) {
            double sum = 0;
            for (const double l : logs) {
                sum += l;
            }
            return js_number_string(round_to(std::exp(sum / static_cast<double>(logs.size())), 3));
        };
        std::vector<std::string> parts;
        if (!log_ratios[0].empty()) {
            parts.push_back("×" + mean_ratio(log_ratios[0]) + " for a fresh layout ("
                + plural(log_ratios[0].size(), "case") + ")");
        }
        if (!log_ratios[1].empty()) {
            parts.push_back("×" + mean_ratio(log_ratios[1]) + " after the edit ("
                + plural(log_ratios[1].size(), "case") + ")");
        }
        out += "\nTime against the baseline, the geometric mean of the cases' ratios: "
            + parts.front();
        if (parts.size() > 1) {
            out += ", " + parts[1];
        }
        out += ".\n";
    }
    return out;
}

} // namespace dd::bench
