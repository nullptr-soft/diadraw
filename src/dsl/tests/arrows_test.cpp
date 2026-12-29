// Arrows between decorations (`memo -> db`): parse, print, JSON, layout, render, edits and
// completion.

#include <gtest/gtest.h>

#include <algorithm>

#include "diadraw/base/json.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/lsp/features.hpp"
#include "diadraw/model/json.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace arrows_test {

using namespace dd;
using namespace dd::dsl;

namespace {

    const char* const kSource = R"(model {
  shop = system "Shop" {
    web = container "Web app"
    api = container "API"
    db  = database "Orders DB"
  }
  shop.web -> shop.api "calls"
  shop.api -> shop.db "writes"
}

view checkout of shop {
  include *
  memo -> api
  note memo "Eventually consistent" below db
  text title "Checkout"
  title -> memo { dashed false startArrow classic stroke "#dc2626" }
  plain = title -> web { endArrow none }
}
)";

    std::vector<std::string> messages(const ParseResult& r)
    {
        std::vector<std::string> out;
        for (const auto& d : r.diagnostics) {
            out.push_back(d.message);
        }
        return out;
    }

    const View& checkout(const ParseResult& r) { return *r.model.views.find("checkout"); }

    bool has(const std::string& s, std::string_view part)
    {
        return s.find(part) != std::string::npos;
    }

    /// The source with `lines` in place of the view's arrows and decorations.
    std::string with_view(const std::string& lines)
    {
        std::string src = kSource;
        const auto from = src.find("  memo -> api");
        return src.substr(0, from) + lines + "}\n";
    }

    std::vector<std::string> problems(const std::string& lines)
    {
        return messages(parse(with_view(lines)));
    }

    bool mentions(const std::vector<std::string>& all, std::string_view part)
    {
        return std::any_of(
            all.begin(), all.end(), [&](const std::string& m) { return has(m, part); });
    }

} // namespace

TEST(Arrows, LowerIntoTheViewInTheirPlace)
{
    auto r = parse(kSource);
    ASSERT_TRUE(r.diagnostics.empty()) << ::testing::PrintToString(messages(r));
    const auto& ds = checkout(r).decorations;
    ASSERT_EQ(ds.size(), 5u);
    // Its ends may name a decoration written below it.
    EXPECT_EQ(ds[0].kind, DecorationKind::Arrow);
    EXPECT_EQ(ds[0].from, (DecorationEnd { "memo", true }));
    EXPECT_EQ(ds[0].to, (DecorationEnd { "shop.api", false }));
    EXPECT_EQ(ds[3].from, (DecorationEnd { "title", true }));
    EXPECT_EQ(ds[3].to, (DecorationEnd { "memo", true }));
    ASSERT_TRUE(ds[3].style && ds[3].style->find("dashed"));
    EXPECT_EQ(*ds[3].style->find("dashed"), "0");
    EXPECT_EQ(ds[4].name, std::string("plain"));
    EXPECT_EQ(r.source_map.views.at("checkout").decorations.size(), 5u);
}

TEST(Arrows, PrintParseRoundTrip)
{
    auto r = parse(kSource);
    const auto& ds = checkout(r).decorations;
    EXPECT_EQ(print_decoration(ds[0]), "memo -> shop.api");
    EXPECT_EQ(print_decoration(ds[3]),
        "title -> memo { dashed false startArrow classic stroke \"#dc2626\" }");
    EXPECT_EQ(print_decoration(ds[4]), "plain = title -> shop.web { endArrow none }");
    auto again = parse(print(r.model));
    EXPECT_TRUE(again.diagnostics.empty()) << ::testing::PrintToString(messages(again));
    EXPECT_EQ(checkout(again).decorations, ds);
}

