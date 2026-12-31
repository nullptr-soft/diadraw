// Category sets and exclusive arcs: elements drawn from the lines `in` them. A category set
// (base shape `category`, such as an ER specialization) sits between a supertype and its
// subtypes, its member lines end at its circle and one stem joins it to the supertype. An
// exclusive arc (base shape `arc`, Barker's) is drawn across its lines near the element they share.

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "diadraw/io/drawio.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace sets_test {

using namespace dd;
using namespace dd::dsl;
using dd::test::errors;

namespace {

    const char* const kSets = R"dd(kind specialization = group { shape category }
kind exclusive = group { shape arc }
kind subtype = relationship { endArrow none }
model {
  customer = system "Customer"
  individual = system "Person"
  company = system "Company"
  byKind = specialization "kind"
  individual -[subtype]-> customer in byKind
  company -[subtype]-> customer in byKind

  account = system "Account"
  owner = exclusive "owner"
  account -> individual "held by" in owner
  account -> company "held by" in owner
}
view schema {
  include *
  layout layered direction down
}
)dd";

    Geometry laid_out(const std::string& source, const char* view_name = "schema")
    {
        auto parsed = parse(source);
        EXPECT_TRUE(errors(parsed).empty()) << (errors(parsed).empty() ? "" : errors(parsed)[0]);
        return test::ok(layout(test::ok(resolve_view(parsed.model, view_name)), create_measure()));
    }

} // namespace

TEST(CategorySet, SubtypeLinesMeetAtItsCircleAndOneStemJoinsTheSupertype)
{
    Geometry g = laid_out(kSets);
    ASSERT_TRUE(g.nodes.contains("byKind"));
    const Box& set = *g.nodes.find("byKind");
    const Point c = set.center();
    const double r = std::min(set.width, set.height) / 2;
    // Both subtype lines end on the circle, not on the supertype.
    for (const char* id : { "individual->customer", "company->customer" }) {
        const EdgeRoute* route = g.edges.find(id);
        ASSERT_NE(route, nullptr) << id;
        const Point end = route->points.back();
        EXPECT_NEAR(std::hypot(end.x - c.x, end.y - c.y), r, 1.0) << id;
    }
    // The stem is not a relationship's route: it is under the set's id, from the circle to the
    // supertype.
    EXPECT_FALSE(g.edges.contains("stem:byKind"));
    const EdgeRoute* stem = g.stems.find("byKind");
    ASSERT_NE(stem, nullptr);
    const Box& customer = *g.nodes.find("customer");
    const Point start = stem->points.front(), end = stem->points.back();
    EXPECT_NEAR(std::hypot(start.x - c.x, start.y - c.y), r, 1.0);
    EXPECT_TRUE(end.x >= customer.x - 1 && end.x <= customer.x + customer.width + 1
        && end.y >= customer.y - 1 && end.y <= customer.y + customer.height + 1);
    // Laid out between them, the supertype on top as ER draws it: the supertype, the set, the
    // subtypes.
    EXPECT_LT(customer.y, set.y);
    EXPECT_LT(set.y, g.nodes.find("individual")->y);
    // The lines still run from the subtype: the route starts at the subtype's box.
    const Box& individual = *g.nodes.find("individual");
    const Point first = g.edges.find("individual->customer")->points.front();
    EXPECT_NEAR(first.y, individual.y, 1.0);
}

TEST(CategorySet, ALineToAnotherSupertypeKeepsItsOwnRoute)
{
    std::string source = R"dd(kind specialization = group { shape category }
model {
  a = system "A"
  b = system "B"
  x = system "X"
  y = system "Y"
  set = specialization "s"
  x -> a in set
  y -> b in set
}
view v { include * }
)dd";
    Geometry g = laid_out(source, "v");
    const Box& b = *g.nodes.find("b");
    const Point end = g.edges.find("y->b")->points.back();
    EXPECT_TRUE(end.y >= b.y - 1 && end.y <= b.y + b.height + 1 && end.x >= b.x - 1
        && end.x <= b.x + b.width + 1);
    ASSERT_NE(g.stems.find("set"), nullptr);
}

TEST(ExclusiveArc, CrossesItsLinesNearTheElementTheyShare)
{
    Geometry g = laid_out(kSets);
    const ArcGeometry* arc = g.arcs.find("owner");
    ASSERT_NE(arc, nullptr);
    ASSERT_EQ(arc->crossings.size(), 2u);
    ASSERT_GE(arc->points.size(), 8u);
    // Every point of the arc, and each crossing, is the same distance from the account's centre,
    // and the crossings are on the arc's lines, just past the account's box.
    const Box& account = *g.nodes.find("account");
    const Point c = account.center();
    const double radius = std::hypot(arc->points.front().x - c.x, arc->points.front().y - c.y);
    for (const auto& p : arc->points) {
        EXPECT_NEAR(std::hypot(p.x - c.x, p.y - c.y), radius, 0.01);
    }
    for (const auto& p : arc->crossings) {
        EXPECT_NEAR(std::hypot(p.x - c.x, p.y - c.y), radius, 0.5);
    }
    EXPECT_LT(radius, std::hypot(account.width, account.height) / 2 + 40);
    // The arc takes no slot of its own in the layout; its box is round the arc, for the canvas.
    const Box& box = *g.nodes.find("owner");
    for (const auto& p : arc->points) {
        EXPECT_TRUE(
            p.x >= box.x && p.x <= box.x + box.width && p.y >= box.y && p.y <= box.y + box.height);
    }
}

