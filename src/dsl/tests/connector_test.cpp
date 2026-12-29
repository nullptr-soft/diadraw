// Connectors (`connector "A" a -> b`): a view hint that draws one line as a labelled pair of
// connectors, or as an off-page connector at the end the view shows. The text, its diagnostics,
// the edits that keep it in step with the line, and how each layout, the SVG and the draw.io
// export draw it.

#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/model/json.hpp"
#include "helpers.hpp"

namespace connector_test {

using namespace dd;
using namespace dd::dsl;
using dd::test::contains;
using dd::test::ok;
using dd::test::summary;
using Ids = std::vector<std::string>;

namespace {

    // The two short lines of a line drawn as a pair: the path before the first circle, and the one
    // after it. Empty strings when either is missing.
    std::pair<std::string, std::string> part_paths(const std::string& part)
    {
        const auto first = part.find("<path");
        const auto circle = part.find("<circle");
        const auto second
            = circle == std::string::npos ? std::string::npos : part.find("<path", circle);
        if (first == std::string::npos || second == std::string::npos) {
            return { };
        }
        return { part.substr(first, part.find("/>", first) - first),
            part.substr(second, part.find("/>", second) - second) };
    }

    // One cell of a draw.io export, from its id to its end, or empty.
    std::string drawio_cell(const std::string& drawio, const std::string& id)
    {
        const auto at = drawio.find("id=\"" + id + "\"");
        return at == std::string::npos ? std::string()
                                       : drawio.substr(at, drawio.find("</mxCell>", at) - at);
    }

    const char* const kChart = R"(model {
  read = start "Read card"
  check = decision "Valid?"
  post = process "Post"
  err = process "Report error"
  archive = process "Archive"
  read -> check
  check -> post "yes"
  check -> err "no"
  retry = err -> read "retry"
  post -> archive
}

view main {
  exclude archive
  connector "A" retry
  connector "P2" post -> archive
}
)";

    std::string apply_to(const std::string& source, const Operation& op)
    {
        auto r = ok(update_source(source, op));
        for (const auto& d : r.result.diagnostics) {
            EXPECT_NE(d.severity, Severity::Error) << d.message;
        }
        EXPECT_EQ(print(r.result.model), print(r.model));
        return r.source;
    }

    const ResolvedConnector* connector_for(const ResolvedView& v, std::string_view line)
    {
        for (const auto& c : v.connectors) {
            if (c.relationship.id == line) {
                return &c;
            }
        }
        return nullptr;
    }

} // namespace

TEST(Connectors, ReadByNameOrEndsAndPrintedBack)
{
    auto r = parse(kChart);
    EXPECT_TRUE(r.diagnostics.empty()) << summary(r)[0];
    const View* v = r.model.views.find("main");
    ASSERT_NE(v, nullptr);
    ASSERT_EQ(v->hints.size(), 2u);
    EXPECT_EQ(v->hints[0], (LayoutHint { ConnectorHint { "retry", "A" } }));
    EXPECT_EQ(v->hints[1], (LayoutHint { ConnectorHint { "post->archive", "P2" } }));
    EXPECT_EQ(Printer(r.model).hint(v->hints[0]), "connector \"A\" retry");
    EXPECT_EQ(Printer(r.model).hint(v->hints[1]), "connector \"P2\" post -> archive");
    auto again = parse(print(r.model));
    EXPECT_EQ(again.model.views.find("main")->hints, v->hints);
    // Through JSON too.
    auto json = ok(model_from_json(to_json(r.model)));
    EXPECT_EQ(json.views.find("main")->hints, v->hints);
}

TEST(Connectors, OneOfParallelLinesByItsName)
{
    auto r = parse(R"(model {
  a = process
  b = process
  a -> b
  again = a -> b "again"
}
view v {
  connector "X" again
  connector "Y" a -> b
  connector "Z" a -> b #2
}
)");
    // Ends that join two lines name neither, with or without a number: the line takes a name.
    EXPECT_EQ(summary(r),
        (Ids {
            "9:17 error 2 lines go from a to b: name the one meant (name = a -> b) and write "
            "connector \"Y\" name",
            "10:17 error Lines are named, not numbered: write connector \"Z\" again",
        }));
    ASSERT_EQ(r.model.views.find("v")->hints.size(), 1u);
    EXPECT_EQ(r.model.views.find("v")->hints[0], (LayoutHint { ConnectorHint { "again", "X" } }));
    EXPECT_EQ(Printer(r.model).hint(r.model.views.find("v")->hints[0]), "connector \"X\" again");
}

TEST(Connectors, PrintNamesAnUnnamedLineAmongOthers)
{
    Model m = parse(R"(model {
  a = process
  b = process
  a -> b
  a -> b "again"
}
view v { include * }
)")
                  .model;
    View v = *m.views.find("v");
    v.hints.emplace_back(ConnectorHint { "a->b#2", "X" });
    m.views.set("v", std::move(v));
    const std::string text = print(m);
    EXPECT_TRUE(contains(text, "  again = a -> b \"again\"\n")) << text;
    EXPECT_TRUE(contains(text, "  connector \"X\" again\n")) << text;
    auto back = parse(text);
    EXPECT_TRUE(back.diagnostics.empty()) << summary(back)[0];
}

