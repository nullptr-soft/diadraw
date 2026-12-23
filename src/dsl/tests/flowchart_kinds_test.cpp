// The flowchart library: its kinds are built on the built-in process or on its own data kind, so
// a selector or a style block for either reaches the family; each draws its flowchart outline in
// the shared renderer and as draw.io's flowchart stencil; a communication link has a zig-zag.

#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/base/json.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace flowchart_kinds_test {

using namespace dd;

namespace {

    using Ids = std::vector<std::string>;

    Model model_of(const std::string& source)
    {
        auto r = dsl::parse(source);
        for (const auto& d : r.diagnostics) {
            ADD_FAILURE() << d.line << ": " << d.message;
        }
        return with_default_view(r.model);
    }

    Ids shown(const Model& model, std::string_view view)
    {
        auto resolved = resolve_view(model, view, library::builtin_kind_bases(model.libraries));
        EXPECT_TRUE(resolved.ok()) << (resolved.ok() ? "" : resolved.error().message);
        Ids out;
        if (resolved.ok()) {
            for (const auto& e : resolved->elements) {
                out.push_back(e.id);
            }
        }
        return out;
    }

    /// The `d` of the first path in an edge's group.
    std::string first_path(const std::string& group)
    {
        auto at = group.find("<path d=\"");
        if (at == std::string::npos) {
            return "";
        }
        at += 9;
        return group.substr(at, group.find('"', at) - at);
    }

    const char* const kFamily = R"(use "flowchart@^1" as fc
model {
  step = process "Step"
  merge = fc:merge "Merge"
  sorted = fc:sort "Sort"
  input = fc:data "Input"
  reel = fc:tape "Tape"
  sheets = fc:documents "Reports"
}
)";

} // namespace

TEST(FlowchartKinds, TheLibraryHasTheVocabulary)
{
    const auto& kinds = library::builtin_kind_ids("flowchart");
    EXPECT_EQ(kinds.size(), 27u);
    for (const char* k : { "predefined", "preparation", "manual", "auxiliary", "merge", "extract",
             "collate", "sort", "delay", "data", "document", "documents", "manualinput", "card",
             "carddeck", "cardfile", "papertape", "tape", "drum", "disk", "internal", "stored",
             "offline", "display", "parallel", "loop", "comment" }) {
        EXPECT_TRUE(kinds.count(k)) << k;
    }
    EXPECT_EQ(library::builtin_relationship_kind_ids("flowchart"),
        (std::set<std::string, std::less<>> {
            "annotates", "deferred", "jump", "link", "transport" }));
    // process, decision, start and end stay built in.
    for (const char* k : { "process", "decision", "start", "end" }) {
        EXPECT_FALSE(kinds.count(k)) << k;
    }
}

TEST(FlowchartKinds, EachKindIsBuiltOnProcessOrOnData)
{
    Model model = model_of(kFamily);
    const KindBaseResolver bases = library::builtin_kind_bases(model.libraries);
    EXPECT_EQ(kind_lineage(model.kinds, "fc:merge", bases), (Ids { "fc:merge", "process" }));
    EXPECT_EQ(kind_lineage(model.kinds, "fc:tape", bases), (Ids { "fc:tape", "fc:data" }));
    EXPECT_EQ(kind_lineage(model.kinds, "fc:data", bases), (Ids { "fc:data" }));
    // The resolved library says the same.
    const LibraryArt art = test::builtin_art(model);
    auto merge = art.kinds("fc:merge");
    ASSERT_TRUE(merge);
    EXPECT_EQ(merge->base, std::optional<std::string>("process"));
    EXPECT_EQ(merge->outline, std::optional<std::string>("merge"));
    EXPECT_EQ(merge->notation, "flowchart:merge");
    auto reel = art.kinds("fc:tape");
    ASSERT_TRUE(reel);
    EXPECT_EQ(reel->base, std::optional<std::string>("fc:data"));
    EXPECT_EQ(reel->outline, std::optional<std::string>("tape"));
}

TEST(FlowchartKinds, ASelectorForProcessOrDataReachesTheFamily)
{
    Model model = model_of(std::string(kFamily) + R"(view operations { include process }
view media { include fc:data }
)");
    EXPECT_EQ(shown(model, "operations"), (Ids { "step", "merge", "sorted" }));
    EXPECT_EQ(shown(model, "media"), (Ids { "input", "reel", "sheets" }));
}

TEST(FlowchartKinds, AStyleBlockForProcessColoursTheOperations)
{
    Model model = model_of(std::string(kFamily) + "style process { fill \"#123456\" }\n");
    const std::string svg = test::render_with_libraries(model, "default");
    for (const char* id : { "step", "merge", "sorted" }) {
        EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", id), "#123456")) << id;
    }
    for (const char* id : { "input", "reel" }) {
        EXPECT_FALSE(test::contains(test::item_svg(svg, "dd-node", id), "#123456")) << id;
    }
}

