// Ports: children of kind `port`, drawn on their owner's edge, through views, layout, render,
// editing and the draw.io export.

#include <gtest/gtest.h>

#include <algorithm>
#include <optional>
#include <regex>
#include <string>
#include <vector>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/lsp/features.hpp"
#include "diadraw/model/json.hpp"
#include "diadraw/model/operations.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace ports_test {

using namespace dd;

namespace {

    using test::parse_clean;

    std::vector<std::string> ids(const ResolvedView& v) { return test::element_ids(v); }

    using Ids = std::vector<std::string>;

    constexpr const char* kModel = R"(model {
  user = person
  api = container { http = port
    admin = port }
  shop = system { web = container }
  shop.web -> api.http
  user -> api.admin
}
)";

} // namespace

TEST(Ports, AnExcludeByKindTakesThem)
{
    auto r = parse_clean(std::string(kModel) + "view v { include user api\n exclude port }\n");
    auto v = test::ok(resolve_view(r.model, "v"));
    EXPECT_EQ(ids(v), (Ids { "user", "api" }));
    EXPECT_TRUE(v.ports.empty());
    EXPECT_TRUE(ViewResolver(r.model, *r.model.views.find("v")).members().idle.empty());
    EXPECT_TRUE(ViewResolver(r.model, *r.model.views.find("v")).idle_selectors().empty());
}

TEST(Ports, ANeighbourPortStandsForItsOwner)
{
    auto r = parse_clean(std::string(kModel) + "view v of shop { include * ** }\n");
    auto v = test::ok(resolve_view(r.model, "v"));
    // The owner is the neighbour, drawn whole with its ports, and the line ends at the port.
    EXPECT_TRUE(std::find(v.elements.begin(), v.elements.end(), *r.model.elements.find("api"))
        != v.elements.end());
    EXPECT_TRUE(v.is_port("api.http"));
    // The resolved view's JSON says which they are.
    EXPECT_TRUE(test::contains(to_json(v).dump(), R"("ports":["api.http","api.admin"])"))
        << to_json(v).dump();
    ASSERT_EQ(v.relationships.size(), 1u);
    EXPECT_EQ(v.relationships[0].target.element, "api.http");
}

TEST(Ports, AreNotWhatAViewOfTheirOwnerShows)
{
    auto r = dsl::parse(std::string(kModel) + "view v of api { include * }\n");
    auto v = test::ok(resolve_view(r.model, "v"));
    EXPECT_TRUE(v.elements.empty());
    // The view of an element with only ports can show nothing, and says so.
    EXPECT_TRUE(std::any_of(r.diagnostics.begin(), r.diagnostics.end(),
        [](const auto& d) { return test::contains(d.message, "nothing inside it"); }));
}

TEST(Ports, NamedAloneBringTheirOwner)
{
    auto r = parse_clean(std::string(kModel)
        + "view v { include user api.admin }\nview k { include port }\n"
        + "view o of api { include api.http }\n");
    for (const char* id : { "v", "k", "o" }) {
        auto v = test::ok(resolve_view(r.model, id));
        EXPECT_TRUE(v.is_port("api.admin") && v.is_port("api.http")) << id;
        EXPECT_TRUE(std::find(v.elements.begin(), v.elements.end(), *r.model.elements.find("api"))
            != v.elements.end())
            << id;
    }
}

TEST(Ports, AreLeftOutWithAnOwnerTheViewExcludes)
{
    auto r = dsl::parse(std::string(kModel) + "view v { include user api.admin\n exclude api }\n");
    ASSERT_EQ(r.diagnostics.size(), 1u);
    EXPECT_EQ(r.diagnostics[0].message,
        "\"api.admin\" is inside \"api\", which this view excludes, so it is not drawn");
    EXPECT_EQ(ids(test::ok(resolve_view(r.model, "v"))), (Ids { "user" }));
}

TEST(Ports, AnExcludeByKindTakesANeighboursPorts)
{
    auto r = parse_clean(std::string(kModel) + "view v of shop { include * **\n exclude port }\n");
    auto v = test::ok(resolve_view(r.model, "v"));
    EXPECT_TRUE(v.ports.empty());
    EXPECT_TRUE(ViewResolver(r.model, *r.model.views.find("v")).idle_selectors().empty());
}