TEST(Connectors, PrintedNamesAvoidWhatTheTextHasAndFoldAccents)
{
    Model m = parse(R"(model {
  a = process
  b = process
  shop = system {
    via = container
  }
  a -> b "via"
  a -> b "a"
  a -> b "Prüfen"
  a -> b "true"
  a -> b
  a -> b
  a -> b "€"
}
view v { include * }
)")
                  .model;
    View v = *m.views.find("v");
    for (const char* id : { "a->b", "a->b#2", "a->b#3", "a->b#4", "a->b#5", "a->b#6", "a->b#7" }) {
        v.hints.emplace_back(RouteHint { id, { { 1, 1 } }, std::nullopt, std::nullopt });
    }
    m.views.set("v", std::move(v));
    const std::string text = print(m);
    // A keyword gets `_`, an element's id or last name, a value word or a name taken a number,
    // accents fold, and a label with nothing to keep, or none, gives way to the ends.
    for (const char* line : { "via_ = a -> b \"via\"", "a2 = a -> b \"a\"",
             "Prufen = a -> b \"Prüfen\"", "true2 = a -> b \"true\"", "a_b = a -> b\n",
             "a_b2 = a -> b\n", "a_b3 = a -> b \"€\"" }) {
        EXPECT_TRUE(contains(text, line)) << line << "\n" << text;
    }
    auto back = parse(text);
    EXPECT_TRUE(back.diagnostics.empty()) << summary(back)[0];
    EXPECT_EQ(back.model.views.find("v")->hints.size(), 7u);
}

TEST(Connectors, ReportWhatTheyCannotDo)
{
    auto r = parse(R"(model {
  a = process
  b = process
  c = process
  a -> b
  login = scenario { a -> b "hi" }
}
view v {
  exclude c
  connector "A" a -> b
  connector "B" a -> b
  route a -> b via 10, 10
  connector "C" b -> a
  connector "D" nope
  connector a -> b
}
view w {
  include c
  connector "E" a -> b
}
view s of login { connector "F" a -> b }
)");
    EXPECT_EQ(summary(r),
        (Ids {
            "11:3 warning This line already has a connector in the view; the last one wins",
            "12:3 warning The view draws this line as connectors, so its route is not used",
            "13:17 error No relationship goes from b to a; there is one from a to b",
            "14:17 error No relationship is named \"nope\"; name one (nope = a -> b) or write "
            "connector \"D\" a -> b",
            "15:13 error Expected the connectors' label in quotes, then their line: connector "
            "\"A\" "
            "a -> b, found \"a\"",
            "19:3 warning View \"w\" draws neither end of this line, so this connector draws "
            "nothing",
            "21:19 warning A sequence view draws steps, not lines, so this connector draws nothing",
        }));
}

TEST(Connectors, ReportLabelsThatTieNothingTogether)
{
    auto r = parse(R"(model {
  a = process
  b = process
  c = process
  g = system {
    x = process
    y = process
  }
  a -> b
  c -> a
  c -> b
  g.x -> g.y
}
view v {
  exclude g.x g.y
  connector "" a -> b
  connector "A" c -> a
  connector "A" c -> b
  connector "Q" g.x -> g.y
}
)");
    EXPECT_EQ(summary(r),
        (Ids {
            "16:13 warning A line's connectors are matched by their label; write one, "
            "such as \"A\"",
            "18:13 warning Connector \"A\" already carries a line on to a; give this line, to b, "
            "another label",
            "19:3 warning View \"v\" draws no line of its own between this line's ends, so this "
            "connector draws nothing",
        }));
}

TEST(Connectors, SayHowToWriteTheirLine)
{
    auto r = parse(R"(model {
  a = process
  b = process
  a -> b
}
view v {
  connector "R" a --> b
}
)");
    const auto s = summary(r);
    ASSERT_EQ(s.size(), 1u) << testing::PrintToString(s);
    EXPECT_TRUE(contains(
        s[0], "A connector finds its line by its name or its ends: write connector \"R\" a -> b"))
        << s[0];
}

TEST(Connectors, ReportLinesTheViewMergesOrDrops)
{
    auto r = parse(R"(model {
  p = system {
    a = process
    b = process
    q = system {
      z = process
    }
  }
  c = process
  p.a -> c
  p.b -> c
  p.a -> p.q.z
}
view v {
  exclude p.a p.b p.q.z
  connector "A" p.a -> c
  connector "B" p.b -> c
  connector "Z" p.a -> p.q.z
}
)");
    // p.b -> c is drawn as the line p -> c that p.a -> c already is; p.a -> p.q.z would be a line
    // from p to its own child.
    EXPECT_EQ(summary(r),
        (Ids {
            "17:3 warning View \"v\" draws no line of its own between this line's ends, so this "
            "connector draws nothing",
            "18:3 warning View \"v\" draws no line of its own between this line's ends, so this "
            "connector draws nothing",
        }));
}

