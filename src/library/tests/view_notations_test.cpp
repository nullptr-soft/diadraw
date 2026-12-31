// Notations: a library declares other ways to draw its kinds (`notations` in a manifest), and a
// view picks one (`notation alias:name`). From the manifest through parsing, printing, patching,
// rendering, the editor and the language server.

#include <gtest/gtest.h>

#include <algorithm>
#include <memory>

#include "diadraw/dsl/highlight.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/editor/editor.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/layout/layout.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/lsp/features.hpp"
#include "diadraw/lsp/server.hpp"
#include "diadraw/model/json.hpp"
#include "diadraw/model/operations.hpp"
#include "helpers.hpp"

namespace view_notations_test {

using namespace dd;
using namespace dd::library;

namespace {

    const char* const kBundle
        = R"({"format":"diadraw-library","formatVersion":1,"name":"acme","version":"1.0.0",
  "license":"MIT",
  "kinds":{
    "thing":{"label":"Thing","base":"rect","fill":"#fde68a"},
    "detail":{"label":"Detail","base":"rect","style":{"fontStyle":"0","rounded":"1"}},
    "sub":{"label":"Sub","kind":"detail"}},
  "relationships":{"link":{"label":"Link","style":{"endArrow":"open"}}},
  "notations":{
    "chen":{"label":"Chen","description":"Details as ovals",
      "kinds":{"detail":{"base":"ellipse","width":90,"height":40,"style":{"dashed":"1"}}},
      "relationships":{"link":{"style":{"endArrow":"none"}}}},
    "plain":{}}})";

    std::shared_ptr<const Json> acme()
    {
        return std::make_shared<const Json>(*parse_bundle(kBundle));
    }

    LibrarySet acme_set(const std::string& alias = "acme")
    {
        auto r = resolve_uses({ { "acme", "^1", alias } }, { memory_source({ acme() }) });
        EXPECT_TRUE(r.unresolved.empty());
        return r.set;
    }

    const char* const kDoc = R"(import "acme@^1"

model {
  t = acme:thing "Order"
  d = acme:detail "Id"
  c = component "Plain"

  t -[acme:link]-> d
}

view own {
  include *
}

view drawn {
  include *
  notation acme:chen
}
)";

    using test::issue_lines;

    std::vector<std::string> diagnostics(const dsl::ParseResult& r)
    {
        std::vector<std::string> out;
        for (const auto& d : r.diagnostics) {
            out.push_back((d.severity == dsl::Severity::Error ? "E " : "W ") + d.message);
        }
        return out;
    }

    std::string value(const Style& style, std::string_view key)
    {
        const std::string* v = style.find(key);
        return v ? *v : "(none)";
    }

    std::string render(const std::string& source, const std::string& view_id, const LibraryArt& art)
    {
        return test::render_with_art(with_default_view(dsl::parse(source).model), view_id, art);
    }

} // namespace

