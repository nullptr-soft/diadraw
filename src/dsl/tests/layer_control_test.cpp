// Layer control in a view: `align a b c` with no axis lines its elements up across the flow (one
// layer in a layered view), and `pin a b first` or `pin a b last` puts them in the first or the
// last layer. They lower, print back, keep their names when rewritten, and say when they do
// nothing.

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/model/json.hpp"
#include "diadraw/model/views.hpp"
#include "helpers.hpp"

namespace layer_control_test {

using namespace dd;
using namespace dd::dsl;
using Ids = std::vector<std::string>;
using test::summary;

namespace {

    const char* const kFlow = R"(model {
  begin = process "Begin"
  check = process "Check"
  done = process "Done"
  failed = process "Failed"
  first = process "First"
  last = process "Last"
  begin -> check
  check -> done
  check -> failed
}
)";

} // namespace

TEST(LayerControl, AnAlignWithoutAnAxisIsAcrossTheFlow)
{
    auto r = parse(std::string(kFlow) + R"(
view v {
  align done failed
  align begin check horizontally
  align begin done vertically
}
)");
    EXPECT_TRUE(summary(r).empty()) << testing::PrintToString(summary(r));
    const View* v = r.model.views.find("v");
    ASSERT_TRUE(v);
    ASSERT_EQ(v->hints.size(), 3u);
    EXPECT_EQ(v->hints[0], (LayoutHint { AlignHint { { "done", "failed" }, Axis::Across } }));
    EXPECT_EQ(v->hints[1], (LayoutHint { AlignHint { { "begin", "check" }, Axis::Horizontal } }));
    EXPECT_EQ(v->hints[2], (LayoutHint { AlignHint { { "begin", "done" }, Axis::Vertical } }));
    // Printed as written: no axis where none was written.
    EXPECT_EQ(Printer(r.model).hint(v->hints[0]), "align done failed");
    EXPECT_EQ(Printer(r.model).hint(v->hints[1]), "align begin check horizontally");
    auto again = parse(print(r.model));
    ASSERT_TRUE(again.model.views.find("v"));
    EXPECT_EQ(again.model.views.find("v")->hints, v->hints);
    EXPECT_EQ(test::ok(hint_from_json(to_json(v->hints[0]))), v->hints[0]);
}

TEST(LayerControl, PinFirstAndLastTakeSeveralElements)
{
    auto r = parse(std::string(kFlow) + R"(
view v {
  pin begin first
  pin done failed last
}
)");
    EXPECT_TRUE(summary(r).empty()) << testing::PrintToString(summary(r));
    const View* v = r.model.views.find("v");
    ASSERT_TRUE(v);
    ASSERT_EQ(v->hints.size(), 2u);
    EXPECT_EQ(v->hints[0], (LayoutHint { PinEndHint { { "begin" }, FlowEnd::First } }));
    EXPECT_EQ(v->hints[1], (LayoutHint { PinEndHint { { "done", "failed" }, FlowEnd::Last } }));
    EXPECT_EQ(Printer(r.model).hint(v->hints[0]), "pin begin first");
    EXPECT_EQ(Printer(r.model).hint(v->hints[1]), "pin done failed last");
    auto again = parse(print(r.model));
    ASSERT_TRUE(again.model.views.find("v"));
    EXPECT_EQ(again.model.views.find("v")->hints, v->hints);
    for (const auto& h : v->hints) {
        EXPECT_EQ(test::ok(hint_from_json(to_json(h))), h);
    }
}

TEST(LayerControl, FirstAndLastAreNamesUnlessTheyEndThePinsLine)
{
    auto r = parse(std::string(kFlow) + R"(
view v {
  pin first last
  pin last done first
  pin first below last
  pin begin first }
)");
    EXPECT_TRUE(summary(r).empty()) << testing::PrintToString(summary(r));
    const View* v = r.model.views.find("v");
    ASSERT_TRUE(v);
    ASSERT_EQ(v->hints.size(), 4u);
    EXPECT_EQ(v->hints[0], (LayoutHint { PinEndHint { { "first" }, FlowEnd::Last } }));
    EXPECT_EQ(v->hints[1], (LayoutHint { PinEndHint { { "last", "done" }, FlowEnd::First } }));
    EXPECT_EQ(v->hints[2], (LayoutHint { PinHint { "first", Placement::Below, "last" } }));
    EXPECT_EQ(v->hints[3], (LayoutHint { PinEndHint { { "begin" }, FlowEnd::First } }));
}

