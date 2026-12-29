// The er library: an entity is a table of its attributes (base shapes `table` and `row`), a line
// written to an attribute leaves the table from that row, an attribute's facts draw marks, and a
// relates line draws each end's multiplicity as a crow's foot and goes solid when identifying.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>

#include "diadraw/editor/editor.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/model/views.hpp"
#include "helpers.hpp"

namespace er_test {

using namespace dd;

namespace {

    Model parse_ok(std::string_view source) { return test::parse_clean(source).model; }

    const char* const kSource = R"dd(import "er"

model {
  customer = er:entity "Customer" {
    id    = er:attribute "id" classifier "uuid"
    email = er:attribute "email"
    name  = er:attribute "name" {
      first = er:attribute "first"
      last  = er:attribute "last"
    }
  }
  order = er:entity "Order" {
    id          = er:attribute "id"
    customer_id = er:attribute "customer_id"
  }
  line = er:entity "Order line"
  places = customer -[er:relates]-> order "places"
    source multiplicity "1"
    target multiplicity "0..*"
  contains = order -[er:relates]-> line "contains"
    source multiplicity "1"
    target multiplicity "3"
  fk = order.customer_id -[er:relates]-> customer.id
}

view main {
  include *
}
)dd";

    /// The model with `facts` stated on element or relationship `id`.
    Model with_facts(Model m, const std::string& id, Facts facts)
    {
        if (const Element* e = m.elements.find(id)) {
            Element copy = *e;
            copy.facts = std::move(facts);
            m.elements.set(id, std::move(copy));
        } else if (const Relationship* r = m.relationships.find(id)) {
            Relationship copy = *r;
            copy.facts = std::move(facts);
            m.relationships.set(id, std::move(copy));
        }
        return m;
    }

    Fact flag(std::string name) { return { std::move(name), { "true" }, FactValueKind::Word }; }

} // namespace

TEST(ErLibrary, ManifestIsValidAndBuiltIn)
{
    const auto* er = library::builtin_bundle("er");
    ASSERT_NE(er, nullptr);
    for (const auto& issue : library::validate_manifest(*er)) {
        EXPECT_FALSE(issue.error) << issue.message;
    }
    for (const char* kind :
        { "entity", "attribute", "relationship", "associative", "category", "arc" }) {
        EXPECT_TRUE(er->get("kinds")->get(kind)) << kind;
    }
    for (const char* kind : { "relates", "participates", "subtype" }) {
        EXPECT_TRUE(er->get("relationships")->get(kind)) << kind;
    }
}

TEST(ErLibrary, AnEntityIsATableOfItsAttributes)
{
    const Model m = parse_ok(kSource);
    const Geometry g = test::layout_with_libraries(m, "main");
    const Box& customer = *g.nodes.find("customer");
    // Header, then five rows (the composite's parts under it), one under the other.
    EXPECT_DOUBLE_EQ(customer.height, kTableHeader + 5 * kRowHeight + kTableFooter);
    const std::array<const char*, 5> rows { "customer.id", "customer.email", "customer.name",
        "customer.name.first", "customer.name.last" };
    for (std::size_t i = 0; i < 5; ++i) {
        const Box* row = g.nodes.find(rows[i]);
        ASSERT_NE(row, nullptr) << rows[i];
        EXPECT_DOUBLE_EQ(row->y, customer.y + kTableHeader + static_cast<double>(i) * kRowHeight)
            << rows[i];
        EXPECT_DOUBLE_EQ(row->height, kRowHeight);
        EXPECT_LE(row->x + row->width, customer.x + customer.width + 0.001);
    }
    // A composite's parts are set in from it.
    EXPECT_DOUBLE_EQ(
        g.nodes.find("customer.name.first")->x, g.nodes.find("customer.name")->x + kRowIndent);
    // An entity without attributes is a plain box.
    EXPECT_DOUBLE_EQ(g.nodes.find("line")->height, 52);
}

TEST(ErLibrary, ALineWrittenToAnAttributeLeavesFromItsRow)
{
    const Model m = parse_ok(kSource);
    const Geometry g = test::layout_with_libraries(m, "main");
    const EdgeRoute& fk = *g.edges.find("fk");
    const Box& from = *g.nodes.find("order.customer_id");
    const Box& to = *g.nodes.find("customer.id");
    const Box& order = *g.nodes.find("order");
    const Box& customer = *g.nodes.find("customer");
    ASSERT_GE(fk.points.size(), 4u);
    // It starts on a side of the Order table, level with the row, and goes straight out.
    EXPECT_DOUBLE_EQ(fk.points.front().y, from.y + from.height / 2);
    EXPECT_TRUE(fk.points.front().x == order.x || fk.points.front().x == order.x + order.width);
    EXPECT_DOUBLE_EQ(fk.points[1].y, fk.points.front().y);
    EXPECT_DOUBLE_EQ(std::abs(fk.points[1].x - fk.points.front().x), kRowStub);
    // And ends on a side of the Customer table, level with its row.
    EXPECT_DOUBLE_EQ(fk.points.back().y, to.y + to.height / 2);
    EXPECT_TRUE(
        fk.points.back().x == customer.x || fk.points.back().x == customer.x + customer.width);
    // Row to row, it is square.
    for (std::size_t i = 1; i < fk.points.size(); ++i) {
        EXPECT_TRUE(fk.points[i].x == fk.points[i - 1].x || fk.points[i].y == fk.points[i - 1].y)
            << i;
    }
}

TEST(ErLibrary, RowsAreLaidOutInAFixedViewToo)
{
    std::string source = kSource;
    source.replace(source.find("include *"), 9,
        "include *\n  layout fixed\n  pin customer at 40, 40\n  pin order at 400, 40");
    const Geometry g = test::layout_with_libraries(parse_ok(source.c_str()), "main");
    const Box& customer = *g.nodes.find("customer");
    EXPECT_DOUBLE_EQ(customer.height, kTableHeader + 5 * kRowHeight + kTableFooter);
    EXPECT_DOUBLE_EQ(g.nodes.find("customer.id")->y, customer.y + kTableHeader);
}