TEST(Ports, AnExcludeByKindThatTakesNoneSaysSo)
{
    auto r = dsl::parse("model { a = container }\nview v { include *\n exclude port }\n");
    EXPECT_TRUE(std::any_of(r.diagnostics.begin(), r.diagnostics.end(),
        [](const auto& d) { return test::contains(d.message, "removes nothing"); }));
}

TEST(Ports, AreNoLifelinesInASequence)
{
    auto r = parse_clean(std::string(kModel) + R"(model {
  login = scenario {
    user -> api "sign in"
  }
}
view s of login { include *
  layout sequence }
)");
    auto v = test::ok(resolve_view(r.model, "s"));
    EXPECT_TRUE(std::none_of(
        v.elements.begin(), v.elements.end(), [](const Element& e) { return e.kind == "port"; }));
    // A port the view names stands for its owner's lifeline.
    auto named = parse_clean(std::string(kModel) + R"(model {
  login = scenario {
    user -> api "sign in"
  }
}
view s of login { include user api.admin
  layout sequence }
)");
    EXPECT_EQ(ids(test::ok(resolve_view(named.model, "s"))), (Ids { "user", "api" }));
    Geometry g = test::ok(layout(v, create_measure()));
    EXPECT_FALSE(test::contains(render_svg(v, g), "data-id=\"api.http\""));
}

TEST(Ports, LinesReachAPortOnItsSideWithoutCrossingItsOwner)
{
    // The line comes from the west, and the port is on the east: it goes round.
    auto r = parse_clean(R"(model {
  a = container
  b = container { in = port }
  a -> b.in
}
style b.in { side east }
view v { include *
  layout layered direction right }
)");
    auto v = test::ok(resolve_view(r.model, "v"));
    Geometry g = test::ok(layout(v, create_measure()));
    const Box& b = *g.nodes.find("b");
    const Box& in = *g.nodes.find("b.in");
    EXPECT_DOUBLE_EQ(in.x + in.width / 2, b.x + b.width);
    const auto& pts = g.edges.find("a->b.in")->points;
    ASSERT_GE(pts.size(), 2u);
    EXPECT_DOUBLE_EQ(pts.back().x, in.x + in.width); // the port's outer edge
    for (std::size_t i = 1; i < pts.size(); ++i) {
        const Point &p = pts[i - 1], &q = pts[i];
        EXPECT_TRUE(p.x == q.x || p.y == q.y) << "not orthogonal at " << i;
        // No segment runs through the owner's inside.
        const double lo_x = std::min(p.x, q.x), hi_x = std::max(p.x, q.x),
                     lo_y = std::min(p.y, q.y), hi_y = std::max(p.y, q.y);
        EXPECT_FALSE(hi_x > b.x + 1 && lo_x < b.x + b.width - 1 && hi_y > b.y + 1
            && lo_y < b.y + b.height - 1)
            << "segment " << i << " crosses b";
    }
}

TEST(Ports, TheirNamesAreInsideTheDrawing)
{
    auto r = parse_clean(R"(model {
  a = container
  b = container { out = port "A rather long endpoint name" }
  a -> b
}
style b.out { side east }
view v { include *
  layout layered direction right }
)");
    auto v = test::ok(resolve_view(r.model, "v"));
    Geometry g = test::ok(layout(v, create_measure()));
    const std::string svg = render_svg(v, g);
    const std::regex view_box(R"re(viewBox="(-?[\d.]+) (-?[\d.]+) ([\d.]+) ([\d.]+)")re");
    std::smatch m;
    ASSERT_TRUE(std::regex_search(svg, m, view_box)) << svg;
    const double right = std::stod(m[1]) + std::stod(m[3]);
    const Box& out = *g.nodes.find("b.out");
    // The name starts at the port and is about 27 characters wide.
    EXPECT_GT(right, out.x + out.width + 150);
}