TEST(ExclusiveArc, IsNotDrawnWithoutASharedElementOrASecondLine)
{
    std::string source = R"dd(kind exclusive = group { shape arc }
model {
  a = system "A"
  b = system "B"
  c = system "C"
  d = system "D"
  one = exclusive "one"
  apart = exclusive "apart"
  a -> b in one
  a -> c in apart
  b -> d in apart
}
view v { include * }
)dd";
    Geometry g = laid_out(source, "v");
    EXPECT_EQ(g.arcs.find("one"), nullptr);
    EXPECT_EQ(g.arcs.find("apart"), nullptr);
    EXPECT_FALSE(g.nodes.contains("one"));
}

TEST(CategorySet, FixedLayoutsDrawTheStemToo)
{
    std::string source = R"dd(kind specialization = group { shape category }
model {
  sup = system "Sup"
  sub = system "Sub"
  set = specialization "s"
  sub -> sup in set
}
view v {
  include *
  layout fixed
  pin sup at 0, 0
  pin set at 40, 150
  pin sub at 0, 250
}
)dd";
    Geometry g = laid_out(source, "v");
    EXPECT_NE(g.stems.find("set"), nullptr);
    EXPECT_FALSE(g.edges.contains("stem:set"));
}

TEST(CategorySet, DrawsItsCircleMarkNameAndStem)
{
    auto parsed = parse(kSets);
    ASSERT_TRUE(errors(parsed).empty());
    auto view = test::ok(resolve_view(parsed.model, "schema"));
    Geometry g = test::ok(layout(view, create_measure()));
    std::string svg = render_svg(view, g, { });
    EXPECT_NE(svg.find("dd-category-stem"), std::string::npos);
    EXPECT_NE(svg.find(">d</text>"), std::string::npos); // disjoint, the default
    EXPECT_NE(svg.find(">kind</text>"), std::string::npos);
    // The arc: its path and a dot on each of its two lines.
    auto at = svg.find("data-id=\"owner\"");
    ASSERT_NE(at, std::string::npos);
    auto group = svg.substr(at, svg.find("</g>", at) - at);
    std::size_t dots = 0;
    for (auto p = group.find("<circle"); p != std::string::npos; p = group.find("<circle", p + 1)) {
        ++dots;
    }
    EXPECT_EQ(dots, 2u);
}

TEST(CategorySet, AUnionJoinsItsSupertypesThroughTheCircleToItsSubtype)
{
    // EER's category (a union type): several supertypes meet at the circle, one stem to the
    // subtype.
    std::string source = R"dd(kind union = group { shape category }
model {
  owner = system "Owner"
  individual = system "Person"
  bank = system "Bank"
  u = union "u"
  owner -> individual in u
  owner -> bank in u
}
view v {
  include *
  layout layered direction down
}
)dd";
    Geometry g = laid_out(source, "v");
    const Box& set = *g.nodes.find("u");
    const Point c = set.center();
    const double r = std::min(set.width, set.height) / 2;
    for (const char* id : { "owner->individual", "owner->bank" }) {
        const Point start = g.edges.find(id)->points.front();
        EXPECT_NEAR(std::hypot(start.x - c.x, start.y - c.y), r, 1.0) << id;
    }
    // The stem runs from the circle to the subtype, which is drawn below it.
    const EdgeRoute* stem = g.stems.find("u");
    ASSERT_NE(stem, nullptr);
    EXPECT_NEAR(std::hypot(stem->points.front().x - c.x, stem->points.front().y - c.y), r, 1.0);
    EXPECT_LT(g.nodes.find("bank")->y, set.y);
    EXPECT_LT(set.y, g.nodes.find("owner")->y);
    // Its circle holds a cup (∪), drawn as a path, not a d or an o.
    auto parsed = parse(source);
    auto view = test::ok(resolve_view(parsed.model, "v"));
    const std::string svg = render_svg(view, g, { });
    const std::string node = test::item_svg(svg, "dd-node", "u");
    ASSERT_FALSE(node.empty());
    EXPECT_NE(node.find("<path"), std::string::npos) << node;
    EXPECT_EQ(node.find(">d</text>"), std::string::npos) << node;
    EXPECT_EQ(node.find(">o</text>"), std::string::npos) << node;
}