TEST(Arrows, KeepTheDecorationsTheyEndAt)
{
    // A decoration an arrow ends at keeps its name and stays, so the text still reads back.
    auto m = parse(kSource).model;
    EXPECT_EQ(test::apply_error(m, op::RemoveDecoration { "checkout", 1 }),
        "An arrow ends at \"memo\": remove the arrow first");
    Decoration renamed = checkout(parse(kSource)).decorations[1];
    renamed.name = "other";
    EXPECT_EQ(test::apply_error(m, op::ReplaceDecoration { "checkout", 1, renamed }),
        "An arrow ends at \"memo\": remove the arrow first");
    // Its text may change.
    Decoration retexted = checkout(parse(kSource)).decorations[1];
    retexted.text = "Eventually";
    test::apply_ok(m, op::ReplaceDecoration { "checkout", 1, retexted });
}

TEST(Arrows, SurviveJson)
{
    auto r = parse(kSource);
    auto back = test::ok(model_from_json(to_json(r.model)));
    EXPECT_EQ(checkout(r).decorations, back.views.find("checkout")->decorations);
}

TEST(Arrows, ReportWhatCannotBeDrawn)
{
    auto base = std::string("  note memo \"M\"\n  text title \"T\"\n");
    EXPECT_TRUE(mentions(problems(base + "  web -> api\n"),
        "between two elements, write the relationship in the model, as shop.web -> shop.api"));
    EXPECT_TRUE(
        mentions(problems(base + "  a1 = memo -> api\n  a1 -> title\n"), "\"a1\" is an arrow"));
    EXPECT_TRUE(mentions(problems(base + "  memo -> nope\n"),
        "\"nope\" names no note, text, box or legend of this view, and no element"));
    EXPECT_TRUE(
        mentions(problems(base + "  memo ->> api\n"), "An arrow is written ->: its look sets"));
    EXPECT_TRUE(mentions(
        problems(base + "  memo -[uses]-> api\n"), "An arrow is written ->: its look sets"));
    // One way to put a head at the start: the look.
    EXPECT_TRUE(mentions(problems(base + "  memo <-> api\n"),
        "for a head at its start too, write { startArrow classic }"));
    EXPECT_TRUE(mentions(problems(base + "  memo -> memo\n"), "two different things"));
    EXPECT_TRUE(
        mentions(problems(base + "  memo = memo -> api\n"), "Duplicate decoration \"memo\""));
    EXPECT_TRUE(mentions(problems(base + "  memo ->\n"), "as memo -> db"));
    EXPECT_TRUE(mentions(
        problems(base + "  memo -> api { fill \"#fff\" }\n"), "An arrow does not draw \"fill\""));
    // The arrow that cannot be drawn is left out, and the others keep their places.
    auto r = parse(with_view(base + "  web -> api\n  memo -> api\n"));
    ASSERT_EQ(checkout(r).decorations.size(), 3u);
    EXPECT_EQ(checkout(r).decorations[2].from, (DecorationEnd { "memo", true }));
    EXPECT_EQ(r.source_map.views.at("checkout").decorations.size(), 3u);
}

TEST(Arrows, AnArrowsNameHidesNoElement)
{
    // An arrow is never an end, so its name is passed over for the element's.
    auto r = parse(with_view("  note memo \"M\"\n  web = memo -> api\n  memo -> web\n"));
    const auto& ds = checkout(r).decorations;
    ASSERT_EQ(ds.size(), 3u);
    EXPECT_EQ(ds[2].to, (DecorationEnd { "shop.web", false }));
    // A line is no end either.
    auto lines = parse(R"(model {
  a = container "A"
  b = container "B"
  calls = a -> b
}
view main {
  include *
  note n "N"
  n -> calls
}
)");
    EXPECT_TRUE(mentions(messages(lines), "\"calls\" is a line"))
        << ::testing::PrintToString(messages(lines));
}

TEST(Arrows, WarnAboutAnArrowSaidTwice)
{
    EXPECT_TRUE(mentions(problems("  note memo \"M\"\n  memo -> api\n  memo -> api\n"),
        "The same arrow is written above"));
    // A note placed beside an element draws its line to it already.
    EXPECT_TRUE(mentions(problems("  note memo \"M\" below api\n  memo -> api\n"),
        "Note \"memo\" is placed beside \"shop.api\", which draws its line to it already"));
    EXPECT_FALSE(mentions(
        problems("  note memo \"M\" below api\n  memo -> web\n"), "draws its line to it already"));
    // The other way round: the first one's look says it once.
    EXPECT_TRUE(mentions(problems("  note memo \"M\"\n  memo -> api\n  api -> memo\n"),
        "give that one { startArrow classic }"));
    // A box around the element leaves the arrow no room.
    EXPECT_TRUE(mentions(problems("  box b around api\n  b -> api\n"),
        "Box \"b\" is drawn around \"shop.api\", so an arrow between them has no room"));
}