TEST(ErLibrary, MultiplicitiesDrawCrowsFeet)
{
    const std::string svg = test::render_with_libraries(parse_ok(kSource), "main");
    const std::string places = test::item_svg(svg, "dd-edge", "places");
    EXPECT_TRUE(test::contains(places, "ERmandOne")) << places;
    EXPECT_TRUE(test::contains(places, "ERzeroToMany")) << places;
    // Drawn as a mark, a multiplicity is not written as text too.
    EXPECT_FALSE(test::contains(places, ">0..*<")) << places;
    // One a crow's foot does not draw stays text.
    const std::string contains = test::item_svg(svg, "dd-edge", "contains");
    EXPECT_TRUE(test::contains(contains, ">3<")) << contains;
    EXPECT_TRUE(test::contains(contains, "ERmandOne")) << contains;
}

TEST(ErLibrary, ALineIsDashedUnlessIdentifying)
{
    Model m = parse_ok(kSource);
    std::string svg = test::render_with_libraries(m, "main");
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-edge", "contains"), "stroke-dasharray"));
    m = with_facts(std::move(m), "contains", { flag("identifying") });
    svg = test::render_with_libraries(m, "main");
    EXPECT_FALSE(test::contains(test::item_svg(svg, "dd-edge", "contains"), "stroke-dasharray"));
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-edge", "places"), "stroke-dasharray"));
    // `identifying false` is as good as not writing it.
    m = with_facts(
        std::move(m), "contains", { { "identifying", { "false" }, FactValueKind::Word } });
    svg = test::render_with_libraries(m, "main");
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-edge", "contains"), "stroke-dasharray"));
}

TEST(ErLibrary, KeysAreMarkedAndUnderlined)
{
    Model m = parse_ok(kSource);
    m = with_facts(std::move(m), "customer.id", { flag("key") });
    m = with_facts(std::move(m), "order.customer_id", { flag("foreign") });
    m = with_facts(
        std::move(m), "customer.email", { { "alternate", { "AK1" }, FactValueKind::Text } });
    const std::string svg = test::render_with_libraries(m, "main");
    const std::string id = test::item_svg(svg, "dd-node", "customer.id");
    EXPECT_TRUE(test::contains(id, ">PK<")) << id;
    EXPECT_TRUE(test::contains(id, "text-decoration=\"underline\"")) << id;
    EXPECT_TRUE(test::contains(id, ">uuid<")) << id;
    const std::string fk = test::item_svg(svg, "dd-node", "order.customer_id");
    EXPECT_TRUE(test::contains(fk, ">FK<")) << fk;
    EXPECT_FALSE(test::contains(fk, "underline")) << fk;
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "customer.email"), ">AK1<"));
    // A table draws its name in its header.
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "customer"), ">Customer<"));
}

TEST(ErLibrary, ParticipatesCountsTheRelationshipAtItsTarget)
{
    // The draw.io import reads Chen's pair and double line at er:participates' target, the
    // relationship's end (drawio_er::read_page); the export writes them where the library says.
    const auto set
        = library::resolve_uses({ { "er", "^1", "er" } }, { library::builtin_source() }).set;
    const auto participates = set.line_notation("er:participates");
    ASSERT_TRUE(participates);
    EXPECT_EQ(participates->participation_end, LineEnd::Target);
    const auto relates = set.line_notation("er:relates");
    ASSERT_TRUE(relates);
    EXPECT_EQ(relates->participation_end, LineEnd::None);
}

TEST(ErLibrary, AnyLineKindMayNameItsParticipationEnd)
{
    // A kind of another library, with no crow's feet, at its source.
    auto bundle = Json::parse(
        R"({"format":"diadraw-library","formatVersion":1,"name":"lib","version":"1.0.0",
    "license":"MIT","relationships":{"takes":{"participationEnd":"source"},"plain":{}}})");
    ASSERT_TRUE(bundle);
    const library::LibrarySet set(
        { { { "lib", "^1", "lib" }, std::make_shared<const Json>(*bundle) } });
    const auto takes = set.line_notation("lib:takes");
    ASSERT_TRUE(takes);
    EXPECT_EQ(takes->participation_end, LineEnd::Source);
    EXPECT_TRUE(takes->end_arrows.empty());
    EXPECT_FALSE(set.line_notation("lib:plain"));
}

TEST(ErLibrary, ManifestChecksMarksAndEndArrows)
{
    auto issues_at = [](const char* manifest, bool errors) {
        std::vector<std::string> out;
        for (const auto& i : library::validate_manifest(test::ok(Json::parse(manifest)))) {
            if (i.error == errors && i.path) {
                out.push_back(*i.path);
            }
        }
        return out;
    };
    const char* const kBad = R"({"name": "x", "version": "1.0.0", "license": "MIT",
    "kinds": {"a": {"base": "row", "marks": {"key": "PK", "foreign": {"underline": true}}},
              "b": {"base": "rect", "marks": {"key": {"text": "PK"}}}},
    "relationships": {"r": {"endArrows": {"1": 1}, "factStyles": {"f": "solid"}, "participationEnd": "middle"}}})";
    EXPECT_EQ(issues_at(kBad, true),
        (std::vector<std::string> { "kinds.a.marks.key", "relationships.r.endArrows.1",
            "relationships.r.participationEnd", "relationships.r.factStyles.f" }));
    // An unknown key in a mark, and marks on a kind that is not a row, are warnings.
    const auto warnings = issues_at(kBad, false);
    EXPECT_NE(std::find(warnings.begin(), warnings.end(), "kinds.a.marks.foreign.underline"),
        warnings.end());
    EXPECT_NE(std::find(warnings.begin(), warnings.end(), "kinds.b.marks"), warnings.end());
    // A kind that declares its facts: its marks and fact looks must name them; a fact look is
    // element style keys.
    const char* const kFacts = R"({"name": "x", "version": "1.0.0", "license": "MIT",
    "kinds": {"c": {"base": "row", "facts": {"key": {"type": "bool"}},
                    "marks": {"other": {"text": "X"}},
                    "factStyles": {"nope": {"fill": "#ffffff"}, "key": {"bogus": "1", "fontStyle": 4}}}}})";
    EXPECT_EQ(
        issues_at(kFacts, true), (std::vector<std::string> { "kinds.c.factStyles.key.fontStyle" }));
    const auto fact_warnings = issues_at(kFacts, false);
    for (const char* at :
        { "kinds.c.marks.other", "kinds.c.factStyles.nope", "kinds.c.factStyles.key.bogus" }) {
        EXPECT_NE(std::find(fact_warnings.begin(), fact_warnings.end(), at), fact_warnings.end())
            << at;
    }
}