TEST(LayerControl, SaysWhatItCannotDo)
{
    auto r = parse(std::string(kFlow) + R"(
view v {
  pin begin first
  pin check begin last
  pin done done first
  pin begin first
}

view short {
  pin done
}

view listed {
  pin done failed below check
}

view round {
  layout force
  pin begin first
}
)");
    EXPECT_EQ(summary(r),
        (Ids {
            "15:3 warning The view already pins \"begin\" first; this `last` wins",
            "16:3 warning \"done\" is named twice; remove one",
            "17:3 warning The view already pins \"begin\" last; this `first` wins",
            "22:1 error Expected below, above, left of, right of, at, first or last after the "
            "element, found \"}\"",
            "25:19 error Expected first or last after the elements, found \"below\"",
            "30:3 warning Only the layered layout has layers; this view's `force` does not put "
            "elements first",
        }));
}

TEST(LayerControl, ARewrittenPinKeepsItsNamesAsWritten)
{
    const std::string src = R"(model {
  shop = system "Shop" {
    web = container
    api = container
    db = database
  }
}
view v of shop {
  pin web api last  // the bottom
}
)";
    ParseResult parsed = parse(src);
    // A drag took `web` out: the line keeps `api` as written, its end word and its comment.
    auto r = test::ok(update_source(
        src, op::ReplaceHint { "v", 0, PinEndHint { { "shop.api" }, FlowEnd::Last } }, &parsed));
    EXPECT_TRUE(test::contains(r.source, "  pin api last  // the bottom\n")) << r.source;
    // Another end, or a name it did not have: printed afresh.
    auto other = test::ok(update_source(
        src, op::ReplaceHint { "v", 0, PinEndHint { { "shop.api" }, FlowEnd::First } }, &parsed));
    EXPECT_TRUE(test::contains(other.source, "  pin shop.api first")) << other.source;
}

namespace {

    const char* const kTagged = R"(model {
  api = container "API"
  users = database "Users" tag "store"
  shop = system "Shop" {
    orders = database "Orders" tag "store"
    web = container "Web" tag "store"
  }
  audit = queue "Audit" tag "log book"
  api -> users
  api -> audit
}
)";

    dsl::ParseResult tagged(const std::string& lines)
    {
        return parse(std::string(kTagged)
            + "\nview v {\n  include api users shop shop.orders "
              "shop.web audit\n"
            + lines + "}\n");
    }

    /// What the view with `lines` says is wrong, without where.
    Ids said(const std::string& lines)
    {
        Ids out;
        for (const auto& d : tagged(lines).diagnostics) {
            out.push_back(d.message);
        }
        return out;
    }

    LayoutHint drawn(const dsl::ParseResult& r, std::size_t i)
    {
        return test::ok(resolve_view(r.model, "v")).view.hints.at(i);
    }

} // namespace

TEST(LayerControl, AlignAndPinTakeTagsAndKindsWithATag)
{
    auto r = tagged("  align tag \"store\"\n"
                    "  align api database tag \"store\" vertically\n"
                    "  pin tag \"log book\" api last\n");
    EXPECT_TRUE(summary(r).empty()) << testing::PrintToString(summary(r));
    const auto& hints = r.model.views.find("v")->hints;
    ASSERT_EQ(hints.size(), 3u);
    // The model keeps the selectors, and they print as they are written.
    EXPECT_EQ(hints[0], (LayoutHint { AlignHint { { "tag:store" }, Axis::Across } }));
    EXPECT_EQ(hints[1],
        (LayoutHint { AlignHint { { "api", "kind:database tag:store" }, Axis::Vertical } }));
    EXPECT_EQ(hints[2], (LayoutHint { PinEndHint { { "tag:log book", "api" }, FlowEnd::Last } }));
    EXPECT_EQ(Printer(r.model).hint(hints[1]), "align api database tag \"store\" vertically");
    EXPECT_EQ(Printer(r.model).hint(hints[2]), "pin tag \"log book\" api last");
    EXPECT_EQ(parse(print(r.model)).model.views.find("v")->hints, hints);
    EXPECT_EQ(test::ok(hint_from_json(to_json(hints[2]))), hints[2]);
    // The layout gets the elements they pick, in the model's order.
    EXPECT_EQ(drawn(r, 0),
        (LayoutHint { AlignHint { { "users", "shop.orders", "shop.web" }, Axis::Across } }));
    EXPECT_EQ(drawn(r, 1),
        (LayoutHint { AlignHint { { "api", "users", "shop.orders" }, Axis::Vertical } }));
    EXPECT_EQ(drawn(r, 2), (LayoutHint { PinEndHint { { "audit", "api" }, FlowEnd::Last } }));
}

