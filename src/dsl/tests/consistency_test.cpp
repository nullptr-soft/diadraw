// The DSL consistency fixes that break no file: warnings for mistakes that used to pass silently,
// syntax errors that say what was expected, scenario views that infer their layout and
// participants, `route` by name, `true`/`false` in inline styles, kind and tag selectors in
// `include`, and kinds that each draw their own shape.

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/io/bpmn.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace consistency_test {

using namespace dd;
using namespace dd::dsl;

namespace {

    using Ids = std::vector<std::string>;

    using test::summary;

    Ids messages(const ParseResult& r)
    {
        Ids out;
        for (const auto& d : r.diagnostics) {
            out.push_back(d.message);
        }
        return out;
    }

    Ids visible(const Model& model, std::string_view view)
    {
        Ids out;
        for (const auto& e : test::ok(resolve_view(model, view)).elements) {
            out.push_back(e.id);
        }
        return out;
    }

} // namespace

// ── 1. Mistakes that passed silently ─────────────────────────────────────────────────────────

TEST(SilentCases, AStyleKeyCloseToAKnownOneIsReportedAndOtherUnknownKeysPassThrough)
{
    auto r = parse(R"(style container { colour "#ff0000" fontcolor "#ffffff" shadow 1 }
theme drawio
model { a = container "A" prop "drawio.id" "2" }
style a { fontcolour "#fff" fillColour "#000" whiteSpace wrap html 1 strokeColor "#333" }
)");
    EXPECT_EQ(summary(r),
        (Ids {
            "1:19 warning Unknown style key \"colour\": the key is fontColor (text) or fill",
            "1:36 warning Unknown style key \"fontcolor\"; did you mean fontColor?",
            "4:11 warning Unknown style key \"fontcolour\": the key is fontColor",
        }))
        << testing::PrintToString(summary(r));
    // Kept all the same, as draw.io's keys are; fillColour is close to no key DiaDraw reads.
    EXPECT_TRUE(r.model.styles[0].style.find("shadow"));
    EXPECT_TRUE(r.model.styles[1].style.find("html"));
}

TEST(SilentCases, AWordWhereAStyleKeyTakesANumberIsReported)
{
    auto r = parse(R"(style relationship { dashed yes }
theme drawio
model { a = container "A" prop "drawio.id" "2" }
style a { fontStyle bold opacity half rounded true }
)");
    EXPECT_EQ(messages(r),
        (Ids {
            "\"dashed\" is on or off: write true or false, not \"yes\"",
            "fontStyle takes a number, not \"bold\": 1 bold, 2 italic, 4 underline, 8 "
            "strike-through, "
            "added up (or bold true, italic true)",
            "\"opacity\" takes a number, not \"half\"",
        }));
}

TEST(SilentCases, AValueThatIsNoColourIsReported)
{
    auto r = parse(R"dd(style container { fill "forrestgreen" stroke "438dd5" fontColor "#12345"
  bodyFill "rgb(1, 2, 3" }
style person { fill aliceblue stroke "#Orange" fontColor "#FFF" bodyFill none }
style relationship { stroke blah fontColor "rgb(10, 20, 30)" }
style component { fill "hsl(120, 50%, 50%)" stroke default fontColor " inherit " }
theme t { background midnigthblue surface "light-dark(#fff, #000)" labelText currentColor }
theme drawio
model { a = container "A" prop "drawio.id" "2" }
style a { fill blu fontColor default strokeColor nonsense stroke White }
)dd");
    EXPECT_EQ(messages(r),
        (Ids {
            "Unknown colour \"forrestgreen\"; did you mean forestgreen?",
            "A hex colour starts with #; did you mean \"#438dd5\"?",
            "\"#12345\" is not a hex colour: write 3 or 6 digits after # (4 or 8 with alpha), "
            "such as \"#dae8fc\"",
            "Unknown colour \"rgb(1, 2, 3\": write a hex colour, such as \"#dae8fc\", or a web "
            "colour name, such as forestgreen",
            "A colour name takes no #: write orange",
            "Unknown colour \"blah\": write a hex colour, such as \"#dae8fc\", or a web colour "
            "name, such as forestgreen",
            "Unknown colour \"hsl(120, 50%, 50%)\": write a hex colour, such as \"#dae8fc\", or a "
            "web colour name, such as forestgreen",
            "Unknown colour \"midnigthblue\"; did you mean midnightblue?",
            "Unknown colour \"blu\"; did you mean blue?",
            "A colour name is written in lower case: write white, not White",
        }))
        << testing::PrintToString(messages(r));
}

TEST(SilentCases, AColourThatNamesAnAddressIsReported)
{
    // The renderer draws neither: showing the picture would ask the address for something.
    const auto r = parse(R"dd(style container { fill "light-dark(#fff, url(//x.test/a))"
  stroke "rgb(1, 2, 3) url(//x.test/b)" }
model { a = container "A" }
)dd");
    EXPECT_EQ(messages(r),
        (Ids {
            "Unknown colour \"light-dark(#fff, url(//x.test/a))\": write a hex colour, such as "
            "\"#dae8fc\", or a web colour name, such as forestgreen",
            "Unknown colour \"rgb(1, 2, 3) url(//x.test/b)\": write a hex colour, such as "
            "\"#dae8fc\", or a web colour name, such as forestgreen",
        }))
        << testing::PrintToString(messages(r));
}

TEST(SilentCases, AColourNameInABlockIsWrittenInLowerCase)
{
    // Kept, as CSS reads any case.
    auto r = parse(R"(style container { fill ForestGreen }
theme t { background Navy }
kind store = container { stroke DarkRed }
model { a = container "A" }
)");
    EXPECT_EQ(messages(r),
        (Ids {
            "A colour name is written in lower case: write forestgreen, not ForestGreen",
            "A colour name is written in lower case: write navy, not Navy",
            "A colour name is written in lower case: write darkred, not DarkRed",
        }))
        << testing::PrintToString(messages(r));
    ASSERT_EQ(r.model.styles.size(), 1u);
    EXPECT_EQ(*r.model.styles[0].style.find("fill"), "ForestGreen");
    // The printer writes it in lower case, and that reads back without a warning.
    const std::string printed = dsl::print(r.model);
    EXPECT_NE(printed.find("fill forestgreen"), std::string::npos) << printed;
    EXPECT_NE(printed.find("stroke darkred"), std::string::npos) << printed;
    EXPECT_NE(printed.find("background navy"), std::string::npos) << printed;
    auto again = parse(printed);
    EXPECT_TRUE(again.diagnostics.empty()) << testing::PrintToString(messages(again));
    EXPECT_EQ(*again.model.styles[0].style.find("fill"), "forestgreen");
}

TEST(SilentCases, AStyleBlockForAKindNothingHasIsReported)
{
    auto r = parse(R"(style contaner { fill "#f00" }
style widget { fill "#0f0" }
style gadget { fill "#00f" }
model {
  a = container "A"
  g = gadget "G"
}
)");
    EXPECT_EQ(messages(r),
        (Ids {
            "No element has the kind \"contaner\", so this style block applies to nothing; did you "
            "mean "
            "container?",
            "No element has the kind \"widget\", so this style block applies to nothing; did you "
            "mean "
            "gadget?",
            "Unknown element kind \"gadget\"",
        }));
}

TEST(SilentCases, AClauseOrALayoutWrittenTwiceIsReported)
{
    auto r = parse(R"(model {
  a = container "A" classifier "Go" classifier "Rust" description "x" description "y" shape cylinder shape queue prop "drawio.id" "2"
  b = container
  a -> b classifier "HTTP" classifier "gRPC" style "dashed=1" style "dashed=0" prop "drawio.id" "3"
}
view v {
  layout tree
  layout grid
}
)");
    EXPECT_EQ(messages(r),
        (Ids {
            "`description` is already set here; the last one wins",
            "This file was imported from draw.io before looks went into style blocks: import the "
            "diagram again, or write `theme drawio` at the top and move each `shape` "
            "and what items share into the block of their tag (`style tag \"…\" { … }`), and what "
            "one item has into the block that names it",
            "`shape` is already set here; the last one wins",
            "`style` is already set here; the last one wins",
            "The view's layout is already set; the last `layout` wins",
        }));
    // Classifiers repeat, as tags do.
    EXPECT_EQ(r.model.elements.find("a")->classifiers, (std::vector<std::string> { "Go", "Rust" }));
    EXPECT_EQ(r.model.relationships.find("a->b")->classifiers,
        (std::vector<std::string> { "HTTP", "gRPC" }));
    EXPECT_EQ(r.model.views.find("v")->layout.algorithm, "grid");
}

// Every clause that holds one value, written again, warns at the repeat, and the last valid
// value wins (docs/dsl/semantics.md, "A clause written twice").
TEST(SilentCases, EveryClauseThatHoldsOneValueWarnsWhenWrittenAgainAndTheLastWins)
{
    auto r = parse(R"(kind box = container { fill "#111111" fill "#222222" }
theme mine { background "#ffffff" background "#eeeeee" }
style * { stroke "#333333" stroke "#444444" }
model {
  a = box "A" prop "k" "1" prop "k" "2"
  b = box "B"
  a -> b
}
view v {
  layout tree direction right spacing 10 direction down spacing 20
  autonumber
  autonumber
  pin a at 0, 0
  pin a at 10, 10
  size a 100, 50
  size a 120, 60
  rotate a 10
  rotate a 20
  note n "N" at 0, 0 size 10, 10 { fill "#555555" fill "#666666" }
  route a -> b via 1, 2
  route a -> b via 3, 4
}
)");
    EXPECT_EQ(summary(r),
        (Ids {
            "1:39 warning `fill` is already set in this block; the last one wins",
            "2:35 warning `background` is already set in this block; the last one wins",
            "3:28 warning `stroke` is already set in this block; the last one wins",
            "5:28 warning `prop \"k\"` is already set here; the last one wins",
            "10:42 warning `direction` is already set here; the last one wins",
            "10:57 warning `spacing` is already set here; the last one wins",
            "12:3 warning `autonumber` is already set here; remove one",
            "12:3 warning `autonumber` numbers the messages of a scenario's view only",
            "14:3 warning The view already has a `pin … at` for \"a\"; the last one wins",
            "16:3 warning The view already has a `size` for \"a\"; the last one wins",
            "18:3 warning The view already has a `rotate` for \"a\"; the last one wins",
            "19:51 warning `fill` is already set in this block; the last one wins",
            "21:3 warning This line already has a route in the view; the last one wins",
        }));
    EXPECT_EQ(*r.model.kinds.front().style.find("fill"), "#222222");
    EXPECT_EQ(*r.model.elements.find("a")->properties.find("k"), "2");
    const View& v = *r.model.views.find("v");
    EXPECT_EQ(v.layout.direction, Direction::Down);
    EXPECT_EQ(v.layout.spacing, 20);
}