TEST(ViewNotations, ManifestsAreChecked)
{
    auto m = Json::parse(R"({"name":"k","version":"1.0.0","license":"MIT",
    "kinds":{"a":{"base":"rect"}},"relationships":{"r":{"style":{"dashed":"1"}}},
    "notations":{
      "ok":{"label":"OK","kinds":{"a":{"base":"ellipse","style":{"dashed":"1"}}},"relationships":{"r":{"style":{"dashed":"0"}}}},
      "9x":{},
      "lost":{"kinds":{"b":{"base":"rect"}},"relationships":{"q":{}}},
      "own":{"kinds":{"a":{"label":"A","fill":3,"width":10}},"relationships":{"r":{"label":"R","style":{"dashd":"1"}}}},
      "str":"no",
      "bad":{"label":1,"kinds":[],"kind":{}},
      "kinds":{"kinds":{"a":{"kind":"a","facts":{},"compartments":[],"closed":3,"stereotype":1,"abstract":"yes",
        "on":1,"owns":["a"]}}},
      "lines":{"relationships":{"r":{"endArrows":{"1":""},"factStyles":{"x":{"dashd":"1"}},"ends":{},"facts":{},
        "shape":"x"}}},
      "nulls":{"kinds":{"a":{"base":null,"closed":null,"style":{"dashed":null}}},"relationships":{"r":{"endArrows":null}}}}})");
    EXPECT_EQ(issue_lines(validate_manifest(*m)),
        (std::vector<std::string> {
            "E notations.9x: Notation name \"9x\" is not an identifier",
            "E notations.lost.kinds.b: Kind \"b\" is not one of this library's; a notation draws "
            "the library's own",
            "E notations.lost.relationships.q: Relationship kind \"q\" is not one of this "
            "library's; a notation "
            "draws the library's own",
            "E notations.own.kinds.a.label: `label` belongs to the kind, not a notation",
            "E notations.own.kinds.a.fill: fill must be a string",
            "E notations.own.kinds.a: width and height go together",
            "E notations.own.relationships.r.label: `label` belongs to the relationship kind, not "
            "a notation",
            "W notations.own.relationships.r.style.dashd: Unknown relationship style key \"dashd\"",
            "E notations.str: A notation is an object",
            "E notations.bad.label: label must be a string",
            "W notations.bad.kind: Unknown notation key \"kind\" (a notation has label, "
            "description, kinds and "
            "relationships)",
            "E notations.bad.kinds: kinds must be an object",
            // What a kind is, rather than how it is drawn, once each (no "must be a string" too).
            "E notations.kinds.kinds.a.stereotype: `stereotype` belongs to the kind, not a "
            "notation",
            "E notations.kinds.kinds.a.kind: `kind` (what it is built on) belongs to the kind, not "
            "a notation",
            "E notations.kinds.kinds.a.facts: `facts` belongs to the kind, not a notation",
            "E notations.kinds.kinds.a.compartments: `compartments` belongs to the kind, not a "
            "notation",
            "E notations.kinds.kinds.a.closed: `closed` belongs to the kind, not a notation",
            "E notations.kinds.kinds.a.abstract: `abstract` belongs to the kind, not a notation",
            "E notations.kinds.kinds.a.on: `on` belongs to the kind, not a notation",
            "E notations.kinds.kinds.a.owns: `owns` belongs to the kind, not a notation",
            // A relationship kind's drawing: style, endArrows and factStyles, checked as the
            // kind's.
            "E notations.lines.relationships.r.ends: `ends` belongs to the relationship kind, not "
            "a notation",
            "E notations.lines.relationships.r.facts: `facts` belongs to the relationship kind, "
            "not a notation",
            "E notations.lines.relationships.r.shape: A notation's drawing of a relationship kind "
            "takes style, "
            "endArrows, sourceArrows, factStyles, participation, node and nest",
            "E notations.lines.relationships.r.endArrows.1: An end arrow is an object: { "
            "\"arrow\": \"\" }",
            "W notations.lines.relationships.r.factStyles.x.dashd: Unknown relationship style key "
            "\"dashd\"",
            // A null would clear the kind's key, so it is an error, once.
            "E notations.nulls.kinds.a.base: A notation's `base` cannot be null: leave it out to "
            "keep the kind's "
            "own",
            "E notations.nulls.kinds.a.closed: `closed` belongs to the kind, not a notation",
            "E notations.nulls.kinds.a.style.dashed: A style value is a string",
            "E notations.nulls.relationships.r.endArrows: A notation's `endArrows` cannot be null: "
            "leave it out to "
            "keep the kind's own",
        }));
    // A null in a drawing does not clear the kind's key where it is drawn either.
    LibrarySet set({ { { "k", "^1", "k" }, std::make_shared<const Json>(*m) } });
    auto drawn = set.kind("k:a", "k:nulls");
    ASSERT_TRUE(drawn);
    EXPECT_EQ(drawn->shape, std::optional<std::string>("rect"));
    EXPECT_EQ(value(*set.relationship_kind("k:r", "k:nulls"), "dashed"), "1");
    auto array = Json::parse(R"({"name":"k","version":"1.0.0","license":"MIT","notations":[]})");
    EXPECT_EQ(issue_lines(validate_manifest(*array)),
        (std::vector<std::string> { "E notations: notations must be an object" }));
}

