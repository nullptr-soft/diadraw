// The review's next steps: one key set for themes and styles (a theme's look is style rules), and
// kinds that carry their notation (built-in kinds for what the samples drew with `shape`, library
// shapes as kinds, and kinds a document declares), and style rules that can say everything (a
// rule's `shape`, a rule for one element, pools and lanes drawn as swimlanes by their kind).

#include <gtest/gtest.h>

#include <algorithm>
#include <memory>

#include "diadraw/base/json.hpp"
#include "diadraw/dsl/highlight.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/io/bpmn.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/io/plantuml.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/lsp/features.hpp"
#include "diadraw/model/json.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace notation_test {

using namespace dd;
using namespace dd::dsl;
using dd::test::theme_node;

namespace {

    using Ids = std::vector<std::string>;

    using test::summary;

} // namespace

// ── One key set for themes and styles ────────────────────────────────────────────────────────

TEST(ThemeRules, AThemesLookForAKindIsAStyleRule)
{
    auto r = parse(
        "theme brand {\n  style person { fill \"#08427b\" fontColor \"#ffffff\" }\n  style tag "
        "\"external\" { fill \"#999999\" }\n  style relationship { stroke \"#555555\" }\n}\n");
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(summary(r));
    ASSERT_EQ(r.model.themes.size(), 1u);
    ASSERT_EQ(r.model.themes[0].rules.size(), 3u);
    EXPECT_EQ(r.model.themes[0].rules[0].kind, std::optional<std::string>("person"));
    EXPECT_EQ(r.model.themes[0].rules[2].target, StyleTarget::Relationships);
    auto t = resolve_theme("brand", r.model.themes);
    ASSERT_TRUE(t);
    EXPECT_EQ(theme_node(*t, "person").text, "#ffffff");
    EXPECT_EQ(theme_node(*t, "system", { "external" }).fill, "#999999");
    EXPECT_EQ(t->edge, "#555555");
    EXPECT_EQ(print(r.model),
        "theme brand {\n  style person {\n    fill \"#08427b\"\n    fontColor \"#ffffff\"\n  }\n"
        "  style tag \"external\" {\n    fill \"#999999\"\n  }\n  style relationship {\n"
        "    stroke \"#555555\"\n  }\n}\n\nmodel {\n}\n");
}

TEST(ThemeRules, TheOldSpellingsAreErrorsThatSayWhatToWrite)
{
    auto r = parse(
        "theme brand {\n  node default { fill \"#ffffff\" }\n  node external { fill \"#eeeeee\" }\n"
        "  node person { fill \"#08427b\" }\n  edge \"#555555\"\n  edgeText \"#666666\"\n}\n");
    EXPECT_EQ(summary(r),
        (Ids { "2:8 error A theme's look for a kind is a style rule: write `style * { … }`",
            "3:8 error A theme's look for a kind is a style rule: write `style tag \"external\" { "
            "… }`",
            "4:8 error A theme's look for a kind is a style rule: write `style person { … }`",
            "5:3 error A theme colours lines with a rule: write `style relationship { stroke … }`",
            "6:3 error A theme colours lines with a rule: write `style relationship { fontColor … "
            "}`" }))
        << testing::PrintToString(summary(r));
    EXPECT_TRUE(r.model.themes.at(0).values.empty());
}

TEST(ThemeRules, AThemesRuleNamesKindsAndTagsNotIdsOrShapes)
{
    auto r = parse(R"(theme brand {
  style shop { fill "#ffffff" }
  style pay { fill "#ffffff" }
  style relationship pay { stroke "#000000" }
  style person { shape ellipse }
  style persn { fill "#ffffff" }
  style note { fill "#ffffcc" }
}
model {
  shop = system
  u = person
  pay = u -> shop
}
)");
    EXPECT_EQ(summary(r),
        (Ids { "2:9 error \"shop\" is an element's id, and a theme's rule names a kind: style the "
               "element in the document",
            "3:9 error \"pay\" is a line's name, and a theme's rule names a kind: style the line "
            "in the document",
            "4:22 error \"pay\" is a line's name, and a theme's rule names a kind: style the line "
            "in the document",
            "5:18 error A theme colours what the document draws and cannot set a shape: give the "
            "kind its shape in "
            "`kind` or in the document's `style` block",
            "6:9 warning No element has the kind \"persn\", so this style block applies to "
            "nothing; did you mean "
            "person?" }))
        << testing::PrintToString(summary(r));
}

TEST(ThemeRules, TheThemeIsTheLowestLayer)
{
    auto r = parse(R"(kind store = database { fill "#00ff00" }
theme brand {
  style system { stroke "#222222" }
  style database { fill "#333333" }
  style tag "x" { stroke "#444444" }
}
theme brand
style system { fill "#ff0000" }
model {
  a = system
  b = store
  c = container tag "x"
  d = database
}
)");
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(summary(r));
    std::string svg = test::render(with_default_view(r.model), "default");
    // The document's rule over the theme's, a declared kind's look over the theme's rule for its
    // base, the theme's tag rule over its kind rules.
    const NodeStyle container = theme_node(default_theme(), "container");
    EXPECT_TRUE(
        test::contains(test::item_svg(svg, "dd-node", "a"), "fill=\"#ff0000\" stroke=\"#222222\""))
        << svg;
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "b"), "fill=\"#00ff00\"")) << svg;
    EXPECT_TRUE(test::contains(
        test::item_svg(svg, "dd-node", "c"), "fill=\"" + container.fill + "\" stroke=\"#444444\""))
        << svg;
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "d"), "fill=\"#333333\"")) << svg;
}

TEST(ThemeRules, EditingARuleRewritesItInPlace)
{
    const std::string source
        = "theme brand {\n  style person { fill \"#08427b\" }\n  style relationship { stroke "
          "\"#555555\" }\n}\n\nmodel {\n  u = person\n}\n";
    ThemeDef t = parse(source).model.themes.at(0);
    t.rules[0].style.set("fontColor", "#ffffff");
    t.rules[1].style.set("stroke", "#000000");
    t.rules.push_back(
        { StyleTarget::Elements, std::nullopt, std::string("x"), Style { { "fill", "#eeeeee" } } });
    auto u = test::ok(update_source(source, op::UpdateTheme { t }));
    EXPECT_NE(u.source.find("  style person { fill \"#08427b\" fontColor \"#ffffff\" }\n"
                            "  style relationship { stroke \"#000000\" }\n"
                            "  style tag \"x\" {\n    fill \"#eeeeee\"\n  }\n}"),
        std::string::npos)
        << u.source;
    // Removing the last rule deletes its block.
    ThemeDef fewer = parse(source).model.themes.at(0);
    fewer.rules.pop_back();
    auto v = test::ok(update_source(source, op::UpdateTheme { fewer }));
    EXPECT_EQ(v.source.find("style relationship"), std::string::npos) << v.source;
}