TEST(FlowchartKinds, EveryNewOutlineIsABaseShapeThatDraws)
{
    const Box b { 10, 20, 120, 60 };
    for (const char* shape : { "delay", "display", "stored", "internal", "tape", "drum",
             "documents", "papertape", "manualinput", "manual", "merge", "extract", "collate",
             "sort", "offline", "parallel", "bracket", "cardfile" }) {
        EXPECT_TRUE(is_base_shape(shape)) << shape;
        EXPECT_NE(std::ranges::find(base_shapes(), shape), base_shapes().end()) << shape;
        const std::string svg = shape_svg(shape, b, "fill=\"#ffffff\" stroke=\"#000000\"");
        EXPECT_FALSE(svg.empty()) << shape;
        EXPECT_FALSE(test::contains(svg, "NaN")) << shape << ": " << svg;
        // A degenerate box draws without NaNs too.
        EXPECT_FALSE(test::contains(
            shape_svg(shape, Box { 0, 0, 0, 0 }, "fill=\"#ffffff\" stroke=\"#000000\""), "NaN"))
            << shape;
    }
    // The open outlines keep the whole box clickable, unpainted.
    for (const char* shape : { "parallel", "bracket" }) {
        EXPECT_TRUE(test::contains(
            shape_svg(shape, b, "fill=\"#ffffff\" stroke=\"#000000\""), "pointer-events=\"all\""))
            << shape;
    }
}

TEST(FlowchartKinds, ElementsDrawTheirOutlines)
{
    Model model = model_of(R"(use "flowchart@^1" as fc
model {
  m = fc:merge "Merge"
  b = fc:parallel
  c = fc:comment "Nightly"
}
)");
    const std::string svg = test::render_with_libraries(model, "default");
    // A triangle, point down: across the top, then to the middle of the bottom edge.
    const Geometry g = test::layout_with_libraries(model, "default");
    const Box* m = g.nodes.find("m");
    ASSERT_TRUE(m);
    const std::string merge = test::item_svg(svg, "dd-node", "m");
    EXPECT_TRUE(test::contains(merge,
        " L" + js_number_string(m->x + m->width / 2) + "," + js_number_string(m->y + m->height)
            + " Z"))
        << merge;
    // The parallel bars draw no name; the comment's text starts at its bracket.
    EXPECT_FALSE(test::contains(test::item_svg(svg, "dd-node", "b"), "<text")) << svg;
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "c"), "text-anchor=\"start\""))
        << svg;
}

TEST(FlowchartKinds, LineKindsDrawTheirNotation)
{
    auto chart
        = [](const std::string& link) {
              return model_of(R"(use "flowchart@^1" as fc
model {
  a = process "A"
  b = process "B"
  c = process "C"
  d = process "D"
  e = process "E"
  a -> b
  b -> c
  a )" + link + R"( c
  c -[fc:transport]-> d
  d -[fc:jump]-> e
  e -[fc:annotates]-> a
}
view v {
  include *
  layout layered direction right
}
)");
          };
    const std::string svg = test::render_with_libraries(chart("-[fc:link]->"), "v");
    auto corners = [](const std::string& d) {
        return std::ranges::count_if(d, [](char ch) { return ch == 'L' || ch == 'M'; });
    };
    const std::string plain = first_path(
        test::item_svg(test::render_with_libraries(chart("->"), "v"), "dd-edge", "a-&gt;c"));
    const std::string link = first_path(test::item_svg(svg, "dd-edge", "a-&gt;c"));
    ASSERT_FALSE(plain.empty()) << svg;
    ASSERT_FALSE(link.empty()) << svg;
    // The zig-zag adds four corners to the same route.
    EXPECT_EQ(corners(link), corners(plain) + 4) << plain << " / " << link;
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-edge", "c-&gt;d"), "doubleBlock")) << svg;
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-edge", "d-&gt;e"), "baseDash")) << svg;
    const std::string note = test::item_svg(svg, "dd-edge", "e-&gt;a");
    EXPECT_TRUE(test::contains(note, "stroke-dasharray=\"4 3\"")) << note;
    EXPECT_FALSE(test::contains(note, "marker-end")) << note;
}

TEST(FlowchartKinds, DrawioExportWritesTheFlowchartStencils)
{
    Model model = model_of(R"(use "flowchart@^1" as fc
model {
  a = fc:manualinput "Key in"
  b = fc:drum "Drum"
  c = fc:stored "Stored"
  d = fc:collate "Collate"
}
)");
    Geometry g = test::layout_with_libraries(model, "default");
    const std::string xml = io::export_drawio(
        model, { io::DrawioPage { "default", g.nodes, g.edges } }, test::builtin_art(model));
    for (const char* style : { "mxgraph.flowchart.manual_input", "mxgraph.flowchart.direct_data",
             "mxgraph.flowchart.stored_data", "mxgraph.flowchart.collate" }) {
        EXPECT_TRUE(test::contains(xml, style)) << style << "\n" << xml;
    }
}