namespace {

    /// Whether a square route runs through the inside of `b` (along its sides is fine).
    bool crosses(const EdgeRoute& route, const Box& b)
    {
        for (std::size_t i = 1; i < route.points.size(); ++i) {
            const Point p = route.points[i - 1], q = route.points[i];
            const double x0 = std::min(p.x, q.x), x1 = std::max(p.x, q.x), y0 = std::min(p.y, q.y),
                         y1 = std::max(p.y, q.y);
            if (x0 < b.x + b.width - 0.5 && x1 > b.x + 0.5 && y0 < b.y + b.height - 0.5
                && y1 > b.y + 0.5) {
                return true;
            }
        }
        return false;
    }

    bool square(const EdgeRoute& route)
    {
        for (std::size_t i = 1; i < route.points.size(); ++i) {
            if (std::abs(route.points[i].x - route.points[i - 1].x) > 1e-6
                && std::abs(route.points[i].y - route.points[i - 1].y) > 1e-6) {
                return false;
            }
        }
        return true;
    }

} // namespace

TEST(ErLibrary, ALineFromARowGoesAroundItsTable)
{
    // Stacked one above the other by the layered layout, a key to the table below leaves from the
    // row's side and goes round, never through the table.
    const Model m = parse_ok(R"(import "er"
model {
  a = er:entity "A" {
    id = er:attribute "id"
    b_id = er:attribute "b_id"
    c = er:attribute "c"
    d = er:attribute "d"
  }
  b = er:entity "B" {
    id = er:attribute "id"
  }
  fk = a.b_id -[er:relates]-> b "belongs to"
  emp = er:entity "Employee" {
    id = er:attribute "id"
    manager_id = er:attribute "manager_id"
  }
  boss = emp.manager_id -[er:relates]-> emp.id
}
view main { include * }
)");
    const Geometry g = test::layout_with_libraries(m, "main");
    const Box& a = *g.nodes.find("a");
    const EdgeRoute& fk = *g.edges.find("fk");
    EXPECT_FALSE(crosses(fk, a));
    EXPECT_FALSE(crosses(fk, *g.nodes.find("b")));
    EXPECT_TRUE(square(fk));
    const Box& row = *g.nodes.find("a.b_id");
    EXPECT_DOUBLE_EQ(fk.points.front().y, row.y + row.height / 2);
    // Its label goes with it.
    ASSERT_TRUE(fk.label);
    const Box& l = *fk.label;
    EXPECT_FALSE(l.overlaps(a));
    // A key to its own table is a bracket beside it, from one row to the other.
    const Box& emp = *g.nodes.find("emp");
    const EdgeRoute& boss = *g.edges.find("boss");
    ASSERT_EQ(boss.points.size(), 4u);
    EXPECT_TRUE(square(boss));
    EXPECT_FALSE(crosses(boss, emp));
    EXPECT_DOUBLE_EQ(boss.points.front().y, g.nodes.find("emp.manager_id")->y + kRowHeight / 2);
    EXPECT_DOUBLE_EQ(boss.points.back().y, g.nodes.find("emp.id")->y + kRowHeight / 2);
    EXPECT_DOUBLE_EQ(boss.points[1].x, emp.x + emp.width + kRowStub);
}

TEST(ErLibrary, AStyleBlockOutranksTheCrowsFoot)
{
    std::string source = kSource;
    source += "style relationship er:relates { endArrow open }\n";
    const std::string svg = test::render_with_libraries(parse_ok(source), "main");
    const std::string places = test::item_svg(svg, "dd-edge", "places");
    EXPECT_FALSE(test::contains(places, "ERzeroToMany")) << places;
    // The crow's foot is not drawn, so the multiplicity is written.
    EXPECT_TRUE(test::contains(places, ">0..*<")) << places;
}

TEST(ErLibrary, AnEndsOwnSymbolKeepsItsMultiplicityText)
{
    std::string source = kSource;
    const std::string end = "target multiplicity \"0..*\"";
    source.replace(source.find(end), end.size(), end + " composite");
    const std::string places = test::item_svg(
        test::render_with_libraries(parse_ok(source), "main"), "dd-edge", "places");
    EXPECT_FALSE(test::contains(places, "ERzeroToMany")) << places;
    EXPECT_TRUE(test::contains(places, ">0..*<")) << places;
}

TEST(ErLibrary, ATableWithAnotherChildIsABoundary)
{
    const Model m = parse_ok(R"(import "er"
model {
  a = er:entity "A" {
    id = er:attribute "id"
    remark = process "not a row"
  }
}
view main { include * }
)");
    const Geometry g = test::layout_with_libraries(m, "main");
    // Laid out as any container: the note is a node of its own, the attribute too.
    const Box& note = *g.nodes.find("a.remark");
    EXPECT_GT(note.height, kRowHeight);
    const std::string svg = test::render_with_libraries(m, "main");
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "a"), "stroke-dasharray"))
        << test::item_svg(svg, "dd-node", "a");
}