TEST(Arrows, WarnAboutAnElementTheViewDoesNotDraw)
{
    auto all = problems("  exclude db\n  note memo \"M\"\n  memo -> db\n");
    EXPECT_TRUE(mentions(all, "The view does not draw \"shop.db\", so this arrow draws nothing"))
        << ::testing::PrintToString(all);
}

TEST(Arrows, ANameThatIsAnElementsIdWarns)
{
    auto all = problems("  note memo \"M\"\n  api = memo -> web\n");
    EXPECT_TRUE(mentions(all,
        "\"api\" names this arrow and is also an element's id: give the "
        "arrow another name"))
        << ::testing::PrintToString(all);
}

// `arrow` is no keyword: an element may have that name, and an arrow may end at it.
TEST(Arrows, AreWrittenWithoutAKeyword)
{
    auto r = parse(R"(model {
  arrow = container "Arrow"
  b = container "B"
  arrow -> b
}
view main {
  include arrow b
  note n "N"
  n -> arrow
}
)");
    EXPECT_TRUE(r.diagnostics.empty()) << ::testing::PrintToString(messages(r));
    const auto& ds = r.model.views.find("main")->decorations;
    ASSERT_EQ(ds.size(), 2u);
    EXPECT_EQ(ds[1].to, (DecorationEnd { "arrow", false }));
}

TEST(Arrows, AreLaidOutBetweenTheOutlinesOfTheirEnds)
{
    auto r = parse(kSource);
    auto resolved = test::ok(resolve_view(r.model, "checkout"));
    auto g = test::ok(layout(resolved, create_measure()));
    ASSERT_EQ(g.decorations.size(), 5u);
    const auto& memo = g.decorations[1];
    const auto& arrow = g.decorations[0];
    ASSERT_EQ(arrow.index, 0u);
    ASSERT_EQ(arrow.connector.size(), 2u);
    const Box api = *g.nodes.find("shop.api");
    // It starts on the note's outline and ends on the API's.
    EXPECT_NEAR(memo.box.boundary_point(api.center()).x, arrow.connector[0].x, 1e-9);
    EXPECT_NEAR(memo.box.boundary_point(api.center()).y, arrow.connector[0].y, 1e-9);
    EXPECT_NEAR(api.boundary_point(memo.box.center()).x, arrow.connector[1].x, 1e-9);
    EXPECT_NEAR(api.boundary_point(memo.box.center()).y, arrow.connector[1].y, 1e-9);
    // The elements stay where the layout put them without arrows.
    auto bare = parse(with_view("  note memo \"Eventually consistent\" below db\n"
                                "  text title \"Checkout\"\n"));
    auto plain = test::ok(layout(test::ok(resolve_view(bare.model, "checkout")), create_measure()));
    EXPECT_EQ(*plain.nodes.find("shop.api"), api);
}

TEST(Arrows, Render)
{
    auto r = parse(kSource);
    auto resolved = test::ok(resolve_view(r.model, "checkout"));
    auto g = test::ok(layout(resolved, create_measure()));
    std::string svg = render_svg(resolved, g);
    EXPECT_TRUE(has(svg, "class=\"dd-decoration dd-arrow\" data-decoration=\"0\""));
    EXPECT_TRUE(has(svg, "data-decoration=\"4\" data-name=\"plain\""));
    // Dashed with a head at its end, unless its look says otherwise.
    EXPECT_TRUE(has(svg, "stroke-dasharray=\"4 3\" marker-end=\"url(#dd-m-classic-f-"));
    EXPECT_TRUE(has(svg,
        "stroke=\"#dc2626\" stroke-width=\"1\" marker-start=\"url(#dd-m-classic-f-dc2626-s)\" "
        "marker-end=\"url(#dd-m-classic-f-dc2626)\""));
    const auto plain = svg.find("data-name=\"plain\"");
    ASSERT_NE(plain, std::string::npos);
    EXPECT_FALSE(has(svg.substr(plain, svg.find("</g>", plain) - plain), "marker-"));
}