TEST(Connectors, AnOffPageLabelIsComparedByWhereItsLineGoes)
{
    auto r = parse(R"(model {
  a = process
  b = process
  archive = process
  billing = process
  a -> archive
  b -> billing
  a -> b
}
view v {
  exclude archive billing
  connector "P" a -> archive
  connector "P" b -> billing
  connector "P" a -> b
}
)");
    EXPECT_EQ(summary(r),
        (Ids {
            "13:13 warning Connector \"P\" already carries a line on to archive; give this line, "
            "to "
            "billing, another label",
            "14:13 warning Connector \"P\" already carries a line on to archive; give this line, "
            "to "
            "b, another label",
        }));
}

TEST(Connectors, ALabelIsComparedOnlyWhereItIsDrawn)
{
    auto r = parse(R"(model {
  x = process
  c = process
  p = system {
    a = process
    b = process
  }
  x -> p.a
  c -> p.b
  x -> c
}
view v {
  exclude p.a p.b
  connector "A" x -> p.a
  connector "A" c -> p.b
  connector "B" x -> c
  connector "B" x -> c
  connector "C" x -> c
}
)");
    // Both lines labelled A carry on at p; B is no longer x -> c's label, so it ties nothing.
    EXPECT_EQ(summary(r),
        (Ids { "17:3 warning This line already has a connector in the view; the last one wins",
            "18:3 warning This line already has a connector in the view; the last one wins" }));
}

TEST(Connectors, ConnectorIsANameInAList)
{
    auto r = parse(R"(model {
  a = process
  connector = process
  a -> connector
}
view v {
  include a connector
  connector "A" a -> connector
}
)");
    EXPECT_TRUE(r.diagnostics.empty()) << summary(r)[0];
    const View* v = r.model.views.find("v");
    EXPECT_EQ(v->include, (Ids { "a", "connector" }));
    EXPECT_EQ(v->hints, (std::vector<LayoutHint> { ConnectorHint { "a->connector", "A" } }));
}

TEST(Connectors, FollowTheirLine)
{
    const std::string src = kChart;
    // Removing the line removes its connector.
    std::string removed = apply_to(src, op::RemoveRelationship { "retry" });
    EXPECT_FALSE(contains(removed, "connector \"A\""));
    EXPECT_TRUE(contains(removed, "connector \"P2\" post -> archive"));
    // Renaming the line rewrites the name it is written by.
    std::string renamed = apply_to(src, op::RenameRelationships { { { "retry", "again" } } });
    EXPECT_TRUE(contains(renamed, "connector \"A\" again")) << renamed;
    // A new label keeps the line as written.
    std::string relabelled
        = apply_to(src, op::ReplaceHint { "main", 1, ConnectorHint { "post->archive", "Page 2" } });
    EXPECT_TRUE(contains(relabelled, "connector \"Page 2\" post -> archive")) << relabelled;
    // Reconnecting the line rewrites the ends the connector names.
    std::string moved = apply_to(src,
        op::ReconnectRelationship { "post->archive", Endpoint { "post", std::nullopt },
            Endpoint { "err", std::nullopt }, { } });
    EXPECT_TRUE(contains(moved, "connector \"P2\" post -> err")) << moved;
    // A connector added from the canvas is written by its line's name, or by its ends.
    std::string added
        = apply_to(src, op::AddHint { "main", ConnectorHint { "read->check", "B" }, std::nullopt });
    EXPECT_TRUE(contains(added, "connector \"B\" read -> check")) << added;
    // Removing an element removes the lines it has, and their connectors.
    std::string gone = apply_to(src, op::RemoveElement { "archive" });
    EXPECT_FALSE(contains(gone, "connector \"P2\"")) << gone;
}