// A route is a repeat when it routes the same line, however it names it; one that names no line
// is not.
TEST(SilentCases, ARouteIsWrittenTwiceWhenItRoutesTheSameLineByNameOrByItsEnds)
{
    auto r = parse("model {\n  a = person\n  b = person\n  pay = a -> b\n}\n"
                   "view v {\n  layout fixed\n  route pay via 1, 2\n  route a -> b via 3, 4\n"
                   "  route a -> c via 5, 6\n  route a -> c via 7, 8\n}\n");
    Ids repeats;
    for (const auto& line : summary(r)) {
        if (test::contains(line, "already has a route")) {
            repeats.push_back(line);
        }
    }
    EXPECT_EQ(repeats,
        (Ids { "9:3 warning This line already has a route in the view; the last one wins" }))
        << testing::PrintToString(summary(r));
}

TEST(SilentCases, ALayoutWithAnUnknownAlgorithmDoesNotReplaceAKnownOne)
{
    auto r = parse("model {\n  a = container\n}\nview v {\n  layout tree\n  layout treee\n}\nview "
                   "w {\n  layout treee\n  layout grid\n}\n");
    EXPECT_EQ(messages(r),
        (Ids {
            "The view's layout is already set above; remove one",
            "Unknown layout \"treee\"; using the `layout` above (known: layered, tree, grid, "
            "radial, force, fixed, sequence)",
            "Unknown layout \"treee\"; using layered (known: layered, tree, grid, radial, force, "
            "fixed, sequence)",
            "The view's layout is already set; the last `layout` wins",
        }));
    EXPECT_EQ(r.model.views.find("v")->layout.algorithm, "tree");
    EXPECT_EQ(r.model.views.find("w")->layout.algorithm, "grid");
}

// A later value with a message of its own does not replace a valid one above it.
TEST(SilentCases, AnUnknownThemeNotationOrStyleValueDoesNotReplaceAKnownOne)
{
    auto r = parse(R"(theme dark
theme drak
style * { fontSize 30 fontSize big }
kind box = container { rounded false rounded "1" }
model {
  a = box
}
view v {
  theme ocean
  theme drak
  notation zz:chen
  note "N" below a { fontSize 12 fontSize big }
}
)");
    EXPECT_EQ(r.model.theme, std::optional<std::string>("dark"));
    EXPECT_EQ(*r.model.styles.front().style.find("fontSize"), "30");
    EXPECT_EQ(*r.model.kinds.front().style.find("rounded"), "0");
    const View& v = *r.model.views.find("v");
    EXPECT_EQ(v.theme, std::optional<std::string>("ocean"));
    EXPECT_EQ(*v.decorations.front().style->find("fontSize"), "12");
    EXPECT_TRUE(test::contains(
        testing::PrintToString(messages(r)), "The theme is already set above; remove one"))
        << testing::PrintToString(messages(r));
    EXPECT_TRUE(test::contains(testing::PrintToString(messages(r)),
        "`fontSize` is already set in this block above; remove one"))
        << testing::PrintToString(messages(r));
    // With no valid value, the last one is kept, as it would be alone.
    auto none = parse("theme drak\ntheme dork\nstyle * { fontSize big fontSize huge }\nmodel {\n  "
                      "a = container\n}\n");
    EXPECT_EQ(none.model.theme, std::optional<std::string>("dork"));
    EXPECT_EQ(*none.model.styles.front().style.find("fontSize"), "huge");
    // A library's theme or notation it does not have, and a notation of no library in use.
    auto library = parse(R"(import "er" as er
theme dark
theme er:nosuch
model {
  a = container
}
view v {
  notation er:chen
  notation er:nosuch
  notation zz:chen
}
)");
    EXPECT_EQ(library.model.theme, std::optional<std::string>("dark"));
    const Ids said = messages(library);
    EXPECT_NE(std::ranges::find(said, "No theme \"er:nosuch\" in its library"), said.end())
        << testing::PrintToString(said);
    EXPECT_NE(std::ranges::find(said, "No notation \"er:nosuch\" in its library"), said.end());
    // One a later one replaces says so too.
    auto replaced
        = parse("import \"er\" as er\ntheme er:nosuch\ntheme dark\nmodel {\n  a = container\n}\n"
                "view v {\n  notation er:nosuch\n  notation er:chen\n}\n");
    const Ids lost = messages(replaced);
    EXPECT_NE(std::ranges::find(lost, "No theme \"er:nosuch\" in its library"), lost.end())
        << testing::PrintToString(lost);
    EXPECT_NE(std::ranges::find(lost, "No notation \"er:nosuch\" in its library"), lost.end());
    auto view_theme = parse("import \"er\" as er\nmodel {\n  a = container\n}\nview v {\n  theme "
                            "er:nosuch\n  theme dark\n}\n");
    const Ids view_lost = messages(view_theme);
    EXPECT_NE(
        std::ranges::find(view_lost, "No theme \"er:nosuch\" in its library"), view_lost.end())
        << testing::PrintToString(view_lost);
    EXPECT_EQ(library.model.views.find("v")->notation, std::optional<std::string>("er:chen"));
}

TEST(SilentCases, AnOnOrInThatDoesNotResolveKeepsTheOneAbove)
{
    auto r = parse(R"(model {
  ship = container
  g = container
  b = component on ship on shpi in g in zz
  c = component
  c -> b in g in zz
}
view v {
  pin b at 10, 10 size 100, 50
  size b 120, 60
}
)");
    const Element& b = *r.model.elements.find("b");
    EXPECT_EQ(b.on, std::optional<std::string>("ship"));
    EXPECT_EQ(b.member_of, std::vector<std::string> { "g" });
    EXPECT_EQ(r.model.relationships.find("c->b")->member_of, std::vector<std::string> { "g" });
    const Ids all = messages(r);
    EXPECT_NE(std::ranges::find(all, "`on` is already set above; remove one"), all.end());
    EXPECT_NE(std::ranges::find(all, "`in` is already set above; remove one"), all.end());
    EXPECT_NE(std::ranges::find(all,
                  "The view already sizes \"b\" with `pin … at … size`: a fixed layout draws the "
                  "`pin … at … size`, the others the `size`; keep one"),
        all.end());
    // An earlier clause that a later one replaces is still checked: its mistake is reported.
    auto earlier = parse("model {\n  a = container\n  g = container\n  x = component on nosuch on "
                         "a in nogroup in g\n"
                         "  y = component\n  x -> y in nogroup in g\n}\n");
    const Ids reported = messages(earlier);
    EXPECT_EQ(std::ranges::count(reported, std::string("Unknown element \"nosuch\"")), 1)
        << testing::PrintToString(reported);
    EXPECT_EQ(std::ranges::count_if(reported,
                  [](const std::string& m) { return m.find("nogroup") != std::string::npos; }),
        2)
        << testing::PrintToString(reported);
    EXPECT_EQ(earlier.model.elements.find("x")->on, std::optional<std::string>("a"));
    // An `on` that does not count is not checked against the others' attachments, so the order
    // of the declarations does not matter.
    for (const char* body : { "  x = component on y on a\n  y = component on x\n",
             "  y = component on x\n  x = component on y on a\n" }) {
        auto either = parse(std::string("model {\n  a = container\n") + body + "}\n");
        EXPECT_EQ(either.model.elements.find("x")->on, std::optional<std::string>("a")) << body;
        EXPECT_EQ(either.model.elements.find("y")->on, std::optional<std::string>("x")) << body;
        EXPECT_EQ(test::errors(either), Ids { }) << body;
    }
    // When the last `on` would make a loop, it is the error, and the one above it counts.
    auto loop
        = parse("model {\n  a = container\n  y = component on x\n  x = component on a on y\n}\n");
    EXPECT_EQ(test::summary(loop),
        (Ids { "4:22 warning `on` is already set above; remove one",
            "4:25 error \"y\" is attached to \"x\" already, so this cannot be attached to it" }));
    EXPECT_EQ(loop.model.elements.find("x")->on, std::optional<std::string>("a"));
    // A size said by each spelling is told once, at the clause that brings in the second spelling.
    auto sizes = parse("model {\n  b = container\n}\nview v {\n  pin b at 0, 0\n  size b 10, 10\n  "
                       "pin b at 1, 1 size 5, 5\n}\n");
    EXPECT_EQ(messages(sizes),
        (Ids {
            "The view already sizes \"b\" with `size`: a fixed layout draws the `pin … at … size`, "
            "the others the `size`; keep one" }));
    // And renamed with the rest: every `on` records its reference.
    const std::string renamable
        = "model {\n  a = container\n  b = container\n  x = component on a on b\n}\n";
    ParseResult parsed = parse(renamable);
    auto rename = test::ok(editor::IdRename(parsed).change_element_id("a", "z"));
    ASSERT_TRUE(rename);
    auto renamed = test::ok(update_source(renamable, *rename, &parsed));
    EXPECT_NE(renamed.source.find("on z on b"), std::string::npos) << renamed.source;
    // A decoration's fontStyle written again replaces the bold and italic the one before set.
    auto font = parse("model {\n  a = container\n}\nview v {\n  note \"N\" below a { fontStyle 1 "
                      "fontStyle 2 }\n}\n");
    const Style& look = *font.model.views.find("v")->decorations.front().style;
    EXPECT_FALSE(look.find("bold"));
    EXPECT_TRUE(look.find("italic"));
    // It gives back a key written on its own line before it,
    auto before = parse("model {\n  a = container\n}\nview v {\n  note \"N\" below a { italic true "
                        "fontStyle 2 fontStyle 1 }\n}\n");
    EXPECT_TRUE(before.model.views.find("v")->decorations.front().style->find("italic"));
    // and keeps one written after it.
    auto own = parse("model {\n  a = container\n}\nview v {\n  note \"N\" below a { fontStyle 2 "
                     "italic true fontStyle 1 }\n}\n");
    EXPECT_TRUE(own.model.views.find("v")->decorations.front().style->find("italic"));
}

TEST(SilentCases, AScopedViewOfAnElementWithoutChildrenIsReported)
{
    auto r = parse("model {\n  s = system \"S\"\n  t = system \"T\" { c = container }\n}\nview v "
                   "of s { include * }\nview w of t { include * }\n");
    EXPECT_EQ(summary(r),
        (Ids { "5:11 warning \"s\" has nothing inside it, so view \"v\" of it shows nothing" }));
}

// ── 2. Syntax errors ─────────────────────────────────────────────────────────────────────────

TEST(SyntaxErrors, OneMessagePerMistakeSayingWhatWasExpected)
{
    // Before, each of these gave two to five messages, all "Unexpected …" or "incomplete
    // statement".
    EXPECT_EQ(messages(parse("model {\n  person a \"A\"\n}")),
        (Ids { "A declaration starts with its name: a = person \"…\"" }));
    EXPECT_EQ(messages(parse("model {\n  a = container \"A\" technology \"Go\"\n}")),
        (Ids { "Unknown clause \"technology\"; did you mean classifier?" }));
    EXPECT_EQ(messages(parse("model {\n  a = container \"A\" tech \"Go\"\n}")),
        (Ids { "Unknown clause \"tech\"; did you mean classifier?" }));
    EXPECT_EQ(messages(parse("model {\n  order-service = system \"Orders\"\n}")),
        (Ids { "A name cannot hold -: write order_service instead" }));
    EXPECT_EQ(messages(parse("model {\n  a = person\n  b = person\n  a <- b\n}")),
        (Ids { "Expected ->, ->>, <-> or -[kind]-> after \"a\", found \"<\"; write "
               "a <- b as b -> a" }));
    EXPECT_EQ(messages(parse("model { x = \n}")),
        (Ids { "Expected an element kind after =, such as container, found \"}\"" }));
}

