// A library kind's label drawn under its elements' names (`kindLabel`): read from the manifest,
// inherited by the kinds built on it, checked by `lib build`, and drawn as the type line.

#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/base/json.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"
#include "helpers.hpp"

namespace kind_label_test {

using namespace dd;
using library::LibrarySet;

namespace {

    /// A library like gcp's: products drawn by a shape, with their label under the name. `sql` and
    /// `spanner` are built on `store`, which draws its label; `cache` turns it off; `plain` never
    /// had it; `hidden` hides its name; `service` has compartments.
    constexpr std::string_view kManifest = R"({"name":"t","version":"1.0.0","license":"MIT",
  "kinds":{
    "store":{"kind":"database","label":"Store","kindLabel":true,"abstract":true},
    "sql":{"kind":"store","label":"Cloud SQL"},
    "spanner":{"kind":"store","label":"Spanner"},
    "cache":{"kind":"store","label":"Memorystore","kindLabel":false},
    "plain":{"kind":"component","label":"Plain"},
    "hidden":{"kind":"component","label":"Gateway","kindLabel":true,"hideName":true},
    "service":{"kind":"component","label":"Service","kindLabel":true,"compartments":["field"]}},
  "notations":{"bare":{"kinds":{"sql":{"kindLabel":false}}},
               "full":{"kinds":{"plain":{"kindLabel":true}}}}})";

    Json manifest()
    {
        auto m = Json::parse(kManifest);
        if (!m) {
            throw std::runtime_error("bad test manifest");
        }
        return *m;
    }

    LibrarySet library_set()
    {
        return LibrarySet({ { { "t", "^1", "t" }, std::make_shared<const Json>(manifest()) } });
    }

    /// The view `v` of `model_body` drawn with the test library, in `notation` when one is given.
    /// `theme` is `drawio` for a draw.io import, whose items keep their looks inline.
    std::string draw(const std::string& model_body, const std::string& notation = "",
        const std::string& theme = "")
    {
        const std::string view = notation.empty()
            ? "view v { include * }\n"
            : "view v {\n  include *\n  notation " + notation + "\n}\n";
        const std::string themed = theme.empty() ? "" : "theme " + theme + "\n";
        const Model model = test::parse_clean(
            "import \"t@^1\"\n" + themed + "\nmodel {\n" + model_body + "}\n\n" + view)
                                .model;
        return test::render_with_art(model, "v", library_set().renderer());
    }

    /// The texts of one node, in order.
    std::vector<std::string> texts(const std::string& svg, const std::string& id)
    {
        const std::string node = test::item_svg(svg, "dd-node", id);
        std::vector<std::string> out;
        for (auto at = node.find("<text"); at != std::string::npos;
            at = node.find("<text", at + 1)) {
            const auto from = node.find('>', at) + 1;
            if (auto text = node.substr(from, node.find('<', from) - from); !text.empty()) {
                out.push_back(text);
            }
        }
        return out;
    }

    using Lines = std::vector<std::string>;

    /// The view `v` of `text`, a whole document, drawn with the test library.
    std::string draw_document(const std::string& text)
    {
        const Model model
            = test::parse_clean("import \"t@^1\"\n\n" + text + "\nview v { include ** }\n").model;
        return test::render_with_art(model, "v", library_set().renderer());
    }

} // namespace

TEST(KindLabel, IsReadFromTheManifestAndInherited)
{
    const LibrarySet set = library_set();
    EXPECT_TRUE(set.kind("t:store")->kind_label);
    EXPECT_TRUE(set.kind("t:sql")->kind_label); // from store
    EXPECT_FALSE(set.kind("t:cache")->kind_label); // its own false wins
    EXPECT_FALSE(set.kind("t:plain")->kind_label); // never set
    EXPECT_EQ(set.kind("t:sql")->label, "Cloud SQL"); // its own label, not its base's
}