TEST(ThemeRules, EditingOneRuleLeavesTheOthersAsWritten)
{
    const std::string source = "theme brand {\n"
                               "  // people\n"
                               "  style person { fill \"#08427b\" }\n"
                               "  // systems\n"
                               "  style system { fill \"#1168bd\" }\n"
                               "  style relationship { stroke \"#555555\" }\n"
                               "}\n";
    const ThemeDef before = parse(source).model.themes.at(0);
    // Removing the first rule deletes its block only.
    ThemeDef fewer = before;
    fewer.rules.erase(fewer.rules.begin());
    auto removed = test::ok(update_source(source, op::UpdateTheme { fewer }));
    EXPECT_EQ(removed.source,
        "theme brand {\n  // people\n  // systems\n  style system { fill \"#1168bd\" }\n"
        "  style relationship { stroke \"#555555\" }\n}\n");
    EXPECT_TRUE(removed.minimal);
    // Between two rules that stay, an old rule left over is rewritten in place and a new one goes
    // before the next rule that stays.
    ThemeDef changed = before;
    changed.rules[1].kind = "container";
    changed.rules.insert(changed.rules.begin() + 1,
        { StyleTarget::Elements, std::nullopt, std::string("x"), Style { { "fill", "#eeeeee" } } });
    auto edited = test::ok(update_source(source, op::UpdateTheme { changed }));
    EXPECT_EQ(edited.source,
        "theme brand {\n  // people\n  style person { fill \"#08427b\" }\n  // systems\n"
        "  style tag \"x\" { fill \"#eeeeee\" }\n"
        "  style container {\n    fill \"#1168bd\"\n  }\n  style relationship { stroke \"#555555\" "
        "}\n}\n");
    EXPECT_TRUE(edited.minimal);
}

TEST(ThemeRules, AStyleAtTheStartOfALineEndsAnUnclosedTheme)
{
    auto r = parse("theme t {\n  background \"#ffffff\"\n  style person { fill \"#000000\" "
                   "}\nstyle web { fill \"#ff0000\" }\n"
                   "model {\n  web = system\n}\n");
    ASSERT_EQ(r.model.themes.size(), 1u);
    EXPECT_EQ(r.model.themes[0].rules.size(), 1u);
    EXPECT_EQ(r.model.styles.size(), 1u);
    EXPECT_EQ(summary(r), (Ids { "4:1 error Theme \"t\" is not closed: add } before \"style\"" }))
        << testing::PrintToString(summary(r));
}

TEST(ThemeRules, AStyleKeyAtAThemesTopSaysToWriteARule)
{
    auto r = parse("theme t {\n  fill \"#000000\"\n  backgrond \"#ffffff\"\n}\n");
    EXPECT_EQ(summary(r),
        (Ids {
            "2:3 warning Unknown theme key \"fill\": a theme colours elements with a rule, such as "
            "style * { fill … }",
            "3:3 warning Unknown theme key \"backgrond\"; did you mean background?" }))
        << testing::PrintToString(summary(r));
    auto stray = parse("theme t { 42 }\n");
    ASSERT_FALSE(stray.diagnostics.empty());
    EXPECT_NE(stray.diagnostics[0].message.find("style * {"), std::string::npos)
        << stray.diagnostics[0].message;
}

TEST(ThemeRules, ALibrarysThemeIsCheckedAndReadByItsKinds)
{
    auto bundle = Json::parse(
        R"({"format":"diadraw-library","formatVersion":1,"name":"acme-brand","version":"1.0.0",
    "license":"MIT","kinds":{"topic":{"base":"component"}},"shapes":{"gateway":{"base":"hexagon","kind":"component"}},
    "relationships":{"flow":{"label":"Flow"}},
    "themes":{"new":{"rules":[{"kind":"gateway","style":{"fill":"#00aa00"}},{"kind":"topik","style":{"fill":"#eeeeee"}},
                              {"kind":"dep:thing","style":{"fill":"#eeeeee"}},
                              {"target":"relationships","kind":"flw","style":{"stroke":"#cccccc"}},
                              {"kind":"system","style":{"strokeWidth":2,"fil":"#000000"}}]}}})");
    ASSERT_TRUE(bundle);
    Ids issues;
    for (const auto& i : library::validate_manifest(*bundle)) {
        issues.push_back((i.error ? "E " : "W ") + i.message + " @" + i.path.value_or(""));
    }
    EXPECT_EQ(issues,
        (Ids { "W No kind \"topik\" in this library or built in; did you mean topic? "
               "@themes.new.rules.1.kind",
            "W No relationship kind \"flw\" in this library or built in; did you mean flow? "
            "@themes.new.rules.3.kind",
            "E A style value is a string @themes.new.rules.4.style.strokeWidth",
            "W Unknown element style key \"fil\" @themes.new.rules.4.style.fil" }))
        << testing::PrintToString(issues);
    // A shape that draws a kind is the library's kind too.
    auto good = Json::parse(
        R"({"format":"diadraw-library","formatVersion":1,"name":"acme-brand","version":"1.0.0",
    "license":"MIT","shapes":{"gateway":{"base":"hexagon","kind":"component"}},
    "themes":{"new":{"rules":[{"kind":"gateway","style":{"fill":"#00aa00"}}]}}})");
    ASSERT_TRUE(good);
    library::LibrarySet lib(
        { { { "acme-brand", "^1", "acme" }, std::make_shared<const Json>(*good) } });
    auto def = lib.theme("acme:new");
    ASSERT_TRUE(def);
    EXPECT_EQ(def->rules.at(0).kind, "acme:gateway");
}

TEST(ThemeRules, ALibrarysThemeInTheOldFormIsReportedNotTheLibrary)
{
    const std::string text
        = R"({"format":"diadraw-library","formatVersion":1,"name":"acme-brand","version":"1.0.0",
    "license":"MIT","shapes":{"box":{"base":"rect"}},"themes":{"old":{"edge":"#000000"},"fine":{"background":"#ffffff"}}})";
    auto bundle = library::parse_bundle(text);
    ASSERT_TRUE(bundle); // the library stays usable
    library::LibrarySet lib(
        { { { "acme-brand", "^1", "acme" }, std::make_shared<const Json>(*bundle) } });
    EXPECT_TRUE(lib.has("acme:box"));
    EXPECT_FALSE(lib.theme("acme:old"));
    EXPECT_TRUE(lib.theme("acme:fine"));
    EXPECT_FALSE(lib.theme_problem("acme:fine"));
    EXPECT_EQ(lib.theme_problem("acme:nope"), "No theme \"acme:nope\" in its library");
    EXPECT_EQ(lib.theme_problem("acme:old"),
        "The library's theme \"acme:old\" cannot be read: A theme colours lines with a rule: write "
        "\"rules\": [{ "
        "\"target\": \"relationships\", \"style\": { \"stroke\": … } }] (the library needs an "
        "update)");
    EXPECT_FALSE(lib.theme_problem("other:old"));
}

TEST(ThemeRules, LibraryThemesAreRulesAndNameTheLibrarysKinds)
{
    auto bundle = Json::parse(
        R"({"format":"diadraw-library","formatVersion":1,"name":"acme-brand","version":"1.0.0",
    "license":"MIT","kinds":{"gadget":{"base":"component"}},
    "themes":{"new":{"rules":[{"kind":"gadget","style":{"fill":"#eeeeee"}},{"kind":"system","style":{"fill":"#dddddd"}},
                              {"target":"relationships","style":{"stroke":"#cccccc"}}]},
              "old":{"nodes":{"system":{"fill":"#ffffff"}},"edge":"#000000",
                     "rules":[{"kind":"system","style":{"shape":"ellipse"}}]}}})");
    ASSERT_TRUE(bundle);
    library::LibrarySet lib(
        { { { "acme-brand", "^1", "acme" }, std::make_shared<const Json>(*bundle) } });
    auto theme = resolve_theme("acme:new", { }, lib.theme_resolver());
    ASSERT_TRUE(theme);
    EXPECT_EQ(theme_node(*theme, "acme:gadget").fill, "#eeeeee");
    EXPECT_EQ(theme_node(*theme, "system").fill, "#dddddd");
    EXPECT_EQ(theme->edge, "#cccccc");

    Ids issues;
    for (const auto& i : library::validate_manifest(*bundle)) {
        issues.push_back((i.error ? "E " : "W ") + i.message);
    }
    EXPECT_EQ(issues,
        (Ids { "E A theme's look for a kind is a rule: write \"rules\": [{ \"kind\": …, \"style\": "
               "{ … } }]",
            "E A theme colours lines with a rule: write \"rules\": [{ \"target\": "
            "\"relationships\", "
            "\"style\": { \"stroke\": … } }]",
            "E A theme colours what a document draws and cannot set a shape" }))
        << testing::PrintToString(issues);
}

