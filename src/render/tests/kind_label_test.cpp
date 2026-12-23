// A library kind's label drawn under its elements' names (`kindLabel`): read from the manifest,
// inherited by the kinds built on it, checked by `lib build`, and drawn as the type line.

#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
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
    std::string draw(const std::string& model_body, const std::string& notation = "")
    {
        const std::string view = notation.empty()
            ? "view v { include * }\n"
            : "view v {\n  include *\n  notation " + notation + "\n}\n";
        const Model model
            = test::parse_clean("use \"t@^1\"\n\nmodel {\n" + model_body + "}\n\n" + view).model;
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
        "use \"t@^1\"\n\nmodel {\n  a = t:sql \"A\" classifier \"PostgreSQL 15, two read "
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
        "use \"c4@^1\"\n\nmodel {\n  a = c4:app \"Shop\"\n  b = c4:labelled \"Shop\"\n}\n\n"
        "view v { include * }\n")
                            .model;
    const std::string svg = test::render_with_art(model, "v", set.renderer());
    EXPECT_EQ(texts(svg, "a"), (Lines { "Shop", "[Container]" }));
    EXPECT_EQ(texts(svg, "b"), (Lines { "Shop", "[Browser app]" }));
}

TEST(KindLabel, AnImportedLookIsDrawnAsItCame)
{
    const std::string svg = draw("  db = t:sql \"Orders\" style \"rounded=1\" prop \"drawio.id\" "
                                 "\"db\" prop \"drawio.style\" \"rounded=1\"\n");
    EXPECT_EQ(texts(svg, "db"), (Lines { "Orders" }));
}

TEST(KindLabel, AnImportedItemReadAsTheKindDrawsTheLabel)
{
    // The importer dropped draw.io's look (a cloud icon read as its kind): the kind draws it.
    const std::string svg = draw("  db = t:sql \"\" prop \"drawio.id\" \"db\"\n"
                                 "  run = t:sql \"Orders\" prop \"drawio.id\" \"run\"\n"
                                 "  kept = t:sql \"Orders\" prop \"drawio.id\" \"kept\" prop "
                                 "\"drawio.style\" \"rounded=1\"\n");
    EXPECT_EQ(texts(svg, "db"), (Lines { "Cloud SQL" }));
    EXPECT_EQ(texts(svg, "run"), (Lines { "Orders", "[Cloud SQL]" }));
    EXPECT_EQ(texts(svg, "kept"), (Lines { "Orders" }));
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
    const Model model = test::parse_clean(R"(use "gcp@^1"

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

} // namespace kind_label_test