TEST(Sets, WarnWhatTheyCannotDraw)
{
    std::string source = R"dd(kind specialization = group { shape category }
kind exclusive = group { shape arc }
model {
  a = system "A"
  b = system "B"
  x = system "X"
  y = system "Y"
  z = system "Z" in set
  set = specialization "s"
  x -> a in set
  y -> a in set
  z -> b in set
  lone = exclusive "lone"
  apart = exclusive "apart"
  x -> y in lone
  a -> b in apart
  x -> z in apart
  y -> lone
}
)dd";
    auto parsed = parse(source);
    ASSERT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
    const auto found
        = library::LibraryCheck(parsed.model, library::LibrarySet { }).unknown_references();
    auto said = [&](const std::string& at, std::string_view words) {
        return std::ranges::any_of(found, [&](const library::UnknownReference& u) {
            return u.element == at && u.message().find(words) != std::string::npos;
        });
    };
    EXPECT_TRUE(said("z", "holds lines, not elements"));
    EXPECT_TRUE(said("z->b", "share their target \"a\""));
    EXPECT_FALSE(said("x->a", "share"));
    EXPECT_TRUE(said("lone", "two lines or more"));
    EXPECT_TRUE(said("apart", "share no element"));
    EXPECT_TRUE(said("y->lone", "cannot end on it"));
    EXPECT_EQ(found.size(), 5u);
}

TEST(Sets, WarnForASetAStyleBlockMakesAndASetWithNoLines)
{
    std::string source = R"dd(style viaStyle { shape category }
style ex { shape arc }
kind specialization = group { shape category }
model {
  a = system "A"
  b = system "B"
  c = system "C"
  d = system "D" in empty
  viaStyle = group "s"
  ex = group "e"
  empty = specialization "none"
  a -> b in viaStyle
  c -> b in viaStyle
  b -> d in viaStyle
  a -> b in ex
}
)dd";
    auto parsed = parse(source);
    ASSERT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
    const auto found
        = library::LibraryCheck(parsed.model, library::LibrarySet { }).unknown_references();
    auto said = [&](const std::string& at, std::string_view words) {
        return std::ranges::any_of(found, [&](const library::UnknownReference& u) {
            return u.element == at && u.message().find(words) != std::string::npos;
        });
    };
    EXPECT_TRUE(said("b->d", "make it end on \"b\""));
    EXPECT_TRUE(said("ex", "two lines or more"));
    EXPECT_TRUE(said("empty", "drawn from its lines"));
    EXPECT_TRUE(said("d", "holds lines, not elements"));
}

TEST(Sets, WarnForOnesNothingIsInAndALineEndingOnALoneArc)
{
    std::string source = R"dd(kind specialization = group { shape category }
kind exclusive = group { shape arc }
model {
  a = system "A"
  alone = specialization "none"
  ex = exclusive "e"
  lone = exclusive "l"
  a -> lone
}
)dd";
    auto parsed = parse(source);
    ASSERT_TRUE(errors(parsed).empty());
    const auto found
        = library::LibraryCheck(parsed.model, library::LibrarySet { }).unknown_references();
    auto said = [&](const std::string& at, std::string_view words) {
        return std::ranges::any_of(found, [&](const library::UnknownReference& u) {
            return u.element == at && u.message().find(words) != std::string::npos;
        });
    };
    EXPECT_TRUE(said("alone", "drawn alone"));
    EXPECT_TRUE(said("ex", "two lines or more"));
    EXPECT_TRUE(said("a->lone", "cannot end on it"));
}

TEST(CategorySet, AViewWithoutItsSharedElementDrawsNoStem)
{
    std::string source = R"dd(kind specialization = group { shape category }
model {
  a = system "A"
  b = system "B"
  s = system "S"
  x = system "X"
  t = system "T"
  c = specialization "c"
  a -> s in c
  b -> s in c
  x -> t in c
}
view v {
  include x t c
  layout layered direction down
}
)dd";
    Geometry g = laid_out(source, "v");
    EXPECT_EQ(g.stems.find("c"), nullptr);
    const EdgeRoute* line = g.edges.find("x->t");
    ASSERT_NE(line, nullptr);
    // Drawn as written, from X to T, not to the circle.
    const Box& t = *g.nodes.find("t");
    const Point end = line->points.back();
    EXPECT_TRUE(end.x >= t.x - 1 && end.x <= t.x + t.width + 1 && end.y >= t.y - 1
        && end.y <= t.y + t.height + 1);
}

TEST(Sets, ALibraryKindOrShapeMakesOneTheCheckFinds)
{
    auto bundle = Json::parse(
        R"({"format":"diadraw-library","formatVersion":1,"name":"lib","version":"1.0.0",
    "license":"MIT","shapes":{"bar":{"base":"arc"}},
    "kinds":{"spec":{"base":"category"}}})");
    ASSERT_TRUE(bundle);
    library::LibrarySet set({ { { "lib", "^1", "lib" }, std::make_shared<const Json>(*bundle) } });
    std::string source = R"dd(import "lib@^1"
kind exclusive = group { shape lib:bar }
model {
  alone = lib:spec "none"
  ex = exclusive "e"
}
)dd";
    auto parsed = parse(source);
    const auto found = library::LibraryCheck(parsed.model, set).unknown_references();
    auto said = [&](const std::string& at, std::string_view words) {
        return std::ranges::any_of(found, [&](const library::UnknownReference& u) {
            return u.element == at && u.message().find(words) != std::string::npos;
        });
    };
    EXPECT_TRUE(said("alone", "drawn alone"));
    EXPECT_TRUE(said("ex", "two lines or more"));
}