TEST(ThemeRules, AStyleBlockWarnsOnText)
{
    auto r = parse("style person { text \"#ffffff\" fontColor \"#000000\" }\n");
    EXPECT_EQ(summary(r), (Ids { "1:16 warning Unknown style key \"text\": the key is fontColor" }))
        << testing::PrintToString(summary(r));
}

// ── Kinds carry their notation ───────────────────────────────────────────────────────────────

namespace {

    Ids labels(const std::vector<lsp::Completion>& items)
    {
        Ids out;
        for (const auto& c : items) {
            out.push_back(c.label);
        }
        return out;
    }

    Ids completions_at(std::string text)
    {
        auto at = text.find('|');
        text.erase(at, 1);
        return labels(lsp::completions(text, at, parse(text)));
    }

    bool has(const Ids& ids, const std::string& id)
    {
        return std::find(ids.begin(), ids.end(), id) != ids.end();
    }

    const Element& drawn(const ResolvedView& view, std::string_view id)
    {
        auto it = std::find_if(view.elements.begin(), view.elements.end(),
            [&](const Element& e) { return e.id == id; });
        if (it == view.elements.end()) {
            test::stop("no element " + std::string(id));
        }
        return *it;
    }

} // namespace

TEST(ThemeRules, CompletionsInAThemeOfferItsKeysAndRules)
{
    const auto doc = std::string("model {\n  web = system\n}\ntheme brand {\n");
    auto top = completions_at(doc + "  |\n}\n");
    EXPECT_TRUE(has(top, "background") && has(top, "style")) << testing::PrintToString(top);
    EXPECT_TRUE(completions_at(doc + "  fontFamily \"Ar|\n}\n").empty());
    // A colour key offers the web's colour names; another key's value has no list.
    EXPECT_TRUE(has(completions_at(doc + "  background |\n}\n"), "midnightblue"));
    EXPECT_TRUE(completions_at(doc + "  fontSize |\n}\n").empty());
    auto selector = completions_at(doc + "  style |\n}\n");
    EXPECT_TRUE(has(selector, "person")) << testing::PrintToString(selector);
    EXPECT_FALSE(has(selector, "web")) << testing::PrintToString(selector);
    auto keys = completions_at(doc + "  style person {\n    |\n  }\n}\n");
    EXPECT_TRUE(has(keys, "fill")) << testing::PrintToString(keys);
    EXPECT_FALSE(has(keys, "shape")) << testing::PrintToString(keys);
    auto line_keys = completions_at(doc + "  style relationship {\n    |\n  }\n}\n");
    EXPECT_TRUE(has(line_keys, "stroke") && !has(line_keys, "fill"))
        << testing::PrintToString(line_keys);
}

TEST(NotationKinds, UmlKindsComeFromTheLibraryWithTheirNotation)
{
    // The uml library's kinds, under any alias: the renderer goes by the library's name.
    auto r = parse(R"(import "uml" as u
model {
  paid  = u:state "Paid"
  pay   = u:usecase "Pay"
  clerk = u:actor "Clerk"
  api   = u:interface "IPayment"
  begin = u:initial ""
  done  = u:final ""
  split = u:fork ""
  merge = u:join ""
}
)");
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(summary(r));
    LibraryArt art = test::builtin_art(r.model);
    const std::pair<const char*, const char*> drawn_as[] = { { "state", "rounded" },
        { "usecase", "ellipse" }, { "actor", "actor" }, { "interface", "interface" },
        { "initial", "circle" }, { "final", "circle" }, { "fork", "bar" }, { "join", "bar" } };
    for (const auto& [kind, shape] : drawn_as) {
        Element e;
        e.kind = std::string("u:") + kind;
        EXPECT_EQ(with_kind(e, art.kinds).shape, std::optional<std::string>(shape)) << kind;
        EXPECT_EQ(notation_of(e, art.kinds), std::string("uml:") + kind);
    }

    std::string svg = test::render_with_libraries(with_default_view(r.model), "default");
    // The initial node and the bars are solid in the theme's text colour; the final node is a ring.
    const NodeStyle& ink = default_theme().base;
    EXPECT_TRUE(
        test::contains(test::item_svg(svg, "dd-node", "begin"), "fill=\"" + ink.text + "\""))
        << svg;
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "split"),
        "fill=\"" + ink.text + "\" stroke=\"" + ink.text + "\""))
        << svg;
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "done"), "stroke-width=\"4\""))
        << svg;
    // An interface's name is plain, under its lollipop.
    EXPECT_FALSE(test::contains(test::item_svg(svg, "dd-node", "api"), "font-weight=\"bold\""))
        << svg;
}

TEST(NotationKinds, ADocumentDeclaresItsOwnKinds)
{
    auto r = parse(R"(kind step = process {
  shape ellipse
  fill "#ff0000"
  strokeWidth 3
}

kind substep = step { stroke "#00ff00" }

style substep { strokeWidth 5 }
style process { fill "#0000ff" }

model {
  a = step "A"
  b = substep "B"
  c = process "C"
  a2 = step "A2"
}
style a2 { shape rect }
)");
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(summary(r));
    ASSERT_EQ(r.model.kinds.size(), 2u);
    EXPECT_EQ(r.model.kinds[0].base, "process");
    EXPECT_EQ(r.model.kinds[0].shape, "ellipse");
    EXPECT_EQ(*r.model.kinds[1].style.find("stroke"), "#00ff00");
    // The model keeps the kind as written; a view draws it as the kind it comes down to.
    EXPECT_EQ(r.model.elements.find("b")->kind, "substep");
    auto view = test::ok(resolve_view(with_default_view(r.model), "default"));
    const Element& b = drawn(view, "b");
    EXPECT_EQ(b.kind, "process");
    EXPECT_EQ(b.declared_kinds, (Ids { "substep", "step" }));
    EXPECT_EQ(b.shape, "ellipse");
    EXPECT_EQ(b.written_kind(), "substep");
    // Worked out once per kind, an element's own shape still wins.
    EXPECT_EQ(drawn(view, "a2").shape, "rect");
    EXPECT_EQ(drawn(view, "a").shape, "ellipse");

    std::string svg = test::render(with_default_view(r.model), "default");
    // The kind's look over the theme, its base's under its own, the style blocks over both; a block
    // for the base kind reaches the kinds declared from it, over their own look.
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "a"), "<ellipse")) << svg;
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "a"), "fill=\"#0000ff\"")) << svg;
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "a"), "stroke-width=\"3\"")) << svg;
    EXPECT_TRUE(
        test::contains(test::item_svg(svg, "dd-node", "b"), "fill=\"#0000ff\" stroke=\"#00ff00\""))
        << svg;
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "b"), "stroke-width=\"5\"")) << svg;
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "c"), "fill=\"#0000ff\"")) << svg;
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "a2"), "<rect")) << svg;
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "a2"), "fill=\"#0000ff\"")) << svg;
}

