// A view's legend as it is laid out and drawn: what it lists, its samples, its size and place.
// Its syntax is in src/dsl/tests/legend_test.cpp.

#include <gtest/gtest.h>

#include <algorithm>
#include <regex>
#include <set>
#include <string>
#include <vector>

#include "diadraw/layout/layout.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/display_list.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace legend_drawing_test {

using namespace dd;

namespace {

    const std::string kModel = R"(model {
  customer = person "Customer"
  partner = person "Partner" tag "external"
  shop = system "Shop" {
    web = container "Web app" classifier "React"
    db = database "Orders DB"
  }
  mail = system "Mail" tag "external"
  customer -> shop.web "places order"
  shop.web -> shop.db "writes"
  shop.web -> mail "sends" tag "async"
  partner -> shop.web "lists"
}

style relationship tag "async" { dashed true }
)";

    std::string source(const std::string& view) { return kModel + "\n" + view; }

    /// The legend's group: `<g class="dd-decoration dd-legend" …>` up to the next decoration or the
    /// end.
    std::string legend_of(const std::string& svg)
    {
        const auto at = svg.find("dd-legend\"");
        if (at == std::string::npos) {
            return "";
        }
        return svg.substr(
            at, std::min(svg.find("class=\"dd-decoration", at), svg.rfind("</svg>")) - at);
    }

    /// The labels of the legend's rows, in order (its heading first); a sample's empty name is
    /// none.
    std::vector<std::string> labels(const std::string& legend)
    {
        std::vector<std::string> out;
        for (auto at = legend.find("<text"); at != std::string::npos;
            at = legend.find("<text", at + 1)) {
            const auto from = legend.find('>', at) + 1;
            if (auto text = legend.substr(from, legend.find('<', from) - from); !text.empty()) {
                out.push_back(text);
            }
        }
        return out;
    }

    bool has(const std::string& s, std::string_view part)
    {
        return s.find(part) != std::string::npos;
    }

} // namespace

TEST(LegendDrawing, ListsKindsTagsWithALookAndLines)
{
    const auto r = test::parse_clean(source("view v {\n  include *\n  legend\n}\n"));
    const std::string legend = legend_of(test::render(r.model, "v"));
    // The system is drawn as the boundary round its containers, so only the external one is a box.
    EXPECT_EQ(labels(legend),
        (std::vector<std::string> { "Legend", "Person", "Container", "Database",
            "Person (external)", "Software System (external)", "Relationship",
            "Relationship (async)" }));
}

TEST(LegendDrawing, ListsOnlyWhatTheViewDraws)
{
    const auto r = test::parse_clean(source("view v of shop {\n  include *\n  legend\n}\n"));
    const std::string legend = legend_of(test::render(r.model, "v"));
    // No tag gives a look, no line has a kind: the plain line is not worth a row on its own.
    EXPECT_EQ(labels(legend), (std::vector<std::string> { "Legend", "Container", "Database" }));
}

TEST(LegendDrawing, ATagWithNoLookIsNotListed)
{
    const auto r = test::parse_clean("model {\n  a = process \"A\" tag \"plain\"\n  b = process "
                                     "\"B\"\n  a -> b\n}\n\nview v {\n  include *\n  legend\n}\n");
    EXPECT_EQ(labels(legend_of(test::render(r.model, "v"))),
        (std::vector<std::string> { "Legend", "Process" }));
}

TEST(LegendDrawing, SamplesAreDrawnAsTheViewDrawsThemAndAreNotItsItems)
{
    const auto r = test::parse_clean(
        source("view v {\n  include *\n  legend\n}\n\nstyle database { fill \"#123456\" }\n"));
    const std::string svg = test::render(r.model, "v");
    const std::string legend = legend_of(svg);
    EXPECT_TRUE(has(legend, "fill=\"#123456\"")) << legend; // the database's style rule
    EXPECT_TRUE(has(legend, "stroke-dasharray")) << legend; // the async line's
    // No host takes a sample for an element, a line or a decoration of the view.
    EXPECT_FALSE(has(legend, "dd-node")) << legend;
    EXPECT_FALSE(has(legend, "dd-edge")) << legend;
    EXPECT_FALSE(has(legend, "data-id")) << legend;
    EXPECT_FALSE(has(legend, "dd-background")) << legend;
    EXPECT_EQ(legend.find("data-decoration"), legend.rfind("data-decoration")) << legend;
    const auto list = draw::display_list_from_svg(svg);
    ASSERT_TRUE(list);
    for (const auto& item : list->items) {
        EXPECT_FALSE(item.owner.starts_with("~legend")) << item.owner;
    }
}

