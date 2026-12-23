// A view's legend (`legend [name] [anchor] [{ look }]`): parse, print, JSON, edits, completion
// and highlighting. Its drawing is in src/render/tests/legend_drawing_test.cpp.

#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "diadraw/dsl/highlight.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/lsp/features.hpp"
#include "diadraw/model/json.hpp"
#include "helpers.hpp"

namespace legend_test {

using namespace dd;
using namespace dd::dsl;

namespace {

    const char* const kSource = R"(model {
  customer = person "Customer"
  shop = system "Shop" {
    web = container "Web app"
    db = database "Orders DB"
  }
  customer -> shop.web "places order"
  shop.web -> shop.db "writes"
}

view checkout of shop {
  include *
  legend
  legend key below db { fontSize 12 }
  legend at 10, -40
  legend side right of web
}
)";

    const View& checkout(const ParseResult& r) { return *r.model.views.find("checkout"); }
    const View& view_v(const ParseResult& r) { return *r.model.views.find("v"); }

    bool has(const std::string& s, std::string_view part)
    {
        return s.find(part) != std::string::npos;
    }

} // namespace

TEST(LegendSyntax, ParsesWithANameAnAnchorAndALook)
{
    const auto r = test::parse_clean(kSource);
    const auto& d = checkout(r).decorations;
    ASSERT_EQ(d.size(), 4u);
    for (const auto& legend : d) {
        EXPECT_EQ(legend.kind, DecorationKind::Legend);
        EXPECT_FALSE(legend.text);
    }
    EXPECT_FALSE(d[0].name);
    EXPECT_FALSE(d[0].placement);
    EXPECT_FALSE(d[0].at);
    EXPECT_EQ(d[1].name, "key");
    EXPECT_EQ(d[1].placement, Placement::Below);
    EXPECT_EQ(d[1].reference, "shop.db");
    ASSERT_TRUE(d[1].style);
    EXPECT_EQ(*d[1].style->find("fontSize"), "12");
    EXPECT_FALSE(d[2].name);
    ASSERT_TRUE(d[2].at);
    EXPECT_EQ(d[2].at->y, -40);
    EXPECT_EQ(d[3].name, "side");
    EXPECT_EQ(d[3].placement, Placement::RightOf);
}

TEST(LegendSyntax, PrintsAndReadsBack)
{
    const auto r = test::parse_clean(kSource);
    const std::string printed = print(r.model);
    EXPECT_TRUE(has(printed, "  legend\n")) << printed;
    EXPECT_TRUE(has(printed, "  legend key below shop.db { fontSize 12 }\n")) << printed;
    EXPECT_TRUE(has(printed, "  legend at 10, -40\n")) << printed;
    EXPECT_TRUE(has(printed, "  legend side right of shop.web\n")) << printed;
    const auto again = test::parse_clean(printed);
    EXPECT_EQ(checkout(again).decorations, checkout(r).decorations);
}

TEST(LegendSyntax, RoundTripsThroughJson)
{
    const auto r = test::parse_clean(kSource);
    const Json j = to_json(r.model);
    EXPECT_TRUE(has(j.dump(), "\"kind\":\"legend\""));
    const Model back = test::ok(model_from_json(j));
    EXPECT_EQ(back.views.find("checkout")->decorations, checkout(r).decorations);
}

TEST(LegendSyntax, GoesWithTheElementItIsPlacedBy)
{
    const auto r = test::ok(update_source(kSource, op::RemoveElement { "shop.db" }));
    EXPECT_FALSE(has(r.source, "legend key")) << r.source;
    EXPECT_TRUE(has(r.source, "  legend\n")) << r.source;
    EXPECT_TRUE(has(r.source, "legend side right of web")) << r.source;
    test::parse_clean(r.source);
}

TEST(LegendSyntax, AnElementCanStillBeNamedLegend)
{
    const auto r = test::parse_clean(R"(model {
  api = system "API"
  legend = system "Legend"
  db = database "DB"
}

view v {
  include api legend db
  legend below legend
}
)");
    const View& v = *r.model.views.find("v");
    EXPECT_EQ(v.include, (std::vector<Selector> { "api", "legend", "db" }));
    ASSERT_EQ(v.decorations.size(), 1u);
    EXPECT_EQ(v.decorations[0].kind, DecorationKind::Legend);
    EXPECT_EQ(v.decorations[0].reference, "legend");
}