TEST(NotationKinds, EveryThemeColoursAQueueLikeADatabase)
{
    for (const std::string& name : theme_names()) {
        EXPECT_EQ(theme_node(*find_theme(name), "queue").fill,
            theme_node(*find_theme(name), "database").fill)
            << name;
    }
    auto r = parse("theme dark\nmodel { q = queue \"Jobs\" }\n");
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(summary(r));
    std::string svg = test::render(with_default_view(r.model), "default");
    const NodeStyle queue = theme_node(*find_theme("dark"), "queue");
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "q"), "fill=\"" + queue.fill + "\""))
        << svg;
}

TEST(NotationKinds, ADeclaredKindTakesItsBasesThemeColoursAndShape)
{
    auto r = parse("kind store = database {}\ntheme dark\nmodel { s = store \"Orders\" }\n");
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(summary(r));
    std::string svg = test::render(with_default_view(r.model), "default");
    const NodeStyle db = theme_node(*find_theme("dark"), "database");
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "s"), "fill=\"" + db.fill + "\""))
        << svg;
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "s"), "<path"))
        << svg; // the cylinder

    // A theme can colour the declared kind itself.
    auto themed
        = parse("kind store = database {}\ntheme t { style store { fill \"#abcdef\" } }\ntheme t\n"
                "model { s = store \"Orders\" }\n");
    EXPECT_TRUE(test::contains(
        test::item_svg(test::render(with_default_view(themed.model), "default"), "dd-node", "s"),
        "fill=\"#abcdef\""));
}

TEST(NotationKinds, MistakesInADeclarationAreReported)
{
    auto r = parse(R"(import "acme@^1" as acme
kind note = process {}
kind step = process {}
kind step = decision {}
kind odd = widget { colour "#fff" text "#000" }
kind lib = other:thing {}
kind a = b {}
kind b = a {}
model {
  x = stepp "X"
}
)");
    EXPECT_EQ(summary(r),
        (Ids {
            "2:6 error \"note\" is the base of the kinds drawn as a note; give yours another name, "
            "built on it: kind remark = note { }",
            "4:6 error Kind \"step\" is already declared",
            "5:12 warning Unknown element kind \"widget\"",
            "5:21 warning Unknown style key \"colour\": the key is fontColor (text) or fill",
            "5:35 warning Unknown style key \"text\": the key is fontColor",
            "6:12 warning No library is imported as \"other\"; write import \"…\" as other",
            "7:10 error Kind \"a\" is a kind of itself",
            "8:10 error Kind \"b\" is a kind of itself",
            "10:7 warning Unknown element kind \"stepp\"; did you mean step?",
        }))
        << testing::PrintToString(summary(r));
    // A cycle still draws: the chain stops at the repeat.
    auto view = test::ok(resolve_view(
        with_default_view(parse("kind a = b {}\nkind b = a {}\nmodel { x = a }\n").model),
        "default"));
    EXPECT_EQ(drawn(view, "x").declared_kinds, (Ids { "a", "b" }));
}

TEST(NotationKinds, AQuotedShapeIsTheShapeToo)
{
    auto r = parse("kind phase = process { shape \"ellipse\" fill \"#ffffff\" }\n");
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(summary(r));
    ASSERT_EQ(r.model.kinds.size(), 1u);
    EXPECT_EQ(r.model.kinds[0].shape, "ellipse");
    EXPECT_FALSE(r.model.kinds[0].style.find("shape"));
    EXPECT_EQ(print(r.model),
        "kind phase = process {\n  shape ellipse\n  fill \"#ffffff\"\n}\n\nmodel {\n}\n");
    ASSERT_TRUE(r.source_map.kinds[0].shape);
    EXPECT_EQ(r.source_map.kinds[0].shape->from, 30u); // inside the quotes
    EXPECT_EQ(r.source_map.kinds[0].shape->to, 37u);

    // Only a name the clause could hold: anything else would print as text that does not parse.
    auto odd = parse("kind a = process { shape \"my shape\" }\nkind b = process { shape \"\" "
                     "}\nkind c = process { shape 3 }\n"
                     "kind d = process { shape \"ell\\x69pse\" }\nkind e = process { shape ellipse "
                     "shape \"my shape\" }\n");
    auto found = summary(odd);
    EXPECT_EQ(found,
        (Ids { "1:26 error A shape is a name, such as ellipse or c4:database",
            "2:26 error A shape is a name, such as ellipse or c4:database",
            "3:26 error A shape is a name, such as ellipse or c4:database",
            "4:26 error A shape is a name, such as ellipse or c4:database",
            // refused, so not a repeat: the first shape stays
            "5:40 error A shape is a name, such as ellipse or c4:database" }))
        << testing::PrintToString(found);
    for (const auto& k : odd.model.kinds) {
        EXPECT_EQ(k.shape.has_value(), k.name == "e") << k.name;
    }
    EXPECT_EQ(odd.model.kinds.back().shape, "ellipse");
    EXPECT_TRUE(parse(print(odd.model)).diagnostics.empty());

    // A quoted shape and the clause count as one clause, in either order.
    auto twice = parse("kind a = process { shape ellipse shape \"rect\" }\nkind b = process { "
                       "shape \"rect\" shape ellipse }\n");
    auto warned = summary(twice);
    EXPECT_EQ(warned,
        (Ids { "1:34 warning `shape` is already set here; the last one wins",
            "2:33 warning `shape` is already set here; the last one wins" }))
        << testing::PrintToString(warned);
}

TEST(NotationKinds, DefaultAndExternalAreOrdinaryKinds)
{
    // A theme once gave both names a meaning (`node default`, `node external`); its rules do not.
    auto r = parse("kind default = process {}\nkind external = process {}\n");
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(summary(r));
    EXPECT_EQ(r.model.kinds.size(), 2u);
}

TEST(NotationKinds, KindIsStillAnIdInAModel)
{
    auto r = parse("model {\n  kind = process \"Kind\"\n  x = process\n  kind -> x\n}\n");
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(summary(r));
    EXPECT_TRUE(r.model.elements.contains("kind"));
    ASSERT_EQ(r.model.relationships.size(), 1u);
    EXPECT_EQ(r.model.relationships.begin()->source.element, "kind");
    EXPECT_TRUE(r.model.kinds.empty());
}

TEST(NotationKinds, AModelLeftOpenStillReadsTheNextKind)
{
    auto r = parse("model {\n  a = process\nkind phase = process {}\n");
    EXPECT_EQ(
        summary(r), (Ids { "3:1 error The model block is not closed: add } before \"kind\"" }))
        << testing::PrintToString(summary(r));
    EXPECT_TRUE(r.model.elements.contains("a"));
    ASSERT_EQ(r.model.kinds.size(), 1u);
    EXPECT_EQ(r.model.kinds[0].name, "phase");
}

TEST(NotationKinds, LibraryReferencesInDeclarationsAreChecked)
{
    auto bundle = Json::parse(
        R"({"format":"diadraw-library","formatVersion":1,"name":"acme","version":"1.0.0",
    "license":"MIT","shapes":{"gear":{"base":"rect"}},"kinds":{"service":{"base":"hexagon"}}})");
    ASSERT_TRUE(bundle);
    library::LibrarySet lib(
        { { { "acme", "^1", "acme" }, std::make_shared<const Json>(*bundle) } });
    auto r = parse(R"(import "acme@^1" as acme
kind good = acme:service { shape acme:gear }
kind bad = acme:missing { shape acme:nope }
)");
    auto unknown = library::LibraryCheck(r.model, lib).unknown_references();
    ASSERT_EQ(unknown.size(), 2u);
    EXPECT_EQ(unknown[0].declared_kind, "bad");
    EXPECT_TRUE(unknown[0].kind);
    EXPECT_EQ(unknown[0].ref, "acme:missing");
    EXPECT_EQ(unknown[1].ref, "acme:nope");
    EXPECT_FALSE(unknown[1].kind);
    EXPECT_EQ(unknown[1].owner(), "kind bad");
    EXPECT_TRUE(unknown[1].element.empty());
}