TEST(ErLibrary, ATablePlacesItsRows)
{
    std::string source = kSource;
    source.replace(source.find("include *"), 9,
        "include *\n  layout fixed\n  pin customer at 40, 40\n  pin order at 400, 40\n  pin "
        "customer.id at 0, 0\n"
        "  size customer 100, 40");
    const Model m = parse_ok(source);
    const Geometry g = test::layout_with_libraries(m, "main");
    // A pin on a row is reported as ignored, and a size too small for the rows is not kept.
    ASSERT_EQ(g.ignored_hints.size(), 1u);
    EXPECT_TRUE(std::holds_alternative<PinAtHint>(g.ignored_hints.front()));
    EXPECT_DOUBLE_EQ(
        g.nodes.find("customer")->height, kTableHeader + 5 * kRowHeight + kTableFooter);
    // Dragging a row or sizing it on the canvas changes nothing.
    editor::Session session(source, [](const Model& model) { return test::builtin_art(model); });
    ASSERT_TRUE(session.render("main"));
    auto moved = session.move("main", { "customer.email" }, { 30, 30 });
    ASSERT_TRUE(moved);
    EXPECT_FALSE(*moved);
    auto resized = session.resize("main", "customer.email", { 0, 0, 300, 60 });
    ASSERT_TRUE(resized);
    EXPECT_FALSE(*resized);
    auto hint = session.drop_hint("main", "customer.email", { 500, 500, 80, 22 }, false);
    ASSERT_TRUE(hint);
    EXPECT_FALSE(*hint);
    // An attribute outside a table is a box of its own, which the canvas moves.
    std::string loose = source;
    loose.replace(loose.find("  line = er:entity"), 0, "  lone = er:attribute \"lone\"\n");
    editor::Session other(loose, [](const Model& model) { return test::builtin_art(model); });
    ASSERT_TRUE(other.render("main"));
    auto lone = other.move("main", { "lone" }, { 30, 30 });
    ASSERT_TRUE(lone);
    EXPECT_TRUE(*lone);
}

TEST(ErLibrary, AnEntityHasNoCompartments)
{
    // An entity's attributes are elements inside it: the er kinds declare no compartments, so a
    // compartment line on one, or on a kind declared on one, is the compartment check's error.
    const auto r = dsl::parse(R"dd(import "er"
kind entity = er:entity { }
model {
  a = er:entity "A" attribute "id: int"
  b = entity "B" method "save()"
}
)dd");
    const auto errors = test::errors(r);
    ASSERT_EQ(errors.size(), 2U);
    const std::string tail = " is drawn as a table, which takes no compartment lines: its rows are "
                             "elements inside it; ";
    EXPECT_EQ(errors[0], "\"er:entity\"" + tail + "\"attribute\" cannot be one");
    EXPECT_EQ(errors[1], "\"entity\"" + tail + "\"method\" cannot be one");
}

TEST(ErLibrary, ATableOrRowKindOfYourOwnTakesNoCompartmentLines)
{
    // Drawn as a table or a row by a declared kind's `shape`, with a compartment it declares: the
    // kind is warned about, and every line in it is an error, rows or not.
    const auto r = dsl::parse(R"dd(import "er"
kind tb = container { shape table compartment c }
kind rw = component { shape row compartment d }
model {
  t = tb "T" c "x" {
    r = rw "R" d "y"
  }
  u = tb "U" c "alone"
}
)dd");
    EXPECT_EQ(test::warnings(r),
        (std::vector<std::string> {
            "A kind drawn as a table takes no compartment lines: its rows are elements inside it",
            "A kind drawn as a row takes no compartment lines: the rows set in under it are "
            "elements inside it" }));
    const auto errors = test::errors(r);
    ASSERT_EQ(errors.size(), 3U);
    const std::string table = "\"tb\" is drawn as a table, which takes no compartment lines: its "
                              "rows are elements inside it; ";
    EXPECT_EQ(errors[0], table + "\"c\" cannot be one");
    EXPECT_EQ(errors[1],
        "\"rw\" is drawn as a row, which takes no compartment lines: the rows set in under it are "
        "elements inside it; \"d\" cannot be one");
    EXPECT_EQ(errors[2], table + "\"c\" cannot be one"); // with no rows too
}

TEST(ErLibrary, ATableKindsCompartmentNamedLikeAClauseIsStillRefused)
{
    // A compartment the kind declares is refused on a table even when its name reads as a clause.
    const auto r = dsl::parse(R"dd(kind note2 = process { compartment tags }
kind tb = note2 { shape table }
kind rw = component { shape row }
model {
  t = tb "T" tags "lost line" {
    r = rw "R"
  }
}
)dd");
    const auto errors = test::errors(r);
    ASSERT_EQ(errors.size(), 1U);
    EXPECT_EQ(errors[0],
        "\"tb\" is drawn as a table, which takes no compartment lines: its rows are elements "
        "inside "
        "it; \"tags\" cannot be one");
}

TEST(ErLibrary, TheInspectorRefusesACompartmentLineOnAnEntity)
{
    const std::string source = std::string(kSource);
    const auto parsed = dsl::parse(source);
    Element edited = *parsed.model.elements.find("customer");
    edited.compartments.push_back({ "attribute", { "id: int" } });
    const auto problems = editor::element_problems(
        source, parsed, edited, "customer", test::builtin_art(parsed.model).kinds);
    ASSERT_EQ(problems.size(), 1U);
    EXPECT_EQ(problems[0].message,
        "\"er:entity\" is drawn as a table, which takes no compartment lines: its rows are "
        "elements inside it; \"attribute\" cannot be one");
}