/// Whether `lines` has one that starts with `start`.
bool has_issue(const std::vector<std::string>& lines, std::string_view start)
{
    return std::ranges::any_of(lines, [&](const std::string& l) { return l.starts_with(start); });
}

TEST(KindLabel, LibBuildChecksItIsTrueOrFalse)
{
    const std::vector<std::string> good = test::issue_lines(library::validate_manifest(manifest()));
    for (const std::string& line : good) {
        EXPECT_NE(line.front(), 'E') << line;
    }
    auto bad = Json::parse(R"({"name":"t","version":"1.0.0","license":"MIT",
    "kinds":{"a":{"kind":"component","kindLabel":"yes"}},
    "notations":{"n":{"kinds":{"a":{"kindLabel":1}}}}})");
    ASSERT_TRUE(bad);
    const std::vector<std::string> lines = test::issue_lines(library::validate_manifest(*bad));
    EXPECT_TRUE(has_issue(lines, "E kinds.a.kindLabel: kindLabel must be true or false"));
    EXPECT_TRUE(
        has_issue(lines, "E notations.n.kinds.a.kindLabel: kindLabel must be true or false"));
}

TEST(KindLabel, LibBuildWarnsWhatTheLabelTakesThePlaceOf)
{
    // `base` is abstract, so it needs no label; `bare` inherits the label line and has none; `zone`
    // has a stereotype and `sub` shows it; `far`, two steps below a stereotype, shows none; `own`
    // has compartments and `rows` inherits them. The notation turns the label on for `boxes`, which
    // has a stereotype, and for `group1`, so for `child` (a stereotype) and `nolab` (no label).
    auto m = Json::parse(R"({"name":"t","version":"1.0.0","license":"MIT",
    "kinds":{"base":{"kind":"component","kindLabel":true,"abstract":true},
             "bare":{"kind":"base"},
             "zone":{"kind":"group","label":"Zone","kindLabel":true,"stereotype":"gcp"},
             "sub":{"kind":"zone","label":"Sub"},
             "far":{"kind":"sub","label":"Far"},
             "own":{"kind":"component","label":"Own","kindLabel":true,"compartments":["field"]},
             "table":{"kind":"component","label":"Table","compartments":["field"]},
             "rows":{"kind":"table","label":"Rows","kindLabel":true},
             "boxes":{"kind":"group","label":"Boxes","stereotype":"b"},
             "group1":{"kind":"group","label":"Group"},
             "child":{"kind":"group1","label":"Child","stereotype":"x"},
             "nolab":{"kind":"group1"}},
    "notations":{"on":{"kinds":{"boxes":{"kindLabel":true},"group1":{"kindLabel":true}}}}})");
    ASSERT_TRUE(m);
    const std::string label
        = "A kind that draws its label needs a label; without one its id is drawn, capitalised";
    const std::string stereotype = "A kind that draws its label shows no stereotype beside a "
                                   "written name: the label takes its place";
    const std::string compartments
        = "A kind that draws its label does not draw it on an element with compartment lines";
    std::vector<std::string> lines = test::issue_lines(library::validate_manifest(*m));
    std::erase_if(
        lines, [](const std::string& l) { return l.find("draws its label") == std::string::npos; });
    std::ranges::sort(lines);
    EXPECT_EQ(lines,
        (std::vector<std::string> {
            "W kinds.bare.label: " + label,
            "W kinds.own.compartments: " + compartments,
            "W kinds.rows.compartments: " + compartments,
            "W kinds.sub.stereotype: " + stereotype,
            "W kinds.zone.stereotype: " + stereotype,
            "W notations.on.kinds.boxes: " + stereotype,
            "W notations.on.kinds.child: " + stereotype,
            "W notations.on.kinds.nolab: " + label,
        }));
}

TEST(KindLabel, DrawsTheLabelUnderTheName)
{
    const std::string svg = draw("  db = t:sql \"Orders\"\n  span = t:spanner \"Ledger\"\n");
    EXPECT_EQ(texts(svg, "db"), (Lines { "Orders", "[Cloud SQL]" }));
    EXPECT_EQ(texts(svg, "span"), (Lines { "Ledger", "[Spanner]" }));
}