TEST(LayerControl, AnAlignsSelectorPicksNothingInsideOrAroundTheRest)
{
    // `shop` holds the other two: none of them can be on one line with it.
    auto r = tagged("  align tag \"store\" users shop\n  align system tag \"none\"\n");
    EXPECT_EQ(drawn(r, 0), (LayoutHint { AlignHint { { "users", "shop" }, Axis::Across } }));
    // What picks too little is no hint of the layout's.
    EXPECT_EQ(test::ok(resolve_view(r.model, "v")).view.hints.size(), 1u);
}

TEST(LayerControl, SaysWhichSelectorsPickNothing)
{
    EXPECT_EQ(said("  pin tag \"nope\" last\n"),
        (Ids { "View \"v\" draws no element with the tag \"nope\", so this places nothing "
               "by it" }));
    EXPECT_EQ(said("  align tag \"log book\"\n"),
        (Ids { "This picks only \"audit\" to line up; an `align` takes two elements or "
               "more" }));
    // Once for a kind nothing has.
    EXPECT_EQ(said("  align api users nokind tag \"store\"\n").size(), 1u);
    // An element's name before `tag` reads as a kind; the message says what to write.
    const auto named = said("  pin api tag \"store\" last\n");
    ASSERT_EQ(named.size(), 1u);
    EXPECT_NE(named[0].find("write `tag \"store\"` before the names"), std::string::npos)
        << named[0];
}

TEST(LayerControl, SaysWhichSelectorsAddNothingToTheirLine)
{
    EXPECT_EQ(said("  align container tag \"store\" shop api\n"),
        (Ids { "`container tag \"store\"` adds nothing to this line: what it picks is inside or "
               "around the line's other elements" }));
    // One that adds something, though not all it picks, is fine.
    EXPECT_TRUE(said("  align tag \"store\" shop\n").empty());
    const Ids twice { "`tag \"store\"` is written twice; remove one" };
    EXPECT_EQ(said("  align tag \"store\" tag \"store\"\n"), twice);
    EXPECT_EQ(said("  pin tag \"store\" tag \"store\" last\n"), twice);
    EXPECT_TRUE(said("  pin tag \"store\" users last\n").empty());
    // One kind of what the tag picks anyway.
    EXPECT_EQ(said("  pin database tag \"store\" tag \"store\" last\n"),
        (Ids { "`tag \"store\"` picks all that `database tag \"store\"` does; remove one" }));
}

TEST(LayerControl, AKindAloneShowsTheTagItTakes)
{
    for (const char* line : { "  align database api\n", "  pin api database last\n" }) {
        EXPECT_EQ(said(line),
            (Ids { "\"database\" is a kind, not an element; here a kind takes a tag: `database tag "
                   "\"…\"`" }))
            << line;
    }
}

TEST(LayerControl, AnOperationWritesOnlySelectorsThatReadBack)
{
    const std::string source = std::string(kTagged) + "\nview v {\n  include *\n}\n";
    auto refused = [&](const std::string& selector) {
        return !update_source(
            source, op::AddHint { "v", PinEndHint { { selector }, FlowEnd::Last }, std::nullopt });
    };
    EXPECT_FALSE(refused("tag:store"));
    EXPECT_FALSE(refused("kind:database tag:store"));
    EXPECT_TRUE(refused("kind:database"));
    EXPECT_TRUE(refused("kind:a+b tag:store"));
}

namespace {

    /// A model of `elements` processes with one tag, and a view that says `line` `lines` times.
    std::string many(std::size_t elements, std::size_t lines, const std::string& line)
    {
        std::string out = "model {\n";
        for (std::size_t i = 0; i < elements; ++i) {
            out += "  e" + std::to_string(i) + " = process tag \"x\"\n";
        }
        out += "}\nview v {\n  include *\n";
        for (std::size_t i = 0; i < lines; ++i) {
            out += line;
        }
        return out + "}\n";
    }

} // namespace

TEST(LayerControl, TheTagsOfAViewPickSoManyElementsAndNoMore)
{
    constexpr std::size_t kElements = 1000;
    constexpr std::size_t kLines = HintNames::kLimit / kElements;
    const auto full = parse(many(kElements, kLines, "  align tag \"x\"\n"));
    EXPECT_TRUE(full.diagnostics.empty());
    EXPECT_EQ(test::ok(resolve_view(full.model, "v")).view.hints.size(), kLines);
    // One more line places nothing, and says so; the text keeps it.
    const auto past = parse(many(kElements, kLines + 1, "  align tag \"x\"\n"));
    ASSERT_EQ(past.diagnostics.size(), 1u);
    EXPECT_NE(past.diagnostics[0].message.find("pick more than 100000 elements in all"),
        std::string::npos);
    EXPECT_EQ(test::ok(resolve_view(past.model, "v")).view.hints.size(), kLines);
    EXPECT_EQ(past.model.views.find("v")->hints.size(), kLines + 1);
}