TEST(ErLibrary, APortOnAnAttributeMakesTheEntityBoxes)
{
    // A row is one line of its table, with no edge of its own for a port: the entity is drawn as
    // an ordinary container instead, and the port and its line are drawn.
    std::string source = kSource;
    source.replace(source.find("    email = er:attribute"), 0,
        "    key = er:attribute \"key\" {\n      api = port \"API\"\n    }\n");
    source.replace(source.find("  fk = "), 0, "  probe = line -> customer.key.api\n");
    const Model m = parse_ok(source);
    const Geometry g = test::layout_with_libraries(m, "main");
    EXPECT_FALSE(g.row_tables.count("customer.key"));
    EXPECT_FALSE(g.row_tables.count("customer.id")); // the whole entity, not only that row
    EXPECT_NE(g.nodes.find("customer.key.api"), nullptr);
    EXPECT_NE(g.edges.find("probe"), nullptr);
}

TEST(ErLibrary, AFixedViewsConnectorLeavesFromTheRowsSide)
{
    std::string source = kSource;
    source.replace(source.find("include *"), 9,
        "include *\n  layout fixed\n  pin customer at 40, 40\n  pin order at 400, 40\n  connector "
        "\"A\" fk");
    const Model m = parse_ok(source);
    const Geometry g = test::layout_with_libraries(m, "main");
    const Box& row = *g.nodes.find("customer.id");
    const Box& table = *g.nodes.find("customer");
    const EdgeRoute* stub = g.edges.find(connector_id("fk", ConnectorEnd::Target));
    ASSERT_NE(stub, nullptr);
    ASSERT_EQ(stub->points.size(), 2U);
    // It ends on the table's side at the row's middle, outside the table.
    EXPECT_NEAR(stub->points.back().y, row.y + row.height / 2, 0.001);
    const double x = stub->points.back().x;
    EXPECT_TRUE(std::abs(x - table.x) < 0.001 || std::abs(x - (table.x + table.width)) < 0.001)
        << x;
    EXPECT_NEAR(stub->points.front().y, stub->points.back().y, 0.001);
}

TEST(ErLibrary, CheckRefusesALineOnATableKindOfALibraryOnDisk)
{
    // Lowering does not check a library on disk's tables; `diadraw check`
    // (LibraryCheck::unknown_references) refuses the line.
    const char* const bundle
        = R"({"format":"diadraw-library","formatVersion":1,"name":"disk","version":"1.0.0",
    "license":"MIT","kinds":{"tab":{"base":"table","compartments":["notes"]},"col":{"base":"row"}}})";
    auto resolved = library::resolve_uses({ { "disk", "^1", "disk" } },
        { library::memory_source(
            { std::make_shared<const Json>(*library::parse_bundle(bundle)) }) });
    ASSERT_TRUE(resolved.unresolved.empty());
    // Parsed as hosts parse it, with the library: `notes "x"` is then a compartment's line.
    const auto options
        = library::parse_options(std::make_shared<const library::LibrarySet>(resolved.set));
    ASSERT_TRUE(options);
    const auto r = dsl::parse(R"dd(import "disk@^1"
model {
  t = disk:tab "T" notes "x" {
    c = disk:col "C"
  }
}
)dd",
        *options);
    ASSERT_TRUE(test::errors(r).empty()) << test::errors(r)[0];
    std::vector<library::UnknownReference> refused;
    for (auto& u : library::LibraryCheck(r.model, resolved.set).unknown_references()) {
        if (u.error) {
            refused.push_back(std::move(u));
        }
    }
    ASSERT_EQ(refused.size(), 1U);
    EXPECT_EQ(refused[0].note,
        "\"disk:tab\" is drawn as a table, which takes no compartment lines: its rows are "
        "elements inside it; \"notes\" cannot be one");
}

TEST(ErLibrary, AManifestTableKindWithCompartmentsIsWarnedAbout)
{
    auto manifest
        = Json::parse(R"({"name":"t","version":"1.0.0","license":"MIT","source":{"type":"original"},
    "kinds":{"ent":{"base":"table","compartments":["notes"]}}})");
    bool warned = false;
    for (const auto& issue : library::validate_manifest(test::ok(std::move(manifest)))) {
        if (!issue.error
            && issue.message
                == "A kind drawn as a table takes no compartment lines: its rows are elements "
                   "inside it") {
            warned = true;
        }
    }
    EXPECT_TRUE(warned);
    // On a row too, and quiet without compartments.
    auto warnings = [](std::string_view kinds) {
        std::vector<std::string> out;
        for (const auto& issue :
            library::validate_manifest(test::ok(Json::parse(
                R"({"name":"t","version":"1.0.0","license":"MIT","source":{"type":"original"},"kinds":)"
                + std::string(kinds) + "}")))) {
            if (!issue.error && issue.message.find("compartment") != std::string::npos) {
                out.push_back(issue.message);
            }
        }
        return out;
    };
    EXPECT_EQ(warnings(R"({"col":{"base":"row","compartments":["note"]}})"),
        (std::vector<std::string> { "A kind drawn as a row takes no compartment lines: the rows "
                                    "set in under it are elements inside it" }));
    EXPECT_TRUE(warnings(R"({"ent":{"base":"table"}})").empty());
}

TEST(ErLibrary, AKindOnATableOrARowDeclaresNoCompartments)
{
    const auto r = dsl::parse(R"dd(import "er"
kind col = er:attribute { compartment note }
kind ent = er:entity { compartment notes }
model { }
)dd");
    EXPECT_EQ(test::warnings(r),
        (std::vector<std::string> { "A kind drawn as a row takes no compartment lines: the rows "
                                    "set in under it are elements inside it",
            "A kind drawn as a table takes no compartment lines: its rows are elements inside "
            "it" }));
}