TEST(ViewNotations, TheSetListsAndDescribesThem)
{
    auto set = acme_set("a");
    auto all = set.notations();
    ASSERT_EQ(all.size(), 2u);
    EXPECT_EQ(all[0].ref, "a:chen");
    EXPECT_EQ(all[0].label, "Chen");
    EXPECT_EQ(all[0].description, std::optional<std::string>("Details as ovals"));
    EXPECT_EQ(all[1].ref, "a:plain");
    EXPECT_EQ(all[1].label, "Plain"); // from its name, without a label
    EXPECT_FALSE(set.notation("a:nope"));
    EXPECT_FALSE(set.notation("chen"));
    EXPECT_EQ(set.notation_problem("a:nope"),
        std::optional<std::string>(
            "No notation \"a:nope\" in its library (notations: a:chen, a:plain)"));
    EXPECT_FALSE(set.notation_problem("a:chen"));
    EXPECT_FALSE(set.notation_problem("other:chen")); // the `import` is what is reported
}

TEST(ViewNotations, ANotationDrawsItsLibrarysKindsItsWay)
{
    auto set = acme_set();
    auto own = set.kind("acme:detail");
    auto chen = set.kind("acme:detail", "acme:chen");
    ASSERT_TRUE(own && chen);
    EXPECT_EQ(own->shape, std::optional<std::string>("rect"));
    EXPECT_EQ(chen->shape, std::optional<std::string>("ellipse"));
    EXPECT_EQ(chen->width, std::optional<double>(90));
    // Style keys are laid over the kind's own one by one.
    EXPECT_EQ(value(chen->style, "dashed"), "1");
    EXPECT_EQ(value(chen->style, "rounded"), "1");
    EXPECT_EQ(chen->notation, "acme:detail"); // still drawn by the kind's name
    EXPECT_EQ(chen->label, "Detail");
    // A kind the notation does not draw, and a notation of another library, keep the kind's own.
    EXPECT_EQ(set.kind("acme:thing", "acme:chen")->shape, std::optional<std::string>("rect"));
    EXPECT_EQ(set.kind("acme:detail", "acme:plain")->shape, std::optional<std::string>("rect"));
    EXPECT_EQ(set.kind("acme:detail", "other:chen")->shape, std::optional<std::string>("rect"));
    EXPECT_EQ(value(*set.relationship_kind("acme:link"), "endArrow"), "open");
    EXPECT_EQ(value(*set.relationship_kind("acme:link", "acme:chen"), "endArrow"), "none");
    // The renderer's art for a notation, and for one it does not know.
    auto art = set.renderer();
    EXPECT_EQ(notation_art(art, "acme:chen").kinds("acme:detail")->shape,
        std::optional<std::string>("ellipse"));
    EXPECT_EQ(notation_art(art, "acme:nope").kinds("acme:detail")->shape,
        std::optional<std::string>("rect"));
    EXPECT_EQ(notation_art(art, std::nullopt).kinds("acme:detail")->shape,
        std::optional<std::string>("rect"));
}

TEST(ViewNotations, ParsePrintAndRoundTripThroughJson)
{
    auto r = dsl::parse(kDoc);
    EXPECT_TRUE(r.diagnostics.empty()) << testing::PrintToString(diagnostics(r));
    EXPECT_EQ(r.model.views.find("drawn")->notation, std::optional<std::string>("acme:chen"));
    EXPECT_FALSE(r.model.views.find("own")->notation);
    EXPECT_EQ(dsl::print(r.model), kDoc);
    auto back = test::ok(model_from_json(to_json(r.model)));
    EXPECT_EQ(back.views.find("drawn")->notation, std::optional<std::string>("acme:chen"));
    EXPECT_NE(to_json(r.model).dump().find("\"notation\":\"acme:chen\""), std::string::npos);
}