TEST(Sets, AnElementInOneLeavesItsDrawingAlone)
{
    std::string source = R"dd(kind specialization = group { shape category }
kind exclusive = group { shape arc }
model {
  a = system "A"
  x = system "X"
  y = system "Y"
  z = system "Z" in set either
  set = specialization "s"
  either = exclusive "e"
  x -> a in set
  y -> a in set
  a -> x in either
  a -> y in either
}
view v {
  include *
  layout layered direction down
}
)dd";
    auto parsed = parse(source);
    ASSERT_TRUE(errors(parsed).empty());
    auto view = test::ok(resolve_view(parsed.model, "v"));
    Geometry g = test::ok(layout(view, create_measure()));
    // Still a circle, not a box round Z; and the arc is still drawn across its lines.
    const Box& set = *g.nodes.find("set");
    EXPECT_EQ(set.width, set.height);
    EXPECT_NE(g.stems.find("set"), nullptr);
    EXPECT_NE(g.arcs.find("either"), nullptr);
    EXPECT_TRUE(g.lanes.empty());
    // Drawn as a circle, not as a dashed group box.
    const std::string svg = render_svg(view, g, { });
    const std::string node = test::item_svg(svg, "dd-node", "set");
    ASSERT_FALSE(node.empty());
    EXPECT_NE(node.find("<circle"), std::string::npos) << node;
    EXPECT_EQ(node.find("stroke-dasharray"), std::string::npos) << node;
}

TEST(CategorySet, DrawsAlikeInAViewThatShowsSomeOfItsLines)
{
    // The shared end comes from all the model's lines, so leaving some out of a view changes
    // neither which lines join the circle nor whether the set is a union.
    std::string source = R"dd(kind specialization = group { shape category }
model {
  owner = system "Owner"
  individual = system "Person"
  bank = system "Bank"
  u = specialization "u"
  owner -> individual in u
  owner -> bank in u
}
view all { include * }
view one { include owner individual u }
)dd";
    auto parsed = parse(source);
    ASSERT_TRUE(errors(parsed).empty());
    for (const char* name : { "all", "one" }) {
        auto view = test::ok(resolve_view(parsed.model, name));
        ASSERT_TRUE(view.shared_ends.count("u")) << name;
        EXPECT_FALSE(view.shared_ends.at("u").target)
            << name; // a union: the lines share their source
        EXPECT_EQ(view.shared_ends.at("u").element, "owner") << name;
        Geometry g = test::ok(layout(view, create_measure()));
        const EdgeRoute* stem = g.stems.find("u");
        ASSERT_NE(stem, nullptr) << name;
        const Box& owner = *g.nodes.find("owner");
        const Point end = stem->points.back();
        EXPECT_TRUE(end.x >= owner.x - 1 && end.x <= owner.x + owner.width + 1
            && end.y >= owner.y - 1 && end.y <= owner.y + owner.height + 1)
            << name;
    }
}

TEST(CategorySet, ItsNameBesideTheCircleIsInsideTheFrame)
{
    auto parsed = parse(kSets);
    ASSERT_TRUE(errors(parsed).empty());
    auto view = test::ok(resolve_view(parsed.model, "schema"));
    Geometry g = test::ok(layout(view, create_measure()));
    std::string svg = render_svg(view, g, { });
    // The set's name is inside the drawing's frame, beside its circle.
    const Box& set = *g.nodes.find("byKind");
    const auto view_box = svg.substr(svg.find("viewBox=\"") + 9);
    double x = 0, y = 0, w = 0, h = 0;
    ASSERT_EQ(std::sscanf(view_box.c_str(), "%lf %lf %lf %lf", &x, &y, &w, &h), 4);
    EXPECT_GT(x + w, set.x + set.width + 6 + 20);
}

TEST(Sets, ExportToDrawioAsACircleAndText)
{
    // draw.io has neither: a set is a circle, an arc its name as text, and the lines are exported
    // as they are written, subtype to supertype.
    auto parsed = parse(kSets);
    ASSERT_TRUE(errors(parsed).empty());
    auto view = test::ok(resolve_view(parsed.model, "schema"));
    Geometry g = test::ok(layout(view, create_measure()));
    const std::string drawio
        = io::export_drawio(parsed.model, { io::DrawioPage { "schema", g.nodes, g.edges } });
    auto cell = [&](const char* id) {
        const auto at = drawio.find("id=\"" + std::string(id) + "\"");
        return at == std::string::npos ? std::string()
                                       : drawio.substr(at, drawio.find('>', at) - at);
    };
    EXPECT_NE(cell("byKind").find("ellipse;aspect=fixed"), std::string::npos) << cell("byKind");
    EXPECT_NE(cell("owner").find("text;"), std::string::npos) << cell("owner");
    EXPECT_NE(cell("individual-&gt;customer").find("target=\"customer\""), std::string::npos)
        << drawio;
}

namespace {