TEST(Connectors, AViewDrawsAPairOrOneOffPage)
{
    auto r = parse(kChart);
    auto view = ok(resolve_view(r.model, "main"));
    // Neither line is drawn whole.
    for (const auto& rel : view.relationships) {
        EXPECT_NE(rel.id, "retry");
        EXPECT_NE(rel.id, "post->archive");
    }
    ASSERT_EQ(view.connectors.size(), 2u);
    const ResolvedConnector* pair = connector_for(view, "retry");
    ASSERT_NE(pair, nullptr);
    EXPECT_FALSE(pair->off_page());
    EXPECT_EQ(pair->label, "A");
    const ResolvedConnector* off = connector_for(view, "post->archive");
    ASSERT_NE(off, nullptr);
    EXPECT_TRUE(off->off_page());
    EXPECT_TRUE(off->source);
    EXPECT_FALSE(off->target);

    auto geometry = ok(layout(view, create_measure()));
    for (std::string id :
        { "connector:source:retry", "connector:target:retry", "connector:source:post->archive" }) {
        EXPECT_TRUE(geometry.nodes.contains(id)) << id;
        EXPECT_TRUE(geometry.edges.contains(id)) << id;
    }
    EXPECT_FALSE(geometry.nodes.contains("connector:target:post->archive"));
    EXPECT_TRUE(geometry.ignored_hints.empty());
    // The layered layout puts the source's connector below it and the target's above it.
    const Box& err = *geometry.nodes.find("err");
    const Box& read = *geometry.nodes.find("read");
    EXPECT_GT(geometry.nodes.find("connector:source:retry")->y, err.y + err.height);
    EXPECT_LT(geometry.nodes.find("connector:target:retry")->y
            + geometry.nodes.find("connector:target:retry")->height,
        read.y);
    // The label goes on the source's part.
    EXPECT_TRUE(geometry.edges.find("connector:source:retry")->label.has_value());
    EXPECT_FALSE(geometry.edges.find("connector:target:retry")->label.has_value());

    const std::string svg = render_svg(view, geometry);
    const std::string pair_svg = dd::test::item_svg(svg, "dd-edge dd-connector", "retry");
    EXPECT_TRUE(contains(pair_svg, "<circle")) << pair_svg;
    EXPECT_TRUE(contains(pair_svg, ">A</text>")) << pair_svg;
    EXPECT_TRUE(contains(pair_svg, ">retry</text>")) << pair_svg;
    const std::string off_svg = dd::test::item_svg(svg, "dd-edge dd-connector", "post-&gt;archive");
    EXPECT_FALSE(contains(off_svg, "<circle")) << off_svg;
    EXPECT_TRUE(contains(off_svg, ">P2</text>")) << off_svg;
}

TEST(Connectors, AFixedLayoutPutsThemOffASideOfTheirEnds)
{
    auto r = parse(R"(model {
  a = process
  b = process
  c = process
  a -> b
  b -> c
}
view v {
  layout fixed
  pin a at 0, 0 size 120, 60
  pin b at 0, 300 size 120, 60
  pin c at 0, 500 size 120, 60
  connector "1" a -> b
}
)");
    EXPECT_TRUE(r.diagnostics.empty()) << summary(r)[0];
    auto view = ok(resolve_view(r.model, "v"));
    auto g = ok(layout(view, create_measure()));
    const Box& out = *g.nodes.find("connector:source:a->b");
    const Box& in = *g.nodes.find("connector:target:a->b");
    // Out of a's bottom, into b's top, with a line between each and its end.
    EXPECT_GT(out.y, 60);
    EXPECT_LT(in.y + in.height, 300);
    EXPECT_DOUBLE_EQ(out.x + out.width / 2, 60);
    const auto& stub = g.edges.find("connector:target:a->b")->points;
    ASSERT_EQ(stub.size(), 2u);
    EXPECT_DOUBLE_EQ(stub.back().y, 300);
}

TEST(Connectors, ExportToDrawioAsReferences)
{
    auto r = parse(kChart);
    auto view = ok(resolve_view(r.model, "main"));
    auto g = ok(layout(view, create_measure()));
    const std::string drawio
        = io::export_drawio(r.model, { io::DrawioPage { "main", g.nodes, g.edges } });
    EXPECT_TRUE(
        contains(drawio, "value=\"A\" style=\"ellipse;whiteSpace=wrap;html=1;aspect=fixed;\""))
        << drawio;
    EXPECT_TRUE(
        contains(drawio, "value=\"P2\" style=\"shape=offPageConnector;whiteSpace=wrap;html=1;\""))
        << drawio;
    EXPECT_TRUE(contains(drawio, "value=\"retry\"")) << drawio;
}

TEST(Connectors, AConnectorWithoutALabelIsNotReadFromJson)
{
    auto bad
        = hint_from_json(Json::parse(R"({"kind": "connector", "relationship": "a->b"})").value());
    EXPECT_FALSE(bad);
}

TEST(Connectors, EndsInsideAVisibleElementAreLiftedToIt)
{
    auto r = parse(R"(model {
  p = system {
    a = process
  }
  c = process
  d = process
  x = p.a -> c
  y = p.a -> d
}
view v {
  exclude p.a d
  connector "B" x
  connector "C" y
}
)");
    EXPECT_TRUE(r.diagnostics.empty()) << summary(r)[0];
    auto view = ok(resolve_view(r.model, "v"));
    ASSERT_EQ(view.connectors.size(), 2u);
    const ResolvedConnector* pair = connector_for(view, "x");
    ASSERT_NE(pair, nullptr);
    EXPECT_FALSE(pair->off_page());
    EXPECT_EQ(pair->relationship.source.element, "p");
    const ResolvedConnector* off = connector_for(view, "y");
    ASSERT_NE(off, nullptr);
    EXPECT_TRUE(off->off_page());
    EXPECT_EQ(off->relationship.source.element, "p");
    EXPECT_TRUE(off->relationship.implied);
    auto g = ok(layout(view, create_measure()));
    EXPECT_TRUE(g.nodes.contains("connector:source:x"));
    EXPECT_TRUE(g.nodes.contains("connector:source:y"));
    // draw.io has no cell for p.a, so, as for any line between lifted ends, neither is exported,
    // and never half a pair.
    const std::string drawio
        = io::export_drawio(r.model, { io::DrawioPage { "v", g.nodes, g.edges } });
    EXPECT_FALSE(contains(drawio, "value=\"B\"")) << drawio;
    EXPECT_FALSE(contains(drawio, "value=\"C\"")) << drawio;
}

