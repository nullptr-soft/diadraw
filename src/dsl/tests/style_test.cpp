// `style` blocks, built-in and user-defined themes: syntax, lowering, print, JSON, rendering and
// completion.

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <map>

#include "diadraw/dsl/json.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/lsp/features.hpp"
#include "diadraw/model/json.hpp"
#include "diadraw/render/display_list.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace style_test {

using namespace dd;

namespace {

    /// The built-in themes in the order `theme_names()` lists them.
    const std::vector<std::string> kBuiltInThemes { "default", "dark", "mono", "ocean", "forest",
        "sunset", "lavender", "sand", "graphite", "pastel", "vivid", "contrast", "blueprint",
        "midnight", "aurora", "ember", "terminal", "drawio" };

    /// The built-in themes as the "Unknown theme" warning lists them.
    std::string built_in_list()
    {
        std::string out;
        for (const auto& n : kBuiltInThemes) {
            out += (out.empty() ? "" : ", ") + n;
        }
        return out;
    }

    const char* const kStyled = R"(theme dark

style * {
  fontSize 14
}

style container {
  fill "#438dd5"
  stroke "#3c7fc0"
}

style tag "external" {
  fill "#999999"
  dashed true
}

style relationship tag "async" {
  dashed true
  endArrow open
}

model {
  user = person "User"
  shop = system "Shop" {
    web = container "Web"
    db = container "DB" tag "external"
  }
  pay = system "Payments" tag "external"
  user -> shop.web "browses"
  shop.web -> pay "charges" tag "async"
}

view all {
  include *
  layout fixed
  pin user at 0, 0
  pin shop at 0, 120
  pin pay at 300, 120
}

view light of shop {
  include *
  layout fixed
  theme default
  pin web at 0, 0
  pin db at 200, 0
}
)";

    std::vector<std::string> messages(const dsl::ParseResult& r)
    {
        std::vector<std::string> out;
        for (const auto& d : r.diagnostics) {
            out.push_back(d.message);
        }
        return out;
    }

    using dd::test::render;
    using dd::test::theme_node;

    using dd::test::item_svg;

    bool has(const std::string& haystack, const std::string& needle)
    {
        return haystack.find(needle) != std::string::npos;
    }

    std::vector<std::string> labels(const std::vector<lsp::Completion>& items)
    {
        std::vector<std::string> out;
        for (const auto& c : items) {
            out.push_back(c.label);
        }
        return out;
    }

    bool contains(const std::vector<std::string>& v, const std::string& s)
    {
        return std::find(v.begin(), v.end(), s) != v.end();
    }

} // namespace

TEST(Styles, LowersStyleBlocksAndThemes)
{
    auto r = dsl::parse(kStyled);
    EXPECT_TRUE(r.diagnostics.empty()) << (r.diagnostics.empty() ? "" : r.diagnostics[0].message);
    const Model& m = r.model;
    EXPECT_EQ(m.theme, "dark");
    ASSERT_EQ(m.styles.size(), 4u);
    EXPECT_EQ(m.styles[0].target, StyleTarget::Elements);
    EXPECT_FALSE(m.styles[0].kind);
    EXPECT_EQ(*m.styles[0].style.find("fontSize"), "14");
    EXPECT_EQ(m.styles[1].kind, "container");
    EXPECT_EQ(*m.styles[1].style.find("fill"), "#438dd5");
    EXPECT_EQ(m.styles[2].tag, "external");
    EXPECT_EQ(*m.styles[2].style.find("dashed"), "1"); // `true` is stored as draw.io's 1
    EXPECT_EQ(m.styles[3].target, StyleTarget::Relationships);
    EXPECT_EQ(m.styles[3].tag, "async");
    EXPECT_EQ(*m.styles[3].style.find("endArrow"), "open");
    EXPECT_FALSE(m.views.find("all")->theme);
    EXPECT_EQ(m.views.find("light")->theme, "default");
    ASSERT_EQ(r.source_map.styles.size(), 4u);
    EXPECT_TRUE(r.source_map.theme);
    EXPECT_TRUE(r.source_map.views.at("light").theme);
}

TEST(Styles, CombinesKindAndTagSelectors)
{
    auto r = dsl::parse("style container tag \"legacy\" { stroke \"#f00\" }\nmodel { a = container "
                        "\"A\" tag \"legacy\" }\n");
    EXPECT_TRUE(r.diagnostics.empty());
    ASSERT_EQ(r.model.styles.size(), 1u);
    EXPECT_EQ(r.model.styles[0].kind, "container");
    EXPECT_EQ(r.model.styles[0].tag, "legacy");
    EXPECT_EQ(dsl::print_style_rule(r.model.styles[0]),
        "style container tag \"legacy\" {\n  stroke \"#f00\"\n}");
}

TEST(Styles, ReportsUnknownThemesAndRepeatedThemes)
{
    auto r = dsl::parse(
        "theme neon\ntheme dark\nmodel { a = process }\nview v {\n  include *\n  theme sepia\n}\n");
    auto m = messages(r);
    ASSERT_EQ(m.size(), 3u);
    EXPECT_EQ(m[0], "Unknown theme \"neon\" (themes: " + built_in_list() + ")");
    EXPECT_EQ(m[1], "The theme is already set; the last `theme` wins");
    EXPECT_EQ(m[2], "Unknown theme \"sepia\" (themes: " + built_in_list() + ")");
    EXPECT_EQ(r.diagnostics[0].severity, dsl::Severity::Warning);
    EXPECT_EQ(r.model.theme, "dark");
}

TEST(Styles, RecoversFromErrorsInsideAStyleBlock)
{
    auto r = dsl::parse("style person {\n  fill\n  stroke \"#000\"\n}\nmodel { a = person }\n");
    // `fill` takes the next line's key as its value, and the value after it is an error.
    const auto error
        = std::ranges::find(r.diagnostics, dsl::Severity::Error, &dsl::Diagnostic::severity);
    ASSERT_NE(error, r.diagnostics.end());
    EXPECT_EQ(error->line, 3);
    EXPECT_TRUE(r.model.elements.contains("a"));
    ASSERT_EQ(r.model.styles.size(), 1u);
}

TEST(Styles, ThemeAndStyleStayOrdinaryNamesInTheModel)
{
    auto r = dsl::parse("model {\n  theme = component \"Theme\"\n  style = component \"Style\"\n  "
                        "theme -> style\n}\n");
    EXPECT_TRUE(r.diagnostics.empty());
    EXPECT_TRUE(r.model.elements.contains("theme"));
    EXPECT_TRUE(r.model.elements.contains("style"));
    EXPECT_TRUE(r.model.styles.empty());
}

TEST(Styles, PrintsCanonicallyAndRoundTrips)
{
    auto r = dsl::parse(kStyled);
    std::string printed = dsl::print(r.model);
    EXPECT_EQ(
        printed.rfind("theme dark\n\nstyle * {\n  fontSize 14\n}\n\nstyle container {\n", 0), 0u)
        << printed;
    EXPECT_TRUE(has(printed, "style tag \"external\" {\n  fill \"#999999\"\n  dashed true\n}"));
    EXPECT_TRUE(
        has(printed, "style relationship tag \"async\" {\n  dashed true\n  endArrow open\n}"));
    EXPECT_TRUE(has(printed, "  layout fixed\n  theme default\n"));
    auto again = dsl::parse(printed);
    EXPECT_TRUE(again.diagnostics.empty());
    EXPECT_TRUE(again.model == r.model);
    EXPECT_EQ(dsl::print(again.model), printed);
    EXPECT_EQ(dsl::print_style_value("12.5"), "12.5");
    EXPECT_EQ(dsl::print_style_value("open"), "open");
    EXPECT_EQ(dsl::print_style_value("6 4"), "\"6 4\"");
    EXPECT_EQ(dsl::print_style_value(""), "\"\"");
}

TEST(Styles, SurviveJson)
{
    auto r = dsl::parse(kStyled);
    Json j = to_json(r.model);
    ASSERT_TRUE(j.get("styles"));
    EXPECT_EQ(j.get("theme")->as_string(), "dark");
    auto back = dd::test::ok(model_from_json(j));
    EXPECT_TRUE(back == r.model);
    // Documents without styles keep their JSON shape.
    Json plain = to_json(dsl::parse("model { a = process }").model);
    EXPECT_FALSE(plain.get("styles"));
    EXPECT_FALSE(plain.get("theme"));
}

TEST(Styles, TheSourceMapsJsonSaysWhereBlocksAndThemeStatementsAre)
{
    // The comment's letter is two bytes and one UTF-16 unit, so every offset is one less than
    // its byte.
    const std::string text = "// \u00c4\ntheme dark\nstyle database {\n  fill teal\n}\n"
                             "style tag \"external\" { dashed true }\n"
                             "model { a = database tag \"external\" }\n"
                             "view plain { include * }\nview light {\n  include *\n"
                             "  theme default\n}\n";
    auto r = test::parse_clean(text);
    const Json map = dsl::source_map_json(r.source_map, text);
    // The text a span of the JSON covers: every offset is one less than its byte.
    auto covered = [&](const Json* span) { return test::span_text(text, span, 1); };
    EXPECT_EQ(covered(map.get("theme")), "theme dark");
    // One entry per rule of the model, in its order.
    ASSERT_TRUE(map.get("styles"));
    const auto& styles = map.get("styles")->as_array();
    ASSERT_EQ(styles.size(), r.model.styles.size());
    ASSERT_EQ(styles.size(), 2u);
    EXPECT_EQ(covered(styles[0].get("decl")), "style database {\n  fill teal\n}");
    EXPECT_EQ(covered(styles[0].get("selector")), "database");
    EXPECT_EQ(covered(styles[0].get("body")), "{\n  fill teal\n}");
    EXPECT_EQ(covered(styles[1].get("decl")), "style tag \"external\" { dashed true }");
    EXPECT_EQ(covered(styles[1].get("selector")), "tag \"external\"");
    // A view's own theme statement, and none for a view without one.
    ASSERT_TRUE(map.get("views"));
    ASSERT_TRUE(map.get("views")->get("light"));
    EXPECT_EQ(covered(map.get("views")->get("light")->get("theme")), "theme default");
    ASSERT_TRUE(map.get("views")->get("plain"));
    EXPECT_FALSE(map.get("views")->get("plain")->get("theme"));
    // Of several `theme` statements, the span is of the one that sets the document's theme: a
    // later one, unless it names no known theme and an earlier one does.
    const std::string twice = "theme dark\ntheme ocean\nmodel { a = process }\n";
    auto again = dsl::parse(twice);
    EXPECT_EQ(again.model.theme, "ocean");
    EXPECT_EQ(test::span_text(twice, dsl::source_map_json(again.source_map, twice).get("theme")),
        "theme ocean");
    const std::string unknown = "theme dark\ntheme nosuch\nmodel { a = process }\n";
    auto kept = dsl::parse(unknown);
    EXPECT_EQ(kept.model.theme, "dark");
    EXPECT_EQ(test::span_text(unknown, dsl::source_map_json(kept.source_map, unknown).get("theme")),
        "theme dark");
    // A block that cannot be read gives neither a rule nor an entry, so the block after it still
    // pairs with its rule.
    const std::string broken = "style 123 { fill teal }\nstyle database { fill teal }\n"
                               "model { a = database }\n";
    auto partly = dsl::parse(broken);
    // The one thing wrong is the first block's selector.
    ASSERT_EQ(partly.diagnostics.size(), 1u);
    EXPECT_EQ(partly.diagnostics[0].line, 1);
    EXPECT_EQ(partly.diagnostics[0].column, 7);
    const Json rest = dsl::source_map_json(partly.source_map, broken);
    ASSERT_EQ(partly.model.styles.size(), 1u);
    EXPECT_EQ(partly.model.styles[0].kind, "database");
    ASSERT_TRUE(rest.get("styles"));
    ASSERT_EQ(rest.get("styles")->as_array().size(), 1u);
    EXPECT_EQ(test::span_text(broken, rest.get("styles")->as_array()[0].get("decl")),
        "style database { fill teal }");
    EXPECT_EQ(
        test::span_text(broken, rest.get("styles")->as_array()[0].get("selector")), "database");
    // A document without them keeps the JSON it had.
    const std::string plain = "model { a = process }\nview v { include * }\n";
    const Json bare = dsl::source_map_json(dsl::parse(plain).source_map, plain);
    EXPECT_FALSE(bare.get("styles"));
    EXPECT_FALSE(bare.get("theme"));
    EXPECT_FALSE(bare.get("views")->get("v")->get("theme"));
}