TEST(LegendDrawing, IsSizedForWhatItListsAndPlacedAsANote)
{
    const auto r = test::parse_clean(
        source("view v {\n  include *\n  legend key below mail\n  legend\n}\n"));
    const auto view = test::ok(resolve_view(r.model, "v"));
    const auto g = test::ok(layout(view, create_measure()));
    ASSERT_EQ(g.decorations.size(), 2u);
    const Box below = g.decorations[0].box;
    const Box& mail = *g.nodes.find("mail");
    EXPECT_GE(below.y, mail.y + mail.height); // below it
    EXPECT_TRUE(g.decorations[0].connector.empty()); // a note's dashed line is a note's only
    // A heading and seven rows, as wide as its longest label.
    EXPECT_EQ(below.height, 26 + 7 * 32 + 6);
    EXPECT_GT(below.width, text_width("Relationship (async)", default_theme().small_font_size));
    // Without an anchor it stands right of the diagram, as a note does.
    double right = 0;
    for (const auto& b : g.nodes) {
        right = std::max(right, b.x + b.width);
    }
    EXPECT_GT(g.decorations[1].box.x, right);
}

TEST(LegendDrawing, KeepsEveryIdInTheDocumentUnique)
{
    // Two legends whose samples draw the arrowheads the diagram draws too, and one it does not.
    const auto r
        = test::parse_clean(source("view v {\n  include *\n  legend\n  legend k below mail\n}\n"));
    const std::string svg = test::render(r.model, "v");
    std::set<std::string> ids;
    const std::regex id(" id=\"([^\"]+)\"");
    for (auto it = std::sregex_iterator(svg.begin(), svg.end(), id); it != std::sregex_iterator();
        ++it) {
        EXPECT_TRUE(ids.insert((*it)[1]).second) << (*it)[1];
    }
    EXPECT_FALSE(ids.empty());
    // The legends draw with the diagram's markers, in its one <defs>.
    EXPECT_EQ(svg.find("<defs>"), svg.rfind("<defs>"));
}

TEST(LegendDrawing, AddsTheMarkersOnlyItsSamplesUseToTheDiagrams)
{
    // The one line is drawn with an open arrowhead by its own rule; the legend's samples of its
    // kind and tag draw the classic one the diagram does not, and it must be in the diagram's
    // <defs>.
    const auto r = test::parse_clean(R"(model {
  a = process "A"
  b = process "B"
  check = a -> b "checks" tag "async"
}

style check { endArrow open stroke "#ff0000" }
style relationship tag "async" { dashed true }

view v {
  include *
  legend
}
)");
    const std::string svg = test::render(r.model, "v");
    std::set<std::string> ids;
    const std::regex id(" id=\"([^\"]+)\"");
    for (auto it = std::sregex_iterator(svg.begin(), svg.end(), id); it != std::sregex_iterator();
        ++it) {
        EXPECT_TRUE(ids.insert((*it)[1]).second) << (*it)[1];
    }
    const std::regex url("url\\(#([^)]+)\\)");
    std::set<std::string> used;
    for (auto it = std::sregex_iterator(svg.begin(), svg.end(), url); it != std::sregex_iterator();
        ++it) {
        EXPECT_TRUE(ids.contains((*it)[1])) << (*it)[1] << "\n" << svg;
        used.insert((*it)[1]);
    }
    EXPECT_GE(used.size(), 2u); // the line's own arrowhead and its sample's
}

TEST(LegendDrawing, CostGrowsWithTheView)
{
    // The tags' looks are worked out once per kind and tag, and an untagged element of a kind
    // already listed is passed over, not looked at again.
    auto document = [](int n) {
        std::string out = "model {\n";
        for (int i = 0; i < n; ++i) {
            out += "  e" + std::to_string(i) + " = process \"E\""
                + (i % 2 ? " tag \"t" + std::to_string(i % 5) + "\"" : std::string()) + "\n";
        }
        out += "}\n";
        for (int t = 0; t < 5; ++t) {
            out += "style tag \"t" + std::to_string(t) + "\" { fill \"#00000" + std::to_string(t)
                + "\" }\n";
        }
        return out + "view v {\n  include *\n  layout fixed\n  legend\n}\n";
    };
    const Measure measure = create_measure();
    auto size = [&](int n) {
        const auto r = test::parse_clean(document(n));
        const auto view = test::ok(resolve_view(r.model, "v"));
        const Decoration& legend = view.view.decorations.front();
        return test::fastest_seconds([&] { EXPECT_GT(measure.legend(legend, view).height, 0); }, 5);
    };
    // Four times the elements: a generous bound, as the other cost tests have, for loaded machines.
    const double small = size(500), large = size(2000);
    EXPECT_LT(large, 9 * small + 0.005)
        << small << " s for 500 elements, " << large << " s for 2000";
}