TEST(Ports, KeepTheirSizeAndNameBesideThemWhateverShapeDrawsThem)
{
    // A block's shape (a stick figure, a frame and a library drawing included), a declared
    // kind's, and none: each port is as large as its kind draws it, with its name beside it, at
    // the same x as a plain port's on that side, rather than in it.
    auto r = parse_clean(R"(import "aws"
kind socket = port { shape circle }
style p.diamond { shape rhombus }
style p.figure { shape person }
style p.frame { shape frame }
style p.icon { shape aws:ec2autoscalingresource }
model {
  p = process "New process" {
    diamond = port "New port"
    sock = socket "Socket"
    figure = port "Person port"
    frame = port "Frame port"
    icon = port "Icon port"
    plain = port "Plain"
  }
}
style port { side west }
view v { include p }
)");
    // Laid out and drawn as a host does, with the libraries' art.
    Geometry g = test::layout_with_libraries(r.model, "v");
    const Box& plain = *g.nodes.find("p.plain");
    const std::string svg = test::render_with_libraries(r.model, "v");
    // Up to the next item: a library drawing has groups of its own.
    const auto node = [](const std::string& drawn, const std::string& id) {
        const auto at = drawn.find("<g class=\"dd-node\" data-id=\"" + id + "\"");
        return at == std::string::npos ? std::string()
                                       : drawn.substr(at, drawn.find("<g class=", at + 1) - at);
    };
    const auto text_x = [](const std::string& drawn) {
        std::smatch m;
        return std::regex_search(drawn, m, std::regex(R"re(<text x="(-?[\d.]+)")re"))
            ? std::string(m[1])
            : std::string("none");
    };
    const std::string plain_x = text_x(node(svg, "p.plain"));
    for (const char* id : { "p.diamond", "p.sock", "p.figure", "p.frame", "p.icon" }) {
        const Box& port = *g.nodes.find(id);
        EXPECT_EQ(port.width, plain.width) << id;
        EXPECT_EQ(port.height, plain.height) << id;
        const std::string drawn = node(svg, id);
        EXPECT_EQ(text_x(drawn), plain_x) << drawn;
        EXPECT_NE(drawn.find("text-anchor=\"end\""), std::string::npos) << drawn;
    }
    EXPECT_NE(node(svg, "p.diamond").find("<polygon"), std::string::npos) << svg;
    EXPECT_NE(node(svg, "p.sock").find("<circle"), std::string::npos) << svg;
    EXPECT_NE(node(svg, "p.icon").find("<svg"), std::string::npos) << svg;
    // A UML pin keeps the size its library gives it, whatever shape draws it (which warns, as
    // the shape contradicts its kind).
    const auto shaped = dsl::parse(R"(import "uml"
style a.pin { shape ellipse }
model {
  a = uml:action "Ship" { pin = uml:inputpin "order" }
}
view w { include a }
)");
    EXPECT_FALSE(shaped.diagnostics.empty());
    Geometry h = test::layout_with_libraries(shaped.model, "w");
    const Box& pin = *h.nodes.find("a.pin");
    EXPECT_EQ(pin.width, 12);
    EXPECT_EQ(pin.height, 12);
    const std::string pin_svg = node(test::render_with_libraries(shaped.model, "w"), "a.pin");
    EXPECT_NE(pin_svg.find("<ellipse"), std::string::npos) << pin_svg;
    EXPECT_EQ(pin_svg.find("text-anchor=\"middle\""), std::string::npos) << pin_svg;
    // A declared kind's own label key moves no port's name either.
    const auto keyed = dsl::parse(R"(kind socket = port {
  shape circle
  labelPosition left
}
model {
  p = process { s = socket }
}
)");
    ASSERT_EQ(keyed.diagnostics.size(), 1U);
    EXPECT_EQ(keyed.diagnostics[0].message,
        "\"socket\" is a port, so its name does not go by labelPosition: it is beside the port, or "
        "inside its owner with `labelAt inside`");
}

TEST(Ports, OneWithAnEmptyLabelHasNoName)
{
    const std::string source = R"(model {
  b = container "Box" {
    quiet = port ""
    loud = port
  }
}
view v { include b }
)";
    auto r = parse_clean(source);
    EXPECT_EQ(r.model.elements.find("b.quiet")->name, "");
    // The empty label is kept when printed, and the port without one draws its identifier.
    EXPECT_NE(dsl::print(r.model).find("quiet = port \"\"\n"), std::string::npos)
        << dsl::print(r.model);
    auto v = test::ok(resolve_view(r.model, "v"));
    Geometry g = test::ok(layout(v, create_measure()));
    const std::string svg = render_svg(v, g);
    EXPECT_NE(svg.find(">loud<"), std::string::npos) << svg;
    EXPECT_EQ(svg.find(">quiet<"), std::string::npos) << svg;
}