TEST(Arrows, GoWithWhatTheyEndAt)
{
    // Removing db takes the note below it, and with them the arrows from the note.
    auto r = test::ok(update_source(kSource, op::RemoveElement { "shop.db" }));
    EXPECT_FALSE(has(r.source, "memo -> api"));
    EXPECT_FALSE(has(r.source, "title -> memo"));
    EXPECT_TRUE(has(r.source, "plain = title -> web { endArrow none }"));
    auto again = parse(r.source);
    EXPECT_TRUE(again.diagnostics.empty()) << ::testing::PrintToString(messages(again));
    // Removing web takes the arrow to it. The model operation agrees with the text patch.
    auto w = test::ok(update_source(kSource, op::RemoveElement { "shop.web" }));
    EXPECT_FALSE(has(w.source, "plain = ")) << w.source;
    EXPECT_TRUE(has(w.source, "memo -> api")) << w.source;
    auto model = test::apply_ok(parse(kSource).model, op::RemoveElement { "shop.db" }).model;
    EXPECT_EQ(model.views.find("checkout")->decorations.size(), 2u);
    EXPECT_EQ(checkout(parse(r.source)).decorations, model.views.find("checkout")->decorations);
}

TEST(Arrows, FollowARenamedElement)
{
    auto r = test::ok(update_source(
        kSource, op::ChangeElementId { "shop.api", "shop.backend", { }, { }, std::nullopt }));
    EXPECT_TRUE(has(r.source, "memo -> backend")) << r.source;
    auto again = parse(r.source);
    EXPECT_TRUE(again.diagnostics.empty()) << ::testing::PrintToString(messages(again));
}

TEST(Arrows, Complete)
{
    std::string text = kSource;
    auto at = [&](const std::string& insert) {
        std::string src = text;
        auto pos = src.rfind("}\n");
        src.insert(pos, insert);
        auto parsed = parse(src);
        std::vector<std::string> labels;
        for (const auto& c : lsp::completions(src, pos + insert.size(), parsed)) {
            labels.push_back(c.label);
        }
        return labels;
    };
    auto contains = [](const std::vector<std::string>& v, std::string_view s) {
        return std::find(v.begin(), v.end(), s) != v.end();
    };
    // A statement may start an arrow at a named decoration, not at another arrow.
    auto start = at("  ");
    EXPECT_FALSE(contains(start, "arrow"));
    EXPECT_TRUE(contains(start, "memo"));
    EXPECT_TRUE(contains(start, "title"));
    EXPECT_FALSE(contains(start, "plain"));
    auto targets = at("  memo -> ");
    EXPECT_TRUE(contains(targets, "title"));
    EXPECT_TRUE(contains(targets, "db"));
    auto keys = at("  memo -> db { ");
    EXPECT_TRUE(contains(keys, "endArrow"));
    EXPECT_FALSE(contains(keys, "fill"));
}

// An end may be read from the top level, as a relationship's may: `.db` when a nested `db` hides
// it. The printer writes it so, so that the text names the element the edit meant.
TEST(Arrows, AnEndMayBeReadFromTheTopLevel)
{
    const std::string src = R"(model {
  db = database "Top"
  shop = system {
    db = database "Inner"
  }
}
view v of shop {
  include * .db
  note memo "M"
  text t "T"
  note other "O"
  memo -> .db
  .db -> t { endArrow none }
}
)";
    auto r = parse(src);
    EXPECT_TRUE(r.diagnostics.empty()) << ::testing::PrintToString(messages(r));
    const auto& ds = r.model.views.find("v")->decorations;
    ASSERT_EQ(ds.size(), 5u);
    EXPECT_EQ(ds[3].to, (DecorationEnd { "db", false }));
    EXPECT_EQ(ds[4].from, (DecorationEnd { "db", false }));
    // An arrow the canvas draws to the top-level db is written `.db`, and reads back so.
    Decoration arrow { .kind = DecorationKind::Arrow };
    arrow.from = DecorationEnd { "other", true };
    arrow.to = DecorationEnd { "db", false };
    auto edited = test::ok(update_source(src, op::AddDecoration { "v", arrow, std::nullopt }));
    auto again = parse(edited.source);
    EXPECT_TRUE(again.diagnostics.empty()) << edited.source;
    EXPECT_EQ(again.model.views.find("v")->decorations.back().to, (DecorationEnd { "db", false }))
        << edited.source;
}