namespace {

    /// How long it takes to read `source` and lay its view's hints out, the best of three.
    double seconds_to_read(const std::string& source, bool draw = false)
    {
        double best = 1e9;
        for (int run = 0; run < 3; ++run) {
            const auto start = std::chrono::steady_clock::now();
            const auto parsed = parse(source);
            const auto view = test::ok(resolve_view(parsed.model, "v"));
            if (draw) {
                test::ok(layout(view, create_measure()));
            }
            best = std::min(best,
                std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
        }
        return best;
    }

} // namespace

// Each selector is worked out once for a view, not once for each line that says it.
TEST(Cost, LinesThatPickByTagAreReadInLinearTime)
{
    for (const char* line : { "  pin tag \"few\" last\n", "  align tag \"few\" e1\n" }) {
        // Few of many elements have the tag, so that looking for them is what would cost.
        auto seconds = [&](std::size_t lines) {
            std::string source = many(1500, lines, line);
            source.insert(source.find("  e1 "), "  f = process tag \"few\"\n");
            return seconds_to_read(source);
        };
        const double none = seconds(0), all = seconds(400);
        EXPECT_LT(all, 3 * none + 0.1) << line << none << " s for none, " << all << " s for 400";
    }
}

// Looking for what kinds with a tag pick is limited too, also when they pick nothing.
TEST(LayerControl, KindsThatPickNothingAreLookedForOnlySoMuch)
{
    constexpr std::size_t kElements = 2000;
    constexpr std::size_t kLines = HintNames::kWork / kElements;
    for (const std::size_t past : { 0, 1 }) {
        std::string source = many(kElements, 0, "");
        source.erase(source.size() - 2);
        for (std::size_t i = 0; i < kLines + past; ++i) {
            source += "  align k" + std::to_string(i) + " tag \"x\" e0 e1\n";
        }
        const auto r = parse(source + "  align e0 e1\n}\n");
        EXPECT_EQ(std::ranges::count_if(r.diagnostics,
                      [](const Diagnostic& d) {
                          return d.message.find("take too long to look for") != std::string::npos;
                      }),
            static_cast<std::ptrdiff_t>(past));
        // Those within the limit line `e0` and `e1` up, as does the line without a tag.
        EXPECT_EQ(test::ok(resolve_view(r.model, "v")).view.hints.size(), kLines + 1);
    }
}

// Lines of the same elements another way are not looked through for each unmet one.
TEST(Cost, UnmetLinesAreReportedAsWrittenInLinearTime)
{
    auto seconds = [](int lines) {
        std::string source = "model {\n  a = process tag \"x\"\n  b = process tag \"x\"\n"
                             "  a -> b\n}\nview v {\n  include *\n";
        for (const char* axis : { "vertically", "horizontally" }) {
            for (int i = 0; i < lines; ++i) {
                source += std::string("  align tag \"x\" ") + axis + "\n";
            }
        }
        return seconds_to_read(source + "}\n", true);
    };
    const double small = seconds(500), large = seconds(2000);
    EXPECT_LT(large, 9 * small + 0.05) << small << " s for 500, " << large << " s for 2000";
}

TEST(LayerControl, SaysWhichOfTwoPinsWinsWhenASelectorPicksTheElement)
{
    EXPECT_EQ(said("  pin tag \"store\" last\n  pin users first\n"),
        (Ids { "The view already pins \"users\" last; this `first` wins" }));
    EXPECT_EQ(said("  pin users first\n  pin tag \"store\" last\n"),
        (Ids { "The view already pins \"users\" first; this `last` wins" }));
    EXPECT_EQ(said("  pin tag \"store\" first\n  pin tag \"store\" last\n"),
        (Ids { "The view already pins \"users\" and 2 more first or last; this `last` "
               "wins" }));
}

TEST(LayerControl, OnlyAnEndOfTheFlowTakesSelectors)
{
    for (const char* line : { "  pin tag \"store\" below api\n", "  pin tag \"store\" at 1, 2\n",
             "  pin tag \"store\"\n", "  order tag \"store\"\n", "  align tag\n" }) {
        const auto r = tagged(line);
        EXPECT_TRUE(std::ranges::any_of(r.diagnostics, [](const Diagnostic& d) {
            return d.severity == Severity::Error;
        })) << line;
    }
}

} // namespace layer_control_test