TEST(Styles, RulesApplyByKindThenTagAndTheBlockThatNamesAnItemWins)
{
    auto r = dsl::parse(R"(style * { stroke "#111111" }
style process { fill "#222222" stroke "#333333" }
style tag "hot" { fill "#ff0000" }
style c { fill "#00ff00" }
model {
  a = process "A"
  b = process "B" tag "hot"
  c = process "C" tag "hot"
  d = decision "D"
}
)");
    const auto& rules = r.model.styles;
    auto style_of = [&](const char* id) { return rule_style(rules, *r.model.elements.find(id)); };
    EXPECT_EQ(*style_of("a").find("fill"), "#222222");
    EXPECT_EQ(*style_of("a").find("stroke"), "#333333"); // the kind beats `*`
    EXPECT_EQ(*style_of("b").find("fill"), "#ff0000"); // the tag beats the kind
    EXPECT_EQ(*style_of("d").find("stroke"), "#111111");
    EXPECT_FALSE(style_of("d").find("fill"));

    std::string svg = render(with_default_view(r.model), kDefaultViewId);
    EXPECT_TRUE(has(item_svg(svg, "dd-node", "a"), "fill=\"#222222\" stroke=\"#333333\""));
    EXPECT_TRUE(has(item_svg(svg, "dd-node", "b"), "fill=\"#ff0000\" stroke=\"#333333\""));
    EXPECT_TRUE(has(item_svg(svg, "dd-node", "c"), "fill=\"#00ff00\" stroke=\"#333333\""));
    // A style block keeps the theme's look for what it does not set: text colour and bold labels.
    EXPECT_TRUE(has(item_svg(svg, "dd-node", "d"), "fill=\"#fef9c3\" stroke=\"#111111\""));
    EXPECT_TRUE(has(item_svg(svg, "dd-node", "d"), "font-weight=\"600\""));
}

TEST(Styles, RendersThemesAndRelationshipRules)
{
    auto r = dsl::parse(kStyled);
    std::string dark = render(r.model, "all");
    EXPECT_TRUE(has(dark, "class=\"dd-background\""));
    EXPECT_TRUE(has(dark, "fill=\"#0f172a\"/>")); // dark background
    EXPECT_TRUE(has(item_svg(dark, "dd-node", "user"), "fill=\"#1e40af\"")); // dark person
    EXPECT_TRUE(has(item_svg(dark, "dd-node", "pay"), "fill=\"#999999\"")); // tag rule
    EXPECT_TRUE(has(item_svg(dark, "dd-node", "pay"), "stroke-dasharray=\"6 4\""));
    EXPECT_TRUE(has(item_svg(dark, "dd-node", "pay"), "font-size=\"14\"")); // `*` rule
    std::string async = item_svg(dark, "dd-edge", "shop.web-&gt;pay");
    EXPECT_TRUE(has(async, "stroke=\"#94a3b8\"")); // dark edge colour
    EXPECT_TRUE(has(async, "stroke-dasharray=\"6 4\""));
    EXPECT_TRUE(has(async, "marker-end=\"url(#dd-m-open-f-94a3b8)\""));
    EXPECT_FALSE(has(item_svg(dark, "dd-edge", "user-&gt;shop.web"), "stroke-dasharray"));

    // The view's own theme wins over the document's.
    std::string light = render(r.model, "light");
    EXPECT_TRUE(has(light, "fill=\"#ffffff\"/>"));
    EXPECT_TRUE(has(item_svg(light, "dd-node", "shop.web"), "fill=\"#438dd5\" stroke=\"#3c7fc0\""));
}

TEST(Styles, RelationshipEndsHaveTheirOwnShapes)
{
    auto r = dsl::parse(R"(theme drawio
model {
  a = process "A"
  b = process "B"
  c = process "C"
  d = process "D"
  a_b = a -> b prop "drawio.id" "d2"
  a_c = a -> c prop "drawio.id" "d3"
  a_d = a -> d prop "drawio.id" "d4"
}
view v {
  include *
  layout fixed
  pin a at 0, 0
  pin b at 300, 0
  pin c at 300, 150
  pin d at 300, 300
}
style a_b { startArrow ERmandOne endArrow ERzeroToMany }
style a_c { endArrow cross startArrow halfCircle }
style a_d { endArrow box endFill false }
)");
    std::string svg = render(r.model, "v");
    // Crow's foot ends: the two-symbol ones get a box twice as long.
    EXPECT_TRUE(
        has(svg, "<marker id=\"dd-m-ERmandOne-f-000000-s\" viewBox=\"0 0 10 10\" refX=\"9\""));
    EXPECT_TRUE(has(svg,
        "<marker id=\"dd-m-ERzeroToMany-f-000000\" viewBox=\"0 0 20 10\" refX=\"19\" refY=\"5\" "
        "markerWidth=\"14\" markerHeight=\"7\" orient=\"auto\"><circle"));
    EXPECT_TRUE(has(svg, "<path d=\"M19,0 L12,5 L19,10\""));
    EXPECT_TRUE(has(svg, "<marker id=\"dd-m-cross-f-000000\""));
    EXPECT_TRUE(has(svg, "<marker id=\"dd-m-halfCircle-f-000000-s\""));
    // A hollow square is filled with the theme's surface.
    EXPECT_TRUE(has(svg, "<path d=\"M1,1 H9 V9 H1 z\" fill=\"#ffffff\" stroke=\"#000000\"/>"));
}

TEST(Styles, EndsThatAlreadyHadAShapeAreDrawnAsBefore)
{
    // Values with a shape before these ends were added, and the approximations kept for draw.io's
    // other names, write exactly what they wrote.
    auto marker = [](const std::string& value) {
        Style style { { "endArrow", value }, { "stroke", "#000000" } };
        std::string svg = line_sample_svg(style, 60, 20);
        auto at = svg.find("<marker");
        return svg.substr(at, svg.find("</marker>") - at);
    };
    EXPECT_EQ(marker("classic"),
        "<marker id=\"dd-m-classic-f-000000\" viewBox=\"0 0 10 10\" refX=\"9\" refY=\"5\" "
        "markerWidth=\"7\" markerHeight=\"7\" orient=\"auto\"><path d=\"M0,0 L10,5 L0,10 z\" "
        "fill=\"#000000\" stroke=\"#000000\"/>");
    EXPECT_EQ(marker("open"),
        "<marker id=\"dd-m-open-f-000000\" viewBox=\"0 0 10 10\" refX=\"9\" refY=\"5\" "
        "markerWidth=\"7\" markerHeight=\"7\" orient=\"auto\"><path d=\"M1,1 L9,5 L1,9\" "
        "fill=\"none\" stroke=\"#000000\" stroke-width=\"1.4\"/>");
    EXPECT_EQ(marker("dash"),
        "<marker id=\"dd-m-dash-f-000000\" viewBox=\"0 0 10 10\" refX=\"9\" refY=\"5\" "
        "markerWidth=\"7\" markerHeight=\"7\" orient=\"auto\"><path d=\"M2,9 L6,1\" "
        "fill=\"none\" stroke=\"#000000\" stroke-width=\"1.4\"/>");
    EXPECT_TRUE(has(marker("diamond"),
        "><path d=\"M0,5 L5,1 L10,5 L5,9 z\" fill=\"#000000\" stroke=\"#000000\"/>"));
    EXPECT_TRUE(has(marker("oval"),
        "><circle cx=\"5\" cy=\"5\" r=\"4\" fill=\"#000000\" stroke=\"#000000\"/>"));
    {
        // Hollow, and at the start.
        Style style { { "startArrow", "block" }, { "startFill", "0" }, { "endArrow", "none" },
            { "stroke", "#000000" } };
        EXPECT_TRUE(has(line_sample_svg(style, 60, 20),
            "<marker id=\"dd-m-block-o-000000-s\" viewBox=\"0 0 10 10\" refX=\"9\" refY=\"5\" "
            "markerWidth=\"7\" "
            "markerHeight=\"7\" orient=\"auto-start-reverse\"><path d=\"M0,0 L10,5 L0,10 z\" "
            "fill=\"#ffffff\" "
            "stroke=\"#000000\"/></marker>"));
    }
    EXPECT_TRUE(has(marker("circle"), "dd-m-oval-f-"));
    EXPECT_TRUE(has(marker("ERunknown"), "dd-m-open-f-"));
    EXPECT_TRUE(has(marker("diamondThin"), "dd-m-diamond-f-"));
    EXPECT_TRUE(has(marker("whatever"), "dd-m-classic-f-"));
}

TEST(Styles, RelationshipLineStyles)
{
    auto r = dsl::parse(R"(theme drawio
model {
  a = process "A"
  b = process "B"
  c = process "C"
  d = process "D"
  e = process "E"
  a_b = a -> b prop "drawio.id" "d5"
  a_c = a -> c prop "drawio.id" "d6"
  a_d = a -> d prop "drawio.id" "d7"
  a_e = a -> e prop "drawio.id" "d8"
}
view v {
  include *
  layout fixed
  pin a at 0, 0
  pin b at 300, 100
  pin c at 300, 200
  pin d at 300, 0
  pin e at 300, 300
  route a -> b via 150, 30 150, 130
  route a -> c via 170, 30 170, 230
}
style a_b { curved true }
style a_c { rounded true }
style a_d { double true strokeWidth 2 }
style a_e { dashed true dashPattern "1 3" }
)");
    std::string svg = render(r.model, "v");
    std::string curved = item_svg(svg, "dd-edge", "a_b");
    EXPECT_TRUE(has(curved, " Q150,30 150,80 Q150,130 ")) << curved;
    std::string rounded = item_svg(svg, "dd-edge", "a_c");
    EXPECT_TRUE(has(rounded, " Q170,30 170,40 L170,220 Q170,230 ")) << rounded;
    // Two lines with the background between them; the ends keep the plain width's size.
    std::string twin = item_svg(svg, "dd-edge", "a_d");
    EXPECT_TRUE(has(twin, "stroke=\"#000000\" stroke-width=\"6\"/>")) << twin;
    EXPECT_TRUE(has(twin, "stroke=\"#ffffff\" stroke-width=\"2\"/>")) << twin;
    EXPECT_TRUE(has(twin, "stroke=\"none\" stroke-width=\"2\" marker-end=")) << twin;
    EXPECT_TRUE(has(item_svg(svg, "dd-edge", "a_e"), "stroke-dasharray=\"1 3\""));
}

TEST(Styles, ElementOutlinesTakeADashPattern)
{
    auto r = dsl::parse(R"(theme drawio
model {
  a = process "A" tag "a" prop "drawio.id" "d9"
  b = process "B" tag "b" prop "drawio.id" "d10"
  c = process "C" tag "c" prop "drawio.id" "d11"
}
view v {
  include *
  box frame around a b { dashPattern "8 3 1 3" }
}
style tag "a" { dashed true dashPattern "1 3" }
style tag "b" { dashed true }
style tag "c" { dashPattern "1 3" }
)");
    std::string svg = render(r.model, "v");
    EXPECT_TRUE(has(item_svg(svg, "dd-node", "a"), "stroke-dasharray=\"1 3\""));
    // draw.io's own dashes: 3 on, 3 off.
    EXPECT_TRUE(has(item_svg(svg, "dd-node", "b"), "stroke-dasharray=\"3 3\""));
    // A pattern on a solid outline does not dash it.
    EXPECT_FALSE(has(item_svg(svg, "dd-node", "c"), "stroke-dasharray"));
    // A box is dashed unless it says otherwise, so its pattern shows.
    EXPECT_TRUE(has(svg, "stroke-dasharray=\"8 3 1 3\"")) << svg;
}