TEST(KindLabel, WritesTheClassifiersAfterTheLabel)
{
    const std::string svg
        = draw("  db = t:sql \"Orders\" classifier \"PostgreSQL 15\" classifier \"HA\"\n");
    EXPECT_EQ(texts(svg, "db"), (Lines { "Orders", "[Cloud SQL: PostgreSQL 15, HA]" }));
}

TEST(KindLabel, AnUnnamedElementOrOneNamedAfterItsKindDrawsTheLabelOnce)
{
    const std::string svg = draw(
        "  db = t:sql\n  other = t:sql \"Cloud SQL\"\n  third = t:sql classifier \"MySQL\"\n");
    EXPECT_EQ(texts(svg, "db"), (Lines { "Cloud SQL" }));
    EXPECT_EQ(texts(svg, "other"), (Lines { "Cloud SQL" }));
    EXPECT_EQ(texts(svg, "third"), (Lines { "Cloud SQL", "[MySQL]" }));
}

TEST(KindLabel, AKindWithoutItDrawsTheNameAlone)
{
    const std::string svg = draw("  c = t:cache \"Sessions\"\n  p = t:plain \"Box\"\n");
    EXPECT_EQ(texts(svg, "c"), (Lines { "Sessions" }));
    EXPECT_EQ(texts(svg, "p"), (Lines { "Box" }));
}

TEST(KindLabel, ANotationCanTurnItOff)
{
    const std::string svg
        = draw("  db = t:sql \"Orders\"\n  span = t:spanner \"Ledger\"\n", "t:bare");
    EXPECT_EQ(texts(svg, "db"), (Lines { "Orders" }));
    EXPECT_EQ(
        texts(svg, "span"), (Lines { "Ledger", "[Spanner]" })); // the notation leaves it as it is
}

TEST(KindLabel, AHiddenNameStaysHiddenUnlessWritten)
{
    const std::string svg = draw("  gw = t:hidden\n  api = t:hidden \"Public API\"\n");
    EXPECT_EQ(texts(svg, "gw"), Lines { });
    EXPECT_EQ(texts(svg, "api"), (Lines { "Public API", "[Gateway]" }));
}

TEST(KindLabel, TheBoxIsSizedForTheSecondLine)
{
    // The label makes the classifier line wider, and the box with it; `cache` is drawn the same
    // way (a database) without the label.
    const Model model = test::parse_clean(
        "import \"t@^1\"\n\nmodel {\n  a = t:sql \"A\" classifier \"PostgreSQL 15, two read "
        "replicas\"\n"
        "  b = t:cache \"A\" classifier \"PostgreSQL 15, two read replicas\"\n}\n\n"
        "view v { include * }\n")
                            .model;
    const LibraryArt art = library_set().renderer();
    auto view = test::ok(resolve_view(model, "v", kind_bases(art.kinds)));
    auto geometry = test::ok(layout(view, create_measure(default_theme(), art.shapes, art.kinds)));
    const Box* a = geometry.nodes.find("a");
    const Box* b = geometry.nodes.find("b");
    ASSERT_TRUE(a && b);
    EXPECT_GT(a->width, b->width);
}

TEST(KindLabel, ANotationCanTurnItOn)
{
    const std::string svg = draw("  p = t:plain \"Box\"\n", "t:full");
    EXPECT_EQ(texts(svg, "p"), (Lines { "Box", "[Plain]" }));
}