TEST(FlowchartKinds, ALinkBetweenNeighboursHasItsZigzagStraightOnARoundedLine)
{
    auto chart = [](const std::string& link, const std::string& look) {
        return model_of(
            "use \"flowchart@^1\" as fc\nmodel {\n  a = process \"A\"\n  b = process \"B\"\n  a "
            + link + " b\n}\n" + look);
    };
    // Neighbouring steps in the default layout: a short line still gets a (smaller) zig-zag.
    auto corners = [](const std::string& d) {
        return std::ranges::count_if(d, [](char ch) { return ch == 'L' || ch == 'M'; });
    };
    const std::string plain = first_path(test::item_svg(
        test::render_with_libraries(chart("->", ""), "default"), "dd-edge", "a-&gt;b"));
    const std::string link = first_path(test::item_svg(
        test::render_with_libraries(chart("-[fc:link]->", ""), "default"), "dd-edge", "a-&gt;b"));
    ASSERT_FALSE(plain.empty());
    EXPECT_EQ(corners(link), corners(plain) + 4) << link;
    // On a rounded or curved line with bends, the zig-zag's corners stay sharp: straight segments
    // to the same points as on a straight line.
    const std::string bent = "view default {\n  layout fixed\n  pin a at 0, 0 size 120, 60\n  pin "
                             "b at 300, 240 size 120, 60\n  route a -> b via 360, 30\n}\n";
    const std::string straight = first_path(test::item_svg(
        test::render_with_libraries(chart("-[fc:link]->", bent), "default"), "dd-edge", "a-&gt;b"));
    const std::string unmarked = first_path(test::item_svg(
        test::render_with_libraries(chart("->", bent), "default"), "dd-edge", "a-&gt;b"));
    ASSERT_EQ(corners(straight), corners(unmarked) + 4) << straight;
    // The zig-zag's points: those of the marked line that the unmarked one does not have.
    std::vector<std::string> zig;
    for (std::size_t at = straight.find(" L"); at != std::string::npos;
        at = straight.find(" L", at + 1)) {
        const std::string point = straight.substr(at, straight.find(' ', at + 1) - at);
        if (!test::contains(unmarked + " ", point + " ") && !unmarked.ends_with(point)) {
            zig.push_back(point);
        }
    }
    ASSERT_GE(zig.size(), 2u) << straight;
    for (const char* look :
        { "style relationship { rounded true }\n", "style relationship { curved true }\n" }) {
        const std::string d = first_path(test::item_svg(
            test::render_with_libraries(chart("-[fc:link]->", bent + look), "default"), "dd-edge",
            "a-&gt;b"));
        EXPECT_GT(std::ranges::count(d, 'Q'), 0) << look << d;
        for (const auto& point : zig) {
            EXPECT_TRUE(test::contains(d, point)) << look << point << " in " << d;
        }
    }
}