TEST(Styles, LineStylesSurviveOddRoutes)
{
    auto r = dsl::parse(R"(model {
  a = process "A"
  b = process "B"
  c = process "C"
  ab = a -> b
  ac = a -> c
}
view v {
  include *
  layout fixed
  pin a at 0, 0
  pin b at 300, 200
  pin c at 300, 0
  route ab via 150, 30 150, 30 150, 230
}
style ab { rounded true }
style ac { curved true rounded true }
)");
    std::string svg = render(r.model, "v");
    // A bend point given twice is a corner of no length: drawn as a plain point, never NaN.
    std::string twice = item_svg(svg, "dd-edge", "ab");
    EXPECT_FALSE(has(twice, "NaN")) << twice;
    EXPECT_TRUE(has(twice, " L150,30 ")) << twice;
    // A straight line has no corner to curve or round.
    std::string straight = item_svg(svg, "dd-edge", "ac");
    EXPECT_FALSE(has(straight, " Q")) << straight;
}

TEST(Styles, NativeDrawingsShowStartMarkersOnCurves)
{
    // The first segment is a curve whose first control point is the vertex itself, after a stray
    // move: the start marker still turns along the line.
    auto list = draw::display_list_from_svg(
        R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="60" height="20" viewBox="0 0 60 20"><defs>)svg"
        R"svg(<marker id="m" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" orient="auto-start-reverse">)svg"
        R"svg(<path d="M0,0 L10,5 L0,10 z" fill="#000"/></marker></defs>)svg"
        R"svg(<path d="M0,0 M10,10 Q10,10 50,10" fill="none" stroke="#000" marker-start="url(#m)"/></svg>)svg");
    ASSERT_TRUE(list);
    std::vector<draw::Matrix> turns;
    for (const auto& item : list->items) {
        if (item.kind == draw::Item::Transform) {
            turns.push_back(item.matrix);
        }
    }
    ASSERT_EQ(turns.size(), 1u);
    EXPECT_NEAR(
        turns[0].a, -0.7, 1e-9); // half a turn (at the 7/10 scale): pointing left, out of the line
    EXPECT_NEAR(turns[0].b, 0, 1e-9);
}

TEST(Styles, NativeDrawingsDrawASharedMarkerForEachLineItEnds)
{
    // One marker ends two lines of different diagram items and widths: it is read once, but each
    // copy belongs to its own line, at that line's place and scale.
    auto list = draw::display_list_from_svg(
        R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="100" height="40" viewBox="0 0 100 40"><defs>)svg"
        R"svg(<marker id="m" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" orient="auto">)svg"
        R"svg(<path d="M0,0 L10,5 L0,10 z" fill="#000"/></marker></defs>)svg"
        R"svg(<g class="dd-edge" data-id="a"><path d="M0,10 L50,10" stroke="#000" marker-end="url(#m)"/></g>)svg"
        R"svg(<g class="dd-edge" data-id="b"><path d="M0,30 L90,30" stroke="#000" stroke-width="2" )svg"
        R"svg(marker-end="url(#m)"/></g></svg>)svg");
    ASSERT_TRUE(list);
    std::vector<std::pair<std::string, draw::Matrix>> turns;
    std::vector<std::string> heads;
    for (const auto& item : list->items) {
        if (item.kind == draw::Item::Transform) {
            turns.emplace_back(item.owner, item.matrix);
        }
        if (item.kind == draw::Item::Path && item.paint.fill && !item.paint.stroke) {
            heads.push_back(item.owner);
        }
    }
    ASSERT_EQ(turns.size(), 2u);
    EXPECT_EQ(turns[0].first, "a");
    EXPECT_EQ(turns[1].first, "b");
    EXPECT_NEAR(turns[0].second.a, 0.7, 1e-9);
    EXPECT_NEAR(turns[1].second.a, 1.4, 1e-9); // twice the stroke width, twice the size
    // The vertex less refX/refY (9, 5) at each scale.
    EXPECT_NEAR(turns[0].second.e, 50 - 9 * 0.7, 1e-9);
    EXPECT_NEAR(turns[0].second.f, 10 - 5 * 0.7, 1e-9);
    EXPECT_NEAR(turns[1].second.e, 90 - 9 * 1.4, 1e-9);
    EXPECT_NEAR(turns[1].second.f, 30 - 5 * 1.4, 1e-9);
    EXPECT_EQ(heads, (std::vector<std::string> { "a", "b" }));
}

TEST(Styles, NativeDrawingsStopAtAMarkerThatEndsItsOwnContent)
{
    // A marker whose own path ends in it again is drawn once, instead of recursing for ever.
    auto list = draw::display_list_from_svg(
        R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="60" height="20" viewBox="0 0 60 20"><defs>)svg"
        R"svg(<marker id="m" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" orient="auto">)svg"
        R"svg(<path d="M0,0 L10,5" stroke="#000" marker-end="url(#m)"/></marker></defs>)svg"
        R"svg(<path d="M0,10 L50,10" stroke="#000" marker-end="url(#m)"/></svg>)svg");
    ASSERT_TRUE(list);
    std::size_t paths = 0;
    for (const auto& item : list->items) {
        paths += item.kind == draw::Item::Path;
    }
    EXPECT_EQ(paths, 2u); // the line and the marker's own path; the marker inside it draws nothing
}

TEST(Styles, NativeDrawingsShowStartMarkersToo)
{
    Style style { { "startArrow", "block" }, { "endArrow", "block" }, { "stroke", "#000000" } };
    auto list = draw::display_list_from_svg(line_sample_svg(style, 100, 20));
    ASSERT_TRUE(list);
    // Each end is drawn in a transform turned along the line: the start one half a turn round.
    std::vector<draw::Matrix> turns;
    for (const auto& item : list->items) {
        if (item.kind == draw::Item::Transform) {
            turns.push_back(item.matrix);
        }
    }
    ASSERT_EQ(turns.size(), 2u);
    EXPECT_LT(turns[0].a, 0); // the start points left, out of the line
    EXPECT_GT(turns[1].a, 0); // the end points right
    // The vertex at x=4, less refX scaled by the line's width: 1, as draw.io draws a styled line.
    EXPECT_NEAR(turns[0].e, 10.3, 0.01);
    EXPECT_NEAR(turns[1].e, 89.7, 0.01);
}

TEST(Styles, RestyleContainerBoundaries)
{
    auto r = dsl::parse(R"(style system { stroke "#ff00ff" fontColor "#00ffff" dashed false }
model {
  s = system "S" { a = container "A" }
}
view v { include s s.a }
)");
    std::string svg = render(r.model, "v");
    std::string boundary = item_svg(svg, "dd-node", "s");
    EXPECT_TRUE(has(boundary, "fill=\"none\" stroke=\"#ff00ff\" stroke-width=\"1.25\"/>"));
    EXPECT_TRUE(has(boundary, "fill=\"#00ffff\""));
}

TEST(Styles, OnlyKnownThemesArePickedAndUnknownOnesFallBack)
{
    auto names = theme_names();
    EXPECT_EQ(names, kBuiltInThemes);
    EXPECT_EQ(find_theme("dark")->background, "#0f172a");
    EXPECT_FALSE(find_theme("neon"));
    ResolvedView v;
    v.theme = "neon";
    EXPECT_EQ(theme_for(v).name, "default");
    v.theme = "mono";
    EXPECT_EQ(theme_for(v).name, "mono");
}

namespace {

    /// WCAG relative luminance of `#rrggbb`.
    double luminance(const std::string& hex)
    {
        auto channel = [&](std::size_t at) {
            double c = std::stoi(hex.substr(at, 2), nullptr, 16) / 255.0;
            return c <= 0.03928 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
        };
        return 0.2126 * channel(1) + 0.7152 * channel(3) + 0.0722 * channel(5);
    }

    /// WCAG contrast ratio of two `#rrggbb` colours.
    double contrast(const std::string& a, const std::string& b)
    {
        double la = luminance(a), lb = luminance(b);
        return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
    }

} // namespace

TEST(Styles, BuiltInThemesKeepTextReadable)
{
    for (const auto& name : theme_names()) {
        const Theme& t = *find_theme(name);
        SCOPED_TRACE(name);
        // `default`'s white container and external labels and `dark`'s divider labels are below
        // 4.5:1, and `mono` is for print; PlainElementsAreReadableAndApartFromGrey checks the plain
        // elements of the first two.
        if (name == "default" || name == "dark" || name == "mono") {
            continue;
        }
        for (const auto* text : { &t.edge_text, &t.boundary_text, &t.label_text }) {
            EXPECT_GE(contrast(*text, t.background), 4.5) << *text << " on " << t.background;
        }
        // `edge` is also the ink of sequence frame, separator and `ref` labels on the background.
        EXPECT_GE(contrast(t.edge, t.background), 4.5) << t.edge << " on " << t.background;
        EXPECT_GE(contrast(t.edge, t.divider_fill), 4.5)
            << "divider label " << t.edge << " on " << t.divider_fill;
        for (const auto& rule : t.rules) {
            if (rule.target != StyleTarget::Elements) {
                continue;
            }
            std::vector<std::string> tags;
            if (rule.tag) {
                tags.push_back(*rule.tag);
            }
            const NodeStyle n = theme_node(t, rule.kind.value_or(""), tags);
            EXPECT_GE(contrast(n.text, n.fill), 4.5)
                << rule.kind.value_or("*") << " " << rule.tag.value_or("");
        }
    }
}

TEST(Styles, PlainElementsAreReadableAndApartFromGrey)
{
    for (const char* name : { "default", "dark" }) {
        const Theme& t = *find_theme(name);
        SCOPED_TRACE(name);
        const NodeStyle plain = theme_node(t, "", { });
        EXPECT_GE(contrast(plain.text, plain.fill), 4.5) << plain.text << " on " << plain.fill;
        EXPECT_GE(contrast(plain.stroke, t.background), 3.0)
            << plain.stroke << " on " << t.background;
        // The `grey` tag has to show on a plain element, which is grey too.
        const NodeStyle grey = theme_node(t, "", { "grey" });
        EXPECT_GE(contrast(grey.stroke, plain.stroke), 1.5)
            << grey.stroke << " against " << plain.stroke;
        EXPECT_GE(contrast(grey.fill, plain.fill), 1.1) << grey.fill << " against " << plain.fill;
    }
}

TEST(Styles, CompletesThemesSelectorsKeysAndValues)
{
    auto at_end = [](const std::string& text) {
        auto r = dsl::parse(text);
        return labels(lsp::completions(text, text.size(), r, nullptr));
    };
    auto at_marker = [](std::string text) {
        auto at = text.find('|');
        text.erase(at, 1);
        auto r = dsl::parse(text);
        return labels(lsp::completions(text, at, r, nullptr));
    };
    EXPECT_EQ(at_end("theme "), kBuiltInThemes);
    auto top = at_end("model { a = process }\n");
    EXPECT_TRUE(contains(top, "style"));
    EXPECT_TRUE(contains(top, "theme"));
    auto selectors = at_end("style ");
    EXPECT_TRUE(contains(selectors, "relationship"));
    EXPECT_TRUE(contains(selectors, "container"));
    EXPECT_TRUE(contains(selectors, "*"));
    auto element_keys = at_marker("style person {\n  |\n}\n");
    EXPECT_TRUE(contains(element_keys, "fill"));
    EXPECT_FALSE(contains(element_keys, "endArrow"));
    auto edge_keys = at_marker("style relationship {\n  |\n}\n");
    EXPECT_TRUE(contains(edge_keys, "endArrow"));
    EXPECT_FALSE(contains(edge_keys, "fill"));
    EXPECT_TRUE(contains(at_marker("style relationship {\n  endArrow |\n}\n"), "diamond"));
    EXPECT_TRUE(contains(at_marker("style relationship {\n  endArrow |\n}\n"), "ERzeroToMany"));
    EXPECT_TRUE(contains(edge_keys, "curved"));
    EXPECT_TRUE(contains(edge_keys, "double"));
    EXPECT_TRUE(contains(at_marker("style person {\n  dashed |\n}\n"), "true"));
    EXPECT_TRUE(contains(at_marker("model { a = process }\nview v {\n  |\n}\n"), "theme"));
    EXPECT_TRUE(contains(at_marker("model { a = process }\nview v {\n  theme |\n}\n"), "dark"));
}