TEST(ViewNotations, MistakesAreReported)
{
    auto bare
        = dsl::parse("import \"acme@^1\"\nmodel {\n}\nview v {\n  include *\n  notation chen\n}\n");
    EXPECT_EQ(diagnostics(bare),
        (std::vector<std::string> {
            "E A notation is a library's: write alias:name, such as acme:chen, for \"chen\"" }));
    EXPECT_FALSE(bare.model.views.find("v")->notation);
    auto unused = dsl::parse("model {\n}\nview v {\n  include *\n  notation er:chen\n}\n");
    EXPECT_EQ(diagnostics(unused),
        (std::vector<std::string> { "W No library is imported as \"er\"; write import \"er\"" }));
    // Exactly alias:name, and the bare name's message names the document's alias.
    auto deep = dsl::parse(
        "import \"acme@^1\" as erd\nmodel {\n}\nview v {\n  include *\n  notation erd.chen.x\n}\n");
    EXPECT_EQ(diagnostics(deep),
        (std::vector<std::string> {
            "E A notation is a library's: write alias:name, such as erd:x, for \"erd.chen.x\"" }));
    EXPECT_FALSE(
        apply_operation(dsl::parse(kDoc).model, op::SetNotation { "own", "acme:chen.x" }).ok());
    auto top = dsl::parse("notation er:chen\nmodel {\n}\n");
    ASSERT_FALSE(top.diagnostics.empty());
    EXPECT_NE(top.diagnostics[0].message.find("notation goes in a view"), std::string::npos)
        << top.diagnostics[0].message;
    auto twice = dsl::parse("import \"acme@^1\"\nmodel {\n}\nview v {\n  include *\n  notation "
                            "acme:chen\n  notation acme:plain\n}\n");
    EXPECT_EQ(diagnostics(twice),
        (std::vector<std::string> {
            "W The view's notation is already set; the last `notation` wins" }));
    EXPECT_EQ(twice.model.views.find("v")->notation, std::optional<std::string>("acme:plain"));
    auto empty = dsl::parse("model {\n}\nview v {\n  include *\n  notation\n}\n");
    ASSERT_FALSE(empty.diagnostics.empty());
    EXPECT_EQ(empty.diagnostics[0].severity, dsl::Severity::Error);
    // Where the library resolves: a notation it does not have.
    auto r = dsl::parse(
        "import \"acme@^1\"\nmodel {\n}\nview v {\n  include *\n  notation acme:crowsfoot\n}\n");
    EXPECT_EQ(acme_set().notation_problem(*r.model.views.find("v")->notation),
        std::optional<std::string>(
            "No notation \"acme:crowsfoot\" in its library (notations: acme:chen, acme:plain)"));
}

TEST(ViewNotations, SettingOneEditsOnlyItsLine)
{
    auto set = [](const std::string& source, const std::string& view,
                   std::optional<std::string> notation) {
        auto u
            = test::ok(dsl::update_source(source, op::SetNotation { view, std::move(notation) }));
        EXPECT_TRUE(u.minimal) << u.source;
        EXPECT_EQ(dsl::print(u.result.model), dsl::print(u.model));
        return u.source;
    };
    std::string added = set(kDoc, "own", "acme:plain");
    EXPECT_NE(added.find("view own {\n  include *\n  notation acme:plain\n}"), std::string::npos)
        << added;
    std::string changed = set(kDoc, "drawn", "acme:plain");
    EXPECT_NE(changed.find("  include *\n  notation acme:plain\n}\n"), std::string::npos)
        << changed;
    std::string removed = set(kDoc, "drawn", std::nullopt);
    EXPECT_NE(removed.find("view drawn {\n  include *\n}\n"), std::string::npos) << removed;
    EXPECT_EQ(set(kDoc, "own", std::nullopt), kDoc);
    // The operation checks its value and its view.
    Model model = dsl::parse(kDoc).model;
    EXPECT_FALSE(apply_operation(model, op::SetNotation { "nope", "acme:chen" }).ok());
    EXPECT_FALSE(apply_operation(model, op::SetNotation { "own", "chen" }).ok());
    auto applied = test::ok(apply_operation(model, op::SetNotation { "drawn", std::nullopt }));
    EXPECT_FALSE(applied.views.find("drawn")->notation);
    // In JSON.
    Operation op = op::SetNotation { "own", "acme:chen" };
    EXPECT_EQ(to_json(op).dump(), R"({"type":"setNotation","view":"own","notation":"acme:chen"})");
    EXPECT_EQ(test::ok(operation_from_json(to_json(op))), op);
}