TEST(LegendDrawing, GrowsWithItsText)
{
    const auto r
        = test::parse_clean(source("view v {\n  include *\n  legend { fontSize 24 }\n}\n"));
    const auto view = test::ok(resolve_view(r.model, "v"));
    const auto g = test::ok(layout(view, create_measure()));
    ASSERT_EQ(g.decorations.size(), 1u);
    EXPECT_EQ(g.decorations[0].box.height, 39 + 7 * 42 + 6);
}

TEST(LegendDrawing, TakesItsLook)
{
    const auto r
        = test::parse_clean(source("view v {\n  include *\n  legend { fill \"#fefce8\" stroke "
                                   "\"#ca8a04\" fontSize 14 fontColor \"#713f12\" }\n}\n"));
    const std::string legend = legend_of(test::render(r.model, "v"));
    EXPECT_TRUE(has(legend, "fill=\"#fefce8\"")) << legend;
    EXPECT_TRUE(has(legend, "stroke=\"#ca8a04\"")) << legend;
    EXPECT_TRUE(has(legend, "font-size=\"14\"")) << legend;
    EXPECT_TRUE(has(legend, "fill=\"#713f12\"")) << legend;
}

TEST(LegendDrawing, ListsLibraryKindsByTheirLabelAndLineKinds)
{
    const auto r = test::parse_clean(R"(use "uml@^1"

model {
  item = uml:class "Item"
  book = uml:class "Book"
  shelf = uml:class "Shelf"
  book -[uml:inherits]-> item
  shelf -[uml:aggregates]-> book
}

view v {
  include *
  legend
}
)");
    const std::string legend = legend_of(test::render_with_libraries(r.model, "v"));
    EXPECT_EQ(
        labels(legend), (std::vector<std::string> { "Legend", "Class", "Inherits", "Aggregates" }));
}

TEST(LegendDrawing, ListsAnInstanceAsWhatItIsAnInstanceOfUnlessItHasALookOfItsOwn)
{
    const std::string model = R"(use "c4@^1"

model {
  bank = system "Bank" {
    web = container "Web"
  }
  live = c4:environment "Live" {
    host = c4:node "Host" {
      web = c4:instance of bank.web
    }
  }
}

view v {
  include live live.host live.host.web
  legend
}
)";
    const auto plain = test::parse_clean(model);
    EXPECT_EQ(labels(legend_of(test::render(plain.model, "v"))),
        (std::vector<std::string> { "Legend", "Container" }));
    const auto styled = test::parse_clean(model + "\nstyle c4:instance { fill \"#ff0000\" }\n");
    const std::string legend = legend_of(test::render(styled.model, "v"));
    EXPECT_EQ(labels(legend), (std::vector<std::string> { "Legend", "Container instance" }));
    EXPECT_TRUE(has(legend, "fill=\"#ff0000\"")) << legend;
    // A sample draws no type line: the label beside it says what it is.
    EXPECT_FALSE(has(legend, "[Container]")) << legend;
}