// ── User-defined themes ──────────────────────────────────────────────────────────────────────────

namespace {

    const char* const kBrand = R"(theme brand extends dark {
  background "#101418"
  fontSize 14
  style relationship {
    stroke "#9aa5b1"
  }
  style person {
    fill "#08427b"
    fontColor "#ffffff"
  }
  style tag "external" {
    fill "#444444"
  }
}

theme print extends brand {
  background "#ffffff"
}

theme brand

model {
  user = person "User"
  ext = system "Ext" tag "external"
  user -> ext "calls"
}

view v {
  include *
  layout fixed
  pin user at 0, 0
  pin ext at 0, 150
}

view paper {
  include *
  layout fixed
  theme print
  pin user at 0, 0
  pin ext at 0, 150
}
)";

    /// A library that ships a theme, as `lib build` would bundle it.
    library::LibrarySet brand_library()
    {
        auto bundle = Json::parse(
            R"({"format":"diadraw-library","formatVersion":1,"name":"acme-brand","version":"1.0.0",
    "license":"MIT","themes":{
      "base":{"extends":"mono","rules":[{"target":"relationships","style":{"stroke":"#123456"}}]},
      "corporate":{"extends":"base","background":"#fafafa",
                   "rules":[{"kind":"system","style":{"fill":"#aa0000","fontColor":"#ffffff"}}]}}})");
        return library::LibrarySet(
            { { { "acme-brand", "^1", "acme" }, std::make_shared<const Json>(*bundle) } });
    }

} // namespace

TEST(Themes, DeclaresThemesAndPicksThem)
{
    auto r = dsl::parse(kBrand);
    EXPECT_TRUE(r.diagnostics.empty()) << (r.diagnostics.empty() ? "" : r.diagnostics[0].message);
    ASSERT_EQ(r.model.themes.size(), 2u);
    const ThemeDef& brand = r.model.themes[0];
    EXPECT_EQ(brand.name, "brand");
    EXPECT_EQ(brand.base, "dark");
    EXPECT_EQ(*brand.values.find("background"), "#101418");
    EXPECT_EQ(*brand.values.find("fontSize"), "14");
    ASSERT_EQ(brand.rules.size(), 3u);
    EXPECT_EQ(brand.rules[1].kind, std::optional<std::string>("person"));
    EXPECT_EQ(*brand.rules[1].style.find("fill"), "#08427b");
    EXPECT_EQ(r.model.theme, "brand");
    ASSERT_EQ(r.source_map.themes.size(), 2u);
    EXPECT_EQ(r.source_map.themes[0].rules.size(), 3u);

    auto t = resolve_theme("print", r.model.themes);
    ASSERT_TRUE(t);
    EXPECT_EQ(t->name, "print");
    EXPECT_EQ(t->background, "#ffffff"); // its own
    EXPECT_EQ(t->edge, "#9aa5b1"); // from brand
    EXPECT_EQ(t->edge_text, "#cbd5e1"); // from dark
    EXPECT_EQ(theme_node(*t, "person").fill, "#08427b");
    EXPECT_EQ(theme_node(*t, "person").stroke, "#60a5fa"); // the rest of dark's person
    EXPECT_EQ(theme_node(*t, "system", { "external" }).fill, "#444444");
    EXPECT_EQ(t->font_size, 14);
    EXPECT_FALSE(resolve_theme("nope", r.model.themes));
}

TEST(Themes, RenderDeclaredThemesAndMeasureInTheirFontSize)
{
    auto r = dsl::parse(kBrand);
    std::string svg = render(r.model, "v");
    EXPECT_TRUE(has(svg, "fill=\"#101418\"/>"));
    EXPECT_TRUE(has(item_svg(svg, "dd-node", "user"), "fill=\"#08427b\""));
    EXPECT_TRUE(has(item_svg(svg, "dd-node", "ext"), "fill=\"#444444\""));
    EXPECT_TRUE(has(item_svg(svg, "dd-edge", "user-&gt;ext"), "stroke=\"#9aa5b1\""));
    std::string paper = render(r.model, "paper");
    EXPECT_TRUE(has(paper, "fill=\"#ffffff\"/>"));

    // The editor session lays labels out in the theme's font size.
    editor::Session session(kBrand);
    auto rendered = dd::test::ok(session.render("v"));
    EXPECT_TRUE(has(rendered.scene.content, "font-size=\"14\""));
}

TEST(Themes, PrintsAndRoundTripsDeclarations)
{
    auto r = dsl::parse(kBrand);
    std::string printed = dsl::print(r.model);
    EXPECT_EQ(
        printed.rfind("theme brand extends dark {\n  background \"#101418\"\n  fontSize 14\n"
                      "  style relationship {\n    stroke \"#9aa5b1\"\n  }\n"
                      "  style person {\n    fill \"#08427b\"\n    fontColor \"#ffffff\"\n  }\n",
            0),
        0u)
        << printed;
    EXPECT_TRUE(has(printed, "}\n\ntheme brand\n\nmodel {"));
    auto again = dsl::parse(printed);
    EXPECT_TRUE(again.diagnostics.empty());
    EXPECT_TRUE(again.model == r.model);
    EXPECT_EQ(dsl::print(again.model), printed);
    auto back = dd::test::ok(model_from_json(to_json(r.model)));
    EXPECT_TRUE(back == r.model);
}

TEST(Styles, KindTextIsTheDocumentsElementKey)
{
    // Not a theme's (the layout sizes boxes by the document's blocks), not a line's, and not
    // spelled as the manifest's kindLabel.
    auto themed = dsl::parse("theme quiet extends default {\n  style * { kindText false }\n}\n\n"
                             "theme quiet\n\nmodel {\n  a = container \"A\"\n}\n");
    EXPECT_EQ(test::warnings(themed),
        (std::vector<std::string> { "A theme colours what the document draws and does not hide "
                                    "text: write kindText in the document's style block" }));
    const std::string on_a_line
        = "kindText hides an element's kind text and does nothing on a line";
    auto line = dsl::parse("style relationship { kindText false }\n\nmodel {\n  a = container "
                           "\"A\"\n  b = container \"B\"\n  a -> b\n}\n");
    EXPECT_EQ(test::warnings(line), (std::vector<std::string> { on_a_line }));
    auto kind = dsl::parse("kind calls = relationship {\n  kindText false\n}\n\nmodel {\n  a = "
                           "container \"A\"\n  b = container \"B\"\n  a -[calls]-> b\n}\n");
    EXPECT_EQ(test::warnings(kind), (std::vector<std::string> { on_a_line }));
    auto old = dsl::parse("style * { kindLabel false }\n\nmodel {\n  a = container \"A\"\n}\n");
    EXPECT_EQ(test::warnings(old),
        (std::vector<std::string> { "Unknown style key \"kindLabel\": the key is kindText" }));
    auto in_kind = dsl::parse(
        "kind svc = container {\n  kindLabel false\n}\n\nmodel {\n  a = svc \"A\"\n}\n");
    EXPECT_EQ(test::warnings(in_kind),
        (std::vector<std::string> { "Unknown style key \"kindLabel\": the key is kindText" }));
    auto fine = dsl::parse("style * { kindText false }\n\nmodel {\n  a = container \"A\"\n}\n");
    EXPECT_TRUE(fine.diagnostics.empty()) << fine.diagnostics[0].message;
}

TEST(Themes, ReportsBadDeclarations)
{
    auto r = dsl::parse(R"(theme dark { background "#000" }
theme a extends b { background "#111" }
theme b extends a { edgeColour "#222" style person { glow "#333" } }
theme b { }
theme c extends nowhere { }
theme x:y
)");
    auto m = messages(r);
    EXPECT_TRUE(contains(m, "\"dark\" is a built-in theme; give yours another name"));
    EXPECT_TRUE(contains(m, "Theme \"a\" extends itself"));
    EXPECT_TRUE(contains(m, "Theme \"b\" extends itself"));
    EXPECT_TRUE(contains(m, "Unknown theme key \"edgeColour\""));

    EXPECT_TRUE(contains(m, "Theme \"b\" is already declared"));
    EXPECT_TRUE(
        contains(m, "Unknown theme \"nowhere\" (themes: " + built_in_list() + ", a, b, c)"));
    EXPECT_TRUE(contains(m, "Unknown theme \"x:y\" (themes: " + built_in_list() + ", a, b, c)"));
    // A cycle never hangs the renderer: the view falls back to the default theme.
    ResolvedView v;
    v.theme = "a";
    v.themes = r.model.themes;
    EXPECT_EQ(theme_for(v).name, "default");
}

TEST(Themes, ALibraryThemeExtendsItsOwnThemeOverABuiltInOfTheSameName)
{
    // Written before `ocean` was built in: its `deep` must keep extending the library's own
    // `ocean`.
    auto bundle = Json::parse(
        R"({"format":"diadraw-library","formatVersion":1,"name":"sea","version":"1.0.0",
    "license":"MIT","themes":{
      "ocean":{"rules":[{"target":"relationships","style":{"stroke":"#010203"}}]},
      "deep":{"extends":"ocean","background":"#000000"},
      "dark":{"extends":"dark","rules":[{"target":"relationships","style":{"stroke":"#040506"}}]},
      "night":{"extends":"midnight"},
      "dusk":{"extends":"dark"}}})");
    library::LibrarySet lib({ { { "sea", "^1", "sea" }, std::make_shared<const Json>(*bundle) } });
    EXPECT_EQ(lib.theme("sea:deep")->base, "sea:ocean");
    EXPECT_EQ(lib.theme("sea:dark")->base, "dark"); // its own name: the built-in, not a cycle
    EXPECT_EQ(lib.theme("sea:night")->base, "midnight");
    EXPECT_EQ(
        lib.theme("sea:dusk")->base, "sea:dark"); // the library's own `dark`, then the built-in
    auto t = resolve_theme("sea:deep", { }, lib.theme_resolver());
    ASSERT_TRUE(t);
    EXPECT_EQ(t->edge, "#010203");
    EXPECT_EQ(t->background, "#000000");
}