TEST(NotationKinds, AnUnfinishedDeclarationSaysWhatIsMissing)
{
    EXPECT_EQ(summary(parse("kind phase = {}\n")),
        (Ids {
            "1:14 error Expected the kind it is a kind of after =, such as process, found \"{\"" }))
        << testing::PrintToString(summary(parse("kind phase = {}\n")));
    EXPECT_EQ(summary(parse("kind phase = process { fill }\n")),
        (Ids { "1:29 error Expected a value after the key, as fill \"#ffffff\", found \"}\"" }))
        << testing::PrintToString(summary(parse("kind phase = process { fill }\n")));
}

TEST(NotationKinds, DeclarationsPrintAndRoundTrip)
{
    const std::string source = R"(theme dark

kind phase = process {
  shape rounded
  fill "#ffffff"
}

kind marker {}

style phase {
  stroke "#000000"
}

model {
  paid = phase "Paid"
  m = marker
}
)";
    auto r = parse(source);
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(summary(r));
    EXPECT_EQ(print(r.model), source);
    // And through JSON, as hosts and the C API pass models.
    auto back = test::ok(model_from_json(to_json(r.model)));
    EXPECT_EQ(back, r.model);
}

TEST(NotationKinds, EditorsOfferDeclaredKinds)
{
    const std::string decl = "kind phase = process {}\n";
    EXPECT_TRUE(has(completions_at(decl + "model {\n  a = |\n}\n"), "phase"));
    EXPECT_TRUE(has(completions_at(decl + "model {\n  a = |\n}\n"), "database"));
    EXPECT_TRUE(has(completions_at(decl + "style |"), "phase"));
    EXPECT_TRUE(has(completions_at("|"), "kind"));
    auto inside = completions_at("kind phase = process {\n  |\n}\n");
    EXPECT_TRUE(has(inside, "shape"));
    EXPECT_TRUE(has(inside, "fill"));
    EXPECT_TRUE(has(completions_at("kind phase = process {\n  shape |\n}\n"), "ellipse"));

    // `kind` is a keyword, the declared name a definition and the base a kind.
    auto tokens = highlight("kind phase = process {}");
    ASSERT_GE(tokens.size(), 3u);
    EXPECT_EQ(tokens[0].kind, TokenKind::Keyword);
    EXPECT_EQ(tokens[1].kind, TokenKind::Definition);
    auto base = std::find_if(
        tokens.begin(), tokens.end(), [](const Token& t) { return t.kind == TokenKind::Kind; });
    ASSERT_NE(base, tokens.end());
    EXPECT_EQ(base->from, 13u);
}

TEST(NotationKinds, ALibraryShapeThatNamesItsKindIsAKind)
{
    auto bundle = Json::parse(
        R"({"format":"diadraw-library","formatVersion":1,"name":"acme","version":"1.0.0",
    "license":"MIT","shapes":{
      "user_task":{"base":"rounded","label":"User task","kind":"task"},
      "squiggle":{"base":"rect"}}})");
    ASSERT_TRUE(bundle);
    library::LibrarySet lib(
        { { { "acme", "^1", "acme" }, std::make_shared<const Json>(*bundle) } });
    auto kind = lib.kind("acme:user_task");
    ASSERT_TRUE(kind);
    EXPECT_EQ(kind->shape, "acme:user_task");
    EXPECT_EQ(kind->label, "User task");
    EXPECT_FALSE(lib.kind("acme:squiggle")); // a shape that names no kind is only a shape
    EXPECT_EQ(kind->base, "task");

    auto r = parse("import \"acme@^1\"\nmodel {\n  check = acme:user_task \"Check order\"\n}\n");
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(summary(r));
    EXPECT_TRUE(library::LibraryCheck(r.model, lib).unknown_references().empty());
}

TEST(NotationKinds, AShapeUsedAsAKindTakesTheColoursAndStereotypeOfItsKind)
{
    Theme theme = default_theme();
    theme.rules.push_back({ StyleTarget::Elements, std::string("task"), std::nullopt,
        Style { { "fill", "#abcdef" }, { "stroke", "#123456" }, { "fontColor", "#654321" } } });
    RenderOptions options;
    options.theme = &theme;
    options.kinds = [](const std::string& kind) -> std::optional<KindArt> {
        KindArt art;
        art.shape = "rect";
        if (kind == "lib:user_task") {
            art.base = "task";
        } else if (kind == "lib:box") {
            art.base = "container";
        } else {
            return std::nullopt;
        }
        return art;
    };
    auto model = parse(R"(model {
  check = lib:user_task "Check"
  app = lib:box "App" {
    db = database "DB"
  }
}
view all { include * }
)")
                     .model;
    std::string svg = test::render(model, "all", options);
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "check"), "#abcdef")) << svg;
    EXPECT_TRUE(test::contains(svg, "[container]")) << svg;
}

TEST(ThemeRules, ALibraryKindsColoursAreItsLookOverTheTheme)
{
    // As a declared kind's look is: the theme's rule for the kind gives only what the kind leaves.
    Theme theme = default_theme();
    theme.rules.push_back({ StyleTarget::Elements, std::string("lib:topic"), std::nullopt,
        Style { { "fill", "#ff00ff" }, { "stroke", "#123456" } } });
    RenderOptions options;
    options.theme = &theme;
    options.kinds = [](const std::string& kind) -> std::optional<KindArt> {
        if (kind != "lib:topic") {
            return std::nullopt;
        }
        KindArt art;
        art.shape = "rect";
        art.fill = "#fde68a";
        return art;
    };
    auto model = parse("model {\n  t = lib:topic \"Topic\"\n  u = lib:topic \"Other\"\n}\nstyle u "
                       "{ fill \"#000001\" }\n"
                       "view all { include * }\n")
                     .model;
    std::string svg = test::render(model, "all", options);
    EXPECT_TRUE(
        test::contains(test::item_svg(svg, "dd-node", "t"), "fill=\"#fde68a\" stroke=\"#123456\""))
        << svg;
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "u"), "fill=\"#000001\"")) << svg;
}

TEST(ThemeRules, ALabelOutsideItsShapeTakesTheCanvasTextColour)
{
    // The theme's external rule gives white text for its grey fill; an actor's label sits under the
    // figure, on the canvas, where white would not show.
    RenderOptions options;
    options.kinds = [](const std::string& kind) -> std::optional<KindArt> {
        if (kind != "lib:actor") {
            return std::nullopt;
        }
        KindArt art;
        art.shape = "actor";
        return art;
    };
    auto model = parse("model {\n  bank = lib:actor \"Payment provider\" tag \"external\"\n"
                       "  web = container \"Web\" tag \"external\"\n  dot = lib:actor \"Dot\" tag "
                       "\"external\"\n}\n"
                       "style dot { fontColor \"#ff0000\" }\nview all { include * }\n")
                     .model;
    std::string svg = test::render(model, "all", options);
    const std::string canvas = "fill=\"" + default_theme().label_text + "\">Payment provider";
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "bank"), canvas)) << svg;
    // Inside the shape the theme's text colour stays; a document's fontColor wins outside too.
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "web"), "fill=\"#ffffff\">Web"))
        << svg;
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "dot"), "fill=\"#ff0000\">Dot"))
        << svg;
}