TEST(KindLabel, TakesThePlaceOfC4sTypeLine)
{
    // A c4 library kind built on `container` writes `[Container]`; with kindLabel, its label alone.
    auto m = Json::parse(R"({"name":"c4","version":"1.0.0","license":"MIT",
    "kinds":{"app":{"kind":"container","label":"Browser app"},
             "labelled":{"kind":"container","label":"Browser app","kindLabel":true}}})");
    ASSERT_TRUE(m);
    const LibrarySet set({ { { "c4", "^1", "c4" }, std::make_shared<const Json>(*m) } });
    // Kinds of this c4, not the built-in one, which the text warns lacks them.
    const Model model = dsl::parse(
        "import \"c4\"\n\nmodel {\n  a = c4:app \"Shop\"\n  b = c4:labelled \"Shop\"\n}\n\n"
        "view v { include * }\n")
                            .model;
    const std::string svg = test::render_with_art(model, "v", set.renderer());
    EXPECT_EQ(texts(svg, "a"), (Lines { "Shop", "[Container]" }));
    EXPECT_EQ(texts(svg, "b"), (Lines { "Shop", "[Browser app]" }));
}

TEST(KindLabel, AnImportedLookIsDrawnAsItCame)
{
    // With its draw.io properties or without them.
    const std::string svg = draw("  db = t:sql \"Orders\" tag \"plain\" prop \"drawio.id\" "
                                 "\"db\" prop \"drawio.style\" \"rounded=1\"\n"
                                 "  bare = t:sql \"Orders\" tag \"plain\"\n",
        "", "drawio\nstyle tag \"plain\" { rounded true }");
    EXPECT_EQ(texts(svg, "db"), (Lines { "Orders" }));
    EXPECT_EQ(texts(svg, "bare"), (Lines { "Orders" }));
}

TEST(KindLabel, AnImportedItemReadAsTheKindDrawsTheLabel)
{
    // The importer dropped draw.io's look (a cloud icon read as its kind): the kind draws it,
    // whatever draw.io properties the item kept.
    const std::string svg = draw("  db = t:sql \"\" prop \"drawio.id\" \"db\"\n"
                                 "  run = t:sql \"Orders\" prop \"drawio.id\" \"run\"\n"
                                 "  kept = t:sql \"Orders\" prop \"drawio.id\" \"kept\" prop "
                                 "\"drawio.style\" \"rounded=1\"\n",
        "", "drawio");
    EXPECT_EQ(texts(svg, "db"), (Lines { "Cloud SQL" }));
    EXPECT_EQ(texts(svg, "run"), (Lines { "Orders", "[Cloud SQL]" }));
    EXPECT_EQ(texts(svg, "kept"), (Lines { "Orders", "[Cloud SQL]" }));
}

TEST(KindLabel, ABoxWithCompartmentLinesDrawsNoLabel)
{
    // The compartment box says its classifiers as a class does (lib build warns about such a kind:
    // LibBuildWarnsWhatTheLabelTakesThePlaceOf).
    const std::string svg
        = draw("  a = t:service \"Orders\"\n  b = t:service \"Billing\" field \"id: int\"\n");
    EXPECT_EQ(texts(svg, "a"), (Lines { "Orders", "[Service]" }));
    EXPECT_EQ(texts(svg, "b"), (Lines { "Billing", "id: int" }));
}

TEST(KindLabel, GoogleCloudProductsDrawTheProductUnderTheName)
{
    const Model model = test::parse_clean(R"(import "gcp"

model {
  db = gcp:cloudsql "Orders" classifier "PostgreSQL 15"
  run = gcp:cloudrun "Storefront"
  bq = gcp:bigquery
  k = gcp:gke "Prod" {
    a = gcp:cloudrun "A"
  }
}

view v { include ** }
)")
                            .model;
    const std::string svg = test::render_with_libraries(model, "v");
    EXPECT_EQ(texts(svg, "db"), (Lines { "Orders", "[Cloud SQL: PostgreSQL 15]" }));
    EXPECT_EQ(texts(svg, "run"), (Lines { "Storefront", "[Cloud Run]" }));
    EXPECT_EQ(texts(svg, "bq"), (Lines { "BigQuery" }));
    EXPECT_TRUE(
        test::contains(test::item_svg(svg, "dd-node", "k"), "Prod [Google Kubernetes Engine]"));
}