TEST(Themes, ComeFromLibraries)
{
    auto lib = brand_library();
    EXPECT_EQ(lib.theme_refs(), (std::vector<std::string> { "acme:base", "acme:corporate" }));
    auto def = lib.theme("acme:corporate");
    ASSERT_TRUE(def);
    EXPECT_EQ(def->base, "acme:base"); // a sibling theme, qualified with the alias
    EXPECT_FALSE(lib.theme("acme:missing"));

    auto r = dsl::parse(
        "import \"acme-brand@^1\" as acme\ntheme acme:corporate\nmodel { s = system \"S\" }\n");
    EXPECT_TRUE(r.diagnostics.empty()) << (r.diagnostics.empty() ? "" : r.diagnostics[0].message);
    auto t = resolve_theme("acme:corporate", r.model.themes, lib.theme_resolver());
    ASSERT_TRUE(t);
    EXPECT_EQ(t->background, "#fafafa");
    EXPECT_EQ(t->edge, "#123456"); // from acme:base
    EXPECT_EQ(t->edge_text, "#333333"); // from mono
    EXPECT_EQ(theme_node(*t, "system").fill, "#aa0000");

    Model model = with_default_view(r.model);
    auto view = dd::test::ok(resolve_view(model, kDefaultViewId));
    auto geometry = dd::test::ok(layout(view, create_measure()));
    RenderOptions options;
    options.themes = lib.theme_resolver();
    std::string svg = render_svg(view, geometry, options);
    EXPECT_TRUE(has(svg, "fill=\"#fafafa\"/>"));
    EXPECT_TRUE(has(item_svg(svg, "dd-node", "s"), "fill=\"#aa0000\""));
    // Without the library the view falls back to the default theme.
    EXPECT_TRUE(has(render_svg(view, geometry), "fill=\"#ffffff\"/>"));

    // A document theme can extend a library theme.
    auto ext = dsl::parse("import \"acme-brand@^1\" as acme\ntheme mine extends acme:corporate { "
                          "style relationship { stroke \"#00ff00\" } }\n");
    EXPECT_TRUE(ext.diagnostics.empty());
    auto mine = resolve_theme("mine", ext.model.themes, lib.theme_resolver());
    ASSERT_TRUE(mine);
    EXPECT_EQ(mine->edge, "#00ff00");
    EXPECT_EQ(mine->background, "#fafafa");

    auto manifest = Json::parse(R"({"name":"acme-brand","version":"1.0.0","license":"MIT",
    "themes":{"ok":{"extends":"dark","background":"#000","rules":[{"kind":"person","style":{"fill":"#111"}}]},
              "9bad":{},"odd":{"glow":"#fff","rules":["red",{"kind":1,"target":"lines","colour":"red"}]}}})");
    std::vector<std::string> issues;
    for (const auto& i : library::validate_manifest(*manifest)) {
        issues.push_back((i.error ? "E " : "W ") + i.message);
    }
    EXPECT_TRUE(contains(issues, "E Theme name \"9bad\" is not an identifier"));
    EXPECT_TRUE(contains(issues, "W Unknown theme key \"glow\""));
    EXPECT_TRUE(contains(issues, "E A theme's rule is an object of target, kind, tag and style"));
    EXPECT_TRUE(contains(issues, "E A rule's target is \"elements\" or \"relationships\""));
    EXPECT_TRUE(contains(issues, "E A rule's kind is a string"));
    EXPECT_TRUE(contains(issues, "W Unknown rule key \"colour\""));
    EXPECT_EQ(issues.size(), 6u) << testing::PrintToString(issues);
}

TEST(Themes, CompletesDeclaredAndLibraryThemesAndThemeKeys)
{
    lsp::LibraryContext libs { brand_library(), { } };
    auto at_marker = [&](std::string text) {
        auto at = text.find('|');
        text.erase(at, 1);
        auto r = dsl::parse(text);
        return labels(lsp::completions(text, at, r, &libs));
    };
    auto names = at_marker("theme brand { }\ntheme |");
    EXPECT_TRUE(contains(names, "brand"));
    EXPECT_TRUE(contains(names, "dark"));
    EXPECT_TRUE(contains(names, "acme:corporate"));
    EXPECT_TRUE(contains(at_marker("theme brand extends | { }\n"), "mono"));
    auto keys = at_marker("theme brand {\n  |\n}\n");
    EXPECT_TRUE(contains(keys, "background"));
    EXPECT_TRUE(contains(keys, "style"));
    EXPECT_FALSE(contains(keys, "node"));
    // A rule's selector names kinds and tags, not the document's elements.
    auto kinds = at_marker("theme brand {\n  style |\n}\nmodel {\n  shop = system\n}\n");
    EXPECT_TRUE(contains(kinds, "person"));
    EXPECT_TRUE(contains(kinds, "relationship"));
    EXPECT_FALSE(contains(kinds, "shop"));
    auto rule_keys = at_marker("theme brand {\n  style person {\n    |\n  }\n}\n");
    EXPECT_TRUE(contains(rule_keys, "fill"));
    EXPECT_FALSE(contains(rule_keys, "shape"));
}

// The actor's head is draw.io's umlActor proportion: a quarter of the height, at most half the
// width.
TEST(ShapeSvg, ActorHeadIsAQuarterOfTheHeight)
{
    auto tall = shape_svg("actor", Box { 0, 0, 80, 140 }, "fill=\"#fff\"");
    EXPECT_NE(tall.find("r=\"17.5\""), std::string::npos) << tall;
    auto slim = shape_svg("actor", Box { 0, 0, 10, 60 }, "fill=\"#fff\"");
    EXPECT_NE(slim.find("r=\"2.5\""), std::string::npos) << slim;
}

// The head is an outline, whatever the element's fill, and stays a pointer target on the web
// canvas.
TEST(ShapeSvg, ActorHeadIsAnOutline)
{
    auto svg = shape_svg("actor", Box { 0, 0, 80, 140 }, "fill=\"#123456\" stroke=\"#000\"");
    EXPECT_EQ(svg.find("#123456"), std::string::npos) << svg;
    EXPECT_NE(svg.find("<circle cx=\"40\" cy=\"17.5\" r=\"17.5\" fill=\"none\" stroke=\"#000\" "
                       "pointer-events=\"all\"/>"),
        std::string::npos)
        << svg;
}

// A person is a stick figure that stays upright in a wide box: 0.6 as wide as tall, centred, with
// the element's fill on its head.
TEST(ShapeSvg, PersonIsAnUprightStickFigure)
{
    auto svg = shape_svg("person", Box { 0, 0, 120, 50 }, "fill=\"#123456\" stroke=\"#000\"");
    EXPECT_NE(
        svg.find("<circle cx=\"60\" cy=\"6.25\" r=\"6.25\" fill=\"#123456\" stroke=\"#000\"/>"),
        std::string::npos)
        << svg;
    EXPECT_NE(svg.find("M45,17.5 H75"), std::string::npos) << svg; // arms 30 wide, centred
    EXPECT_EQ(svg.find("<rect"), std::string::npos) << svg;
}

namespace {

    /// The numbers after `key="` everywhere in `svg`, in order.
    std::vector<double> attr_values(const std::string& svg, const std::string& key)
    {
        std::vector<double> out;
        const std::string needle = " " + key + "=\"";
        for (auto at = svg.find(needle); at != std::string::npos; at = svg.find(needle, at + 1)) {
            out.push_back(std::stod(svg.substr(at + needle.size())));
        }
        return out;
    }

    /// The lowest point of a person's figure: the y of its feet, the last number of its path.
    double feet_y(const std::string& node)
    {
        auto d_end = node.find("\" fill=\"none\"", node.find("<path d=\""));
        auto comma = node.rfind(',', d_end);
        return std::stod(node.substr(comma + 1, d_end - comma - 1));
    }

    constexpr const char* kPeople = R"(style odd { shape foo }
model {
  u = person "User" classifier "Browser"
  x = person "Partner" tag "external"
  odd = person "Odd"
}
view v {
  include *
}
)";

} // namespace

// The box holds the figure and, under it, the name and classifiers, all inside the box and in the
// theme's label colour, since they sit on the canvas rather than on a fill.
TEST(Styles, PersonLabelSitsUnderTheFigureInsideTheBox)
{
    auto r = dsl::parse(kPeople);
    ASSERT_TRUE(r.diagnostics.empty());
    std::string svg = render(r.model, "v");
    for (const std::string id : { "u", "x", "odd" }) {
        std::string node = item_svg(svg, "dd-node", id);
        ASSERT_TRUE(has(node, "fill=\"none\" stroke=\"none\" pointer-events=\"all\"/>"))
            << node; // the hit box
        double top = attr_values(node, "y").at(0);
        double bottom = top + attr_values(node, "height").at(0);
        auto text_ys = attr_values(node, "y");
        text_ys.erase(text_ys.begin()); // the hit box; the rest are the label's lines
        ASSERT_FALSE(text_ys.empty()) << node;
        EXPECT_GT(feet_y(node), top + 40) << node; // the figure keeps its height
        EXPECT_GT(text_ys.front() - 13 * 0.625, feet_y(node))
            << node; // the first line is under the feet
        EXPECT_LE(text_ys.back() + 13 * 0.625, bottom) << node; // the last line is in the box
        EXPECT_TRUE(has(node, "fill=\"#1f2937\">")) << node; // the default theme's labelText
        EXPECT_FALSE(has(node, "fill=\"#ffffff\">")) << node;
    }
    EXPECT_TRUE(has(item_svg(svg, "dd-node", "u"), ">[Person: Browser]<"));
}

// A style's fontColor picks the stick figure's label colour; a theme's `style person { fontColor }`
// is for a person drawn as a filled box, so the default theme keeps white text on its navy fill.
TEST(Styles, PersonLabelColours)
{
    auto r
        = dsl::parse("theme brand {\n  style person { fontColor \"#00aa00\" }\n}\n"
                     "style tag \"red\" {\n  fontColor \"#ff0000\"\n}\n"
                     "style b { shape rect }\n"
                     "model {\n  u = person \"User\"\n  w = person \"Red\" tag \"red\"\n"
                     "  b = person \"Boxed\"\n}\n"
                     "view v {\n  include *\n}\nview branded {\n  include *\n  theme brand\n}\n");
    ASSERT_TRUE(r.diagnostics.empty());
    std::string svg = render(r.model, "v");
    EXPECT_TRUE(has(item_svg(svg, "dd-node", "u"), "fill=\"#1f2937\">User<")) << svg;
    EXPECT_TRUE(has(item_svg(svg, "dd-node", "w"), "fill=\"#ff0000\">Red<")) << svg;
    EXPECT_TRUE(has(item_svg(svg, "dd-node", "b"), "fill=\"#ffffff\">Boxed<")) << svg;
    std::string branded = render(r.model, "branded");
    EXPECT_TRUE(has(item_svg(branded, "dd-node", "u"), "fill=\"#1f2937\">User<")) << branded;
    EXPECT_TRUE(has(item_svg(branded, "dd-node", "b"), "fill=\"#00aa00\">Boxed<")) << branded;
}

// A box too short for both keeps half of it for the figure, and the label runs past the bottom.
TEST(Styles, PersonInAShortBoxKeepsHalfForTheFigure)
{
    auto r = dsl::parse("model {\n  u = person \"User\"\n}\nview v {\n  include *\n  layout fixed\n"
                        "  pin u at 0, 0 size 80, 40\n}\n");
    ASSERT_TRUE(r.diagnostics.empty());
    std::string node = item_svg(render(r.model, "v"), "dd-node", "u");
    EXPECT_NEAR(feet_y(node) - attr_values(node, "y").at(0), 20, 0.01) << node;
}

// A person whose style puts the label outside keeps the figure across the whole box.
TEST(Styles, PersonWithAnOutsideLabelFillsItsBoxWithTheFigure)
{
    // draw.io's key, read from the look an import wrote for a person.
    auto r = dsl::parse(
        "theme drawio\nstyle tag \"look\" { labelPosition right }\nmodel {\n  u = person \"User\" "
        "tag \"look\" prop \"drawio.id\" \"u\"\n}\nview v {\n  include *\n}\n");
    ASSERT_TRUE(r.diagnostics.empty());
    std::string node = item_svg(render(r.model, "v"), "dd-node", "u");
    EXPECT_FALSE(has(node, "pointer-events=\"all\"/>")) << node; // not the person-with-label path
    EXPECT_TRUE(has(node, ">User<")) << node;
}

// Layout cannot see style blocks, so whether a person is a stick figure is decided as layout
// measured it: a style block that puts the label below draws the box layout sized.
TEST(Styles, AStyleBlockDoesNotTurnAPersonIntoAFigureLayoutDidNotSize)
{
    Model model = test::parsed_model(R"(model {
  ceo = person "Chief executive" description "Runs the company"
}
style ceo { verticalLabelPosition bottom }
)");
    std::string node = item_svg(test::render_with_libraries(model, "default"), "dd-node", "ceo");
    EXPECT_TRUE(has(node, "Runs the company")) << node;
}