TEST(NotationKinds, AShapeNamingALibraryKindTakesThatKindsLookInAnyOrder)
{
    RenderOptions options;
    options.kinds = [](const std::string& kind) -> std::optional<KindArt> {
        KindArt art;
        art.shape = "rect";
        if (kind == "lib:gear") {
            art.base = "lib:service";
        } else if (kind == "lib:service") {
            art.fill = "#abcdef";
            art.stereotype = "service";
        } else {
            return std::nullopt;
        }
        return art;
    };
    // No element of lib.service comes first, or at all.
    auto model = parse("model {\n  h = lib:gear \"H\"\n  g = lib:gear \"G\" {\n    c = process "
                       "\"C\"\n  }\n}\nview all { include * }\n")
                     .model;
    std::string svg = test::render(model, "all", options);
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "h"), "fill=\"#abcdef\"")) << svg;
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "g"), "G [service]")) << svg;
}

TEST(NotationKinds, ExportsReadTheKind)
{
    auto r = parse(R"(import "bpmn" as b
import "uml" as u
kind step = b:task { shape hexagon fill "#ff0000" }
model {
  check = b:usertask "Check order"
  s = step "Step"
  go = u:initial ""
}
view v {
  include *
  layout fixed
  pin check at 0, 0
  pin s at 200, 0
  pin go at 400, 0
}
)");
    auto pages = io::fixed_pages(r.model);
    ASSERT_EQ(pages.size(), 1u);
    std::string bpmn = io::export_bpmn(r.model, pages);
    EXPECT_TRUE(test::contains(bpmn, "<bpmn:userTask id=\"check\"")) << bpmn;
    EXPECT_TRUE(test::contains(bpmn, "<bpmn:task id=\"s\"")) << bpmn;

    std::string drawio = io::export_drawio(r.model,
        { io::DrawioPage { "v", pages[0].nodes, pages[0].edges } }, test::builtin_art(r.model));
    EXPECT_TRUE(test::contains(drawio,
        "shape=hexagon;perimeter=hexagonPerimeter2;whiteSpace=wrap;html=1;fillColor=#ff0000;"))
        << drawio;
    EXPECT_TRUE(test::contains(drawio,
        "ellipse;aspect=fixed;whiteSpace=wrap;html=1;fillColor=#000000;strokeColor=#000000;"))
        << drawio;
}

TEST(NotationKinds, DrawnKindsExportAndClipByTheirOutline)
{
    auto r = parse(R"(import "bpmn" as b
model {
  t = b:task "Task"
  sp = b:subprocess "Sub"
  c = b:conversation "Talk"
  go = b:start "Go"
  x = b:exclusive "Which?"
  u = b:usertask "Approve"
}
view v {
  include *
  layout fixed
  pin t at 0, 0
  pin sp at 200, 0
  pin c at 400, 0
  pin go at 600, 0
  pin x at 800, 0
  pin u at 1000, 0
}
)");
    ASSERT_TRUE(r.diagnostics.empty()) << testing::PrintToString(summary(r));
    LibraryArt art = test::builtin_art(r.model);
    auto pages = io::fixed_pages(r.model);
    ASSERT_EQ(pages.size(), 1u);
    std::string drawio = io::export_drawio(
        r.model, { io::DrawioPage { "v", pages[0].nodes, pages[0].edges } }, art);
    auto style_of = [&](const std::string& id) {
        auto at = drawio.find("id=\"" + id + "\"");
        if (at == std::string::npos) {
            return std::string();
        }
        auto from = drawio.find("style=\"", at);
        if (from == std::string::npos) {
            return std::string();
        }
        from += 7;
        return drawio.substr(from, drawio.find('"', from) - from);
    };
    EXPECT_TRUE(test::contains(style_of("t"), "rounded=1")) << drawio;
    EXPECT_TRUE(test::contains(style_of("sp"), "rounded=1")) << drawio;
    EXPECT_TRUE(test::contains(style_of("c"), "shape=hexagon")) << drawio;
    EXPECT_TRUE(test::contains(style_of("go"), "ellipse")) << drawio;
    EXPECT_TRUE(test::contains(style_of("x"), "rhombus")) << drawio;
    EXPECT_TRUE(test::contains(style_of("u"), "rounded=1")) << drawio;

    // Layered layout carries edges on to the same outlines.
    Measure measure = create_measure(default_theme(), art.shapes, art.kinds);
    ASSERT_TRUE(measure.outline);
    auto outline = [&](const char* id) { return measure.outline(*r.model.elements.find(id)); };
    EXPECT_EQ(outline("t"), "rounded");
    EXPECT_EQ(outline("c"), "hexagon");
    EXPECT_EQ(outline("go"), "ellipse");
    EXPECT_EQ(outline("x"), "rhombus");
    EXPECT_EQ(outline("u"), "rounded");
}

TEST(NotationKinds, TheBuiltInLibrariesKindsAreTheOnesTheHintsAndExportsKnow)
{
    EXPECT_EQ(library::builtin_kind_ids("uml"),
        (std::set<std::string, std::less<>> { "acceptevent", "accepttime", "action", "activity",
            "actor", "artifact", "association", "callbehavior", "class", "collaboration",
            "collaborationuse", "comment", "component", "constraint", "datatype", "decision",
            "deephistory", "deploymentspec", "device", "entrypoint", "enumeration",
            "executionenvironment", "exitpoint", "expansionnode", "expansionregion", "final",
            "flowfinal", "fork", "generalizationset", "initial", "inputpin", "interface",
            "interruptible", "join", "junction", "merge", "model", "node", "object", "objectnode",
            "outputpin", "package", "parameternode", "part", "partition", "profile", "region",
            "sendsignal", "shallowhistory", "signal", "state", "stereotype", "structured",
            "terminate", "usecase" }));
    EXPECT_EQ(library::builtin_kind_ids("bpmn"),
        (std::set<std::string, std::less<>> { "adhocsubprocess", "annotation", "boundary",
            "businessruletask", "callactivity", "callchoreography", "callconversation", "catch",
            "choreographytask", "complex", "conversation", "data", "datainput", "dataobject",
            "dataoutput", "datastore", "end", "event", "eventbased", "eventsubprocess", "exclusive",
            "gateway", "group", "inclusive", "lane", "manualtask", "message", "parallel", "pool",
            "receivetask", "scripttask", "sendtask", "servicetask", "start", "subchoreography",
            "subconversation", "subprocess", "task", "throw", "transaction", "usertask" }));
    EXPECT_TRUE(library::builtin_kind_ids("nope").empty());
    // Every one of them is hinted at when written without its library, unless it is a built-in
    // kind too (uml's `component` and `decision`). A kind two libraries share (`data`)
    // names both.
    const std::vector<std::string>& builtins = builtin_kinds();
    for (const char* lib : { "uml", "bpmn", "flowchart" }) {
        for (const auto& id : library::builtin_kind_ids(lib)) {
            if (std::ranges::find(builtins, id) != builtins.end()) {
                continue;
            }
            auto r = parse("model {\n  x = " + id + " \"X\"\n}\n");
            ASSERT_EQ(summary(r).size(), 1u) << id;
            // The flowchart library is suggested with the alias its docs use.
            const std::string use = std::string_view(lib) == "flowchart"
                ? "import \"flowchart\" as fc and write fc:"
                : "import \"" + std::string(lib) + "\" and write " + lib + ":";
            EXPECT_TRUE(test::contains(summary(r)[0], "add " + use + id)) << summary(r)[0];
        }
    }
}