TEST(SyntaxErrors, QuotedTextIsQuotedOnceAndWhole)
{
    EXPECT_EQ(messages(parse("model {\n  a = container \"A\" \"Handles orders\" \"Go\"\n}")),
        (Ids { "Unexpected text \"Handles orders\"; an element has one label; add more text with "
               "description \"…\" "
               "or classifier \"…\"" }));
}

TEST(SyntaxErrors, LongTextIsCutAtACharacterNotInsideOne)
{
    std::string label;
    for (int i = 0; i < 31; ++i) {
        label += "é";
    }
    auto r = parse("model {\n  a = \"a" + label + "\"\n}");
    ASSERT_FALSE(r.diagnostics.empty());
    const std::string& message = r.diagnostics.front().message;
    EXPECT_NE(message.find("found text \"a" + label.substr(0, 29 * 2) + "…\""), std::string::npos)
        << message;
    // Every byte belongs to a whole UTF-8 sequence: no lead byte without its continuation.
    for (std::size_t i = 0; i < message.size(); ++i) {
        auto c = static_cast<unsigned char>(message[i]);
        if (c >= 0xC0 && c < 0xE0) {
            ASSERT_LT(i + 1, message.size());
            EXPECT_EQ(static_cast<unsigned char>(message[i + 1]) & 0xC0, 0x80) << message;
        }
    }
}

TEST(SyntaxErrors, HintsForHabitsFromOtherLanguages)
{
    EXPECT_EQ(messages(parse("a -> b")),
        (Ids { "Unexpected \"a\"; elements and relationships go inside model { … }" }));
    EXPECT_EQ(messages(parse("model {\n  a = person\n  b = person\n  a -> b: \"calls\"\n}")),
        (Ids { "Unexpected \":\"; a label needs no colon: a -> b \"label\"" }));
    EXPECT_EQ(messages(parse("model {\n  # a comment\n  a = person\n}")),
        (Ids { "Unexpected \"#\"; comments start with // or /*" }));
    EXPECT_EQ(messages(parse("style container { fill #438dd5 }")),
        (Ids { "Expected a value after the key, as fill \"#ffffff\", found \"#\"; quote a colour, "
               "as fill \"#438dd5\"" }));
    EXPECT_EQ(messages(parse("style container { fill: \"#438dd5\" }")),
        (Ids { "Expected a value after the key, as fill \"#ffffff\", found \":\"; write key value "
               "without a colon, as "
               "fill \"#ffffff\"" }));
    EXPECT_EQ(messages(parse("model { a = person\n b = person }\nview v { include a, b }")),
        (Ids { "Unexpected \",\"; names in a list are separated by spaces: include a b" }));
    EXPECT_EQ(messages(parse("model { a = person }\nview v {\n  layout layered right\n}")),
        (Ids { "Unexpected \"right\"; a direction follows the word direction: layout layered "
               "direction right" }));
    EXPECT_EQ(messages(parse("model { a = person }\nview v {\n  layout tree spacing 40 right\n}")),
        (Ids { "Unexpected \"right\"; a direction follows the word direction: layout tree spacing "
               "40 direction right" }));
    EXPECT_EQ(messages(parse("model { a = person }\nview v {\n  layout spacing right\n}")),
        (Ids { "Say how much room after `spacing`, as `spacing 60`",
            "Unexpected \"right\"; a direction follows the word direction: layout direction "
            "right" }));
    EXPECT_EQ(messages(parse("model { a = person }\nview v {\n  layout sequence right\n}")),
        (Ids { "Unexpected \"right\"; a direction follows the word direction: layout layered "
               "direction right" }));
    EXPECT_EQ(
        messages(parse("model { b = system { c = container } }\nview v {\n  layout of b right\n}")),
        (Ids { "Say which way the container's children flow, as `layout of b direction right`",
            "Unexpected \"right\"; a direction follows the word direction: layout of b direction "
            "right" }));
    EXPECT_EQ(messages(parse("model { a = person }\nview v \"Checkout\" { include * }")),
        (Ids { "A view has no title; write it in the view as text \"Checkout\" (expected {)" }));
    EXPECT_EQ(messages(parse("model { a = person\n b = person\n c = person\n a -> b -> c }")),
        (Ids { "Unexpected \"->\"; one relationship per statement: write each -> on its own "
               "line" }));
}

TEST(SyntaxErrors, AnUndeclaredNameSuggestsADeclarationOrTheNameItMisspells)
{
    EXPECT_EQ(messages(parse("model { a -> b }")),
        (Ids { "Unknown element \"a\"; declare it in the model first, as a = container \"a\"" }));
    EXPECT_EQ(messages(parse("model { web = container\n api = container\n web -> apii }")),
        (Ids { "Unknown element \"apii\"; did you mean api?" }));
}

TEST(SyntaxErrors, AMissingBraceIsNamedAndTheNextBlockStillParses)
{
    auto r = parse(R"(model {
  a = person "A"
  b = system "B" {
    c = container "C"
}
view v {
  include *
}
)");
    EXPECT_EQ(
        summary(r), (Ids { "6:1 error The model block is not closed: add } before \"view\"" }));
    EXPECT_TRUE(r.model.views.contains("v"));
    EXPECT_EQ(messages(parse("model {\n  a = person")),
        (Ids { "The model block is not closed: add } at the end" }));
    // A view's own `theme` is not a top-level statement.
    EXPECT_TRUE(
        parse("model { a = person }\nview v {\n  include *\n  theme dark\n}").diagnostics.empty());
}

// ── 3. Sequence views ────────────────────────────────────────────────────────────────────────

TEST(Scenarios, AViewOfOneWithoutALayoutDrawsItAsASequence)
{
    auto r = parse("model {\n  u = person\n  w = system\n  s = scenario { u -> w \"hi\" }\n}\nview "
                   "v of s {\n}");
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(messages(r));
    EXPECT_EQ(r.model.views.find("v")->layout.algorithm, "sequence");
    // It is the default there, so the printer leaves it out.
    EXPECT_EQ(print(r.model).find("layout"), std::string::npos) << print(r.model);
    auto layered
        = parse("model {\n  u = person\n  w = system\n  s = scenario { u -> w \"hi\" }\n}\n"
                "view v of s {\n  layout layered\n}");
    // A box layout draws it on the boxes (scenario_on_boxes_test.cpp).
    EXPECT_TRUE(messages(layered).empty()) << testing::PrintToString(messages(layered));
}

TEST(Scenarios, ParticipantsTheStepsUseAreShownUnlessExcluded)
{
    auto r = parse(R"(model {
  u = person
  w = system
  x = system
  y = system
  s = scenario {
    u -> w "hi"
    note "x" over x
  }
}
view all of s {
}
view e of s {
  exclude w
}
)");
    EXPECT_EQ(
        messages(r), (Ids { "\"w\" is excluded from view \"e\", so its steps are not drawn" }));
    // Without `include`, every participant the steps name, and no other element.
    EXPECT_EQ(visible(r.model, "all"), (Ids { "u", "w", "x" }));
    EXPECT_EQ(visible(r.model, "e"), (Ids { "u", "x" }));
    EXPECT_EQ(sequence_participants(r.model.scenarios.find("s")->steps), (Ids { "u", "w", "x" }));
}

// `include` in a scenario's view picks exactly what it lists, as in any view, and says which
// participants it leaves out, since their steps are not drawn.
TEST(Scenarios, IncludePicksExactlyTheParticipantsItLists)
{
    auto r = parse(R"(model {
  u = person
  w = system
  x = system
  y = system
  s = scenario {
    u -> w "hi"
    note "x" over x
  }
}
view v of s {
  include u w y
}
view e of s {
  include u w
  exclude w
}
view boxes of s {
  include u w
  layout layered
}
)");
    EXPECT_EQ(visible(r.model, "v"), (Ids { "u", "w", "y" }));
    EXPECT_EQ(visible(r.model, "e"), (Ids { "u" }));
    EXPECT_EQ(visible(r.model, "boxes"), (Ids { "u", "w" }));
    const std::string left_out = "\"x\" takes part in scenario \"s\", but view \"%\" does not "
                                 "include it, so its steps are not drawn; add it "
                                 "to `include`, or leave `include` out to draw every participant";
    auto in = [&](const char* view) {
        std::string m = left_out;
        m.replace(m.find('%'), 1, view);
        return m;
    };
    // One warning for each participant left out, at the `include` line; an excluded one keeps its
    // own. On the boxes only messages are lines, and the note has none.
    EXPECT_EQ(messages(r),
        (Ids {
            in("v"), "\"w\" is excluded from view \"e\", so its steps are not drawn", in("e") }));
    ASSERT_EQ(r.diagnostics.size(), 3u);
    EXPECT_EQ(r.diagnostics[0].line, 12);
}

TEST(SequenceLists, ParticipantsInsideAnExcludedContainerAreNamed)
{
    auto r = parse(R"(model {
  u = person
  shop = system {
    web = container
    api = container
  }
  s = scenario {
    u -> shop.web "a"
    shop.web -> shop.api "b"
  }
}
view e of s {
  exclude shop
}
)");
    EXPECT_EQ(messages(r),
        (Ids { "\"shop.web\" is excluded from view \"e\", so its steps are not drawn",
            "\"shop.api\" is excluded from view \"e\", so its steps are not drawn" }));
    // Listed as well, each still has one message.
    EXPECT_EQ(messages(parse(R"(model {
  u = person
  shop = system {
    web = container
  }
  s = scenario {
    u -> shop.web "a"
  }
}
view e of s {
  include u shop.web
  exclude shop
}
view f of s {
  include u
  exclude shop
}
)")),
        // Nor is there the advice to add it to `include`, which would not draw it.
        (Ids { "\"shop.web\" is excluded from view \"e\", so its steps are not drawn",
            "\"shop.web\" is excluded from view \"f\", so its steps are not drawn" }));
}

// A wildcard `exclude` excludes: it is not a participant `include` left out.
TEST(Scenarios, AWildcardExcludeSaysItExcludes)
{
    auto r = parse(R"(model {
  u = person
  w = system
  s = scenario { u -> w "hi" }
}
view a of s {
  exclude *
}
view b of s {
  include u w
  exclude *
}
)");
    EXPECT_EQ(messages(r),
        (Ids { "\"u\" is excluded from view \"a\", so its steps are not drawn",
            "\"w\" is excluded from view \"a\", so its steps are not drawn",
            "\"u\" is excluded from view \"b\", so its steps are not drawn",
            "\"w\" is excluded from view \"b\", so its steps are not drawn" }));
}