// An element that shares a decoration's name is written from the top level, so that the text
// does not read it back as the decoration; `.memo` for a note's name says how a name is written.
TEST(Arrows, AnElementEndSharingADecorationsNameIsWrittenFromTheTopLevel)
{
    const std::string src = R"(model {
  memo = system "Top memo"
  shop = system {
    api = container "API"
  }
}
view v of shop {
  include * .memo
  note memo "M" right of api
  text t "T"
  t -> .memo
  t -> memo
}
)";
    auto r = parse(src);
    const auto& ds = r.model.views.find("v")->decorations;
    ASSERT_EQ(ds.size(), 4u);
    EXPECT_EQ(ds[2].to, (DecorationEnd { "memo", false }));
    EXPECT_EQ(ds[3].to, (DecorationEnd { "memo", true }));
    const std::string printed = print(r.model);
    EXPECT_TRUE(has(printed, "  t -> .memo\n  t -> memo\n")) << printed;
    auto again = parse(printed);
    EXPECT_EQ(again.model.views.find("v")->decorations, ds);
    // The patcher writes it so too, and the note keeps its arrows when it changes.
    Decoration arrow { .kind = DecorationKind::Arrow };
    arrow.from = DecorationEnd { "t", true };
    arrow.to = DecorationEnd { "memo", false };
    auto added = test::ok(update_source(src, op::AddDecoration { "v", arrow, std::nullopt }));
    EXPECT_TRUE(has(added.source, "  t -> .memo\n  t -> memo\n  t -> .memo\n")) << added.source;
    EXPECT_EQ(parse(added.source).model.views.find("v")->decorations.back().to, arrow.to);
    test::apply_ok(r.model, op::AddDecoration { "v", arrow, std::nullopt });
    Decoration retexted = ds[0];
    retexted.text = "Later";
    test::apply_ok(r.model, op::ReplaceDecoration { "v", 0, retexted });
    auto replaced = test::ok(update_source(src, op::ReplaceDecoration { "v", 0, retexted }));
    EXPECT_EQ(parse(replaced.source).model.views.find("v")->decorations[2].to, ds[2].to)
        << replaced.source;
    // An element renamed to a note's name is not written as that name where an arrow ends.
    const std::string small = R"(model {
  shop = system {
    api = container "API"
  }
}
view v of shop {
  include *
  note memo "M"
  text t "T"
  t -> api
}
)";
    auto renamed = test::ok(update_source(
        small, op::ChangeElementId { "shop.api", "shop.memo", { }, { }, std::nullopt }));
    EXPECT_FALSE(has(renamed.source, "  t -> memo\n")) << renamed.source;
    EXPECT_EQ(parse(renamed.source).model.views.find("v")->decorations[2].to,
        (DecorationEnd { "shop.memo", false }));
    // A decoration that takes a name an arrow's element end is written as writes that end from
    // the top level, and removing it undoes.
    const std::string nested = R"(model {
  shop = system {
    api = container "API"
  }
}
view v of shop {
  include *
  text t "T"
  t -> api
}
)";
    const Decoration api_note { .name = "api", .text = "N" };
    auto unhid = test::ok(update_source(nested, op::AddDecoration { "v", api_note, std::nullopt }));
    EXPECT_TRUE(has(unhid.source, "  t -> .shop.api\n")) << unhid.source;
    auto unhid_parse = parse(unhid.source);
    // (a note named as an element the view shows is a warning of its own)
    EXPECT_TRUE(std::ranges::none_of(unhid_parse.diagnostics, [](const auto& d) {
        return d.severity == Severity::Error;
    })) << ::testing::PrintToString(messages(unhid_parse));
    auto applied
        = test::apply_ok(parse(nested).model, op::AddDecoration { "v", api_note, std::nullopt });
    EXPECT_EQ(
        applied.model.views.find("v")->decorations, unhid_parse.model.views.find("v")->decorations);
    // A note renamed to that name does the same.
    const std::string named = R"(model {
  shop = system {
    api = container "API"
  }
}
view v of shop {
  include *
  note n "N"
  text t "T"
  t -> api
}
)";
    Decoration renamed_note = parse(named).model.views.find("v")->decorations[0];
    renamed_note.name = "api";
    auto renamed_to
        = test::ok(update_source(named, op::ReplaceDecoration { "v", 0, renamed_note }));
    EXPECT_TRUE(renamed_to.minimal) << renamed_to.source;
    EXPECT_TRUE(has(renamed_to.source, "  note api \"N\"\n  text t \"T\"\n  t -> .shop.api\n"))
        << renamed_to.source;
    // Removing note memo beside t -> .memo is undone by adding it back.
    auto beside = parse(with_view("  note memo \"M\"\n  text t \"T\"\n  t -> .shop.api\n"));
    ASSERT_TRUE(beside.diagnostics.empty()) << ::testing::PrintToString(messages(beside));
    auto removed = test::apply_ok(beside.model, op::RemoveDecoration { "checkout", 0 });
    EXPECT_EQ(test::apply_ok(removed.model, removed.inverse).model, beside.model);
    EXPECT_TRUE(mentions(messages(parse(with_view("  note memo \"M\"\n  .memo -> api\n"))),
        "write the decoration's name without the dot: `memo`"));
}