TEST(Ports, TheirNamesStayClearOfLinesSpreadAcrossThem)
{
    // Both lines leave the port side by side and turn right, so its name goes on its left,
    // whichever of them is first and whichever slot it takes.
    for (const char* lines : { "c.p -> i1\n  c.p -> i2", "c.p -> i2\n  c.p -> i1" }) {
        auto r
            = parse_clean(std::string(R"(model {
  c = process "C" { p = port "Port name" }
  i1 = process "I1"
  i2 = process "I2"
  )") + lines + R"(
}
style c.p { side south }
view v { include *
  size c 260, 80
  pin c at 0, 0
  pin i1 at 300, 200
  pin i2 at 300, 300 }
)");
        auto v = test::ok(resolve_view(r.model, "v"));
        Geometry g = test::ok(layout(v, create_measure()));
        EXPECT_NE(
            g.edges.find("c.p->i1")->points.front().x, g.edges.find("c.p->i2")->points.front().x)
            << lines;
        const std::string svg = render_svg(v, g);
        EXPECT_TRUE(std::regex_search(svg, std::regex(R"re(text-anchor="end"[^>]*>Port name)re")))
            << lines << "\n"
            << svg;
    }
}

TEST(Ports, DoNotMakeTheirOwnerAContainerToFitOrExport)
{
    auto r = parse_clean(R"(model {
  b = container { in = port }
}
view v { include *
  layout fixed
  pin b at 10, 20 size 300, 200 }
)");
    // Fitting the owner keeps its place and drops only its size.
    const Geometry drawn = test::layout_with_libraries(r.model, "v");
    auto op = test::ok(editor::ViewEdit(r.model, "v").fit({ "b" }));
    ASSERT_TRUE(op.has_value());
    Model fitted = test::ok(apply_operation(r.model, *op));
    const auto& hints = fitted.views.find("v")->hints;
    ASSERT_EQ(hints.size(), 1u);
    const auto* pin = std::get_if<PinAtHint>(&hints[0]);
    ASSERT_NE(pin, nullptr);
    EXPECT_EQ(pin->x, 10);
    EXPECT_FALSE(pin->width.has_value());
    // draw.io gets a plain shape with a port on it, not a container.
    auto v = test::ok(resolve_view(r.model, "v"));
    Geometry g = test::ok(layout(v, create_measure()));
    const std::string drawio
        = io::export_drawio(r.model, { io::DrawioPage { "v", g.nodes, g.edges } });
    EXPECT_FALSE(test::contains(drawio, "container=1")) << drawio;
}

TEST(Ports, StayPutWhenTheirOwnerIsMovedInAFixedView)
{
    auto r = parse_clean(R"(model {
  b = container { in = port }
}
view v { include *
  layout fixed }
)");
    auto v = test::ok(resolve_view(r.model, "v"));
    Geometry g = test::ok(layout(v, create_measure()));
    // The owner is a leaf: its pin says where, not how big.
    auto op = test::ok(editor::ViewEdit(r.model, "v").move(g, { "b" }, { 10, 0 }));
    ASSERT_TRUE(op.has_value());
    Model moved = test::ok(apply_operation(r.model, *op));
    const auto& hints = moved.views.find("v")->hints;
    ASSERT_EQ(hints.size(), 1u);
    const auto* pin = std::get_if<PinAtHint>(&hints[0]);
    ASSERT_NE(pin, nullptr);
    EXPECT_EQ(pin->element, "b");
    EXPECT_FALSE(pin->width.has_value());
}