TEST(ViewNotations, TheViewThatPicksOneIsDrawnByIt)
{
    auto art = acme_set().renderer();
    std::string own = render(kDoc, "own", art);
    std::string drawn = render(kDoc, "drawn", art);
    auto node = [](const std::string& svg, const std::string& id) {
        return test::item_svg(svg, "dd-node", id);
    };
    EXPECT_EQ(node(own, "d").find("<ellipse"), std::string::npos);
    EXPECT_NE(node(drawn, "d").find("<ellipse"), std::string::npos);
    EXPECT_NE(node(drawn, "d").find("stroke-dasharray"), std::string::npos);
    // A kind it does not draw keeps its look, and so does a built-in kind.
    EXPECT_NE(node(drawn, "t").find("#fde68a"), std::string::npos);
    EXPECT_EQ(node(own, "c"), node(drawn, "c"));
    // The line loses its arrowhead.
    EXPECT_NE(own.find("marker-end"), std::string::npos);
    EXPECT_EQ(drawn.find("marker-end"), std::string::npos);
}

TEST(ViewNotations, TheEditorDrawsAndEditsThem)
{
    auto bundle = acme();
    editor::Session session(kDoc, [bundle](const Model& model) -> LibraryArt {
        return resolve_uses(
            model.libraries.value_or(std::vector<LibraryUse> { }), { memory_source({ bundle }) })
            .set.renderer();
    });
    auto own = test::ok(session.render("own"));
    auto drawn = test::ok(session.render("drawn"));
    EXPECT_EQ(
        test::item_svg(own.scene.content, "dd-node", "d").find("<ellipse"), std::string::npos);
    EXPECT_NE(
        test::item_svg(drawn.scene.content, "dd-node", "d").find("<ellipse"), std::string::npos);
    // Its size is the notation's.
    auto size = [](const editor::ViewRender& r, const std::string& id) {
        const Box* b = r.geometry.nodes.find(id);
        return b ? b->width : 0.0;
    };
    EXPECT_EQ(size(drawn, "d"), 90);
    EXPECT_NE(test::ok(session.export_svg("drawn")).find("<ellipse"), std::string::npos);
    test::ok(session.apply(op::SetNotation { "own", "acme:chen" }));
    EXPECT_NE(session.source().find("view own {\n  include *\n  notation acme:chen\n}"),
        std::string::npos);
    EXPECT_NE(test::item_svg(test::ok(session.render("own")).scene.content, "dd-node", "d")
                  .find("<ellipse"),
        std::string::npos);
    // In a fixed view a line's end is dragged along what the notation draws, not along the box.
    session.set_source(std::string(kDoc)
        + "\nview pinned {\n  include *\n  notation acme:chen\n"
          "  layout fixed\n}\n");
    const auto outlines = test::ok(session.render("pinned")).outlines;
    EXPECT_NE(std::ranges::find(outlines, std::pair { ElementId("d"), NodeOutline::Ellipse }),
        outlines.end());
}