TEST(Connectors, EveryLayoutPlacesThem)
{
    for (std::string algorithm : { "layered", "tree", "grid", "radial", "force" }) {
        auto r = parse(std::string(kChart) + "view " + algorithm + "_v {\n  layout " + algorithm
            + "\n  exclude archive\n  connector \"A\" retry\n  connector \"P2\" post -> "
              "archive\n}\n");
        EXPECT_TRUE(r.diagnostics.empty()) << algorithm << ": " << summary(r)[0];
        auto view = ok(resolve_view(r.model, algorithm + "_v"));
        auto g = ok(layout(view, create_measure()));
        for (std::string id : { "connector:source:retry", "connector:target:retry",
                 "connector:source:post->archive" }) {
            ASSERT_TRUE(g.nodes.contains(id)) << algorithm << " " << id;
            ASSERT_TRUE(g.edges.contains(id)) << algorithm << " " << id;
            EXPECT_GE(g.edges.find(id)->points.size(), 2u) << algorithm << " " << id;
        }
    }
}

TEST(Connectors, TheResolvedViewJsonListsThem)
{
    auto r = parse(kChart);
    auto view = ok(resolve_view(r.model, "main"));
    const std::string json = to_json(view).dump();
    EXPECT_TRUE(contains(json, "\"label\":\"P2\",\"source\":true,\"target\":false")) << json;
    EXPECT_TRUE(contains(json, "\"label\":\"A\",\"source\":true,\"target\":true")) << json;
    auto plain
        = parse("model {\n  a = process\n  b = process\n  a -> b\n}\nview v { include * }\n");
    EXPECT_FALSE(contains(to_json(ok(resolve_view(plain.model, "v"))).dump(), "connectors"));
}

TEST(Connectors, ALargeFontStaysInsideTheShape)
{
    auto r = parse(R"(model {
  a = process
  b = process
  go = a -> b
}
style go { fontSize 40 }
view v { connector "WIDE" go }
)");
    EXPECT_TRUE(r.diagnostics.empty()) << summary(r)[0];
    auto view = ok(resolve_view(r.model, "v"));
    const std::string svg = render_svg(view, ok(layout(view, create_measure())));
    const std::string part = dd::test::item_svg(svg, "dd-edge dd-connector", "go");
    EXPECT_TRUE(contains(part, ">WIDE</text>")) << part;
    EXPECT_FALSE(contains(part, "font-size=\"40\"")) << part;
}

TEST(Connectors, EachPartDrawsTheEndItTouches)
{
    auto r = parse(R"(model {
  a = process
  b = process
  go = a -> b "go"
    source "from" multiplicity "1"
    target "to" multiplicity "0..*"
}
view v { connector "1" go }
)");
    EXPECT_TRUE(r.diagnostics.empty()) << summary(r)[0];
    auto view = ok(resolve_view(r.model, "v"));
    const std::string svg = render_svg(view, ok(layout(view, create_measure())));
    const std::string part = dd::test::item_svg(svg, "dd-edge dd-connector", "go");
    for (std::string text : { ">from</text>", ">to</text>", ">0..*</text>", ">go</text>" }) {
        EXPECT_EQ(part.find(text), part.rfind(text)) << text << " once: " << part;
    }
    EXPECT_TRUE(contains(part, ">0..*</text>")) << part;
    EXPECT_TRUE(contains(part, ">from</text>")) << part;
}

TEST(Connectors, ALineToAPortEndsAtItsOwner)
{
    auto r = parse(R"(model {
  a = process {
    http = port
  }
  b = process
  call = a.http -> b
}
view v { connector "P" call }
)");
    EXPECT_TRUE(r.diagnostics.empty()) << summary(r)[0];
    auto view = ok(resolve_view(r.model, "v"));
    auto g = ok(layout(view, create_measure()));
    ASSERT_TRUE(g.nodes.contains("connector:source:call"));
    ASSERT_TRUE(g.edges.contains("connector:source:call"));
    const Box& port = *g.nodes.find("a.http");
    const auto& stub = g.edges.find("connector:source:call")->points;
    ASSERT_GE(stub.size(), 2u);
    // The short line leaves the port, on a's edge, as the line itself would.
    const Point& from = stub.front();
    EXPECT_TRUE(from.x >= port.x - 1 && from.x <= port.x + port.width + 1 && from.y >= port.y - 1
        && from.y <= port.y + port.height + 1)
        << from.x << "," << from.y;
}

