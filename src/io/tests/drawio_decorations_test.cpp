// A view's notes, texts and boxes written to draw.io: a box behind the elements, a note with its
// dashed line to the element it is attached to, and each with its look.

#include <gtest/gtest.h>

#include <cmath>
#include <set>
#include <string>
#include <string_view>
#include <utility>

#include "diadraw/base/json.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace drawio_decorations_test {

using namespace dd;
using namespace dd::io;

namespace {

    /// View `v` of `model` laid out as a draw.io page, its decorations with it.
    DrawioPage page_of(const Model& model)
    {
        auto view = dd::test::ok(resolve_view(model, "v"));
        auto geometry = dd::test::ok(layout(view, create_measure()));
        EXPECT_FALSE(geometry.decorations.empty());
        DrawioPage page { "v", geometry.nodes, geometry.edges };
        page.decorations = geometry.decorations;
        return page;
    }

    /// The document's view `v` laid out and exported.
    std::string exported(std::string_view source)
    {
        const auto r = dd::test::parse_clean(source);
        return export_drawio(r.model, { page_of(r.model) });
    }

    /// The `<mxCell …>` line of the cell with this id, or empty.
    std::string cell(const std::string& drawio, std::string_view id)
    {
        const std::string head = "<mxCell id=\"" + std::string(id) + "\"";
        const auto at = drawio.find(head);
        if (at == std::string::npos) {
            return { };
        }
        return drawio.substr(at, drawio.find('\n', at) - at);
    }

    /// The cell ids the file uses more than once.
    std::set<std::string> repeated_ids(const std::string& drawio)
    {
        std::set<std::string> seen, repeated;
        constexpr std::string_view kId = " id=\"";
        for (auto at = drawio.find(kId); at != std::string::npos; at = drawio.find(kId, at)) {
            at += kId.size();
            std::string id = drawio.substr(at, drawio.find('"', at) - at);
            if (!seen.insert(id).second) {
                repeated.insert(std::move(id));
            }
        }
        return repeated;
    }

} // namespace

TEST(DrawioDecorations, WritesNotesTextsAndBoxesAndLeavesOutLegends)
{
    const std::string drawio = exported(R"(model {
  api = container "API"
  db = container "DB"
  api -> db "reads"
}
view v {
  include *
  note "Cached for 5 minutes" right of api
  text "Checkout"
  box pci "PCI zone" around api db
  legend below db
}
)");
    // In the view's order: the note is decoration 0, the text 1, the box 2 and the legend 3.
    const std::string note = cell(drawio, "dd-decoration-0");
    EXPECT_NE(note.find("value=\"Cached for 5 minutes\""), std::string::npos) << note;
    EXPECT_NE(note.find("shape=note;"), std::string::npos) << note;
    EXPECT_NE(note.find("fillColor=" + default_theme().note.fill), std::string::npos) << note;
    EXPECT_NE(note.find("vertex=\"1\" parent=\"1\""), std::string::npos) << note;
    // The note's dashed line runs to the element it is attached to.
    const std::string line = cell(drawio, "dd-decoration-0-line");
    EXPECT_NE(line.find("endArrow=none;dashed=1;"), std::string::npos) << line;
    EXPECT_NE(line.find("strokeColor=" + default_theme().boundary), std::string::npos) << line;
    EXPECT_NE(line.find("source=\"dd-decoration-0\" target=\"api\""), std::string::npos) << line;

    const std::string text = cell(drawio, "dd-decoration-1");
    EXPECT_NE(text.find("value=\"Checkout\""), std::string::npos) << text;
    EXPECT_NE(text.find("style=\"text;html=1;"), std::string::npos) << text;

    const std::string box = cell(drawio, "dd-decoration-2");
    EXPECT_NE(box.find("value=\"PCI zone\""), std::string::npos) << box;
    EXPECT_NE(box.find("dashed=1;"), std::string::npos) << box;
    EXPECT_NE(box.find("fillColor=none;"), std::string::npos) << box;
    EXPECT_NE(box.find("fontStyle=1;"), std::string::npos) << box;
    // A box is written before the elements it frames, so draw.io draws it behind them; a note and a
    // text after them, above.
    EXPECT_LT(drawio.find(box), drawio.find(cell(drawio, "api")));
    EXPECT_GT(drawio.find(note), drawio.find(cell(drawio, "db")));

    EXPECT_TRUE(cell(drawio, "dd-decoration-3").empty()) << drawio;
}

// A view's arrow has no cell yet: the page has its note and no cell for the arrow.
TEST(DrawioDecorations, LeavesOutArrows)
{
    const std::string drawio = exported(R"(model {
  api = container "API"
}
view v {
  include *
  note memo "Cached" at 0, -80
  memo -> api
}
)");
    EXPECT_NE(cell(drawio, "dd-decoration-0").find("value=\"Cached\""), std::string::npos);
    EXPECT_EQ(drawio.find("dd-decoration-1"), std::string::npos) << drawio;
}