TEST(LegendSyntax, ReportsWhatItCannotRead)
{
    // A name that is also an element's shows how to place the legend by it.
    std::string source = kSource;
    source.replace(source.find("legend side right of web"), 24, "legend web");
    const auto named = parse(source);
    const auto warnings = test::warnings(named);
    ASSERT_EQ(warnings.size(), 1u) << ::testing::PrintToString(warnings);
    EXPECT_TRUE(has(warnings[0], "write legend below web")) << warnings[0];
    auto in_view = [](const std::string& line) {
        return parse("model { a = system \"A\" }\nview v {\n  include *\n  " + line + "\n}\n");
    };
    // Keys it does not draw, a note's or box's among them.
    for (const std::string key :
        { "shape hexagon", "bold true", "align right", "verticalAlign bottom" }) {
        const auto look = in_view("legend { " + key + " }");
        ASSERT_EQ(test::warnings(look).size(), 1u) << key;
        EXPECT_TRUE(has(test::warnings(look)[0], "A legend does not draw"))
            << test::warnings(look)[0];
    }
    // A text: a legend has none.
    const auto text = test::errors(in_view("legend \"Key\""));
    ASSERT_EQ(text.size(), 1u);
    EXPECT_EQ(text[0], "A legend has no text: it lists what the view draws");
    // An anchor left unfinished is not taken for the legend's name.
    for (const std::string line :
        { "legend below", "legend left", "legend right a", "legend at", "legend k at" }) {
        EXPECT_FALSE(test::errors(in_view(line)).empty()) << line;
    }
    const auto left = test::errors(in_view("legend left a"));
    ASSERT_FALSE(left.empty());
    EXPECT_TRUE(has(left[0], "Expected of and an element")) << left[0];
    // fontStyle is read for its italic; a legend draws no bold, and a weight's synonyms are not
    // offered.
    for (const std::string bits : { "2", "3", "6", "1", "4", "5", "0" }) {
        const auto parsed = in_view("legend { fontStyle " + bits + " }");
        const auto& decorations = view_v(parsed).decorations;
        ASSERT_EQ(decorations.size(), 1u) << bits;
        const bool italic = bits == "2" || bits == "3" || bits == "6";
        const std::string* drawn
            = decorations[0].style ? decorations[0].style->find("italic") : nullptr;
        EXPECT_EQ(drawn != nullptr, italic) << bits;
        EXPECT_FALSE(decorations[0].style && decorations[0].style->find("fontStyle")) << bits;
        const auto warned = test::warnings(parsed);
        ASSERT_EQ(warned.size(), 1u) << bits;
        EXPECT_TRUE(has(warned[0], italic ? "write italic true" : "delete it"))
            << bits << ": " << warned[0];
        EXPECT_FALSE(has(warned[0], "fontStyle 4")) << warned[0];
    }
    for (const std::string key : { "weight 700", "fontWeight bold" }) {
        const auto weight = test::warnings(in_view("legend { " + key + " }"));
        ASSERT_EQ(weight.size(), 1u) << key;
        EXPECT_FALSE(has(weight[0], "bold")) << weight[0];
    }
    const auto string_italic = test::errors(in_view("legend style \"fontStyle=3;fillColor=#fff\""));
    ASSERT_EQ(string_italic.size(), 1u);
    EXPECT_TRUE(has(string_italic[0], "write `{ italic true fill \"#fff\" }`")) << string_italic[0];
    for (const std::string bits : { "1", "4", "5" }) {
        const auto string_bold = test::errors(in_view("legend style \"fontStyle=" + bits + "\""));
        ASSERT_EQ(string_bold.size(), 1u);
        EXPECT_TRUE(has(string_bold[0], "delete the style string")) << string_bold[0];
    }
    // A look string shows the block to write, as on a note.
    const auto string = test::errors(in_view("legend style \"fill=#fff\""));
    ASSERT_EQ(string.size(), 1u);
    EXPECT_TRUE(has(string[0], "write `{ fill \"#fff\" }`")) << string[0];
    // Two of one name.
    const auto twice
        = parse("model { a = system \"A\" }\nview v {\n  legend k\n  legend k at 0, 0\n}\n");
    ASSERT_EQ(test::errors(twice).size(), 1u);
    EXPECT_TRUE(has(test::errors(twice)[0], "Duplicate decoration \"k\""));
}

TEST(LegendSyntax, Completes)
{
    auto at = [&](const std::string& insert) {
        std::string src = kSource;
        const auto pos = src.rfind("}\n");
        src.insert(pos, insert);
        const auto parsed = parse(src);
        std::vector<std::string> labels;
        for (const auto& c : lsp::completions(src, pos + insert.size(), parsed)) {
            labels.push_back(c.label);
        }
        return labels;
    };
    auto contains = [](const std::vector<std::string>& labels, std::string_view label) {
        return std::ranges::find(labels, label) != labels.end();
    };
    EXPECT_TRUE(contains(at("  "), "legend"));
    EXPECT_TRUE(contains(at("  legend "), "below"));
    EXPECT_TRUE(contains(at("  legend key "), "right of"));
    EXPECT_TRUE(contains(at("  legend below "), "web")); // as the view of shop names it
    // Its look's keys are its own, not a note's.
    const auto keys = at("  legend { ");
    EXPECT_TRUE(contains(keys, "fontColor"));
    EXPECT_FALSE(contains(keys, "bold"));
    EXPECT_TRUE(contains(at("  note \"x\" { "), "bold"));
    // Also with its block on the next line.
    EXPECT_FALSE(contains(at("  legend\n    { "), "bold"));
}

TEST(LegendSyntax, IsAKeyword)
{
    const std::string text = "view v {\n  legend below a\n}";
    bool found = false;
    for (const auto& t : highlight(text)) {
        if (text.substr(t.from, t.to - t.from) == "legend") {
            found = true;
            EXPECT_EQ(token_kind_name(t.kind), "keyword");
        }
    }
    EXPECT_TRUE(found);
}

} // namespace legend_test