// `include` used to order a sequence's lifelines: one that lists them in another order than they
// are drawn in, with no `order`, says what to write to keep the drawing.
TEST(Scenarios, AnIncludeThatWouldHaveOrderedTheLifelinesShowsTheOrder)
{
    const std::string model = R"(model {
  u = person
  w = system
  x = system
  y = system
  s = scenario {
    u -> w "hi"
    w -> x "on"
  }
}
)";
    auto warned = [&](const std::string& view) { return messages(parse(model + view)); };
    auto reorder = [](const std::string& order, bool names_only = true) {
        return "`include` picks the lifelines but does not order them, so they are drawn in "
               "another order than it "
               "lists; to keep its order, write `"
            + order + "`" + (names_only ? ", or list them in the order they are drawn" : "");
    };
    EXPECT_EQ(warned("view v of s {\n  include x w u\n}\n"), (Ids { reorder("order x w u") }));
    // An element no step names is drawn after the participants.
    EXPECT_EQ(warned("view v of s {\n  include y u w x\n}\n"), (Ids { reorder("order y u w x") }));
    // A name beside a wildcard came first too: the `order` names it and the lifeline it goes
    // before, and since the wildcard's elements cannot be listed, that is the only fix offered.
    EXPECT_EQ(warned("view v of s {\n  include w *\n}\n"), (Ids { reorder("order w u", false) }));
    // In their order, with an `order`, or on the boxes: nothing to say.
    EXPECT_TRUE(warned("view v of s {\n  include u w x y\n}\n").empty());
    EXPECT_TRUE(warned("view v of s {\n  include x w u\n  order x w u\n}\n").empty());
    EXPECT_TRUE(warned("view v of s {\n  include x w u\n  layout layered\n}\n").empty());
}

// A scenario no view draws gets a view of its own, before the default view of everything.
TEST(Scenarios, OneNoViewDrawsGetsAView)
{
    auto r = parse("model {\n  u = person\n  w = system\n  pay = scenario { u -> w \"hi\" }\n}\n");
    ASSERT_TRUE(r.diagnostics.empty());
    Model drawn = with_default_view(r.model);
    ASSERT_EQ(drawn.views.size(), 2u);
    const View& first = *drawn.views.begin();
    EXPECT_EQ(first.id, "pay");
    EXPECT_EQ(first.scenario, std::optional<std::string>("pay"));
    EXPECT_EQ(first.layout.algorithm, "sequence");
    EXPECT_TRUE(drawn.views.contains(std::string(kDefaultViewId)));
    // With a view of its own, nothing is added.
    auto drawn_once = parse("model {\n  u = person\n  w = system\n  pay = scenario { u -> w "
                            "}\n}\nview p of pay {\n}\n");
    EXPECT_EQ(with_default_view(drawn_once.model).views.size(), 1u);
}

// Numbering is about messages, so only a scenario's view takes it.
TEST(Scenarios, AutonumberBelongsToAScenariosView)
{
    auto r = parse("model {\n  u = person\n}\nview v {\n  autonumber\n}\n");
    EXPECT_EQ(messages(r), (Ids { "`autonumber` numbers the messages of a scenario's view only" }));
    EXPECT_FALSE(r.model.views.find("v")->autonumber);
}

// The name is the elements': a reference to it says what it is, and no element may take it.
TEST(Scenarios, AScenarioIsNotAnElement)
{
    auto r
        = parse("model {\n  u = person\n  s = scenario\n  u -> s\n}\nview v {\n  include s\n}\n");
    EXPECT_EQ(messages(r),
        (Ids { "\"s\" is a scenario, not an element; a view draws it: view … of s",
            "\"s\" is a scenario, not an element; a view draws it: view … of s" }));
    auto taken = parse("model {\n  s = person\n  s = scenario\n}\n");
    EXPECT_EQ(messages(taken), (Ids { "\"s\" is an element" }));
}

// A mistake in a scenario is a syntax error in it, not an element and relationships instead; a
// reference to a nested one names its whole id in the hint.
TEST(Scenarios, AMistakeStaysInTheScenario)
{
    auto r = parse("model {\n  a = person\n  b = system\n  s = scenario {\n    a -> b \"hi\" tag "
                   "\"x\"\n  }\n}\n");
    EXPECT_FALSE(r.model.elements.contains("s"));
    EXPECT_TRUE(r.model.relationships.empty());
    EXPECT_TRUE(std::any_of(r.diagnostics.begin(), r.diagnostics.end(), [](const auto& d) {
        return d.severity == Severity::Error;
    })) << testing::PrintToString(messages(r));
    auto nested = parse(
        "model {\n  shop = system {\n    buy = scenario\n  }\n}\nview v {\n  include buy\n}\n");
    EXPECT_EQ(messages(nested),
        (Ids { "\"buy\" is a scenario, not an element; a view draws it: view … of shop.buy" }));
}

// Steps of a scenario in an element resolve names from there, as its relationships do.
TEST(Scenarios, NestedOnesUseShortNames)
{
    auto r = parse(R"(model {
  shop = system {
    web = container
    api = container
    buy = scenario "Buy" {
      web -> api "order"
      api --> web "ok"
    }
  }
}
view b of shop.buy {
}
)");
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(messages(r));
    const Scenario* s = r.model.scenarios.find("shop.buy");
    ASSERT_TRUE(s);
    EXPECT_EQ(sequence_participants(s->steps), (Ids { "shop.web", "shop.api" }));
    auto back = parse(print(r.model));
    EXPECT_TRUE(back.diagnostics.empty()) << print(r.model);
    EXPECT_TRUE(back.model == r.model) << print(r.model);
}

TEST(Scenarios, NestedOnesKeepWhatTheirStepsNameWhenPrinted)
{
    // `api` in the scenario is shop.api; written whole, `shop.api` would read back as
    // shop.shop.api, which is nearer. The printer writes the name that finds shop.api again.
    auto r = parse(R"(model {
  shop = system "Shop" {
    api = container "Outer API"
    shop = container "Inner" {
      api = component "Inner API"
    }
    buy = scenario "Buy" {
      api -> api "self"
      note "n" over api
    }
  }
  api = system "Top API"
  shop.api -> api
}
view v of shop.buy {
}
)");
    ASSERT_TRUE(r.diagnostics.empty()) << testing::PrintToString(messages(r));
    const Scenario* s = r.model.scenarios.find("shop.buy");
    ASSERT_TRUE(s);
    EXPECT_EQ(sequence_participants(s->steps), (Ids { "shop.api" }));
    auto back = parse(print(r.model));
    EXPECT_TRUE(back.diagnostics.empty()) << print(r.model);
    EXPECT_TRUE(back.model == r.model) << print(r.model);

    EXPECT_EQ(Printer(r.model).step_name("shop", "shop.api"), "api");
    EXPECT_EQ(Printer(r.model).step_name("shop", "shop.shop.api"), "shop.api");
    // The top-level api is shadowed by shop.api everywhere inside shop: it is named from the top
    // level.
    EXPECT_EQ(Printer(r.model).step_name("shop", "api"), ".api");
    EXPECT_EQ(Printer(r.model).step_name("", "shop.api"), "shop.api");
}

TEST(Print, WithoutAModelEveryIdIsWrittenWhole)
{
    const Printer whole;
    EXPECT_EQ(whole.step_name("shop", "shop.api"), "shop.api");
    EXPECT_EQ(whole.route_reference("pay"), "pay");
    EXPECT_EQ(whole.route_reference("a->b"), "\"a->b\"");
    Relationship line;
    line.id = "a->b#2";
    line.source.element = "a";
    line.target.element = "b";
    EXPECT_EQ(whole.route_ends(line), "a -> b"); // no model to count the lines in
    RouteHint route;
    route.relationship = "pay";
    EXPECT_EQ(whole.hint(route), "route pay");
}

TEST(Scenarios, OldSpellingsGetHints)
{
    // Text first in notes and refs.
    auto note = parse("model {\n  a = person\n  s = scenario {\n    note over a \"hi\"\n  }\n}\n");
    // Read whole, the old order gets one error with the step to write.
    EXPECT_EQ(messages(note), (Ids { "The note's text comes first: write note \"hi\" over a" }));
    auto two
        = parse("model {\n  a = person\n  b = system\n  s = scenario {\n    note over a b \"hi\"\n"
                "    note right of b \"there\"\n  }\n}\n");
    EXPECT_EQ(messages(two),
        (Ids { "The note's text comes first: write note \"hi\" over a b",
            "The note's text comes first: write note \"there\" right of b" }));
    auto ref = parse("model {\n  a = person\n  s = scenario {\n    ref over a \"r\"\n  }\n}\n");
    EXPECT_EQ(messages(ref), (Ids { "The ref's label comes first: write ref \"r\" over a" }));
    // Without its text, the old order is told the text is what is missing, on the note's line.
    auto bare = parse(
        "model {\n  a = person\n  b = system\n  s = scenario {\n    note over a b\n  }\n}\n");
    ASSERT_FALSE(bare.diagnostics.empty());
    EXPECT_TRUE(test::contains(bare.diagnostics[0].message, "the note's text in quotes"))
        << testing::PrintToString(messages(bare));
    // Steps in a view, and autonumber in a scenario.
    auto in_view = parse("model {\n  a = person\n}\nview v {\n  sequence {\n    a -> a\n  }\n}\n");
    ASSERT_FALSE(in_view.diagnostics.empty());
    EXPECT_TRUE(test::contains(in_view.diagnostics[0].message, "steps live in a scenario"))
        << testing::PrintToString(messages(in_view));
    auto numbered
        = parse("model {\n  a = person\n  s = scenario {\n    autonumber\n    a -> a\n  }\n}\n");
    ASSERT_FALSE(numbered.diagnostics.empty());
    EXPECT_TRUE(
        test::contains(numbered.diagnostics[0].message, "autonumber goes in the scenario's view"))
        << testing::PrintToString(messages(numbered));
    // An element named autonumber still sends messages.
    EXPECT_TRUE(parse(
        "model {\n  autonumber = person\n  s = scenario {\n    autonumber -> autonumber\n  }\n}\n")
            .diagnostics.empty());
}

TEST(Scenarios, NoKindIsCalledScenario)
{
    auto r = parse("kind scenario = system {\n}\nmodel {\n  s = scenario \"S\"\n}\n");
    ASSERT_FALSE(r.diagnostics.empty());
    EXPECT_TRUE(test::contains(r.diagnostics[0].message, "\"scenario\" declares a scenario"))
        << testing::PrintToString(messages(r));
}

// ── 4. route by name ─────────────────────────────────────────────────────────────────────────