TEST(ErLibrary, ALineToARowDrawnAsConnectorsIsDrawn)
{
    std::string source = kSource;
    source.replace(source.find("  include *\n"), 0, "  connector \"A\" fk\n");
    const Model m = parse_ok(source);
    const Geometry g = test::layout_with_libraries(m, "main");
    // Each end's connector stands by its table, and its stub leaves from the row's side.
    const EdgeRoute* stub = g.edges.find(connector_id("fk", ConnectorEnd::Source));
    ASSERT_NE(stub, nullptr);
    const Box& row = *g.nodes.find("order.customer_id");
    EXPECT_NEAR(stub->points.front().y, row.y + row.height / 2, 0.001);
    EXPECT_NE(g.edges.find(connector_id("fk", ConnectorEnd::Target)), nullptr);
    EXPECT_TRUE(
        test::contains(test::render_with_libraries(m, "main"), "dd-connector\" data-id=\"fk\""));
}

TEST(ErLibrary, APortOnAnEntityKeepsItATable)
{
    std::string source = kSource;
    source.replace(source.find("    id    = er:attribute"), 0, "    api = port \"API\"\n");
    const Model m = parse_ok(source);
    const Geometry g = test::layout_with_libraries(m, "main");
    EXPECT_EQ(g.row_tables.size(), 7U);
    EXPECT_FALSE(g.row_tables.count("customer.api"));
    const Box& customer = *g.nodes.find("customer");
    EXPECT_DOUBLE_EQ(customer.height, kTableHeader + 5 * kRowHeight + kTableFooter);
    ASSERT_NE(g.nodes.find("customer.api"), nullptr);
}

TEST(ErLibrary, DrawioExportDrawsTheCrowsFeet)
{
    auto exported = [](const std::string& source) {
        const Model m = parse_ok(source);
        const Geometry g = test::layout_with_libraries(m, "main");
        return io::export_drawio(
            m, { io::DrawioPage { "main", g.nodes, g.edges } }, test::builtin_art(m));
    };
    std::string drawio = exported(kSource);
    EXPECT_TRUE(test::contains(drawio, "endArrow=ERzeroToMany;")) << drawio;
    EXPECT_TRUE(test::contains(drawio, "startArrow=ERmandOne;")) << drawio;
    // Drawn as a crow's foot, a multiplicity is no label too; one the feet do not draw is.
    EXPECT_FALSE(test::contains(drawio, "places-target-multiplicity")) << drawio;
    EXPECT_TRUE(test::contains(drawio, "contains-target-multiplicity")) << drawio;
    // A style block's arrowhead, or the end's own symbol, brings the label back.
    drawio = exported(std::string(kSource) + "style relationship er:relates { endArrow open }\n");
    EXPECT_TRUE(test::contains(drawio, "places-target-multiplicity")) << drawio;
    std::string composite = kSource;
    const std::string end = "target multiplicity \"0..*\"";
    composite.replace(composite.find(end), end.size(), end + " composite");
    drawio = exported(composite);
    EXPECT_TRUE(test::contains(drawio, "places-target-multiplicity")) << drawio;
}

TEST(ErLibrary, LinesBetweenTwoTablesKeepApart)
{
    const Model m = parse_ok(R"(import "er"
model {
  a = er:entity "A" {
    id = er:attribute "id"
    x = er:attribute "x"
  }
  b = er:entity "B" {
    p = er:attribute "p"
    s = er:attribute "s"
  }
  f1 = a.x -[er:relates]-> b.p
  f2 = a.id -[er:relates]-> b.s
}
view main { include * }
)");
    const Geometry g = test::layout_with_libraries(m, "main");
    const EdgeRoute& f1 = *g.edges.find("f1");
    const EdgeRoute& f2 = *g.edges.find("f2");
    ASSERT_EQ(f1.points.size(), 4u);
    ASSERT_EQ(f2.points.size(), 4u);
    EXPECT_NE(f1.points[1].x, f2.points[1].x);
}

TEST(ErLibrary, APinnedSizeDoesNotShrinkATable)
{
    std::string source = kSource;
    source.replace(source.find("include *"), 9,
        "include *\n  layout fixed\n  pin customer at 40, 40 size 50, 20\n  pin order at 400, 40\n"
        "  route fk via 300, 300");
    const Geometry g = test::layout_with_libraries(parse_ok(source), "main");
    const Box& customer = *g.nodes.find("customer");
    EXPECT_DOUBLE_EQ(customer.height, kTableHeader + 5 * kRowHeight + kTableFooter);
    EXPECT_GE(customer.width, g.nodes.find("customer.name.first")->width + kRowIndent);
    // A route for a line from a row is reported: the line is drawn from the row's side.
    ASSERT_EQ(g.ignored_hints.size(), 1u);
    EXPECT_TRUE(std::holds_alternative<RouteHint>(g.ignored_hints.front()));
}

TEST(ErLibrary, RowsInACycleEndTheWalk)
{
    // A model read from JSON may have parents in a cycle; finding the rows still ends.
    Element r1, r2;
    r1.id = "r1";
    r1.kind = "process";
    r1.shape = "row";
    r1.parent = "r2";
    r2.id = "r2";
    r2.kind = "process";
    r2.shape = "row";
    r2.parent = "r1";
    EXPECT_TRUE(table_rows({ r1, r2 }, { }, Measure { }).empty());
}

TEST(ErLibrary, ACompositeWithAnotherChildIsNoTable)
{
    const Model m = parse_ok(R"(import "er"
model {
  a = er:entity "A" {
    id = er:attribute "id"
    name = er:attribute "name" {
      remark = process "not a row"
    }
  }
}
view main { include * }
)");
    const Geometry g = test::layout_with_libraries(m, "main");
    // The note reaches up through its row: the entity holds rows only no longer.
    EXPECT_TRUE(g.row_tables.empty());
}