TEST(DrawioDecorations, WritesALookAndAPlaceAsDrawioStyleAndGeometry)
{
    const std::string drawio = exported(R"(model {
  api = container "API"
}
view v {
  include *
  note "Draft\nnot reviewed" at 40, -80 size 160, 60 { fill "#fee2e2" stroke "#dc2626" bold true }
  box "Phase 1" at 0, 200 size 300, 100 { dashed false bold false }
  text "Title" { fontSize 18 italic true }
  text "Wrapped caption" at 0, 400 size 80, 40 { fill default }
}
)");
    const std::string note = cell(drawio, "dd-decoration-0");
    EXPECT_NE(note.find("value=\"Draft&lt;br&gt;not reviewed\""), std::string::npos) << note;
    EXPECT_NE(note.find("fillColor=#fee2e2;strokeColor=#dc2626;"), std::string::npos) << note;
    EXPECT_NE(note.find("fontStyle=1;"), std::string::npos) << note;
    EXPECT_NE(note.find("x=\"40\" y=\"-80\" width=\"160\" height=\"60\""), std::string::npos)
        << note;
    // A note pinned at a point is not attached: it has no line.
    EXPECT_TRUE(cell(drawio, "dd-decoration-0-line").empty()) << drawio;

    // A box's label stays bold, as the canvas draws it.
    const std::string box = cell(drawio, "dd-decoration-1");
    EXPECT_NE(box.find("dashed=0;"), std::string::npos) << box;
    EXPECT_NE(box.find("fontStyle=1;"), std::string::npos) << box;
    EXPECT_NE(box.find("x=\"0\" y=\"200\" width=\"300\" height=\"100\""), std::string::npos) << box;

    const std::string text = cell(drawio, "dd-decoration-2");
    EXPECT_NE(text.find("fontSize=18;"), std::string::npos) << text;
    EXPECT_NE(text.find("fontStyle=2;"), std::string::npos) << text;

    // A text with a width wraps; `default` is the theme's, so draw.io gets no value for it.
    const std::string wrapped = cell(drawio, "dd-decoration-3");
    EXPECT_NE(wrapped.find("style=\"text;whiteSpace=wrap;html=1;"), std::string::npos) << wrapped;
    EXPECT_NE(wrapped.find("fillColor=none;"), std::string::npos) << wrapped;
    EXPECT_EQ(wrapped.find("default"), std::string::npos) << wrapped;
}

TEST(DrawioDecorations, ALookValueThatWouldBreakTheStyleIsLeftOut)
{
    const std::string drawio = exported(R"(model {
  api = container "API"
}
view v {
  include *
  note "N" below api { dashPattern "4 4;shape=ellipse" }
}
)");
    const std::string note = cell(drawio, "dd-decoration-0");
    EXPECT_EQ(note.find("shape=ellipse"), std::string::npos) << note;
}

TEST(DrawioDecorations, ANoteWhoseElementHasNoCellPointsWhereTheLayoutDrewItsLine)
{
    const auto r = dd::test::parse_clean(R"(model {
  api = container "API"
}
view v {
  include *
  note "Cached" right of api
}
)");
    DrawioPage page = page_of(r.model);
    ASSERT_EQ(page.decorations.size(), 1u);
    ASSERT_GE(page.decorations[0].connector.size(), 2u);
    const Point end = page.decorations[0].connector.back();
    // Without its box the element gets no cell. A decoration the view does not have is skipped.
    page.nodes = { };
    page.decorations.push_back({ 7, Box { 0, 0, 10, 10 }, { } });
    const std::string drawio = export_drawio(r.model, { page });
    const std::string line = cell(drawio, "dd-decoration-0-line");
    EXPECT_EQ(line.find(" target="), std::string::npos) << line;
    // The export writes coordinates to two decimals.
    auto two = [](double v) { return js_number_string(std::round(v * 100) / 100); };
    EXPECT_NE(drawio.find("<mxPoint x=\"" + two(end.x) + "\" y=\"" + two(end.y)
                  + "\" as=\"targetPoint\"/>"),
        std::string::npos)
        << drawio;
    EXPECT_TRUE(cell(drawio, "dd-decoration-7").empty()) << drawio;
}

TEST(DrawioDecorations, ADecorationListedTwiceIsWrittenOnce)
{
    const auto r = dd::test::parse_clean(R"(model {
  api = container "API"
}
view v {
  include *
  note "Cached" right of api
  box "Zone" around api
}
)");
    DrawioPage page = page_of(r.model);
    const auto listed = page.decorations;
    page.decorations.insert(page.decorations.end(), listed.begin(), listed.end());
    const std::string drawio = export_drawio(r.model, { page });
    EXPECT_TRUE(repeated_ids(drawio).empty()) << drawio;
    EXPECT_FALSE(cell(drawio, "dd-decoration-1").empty()) << drawio;
}

TEST(DrawioDecorations, AnIdAnEarlierExportGaveADecorationIsNotUsedTwice)
{
    // An imported line keeps its draw.io id: here ids an earlier export gave a note and its line.
    const std::string drawio = exported(R"(theme drawio
model {
  api = container "API"
  db = container "DB"
  api -> db prop "drawio.id" "dd-decoration-0-line"
  db -> api prop "drawio.id" "dd-decoration-0"
}
view v {
  include *
  note "New" left of api
}
)");
    EXPECT_TRUE(repeated_ids(drawio).empty()) << drawio;
    EXPECT_NE(cell(drawio, "dd-decoration-0").find("value=\"New\""), std::string::npos) << drawio;
}

TEST(DrawioDecorations, AScenariosViewLeavesThemOutSoItReadsBackAsTheScenario)
{
    const auto r = dd::test::parse_clean(R"(model {
  a = person "A"
  b = system "B"
  login = scenario "Log in" {
    a -> b "call"
  }
}
view v of login {
  note "Read me" right of a
  text "Title"
}
)");
    auto view = dd::test::ok(resolve_view(r.model, "v"));
    auto geometry = dd::test::ok(layout(view, create_measure()));
    ASSERT_TRUE(geometry.sequence);
    ASSERT_FALSE(geometry.decorations.empty());
    DrawioPage page { "v", geometry.nodes, geometry.edges };
    page.sequence = geometry.sequence;
    page.decorations = geometry.decorations;
    const std::string drawio = export_drawio(r.model, { page });
    EXPECT_EQ(drawio.find("dd-decoration-"), std::string::npos) << drawio;
    EXPECT_FALSE(import_drawio(drawio).model.scenarios.empty()) << drawio;
}

} // namespace drawio_decorations_test