TEST(KindText, AStyleBlockTurnsItOff)
{
    // For a kind, for one element, and for everything; an unnamed element is still named by it.
    const std::string svg = draw_document(R"(style t:sql { kindText false }
style span { kindText false }

model {
  db = t:sql "Orders" classifier "PostgreSQL 15"
  plain = t:sql
  span = t:spanner "Ledger"
  other = t:spanner "Books"
}
)");
    EXPECT_EQ(texts(svg, "db"), (Lines { "Orders", "[PostgreSQL 15]" }));
    EXPECT_EQ(texts(svg, "plain"), (Lines { "Cloud SQL" }));
    EXPECT_EQ(texts(svg, "span"), (Lines { "Ledger" }));
    EXPECT_EQ(texts(svg, "other"), (Lines { "Books", "[Spanner]" }));
    const std::string all = draw_document("style * { kindText false }\n\nmodel {\n"
                                          "  span = t:spanner \"Ledger\"\n}\n");
    EXPECT_EQ(texts(all, "span"), (Lines { "Ledger" }));
}

TEST(KindText, AStyleBlockCanTurnItBackOn)
{
    // The more specific block wins, as for any key.
    const std::string svg = draw_document(R"(style * { kindText false }
style span { kindText true }

model {
  span = t:spanner "Ledger"
  other = t:spanner "Books"
}
)");
    EXPECT_EQ(texts(svg, "span"), (Lines { "Ledger", "[Spanner]" }));
    EXPECT_EQ(texts(svg, "other"), (Lines { "Books" }));
}

TEST(KindText, ADeclaredKindCanTurnItOff)
{
    const std::string svg = draw_document(R"(kind ledger = t:spanner {
  kindText false
}

model {
  span = ledger "Ledger"
}
)");
    EXPECT_EQ(texts(svg, "span"), (Lines { "Ledger" }));
}

TEST(KindText, TheBoxIsSizedWithoutTheLineItTurnsOff)
{
    auto sizes = [](const std::string& styles) {
        const Model model = test::parse_clean("import \"t@^1\"\n\n" + styles
            + "model {\n  a = t:sql \"A\"\n  b = t:cache \"A\"\n}\n\nview v { include * }\n")
                                .model;
        const LibraryArt art = library_set().renderer();
        auto view = test::ok(resolve_view(model, "v", kind_bases(art.kinds)));
        auto geometry
            = test::ok(layout(view, create_measure(default_theme(), art.shapes, art.kinds)));
        const Box* a = geometry.nodes.find("a");
        const Box* b = geometry.nodes.find("b");
        EXPECT_TRUE(a && b);
        return a && b ? std::pair { a->height, b->height } : std::pair { 0.0, 0.0 };
    };
    const auto [labelled, bare] = sizes("");
    EXPECT_GT(labelled, bare);
    const auto [off, still_bare] = sizes("style a { kindText false }\n\n");
    EXPECT_EQ(off, bare);
    EXPECT_EQ(still_bare, bare);
}

TEST(KindText, HidesC4sTypeAndAUmlKindsStereotype)
{
    const Model model = test::parse_clean(R"(import "c4"
import "uml" as u

style * { kindText false }

model {
  api = container "API" classifier "Go"
  web = container "Web"
  shop = system "Shop" {
    inner = container "Inner"
  }
  money = u:datatype "Money"
  colour = u:enumeration "Colour" classifier "flags"
}

view v { include ** }
)")
                            .model;
    const std::string svg = test::render_with_libraries(model, "v");
    EXPECT_EQ(texts(svg, "api"), (Lines { "API", "[Go]" }));
    EXPECT_EQ(texts(svg, "web"), (Lines { "Web" }));
    EXPECT_FALSE(test::contains(test::item_svg(svg, "dd-node", "shop"), "[")) << svg;
    const std::string money = test::item_svg(svg, "dd-node", "money");
    EXPECT_FALSE(test::contains(money, "dataType")) << money;
    const std::string colour = test::item_svg(svg, "dd-node", "colour");
    EXPECT_FALSE(test::contains(colour, "enumeration")) << colour;
    EXPECT_TRUE(test::contains(colour, "flags")) << colour;
}