TEST(ErLibrary, TheCanvasTakesNoTurnOrBendsFromARow)
{
    std::string source = kSource;
    source.replace(source.find("include *"), 9,
        "include *\n  layout fixed\n  pin customer at 40, 40\n  pin order at 400, 40");
    editor::Session session(source, [](const Model& model) { return test::builtin_art(model); });
    ASSERT_TRUE(session.render("main"));
    auto turned = session.rotate("main", "customer.id", 30);
    ASSERT_TRUE(turned);
    EXPECT_FALSE(*turned);
    auto bent = session.reroute("main", "fk", { { 300, 300 } });
    ASSERT_TRUE(bent);
    EXPECT_FALSE(*bent);
    // A line between tables takes them.
    auto other = session.reroute("main", "places", { { 300, 300 } });
    ASSERT_TRUE(other);
    EXPECT_TRUE(*other);
}

TEST(ErLibrary, ALineMeetsATableGrownToItsRows)
{
    std::string source = kSource;
    source.replace(source.find("include *"), 9,
        "include *\n  layout fixed\n  pin customer at 40, 40 size 50, 20\n  pin order at 400, 40\n "
        " pin line at 400, 300");
    const Geometry g = test::layout_with_libraries(parse_ok(source), "main");
    const Box& customer = *g.nodes.find("customer");
    const EdgeRoute& places = *g.edges.find("places");
    // The line ends on the grown table's outline, not inside it.
    const Point end = places.points.front();
    const bool on_side = std::abs(end.x - customer.x) < 0.5
        || std::abs(end.x - customer.x - customer.width) < 0.5 || std::abs(end.y - customer.y) < 0.5
        || std::abs(end.y - customer.y - customer.height) < 0.5;
    EXPECT_TRUE(on_side) << end.x << "," << end.y;
}

TEST(ErLibrary, FactsAreWrittenAsClauses)
{
    // The er kinds' facts written in the text: a bool, a text read where a compartment's line could
    // be (the kind declares no compartment of that name), and a line's fact before its ends.
    const char* const kFacts = R"dd(import "er"

model {
  customer = er:entity "Customer" {
    id    = er:attribute "id" classifier "uuid" key true
    email = er:attribute "email" alternate "AK1"
  }
  order = er:entity "Order" {
    customer_id = er:attribute "customer_id" foreign true
  }
  places = customer -[er:relates]-> order "places" identifying true
    source multiplicity "1"
    target multiplicity "0..*"
}

view main {
  include *
}
)dd";
    const Model m = parse_ok(kFacts);
    EXPECT_EQ(m.elements.find("customer.id")->facts,
        (Facts { { "key", { "true" }, FactValueKind::Word } }));
    EXPECT_EQ(m.elements.find("customer.email")->facts,
        (Facts { { "alternate", { "AK1" }, FactValueKind::Text } }));
    EXPECT_TRUE(m.elements.find("customer.email")->compartments.empty());
    EXPECT_EQ(m.relationships.find("places")->facts,
        (Facts { { "identifying", { "true" }, FactValueKind::Word } }));
    const std::string svg = test::render_with_libraries(m, "main");
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "customer.id"), ">PK<"));
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "customer.email"), ">AK1<"));
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "order.customer_id"), ">FK<"));
    EXPECT_FALSE(test::contains(test::item_svg(svg, "dd-edge", "places"), "stroke-dasharray"));
    // `name "text"` on a kind that declares facts and no such compartment is a fact: one the kind
    // does not declare is named with the kind's facts, and a misspelt one with the fact it is close
    // to.
    const auto first_message = [](const char* clause) {
        const auto parsed = dsl::parse(
            std::string(
                "import \"er\"\nmodel {\n  e = er:entity \"E\" {\n    a = er:attribute \"a\" ")
            + clause + "\n  }\n  f = er:entity\n  e -> f\n}\n");
        return parsed.diagnostics.empty() ? std::string() : parsed.diagnostics.front().message;
    };
    const std::string note = first_message("note \"x\"");
    EXPECT_TRUE(test::contains(note, "has no fact \"note\"")) << note;
    EXPECT_TRUE(test::contains(note, "alternate")) << note;
    const std::string misspelt = first_message("alternat \"AK1\"");
    EXPECT_TRUE(test::contains(misspelt, "did you mean alternate?")) << misspelt;
    const auto line = dsl::parse("import \"er\"\nmodel {\n  e = er:entity\n  f = er:entity\n  e "
                                 "-[er:relates]-> f identifyng \"x\"\n}\n");
    ASSERT_FALSE(line.diagnostics.empty());
    EXPECT_TRUE(test::contains(line.diagnostics.front().message, "did you mean identifying?"))
        << line.diagnostics.front().message;
}

TEST(ErLibrary, AFactGoesBeforeInAndBeforeALinesEnds)
{
    // `in` takes the rest of its line's names, and an end's clause its line's end facts: a fact
    // written after either says where it goes.
    const auto parsed = dsl::parse(R"dd(import "er"
model {
  g = container
  e = er:entity "E" {
    a = er:attribute "a" in g key true
    b = er:attribute "b" key true in g
    c = er:attribute "c" in g keyy true
  }
  f = er:entity
  e -[er:relates]-> f in g identifying true
  e -[er:relates]-> f
    source multiplicity "1" identifying true
}
)dd");
    EXPECT_EQ(test::errors(parsed),
        (std::vector<std::string> { "`key` is a fact of er:attribute: write it before `in`",
            "Unknown element \"keyy\"; or write the fact `key` before `in`",
            "Unknown element \"true\"", "`identifying` is a fact of the line: write it before `in`",
            "`identifying` is a fact of the line: write it before `source`, or on a line "
            "indented under the line's head" }));
    EXPECT_EQ(parsed.model.elements.find("e.b")->facts,
        (Facts { { "key", { "true" }, FactValueKind::Word } }));
}