TEST(Connectors, LinesOnALineDrawnAsConnectorsHangFromItsSourcePart)
{
    auto r = parse(R"(model {
  a = process
  b = process
  c = process
  go = a -> b
  dep = c -> go
  n = process "about go" on go
}
view v {
  connector "1" go
  connector "2" dep
}
)");
    // dep ends on go: it has no end of its own for a connector.
    EXPECT_EQ(summary(r),
        (Ids { "11:3 warning This line ends on another line, so it has no end of its own for a "
               "connector; the view draws it whole" }));
    auto view = ok(resolve_view(r.model, "v"));
    ASSERT_EQ(view.connectors.size(), 1u);
    auto g = ok(layout(view, create_measure()));
    // dep and the note's link go to the middle of go's short line at a.
    ASSERT_TRUE(g.edges.contains("dep"));
    ASSERT_TRUE(g.attachments.contains("n"));
    const auto& stub = g.edges.find("connector:source:go")->points;
    ASSERT_EQ(stub.size(), 2u);
    const auto& dep = g.edges.find("dep")->points;
    EXPECT_NEAR(dep.back().x, (stub[0].x + stub[1].x) / 2, 0.5);
    EXPECT_NEAR(dep.back().y, (stub[0].y + stub[1].y) / 2, 0.5);
}

TEST(Connectors, EachPartDrawsOnlyItsOwnEndsMarks)
{
    auto r = parse(R"(model {
  a = process
  b = process
  go = a -> b
    source composite
    target navigable
}
view v { connector "1" go }
)");
    EXPECT_TRUE(r.diagnostics.empty()) << summary(r)[0];
    auto view = ok(resolve_view(r.model, "v"));
    auto g = ok(layout(view, create_measure()));
    const std::string part = dd::test::item_svg(render_svg(view, g), "dd-edge dd-connector", "go");
    // Two short lines: the source's draws the diamond, the target's the open arrowhead. The
    // diamond is the source end's own mark and is never drawn at a connector; the arrowhead says
    // which way the line goes, so the source's part repeats it at its circle.
    const auto [out, in] = part_paths(part);
    ASSERT_FALSE(out.empty() || in.empty()) << part;
    EXPECT_TRUE(contains(out, "diamond")) << out;
    EXPECT_TRUE(contains(out, "marker-end=\"url(#dd-m-open")) << out;
    EXPECT_FALSE(contains(in, "diamond")) << in;
    EXPECT_FALSE(contains(in, "marker-start")) << in;
    // draw.io: the same, with each end's text on its part.
    const std::string drawio
        = io::export_drawio(r.model, { io::DrawioPage { "v", g.nodes, g.edges } });
    EXPECT_TRUE(contains(drawio_cell(drawio, "connector:source:go:line"), "startArrow=diamond"))
        << drawio;
    EXPECT_FALSE(contains(drawio_cell(drawio, "connector:target:go:line"), "startArrow=diamond"))
        << drawio;
}

TEST(Connectors, TheExportKeepsTheEndsAndWhatHangsFromTheLine)
{
    auto r = parse(R"(model {
  a = process
  b = process
  c = process
  go = a -> b
    source "from" multiplicity "1"
  dep = c -> go
  n = process "about go" on go
}
view v { connector "1" go }
)");
    EXPECT_TRUE(r.diagnostics.empty()) << summary(r)[0];
    auto view = ok(resolve_view(r.model, "v"));
    auto g = ok(layout(view, create_measure()));
    const std::string drawio
        = io::export_drawio(r.model, { io::DrawioPage { "v", g.nodes, g.edges } });
    EXPECT_TRUE(contains(drawio, "value=\"from\"")) << drawio;
    // dep and the note's link end on the source's short line.
    EXPECT_TRUE(contains(drawio, "target=\"connector:source:go:line\"")) << drawio;
    EXPECT_TRUE(contains(drawio, "id=\"n-attachment\"")) << drawio;
}

TEST(Connectors, ALineOnAnOffPageConnectorsLineIsDrawn)
{
    auto r = parse(R"(model {
  a = process
  b = process
  c = process
  go = a -> b
  dep = c -> go
}
view v {
  exclude b
  connector "1" go
}
)");
    EXPECT_TRUE(r.diagnostics.empty()) << summary(r)[0];
    auto view = ok(resolve_view(r.model, "v"));
    EXPECT_TRUE(std::any_of(view.relationships.begin(), view.relationships.end(),
        [](const Relationship& rel) { return rel.id == "dep"; }));
    auto g = ok(layout(view, create_measure()));
    EXPECT_TRUE(g.edges.contains("dep"));
    // The draw.io export ends it on the short line at the source, the one drawn.
    const std::string drawio
        = io::export_drawio(r.model, { io::DrawioPage { "v", g.nodes, g.edges } });
    EXPECT_TRUE(contains(drawio, "target=\"connector:source:go:line\"")) << drawio;
}