TEST(LegendDrawing, ListsAnInstanceByItsOwnKindTagAndShape)
{
    const std::string model = R"(use "c4@^1"

kind replica = c4:instance { fill "#00ff00" }

model {
  bank = system "Bank" {
    web = container "Web"
    api = container "Api" tag "hot"
  }
  live = c4:environment "Live" {
    host = c4:node "Host" {
      web = c4:instance of bank.web tag "hot"
      again = replica of bank.web
    }
  }
}

view v {
  include bank.api live live.host live.host.web live.host.again
  legend
}

style c4:instance tag "hot" { fill "#ff0000" shape cylinder }
style tag "hot" { stroke "#0000ff" }
)";
    const auto r = test::parse_clean(model);
    const std::string legend = legend_of(test::render(r.model, "v"));
    // The container and the instance both carry "hot", drawn differently: a row each, whichever
    // comes first. A kind declared on an instance names its row.
    EXPECT_EQ(labels(legend),
        (std::vector<std::string> {
            "Legend", "Container replica", "Container (hot)", "Container instance (hot)" }));
    EXPECT_TRUE(has(legend, "fill=\"#00ff00\"")) << legend;
    // The hot instance is drawn as its own block's cylinder, as in the diagram.
    EXPECT_TRUE(
        std::regex_search(legend, std::regex(R"(<path d="M[^"]* a18,4 [^"]*" fill="#ff0000")")))
        << legend;
}

TEST(LegendDrawing, ListsInstancesTheSameWhicheverIsWrittenFirst)
{
    // `hot` on what an instance is an instance of, and on an instance itself, are styled apart; and
    // a kind declared on an instance that gives it only a shape is a look of its own.
    const std::string bank = "  bank = system \"Bank\" {\n    web = container \"Web\"\n"
                             "    api = container \"Api\" tag \"hot\"\n  }\n";
    const std::string live
        = "  live = c4:environment \"Live\" {\n    host = c4:node \"Host\" {\n"
          "      i1 = c4:instance of bank.api\n      i2 = c4:instance of bank.web tag \"hot\"\n"
          "      i3 = replica of bank.web\n    }\n  }\n";
    auto document
        = [](const std::string& first, const std::string& second, const std::string& order) {
              return "use \"c4@^1\"\n\nkind replica = c4:instance { shape cylinder }\n\nmodel {\n"
                  + first + second + "}\n\nview v {\n  include " + order
                  + "\n  legend\n}\n\nstyle c4:instance tag \"hot\" { fill \"#ff0000\" }\n";
          };
    const std::string parts = "live.host.i1 live.host.i2 live.host.i3";
    std::vector<std::vector<std::string>> lists;
    std::string swapped = live; // i2 before i1
    const auto i1 = swapped.find("      i1"), i2 = swapped.find("      i2"),
               i3 = swapped.find("      i3");
    ASSERT_LT(i1, i2);
    ASSERT_LT(i2, i3);
    ASSERT_NE(i3, std::string::npos);
    swapped = swapped.substr(0, i1) + swapped.substr(i2, i3 - i2) + swapped.substr(i1, i2 - i1)
        + swapped.substr(i3);
    for (const auto& doc : { document(bank, live, "bank.web " + parts),
             document(swapped, bank, parts + " bank.web") }) {
        const auto r = test::parse_clean(doc);
        auto list = labels(legend_of(test::render(r.model, "v")));
        std::sort(list.begin(), list.end());
        lists.push_back(std::move(list));
    }
    EXPECT_EQ(lists[0],
        (std::vector<std::string> {
            "Container", "Container instance (hot)", "Container replica", "Legend" }));
    EXPECT_EQ(lists[1], lists[0]);
}

TEST(LegendDrawing, SaysWhoseTagAnInstanceOfItsOwnLookCarries)
{
    const auto r = test::parse_clean(R"(use "c4@^1"

model {
  bank = system "Bank" {
    api = container "Api" tag "hot"
    web = container "Web"
  }
  live = c4:environment "Live" {
    host = c4:node "Host" {
      i1 = c4:instance of bank.api
      i2 = c4:instance of bank.web tag "hot"
      i3 = c4:instance of bank.api tag "hot"
    }
  }
}

view v {
  include live live.host live.host.i1 live.host.i2 live.host.i3
  legend
}

style container tag "hot" { fill "#00ff00" }
style c4:instance { stroke "#0000ff" }
style c4:instance tag "hot" { fill "#ff0000" }
)");
    EXPECT_EQ(labels(legend_of(test::render(r.model, "v"))),
        (std::vector<std::string> { "Legend", "Container (hot) instance",
            "Container instance (hot)", "Container (hot) instance (hot)" }));
}

TEST(LegendDrawing, DrawsAKindsSampleInTheShapeItsDeclarationGives)
{
    const auto r = test::parse_clean(R"(use "c4@^1"

kind db = container { shape cylinder }
kind replica = c4:instance { shape cylinder }

model {
  bank = system "Bank" {
    store = db "Store"
  }
  live = c4:environment "Live" {
    host = c4:node "Host" {
      i3 = replica of bank.store
      i4 = c4:instance of bank.store
    }
  }
}

view v {
  include bank.store live live.host live.host.i3 live.host.i4
  legend
}
)");
    const std::string legend = legend_of(test::render(r.model, "v"));
    // Every one is drawn as the same cylinder, so one row says so, drawn as one.
    EXPECT_EQ(labels(legend), (std::vector<std::string> { "Legend", "Db" }));
    EXPECT_TRUE(
        std::regex_search(legend, std::regex(R"(class="dd-sample"><path d="M[^"]* a18,4 )")))
        << legend;
}

} // namespace legend_drawing_test