TEST(Ports, AStraightLineInAFixedViewGoesRoundThePortsOwner)
{
    auto r = parse_clean(R"(model {
  a = container
  b = container { in = port }
  c = container { out = port }
  a -> b.in
  a -> c.out
}
style b.in { side east }
style c.out { side west }
view v { include *
  layout fixed
  pin a at 0, 0 size 100, 60
  pin b at 300, 0 size 100, 60
  pin c at 300, 200 size 100, 60 }
)");
    auto v = test::ok(resolve_view(r.model, "v"));
    Geometry g = test::ok(layout(v, create_measure()));
    // Facing the line, a port takes it straight.
    EXPECT_EQ(g.edges.find("a->c.out")->points.size(), 2u);
    // On the far side, the line goes round, never through the owner.
    const Box& b = *g.nodes.find("b");
    const auto& pts = g.edges.find("a->b.in")->points;
    ASSERT_GT(pts.size(), 2u);
    EXPECT_DOUBLE_EQ(pts.back().x, b.x + b.width + 7);
    for (std::size_t i = 1; i < pts.size(); ++i) {
        const Point &p = pts[i - 1], &q = pts[i];
        EXPECT_FALSE(std::max(p.x, q.x) > b.x + 1 && std::min(p.x, q.x) < b.x + b.width - 1
            && std::max(p.y, q.y) > b.y + 1 && std::min(p.y, q.y) < b.y + b.height - 1)
            << "segment " << i << " crosses b";
    }
}

TEST(Ports, APerpendicularLineLeavesAPortSquareAndGoesRoundItsOwner)
{
    auto r = parse_clean(R"(model {
  a = container
  b = container { in = port }
  c = container { out = port }
  a -> b.in
  a -> c.out
}
style b.in { side east }
style c.out { side west }
style relationship { edgeStyle perpendicular }
view v { include *
  layout fixed
  pin a at 0, 0 size 100, 60
  pin b at 300, 0 size 100, 60
  pin c at 300, 200 size 100, 60 }
)");
    auto v = test::ok(resolve_view(r.model, "v"));
    Geometry g = test::ok(layout(v, create_measure()));
    // Facing the line, the port takes it with a 16-pixel stub square to its side.
    const EdgeRoute& facing = *g.edges.find("a->c.out");
    ASSERT_EQ(facing.points.size(), 4u);
    EXPECT_TRUE(facing.stubs);
    const Point end = facing.points[3], tip = facing.points[2];
    EXPECT_DOUBLE_EQ(end.y, tip.y);
    EXPECT_DOUBLE_EQ(end.x - tip.x, 16);
    EXPECT_DOUBLE_EQ(end.x, 300 - 7);
    // On the far side a stub would cut through the owner: between its stubs the line goes round it.
    const Box& b = *g.nodes.find("b");
    const EdgeRoute& round = *g.edges.find("a->b.in");
    const auto& pts = round.points;
    ASSERT_GT(pts.size(), 4u);
    EXPECT_TRUE(round.stubs);
    EXPECT_DOUBLE_EQ(pts.back().x, b.x + b.width + 7);
    EXPECT_EQ(pts[pts.size() - 2], (Point { pts.back().x + 16, pts.back().y }));
    EXPECT_EQ(pts[1], (Point { pts.front().x + 16, pts.front().y }));
    for (std::size_t i = 1; i < pts.size(); ++i) {
        const Point &p = pts[i - 1], &q = pts[i];
        EXPECT_FALSE(std::max(p.x, q.x) > b.x + 1 && std::min(p.x, q.x) < b.x + b.width - 1
            && std::max(p.y, q.y) > b.y + 1 && std::min(p.y, q.y) < b.y + b.height - 1)
            << "segment " << i << " crosses b";
    }
}

TEST(Ports, APerpendicularLineWithBendPointsKeepsThemAndItsStubsAtAPort)
{
    auto r = parse_clean(R"(model {
  a = container
  b = container { in = port }
  a -> b.in
}
style b.in { side east }
style relationship { edgeStyle perpendicular }
view v { include *
  layout fixed
  pin a at 0, 0 size 100, 60
  pin b at 300, 0 size 100, 60
  route a -> b.in via 200, 120 }
)");
    auto v = test::ok(resolve_view(r.model, "v"));
    Geometry g = test::ok(layout(v, create_measure()));
    const EdgeRoute& line = *g.edges.find("a->b.in");
    EXPECT_TRUE(line.stubs);
    ASSERT_EQ(line.points.size(), 5u);
    EXPECT_EQ(line.points[2], (Point { 200, 120 }));
    EXPECT_EQ(line.points[3], (Point { line.points[4].x + 16, line.points[4].y }));
}