TEST(Connectors, NoPartEndsInAKindsOrItsOwnMarkAtItsConnector)
{
    // A flowchart jump's kind draws a bar at its start; a line's own style a diamond at its end.
    auto r = parse(R"(import "flowchart" as fc
model {
  a = process
  b = process
  c = process
  d = process
  go = a -[fc:jump]-> b
  back = c -> d
}
view v {
  connector "1" go
  connector "2" back
}
)");
    EXPECT_TRUE(r.diagnostics.empty()) << summary(r)[0];
    // An imported line keeps its arrows in its own style, which wins over the style rules.
    ASSERT_NE(r.model.relationships.find("back"), nullptr);
    Relationship back = *r.model.relationships.find("back");
    back.style.emplace();
    back.style->set("endArrow", "diamond");
    r.model.relationships.set("back", std::move(back));
    const Geometry g = dd::test::layout_with_libraries(r.model, "v");
    const std::string svg = dd::test::render_with_libraries(r.model, "v");
    const auto paths = [&](const std::string& id) {
        return part_paths(dd::test::item_svg(svg, "dd-edge dd-connector", id));
    };
    const auto [jump_out, jump_in] = paths("go");
    ASSERT_FALSE(jump_out.empty() || jump_in.empty()) << svg;
    EXPECT_TRUE(contains(jump_out, "marker-start")) << jump_out;
    EXPECT_FALSE(contains(jump_in, "marker-start")) << jump_in;
    const auto [back_out, back_in] = paths("back");
    ASSERT_FALSE(back_out.empty() || back_in.empty()) << svg;
    // The diamond at back's target is its own mark, not an arrowhead: none at the connector.
    EXPECT_FALSE(contains(back_out, "marker-end")) << back_out;
    EXPECT_TRUE(contains(back_in, "marker-end")) << back_in;
    const std::string drawio = io::export_drawio(
        r.model, { io::DrawioPage { "v", g.nodes, g.edges } }, dd::test::builtin_art(r.model));
    EXPECT_TRUE(contains(drawio_cell(drawio, "connector:source:go:line"), "startArrow=baseDash"))
        << drawio;
    EXPECT_TRUE(contains(drawio_cell(drawio, "connector:target:go:line"), "startArrow=none"))
        << drawio;
    EXPECT_TRUE(contains(drawio_cell(drawio, "connector:source:back:line"), "endArrow=none"))
        << drawio;
}

TEST(Connectors, NoPartEndsInAMarkAtItsConnector)
{
    // Marks from a style or a two-way arrow, not only from the ends.
    auto r = parse(R"(model {
  a = process
  b = process
  go = a <-> b
}
style go { startArrow diamond }
view v { connector "1" go }
)");
    EXPECT_TRUE(r.diagnostics.empty()) << summary(r)[0];
    auto view = ok(resolve_view(r.model, "v"));
    auto g = ok(layout(view, create_measure()));
    const std::string part = dd::test::item_svg(render_svg(view, g), "dd-edge dd-connector", "go");
    const auto [out, in] = part_paths(part);
    ASSERT_FALSE(out.empty() || in.empty()) << part;
    // The source part has its start mark (the style's diamond) and, as the line flows into the
    // circle, a plain arrowhead there; the target part has no mark at its circle.
    EXPECT_TRUE(contains(out, "marker-start=\"url(#dd-m-diamond")) << out;
    EXPECT_TRUE(contains(out, "marker-end=\"url(#dd-m-classic")) << out;
    EXPECT_FALSE(contains(in, "marker-start")) << in;
    EXPECT_TRUE(contains(in, "marker-end")) << in;
    const std::string drawio
        = io::export_drawio(r.model, { io::DrawioPage { "v", g.nodes, g.edges } });
    EXPECT_TRUE(contains(drawio_cell(drawio, "connector:source:go:line"), "endArrow=classic"))
        << drawio;
    EXPECT_TRUE(contains(drawio_cell(drawio, "connector:target:go:line"), "startArrow=none"))
        << drawio;
}

TEST(Connectors, OnlyAnArrowheadIsRepeatedAtAConnector)
{
    // A generalization's hollow triangle is a mark of its own: not drawn at the connector.
    auto r = parse(R"(import "uml" as uml
model {
  a = process
  b = process
  inh = a -[uml:inherits]-> b
}
view v { connector "1" inh }
)");
    EXPECT_TRUE(r.diagnostics.empty()) << summary(r)[0];
    const std::string svg = dd::test::render_with_libraries(r.model, "v");
    const auto [out, in] = part_paths(dd::test::item_svg(svg, "dd-edge dd-connector", "inh"));
    ASSERT_FALSE(out.empty() || in.empty()) << svg;
    EXPECT_FALSE(contains(out, "marker-end")) << out;
    EXPECT_TRUE(contains(in, "marker-end=\"url(#dd-m-block-o")) << in;
    const Geometry g = dd::test::layout_with_libraries(r.model, "v");
    const std::string drawio = io::export_drawio(
        r.model, { io::DrawioPage { "v", g.nodes, g.edges } }, dd::test::builtin_art(r.model));
    EXPECT_TRUE(contains(drawio_cell(drawio, "connector:source:inh:line"), "endArrow=none"))
        << drawio;
}