    // The er library's kinds, built on `category` and `arc`, with a set's facts.
    const char* const kErSets = R"dd(import "er" as er
model {
  customer = er:entity "Customer"
  individual = er:entity "Person"
  company = er:entity "Company"
  byKind = er:category "kind" complete true overlap overlapping
  individual -[er:subtype]-> customer "P" in byKind
  company -[er:subtype]-> customer "C" in byKind

  account = er:entity "Account"
  owner = er:arc "owner"
  account -[er:relates]-> individual "held by" in owner
  account -[er:relates]-> company "held by" in owner

  partial = er:category "role"
  individual -[er:subtype]-> account in partial
  company -[er:subtype]-> account in partial
}
view schema {
  include *
  layout layered direction down
}
)dd";

} // namespace

TEST(CategorySet, TheErLibrarysKindsAreDrawnFromTheirLines)
{
    auto parsed = parse(kErSets);
    ASSERT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
    const Geometry g = test::layout_with_libraries(parsed.model, "schema");
    EXPECT_NE(g.stems.find("byKind"), nullptr);
    EXPECT_NE(g.stems.find("partial"), nullptr);
    EXPECT_NE(g.arcs.find("owner"), nullptr);
    // The library's sets are checked as a document's are: these draw as written.
    const auto resolved
        = library::resolve_uses(*parsed.model.libraries, { library::builtin_source() });
    EXPECT_TRUE(library::LibraryCheck(parsed.model, resolved.set).unknown_references().empty());
}

TEST(CategorySet, ItsFactsSayWhatTheCircleAndTheStemShow)
{
    auto parsed = parse(kErSets);
    ASSERT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
    const std::string svg = test::render_with_libraries(parsed.model, "schema");
    // `complete true overlap overlapping`: o, and a double stem.
    const std::string complete = test::item_svg(svg, "dd-node", "byKind");
    EXPECT_TRUE(test::contains(complete, ">o</text>")) << complete;
    EXPECT_TRUE(test::contains(complete, ">kind</text>")) << complete;
    EXPECT_TRUE(
        test::contains(test::item_svg(svg, "dd-category-stem", "byKind"), "stroke-width=\"5\""));
    // Neither written: the library's defaults, disjoint and partial.
    const std::string partial = test::item_svg(svg, "dd-node", "partial");
    EXPECT_TRUE(test::contains(partial, ">d</text>")) << partial;
    EXPECT_FALSE(
        test::contains(test::item_svg(svg, "dd-category-stem", "partial"), "stroke-width=\"5\""));
}

namespace {

    // How far `p` is from the box's outline, 0 on it.
    double off_box(Point p, const Box& b)
    {
        const double dx = std::max({ b.x - p.x, 0.0, p.x - (b.x + b.width) });
        const double dy = std::max({ b.y - p.y, 0.0, p.y - (b.y + b.height) });
        return std::hypot(dx, dy);
    }

    // How far `p` is from the circle of a set's box.
    double off_circle(Point p, const Box& b)
    {
        const Point c = b.center();
        return std::abs(std::hypot(p.x - c.x, p.y - c.y) - std::min(b.width, b.height) / 2);
    }

    // A set whose lines run between rows: the subtypes' rows and the supertype's.
    const char* const kRowSet = R"dd(import "er" as er
model {
  customer = er:entity "Customer" { cid = er:attribute "id" }
  individual = er:entity "Person" { pid = er:attribute "id" }
  company = er:entity "Company" { coid = er:attribute "id" }
  rowset = er:category "kind"
  individual.pid -[er:subtype]-> customer.cid in rowset
  company.coid -[er:subtype]-> customer.cid in rowset
}
view layered {
  include *
  layout layered direction down
}
view fixed {
  include *
  layout fixed
}
)dd";

} // namespace

TEST(CategorySet, ItsStemAndLinesKeepTheirRowEnds)
{
    // The lines are laid out reversed in a layered view: the row at the subtype's end goes round
    // with them, and the stem ends at the supertype's row, at its table's side, as any line does.
    auto parsed = parse(kRowSet);
    ASSERT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
    for (const char* view : { "layered", "fixed" }) {
        SCOPED_TRACE(view);
        const Geometry g = test::layout_with_libraries(parsed.model, view);
        const EdgeRoute* stem = g.stems.find("rowset");
        ASSERT_NE(stem, nullptr);
        ASSERT_GE(stem->points.size(), 2u);
        const Box& circle = *g.nodes.find("rowset");
        EXPECT_LT(off_circle(stem->points.front(), circle), 1.0);
        const Box& cid = *g.nodes.find("customer.cid");
        EXPECT_NEAR(stem->points.back().y, cid.y + cid.height / 2, 1.0);
        EXPECT_LT(off_box(stem->points.back(), *g.nodes.find("customer")), 1.0);
        for (const auto& [line, row, table] :
            { std::tuple { "individual.pid->customer.cid", "individual.pid", "individual" },
                std::tuple { "company.coid->customer.cid", "company.coid", "company" } }) {
            const EdgeRoute* route = g.edges.find(line);
            ASSERT_NE(route, nullptr) << line;
            const Box& r = *g.nodes.find(row);
            EXPECT_NEAR(route->points.front().y, r.y + r.height / 2, 1.0) << line;
            EXPECT_LT(off_box(route->points.front(), *g.nodes.find(table)), 1.0) << line;
            // The end the set's lines share is the circle, not the supertype's row.
            EXPECT_LT(off_circle(route->points.back(), circle), 1.0) << line;
        }
    }
}