TEST(ViewNotations, HighlightAndComplete)
{
    std::vector<std::string> out;
    std::string_view line = "  notation acme:chen";
    for (const auto& t : dsl::highlight(line)) {
        out.push_back(std::string(line.substr(t.from, t.to - t.from)) + ":"
            + std::string(dsl::token_kind_name(t.kind)));
    }
    ASSERT_FALSE(out.empty());
    EXPECT_EQ(out[0], "notation:keyword");

    lsp::LibraryContext context { acme_set(), { } };
    // The cursor is at `|`.
    auto labels = [&](std::string text) {
        auto at = text.find('|');
        text.erase(at, 1);
        auto r = dsl::parse(text);
        std::vector<std::string> got;
        for (const auto& c : lsp::completions(text, at, r, &context)) {
            got.push_back(c.label + ":" + c.detail.value_or(""));
        }
        return got;
    };
    EXPECT_EQ(labels("import \"acme@^1\"\nmodel {\n}\nview v {\n  include *\n  notation |\n}\n"),
        (std::vector<std::string> { "acme:chen:Chen — Details as ovals", "acme:plain:Plain" }));
    auto keywords = labels("import \"acme@^1\"\nmodel {\n}\nview v {\n  include *\n  |\n}\n");
    EXPECT_TRUE(std::any_of(keywords.begin(), keywords.end(),
        [](const std::string& s) { return s.starts_with("notation:"); }));
}

TEST(ViewNotations, TheLanguageServerWarnsAtTheNotation)
{
    std::vector<Json> sent;
    auto bundle = acme();
    lsp::Server server([&](const Json& m) { sent.push_back(m); },
        lsp::memory_resolver({ memory_source({ bundle }) }));
    Json doc = Json::object();
    doc.set("uri", Json("untitled:n"));
    doc.set("version", Json(1.0));
    doc.set("text",
        Json(std::string(
            "import \"acme@^1\"\nmodel {\n}\nview v {\n  include *\n  notation acme:idef1x\n}\n")));
    Json params = Json::object();
    params.set("textDocument", doc);
    Json open = Json::object();
    open.set("jsonrpc", Json("2.0"));
    open.set("method", Json("textDocument/didOpen"));
    open.set("params", params);
    server.handle(open);
    const auto& found = sent.back().get("params")->get("diagnostics")->as_array();
    ASSERT_EQ(found.size(), 1u);
    EXPECT_EQ(found[0].get("message")->as_string(),
        "No notation \"acme:idef1x\" in its library (notations: acme:chen, acme:plain)");
    EXPECT_EQ(found[0].get("range")->get("start")->get("line")->as_number(), 5);
}

TEST(ViewNotations, ADrawingIsCheckedWithTheKindItIsLaidOver)
{
    auto m = Json::parse(R"({"name":"k","version":"1.0.0","license":"MIT",
    "kinds":{"row":{"base":"row","facts":{"key":{"type":"bool"}}},"box":{"base":"rect","compartments":["field"]},
             "plain":{"base":"rect"}},
    "notations":{"n":{"kinds":{
      "row":{"marks":{"key":{"text":"PK"},"nokey":{"text":"X"}},"factStyles":{"key":{"fontStyle":"4"},"other":{}}},
      "box":{"base":"table"},
      "plain":{"marks":{"key":{"text":"PK"}}}}}}})");
    EXPECT_EQ(issue_lines(validate_manifest(*m)),
        (std::vector<std::string> {
            "W notations.n.kinds.row.factStyles.other: The kind declares no fact \"other\"",
            "W notations.n.kinds.row.marks.nokey: The kind declares no fact \"nokey\"",
            "W notations.n.kinds.box.base: A kind drawn as a table takes no compartment lines: "
            "its rows are elements inside it",
            "W notations.n.kinds.plain.marks: Only a kind on the base shape row draws marks",
        }));
}

TEST(ViewNotations, ADrawingReachesTheKindsBuiltOnIt)
{
    auto set = acme_set();
    auto own = set.kind("acme:sub");
    auto chen = set.kind("acme:sub", "acme:chen");
    ASSERT_TRUE(own && chen);
    EXPECT_EQ(own->shape, std::optional<std::string>("rect"));
    EXPECT_EQ(chen->shape, std::optional<std::string>("ellipse"));
    EXPECT_EQ(chen->outline, std::optional<std::string>("ellipse"));
    EXPECT_EQ(chen->width, std::optional<double>(90));
    EXPECT_EQ(chen->height, std::optional<double>(40));
    EXPECT_EQ(chen->label, "Sub");
}

namespace {