TEST(NotationKinds, LibraryKindsGoByTheLibrarysNameWhateverTheAlias)
{
    std::optional<std::vector<LibraryUse>> uses
        = std::vector<LibraryUse> { { "bpmn", "^1", "b" }, { "uml", "^1", "uml" } };
    EXPECT_EQ(library_named(uses, "b:pool"), "bpmn:pool");
    EXPECT_EQ(library_named(uses, "uml:class"), "uml:class");
    EXPECT_EQ(library_named(uses, "x:class"), "x:class");
    EXPECT_EQ(library_named(uses, "process"), "process");

    // The BPMN export reads pools, lanes and tasks under an alias of its own.
    auto r = parse(R"(import "bpmn" as b
model {
  shop = b:pool "Shop" {
    sales = b:lane "Sales"
    take = b:task "Take order" in sales
    ok = b:event "Done" in sales
  }
  shop.take -> shop.ok
}
view v {
  include *
  layout fixed
  pin shop at 0, 0 size 400, 200
  pin shop.sales at 20, 0 size 380, 200
  pin shop.take at 60, 40
  pin shop.ok at 260, 60
}
)");
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(summary(r));
    auto pages = io::fixed_pages(r.model);
    ASSERT_EQ(pages.size(), 1u);
    std::string bpmn = io::export_bpmn(r.model, pages);
    EXPECT_TRUE(test::contains(bpmn, "<bpmn:participant id=\"shop\"")) << bpmn;
    EXPECT_TRUE(test::contains(bpmn, "<bpmn:lane id=\"shop_sales\"")) << bpmn;
    EXPECT_TRUE(test::contains(bpmn, "<bpmn:task id=\"shop_take\"")) << bpmn;
    EXPECT_TRUE(test::contains(bpmn, "<bpmn:startEvent id=\"shop_ok\"")) << bpmn;
    EXPECT_TRUE(test::contains(bpmn,
        "<bpmn:flowNodeRef>shop_take</bpmn:flowNodeRef><bpmn:flowNodeRef>shop_ok</"
        "bpmn:flowNodeRef>"))
        << bpmn;
}

TEST(NotationKinds, ImportersWriteTheLibraryKinds)
{
    io::ImportResult classes
        = io::import_plantuml("@startuml\nclass Order\nactor Clerk\nusecase Pay\n@enduml\n");
    std::vector<std::string> kinds;
    for (const auto& e : classes.model.elements) {
        kinds.push_back(e.kind);
    }
    std::sort(kinds.begin(), kinds.end());
    EXPECT_EQ(kinds, (Ids { "uml:actor", "uml:class", "uml:usecase" })) << print(classes.model);
    ASSERT_TRUE(classes.model.libraries);
    EXPECT_EQ(classes.model.libraries->front().name, "uml");
    for (const auto& e : classes.model.elements) {
        EXPECT_FALSE(e.shape) << e.id;
    }
    // What the importer writes reads back without a warning.
    EXPECT_TRUE(parse(print(classes.model)).diagnostics.empty()) << print(classes.model);

    io::ImportResult states = io::import_plantuml(
        "@startuml\n[*] --> Paid\nstate Paid\nstate f <<fork>>\nPaid --> f\nf --> [*]\n@enduml\n");
    kinds.clear();
    for (const auto& e : states.model.elements) {
        kinds.push_back(e.kind);
    }
    std::sort(kinds.begin(), kinds.end());
    EXPECT_EQ(kinds, (Ids { "uml:final", "uml:fork", "uml:initial", "uml:state" }))
        << print(states.model);

    io::ImportResult activity = io::import_plantuml(
        "@startuml\nstart\n:Pay;\nfork\n:A;\nfork again\n:B;\nend fork\nstop\n@enduml\n");
    kinds.clear();
    for (const auto& e : activity.model.elements) {
        if (e.kind.starts_with("uml:")) {
            kinds.push_back(e.kind);
        }
    }
    std::sort(kinds.begin(), kinds.end());
    EXPECT_EQ(kinds, (Ids { "uml:final", "uml:fork", "uml:initial", "uml:join" }))
        << print(activity.model);
    EXPECT_TRUE(parse(print(activity.model)).diagnostics.empty()) << print(activity.model);
}

TEST(NotationKinds, ALibraryKindsStyleIsChecked)
{
    auto bundle = Json::parse(
        R"({"format":"diadraw-library","formatVersion":1,"name":"acme","version":"1.0.0",
    "license":"MIT","kinds":{"ok":{"base":"circle","style":{"strokeWidth":"4"}},
      "odd":{"base":"rect","style":{"colour":"red","fill":3}},"bad":{"base":"rect","style":"x"}}})");
    ASSERT_TRUE(bundle);
    std::vector<std::string> messages;
    for (const auto& issue : library::validate_manifest(*bundle)) {
        messages.push_back(issue.path.value_or("") + " " + issue.message);
    }
    std::sort(messages.begin(), messages.end());
    EXPECT_EQ(messages,
        (Ids { "kinds.bad.style A kind's style is an object of style keys",
            "kinds.odd.style.colour Unknown element style key \"colour\"",
            "kinds.odd.style.fill A style value is a string" }));
}

// ── Style rules can say everything ───────────────────────────────────────────────────────────

TEST(StyleRules, AShapeInAStyleBlockDrawsTheKind)
{
    auto r = parse(R"(kind store = container { shape hexagon }
style container { shape cylinder }
style store { shape cube }
style web { shape rect }
model {
  db = container "DB"
  web = container "Web"
  s = store "S"
  q = component "Q"
}
)");
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(summary(r));
    auto model = with_default_view(r.model);
    auto view = test::ok(resolve_view(model, "default"));
    EXPECT_EQ(drawn(view, "db").shape, "cylinder");
    EXPECT_EQ(drawn(view, "web").shape, "rect"); // the element's own block wins
    EXPECT_EQ(drawn(view, "s").shape, "cube"); // the rule wins over its kind's shape
    EXPECT_FALSE(drawn(view, "q").shape);
    // The model keeps no shape: the rule is a look.
    EXPECT_FALSE(r.model.elements.find("db")->shape);
    std::string svg = test::render(model, "default");
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "db"), " a60,10 "))
        << svg; // the cylinder's top

    auto fixed = parse("style container { shape cylinder }\nmodel {\n  db = container \"DB\"\n}\n"
                       "view v {\n  include *\n  layout fixed\n  pin db at 0, 0\n}\n")
                     .model;
    auto pages = io::fixed_pages(fixed);
    ASSERT_EQ(pages.size(), 1u);
    std::string drawio
        = io::export_drawio(fixed, { io::DrawioPage { "v", pages[0].nodes, pages[0].edges } });
    EXPECT_TRUE(test::contains(drawio, "shape=cylinder3")) << drawio;
}

TEST(StyleRules, AShapeKeyIsChecked)
{
    auto r
        = parse("style relationship { shape cylinder }\nstyle process { shape bpmn:user_task }\n");
    EXPECT_EQ(summary(r), (Ids { "1:22 warning \"shape\" is ignored on relationships" }))
        << testing::PrintToString(summary(r));
    ASSERT_EQ(r.model.styles.size(), 2u);
    EXPECT_EQ(*r.model.styles[1].style.find("shape"), "bpmn:user_task");
    auto back = parse(print(r.model));
    EXPECT_EQ(back.model.styles, r.model.styles);
    // A shape is a name, as after `shape` on an element.
    auto bad = parse("style container { shape \"two words\" }\n");
    EXPECT_EQ(
        summary(bad), (Ids { "1:25 error A shape is a name, such as cylinder or alias:shape" }))
        << testing::PrintToString(summary(bad));
    EXPECT_FALSE(bad.model.styles.at(0).style.find("shape"));
}