TEST(Connectors, AnOffPageConnectorAtTheTargetShowsATwoWayLine)
{
    auto r = parse(R"(model {
  a = process
  b = process
  two = a <-> b
}
view v {
  exclude a
  connector "1" two
}
)");
    EXPECT_TRUE(r.diagnostics.empty()) << summary(r)[0];
    auto view = ok(resolve_view(r.model, "v"));
    auto g = ok(layout(view, create_measure()));
    const std::string part = dd::test::item_svg(render_svg(view, g), "dd-edge dd-connector", "two");
    // The short line from the pentagon into b starts in an arrowhead too: the line runs both ways.
    EXPECT_TRUE(contains(part, "marker-start=\"url(#dd-m-classic")) << part;
    EXPECT_TRUE(contains(part, "marker-end=\"url(#dd-m-classic")) << part;
    const std::string drawio
        = io::export_drawio(r.model, { io::DrawioPage { "v", g.nodes, g.edges } });
    EXPECT_TRUE(contains(drawio_cell(drawio, "connector:target:two:line"), "startArrow=classic"))
        << drawio;
}

TEST(Connectors, AnOffPageConnectorAtTheSourceShowsTheFlow)
{
    auto r = parse(R"(model {
  a = process
  b = process
  go = a -> b
}
view v {
  exclude b
  connector "1" go
}
)");
    EXPECT_TRUE(r.diagnostics.empty()) << summary(r)[0];
    auto view = ok(resolve_view(r.model, "v"));
    auto g = ok(layout(view, create_measure()));
    const std::string part = dd::test::item_svg(render_svg(view, g), "dd-edge dd-connector", "go");
    // The short line from a runs into the pentagon with an arrowhead: the flow leaves a.
    EXPECT_TRUE(contains(part.substr(0, part.find("/>")), "marker-end=\"url(#dd-m-classic"))
        << part;
    const std::string drawio
        = io::export_drawio(r.model, { io::DrawioPage { "v", g.nodes, g.edges } });
    EXPECT_TRUE(contains(drawio_cell(drawio, "connector:source:go:line"), "endArrow=classic"))
        << drawio;
}

TEST(Connectors, ARouteOnALineOnALineCounts)
{
    auto r = parse(R"(model {
  a = process
  b = process
  c = process
  go = a -> b
  dep = c -> go
}
view v {
  layout fixed
  connector "2" dep
  route dep via 300, 300
}
)");
    EXPECT_EQ(summary(r),
        (Ids { "10:3 warning This line ends on another line, so it has no end of its own for a "
               "connector; the view draws it whole" }));
}

TEST(Connectors, AFixedLayoutLeavesAPortOutward)
{
    auto r = parse(R"(model {
  a = process {
    http = port
  }
  b = process
  call = a.http -> b
}
style a.http { side east }
view v {
  layout fixed
  pin a at 0, 0 size 120, 60
  pin b at 0, 300 size 120, 60
  connector "P" call
}
)");
    EXPECT_TRUE(r.diagnostics.empty()) << summary(r)[0];
    auto view = ok(resolve_view(r.model, "v"));
    auto g = ok(layout(view, create_measure()));
    const Box& p = *g.nodes.find("connector:source:call");
    EXPECT_GT(p.x, 120) << p.x << "," << p.y; // east of a, not down its side
}

TEST(Connectors, AConnectorIsInItsEndsLane)
{
    auto r = parse(R"(kind partition = group { shape swimlane }
model {
  finance = partition "Finance"
  logistics = partition "Logistics"
  bill = process "Bill" in finance
  pack = process "Pack" in logistics
  bill -> pack
}
view v { connector "A" bill -> pack }
)");
    EXPECT_TRUE(r.diagnostics.empty()) << summary(r)[0];
    auto view = ok(resolve_view(r.model, "v"));
    auto g = ok(layout(view, create_measure()));
    auto within = [&](const std::string& id, const std::string& lane) {
        const Box& b = *g.nodes.find(id);
        const Box* l = g.nodes.find(group_node_id(lane));
        if (!l) {
            l = g.nodes.find(lane);
        }
        return l && b.x >= l->x && b.x + b.width <= l->x + l->width && b.y >= l->y
            && b.y + b.height <= l->y + l->height;
    };
    EXPECT_TRUE(within("connector:source:bill->pack", "finance"));
    EXPECT_TRUE(within("connector:target:bill->pack", "logistics"));
}

} // namespace connector_test