TEST(Ports, APerpendicularLineWithFixedEndsButNoBendPointsStillGoesRoundAPortsOwner)
{
    auto r = parse_clean(R"(model {
  a = container
  b = container { in = port }
  a -> b.in
}
style b.in { side east }
style relationship { edgeStyle perpendicular }
view v { include *
  layout fixed
  pin a at 0, 0 size 100, 60
  pin b at 300, 0 size 100, 60
  route a -> b.in from 1, 0.5 }
)");
    auto v = test::ok(resolve_view(r.model, "v"));
    Geometry g = test::ok(layout(v, create_measure()));
    const EdgeRoute& line = *g.edges.find("a->b.in");
    EXPECT_TRUE(line.stubs);
    const Box& b = *g.nodes.find("b");
    const auto& pts = line.points;
    ASSERT_GT(pts.size(), 4u);
    EXPECT_EQ(pts.front(), (Point { 100, 30 }));
    for (std::size_t i = 1; i < pts.size(); ++i) {
        const Point &p = pts[i - 1], &q = pts[i];
        EXPECT_FALSE(std::max(p.x, q.x) > b.x + 1 && std::min(p.x, q.x) < b.x + b.width - 1
            && std::max(p.y, q.y) > b.y + 1 && std::min(p.y, q.y) < b.y + b.height - 1)
            << "segment " << i << " crosses b";
    }
}

TEST(Ports, AreNoNeighboursOfWhatTheirOwnerHolds)
{
    auto r = parse_clean(R"(model {
  api = container {
    http = port
    inner = component { x = process }
  }
  api.inner.x -> api.http
}
view v of api.inner { include * ** }
)");
    auto v = test::ok(resolve_view(r.model, "v"));
    EXPECT_EQ(ids(v), (Ids { "api.inner", "api.inner.x" }));
}

TEST(Ports, AnExcludeByKindTakesTheScopesOwnPorts)
{
    auto r = parse_clean(std::string(kModel) + "view v of api { include * **\n exclude port }\n");
    EXPECT_TRUE(test::ok(resolve_view(r.model, "v")).ports.empty());
    EXPECT_TRUE(ViewResolver(r.model, *r.model.views.find("v")).idle_selectors().empty());
}

TEST(Ports, AKindIsAPortThroughDeclaredKindsAndLibraries)
{
    std::vector<KindDef> kinds { { "socket", std::string("lib:jack"), { }, { } },
        { "loop1", std::string("loop2"), { }, { } }, { "loop2", std::string("loop1"), { }, { } } };
    KindBaseResolver library = [](const std::string& kind) -> std::optional<std::string> {
        if (kind == "lib:jack") {
            return "lib:plug";
        }
        if (kind == "lib:plug") {
            return "port";
        }
        if (kind == "lib:a") {
            return "lib:b";
        }
        if (kind == "lib:b") {
            return "lib:a";
        }
        return std::nullopt;
    };
    EXPECT_TRUE(is_port_kind(kinds, "socket", library));
    EXPECT_TRUE(is_port_kind(kinds, "lib:jack", library));
    EXPECT_FALSE(is_port_kind(kinds, "lib:jack"));
    EXPECT_FALSE(is_port_kind(kinds, "loop1", library));
    EXPECT_FALSE(is_port_kind(kinds, "lib:a", library));
    EXPECT_FALSE(is_port_kind(kinds, "container", library));
}

TEST(Ports, CompletionOffersTheirSides)
{
    const std::string text = "model { a = container { p = port } }\nstyle a.p {\n  side \n}\n";
    auto parsed = dsl::parse(text);
    std::vector<std::string> keys, values;
    for (const auto& c : lsp::completions(text, text.find("  side") + 2, parsed)) {
        keys.push_back(c.label);
    }
    for (const auto& c : lsp::completions(text, text.find("side \n") + 5, parsed)) {
        values.push_back(c.label);
    }
    EXPECT_TRUE(std::find(keys.begin(), keys.end(), "side") != keys.end());
    for (const char* side : { "north", "south", "east", "west" }) {
        EXPECT_TRUE(std::find(values.begin(), values.end(), side) != values.end()) << side;
    }
}