const char* const kRoutes = R"(model {
  shop = system "Shop" {
    web = container
    api = container
    db = database
    web -> db "reads"
    web -> api "calls"
    retries = web -> api "retries"
    pay = api -> web "pays"
  }
}
view v of shop {
  layout fixed
  route web -> db via 10, 20
  route retries via 30, 40
  route pay via 50, 60
}
view w of shop {
  layout fixed
  route shop.web -> shop.db via 70, 80
}
)";

TEST(RouteByName, EndsResolveInTheViewsScopeAndANameNamesOneOfParallelLines)
{
    auto r = parse(kRoutes);
    ASSERT_TRUE(r.diagnostics.empty()) << testing::PrintToString(messages(r));
    const auto& hints = r.model.views.find("v")->hints;
    ASSERT_EQ(hints.size(), 3u);
    EXPECT_EQ(std::get<RouteHint>(hints[0]).relationship, "shop.web->shop.db");
    EXPECT_EQ(std::get<RouteHint>(hints[1]).relationship, "retries");
    EXPECT_EQ(std::get<RouteHint>(hints[2]).relationship, "pay");
    const auto& qualified = r.model.views.find("w")->hints;
    ASSERT_EQ(qualified.size(), 1u);
    EXPECT_EQ(std::get<RouteHint>(qualified[0]).relationship, "shop.web->shop.db");
}

TEST(RouteByName, EndsThatJoinSeveralLinesNameNoneOfThem)
{
    // Which of them a number picks would change as lines before it come and go (principle 5).
    auto r = parse(R"(model { a = person
  b = person
  a -> b "first"
  a -> b "second"
  back = b <-> a }
view v {
  route a -> b via 1, 2
  route a -> b #2 via 1, 2
  route b -> a via 1, 2
}
)");
    // The number says which line was meant, so the message names it as print would.
    EXPECT_EQ(messages(r),
        (Ids {
            "3 lines go from a to b: name the one meant (name = a -> b) and write route name",
            "Lines are named, not numbered: name this one (second = a -> b) and write route second",
        }));
    ASSERT_EQ(r.model.views.find("v")->hints.size(), 1u);
    EXPECT_EQ(std::get<RouteHint>(r.model.views.find("v")->hints[0]).relationship, "back");
    // What the ends meant when lines were counted, for an edit to name.
    const auto& refs = r.source_map.unnamed_line_refs;
    ASSERT_EQ(refs.size(), 2u);
    EXPECT_EQ(refs[0].line, "a->b");
    EXPECT_EQ(refs[1].line, "a->b#2");
}

TEST(RouteByName, ANumberedRouteSaysWhatToWriteForItsLine)
{
    // Each line its own name, as print would give them, and the line's own head as declared.
    auto r = parse(R"(model { a = person
  b = person
  a -> b "pay"
  a -> b "pay"
  b <-> a "sync"
  a -> b "Sends the order confirmation mail" }
view v {
  route a -> b #1 via 1, 2
  route a -> b #2 via 1, 2
  route a -> b #3 via 1, 2
  route a -> b #4 via 1, 2
}
)");
    EXPECT_EQ(messages(r),
        (Ids {
            "Lines are named, not numbered: name this one (pay = a -> b) and write route pay",
            "Lines are named, not numbered: name this one (pay2 = a -> b) and write route pay2",
            "Lines are named, not numbered: name this one (sync = b <-> a) and write route sync",
            "Lines are named, not numbered: name this one (Sends_the_order_confirmation = a -> b) "
            "and write route Sends_the_order_confirmation",
        }));
}

TEST(RouteByName, ALineThatIsNotThereIsReported)
{
    auto r = parse(R"(model { a = person
  b = person
  a -> b }
view v {
  route a -> b #2 via 1, 2
  route a -> b #1 via 1, 2
  route b -> a via 1, 2
  route nope via 1, 2
}
)");
    EXPECT_EQ(messages(r),
        (Ids {
            "One line goes from a to b, so there is no #2: write route a -> b",
            "A line is named, not numbered; one line goes from a to b: write route a -> b",
            "No relationship goes from b to a; there is one from a to b",
            "No relationship is named \"nope\"; name one (nope = a -> b) or write route a -> b",
        }));
}

TEST(RouteByName, ANumberIsNeverALine)
{
    for (const std::string& index : { std::string("#0"), std::string("#1.5"),
             std::string("#99999999999"), "#" + std::string(400, '9') }) {
        auto r = parse(
            std::string("model { a = person\n  b = person\n  a -> b }\nview v {\n  route a -> b ")
            + index + " via 1, 2\n}\n");
        Ids m = messages(r);
        EXPECT_NE(
            std::find(m.begin(), m.end(),
                "A line is named, not numbered: name it (name = a -> b) and write route name"),
            m.end())
            << index << ": " << testing::PrintToString(m);
    }
}

TEST(RouteByName, AnElementNamedRouteInAListStaysAName)
{
    auto r = parse(R"(model { api = container
  route = container
  db = database
  api -> db }
view v {
  include api route db
  order api route db
}
)");
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(messages(r));
    EXPECT_EQ(r.model.views.find("v")->include, (Ids { "api", "route", "db" }));
}

TEST(RouteByName, ARouteByNameWorksInAOneLineViewBody)
{
    auto r = parse(
        "model { a = person\n  b = person\n  calls = a -> b }\n"
        "view v { route calls via 1, 2 }\nview w {\n  layout fixed\n  route a -> b via 3, 4\n}\n"
        "view x {\n  include *\n  route calls via 5, 6\n}\n");
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(messages(r));
    ASSERT_EQ(r.model.views.find("v")->hints.size(), 1u);
    ASSERT_EQ(r.model.views.find("w")->hints.size(), 1u);
    ASSERT_EQ(r.model.views.find("x")->hints.size(), 1u);
}

TEST(RouteByName, ACanvasDragKeepsTheNamesAsWritten)
{
    ParseResult parsed = parse(kRoutes);
    RouteHint moved { "shop.web->shop.db", { { 1, 2 } }, std::nullopt, std::nullopt };
    auto r = test::ok(update_source(kRoutes, op::ReplaceHint { "v", 0, moved }, &parsed));
    EXPECT_TRUE(r.minimal);
    EXPECT_NE(r.source.find("  route web -> db via 1, 2\n"), std::string::npos) << r.source;
}

namespace {

    const char* const kLists = R"(model {
  shop = system "Shop" {
    web = container
    api = container
    db = database
  }
}
view v of shop {
  order web api db  // the row
  align web api vertically
  order web /* first */ db
  align web db
}
)";

    std::string replaced(std::size_t index, LayoutHint hint)
    {
        ParseResult parsed = parse(kLists);
        return test::ok(
            update_source(kLists, op::ReplaceHint { "v", index, std::move(hint) }, &parsed))
            .source;
    }

} // namespace

TEST(HintLists, ARewrittenOrderOrAlignKeepsItsNamesAsWritten)
{
    // Reordered, the comment after it kept; a name it did not have printed in full.
    EXPECT_TRUE(test::contains(replaced(0, OrderHint { { "shop.db", "shop.web", "shop.api" } }),
        "  order db web api  // the row\n"));
    EXPECT_TRUE(test::contains(
        replaced(0, OrderHint { { "shop.web", "shop.api" } }), "  order web api  // the row\n"));
    // An align keeps its axis word, and with none written, writes none.
    EXPECT_TRUE(
        test::contains(replaced(1, AlignHint { { "shop.api", "shop.web" }, Axis::Vertical }),
            "  align api web vertically\n"));
    EXPECT_TRUE(test::contains(
        replaced(3, AlignHint { { "shop.db", "shop.web" }, Axis::Across }), "  align db web\n"));
    // A comment among the names: printed afresh.
    EXPECT_TRUE(test::contains(
        replaced(2, OrderHint { { "shop.db", "shop.web" } }), "  order shop.db shop.web\n"));
}

TEST(RouteByName, ACanvasDragOnAnUnnamedLineAmongOthersNamesIt)
{
    ParseResult parsed = parse(kRoutes);
    RouteHint added { "shop.web->shop.api", { { 5, 6 } }, std::nullopt, std::nullopt };
    auto r = test::ok(update_source(kRoutes, op::AddHint { "v", added, std::nullopt }, &parsed));
    EXPECT_TRUE(r.minimal);
    EXPECT_TRUE(r.result.diagnostics.empty())
        << testing::PrintToString(messages(r.result)) << r.source;
    EXPECT_NE(r.source.find("    calls = web -> api \"calls\"\n"), std::string::npos) << r.source;
    EXPECT_NE(r.source.find("  route calls via 5, 6\n}"), std::string::npos) << r.source;
    // The model the edit gives has the ids the text reads back.
    EXPECT_TRUE(r.model.relationships.contains("calls"));
    EXPECT_EQ(print(r.result.model), print(r.model));
}

TEST(RouteByName, ALineAddedBesideARoutedOneNamesTheRoutedLine)
{
    ParseResult parsed = parse(kRoutes);
    // A second line from web to db: `route web -> db` would name neither, so "reads" takes a name.
    Relationship added = make_relationship("shop.web->shop.db#2", { "shop.web" }, { "shop.db" });
    auto r = test::ok(update_source(kRoutes, op::AddRelationship { added }, &parsed));
    EXPECT_TRUE(r.minimal);
    EXPECT_TRUE(r.result.diagnostics.empty())
        << testing::PrintToString(messages(r.result)) << r.source;
    EXPECT_NE(r.source.find("    reads = web -> db \"reads\"\n"), std::string::npos) << r.source;
    EXPECT_NE(r.source.find("  route reads via 10, 20\n"), std::string::npos) << r.source;
    EXPECT_NE(r.source.find("  route reads via 70, 80\n"), std::string::npos) << r.source;
    EXPECT_EQ(print(r.result.model), print(r.model));
}

TEST(RouteByName, RenamingAnElementRenamesTheEndsAndKeepsTheRoute)
{
    ParseResult parsed = parse(kRoutes);
    auto op = test::ok(editor::IdRename(parsed).change_element_id("shop.web", "store"));
    ASSERT_TRUE(op);
    auto r = test::ok(update_source(kRoutes, *op, &parsed));
    EXPECT_TRUE(r.minimal);
    EXPECT_NE(r.source.find("  route store -> db via 10, 20\n"), std::string::npos) << r.source;
    EXPECT_NE(r.source.find("  route retries via 30, 40\n"), std::string::npos) << r.source;
    EXPECT_NE(r.source.find("  route shop.store -> shop.db via 70, 80\n"), std::string::npos)
        << r.source;
    EXPECT_TRUE(r.result.diagnostics.empty()) << testing::PrintToString(messages(r.result));
}