TEST(CategorySet, AUnionsStemEndsAtTheRowItsLinesShare)
{
    // A union's lines share their source, here a row: the stem runs from the circle to that row's
    // side of its table, and each line from the circle to a supertype.
    std::string source = R"dd(import "er" as er
model {
  owner = er:entity "Owner" { oid = er:attribute "id" }
  individual = er:entity "Person"
  company = er:entity "Company"
  union = er:category "owner"
  owner.oid -[er:subtype]-> individual in union
  owner.oid -[er:subtype]-> company in union
}
view schema {
  include *
  layout layered direction down
}
)dd";
    auto parsed = parse(source);
    ASSERT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
    const Geometry g = test::layout_with_libraries(parsed.model, "schema");
    const EdgeRoute* stem = g.stems.find("union");
    ASSERT_NE(stem, nullptr);
    ASSERT_GE(stem->points.size(), 2u);
    const Box& circle = *g.nodes.find("union");
    EXPECT_LT(off_circle(stem->points.front(), circle), 1.0);
    const Box& oid = *g.nodes.find("owner.oid");
    EXPECT_NEAR(stem->points.back().y, oid.y + oid.height / 2, 1.0);
    EXPECT_LT(off_box(stem->points.back(), *g.nodes.find("owner")), 1.0);
    for (const auto& [line, supertype] : { std::pair { "owner.oid->individual", "individual" },
             std::pair { "owner.oid->company", "company" } }) {
        const EdgeRoute* route = g.edges.find(line);
        ASSERT_NE(route, nullptr) << line;
        EXPECT_LT(off_circle(route->points.front(), circle), 1.0) << line;
        EXPECT_LT(off_box(route->points.back(), *g.nodes.find(supertype)), 1.0) << line;
    }
}

TEST(CategorySet, ItsStemEndsAtAPortItsLinesShare)
{
    std::string source = R"dd(kind specialization = group { shape category }
model {
  api = container "API" { http = port }
  a = system "A"
  b = system "B"
  set = specialization "s"
  a -> api.http in set
  b -> api.http in set
}
view schema {
  include *
  layout layered direction down
}
)dd";
    const Geometry g = laid_out(source);
    const EdgeRoute* stem = g.stems.find("set");
    ASSERT_NE(stem, nullptr);
    ASSERT_GE(stem->points.size(), 2u);
    const Box* port = g.nodes.find("api.http");
    ASSERT_NE(port, nullptr);
    EXPECT_LT(off_box(stem->points.back(), *port), 1.0);
}

TEST(CategorySet, ALineDrawnAsConnectorsReachesTheCircle)
{
    // The connector at the end the set's lines share stands beside the circle, which the stem joins
    // to the supertype, as the line drawn whole would reach it.
    std::string source = R"dd(kind specialization = group { shape category }
model {
  customer = system "Customer"
  individual = system "Person"
  company = system "Company"
  byKind = specialization "kind"
  individual -> customer in byKind
  company -> customer in byKind
}
view schema {
  include *
  layout layered direction down
  connector "A" company -> customer
}
)dd";
    const Geometry g = laid_out(source);
    ASSERT_NE(g.stems.find("byKind"), nullptr);
    const EdgeRoute* stub = g.edges.find(connector_id("company->customer", ConnectorEnd::Target));
    ASSERT_NE(stub, nullptr);
    ASSERT_GE(stub->points.size(), 2u);
    EXPECT_LT(off_circle(stub->points.back(), *g.nodes.find("byKind")), 1.0);
    EXPECT_GT(off_box(stub->points.back(), *g.nodes.find("customer")), 10.0);
}

TEST(CategorySet, ItsMarksFollowTheFactsItsKindDeclaresDefaultsIncluded)
{
    auto bundle = Json::parse(
        R"({"format":"diadraw-library","formatVersion":1,"name":"lib","version":"1.0.0",
    "license":"MIT","kinds":{"thing":{"base":"rect"},"spec":{"base":"category","facts":{
      "complete":{"type":"bool","default":true},
      "overlap":{"values":["disjoint","overlapping"],"default":"overlapping"}}}}})");
    ASSERT_TRUE(bundle);
    library::LibrarySet set({ { { "lib", "^1", "lib" }, std::make_shared<const Json>(*bundle) } });
    std::string source = R"dd(import "lib@^1"
kind specialization = group { shape category }
model {
  sup = lib:thing "Sup"
  a = lib:thing "A"
  b = lib:thing "B"
  byDefault = lib:spec "d1"
  a -> sup in byDefault
  b -> sup in byDefault
  stated = lib:spec "d2" complete false overlap disjoint
  a -> b in stated
  sup -> b in stated
  own = specialization "d3" complete true overlap overlapping
  sup -> a in own
  b -> a in own
}
view schema {
  include *
  layout layered direction down
}
)dd";
    auto parsed = parse(source);
    ASSERT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
    const std::string svg = test::render_with_art(parsed.model, "schema", set.renderer());
    auto double_stem = [&](const char* id) {
        return test::contains(test::item_svg(svg, "dd-category-stem", id), "stroke-width=\"5\"");
    };
    // The kind's defaults: overlapping and complete.
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "byDefault"), ">o</text>"));
    EXPECT_TRUE(double_stem("byDefault"));
    // Written facts win over them.
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "stated"), ">d</text>"));
    EXPECT_FALSE(double_stem("stated"));
    // A document's kind declares no facts: what it states draws nothing (the check warns).
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "own"), ">d</text>"));
    EXPECT_FALSE(double_stem("own"));
}