TEST(Ports, LabelAtIsKeptWhenPrintedAndAKindOfPortCarriesIt)
{
    const std::string source
        = "kind plug = port { labelAt inside }\nmodel {\n  a = component \"A\" "
          "{\n    p = plug \"Plug\"\n    q = port \"Q\"\n  }\n  b = component "
          "\"B\"\n  ab = a -> b \"x\"\n}\nview v {\n  include *\n}\nstyle a.q "
          "{ labelAt inside }\nstyle ab { labelAt end }\n";
    auto r = parse_clean(source);
    const std::string printed = dsl::print(r.model);
    EXPECT_NE(printed.find("labelAt inside"), std::string::npos) << printed;
    EXPECT_NE(printed.find("labelAt end"), std::string::npos) << printed;
    // Printed and read again, it is the same model.
    EXPECT_EQ(parse_clean(printed).model, r.model);
    // The kind's look makes room in the owner as a block does.
    auto room = [](const std::string& doc) {
        auto parsed = parse_clean(doc);
        auto v = test::ok(resolve_view(parsed.model, "v"));
        const Geometry g = test::ok(layout(v, create_measure()));
        const Box* a = g.nodes.find("a");
        return a ? a->width : 0.0;
    };
    const std::string plain
        = "kind plug = port {}\nmodel {\n  a = component \"A\" {\n    p = plug "
          "\"Plug\"\n  }\n}\nview v {\n  include *\n}\nstyle a.p { side west }\n";
    std::string inside = plain;
    inside.replace(inside.find("port {}"), 7, "port { labelAt inside }");
    EXPECT_GT(room(inside), room(plain) + 40);
}

TEST(Ports, AKindIsJudgedByItsWholeLineageWhereverItsBaseIsDeclared)
{
    // `b` is built on a kind of port declared after it: its labelAt stays.
    auto r = parse_clean("kind b = a { labelAt inside }\nkind a = port {}\nmodel {}\n");
    const KindDef* b = nullptr;
    for (const auto& k : r.model.kinds) {
        if (k.name == "b") {
            b = &k;
        }
    }
    ASSERT_TRUE(b);
    ASSERT_TRUE(b->style.find("labelAt"));
    EXPECT_EQ(*b->style.find("labelAt"), "inside");
}

TEST(Ports, AWrappedNameInsideMakesRoomForEveryLine)
{
    auto owner_box = [](const std::string& look) {
        auto parsed = parse_clean("model {\n  a = component \"A\" {\n    n = port \"A rather long "
                                  "port name that the renderer wraps\"\n  }\n}\nview v {\n  "
                                  "include *\n}\nstyle a.n { side north "
            + look + " }\n");
        auto v = test::ok(resolve_view(parsed.model, "v"));
        const Geometry g = test::ok(layout(v, create_measure()));
        const Box* a = g.nodes.find("a");
        return a ? *a : Box { };
    };
    const Box outside = owner_box("");
    const Box inside = owner_box("labelAt inside");
    EXPECT_GT(inside.height, outside.height + 40); // two lines
    EXPECT_GE(inside.width, 190); // as wide as the wrapped name
}

TEST(Ports, AKindsRejectedLabelAtLeavesTheOneThatWins)
{
    auto label_at = [](const char* body) -> std::optional<std::string> {
        auto r = dsl::parse(std::string("kind plug = port {\n  ") + body + "\n}\nmodel {}\n");
        for (const auto& k : r.model.kinds) {
            if (k.name == "plug") {
                const std::string* at = k.style.find("labelAt");
                return at ? std::optional<std::string>(*at) : std::nullopt;
            }
        }
        return std::nullopt;
    };
    // The last one wins, so a rejected word before it leaves it, and one after it is dropped.
    EXPECT_EQ(label_at("labelAt start\n  labelAt inside"), "inside");
    EXPECT_EQ(label_at("labelAt inside\n  labelAt start"), std::nullopt);
}

} // namespace ports_test