TEST(RouteByName, ReconnectingALineRoutedByItsEndsNamesItsNewId)
{
    ParseResult parsed = parse(kRoutes);
    auto op = test::ok(editor::IdRename(parsed).reconnect(
        "shop.web->shop.db", editor::End::Target, Endpoint { "shop.api" }));
    ASSERT_TRUE(op);
    auto r = test::ok(update_source(kRoutes, *op, &parsed));
    EXPECT_TRUE(r.result.diagnostics.empty())
        << testing::PrintToString(messages(r.result)) << r.source;
    EXPECT_EQ(print(r.result.model), print(r.model));
    // Now one of three lines from web to api, the line takes a name and its routes write it.
    EXPECT_TRUE(r.minimal);
    EXPECT_NE(r.source.find("    reads = web -> api \"reads\"\n"), std::string::npos) << r.source;
    EXPECT_NE(r.source.find("  route reads via 10, 20\n"), std::string::npos) << r.source;
    EXPECT_NE(r.source.find("  route reads via 70, 80\n"), std::string::npos) << r.source;
}

// ── 5. true and false in style blocks ────────────────────────────────────────────────────────

TEST(StyleBlocks, TrueAndFalseReadAsOneAndZero)
{
    auto r = parse(
        R"(theme drawio
model { a = container "A" prop "drawio.id" "2" }
style a { dashed true rounded false })");
    EXPECT_TRUE(r.diagnostics.empty());
    const Style& s = r.model.styles.at(0).style;
    EXPECT_EQ(*s.find("dashed"), "1");
    EXPECT_EQ(*s.find("rounded"), "0");
}

// ── 6. One selector grammar ──────────────────────────────────────────────────────────────────

const char* const kSelectors = R"(model {
  a = container "A" tag "legacy"
  b = container "B"
  p = person "P" tag "legacy"
  s = system "S" {
    c = container "C" tag "legacy"
    d = component "D"
  }
}
view kinds {
  include container
  exclude tag "legacy"
}
view tagged {
  include person tag "legacy" container tag "legacy"
}
view scoped of s {
  include container
}
)";

TEST(Selectors, IncludeAndExcludeTakeKindsAndTagsAsStyleBlocksDo)
{
    auto r = parse(kSelectors);
    ASSERT_TRUE(r.diagnostics.empty()) << testing::PrintToString(messages(r));
    EXPECT_EQ(visible(r.model, "kinds"), (Ids { "b" }));
    EXPECT_EQ(visible(r.model, "tagged"), (Ids { "a", "p", "s.c" }));
    // A kind picks from what `*` would: the scope's children.
    EXPECT_EQ(visible(r.model, "scoped"), (Ids { "s.c" }));
    EXPECT_EQ(r.model.views.find("kinds")->include, (Ids { "kind:container" }));
    EXPECT_EQ(r.model.views.find("tagged")->include,
        (Ids { "kind:person tag:legacy", "kind:container tag:legacy" }));
}

TEST(Selectors, AKindsNameIsNoElementsAndPrintingKeepsTheSelectors)
{
    // A kind's name is not an id, so the word in `include` is the kind.
    auto r = parse("model {\n  person = system \"Named person\"\n  p = person \"P\"\n}\nview v { "
                   "include person }\n");
    EXPECT_EQ(messages(r),
        (Ids {
            "\"person\" is a built-in kind, so it cannot name an element: give the element another "
            "name" }));
    auto selectors = parse(kSelectors);
    EXPECT_EQ(print(parse(print(selectors.model)).model), print(selectors.model));
    EXPECT_NE(
        print(selectors.model).find("  include person tag \"legacy\" container tag \"legacy\"\n"),
        std::string::npos);
    EXPECT_EQ(
        print_selector(KindSelector { std::nullopt, std::string("a b") }.text()), "tag \"a b\"");
    EXPECT_EQ(
        parse_kind_selector("kind:c4:container tag:x y"), (KindSelector { "c4:container", "x y" }));
    EXPECT_FALSE(parse_kind_selector("shop.web"));
}

TEST(Selectors, AnUnknownNameIsStillAnUnknownElement)
{
    EXPECT_EQ(messages(parse("model { a = person }\nview v { include zzz }")),
        (Ids { "Unknown element \"zzz\"" }));
}

TEST(Selectors, AKindBeforeATagIsChecked)
{
    EXPECT_EQ(
        messages(parse("model { a = container tag \"x\" }\nview v { include contaner tag \"x\" }")),
        (Ids { "No element has the kind \"contaner\", so this selects nothing; did you mean "
               "container?" }));
    EXPECT_EQ(messages(parse("model { a = container tag \"x\" }\nview v { include a tag \"x\" }")),
        (Ids {
            "\"a\" is an element; before `tag` a selector takes a kind, such as container; a tag "
            "of its own after a name goes on a line of its own: `include tag \"x\"`" }));
    EXPECT_EQ(
        messages(parse("model { a = container tag \"x\" }\nview v {\n  include *\n  exclude a "
                       "tag \"x\"\n}")),
        (Ids {
            "\"a\" is an element; before `tag` a selector takes a kind, such as container; a tag "
            "of its own after a name goes on a line of its own: `exclude tag \"x\"`" }));
}

TEST(Selectors, AnUnknownNestedNameSuggestsItsFullId)
{
    EXPECT_EQ(messages(parse(
                  "model {\n  shop = system { web = container }\n  x = person\n  x -> web\n}")),
        (Ids { "Unknown element \"web\"; did you mean shop.web?" }));
}

TEST(Selectors, SuggestionsStopAfterAHundredDistinctUnknownNames)
{
    // Each distinct unknown name costs a pass over every element, so a parse suggests for the
    // first hundred only; the rest are still reported.
    std::string source = "model {\n  target = person\n";
    for (int i = 0; i < 101; ++i) {
        source += "  target -> m" + std::to_string(i) + "target\n";
    }
    source += "  target -> targe\n}\n";
    Ids m = messages(parse(source));
    ASSERT_EQ(m.size(), 102u);
    EXPECT_NE(m[0].find("Unknown element \"m0target\""), std::string::npos) << m[0];
    EXPECT_EQ(m.back().find("did you mean"), std::string::npos) << m.back();
    EXPECT_EQ(messages(parse("model {\n  target = person\n  target -> targe\n}\n")).front(),
        "Unknown element \"targe\"; did you mean target?");
}

// ── 7. Kinds and shapes ──────────────────────────────────────────────────────────────────────

TEST(Kinds, EveryBuiltInKindDrawsAShape)
{
    for (const auto& kind : builtin_kinds()) {
        auto shape = kind_shape(kind);
        ASSERT_TRUE(shape) << kind;
        EXPECT_TRUE(is_base_shape(*shape)) << kind;
        EXPECT_EQ(base_shape(std::nullopt, kind), *shape);
    }
    EXPECT_EQ(base_shape(std::nullopt, "decision"), "rhombus");
    EXPECT_EQ(base_shape(std::nullopt, "database"), "cylinder");
    EXPECT_EQ(base_shape(std::nullopt, "widget"), "rect");
    // `shape` still wins.
    EXPECT_EQ(base_shape(std::string("rect"), "decision"), "rect");
    // The twelve general words; UML's and BPMN's kinds are their libraries'.
    EXPECT_EQ(builtin_kinds(),
        (std::vector<std::string> { "person", "system", "container", "component", "database",
            "queue", "process", "decision", "start", "end", "group", "port" }));
    // `note` is no element's kind, but kinds are built on it (uml:comment): it still draws one.
    EXPECT_EQ(kind_shape("note"), std::optional<std::string>("note"));
}

TEST(Kinds, AShapeUsedAsAKindOrAMisspeltKindGetsAHint)
{
    EXPECT_EQ(messages(parse("model { a = cylinder \"DB\" }")),
        (Ids { "Unknown element kind \"cylinder\": cylinder is a shape. Use a kind that draws it "
               "(database), or any "
               "kind with shape cylinder" }));
    EXPECT_EQ(messages(parse("model { a = cloud \"Net\" }")),
        (Ids { "Unknown element kind \"cloud\": cloud is a shape. Give a kind and the shape, as "
               "container \"…\" shape "
               "cloud" }));
    EXPECT_EQ(messages(parse("model { a = Person \"P\" }")),
        (Ids { "Unknown element kind \"Person\"; did you mean person?" }));
    // UML's and BPMN's kinds say which library has them, and with which alias.
    EXPECT_EQ(messages(parse("model { a = class \"A\" }")),
        (Ids { "Unknown element kind \"class\": it is the uml library's; add import \"uml\" and "
               "write uml:class" }));
    EXPECT_EQ(messages(parse("import \"bpmn\" as b\nmodel { a = task \"A\" }")),
        (Ids { "Unknown element kind \"task\"; write b:task" }));
}

TEST(Kinds, ABuiltInLibraryKindTheLibraryLacksIsReportedWhereItIsWritten)
{
    const std::string source = R"(import "er" as er
import "bpmn" as b
import "plantuml-azure" as az
import "c4" as c4
kind mine = er:nosuch { }
kind web = az:vm { }
kind old = b:user_task { }
model {
  e = er:entity "E" {
    name = er:attribute2 "Name"
  }
  x = er:entiti "X"
  s = b:start_event "S"
  i = az:vm "VM"
  r = er:relates
  y = c4:service_with_db "Y"
}
)";
    auto r = parse(source);
    EXPECT_EQ(messages(r),
        (Ids { "No kind \"er:nosuch\" in its library",
            "\"az:vm\" is a shape, not a kind: build `kind web = <the kind it draws> { shape az:vm "
            "}`",
            "\"b:user_task\" was renamed: write b:usertask",
            "No kind \"er:attribute2\" in its library; did you mean er:attribute?",
            "No kind \"er:entiti\" in its library; did you mean er:entity?",
            "\"b:start_event\" was renamed: write b:start",
            "\"az:vm\" is a shape, not a kind: write the kind it draws, and `style i { shape az:vm "
            "}`",
            "\"er:relates\" is a relationship kind: write it in an arrow, as a -[er:relates]-> b",
            "\"c4:service_with_db\" is a shape, not a kind: write the kind it draws, and `style y "
            "{ "
            "shape c4:service_with_db }`" }))
        << testing::PrintToString(messages(r));
    // At the kind as written, and only the rename is an error.
    ASSERT_EQ(r.diagnostics.size(), 9u);
    EXPECT_EQ(source.substr(r.diagnostics[3].span.from,
                  r.diagnostics[3].span.to - r.diagnostics[3].span.from),
        "er:attribute2");
    for (const auto& d : r.diagnostics) {
        EXPECT_EQ(d.severity,
            d.message.find("renamed") != std::string::npos ? Severity::Error : Severity::Warning)
            << d.message;
    }
    // The kinds the library has, its relationship kinds as a kind's base included, say nothing.
    EXPECT_EQ(messages(parse("import \"er\" as er\nkind link = er:relates { }\nmodel { e = "
                             "er:entity { a = er:attribute } }")),
        Ids { });
    // The apps' editors show what the session parsed.
    editor::Session session { source };
    EXPECT_EQ(messages(session.parsed()), messages(r));
}