// A multi-line name sizes the box by its widest line, and render keeps each line whole.
TEST(Styles, PersonBoxFitsTheWidestLineOfItsName)
{
    auto r
        = dsl::parse("model {\n  a = person \"A\"\n  b = person \"A\\nVery long second line\"\n}\n"
                     "view v {\n  include *\n}\n");
    ASSERT_TRUE(r.diagnostics.empty());
    const Element* a = r.model.elements.find("a");
    const Element* b = r.model.elements.find("b");
    ASSERT_NE(a, nullptr);
    ASSERT_NE(b, nullptr);
    Measure m = create_measure();
    EXPECT_GT(m.node(*b).width, m.node(*a).width);
    EXPECT_LT(m.node(*b).width, std::ceil(text_width(b->name, 13) + 16)); // not the whole name
    std::string node = item_svg(render(r.model, "v"), "dd-node", "b");
    EXPECT_TRUE(has(node, ">Very long second line<")) << node;
}

// ── Descriptions ──

TEST(Descriptions, AreDrawnUnderTheNameAndTechInSmallType)
{
    auto parsed = dsl::parse(R"(model {
  web = container "Web" classifier "React" description """
    Lists products.

    Takes orders.
  """
  plain = container "Plain"
}
view v { include * }
)");
    ASSERT_TRUE(parsed.diagnostics.empty());
    std::string svg = render(parsed.model, "v");
    std::string web = item_svg(svg, "dd-node", "web");
    ASSERT_FALSE(web.empty());
    auto at = [&](const std::string& s) { return web.find(">" + s + "</text>"); };
    ASSERT_NE(at("Lists products."), std::string::npos) << web;
    ASSERT_NE(at("Takes orders."), std::string::npos);
    EXPECT_LT(at("[Container: React]"), at("Lists products."));
    EXPECT_LT(at("Lists products."), at("Takes orders."));
    EXPECT_TRUE(has(web, "font-size=\"11\" fill=\"#ffffff\">Lists products.</text>")) << web;
    // A plain container has its type line and no description.
    EXPECT_TRUE(has(item_svg(svg, "dd-node", "plain"), ">[Container]</text>"));
    EXPECT_FALSE(has(item_svg(svg, "dd-node", "plain"), "font-size=\"11\" fill=\"#ffffff\">Plain"));
}

// A name is measured in the face it is drawn in: semibold Inter for a model element, draw.io's
// Helvetica for a styled one, bold when its style says so by either key.
TEST(Styles, ANameIsMeasuredInTheFaceItIsDrawnIn)
{
    Measure m = create_measure();
    Element e;
    e.id = "a";
    e.name = "A name long enough to widen its box past the least width";
    e.kind = "process";
    EXPECT_EQ(m.node(e).width, std::ceil(text_width(e.name, 13, Face::InterSemiBold) + 32));
    e.style = Style { };
    EXPECT_EQ(m.node(e).width, std::ceil(text_width(e.name, 13, Face::Helvetica) + 32));
    e.style->set("fontStyle", "1");
    EXPECT_EQ(m.node(e).width, std::ceil(text_width(e.name, 13, Face::HelveticaBold) + 32));
    // `bold=0` does not undo fontStyle's bold, as element_paint draws it.
    e.style->set("bold", "0");
    EXPECT_EQ(m.node(e).width, std::ceil(text_width(e.name, 13, Face::HelveticaBold) + 32));
}

// A name written over several lines is as wide as its widest line, and each line after the first
// makes the box a line taller, as node_label draws it: not as wide as the lines run together.
TEST(Styles, ANameOverSeveralLinesIsMeasuredLineByLine)
{
    Measure m = create_measure();
    Element one;
    one.id = "one";
    one.kind = "component";
    one.name = "ComponentComponentComponent";
    Element three = one;
    three.id = "three";
    three.name = "Component\nComponent\nComponent";
    const Size wide = m.node(one);
    const Size tall = m.node(three);
    EXPECT_LT(tall.width, wide.width);
    EXPECT_EQ(tall.width,
        std::max(120.0, std::ceil(text_width("Component", 13, Face::InterSemiBold) + 32)));
    EXPECT_EQ(tall.height, wide.height + std::ceil(2 * 13 * 1.25));
    // A wide name on one line of several still sets the width.
    three.name = "A\n" + one.name;
    EXPECT_EQ(m.node(three).width, wide.width);
    // Under a classifiers' line too.
    three.name = "Component\nComponent\nComponent";
    one.classifiers = three.classifiers = { "Service" };
    EXPECT_EQ(m.node(three).height, m.node(one).height + std::ceil(2 * 13 * 1.25));
    one.classifiers = three.classifiers = { };
    // A decision is made tall enough for the lines to fit inside the diamond (|x|/W + |y|/H <=
    // 1/2).
    one.kind = three.kind = "decision";
    EXPECT_LT(m.node(three).width, m.node(one).width);
    const Size diamond = m.node(three);
    const double text_h = 3 * 13 * 1.25 + 8;
    const double room
        = std::min(text_width("Component", 13, Face::InterSemiBold) + 10, 0.9 * diamond.width);
    EXPECT_GE(diamond.height, std::floor(text_h * diamond.width / (diamond.width - room)));
    // A lane's name turned up its side is drawn on one line, so all of it counts.
    Element lane;
    lane.id = "lane";
    lane.kind = "group";
    lane.shape = "swimlane";
    lane.name = "Sales\nEurope";
    lane.style = Style { };
    lane.style->set("horizontal", "0");
    EXPECT_GE(m.node(lane).height, std::ceil(text_width(lane.name, 13, Face::Helvetica) + 24));
    // So is one in a header at the top, unless the header has a size and stacks the lines.
    lane.style = Style { };
    lane.name = "Customer Support Team\nEurope West Region";
    Size top = m.node(lane);
    EXPECT_EQ(top.width, std::ceil(text_width(lane.name, 13, Face::Helvetica) + 32));
    lane.style->set("size", "-5"); // not a size the header is drawn with
    EXPECT_EQ(m.node(lane).width, top.width);
    lane.style->set("size", "40");
    EXPECT_LT(m.node(lane).width, top.width);
    EXPECT_EQ(m.node(lane).height, top.height); // the header keeps its depth
    lane.style->set("horizontal", "0"); // turned up its side, on one line
    EXPECT_EQ(m.node(lane).width, top.width);
    // A name drawn below its shape makes the shape no taller.
    one.kind = three.kind = "component";
    one.style = three.style = Style { };
    one.style->set("verticalLabelPosition", "bottom");
    three.style->set("verticalLabelPosition", "bottom");
    EXPECT_EQ(m.node(three).height, m.node(one).height);
    one.style = three.style = std::nullopt;
    one.kind = three.kind = "lifeline";
    three.name = "ComponentComponentComponentComponent\nX";
    one.name = "ComponentComponentComponentComponent";
    EXPECT_EQ(m.node(three).width, m.node(one).width);
}

TEST(Descriptions, MakeTheBoxTallerAndWrapAtAWidthLimit)
{
    Measure m = create_measure();
    Element e;
    e.id = e.name = "web";
    e.kind = "container";
    Size bare = m.node(e);
    e.description = "One line";
    Size one = m.node(e);
    EXPECT_EQ(one.width, bare.width);
    EXPECT_GT(one.height, bare.height);
    e.description = "One line\nTwo lines";
    EXPECT_NEAR(m.node(e).height - one.height, 11 * 1.25, 1);
    e.description = "A long description of what this container does, which keeps going well past "
                    "the widest box";
    Size wide = m.node(e);
    EXPECT_EQ(wide.width, 240);
    EXPECT_GT(wide.height, one.height); // it wrapped
    e.kind = "person";
    e.description = "Buys things";
    Element bare_person = e;
    bare_person.description.reset();
    EXPECT_GT(m.node(e).height, m.node(bare_person).height);
}

TEST(Descriptions, ABlankOneOrTrailingLineBreaksTakeNoRoom)
{
    Measure m = create_measure();
    Element e;
    e.id = e.name = "web";
    e.kind = "container";
    Size bare = m.node(e);
    e.description = "   \n ";
    EXPECT_EQ(m.node(e).height, bare.height);
    e.description = "One line";
    Size one = m.node(e);
    e.description = "One line\n\n";
    EXPECT_EQ(m.node(e).height, one.height);
}

TEST(Descriptions, DrawingsShowThemUnderneathUnlessStyled)
{
    ShapeArt art;
    art.body = "<rect width=\"48\" height=\"48\"/>";
    Measure m
        = create_measure(default_theme(), [art](const std::string& s) -> std::optional<ShapeArt> {
              return s == "lib:box" ? std::optional(art) : std::nullopt;
          });
    Element e;
    e.id = e.name = "a";
    e.kind = "container";
    e.shape = "lib:box";
    Size bare = m.node(e);
    e.description = "Kept for two years";
    EXPECT_GT(m.node(e).height, bare.height);
    e.style = dsl::parse_style_text("aspect=fixed");
    Element styled_bare = e;
    styled_bare.description.reset();
    EXPECT_EQ(m.node(e).height, m.node(styled_bare).height);
}

TEST(Descriptions, CirclesShowTheNameOnly)
{
    auto parsed = dsl::parse("style c { shape circle }\nmodel {\n  c = process \"Hub\" description "
                             "\"Routes every request\"\n}\nview v { include * }\n");
    ASSERT_TRUE(parsed.diagnostics.empty());
    Element drawn = *parsed.model.elements.find("c");
    apply_rule_shape(parsed.model.styles, drawn); // as resolving the view does
    Element bare = drawn;
    bare.description.reset();
    EXPECT_EQ(create_measure().node(drawn).width, create_measure().node(bare).width);
    EXPECT_FALSE(has(render(parsed.model, "v"), "Routes every request"));
}

TEST(Descriptions, OutsideLabelsAreSizedAsBefore)
{
    Measure m = create_measure();
    for (const char* style : { "", "verticalLabelPosition=bottom" }) {
        Element e;
        e.id = e.name = "a";
        e.kind = "person";
        if (*style) {
            e.kind = "container";
            e.style = dsl::parse_style_text(style);
        } else {
            e.shape = "actor";
        }
        Size bare = m.node(e);
        e.description = "Buys things in the shop every day";
        Size described = m.node(e);
        EXPECT_EQ(described.width, bare.width) << style;
        EXPECT_EQ(described.height, bare.height) << style;
    }
}