TEST(FlowchartKinds, AShortKindNameHintsAtTheLibrary)
{
    auto r = dsl::parse("model {\n  t = tape \"Master\"\n  p = predefined \"Post\"\n}\n");
    const auto warnings = test::warnings(r);
    const auto has = [&](const std::string& part) {
        return std::ranges::any_of(
            warnings, [&](const std::string& w) { return w.find(part) != std::string::npos; });
    };
    EXPECT_TRUE(has("add use \"flowchart@^1\" as fc and write fc:tape"))
        << testing::PrintToString(warnings);
    EXPECT_TRUE(has("add use \"flowchart@^1\" as fc and write fc:predefined"))
        << testing::PrintToString(warnings);
    auto aliased = dsl::parse("use \"flowchart@^1\" as fc\nmodel {\n  t = tape \"Master\"\n}\n");
    const auto aliased_warnings = test::warnings(aliased);
    EXPECT_TRUE(std::ranges::any_of(aliased_warnings, [](const std::string& w) {
        return w.find("write fc:tape") != std::string::npos;
    })) << testing::PrintToString(aliased_warnings);
    // When the document already has the name `fc` (a library's alias, an element, a named line),
    // the hint takes `fc2`, `fc3`…, as the apps' Add does.
    const auto hint_in = [](const std::string& source, const std::string& part) {
        const auto ws = test::warnings(dsl::parse(source));
        return std::ranges::any_of(
            ws, [&](const std::string& w) { return w.find(part) != std::string::npos; });
    };
    EXPECT_TRUE(hint_in("use \"c4@^1\" as fc\nmodel {\n  t = tape \"Master\"\n}\n",
        "add use \"flowchart@^1\" as fc2 and write fc2:tape"));
    // The element comes after the one with the unknown kind: every name counts, wherever it is.
    EXPECT_TRUE(hint_in(
        "model {\n  t = tape \"Master\"\n  a = system {\n    fc = container \"F\"\n  }\n}\n",
        "add use \"flowchart@^1\" as fc2 and write fc2:tape"));
    EXPECT_TRUE(hint_in("use \"c4@^1\" as fc\nmodel {\n  fc2 = system\n  t = tape \"Master\"\n}\n",
        "as fc3 and write fc3:tape"));
    // A named line, a scenario and a declared kind take the name too.
    for (const char* taken : { "fc = a -> b", "fc = scenario \"S\" {\n    a -> b\n  }" }) {
        EXPECT_TRUE(hint_in(std::string("model {\n  a = system\n  b = system\n  t = tape \"T\"\n  ")
                + taken + "\n}\n",
            "as fc2 and write fc2:tape"))
            << taken;
    }
    EXPECT_TRUE(hint_in(
        "kind fc = container\nmodel {\n  t = tape \"T\"\n}\n", "as fc2 and write fc2:tape"));
    // `merge` is uml's and the flowchart's: the libraries the document uses win, else both are
    // named.
    EXPECT_TRUE(
        hint_in("use \"uml@^1\" as uml\nuse \"flowchart@^1\" as fc\nmodel {\n  m = merge\n}\n",
            "; write uml:merge or fc:merge"));
    EXPECT_TRUE(hint_in("model {\n  m = merge\n}\n", "it is the uml and flowchart libraries'"));
    // uml and bpmn are numbered the same way when their name is taken.
    EXPECT_TRUE(hint_in("model {\n  uml = system\n  c = class \"C\"\n}\n",
        "add use \"uml@^1\" as uml2 and write uml2:class"));
    // `data` is both bpmn's and the flowchart's: a library the document uses wins, else both.
    const auto data_in = [](const std::string& source, const std::string& part) {
        const auto ws = test::warnings(dsl::parse(source));
        return std::ranges::any_of(
            ws, [&](const std::string& w) { return w.find(part) != std::string::npos; });
    };
    EXPECT_TRUE(
        data_in("use \"flowchart@^1\" as fc\nmodel {\n  x = data \"In\"\n}\n", "; write fc:data"));
    EXPECT_TRUE(
        data_in("use \"bpmn@^1\" as b\nuse \"flowchart@^1\" as fc\nmodel {\n  x = data \"In\"\n}\n",
            "; write b:data or fc:data"));
    EXPECT_TRUE(data_in("model {\n  x = data \"In\"\n}\n",
        "it is the bpmn and flowchart libraries'; add use \"bpmn@^1\" and write bpmn:data, or add "
        "use "
        "\"flowchart@^1\" as fc and write fc:data"));
}

TEST(FlowchartKinds, DrawioImportReadsTheStencilsTheExportWrites)
{
    Model model = model_of(R"(use "flowchart@^1" as fc
model {
  a = fc:manualinput "Key in"
  b = fc:drum "Drum"
  c = fc:stored "Stored"
  d = fc:tape "Tape"
  e = fc:papertape "Paper"
  f = fc:merge "Merge"
  g = fc:sort "Sort"
  h = fc:parallel "Fork"
  i = fc:comment "Why"
}
)");
    Geometry g = test::layout_with_libraries(model, "default");
    const std::string xml = io::export_drawio(
        model, { io::DrawioPage { "default", g.nodes, g.edges } }, test::builtin_art(model));
    const io::ImportResult r = io::import_drawio(xml);
    // Each comes back as the kind it was, by its label, drawing its own outline (no shape).
    // `offline` and `cardfile` are left out: draw.io has no stencil of their own (they export as
    // merge_or_storage and card, and read back as `fc:merge` and `fc:card`).
    const std::map<std::string, std::string> expected { { "Key in", "fc:manualinput" },
        { "Drum", "fc:drum" }, { "Stored", "fc:stored" }, { "Tape", "fc:tape" },
        { "Paper", "fc:papertape" }, { "Merge", "fc:merge" }, { "Sort", "fc:sort" },
        { "Fork", "fc:parallel" }, { "Why", "fc:comment" } };
    std::map<std::string, std::string> got;
    for (const Element& e : r.model.elements) {
        got[e.name] = e.kind;
        if (expected.contains(e.name)) {
            EXPECT_FALSE(e.shape) << e.name;
        }
    }
    for (const auto& [label, want] : expected) {
        EXPECT_EQ(got[label], want) << label;
    }
}

} // namespace flowchart_kinds_test