TEST(Kinds, TheTextSaysOfEveryBuiltInLibrarysKindWhatTheHostsSay)
{
    // The hosts leave out what the text said (reported_by_parse): for each built-in library, every
    // sort of miss is said by both, word for word, so nothing is said twice or left out.
    for (const auto& info : library::builtin_libraries()) {
        const std::string name(info.name);
        const Json& lib = *library::builtin_bundle(name);
        std::vector<std::string> ids { "nosuch" };
        auto add_ids = [&](const char* section, std::size_t most) {
            const Json* all = lib.get(section);
            if (!all || !all->is_object()) {
                return;
            }
            for (const auto& [id, _] : all->as_object()) {
                if (most-- == 0) {
                    break;
                }
                ids.push_back(id);
                ids.push_back(id + "x"); // a misspelling of it
            }
        };
        add_ids("kinds", 3);
        add_ids("shapes", 3);
        add_ids("composites", 3);
        add_ids("relationships", 3);
        if (const Json* renamed = lib.get("renamed")) {
            if (const Json* kinds = renamed->get("kinds"); kinds && kinds->is_object()) {
                for (const auto& [id, _] : kinds->as_object()) {
                    ids.push_back(id);
                    break;
                }
            }
        }
        std::string source = "import \"" + name + "@^1\" as l\n";
        for (std::size_t i = 0; i < ids.size(); ++i) {
            source += "kind k" + std::to_string(i) + " = l:" + ids[i] + " { }\n";
        }
        source += "model {\n";
        for (std::size_t i = 0; i < ids.size(); ++i) {
            source += "  e" + std::to_string(i) + " = l:" + ids[i] + "\n";
        }
        source += "}\n";
        const auto r = parse(source);
        const auto set
            = library::resolve_uses(*r.model.libraries, { library::builtin_source() }).set;
        for (const auto& u : library::LibraryCheck(r.model, set).unknown_references()) {
            if (u.kind && !u.relationship && !u.style_rule
                && !set.has_kind(u.ref)) { // not an abstract kind
                EXPECT_TRUE(reported_by_parse(r, u))
                    << name << ": " << u.owner() << ": " << u.message();
            }
        }
        // And the text says nothing the hosts do not.
        std::size_t said = 0;
        for (const auto& d : r.diagnostics) {
            if (d.message.find("\"l:") != std::string::npos) {
                ++said;
            }
        }
        std::size_t hosts = 0;
        for (const auto& u : library::LibraryCheck(r.model, set).unknown_references()) {
            if (reported_by_parse(r, u)) {
                ++hosts;
            }
        }
        EXPECT_EQ(said, hosts) << name << "\n" << testing::PrintToString(messages(r));
    }
}

TEST(Kinds, AShapeThatContradictsItsKindIsReported)
{
    auto r = parse(R"(style check { shape person }
style go { shape circle }
style stop { shape ellipse }
style db { shape rhombus }
model {
  check = decision "In stock?"
  go = start
  stop = end
  db = container "DB"
}
)");
    EXPECT_EQ(messages(r),
        (Ids { "shape person contradicts kind decision, which draws as rhombus: the kind still "
               "says what "
               "the element is (as in BPMN export)" }))
        << testing::PrintToString(messages(r));
}

TEST(Kinds, AShapeThatContradictsALibraryKindIsReported)
{
    // A library kind's notation is its outline: a state's rounded box is its own family.
    auto r = parse(R"(import "uml" as uml
import "bpmn" as bpmn
style paid { shape person }
style who { shape rhombus }
style gate { shape rect }
style begin { shape ellipse }
style ok { shape rect }
model {
  paid = uml:state "Paid"
  who = uml:actor "Who"
  gate = bpmn:gateway "?"
  begin = uml:initial
  ok = uml:state "Ok"
}
)");
    EXPECT_EQ(messages(r),
        (Ids { "shape person contradicts kind uml:state, which draws as rounded: the kind still "
               "says what "
               "the element is (as in BPMN export)",
            "shape rhombus contradicts kind uml:actor, which draws as actor: the kind still says "
            "what "
            "the element is (as in BPMN export)" }))
        << testing::PrintToString(messages(r));
}

// ── Cost on every keystroke ──────────────────────────────────────────────────────────────────

namespace {

    /// The fastest of five parses of `source`, in seconds.
    double parse_seconds(const std::string& source)
    {
        double best = 1e9;
        for (int run = 0; run < 5; ++run) {
            auto start = std::chrono::steady_clock::now();
            auto r = parse(source);
            std::chrono::duration<double> took = std::chrono::steady_clock::now() - start;
            best = std::min(best, took.count());
            EXPECT_FALSE(r.model.elements.empty());
        }
        return best;
    }

} // namespace

// Four times the input should take about four times as long; sixteen would be quadratic. The
// bound leaves room for noise and sanitizers.
TEST(Cost, UnclosedViewsParseInLinearTime)
{
    auto views = [](int n) {
        std::string s = "model { a = person\n  b = person\n  a -> b }\n";
        for (int i = 0; i < n; ++i) {
            s += "view v" + std::to_string(i) + " {\n  include a b\n  layout fixed\n";
        }
        return s;
    };
    double small = parse_seconds(views(50)), large = parse_seconds(views(200));
    EXPECT_LT(large, 9 * small + 0.002) << small << " s for 50, " << large << " s for 200";
}

TEST(Cost, AScenarioGoesWithItsViewsInLinearTimeWithAnErrorInTheText)
{
    const auto text = [](int n) {
        std::string s
            = "model {\n  a = person\n  b = = person\n  hi = scenario {\n    a -> a \"x\"\n"
              "  }\n}\n";
        for (int i = 0; i < n; ++i) {
            s += "view v" + std::to_string(i) + " of hi {\n}\n";
        }
        return s;
    };
    const auto seconds = [&](int n) {
        const std::string source = text(n);
        return test::fastest_seconds(
            [&] { EXPECT_TRUE(update_source(source, op::RemoveScenario { "hi" })); });
    };
    const double small = seconds(100), large = seconds(400);
    EXPECT_LT(large, 9 * small + 0.01) << small << " s for 100, " << large << " s for 400";
}

// Against a control of the same size: unknown style keys cost about what known ones do, and
// references to a removed element about what references to a present one do, since each unknown
// word is looked up once. Checking each one again cost 16 times as much.
TEST(Cost, DrawIoStyleKeysAndRenamedReferencesAreCheckedOncePerWord)
{
    auto styled = [](const std::string& style) {
        std::string s = "model {\n";
        for (int i = 0; i < 400; ++i) {
            s += "  element" + std::to_string(i) + " = process \"E\" style \"" + style
                + "\" prop \"drawio.id\" \"d" + std::to_string(i) + "\"\n";
        }
        return s + "}\n";
    };
    double known
        = parse_seconds(styled("fill=#fff;stroke=#000;whiteSpace=wrap;bold=1;fontSize=12"));
    double unknown = parse_seconds(
        styled("fillColor=#fff;strokeColor=#000;whiteSpace=wrap;html=1;fontFamily=Helvetica"));
    EXPECT_LT(unknown, 4 * known + 0.002)
        << known << " s with known keys, " << unknown << " s with draw.io's";

    auto referring = [](const std::string& target) {
        std::string s = "model {\n";
        for (int i = 0; i < 400; ++i) {
            s += "  element" + std::to_string(i) + " = process\n";
        }
        for (int i = 0; i < 400; ++i) {
            s += "  element" + std::to_string(i) + " -> " + target + "\n";
        }
        return s + "}\n";
    };
    double present = parse_seconds(referring("element0"));
    double removed = parse_seconds(referring("elementX"));
    EXPECT_LT(removed, 4 * present + 0.002)
        << present << " s to a present element, " << removed << " s to a removed one";
}

// An element looks at the compartments it draws, not at all its kinds declare, and an export does
// not copy them: four times the compartments and four times the elements is four times the text,
// and going through one for each of the other would take sixteen times as long.
TEST(Cost, CompartmentsWithOptionsDrawAndExportInLinearTime)
{
    auto document = [](int n) {
        std::string s = "kind k = process {\n";
        for (int i = 0; i < 5 * n; ++i) {
            s += "  compartment c" + std::to_string(i) + " \"Title\"\n";
        }
        s += "}\nmodel {\n";
        for (int i = 0; i < n; ++i) {
            s += "  e" + std::to_string(i) + " = k c1 \"x\" c2 \"y\"\n";
        }
        return parse(s + "}\nview v {\n  include *\n  layout fixed\n}\n").model;
    };
    const Model small = document(200), large = document(800);
    auto grows = [&](const char* what, const auto& run) {
        const double less = test::fastest_seconds([&] { run(small); });
        const double more = test::fastest_seconds([&] { run(large); });
        EXPECT_LT(more, 9 * less + 0.01) << what << ": " << less << " s, then " << more << " s";
    };
    grows("svg", [](const Model& m) { EXPECT_FALSE(test::render_with_libraries(m, "v").empty()); });
    grows("draw.io", [](const Model& m) {
        EXPECT_FALSE(io::export_drawio(m, { io::DrawioPage { "v", { }, { } } }).empty());
    });
    grows("BPMN",
        [](const Model& m) { EXPECT_FALSE(io::export_bpmn(m, io::fixed_pages(m)).empty()); });
}

// Every item with a look has a style block of its own, so there are as many blocks as items:
// matching blocks to items must not visit every block for every item. Four times the items in
// fixed views (no layout engine) should take about four times as long to parse and draw.
TEST(Cost, OwnStyleBlocksParseAndDrawInLinearTime)
{
    auto document = [](int n) {
        std::string styles, model = "model {\n";
        for (int i = 0; i < n; ++i) {
            std::string id = "e" + std::to_string(i);
            styles += "style " + id + " { shape cylinder fill \"#fff\" }\n";
            model += "  " + id + " = container\n";
            if (i > 0) {
                styles += "style l" + id + " { dashed true }\n";
                model += "  l" + id + " = e" + std::to_string(i - 1) + " -> " + id + "\n";
            }
        }
        return styles + model + "}\nview v {\n  include *\n  layout fixed\n}\n";
    };
    auto seconds = [](const std::string& source) {
        double best = 1e9;
        for (int run = 0; run < 3; ++run) {
            auto start = std::chrono::steady_clock::now();
            auto r = parse(source);
            std::string svg = dd::test::render(r.model, "v");
            std::chrono::duration<double> took = std::chrono::steady_clock::now() - start;
            best = std::min(best, took.count());
            EXPECT_FALSE(svg.empty());
        }
        return best;
    };
    double small = seconds(document(150));
    double large = seconds(document(600));
    EXPECT_LT(large, 8 * small + 0.01) << small << " s for 150 items, " << large << " s for 600";
    // Parsing alone, larger: each declaration is applied after every block is in, so a scan of the
    // blocks per declaration would show here first.
    double parse_small = parse_seconds(document(400));
    double parse_large = parse_seconds(document(1600));
    EXPECT_LT(parse_large, 7 * parse_small + 0.002)
        << parse_small << " s to parse 400 items, " << parse_large << " s for 1600";
}