TEST(Descriptions, StayInsideTheBoxTheyAreMeasuredFor)
{
    auto parsed = dsl::parse(R"(theme drawio
model {
  r = container "Box" classifier "Go" description "Takes orders from the shop and passes them on to fulfilment"
  e = process "Oval" description "An ellipse with a long description that should wrap at three quarters" prop "drawio.id" "d12"
  h = process "Rhombus" description "A rhombus with a description" prop "drawio.id" "d13"
  n = decision "Is the customer eligible for an expedited refund?" classifier "Rules" description "x0\nx1\nx2\nx3"
  m = process "Many" classifier "Go" description "a\nb\nc\nd\ne\nf\ng\nh" prop "drawio.id" "d14"
  q = person "One\nTwo\nThree"
  d = decision "Approve refund?" description """
    Over 100 needs a manager.
    Under 100 is automatic.
    Fraud flags always stop.
  """
  p = person "Shopper" classifier "Browser" description """
    Buys things.

    Pays by card.
  """
  c = database "DB" description "Orders and their lines, kept for two years"
}
view v { include * }
style e { shape ellipse }
style h { shape rhombus }
style m { shape ellipse }
)");
    ASSERT_TRUE(parsed.diagnostics.empty());
    auto view = dd::test::ok(resolve_view(parsed.model, "v"));
    auto geometry = dd::test::ok(layout(view, create_measure()));
    std::string svg = render_svg(view, geometry);
    const std::map<std::string, std::string> outline { { "e", "ellipse" }, { "m", "ellipse" },
        { "h", "rhombus" }, { "d", "rhombus" }, { "n", "rhombus" } };
    for (const char* id : { "r", "e", "h", "d", "p", "c", "n", "m", "q" }) {
        const Box& box = *geometry.nodes.find(id);
        std::string node = item_svg(svg, "dd-node", id);
        ASSERT_FALSE(node.empty()) << id;
        int texts = 0;
        for (std::size_t at = node.find("<text "); at != std::string::npos;
            at = node.find("<text ", at + 1)) {
            std::size_t y_at = node.find(" y=\"", at);
            std::size_t size_at = node.find("font-size=\"", at);
            ASSERT_NE(y_at, std::string::npos);
            ASSERT_NE(size_at, std::string::npos);
            y_at += 4;
            double y = std::stod(node.substr(y_at, node.find('"', y_at) - y_at));
            double size = std::stod(node.substr(size_at + 11));
            EXPECT_GE(y - size / 2, box.y) << id;
            EXPECT_LE(y + size / 2, box.y + box.height) << id << " " << node;
            // In a diamond or an ellipse, the line's ends (as wide as the text estimate) stay
            // inside it.
            std::size_t content = node.find('>', at) + 1;
            std::string line = node.substr(content, node.find("</text>", content) - content);
            double half_w = text_width(line, size) / 2;
            double dx = half_w / (box.width / 2);
            double dy = std::max(std::abs(y - size / 2 - (box.y + box.height / 2)),
                            std::abs(y + size / 2 - (box.y + box.height / 2)))
                / (box.height / 2);
            auto it = outline.find(id);
            std::string shape = it == outline.end() ? "" : it->second;
            if (shape == "rhombus") {
                EXPECT_LE(dx + dy, 1.0) << id << " " << line;
            }
            if (shape == "ellipse") {
                EXPECT_LE(dx * dx + dy * dy, 1.0) << id << " " << line;
            }
            ++texts;
        }
        EXPECT_GE(texts, 2) << id;
    }
}

TEST(ImportedLook, TheBlockThatNamesAnItemGoesOverItsTagBlocks)
{
    auto parsed = dsl::parse(R"(style tag "blue" { fill "#dae8fc" stroke "#6c8ebf" }
style tag "later" { stroke "#000000" }
theme drawio
model {
  a = process "A" tag "blue" tag "later" prop "drawio.id" "a"
  b = process "B" tag "blue"
}
view v { include * }
style a { fill "#ffffff" }
)");
    auto view = dd::test::ok(resolve_view(parsed.model, "v"));
    const Element& a = view.elements[0];
    ASSERT_TRUE(a.style);
    // The tag blocks in the order written, and the one that names it over them.
    EXPECT_EQ(*a.style, (Style { { "fill", "#ffffff" }, { "stroke", "#000000" } }));
    // An item without draw.io properties is folded the same: the theme decides, not the item.
    ASSERT_TRUE(view.elements[1].style);
    EXPECT_EQ(*view.elements[1].style, (Style { { "fill", "#dae8fc" }, { "stroke", "#6c8ebf" } }));
}

TEST(ImportedLook, FollowsTheCascadeForKindAndTagBlocksAndNamedLines)
{
    // A kind-and-tag block goes over a tag block, and a tagged block that names the item over an
    // untagged one, on an imported item as on any other; a block that names a line too.
    auto parsed = dsl::parse(R"(style tag "blue" { fill "#dae8fc" stroke "#6c8ebf" }
style process tag "blue" { fill "#ff0000" }
style a tag "blue" { stroke "#00ff00" }
style a { stroke "#0000ff" fontColor "#111111" }
style relationship tag "green" { stroke "#82b366" }
style relationship async tag "green" { strokeWidth "2" }
style pay { dashed true }
theme drawio
model {
  a = process "A" tag "blue" prop "drawio.id" "a"
  b = process "B" tag "blue"
  pay = a ->> b tag "green" prop "drawio.id" "e"
}
view v { include * }
)");
    auto view = dd::test::ok(resolve_view(parsed.model, "v"));
    ASSERT_TRUE(view.elements[0].style);
    EXPECT_EQ(*view.elements[0].style,
        (Style { { "fill", "#ff0000" }, { "stroke", "#00ff00" }, { "fontColor", "#111111" } }));
    ASSERT_EQ(view.relationships.size(), 1u);
    ASSERT_TRUE(view.relationships[0].style);
    EXPECT_EQ(*view.relationships[0].style,
        (Style { { "stroke", "#82b366" }, { "strokeWidth", "2" }, { "dashed", "1" } }));
    // An element block whose tag only a line has picks no element.
    auto lines_only = dsl::parse(R"(style tag "green" { fill "#82b366" }
model {
  a = process "A"
  b = process "B"
  a -> b tag "green"
}
)");
    ASSERT_EQ(lines_only.diagnostics.size(), 1u);
    EXPECT_EQ(lines_only.diagnostics[0].message,
        "No element has the tag \"green\", so this style block applies to nothing; lines have it: "
        "write "
        "`style relationship tag \"green\" { … }`");
    // A kind-and-tag block, a block that names an item, and one for a kind of line are checked too.
    auto typos = dsl::parse(R"(style process tag "blu" { fill "#ff0000" }
style a tag "blu" { stroke "#00ff00" }
style relationship async tag "gren" { strokeWidth 2 }
model {
  a = process "A" tag "blue"
  b = process "B"
  a ->> b tag "green"
}
)");
    std::vector<std::string> warnings;
    for (const auto& d : typos.diagnostics) {
        warnings.push_back(d.message);
    }
    EXPECT_EQ(warnings,
        (std::vector<std::string> {
            "No element has the tag \"blu\", so this style block applies to nothing; did you mean "
            "\"blue\"?",
            "No element has the tag \"blu\", so this style block applies to nothing; did you mean "
            "\"blue\"?",
            "No line has the tag \"gren\", so this style block applies to nothing; did you mean "
            "\"green\"?" }));
}

TEST(ImportedLook, ATagBlockThatPicksNothingIsReported)
{
    auto parsed = dsl::parse(R"(style tag "blue ellipse" { fill "#dae8fc" }
style relationship tag "green line" { stroke "#82b366" }
theme drawio
model {
  a = process "A" tag "blue elipse" prop "drawio.id" "a"
  b = process "B"
  a -> b tag "green line"
}
)");
    std::vector<std::string> warnings;
    for (const auto& d : parsed.diagnostics) {
        warnings.push_back(d.message);
    }
    EXPECT_EQ(warnings,
        (std::vector<std::string> {
            "No element has the tag \"blue ellipse\", so this style block applies to "
            "nothing; did you mean \"blue elipse\"?" }));
}

TEST(DrawioTheme, AThemeThatExtendsItIsDrawnAsDrawioDraws)
{
    auto r = dsl::parse(R"(theme brand extends drawio {
  background "#fafafa"
}
theme brand
model {
  a = process "A" tag "look"
}
style tag "look" { shape ellipse fill "#dae8fc" }
)");
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics.front().message;
    const Model drawn = dd::test::as_drawn(r.model);
    const Element& a = *drawn.elements.find("a");
    EXPECT_EQ(a.shape, std::optional<std::string>("ellipse"));
    EXPECT_EQ(a.style, (Style { { "fill", "#dae8fc" } }));
    EXPECT_TRUE(is_drawio_theme(r.model.theme, r.model.themes));
    // A theme of another chain, or a cycle, is not.
    EXPECT_FALSE(is_drawio_theme(std::string("dark"), r.model.themes));
    EXPECT_FALSE(is_drawio_theme(std::nullopt, r.model.themes));
    std::vector<ThemeDef> cycle { ThemeDef { "x", "y" }, ThemeDef { "y", "x" } };
    EXPECT_FALSE(is_drawio_theme(std::string("x"), cycle));
}

TEST(DrawioTheme, AnImportWithItsLooksOnItsDeclarationsIsReportedOnce)
{
    // As imports were written before their looks went into style blocks, which picked no
    // drawio theme.
    for (const std::string theme : { "", "theme dark\n" }) {
        auto r = dsl::parse(theme + R"(model {
  a = process "A" style "fill=#dae8fc" prop "drawio.id" "2"
  b = process "B" shape ellipse prop "drawio.id" "3"
  a -> b style "dashed=1" prop "drawio.id" "4"
  c = process "C" style "fill=#ffffff"
}
)");
        std::vector<std::string> errors;
        for (const auto& d : r.diagnostics) {
            if (d.severity == dsl::Severity::Error) {
                errors.push_back(d.message);
            }
        }
        // One error for the imported items, and the usual one for the item written by hand.
        ASSERT_EQ(errors.size(), 2U) << testing::PrintToString(errors);
        EXPECT_EQ(errors[0],
            "This file was imported from draw.io before looks went into style blocks: import the "
            "diagram again, or write `theme drawio` at the top and move each `shape` "
            "and what items share into the block of their tag (`style tag \"…\" { … }`), and what "
            "one item has into the block that names it");
        EXPECT_EQ(errors[1],
            "A look goes in a style rule, not on the declaration: write `style c { fill "
            "\"#ffffff\" }`");
        EXPECT_FALSE(r.model.elements.find("a")->style);
        EXPECT_FALSE(r.model.elements.find("b")->shape);
    }
    // Under the theme the file is a current import, and the look was typed since: the usual error.
    auto typed = dsl::parse(
        "theme drawio\nmodel {\n  b = process \"B\" shape ellipse prop \"drawio.id\" \"3\"\n}\n");
    ASSERT_EQ(typed.diagnostics.size(), 1U);
    EXPECT_EQ(typed.diagnostics[0].message,
        "A look goes in a style rule, not on the declaration: write `style b { shape ellipse }`");
}

TEST(DrawioTheme, ABlockNamingAnItemAddedByHandChangesOnlyWhatItSays)
{
    // An item without a tag's look keeps the theme's: its bold label, its size, its type.
    const std::string model = R"(theme mine extends drawio {
  style * { fill "#eeffee" fontSize 20 }
}
theme mine
model {
  b = system "Bold word" classifier "Go"
}
view v {
  include *
}
)";
    const std::string plain = item_svg(render(test::parse_clean(model).model, "v"), "dd-node", "b");
    std::string thick = item_svg(
        render(test::parse_clean(model + "style b { opacity 100 }\n").model, "v"), "dd-node", "b");
    EXPECT_TRUE(has(plain, "fill=\"#eeffee\"")) << plain;
    EXPECT_TRUE(has(thick, "fill=\"#eeffee\"")) << thick;
    EXPECT_TRUE(has(thick, "font-size=\"20\"")) << thick;
    EXPECT_TRUE(has(thick, "font-weight")) << thick;
    EXPECT_TRUE(has(thick, "[")) << thick;
}