TEST(ErLibrary, AKindNeverHasAFactAndACompartmentOfOneName)
{
    // `note "x"` would read as either: the manifest is refused.
    const char* const kBoth = R"({"name": "x", "version": "1.0.0", "license": "MIT",
    "kinds": {"c": {"base": "rect", "facts": {"note": {"type": "text"}}, "compartments": ["note", "detail"]}}})";
    std::vector<std::string> errors;
    for (const auto& i : library::validate_manifest(test::ok(Json::parse(kBoth)))) {
        if (i.error && i.path) {
            errors.push_back(*i.path);
        }
    }
    EXPECT_EQ(errors, std::vector<std::string> { "kinds.c.compartments.0" });
    // Nor with the kinds it is built on, either way round.
    const char* const kLineage = R"({"name": "x", "version": "1.0.0", "license": "MIT",
    "kinds": {"a": {"base": "rect", "facts": {"note": {"type": "text"}}, "compartments": ["detail"]},
              "b": {"kind": "a", "compartments": ["note"]},
              "c": {"kind": "b", "facts": {"detail": {"type": "text"}}}}})";
    errors.clear();
    for (const auto& i : library::validate_manifest(test::ok(Json::parse(kLineage)))) {
        if (i.error && i.path) {
            errors.push_back(*i.path);
        }
    }
    EXPECT_EQ(
        errors, (std::vector<std::string> { "kinds.b.compartments.0", "kinds.c.facts.detail" }));
}

TEST(ErLibrary, ManifestChecksConnectsAndListsIt)
{
    auto issues_at = [](const char* manifest, bool errors) {
        std::vector<std::string> out;
        for (const auto& i : library::validate_manifest(test::ok(Json::parse(manifest)))) {
            if (i.error == errors && i.path) {
                out.push_back(*i.path);
            }
        }
        return out;
    };
    const char* const kBad = R"({"name": "x", "version": "1.0.0", "license": "MIT",
    "kinds": {"a": {"base": "rect"}},
    "relationships": {"one": {"connects": {"source": ["a"]}},
                      "two": {"connects": [7, {}, {"source": [], "target": ["a", "nope", 3]}, {"to": ["a"], "source": ["a"]}]}}})";
    EXPECT_EQ(issues_at(kBad, true),
        (std::vector<std::string> { "relationships.one.connects", "relationships.two.connects[0]",
            "relationships.two.connects[1]", "relationships.two.connects[2].source",
            "relationships.two.connects[2].target", "relationships.two.connects[2].target" }));
    EXPECT_EQ(
        issues_at(kBad, false), (std::vector<std::string> { "relationships.two.connects[3].to" }));
    // A built-in kind (`port`) is named as it is, and stays bare in the list; the library's own
    // kind of a built-in kind's name is the library's.
    const char* const kBuiltin = R"({"name": "x", "version": "1.0.0", "license": "MIT",
    "kinds": {"a": {"base": "rect"}, "component": {"base": "rect"}},
    "relationships": {"one": {"connects": [{"source": ["port", "component"], "target": ["a"]}]}}})";
    EXPECT_TRUE(issues_at(kBuiltin, true).empty());
    // A base shape is no kind.
    const char* const kShape
        = R"({"name": "x", "version": "1.0.0", "license": "MIT", "kinds": {"a": {"base": "rect"}},
    "relationships": {"one": {"connects": [{"source": ["hexagon"]}]}}})";
    EXPECT_EQ(issues_at(kShape, true),
        (std::vector<std::string> { "relationships.one.connects[0].source" }));
    const library::LibrarySet own(
        { { { "x", "*", "x" }, std::make_shared<const Json>(test::ok(Json::parse(kBuiltin))) } });
    EXPECT_EQ(own.line_connections(),
        (std::vector<LineConnection> { { "x:one", { "port", "x:component" }, { "x:a" } } }));
    // The built-in er library's pairs, in manifest order, under the document's alias.
    const library::LibrarySet set(
        { { { "er", "^1", "e" }, std::make_shared<const Json>(*library::builtin_bundle("er")) } });
    const auto connections = set.line_connections();
    ASSERT_EQ(connections.size(), 5u);
    EXPECT_EQ(connections[0], (LineConnection { "e:relates", { "e:entity" }, { "e:entity" } }));
    EXPECT_EQ(
        connections[1], (LineConnection { "e:relates", { "e:associative" }, { "e:associative" } }));
    EXPECT_EQ(
        connections[2], (LineConnection { "e:relates", { "e:attribute" }, { "e:attribute" } }));
    EXPECT_EQ(connections[3],
        (LineConnection {
            "e:participates", { "e:entity", "e:associative" }, { "e:relationship" } }));
    EXPECT_EQ(
        connections[4], (LineConnection { "e:participates", { "e:entity" }, { "e:associative" } }));
    EXPECT_EQ(set.renderer().line_connections, connections);
}

TEST(ErLibrary, AnErLineOffersTheMultiplicitiesItDrawsAsArrowheads)
{
    // From the manifest's `endArrows` (`"1..*": { "arrow": "ERoneToMany" }`), in its order, each
    // with what it says; a kind that draws none offers none.
    const library::LibrarySet set(
        { { { "er", "^1", "e" }, std::make_shared<const Json>(*library::builtin_bundle("er")) } });
    const auto offered = set.end_multiplicities("e:relates");
    ASSERT_EQ(offered.size(), 7u);
    EXPECT_EQ(offered[0], (std::pair<std::string, std::string> { "1", "1  exactly one" }));
    EXPECT_EQ(offered[2], (std::pair<std::string, std::string> { "1..*", "1..*  one or more" }));
    EXPECT_EQ(set.end_multiplicities("e:participates").size(), 7u);
    EXPECT_TRUE(set.end_multiplicities("e:subtype").empty());
    EXPECT_TRUE(set.end_multiplicities("e:nope").empty());
}

} // namespace er_test