TEST(KindText, AUmlTabIsSizedWithoutTheStereotypeItHides)
{
    // The child sits as far under the tab whether a block or a declared kind hides «profile».
    auto child_y = [](const std::string& text) {
        const Model model = test::parse_clean(text).model;
        const LibraryArt art = test::builtin_art(model);
        auto view = test::ok(resolve_view(model, "v", kind_bases(art.kinds)));
        auto geometry
            = test::ok(layout(view, create_measure(default_theme(), art.shapes, art.kinds)));
        const Box* p = geometry.nodes.find("p");
        const Box* x = geometry.nodes.find("p.x");
        EXPECT_TRUE(p && x);
        return p && x ? x->y - p->y : 0.0;
    };
    const std::string body
        = "model {\n  p = u:profile \"Prof\" {\n    x = u:class \"X\"\n  }\n}\n\n"
          "view v { include ** }\n";
    const double shown = child_y("import \"uml\" as u\n\n" + body);
    const double by_block = child_y("import \"uml\" as u\n\nstyle p { kindText false }\n\n" + body);
    const double by_kind = child_y("import \"uml\" as u\n\nkind prof = u:profile {\n  kindText "
                                   "false\n}\n\nmodel {\n  p = prof \"Prof\" {\n    x = u:class "
                                   "\"X\"\n  }\n}\n\nview v { include ** }\n");
    EXPECT_LT(by_block, shown);
    EXPECT_EQ(by_block, by_kind);
}

TEST(KindText, ALibrarysKindOrThemeDoesNotHideIt)
{
    // `lib build` warns about either; loading drops the key, so the drawing keeps the line the
    // layout made room for.
    auto m = Json::parse(R"({"name":"q","version":"1.0.0","license":"MIT",
  "kinds":{"svc":{"kind":"component","label":"Service","kindLabel":true,
                  "style":{"kindText":"0"}}},
  "themes":{"quiet":{"extends":"default","rules":[{"style":{"kindText":"0"}}]}}})");
    ASSERT_TRUE(m);
    const LibrarySet set({ { { "q", "^1", "q" }, std::make_shared<const Json>(*m) } });
    const Model model
        = test::parse_clean("import \"q@^1\"\n\ntheme q:quiet\n\nmodel {\n  a = q:svc "
                            "\"Orders\"\n}\n\nview v { include * }\n")
              .model;
    const std::string svg = test::render_with_art(model, "v", set.renderer());
    EXPECT_EQ(texts(svg, "a"), (Lines { "Orders", "[Service]" }));
}

TEST(KindText, ABlockTurnsAUmlTabsStereotypeBackOn)
{
    auto child_y = [](const std::string& styles) {
        const Model model = test::parse_clean("import \"uml\" as u\n\nkind prof = u:profile {\n  "
                                              "kindText false\n}\n\n"
            + styles
            + "model {\n  p = prof \"Prof\" {\n    x = u:class \"X\"\n  }\n}\n\nview v { include "
              "** }\n")
                                .model;
        const LibraryArt art = test::builtin_art(model);
        auto view = test::ok(resolve_view(model, "v", kind_bases(art.kinds)));
        auto geometry
            = test::ok(layout(view, create_measure(default_theme(), art.shapes, art.kinds)));
        const Box* p = geometry.nodes.find("p");
        const Box* x = geometry.nodes.find("p.x");
        EXPECT_TRUE(p && x);
        return p && x ? x->y - p->y : 0.0;
    };
    EXPECT_GT(child_y("style p { kindText true }\n\n"), child_y(""));
}

} // namespace kind_label_test