    const char* const kLines
        = R"({"format":"diadraw-library","formatVersion":1,"name":"lines","version":"1.0.0",
  "license":"MIT",
  "kinds":{"e":{"base":"rect"}},
  "relationships":{"rel":{"style":{"dashed":"1","endArrow":"none"},
    "facts":{"strong":{"type":"bool"}},
    "endArrows":{"1":{"arrow":"ERmandOne"},"1..*":{"arrow":"ERoneToMany"}},"factStyles":{"strong":{"dashed":"0"}}}},
  "notations":{"text":{"relationships":{"rel":{"endArrows":{},"style":{"stroke":"#ff0000"}}}}}})";

    const char* const kLinesDoc = R"(import "lines@^1"

model {
  a = lines:e "A"
  b = lines:e "B"
  r = a -[lines:rel]-> b
    source multiplicity "1"
    target multiplicity "1..*"
}

view own {
  include *
}

view text {
  include *
  notation lines:text
}
)";

    LibrarySet lines_set()
    {
        auto bundle = std::make_shared<const Json>(*parse_bundle(kLines));
        EXPECT_TRUE(validate_manifest(*bundle).empty())
            << testing::PrintToString(issue_lines(validate_manifest(*bundle)));
        auto r = resolve_uses({ { "lines", "^1", "lines" } }, { memory_source({ bundle }) });
        EXPECT_TRUE(r.unresolved.empty());
        return r.set;
    }

} // namespace

TEST(ViewNotations, ANotationRedrawsALinesEnds)
{
    auto set = lines_set();
    auto own = set.line_notation("lines:rel");
    ASSERT_TRUE(own);
    EXPECT_EQ(own->end_arrows.size(), 2u);
    // `"endArrows": {}` takes the crow's feet away; its factStyles are the kind's, as the notation
    // gives none.
    auto text = set.line_notation("lines:rel", "lines:text");
    ASSERT_TRUE(text);
    EXPECT_TRUE(text->end_arrows.empty());
    EXPECT_EQ(text->fact_styles.size(), 1u);
    // The style is laid over key by key.
    EXPECT_EQ(value(*set.relationship_kind("lines:rel", "lines:text"), "dashed"), "1");
    EXPECT_EQ(value(*set.relationship_kind("lines:rel", "lines:text"), "stroke"), "#ff0000");

    const Model model = dsl::parse(kLinesDoc).model;
    auto art = set.renderer();
    const std::string own_svg = test::item_svg(render(kLinesDoc, "own", art), "dd-edge", "r");
    const std::string text_svg = test::item_svg(render(kLinesDoc, "text", art), "dd-edge", "r");
    EXPECT_TRUE(test::contains(own_svg, "ERoneToMany")) << own_svg;
    EXPECT_FALSE(test::contains(own_svg, ">1..*<")) << own_svg;
    EXPECT_FALSE(test::contains(text_svg, "ERoneToMany")) << text_svg;
    EXPECT_FALSE(test::contains(text_svg, "ERmandOne")) << text_svg;
    EXPECT_TRUE(test::contains(text_svg, ">1..*<")) << text_svg;

    // The draw.io export draws each page in its view's notation.
    std::vector<io::DrawioPage> pages;
    for (const char* view_id : { "own", "text" }) {
        auto view = test::ok(resolve_view(model, view_id, kind_bases(art.kinds)));
        LibraryArt drawn = notation_art(art, view.view.notation);
        auto g = test::ok(layout(view, create_measure(default_theme(), drawn.shapes, drawn.kinds)));
        pages.push_back(io::DrawioPage { view_id, g.nodes, g.edges });
    }
    const std::string drawio = io::export_drawio(model, pages, art);
    const auto second = drawio.find("name=\"text\"");
    ASSERT_NE(second, std::string::npos);
    EXPECT_NE(drawio.substr(0, second).find("endArrow=ERoneToMany;"), std::string::npos) << drawio;
    EXPECT_EQ(drawio.substr(second).find("ERoneToMany"), std::string::npos) << drawio;
    EXPECT_NE(drawio.substr(second).find("r-target-multiplicity"), std::string::npos) << drawio;
}

} // namespace view_notations_test