TEST(DrawioTheme, WhereAnItemIsGoesInTheBlockThatNamesIt)
{
    const std::string model = R"(model {
  p = process "P" {
    i = process "" tag "t"
  }
  q = process "Q"
  l = p -> q "x" tag "t"
}
view v {
  include *
  layout fixed
  pin p at 0, 0 size 200, 100
  size p.i 20, 20
  pin q at 400, 0
}
)";
    auto said = [&](const std::string& theme, const std::string& block) {
        std::vector<std::string> out;
        for (const auto& d : dsl::parse(theme + model + block).diagnostics) {
            out.push_back(d.message);
        }
        return out;
    };
    using Said = std::vector<std::string>;
    for (const std::string theme : { "", "theme drawio\n" }) {
        EXPECT_EQ(said(theme, "style p.i { anchor 1, 0 anchorOffset -24, 4 }"), Said { });
        EXPECT_EQ(said(theme, "style l { labelOffset 0, 10 }"), Said { });
        EXPECT_EQ(said(theme, "style tag \"t\" { anchor 1, 1 }"),
            (Said {
                "anchor places one element's box, so it goes in the block that names it: `style "
                "name { anchor … }`" }));
        EXPECT_EQ(said(theme, "style relationship tag \"t\" { labelOffset 3, 3 }"),
            (Said { "labelOffset places one line's label, so it goes in the block that names it: "
                    "`style name { labelOffset … }`" }));
        EXPECT_EQ(said(theme, "style p.i { anchor \"abc\" }"),
            (Said { "anchor takes two numbers, the fractions of its container's box, such as "
                    "`anchor 1, 0` (its top right corner), not \"abc\"" }));
        // Beyond what the layout takes: pixels where fractions go.
        EXPECT_EQ(said(theme, "style p.i { anchor 1200, 0 }"),
            (Said { "anchor takes fractions of its container's box, no more than 1000, not "
                    "\"1200,0\"; pixels go in anchorOffset" }));
        EXPECT_EQ(said(theme, "style l { labelOffset 0, 100000000 }"),
            (Said { "labelOffset takes no more than 10 million pixels, not \"0,100000000\"" }));
        EXPECT_EQ(said(theme, "style l { labelAt 0.1, 100000000 }"),
            (Said { "labelAt puts a label no more than 10 million pixels off its line, not "
                    "\"0.1,100000000\"" }));
        EXPECT_EQ(said(theme, "style l { labelAt 50 }"),
            (Said { "labelAt's first number is how far along the line the label is, from -1 (its "
                    "start) to 1 (its end), not \"50\"" }));
        EXPECT_EQ(said(theme, "style l { labelAt 0.1, 2, 3 }"),
            (Said {
                "labelAt is start, middle or end on a line, and inside or outside on a port, "
                "not \"0.1,2,3\"; draw.io's numbers are one or two, such as `labelAt -0.5, 10`" }));
        EXPECT_EQ(said(theme, "style l { align sideways verticalAlign left }"),
            (Said { "align is left, center or right, not \"sideways\"",
                "verticalAlign is top, middle or bottom, not \"left\"" }));
        EXPECT_EQ(said(theme, "style p.i { anchorOffset 1, 1 }"),
            (Said { "anchorOffset moves a box from its anchor, so it does nothing without one: "
                    "write `anchor 1, 0` too" }));
        EXPECT_EQ(said(theme, "style q { anchor 1, 1 }"),
            (Said { "\"q\" is in no container, so anchor does nothing here" }));
        EXPECT_EQ(said(theme, "style q { labelOffset 1, 1 }"),
            (Said { "\"q\" is not a line, so labelOffset does nothing here" }));
        EXPECT_EQ(said(theme, "style process { anchor 1, 1 }"),
            (Said { "\"process\" is not an element, so anchor does nothing here" }));
        // A misplaced key moves nothing.
        auto drawn = [&](const std::string& block) {
            const Model m = dsl::parse(theme + model + block).model;
            auto view = dd::test::ok(resolve_view(m, "v"));
            return dd::test::ok(layout(view, create_measure())).nodes;
        };
        EXPECT_EQ(*drawn("style tag \"t\" { stroke red anchor 1, 1 }").find("p.i"),
            *drawn("style tag \"t\" { stroke red }").find("p.i"));
    }
}

TEST(Styles, ABlockTakesNumbersWithoutQuotes)
{
    const std::string head
        = "model {\n  p = process \"P\" {\n    i = process \"I\\nJ\"\n  }\n  q = "
          "process \"Q\"\n  l = p -> q \"x\"\n}\n\n";
    const std::string text = head
        + "style p.i {\n  anchor 1, 0\n  anchorOffset -24, 4.5\n  lineFontStyles 0, 1\n}\n\nstyle "
          "l "
          "{\n  labelAt -0.5, 10\n  labelOffset 0, 10\n}\n";
    const auto parsed = dsl::parse(text);
    EXPECT_TRUE(parsed.diagnostics.empty()) << parsed.diagnostics.front().message;
    ASSERT_EQ(parsed.model.styles.size(), 2u);
    EXPECT_EQ(*parsed.model.styles[0].style.find("anchorOffset"), "-24,4.5");
    EXPECT_EQ(*parsed.model.styles[1].style.find("labelAt"), "-0.5,10");
    for (const StyleRule& rule : parsed.model.styles) {
        EXPECT_NE(text.find(dsl::print_style_rule(rule)), std::string::npos)
            << dsl::print_style_rule(rule);
    }
    auto said = [&](const std::string& block) {
        std::vector<std::string> out;
        for (const auto& d : dsl::parse(head + block).diagnostics) {
            out.push_back(d.message);
        }
        return out;
    };
    using Said = std::vector<std::string>;
    // In quotes they are not read; the error shows how to write them.
    EXPECT_EQ(said("style l { labelOffset \"0,10\" }"),
        (Said { "labelOffset takes numbers without quotes: write `labelOffset 0, 10`" }));
    EXPECT_EQ(said("style l { labelOffset \".5,1e2\" }"),
        (Said { "labelOffset takes numbers without quotes: write `labelOffset 0.5, 100`" }));
    EXPECT_EQ(said("kind k = process { lineFontStyles \"0,1\" }"),
        (Said { "lineFontStyles takes numbers without quotes: write `lineFontStyles 0, 1`" }));
    EXPECT_FALSE(dsl::parse(head + "style l { labelOffset \"0,10\" }")
            .model.styles.at(0)
            .style.find("labelOffset"));
    // One message for a slip, as a pin gives.
    EXPECT_EQ(said("style l { labelOffset 0 10 }"),
        (Said { "Expected \",\" between two numbers, as labelOffset 0, 10, found \"10\"" }));
    EXPECT_EQ(said("style l { labelOffset 0, }"), (Said { "Expected a number, found \"}\"" }));
    // Another key takes one value.
    EXPECT_EQ(said("style l { dashed true dashPattern 4, 2 }"),
        (Said { "Unexpected \",\"; this key takes one value: a list goes in quotes, as dashPattern "
                "\"4 2\"" }));
    // The bare spelling is shown only where it would be read.
    EXPECT_EQ(said("style l { labelOffset \"0,1e8\" }"),
        (Said { "labelOffset takes no more than 10 million pixels, not \"0,1e8\"" }));
    EXPECT_EQ(said("style relationship { labelOffset \"0,10\" }"),
        (Said {
            "labelOffset places one line's label, so it goes in the block that names it: `style "
            "name { labelOffset … }`" }));
}

// A style read from JSON or draw.io may hold a number as neither writes it in a text.
TEST(Styles, NumbersAreWrittenAsTheTextReadsThem)
{
    const auto written = [](std::string_view key, std::string_view value) {
        const std::string entry = dsl::print_style_entry(key, value);
        const auto parsed = dsl::parse("model {\n  a = system\n  l = a -> a\n}\n\nstyle "
            + std::string(key == "labelOffset" ? "l" : "a") + " { " + entry + " }\n");
        EXPECT_TRUE(parsed.diagnostics.empty())
            << entry << ": " << parsed.diagnostics.front().message;
        return entry;
    };
    EXPECT_EQ(written("strokeWidth", "1e-7"), "strokeWidth 0.0000001");
    EXPECT_EQ(written("strokeWidth", "1e+21"), "strokeWidth 1000000000000000000000");
    EXPECT_EQ(written("opacity", ".5"), "opacity 0.5");
    EXPECT_EQ(written("strokeWidth", "1.50"), "strokeWidth 1.50"); // read as it is
    EXPECT_EQ(written("labelOffset", "1e-7,-1e2"), "labelOffset 0.0000001, -100");
    // What is no number is left for the text to complain about, and a text stays one.
    EXPECT_EQ(dsl::print_style_entry("strokeWidth", "wide"), "strokeWidth wide");
    EXPECT_EQ(dsl::print_style_entry("strokeWidth", "Infinity"), "strokeWidth Infinity");
    EXPECT_EQ(dsl::print_style_entry("strokeWidth", " "), "strokeWidth \" \"");
    EXPECT_EQ(dsl::print_style_entry("dashed", "1e0"), "dashed \"1e0\"");
    EXPECT_EQ(dsl::print_style_entry("dashPattern", "1e2"), "dashPattern \"1e2\"");
}

TEST(DrawioTheme, ALibrarysIconStaysOneWhateverTheBlockThatNamesItSays)
{
    const std::vector<KindDef> kinds;
    Element e;
    e.id = "u";
    e.kind = "process";
    e.tags = { "user" };
    std::vector<StyleRule> rules(2);
    rules[0].target = StyleTarget::Elements;
    rules[0].tag = "user";
    rules[0].style.set("shape", "aws:user");
    rules[1].target = StyleTarget::Elements;
    rules[1].kind = "u"; // a block that names an item has the name where a kind would be
    rules[1].style.set("lineFontStyles", "0,1");
    EXPECT_FALSE(ImportedLooks(rules, kinds).look(e, std::nullopt));
    rules[0].style.set("fill", "red");
    EXPECT_TRUE(ImportedLooks(rules, kinds).look(e, std::nullopt));
}

TEST(DrawioTheme, AThemePlacesNoLineLabel)
{
    EXPECT_EQ(dsl::parse("kind flow = relationship { align left }\nmodel {\n}\n")
                  .diagnostics.at(0)
                  .message,
        "A line kind's look does not place its label: write align in `style relationship flow { … "
        "}`");
    // One warning, whichever of a repeated key's values the kind keeps.
    const auto repeated = dsl::parse(
        "kind flow = relationship { align justify align right align left }\nmodel {\n}\n");
    EXPECT_EQ(std::ranges::count_if(repeated.diagnostics,
                  [](const auto& d) { return d.message.starts_with("A line kind's look"); }),
        1);
    EXPECT_FALSE(repeated.model.kinds.at(0).style.find("align"));
    const auto parsed = dsl::parse(
        "theme mm extends mono { style relationship { align left } }\nmodel {\n  a = process\n}\n");
    ASSERT_EQ(parsed.diagnostics.size(), 1u);
    EXPECT_EQ(parsed.diagnostics[0].message,
        "A theme colours what the document draws and does not place labels: write align in the "
        "document's style block");
}

TEST(DrawioTheme, AnotherThemeKeepsWhereAnItemsBlockPutsItsLabelAndItsBox)
{
    // The theme is only a look: an adornment and a label stay where the import put them.
    const std::string text = R"(model {
  a = process "A" {
    icon = process ""
  }
  b = process "B"
  ab = a -> b "calls"
}
style a.icon { shape rect anchor 1, 0 anchorOffset -24, 4 }
style ab { labelAt -0.5, 10 labelOffset 0, 10 }
view v {
  include *
  layout fixed
  pin a at 0, 0 size 120, 60
  size a.icon 20, 16
  pin b at 300, 0 size 120, 60
}
)";
    for (const std::string theme : { "", "theme drawio\n", "theme dark\n" }) {
        auto r = dsl::parse(theme + text);
        ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics.front().message;
        auto view = dd::test::ok(resolve_view(r.model, "v"));
        auto geometry = dd::test::ok(layout(view, create_measure()));
        const Box& a = *geometry.nodes.find("a");
        const Box& icon = *geometry.nodes.find("a.icon");
        EXPECT_EQ(icon.x, a.x + 120 - 24) << theme;
        EXPECT_EQ(icon.y, a.y + 4) << theme;
        const NamedLooks looks(view.styles);
        const auto label = label_anchor_of(view.relationships.at(0), looks);
        ASSERT_TRUE(label) << theme;
        EXPECT_EQ(label->along, -0.5);
        EXPECT_EQ(label->away, 10);
        EXPECT_EQ(label->offset.y, 10);
    }
}

TEST(DrawioTheme, ADarkViewKeepsTheDrawioLooks)
{
    auto r = dsl::parse(R"(theme drawio
style tag "blue rect" { fill "#dae8fc" }
style a { rounded true }
model {
  a = process "A" tag "blue rect"
}
view v {
  include *
  theme dark
}
)");
    ASSERT_TRUE(r.diagnostics.empty()) << r.diagnostics.front().message;
    auto view = dd::test::ok(resolve_view(r.model, "v"));
    ASSERT_TRUE(view.elements[0].style);
    EXPECT_EQ(*view.elements[0].style, (Style { { "fill", "#dae8fc" }, { "rounded", "1" } }));
}

} // namespace style_test