TEST(Sets, WarnForALineInTheSetItEndsOnAndASetWithChildren)
{
    std::string source = R"dd(kind specialization = group { shape category }
kind exclusive = group { shape arc }
model {
  a = system "A"
  b = system "B"
  c = system "C"
  set = specialization "s"
  a -> c in set
  b -> c in set
  a -> set in set
  boxed = specialization "boxed" { inner = system "Inner" }
  a -> b in boxed
  c -> b in boxed
  held = exclusive "held" { kept = system "Kept" }
  ported = specialization "ported" { p = port }
  a -> c in ported
  b -> c in ported
}
view schema {
  include *
  layout layered direction down
}
)dd";
    auto parsed = parse(source);
    ASSERT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
    const auto found
        = library::LibraryCheck(parsed.model, library::LibrarySet { }).unknown_references();
    auto said = [&](const std::string& at, std::string_view words) {
        return std::ranges::any_of(found, [&](const library::UnknownReference& u) {
            return u.element == at && u.message().find(words) != std::string::npos;
        });
    };
    EXPECT_TRUE(said("a->set", "a category set it is in"));
    EXPECT_TRUE(said("boxed", "drawn as their container"));
    EXPECT_TRUE(said("held", "drawn as their container"));
    EXPECT_FALSE(said("boxed", "drawn alone"));
    // A port is on its owner's edge: it makes no container.
    EXPECT_FALSE(said("ported", "drawn as their container"));
    // A set with children is a container in the layout too: no stem, and no circle drawn on it.
    const Geometry g = laid_out(source);
    EXPECT_EQ(g.stems.find("boxed"), nullptr);
    EXPECT_NE(g.stems.find("set"), nullptr);
    EXPECT_NE(g.stems.find("ported"), nullptr);
}

namespace {

    // Sets whose lines share a flowchart loop: one outside the loop, one inside it.
    const char* const kLoopSets = R"dd(import "flowchart" as fc
kind specialization = group { shape category }
model {
  a = process "A"
  b = process "B"
  each = fc:loop "For each" {
    step = process "Step"
    inner = specialization "inner"
    c = process "C"
    d = process "D"
  }
  outer = specialization "outer"
  a -> each in outer
  b -> each in outer
  each.c -> each in each.inner
  each.d -> each in each.inner
}
view chart {
  include *
  layout layered direction down
}
)dd";

} // namespace

TEST(CategorySet, OneWithChildrenWritesNoNameBesideItsBox)
{
    // It is drawn as their container, its name inside: the picture ends near its box and margin.
    std::string source = R"dd(kind specialization = group { shape category }
model {
  boxed = specialization "A rather long name for a set that holds an element" { inner = system "Inner" }
}
view schema {
  include *
}
)dd";
    auto parsed = parse(source);
    ASSERT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
    auto view = test::ok(resolve_view(parsed.model, "schema"));
    const Geometry g = test::ok(layout(view, create_measure()));
    double right = 0;
    for (const auto& id : g.nodes.keys()) {
        right = std::max(right, g.nodes.find(id)->x + g.nodes.find(id)->width);
    }
    const std::string svg = render_svg(view, g, { });
    const auto at = svg.find("viewBox=\"");
    ASSERT_NE(at, std::string::npos);
    double x = 0, y = 0, w = 0, h = 0;
    ASSERT_EQ(std::sscanf(svg.c_str() + at + 9, "%lf %lf %lf %lf", &x, &y, &w, &h), 4);
    // A little past the margin for the container's own drawing; the name beside it would add its
    // whole width, a few hundred px.
    EXPECT_LT(x + w, right + RenderOptions { }.padding + 40);
}

TEST(CategorySet, ItsStemTakesALoopsLimitAsAnyLineDoes)
{
    auto parsed = parse(kLoopSets);
    ASSERT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
    const LibraryArt art = test::builtin_art(parsed.model);
    const auto view = test::ok(resolve_view(parsed.model, "chart", kind_bases(art.kinds)));
    const LayoutGraph graph
        = to_layout_graph(view, create_measure(default_theme(), art.shapes, art.kinds));
    auto loop_end = [&](std::string_view set) -> std::optional<std::string> {
        for (const auto& e : graph.edges) {
            if (e.stem && e.id == "stem:" + std::string(set)) {
                return e.reversed ? e.source_port : e.target_port;
            }
        }
        ADD_FAILURE() << "no stem for " << set;
        return std::nullopt;
    };
    // A set outside the loop reaches it at its begin limit, as a line into the loop does.
    EXPECT_EQ(loop_end("outer"), std::string(kLoopBeginPort));
    // One inside the loop keeps its end, as a line between a loop and a step inside it does.
    EXPECT_EQ(loop_end("each.inner"), std::nullopt);
    // Drawn: the outer stem comes into the top of the loop's box.
    const Geometry g = test::layout_with_libraries(parsed.model, "chart");
    const EdgeRoute* stem = g.stems.find("outer");
    ASSERT_NE(stem, nullptr);
    ASSERT_GE(stem->points.size(), 2u);
    const Box& loop = *g.nodes.find("each");
    EXPECT_NEAR(stem->points.back().y, loop.y, 0.5);
    EXPECT_GT(stem->points.back().x, loop.x);
    EXPECT_LT(stem->points.back().x, loop.x + loop.width);
}