// A selector cut short still parses, and the rest of the file with it.
TEST(StyleRules, ACutShortSelectorKeepsTheFileParsing)
{
    for (const char* source : { "style shop. { fill \"#fff\" }\nmodel {\n  a = process\n}\n",
             "style shop..db { fill \"#fff\" }\nmodel {\n  a = process\n}\n" }) {
        auto r = parse(source);
        EXPECT_FALSE(r.diagnostics.empty()) << source;
        EXPECT_TRUE(r.model.elements.contains("a")) << source;
        EXPECT_TRUE(r.model.styles.empty()) << source;
    }
}

TEST(StyleRules, ARuleCanNameOneElement)
{
    const std::string source = R"(style container {
  fill "#00ff00"
}

style tag "hot" {
  fill "#0000ff"
}

style shop.db {
  fill "#ff0000"
}

model {
  shop = system "Shop" {
    db = container "DB" tag "hot"
    web = container "Web" tag "hot"
  }
}
)";
    auto r = parse(source);
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(summary(r));
    EXPECT_EQ(print(r.model), source);
    const Element& db = *r.model.elements.find("shop.db");
    const Element& web = *r.model.elements.find("shop.web");
    // A rule for the element wins over kind and tag rules.
    EXPECT_EQ(*rule_style(r.model.styles, db).find("fill"), "#ff0000");
    EXPECT_EQ(*rule_style(r.model.styles, web).find("fill"), "#0000ff");

    // Renaming the element renames the rule, in the model and in the text.
    auto u = update_source(source, op::ChangeElementId { "shop.db", "shop.orders", { }, { }, { } });
    ASSERT_TRUE(u.ok()) << u.error().message;
    EXPECT_TRUE(test::contains(u->source, "style shop.orders {")) << u->source;
    EXPECT_EQ(u->model.styles[2].kind, "shop.orders");
    EXPECT_TRUE(u->result.diagnostics.empty()) << testing::PrintToString(summary(u->result));
}

TEST(StyleRules, AnElementNamedLikeAKindIsAnError)
{
    auto r = parse("style process { fill \"#ff0000\" }\nmodel {\n  process = process \"P\"\n  b = "
                   "process\n}\n");
    EXPECT_EQ(summary(r),
        (Ids { "3:3 error \"process\" is a built-in kind, so it cannot name an element: give the "
               "element another name" }))
        << testing::PrintToString(summary(r));
}

TEST(StyleRules, PoolsAndLanesDrawAsSwimlanesByTheirKind)
{
    auto r = parse(R"(import "bpmn" as bpmn
model {
  shop = bpmn:pool "Shop" {
    sales = bpmn:lane "Sales"
    t = bpmn:task "Take order" in sales
  }
}
view v {
  include **
  layout layered direction right
}
)");
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(summary(r));
    std::string svg = test::render_with_libraries(r.model, "v");
    // A swimlane with its name down the left side, as BPMN tools draw it, not a dashed boundary,
    // with no inline style (see kind_notation_test for the side).
    for (const char* id : { "shop", "shop.sales" }) {
        std::string node = test::item_svg(svg, "dd-node", id);
        EXPECT_TRUE(test::contains(node, "<rect")) << svg;
        EXPECT_FALSE(test::contains(node, "stroke-dasharray")) << svg;
        EXPECT_TRUE(test::contains(node, "rotate(-90")) << svg;
    }
}

TEST(StyleRules, EditorsOfferTheShapeKeyAndElements)
{
    const std::string doc = "model {\n  db = container\n}\n";
    EXPECT_TRUE(has(completions_at(doc + "style |"), "db"));
    EXPECT_TRUE(has(completions_at("style db {\n  |\n}\n" + doc), "shape"));
    EXPECT_TRUE(has(completions_at("style db {\n  shape |\n}\n" + doc), "cylinder"));
    EXPECT_FALSE(has(completions_at("style relationship {\n  |\n}\n" + doc), "shape"));
}

// ── Classifiers ──────────────────────────────────────────────────────────────────────────────
// One clause, `classifier`, says what `tech` and the stereotype property said, on every kind: the
// kind's notation draws it, in angle quotes above a class's name, in brackets elsewhere.

TEST(Classifiers, EveryKindDrawsThemOnOneLine)
{
    auto model = with_default_view(parse(R"(import "uml" as uml
model {
  inv = uml:class "Invoice" classifier "entity" classifier "Java"
  api = container "API" classifier "Go" classifier "gRPC"
  ui = process "Checkout" classifier "React"
  shop = system "Shop" classifier "Kubernetes" {
    db = database "DB"
  }
  ui -> api "calls" classifier "HTTPS"
}
)")
            .model);
    EXPECT_EQ(
        model.elements.find("inv")->classifiers, (std::vector<std::string> { "entity", "Java" }));
    std::string svg = test::render_with_libraries(model, "default");
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "inv"),
        "\xC2\xAB"
        "entity, Java\xC2\xBB"))
        << svg;
    // A C4 kind writes its type before them, as C4 does.
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "api"), "[Container: Go, gRPC]"))
        << svg;
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-node", "ui"), "[React]")) << svg;
    // A boundary shows its type and its own classifiers.
    std::string shop = test::item_svg(svg, "dd-node", "shop");
    EXPECT_TRUE(test::contains(shop, "[Software System: Kubernetes]")) << shop;
    EXPECT_FALSE(test::contains(shop, "[system]")) << shop;
    EXPECT_TRUE(test::contains(test::item_svg(svg, "dd-edge", "ui-&gt;api"), "[HTTPS]")) << svg;
    // The printer writes them back in the order written, and the model survives JSON.
    auto back = parse(print(model));
    EXPECT_EQ(
        back.model.elements.find("api")->classifiers, (std::vector<std::string> { "Go", "gRPC" }));
    EXPECT_EQ(
        back.model.relationships.begin()->classifiers, (std::vector<std::string> { "HTTPS" }));
    auto json = test::ok(model_from_json(to_json(model)));
    EXPECT_EQ(json.elements.find("inv")->classifiers, model.elements.find("inv")->classifiers);
    EXPECT_EQ(json.relationships.begin()->classifiers, (std::vector<std::string> { "HTTPS" }));
}

// The old spellings are gone: `tech` is an unknown clause, and the stereotype property is an
// ordinary property that draws nothing.
TEST(Classifiers, TheOldSpellingsAreNotRead)
{
    auto r = parse("import \"uml\" as uml\nmodel {\n  a = uml:class \"A\" prop \"stereotype\" "
                   "\"entity\"\n}\n");
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(summary(r));
    EXPECT_TRUE(r.model.elements.find("a")->classifiers.empty());
    EXPECT_FALSE(test::contains(
        test::render_with_libraries(with_default_view(r.model), "default"), "\xC2\xAB"));
}

TEST(Classifiers, EditorsOfferTheClause)
{
    Ids items = completions_at("model {\n  a = container \"A\" |\n}\n");
    EXPECT_TRUE(has(items, "classifier")) << testing::PrintToString(items);
    EXPECT_FALSE(has(items, "tech"));
}

} // namespace notation_test