// An arrow without both its ends cannot be written, so JSON that has one is refused.
TEST(Arrows, JsonRefusesAnArrowWithoutBothEnds)
{
    auto j
        = test::ok(dd::Json::parse(R"({"kind":"arrow","from":{"id":"memo","decoration":true}})"));
    auto d = decoration_from_json(j);
    ASSERT_FALSE(d.ok());
    EXPECT_NE(d.error().message.find("\"to\""), std::string::npos) << d.error().message;
}

// The model operation refuses an arrow the text could not write, whatever sends it (JSON, the
// bindings).
TEST(Arrows, TheOperationRefusesWhatCannotBeWritten)
{
    const Model model = parse(kSource).model;
    auto refused = [&](const Decoration& d, std::string_view why) {
        auto r = apply_operation(model, op::AddDecoration { "checkout", d, std::nullopt });
        EXPECT_FALSE(r.ok());
        if (!r.ok()) {
            EXPECT_NE(r.error().message.find(why), std::string::npos) << r.error().message;
        }
    };
    auto arrow = [](std::optional<DecorationEnd> from, std::optional<DecorationEnd> to) {
        Decoration d { .kind = DecorationKind::Arrow };
        d.from = std::move(from);
        d.to = std::move(to);
        return d;
    };
    Decoration note { .kind = DecorationKind::Note };
    note.text = "N";
    note.from = DecorationEnd { "memo", true };
    refused(note, "Only an arrow has ends");
    auto with_text = arrow(DecorationEnd { "memo", true }, DecorationEnd { "shop.api", false });
    with_text.text = "x";
    refused(with_text, "An arrow has only its two ends");
    refused(arrow(DecorationEnd { "memo", true }, std::nullopt), "An arrow needs both its ends");
    refused(arrow(DecorationEnd { "memo", true }, DecorationEnd { "nope", false }),
        "Element \"nope\" not found");
    refused(arrow(DecorationEnd { "ghost", true }, DecorationEnd { "shop.api", false }),
        "The view has no decoration named \"ghost\"");
    refused(arrow(DecorationEnd { "plain", true }, DecorationEnd { "shop.api", false }),
        "not at another arrow");
}

} // namespace arrows_test