TEST(CategorySet, ItsStemTakesALoopsLimitBesideALineDrawnAsConnectors)
{
    // The connectors' nodes come last: the stems are worked out from the nodes there before them.
    std::string source = kLoopSets;
    source.replace(source.find("  a -> each"), 0, "  go = a -> b\n");
    source.replace(source.find("  layout layered"), 0, "  connector \"A\" go\n");
    auto parsed = parse(source);
    ASSERT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
    const LibraryArt art = test::builtin_art(parsed.model);
    const auto view = test::ok(resolve_view(parsed.model, "chart", kind_bases(art.kinds)));
    const LayoutGraph graph
        = to_layout_graph(view, create_measure(default_theme(), art.shapes, art.kinds));
    const auto stem = std::ranges::find(graph.edges, "stem:outer", &LayoutEdge::id);
    ASSERT_NE(stem, graph.edges.end());
    EXPECT_EQ(stem->reversed ? stem->source_port : stem->target_port, std::string(kLoopBeginPort));
    ASSERT_GE(graph.nodes.size(), 2u);
    EXPECT_TRUE(connector_of(graph.nodes.back().id));
    EXPECT_TRUE(connector_of(graph.nodes[graph.nodes.size() - 2].id));
}

// Here for the flowchart library, which layout_test.cpp does without.
TEST(FixedLayout, ALineFixedOnALoopsBoxLeavesItsLimitAndTheOtherEndKeepsIt)
{
    auto laid_out = [](const std::string& text) {
        const auto parsed = parse(text);
        EXPECT_TRUE(errors(parsed).empty()) << errors(parsed)[0];
        const LibraryArt art = test::builtin_art(parsed.model);
        const auto view = test::ok(resolve_view(parsed.model, "v", kind_bases(art.kinds)));
        return test::ok(layout(view, create_measure(default_theme(), art.shapes, art.kinds)));
    };
    auto points_of = [&](const std::string& line, const std::string& route,
                         const std::string& e_at = "600, 0") {
        const Geometry g = laid_out(R"(import "flowchart" as fc
model {
  s = process "S"
  l = fc:loop "Each" {
    x = process "X"
  }
  e = process "E"
  in = s -> l
  out = l -> e
}
style relationship { edgeStyle orthogonalEdgeStyle }
view v {
  include *
  layout fixed
  pin s at 0, 0 size 80, 40
  pin l at 200, 0 size 200, 300
  pin l.x at 60, 120 size 80, 40
  pin e at )"
            + e_at + " size 80, 40\n  " + route + "\n}\n");
        const EdgeRoute* found = g.edges.find(line);
        return found ? found->points : std::vector<Point> { };
    };
    // On the limits: out of the bottom, into the top.
    EXPECT_EQ(points_of("out", "").front().y, 300);
    EXPECT_EQ(points_of("in", "").back().y, 0);
    // Fixed at the other end, it is still on its limit, and goes round the loop to it.
    const Box loop { 200, 0, 200, 300 };
    const auto out = points_of("out", "route out to 0, 0.25");
    const auto in = points_of("in", "route in from 0.5, 1");
    ASSERT_GE(out.size(), 2u);
    ASSERT_GE(in.size(), 2u);
    EXPECT_EQ(out.front().y, 300);
    EXPECT_EQ(out.back(), (Point { 600, 10 }));
    EXPECT_EQ(in.front(), (Point { 40, 40 }));
    EXPECT_EQ(in.back().y, 0);
    for (const auto& points : { out, in }) {
        for (std::size_t i = 1; i < points.size(); ++i) {
            EXPECT_FALSE(loop.crossed_by(points[i - 1], points[i])) << i;
        }
    }
    // Also where the other box touches the loop and leaves no room for the line.
    const auto close = points_of("out", "route out to 0, 0.25", "400, 0");
    ASSERT_GE(close.size(), 2u);
    EXPECT_EQ(close.front().y, 300);
    EXPECT_EQ(close.back(), (Point { 400, 10 }));
    for (std::size_t i = 1; i < close.size(); ++i) {
        EXPECT_FALSE(loop.crossed_by(close[i - 1], close[i])) << i;
    }
    // Fixed on the loop's own box, it is there and no longer on the limit.
    EXPECT_EQ(points_of("out", "route out from 1, 0.25").front(), (Point { 400, 75 }));
    EXPECT_EQ(points_of("in", "route in to 0, 0.5").back(), (Point { 200, 150 }));
}

} // namespace sets_test