// An import writes a tag block for about every other item. Each item visits only the blocks of
// its own tags, in the view, the printer and the renderer: visiting every tag block for every
// item grew with items times looks.
TEST(Cost, ImportedLooksDrawAndPrintInLinearTime)
{
    auto document = [](int n) {
        std::string styles, model = "model {\n";
        for (int i = 0; i < n; ++i) {
            const std::string look = "look " + std::to_string(i / 2);
            if (i % 2 == 0) {
                styles += "style tag \"" + look + "\" { fill \"#dae8fc\" stroke \"#6c8ebf\" }\n";
            }
            model += "  e" + std::to_string(i) + " = process \"E\" tag \"" + look
                + "\" style \"fontSize=11\" prop \"drawio.id\" \"" + std::to_string(i) + "\"\n";
        }
        return styles + model + "}\nview v {\n  include *\n  layout fixed\n}\n";
    };
    auto seconds = [](const std::string& source) {
        auto r = parse(source);
        double best = 1e9;
        for (int run = 0; run < 3; ++run) {
            auto start = std::chrono::steady_clock::now();
            std::string svg = dd::test::render(r.model, "v");
            std::string text = print(r.model);
            std::chrono::duration<double> took = std::chrono::steady_clock::now() - start;
            best = std::min(best, took.count());
            EXPECT_FALSE(svg.empty());
            EXPECT_FALSE(text.empty());
        }
        return best;
    };
    // At 200 and 800 items the linear drawing hid an items-times-looks term; at these sizes it
    // shows (a ratio of about 12 for that, about 4 for linear).
    double small = seconds(document(400));
    double large = seconds(document(1600));
    EXPECT_LT(large, 8 * small + 0.01) << small << " s for 400 items, " << large << " s for 1600";
}

// A route by its ends is found, printed and checked by one lookup in an index of the lines:
// counting the lines for every route grew with routes times lines. The whole patch is timed, with
// its reading and printing, but not the first parse.
TEST(Cost, RoutesByTheirEndsPatchInLinearTime)
{
    auto document = [](int n) {
        std::string model = "model {\n", view = "view v {\n  include *\n  layout fixed\n";
        for (int i = 0; i < n; ++i) {
            model += "  e" + std::to_string(i) + " = container\n";
        }
        for (int i = 1; i < n; ++i) {
            std::string a = "e" + std::to_string(i - 1), b = "e" + std::to_string(i);
            model += "  " + a + " -> " + b + "\n  " + b + " -> " + a + "\n";
            view += "  route " + a + " -> " + b + " via 1, 1\n";
        }
        return model + "}\n" + view + "}\n";
    };
    auto seconds = [](const std::string& source) {
        auto r = parse(source);
        EXPECT_TRUE(r.diagnostics.empty());
        EXPECT_FALSE(print(r.model).empty());
        double best = 1e9;
        for (int run = 0; run < 3; ++run) {
            // Deleting a line checks the routes by their ends after it, every route looked at once.
            auto start = std::chrono::steady_clock::now();
            auto removed = update_source(source, op::RemoveRelationship { "e0->e1" }, &r);
            best = std::min(best,
                std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
            EXPECT_TRUE(removed.ok() && removed->minimal);
        }
        return best;
    };
    // Eight times the lines: measured at 11 to 12 times as much, and 26 to 31 times with a count of
    // the lines for every route put back. At half these sizes the two are too close (12 and 18).
    // A sanitizer build shows them as 8 and 17, so the optimized builds catch that count.
    double small = seconds(document(800)), large = seconds(document(6400));
    EXPECT_LT(large, 18 * small + 0.005) << small << " s for 800, " << large << " s for 6400";
}

// Lines on lines: a document with many of them parses, resolves and draws in time that grows
// with their number, and a draw.io file with many edges on edges imports so: naming each line by
// a rename of the whole map grew with edges times lines.
TEST(Cost, LinesOnLinesInLinearTime)
{
    auto document = [](int n) {
        std::string model = "model {\n";
        for (int i = 0; i < n; ++i) {
            const std::string k = std::to_string(i);
            model += "  a" + k + " = container\n  b" + k + " = container\n  l" + k + " = a" + k
                + " -> b" + k + "\n";
            model += "  c" + k + " = container on l" + k + "\n  n" + k + " = process\n  n" + k
                + " -> l" + k + "\n";
        }
        return model + "}\nview v {\n  include *\n}\n";
    };
    auto seconds = [](const std::string& source) {
        double best = 1e9;
        for (int run = 0; run < 3; ++run) {
            auto start = std::chrono::steady_clock::now();
            auto r = parse(source);
            EXPECT_TRUE(r.diagnostics.empty());
            auto view = test::ok(resolve_view(r.model, "v"));
            best = std::min(best,
                std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
            EXPECT_EQ(view.relationships.size(), r.model.relationships.size());
        }
        return best;
    };
    double small = seconds(document(100)), large = seconds(document(800));
    // Eight times the lines: linear is about 8 times, quadratic about 64; a loaded machine sits
    // between.
    EXPECT_LT(large, 24 * small + 0.01) << small << " s for 100, " << large << " s for 800";

    auto drawio = [](int n) {
        std::string xml
            = R"(<mxfile><diagram name="Main"><mxGraphModel><root><mxCell id="0"/><mxCell id="1" parent="0"/>)";
        for (int i = 0; i < n; ++i) {
            const std::string k = std::to_string(i);
            for (const char* v : { "a", "b", "n" }) {
                xml += "<mxCell id=\"" + std::string(v) + k + "\" value=\"" + v + k
                    + "\" vertex=\"1\" parent=\"1\"><mxGeometry width=\"40\" height=\"20\" "
                      "as=\"geometry\"/></mxCell>";
            }
            xml += "<mxCell id=\"e" + k + "\" edge=\"1\" parent=\"1\" source=\"a" + k
                + "\" target=\"b" + k + "\"><mxGeometry relative=\"1\" as=\"geometry\"/></mxCell>";
            xml += "<mxCell id=\"f" + k + "\" edge=\"1\" parent=\"1\" source=\"n" + k
                + "\" target=\"e" + k + "\"><mxGeometry relative=\"1\" as=\"geometry\"/></mxCell>";
        }
        return xml + "</root></mxGraphModel></diagram></mxfile>";
    };
    auto import_seconds = [](const std::string& xml) {
        double best = 1e9;
        for (int run = 0; run < 3; ++run) {
            auto start = std::chrono::steady_clock::now();
            auto r = io::import_drawio(xml);
            best = std::min(best,
                std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
            EXPECT_TRUE(r.report.dropped.empty());
        }
        return best;
    };
    double import_small = import_seconds(drawio(100)), import_large = import_seconds(drawio(800));
    EXPECT_LT(import_large, 24 * import_small + 0.01)
        << import_small << " s for 100, " << import_large << " s for 800";
}

// Removing what lines on lines hang from patches the text in steps, each a parse of it: a removal
// with a few things on its lines, alone or in a batch, costs time that grows with the text. (k
// things on one line cost k + 1 parses: planning them against one parse is a follow-up.)
TEST(Cost, RemovingWhatLinesOnLinesHangFromPatchesInLinearTime)
{
    auto document = [](int n) {
        std::string model = "// Kept.\nmodel {\n";
        for (int i = 0; i < n; ++i) {
            const std::string k = std::to_string(i);
            model += "  a" + k + " = container\n  b" + k + " = container\n  l" + k + " = a" + k
                + " -> b" + k + "\n";
            model += "  c" + k + " = container on l" + k + "\n  n" + k + " = process\n  n" + k
                + " -> l" + k + "\n";
        }
        return model + "}\n";
    };
    const Operation one = op::RemoveElement { "a0" };
    const Operation batch = op::Batch { { op::RemoveElement { "a1" }, op::RemoveElement { "a2" },
        op::RemoveElement { "a3" } } };
    auto seconds = [&](const std::string& source) {
        const ParseResult parsed = parse(source);
        double best = 1e9;
        for (int run = 0; run < 3; ++run) {
            auto start = std::chrono::steady_clock::now();
            for (const Operation* op : { &one, &batch }) {
                auto update = test::ok(update_source(source, *op, &parsed));
                EXPECT_TRUE(update.minimal);
            }
            best = std::min(best,
                std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
        }
        return best;
    };
    double small = seconds(document(40)), large = seconds(document(160));
    // Four times the lines: linear is about 4 times, quadratic about 16.
    EXPECT_LT(large, 10 * small + 0.01) << small << " s for 40, " << large << " s for 160";
}

// Deleting K decorations of a view at once plans them against one parse, not K: twenty cost about
// what one does (K parses would be about 18 times).
TEST(Cost, RemovingSeveralDecorationsPlansThemAgainstOneParse)
{
    std::string source = "model {\n";
    for (int i = 0; i < 400; ++i) {
        source += "  e" + std::to_string(i) + " = process\n";
    }
    source += "}\n\nview v {\n  include *\n";
    for (int i = 0; i < 20; ++i) {
        source += "  note \"N" + std::to_string(i) + "\" below e" + std::to_string(i) + "\n";
    }
    source += "}\n";
    op::Batch all;
    for (std::size_t i = 20; i-- > 0;) {
        all.operations.emplace_back(op::RemoveDecoration { "v", i });
    }
    const Operation one = op::Batch { { op::RemoveDecoration { "v", 19 } } };
    const Operation every = all;
    const ParseResult parsed = parse(source);
    auto seconds = [&](const Operation& op) {
        double best = 1e9;
        for (int run = 0; run < 3; ++run) {
            auto start = std::chrono::steady_clock::now();
            EXPECT_TRUE(test::ok(update_source(source, op, &parsed)).minimal);
            best = std::min(best,
                std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
        }
        return best;
    };
    const double single = seconds(one), twenty = seconds(every);
    EXPECT_LT(twenty, 4 * single + 0.01) << single << " s for 1, " << twenty << " s for 20";
}

// So does deleting K elements that others name (`in`), which rewrites the lines of those.
TEST(Cost, RemovingSeveralElementsPlansThemAgainstOneParse)
{
    std::string source = "model {\n";
    for (int i = 0; i < 200; ++i) {
        const std::string n = std::to_string(i);
        source += "  e" + n + " = container\n  g" + n + " = process in e" + n + "\n";
    }
    source += "}\n\nview v {\n  include *\n}\n";
    op::Batch all;
    for (int i = 0; i < 20; ++i) {
        all.operations.emplace_back(op::RemoveElement { "e" + std::to_string(i) });
    }
    const Operation one = op::RemoveElement { "e0" };
    const Operation every = all;
    const ParseResult parsed = parse(source);
    auto seconds = [&](const Operation& op) {
        double best = 1e9;
        for (int run = 0; run < 3; ++run) {
            auto start = std::chrono::steady_clock::now();
            EXPECT_TRUE(test::ok(update_source(source, op, &parsed)).minimal);
            best = std::min(best,
                std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
        }
        return best;
    };
    const double single = seconds(one), twenty = seconds(every);
    EXPECT_LT(twenty, 4 * single + 0.01) << single << " s for 1, " << twenty << " s for 20";
}

} // namespace consistency_test
